/**
 ****************************************************************************************
 * @file   test_LoopSalamanderSearch.cpp
 * @brief  Loop, stage 31d-7 B, 7.5.10: Levenberg–Marquardt over the support points of the hammer string
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S157/S161: ZF6 a, ZF9 a, SP2 a, SP3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Tools (without the variable the case reports that and checks nothing):
 * - `LUMIVIZ_75_SEARCH=<folder>` searches at all 30 keys from both starting points (`LUMIVIZ_75_SEARCH_START=1|2` only
 *   one); per iteration `iteration_<start>_<n>.txt`, plus `fortschritt.txt`; a new run with the same folder resumes
 *   the last iteration. At the end `ergebnis_<start>.txt` and, when both starting points are done, `vergleich.txt`
 *   and `kurzfassung.txt`. Runs for hours — only after consulting Patrik.
 * - `LUMIVIZ_75_NM=<folder>` compares Nelder–Mead (at most 150 evaluations) with Levenberg–Marquardt at the keys
 *   33, 60, 84 each alone (only the support points of this key free) and stores `nm.txt`.
 * - `LUMIVIZ_75_JACOBI=1` compares in the case "Jacobian per curve against single" the derivatives on the tone at 33
 * and 60. Probe 7.5.11 (S163):
 * - `LUMIVIZ_75_SECTION=<folder>` puts one cut with 15 points per parameter through its range (ZF8 a (2)) at the
 *   keys 33, 48, 60, 66, 81, 84 (`LUMIVIZ_75_SECTION_KEYS=33,60`) — at starting point 1 or, with
 *   `LUMIVIZ_75_SECTION_FROM=<search folder>`, at the last iteration of starting point 1 there; writes `schnitt.txt`.
 * - `LUMIVIZ_75_KEY=<folder>` searches with Levenberg–Marquardt per key alone (only its support points free) at the same
 *   keys (`LUMIVIZ_75_KEY_KEYS`), from starting point 1 (`LUMIVIZ_75_KEY_START=2`); writes `taste.txt`.
 * - `LUMIVIZ_75_DELTA_CHOIR=1` in these two tools also frees δ in the course (`SearchOptions::deltaInCourse`).
 * 7.5.12 (V2 a, build brief `.claude/handover/auftrag_7.5.12.md`):
 * - `LUMIVIZ_75_SEARCH2=<folder>` searches per key (A1–A5): per starting point 1, 2, 3 (`LUMIVIZ_75_SEARCH2_START=1|2|3` only one)
 *   first A4 (`a4_<start>.txt`), then Levenberg–Marquardt per key (`iteration_<start>_<n>.txt`, `fortschritt.txt`), at the
 *   end `a4_ende_<start>.txt` and `ergebnis_<start>.txt`; after all requested ones `ergebnis_bester.txt`, `vergleich.txt`
 *   (from two starting points on) and `kurzfassung.txt`. `LUMIVIZ_75_SEARCH2_KEYS=33,60` for subsets. Resumes like the
 *   search 7.5.10. Runs for hours — only after consulting Patrik. `LUMIVIZ_75_SEARCH2_WITHOUT_A4=1` (cross-check S165):
 *   detune free in the search instead of fixed after A4.
 * - `LUMIVIZ_75_A4=1` fits detune on the tone in the case "detune: at key 60 on the tone" (about 30 s).
 * - `LUMIVIZ_75_SECTION_X=<file>` in the cut tool: the point from the line `x` of a result file 7.5.12 with its
 *   `detune_fest`, search space 7.5.12 (detune is not cut).
 * - `LUMIVIZ_31I_BETWEEN=<ergebnis_*.txt>` (S307, FW1 a) checks the keys between the measured ones: every second
 *   support key drops out and is interpolated from its neighbors, measured against Salamander — with the values of the
 *   file and with the default; writes `zwischentasten.txt` beside it (about 2 min).
 * - `LUMIVIZ_75_PROBE12=<search folder>` judges after HW3 a (with `schnitt.txt` in the same folder) and
 *   writes `probe.txt`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/HearingThresholds.hpp"
#include "InstrumentMeasure/LevenbergMarquardt.hpp"
#include "ModelTone.hpp"
#include "InstrumentMeasure/NelderMead.hpp"
#include "InstrumentMeasure/Probe.hpp"
#include "InstrumentMeasure/Fitting.hpp"
#include "BeatingStep.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Search.hpp"
#include "SearchCurves.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include "InstrumentBody/Statistics.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"

#include <QDateTime>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <numbers>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kStructureFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kTargetFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";
const std::filesystem::path kHearingThresholdsFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/hoerschwellen.txt";
const std::filesystem::path kProbesFolder = "projects/apps/LumiViz/docs/modellierung/hammer-saite/proben";

const char* compilerName()
{
#if defined(__clang__)
    return "clang";
#elif defined(_MSC_VER)
    return "msvc";
#else
    return "anderer";
#endif
}

double secondsSince(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

/// The task at the `keys` around the default, with structure and target from the bundled files; the options of the
/// search space after 7.5.11 (`deltaInCourse` in the tools of the probe) and 7.5.12.
modeltest::SearchTask task(const std::vector<int>& keys, const modeltest::SearchOptions& options = {})
{
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());
    modeltest::SearchTask a;
    a.keys = keys;
    a.structures = *structures;
    a.targets = *targets;
    a.space = modeltest::searchSpace(lumi::core_models::hammer::defaultHammerString(), keys, a.structures, options);
    return a;
}

/// `LUMIVIZ_75_DELTA_CHOIR=1` (probe 7.5.11): δ free in the course as well.
bool deltaInCourseRequested()
{
    return qEnvironmentVariable("LUMIVIZ_75_DELTA_CHOIR") == QStringLiteral("1");
}

/// The keys of the probe after ZF8 a, or those from `variable` ("33,60,84").
std::vector<int> probeKeys(const char* variable)
{
    std::vector<int> keys{33, 48, 60, 66, 81, 84};
    if (const QString t = qEnvironmentVariable(variable); !t.isEmpty())
    {
        keys.clear();
        std::istringstream s(t.toStdString());
        std::string part;
        while (std::getline(s, part, ',')) keys.push_back(std::stoi(part));
    }
    return keys;
}

/// The residuals of many points on the tone (counts the evaluations).
LmResidualsMany manyAtTone(const modeltest::SearchTask& a, int& evaluations)
{
    return [&a, &evaluations](const std::vector<std::vector<double>>& points) {
        std::vector<std::vector<double>> rs;
        for (const modeltest::Rated& b : modeltest::rate(a, points)) rs.push_back(b.r);
        evaluations += static_cast<int>(points.size());
        return rs;
    };
}

/// A search on the tone with the Jacobian per curve.
struct ToneSearch
{
    LmResult result;
    std::vector<KeySum> keys;  ///< am Ende
    int evaluations = 0;             ///< all, including those of the Jacobian
    double seconds = 0.0;
};

using ToneObserver = std::function<void(const LmIteration&, const std::vector<KeySum>&, double durationS)>;

ToneSearch searchAtTone(const modeltest::SearchTask& a, const LmStart& start, const LmSettings& settings, const ToneObserver& observer = {})
{
    ToneSearch s;
    const auto startTime = std::chrono::steady_clock::now();
    auto last = startTime;
    const LmSpace space = modeltest::lmSpace(a.space);
    const auto groups = modeltest::groupsPerCurve(a.space);
    const auto rows = modeltest::rowsPerParameter(a);
    std::map<std::vector<double>, std::vector<KeySum>> remembered;  // the sums per evaluated point
    const LmResiduals residuals = [&](const std::vector<double>& x) {
        const std::vector<modeltest::Rated> b = modeltest::rate(a, {x});
        ++s.evaluations;
        remembered[x] = b.front().keys;
        return b.front().r;
    };
    const LmResidualsMany many = manyAtTone(a, s.evaluations);
    const LmJacobi jacobi = [&](const std::vector<double>& x, const std::vector<double>& r) {
        return jacobiPerGroup(many, x, r, groups, differenceSteps(space, x, space.end), rows);
    };
    const LmObserver perIteration = [&](const LmIteration& it) {
        const std::vector<KeySum> keys = remembered.count(it.x) ? remembered.at(it.x) : std::vector<KeySum>{};
        if (observer) observer(it, keys, secondsSince(last));
        last = std::chrono::steady_clock::now();
        for (auto i = remembered.begin(); i != remembered.end();) i = i->first == it.x ? std::next(i) : remembered.erase(i);
    };
    s.result = levenbergMarquardt(residuals, jacobi, start, space, settings, perIteration);
    if (remembered.count(s.result.x)) s.keys = remembered.at(s.result.x);
    s.seconds = secondsSince(startTime);
    return s;
}

std::string number(double v, int positions = 3)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(positions) << v;
    return s.str();
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.10 search: Levenberg-Marquardt on tasks by hand")
{
    // a decay y = a·exp(−t/b) at 51 points with fixed drawn noise (SplitMix64, σ = 0.01)
    {
        lumi::body::Random random(7);
        std::vector<double> t, y;
        for (int i = 0; i <= 50; ++i)
        {
            t.push_back(0.1 * i);
            y.push_back(2.0 * std::exp(-t.back() / 1.5) + 0.01 * random.normal());
        }
        const auto f = [&](const std::vector<double>& x) {
            std::vector<double> r;
            for (std::size_t i = 0; i < t.size(); ++i) r.push_back((x[0] * std::exp(-t[i] / x[1]) - y[i]) / 0.01);
            return r;
        };
        const LmResidualsMany many = [&](const std::vector<std::vector<double>>& p) {
            std::vector<std::vector<double>> rs;
            for (const auto& x : p) rs.push_back(f(x));
            return rs;
        };
        const LmSpace space{{0.1, 0.1}, {10.0, 10.0}, {1e-8, 1e-8}};
        const LmJacobi jacobi = [&](const std::vector<double>& x, const std::vector<double>& r) {
            return jacobiSingly(many, x, r, differenceSteps(space, x, {1e-7, 1e-7}));
        };
        LmSettings settings;
        settings.maxIterations = 100;
        const LmResult e = levenbergMarquardt(f, jacobi, LmStart{{1.0, 1.0}}, space, settings);
        MESSAGE("Decay: a " << e.x[0] << ", b " << e.x[1] << ", Rest " << e.rest << " after " << e.iterations << " iterations (" << e.end << ")");
        CHECK(e.x[0] == doctest::Approx(2.0).epsilon(0.01));
        CHECK(e.x[1] == doctest::Approx(1.5).epsilon(0.01));
        CHECK(e.atLimit.empty());
        CHECK(e.rest < 80.0);  // 51 points with σ = 1 in the unit of the residuals
    }
    // Rosenbrock r = (10·(x1 − x0²), 1 − x0) with the minimum (1, 1) outside the limit x0 ≤ 0.5: ends at the
    // limit, x1 = x0², and reports x0 at the limit
    {
        const LmResiduals f = [](const std::vector<double>& x) { return std::vector<double>{10.0 * (x[1] - x[0] * x[0]), 1.0 - x[0]}; };
        const LmJacobi jacobi = [](const std::vector<double>& x, const std::vector<double>&) {
            Matrix j(2, 2);
            j(0, 0) = -20.0 * x[0];
            j(0, 1) = 10.0;
            j(1, 0) = -1.0;
            return j;
        };
        const LmSpace space{{-2.0, -2.0}, {0.5, 2.0}, {1e-9, 1e-9}};
        LmSettings settings;
        settings.maxIterations = 200;
        const LmResult e = levenbergMarquardt(f, jacobi, LmStart{{-1.2, 1.0}}, space, settings);
        MESSAGE("Rosenbrock with a limit: x " << e.x[0] << ", " << e.x[1] << ", Rest " << e.rest << " after " << e.iterations << " iterations ("
                                            << e.end << ")");
        CHECK(e.x[0] == doctest::Approx(0.5));
        CHECK(e.x[1] == doctest::Approx(0.25).epsilon(1e-3));
        CHECK(e.rest == doctest::Approx(0.25).epsilon(1e-3));
        REQUIRE(e.atLimit.size() == 1);
        CHECK(e.atLimit.front() == 0);
    }
    // the solution of the normal equations: one system with pivot, a column without effect gets 0
    {
        Matrix a(3, 3);
        a(0, 1) = 2.0;
        a(1, 0) = 4.0;
        a(1, 1) = 1.0;
        const std::vector<double> x = solve(a, {4.0, 9.0, 0.0});
        CHECK(x[0] == doctest::Approx(1.75));
        CHECK(x[1] == doctest::Approx(2.0));
        CHECK(x[2] == 0.0);
    }
}

TEST_CASE("Loop Salamander 7.5.10 search: Marquardt damping and end")
{
    // r = atan(x) from x = 3: the full Gauss-Newton step overshoots the minimum (the residual rises), only a
    // larger λ gives a better step
    const LmResiduals f = [](const std::vector<double>& x) { return std::vector<double>{std::atan(x[0])}; };
    const LmJacobi jacobi = [](const std::vector<double>& x, const std::vector<double>&) {
        Matrix j(1, 1);
        j(0, 0) = 1.0 / (1.0 + x[0] * x[0]);
        return j;
    };
    const LmSpace space{{-100.0}, {100.0}, {1e-10}};
    std::vector<LmIteration> iterations;
    const LmResult e = levenbergMarquardt(f, jacobi, LmStart{{3.0}, 1e-3}, space, {}, [&](const LmIteration& it) { iterations.push_back(it); });
    REQUIRE_FALSE(iterations.empty());
    CHECK(iterations.front().discarded >= 1);
    CHECK(iterations.front().accepted);
    for (const LmIteration& it : iterations)
    {
        CAPTURE(it.index);
        // every rejected step raises λ by the factor, an accepted one lowers it by that factor
        CHECK(it.lambda == doctest::Approx(it.lambdaBefore * std::pow(10.0, it.discarded - (it.accepted ? 1 : 0))));
        if (it.accepted) CHECK(it.rest < it.residualBefore);
        CHECK(it.attempts == it.discarded + (it.accepted ? 1 : 0));
    }
    CHECK(e.end == "Schritte klein");
    CHECK(std::abs(e.x[0]) < 1e-6);
    CHECK(e.iterations == static_cast<int>(iterations.size()));
    CHECK(iterations.back().end == e.end);
    MESSAGE("atan: " << e.iterations << " iterations, in the first " << iterations.front().discarded << " steps discarded, x " << e.x[0]);

    // End after the number of iterations; a new start with iteration and λ resumes there
    LmSettings two;
    two.maxIterations = 2;
    const LmResult brief = levenbergMarquardt(f, jacobi, LmStart{{3.0}, 1e-3}, space, two);
    CHECK(brief.end == "Iterationen");
    CHECK(brief.iterations == 2);
    const LmResult advance = levenbergMarquardt(f, jacobi, LmStart{brief.x, brief.lambda, brief.iterations}, space, {});
    CHECK(advance.end == "Schritte klein");
    CHECK(std::abs(advance.x[0]) < 1e-6);
    CHECK(advance.iterations > 2);
}

TEST_CASE("Loop Salamander 7.5.10 search: Jacobian per curve against single")
{
    // synthetic: three "keys", two "curves" — the rows of a key depend only on its two parameters
    {
        const LmResidualsMany many = [](const std::vector<std::vector<double>>& p) {
            std::vector<std::vector<double>> rs;
            for (const auto& x : p)
            {
                std::vector<double> r;
                for (std::size_t t = 0; t < 3; ++t)
                {
                    r.push_back(std::sin(x[t]) * x[3 + t] + static_cast<double>(t));
                    r.push_back(std::exp(0.3 * x[t]) - x[3 + t] * x[3 + t]);
                }
                rs.push_back(std::move(r));
            }
            return rs;
        };
        const std::vector<double> x{0.3, -0.7, 1.1, 2.0, 0.5, -1.2};
        const std::vector<double> r = many({x}).front();
        std::vector<std::vector<std::size_t>> rows;
        for (std::size_t j = 0; j < 6; ++j) rows.push_back({2 * (j % 3), 2 * (j % 3) + 1});
        const std::vector<double> h(6, 1e-6);
        const Matrix group = jacobiPerGroup(many, x, r, {{0, 1, 2}, {3, 4, 5}}, h, rows);
        const Matrix single = jacobiSingly(many, x, r, h);
        CHECK(group == single);  // bitwise equal
        CHECK(group(0, 0) == doctest::Approx(std::cos(0.3) * 2.0).epsilon(1e-4));
    }

    // the groups and rows of the search: one group per curve, the rows of a support point are those of its key
    const modeltest::SearchTask a = task({33, 60});
    const auto groups = modeltest::groupsPerCurve(a.space);
    CHECK(groups.size() == 9);
    const auto rows = modeltest::rowsPerParameter(a);
    REQUIRE(rows.size() == a.space.number());
    const std::size_t z33 = a.targets.at(33).size();
    const std::size_t z60 = a.targets.at(60).size();
    CHECK(rows.front().size() == z33);  // decay an 33
    CHECK(rows.front().front() == 0);
    CHECK(rows[1].front() == z33);  // decay an 60
    CHECK(rows[1].size() == z60);

    if (qEnvironmentVariable("LUMIVIZ_75_JACOBI") != QStringLiteral("1"))
    {
        MESSAGE("LUMIVIZ_75_JACOBI=1 compares the derivatives per curve with those displaced one by one on the tone at 33 and 60 (about 1 min)");
        return;
    }
    const auto startTime = std::chrono::steady_clock::now();
    int evaluations = 0;
    const LmResidualsMany many = manyAtTone(a, evaluations);
    const std::vector<double> x = modeltest::startPoint(a.space, 1);
    const std::vector<double> r = many({x}).front();
    const LmSpace space = modeltest::lmSpace(a.space);
    const std::vector<double> h = differenceSteps(space, x, space.end);
    const Matrix group = jacobiPerGroup(many, x, r, groups, h, rows);
    const Matrix single = jacobiSingly(many, x, r, h);
    double largest = 0.0, distance = 0.0;
    int different = 0;
    for (std::size_t i = 0; i < group.values.size(); ++i)
    {
        largest = std::max(largest, std::abs(single.values[i]));
        distance = std::max(distance, std::abs(group.values[i] - single.values[i]));
        different += group.values[i] != single.values[i] ? 1 : 0;
    }
    MESSAGE("Jacobian on the tone at 33 and 60: " << evaluations << " evaluations in " << secondsSince(startTime) << " s; " << different << " of "
                                           << group.values.size() << " entries different, largest distance " << distance << " with the largest entry "
                                           << largest);
    CHECK(distance <= 1e-9 * std::max(1.0, largest));
}

TEST_CASE("Loop Salamander 7.5.10 search: one iteration on the tone at key 60")
{
    const modeltest::SearchTask a = task({60});
    REQUIRE(a.space.number() == 8);  // decay, lateDecay, highDecay, detune, u soft, u loud, gamma, h
    LmSettings settings;
    settings.maxIterations = 1;
    const LmStart start{modeltest::startPoint(a.space, 1), settings.lambdaStart};
    std::optional<LmIteration> iteration;
    std::vector<KeySum> sums;
    double duration = 0.0;
    const ToneSearch s = searchAtTone(a, start, settings, [&](const LmIteration& it, const std::vector<KeySum>& keys, double d) {
        iteration = it;
        sums = keys;
        duration = d;
    });
    REQUIRE(iteration.has_value());
    CHECK(sums.size() == 1);

    // the file of the iteration and the resume from it: x at full precision, λ, number, end
    {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "lumiviz_test_suche_7510";
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        REQUIRE(modeltest::writeIteration(folder, 1, *iteration, a, sums, duration));
        const std::optional<modeltest::LastIteration> l = modeltest::readLastIteration(folder, 1);
        REQUIRE(l.has_value());
        CHECK(l->number == 1);
        CHECK(l->x == iteration->x);  // bitwise equal
        CHECK(l->lambda == iteration->lambda);
        CHECK(l->end == iteration->end);
        CHECK_FALSE(modeltest::readLastIteration(folder, 2).has_value());
        std::ifstream in(modeltest::iterationFile(folder, 1, 1));
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("s.decayS = curveFromPoints({{60, ") != std::string::npos);
        CHECK(text.find("## Diagonale") != std::string::npos);
        in.close();
        std::filesystem::remove_all(folder);
    }
    CHECK((iteration->rest < iteration->residualBefore || iteration->lambda > iteration->lambdaBefore));
    CHECK(iteration->diagonal.size() == 8);
    MESSAGE("Iteration at 60: residual " << iteration->residualBefore << " -> " << iteration->rest << ", lambda " << iteration->lambdaBefore << " -> "
                                     << iteration->lambda << ", " << iteration->attempts << " attempts, " << s.evaluations << " evaluations in "
                                     << duration << " s (" << s.result.end << ")");
    std::ostringstream d;
    d << modeltest::diagonalText(a.space, iteration->diagonal);
    MESSAGE("Diagonal of J^T J at 60:\n" << d.str());
}

TEST_CASE("Loop Salamander 7.5.10 search (LUMIVIZ_75_SEARCH)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_SEARCH");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_SEARCH=<folder> searches at all 30 keys from start point 1 and 2 (LUMIVIZ_75_SEARCH_START=1|2 only one); "
                "runs for hours");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    const modeltest::SearchTask a = task(modeltest::salamanderMidi());
    std::vector<int> starts{1, 2};
    if (const QString only = qEnvironmentVariable("LUMIVIZ_75_SEARCH_START"); !only.isEmpty()) starts = {only.toInt()};
    const auto progress = [&folder](const std::string& row) {
        std::ofstream out(folder / "fortschritt.txt", std::ios::binary | std::ios::app);
        out << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << '\t' << row << '\n';
    };

    // announce the duration: one evaluation measured, about ten per iteration, at most 20 iterations per starting point
    {
        double seconds = 0.0;
        (void)modeltest::rate(a, {modeltest::startPoint(a.space, 1)}, &seconds);
        const double estimate = seconds * 10.0 * 20.0 * static_cast<double>(starts.size());
        progress("Start, " + std::string(compilerName()) + ", " + std::to_string(modeltest::poolThreads()) + " Threads, " +
                    std::to_string(a.space.number()) + " Parameter; eine Auswertung " + number(seconds, 1) + " s, geschaetzt hoechstens " +
                    number(estimate / 3600.0, 2) + " h");
        MESSAGE("One evaluation " << seconds << " s; the search takes at most about " << estimate / 3600.0 << " h");
    }

    LmSettings settings;
    for (const int start : starts)
    {
        const auto startTime = std::chrono::steady_clock::now();
        LmStart s{modeltest::startPoint(a.space, start), settings.lambdaStart};
        if (const std::optional<modeltest::LastIteration> l = modeltest::readLastIteration(folder, start); l.has_value())
        {
            if (!l->end.empty() && std::filesystem::exists(folder / ("ergebnis_" + std::to_string(start) + ".txt")))
            {
                progress("Start point " + std::to_string(start) + " schon fertig (" + l->end + ")");
                continue;
            }
            s = LmStart{l->x, l->lambda, l->number};
            progress("Start point " + std::to_string(start) + " nimmt Iteration " + std::to_string(l->number) + " auf");
        }
        const ToneSearch t = searchAtTone(a, s, settings, [&](const LmIteration& it, const std::vector<KeySum>& keys, double duration) {
            REQUIRE(modeltest::writeIteration(folder, start, it, a, keys, duration));
            const Total g = total(keys);
            progress("Start point " + std::to_string(start) + " Iteration " + std::to_string(it.index) + ": Rest " + number(it.residualBefore, 1) +
                        " -> " + number(it.rest, 1) + ", hit " + std::to_string(g.hit) + " / " + std::to_string(g.quantities) + ", lambda " +
                        number(it.lambda, 6) + ", " + std::to_string(it.discarded) + " verworfen, " + number(duration, 0) + " s" +
                        (it.end.empty() ? "" : ", Ende: " + it.end));
        });
        std::ofstream out(folder / ("ergebnis_" + std::to_string(start) + ".txt"), std::ios::binary);
        out << "# Ergebnis der Suche 7.5.10, Startpunkt " << start << ", " << compilerName() << ", " << t.result.iterations << " iterations, "
            << t.evaluations << " Auswertungen in diesem Lauf, " << number(secondsSince(startTime), 0) << " s; Ende: " << t.result.end << "\nrest\t"
            << t.result.rest << "\nan der Grenze\t" << modeltest::limitText(a.space, modeltest::lmSpace(a.space), t.result.x) << "\nx"
            << std::setprecision(17);
        for (const double v : t.result.x) out << '\t' << v;
        out << std::setprecision(6) << "\n\n## Kurven (wie baueVorgabe, direkt einsetzbar)\n" << modeltest::curveText(a.space, t.result.x)
            << "\n## Je Taste und Groesse\n" << formatReport(t.keys, true);
        REQUIRE(static_cast<bool>(out));
        progress("Start point " + std::to_string(start) + " fertig: " + t.result.end + ", Rest " + number(t.result.rest, 1));
    }

    // both done: the comparison per support point and per measured quantity (SP3 a: unique if both end within the
    // tolerance at every measured quantity)
    const std::optional<modeltest::LastIteration> e1 = modeltest::readLastIteration(folder, 1);
    const std::optional<modeltest::LastIteration> e2 = modeltest::readLastIteration(folder, 2);
    if (!e1 || !e2 || e1->end.empty() || e2->end.empty())
    {
        MESSAGE("Comparison only when both start points are done");
        return;
    }
    const std::vector<modeltest::Rated> both = modeltest::rate(a, {e1->x, e2->x});
    std::ostringstream v;
    v << std::fixed << std::setprecision(2) << "# Vergleich der Startpunkte 1 und 2 (SP3 a)\n## Je Stuetzpunkt: Kurve, Taste, Wert 1, Wert 2, "
      << "Abstand (log: %, linear: % des Bereichs)\n";
    std::size_t j = 0;
    double largest = 0.0;
    for (const modeltest::SearchCurve& k : a.space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
        {
            const double distance = k.log ? 100.0 * (std::exp(std::abs(e1->x[j] - e2->x[j])) - 1.0)
                                         : 100.0 * std::abs(e1->x[j] - e2->x[j]) / (k.top[i] - k.bottom[i]);
            largest = std::max(largest, distance);
            v << k.name << '\t' << k.keys[i] << '\t' << std::setprecision(4) << k.value(e1->x[j]) << '\t' << k.value(e2->x[j]) << '\t'
              << std::setprecision(2) << distance << '\n';
        }
    v << "\n## Je Messgroesse: Taste, Groesse, r 1, r 2, beide getroffen\n";
    int bothHit = 0, all = 0;
    for (std::size_t t = 0; t < both[0].keys.size(); ++t)
        for (std::size_t g = 0; g < both[0].keys[t].quantities.size(); ++g)
        {
            const Deviation& a1 = both[0].keys[t].quantities[g];
            const Deviation& a2 = both[1].keys[t].quantities[g];
            const bool ja = a1.hit && a2.hit;
            bothHit += ja ? 1 : 0;
            ++all;
            v << both[0].keys[t].midi << '\t' << a1.size << '\t' << a1.ratio << '\t' << a2.ratio << (ja ? "\tja" : "") << '\n';
        }
    std::ofstream(folder / "vergleich.txt", std::ios::binary) << v.str();
    std::ofstream brief(folder / "kurzfassung.txt", std::ios::binary);
    brief << std::fixed << std::setprecision(1) << "# Suche 7.5.10 (S162) — Kurzfassung\nStartpunkt 1: Rest " << sumOfSquares(both[0].r) << ", Ende "
         << e1->end << ", " << e1->number << " Iterationen\nStartpunkt 2: Rest " << sumOfSquares(both[1].r) << ", Ende " << e2->end << ", "
         << e2->number << " Iterationen\nbeide getroffen an " << bothHit << " of " << all << " Messgroessen (eindeutig nach SP3 a: "
         << (bothHit == all ? "ja" : "nein") << ")\ngroesster Abstand der Stuetzpunkte " << largest << " %\n";
    MESSAGE("Comparison: both hit at " << bothHit << " of " << all << ", largest distance " << largest << " %");
}

TEST_CASE("Loop Salamander 7.5.10 Nelder-Mead against Levenberg-Marquardt (LUMIVIZ_75_NM)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_NM");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_NM=<folder> compares Nelder-Mead and Levenberg-Marquardt at 33, 60, 84 each alone");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    std::ostringstream b;
    b << std::fixed << std::setprecision(3) << "# Nelder-Mead gegen Levenberg-Marquardt (ZF6 a, ZF9 a), " << compilerName() << ", "
      << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << "\n# je Taste allein, nur ihre Stuetzpunkte frei, ab Startpunkt 1; "
      << "Nelder-Mead hoechstens 150 Auswertungen, Anfangsschritt log ln 1,6, linear 0,25 des Bereichs\n"
      << "Taste | Parameter | Rest Start | NM Rest | NM Auswertungen | NM s | LM Rest | LM Auswertungen | LM Iterationen | LM s | LM Ende\n";
    for (const int key : {33, 60, 84})
    {
        const modeltest::SearchTask a = task({key});
        const std::vector<double> x0 = modeltest::startPoint(a.space, 1);
        const auto f = [&a](const std::vector<double>& x) { return sumOfSquares(modeltest::rate(a, {x}).front().r); };
        const double restStart = f(x0);
        std::vector<double> steps;
        for (const modeltest::SearchCurve& k : a.space.curves)
            for (std::size_t i = 0; i < k.keys.size(); ++i) steps.push_back(k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]));
        auto t0 = std::chrono::steady_clock::now();
        const NelderMead nm = nelderMead(f, x0, steps, 150);
        const double nmS = secondsSince(t0);
        t0 = std::chrono::steady_clock::now();
        const ToneSearch lm = searchAtTone(a, LmStart{x0, LmSettings{}.lambdaStart}, LmSettings{});
        const double lmS = secondsSince(t0);
        b << key << " | " << x0.size() << " | " << restStart << " | " << nm.rest << " | " << nm.evaluations << " | " << nmS << " | " << lm.result.rest
          << " | " << lm.evaluations << " | " << lm.result.iterations << " | " << lmS << " | " << lm.result.end << '\n';
        MESSAGE("Key " << key << ": Start " << restStart << ", NM " << nm.rest << " (" << nm.evaluations << ", " << nmS << " s), LM " << lm.result.rest
                         << " (" << lm.evaluations << ", " << lmS << " s)");
    }
    std::ofstream out(folder / "nm.txt", std::ios::binary);
    out << b.str();
    REQUIRE(static_cast<bool>(out));
}

TEST_CASE("Loop Salamander 7.5.11 probe: cut per parameter (LUMIVIZ_75_SECTION)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_SECTION");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_SECTION=<folder> places one cut with 15 points per parameter at 33, 48, 60, 66, 81, 84 (ZF8 a (2)); "
                "LUMIVIZ_75_SECTION_FROM=<search folder> takes the last iteration of start point 1 as the point, LUMIVIZ_75_SECTION_X=<file> the line x "
                "of a result file of the search 7.5.12 (about 5 min)");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    const bool deltaCourse = deltaInCourseRequested();
    const QString fromX = qEnvironmentVariable("LUMIVIZ_75_SECTION_X");
    // with LUMIVIZ_75_SECTION_X the keys and options from the file (the A4 ways, S165), otherwise those of 7.5.12
    std::vector<int> searchKeys = modeltest::salamanderMidi();
    if (!fromX.isEmpty())
    {
        searchKeys.clear();
        for (const KeySum& t : readReport(fromX.toStdU16String())) searchKeys.push_back(t.midi);
    }
    modeltest::SearchTask all = task(searchKeys, fromX.isEmpty() ? modeltest::SearchOptions{deltaCourse}
                                                                      : modeltest::readSearchOptions(fromX.toStdU16String())
                                                                            .value_or(modeltest::searchOptions7512()));

    // the point: starting point 1, the last iteration of starting point 1 of a search or (7.5.12) the line x of a
    // result file with the search space 7.5.12 — detune is fixed there and is not cut
    std::vector<double> x = modeltest::startPoint(all.space, 1);
    std::string point = "Startpunkt 1";
    if (!fromX.isEmpty())
    {
        const std::filesystem::path filePath = fromX.toStdU16String();
        REQUIRE(modeltest::setDetuneFrom(filePath, all.space));
        (void)modeltest::setFixedFrom(filePath, all.space, "delta");
        x = modeltest::readX(filePath);
        REQUIRE(x.size() == all.space.number());
        std::ostringstream d;
        d << "Zeile x aus " << fromX.toStdString() << "; " << modeltest::optionsLine(modeltest::readSearchOptions(filePath).value_or(modeltest::searchOptions7512()))
          << " (detune fest, wo nicht frei:";
        for (const int t : probeKeys("LUMIVIZ_75_SECTION_KEYS")) d << ' ' << t << '=' << modeltest::fixedValue(all.space, "detune", t).value_or(0.0);
        d << " Cent)";
        point = d.str();
    }
    else if (const QString from = qEnvironmentVariable("LUMIVIZ_75_SECTION_FROM"); !from.isEmpty())
    {
        const std::optional<modeltest::LastIteration> l = modeltest::readLastIteration(std::filesystem::path(from.toStdU16String()), 1);
        REQUIRE(l.has_value());
        REQUIRE(l->x.size() == all.space.number());
        x = l->x;
        point = "Iteration " + std::to_string(l->number) + " von Startpunkt 1 aus " + from.toStdString();
    }

    constexpr int kPoints = 15;
    const std::vector<int> keys = probeKeys("LUMIVIZ_75_SECTION_KEYS");
    std::ostringstream b;
    b << std::fixed << std::setprecision(3) << "# Probe 7.5.11, ZF8 a (2): Schnitt je Parameter mit " << kPoints
      << " Punkten ueber seinen Bereich (die uebrigen Parameter am Punkt), " << compilerName() << ", "
      << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << "\n# Punkt: " << point << (deltaCourse ? "; delta auch im Chor frei" : "")
      << "\n# Je Taste und Parameter: Wert am Punkt | die " << kPoints << " Summen r^2 der Taste von unten nach oben | Spanne (groesste - kleinste) | "
      << "Minima (Rand zaehlt) | groesster Sprung zwischen Nachbarn gegen das Dreifache des mittleren | Residuen mit Kante (groesster Nachbarsprung "
      << "ueber 1 Toleranz und ueber dem Dreifachen ihres mittleren) | Wechsel fehlt/da\n# Glatt (ZF8 a (2)): hoechstens ein Minimum, Sprung <= 1\n";
    int smooth = 0;
    int parameter = 0;
    for (const int key : keys)
    {
        modeltest::SearchTask a = all;
        a.keys = {key};
        std::vector<std::vector<double>> points;
        std::vector<std::pair<std::size_t, std::size_t>> who;  // curve, parameter
        std::size_t j = 0;
        for (std::size_t k = 0; k < a.space.curves.size(); ++k)
        {
            const modeltest::SearchCurve& curve = a.space.curves[k];
            for (std::size_t i = 0; i < curve.keys.size(); ++i, ++j)
            {
                if (curve.keys[i] != key) continue;
                who.emplace_back(k, j);
                const double u = curve.coordinate(curve.bottom[i]);
                const double o = curve.coordinate(curve.top[i]);
                for (int m = 0; m < kPoints; ++m)
                {
                    std::vector<double> p = x;
                    p[j] = u + (o - u) * static_cast<double>(m) / (kPoints - 1);
                    points.push_back(std::move(p));
                }
            }
        }
        points.push_back(x);
        const auto t0 = std::chrono::steady_clock::now();
        const std::vector<modeltest::Rated> ratings = modeltest::rate(a, points);
        const double seconds = secondsSince(t0);
        const modeltest::Rated& atPoint = ratings.back();
        const double sumAtPoint = sumOfSquares(atPoint.r);
        b << "\n## Taste " << key << ": Summe r^2 am Punkt " << sumAtPoint << ", hit " << atPoint.keys.front().hit << " / " << atPoint.r.size()
          << ", " << who.size() << " Parameter, " << std::setprecision(0) << seconds << " s\n" << std::setprecision(3);
        for (std::size_t w = 0; w < who.size(); ++w)
        {
            const modeltest::SearchCurve& curve = a.space.curves[who[w].first];
            const auto at = [&](int m) -> const modeltest::Rated& { return ratings[w * kPoints + static_cast<std::size_t>(m)]; };
            std::vector<double> s;
            for (int m = 0; m < kPoints; ++m) s.push_back(sumOfSquares(at(m).r));
            int minima = 0;
            for (int m = 0; m < kPoints; ++m)
            {
                const bool left = m == 0 || s[static_cast<std::size_t>(m)] < s[static_cast<std::size_t>(m - 1)];
                const bool right = m == kPoints - 1 || s[static_cast<std::size_t>(m)] < s[static_cast<std::size_t>(m + 1)];
                if (left && right) ++minima;
            }
            double mean = 0.0;
            double largest = 0.0;
            for (int m = 0; m + 1 < kPoints; ++m)
            {
                const double d = std::abs(s[static_cast<std::size_t>(m + 1)] - s[static_cast<std::size_t>(m)]);
                mean += d;
                largest = std::max(largest, d);
            }
            mean /= kPoints - 1;
            const double jump = mean > 0.0 ? largest / (3.0 * mean) : 0.0;
            int edges = 0;
            int changes = 0;
            for (std::size_t i = 0; i < atPoint.r.size(); ++i)
            {
                double gr = 0.0;
                double mi = 0.0;
                int n = 0;
                for (int m = 0; m + 1 < kPoints; ++m)
                {
                    const Deviation& a1 = at(m).keys.front().quantities[i];
                    const Deviation& a2 = at(m + 1).keys.front().quantities[i];
                    if (a1.missing != a2.missing)
                    {
                        ++changes;
                        continue;
                    }
                    const double d = std::abs(a2.residual - a1.residual);
                    gr = std::max(gr, d);
                    mi += d;
                    ++n;
                }
                if (n > 0 && gr > 1.0 && gr > 3.0 * mi / n) ++edges;
            }
            const bool isSmooth = minima <= 1 && jump <= 1.0;
            smooth += isSmooth ? 1 : 0;
            ++parameter;
            b << curve.name << '\t' << curve.value(x[who[w].second]) << "\t|";
            for (const double v : s) b << ' ' << v;
            b << "\t| Spanne " << *std::max_element(s.begin(), s.end()) - *std::min_element(s.begin(), s.end()) << " | Minima " << minima << " | Sprung " << jump
              << " | Kanten " << edges << " | Wechsel " << changes << (isSmooth ? " | glatt" : " | NICHT glatt") << '\n';
        }
        MESSAGE("Key " << key << ": " << who.size() << " Parameter in " << seconds << " s");
    }
    b << "\nGlatt nach ZF8 a (2): " << smooth << " / " << parameter << " Parameter\n";
    std::ofstream out(folder / "schnitt.txt", std::ios::binary);
    out << b.str();
    REQUIRE(static_cast<bool>(out));
    MESSAGE("Smooth " << smooth << " / " << parameter << ", report " << (folder / "schnitt.txt").string());
}

TEST_CASE("Loop Salamander 7.5.11 probe: Levenberg-Marquardt per key alone (LUMIVIZ_75_KEY)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_KEY");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_KEY=<folder> searches per key alone at 33, 48, 60, 66, 81, 84 (LUMIVIZ_75_KEY_KEYS), from start point 1 "
                "(LUMIVIZ_75_KEY_START=2); with LUMIVIZ_75_DELTA_CHOIR=1 delta free in the course too (about 10 min)");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    const bool deltaCourse = deltaInCourseRequested();
    const int start = qEnvironmentVariable("LUMIVIZ_75_KEY_START") == QStringLiteral("2") ? 2 : 1;
    std::ostringstream b;
    b << std::fixed << std::setprecision(3) << "# Probe 7.5.11: Levenberg-Marquardt je Taste allein (nur ihre Stuetzpunkte frei), " << compilerName() << ", "
      << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << "\n# Startpunkt " << start << (deltaCourse ? "; delta auch im Chor frei" : "")
      << "\n# Taste | Parameter | Rest Start | Rest Ende | getroffen / alle | Iterationen | Auswertungen | s | Ende | an der Grenze\n";
    std::ostringstream single;
    single << std::setprecision(4);
    for (const int key : probeKeys("LUMIVIZ_75_KEY_KEYS"))
    {
        const modeltest::SearchTask a = task({key}, modeltest::SearchOptions{deltaCourse});
        const std::vector<double> x0 = modeltest::startPoint(a.space, start);
        const double restStart = sumOfSquares(modeltest::rate(a, {x0}).front().r);
        std::vector<double> diagonal;
        const ToneSearch lm = searchAtTone(a, LmStart{x0, LmSettings{}.lambdaStart}, LmSettings{},
                                       [&diagonal](const LmIteration& it, const std::vector<KeySum>&, double) { diagonal = it.diagonal; });
        const KeySum& t = lm.keys.front();
        b << key << " | " << x0.size() << " | " << restStart << " | " << lm.result.rest << " | " << t.hit << " / " << t.quantities.size() << " | "
          << lm.result.iterations << " | " << lm.evaluations << " | " << std::setprecision(0) << lm.seconds << std::setprecision(3) << " | " << lm.result.end
          << " | " << modeltest::limitText(a.space, modeltest::lmSpace(a.space), lm.result.x) << '\n';
        single << "\n## Taste " << key << " — Parameter am Ende (Kurve, Wert) und Wirkung (sqrt(diag) x Bereich, Toleranzen)\n";
        std::size_t j = 0;
        for (const modeltest::SearchCurve& k : a.space.curves)
            for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
                single << k.name << '\t' << k.value(lm.result.x[j]) << '\t' << (j < diagonal.size() ? std::sqrt(diagonal[j]) * k.range(i) : 0.0) << '\n';
        single << formatReport(lm.keys, true);
        MESSAGE("Key " << key << ": Rest " << restStart << " -> " << lm.result.rest << ", hit " << t.hit << " / " << t.quantities.size() << " ("
                         << lm.result.iterations << " iterations, " << lm.seconds << " s, " << lm.result.end << ")");
    }
    std::ofstream out(folder / "taste.txt", std::ios::binary);
    out << b.str() << single.str();
    REQUIRE(static_cast<bool>(out));
}

namespace
{

/// Tasks by hand for the search per block: per block a function of its parameters.
struct HandBlocks
{
    std::vector<LmBlock> blocks;
    std::vector<std::function<std::vector<double>(const std::vector<double>&)>> f;
    std::vector<int> calls;  ///< per block, how often it was evaluated (points)

    LmResidualsBlocks residuals()
    {
        return [this](const std::vector<std::vector<double>>& points, const std::vector<std::size_t>& which) {
            std::vector<std::vector<double>> rs;
            for (const std::vector<double>& x : points)
                for (const std::size_t b : which)
                {
                    std::vector<double> xb;
                    for (const std::size_t j : blocks[b].parameter) xb.push_back(x[j]);
                    rs.push_back(f[b](xb));
                    ++calls[b];
                }
            return rs;
        };
    }
    void add(std::vector<std::size_t> parameter, std::function<std::vector<double>(const std::vector<double>&)> function)
    {
        blocks.push_back({std::move(parameter)});
        f.push_back(std::move(function));
        calls.push_back(0);
    }
};

/// The part of `v` at the positions `j`.
std::vector<double> part(const std::vector<double>& v, const std::vector<std::size_t>& j)
{
    std::vector<double> t;
    for (const std::size_t i : j) t.push_back(v[i]);
    return t;
}

LmSpace subspace(const LmSpace& space, const std::vector<std::size_t>& j)
{
    return {part(space.bottom, j), part(space.top, j), part(space.end, j)};
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.12 search per block: equal to the search per block alone")
{
    // three independent blocks: the decay with noise, atan from 3 (Marquardt damping), Rosenbrock with a limit
    lumi::body::Random random(7);
    std::vector<double> t, y;
    for (int i = 0; i <= 50; ++i)
    {
        t.push_back(0.1 * i);
        y.push_back(2.0 * std::exp(-t.back() / 1.5) + 0.01 * random.normal());
    }
    HandBlocks h;
    h.add({0, 1}, [&](const std::vector<double>& x) {
        std::vector<double> r;
        for (std::size_t i = 0; i < t.size(); ++i) r.push_back((x[0] * std::exp(-t[i] / x[1]) - y[i]) / 0.01);
        return r;
    });
    h.add({2}, [](const std::vector<double>& x) { return std::vector<double>{std::atan(x[0])}; });
    h.add({3, 4}, [](const std::vector<double>& x) { return std::vector<double>{10.0 * (x[1] - x[0] * x[0]), 1.0 - x[0]}; });
    const LmSpace space{{0.1, 0.1, -100.0, -2.0, -2.0}, {10.0, 10.0, 100.0, 0.5, 2.0}, {1e-8, 1e-8, 1e-10, 1e-9, 1e-9}};
    const std::vector<double> difference(5, 1e-7);
    const std::vector<double> x0{1.0, 1.0, 3.0, -1.2, 1.0};
    LmSettings settings;
    settings.maxIterations = 200;
    const LmResultBlocks e = levenbergMarquardtPerBlock(h.residuals(), h.blocks, {{0, 2, 3}, {1, 4}}, difference, LmStartBlocks{x0}, space, settings);

    for (std::size_t b = 0; b < h.blocks.size(); ++b)
    {
        CAPTURE(b);
        const std::vector<std::size_t>& p = h.blocks[b].parameter;
        const LmSpace rb = subspace(space, p);
        const LmResidualsMany many = [&](const std::vector<std::vector<double>>& points) {
            std::vector<std::vector<double>> rs;
            for (const auto& x : points) rs.push_back(h.f[b](x));
            return rs;
        };
        const LmJacobi jacobi = [&](const std::vector<double>& x, const std::vector<double>& r) {
            return jacobiSingly(many, x, r, differenceSteps(rb, x, part(difference, p)));
        };
        const LmResult alone = levenbergMarquardt(h.f[b], jacobi, LmStart{part(x0, p)}, rb, settings);
        const LmBlockStatus& st = e.blocks[b];
        CHECK(part(e.x, p) == alone.x);  // bitwise equal
        CHECK(st.rest == alone.rest);
        CHECK(st.lambda == alone.lambda);
        CHECK(st.iterations == alone.iterations);
        CHECK(st.end == alone.end);
        CHECK(st.evaluations == alone.evaluations);
        MESSAGE("Block " << b << ": " << st.iterations << " iterations, rest " << st.rest << " (" << st.end << ")");
    }
    CHECK(e.iterations == std::max({e.blocks[0].iterations, e.blocks[1].iterations, e.blocks[2].iterations}));
    REQUIRE(e.atLimit.size() == 1);
    CHECK(e.atLimit.front() == 3);  // Rosenbrock x0 at the limit 0.5
}

TEST_CASE("Loop Salamander 7.5.12 search per block: own lambda and end per block")
{
    // atan from 3 rejects four times in the first step (λ rises), the straight line r = x − 0.5 accepts at once (λ
    // falls) and ends in the second iteration with "Schritte klein" (end 0.01)
    HandBlocks h;
    h.add({0}, [](const std::vector<double>& x) { return std::vector<double>{std::atan(x[0])}; });
    h.add({1}, [](const std::vector<double>& x) { return std::vector<double>{x[0] - 0.5}; });
    const LmSpace space{{-100.0, -10.0}, {100.0, 10.0}, {1e-10, 0.01}};
    std::vector<LmIterationBlocks> iterations;
    std::vector<std::vector<int>> callsAfter;
    const LmResultBlocks e = levenbergMarquardtPerBlock(h.residuals(), h.blocks, {{0, 1}}, {1e-7, 1e-7}, LmStartBlocks{{3.0, 0.0}}, space, {},
                                                          [&](const LmIterationBlocks& it) {
                                                              iterations.push_back(it);
                                                              callsAfter.push_back(h.calls);
                                                          });
    REQUIRE(iterations.size() >= 3);
    const LmIterationBlocks& first = iterations.front();
    CHECK(first.blocks[0].discarded >= 2);
    CHECK(first.blocks[0].lambda > first.blocks[0].lambdaBefore);
    CHECK(first.blocks[1].discarded == 0);
    CHECK(first.blocks[1].lambda < first.blocks[1].lambdaBefore);
    for (const LmIterationBlocks& it : iterations)
        for (std::size_t b = 0; b < 2; ++b)
        {
            CAPTURE(it.index);
            CAPTURE(b);
            const LmBlockStep& s = it.blocks[b];
            if (!s.active) continue;
            CHECK(s.lambda == doctest::Approx(s.lambdaBefore * std::pow(10.0, s.discarded - (s.accepted ? 1 : 0))));
            CHECK(s.attempts == s.discarded + (s.accepted ? 1 : 0));
            if (s.accepted) CHECK(s.rest < s.residualBefore);
        }

    // the straight line ends in iteration 2 and is not evaluated after that; atan runs on
    CHECK(e.blocks[1].end == "Schritte klein");
    CHECK(e.blocks[1].iterations == 2);
    CHECK(iterations[1].blocks[1].end == "Schritte klein");
    for (std::size_t i = 2; i < iterations.size(); ++i)
    {
        CHECK_FALSE(iterations[i].blocks[1].active);
        CHECK(callsAfter[i][1] == callsAfter[1][1]);
        CHECK(callsAfter[i][0] > callsAfter[i - 1][0]);
    }
    CHECK(e.blocks[0].iterations > 2);
    CHECK(e.blocks[0].end == "Schritte klein");
    CHECK(std::abs(e.x[0]) < 1e-6);
    MESSAGE("atan " << e.blocks[0].iterations << " iterations, straight line " << e.blocks[1].iterations << "; calls " << h.calls[0] << " / " << h.calls[1]);
}

TEST_CASE("Loop Salamander 7.5.12 search per block: no step without effect (A3)")
{
    // three parameters in the range 0…1: p0 has no effect, p1 has 0.05 tolerances, p2 0.5 — only p2 moves
    HandBlocks h;
    h.add({0, 1, 2}, [](const std::vector<double>& x) { return std::vector<double>{0.05 * (x[1] - 0.9), 0.5 * (x[2] - 0.9)}; });
    const LmSpace space{{0.0, 0.0, 0.0}, {1.0, 1.0, 1.0}, {1e-6, 1e-6, 1e-6}};
    std::vector<LmIterationBlocks> iterations;
    const LmResultBlocks e = levenbergMarquardtPerBlock(h.residuals(), h.blocks, {{0}, {1}, {2}}, {1e-6, 1e-6, 1e-6}, LmStartBlocks{{0.2, 0.2, 0.2}},
                                                          space, {}, [&](const LmIterationBlocks& it) { iterations.push_back(it); });
    CHECK(e.x[0] == 0.2);  // bitwise equal at the start
    CHECK(e.x[1] == 0.2);
    CHECK(e.x[2] == doctest::Approx(0.9).epsilon(1e-6));
    REQUIRE_FALSE(iterations.empty());
    for (const LmIterationBlocks& it : iterations)
    {
        CAPTURE(it.index);
        CHECK(it.blocks[0].withoutEffect == std::vector<std::size_t>{0, 1});
        CHECK(std::sqrt(it.blocks[0].diagonal[1]) == doctest::Approx(0.05).epsilon(1e-6));
    }
    CHECK(e.blocks[0].withoutEffect == std::vector<std::size_t>{0, 1});

    // the step with a mask: all free gives the old one bitwise equal, a struck column gives 0 there and otherwise the step
    // of the system without it
    Matrix j(3, 2);
    j(0, 0) = 1.5;
    j(0, 1) = -0.3;
    j(1, 0) = 0.2;
    j(1, 1) = 2.0;
    j(2, 0) = -0.7;
    j(2, 1) = 0.4;
    const std::vector<double> r{0.3, -1.1, 0.8};
    CHECK(lmStep(j, r, 0.01, {true, true}) == lmStep(j, r, 0.01));
    Matrix j1(3, 1);
    for (std::size_t i = 0; i < 3; ++i) j1(i, 0) = j(i, 1);
    const std::vector<double> secondOnly = lmStep(j, r, 0.01, {false, true});
    CHECK(secondOnly[0] == 0.0);
    CHECK(secondOnly[1] == lmStep(j1, r, 0.01)[0]);
    CHECK(lmStep(j, r, 0.01, {false, false}) == std::vector<double>{0.0, 0.0});
}

namespace
{

const modeltest::SearchCurve& curveNamed(const modeltest::SearchSpace& space, const std::string& name)
{
    for (const modeltest::SearchCurve& k : space.curves)
        if (k.name == name) return k;
    FAIL("no curve " << name);
    return space.curves.front();
}

/// The index of the support point of the curve `name` at `key` in x.
std::size_t parameterIndex(const modeltest::SearchSpace& space, const std::string& name, int key)
{
    for (std::size_t k = 0; k < space.curves.size(); ++k)
        if (space.curves[k].name == name)
            for (std::size_t i = 0; i < space.curves[k].keys.size(); ++i)
                if (space.curves[k].keys[i] == key) return space.from(k) + i;
    FAIL("no support point " << name << " at " << key);
    return 0;
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.12 search space: delta free at all keys; detune fixed; start point 3")
{
    const std::vector<int> keys = modeltest::salamanderMidi();
    const modeltest::SearchTask old = task(keys);
    const modeltest::SearchTask fresh = task(keys, modeltest::searchOptions7512());
    const lumi::core_models::hammer::HammerString& defaultValue = lumi::core_models::hammer::defaultHammerString();

    // the default {} is the space of 7.5.9 (checked in detail by "7.5.9 target: curves of the search")
    CHECK(old.space.number() == 5 * 30 + 3 * 26 + 4);
    CHECK(curveNamed(old.space, "delta").bottom == std::vector<double>(4, 0.0));
    // A1: δ free at all 30 keys, 0.01 cents at the bottom, the start within the limits; A4: detune not free
    const modeltest::SearchCurve& delta = curveNamed(fresh.space, "delta");
    CHECK(delta.keys.size() == 30);
    CHECK(delta.fixedKeys.empty());
    for (std::size_t i = 0; i < delta.keys.size(); ++i)
    {
        CAPTURE(delta.keys[i]);
        CHECK(delta.bottom[i] == 0.01);
        CHECK(delta.top[i] == 8.0);
        CHECK(delta.start[i] >= 0.01);
        CHECK(delta.start[i] <= 8.0);
    }
    const modeltest::SearchCurve& detune = curveNamed(fresh.space, "detune");
    const modeltest::SearchCurve& detuneOld = curveNamed(old.space, "detune");
    CHECK(detune.keys.empty());
    REQUIRE(detune.fixedKeys.size() == 30);
    CHECK(fresh.space.number() == 5 * 30 + 2 * 26 + 30);
    for (std::size_t i = 0; i < detune.fixedKeys.size(); ++i)
    {
        const int t = detune.fixedKeys[i];
        CAPTURE(t);
        const auto free = std::find(detuneOld.keys.begin(), detuneOld.keys.end(), t);
        if (free != detuneOld.keys.end())
            CHECK(detune.fixedValues[i] == detuneOld.start[static_cast<std::size_t>(free - detuneOld.keys.begin())]);  // Start after SG3 a
        else
            CHECK(detune.fixedValues[i] == lumi::core_models::valueAtNote(defaultValue.detuneCent, t, lumi::core_models::Scale::Linear));
    }
    // the other curves the same
    for (std::size_t k = 0; k < old.space.curves.size(); ++k)
    {
        const modeltest::SearchCurve& a = old.space.curves[k];
        const modeltest::SearchCurve& n = fresh.space.curves[k];
        CAPTURE(a.name);
        CHECK(a.name == n.name);
        if (a.name == "delta" || a.name == "detune") continue;
        CHECK(a.keys == n.keys);
        CHECK(a.bottom == n.bottom);
        CHECK(a.top == n.top);
        CHECK(a.start == n.start);
        CHECK(a.fixedValues == n.fixedValues);
    }
    // the string from starting point 1 carries detune at the start after SG3 a
    CHECK(lumi::core_models::valueAtNote(modeltest::stringFrom(fresh.space, modeltest::startPoint(fresh.space, 1)).detuneCent, 60, lumi::core_models::Scale::Linear) ==
          doctest::Approx(*modeltest::fixedValue(fresh.space, "detune", 60)));
    // the A4 ways (S165): δ fixed with the start, δ starts at the bottom, the start of detune settable, the line of the
    // options
    {
        modeltest::SearchOptions o = modeltest::searchOptions7512();
        o.deltaFixed = true;
        o.deltaStartLower = true;
        const modeltest::SearchSpace r = task(keys, o).space;
        CHECK(curveNamed(r, "delta").keys.empty());
        CHECK(*modeltest::fixedValue(r, "delta", 60) == 0.01);
        CHECK(r.number() == 5 * 30 + 2 * 26);
        modeltest::SearchOptions free = modeltest::searchOptions7512();
        free.detuneFixed = false;
        modeltest::SearchSpace rf = task(keys, free).space;
        CHECK(modeltest::setStart(rf, "detune", 60, 2.5));
        CHECK(modeltest::startPoint(rf, 1)[parameterIndex(rf, "detune", 60)] == 2.5);
        CHECK_FALSE(modeltest::setStart(rf, "detune", 21, 2.5));
        const std::filesystem::path filePath = std::filesystem::temp_directory_path() / "lumiviz_test_optionen_7512.txt";
        std::ofstream(filePath, std::ios::binary) << "kopf\n" << modeltest::optionsLine(o) << '\n' << modeltest::fixedLine(r, "delta") << '\n';
        const std::optional<modeltest::SearchOptions> loaded = modeltest::readSearchOptions(filePath);
        REQUIRE(loaded.has_value());
        CHECK(loaded->deltaFixed);
        CHECK(loaded->deltaStartLower);
        CHECK(loaded->detuneFixed);
        CHECK(loaded->deltaLowerCent == 0.01);
        modeltest::SearchSpace r2 = r;
        REQUIRE(modeltest::setFixed(r2, "delta", 60, 3.0));
        CHECK(modeltest::setFixedFrom(filePath, r2, "delta"));
        CHECK(*modeltest::fixedValue(r2, "delta", 60) == 0.01);
        std::filesystem::remove(filePath);
    }
    // setFixed changes the fixed value only where the key is fixed
    {
        modeltest::SearchSpace r = fresh.space;
        CHECK(modeltest::setFixed(r, "detune", 60, 1.25));
        CHECK(*modeltest::fixedValue(r, "detune", 60) == 1.25);
        CHECK_FALSE(modeltest::setFixed(r, "decay", 60, 1.0));
    }

    // A5: starting point 3 is the mirror image of 2 about 1 (before clamping), within the limits; 1 and 2 as before
    for (const modeltest::SearchTask* a : {&old, &fresh})
    {
        const std::vector<double> x1 = modeltest::startPoint(a->space, 1);
        const std::vector<double> x2 = modeltest::startPoint(a->space, 2);
        const std::vector<double> x3 = modeltest::startPoint(a->space, 3);
        REQUIRE(x3.size() == a->space.number());
        CHECK(x3 == modeltest::clamp(a->space, x3));
        std::size_t j = 0;
        int clampedCount = 0;
        for (const modeltest::SearchCurve& k : a->space.curves)
            for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            {
                CAPTURE(k.name);
                CAPTURE(k.keys[i]);
                const double c = k.coordinate(k.start[i]);
                const double d = k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]);
                const double u = k.coordinate(k.bottom[i]);
                const double o = k.coordinate(k.top[i]);
                CHECK(x1[j] == std::clamp(c, u, o));
                CHECK(x2[j] == std::clamp(c + d, u, o));
                CHECK(x3[j] == std::clamp(c - d, u, o));
                clampedCount += x3[j] != c - d ? 1 : 0;
            }
        MESSAGE("Start point 3: " << clampedCount << " of " << j << " parameters at a limit");
    }
}

TEST_CASE("Loop Salamander 7.5.12 search space: no degeneracy at 84 with delta 0.01 cents")
{
    // A1: with δ = 0.01 cents Σ r² depends continuously on h (S163: at δ = 0 and h = 1 the degenerate
    // eigendecomposition is noisy)
    const modeltest::SearchTask a = task({84}, modeltest::searchOptions7512());
    modeltest::SearchOptions without = modeltest::searchOptions7512();
    without.deltaLowerCent = 0.0;
    const modeltest::SearchTask b = task({84}, without);
    const std::size_t jd = parameterIndex(a.space, "delta", 84);
    const std::size_t jh = parameterIndex(a.space, "h", 84);
    const std::vector<double> x = modeltest::startPoint(a.space, 1);
    const auto point = [&](double delta, double h) {
        std::vector<double> p = x;
        p[jd] = delta;
        p[jh] = h;
        return p;
    };
    const auto startTime = std::chrono::steady_clock::now();
    const std::vector<modeltest::Rated> with = modeltest::rate(a, {point(0.01, 1.0), point(0.01, 1.0 - 1e-6)});
    const std::vector<modeltest::Rated> null = modeltest::rate(b, {point(0.0, 1.0), point(0.0, 1.0 - 1e-6)});
    const auto relative = [](const std::vector<modeltest::Rated>& v) {
        const double s1 = sumOfSquares(v[0].r);
        const double s2 = sumOfSquares(v[1].r);
        return std::abs(s1 - s2) / std::max({s1, s2, 1e-300});
    };
    MESSAGE("at 84, sum r^2 at h = 1 and 1 - 1e-6: delta 0.01 cents " << sumOfSquares(with[0].r) << " / " << sumOfSquares(with[1].r) << " (relative "
                                                                     << relative(with) << "); delta 0 " << sumOfSquares(null[0].r) << " / "
                                                                     << sumOfSquares(null[1].r) << " (relative " << relative(null) << "), "
                                                                     << secondsSince(startTime) << " s");
    CHECK(relative(with) < 0.01);

    // the calculation: the distance of the eigenvalues of both planes against the threshold of the refinement in
    // `decomposeSmall` (distance > 1e-8 · ‖a‖_F, EigenDecomposition.cpp). `a` in `planeModes` (HammerTone.cpp) is the
    // 2N × 2N matrix of the course shifted by the mean angular frequency: diagonal −σ_string + i(ω − center), the
    // second plane higher by δ,
    // plus −σ_V·s·sᵀ − σ_H·w·wᵀ at the bridge. ‖a‖_F is estimated here from the eigenvalues (√Σ|λ − i·center|², equal for a
    // nearly normal matrix, otherwise a lower bound — so the factor is rather too large).
    const double relativeDelta = std::exp2(0.01 / 1200.0) - 1.0;
    lumi::core_models::hammer::HammerStrike stroke;
    stroke.key = 84;
    stroke.hz = keyFrequency(84);
    const lumi::core_models::hammer::HammerString stringIndex = modeltest::stringFrom(a.space, point(0.01, 1.0));
    double smallestFactor = std::numeric_limits<double>::infinity();
    for (const lumi::core_models::hammer::PartialModes& t : lumi::core_models::hammer::hammerPartialModes(stringIndex, stroke))
    {
        if (t.partial > 3 || t.modes.size() < 2) continue;
        double center = 0.0;
        for (const lumi::core_models::hammer::PlaneMode& m : t.modes) center += m.lambda.imag();
        center /= static_cast<double>(t.modes.size());
        double norm = 0.0;
        double distance = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < t.modes.size(); ++i)
        {
            norm += std::norm(t.modes[i].lambda - std::complex<double>(0.0, center));
            for (std::size_t j = i + 1; j < t.modes.size(); ++j) distance = std::min(distance, std::abs(t.modes[i].lambda - t.modes[j].lambda));
        }
        norm = std::sqrt(norm);
        const double factor = distance / (1e-8 * norm);
        smallestFactor = std::min(smallestFactor, factor);
        MESSAGE("Partial " << t.partial << " (" << t.hz << " Hz, " << t.modes.size() << " modes): delta 0.01 cents relative " << relativeDelta << ", also "
                           << 2.0 * std::numbers::pi * t.hz * relativeDelta << " 1/s; smallest distance of the eigenvalues " << distance << " 1/s, ||a||_F ~ "
                           << norm << " 1/s, threshold " << 1e-8 * norm << " 1/s — factor " << factor);
    }
    MESSAGE("smallest factor to the threshold " << smallestFactor << std::string(smallestFactor < 10.0 ? " (below 10: a question for the handover)" : ""));
}

TEST_CASE("Loop Salamander 7.5.12 search space: the best run per key")
{
    // two "runs" at 33 and 60: starting point 1, and starting point 2 with another fixed detune (as after A4); put
    // together, the evaluation gives per key bitwise the sum of the run from which the key comes
    const std::vector<int> keys{33, 60};
    modeltest::SearchTask a1 = task(keys, modeltest::searchOptions7512());
    modeltest::SearchTask a2 = a1;
    REQUIRE(modeltest::setFixed(a2.space, "detune", 33, 1.0));
    REQUIRE(modeltest::setFixed(a2.space, "detune", 60, 2.5));
    const std::vector<double> x1 = modeltest::startPoint(a1.space, 1);
    const std::vector<double> x2 = modeltest::startPoint(a2.space, 2);
    const modeltest::Rated b1 = modeltest::rate(a1, {x1}).front();
    const modeltest::Rated b2 = modeltest::rate(a2, {x2}).front();
    const auto sums = [](const modeltest::Rated& b) {
        std::vector<double> s;
        for (const KeySum& t : b.keys) s.push_back(t.sum);
        return s;
    };
    const std::vector<modeltest::SearchRun> runs{{a1.space, x1, sums(b1)}, {a2.space, x2, sums(b2)}};
    const auto check = [&](const modeltest::BestPerKey& best, const std::vector<std::size_t>& origin) {
        CHECK(best.origin == origin);
        modeltest::SearchTask from = a1;
        from.space = best.space;
        const modeltest::Rated bb = modeltest::rate(from, {best.x}).front();
        for (std::size_t t = 0; t < keys.size(); ++t)
        {
            CAPTURE(keys[t]);
            const modeltest::Rated& source = origin[t] == 0 ? b1 : b2;
            CHECK(bb.keys[t].sum == source.keys[t].sum);  // bitwise equal
            CHECK(*modeltest::fixedValue(best.space, "detune", keys[t]) == *modeltest::fixedValue(runs[origin[t]].space, "detune", keys[t]));
        }
    };
    // by the real sums
    std::vector<std::size_t> expected;
    for (std::size_t t = 0; t < keys.size(); ++t) expected.push_back(b2.keys[t].sum < b1.keys[t].sum ? 1 : 0);
    check(modeltest::bestPerKey(runs, keys), expected);
    // forced mix: 33 from the first, 60 from the second (the sums swapped only for the choice)
    std::vector<modeltest::SearchRun> mixed = runs;
    mixed[0].sumPerKey = {0.0, 1.0};
    mixed[1].sumPerKey = {1.0, 0.0};
    check(modeltest::bestPerKey(mixed, keys), {0, 1});
    // Tie: the earlier one
    mixed[1].sumPerKey = {0.0, 1.0};
    CHECK(modeltest::bestPerKey(mixed, keys).origin == std::vector<std::size_t>{0, 0});
    MESSAGE("Sums run 1: " << b1.keys[0].sum << " / " << b1.keys[1].sum << ", run 2: " << b2.keys[0].sum << " / " << b2.keys[1].sum);
}

TEST_CASE("Loop Salamander 7.5.12 detune: grid and golden section; distance of the beating; file")
{
    // three tasks at once: two minima (the global one at 4.37, the local one at 1.3 with 0.5), one at the edge (0), one
    // near the upper edge of a longer range (7.2 of 7.5)
    const std::vector<double> bottom{0.0, 0.0, 0.0};
    const std::vector<double> top{6.0, 6.0, 7.5};
    const std::vector<std::function<double(double)>> f{
        [](double x) { return std::min((x - 1.3) * (x - 1.3) + 0.5, 2.0 * (x - 4.37) * (x - 4.37)); },
        [](double x) { return 0.3 * x + 0.2 * std::sin(3.0 * x) * std::sin(3.0 * x); },
        [](double x) { return std::abs(x - 7.2) + 0.1 * std::cos(5.0 * x); },
    };
    std::vector<std::size_t> columnsPerCall;
    const modeltest::Target1DColumns target = [&](const std::vector<std::vector<double>>& columns) {
        columnsPerCall.push_back(columns.size());
        std::vector<std::vector<double>> g;
        for (const std::vector<double>& s : columns)
        {
            g.emplace_back();
            for (std::size_t i = 0; i < s.size(); ++i) g.back().push_back(f[i](s[i]));
        }
        return g;
    };
    int calls = 0;
    const std::vector<modeltest::Minimum1D> m = modeltest::minimize1D(bottom, top, target, 15, 0.01, 8, &calls);
    REQUIRE(m.size() == 3);
    CHECK(std::abs(m[0].x - 4.37) <= 0.01);
    CHECK(m[0].g == doctest::Approx(f[0](m[0].x)));
    CHECK(m[1].x == 0.0);
    // the third: |x − 7.2| + 0.1·cos 5x has its minimum at 7.2 ± a few hundredths; what is found is no worse
    // than any point of a fine grid around 7.2 to within 0.01
    double fineBest = 1e9;
    for (int i = -100; i <= 100; ++i) fineBest = std::min(fineBest, f[2](7.2 + 0.001 * i));
    CHECK(m[2].g <= fineBest + 0.01);
    CHECK(calls == static_cast<int>(columnsPerCall.size()));
    CHECK(columnsPerCall.front() == 15);
    CHECK(columnsPerCall[1] == 2);
    CHECK(calls <= 1 + 1 + 8 + 1);
    CHECK(m[0].evaluations == static_cast<int>(std::accumulate(columnsPerCall.begin(), columnsPerCall.end(), std::size_t{0})));
    MESSAGE("1D: " << m[0].x << " (g " << m[0].g << "), " << m[1].x << ", " << m[2].x << "; " << calls << " calls, " << m[0].evaluations
                   << " evaluations per task");

    // the distance of the beating: partial 1 in the target 2 Hz, in the model 2.2; partial 2 does not beat in the
    // target (does not count); partial 3 in the target 3 Hz, in the model none — (ln 1.1)² + (ln 3)²
    ToneStructure targetS{};
    ToneStructure modelS{};
    for (std::size_t k = 0; k < 3; ++k) targetS[k].present = modelS[k].present = true;
    targetS[0].isBeating = true;
    targetS[0].beatingHz = 2.0;
    targetS[2].isBeating = true;
    targetS[2].beatingHz = 3.0;
    modelS[0].isBeating = true;
    modelS[0].beatingHz = 2.2;
    modelS[1].isBeating = true;
    modelS[1].beatingHz = 5.0;
    CHECK(modeltest::beatingDistance(modelS, targetS) == doctest::Approx(std::log(1.1) * std::log(1.1) + std::log(3.0) * std::log(3.0)));
    CHECK(modeltest::beatsInTarget(targetS));
    CHECK_FALSE(modeltest::beatsInTarget(ToneStructure{}));

    // the file a4_<start>.txt there and back
    std::vector<modeltest::DetuneKey> keys(2);
    keys[0].key = 60;
    keys[0].isSet = true;
    keys[0].previous = 1.234567890123;
    keys[0].after = 0.5;
    keys[0].gBefore = 0.25;
    keys[0].gAfter = 0.01;
    keys[0].targetHz = {1.5, 0.0, 2.25};
    keys[0].modelAfterHz = {1.49, 0.0, 2.3};
    keys[1].key = 21;
    keys[1].reason = "eine Saite";
    const std::filesystem::path filePath = std::filesystem::temp_directory_path() / "lumiviz_test_a4_7512.txt";
    std::ofstream(filePath, std::ios::binary) << modeltest::stepText(keys);
    const std::optional<std::vector<modeltest::DetuneKey>> back = modeltest::readStep(filePath);
    std::filesystem::remove(filePath);
    REQUIRE(back.has_value());
    REQUIRE(back->size() == 2);
    CHECK((*back)[0].previous == keys[0].previous);
    CHECK((*back)[0].after == 0.5);
    CHECK((*back)[0].targetHz == keys[0].targetHz);
    CHECK((*back)[0].modelAfterHz == keys[0].modelAfterHz);
    CHECK((*back)[0].isSet);
    CHECK_FALSE((*back)[1].isSet);
    CHECK((*back)[1].reason == "eine Saite");
    CHECK((*back)[0].reason.empty());
}

TEST_CASE("Loop Salamander 7.5.12 detune: at key 60 on the tone (LUMIVIZ_75_A4)")
{
    if (qEnvironmentVariable("LUMIVIZ_75_A4") != QStringLiteral("1"))
    {
        MESSAGE("LUMIVIZ_75_A4=1 fits detune at key 60 on the tone to the beating of Salamander (about 1-2 min)");
        return;
    }
    const modeltest::SearchTask a = task({60}, modeltest::searchOptions7512());
    const std::vector<double> x = modeltest::startPoint(a.space, 1);
    const modeltest::DetuneStep st = modeltest::stepDetune(a, x);
    REQUIRE(st.keys.size() == 1);
    const modeltest::DetuneKey& d = st.keys.front();
    REQUIRE(d.isSet);
    CHECK(d.gAfter <= d.gBefore);
    CHECK(*modeltest::fixedValue(st.space, "detune", 60) == d.after);
    std::ostringstream hz;
    for (std::size_t k = 0; k < 3; ++k)
        hz << " | k" << k + 1 << ": Ziel " << d.targetHz[k] << ", Modell vorher " << d.modelBeforeHz[k] << ", nachher " << d.modelAfterHz[k];
    MESSAGE("Key 60: detune " << d.previous << " -> " << d.after << " Cent, g " << d.gBefore << " -> " << d.gAfter << hz.str() << "; " << st.callCount
                                << " calls, " << st.evaluations << " evaluations, " << st.seconds << " s");
}

TEST_CASE("Loop Salamander 7.5.12 hearing thresholds: read and apply (HW1 a; HW2 a)")
{
    const LoadedHearingThresholds g = readHearingThresholds(kHearingThresholdsFile);
    INFO(g.errorText);
    REQUIRE(g.values.has_value());
    const HearingThresholds& h = *g.values;
    CHECK(h.rows.size() == 7);
    const auto pattern = [&h](const std::string& size) { return h.findFor(size) != nullptr ? h.findFor(size)->pattern : std::string("-"); };
    CHECK(pattern("t60_spaet_2") == "t60_spaet");
    CHECK(pattern("vorwaerts_t60_3") == "vorwaerts_t60");
    CHECK(pattern("huelle_30_s") == "huelle_");
    CHECK(pattern("knick_tiefe_db_2") == "knick_tiefe_db");
    CHECK(pattern("tiefe_db_3") == "tiefe_db");
    CHECK(pattern("schwebung_db_2") == "schwebung_db");
    CHECK(pattern("schwebung_hz") == "schwebung_hz");
    CHECK(pattern("unbekannt") == "-");
    CHECK(h.findFor("t60_spaet")->scale == HearingScale::Factor);
    CHECK(h.findFor("tiefe_db_2")->scale == HearingScale::Ewert);
    CHECK(h.findFor("knick_tiefe_db")->bottom == 0.5);
    // a missing and a broken file report the error
    CHECK_FALSE(readHearingThresholds("gibt_es_nicht.txt").values.has_value());
    CHECK_FALSE(readHearingThresholds("gibt_es_nicht.txt").errorText.empty());
    {
        const std::filesystem::path filePath = std::filesystem::temp_directory_path() / "lumiviz_test_hoerschwellen_kaputt.txt";
        std::ofstream(filePath, std::ios::binary) << "# Kopf\nt60\tfaktor\tx\t0.3\tQuelle\n";
        const LoadedHearingThresholds k = readHearingThresholds(filePath);
        std::filesystem::remove(filePath);
        CHECK_FALSE(k.values.has_value());
        CHECK(k.errorText.find("line 2") != std::string::npos);
    }

    // Times at the limits 0.7923 and 1.4309 (Tolonen & Jaervelaeinen 2000, sentence 1)
    CHECK(audiblySame(h, "t60_spaet_2", 0.80, 1.0));
    CHECK_FALSE(audiblySame(h, "t60_spaet_2", 0.78, 1.0));
    CHECK(audiblySame(h, "vorwaerts_t60", 1.43, 1.0));
    CHECK_FALSE(audiblySame(h, "vorwaerts_t60", 1.44, 1.0));
    CHECK(audiblySame(h, "knick_tiefe_db_2", -10.4, -10.0));
    CHECK_FALSE(audiblySame(h, "knick_tiefe_db_2", -10.6, -10.0));
    CHECK_FALSE(audiblySame(h, "unbekannt", 1.0, 1.0));
    // Ewert: 2 dB equal up to 2.36, 6 up to 6.98, 10 up to 11.95; 0.5 against 0.8 equal (both below 0.87)
    CHECK(audiblySame(h, "schwebung_db_2", 2.36, 2.0));
    CHECK_FALSE(audiblySame(h, "schwebung_db_2", 2.37, 2.0));
    CHECK(audiblySame(h, "tiefe_db_3", 6.0, 6.98));
    CHECK_FALSE(audiblySame(h, "tiefe_db_3", 6.0, 7.0));
    CHECK(audiblySame(h, "tiefe_db", 11.94, 10.0));  // the limit lies at 11.945
    CHECK_FALSE(audiblySame(h, "tiefe_db", 11.95, 10.0));
    CHECK(audiblySame(h, "tiefe_db", 0.5, 0.8));
    CHECK_FALSE(audiblySame(h, "tiefe_db", 0.5, 0.9));
    // audibly hit: r ≤ 1 or audibly equal; missing never
    Deviation a;
    a.size = "t60_spaet_2";
    a.scale = Scale::Factor;
    a.model = 0.80;
    a.target = 1.0;
    CHECK(audiblyHit(h, a));
    a.model = 0.5;
    CHECK_FALSE(audiblyHit(h, a));
    a.hit = true;
    CHECK(audiblyHit(h, a));
    a.missing = true;
    a.hit = false;
    CHECK_FALSE(audiblyHit(h, a));
    // unique over three starting points: within τ, or audibly equal in both directions (the narrower limit, ln 0.2328)
    Deviation s1 = a, s2 = a, s3 = a;
    s1.missing = s2.missing = s3.missing = false;
    s1.tolerance = s2.tolerance = s3.tolerance = 0.03;
    s1.model = 1.0;
    s2.model = 1.2;
    s3.model = 1.26;
    CHECK(uniqueByHw2(h, {&s1, &s2, &s3}));
    s3.model = 1.27;
    CHECK_FALSE(uniqueByHw2(h, {&s1, &s2, &s3}));
    s3.model = 1.0;
    s3.missing = true;
    CHECK_FALSE(uniqueByHw2(h, {&s1, &s2, &s3}));
}

TEST_CASE("Loop Salamander 7.5.12 probe: sign test; Holm; S162 cross-checked (HW2 a; HW4 a)")
{
    CHECK(signTestP(0, 15) == doctest::Approx(6.1035e-5).epsilon(1e-4));
    CHECK(signTestP(15, 15) == doctest::Approx(6.1035e-5).epsilon(1e-4));
    CHECK(signTestP(3, 12) == doctest::Approx(0.146).epsilon(1e-3));
    CHECK(signTestP(6, 12) == 1.0);
    CHECK(signTestP(0, 0) == 1.0);
    CHECK(holm({0.01, 0.04, 0.03}) == std::vector<bool>{true, false, false});
    CHECK(holm({0.04, 0.001, 0.02}) == std::vector<bool>{true, true, true});
    CHECK(holm({0.2, 0.5}) == std::vector<bool>{false, false});

    // S162, starting point 1 (computed S164): audibly equal 164 / 456, audibly hit after HW2 a 215, ZF1 a 149;
    // systematic only t60_spaet_2 (0 of 15 too long) and t60_spaet_3 (1 of 14 — the concept says 1 of 13, computed
    // with the thresholds 75–140 % of option b of HW1; after HW1 a key 48 lies with 0.784 below 0.7923, finding S165)
    const LoadedHearingThresholds g = readHearingThresholds(kHearingThresholdsFile);
    REQUIRE(g.values.has_value());
    const std::vector<KeySum> s162 = readReport(kProbesFolder / "S162_suche" / "ergebnis_1.txt");
    REQUIRE(s162.size() == 30);
    const HearingCounts z = hearingCounts(*g.values, s162);
    CHECK(z.quantities == 456);
    CHECK(z.hit == 149);
    CHECK(z.audiblySame == 164);
    CHECK(z.audiblyHit == 215);
    double sum = 0.0;
    for (const KeySum& t : s162) sum += t.sum;
    CHECK(sum == doctest::Approx(11290.1).epsilon(1e-3));
    const std::vector<QuantityFinding> b = findSystematic(*g.values, s162);
    std::vector<std::string> systematic;
    std::ostringstream text;
    for (const QuantityFinding& f : b)
    {
        if (f.systematic) systematic.push_back(f.size);
        text << f.size << ' ' << f.tooLarge << '/' << f.notHit << " p " << f.p << (f.systematic ? " systematisch" : "") << "; ";
        if (f.size == "t60_spaet_2")
        {
            CHECK(f.tooLarge == 0);
            CHECK(f.notHit == 15);
        }
        if (f.size == "t60_spaet_3")
        {
            CHECK(f.tooLarge == 1);
            CHECK(f.notHit == 14);
        }
    }
    CHECK(systematic == std::vector<std::string>{"t60_spaet_2", "t60_spaet_3"});
    MESSAGE("S162 Start 1: " << text.str());
}

namespace
{

/// A search per key on the tone (7.5.12, A2/A3): the blocks are the keys, the groups of the finite difference the
/// curves (`detune` is fixed and has no support points).
struct ToneSearchBlocks
{
    LmResultBlocks result;
    std::vector<KeySum> keys;  ///< at the end, in the order of the task
    int evaluations = 0;             ///< Tones per layer counted as points × keys, including those of the Jacobian
    double seconds = 0.0;
};

/// Per iteration: the iteration, the state per key (λ, end, iterations, residual), the sums per key at the point after it,
/// the diagonal over all parameters (per key from its last iteration) and the duration.
using ToneObserverBlocks = std::function<void(const LmIterationBlocks&, const LmResultBlocks&, const std::vector<KeySum>&,
                                                const std::vector<double>&, double)>;

ToneSearchBlocks searchPerKey(const modeltest::SearchTask& a, const LmStartBlocks& start, const LmSettings& settings,
                             const ToneObserverBlocks& observer = {})
{
    // 34e-4 (ME3 a): the search runs via `fitting` (InstrumentMeasure) — one group per key, its parameters the
    // support points of the key; inside the same LM per block (A2/A3). Step and end per parameter are those of the search
    // (`lmSpace`: 1 % of the quantity), converted into the normalized space of `fitting`; the targets with the
    // effective tolerance like `compare` (UG1 a) — the residuals are the same numbers. To the outside everything stays
    // as it was: the same files per iteration, the same resume (`LmStartBlocks`), the same result (`LmResultBlocks`).
    ToneSearchBlocks s;
    const auto startTime = std::chrono::steady_clock::now();
    auto last = startTime;
    const LmSpace space = modeltest::lmSpace(a.space);
    std::vector<LmBlock> blocks;
    for (const int t : a.keys) blocks.push_back({modeltest::parametersOfKey(a.space, t)});
    const std::size_t nb = blocks.size();
    // per parameter (index in x) its curve and position
    std::vector<std::pair<const modeltest::SearchCurve*, std::size_t>> where;
    for (const modeltest::SearchCurve& k : a.space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i) where.push_back({&k, i});
    const std::vector<double> x0 = clampInto(space, start.x);
    std::vector<fitting::Group> groups;
    for (std::size_t b = 0; b < nb; ++b)
    {
        fitting::Group g;
        g.name = std::to_string(a.keys[b]);
        for (const std::size_t j : blocks[b].parameter)
        {
            const auto& [k, i] = where[j];
            fitting::Parameter p;
            p.name = k->name + " " + std::to_string(k->keys[i]);
            p.value = k->value(x0[j]);
            p.bottom = k->bottom[i];
            p.top = k->top[i];
            p.scale = k->log ? fitting::Scale::Log : fitting::Scale::Linear;
            p.step = p.end = space.end[j] / (space.top[j] - space.bottom[j]);
            g.parameter.push_back(std::move(p));
        }
        if (const auto z = a.targets.find(a.keys[b]); z != a.targets.end())
            for (const auto& [name, target] : z->second)
                g.targets.push_back({name, target.target.value, std::max(target.tolerance.value(), lowerLimit(target.scale, target.target.value)), target.scale});
        groups.push_back(std::move(g));
    }
    const auto xFrom = [&](std::vector<double> x, std::size_t b, const std::vector<double>& values) {
        for (std::size_t q = 0; q < values.size(); ++q)
        {
            const std::size_t j = blocks[b].parameter[q];
            x[j] = where[j].first->coordinate(values[q]);
        }
        return x;
    };
    // per key the sums of the evaluated points, by the values of their parameters (the model runs on the pool of
    // `fitting` — hence the lock)
    std::mutex lock;
    std::vector<std::map<std::vector<double>, KeySum>> remembered(nb);
    std::atomic<int> evaluations{0};
    const fitting::Model atTone = [&](std::size_t b, const std::vector<double>& values) {
        const std::vector<modeltest::Evaluation> out =
            modeltest::valuesFrom({modeltest::stringFrom(a.space, xFrom(x0, b, values))}, {a.keys[b]}, a.structures, a.targets, nullptr, 1);
        const KeySum& t = out.front().keys.front();
        std::vector<double> m;
        for (const Deviation& g : t.quantities) m.push_back(g.missing ? std::numeric_limits<double>::quiet_NaN() : g.model);
        {
            const std::lock_guard<std::mutex> l(lock);
            remembered[b][values] = t;
        }
        ++evaluations;
        return m;
    };
    LmResultBlocks status;
    status.blocks.resize(nb);
    for (std::size_t b = 0; b < nb; ++b)
    {
        status.blocks[b].lambda = start.lambda.empty() ? settings.lambdaStart : start.lambda[b];
        status.blocks[b].iterations = start.iteration.empty() ? 0 : start.iteration[b];
        status.blocks[b].end = start.end.empty() ? std::string() : start.end[b];
    }
    status.x = x0;
    status.iterations = start.index;
    std::vector<std::vector<double>> valuesNow(nb);
    for (std::size_t b = 0; b < nb; ++b)
        for (const fitting::Parameter& p : groups[b].parameter) valuesNow[b].push_back(p.value);
    std::vector<double> diagonal(a.space.number(), 0.0);

    fitting::Settings e;
    e.maxIterations = settings.maxIterations;
    e.maxAttempts = settings.maxAttempts;
    e.lambdaStart = settings.lambdaStart;
    e.lambdaFactor = settings.lambdaFactor;
    e.minEffect = settings.minEffect;
    e.resume = false;
    e.start = fitting::Start{start.index, start.lambda, start.iteration, start.end};
    e.observer = [&](const fitting::Iteration& it) {
        LmIterationBlocks li;
        li.index = it.number;
        li.evaluations = it.evaluations;
        li.blocks.resize(nb);
        std::vector<KeySum> keys;
        for (std::size_t b = 0; b < nb; ++b)
        {
            const fitting::GroupStep& gs = it.groups[b];
            valuesNow[b] = gs.values;
            status.x = xFrom(status.x, b, gs.values);
            LmBlockStep& sb = li.blocks[b];
            sb.active = gs.active;
            sb.accepted = gs.accepted;
            sb.residualBefore = gs.residualBefore;
            sb.rest = gs.rest;
            sb.lambdaBefore = gs.lambdaBefore;
            sb.lambda = gs.lambda;
            sb.attempts = gs.attempts;
            sb.discarded = gs.discarded;
            sb.end = gs.end;
            if (gs.active)
            {
                // the diagonal in the coordinate of the search: in the normalized space it is larger by the range²
                for (std::size_t q = 0; q < blocks[b].parameter.size(); ++q)
                {
                    const std::size_t j = blocks[b].parameter[q];
                    const double range = space.top[j] - space.bottom[j];
                    sb.diagonal.push_back(gs.diagonal[q] / (range * range));
                }
                for (const std::size_t q : gs.withoutEffect) sb.withoutEffect.push_back(blocks[b].parameter[q]);
            }
            {
                const std::lock_guard<std::mutex> l(lock);
                keys.push_back(remembered[b].at(gs.values));
            }
            LmBlockStatus& st = status.blocks[b];
            st.rest = keys[b].sum;
            if (!gs.active) continue;
            st.lambda = gs.lambda;
            st.end = gs.end;
            st.withoutEffect = sb.withoutEffect;
            st.diagonal = sb.diagonal;
            ++st.iterations;
        }
        li.x = status.x;
        status.iterations = it.number;
        modeltest::diagonalFromBlocks(blocks, li, diagonal);
        if (observer) observer(li, status, keys, diagonal, secondsSince(last));
        last = std::chrono::steady_clock::now();
        const std::lock_guard<std::mutex> l(lock);
        for (std::size_t b = 0; b < nb; ++b)
            for (auto i = remembered[b].begin(); i != remembered[b].end();) i = i->first == valuesNow[b] ? std::next(i) : remembered[b].erase(i);
    };
    const fitting::Report report = fitting::set(groups, atTone, e);

    s.result.x = status.x;
    s.result.blocks.resize(nb);
    for (std::size_t b = 0; b < nb; ++b)
    {
        const fitting::GroupReport& g = report.groups[b];
        s.result.x = xFrom(s.result.x, b, g.values);
        LmBlockStatus& st = s.result.blocks[b];
        st = status.blocks[b];
        st.rest = g.rest;
        st.lambda = g.lambda;
        st.end = g.end;
        s.keys.push_back(remembered[b].at(g.values));
    }
    s.result.iterations = status.iterations;
    s.result.evaluations = evaluations.load();
    s.result.atLimit = atLimitIn(space, s.result.x);
    s.evaluations = evaluations.load();
    s.seconds = secondsSince(startTime);
    return s;
}

/// The keys from `variable` ("33,60") or all 30.
std::vector<int> keysFrom(const char* variable)
{
    std::vector<int> keys = modeltest::salamanderMidi();
    if (const QString t = qEnvironmentVariable(variable); !t.isEmpty())
    {
        keys.clear();
        std::istringstream s(t.toStdString());
        std::string partText;
        while (std::getline(s, partText, ',')) keys.push_back(std::stoi(partText));
    }
    return keys;
}

std::filesystem::path file(const std::filesystem::path& folder, const std::string& name, int start)
{
    return folder / (name + "_" + std::to_string(start) + ".txt");
}

double sumG(const std::vector<modeltest::DetuneKey>& keys, bool after)
{
    double g = 0.0;
    for (const modeltest::DetuneKey& d : keys)
        if (d.isSet) g += after ? d.gAfter : d.gBefore;
    return g;
}

/// The beating after A4 and at the end per key as a table (for the result files).
std::string beatingTable(const std::vector<modeltest::DetuneKey>& afterA4, const std::vector<modeltest::DetuneKey>& atEnd)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(4) << "Taste | detune Start -> nach A4 (Cent) | g vor A4 | g nach A4 | g am Ende | Ziel Hz k1-3 | Modell am Ende Hz k1-3\n";
    for (std::size_t i = 0; i < afterA4.size(); ++i)
    {
        const modeltest::DetuneKey& d = afterA4[i];
        s << d.key << " | " << d.previous << " -> " << d.after << " | ";
        if (!d.isSet)
        {
            s << "nicht gesetzt (" << d.reason << ")\n";
            continue;
        }
        const modeltest::DetuneKey& e = i < atEnd.size() ? atEnd[i] : d;
        s << d.gBefore << " | " << d.gAfter << " | " << e.gAfter << " |";
        for (const double v : d.targetHz) s << ' ' << v;
        s << " |";
        for (const double v : e.modelAfterHz) s << ' ' << v;
        s << '\n';
    }
    return s.str();
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.12 search per block: file of the iteration and resume")
{
    // one iteration by hand at 33 and 60: the file carries λ, end and iterations per key and detune_fest; the
    // resume reads them back (old files without these lines stay readable: case "one iteration on the tone at key 60")
    modeltest::SearchTask a = task({33, 60}, modeltest::searchOptions7512());
    REQUIRE(modeltest::setFixed(a.space, "detune", 33, 0.123456789012345));
    std::vector<LmBlock> blocks;
    for (const int t : a.keys) blocks.push_back({modeltest::parametersOfKey(a.space, t)});
    CHECK(blocks[0].parameter.size() + blocks[1].parameter.size() == a.space.number());
    LmIterationBlocks it;
    it.index = 1;
    it.x = modeltest::startPoint(a.space, 2);
    it.blocks.resize(2);
    it.blocks[0].active = true;
    it.blocks[0].lambda = 1e-4;
    it.blocks[0].diagonal.assign(blocks[0].parameter.size(), 4.0);
    LmResultBlocks status;
    status.blocks.resize(2);
    status.blocks[0].lambda = 1e-4;
    status.blocks[0].iterations = 3;
    status.blocks[1].lambda = 0.1;
    status.blocks[1].iterations = 2;
    status.blocks[1].end = "Schritte klein";
    status.blocks[1].withoutEffect = {blocks[1].parameter.back()};
    std::vector<KeySum> sums(2);
    sums[0].midi = 33;
    sums[1].midi = 60;
    std::vector<double> diagonal(a.space.number(), 0.0);
    modeltest::diagonalFromBlocks(blocks, it, diagonal);
    CHECK(diagonal[blocks[0].parameter.front()] == 4.0);
    CHECK(diagonal[blocks[1].parameter.front()] == 0.0);
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "lumiviz_test_suche_7512";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    REQUIRE(modeltest::writeIterationBlocks(folder, 2, it, status, a, sums, diagonal, 1.5));
    const std::optional<modeltest::LastIteration> l = modeltest::readLastIteration(folder, 2);
    REQUIRE(l.has_value());
    CHECK(l->number == 1);
    CHECK(l->x == it.x);
    CHECK(l->lambdaPerKey == std::vector<double>{1e-4, 0.1});
    CHECK(l->endPerKey == std::vector<std::string>{"", "Schritte klein"});
    CHECK(l->iterationsPerKey == std::vector<int>{3, 2});
    CHECK(l->end.empty());
    modeltest::SearchSpace r = task({33, 60}, modeltest::searchOptions7512()).space;
    REQUIRE(modeltest::setDetuneFrom(modeltest::iterationFile(folder, 2, 1), r));
    CHECK(*modeltest::fixedValue(r, "detune", 33) == 0.123456789012345);
    CHECK(modeltest::readX(modeltest::iterationFile(folder, 2, 1)) == it.x);
    std::ifstream in(modeltest::iterationFile(folder, 2, 1));
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(text.find("## Ohne Wirkung (A3, kein Schritt)\n1: h 60;") != std::string::npos);
    in.close();
    std::filesystem::remove_all(folder);
}

TEST_CASE("Loop Salamander 7.5.12 search per key (LUMIVIZ_75_SEARCH2)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_SEARCH2");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_SEARCH2=<folder> searches per key (A1-A5) at all 30 keys (LUMIVIZ_75_SEARCH2_KEYS=33,60) from start point 1, 2 and 3 "
                "(LUMIVIZ_75_SEARCH2_START=1|2|3 only one); runs for hours");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    std::filesystem::create_directories(folder);
    // the ways of A4 (S165): "fest" as built, "aus" (detune free in the search; also LUMIVIZ_75_SEARCH2_WITHOUT_A4=1),
    // "start" (A4 gives only the start of detune, free in the search), "gemeinsam" (detune and δ fitted together, then
    // both fixed); LUMIVIZ_75_SEARCH2_DELTA_START=unten lets δ start at the lower limit
    std::string path = qEnvironmentVariable("LUMIVIZ_75_SEARCH2_A4", QStringLiteral("fest")).toStdString();
    if (qEnvironmentVariable("LUMIVIZ_75_SEARCH2_WITHOUT_A4") == QStringLiteral("1")) path = "aus";
    REQUIRE((path == "fest" || path == "aus" || path == "start" || path == "gemeinsam"));
    modeltest::SearchOptions options = modeltest::searchOptions7512();
    options.detuneFixed = path == "fest" || path == "gemeinsam";
    options.deltaFixed = path == "gemeinsam";
    options.deltaStartLower = qEnvironmentVariable("LUMIVIZ_75_SEARCH2_DELTA_START") == QStringLiteral("unten");
    const modeltest::SearchTask basis = task(keysFrom("LUMIVIZ_75_SEARCH2_KEYS"), options);
    modeltest::SearchOptions stepOptions = options;
    stepOptions.detuneFixed = true;
    const modeltest::SearchTask stepBase = task(basis.keys, stepOptions);
    std::vector<int> starts{1, 2, 3};
    if (const QString only = qEnvironmentVariable("LUMIVIZ_75_SEARCH2_START"); !only.isEmpty()) starts = {only.toInt()};
    const LoadedHearingThresholds thresholds = readHearingThresholds(kHearingThresholdsFile);
    INFO(thresholds.errorText);
    REQUIRE(thresholds.values.has_value());
    const auto progress = [&folder](const std::string& row) {
        std::ofstream out(folder / "fortschritt.txt", std::ios::binary | std::ios::app);
        out << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << '\t' << row << '\n';
    };
    LmSettings settings;
    // 34e-4: LUMIVIZ_75_SEARCH2_ITERATIONS=<n> limits the iterations (the probe before/after for the move to `fitting`)
    if (const QString n = qEnvironmentVariable("LUMIVIZ_75_SEARCH2_ITERATIONS"); !n.isEmpty()) settings.maxIterations = n.toInt();

    // announce the duration: one evaluation of all keys measured; per iteration the groups and about two attempts, at most
    // 20 iterations; A4 about 28 evaluations (grid with start 16, golden section 2 + 8, middle, report)
    int groups = 0;
    for (const auto& g : modeltest::groupsPerCurve(basis.space)) groups += g.empty() ? 0 : 1;
    {
        double seconds = 0.0;
        (void)modeltest::rate(basis, {modeltest::startPoint(basis.space, 1)}, &seconds);
        const double estimate = seconds * ((groups + 2.0) * settings.maxIterations + 28.0) * static_cast<double>(starts.size());
        progress("Start 7.5.12, " + std::string(compilerName()) + ", " + std::to_string(modeltest::poolThreads()) + " Threads, " +
                    std::to_string(basis.keys.size()) + " Tasten, " + std::to_string(basis.space.number()) + " Parameter in " + std::to_string(groups) +
                    " Gruppen; eine Auswertung " + number(seconds, 1) + " s, geschaetzt hoechstens " + number(estimate / 3600.0, 2) + " h");
        MESSAGE("One evaluation " << seconds << " s; the search takes at most about " << estimate / 3600.0 << " h");
    }

    for (const int start : starts)
    {
        const auto startTime = std::chrono::steady_clock::now();
        const std::string s = std::to_string(start);
        const std::optional<modeltest::LastIteration> last = modeltest::readLastIteration(folder, start);
        if (last && !last->end.empty() && std::filesystem::exists(file(folder, "ergebnis", start)))
        {
            progress("Start point " + s + " schon fertig");
            continue;
        }
        modeltest::SearchTask a = basis;
        // the stage computes in the space with fixed detune (with the way "start" only for the stage), at the starting
        // point there
        const modeltest::SearchTask& velocityLevel = path == "start" ? stepBase : basis;
        const std::vector<double> xStep = modeltest::startPoint(velocityLevel.space, start);

        // A4: detune (with the way "gemeinsam" together with δ) per key to the beating (from the file when resuming)
        std::vector<modeltest::DetuneKey> a4;
        if (const auto loaded = modeltest::readStep(file(folder, "a4", start)); loaded)
        {
            a4 = *loaded;
            progress("Start point " + s + ": A4 aus " + file(folder, "a4", start).filename().string());
        }
        else
        {
            const modeltest::DetuneStep st = path == "gemeinsam" ? modeltest::stepDetuneDelta(velocityLevel, xStep) : modeltest::stepDetune(velocityLevel, xStep);
            a4 = st.keys;
            std::ofstream out(file(folder, "a4", start), std::ios::binary);
            out << "# A4 (7.5.12, Weg " << path << "): detune je Taste an die Schwebung von Salamander, Startpunkt " << start << ", " << st.callCount
                << " calls, " << st.evaluations << " Auswertungen (Saite x Taste), " << number(st.seconds, 0) << " s\n"
                << modeltest::stepText(a4);
            REQUIRE(static_cast<bool>(out));
            int isSet = 0;
            for (const modeltest::DetuneKey& d : a4) isSet += d.isSet ? 1 : 0;
            progress("Start point " + s + ": A4 (" + path + ") an " + std::to_string(isSet) + " Tasten, Summe g " + number(sumG(a4, false), 4) + " -> " +
                        number(sumG(a4, true), 4) + ", " + number(st.seconds, 0) + " s");
        }
        a.space = path == "start" ? modeltest::spaceWithStartFromStep(a.space, a4) : modeltest::spaceAfterStep(a.space, a4);
        const std::vector<double> x0 = modeltest::startPoint(a.space, start);

        // A2/A3: Levenberg-Marquardt per key
        LmStartBlocks lmStart(x0);
        if (last)
        {
            lmStart.x = last->x;
            lmStart.index = last->number;
            lmStart.lambda = last->lambdaPerKey;
            lmStart.end = last->endPerKey;
            lmStart.iteration = last->iterationsPerKey;
            REQUIRE(lmStart.lambda.size() == a.keys.size());
            progress("Start point " + s + " nimmt Iteration " + std::to_string(last->number) + " auf");
        }
        const ToneSearchBlocks t =
            searchPerKey(a, lmStart, settings,
                         [&](const LmIterationBlocks& it, const LmResultBlocks& status, const std::vector<KeySum>& keys,
                             const std::vector<double>& diagonal, double duration) {
                             REQUIRE(modeltest::writeIterationBlocks(folder, start, it, status, a, keys, diagonal, duration));
                             const Total g = total(keys);
                             int active = 0, accepted = 0, without = 0;
                             double previous = 0.0;
                             for (std::size_t b = 0; b < it.blocks.size(); ++b)
                             {
                                 active += it.blocks[b].active ? 1 : 0;
                                 accepted += it.blocks[b].accepted ? 1 : 0;
                                 without += static_cast<int>(status.blocks[b].withoutEffect.size());
                                 previous += it.blocks[b].active ? it.blocks[b].residualBefore : keys[b].sum;
                             }
                             progress("Start point " + s + " Iteration " + std::to_string(it.index) + ": Rest " + number(previous, 1) + " -> " +
                                         number(g.sum, 1) + ", aktive Tasten " + std::to_string(active) + " / " + std::to_string(it.blocks.size()) +
                                         ", angenommen " + std::to_string(accepted) + ", hit " + std::to_string(g.hit) + " / " +
                                         std::to_string(g.quantities) + ", ohne Wirkung " + std::to_string(without) + ", " + std::to_string(it.evaluations) +
                                         " evaluations, " + number(duration, 0) + " s");
                         });

        // the beating at the end (only a report) and the result
        const std::vector<modeltest::DetuneKey> atEnd = modeltest::beatingAt(a, t.result.x, a4);
        std::ofstream(file(folder, "a4_ende", start), std::ios::binary)
            << "# g am Ende der Suche 7.5.12, Startpunkt " << start << " (g_nachher = am Ende)\n" << modeltest::stepText(atEnd);
        std::map<std::string, int> ends;
        std::vector<std::size_t> without;
        for (const LmBlockStatus& b : t.result.blocks)
        {
            ++ends[b.end];
            without.insert(without.end(), b.withoutEffect.begin(), b.withoutEffect.end());
        }
        std::sort(without.begin(), without.end());
        std::ostringstream endsText;
        for (const auto& [end, n] : ends) endsText << (endsText.tellp() > 0 ? ", " : "") << end << ' ' << n;
        const Total g = total(t.keys);
        std::ofstream out(file(folder, "ergebnis", start), std::ios::binary);
        out << "# Ergebnis der Suche 7.5.12 (V2 a: A1-A5, A4-Weg " << path << (options.deltaStartLower ? ", delta startet unten" : "") << "), Startpunkt "
            << start << ", " << compilerName() << ", " << t.result.iterations
            << " iterations, " << t.evaluations << " Auswertungen (Punkt x Taste) in diesem Lauf, " << number(secondsSince(startTime), 0)
            << " s; Enden: " << endsText.str() << "\nrest\t" << g.sum << "\ngetroffen\t" << g.hit << " / " << g.quantities
            << "\nhoerbar_getroffen\t" << hearingCounts(*thresholds.values, t.keys).audiblyHit << " / " << g.quantities << "\nan der Grenze\t"
            << modeltest::limitText(a.space, modeltest::lmSpace(a.space), t.result.x) << "\nohne_wirkung\t" << modeltest::withoutEffectText(a.space, without)
            << "\ng_nach_a4\t" << sumG(a4, true) << "\ng_am_ende\t" << sumG(atEnd, true) << '\n'
            << modeltest::optionsLine(options) << '\n' << modeltest::detuneLine(a.space) << '\n' << modeltest::fixedLine(a.space, "delta") << "\nx"
            << std::setprecision(17);
        for (const double v : t.result.x) out << '\t' << v;
        out << std::setprecision(6) << "\n\n## Je Taste: Iterationen, lambda, Ende, Stuetzpunkte ohne Wirkung\n";
        for (std::size_t b = 0; b < t.result.blocks.size(); ++b)
        {
            const LmBlockStatus& st = t.result.blocks[b];
            out << a.keys[b] << '\t' << st.iterations << '\t' << st.lambda << '\t' << st.end << '\t' << modeltest::withoutEffectText(a.space, st.withoutEffect)
                << '\n';
        }
        out << "\n## Schwebung nach A4 und am Ende\n" << beatingTable(a4, atEnd) << "\n## Kurven (wie baueVorgabe, direkt einsetzbar)\n"
            << modeltest::curveText(a.space, t.result.x) << "\n## Je Taste und Groesse\n" << formatReport(t.keys, true);
        REQUIRE(static_cast<bool>(out));
        progress("Start point " + s + " fertig: Rest " + number(g.sum, 1) + ", hit " + std::to_string(g.hit) + " / " +
                    std::to_string(g.quantities) + ", Enden " + endsText.str() + ", " + number(secondsSince(startTime), 0) + " s");
        MESSAGE("Start point " << start << ": Rest " << g.sum << ", hit " << g.hit << " / " << g.quantities << ", " << endsText.str() << ", "
                              << secondsSince(startTime) << " s");
    }

    // after all requested starting points: the best per key over all finished ones (A5), comparison and summary
    for (const int start : starts)
        if (!std::filesystem::exists(file(folder, "ergebnis", start)))
        {
            MESSAGE("Start point " << start << " not done — no best point");
            return;
        }
    std::vector<int> done;
    std::vector<modeltest::SearchRun> runs;
    std::vector<std::vector<KeySum>> reportsPerStart;
    for (const int start : {1, 2, 3})
    {
        if (!std::filesystem::exists(file(folder, "ergebnis", start))) continue;
        modeltest::SearchRun l;
        l.space = basis.space;
        REQUIRE(modeltest::setDetuneFrom(file(folder, "ergebnis", start), l.space));
        (void)modeltest::setFixedFrom(file(folder, "ergebnis", start), l.space, "delta");
        l.x = modeltest::readX(file(folder, "ergebnis", start));
        REQUIRE(l.x.size() == basis.space.number());
        std::vector<KeySum> b = readReport(file(folder, "ergebnis", start));
        REQUIRE(b.size() == basis.keys.size());
        for (const KeySum& ts : b) l.sumPerKey.push_back(ts.sum);
        done.push_back(start);
        runs.push_back(std::move(l));
        reportsPerStart.push_back(std::move(b));
    }
    const modeltest::BestPerKey best = modeltest::bestPerKey(runs, basis.keys);
    modeltest::SearchTask from = basis;
    from.space = best.space;
    const modeltest::Rated bb = modeltest::rate(from, {best.x}).front();
    {
        const Total g = total(bb.keys);
        std::ofstream out(folder / "ergebnis_bester.txt", std::ios::binary);
        out << "# Der beste Startpunkt je Taste (7.5.12, A5) aus den Startpunkten";
        for (const int f : done) out << ' ' << f;
        out << ", " << compilerName() << "\nrest\t" << g.sum << "\ngetroffen\t" << g.hit << " / " << g.quantities << "\nhoerbar_getroffen\t"
            << hearingCounts(*thresholds.values, bb.keys).audiblyHit << " / " << g.quantities << "\nan der Grenze\t"
            << modeltest::limitText(best.space, modeltest::lmSpace(best.space), best.x) << "\nherkunft";
        double deviation = 0.0;
        for (std::size_t t = 0; t < basis.keys.size(); ++t)
        {
            out << '\t' << basis.keys[t] << '=' << done[best.origin[t]];
            deviation = std::max(deviation, std::abs(bb.keys[t].sum - runs[best.origin[t]].sumPerKey[t]));
        }
        // the sums of the source are in the result file to three digits
        out << "\nabweichung_zur_quelle\t" << deviation << '\n' << modeltest::optionsLine(options) << '\n' << modeltest::detuneLine(best.space) << '\n'
            << modeltest::fixedLine(best.space, "delta") << "\nx" << std::setprecision(17);
        for (const double v : best.x) out << '\t' << v;
        out << std::setprecision(6) << "\n\n## Kurven (wie baueVorgabe, direkt einsetzbar)\n" << modeltest::curveText(best.space, best.x)
            << "\n## Je Taste und Groesse\n" << formatReport(bb.keys, true);
        REQUIRE(static_cast<bool>(out));
        CHECK(deviation < 1e-3);
    }

    // the comparison of the starting points per quantity (HW2 a) and per support point
    int unique = 0, allQuantities = 0, keysUnique = 0;
    if (done.size() >= 2)
    {
        std::ostringstream v;
        v << std::setprecision(4) << "# Vergleich der Startpunkte";
        for (const int f : done) v << ' ' << f;
        v << " (7.5.12, HW2 a: eindeutig bei einem Abstand <= max(tau, S), in beide Richtungen)\n"
          << "## Je Taste und Groesse: Taste, Groesse, Skala, Ziel, Toleranz, je Startpunkt Modell / r / getroffen, groesster Abstand in der Skala, "
             "in Toleranzen, eindeutig\n";
        for (std::size_t t = 0; t < basis.keys.size(); ++t)
        {
            bool all = true;
            for (std::size_t g = 0; g < reportsPerStart[0][t].quantities.size(); ++g)
            {
                std::vector<const Deviation*> per;
                for (const auto& b : reportsPerStart) per.push_back(&b[t].quantities[g]);
                const Deviation& a0 = *per.front();
                v << basis.keys[t] << '\t' << a0.size << '\t' << scaleName(a0.scale) << '\t' << a0.target << '\t' << a0.tolerance;
                double tiny = 0.0, large = 0.0;
                bool missing = false;
                for (std::size_t i = 0; i < per.size(); ++i)
                {
                    v << '\t' << (per[i]->missing ? std::string("-") : number(per[i]->model, 4)) << " / " << number(per[i]->ratio, 2) << (per[i]->hit ? " / ja" : " / -");
                    missing = missing || per[i]->missing;
                    tiny = i == 0 ? per[i]->model : std::min(tiny, per[i]->model);
                    large = i == 0 ? per[i]->model : std::max(large, per[i]->model);
                }
                const bool ja = uniqueByHw2(*thresholds.values, per);
                if (missing)
                    v << "\tfehlt\t-";
                else
                {
                    const double d = a0.scale == Scale::Factor ? std::log(large / tiny) : large - tiny;
                    v << '\t' << d << '\t' << (a0.tolerance > 0.0 ? d / a0.tolerance : 0.0);
                }
                v << (ja ? "\teindeutig" : "\t-") << '\n';
                unique += ja ? 1 : 0;
                ++allQuantities;
                all = all && ja;
            }
            keysUnique += all ? 1 : 0;
        }
        v << "\n## Je Stuetzpunkt: Kurve, Taste, Wert je Startpunkt, groesster Abstand (log: %, linear: % des Bereichs)\n";
        std::size_t j = 0;
        for (const modeltest::SearchCurve& k : basis.space.curves)
            for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            {
                double tiny = runs[0].x[j], large = runs[0].x[j];
                v << k.name << '\t' << k.keys[i];
                for (const modeltest::SearchRun& l : runs)
                {
                    v << '\t' << k.value(l.x[j]);
                    tiny = std::min(tiny, l.x[j]);
                    large = std::max(large, l.x[j]);
                }
                v << '\t' << (k.log ? 100.0 * (std::exp(large - tiny) - 1.0) : 100.0 * (large - tiny) / (k.top[i] - k.bottom[i])) << '\n';
            }
        v << "\n## detune je Taste (fest nach A4) je Startpunkt\n";
        for (const int t : basis.keys)
        {
            v << t;
            for (const modeltest::SearchRun& l : runs) v << '\t' << modeltest::fixedValue(l.space, "detune", t).value_or(0.0);
            v << '\n';
        }
        v << "\neindeutig nach HW2 a: " << unique << " / " << allQuantities << " Groessen, Tasten mit allen Groessen eindeutig " << keysUnique << " / "
          << basis.keys.size() << '\n';
        std::ofstream(folder / "vergleich.txt", std::ios::binary) << v.str();
    }

    // the summary
    std::ostringstream k;
    k << std::fixed << std::setprecision(1) << "# Suche 7.5.12 (V2 a) — Kurzfassung, " << basis.keys.size() << " Tasten\n";
    for (std::size_t i = 0; i < done.size(); ++i)
    {
        const std::optional<modeltest::LastIteration> l = modeltest::readLastIteration(folder, done[i]);
        std::map<std::string, int> ends;
        if (l)
            for (const std::string& e : l->endPerKey) ++ends[e.empty() ? "aktiv" : e];
        const HearingCounts z = hearingCounts(*thresholds.values, reportsPerStart[i]);
        double rest = 0.0;
        for (const KeySum& t : reportsPerStart[i]) rest += t.sum;
        const auto a4 = modeltest::readStep(file(folder, "a4", done[i]));
        const auto end = modeltest::readStep(file(folder, "a4_ende", done[i]));
        const modeltest::SearchSpace& space = runs[i].space;
        k << "Start point " << done[i] << ": Rest " << rest << ", getroffen (ZF1 a) " << z.hit << " / " << z.quantities << ", hoerbar getroffen (HW2 a) "
          << z.audiblyHit << ", " << (l ? l->number : 0) << " Iterationen, Enden";
        for (const auto& [e, n] : ends) k << ' ' << e << ' ' << n << ';';
        k << " an der Grenze " << atLimitIn(modeltest::lmSpace(space), runs[i].x).size() << ", g nach A4 " << std::setprecision(3)
          << (a4 ? sumG(*a4, true) : 0.0) << ", g am Ende " << (end ? sumG(*end, true) : 0.0) << std::setprecision(1) << '\n';
    }
    {
        const Total g = total(bb.keys);
        k << "bester je Taste: Rest " << g.sum << ", getroffen (ZF1 a) " << g.hit << " / " << g.quantities << ", hoerbar getroffen (HW2 a) "
          << hearingCounts(*thresholds.values, bb.keys).audiblyHit << ", herkunft";
        for (std::size_t t = 0; t < basis.keys.size(); ++t) k << ' ' << basis.keys[t] << '=' << done[best.origin[t]];
        k << '\n';
    }
    if (done.size() >= 2) k << "eindeutig nach HW2 a: " << unique << " / " << allQuantities << ", Tasten ganz eindeutig " << keysUnique << '\n';
    // Support points without effect per starting point are in ergebnis_<start>.txt (line ohne_wirkung)
    std::ofstream(folder / "kurzfassung.txt", std::ios::binary) << k.str();
    MESSAGE(k.str());
}

namespace
{

/// Per key from `schnitt.txt`: whether each of its parameters without `detune` is smooth (ZF8 a (2), HW3 a); `detune`,
/// where it is cut (A4 ways with free detune, S165), as a line of its own. Empty without the file.
struct SmoothKey
{
    bool smooth = true;        ///< all parameters without detune
    bool withDetune = false;   ///< detune cut
    bool detuneSmooth = false;
};

std::map<int, SmoothKey> smoothPerKey(const std::filesystem::path& filePath)
{
    std::map<int, SmoothKey> smooth;
    std::ifstream in(filePath, std::ios::binary);
    std::string row;
    int key = 0;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.rfind("## Taste ", 0) == 0)
        {
            key = std::stoi(row.substr(9));
            smooth[key] = SmoothKey{};
            continue;
        }
        if (key == 0 || row.find("glatt") == std::string::npos) continue;
        const bool rejected = row.find("| NICHT glatt") != std::string::npos;
        if (row.rfind("detune\t", 0) == 0)
        {
            smooth[key].withDetune = true;
            smooth[key].detuneSmooth = !rejected;
        }
        else if (rejected)
            smooth[key].smooth = false;
    }
    return smooth;
}

/// Not reachable after ZF1 a (HW3 a (3)): a support point of the key ends at a sourced limit — reading S165:
/// sourced are the limits with a source, that is `highDecay` (Bensa band, bottom and top) and `delta` at the top (8
/// cents, Tan, Mori); the lower limit 0.01 cents of δ is numerical, the other limits are without a source.
std::string occupiedLimit(const modeltest::SearchSpace& space, const std::vector<double>& x, int key)
{
    std::size_t j = 0;
    for (const modeltest::SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
        {
            if (k.keys[i] != key) continue;
            const double u = k.coordinate(k.bottom[i]);
            const double o = k.coordinate(k.top[i]);
            if (k.name == "highDecay" && (x[j] <= u || x[j] >= o)) return k.name + (x[j] <= u ? " unten" : " oben");
            if (k.name == "delta" && x[j] >= o) return "delta oben";
        }
    return {};
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.12 beating at the result (LUMIVIZ_75_G_AM)")
{
    // S165, A4 ways: measure g (distance of the beating frequency, BeatingStep.hpp) on a result — also where A4
    // set nothing (way "aus"); at the keys with a course from two strings on and beating in the target
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_G_AM");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_G_AM=<ergebnis_*.txt> measures g per key at the point of the file and writes g_am_<name>.txt beside it (about 15 s)");
        return;
    }
    const std::filesystem::path filePath = variable.toStdU16String();
    std::vector<int> keys;
    for (const KeySum& t : readReport(filePath)) keys.push_back(t.midi);
    modeltest::SearchTask a = task(keys, modeltest::readSearchOptions(filePath).value_or(modeltest::searchOptions7512()));
    REQUIRE(modeltest::setDetuneFrom(filePath, a.space));
    (void)modeltest::setFixedFrom(filePath, a.space, "delta");
    const std::vector<double> x = modeltest::readX(filePath);
    REQUIRE(x.size() == a.space.number());
    std::vector<modeltest::DetuneKey> list;
    for (const int t : keys)
    {
        modeltest::DetuneKey d;
        d.key = t;
        const auto z = a.structures.find(t);
        d.isSet = lumi::core_models::hammer::courseAt(a.space.basis, t) >= 2 && z != a.structures.end() && modeltest::beatsInTarget(z->second);
        if (z != a.structures.end()) d.targetHz = modeltest::beatingHz(z->second);
        list.push_back(d);
    }
    const std::vector<modeltest::DetuneKey> at = modeltest::beatingAt(a, x, list);
    std::ofstream out(filePath.parent_path() / ("g_am_" + filePath.stem().string() + ".txt"), std::ios::binary);
    out << "# g am Punkt von " << filePath.filename().string() << " (g_nachher), S165\n" << modeltest::stepText(at);
    REQUIRE(static_cast<bool>(out));
    MESSAGE("Sum g " << sumG(at, true));
}

TEST_CASE("Loop Salamander 31i keys in between (LUMIVIZ_31I_BETWEEN)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_31I_BETWEEN");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_BETWEEN=<ergebnis_*.txt> measures the keys between the support points (interpolated) against Salamander (about 2 min)");
        return;
    }
    const std::filesystem::path filePath = variable.toStdU16String();
    std::vector<int> keys;
    for (const KeySum& t : readReport(filePath)) keys.push_back(t.midi);
    REQUIRE(keys.size() >= 3);
    modeltest::SearchTask a = task(keys, modeltest::readSearchOptions(filePath).value_or(modeltest::searchOptions7512()));
    REQUIRE(modeltest::setDetuneFrom(filePath, a.space));
    (void)modeltest::setFixedFrom(filePath, a.space, "delta");
    const std::vector<double> x = modeltest::readX(filePath);
    REQUIRE(x.size() == a.space.number());

    // per string: with all points, without the even, without the odd support keys (in the curves of the search)
    using lumi::core_models::hammer::HammerString;
    const auto without = [&](HammerString s, std::size_t rest) {
        for (const modeltest::SearchCurve& k : a.space.curves)
            std::erase_if((s.*k.field).points, [&](const lumi::core_models::NoteValue& p) {
                const auto it = std::find(keys.begin(), keys.end(), p.note);
                const auto i = static_cast<std::size_t>(it - keys.begin());
                return it != keys.end() && i > 0 && i + 1 < keys.size() && i % 2 == rest;
            });
        return s;
    };
    const HammerString fresh = modeltest::stringFrom(a.space, x);
    const HammerString& today = lumi::core_models::hammer::defaultHammerString();
    const std::vector<modeltest::Evaluation> w =
        modeltest::valuesFrom({today, fresh, without(today, 0), without(today, 1), without(fresh, 0), without(fresh, 1)}, keys, a.structures, a.targets);
    const LoadedHearingThresholds thresholds = readHearingThresholds(kHearingThresholdsFile);
    REQUIRE(thresholds.values.has_value());
    const auto audible = [&](const KeySum& t) {
        return static_cast<int>(std::count_if(t.quantities.begin(), t.quantities.end(), [&](const Deviation& g) { return audiblyHit(*thresholds.values, g); }));
    };
    std::ostringstream s;
    s << std::fixed << std::setprecision(0) << "# Zwischentasten (31i-1, FW1 a): " << filePath.filename().string()
      << "\n# je Taste Summe r^2 und hoerbar getroffen; interpoliert = der Stuetzpunkt der Taste fehlt, die Nachbarn liegen sechs Halbtoene auseinander\n"
      << "Taste | Groessen | heute | neu | heute interpoliert | neu interpoliert\n";
    double sum[4] = {};
    int hits[4] = {};
    int all = 0, worse = 0;
    for (std::size_t i = 1; i + 1 < keys.size(); ++i)
    {
        const KeySum* t[4] = {&w[0].keys[i], &w[1].keys[i], &w[2 + i % 2].keys[i], &w[4 + i % 2].keys[i]};
        s << keys[i] << " | " << t[0]->quantities.size();
        for (int f = 0; f < 4; ++f)
        {
            s << " | " << t[f]->sum << " (" << audible(*t[f]) << ")";
            sum[f] += t[f]->sum;
            hits[f] += audible(*t[f]);
        }
        all += static_cast<int>(t[0]->quantities.size());
        const bool bad = t[3]->sum > t[2]->sum;
        worse += bad ? 1 : 0;
        s << (bad ? " | schlechter als heute interpoliert\n" : "\n");
    }
    s << "Summe | " << all;
    for (int f = 0; f < 4; ++f) s << " | " << sum[f] << " (" << hits[f] << ")";
    s << "\nneu interpoliert schlechter als heute interpoliert: " << worse << " of " << keys.size() - 2 << " Tasten\n";
    std::ofstream out(filePath.parent_path() / "zwischentasten.txt", std::ios::binary);
    out << s.str();
    REQUIRE(static_cast<bool>(out));
    MESSAGE(s.str());
}

TEST_CASE("Loop Salamander 7.5.12 probe (LUMIVIZ_75_PROBE12)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_PROBE12");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_PROBE12=<search folder> judges after HW3 a over a finished search 7.5.12 (ergebnis_*.txt, schnitt.txt) and writes "
                "probe.txt (about 15 s for the null probe of the default)");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    const LoadedHearingThresholds thresholds = readHearingThresholds(kHearingThresholdsFile);
    INFO(thresholds.errorText);
    REQUIRE(thresholds.values.has_value());
    const HearingThresholds& h = *thresholds.values;
    REQUIRE(std::filesystem::exists(folder / "ergebnis_bester.txt"));
    std::vector<int> done;
    std::vector<std::vector<KeySum>> perStart;
    for (const int start : {1, 2, 3})
        if (std::filesystem::exists(file(folder, "ergebnis", start)))
        {
            done.push_back(start);
            perStart.push_back(readReport(file(folder, "ergebnis", start)));
        }
    const std::vector<KeySum> best = readReport(folder / "ergebnis_bester.txt");
    REQUIRE_FALSE(best.empty());
    std::vector<int> keys;
    for (const KeySum& t : best) keys.push_back(t.midi);
    modeltest::SearchTask a =
        task(keys, modeltest::readSearchOptions(folder / "ergebnis_bester.txt").value_or(modeltest::searchOptions7512()));
    REQUIRE(modeltest::setDetuneFrom(folder / "ergebnis_bester.txt", a.space));
    (void)modeltest::setFixedFrom(folder / "ergebnis_bester.txt", a.space, "delta");
    const std::vector<double> xBest = modeltest::readX(folder / "ergebnis_bester.txt");
    REQUIRE(xBest.size() == a.space.number());

    // the null test of the default at the same keys
    double seconds = 0.0;
    const std::vector<modeltest::Evaluation> null =
        modeltest::valuesFrom({lumi::core_models::hammer::defaultHammerString()}, keys, a.structures, a.targets, &seconds);
    const HearingCounts zDefault = hearingCounts(h, null.front().keys);
    const HearingCounts zBest = hearingCounts(h, best);

    std::ostringstream b;
    b << std::fixed << std::setprecision(3) << "# Probe 7.5.12 nach HW3 a (Spielweisen_Konzept §4.1), " << compilerName() << ", "
      << QDateTime::currentDateTime().toString(Qt::ISODate).toStdString() << "\n# Suchordner " << folder.string() << ", Startpunkte";
    for (const int f : done) b << ' ' << f;
    b << ", " << keys.size() << " Tasten; Nullprobe der Vorgabe " << number(seconds, 0) << " s\n\n";

    // (2) smoothness at the probe keys
    const std::vector<int> probe{33, 48, 60, 66, 81, 84};
    const std::map<int, SmoothKey> smooth = smoothPerKey(folder / "schnitt.txt");
    int smoothKeys = 0, smoothChecked = 0, detuneCut = 0, detuneSmooth = 0;
    for (const int t : probe)
        if (const auto it = smooth.find(t); it != smooth.end())
        {
            ++smoothChecked;
            smoothKeys += it->second.smooth ? 1 : 0;
            detuneCut += it->second.withDetune ? 1 : 0;
            detuneSmooth += it->second.withDetune && it->second.detuneSmooth ? 1 : 0;
        }
    const bool two = smoothChecked == 6 && smoothKeys >= 5;
    b << "(2) Glaette (alle Parameter einer Taste glatt, ohne detune): ";
    if (smooth.empty())
        b << "nicht geprueft — schnitt.txt fehlt (LUMIVIZ_75_SECTION mit LUMIVIZ_75_SECTION_X=ergebnis_bester.txt)\n";
    else
    {
        b << smoothKeys << " / " << smoothChecked << " Probetasten glatt —";
        for (const int t : probe)
            if (smooth.count(t)) b << ' ' << t << (smooth.at(t).smooth ? " glatt" : " nicht");
        b << (two ? " — erfuellt (>= 5 / 6)\n" : " — verfehlt\n");
        if (detuneCut > 0)
        {
            b << "    detune (frei, eigene Zeile): glatt an " << detuneSmooth << " / " << detuneCut << " —";
            for (const int t : probe)
                if (smooth.count(t) && smooth.at(t).withDetune) b << ' ' << t << (smooth.at(t).detuneSmooth ? " glatt" : " nicht");
            b << '\n';
        }
    }

    // (3) unique after HW2 a at the probe keys over the starting points
    int unique = 0, counted = 0;
    std::ostringstream excluded;
    for (const int t : probe)
    {
        const auto pos = std::find(keys.begin(), keys.end(), t);
        if (pos == keys.end()) continue;
        const auto ti = static_cast<std::size_t>(pos - keys.begin());
        if (const std::string limit = occupiedLimit(a.space, xBest, t); !limit.empty())
        {
            excluded << ' ' << t << " (" << limit << ")";
            continue;
        }
        for (std::size_t g = 0; g < best[ti].quantities.size(); ++g)
        {
            std::vector<const Deviation*> per;
            for (const auto& s : perStart) per.push_back(&s[ti].quantities[g]);
            unique += uniqueByHw2(h, per) ? 1 : 0;
            ++counted;
        }
    }
    const bool three = done.size() >= 2 && counted > 0 && 6 * unique >= 5 * counted;
    b << "(3) eindeutig nach HW2 a ueber die Startpunkte: ";
    if (done.size() < 2)
        b << "nicht pruefbar — nur ein Startpunkt\n";
    else
        b << unique << " / " << counted << " Groessen der Probetasten" << (three ? " — erfuellt (>= 5/6)" : " — verfehlt") << "; ausgenommen (ZF1 a nicht erreichbar):"
          << (excluded.str().empty() ? std::string(" keine") : excluded.str()) << '\n';

    // (9') audibly hit at the best point against the default
    const bool nine = zBest.audiblyHit > zDefault.audiblyHit;
    b << "(9') hoerbar getroffen (HW2 a): bester Punkt " << zBest.audiblyHit << " / " << zBest.quantities << ", Vorgabe " << zDefault.audiblyHit
      << " / " << zDefault.quantities << (nine ? " — erfuellt\n" : " — verfehlt\n");
    const bool checkable = !smooth.empty() && done.size() >= 2;
    const std::string verdict = !checkable ? "offen (nicht alle Teile pruefbar)" : (two && three && nine ? "bestanden" : "verfehlt");
    b << "\nErgebnis nach HW3 a: " << verdict << "\n\n";

    // Report: hits per key
    b << "## Treffer am besten Punkt: ZF1 a " << zBest.hit << ", hoerbar gleich allein " << zBest.audiblySame << ", hoerbar getroffen (HW2 a) "
      << zBest.audiblyHit << " of " << zBest.quantities << "; Vorgabe: ZF1 a " << zDefault.hit << ", hoerbar getroffen " << zDefault.audiblyHit
      << "\nTaste | ZF1 a | hoerbar getroffen | alle | Vorgabe hoerbar getroffen\n";
    for (std::size_t t = 0; t < best.size(); ++t)
    {
        const HearingCounts zt = hearingCounts(h, {best[t]});
        const HearingCounts zv = hearingCounts(h, {null.front().keys[t]});
        b << best[t].midi << " | " << zt.hit << " | " << zt.audiblyHit << " | " << zt.quantities << " | " << zv.audiblyHit << '\n';
    }

    // Report: HW4 a per quantity, trigger C1
    bool c1 = false;
    b << "\n## HW4 a je Groesse (bester Punkt): nicht hoerbar getroffen mit Vorzeichen, davon Modell zu gross, p (zweiseitig, exakt), Holm alpha 0,05, "
         "fehlend, Ausreisser (|r| > 3 x Median)\n";
    for (const QuantityFinding& f : findSystematic(h, best))
    {
        b << f.size << " | " << f.notHit << " | " << f.tooLarge << " | " << std::setprecision(5) << f.p << std::setprecision(3) << " | "
          << (f.systematic ? "systematisch" : "-") << " | " << f.missingCount << " |";
        for (const int t : f.outliers) b << ' ' << t;
        b << '\n';
        c1 = c1 || (f.systematic && (f.size.rfind("vorwaerts_t60", 0) == 0 || f.size.rfind("t60_spaet", 0) == 0));
    }
    b << "Ausloeser C1 (eine Abklinggroesse vorwaerts_t60_k oder t60_spaet_k systematisch): " << (c1 ? "ja" : "nein") << "\n";

    // Report: g after A4 and at the end per key, "equal" after schwebung_hz (6 %)
    const HearingThreshold* sh = h.findFor("schwebung_hz");
    b << "\n## Schwebungsfrequenz je Startpunkt: Taste | g nach A4 | g am Ende | Teiltoene mit Schwebung im Ziel gleich nach schwebung_hz (Ende)\n";
    for (const int start : done)
    {
        const auto a4 = modeltest::readStep(file(folder, "a4", start));
        const auto end = modeltest::readStep(file(folder, "a4_ende", start));
        if (!a4 || !end) continue;
        b << "Start point " << start << '\n';
        for (std::size_t i = 0; i < a4->size() && i < end->size(); ++i)
        {
            const modeltest::DetuneKey& d = (*a4)[i];
            if (!d.isSet) continue;
            int same = 0, with = 0;
            for (std::size_t k = 0; k < 3; ++k)
            {
                if (d.targetHz[k] <= 0.0) continue;
                ++with;
                const double m = (*end)[i].modelAfterHz[k];
                same += sh != nullptr && m > 0.0 && std::abs(std::log(m / d.targetHz[k])) <= std::min(sh->bottom, sh->top) ? 1 : 0;
            }
            b << d.key << " | " << d.gAfter << " | " << (*end)[i].gAfter << " | " << same << " / " << with << '\n';
        }
    }
    std::ofstream out(folder / "probe.txt", std::ios::binary);
    out << b.str();
    REQUIRE(static_cast<bool>(out));
    MESSAGE(b.str());
}
