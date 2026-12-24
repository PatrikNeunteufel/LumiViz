/**
 ****************************************************************************************
 * @file   test_LoopBodyEigen.cpp
 * @brief  Loop, stage 31c-4: the eigen solver of the instrument body
 *         (docs/audio/Spielweisen_Konzept.md §4.1, decisions by Patrik S147/S148: BM5-1 a, EG1 a,
 *         EG2 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Against the interface (`lumi::body::EigenSolver`), not against Spectra: `eigenSolvers()`
 * from `Conversions.hpp` returns every implementation that exists — if our own solver is added,
 * the same cases run for it (BM5-1 a, addendum). Without audio, without engine; only the Steinway reads its build plan.
 *
 * - A chain of linear elements (K, M tridiagonal) with a closed solution: every mode in the
 *   window, none twice, ascending, orthonormal with respect to M, small residual; from below and
 *   a window in the middle of the spectrum.
 * - Two equal chains without coupling: every eigenvalue double — both must come.
 * - A simply supported test plate (k = 3): against the dense solver of Eigen (only in the test)
 *   and against Navier; a window in the middle of the spectrum.
 * - Reference values of the test plate (frequencies, shape at sample points) in
 *   `werte/eigen_pruefplatte.txt` — new with `LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1`.
 * - Refinement (RS1 a, S151, only the implementation with Spectra): coarse tolerance, wide window, strict
 *   limit of the residual — the modes are refined instead of aborting, double ones too; with the defaults
 *   the test plate refines nothing.
 * - Errors and cancelling.
 * - `LUMIVIZ_EIGEN_MESSUNG=<Hz>`: the Steinway D (mesh up to 5 kHz, k = 3) from 0 to <Hz>; reports
 *   number of modes, time, decompositions, residual and peak memory.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <Eigen/Dense>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <numbers>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#endif

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

/// Every implementation of the interface — a new one is added in `Conversions.hpp`.
using kp::eigenSolvers;

/// K and M of a chain of `n` linear elements of length h (clamped at both ends):
/// K = tridiag(−1, 2, −1) / h, M = h/6 · tridiag(1, 4, 1). `chains` equal chains without coupling.
std::pair<kp::SparseMatrix, kp::SparseMatrix> chain(int n, int chains = 1)
{
    const double h = 1.0 / (n + 1);
    const int total = n * chains;
    std::vector<std::vector<int>> rows(static_cast<std::size_t>(total));
    for (int c = 0; c < chains; ++c)
        for (int i = 0; i < n; ++i)
        {
            const int g = c * n + i;
            rows[g] = {g};
            if (i + 1 < n) rows[g].push_back(g + 1);
        }
    auto copy = rows;
    kp::SparseMatrix k, m;
    k.setPattern(total, rows);
    m.setPattern(total, copy);
    for (int c = 0; c < chains; ++c)
        for (int i = 0; i < n; ++i)
        {
            const int g = c * n + i;
            k.add(g, g, 2.0 / h);
            m.add(g, g, 4.0 * h / 6.0);
            if (i + 1 < n)
            {
                k.add(g, g + 1, -1.0 / h);
                m.add(g, g + 1, h / 6.0);
            }
        }
    return {std::move(k), std::move(m)};
}

/// The closed solution of the chain, ascending, in Hz.
std::vector<double> chainFrequencies(int n)
{
    const double h = 1.0 / (n + 1);
    std::vector<double> f;
    for (int j = 1; j <= n; ++j)
    {
        const double c = std::cos(j * std::numbers::pi / (n + 1));
        f.push_back(kp::frequencyOf(6.0 / (h * h) * (1.0 - c) / (2.0 + c)));
    }
    return f;
}

struct Run
{
    kp::EigenResult result;
    std::vector<kp::Mode> modes;
};

Run solve(const kp::EigenSolver& l, const kp::SparseMatrix& k, const kp::SparseMatrix& m, double from, double to)
{
    Run run;
    kp::EigenJob a;
    a.k = &k;
    a.m = &m;
    a.fromHz = from;
    a.toHz = to;
    a.perMode = [&](const kp::Mode& mode) { run.modes.push_back(mode); };
    run.result = l.solve(a);
    return run;
}

/// Largest deviation of φiᵀMφj from δij.
double orthoError(const std::vector<kp::Mode>& modes, const kp::SparseMatrix& m)
{
    double e = 0.0;
    std::vector<std::vector<double>> mphi;
    for (const auto& mode : modes) mphi.push_back(m.times(mode.shape));
    for (std::size_t i = 0; i < modes.size(); ++i)
        for (std::size_t j = 0; j < modes.size(); ++j)
        {
            double s = 0.0;
            for (std::size_t q = 0; q < mphi[j].size(); ++q) s += modes[i].shape[q] * mphi[j][q];
            e = std::max(e, std::abs(s - (i == j ? 1.0 : 0.0)));
        }
    return e;
}

/// What every run must fulfil: no error, number as counted and as expected, ascending,
/// in the window, as many shapes as frequencies, orthonormal, small residual.
void checkRun(const Run& run, const kp::SparseMatrix& m, double from, double to, int expected)
{
    REQUIRE_MESSAGE(run.result.errorText.empty(), run.result.errorText);
    CHECK(run.result.inWindow == expected);
    REQUIRE(static_cast<int>(run.result.frequenciesHz.size()) == expected);
    REQUIRE(run.modes.size() == run.result.frequenciesHz.size());
    CHECK(std::is_sorted(run.result.frequenciesHz.begin(), run.result.frequenciesHz.end()));
    for (std::size_t i = 0; i < run.modes.size(); ++i)
    {
        CHECK(run.modes[i].frequencyHz == run.result.frequenciesHz[i]);
        CHECK(run.modes[i].frequencyHz >= from);
        CHECK(run.modes[i].frequencyHz < to);
        CHECK(static_cast<int>(run.modes[i].shape.size()) == m.n);
    }
    CHECK(orthoError(run.modes, m) < 1e-8);
    CHECK(run.result.largestResidual < 1e-6);
    CHECK(run.result.factorizations > 0);
}

int countIn(const std::vector<double>& f, double from, double to)
{
    return static_cast<int>(std::count_if(f.begin(), f.end(), [&](double x) { return x >= from && x < to; }));
}

kp::Material spruce()
{
    kp::Material m;
    m.name = "spruce";
    m.density = 380.0;
    m.ex = 11.0e9;
    m.ey = 0.65e9;
    m.gxy = 0.66e9;
    m.gxz = 1.2e9;
    m.gyz = 0.042e9;
    m.nuxy = 0.26;
    return m;
}

/// Two equal systems without coupling (block diagonal): every eigenvalue double.
kp::SparseMatrix twice(const kp::SparseMatrix& a)
{
    kp::SparseMatrix b;
    b.n = 2 * a.n;
    b.start = a.start;
    for (int i = 1; i <= a.n; ++i) b.start.push_back(a.start[static_cast<std::size_t>(a.n)] + a.start[static_cast<std::size_t>(i)]);
    b.columns = a.columns;
    for (const int s : a.columns) b.columns.push_back(s + a.n);
    b.values = a.values;
    b.values.insert(b.values.end(), a.values.begin(), a.values.end());
    return b;
}

/// The simply supported test plate from test_LoopKoerperPlatte: 0.3 × 0.2 m, 8 mm spruce, k = 3.
kp::PlateSystem testPlate()
{
    kp::MeshJob job;
    job.outline = {{0.0, 0.0}, {0.3, 0.0}, {0.3, 0.2}, {0.0, 0.2}};
    job.edge = 0.04;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(job);
    REQUIRE(mesh.errorText.empty());
    const kp::Material mat = spruce();
    kp::PlateSystem s = kp::buildSystem(mesh, kp::LagrangeTriangle(3),
                                         [&](kp::Point2) {
                                             kp::Stiffness st = kp::rotated(mat, 0.0);
                                             st.h = 0.008;
                                             return st;
                                         },
                                         kp::SupportType::HingedAxisParallel);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    return s;
}

/// All natural frequencies dense (only for small systems).
std::vector<double> denseAll(const kp::SparseMatrix& ks, const kp::SparseMatrix& ms)
{
    const int n = ks.n;
    Eigen::MatrixXd k = Eigen::MatrixXd::Zero(n, n), m = Eigen::MatrixXd::Zero(n, n);
    for (int i = 0; i < n; ++i)
        for (std::int64_t e = ks.start[i]; e < ks.start[i + 1]; ++e)
        {
            const int j = ks.columns[static_cast<std::size_t>(e)];
            k(i, j) = k(j, i) = ks.values[static_cast<std::size_t>(e)];
            m(i, j) = m(j, i) = ms.values[static_cast<std::size_t>(e)];
        }
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> l(k, m, Eigen::EigenvaluesOnly);
    std::vector<double> f;
    for (int i = 0; i < n; ++i) f.push_back(kp::frequencyOf(l.eigenvalues()(i)));
    return f;
}

/// A limit midway between two modes.
double interpolate(const std::vector<double>& f, std::size_t i)
{
    return (f[i] + f[i + 1]) / 2.0;
}

/// The degrees of freedom w at the nodes nearest to the sample points.
std::vector<int> supportPoints(const kp::PlateSystem& s, const std::vector<kp::Point2>& points)
{
    std::vector<int> out;
    for (const auto& p : points)
    {
        int best = -1;
        double d = 1e300;
        for (std::size_t q = 0; q < s.nodes.size(); ++q)
        {
            const double dq = std::hypot(s.nodes[q].x - p.x, s.nodes[q].y - p.y);
            if (dq < d && s.free[3 * q] >= 0)
            {
                d = dq;
                best = s.free[3 * q];
            }
        }
        out.push_back(best);
    }
    return out;
}

QString valuesFile()
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/eigen_pruefplatte.txt"));
}

double peakMB()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return static_cast<double>(pmc.PeakWorkingSetSize) / 1048576.0;
#endif
    return -1.0;
}

}  // namespace

TEST_CASE("Loop body 31c-4 Eigen chain")
{
    const int n = 1500;
    const auto [k, m] = chain(n);
    const auto target = chainFrequencies(n);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        // from below to between modes 200 and 201
        {
            const double to = interpolate(target, 199);
            const Run run = solve(*l, k, m, 0.0, to);
            checkRun(run, m, 0.0, to, 200);
            for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
                CHECK(run.result.frequenciesHz[i] == doctest::Approx(target[i]).epsilon(1e-9));
            MESSAGE(l->name(), ": chain ", n, ", 200 modes from the bottom, ", run.result.factorizations, " decompositions, residual ",
                    run.result.largestResidual, ", ", run.result.seconds, " s");
        }
        // in the middle of the spectrum: modes 701 to 950
        {
            const double from = interpolate(target, 699), to = interpolate(target, 949);
            const Run run = solve(*l, k, m, from, to);
            checkRun(run, m, from, to, 250);
            for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
                CHECK(run.result.frequenciesHz[i] == doctest::Approx(target[700 + i]).epsilon(1e-9));
        }
    }
}

TEST_CASE("Loop body 31c-4 Eigen double")
{
    // two equal chains: every eigenvalue twice — a limit between the pairs, both come
    const int n = 600;
    const auto [k, m] = chain(n, 2);
    const auto target = chainFrequencies(n);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        const double to = interpolate(target, 89);
        const Run run = solve(*l, k, m, 0.0, to);
        checkRun(run, m, 0.0, to, 180);
        for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
            CHECK(run.result.frequenciesHz[i] == doctest::Approx(target[i / 2]).epsilon(1e-9));
    }
}

TEST_CASE("Loop body 31c-4 Eigen test plate")
{
    const kp::PlateSystem s = testPlate();
    const auto dense = denseAll(s.k, s.m);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        // the first 60 modes
        const double to = interpolate(dense, 59);
        const Run run = solve(*l, s.k, s.m, 0.0, to);
        checkRun(run, s.m, 0.0, to, countIn(dense, 0.0, to));
        for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
            CHECK(run.result.frequenciesHz[i] == doctest::Approx(dense[i]).epsilon(1e-8));
        MESSAGE(l->name(), ": test plate ", s.k.n, " unknowns, ", run.result.frequenciesHz.size(), " modes up to ", to, " Hz, ",
                run.result.factorizations, " decompositions, residual ", run.result.largestResidual, ", ", run.result.seconds, " s");
        // in the middle of the spectrum: modes 41 to 120
        const double from2 = interpolate(dense, 39), to2 = interpolate(dense, 119);
        const Run center = solve(*l, s.k, s.m, from2, to2);
        checkRun(center, s.m, from2, to2, countIn(dense, from2, to2));
        for (std::size_t i = 0; i < center.result.frequenciesHz.size(); ++i)
            CHECK(center.result.frequenciesHz[i] == doctest::Approx(dense[40 + i]).epsilon(1e-8));
    }
}

TEST_CASE("Loop body 31c-4 Eigen reference values")
{
    // the reference for the comparison old against new (BM5-1 a): frequencies and shape at sample points
    const kp::PlateSystem s = testPlate();
    const auto samplePoints = supportPoints(s, {{0.07, 0.05}, {0.15, 0.1}, {0.21, 0.06}, {0.11, 0.15}, {0.26, 0.17}});
    const int modes = 20;
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        kp::EigenJob a;
        a.k = &s.k;
        a.m = &s.m;
        a.toHz = 4000.0;
        std::vector<std::vector<double>> shapes;
        a.perMode = [&](const kp::Mode& mode) {
            if (static_cast<int>(shapes.size()) >= modes) return;
            std::vector<double> w;
            for (const int q : samplePoints) w.push_back(mode.shape[static_cast<std::size_t>(q)]);
            // Sign: the sample value largest in magnitude is positive
            const auto largest = std::max_element(w.begin(), w.end(), [](double x, double y) { return std::abs(x) < std::abs(y); });
            if (*largest < 0.0)
                for (double& x : w) x = -x;
            shapes.push_back(w);
        };
        const kp::EigenResult result = l->solve(a);
        REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
        REQUIRE(static_cast<int>(shapes.size()) == modes);

        if (qEnvironmentVariableIntValue("LUMIVIZ_EIGEN_WERTE_SCHREIBEN") == 1)
        {
            QFile file(valuesFile());
            REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
            QTextStream out(&file);
            out.setRealNumberPrecision(14);
            out << "# Pruefplatte 0,3 x 0,2 m, 8 mm Fichte, frei aufliegend, k = 3 (" << QString::fromStdString(l->name())
                << ") - geschrieben von test_LoopKoerperEigen.cpp (LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1)\n";
            out << "# je Mode: Frequenz in Hz, dann w an fuenf Stuetzpunkten (M-normiert, der groesste positiv)\n";
            for (int i = 0; i < modes; ++i)
            {
                out << result.frequenciesHz[static_cast<std::size_t>(i)];
                for (const double w : shapes[static_cast<std::size_t>(i)]) out << ' ' << w;
                out << '\n';
            }
            MESSAGE("eigen_pruefplatte.txt written anew");
            break;  // only the first implementation writes
        }
        QFile file(valuesFile());
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly | QIODevice::Text),
                        "werte/eigen_pruefplatte.txt missing — write it with LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1");
        int i = 0;
        while (!file.atEnd() && i < modes)
        {
            const QString row = QString::fromUtf8(file.readLine()).trimmed();
            if (row.startsWith(QLatin1Char('#')) || row.isEmpty()) continue;
            const QStringList parts = row.split(QLatin1Char(' '));
            REQUIRE(parts.size() == 1 + static_cast<int>(samplePoints.size()));
            CAPTURE(i);
            CHECK(result.frequenciesHz[static_cast<std::size_t>(i)] == doctest::Approx(parts[0].toDouble()).epsilon(1e-7));
            const auto& w = shapes[static_cast<std::size_t>(i)];
            double scale = 0.0;
            for (const double x : w) scale = std::max(scale, std::abs(x));
            for (std::size_t j = 0; j < w.size(); ++j)
                CHECK(w[j] == doctest::Approx(parts[static_cast<int>(j) + 1].toDouble()).epsilon(1e-5).scale(scale));
            ++i;
        }
        CHECK(i == modes);
    }
}

TEST_CASE("Loop body 31c-8 Eigen refinement (RS1 a)")
{
    // Spectra with a window in one step and a limit of the residual stricter than what Lanczos reaches on the
    // test plate by itself (there up to 6·10⁻¹⁰; rounding alone leaves about 2.5·10⁻¹⁰) — the solver
    // refines instead of aborting; against the
    // dense solver. Plus two equal plates without coupling: every eigenvalue double, during refinement
    // the other shape stays locked. Only the implementation with Spectra (the tuning parameters belong to it, not to
    // the interface).
    kp::EigenSolverSpectra l;
    l.modesPerStep = 1000;
    l.residualLimit = 4e-10;
    const kp::PlateSystem s = testPlate();
    const auto dense = denseAll(s.k, s.m);
    const kp::SparseMatrix k2 = twice(s.k), m2 = twice(s.m);
    for (const int copies : {1, 2})
    {
        CAPTURE(copies);
        const kp::SparseMatrix& k = copies == 1 ? s.k : k2;
        const kp::SparseMatrix& m = copies == 1 ? s.m : m2;
        const int number = 60 * copies;
        Run x;
        kp::EigenJob a;
        a.k = &k;
        a.m = &m;
        a.toHz = interpolate(dense, 59);
        a.perMode = [&](const kp::Mode& mode) { x.modes.push_back(mode); };
        x.result = l.solve(a);
        REQUIRE_MESSAGE(x.result.errorText.empty(), x.result.errorText);
        MESSAGE(std::string(copies == 1 ? "test plate: " : "two plates: "), x.result.refinedCount, " of ",
                x.result.frequenciesHz.size(), " modes refined, residual ", x.result.largestResidual, ", ", x.result.factorizations,
                " decompositions");
        CHECK(x.result.refinedCount > 0);
        CHECK(x.result.largestResidual <= 4e-10);
        REQUIRE(static_cast<int>(x.result.frequenciesHz.size()) == number);
        CHECK(std::is_sorted(x.result.frequenciesHz.begin(), x.result.frequenciesHz.end()));
        for (int i = 0; i < number; ++i)
            CHECK(x.result.frequenciesHz[static_cast<std::size_t>(i)] == doctest::Approx(dense[static_cast<std::size_t>(i / copies)]).epsilon(1e-8));
        CHECK(orthoError(x.modes, m) < 1e-8);
    }
    // with the limit from EG2 a and the default tolerance the test plate refines nothing (bit-identical to before)
    {
        const Run x = solve(kp::EigenSolverSpectra{}, s.k, s.m, 0.0, 4000.0);
        REQUIRE_MESSAGE(x.result.errorText.empty(), x.result.errorText);
        CHECK(x.result.refinedCount == 0);
    }
}

TEST_CASE("Loop body 31c-4 Eigen error and cancel")
{
    const auto [k, m] = chain(300);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        kp::EigenJob a;
        a.k = &k;
        a.m = &m;
        a.toHz = 100.0;
        a.fromHz = 200.0;
        CHECK_FALSE(l->solve(a).errorText.empty());  // empty window
        a.fromHz = 0.0;
        a.k = nullptr;
        CHECK_FALSE(l->solve(a).errorText.empty());  // without K
        // different pattern
        auto [k2, m2] = chain(300);
        std::vector<std::vector<int>> rows(300);
        for (int i = 0; i < 300; ++i) rows[static_cast<std::size_t>(i)] = {i};
        m2.setPattern(300, rows);
        for (int i = 0; i < 300; ++i) m2.add(i, i, 1.0);
        a.k = &k2;
        a.m = &m2;
        CHECK_FALSE(l->solve(a).errorText.empty());
        // cancelled
        a.k = &k;
        a.m = &m;
        a.toHz = chainFrequencies(300)[150];
        int asked = 0;
        a.keepGoing = [&](double) { return ++asked < 2; };
        const kp::EigenResult result = l->solve(a);
        CHECK(result.errorText == "cancelled");
        CHECK(asked == 2);
        // nothing in the window: no error, no mode
        const auto target = chainFrequencies(300);
        a.keepGoing = {};
        a.fromHz = target[10] * 1.0000001;
        a.toHz = target[11] * 0.9999999;
        const kp::EigenResult emptyResult = l->solve(a);
        CHECK(emptyResult.errorText.empty());
        CHECK(emptyResult.inWindow == 0);
        CHECK(emptyResult.frequenciesHz.empty());
    }
}

TEST_CASE("Loop body 31c-4 Eigen measurement Steinway D")
{
    const double toHz = qEnvironmentVariable("LUMIVIZ_EIGEN_MESSUNG").toDouble();
    if (!(toHz > 0.0))
    {
        MESSAGE("LUMIVIZ_EIGEN_MESSUNG=<Hz> computes the Steinway D (mesh up to 5 kHz, k = 3) up to this frequency");
        return;
    }
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, 5000.0));
    REQUIRE(mesh.errorText.empty());
    const kp::PlateSystem s =
        kp::buildSystem(mesh, kp::LagrangeTriangle(3), plan);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    MESSAGE("Steinway D: ", s.k.n, " unknowns, peak before the solver ", peakMB(), " MB");
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        kp::EigenJob a;
        a.k = &s.k;
        a.m = &s.m;
        a.toHz = toHz;
        std::vector<double> firstFrequencies;
        a.perMode = [&](const kp::Mode& mode) {
            if (firstFrequencies.size() < 10) firstFrequencies.push_back(mode.frequencyHz);
        };
        const kp::EigenResult result = l->solve(a);
        REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
        CHECK(static_cast<int>(result.frequenciesHz.size()) == result.inWindow);
        std::string first;
        for (const double f : firstFrequencies) first += std::to_string(f) + " ";
        MESSAGE(l->name(), ": up to ", toHz, " Hz ", result.frequenciesHz.size(), " modes (counted ", result.inWindow, "), ", result.factorizations,
                " decompositions (", result.decompositionSeconds, " s), residual ", result.largestResidual, ", ", result.seconds, " s, peak ", peakMB(),
                " MB; first frequencies ", first);
    }
}
