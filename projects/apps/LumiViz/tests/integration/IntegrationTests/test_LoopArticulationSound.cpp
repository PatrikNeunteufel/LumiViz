/**
 ****************************************************************************************
 * @file   test_LoopSpielweiseKlang.cpp
 * @brief  Spielweisen, Stufe 24c: der Klang — Up stroke, Palm mute, Tapping, Harmonic an
 *         den Saiten *Extended KS* und *Waveguide*, gemessen am gerechneten Ton
 *         (docs/audio/Saiten_Konzept.md §5o; Entscheide Patrik S134: S-W6 a, S-W7 a, S-W8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Gemessen: ohne Spielweise Bit fuer Bit derselbe
 * Ton; Up dreht das Vorzeichen um und nimmt *Up level*; Palm mute verkuerzt die Klingdauer
 * wie ein Punktdaempfer 40 mm vor dem Steg (die Formel aus dem Recherche-Bericht S134, §1.4)
 * und die Hoehen mehr als den Grundton; ein Flageolett laesst nur die Vielfachen von n
 * klingen, n = 5 rund 14 Cent unter der gleichstufigen Note; Tapping ist weicher und nimmt
 * *Tap level*. Andere Schichten bleiben, wie sie sind. `LUMIVIZ_24C_WAV=<Ordner>` legt
 * Hoerproben ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/StringSets.hpp"
#include "loop/Sample.hpp"  // merkeSampleDaten

#include "LoopWithoutEngine.hpp"  // repoWurzel
#include "StringMeasurement.hpp"   // betrag, spitze, cent, db, teilton

#include <QDir>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

/// Eine Gitarre (Standardstimmung, 648 mm) mit einer Saiten-Schicht des Verfahrens.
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

/// Die Abklingrate des Betrags bei `hz` zwischen zwei Fenstern, als T60 in Sekunden.
double t60(const Sound& sound, double hz, double fromS, double toS, double longS = 0.1)
{
    const double a = magnitude(sound, hz, fromS, longS);
    const double b = magnitude(sound, hz, toS, longS);
    const double dbJeS = db(b / a) / (toS - fromS);
    return dbJeS < 0.0 ? -60.0 / dbJeS : 1e9;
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
            const ToneSpec ab = tone(57, 2, 800);
            const Sound without = renderTone(instrument, ab, kRate);
            // dieselbe Rechnung wie bis Stufe 24b: die Tonhoehe allein, mit derselben Saite
            ToneSpec withoutString = ab;
            withoutString.stringIndex = -1;
            CHECK(renderTone(instrument, withoutString, kRate).data == renderTone(instrument, 57, 800, kRate).data);

            ToneSpec upCount = ab;
            upCount.direction = Direction::Up;
            const Sound high = renderTone(instrument, upCount, kRate);
            REQUIRE(high.data.size() == without.data.size());
            double deviation = 0.0;
            for (std::size_t i = 0; i < without.data.size(); ++i)
                deviation = std::max(deviation, std::abs(high.data[i] + 0.5 * without.data[i]));
            CHECK(deviation < 1e-6);
        }

        // --- eine Schicht, die keine Saite Extended KS / Waveguide ist, bleibt, wie sie ist (S-W6 a)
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
            // A3 auf der D-Saite (7. Bund): schwingend 648 · 2^(−7/12) = 432,5 mm
            const ToneSpec normal = tone(57, 2);
            ToneSpec damped = normal;
            damped.articulations = kPalmMute;
            const Sound open = renderTone(instrument, normal, kRate);
            const Sound mute = renderTone(instrument, damped, kRate);
            const double f1 = toneHz(57);

            // die Formel (Bericht §1.4): T60 = 6,91 / (6,91/Ring time + 2 f1 rho sin²(pi x/L)), rho = Mute²
            const double x = 40.0 / (648.0 * std::exp2(-7.0 / 12.0));
            const double rho = 0.6 * 0.6;
            const double expected = 6.91 / (6.91 / 3.2 + 2.0 * f1 * rho * std::pow(std::sin(kPi * x), 2));
            const double measured = t60(mute, f1, 0.05, 0.35);
            MESSAGE("T60 at A3: open " << t60(open, f1, 0.1, 1.0) << " s, Palm mute " << measured << " s (Formel " << expected
                                          << " s)");
            CHECK(t60(open, f1, 0.1, 1.0) == doctest::Approx(3.2).epsilon(0.1));
            CHECK(measured == doctest::Approx(expected).epsilon(0.2));
            // die Hoehen zuerst: der vierte Teilton verliert in derselben Zeit mehr als der Grundton
            const double partialFour = db(magnitude(mute, 4.0 * f1, 0.25, 0.1) / magnitude(mute, 4.0 * f1, 0.05, 0.1));
            const double reason = db(magnitude(mute, f1, 0.25, 0.1) / magnitude(mute, f1, 0.05, 0.1));
            CHECK(partialFour < reason - 6.0);
            // der Anschlag bleibt: die ersten 20 ms in der gemessenen Spanne gegen ohne (−4 … +6 dB,
            // IDMT-SMT-Guitar, Bericht S134 §1.2) — die Hand nimmt das Ausklingen, nicht den Anschlag
            const double stroke = db(effective(mute, 0.0, 0.02) / effective(open, 0.0, 0.02));
            MESSAGE("the first 20 ms with palm mute: " << stroke << " dB");
            CHECK(stroke > -4.0);
            CHECK(stroke < 6.0);
        }

        // --- Mute 0: kein Daempfer, derselbe Ton
        Instrument withoutHand = stringIndex(StringModel::Waveguide);
        withoutHand.layers[0].handDamping = 0.0;
        ToneSpec damped = tone(57, 2, 500);
        damped.articulations = kPalmMute;
        CHECK(renderTone(withoutHand, damped, kRate).data == renderTone(withoutHand, tone(57, 2, 500), kRate).data);

        // --- ein Bass klingt gedaempft laenger als eine Gitarre (S-W6 a): A1 auf 864 mm gegen A3 auf 648 mm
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

            // E3 als Flageolett n = 2 der tiefen E-Saite: der Grundton E2 ist nach 0,2 s fort, E3 klingt
            ToneSpec flageolet = tone(52, 0);
            flageolet.partial = 2;
            const Sound h = renderTone(instrument, flageolet, kRate);
            const Sound empty = renderTone(instrument, tone(40, 0), kRate);
            const double fundamentalRest = db(magnitude(h, e2, 0.3, 0.2) / magnitude(h, 2.0 * e2, 0.3, 0.2));
            const double fundamentalOpen = db(magnitude(empty, e2, 0.3, 0.2) / magnitude(empty, 2.0 * e2, 0.3, 0.2));
            MESSAGE("E2 against E3 after 0.3 s: flageolet " << fundamentalRest << " dB, open string " << fundamentalOpen << " dB");
            CHECK(fundamentalRest < -40.0);
            CHECK(fundamentalOpen > -20.0);
            CHECK(magnitude(h, 2.0 * e2, 0.3, 0.2) > 0.1 * magnitude(empty, 2.0 * e2, 0.3, 0.2));  // E3 bleibt

            // n = 5: G#4 klingt als fuenfter Teilton von E2 — 13,7 Cent unter der gleichstufigen Note
            ToneSpec five = tone(68, 0);
            five.partial = 5;
            const Sound g = renderTone(instrument, five, kRate);
            const double measured = cent(peak(g, 5.0 * e2, 30.0, 0.3, 0.5), toneHz(68));
            MESSAGE("n = 5: " << measured << " cents against G#4");
            CHECK(measured == doctest::Approx(-13.7).epsilon(0.1));

            // Touch 0: kein Finger — der Ton der leeren Saite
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
            // am Bund und weich: gegen einen harten Zupfton an derselben Stelle (am Ende der Saite)
            // bleibt der Grundton, der achte Teilton (1,76 kHz) faellt um den Tiefpass bei 640 Hz
            Instrument atEnd = instrument;
            atEnd.layers[0].pluckPosition = kPluckPositionMin;
            const Sound p = renderTone(atEnd, plucked, kRate);
            const double brightPlucked = db(partial(p, f1, 8) / partial(p, f1, 1));
            const double brightTapped = db(partial(t, f1, 8) / partial(t, f1, 1));
            MESSAGE("8th partial against fundamental: plucked at the end " << brightPlucked << " dB, tapped " << brightTapped << " dB");
            CHECK(brightTapped < brightPlucked - 10.0);
            // nicht an der Anschlagstelle der Schicht: der Ort von Pluck position wirkt beim Tapping nicht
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
            // ein getippter Ton hat keine Richtung
            ToneSpec tappedOn = tapped;
            tappedOn.direction = Direction::Up;
            CHECK(renderTone(instrument, tappedOn, kRate).data == half.data);
        }
    }

    TEST_CASE("Loop articulation sound: Tapping — Tap level applies at 220 Hz; louder when lower (S-W18 a)")
    {
        // der Faktor: Tap level · √(220 Hz / f1), hoechstens 1,5
        CHECK(tappingFactor(0.75, 220.0) == doctest::Approx(0.75));
        CHECK(tappingFactor(0.75, 110.0) == doctest::Approx(0.75 * std::sqrt(2.0)));
        CHECK(tappingFactor(0.75, 440.0) == doctest::Approx(0.75 / std::sqrt(2.0)));
        CHECK(tappingFactor(1.0, toneHz(28)) == doctest::Approx(kTappingFactorMax));  // E1: 2,31 ohne Grenze
        CHECK(tappingFactor(0.0, 55.0) == 0.0);
        CHECK(tappingFactor(2.0, 220.0) == doctest::Approx(1.0));  // Tap level in 0 … 1

        // im gerechneten Ton: am Bass E1 liegen Tap level 0,9 und 1,0 beide an der Grenze — derselbe
        // Ton; an A3 (220 Hz) nicht. So wirkt die Tonhoehe der Saite, nicht nur Tap level.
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

            // A2 (110 Hz) mit Tap level 0,5: der Faktor 0,707 — so laut wie mit 0,707 bei 1 mal 0,707
            Instrument center = stringIndex(model);
            ToneSpec a2 = tone(45, 1, 500);
            a2.articulations = kTapping;
            center.layers[0].tappingLevel = 1.0 / std::sqrt(2.0);  // Faktor 1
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
        // der Sprung: der lauteste Effektivwert (10 ms) in den 40 ms nach dem Wechsel gegen die 10 ms davor
        const auto jump = [](const Sound& k, double changeS) {
            double after = 0.0;
            for (double s = changeS; s < changeS + 0.04; s += 0.002) after = std::max(after, effective(k, s, 0.01));
            return db(after / effective(k, changeS - 0.01, 0.01));
        };
        // Achtel bei 100 BPM: der Wechsel 300 ms nach dem Anschlag; A3 auf der D-Saite (7. Bund)
        const auto legato = [](int from, int to) {
            ToneSpec t = tone(from, 2, 600);
            t.contour = {ToneChange{300, to, false}};
            return t;
        };
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            // --- die Tonhoehe: vorher A3, nachher B3 — ein Ton, kein zweiter Anschlag
            const Sound h = renderTone(instrument, legato(57, 59), kRate);
            CHECK(std::abs(cent(peak(h, toneHz(59), 60.0, 0.36, 0.2), toneHz(59))) < 3.0);
            CHECK(std::abs(cent(peak(h, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 3.0);

            // --- ohne Anregung (Legato level 0) springt der Pegel nicht: nur die Laenge aendert sich
            instrument.layers[0].legatoLevel = 0.0;
            const double without = jump(renderTone(instrument, legato(57, 59), kRate), 0.3);
            CHECK(std::abs(without) < 1.5);

            // --- die Bemessung (S-L11 a): Hammer-on 1, 2, 3 Halbtoene, Pull-off ebenso — der Median
            // des Sprungs bei der Vorgabe ist +3 dB (Untergrenze aus Mitsou 2023, Recherche 25 §1)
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
            CHECK(median(1.0) > median(0.2) + 4.0);  // der Regler wirkt
        }
    }

    TEST_CASE("Loop articulation sound 25c: Slide and Bend — the pitch glides and the level does not grow")
    {
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
        {
            CAPTURE(static_cast<int>(model));
            Instrument instrument = stringIndex(model);
            // --- Slide A3 -> D4 (5 Halbtoene), Ankunft bei 500 ms: mit 20 ms je Halbton ab 400 ms
            ToneSpec glide = tone(57, 2, 900);
            glide.contour = {ToneChange{500, 62, true}};
            const Sound s = renderTone(instrument, glide, kRate);
            CHECK(std::abs(cent(peak(s, toneHz(57), 60.0, 0.15, 0.2), toneHz(57))) < 3.0);
            CHECK(std::abs(cent(peak(s, toneHz(62), 60.0, 0.55, 0.25), toneHz(62))) < 3.0);
            // bis zum Beginn des Gleitens derselbe Ton wie ohne Slide
            const Sound even = renderTone(instrument, tone(57, 2, 900), kRate);
            double previous = 0.0;
            for (std::size_t i = 0; i < static_cast<std::size_t>(2 * 0.39 * kRate); ++i)
                previous = std::max(previous, std::abs(static_cast<double>(s.data[i] - even.data[i])));
            CHECK(previous < 1e-6);
            // kein Pegelgewinn ueber den Slide (S-L8 a: Auslenkungswellen g = 1, dazu der Mehrverlust)
            CHECK(effective(s, 0.52, 0.05) < effective(s, 0.33, 0.05));
            // ohne Buende glatt — im Slide ein anderer Verlauf, davor gleich
            Instrument fretless = instrument;
            fretless.strings.fretless = true;
            const Sound smooth = renderTone(fretless, glide, kRate);
            double imSlide = 0.0;
            for (std::size_t i = static_cast<std::size_t>(2 * 0.41 * kRate); i < static_cast<std::size_t>(2 * 0.49 * kRate); ++i)
                imSlide = std::max(imSlide, std::abs(static_cast<double>(s.data[i] - smooth.data[i])));
            CHECK(imSlide > 1e-4);

            // --- Bend um einen Ganzton: Anstieg 200 … 290 ms, dann gehalten — B3, und fast gleich laut
            ToneSpec bend = tone(57, 2, 900);
            bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(peak(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
            const double louder = db(effective(b, 0.4, 0.2) / effective(even, 0.4, 0.2));
            MESSAGE("Bend by a whole tone: " << louder << " dB against the tone without a bend (derived +0.5 dB, measured −0.3 dB)");
            // die Ring time im Halten (S-L14 a, S137): gebogen wie gegriffen auf derselben Hoehe
            const Sound fretted = renderTone(instrument, tone(59, 2, 900), kRate);
            const double bentT60 = t60(b, toneHz(59), 0.4, 0.8);
            const double frettedT60 = t60(fretted, toneHz(59), 0.4, 0.8);
            MESSAGE("T60 while holding: bent " << bentT60 << " s, B3 fretted " << frettedT60 << " s, A3 "
                                            << t60(even, toneHz(57), 0.4, 0.8) << " s");
            CHECK(bentT60 == doctest::Approx(frettedT60).epsilon(0.03));
            // ... und rund −0,5 dB: das Gesetz √(Verzoegerung) allein (S-L8 a)
            CHECK(louder > -0.8);
            CHECK(louder < -0.2);

            // --- S-L15 b: bis zwei Ganztoene — C#4 im Halten, die Ring time wie gegriffen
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
        // eine Aufnahme fuer die Sample-Schicht: ein Sinus bei A3, eine Sekunde
        const QString recording = QStringLiteral("user:folgt_probe");
        {
            std::vector<float> sinus(static_cast<std::size_t>(2 * kRate));
            for (std::size_t i = 0; i < sinus.size() / 2; ++i)
                sinus[2 * i] = sinus[2 * i + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979323846 * toneHz(57) * i / kRate));
            rememberSampleData(recording, kRate, std::move(sinus));
        }
        // Achtel bei 100 BPM: der Wechsel 300 ms nach dem Anschlag
        ToneSpec legato = tone(57, 2, 600);
        legato.contour = {ToneChange{300, 59, false}};
        ToneSpec bend = tone(57, 2, 900);
        bend.bend = {ToneBend{200, 0}, ToneBend{290, 8}};
        ToneSpec even = tone(57, 2, 600);
        ToneSpec straightLong = tone(57, 2, 900);

        for (const Oscillation art : {Oscillation::Sinus, Oscillation::Sawtooth, Oscillation::Square, Oscillation::Form, Oscillation::Sample,
                                     Oscillation::String})
        {
            CAPTURE(static_cast<int>(art));
            Instrument instrument = stringIndex(StringModel::Classic);  // Classic: eine uebrige Schicht
            Layer& s = instrument.layers[0];
            s.oscillation = art;
            s.form = QStringLiteral("circle");
            s.sample = recording;
            s.rootNote = 57;
            s.hold = 1.0;
            s.stringDamping = 0.9999;
            // --- Own note (Vorgabe): Legato und Bend aendern nichts, Bit fuer Bit
            REQUIRE_FALSE(s.followsString);
            const Sound flat = renderTone(instrument, even, kRate);
            CHECK(renderTone(instrument, legato, kRate).data == flat.data);
            CHECK(renderTone(instrument, bend, kRate).data == renderTone(instrument, straightLong, kRate).data);
            // --- Follow string ohne Verlauf: derselbe Ton wie bisher
            s.followsString = true;
            CHECK(renderTone(instrument, even, kRate).data == flat.data);
            // --- mit Legato: vorher A3, nachher B3, ein Ton (die Bandgrenze richtet sich nach dem
            // hoechsten Griff — davor deshalb nicht Bit fuer Bit)
            const Sound l = renderTone(instrument, legato, kRate);
            REQUIRE(l.data.size() == flat.data.size());
            CHECK(std::abs(cent(peak(l, toneHz(57), 60.0, 0.1, 0.18), toneHz(57))) < 5.0);
            CHECK(std::abs(cent(peak(l, toneHz(59), 60.0, 0.32, 0.2), toneHz(59))) < 5.0);
            // --- mit Bend um einen Ganzton: B3 im Halten
            const Sound b = renderTone(instrument, bend, kRate);
            CHECK(std::abs(cent(peak(b, toneHz(59), 60.0, 0.4, 0.3), toneHz(59))) < 5.0);
        }

        // --- Rauschen hat keine Tonhoehe: ohne Filter bleibt es, mit Filter folgt der Filter
        Instrument whiteNoise = stringIndex(StringModel::Classic);
        whiteNoise.layers[0].oscillation = Oscillation::WhiteNoise;
        whiteNoise.layers[0].followsString = true;
        CHECK(renderTone(whiteNoise, legato, kRate).data == renderTone(whiteNoise, even, kRate).data);
        whiteNoise.layers[0].series = {LayerFilter{FilterArt::LowPass, 4.0, 0.0, 0.0}, LayerEnvelope{}};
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
        // --- der Ton der Saite (`:p1`): die Saite und der Sinus — wie ein Instrument aus beiden allein
        ToneSpec stringTone = chain;
        stringTone.part = TonePart::Following;
        Instrument both = three;
        both.layers.pop_back();
        CHECK(renderTone(three, stringTone, kRate).data == renderTone(both, chain, kRate).data);
        // --- der Ton der Note (`:p2`): nur die Saege, und sie spielt ihre Note, ohne Verlauf
        ToneSpec noteTone = chain;
        noteTone.part = TonePart::Own;
        Instrument ownOnly = three;
        ownOnly.layers = {own};
        CHECK(renderTone(three, noteTone, kRate).data == renderTone(ownOnly, tone(57, 2, 600), kRate).data);
        // --- folgt keine Schicht ausser der Saite, ist der Ton der Saite die Saite allein (wie 25c-3b)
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
        struct Art
        {
            const char* name;
            Direction direction;
            int articulations;
            int partial;
            int height;
        };
        const Art kinds[] = {{"normal", Direction::Ab, 0, 1, 57},          {"up", Direction::Up, 0, 1, 57},
                             {"palm_mute", Direction::Ab, kPalmMute, 1, 57}, {"tapping", Direction::Ab, kTapping, 1, 57},
                             {"harmonic_n2", Direction::Ab, 0, 2, 52},       {"harmonic_n3", Direction::Ab, 0, 3, 59}};
        for (const char* name : {"guitar", "nylon_guitar", "jazz_guitar", "overdrive_guitar"})
        {
            Instrument instrument;
            CAPTURE(name);
            REQUIRE(loadInstrument(instruments.filePath(QLatin1String(name) + QStringLiteral(".lvinst")), instrument));
            for (const Art& art : kinds)
            {
                // auf der tiefen E-Saite die Flageoletts, sonst die D-Saite
                ToneSpec t = tone(art.height, art.partial > 1 ? 0 : 2, 1500);
                t.direction = art.direction;
                t.articulations = art.articulations;
                t.partial = art.partial;
                const Sound sound = renderTone(instrument, t, kRate);
                const QString file = QDir(target).filePath(QStringLiteral("%1_%2.wav").arg(QLatin1String(name), QLatin1String(art.name)));
                CHECK(writeWav(file, sound.data, kRate));
            }
        }
    }
}
