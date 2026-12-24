/**
 ****************************************************************************************
 * @file   test_LoopArticulationSound.cpp
 * @brief  Articulations, stage 24c: the sound: Up stroke, Palm mute, Tapping, Harmonic on
 *         the strings *Extended KS* and *Waveguide*, measured on the computed tone
 *         (docs/audio/Saiten_Konzept.md §5o; decisions Patrik S134: S-W6 a, S-W7 a, S-W8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without an engine, without a Qt application. Measured: without an articulation the same
 * tone bit for bit; Up flips the sign and takes *Up level*; Palm mute shortens the ringing time
 * like a point damper 40 mm in front of the bridge (the formula from the research report S134, §1.4)
 * and the highs more than the fundamental; a flageolet lets only the multiples of n
 * sound, n = 5 about 14 cents below the equal-tempered note; Tapping is softer and takes
 * *Tap level*. Other layers stay as they are. `LUMIVIZ_24C_WAV=<Ordner>` stores
 * listening samples.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // writeWav
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/Sample.hpp"  // rememberSampleData

#include "LoopWithoutEngine.hpp"  // repoRoot
#include "StringMeasurement.hpp"   // magnitude, peak, cent, db, partial

#include <QDir>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

/// A guitar (standard tuning, 648 mm) with one string layer of the method.
Instrument stringIndex(StringModel model)
{
    Instrument instrument;
    instrument.strings = StringSet{tuningTemplates()[0].openNote, 0, StringChoice::PerSound, 648.0};
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = model;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    s.highDamping = 0.0;
    s.stiffness = 0.0;
    s.pluckHardness = 1.0;
    s.ringSeconds = 3.2;
    s.stringVariation = 0.0;
    return instrument;
}

ToneSpec tone(int height, int stringIndex, int durationMs = 2000)
{
    ToneSpec t;
    t.instrument = QStringLiteral("probe");
    t.height = height;
    t.durationMs = durationMs;
    t.stringIndex = stringIndex;
    return t;
}

/// The decay rate of the magnitude at `hz` between two windows, as T60 in seconds.
double t60(const Sound& sound, double hz, double fromS, double toS, double longS = 0.1)
{
    const double a = magnitude(sound, hz, fromS, longS);
    const double b = magnitude(sound, hz, toS, longS);
    const double dbPerS = db(b / a) / (toS - fromS);
    return dbPerS < 0.0 ? -60.0 / dbPerS : 1e9;
}

double effective(const Sound& sound, double fromS, double longS)
{
    const auto from = static_cast<std::int64_t>(fromS * kRate);
    const auto longLength = static_cast<std::int64_t>(longS * kRate);
    double sum = 0.0;
    std::int64_t n = 0;
    for (; n < longLength && from + n < sound.frames(); ++n)
    {
        const double x = sound.data[static_cast<std::size_t>(2 * (from + n))];
        sum += x * x;
    }
    return n > 0 ? std::sqrt(sum / static_cast<double>(n)) : 0.0;
}

}  // namespace

TEST_SUITE("LoopArticulationSound")
{
    TEST_CASE("Loop articulation sound: without articulation the same tone bit for bit; Up flips the sign and takes Up level")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            instrument.layers[0].upstrokeLevel = 0.5;
            const ToneSpec from = tone(57, 2, 800);
            const Sound without = renderTone(instrument, from, kRate);
            // the same calculation as up to stage 24b: the pitch alone, with the same string
            ToneSpec withoutString = from;
            withoutString.stringIndex = -1;
            CHECK(renderTone(instrument, withoutString, kRate).data == renderTone(instrument, 57, 800, kRate).data);

            ToneSpec upCount = from;
            upCount.direction = Direction::Up;
            const Sound high = renderTone(instrument, upCount, kRate);
            REQUIRE(high.data.size() == without.data.size());
            double deviation = 0.0;
            for (std::size_t i = 0; i < without.data.size(); ++i)
                deviation = std::max(deviation, std::abs(high.data[i] + 0.5 * without.data[i]));
            CHECK(deviation < 1e-6);
        }

        // --- a layer that is not an Extended KS / Waveguide string stays as it is (S-W6 a)
        Instrument sinus;
        sinus.layers[0].oscillation = Oscillation::Sinus;
        ToneSpec all = tone(57, -1, 500);
        all.direction = Direction::Up;
        all.articulations = kPalmMute | kTapping;
        CHECK(renderTone(sinus, all, kRate).data == renderTone(sinus, 57, 500, kRate).data);
        Instrument classic = stringIndex(StringModel::Classic);
        CHECK(renderTone(classic, all, kRate).data == renderTone(classic, 57, 500, kRate).data);
    }

    TEST_CASE("Loop articulation sound: Palm mute — a point damper 40 mm in front of the bridge; the highs first")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            const Instrument instrument = stringIndex(model);
            // A3 on the D string (7th fret): vibrating 648 · 2^(−7/12) = 432.5 mm
            const ToneSpec normal = tone(57, 2);
            ToneSpec damped = normal;
            damped.articulations = kPalmMute;
            const Sound open = renderTone(instrument, normal, kRate);
            const Sound mute = renderTone(instrument, damped, kRate);
            const double f1 = toneHz(57);

            // the formula (report §1.4): T60 = 6.91 / (6.91/Ring time + 2 f1 rho sin²(pi x/L)), rho = Mute²
            const double x = 40.0 / (648.0 * std::exp2(-7.0 / 12.0));
            const double rho = 0.6 * 0.6;
            const double expected = 6.91 / (6.91 / 3.2 + 2.0 * f1 * rho * std::pow(std::sin(kPi * x), 2));
            const double measured = t60(mute, f1, 0.05, 0.35);
            MESSAGE("T60 at A3: open " << t60(open, f1, 0.1, 1.0) << " s, Palm mute " << measured << " s (Formel " << expected
                                          << " s)");
            CHECK(t60(open, f1, 0.1, 1.0) == doctest::Approx(3.2).epsilon(0.1));
            CHECK(measured == doctest::Approx(expected).epsilon(0.2));
            // the highs first: the fourth partial loses more than the fundamental in the same time
            const double partialFour = db(magnitude(mute, 4.0 * f1, 0.25, 0.1) / magnitude(mute, 4.0 * f1, 0.05, 0.1));
            const double reason = db(magnitude(mute, f1, 0.25, 0.1) / magnitude(mute, f1, 0.05, 0.1));
            CHECK(partialFour < reason - 6.0);
            // the stroke stays: the first 20 ms within the measured span against without (−4 … +6 dB,
            // IDMT-SMT-Guitar, report S134 §1.2); the hand takes the decay, not the stroke
            const double stroke = db(effective(mute, 0.0, 0.02) / effective(open, 0.0, 0.02));
            MESSAGE("the first 20 ms with palm mute: " << stroke << " dB");
            CHECK(stroke > -4.0);
            CHECK(stroke < 6.0);
        }

        // --- Mute 0: no damper, the same tone
        Instrument withoutHand = stringIndex(StringModel::Waveguide);
        withoutHand.layers[0].handDamping = 0.0;
        ToneSpec damped = tone(57, 2, 500);
        damped.articulations = kPalmMute;
        CHECK(renderTone(withoutHand, damped, kRate).data == renderTone(withoutHand, tone(57, 2, 500), kRate).data);

        // --- a muted bass sounds longer than a guitar (S-W6 a): A1 at 864 mm against A3 at 648 mm
        Instrument bass = stringIndex(StringModel::Waveguide);
        bass.strings = StringSet{{28, 33, 38, 43}, 0, StringChoice::PerSound, 864.0};
        ToneSpec low = tone(33, 1);
        low.articulations = kPalmMute;
        ToneSpec guitarA = tone(57, 2);
        guitarA.articulations = kPalmMute;
        const double bassT60 = t60(renderTone(bass, low, kRate), toneHz(33), 0.05, 0.6, 0.2);
        const double guitarT60 = t60(renderTone(stringIndex(StringModel::Waveguide), guitarA, kRate), toneHz(57), 0.05, 0.35);
        MESSAGE("Palm mute T60: Bass A1 " << bassT60 << " s, guitar A3 " << guitarT60 << " s");
        CHECK(bassT60 > 2.0 * guitarT60);
    }

    TEST_CASE("Loop articulation sound: Harmonic — only the multiples of n sound; n = 5 about 14 cents flat")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            const Instrument instrument = stringIndex(model);
            const double e2 = toneHz(40);

            // E3 as flageolet n = 2 of the low E string: the fundamental E2 is gone after 0.2 s, E3 sounds
            ToneSpec flageolet = tone(52, 0);
            flageolet.partial = 2;
            const Sound h = renderTone(instrument, flageolet, kRate);
            const Sound empty = renderTone(instrument, tone(40, 0), kRate);
            const double fundamentalRest = db(magnitude(h, e2, 0.3, 0.2) / magnitude(h, 2.0 * e2, 0.3, 0.2));
            const double fundamentalOpen = db(magnitude(empty, e2, 0.3, 0.2) / magnitude(empty, 2.0 * e2, 0.3, 0.2));
            MESSAGE("E2 against E3 after 0.3 s: flageolet " << fundamentalRest << " dB, open string " << fundamentalOpen << " dB");
            CHECK(fundamentalRest < -40.0);
            CHECK(fundamentalOpen > -20.0);
            CHECK(magnitude(h, 2.0 * e2, 0.3, 0.2) > 0.1 * magnitude(empty, 2.0 * e2, 0.3, 0.2));  // E3 stays

            // n = 5: G#4 sounds as the fifth partial of E2, 13.7 cents below the equal-tempered note
            ToneSpec five = tone(68, 0);
            five.partial = 5;
            const Sound g = renderTone(instrument, five, kRate);
            const double measured = cent(peak(g, 5.0 * e2, 30.0, 0.3, 0.5), toneHz(68));
            MESSAGE("n = 5: " << measured << " cents against G#4");
            CHECK(measured == doctest::Approx(-13.7).epsilon(0.1));

            // Touch 0: no finger: the tone of the open string
            Instrument withoutFinger = instrument;
            withoutFinger.layers[0].nodePressure = 0.0;
            CHECK(renderTone(withoutFinger, flageolet, kRate).data == renderTone(withoutFinger, tone(40, 0), kRate).data);
        }
    }

    TEST_CASE("Loop articulation sound: Tapping — at the fret; soft; Tap level")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            instrument.layers[0].tappingLevel = 1.0;
            const ToneSpec plucked = tone(57, 2, 800);
            ToneSpec tapped = plucked;
            tapped.articulations = kTapping;
            const Sound t = renderTone(instrument, tapped, kRate);
            const double f1 = toneHz(57);
            // at the fret and soft: against a hard plucked tone at the same position (at the end of the string)
            // the fundamental stays, the eighth partial (1.76 kHz) falls by the low-pass at 640 Hz
            Instrument atEnd = instrument;
            atEnd.layers[0].pluckPosition = kPluckPositionMin;
            const Sound p = renderTone(atEnd, plucked, kRate);
            const double brightPlucked = db(partial(p, f1, 8) / partial(p, f1, 1));
            const double brightTapped = db(partial(t, f1, 8) / partial(t, f1, 1));
            MESSAGE("8th partial against fundamental: plucked at the end " << brightPlucked << " dB, tapped " << brightTapped << " dB");
            CHECK(brightTapped < brightPlucked - 10.0);
            // not at the stroke position of the layer: the place of Pluck position has no effect when tapping
            Instrument elsewhere = instrument;
            elsewhere.layers[0].pluckPosition = 0.25;
            CHECK(renderTone(elsewhere, tapped, kRate).data == t.data);
            // Tap level: linear
            instrument.layers[0].tappingLevel = 0.5;
            const Sound half = renderTone(instrument, tapped, kRate);
            REQUIRE(half.data.size() == t.data.size());
            double deviation = 0.0;
            for (std::size_t i = 0; i < t.data.size(); ++i) deviation = std::max(deviation, std::abs(half.data[i] - 0.5 * t.data[i]));
            CHECK(deviation < 1e-6);
            // a tapped tone has no direction
            ToneSpec tappedOn = tapped;
            tappedOn.direction = Direction::Up;
            CHECK(renderTone(instrument, tappedOn, kRate).data == half.data);
        }
    }

    TEST_CASE("Loop articulation sound: Tapping — Tap level applies at 220 Hz; louder when lower (S-W18 a)")
    {
        // the factor: Tap level · √(220 Hz / f1), at most 1.5
        CHECK(tappingFactor(0.75, 220.0) == doctest::Approx(0.75));
        CHECK(tappingFactor(0.75, 110.0) == doctest::Approx(0.75 * std::sqrt(2.0)));
        CHECK(tappingFactor(0.75, 440.0) == doctest::Approx(0.75 / std::sqrt(2.0)));
        CHECK(tappingFactor(1.0, toneHz(28)) == doctest::Approx(kTappingFactorMax));  // E1: 2.31 without the limit
        CHECK(tappingFactor(0.0, 55.0) == 0.0);
        CHECK(tappingFactor(2.0, 220.0) == doctest::Approx(1.0));  // Tap level in 0 … 1

        // in the computed tone: on the bass E1, Tap level 0.9 and 1.0 are both at the limit: the same
        // tone; on A3 (220 Hz) not. So the pitch of the string has an effect, not only Tap level.
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument bass = stringIndex(model);
            bass.strings = StringSet{{28, 33, 38, 43}, 0, StringChoice::PerSound, 864.0};
            ToneSpec low = tone(28, 0, 500);
            low.articulations = kTapping;
            bass.layers[0].tappingLevel = 1.0;
            const Sound full = renderTone(bass, low, kRate);
            bass.layers[0].tappingLevel = 0.9;
            CHECK(renderTone(bass, low, kRate).data == full.data);

            Instrument guitar = stringIndex(model);
            ToneSpec a3 = tone(57, 2, 500);
            a3.articulations = kTapping;
            guitar.layers[0].tappingLevel = 1.0;
            const Sound a3Full = renderTone(guitar, a3, kRate);
            guitar.layers[0].tappingLevel = 0.9;
            CHECK(renderTone(guitar, a3, kRate).data != a3Full.data);

            // A2 (110 Hz) with Tap level 0.5: the factor 0.707, as loud as with 0.707 at 1 times 0.707
            Instrument center = stringIndex(model);
            ToneSpec a2 = tone(45, 1, 500);
            a2.articulations = kTapping;
            center.layers[0].tappingLevel = 1.0 / std::sqrt(2.0);  // factor 1
            const Sound one = renderTone(center, a2, kRate);
            center.layers[0].tappingLevel = 0.5;
            const Sound half = renderTone(center, a2, kRate);
            REQUIRE(half.data.size() == one.data.size());
            double deviation = 0.0;
            for (std::size_t i = 0; i < one.data.size(); ++i)
                deviation = std::max(deviation, std::abs(half.data[i] - std::sqrt(0.5) * one.data[i]));
            CHECK(deviation < 1e-6);
        }
    }

    TEST_CASE("Loop articulation sound 25c: Legato — one tone; the pitch jumps; the string is excited anew")
    {
        // the jump: the loudest RMS value (10 ms) in the 40 ms after the change against the 10 ms before it
        const auto jump = [](const Sound& k, double changeS) {
            double after = 0.0;
            for (double s = changeS; s < changeS + 0.04; s += 0.002) after = std::max(after, effective(k, s, 0.01));
            return db(after / effective(k, changeS - 0.01, 0.01));
        };
        // eighths at 100 BPM: the change 300 ms after the stroke; A3 on the D string (7th fret)
        const auto legato = [](int from, int to) {
            ToneSpec t = tone(from, 2, 600);
            t.contour = {ToneChange{300, to, false}};
            return t;
        };
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            // --- the pitch: A3 before, B3 after: one tone, no second stroke
            const Sound h = renderTone(instrument, legato(57, 59), kRate);
            CHECK(std::abs(cent(peak(h, toneHz(59), 60.0, 0.36, 0.2), toneHz(59))) < 3.0);
            CHECK(std::abs(cent(peak(h, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 3.0);

            // --- without excitation (Legato level 0) the level does not jump: only the length changes
            instrument.layers[0].legatoLevel = 0.0;
            const double without = jump(renderTone(instrument, legato(57, 59), kRate), 0.3);
            CHECK(std::abs(without) < 1.5);

            // --- the dimensioning (S-L11 a): hammer-on 1, 2, 3 semitones, pull-off likewise; the median
            // of the jump at the default is +3 dB (lower limit from Mitsou 2023, research 25 §1)
            const auto median = [&](double loudness) {
                instrument.layers[0].legatoLevel = loudness;
                std::vector<double> jumps;
                for (const int path : {1, 2, 3})
                {
                    jumps.push_back(jump(renderTone(instrument, legato(57, 57 + path), kRate), 0.3));
                    jumps.push_back(jump(renderTone(instrument, legato(57 + path, 57), kRate), 0.3));
                }
                std::sort(jumps.begin(), jumps.end());
                MESSAGE("Legato level " << loudness << ": jump median " << 0.5 * (jumps[2] + jumps[3]) << " dB (" << jumps.front()
                                        << " … " << jumps.back() << ")");
                return 0.5 * (jumps[2] + jumps[3]);
            };
            CHECK(median(kLegatoLevelDefault) == doctest::Approx(3.0).epsilon(0.1));
            CHECK(median(1.0) > median(0.2) + 4.0);  // the control has an effect
        }
    }

    TEST_CASE("Loop articulation sound 25c: Slide and Bend — the pitch glides and the level does not grow")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            // --- slide A3 -> D4 (5 semitones), arrival at 500 ms: with 20 ms per semitone from 400 ms
            ToneSpec glide = tone(57, 2, 900);
            glide.contour = {ToneChange{500, 62, true}};
            const Sound s = renderTone(instrument, glide, kRate);
            CHECK(std::abs(cent(peak(s, toneHz(57), 60.0, 0.15, 0.2), toneHz(57))) < 3.0);
            CHECK(std::abs(cent(peak(s, toneHz(62), 60.0, 0.55, 0.25), toneHz(62))) < 3.0);
            // up to the start of the glide the same tone as without the slide
            const Sound even = renderTone(instrument, tone(57, 2, 900), kRate);
            double previous = 0.0;
            for (std::size_t i = 0; i < static_cast<std::size_t>(2 * 0.39 * kRate); ++i)
                previous = std::max(previous, std::abs(static_cast<double>(s.data[i] - even.data[i])));
            CHECK(previous < 1e-6);
            // no level gain over the slide (S-L8 a: displacement waves g = 1, plus the additional loss)
            CHECK(effective(s, 0.52, 0.05) < effective(s, 0.33, 0.05));
            // smooth without frets: a different contour during the slide, the same before it
            Instrument fretless = instrument;
            fretless.strings.fretless = true;
            const Sound smooth = renderTone(fretless, glide, kRate);
            double inSlide = 0.0;
            for (std::size_t i = static_cast<std::size_t>(2 * 0.41 * kRate); i < static_cast<std::size_t>(2 * 0.49 * kRate); ++i)
                inSlide = std::max(inSlide, std::abs(static_cast<double>(s.data[i] - smooth.data[i])));
            CHECK(inSlide > 1e-4);

            // --- bend by a whole tone: rise 200 … 290 ms, then held: B3, and almost equally loud
            ToneSpec bend = tone(57, 2, 900);
            bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(peak(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
            const double louder = db(effective(b, 0.4, 0.2) / effective(even, 0.4, 0.2));
            MESSAGE("Bend by a whole tone: " << louder << " dB against the tone without a bend (derived +0.5 dB, measured −0.3 dB)");
            // the ring time while holding (S-L14 a, S137): bent as if fretted at the same pitch
            const Sound fretted = renderTone(instrument, tone(59, 2, 900), kRate);
            const double bentT60 = t60(b, toneHz(59), 0.4, 0.8);
            const double frettedT60 = t60(fretted, toneHz(59), 0.4, 0.8);
            MESSAGE("T60 while holding: bent " << bentT60 << " s, B3 fretted " << frettedT60 << " s, A3 "
                                            << t60(even, toneHz(57), 0.4, 0.8) << " s");
            CHECK(bentT60 == doctest::Approx(frettedT60).epsilon(0.03));
            // ... and about −0.5 dB: the law √(delay) alone (S-L8 a)
            CHECK(louder > -0.8);
            CHECK(louder < -0.2);

            // --- S-L15 b: up to two whole tones: C#4 while holding, the ring time as if fretted
            ToneSpec farEnd = tone(57, 2, 900);
            farEnd.bend = {ToneBend{200, 0}, ToneBend{290, 16}};
            const Sound w = renderTone(instrument, farEnd, kRate);
            CHECK(std::abs(cent(peak(w, toneHz(61), 60.0, 0.4, 0.3), toneHz(61))) < 5.0);
            const Sound cis = renderTone(instrument, tone(61, 2, 900), kRate);
            const double wideT60 = t60(w, toneHz(61), 0.4, 0.8);
            const double cisT60 = t60(cis, toneHz(61), 0.4, 0.8);
            MESSAGE("Bend by two whole tones: " << db(effective(w, 0.4, 0.2) / effective(even, 0.4, 0.2)) << " dB, T60 bent "
                                               << wideT60 << " s, C#4 fretted " << cisT60 << " s");
            CHECK(wideT60 == doctest::Approx(cisT60).epsilon(0.03));
        }
    }

    TEST_CASE("Loop articulation sound 25c-4: Follow string — every kind of oscillation goes along with Legato and Bend; Own note stays")
    {
        // a recording for the sample layer: a sine at A3, one second
        const QString recording = QStringLiteral("user:folgt_probe");
        {
            std::vector<float> sinus(static_cast<std::size_t>(2 * kRate));
            for (std::size_t i = 0; i < sinus.size() / 2; ++i)
                sinus[2 * i] = sinus[2 * i + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979323846 * toneHz(57) * i / kRate));
            rememberSampleData(recording, kRate, std::move(sinus));
        }
        // eighths at 100 BPM: the change 300 ms after the stroke
        ToneSpec legato = tone(57, 2, 600);
        legato.contour = {ToneChange{300, 59, false}};
        ToneSpec bend = tone(57, 2, 900);
        bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
        ToneSpec even = tone(57, 2, 600);
        ToneSpec straightLong = tone(57, 2, 900);

        for (const Oscillation kind : {Oscillation::Sinus, Oscillation::Sawtooth, Oscillation::Square, Oscillation::Form, Oscillation::Sample,
                                     Oscillation::String})
        {
            CAPTURE(static_cast<int>(kind));
            Instrument instrument = stringIndex(StringModel::Classic);  // Classic: a remaining layer
            Layer& s = instrument.layers[0];
            s.oscillation = kind;
            s.form = QStringLiteral("circle");
            s.sample = recording;
            s.rootNote = 57;
            s.hold = 1.0;
            s.stringDamping = 0.9999;
            // --- Own note (default): legato and bend change nothing, bit for bit
            REQUIRE_FALSE(s.followsString);
            const Sound flat = renderTone(instrument, even, kRate);
            CHECK(renderTone(instrument, legato, kRate).data == flat.data);
            CHECK(renderTone(instrument, bend, kRate).data == renderTone(instrument, straightLong, kRate).data);
            // --- Follow string without a contour: the same tone as before
            s.followsString = true;
            CHECK(renderTone(instrument, even, kRate).data == flat.data);
            // --- with legato: A3 before, B3 after, one tone (the band limit depends on the
            // highest fretted note; therefore not bit for bit before it)
            const Sound l = renderTone(instrument, legato, kRate);
            REQUIRE(l.data.size() == flat.data.size());
            CHECK(std::abs(cent(peak(l, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 5.0);
            CHECK(std::abs(cent(peak(l, toneHz(59), 60.0, 0.32, 0.2), toneHz(59))) < 5.0);
            // --- with a bend by a whole tone: B3 while holding
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(peak(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
        }

        // --- noise has no pitch: without a filter it stays, with a filter the filter follows
        Instrument whiteNoise = stringIndex(StringModel::Classic);
        whiteNoise.layers[0].oscillation = Oscillation::WhiteNoise;
        whiteNoise.layers[0].followsString = true;
        CHECK(renderTone(whiteNoise, legato, kRate).data == renderTone(whiteNoise, even, kRate).data);
        whiteNoise.layers[0].series = {LayerFilter{FilterKind::LowPass, 4.0, 0.0, 0.0}, LayerEnvelope{}};
        const Sound withFilter = renderTone(whiteNoise, legato, kRate);
        const Sound withoutContour = renderTone(whiteNoise, even, kRate);
        const auto changes = static_cast<std::size_t>(2 * 0.3 * kRate);
        CHECK(std::equal(withoutContour.data.begin(), withoutContour.data.begin() + static_cast<std::ptrdiff_t>(changes), withFilter.data.begin()));
        double after = 0.0;
        for (std::size_t i = changes; i < withFilter.data.size(); ++i)
            after = std::max(after, std::abs(static_cast<double>(withFilter.data[i] - withoutContour.data[i])));
        CHECK(after > 1e-4);
        forgetSampleData(recording);
    }

    TEST_CASE("Loop articulation sound 25c-4: in a chain the tone of the string computes what follows it; Own note plays per note")
    {
        Instrument three = stringIndex(StringModel::ExtendedKs);
        Layer follows;
        follows.oscillation = Oscillation::Sinus;
        follows.followsString = true;
        Layer own;
        own.oscillation = Oscillation::Sawtooth;
        three.layers = {three.layers[0], follows, own};

        ToneSpec chain = tone(57, 2, 600);
        chain.contour = {ToneChange{300, 59, false}};
        // --- the tone of the string (`:p1`): the string and the sine, like an instrument of the two alone
        ToneSpec stringTone = chain;
        stringTone.part = TonePart::Following;
        Instrument both = three;
        both.layers.pop_back();
        CHECK(renderTone(three, stringTone, kRate).data == renderTone(both, chain, kRate).data);
        // --- the tone of the note (`:p2`): only the sawtooth, and it plays its note, without a contour
        ToneSpec noteTone = chain;
        noteTone.part = TonePart::Own;
        Instrument ownOnly = three;
        ownOnly.layers = {own};
        CHECK(renderTone(three, noteTone, kRate).data == renderTone(ownOnly, tone(57, 2, 600), kRate).data);
        // --- if no layer except the string follows, the tone of the string is the string alone (as in 25c-3b)
        Instrument withoutFollowing = three;
        withoutFollowing.layers[1].followsString = false;
        Instrument stringOnly = three;
        stringOnly.layers = {three.layers[0]};
        CHECK(renderTone(withoutFollowing, stringTone, kRate).data == renderTone(stringOnly, chain, kRate).data);
    }

    TEST_CASE("Loop articulation sound: listening samples (LUMIVIZ_24C_WAV)")
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_24C_WAV");
        if (target.isEmpty())
        {
            MESSAGE("LUMIVIZ_24C_WAV not set — no listening samples");
            return;
        }
        REQUIRE(QDir().mkpath(target));
        const QDir instruments(looptest::repoRoot().filePath(QStringLiteral("asset/loop/instruments")));
        struct Kind
        {
            const char* name;
            Direction direction;
            int articulations;
            int partial;
            int height;
        };
        const Kind kinds[] = {{"normal", Direction::Down, 0, 1, 57},          {"up", Direction::Up, 0, 1, 57},
                             {"palm_mute", Direction::Down, kPalmMute, 1, 57}, {"tapping", Direction::Down, kTapping, 1, 57},
                             {"harmonic_n2", Direction::Down, 0, 2, 52},       {"harmonic_n3", Direction::Down, 0, 3, 59}};
        for (const char* name : {"guitar", "nylon_guitar", "jazz_guitar", "overdrive_guitar"})
        {
            Instrument instrument;
            CAPTURE(name);
            REQUIRE(loadInstrument(instruments.filePath(QLatin1String(name) + QStringLiteral(".lvinst")), instrument));
            for (const Kind& kind : kinds)
            {
                // on the low E string the flageolets, otherwise the D string
                ToneSpec t = tone(kind.height, kind.partial > 1 ? 0 : 2, 1500);
                t.direction = kind.direction;
                t.articulations = kind.articulations;
                t.partial = kind.partial;
                const Sound sound = renderTone(instrument, t, kRate);
                const QString file = QDir(target).filePath(QStringLiteral("%1_%2.wav").arg(QLatin1String(name), QLatin1String(kind.name)));
                CHECK(writeWav(file, sound.data, kRate));
            }
        }
    }
}
