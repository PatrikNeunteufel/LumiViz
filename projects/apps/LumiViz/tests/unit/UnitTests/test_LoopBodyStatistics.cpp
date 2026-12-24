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

kp::StatisticalPart part(double density, double rise)
{
    kp::StatisticalPart st;
    st.fromHz = 5000.0;
    st.toHz = 20000.0;
    st.density = density;
    st.rise = rise;
    st.bridgeSpread = {0.5, 2.0, 0.0};
    st.listeningMagnitude = {0.01, 0.003};
    st.seed = 4711;
    return st;
}

/// Gerechnete Moden mit bekannter Dichte n(f) = n0 + s (f − f0) zwischen f0 und f1, Formwerte
/// abwechselnd ±a, Gewichte vom Betrag g.
std::vector<kp::ModeInBody> computed(double f0, double f1, double n0, double s, double a, double g)
{
    std::vector<kp::ModeInBody> modes;
    for (double f = f0; f < f1;)
    {
        kp::ModeInBody m;
        m.frequencyHz = f;
        m.atBridgePoint = {modes.size() % 2 ? a : -a};
        m.radiation = {std::polar(g, 0.3 * static_cast<double>(modes.size()))};
        modes.push_back(m);
        f += 1.0 / (n0 + s * (f - f0));
    }
    return modes;
}

}  // namespace

TEST_CASE("Loop body 31c-5c Random")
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
    int outside = 0;
    for (int i = 0; i < n; ++i)
    {
        const double r = z.rayleigh();
        s1 += r;
        s2 += r * r;
        const double x = z.normal();
        g1 += x;
        g2 += x * x;
        const double u = z.uniform();
        outside += (u > 0.0 && u < 1.0) ? 0 : 1;
        u1 += u;
    }
    CHECK(outside == 0);
    const double mean = s1 / n, variance = s2 / n - mean * mean;
    CHECK(mean == doctest::Approx(1.0).epsilon(0.01));
    CHECK(variance == doctest::Approx(4.0 / std::numbers::pi - 1.0).epsilon(0.03));
    CHECK(std::abs(g1 / n) < 0.01);
    CHECK(g2 / n == doctest::Approx(1.0).epsilon(0.01));
    CHECK(u1 / n == doctest::Approx(0.5).epsilon(0.01));
}

TEST_CASE("Loop body 31c-5c Drawing")
{
    const kp::StatisticalPart st = part(0.23, 1.6e-5);  // wie der Steinway am oberen Ende
    const auto modes = kp::drawModes(st);
    // so viele Moden wie ∫n df = n0 Δf + s Δf²/2
    const double df = st.toHz - st.fromHz;
    const double target = st.density * df + st.rise * df * df / 2.0;
    MESSAGE(modes.size(), " modes drawn, expected ", target);
    CHECK(static_cast<double>(modes.size()) == doctest::Approx(target).epsilon(0.03));
    REQUIRE(modes.size() > 100);
    CHECK(modes.front().frequencyHz > st.fromHz);
    CHECK(modes.back().frequencyHz < st.toHz);

    // Abstaende auf die oertliche Dichte normiert: Rayleigh (Mittel 1, Varianz 4/π − 1)
    double s1 = 0.0, s2 = 0.0;
    for (std::size_t i = 1; i < modes.size(); ++i)
    {
        const double x = (modes[i].frequencyHz - modes[i - 1].frequencyHz) * st.densityAt(modes[i - 1].frequencyHz);
        s1 += x;
        s2 += x * x;
    }
    const double n = static_cast<double>(modes.size() - 1);
    CHECK(s1 / n == doctest::Approx(1.0).epsilon(0.03));
    CHECK(s2 / n - (s1 / n) * (s1 / n) == doctest::Approx(4.0 / std::numbers::pi - 1.0).epsilon(0.1));

    // Formwerte: Streuung je Stegpunkt, Mittel 0; Gewichte: fester Betrag, Phase gestreut
    std::vector<double> q(3, 0.0), m(3, 0.0);
    std::complex<double> phase{0.0, 0.0};
    int wrongButton = 0;  // Groesse, Betrag oder Daempfung daneben
    for (const kp::ModeInBody& mode : modes)
    {
        if (mode.atBridgePoint.size() != 3 || mode.radiation.size() != 2)
        {
            ++wrongButton;
            continue;
        }
        for (std::size_t j = 0; j < 3; ++j)
        {
            q[j] += mode.atBridgePoint[j] * mode.atBridgePoint[j];
            m[j] += mode.atBridgePoint[j];
        }
        wrongButton += std::abs(std::abs(mode.radiation[0]) - 0.01) > 1e-12 ? 1 : 0;
        wrongButton += std::abs(std::abs(mode.radiation[1]) - 0.003) > 1e-12 ? 1 : 0;
        wrongButton += std::abs(mode.lossFactor - st.damping.lossFactor(mode.frequencyHz)) > 1e-15 ? 1 : 0;
        phase += mode.radiation[0] / std::abs(mode.radiation[0]);
    }
    CHECK(wrongButton == 0);
    const double nm = static_cast<double>(modes.size());
    CHECK(std::sqrt(q[0] / nm) == doctest::Approx(0.5).epsilon(0.05));
    CHECK(std::sqrt(q[1] / nm) == doctest::Approx(2.0).epsilon(0.05));
    CHECK(q[2] == 0.0);
    CHECK(std::abs(m[0] / nm) < 0.05 * 0.5);
    CHECK(std::abs(phase) / nm < 0.05);

    // derselbe Samen: dieselben Moden; ein anderer: andere
    // S304: ein weiterer Steg zieht aus einer eigenen Folge — die Moden und die Punkte des Hauptstegs bleiben dieselben
    {
        kp::StatisticalPart twoBridges = st;
        twoBridges.bridgeSpread.push_back(1.5);
        const auto more = kp::drawModes(twoBridges, st.bridgeSpread.size());
        REQUIRE(more.size() == modes.size());
        int different = 0;
        double sum = 0.0;
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            kp::ModeInBody without = more[i];
            sum += without.atBridgePoint.back() * without.atBridgePoint.back();
            without.atBridgePoint.pop_back();
            different += without == modes[i] ? 0 : 1;
        }
        CHECK(different == 0);
        CHECK(std::sqrt(sum / static_cast<double>(modes.size())) == doctest::Approx(1.5).epsilon(0.15));
    }
    const auto again = kp::drawModes(st);
    REQUIRE(again.size() == modes.size());
    int different0 = 0;
    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        different0 += (again[i].frequencyHz == modes[i].frequencyHz && again[i].atBridgePoint == modes[i].atBridgePoint &&
                    again[i].radiation == modes[i].radiation)
                       ? 0
                       : 1;
    }
    CHECK(different0 == 0);
    kp::StatisticalPart different = st;
    different.seed = 4712;
    CHECK(kp::drawModes(different).front().frequencyHz != modes.front().frequencyHz);

    // leer: keine Dichte, kein Bereich
    CHECK(kp::drawModes(part(0.0, 0.0)).empty());
    kp::StatisticalPart inverted = st;
    inverted.toHz = st.fromHz;
    CHECK(kp::drawModes(inverted).empty());
}

TEST_CASE("Loop body KQ35 Drawing with direction at the bridge")
{
    const kp::StatisticalPart without = part(0.02, 0.0);
    const auto vertical = kp::drawModes(without);
    REQUIRE(vertical.size() > 100);
    int skewed = 0;
    for (const kp::ModeInBody& m : vertical) skewed += m.bridgeAngleDegrees == 0.0 ? 0 : 1;
    CHECK(skewed == 0);

    // KQ35-2 a: mit einem Winkel traegt jede gezogene Mode ihn, Vorzeichen gezogen (etwa je zur Haelfte)
    kp::StatisticalPart with = without;
    with.bridgeAngleDegrees = 12.75;
    const auto rotated = kp::drawModes(with);
    REQUIRE(rotated.size() > 100);
    int plus = 0, wrongButton = 0;
    for (const kp::ModeInBody& m : rotated)
    {
        wrongButton += std::abs(std::abs(m.bridgeAngleDegrees) - 12.75) < 1e-15 ? 0 : 1;
        plus += m.bridgeAngleDegrees > 0.0 ? 1 : 0;
    }
    CHECK(wrongButton == 0);
    CHECK(static_cast<double>(plus) / static_cast<double>(rotated.size()) == doctest::Approx(0.5).epsilon(0.2));
    // senkrecht und parallel: φ cos, φ sin
    const kp::ModeInBody& first = rotated.front();
    const double rad = first.bridgeAngleDegrees * std::numbers::pi / 180.0;
    CHECK(first.verticalAt(1) == doctest::Approx(first.atBridgePoint[1] * std::cos(rad)).epsilon(1e-15));
    CHECK(first.parallelAm(1) == doctest::Approx(first.atBridgePoint[1] * std::sin(rad)).epsilon(1e-15));
    CHECK(vertical.front().verticalAt(1) == vertical.front().atBridgePoint[1]);  // Winkel 0: Bit fuer Bit
    CHECK(vertical.front().parallelAm(1) == 0.0);

    // KQ35-1 a: dazu je Mode eine zweite nur parallel zur Decke — zwischen ihr und der naechsten, Daempfung wie sie,
    // ohne Abstrahlung, Formwert = Anteil mal ihr senkrechter Formwert; die uebrigen Moden bleiben, wie sie waren
    kp::StatisticalPart doubled = with;
    doubled.parallelShare = 0.4;
    const auto all = kp::drawModes(doubled);
    REQUIRE(all.size() == 2 * rotated.size() - 1);
    int beside = 0;
    for (std::size_t i = 0; i < rotated.size(); ++i)
    {
        beside += all[2 * i] == rotated[i] ? 0 : 1;
        if (i + 1 == rotated.size()) break;
        const kp::ModeInBody& p = all[2 * i + 1];
        beside += p.bridgeAngleDegrees == 90.0 ? 0 : 1;
        beside += p.frequencyHz == 0.5 * (rotated[i].frequencyHz + rotated[i + 1].frequencyHz) ? 0 : 1;
        beside += p.lossFactor == rotated[i].lossFactor ? 0 : 1;
        beside += (p.radiation.size() == 2 && p.radiation[0] == std::complex<double>{0.0, 0.0}) ? 0 : 1;
        beside += (p.atBridgePoint.size() == 3 && p.atBridgePoint[1] == 0.4 * rotated[i].verticalAt(1)) ? 0 : 1;
        beside += std::abs(p.verticalAt(1)) < 1e-14 * std::abs(p.atBridgePoint[1]) + 1e-300 ? 0 : 1;
    }
    CHECK(beside == 0);
    // ohne Winkel und ohne Anteil: dieselben Moden wie immer
    kp::StatisticalPart parallelOnly = without;
    parallelOnly.parallelShare = 0.4;
    CHECK(kp::drawModes(parallelOnly).size() == 2 * vertical.size() - 1);
    CHECK(kp::drawModes(parallelOnly).front() == vertical.front());
}

TEST_CASE("Loop body 31c-5c Estimate")
{
    // gerechnete Moden 0 … 5 kHz mit n(f) = 0,1 + 2·10⁻⁵ (f − 2500) im Band, Formwerte ±0,8, |G| = 0,02
    const auto previous = computed(0.0, 2500.0, 0.06, 0.0, 0.3, 0.05);
    const auto band = computed(2500.0, 5000.0, 0.1, 2.0e-5, 0.8, 0.02);
    std::vector<kp::ModeInBody> all = previous;
    all.insert(all.end(), band.begin(), band.end());
    const kp::StatisticalPart st = kp::estimate(all, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1);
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
    const auto falling = computed(2500.0, 5000.0, 0.2, -1.0e-5, 0.8, 0.02);
    const kp::StatisticalPart flat = kp::estimate(falling, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1);
    CHECK(flat.rise == 0.0);
    CHECK(flat.density == doctest::Approx(static_cast<double>(falling.size()) / 2500.0).epsilon(0.02));

    // zu wenige Moden im Band: leer
    const auto few = computed(2500.0, 2550.0, 0.1, 0.0, 0.8, 0.02);
    CHECK(kp::estimate(few, 2500.0, 5000.0, 5000.0, 20000.0, kp::Damping{}, 1).density == 0.0);
}
