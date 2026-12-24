/**
 ****************************************************************************************
 * @file   test_LoopKoerperEigen.cpp
 * @brief  Loop, Stufe 31c-4: der Eigenloeser des Instrumentkoerpers
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S147/S148: BM5-1 a, EG1 a,
 *         EG2 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Gegen die Schnittstelle (`lumi::koerper::Eigenloeser`), nicht gegen Spectra: `eigenloeser()`
 * aus `Umsetzungen.hpp` liefert jede Umsetzung, die es gibt — kommt ein eigener Loeser dazu,
 * laufen dieselben Faelle fuer ihn (BM5-1 a, Zusatz). Ohne Ton, ohne Engine; nur der Steinway liest seinen Bauplan.
 *
 * - Eine Kette aus linearen Elementen (K, M dreibandig) mit geschlossener Loesung: jede Mode im
 *   Fenster, keine doppelt, aufsteigend, bezueglich M orthonormal, kleiner Rest; von unten und
 *   ein Fenster mitten im Spektrum.
 * - Zwei gleiche Ketten ohne Kopplung: jeder Eigenwert doppelt — beide muessen kommen.
 * - Eine frei aufliegende Pruefplatte (k = 3): gegen den dichten Loeser von Eigen (nur im Test)
 *   und gegen Navier; ein Fenster mitten im Spektrum.
 * - Bezugswerte der Pruefplatte (Frequenzen, Form an Stuetzpunkten) in
 *   `werte/eigen_pruefplatte.txt` — neu mit `LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1`.
 * - Nachschaerfen (RS1 a, S151, nur die Umsetzung mit Spectra): grobe Toleranz, weites Fenster, strenge
 *   Grenze des Rests — die Moden werden nachgeschaerft statt abzubrechen, auch doppelte; mit der Vorgabe
 *   schaerft die Pruefplatte nichts nach.
 * - Fehler und Abbruch.
 * - `LUMIVIZ_EIGEN_MESSUNG=<Hz>`: der Steinway D (Netz bis 5 kHz, k = 3) von 0 bis <Hz>; meldet
 *   Zahl der Moden, Zeit, Zerlegungen, Rest und Spitze des Speichers.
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

/// Jede Umsetzung der Schnittstelle — eine neue kommt in `Umsetzungen.hpp` dazu.
using kp::eigenSolvers;

/// K und M einer Kette aus `n` linearen Elementen der Laenge h (eingespannt an beiden Enden):
/// K = tridiag(−1, 2, −1) / h, M = h/6 · tridiag(1, 4, 1). `ketten` gleiche Ketten ohne Kopplung.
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

/// Die geschlossene Loesung der Kette, aufsteigend, in Hz.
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
    a.jeMode = [&](const kp::Mode& mode) { run.modes.push_back(mode); };
    run.result = l.solve(a);
    return run;
}

/// Groesste Abweichung von φiᵀMφj gegen δij.
double orthoError(const std::vector<kp::Mode>& modes, const kp::SparseMatrix& m)
{
    double e = 0.0;
    std::vector<std::vector<double>> mphi;
    for (const auto& mode : modes) mphi.push_back(m.times(mode.form));
    for (std::size_t i = 0; i < modes.size(); ++i)
        for (std::size_t j = 0; j < modes.size(); ++j)
        {
            double s = 0.0;
            for (std::size_t q = 0; q < mphi[j].size(); ++q) s += modes[i].form[q] * mphi[j][q];
            e = std::max(e, std::abs(s - (i == j ? 1.0 : 0.0)));
        }
    return e;
}

/// Was jeder Lauf erfuellen muss: kein Fehler, Zahl wie gezaehlt und wie erwartet, aufsteigend,
/// im Fenster, Formen wie Frequenzen, orthonormal, kleiner Rest.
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
        CHECK(static_cast<int>(run.modes[i].form.size()) == m.n);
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

/// Zwei gleiche Systeme ohne Kopplung (blockdiagonal): jeder Eigenwert doppelt.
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

/// Die frei aufliegende Pruefplatte aus test_LoopKoerperPlatte: 0,3 × 0,2 m, 8 mm Fichte, k = 3.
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

/// Alle Eigenfrequenzen dicht (nur fuer kleine Systeme).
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

/// Eine Grenze mitten zwischen zwei Moden.
double interpolate(const std::vector<double>& f, std::size_t i)
{
    return (f[i] + f[i + 1]) / 2.0;
}

/// Die Freiheitsgrade w an den Knoten, die den Stuetzpunkten am naechsten liegen.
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
        // von unten bis zwischen Mode 200 und 201
        {
            const double to = interpolate(target, 199);
            const Run run = solve(*l, k, m, 0.0, to);
            checkRun(run, m, 0.0, to, 200);
            for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
                CHECK(run.result.frequenciesHz[i] == doctest::Approx(target[i]).epsilon(1e-9));
            MESSAGE(l->name(), ": chain ", n, ", 200 modes from the bottom, ", run.result.factorizations, " decompositions, residual ",
                    run.result.largestResidual, ", ", run.result.seconds, " s");
        }
        // mitten im Spektrum: Mode 701 bis 950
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
    // zwei gleiche Ketten: jeder Eigenwert zweimal — eine Grenze zwischen den Paaren, beide kommen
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
        // die ersten 60 Moden
        const double to = interpolate(dense, 59);
        const Run run = solve(*l, s.k, s.m, 0.0, to);
        checkRun(run, s.m, 0.0, to, countIn(dense, 0.0, to));
        for (std::size_t i = 0; i < run.result.frequenciesHz.size(); ++i)
            CHECK(run.result.frequenciesHz[i] == doctest::Approx(dense[i]).epsilon(1e-8));
        MESSAGE(l->name(), ": test plate ", s.k.n, " unknowns, ", run.result.frequenciesHz.size(), " modes up to ", to, " Hz, ",
                run.result.factorizations, " decompositions, residual ", run.result.largestResidual, ", ", run.result.seconds, " s");
        // mitten im Spektrum: Mode 41 bis 120
        const double from2 = interpolate(dense, 39), to2 = interpolate(dense, 119);
        const Run center = solve(*l, s.k, s.m, from2, to2);
        checkRun(center, s.m, from2, to2, countIn(dense, from2, to2));
        for (std::size_t i = 0; i < center.result.frequenciesHz.size(); ++i)
            CHECK(center.result.frequenciesHz[i] == doctest::Approx(dense[40 + i]).epsilon(1e-8));
    }
}

TEST_CASE("Loop body 31c-4 Eigen reference values")
{
    // der Bezug fuer den Vergleich alt gegen neu (BM5-1 a): Frequenzen und Form an Stuetzpunkten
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
        a.jeMode = [&](const kp::Mode& mode) {
            if (static_cast<int>(shapes.size()) >= modes) return;
            std::vector<double> w;
            for (const int q : samplePoints) w.push_back(mode.form[static_cast<std::size_t>(q)]);
            // Vorzeichen: der betragsgroesste Stuetzwert positiv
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
            break;  // nur die erste Umsetzung schreibt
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
    // Spectra mit einem Fenster in einem Schritt und einer Grenze des Rests strenger, als Lanczos sie an der
    // Pruefplatte von sich aus trifft (dort bis 6·10⁻¹⁰; die Rundung selbst laesst rund 2,5·10⁻¹⁰) — der Loeser
    // schaerft nach, statt abzubrechen; gegen den
    // dichten Loeser. Dazu zwei gleiche Platten ohne Kopplung: jeder Eigenwert doppelt, beim Nachschaerfen bleibt
    // die andere Form gesperrt. Nur die Umsetzung mit Spectra (die Stellgroessen gehoeren ihr, nicht der Schnittstelle).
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
        a.jeMode = [&](const kp::Mode& mode) { x.modes.push_back(mode); };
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
    // mit der Grenze aus EG2 a und der Toleranz der Vorgabe schaerft die Pruefplatte nichts nach (bitgleich wie vorher)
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
        CHECK_FALSE(l->solve(a).errorText.empty());  // leeres Fenster
        a.fromHz = 0.0;
        a.k = nullptr;
        CHECK_FALSE(l->solve(a).errorText.empty());  // ohne K
        // anderes Muster
        auto [k2, m2] = chain(300);
        std::vector<std::vector<int>> rows(300);
        for (int i = 0; i < 300; ++i) rows[static_cast<std::size_t>(i)] = {i};
        m2.setPattern(300, rows);
        for (int i = 0; i < 300; ++i) m2.add(i, i, 1.0);
        a.k = &k2;
        a.m = &m2;
        CHECK_FALSE(l->solve(a).errorText.empty());
        // abgebrochen
        a.k = &k;
        a.m = &m;
        a.toHz = chainFrequencies(300)[150];
        int asked = 0;
        a.keepGoing = [&](double) { return ++asked < 2; };
        const kp::EigenResult result = l->solve(a);
        CHECK(result.errorText == "cancelled");
        CHECK(asked == 2);
        // nichts im Fenster: kein Fehler, keine Mode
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
        a.jeMode = [&](const kp::Mode& mode) {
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
