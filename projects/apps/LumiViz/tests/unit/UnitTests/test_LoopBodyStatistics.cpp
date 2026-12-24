/**
 ****************************************************************************************
 * @file   test_LoopKoerperStatistik.cpp
 * @brief  Loop, Stufe 31c-5c: der statistische Teil des Koerpers oberhalb der gerechneten
 *         Moden (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S146–S148: KB1 a,
 *         PL31c-5 a, ST1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung, ohne Dateien.
 *
 * - Der Zufall: derselbe Samen gibt dieselbe Folge, eine feste Folge als Bezug (auf jedem
 *   Compiler gleich), Rayleigh mit Mittel 1 und Varianz 4/π − 1, normal mit 0 und 1.
 * - Die Ziehung: Zahl der Moden wie ∫n df, Abstaende nach Rayleigh, Formwerte mit der
 *   Streuung je Stegpunkt, Gewichte mit festem Betrag und gestreuter Phase, Daempfung nach
 *   dem Gesetz; zwei Ziehungen mit demselben Samen gleich, mit anderem verschieden.
 * - Die Schaetzung aus gerechneten Moden: eine Dichte mit bekanntem Anstieg, Streuung und
 *   Betrag kommen zurueck; eine fallende Dichte wird waagrecht; zu wenige Moden: leer.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Statistics.hpp"

#include <cmath>
#include <complex>
#include <numbers>

namespace kp = lumi::body;

namespace
{

kp::StatisticalPart teil(double dichte, double anstieg)
{
    kp::StatisticalPart st;
    st.fromHz = 5000.0;
    st.toHz = 20000.0;
    st.density = dichte;
    st.rise = anstieg;
    st.bridgeSpread = {0.5, 2.0, 0.0};
    st.listeningMagnitude = {0.01, 0.003};
    st.seed = 4711;
    return st;
}

/// Gerechnete Moden mit bekannter Dichte n(f) = n0 + s (f − f0) zwischen f0 und f1, Formwerte
/// abwechselnd ±a, Gewichte vom Betrag g.
std::vector<kp::ModeInBody> gerechnet(double f0, double f1, double n0, double s, double a, double g)
{
    std::vector<kp::ModeInBody> moden;
    for (double f = f0; f < f1;)
    {
        kp::ModeInBody m;
        m.frequencyHz = f;
        m.atBridgePoint = {moden.size() % 2 ? a : -a};
        m.radiation = {std::polar(g, 0.3 * static_cast<double>(moden.size()))};
        moden.push_back(m);
        f += 1.0 / (n0 + s * (f - f0));
    }
    return moden;
}

}  // namespace

TEST_CASE("Loop Koerper 31c-5c Zufall")
{
    kp::Random a(1), b(1), c(2);
    for (int i = 0; i < 100; ++i)
    {
        const std::uint64_t x = a.next();
        CHECK(x == b.next());
        CHECK(x != c.next());
    }
    // SplitMix64 mit Samen 0: die ersten Zahlen (Bezug — aendert sich das, aendern sich alle Koerper)
    kp::Random null(0);
    CHECK(null.next() == 0xE220A8397B1DCDAFull);
    CHECK(null.next() == 0x6E789E6AA1B965F4ull);

    kp::Random z(99);
    const int n = 200000;
    double s1 = 0.0, s2 = 0.0, g1 = 0.0, g2 = 0.0, u1 = 0.0;
    int ausserhalb = 0;
    for (int i = 0; i < n; ++i)
    {
        const double r = z.rayleigh();
        s1 += r;
        s2 += r * r;
        const double x = z.normal();
        g1 += x;
        g2 += x * x;
        const double u = z.uniform();
        ausserhalb += (u > 0.0 && u < 1.0) ? 0 : 1;
        u1 += u;
    }
    CHECK(ausserhalb == 0);
    const double mittel = s1 / n, varianz = s2 / n - mittel * mittel;
    CHECK(mittel == doctest::Approx(1.0).epsilon(0.01));
    CHECK(varianz == doctest::Approx(4.0 / std::numbers::pi - 1.0).epsilon(0.03));
    CHECK(std::abs(g1 / n) < 0.01);
    CHECK(g2 / n == doctest::Approx(1.0).epsilon(0.01));
    CHECK(u1 / n == doctest::Approx(0.5).epsilon(0.01));
}

TEST_CASE("Loop Koerper 31c-5c Ziehung")
{
    const kp::StatisticalPart st = teil(0.23, 1.6e-5);  // wie der Steinway am oberen Ende
    const auto moden = kp::drawModes(st);
    // so viele Moden wie ∫n df = n0 Δf + s Δf²/2
    const double df = st.toHz - st.fromHz;
    const double soll = st.density * df + st.rise * df * df / 2.0;
    MESSAGE(moden.size(), " Moden gezogen, erwartet ", soll);
    CHECK(static_cast<double>(moden.size()) == doctest::Approx(soll).epsilon(0.03));
    REQUIRE(moden.size() > 100);
    CHECK(moden.front().frequencyHz > st.fromHz);
    CHECK(moden.back().frequencyHz < st.toHz);

    // Abstaende auf die oertliche Dichte normiert: Rayleigh (Mittel 1, Varianz 4/π − 1)
    double s1 = 0.0, s2 = 0.0;
    for (std::size_t i = 1; i < moden.size(); ++i)
    {
        const double x = (moden[i].frequencyHz - moden[i - 1].frequencyHz) * st.densityAt(moden[i - 1].frequencyHz);
        s1 += x;
        s2 += x * x;
    }
    const double n = static_cast<double>(moden.size() - 1);
    CHECK(s1 / n == doctest::Approx(1.0).epsilon(0.03));
    CHECK(s2 / n - (s1 / n) * (s1 / n) == doctest::Approx(4.0 / std::numbers::pi - 1.0).epsilon(0.1));

    // Formwerte: Streuung je Stegpunkt, Mittel 0; Gewichte: fester Betrag, Phase gestreut
    std::vector<double> q(3, 0.0), m(3, 0.0);
    std::complex<double> phase{0.0, 0.0};
    int falsch = 0;  // Groesse, Betrag oder Daempfung daneben
    for (const kp::ModeInBody& mode : moden)
    {
        if (mode.atBridgePoint.size() != 3 || mode.radiation.size() != 2)
        {
            ++falsch;
            continue;
        }
        for (std::size_t j = 0; j < 3; ++j)
        {
            q[j] += mode.atBridgePoint[j] * mode.atBridgePoint[j];
            m[j] += mode.atBridgePoint[j];
        }
        falsch += std::abs(std::abs(mode.radiation[0]) - 0.01) > 1e-12 ? 1 : 0;
        falsch += std::abs(std::abs(mode.radiation[1]) - 0.003) > 1e-12 ? 1 : 0;
        falsch += std::abs(mode.lossFactor - st.damping.lossFactor(mode.frequencyHz)) > 1e-15 ? 1 : 0;
        phase += mode.radiation[0] / std::abs(mode.radiation[0]);
    }
    CHECK(falsch == 0);
    const double nm = static_cast<double>(moden.size());
    CHECK(std::sqrt(q[0] / nm) == doctest::Approx(0.5).epsilon(0.05));
    CHECK(std::sqrt(q[1] / nm) == doctest::Approx(2.0).epsilon(0.05));
    CHECK(q[2] == 0.0);
    CHECK(std::abs(m[0] / nm) < 0.05 * 0.5);
    CHECK(std::abs(phase) / nm < 0.05);

    // derselbe Samen: dieselben Moden; ein anderer: andere
    // S304: ein weiterer Steg zieht aus einer eigenen Folge — die Moden und die Punkte des Hauptstegs bleiben dieselben
    {
        kp::StatisticalPart zweiStege = st;
        zweiStege.bridgeSpread.push_back(1.5);
        const auto mehr = kp::drawModes(zweiStege, st.bridgeSpread.size());
        REQUIRE(mehr.size() == moden.size());
        int anders = 0;
        double summe = 0.0;
        for (std::size_t i = 0; i < moden.size(); ++i)
        {
            kp::ModeInBody ohne = mehr[i];
            summe += ohne.atBridgePoint.back() * ohne.atBridgePoint.back();
            ohne.atBridgePoint.pop_back();
            anders += ohne == moden[i] ? 0 : 1;
        }
        CHECK(anders == 0);
        CHECK(std::sqrt(summe / static_cast<double>(moden.size())) == doctest::Approx(1.5).epsilon(0.15));
    }
    const auto nochmal = kp::drawModes(st);
    REQUIRE(nochmal.size() == moden.size());
    int anders0 = 0;
    for (std::size_t i = 0; i < moden.size(); ++i)
    {
        anders0 += (nochmal[i].frequencyHz == moden[i].frequencyHz && nochmal[i].atBridgePoint == moden[i].atBridgePoint &&
                    nochmal[i].radiation == moden[i].radiation)
                       ? 0
                       : 1;
    }
    CHECK(anders0 == 0);
    kp::StatisticalPart anders = st;
    anders.seed = 4712;
    CHECK(kp::drawModes(anders).front().frequencyHz != moden.front().frequencyHz);

    // leer: keine Dichte, kein Bereich
    CHECK(kp::drawModes(teil(0.0, 0.0)).empty());
    kp::StatisticalPart verkehrt = st;
    verkehrt.toHz = st.fromHz;
    CHECK(kp::drawModes(verkehrt).empty());
}

TEST_CASE("Loop Koerper KQ35 Ziehung mit Richtung am Steg")
{
    const kp::StatisticalPart ohne = teil(0.02, 0.0);
    const auto senkrecht = kp::drawModes(ohne);
    REQUIRE(senkrecht.size() > 100);
    int schief = 0;
    for (const kp::ModeInBody& m : senkrecht) schief += m.bridgeAngleDegrees == 0.0 ? 0 : 1;
    CHECK(schief == 0);

    // KQ35-2 a: mit einem Winkel traegt jede gezogene Mode ihn, Vorzeichen gezogen (etwa je zur Haelfte)
    kp::StatisticalPart mit = ohne;
    mit.bridgeAngleDegrees = 12.75;
    const auto gedreht = kp::drawModes(mit);
    REQUIRE(gedreht.size() > 100);
    int plus = 0, falsch = 0;
    for (const kp::ModeInBody& m : gedreht)
    {
        falsch += std::abs(std::abs(m.bridgeAngleDegrees) - 12.75) < 1e-15 ? 0 : 1;
        plus += m.bridgeAngleDegrees > 0.0 ? 1 : 0;
    }
    CHECK(falsch == 0);
    CHECK(static_cast<double>(plus) / static_cast<double>(gedreht.size()) == doctest::Approx(0.5).epsilon(0.2));
    // senkrecht und parallel: φ cos, φ sin
    const kp::ModeInBody& erste = gedreht.front();
    const double rad = erste.bridgeAngleDegrees * std::numbers::pi / 180.0;
    CHECK(erste.verticalAt(1) == doctest::Approx(erste.atBridgePoint[1] * std::cos(rad)).epsilon(1e-15));
    CHECK(erste.parallelAm(1) == doctest::Approx(erste.atBridgePoint[1] * std::sin(rad)).epsilon(1e-15));
    CHECK(senkrecht.front().verticalAt(1) == senkrecht.front().atBridgePoint[1]);  // Winkel 0: Bit fuer Bit
    CHECK(senkrecht.front().parallelAm(1) == 0.0);

    // KQ35-1 a: dazu je Mode eine zweite nur parallel zur Decke — zwischen ihr und der naechsten, Daempfung wie sie,
    // ohne Abstrahlung, Formwert = Anteil mal ihr senkrechter Formwert; die uebrigen Moden bleiben, wie sie waren
    kp::StatisticalPart doppelt = mit;
    doppelt.parallelShare = 0.4;
    const auto alle = kp::drawModes(doppelt);
    REQUIRE(alle.size() == 2 * gedreht.size() - 1);
    int daneben = 0;
    for (std::size_t i = 0; i < gedreht.size(); ++i)
    {
        daneben += alle[2 * i] == gedreht[i] ? 0 : 1;
        if (i + 1 == gedreht.size()) break;
        const kp::ModeInBody& p = alle[2 * i + 1];
        daneben += p.bridgeAngleDegrees == 90.0 ? 0 : 1;
        daneben += p.frequencyHz == 0.5 * (gedreht[i].frequencyHz + gedreht[i + 1].frequencyHz) ? 0 : 1;
        daneben += p.lossFactor == gedreht[i].lossFactor ? 0 : 1;
        daneben += (p.radiation.size() == 2 && p.radiation[0] == std::complex<double>{0.0, 0.0}) ? 0 : 1;
        daneben += (p.atBridgePoint.size() == 3 && p.atBridgePoint[1] == 0.4 * gedreht[i].verticalAt(1)) ? 0 : 1;
        daneben += std::abs(p.verticalAt(1)) < 1e-14 * std::abs(p.atBridgePoint[1]) + 1e-300 ? 0 : 1;
    }
    CHECK(daneben == 0);
    // ohne Winkel und ohne Anteil: dieselben Moden wie immer
    kp::StatisticalPart nurParallel = ohne;
    nurParallel.parallelShare = 0.4;
    CHECK(kp::drawModes(nurParallel).size() == 2 * senkrecht.size() - 1);
    CHECK(kp::drawModes(nurParallel).front() == senkrecht.front());
}

TEST_CASE("Loop Koerper 31c-5c Schaetzung")
{
    // gerechnete Moden 0 … 5 kHz mit n(f) = 0,1 + 2·10⁻⁵ (f − 2500) im Band, Formwerte ±0,8, |G| = 0,02
    const auto vorher = gerechnet(0.0, 2500.0, 0.06, 0.0, 0.3, 0.05);
    const auto band = gerechnet(2500.0, 5000.0, 0.1, 2.0e-5, 0.8, 0.02);
    std::vector<kp::ModeInBody> alle = vorher;
    alle.insert(alle.end(), band.begin(), band.end());
    const kp::StatisticalPart st = kp::estimate(alle, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1);
    CHECK(st.bandModes == static_cast<int>(band.size()));
    CHECK(st.rise == doctest::Approx(2.0e-5).epsilon(0.1));  // die Zaehlung in Stuecken rundet auf ganze Moden
    CHECK(st.density == doctest::Approx(0.1 + 2.0e-5 * 2500.0).epsilon(0.02));
    REQUIRE(st.bridgeSpread.size() == 1);
    CHECK(st.bridgeSpread[0] == doctest::Approx(0.8));
    REQUIRE(st.listeningMagnitude.size() == 1);
    CHECK(st.listeningMagnitude[0] == doctest::Approx(0.02));
    CHECK(st.fromHz == 5000.0);
    CHECK(st.toHz == 20000.0);

    // eine fallende Dichte wird waagrecht (die Dichte einer Platte faellt nicht)
    const auto fallend = gerechnet(2500.0, 5000.0, 0.2, -1.0e-5, 0.8, 0.02);
    const kp::StatisticalPart flach = kp::estimate(fallend, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1);
    CHECK(flach.rise == 0.0);
    CHECK(flach.density == doctest::Approx(static_cast<double>(fallend.size()) / 2500.0).epsilon(0.02));

    // zu wenige Moden im Band: leer
    const auto wenige = gerechnet(2500.0, 2550.0, 0.1, 0.0, 0.8, 0.02);
    CHECK(kp::estimate(wenige, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1).density == 0.0);
}
