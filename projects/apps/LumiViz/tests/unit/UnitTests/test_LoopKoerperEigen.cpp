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

#include "TestPfade.hpp"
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
std::pair<kp::SparseMatrix, kp::SparseMatrix> kette(int n, int ketten = 1)
{
    const double h = 1.0 / (n + 1);
    const int gesamt = n * ketten;
    std::vector<std::vector<int>> zeilen(static_cast<std::size_t>(gesamt));
    for (int c = 0; c < ketten; ++c)
        for (int i = 0; i < n; ++i)
        {
            const int g = c * n + i;
            zeilen[g] = {g};
            if (i + 1 < n) zeilen[g].push_back(g + 1);
        }
    auto kopie = zeilen;
    kp::SparseMatrix k, m;
    k.setPattern(gesamt, zeilen);
    m.setPattern(gesamt, kopie);
    for (int c = 0; c < ketten; ++c)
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
std::vector<double> ketteFrequenzen(int n)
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

struct Lauf
{
    kp::EigenResult erg;
    std::vector<kp::Mode> moden;
};

Lauf loese(const kp::EigenSolver& l, const kp::SparseMatrix& k, const kp::SparseMatrix& m, double von, double bis)
{
    Lauf lauf;
    kp::EigenJob a;
    a.k = &k;
    a.m = &m;
    a.fromHz = von;
    a.toHz = bis;
    a.jeMode = [&](const kp::Mode& mode) { lauf.moden.push_back(mode); };
    lauf.erg = l.solve(a);
    return lauf;
}

/// Groesste Abweichung von φiᵀMφj gegen δij.
double orthoFehler(const std::vector<kp::Mode>& moden, const kp::SparseMatrix& m)
{
    double e = 0.0;
    std::vector<std::vector<double>> mphi;
    for (const auto& mode : moden) mphi.push_back(m.times(mode.form));
    for (std::size_t i = 0; i < moden.size(); ++i)
        for (std::size_t j = 0; j < moden.size(); ++j)
        {
            double s = 0.0;
            for (std::size_t q = 0; q < mphi[j].size(); ++q) s += moden[i].form[q] * mphi[j][q];
            e = std::max(e, std::abs(s - (i == j ? 1.0 : 0.0)));
        }
    return e;
}

/// Was jeder Lauf erfuellen muss: kein Fehler, Zahl wie gezaehlt und wie erwartet, aufsteigend,
/// im Fenster, Formen wie Frequenzen, orthonormal, kleiner Rest.
void pruefeLauf(const Lauf& lauf, const kp::SparseMatrix& m, double von, double bis, int erwartet)
{
    REQUIRE_MESSAGE(lauf.erg.errorText.empty(), lauf.erg.errorText);
    CHECK(lauf.erg.inWindow == erwartet);
    REQUIRE(static_cast<int>(lauf.erg.frequenciesHz.size()) == erwartet);
    REQUIRE(lauf.moden.size() == lauf.erg.frequenciesHz.size());
    CHECK(std::is_sorted(lauf.erg.frequenciesHz.begin(), lauf.erg.frequenciesHz.end()));
    for (std::size_t i = 0; i < lauf.moden.size(); ++i)
    {
        CHECK(lauf.moden[i].frequencyHz == lauf.erg.frequenciesHz[i]);
        CHECK(lauf.moden[i].frequencyHz >= von);
        CHECK(lauf.moden[i].frequencyHz < bis);
        CHECK(static_cast<int>(lauf.moden[i].form.size()) == m.n);
    }
    CHECK(orthoFehler(lauf.moden, m) < 1e-8);
    CHECK(lauf.erg.largestResidual < 1e-6);
    CHECK(lauf.erg.factorizations > 0);
}

int zahlIn(const std::vector<double>& f, double von, double bis)
{
    return static_cast<int>(std::count_if(f.begin(), f.end(), [&](double x) { return x >= von && x < bis; }));
}

kp::Material fichte()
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
kp::SparseMatrix zweimal(const kp::SparseMatrix& a)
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
kp::PlateSystem pruefplatte()
{
    kp::MeshJob auftrag;
    auftrag.outline = {{0.0, 0.0}, {0.3, 0.0}, {0.3, 0.2}, {0.0, 0.2}};
    auftrag.edge = 0.04;
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(auftrag);
    REQUIRE(netz.errorText.empty());
    const kp::Material mat = fichte();
    kp::PlateSystem s = kp::buildSystem(netz, kp::LagrangeTriangle(3),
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
std::vector<double> dichtAlle(const kp::SparseMatrix& ks, const kp::SparseMatrix& ms)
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
double zwischen(const std::vector<double>& f, std::size_t i)
{
    return (f[i] + f[i + 1]) / 2.0;
}

/// Die Freiheitsgrade w an den Knoten, die den Stuetzpunkten am naechsten liegen.
std::vector<int> stuetzpunkte(const kp::PlateSystem& s, const std::vector<kp::Point2>& punkte)
{
    std::vector<int> aus;
    for (const auto& p : punkte)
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
        aus.push_back(best);
    }
    return aus;
}

QString werteDatei()
{
    return testpfade::qOrdner().filePath(QStringLiteral("werte/eigen_pruefplatte.txt"));
}

double spitzeMB()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) return static_cast<double>(pmc.PeakWorkingSetSize) / 1048576.0;
#endif
    return -1.0;
}

}  // namespace

TEST_CASE("Loop Koerper 31c-4 Eigen Kette")
{
    const int n = 1500;
    const auto [k, m] = kette(n);
    const auto soll = ketteFrequenzen(n);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        // von unten bis zwischen Mode 200 und 201
        {
            const double bis = zwischen(soll, 199);
            const Lauf lauf = loese(*l, k, m, 0.0, bis);
            pruefeLauf(lauf, m, 0.0, bis, 200);
            for (std::size_t i = 0; i < lauf.erg.frequenciesHz.size(); ++i)
                CHECK(lauf.erg.frequenciesHz[i] == doctest::Approx(soll[i]).epsilon(1e-9));
            MESSAGE(l->name(), ": Kette ", n, ", 200 Moden von unten, ", lauf.erg.factorizations, " Zerlegungen, Rest ",
                    lauf.erg.largestResidual, ", ", lauf.erg.seconds, " s");
        }
        // mitten im Spektrum: Mode 701 bis 950
        {
            const double von = zwischen(soll, 699), bis = zwischen(soll, 949);
            const Lauf lauf = loese(*l, k, m, von, bis);
            pruefeLauf(lauf, m, von, bis, 250);
            for (std::size_t i = 0; i < lauf.erg.frequenciesHz.size(); ++i)
                CHECK(lauf.erg.frequenciesHz[i] == doctest::Approx(soll[700 + i]).epsilon(1e-9));
        }
    }
}

TEST_CASE("Loop Koerper 31c-4 Eigen doppelt")
{
    // zwei gleiche Ketten: jeder Eigenwert zweimal — eine Grenze zwischen den Paaren, beide kommen
    const int n = 600;
    const auto [k, m] = kette(n, 2);
    const auto soll = ketteFrequenzen(n);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        const double bis = zwischen(soll, 89);
        const Lauf lauf = loese(*l, k, m, 0.0, bis);
        pruefeLauf(lauf, m, 0.0, bis, 180);
        for (std::size_t i = 0; i < lauf.erg.frequenciesHz.size(); ++i)
            CHECK(lauf.erg.frequenciesHz[i] == doctest::Approx(soll[i / 2]).epsilon(1e-9));
    }
}

TEST_CASE("Loop Koerper 31c-4 Eigen Pruefplatte")
{
    const kp::PlateSystem s = pruefplatte();
    const auto dicht = dichtAlle(s.k, s.m);
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        // die ersten 60 Moden
        const double bis = zwischen(dicht, 59);
        const Lauf lauf = loese(*l, s.k, s.m, 0.0, bis);
        pruefeLauf(lauf, s.m, 0.0, bis, zahlIn(dicht, 0.0, bis));
        for (std::size_t i = 0; i < lauf.erg.frequenciesHz.size(); ++i)
            CHECK(lauf.erg.frequenciesHz[i] == doctest::Approx(dicht[i]).epsilon(1e-8));
        MESSAGE(l->name(), ": Pruefplatte ", s.k.n, " Groessen, ", lauf.erg.frequenciesHz.size(), " Moden bis ", bis, " Hz, ",
                lauf.erg.factorizations, " Zerlegungen, Rest ", lauf.erg.largestResidual, ", ", lauf.erg.seconds, " s");
        // mitten im Spektrum: Mode 41 bis 120
        const double von2 = zwischen(dicht, 39), bis2 = zwischen(dicht, 119);
        const Lauf mitte = loese(*l, s.k, s.m, von2, bis2);
        pruefeLauf(mitte, s.m, von2, bis2, zahlIn(dicht, von2, bis2));
        for (std::size_t i = 0; i < mitte.erg.frequenciesHz.size(); ++i)
            CHECK(mitte.erg.frequenciesHz[i] == doctest::Approx(dicht[40 + i]).epsilon(1e-8));
    }
}

TEST_CASE("Loop Koerper 31c-4 Eigen Bezugswerte")
{
    // der Bezug fuer den Vergleich alt gegen neu (BM5-1 a): Frequenzen und Form an Stuetzpunkten
    const kp::PlateSystem s = pruefplatte();
    const auto stuetzen = stuetzpunkte(s, {{0.07, 0.05}, {0.15, 0.1}, {0.21, 0.06}, {0.11, 0.15}, {0.26, 0.17}});
    const int moden = 20;
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        kp::EigenJob a;
        a.k = &s.k;
        a.m = &s.m;
        a.toHz = 4000.0;
        std::vector<std::vector<double>> formen;
        a.jeMode = [&](const kp::Mode& mode) {
            if (static_cast<int>(formen.size()) >= moden) return;
            std::vector<double> w;
            for (const int q : stuetzen) w.push_back(mode.form[static_cast<std::size_t>(q)]);
            // Vorzeichen: der betragsgroesste Stuetzwert positiv
            const auto groesster = std::max_element(w.begin(), w.end(), [](double x, double y) { return std::abs(x) < std::abs(y); });
            if (*groesster < 0.0)
                for (double& x : w) x = -x;
            formen.push_back(w);
        };
        const kp::EigenResult erg = l->solve(a);
        REQUIRE_MESSAGE(erg.errorText.empty(), erg.errorText);
        REQUIRE(static_cast<int>(formen.size()) == moden);

        if (qEnvironmentVariableIntValue("LUMIVIZ_EIGEN_WERTE_SCHREIBEN") == 1)
        {
            QFile datei(werteDatei());
            REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
            QTextStream aus(&datei);
            aus.setRealNumberPrecision(14);
            aus << "# Pruefplatte 0,3 x 0,2 m, 8 mm Fichte, frei aufliegend, k = 3 (" << QString::fromStdString(l->name())
                << ") - geschrieben von test_LoopKoerperEigen.cpp (LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1)\n";
            aus << "# je Mode: Frequenz in Hz, dann w an fuenf Stuetzpunkten (M-normiert, der groesste positiv)\n";
            for (int i = 0; i < moden; ++i)
            {
                aus << erg.frequenciesHz[static_cast<std::size_t>(i)];
                for (const double w : formen[static_cast<std::size_t>(i)]) aus << ' ' << w;
                aus << '\n';
            }
            MESSAGE("eigen_pruefplatte.txt neu geschrieben");
            break;  // nur die erste Umsetzung schreibt
        }
        QFile datei(werteDatei());
        REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly | QIODevice::Text),
                        "werte/eigen_pruefplatte.txt fehlt — mit LUMIVIZ_EIGEN_WERTE_SCHREIBEN=1 schreiben");
        int i = 0;
        while (!datei.atEnd() && i < moden)
        {
            const QString zeile = QString::fromUtf8(datei.readLine()).trimmed();
            if (zeile.startsWith(QLatin1Char('#')) || zeile.isEmpty()) continue;
            const QStringList teile = zeile.split(QLatin1Char(' '));
            REQUIRE(teile.size() == 1 + static_cast<int>(stuetzen.size()));
            CAPTURE(i);
            CHECK(erg.frequenciesHz[static_cast<std::size_t>(i)] == doctest::Approx(teile[0].toDouble()).epsilon(1e-7));
            const auto& w = formen[static_cast<std::size_t>(i)];
            double skala = 0.0;
            for (const double x : w) skala = std::max(skala, std::abs(x));
            for (std::size_t j = 0; j < w.size(); ++j)
                CHECK(w[j] == doctest::Approx(teile[static_cast<int>(j) + 1].toDouble()).epsilon(1e-5).scale(skala));
            ++i;
        }
        CHECK(i == moden);
    }
}

TEST_CASE("Loop Koerper 31c-8 Eigen Nachschaerfen (RS1 a)")
{
    // Spectra mit einem Fenster in einem Schritt und einer Grenze des Rests strenger, als Lanczos sie an der
    // Pruefplatte von sich aus trifft (dort bis 6·10⁻¹⁰; die Rundung selbst laesst rund 2,5·10⁻¹⁰) — der Loeser
    // schaerft nach, statt abzubrechen; gegen den
    // dichten Loeser. Dazu zwei gleiche Platten ohne Kopplung: jeder Eigenwert doppelt, beim Nachschaerfen bleibt
    // die andere Form gesperrt. Nur die Umsetzung mit Spectra (die Stellgroessen gehoeren ihr, nicht der Schnittstelle).
    kp::EigenSolverSpectra l;
    l.modesPerStep = 1000;
    l.residualLimit = 4e-10;
    const kp::PlateSystem s = pruefplatte();
    const auto dicht = dichtAlle(s.k, s.m);
    const kp::SparseMatrix k2 = zweimal(s.k), m2 = zweimal(s.m);
    for (const int kopien : {1, 2})
    {
        CAPTURE(kopien);
        const kp::SparseMatrix& k = kopien == 1 ? s.k : k2;
        const kp::SparseMatrix& m = kopien == 1 ? s.m : m2;
        const int zahl = 60 * kopien;
        Lauf x;
        kp::EigenJob a;
        a.k = &k;
        a.m = &m;
        a.toHz = zwischen(dicht, 59);
        a.jeMode = [&](const kp::Mode& mode) { x.moden.push_back(mode); };
        x.erg = l.solve(a);
        REQUIRE_MESSAGE(x.erg.errorText.empty(), x.erg.errorText);
        MESSAGE(std::string(kopien == 1 ? "Pruefplatte: " : "zwei Platten: "), x.erg.refinedCount, " von ",
                x.erg.frequenciesHz.size(), " Moden nachgeschaerft, Rest ", x.erg.largestResidual, ", ", x.erg.factorizations,
                " Zerlegungen");
        CHECK(x.erg.refinedCount > 0);
        CHECK(x.erg.largestResidual <= 4e-10);
        REQUIRE(static_cast<int>(x.erg.frequenciesHz.size()) == zahl);
        CHECK(std::is_sorted(x.erg.frequenciesHz.begin(), x.erg.frequenciesHz.end()));
        for (int i = 0; i < zahl; ++i)
            CHECK(x.erg.frequenciesHz[static_cast<std::size_t>(i)] == doctest::Approx(dicht[static_cast<std::size_t>(i / kopien)]).epsilon(1e-8));
        CHECK(orthoFehler(x.moden, m) < 1e-8);
    }
    // mit der Grenze aus EG2 a und der Toleranz der Vorgabe schaerft die Pruefplatte nichts nach (bitgleich wie vorher)
    {
        const Lauf x = loese(kp::EigenSolverSpectra{}, s.k, s.m, 0.0, 4000.0);
        REQUIRE_MESSAGE(x.erg.errorText.empty(), x.erg.errorText);
        CHECK(x.erg.refinedCount == 0);
    }
}

TEST_CASE("Loop Koerper 31c-4 Eigen Fehler und Abbruch")
{
    const auto [k, m] = kette(300);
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
        auto [k2, m2] = kette(300);
        std::vector<std::vector<int>> zeilen(300);
        for (int i = 0; i < 300; ++i) zeilen[static_cast<std::size_t>(i)] = {i};
        m2.setPattern(300, zeilen);
        for (int i = 0; i < 300; ++i) m2.add(i, i, 1.0);
        a.k = &k2;
        a.m = &m2;
        CHECK_FALSE(l->solve(a).errorText.empty());
        // abgebrochen
        a.k = &k;
        a.m = &m;
        a.toHz = ketteFrequenzen(300)[150];
        int gefragt = 0;
        a.keepGoing = [&](double) { return ++gefragt < 2; };
        const kp::EigenResult erg = l->solve(a);
        CHECK(erg.errorText == "cancelled");
        CHECK(gefragt == 2);
        // nichts im Fenster: kein Fehler, keine Mode
        const auto soll = ketteFrequenzen(300);
        a.keepGoing = {};
        a.fromHz = soll[10] * 1.0000001;
        a.toHz = soll[11] * 0.9999999;
        const kp::EigenResult leer = l->solve(a);
        CHECK(leer.errorText.empty());
        CHECK(leer.inWindow == 0);
        CHECK(leer.frequenciesHz.empty());
    }
}

TEST_CASE("Loop Koerper 31c-4 Eigen Messung Steinway D")
{
    const double bisHz = qEnvironmentVariable("LUMIVIZ_EIGEN_MESSUNG").toDouble();
    if (!(bisHz > 0.0))
    {
        MESSAGE("LUMIVIZ_EIGEN_MESSUNG=<Hz> rechnet den Steinway D (Netz bis 5 kHz, k = 3) bis zu dieser Frequenz");
        return;
    }
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "die Test-Exe aus dem Projekt-Root starten");
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, 5000.0));
    REQUIRE(netz.errorText.empty());
    const kp::PlateSystem s =
        kp::buildSystem(netz, kp::LagrangeTriangle(3), plan);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    MESSAGE("Steinway D: ", s.k.n, " Groessen, Spitze vor dem Loeser ", spitzeMB(), " MB");
    for (const auto& l : eigenSolvers())
    {
        CAPTURE(l->name());
        kp::EigenJob a;
        a.k = &s.k;
        a.m = &s.m;
        a.toHz = bisHz;
        std::vector<double> ersteFrequenzen;
        a.jeMode = [&](const kp::Mode& mode) {
            if (ersteFrequenzen.size() < 10) ersteFrequenzen.push_back(mode.frequencyHz);
        };
        const kp::EigenResult erg = l->solve(a);
        REQUIRE_MESSAGE(erg.errorText.empty(), erg.errorText);
        CHECK(static_cast<int>(erg.frequenciesHz.size()) == erg.inWindow);
        std::string erste;
        for (const double f : ersteFrequenzen) erste += std::to_string(f) + " ";
        MESSAGE(l->name(), ": bis ", bisHz, " Hz ", erg.frequenciesHz.size(), " Moden (gezaehlt ", erg.inWindow, "), ", erg.factorizations,
                " Zerlegungen (", erg.decompositionSeconds, " s), Rest ", erg.largestResidual, ", ", erg.seconds, " s, Spitze ", spitzeMB(),
                " MB; erste Frequenzen ", erste);
    }
}
