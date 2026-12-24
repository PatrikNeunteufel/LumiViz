/**
 ****************************************************************************************
 * @file   Search.hpp
 * @brief  7.5.10 (SM4 b): the search over the control points — residuals at the tone, Jacobian per curve, files per
 *         iteration (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S157/S161: ZF5 a, ZF6 a, SP2 a,
 *         SP3 a, SG1 a)
 *
 * @details
 * Connects the curves of the search (`SearchCurves.hpp`), the tone of the model (`ModelTone.hpp`), the target
 * (`TargetSum.hpp`) and Levenberg–Marquardt (`LevenbergMarquardt.hpp`). The residuals are stored key by key, per key
 * in the order of the quantities of its target; a control point of a key affects only that key's rows
 * (`rowsPerParameter`), so per curve one evaluation with all its control points displaced is enough
 * (`groupsPerCurve`, Claude's reading S161). Step of the finite difference and end of the search: 1 % of the quantity
 * (log 0.01, linear 1 % of the range). Per iteration one file with the parameters (line `x`, at full precision, for
 * resuming), the curves in the format of `buildDefaults()`, the residual per key and the diagonal of JᵀJ per control point.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/LevenbergMarquardt.hpp"
#include "ModelTone.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "SearchCurves.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include "GrandPianoLayer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace modeltest
{

/// What a search needs: curves, keys, structure and target.
struct SearchTask
{
    SearchSpace space;
    std::vector<int> keys;
    lumi::measure::Structures structures;
    lumi::measure::Targets targets;
};

/// Limits and end in the coordinate of the search; the end is also the step of the finite difference.
inline lumi::measure::LmSpace lmSpace(const SearchSpace& space)
{
    lumi::measure::LmSpace l;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i)
        {
            l.bottom.push_back(k.coordinate(k.bottom[i]));
            l.top.push_back(k.coordinate(k.top[i]));
            l.end.push_back(k.log ? 0.01 : 0.01 * (k.top[i] - k.bottom[i]));
        }
    return l;
}

/// Per curve its parameters.
inline std::vector<std::vector<std::size_t>> groupsPerCurve(const SearchSpace& space)
{
    std::vector<std::vector<std::size_t>> g;
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
    {
        g.emplace_back();
        for (std::size_t i = 0; i < k.keys.size(); ++i) g.back().push_back(j++);
    }
    return g;
}

/// The rows of the residuals per key (key by key, per key as many as its target has quantities).
inline std::vector<std::vector<std::size_t>> rowsPerKey(const SearchTask& a)
{
    std::vector<std::vector<std::size_t>> z;
    std::size_t row = 0;
    for (const int t : a.keys)
    {
        z.emplace_back();
        const auto it = a.targets.find(t);
        const std::size_t n = it != a.targets.end() ? it->second.size() : 0;
        for (std::size_t i = 0; i < n; ++i) z.back().push_back(row++);
    }
    return z;
}

/// The rows a parameter affects: those of its key.
inline std::vector<std::vector<std::size_t>> rowsPerParameter(const SearchTask& a)
{
    const std::vector<std::vector<std::size_t>> perKey = rowsPerKey(a);
    std::vector<std::vector<std::size_t>> z;
    for (const SearchCurve& k : a.space.curves)
        for (const int t : k.keys)
        {
            const auto pos = static_cast<std::size_t>(std::find(a.keys.begin(), a.keys.end(), t) - a.keys.begin());
            z.push_back(pos < perKey.size() ? perKey[pos] : std::vector<std::size_t>{});
        }
    return z;
}

/// A point of the search evaluated: residuals and the sum per key.
struct Rated
{
    std::vector<double> r;
    std::vector<lumi::measure::KeySum> keys;
};

/// Many points evaluated on one pool (`valuesFrom`).
inline std::vector<Rated> rate(const SearchTask& a, const std::vector<std::vector<double>>& points, double* seconds = nullptr)
{
    std::vector<lumi::core_models::hammer::HammerString> strings;
    for (const std::vector<double>& x : points) strings.push_back(stringFrom(a.space, x));
    const std::vector<Evaluation> out = valuesFrom(strings, a.keys, a.structures, a.targets, seconds);
    std::vector<Rated> b;
    for (const Evaluation& w : out) b.push_back({lumi::measure::residuals(w.keys), w.keys});
    return b;
}

/// The name of the field in `HammerString` (for the curves in the format of `buildDefaults()`).
inline const char* fieldName(CurveField f)
{
    using lumi::core_models::hammer::HammerString;
    if (f == &HammerString::decayS) return "abklingS";
    if (f == &HammerString::decayLateS) return "abklingSpaetS";
    if (f == &HammerString::decayHigh) return "abklingHoch";
    if (f == &HammerString::detuneCent) return "verstimmungCent";
    if (f == &HammerString::impulseSoft) return "stossLeise";
    if (f == &HammerString::impulseLoud) return "stossLaut";
    if (f == &HammerString::polarizationAngleDegrees) return "polarisationWinkelGrad";
    if (f == &HammerString::polarizationCent) return "polarisationCent";
    if (f == &HammerString::horizontalRatio) return "waagrechtVerhaeltnis";
    return "?";
}

/// The curves of the string for `x` in the format of `buildDefaults()` (can be pasted directly), four significant digits.
inline std::string curveText(const SearchSpace& space, const std::vector<double>& x)
{
    const lumi::core_models::hammer::HammerString stringIndex = stringFrom(space, x);
    std::ostringstream s;
    s << std::setprecision(4);
    for (const SearchCurve& k : space.curves)
    {
        s << "    // " << k.name << " (" << k.origin << ")\n    s." << fieldName(k.field) << " = kurveAusPunkten({";
        const lumi::core_models::Curve& curve = stringIndex.*k.field;
        for (std::size_t i = 0; i < curve.points.size(); ++i) s << (i ? ", " : "") << '{' << curve.points[i].note << ", " << curve.points[i].value << '}';
        s << "});\n";
    }
    return s.str();
}

/// How strongly the residuals respond to a control point over its whole range: √diag(JᵀJ) · range, in
/// tolerances. Below `kUnresolved` it counts as not resolved by the recording (SP3 a; Claude's reading S162) —
/// since 7.5.12 (A3) the same threshold below which `levenbergMarquardtJeBlock` takes no step.
inline constexpr double kUnresolved = lumi::measure::LmSettings{}.minEffect;

inline std::string diagonalText(const SearchSpace& space, const std::vector<double>& diagonal)
{
    std::ostringstream s;
    s << std::setprecision(4);
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
        {
            const double effect = std::sqrt(diagonal[j]) * k.range(i);
            s << k.name << '\t' << k.keys[i] << '\t' << diagonal[j] << '\t' << effect << (effect < kUnresolved ? "\tnicht aufgeloest" : "")
              << '\n';
        }
    return s.str();
}

/// The parameters at a limit as "curve key unten|oben".
inline std::string limitText(const SearchSpace& space, const lumi::measure::LmSpace& l, const std::vector<double>& x)
{
    std::ostringstream s;
    std::size_t j = 0;
    int number = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            if (x[j] <= l.bottom[j] || x[j] >= l.top[j])
            {
                s << ' ' << k.name << ' ' << k.keys[i] << (x[j] <= l.bottom[j] ? " unten" : " oben") << ';';
                ++number;
            }
    return std::to_string(number) + (number ? ":" + s.str() : std::string());
}

inline std::filesystem::path iterationFile(const std::filesystem::path& folder, int start, int number)
{
    return folder / ("iteration_" + std::to_string(start) + "_" + std::to_string(number) + ".txt");
}

/// The file of an iteration: header with numbers, `x` at full precision, the curves, the residual per key, the limits,
/// the diagonal.
inline bool writeIteration(const std::filesystem::path& folder, int start, const lumi::measure::LmIteration& it, const SearchTask& a,
                              const std::vector<lumi::measure::KeySum>& keys, double durationS)
{
    std::ofstream out(iterationFile(folder, start, it.index), std::ios::binary);
    if (!out) return false;
    const lumi::measure::Total g = lumi::measure::total(keys);
    out << std::setprecision(6) << "# Suche 7.5.10 (SP2 a), Startpunkt " << start << ", Iteration " << it.index << '\n'
        << "rest\t" << it.rest << "\nrest_vorher\t" << it.residualBefore << "\nlambda\t" << std::setprecision(17) << it.lambda << std::setprecision(6)
        << "\nlambda_vorher\t" << it.lambdaBefore << "\nversuche\t" << it.attempts << "\nverworfen\t" << it.discarded << "\nangenommen\t"
        << (it.accepted ? 1 : 0) << "\nschritt_anteil\t" << it.stepShare << "\ndauer_s\t" << durationS << "\ngetroffen\t" << g.hit
        << " / " << g.quantities << "\nende\t" << it.end << "\nx";
    out << std::setprecision(17);
    for (const double v : it.x) out << '\t' << v;
    out << std::setprecision(6) << "\n\n## Kurven (wie baueVorgabe)\n" << curveText(a.space, it.x) << "\n## Rest je Taste\n"
        << lumi::measure::formatReport(keys) << "\n## An der Grenze\n" << limitText(a.space, lmSpace(a.space), it.x)
        << "\n\n## Diagonale von J^T J je Stuetzpunkt (vor dem Schritt): Kurve, Taste, diag, Wirkung ueber den Bereich in Toleranzen\n"
        << diagonalText(a.space, it.diagonal);
    return static_cast<bool>(out);
}

/// The fixed values of the curve `name` per key as one line `<name>_fest<Tab>key=value…` (7.5.12, A4), at full precision.
inline std::string fixedLine(const SearchSpace& space, const std::string& name)
{
    std::ostringstream s;
    s << std::setprecision(17) << name << "_fest";
    for (const SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.fixedKeys.size(); ++i) s << '\t' << k.fixedKeys[i] << '=' << k.fixedValues[i];
    return s.str();
}

inline std::string detuneLine(const SearchSpace& space)
{
    return fixedLine(space, "detune");
}

/// Reads the line `<name>_fest` of a file and sets the values in `space`; false without the line.
inline bool setFixedFrom(const std::filesystem::path& filePath, SearchSpace& space, const std::string& name)
{
    std::ifstream in(filePath, std::ios::binary);
    std::string row;
    const std::string header = name + "_fest";
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row != header && row.rfind(header + '\t', 0) != 0) continue;  // without a fixed key, no tab
        std::istringstream s(row.size() > header.size() ? row.substr(header.size() + 1) : std::string());
        std::string part;
        while (std::getline(s, part, '\t'))
        {
            const std::size_t same = part.find('=');
            if (same != std::string::npos) setFixed(space, name, std::stoi(part.substr(0, same)), std::stod(part.substr(same + 1)));
        }
        return true;
    }
    return false;
}

inline bool setDetuneFrom(const std::filesystem::path& filePath, SearchSpace& space)
{
    return setFixedFrom(filePath, space, "detune");
}

/// The options of the search space as a line `options<Tab>…` (S165: SCHNITT_X and PROBE12 build the same space with it).
inline std::string optionsLine(const SearchOptions& o)
{
    std::ostringstream s;
    s << std::setprecision(17) << "optionen\tdelta_im_chor=" << o.deltaInCourse << "\tdelta_unten=" << o.deltaLowerCent << "\tdetune_fest=" << o.detuneFixed
      << "\tdelta_fest=" << o.deltaFixed << "\tdelta_start_unten=" << o.deltaStartLower;
    return s.str();
}

/// The options from the line `options` of a file; `std::nullopt` without the line (files from before the A4 ways).
inline std::optional<SearchOptions> readSearchOptions(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.rfind("optionen\t", 0) != 0) continue;
        SearchOptions o;
        std::istringstream s(row.substr(9));
        std::string part;
        while (std::getline(s, part, '\t'))
        {
            const std::size_t same = part.find('=');
            if (same == std::string::npos) continue;
            const std::string name = part.substr(0, same);
            const std::string value = part.substr(same + 1);
            if (name == "delta_im_chor") o.deltaInCourse = value == "1";
            else if (name == "delta_unten") o.deltaLowerCent = std::stod(value);
            else if (name == "detune_fest") o.detuneFixed = value == "1";
            else if (name == "delta_fest") o.deltaFixed = value == "1";
            else if (name == "delta_start_unten") o.deltaStartLower = value == "1";
        }
        return o;
    }
    return std::nullopt;
}

/// The line `x` of a file (iteration or result), at full precision.
inline std::vector<double> readX(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    std::string row;
    std::vector<double> x;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.rfind("x\t", 0) != 0) continue;
        std::istringstream s(row.substr(2));
        std::string part;
        while (std::getline(s, part, '\t')) x.push_back(std::stod(part));
        break;
    }
    return x;
}

/// The hammer string from a result file of the search at its `keys` (S307): line `x`, `detune` and δ where the search
/// held them fixed; `options` as in the run (if not given, those of the file, otherwise those of 7.5.12). Empty if the
/// file does not fit.
inline std::optional<lumi::core_models::hammer::HammerString> stringFromResult(const std::filesystem::path& filePath, const std::vector<int>& keys,
                                                                       const lumi::measure::Structures& structures)
{
    SearchSpace space = searchSpace(lumi::core_models::hammer::defaultHammerString(), keys, structures, readSearchOptions(filePath).value_or(searchOptions7512()));
    (void)setDetuneFrom(filePath, space);
    (void)setFixedFrom(filePath, space, "delta");
    const std::vector<double> x = readX(filePath);
    if (x.empty() || x.size() != space.number()) return std::nullopt;
    return stringFrom(space, x);
}

/// The diagonal over all parameters from the blocks (7.5.12): per active block that of this iteration, otherwise
/// the value in `diagonal` stays (from an earlier iteration).
inline void diagonalFromBlocks(const std::vector<lumi::measure::LmBlock>& blocks, const lumi::measure::LmIterationBlocks& it,
                                 std::vector<double>& diagonal)
{
    for (std::size_t b = 0; b < blocks.size(); ++b)
        if (it.blocks[b].active)
            for (std::size_t q = 0; q < blocks[b].parameter.size(); ++q) diagonal[blocks[b].parameter[q]] = it.blocks[b].diagonal[q];
}

/// The control points without effect (A3) as "curve key;".
inline std::string withoutEffectText(const SearchSpace& space, const std::vector<std::size_t>& parameter)
{
    std::ostringstream s;
    for (const std::size_t p : parameter)
    {
        std::size_t j = 0;
        for (const SearchCurve& k : space.curves)
        {
            if (p < j + k.keys.size())
            {
                s << ' ' << k.name << ' ' << k.keys[p - j] << ';';
                break;
            }
            j += k.keys.size();
        }
    }
    return std::to_string(parameter.size()) + (parameter.empty() ? std::string() : ":" + s.str());
}

/// The file of an iteration of the search per key (7.5.12): like `writeIteration`, plus λ, end and
/// iterations per key (lines `lambda_je_taste`, `ende_je_taste`, `iterationen_je_taste` in the order of the keys, for
/// resuming; an active block is written as "aktiv"), the control points without effect and `detune_fest`.
inline bool writeIterationBlocks(const std::filesystem::path& folder, int start, const lumi::measure::LmIterationBlocks& it,
                                     const lumi::measure::LmResultBlocks& status, const SearchTask& a,
                                     const std::vector<lumi::measure::KeySum>& keys, const std::vector<double>& diagonal, double durationS)
{
    std::ofstream out(iterationFile(folder, start, it.index), std::ios::binary);
    if (!out) return false;
    const lumi::measure::Total g = lumi::measure::total(keys);
    double residualBefore = 0.0;
    int active = 0, accepted = 0, discarded = 0, attempts = 0;
    bool allDone = true;
    std::vector<std::size_t> without;
    for (std::size_t b = 0; b < it.blocks.size(); ++b)
    {
        const lumi::measure::LmBlockStep& s = it.blocks[b];
        residualBefore += s.active ? s.residualBefore : status.blocks[b].rest;
        active += s.active ? 1 : 0;
        accepted += s.accepted ? 1 : 0;
        discarded += s.discarded;
        attempts += s.attempts;
        allDone = allDone && !status.blocks[b].end.empty();
        without.insert(without.end(), status.blocks[b].withoutEffect.begin(), status.blocks[b].withoutEffect.end());
    }
    std::sort(without.begin(), without.end());
    out << std::setprecision(6) << "# Suche 7.5.12 (V2 a, je Taste), Startpunkt " << start << ", Iteration " << it.index << '\n'
        << "rest\t" << g.sum << "\nrest_vorher\t" << residualBefore << "\naktive_tasten\t" << active << " / " << it.blocks.size() << "\nangenommen\t"
        << accepted << "\nversuche\t" << attempts << "\nverworfen\t" << discarded << "\nauswertungen\t" << it.evaluations << "\ndauer_s\t" << durationS
        << "\ngetroffen\t" << g.hit << " / " << g.quantities << "\nende\t" << (allDone ? "alle Tasten" : "") << std::setprecision(17)
        << "\nlambda_je_taste";
    for (const lumi::measure::LmBlockStatus& b : status.blocks) out << '\t' << b.lambda;
    out << "\nende_je_taste";
    for (const lumi::measure::LmBlockStatus& b : status.blocks) out << '\t' << (b.end.empty() ? std::string("aktiv") : b.end);
    out << "\niterationen_je_taste";
    for (const lumi::measure::LmBlockStatus& b : status.blocks) out << '\t' << b.iterations;
    out << '\n' << detuneLine(a.space) << "\nx";
    for (const double v : it.x) out << '\t' << v;
    out << std::setprecision(6) << "\n\n## Je Taste: Rest vorher, Rest, lambda vorher, lambda, Versuche, verworfen, angenommen, Ende\n";
    for (std::size_t b = 0; b < it.blocks.size(); ++b)
    {
        const lumi::measure::LmBlockStep& s = it.blocks[b];
        out << a.keys[b] << '\t';
        if (s.active)
            out << s.residualBefore << '\t' << s.rest << '\t' << s.lambdaBefore << '\t' << s.lambda << '\t' << s.attempts << '\t' << s.discarded << '\t'
                << (s.accepted ? 1 : 0) << '\t' << (s.end.empty() ? "-" : s.end) << '\n';
        else
            out << "beendet (" << status.blocks[b].end << ")\n";
    }
    out << "\n## Kurven (wie baueVorgabe)\n" << curveText(a.space, it.x) << "\n## Rest je Taste\n" << lumi::measure::formatReport(keys)
        << "\n## An der Grenze\n" << limitText(a.space, lmSpace(a.space), it.x) << "\n\n## Ohne Wirkung (A3, kein Schritt)\n" << withoutEffectText(a.space, without)
        << "\n\n## Diagonale von J^T J je Stuetzpunkt (vor dem Schritt, je Taste aus ihrer letzten Iteration): Kurve, Taste, diag, Wirkung ueber den "
           "Bereich in Toleranzen\n"
        << diagonalText(a.space, diagonal);
    return static_cast<bool>(out);
}

/// The last written iteration of a starting point: number, x and λ — for resuming; since 7.5.12 also per key
/// (empty for files of the search 7.5.10).
struct LastIteration
{
    int number = 0;
    std::vector<double> x;
    double lambda = 0.0;
    std::string end;
    std::vector<double> lambdaPerKey;
    std::vector<std::string> endPerKey;  ///< empty = active
    std::vector<int> iterationsPerKey;
};

inline std::optional<LastIteration> readLastIteration(const std::filesystem::path& folder, int start)
{
    int n = 0;
    while (std::filesystem::exists(iterationFile(folder, start, n + 1))) ++n;
    if (n == 0) return std::nullopt;
    std::ifstream in(iterationFile(folder, start, n), std::ios::binary);
    LastIteration l;
    l.number = n;
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        std::istringstream s(row);
        std::string header;
        std::getline(s, header, '\t');
        std::string part;
        if (header == "lambda") s >> l.lambda;
        else if (header == "ende") std::getline(s, l.end);
        else if (header == "x")
            while (std::getline(s, part, '\t')) l.x.push_back(std::stod(part));
        else if (header == "lambda_je_taste")
            while (std::getline(s, part, '\t')) l.lambdaPerKey.push_back(std::stod(part));
        else if (header == "ende_je_taste")
            while (std::getline(s, part, '\t')) l.endPerKey.push_back(part == "aktiv" ? std::string() : part);
        else if (header == "iterationen_je_taste")
            while (std::getline(s, part, '\t')) l.iterationsPerKey.push_back(std::stoi(part));
    }
    if (l.x.empty()) return std::nullopt;
    return l;
}

}  // namespace modeltest
