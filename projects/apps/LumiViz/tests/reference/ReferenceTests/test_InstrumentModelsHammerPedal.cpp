/**
 ****************************************************************************************
 * @file   test_InstrumentModelsHammerPedal.cpp
 * @brief  Core `hammerString`, stage 31f: una corda, sostenuto and half pedal on the grand piano
 *         (docs/audio/Spielweisen_Konzept.md §4.1, UF10 a, UF11 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound, without an engine.
 *
 * - Una corda: the first string of the course gets no impulse, the hammer sees N − 1 strings (Σ share · displacement
 *   of those hit = 1/(N − 1)); a single string and a lane that is not pressed, bit for bit as without.
 * - On the tone: strike softer and longer in contact, the tail stronger (Weinreich 1977; Tan et al. ICA 2019).
 * - Through the scheduling of the app: the lane `unaCorda` sets the state per stroke, the sound has another name.
 * - Sostenuto: the note held when pressing keeps sounding undamped, the later one is damped.
 * - Half pedal (S306, HP7-2 a, HP7-3 a): level 0 and free bit for bit as without a contour; the decay times at G3 against
 *   Lehtonen, Askenfelt and Välimäki 2009, Fig. 3, measured as there
 *   (`docs/modellierung/hammer-saite/proben/2026-12-23_S305_halbpedal_abklingzeiten.py`).
 * - `LUMIVIZ_UNA_MEASUREMENT=1` (S307, 31i-4): contact, force and partials with and without una corda in the treble,
 * numbers only. ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"

#include "GrandPianoLayer.hpp"

#include <QString>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;

HammerStrike strike(int key, int velocityLevel = -8)
{
    HammerStrike a;
    a.key = key;
    a.hz = 440.0 * std::exp2((key - 69) / 12.0);
    a.velocityLevel = velocityLevel;
    a.hold = 10 * kRate;
    a.rate = kRate;
    return a;
}

double levelDb(const std::vector<float>& x, double fromS, double toS)
{
    const auto from = static_cast<std::size_t>(fromS * kRate);
    const auto to = std::min(x.size(), static_cast<std::size_t>(toS * kRate));
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) sum += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(sum / static_cast<double>(to - from) + 1e-30);
}

/// One bar of the grand piano, 120 BPM: one step is 125 ms.
lumi::loop::Loop grandPianoLoop(std::vector<lumi::loop::Note> notes)
{
    using namespace lumi::loop;
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("P");
    m.kind = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(notes);
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    return loop;
}

lumi::loop::Instrument grandPiano()
{
    lumi::loop::Instrument i;
    i.name = QStringLiteral("probe");
    i.layers = {grandpianotest::grandPianoLayer()};
    return i;
}

}  // namespace

TEST_CASE("InstrumentModels 31f Una corda: the hammer hits N - 1 strings and sees their mass (UF11 a)")
{
    CHECK(impulseUnaCorda(1, 0.3).empty());
    CHECK(impulseUnaCorda(2, 0.3) == std::vector<double>{0.0, 1.0});
    CHECK(impulseUnaCorda(3, 0.0) == std::vector<double>{0.0, 1.0, 1.0});
    CHECK(impulseUnaCorda(3, 0.25) == std::vector<double>{0.0, 1.0, 0.75});

    const double center = 2.0 * std::numbers::pi * 261.6;
    for (const int n : {2, 3})
        for (const double cent : {kUnaCordaCentMin, 0.3, 1.5})
            for (const double gamma : {0.0, 0.4})
            {
                CAPTURE(n);
                CAPTURE(cent);
                CAPTURE(gamma);
                std::vector<double> omega;
                for (int j = 0; j < n; ++j) omega.push_back(center * std::exp2(cent * (static_cast<double>(j) / (n - 1) - 0.5) / 1200.0));
                std::complex<double> hammer(0.0, 0.0);
                std::complex<double> bridge(0.0, 0.0);
                for (const PlaneMode& m : planeModes(omega, 0.2, gamma, 0.4, 0.8, 0.1, impulseUnaCorda(n, 0.0)))
                {
                    hammer += m.share * struckDisplacement(m, n, gamma);
                    bridge += m.share;
                }
                CHECK(std::abs(hammer - 1.0 / (n - 1)) < 1e-3);  // the mass of N − 1 strings
                CHECK(std::abs(bridge - 1.0) < 1e-3);              // the whole force of the hammer reaches the bridge
            }
}

TEST_CASE("InstrumentModels 31f Una corda at the tone: softer in the strike and stronger in the tail")
{
    // the string of 31d-4: since 31i-6 the uneven strike of the grand piano outweighs this at single keys (55: -0.5 dB)
    const HammerString& s = familyHammerString();
    // a single string: bit for bit as without
    REQUIRE(courseAt(s, 24) == 1);
    HammerStrike bass = strike(24);
    std::vector<float> without, with;
    computeHammerTone(s, bass, without, kRate);
    bass.unaCorda = true;
    computeHammerTone(s, bass, with, kRate);
    CHECK(without == with);

    for (const int key : {55, 60, 72})
    {
        CAPTURE(key);
        REQUIRE(courseAt(s, key) == 3);
        HammerStrike a = strike(key);
        HammerMeasurement mo, mu;
        computeHammerTone(s, a, without, 3 * kRate, &mo);
        a.unaCorda = true;
        computeHammerTone(s, a, with, 3 * kRate, &mu);
        const double front = levelDb(with, 0.0, 0.3) - levelDb(without, 0.0, 0.3);
        const double late = levelDb(with, 2.0, 3.0) - levelDb(without, 2.0, 3.0);
        MESSAGE("Key " << key << ": strike " << front << " dB, 2 to 3 s " << late << " dB, contact " << mo.contactS * 1e3 << " / "
                         << mu.contactS * 1e3 << " ms");
        CHECK(front < -0.5);
        CHECK(front > -5.0);
        CHECK(late > 0.5);
        CHECK(mu.contactS > mo.contactS);
        CHECK(mu.forcePeakN < mo.forcePeakN);
    }
}

TEST_CASE("InstrumentModels S307 Una corda in the treble: measurement (LUMIVIZ_UNA_MEASUREMENT)")
{
    if (qEnvironmentVariable("LUMIVIZ_UNA_MEASUREMENT") != QStringLiteral("1"))
    {
        MESSAGE("LUMIVIZ_UNA_MEASUREMENT=1 reports per key and velocity level partials and force spectrum with and without una corda");
        return;
    }
    const HammerString& s = defaultHammerString();
    // magnitude of the spectrum at f over the first `n` values, dB
    const auto magnitude = [](const auto& x, std::size_t n, double hz, double rate) {
        std::complex<double> z(0.0, 0.0);
        n = std::min(n, x.size());
        for (std::size_t i = 0; i < n; ++i) z += static_cast<double>(x[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate);
        return 20.0 * std::log10(std::abs(z) / rate + 1e-30);
    };
    for (const int key : {60, 72, 78, 81, 84, 87, 90, 96})
        for (const int velocityLevel : {-20, -8, 0})
        {
            HammerStrike a = strike(key, velocityLevel);
            HammerMeasurement mo, mu;
            mo.withForceContour = mu.withForceContour = true;
            std::vector<float> without, with;
            computeHammerTone(s, a, without, kRate / 2, &mo);
            a.unaCorda = true;
            computeHammerTone(s, a, with, kRate / 2, &mu);
            std::string row;
            for (const PartialModes& t : hammerPartialModes(s, a))
            {
                if (t.partial > 4) break;
                const double fine = static_cast<double>(kRate) * a.oversampling;
                const auto z1 = [](double v) { return QString::number(v, 'f', 1).toStdString(); };
                row += " | k" + std::to_string(t.partial) + " Kraft " + z1(magnitude(mo.forceN, mo.forceN.size(), t.hz, fine)) + " -> " +
                         z1(magnitude(mu.forceN, mu.forceN.size(), t.hz, fine)) + ", Ton " +
                         z1(magnitude(with, kRate / 5, t.hz, kRate) - magnitude(without, kRate / 5, t.hz, kRate));
            }
            MESSAGE(key << " velocity level " << velocityLevel << ": contact x f1 " << mo.contactS * a.hz << " -> " << mu.contactS * a.hz << row);
        }
}

TEST_CASE("InstrumentModels 31f Una corda through the lane: at the start of the note; not pressed as without")
{
    const std::shared_ptr<const ToneCore> core = cores().create(kCoreName, valuesFrom(defaultHammerString()));
    REQUIRE(core);
    const ToneJob without = singleNote(60, 261.6255653005986, -8, kRate / 2, kRate, kRate);
    std::vector<float> normal, tone;
    core->compute(without, normal);
    ToneJob rejected = without;
    rejected.lanes.push_back(Lane{std::string(kLaneUnaCorda), {{0, 0.0}}});
    core->compute(rejected, tone);
    CHECK(tone == normal);
    ToneJob una = without;
    una.lanes.push_back(Lane{std::string(kLaneUnaCorda), {{0, 1.0}}});
    CHECK(strokeFrom(una, PedalValues{}).unaCorda);
    core->compute(una, tone);
    CHECK(tone != normal);
}

namespace
{

/// The level per 20 ms from the release on in dB against the 20 ms before it, without the DC component.
std::vector<double> levelAfterRelease(const std::vector<float>& x, std::int64_t release, double durationS)
{
    const auto width = static_cast<std::size_t>(kRate / 50);
    const auto db = [&](std::size_t from) {
        double mean = 0.0, square = 0.0;
        for (std::size_t i = from; i < from + width; ++i) mean += i < x.size() ? x[i] : 0.0;
        mean /= static_cast<double>(width);
        for (std::size_t i = from; i < from + width; ++i) square += std::pow((i < x.size() ? x[i] : 0.0) - mean, 2.0);
        return 10.0 * std::log10(square / static_cast<double>(width) + 1e-30);
    };
    const double reference = db(static_cast<std::size_t>(release) - width);
    std::vector<double> level;
    for (std::size_t k = 0; k < static_cast<std::size_t>(durationS * 50.0); ++k) level.push_back(db(static_cast<std::size_t>(release) + k * width) - reference);
    return level;
}

/// The time for 60 dB from the least-squares line between `from` and `to` (s after the release), at most down to
/// `noiseFloor` dB.
double timeFor60(const std::vector<double>& level, double from, double to, double noiseFloor = -1e9)
{
    double n = 0.0, st = 0.0, sp = 0.0, stt = 0.0, stp = 0.0;
    for (std::size_t k = 0; k < level.size(); ++k)
    {
        const double t = 0.02 * static_cast<double>(k + 1);
        if (t < from - 1e-9 || t > to + 1e-9) continue;
        n += 1.0;
        st += t;
        sp += level[k];
        stt += t * t;
        stp += t * level[k];
        if (level[k] < noiseFloor) break;
    }
    REQUIRE(n >= 3.0);
    return -60.0 / ((n * stp - st * sp) / (n * stt - st * st));
}

/// G3 at level −8, held for 1 s, then the damper at `velocityLevel`; 2.5 s afterwards.
std::vector<float> halfPedal(int velocityLevel)
{
    HammerStrike a = strike(55);
    a.hold = kRate;
    a.dampers = {{kRate, velocityLevel}};
    std::vector<float> tone;
    computeHammerTone(defaultHammerString(), a, tone, 7 * kRate / 2);
    return tone;
}

}  // namespace

TEST_CASE("InstrumentModels S306 half pedal: the pieces of the damper (HP7-2 a)")
{
    HammerStrike a = strike(55);
    a.hold = 1000;
    const std::int64_t b = std::llround(kTouchS * kRate);
    const auto pieces = [&](std::vector<DamperPoint> points) {
        a.dampers = std::move(points);
        return damperPieces(a);
    };
    const double half = damperShare(8, false);
    CHECK(half == doctest::Approx(std::pow(0.5, 2.5)));
    CHECK(damperShare(8, true) == 0.5);
    CHECK(damperShare(0, true) == 1.0);
    CHECK(damperShare(0, false) == 1.0);
    CHECK(damperShare(kDamperSteps, true) == 0.0);

    CHECK(pieces({}) == std::vector<DamperPiece>{{0, 0.0}, {1000, 1.0}});
    CHECK(pieces({{1000, 0}}) == pieces({}));
    CHECK(pieces({{1000, 16}}) == std::vector<DamperPiece>{{0, 0.0}});
    CHECK(pieces({{1000, 8}}) == std::vector<DamperPiece>{{0, 0.0}, {1000, 0.5}, {1000 + b, half}});
    // the level from before applies from the release on
    CHECK(pieces({{0, 8}}) == pieces({{1000, 8}}));
    // a change between two levels below free starts no contact, one within it changes its share
    CHECK(pieces({{1000, 8}, {40000, 4}}).back() == DamperPiece{40000, damperShare(4, false)});
    CHECK(pieces({{1000, 8}, {2000, 4}}) ==
          std::vector<DamperPiece>{{0, 0.0}, {1000, 0.5}, {2000, 0.75}, {1000 + b, damperShare(4, false)}});
    // free and below again: a new contact
    CHECK(pieces({{1000, 8}, {40000, 16}, {50000, 8}}) ==
          std::vector<DamperPiece>{{0, 0.0}, {1000, 0.5}, {1000 + b, half}, {40000, 0.0}, {50000, 0.5}, {50000 + b, half}});
    // without a damper always free
    a.damped = false;
    CHECK(pieces({{1000, 0}}) == std::vector<DamperPiece>{{0, 0.0}});
}

TEST_CASE("InstrumentModels S306 half pedal at the tone: step 0 and free bit for bit as so far — also through the lane")
{
    const HammerString& s = defaultHammerString();
    for (const int key : {28, 55, 84})
    {
        CAPTURE(key);
        HammerStrike a = strike(key);
        a.hold = kRate / 2;
        std::vector<float> without, with;
        computeHammerTone(s, a, without, 2 * kRate);
        const std::int64_t to = hammerTail(s, a, 30LL * kRate);
        a.dampers = {{kRate / 2, 0}};
        computeHammerTone(s, a, with, 2 * kRate);
        CHECK(without == with);
        CHECK(hammerTail(s, a, 30LL * kRate) == to);

        a.dampers = {{kRate / 2, kDamperSteps}};
        computeHammerTone(s, a, with, 2 * kRate);
        const std::int64_t afterFree = hammerTail(s, a, 30LL * kRate);
        a.dampers.clear();
        a.damped = false;
        computeHammerTone(s, a, without, 2 * kRate);
        CHECK(without == with);
        CHECK(hammerTail(s, a, 30LL * kRate) == afterFree);
    }

    const std::shared_ptr<const ToneCore> core = cores().create(kCoreName, valuesFrom(s));
    REQUIRE(core);
    ToneJob job = singleNote(60, 261.6255653005986, -8, kRate / 2, kRate, kRate);
    std::vector<float> normal, tone;
    core->compute(job, normal);
    const Frames to = core->tail(job, 30 * kRate);
    job.lanes = {Lane{std::string(kLaneMute), {{kRate / 2, 0.0}}}};
    core->compute(job, tone);
    CHECK(tone == normal);
    CHECK(core->tail(job, 30 * kRate) == to);
    // the first point is the release: before the end of the note, the tail still counts from its end
    job.lanes = {Lane{std::string(kLaneMute), {{kRate / 4, 0.0}}}};
    CHECK(strokeFrom(job, PedalValues{}).hold == kRate / 4);
    CHECK(core->tail(job, 30 * kRate) == std::max<Frames>(1, to - kRate / 4));
    // the level in 16 steps; a key without a damper does not listen to the lane
    job.lanes = {Lane{std::string(kLaneMute), {{kRate / 2, 0.51}}}};
    CHECK(strokeFrom(job, PedalValues{}).dampers == std::vector<DamperPoint>{{kRate / 2, 8}});
    const DamperLaw law = coreType().damperLawFrom(valuesFrom(s));
    CHECK(law(kDefaultUndampedFrom, 0) == 0.0);
    CHECK(law(55, 0) < law(55, 8));
    CHECK(law(55, 8) < law(55, 16));
}

TEST_CASE("InstrumentModels S306 half pedal at G3: the decay times after Lehtonen et al. 2009 Fig. 3")
{
    double previous = 0.0;
    for (const int velocityLevel : {0, 4, 8, 12, 16})
    {
        CAPTURE(velocityLevel);
        const std::vector<double> level = levelAfterRelease(halfPedal(velocityLevel), kRate, 2.4);
        const double after = timeFor60(level, 0.2, 2.4, -50.0);
        const double touch = timeFor60(level, 0.02, 0.18);
        MESSAGE("Step " << velocityLevel << ": touch " << touch << " s, after that " << after << " s for 60 dB");
        CHECK(after > previous);
        previous = after;
        if (velocityLevel == 8) CHECK(touch < after);
    }
    struct Measurement
    {
        int velocityLevel;
        double seconds;
    };
    for (const Measurement m : {Measurement{7, 1.71}, Measurement{10, 3.18}, Measurement{12, 6.47}})
    {
        CAPTURE(m.velocityLevel);
        const double after = timeFor60(levelAfterRelease(halfPedal(m.velocityLevel), kRate, 2.4), 0.2, 2.4, -50.0);
        MESSAGE("Step " << m.velocityLevel << ": " << after << " s, measured " << m.seconds << " s");
        CHECK(after < 1.5 * m.seconds);
        CHECK(after > m.seconds / 1.5);
    }
}

TEST_CASE("Loop 31f Una corda in the planning: the state per strike and in the name of the tone")
{
    using namespace lumi::loop;
    const InstrumentInfo info = infoOf(grandPiano());
    CHECK(std::any_of(info.switches.begin(), info.switches.end(), [](const CoreSwitch& k) { return k.name == QStringLiteral("unaCorda"); }));
    // two equal notes, the pedal from step 8
    Loop loop = grandPianoLoop({Note{0, 4, 60}, Note{8, 4, 60}});
    loop.pattern.front().timeLanes.switchControl = {SwitchLane{QStringLiteral("unaCorda"), {{8.0, 1.0}}}};
    loop.sanitize();
    const Pattern& m = loop.pattern.front();
    const QString first = toneSound(toneInClip(loop, m, 1, 0, 0, info));
    const QString second = toneSound(toneInClip(loop, m, 1, 0, 1, info));
    CHECK_FALSE(first.contains(QStringLiteral("unaCorda")));
    CHECK(second.contains(QStringLiteral("unaCorda=1")));
}

TEST_CASE("Loop 31f Sostenuto on the grand piano: the note held when the pedal goes down keeps sounding but the later one does not")
{
    using namespace lumi::loop;
    const Instrument instrument = grandPiano();
    const InstrumentInfo info = infoOf(instrument);
    // C4 is sounding when the pedal is pressed (step 2), G4 comes afterwards; both released 2 steps after their start
    // or at 4
    Loop loop = grandPianoLoop({Note{0, 4, 60}, Note{4, 2, 67}});
    std::vector<lumi::loop::LanePoint> pedalPress{{2.0, 1.0}, {12.0, 0.0}};
    stepToLine(pedalPress);
    loop.pattern.front().timeLanes.from(ControlLane::Sostenuto) = pedalPress;
    loop.sanitize();
    const Pattern& m = loop.pattern.front();
    const ToneSpec held = toneInClip(loop, m, 1, 0, 0, info);
    const ToneSpec later = toneInClip(loop, m, 1, 0, 1, info);
    CHECK(held.durationMs == 1500);
    CHECK(later.durationMs == 250);

    // on the sound: between 0.6 s and 1.4 s the C4 only falls like a free string, the damped G4 is silent there
    const auto left = [&](const ToneSpec& tone) {
        const Sound k = renderTone(instrument, tone, kRate);
        std::vector<float> x(k.data.size() / 2);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = k.data[2 * i];
        x.resize(2 * static_cast<std::size_t>(kRate), 0.0f);
        return x;
    };
    const std::vector<float> c = left(held);
    const std::vector<float> g = left(later);
    CHECK(levelDb(c, 1.2, 1.4) - levelDb(c, 0.3, 0.5) > -20.0);
    CHECK(levelDb(c, 1.85, 1.95) - levelDb(c, 1.2, 1.4) < -30.0);  // damped after the release
    CHECK(levelDb(g, 1.2, 1.4) - levelDb(g, 0.05, 0.2) < -60.0);
}
