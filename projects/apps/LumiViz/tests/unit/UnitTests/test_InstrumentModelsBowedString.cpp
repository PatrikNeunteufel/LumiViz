/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBowedString.cpp
 * @brief  Stage 36-4: the bowed string as the sum of its modes (`InstrumentModels/bow`); docs/audio/Instrumente_IC_Konzept.md
 *         §6b, BO7 a to BO10 a, BO17 a
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. Measured on the ringing string where possible, not on its coefficients: pitch
 * and decay per partial, vibrato and bend there and back, the jump of a legato, the body at the bridge against the closed
 * solution, the slip-stick motion under a simple friction law. `LUMIVIZ_36_4_TIME=1` reports the computing time.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/bow/Strings.hpp"
#include "InstrumentModels/common/Avx.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

namespace kb = lumi::core_models::bow;

namespace
{

using cplx = std::complex<double>;
constexpr double kPi = std::numbers::pi, kRate = 96000.0;
constexpr kb::Instrument kAll[] = {kb::Instrument::Violin, kb::Instrument::Viola, kb::Instrument::Cello, kb::Instrument::Bass};
const std::string kNames[] = {"violin", "viola", "cello", "bass"};

double lengthAt(const kb::InstrumentString& s, double semitones) { return s.length * std::exp2(-semitones / 12.0); }
double db(double energyRatio) { return 10.0 * std::log10(energyRatio); }

/// Pulls the string at the bow for `ticks` with a half sine of force.
void pull(kb::BowedString& s, int ticks, double newton = 1.0)
{
    for (int i = 0; i < ticks; ++i)
    {
        (void)s.approach();
        (void)s.apply(newton * std::sin(kPi * i / ticks));
    }
}

void ring(kb::BowedString& s, int ticks)
{
    for (int i = 0; i < ticks; ++i)
    {
        (void)s.approach();
        (void)s.apply(0.0);
    }
}

/// The share of e^(i ω t) in `x` from `from` on, Hann window over `n`.
cplx share(const std::vector<double>& x, std::size_t from, std::size_t n, double hz)
{
    const cplx step = std::polar(1.0, -2.0 * kPi * hz / kRate);
    cplx turn = 1.0, sum = 0.0;
    for (std::size_t i = 0; i < n; ++i, turn *= step) sum += x[from + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n))) * turn;
    return sum;
}

}  // namespace

TEST_CASE("InstrumentModels 36-4 bowed string: every partial of all 16 strings sounds at its pitch and decays at its rate")
{
    for (int i = 0; i < 4; ++i)
        for (const kb::InstrumentString& s : kb::stringsOf(kAll[i]))
            for (const int position : {0, 12, s.highest})
            {
                CAPTURE(kNames[i]);
                CAPTURE(s.openKey);
                CAPTURE(position);
                const double length = lengthAt(s, position);
                kb::BowedString string(s.values, s.torsion, s.length, 0.031 * length, kRate);
                string.jumpTo(length);
                const auto values = kb::stoppedValues(s.values, s.length, length);
                pull(string, 12);
                const std::size_t n = 24000, hop = 6000;  // 250 ms
                std::vector<double> force(n + hop);
                for (double& f : force)
                {
                    (void)string.approach();
                    f = string.apply(0.0);
                }
                double worstCent = 0.0, worstDecay = 0.0;
                int counted = 0;
                for (int p = 1; p <= string.transverseModes(); ++p)
                {
                    const double omega = kb::modeOmega(values, length, p), decay = kb::modeDecay(values, length, p);
                    if (decay > 100.0 || omega > 2.0 * kPi * kb::BowedString::kBandPass) break;
                    const double hz = omega / (2.0 * kPi);
                    // two windows: the turn of the phase against e^(i ω t) gives the pitch, the magnitude the decay
                    const cplx r = share(force, hop, n, hz) / share(force, 0, n, hz) * std::polar(1.0, -omega * static_cast<double>(hop) / kRate);
                    const double seconds = static_cast<double>(hop) / kRate;
                    worstCent = std::max(worstCent, std::abs(1200.0 / std::numbers::ln2 * std::arg(r) / seconds / omega));
                    worstDecay = std::max(worstDecay, std::abs(-std::log(std::abs(r)) / seconds - decay));
                    ++counted;
                }
                CHECK(counted >= (position < 24 ? 3 : 1));  // the finger takes the upper partials of the highest notes
                CHECK(worstCent < 0.5);   // required: 3 cents
                CHECK(worstDecay < 0.5);  // 1/s; at 100 1/s and more a partial no longer counts (UL2 a)
            }
}

TEST_CASE("InstrumentModels 36-4 bowed string: the open strings are in tune and the string alone rings no shorter than the recordings")
{
    // the median T60 of the plucked fundamentals per string (Iowa, 2026-12-26_S311_ziele_kennzahlen.md §8, H1); the body
    // only takes energy, so the string alone must ring longer
    const double measured[4][4] = {{0.61, 0.55, 0.65, 0.71}, {0.65, 0.75, 0.45, 0.46}, {1.18, 1.19, 0.76, 0.78}, {1.22, 1.48, 1.31, 1.25}};
    for (int i = 0; i < 4; ++i)
    {
        const auto strings = kb::stringsOf(kAll[i]);
        REQUIRE(strings.size() == 4);
        for (std::size_t j = 0; j < 4; ++j)
        {
            const kb::InstrumentString& s = strings[j];
            CAPTURE(kNames[i]);
            CAPTURE(s.openKey);
            const double hz = 440.0 * std::exp2((s.openKey - 69) / 12.0);
            CHECK(std::sqrt(s.values.tension / s.values.mass) / (2.0 * s.length) == doctest::Approx(hz).epsilon(1e-6));
            CHECK(std::abs(1200.0 * std::log2(kb::modeOmega(s.values, s.length, 1) / (2.0 * kPi * hz))) < 0.5);
            CHECK(6.91 / kb::modeDecay(s.values, s.length, 1) > measured[i][j]);
        }
    }
}

TEST_CASE("InstrumentModels 36-5 bowed string: the finger takes energy from stopped notes only (BO17 a)")
{
    // Decay of the ringing string, with the finger against without, in dB per period. Expected: the fit to the plucked notes
    // of Iowa, 0.100 dB n (f1 / f1 open)^0.52 (2026-12-28_S317_abklingen_finger.md §5), not the formula of the core.
    const auto rates = [](const kb::InstrumentString& s, double length, const kb::Finger& finger) {
        kb::BowedString string(s.values, s.torsion, s.length, 0.031 * length, kRate, {}, finger);
        string.jumpTo(length);
        pull(string, 12);
        const std::size_t n = 24000, hop = 4800;
        std::vector<double> force(n + hop);
        for (double& f : force)
        {
            (void)string.approach();
            f = string.apply(0.0);
        }
        std::vector<double> perPeriod;
        const double f1 = kb::modeOmega(s.values, length, 1) / (2.0 * kPi);
        for (int p = 1; p <= 4; ++p)
        {
            const double hz = kb::modeOmega(s.values, length, p) / (2.0 * kPi);
            perPeriod.push_back(-20.0 * std::log10(std::abs(share(force, hop, n, hz) / share(force, 0, n, hz))) * kRate / static_cast<double>(hop) / f1);
        }
        return perPeriod;
    };
    for (int i = 0; i < 4; ++i)
        for (const kb::InstrumentString& s : kb::stringsOf(kAll[i]))
        {
            CAPTURE(kNames[i]);
            CAPTURE(s.openKey);
            CHECK(rates(s, s.length, {}) == rates(s, s.length, kb::Finger{0.0}));                          // open: the same bits
            CHECK(rates(s, s.length * (1.0 - 1e-12), {})[0] == doctest::Approx(rates(s, s.length, {})[0]));  // a rounding is no finger
            for (const int position : {1, 7, 12})
            {
                CAPTURE(position);
                const double length = lengthAt(s, position);
                const auto with = rates(s, length, {}), without = rates(s, length, kb::Finger{0.0});
                for (int p = 1; p <= 4; ++p)
                {
                    CAPTURE(p);
                    CHECK(with[static_cast<std::size_t>(p - 1)] - without[static_cast<std::size_t>(p - 1)] ==
                          doctest::Approx(0.100 * p * std::exp2(position * 0.52 / 12.0)).epsilon(0.03));
                }
            }
        }
    // the finger leaves again: back on the open string the loss is the old one
    const kb::InstrumentString& s = kb::stringsOf(kb::Instrument::Cello)[2];
    kb::BowedString there(s.values, s.torsion, s.length, 0.05, kRate), open(s.values, s.torsion, s.length, 0.05, kRate);
    there.jumpTo(lengthAt(s, 5.0));
    there.jumpTo(s.length);
    pull(there, 12);
    pull(open, 12);
    ring(there, 24000);
    ring(open, 24000);
    CHECK(there.energy() == doctest::Approx(open.energy()).epsilon(1e-9));
}

TEST_CASE("InstrumentModels 36-4 bowed string: vibrato and bend there and back change no level (GW5 a)")
{
    for (int i = 0; i < 4; ++i)
        for (const kb::InstrumentString& s : kb::stringsOf(kAll[i]))
        {
            CAPTURE(kNames[i]);
            CAPTURE(s.openKey);
            // without loss: what changes comes from the glide
            auto values = s.values;
            values.lossInner = values.lossBending = values.lossAir = 0.0;
            kb::Torsion torsion = s.torsion;
            torsion.quality = 1e12;
            const double from = lengthAt(s, 5.0);
            for (const bool bend : {false, true})
            {
                CAPTURE(bend);
                kb::BowedString string(values, torsion, s.length, 0.0713 * from, kRate, {}, kb::Finger{0.0});
                string.jumpTo(from);
                pull(string, 8);
                ring(string, 1);  // the last force has gone
                const int modes = string.transverseModes();
                std::vector<double> before;
                for (int n = 1; n <= modes; ++n) before.push_back(string.modeEnergy(n));
                const int ticks = 57600;  // 0.6 s: a vibrato of 5 Hz, 30 cents; a bend up by 200 cents and back
                for (int t = 0; t < ticks; t += 24)
                {
                    const double w = static_cast<double>(t + 24) / ticks;
                    const double cent = bend ? 200.0 * std::sin(kPi * w) : 30.0 * std::sin(6.0 * kPi * w);
                    string.glideTo(from * std::exp2(-cent / 1200.0));
                    ring(string, 24);
                }
                CHECK(string.length() == doctest::Approx(from).epsilon(1e-12));
                double worst = 0.0;
                for (int n = 1; n <= modes; ++n)
                {
                    // a mode that left the band in between is silent afterwards; below it nothing may change
                    if (kb::modeOmega(values, from * std::exp2(-200.0 / 1200.0), n) > 2.0 * kPi * kb::BowedString::kBandPass) break;
                    const double e = before[static_cast<std::size_t>(n - 1)];
                    if (e > 0.0) worst = std::max(worst, std::abs(db(string.modeEnergy(n) / e)));
                }
                CHECK(worst < 1e-6);
            }
        }
}

TEST_CASE("InstrumentModels 36-4 bowed string: a glide turns up at the frequency of the new length")
{
    const kb::InstrumentString& s = kb::stringsOf(kb::Instrument::Cello)[1];
    kb::BowedString glided(s.values, s.torsion, s.length, 0.05, kRate), fresh(s.values, s.torsion, s.length, 0.05, kRate);
    const double to = lengthAt(s, 7.0);
    for (int i = 1; i <= 400; ++i) glided.glideTo(lengthAt(s, 7.0 * i / 400.0));
    fresh.jumpTo(to);
    CHECK(glided.length() == doctest::Approx(to));
    glided.jumpTo(to);  // no change: the same length
    CHECK(glided.admittance() == doctest::Approx(fresh.admittance()).epsilon(1e-9));
    pull(glided, 40);
    pull(fresh, 40);
    double worst = 0.0, largest = 0.0;
    for (int i = 0; i < 9600; ++i)
    {
        (void)glided.approach();
        (void)fresh.approach();
        const double a = glided.apply(0.0), b = fresh.apply(0.0);
        worst = std::max(worst, std::abs(a - b));
        largest = std::max(largest, std::abs(b));
    }
    CHECK(worst < 1e-8 * largest);
}

TEST_CASE("InstrumentModels 36-4 bowed string: the jump of a legato adds no energy and the shape goes on")
{
    for (int i = 0; i < 4; ++i)
        for (const kb::InstrumentString& s : kb::stringsOf(kAll[i]))
        {
            CAPTURE(kNames[i]);
            CAPTURE(s.openKey);
            double most = -300.0, least = 300.0;
            for (const int interval : {1, 2, 7, 12})
                for (const bool up : {true, false})
                    for (const int later : {0, 37, 411})
                    {
                        const double low = lengthAt(s, 3.0), high = lengthAt(s, 3.0 + interval);
                        kb::BowedString string(s.values, s.torsion, s.length, 0.1 * high, kRate);
                        string.jumpTo(up ? low : high);
                        // the bow drives with a sawtooth of the period of the string: roughly the shape of a bowed string
                        const double period = kRate * 2.0 * kPi / kb::modeOmega(s.values, up ? low : high, 1);
                        for (int t = 0; t < 9600 + later; ++t)
                        {
                            (void)string.approach();
                            (void)string.apply(0.2 * (std::fmod(t, period) / period - 0.5));
                        }
                        const double before = string.energy();
                        string.jumpTo(up ? high : low);
                        const double change = db(string.energy() / before);
                        most = std::max(most, change), least = std::min(least, change);
                    }
            MESSAGE(kNames[i] << " " << s.openKey << ": energy after a jump " << least << " to " << most << " dB");
            CHECK(most < 1e-9);
        }
}

TEST_CASE("InstrumentModels 36-4 bowed string: a body at the bridge against the closed solution, and it takes energy only")
{
    struct Case
    {
        kb::Instrument instrument;
        std::size_t string;
        double position;
        kb::BodyMode mode;
        kb::Finger finger = {};
        double mute = 0.0;  // kg, 36-8c
    };
    // strong single modes, near a partial and away from it: Hz, 1 / Q, 1 / √kg
    const std::vector<Case> cases = {{kb::Instrument::Cello, 2, 3.0, {174.6, 1.0 / 40.0, 1.0 / std::sqrt(0.12)}},
                                     {kb::Instrument::Cello, 0, 0.0, {95.0, 1.0 / 15.0, 1.0 / std::sqrt(0.05)}},
                                     {kb::Instrument::Violin, 0, 0.0, {280.0, 1.0 / 20.0, 1.0 / std::sqrt(0.03)}},
                                     {kb::Instrument::Bass, 3, 29.0, {600.0, 1.0 / 8.0, 1.0 / std::sqrt(0.05)}, kb::Finger{0.0}},
                                     {kb::Instrument::Violin, 0, 0.0, {280.0, 1.0 / 20.0, 1.0 / std::sqrt(0.03)}, {}, 0.0064},
                                     {kb::Instrument::Violin, 0, 0.0, {1200.0, 1.0 / 20.0, 1.0 / std::sqrt(0.01)}, {}, 0.02}};  // with the finger no partial lasts for the window
    for (const Case& c : cases)
    {
        const kb::InstrumentString& s = kb::stringsOf(c.instrument)[c.string];
        const double length = lengthAt(s, c.position);
        CAPTURE(s.openKey);
        const auto values = kb::stoppedValues(s.values, s.length, length, c.finger);
        kb::BowedString string(s.values, {}, s.length, 0.37 * length, kRate, {c.mode}, c.finger);
        string.setMute(c.mute);
        string.jumpTo(length);
        pull(string, 12);
        const std::size_t n = 24000, hop = 2400;
        std::vector<double> v;
        double early = 0.0;
        for (std::size_t t = 0; t < n + hop; ++t)
        {
            (void)string.approach();
            (void)string.apply(0.0);
            v.push_back(string.bridgeVelocity());
            if (t == 200) early = string.energy();
        }
        CHECK(string.energy() < early);
        // the root of 1 = Y_body(λ) F(λ) near each partial, by the secant method
        double worstCent = 0.0, worstDecay = 0.0;
        int compared = 0;
        for (int p = 1; p <= 8; ++p)
        {
            const double own = kb::modeOmega(values, length, p), decay = kb::modeDecay(values, length, p);
            if (own > 2.0 * kPi * 5000.0) break;
            const double w0 = 2.0 * kPi * c.mode.hz;
            // next to the mode of the body two partials beat within the window: compared by eigenvalues in
            // proben/2026-12-27_S314_schleife/koppel.py (cello D at F3: 0.02 cents, 0.1 %)
            if (std::abs(own / w0 - 1.0) < 0.15) continue;
            const double root = std::sqrt(0.5 * s.values.mass * length);
            const auto equation = [&](cplx l) {
                // bridge displacement y = Y_b F, F = Σ (string modes) − (T / L) y; each fixed mode is driven by −m λ² y / k
                const cplx open = c.mode.shape * c.mode.shape / (l * l + c.mode.loss * w0 * l + w0 * w0);
                const cplx body = open / (1.0 + c.mute * l * l * open);  // with the mass of the mute at the bridge
                cplx sum = -s.values.tension / length;
                for (int j = 1; j <= string.transverseModes(); ++j)
                {
                    const double kj = j * kPi / length, wj = kb::modeOmega(values, length, j), sj = kb::modeDecay(values, length, j);
                    const double g = s.values.mass / kj / root;
                    sum -= g * wj * wj * g * l * l / (l * l + 2.0 * sj * l + wj * wj);
                }
                return (1.0 - body * sum) * (l * l + 2.0 * decay * l + own * own) / (own * own);  // without the pole of the partial
            };
            cplx l(-decay - 1.0, own * 1.0005), last(-decay, own * 0.9995), fLast = equation(last);
            for (int step = 0; step < 60 && std::abs(l - last) > 1e-9 * own; ++step)
            {
                const cplx f = equation(l), next = l - f * (l - last) / (f - fLast);
                last = l, fLast = f, l = next;
            }
            if (std::abs(l.imag() - own) > 0.03 * own || -l.real() > 25.0) continue;  // another root, or gone within the window
            ++compared;
            const double seconds = static_cast<double>(hop) / kRate, hz = l.imag() / (2.0 * kPi);
            const cplx r = share(v, hop, n, hz) / share(v, 0, n, hz) * std::polar(1.0, -l.imag() * seconds);
            worstCent = std::max(worstCent, std::abs(1200.0 / std::numbers::ln2 * std::arg(r) / seconds / l.imag()));
            worstDecay = std::max(worstDecay, std::abs(-std::log(std::abs(r)) / seconds + l.real()) / -l.real());
        }
        CHECK(compared >= 3);
        MESSAGE(s.openKey << ": " << compared << " partials, at most " << worstCent << " cents, decay " << 100.0 * worstDecay << " %");
        CHECK(worstCent < 1.0);
        CHECK(worstDecay < 0.05);
    }
}

TEST_CASE("InstrumentModels 36-4 bowed string: under the bow like the test bench S312, one slip per period")
{
    // cello G2 after van Walstijn et al. 2026 Tab. 1, from rest, friction curve Galluzzo et al. 2017 Eq. (1), 1 N, 5 cm/s.
    // The friction of the core follows in 36-7. Reference: the travelling-wave bench, an independent calculation
    // (proben/2026-12-27_S314_schleife/teiltoene.py): amplitude of the partials 1 to 10 of the bridge force, N.
    constexpr double kBench[] = {0.49965, 0.25119, 0.16923, 0.12883, 0.10495, 0.08653, 0.08095, 0.07346, 0.06788, 0.06126};
    constexpr double kBenchHz = 97.5832;
    lumi::core_models::roundtrip::StringValues g2;
    const double radius = 0.487e-3, length = 0.7, twist = 2.9e-4, inertia = 4.2e-10;
    g2.tension = 161.0, g2.mass = 11503.0 * kPi * radius * radius, g2.bendingStiffness = 6.5e-4;
    g2.lossInner = 7.0e-4, g2.lossBending = 0.25, g2.lossAir = 0.02;
    const double torsional = std::sqrt(twist / inertia);
    const kb::Torsion torsion{torsional / std::sqrt(g2.tension / g2.mass), twist / (radius * radius * torsional) / std::sqrt(g2.tension * g2.mass), 30.0};
    const auto curve = [](double v) { return 0.4 * std::exp(-std::abs(v) / 0.01) + 0.45 * std::exp(-std::abs(v) / 0.1) + 0.35; };
    const double bow = 0.05, normal = 1.0;
    kb::BowedString string(g2, torsion, length, 0.075 * length, kRate);
    std::vector<double> bridge;
    int slips = 0;
    bool sticking = true;
    const int ticks = 288000, counted = 96000;
    for (int t = 0; t < ticks; ++t)
    {
        const double free = string.approach(), g = string.admittance();
        double f = (bow - free) / g;
        // hysteresis: a sliding string goes on sliding while the curve has a sliding solution
        bool sticks = std::abs(f) <= normal * curve(0.0);
        if (!sticks || !sticking)
        {
            // v = free + g f with f = ±N µ(v − bow), the root nearest to the free string
            const double sign = bow > free ? 1.0 : -1.0;
            const auto rest = [&](double v) { return sign * (v - free) - g * normal * curve(v - bow); };
            const int steps = 400;
            for (int i = 1; i <= steps; ++i)
            {
                double b = free + (bow - free) * i / steps, a = free + (bow - free) * (i - 1) / steps;
                if (rest(b) < 0.0) continue;
                for (int j = 0; j < 40; ++j)
                {
                    const double mid = 0.5 * (a + b);
                    (rest(mid) >= 0.0 ? b : a) = mid;
                }
                f = (b - free) / g;
                sticks = false;
                break;
            }
        }
        bridge.push_back(string.apply(f));
        if (t >= ticks - counted && sticking && !sticks) ++slips;
        sticking = sticks;
    }
    const std::size_t n = 24000, hop = 2400, from = bridge.size() - n - hop;
    double hz = 98.0;
    for (int i = 0; i < 3; ++i)
        hz += std::arg(share(bridge, from + hop, n, hz) / share(bridge, from, n, hz) * std::polar(1.0, -2.0 * kPi * hz * static_cast<double>(hop) / kRate)) *
              kRate / (2.0 * kPi * static_cast<double>(hop));
    double worst = 0.0;
    for (int p = 1; p <= 10; ++p)
        worst = std::max(worst, std::abs(20.0 * std::log10(std::abs(share(bridge, from, n, p * hz)) * 4.0 / static_cast<double>(n) / kBench[p - 1])));
    MESSAGE("slips " << slips << " in one second at " << hz << " Hz, partials 1 to 10 at most " << worst << " dB from the bench");
    CHECK(std::abs(slips - hz) < 1.5);
    CHECK(std::abs(1200.0 * std::log2(hz / kBenchHz)) < 3.0);
    CHECK(worst < 1.0);
}

TEST_CASE("InstrumentModels 36-4 bowed string: scalar and AVX give the same bits")
{
    if (!lumi::core_models::avxPossible())
    {
        MESSAGE("no AVX on this machine: not compared");
        return;
    }
    const kb::InstrumentString& s = kb::stringsOf(kb::Instrument::Viola)[0];
    std::vector<double> out[2];
    for (const int path : {0, 1})
    {
        lumi::core_models::setTickPath(path == 0 ? lumi::core_models::SimdSelection::Scalar : lumi::core_models::SimdSelection::Avx);
        kb::BowedString string(s.values, s.torsion, s.length, 0.031, kRate, {{230.0, 0.03, 4.0}});
        for (int t = 0; t < 4000; ++t)
        {
            if (t % 24 == 0) string.glideTo(s.length * std::exp2(-t / 24000.0));
            out[path].push_back(string.approach());
            out[path].push_back(string.apply(0.3 * std::sin(0.013 * t)));
        }
    }
    lumi::core_models::setTickPath(lumi::core_models::SimdSelection::Automatic);
    CHECK(out[0] == out[1]);
}

TEST_CASE("InstrumentModels 36-4 bowed string: values that cannot sound are refused")
{
    const kb::InstrumentString& s = kb::stringsOf(kb::Instrument::Violin)[0];
    CHECK_THROWS_AS(kb::BowedString(s.values, s.torsion, 0.0, 0.03, kRate), std::invalid_argument);
    CHECK_THROWS_AS(kb::BowedString(s.values, s.torsion, s.length, 0.03, 22050.0), std::invalid_argument);
    CHECK_THROWS_AS(kb::BowedString({}, s.torsion, s.length, 0.03, kRate), std::invalid_argument);
    kb::BowedString string(s.values, s.torsion, s.length, 0.03, kRate);
    string.glideTo(2.0 * s.length);
    CHECK(string.length() == s.length);
}

TEST_CASE("InstrumentModels 36-4 bowed string: computing time (numbers only)")
{
    if (std::getenv("LUMIVIZ_36_4_TIME") == nullptr)
    {
        MESSAGE("LUMIVIZ_36_4_TIME not set: not measured");
        return;
    }
    for (int i = 0; i < 4; ++i)
        for (const kb::InstrumentString& s : kb::stringsOf(kAll[i]))
        {
            kb::BowedString string(s.values, s.torsion, s.length, 0.1 * s.length, kRate);
            double best[2] = {1e9, 1e9};
            for (int run = 0; run < 6; ++run)
            {
                const bool vibrato = run % 2 == 1;
                pull(string, 8);
                const auto start = std::chrono::steady_clock::now();
                for (int t = 0; t < 48000; t += 24)
                {
                    if (vibrato) string.glideTo(s.length * std::exp2(-(20.0 + 20.0 * std::sin(t * 4e-4)) / 1200.0));
                    ring(string, 24);
                }
                best[vibrato ? 1 : 0] = std::min(best[vibrato ? 1 : 0], std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            }
            MESSAGE(kNames[i] << " " << s.openKey << ": " << string.transverseModes() << " + " << string.torsionModes() << " modes, " << 200.0 * best[0]
                              << " % of real time, with vibrato " << 200.0 * best[1] << " %");
        }
}
