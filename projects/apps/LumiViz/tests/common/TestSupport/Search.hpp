/**
 ****************************************************************************************
 * @file   Suche.hpp
 * @brief  7.5.10 (SM4 b): die Suche ueber die Stuetzpunkte — Residuen am Ton, Jacobi-Matrix je Kurve, Dateien je
 *         Iteration (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S156/S157/S161: ZF5 a, ZF6 a, SP2 a,
 *         SP3 a, SG1 a)
 *
 * @details
 * Verbindet die Kurven der Suche (`Suchkurven.hpp`), den Ton des Modells (`Modellton.hpp`), das Ziel
 * (`Zielsumme.hpp`) und Levenberg–Marquardt (`LevenbergMarquardt.hpp`). Die Residuen liegen Taste fuer Taste, je Taste
 * in der Reihenfolge der Groessen ihres Ziels; ein Stuetzpunkt einer Taste wirkt nur auf deren Zeilen
 * (`zeilenJeParameter`), deshalb genuegt je Kurve eine Auswertung mit allen ihren Stuetzpunkten ausgelenkt
 * (`gruppenJeKurve`, Lesart Claude S161). Schritt der finiten Differenz und Ende der Suche: 1 % der Groesse (log 0,01,
 * linear 1 % des Bereichs). Je Iteration eine Datei mit den Parametern (Zeile `x`, voll genau, zur Wiederaufnahme),
 * den Kurven im Format von `baueVorgabe()`, dem Rest je Taste und der Diagonale von JᵀJ je Stuetzpunkt.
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

/// Was eine Suche braucht: Kurven, Tasten, Struktur und Ziel.
struct SearchTask
{
    SearchSpace space;
    std::vector<int> keys;
    lumi::measure::Structures structures;
    lumi::measure::Targets targets;
};

/// Grenzen und Ende in der Koordinate der Suche; das Ende ist zugleich der Schritt der finiten Differenz.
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

/// Je Kurve ihre Parameter.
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

/// Die Zeilen der Residuen je Taste (Taste fuer Taste, je Taste so viele wie ihr Ziel Groessen hat).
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

/// Die Zeilen, auf die ein Parameter wirkt: die seiner Taste.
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

/// Ein Punkt der Suche ausgewertet: Residuen und je Taste die Summe.
struct Rated
{
    std::vector<double> r;
    std::vector<lumi::measure::KeySum> keys;
};

/// Viele Punkte auf einem Pool ausgewertet (`werteAus`).
inline std::vector<Rated> rate(const SearchTask& a, const std::vector<std::vector<double>>& points, double* seconds = nullptr)
{
    std::vector<lumi::core_models::hammer::HammerString> strings;
    for (const std::vector<double>& x : points) strings.push_back(stringFrom(a.space, x));
    const std::vector<Evaluation> out = valuesFrom(strings, a.keys, a.structures, a.targets, seconds);
    std::vector<Rated> b;
    for (const Evaluation& w : out) b.push_back({lumi::measure::residuals(w.keys), w.keys});
    return b;
}

/// Der Name des Feldes in `HammerSaite` (fuer die Kurven im Format von `baueVorgabe()`).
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

/// Die Kurven der Saite zu `x` im Format von `baueVorgabe()` (direkt einsetzbar), vier gueltige Stellen.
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

/// Wie stark die Residuen auf einen Stuetzpunkt ueber seinen ganzen Bereich antworten: √diag(JᵀJ) · Bereich, in
/// Toleranzen. Unter `kNichtAufgeloest` gilt er als von der Aufnahme nicht aufgeloest (SP3 a; Lesart Claude S162) —
/// seit 7.5.12 (A3) dieselbe Schwelle, unter der `levenbergMarquardtJeBlock` keinen Schritt macht.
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

/// Die Parameter an einer Grenze als „Kurve Taste unten|oben“.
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

/// Die Datei einer Iteration: Kopf mit Zahlen, `x` voll genau, die Kurven, der Rest je Taste, die Grenzen, die Diagonale.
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

/// Die festen Werte der Kurve `name` je Taste als eine Zeile `<name>_fest<Tab>taste=wert…` (7.5.12, A4), voll genau.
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

/// Liest die Zeile `<name>_fest` einer Datei und setzt die Werte in `raum`; falsch ohne die Zeile.
inline bool setFixedFrom(const std::filesystem::path& filePath, SearchSpace& space, const std::string& name)
{
    std::ifstream in(filePath, std::ios::binary);
    std::string row;
    const std::string header = name + "_fest";
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row != header && row.rfind(header + '\t', 0) != 0) continue;  // ohne feste Taste ohne Tab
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

/// Die Optionen des Suchraums als Zeile `optionen<Tab>…` (S165: SCHNITT_X und PROBE12 bauen damit denselben Raum).
inline std::string optionsLine(const SearchOptions& o)
{
    std::ostringstream s;
    s << std::setprecision(17) << "optionen\tdelta_im_chor=" << o.deltaInCourse << "\tdelta_unten=" << o.deltaLowerCent << "\tdetune_fest=" << o.detuneFixed
      << "\tdelta_fest=" << o.deltaFixed << "\tdelta_start_unten=" << o.deltaStartLower;
    return s.str();
}

/// Die Optionen aus der Zeile `optionen` einer Datei; ohne die Zeile `std::nullopt` (Dateien vor den A4-Wegen).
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

/// Die Zeile `x` einer Datei (Iteration oder Ergebnis), voll genau.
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

/// Die Hammer-Saite aus einer Ergebnisdatei der Suche an ihren `tasten` (S307): Zeile `x`, `detune` und δ, wo die Suche sie
/// festhielt; `optionen` wie im Lauf (ohne Angabe die der Datei, sonst die von 7.5.12). Leer, wenn die Datei nicht passt.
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

/// Die Diagonale ueber alle Parameter aus den Bloecken (7.5.12): je aktivem Block die dieser Iteration, sonst bleibt
/// der Wert in `diagonale` (aus einer frueheren Iteration).
inline void diagonalFromBlocks(const std::vector<lumi::measure::LmBlock>& blocks, const lumi::measure::LmIterationBlocks& it,
                                 std::vector<double>& diagonal)
{
    for (std::size_t b = 0; b < blocks.size(); ++b)
        if (it.blocks[b].active)
            for (std::size_t q = 0; q < blocks[b].parameter.size(); ++q) diagonal[blocks[b].parameter[q]] = it.blocks[b].diagonal[q];
}

/// Die Stuetzpunkte ohne Wirkung (A3) als „Kurve Taste;“.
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

/// Die Datei einer Iteration der Suche je Taste (7.5.12): wie `schreibeIteration`, dazu je Taste λ, Ende und
/// Iterationen (Zeilen `lambda_je_taste`, `ende_je_taste`, `iterationen_je_taste` in der Reihenfolge der Tasten, fuer die
/// Wiederaufnahme; ein aktiver Block steht als „aktiv“), die Stuetzpunkte ohne Wirkung und `detune_fest`.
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

/// Die letzte geschriebene Iteration eines Startpunkts: Nummer, x und λ — zur Wiederaufnahme; seit 7.5.12 auch je Taste
/// (leer bei Dateien der Suche 7.5.10).
struct LastIteration
{
    int number = 0;
    std::vector<double> x;
    double lambda = 0.0;
    std::string end;
    std::vector<double> lambdaPerKey;
    std::vector<std::string> endPerKey;  ///< leer = aktiv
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

}  // namespace modelltest
