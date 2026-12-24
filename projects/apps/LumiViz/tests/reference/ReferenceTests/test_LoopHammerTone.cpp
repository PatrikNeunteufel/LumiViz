/**
 ****************************************************************************************
 * @file   test_LoopHammerTon.cpp
 * @brief  Loop, Stufe 31b: ein Ton der Hammer-Saite — gemessen am gerechneten Ton
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S145/S146: HS1 a,
 *         HT1 a bis HT3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Dateien aus dem Repo; gemessen mit `SaitenMessung.hpp`.
 *
 * - Der Chor: Σ g = 1; ohne Verstimmung nur die Gleichlage; die Stufen liegen bei σ_s + Nσ_b
 *   und σ_s.
 * - Die Teiltoene liegen nach B gestreckt, der erste auf der Tonhoehe.
 * - Laut gespielt heller (der nichtlineare Hammer), nicht nur lauter.
 * - Eine Saite klingt mit *Decay* ab; drei verstimmte Saiten zweistufig.
 * - Der Daempfer beim Loslassen; ueber `undampedFrom` klingt der Ton weiter.
 * - Derselbe Aufruf gibt dieselben Werte; der Klang endet bei null, beide Seiten gleich.
 *
 * `LUMIVIZ_31B_WAV=<Ordner>` legt Hoerproben ab (Patrik hoert sie gesammelt spaeter).
 *
 * Der Bezug (31d-7, P8 a): einige Toene, gerechnet mit der Hammer-Saite aus
 * `werte/hammer_bezug_saite.json` (Stand vor 31d-7, unabhaengig von der Vorgabe; Format bis Fassung 20,
 * wird nicht mehr geschrieben), gegen ihre Pruefsummen in `werte/hammer_bezug_<plattform>.txt` (IK2-5 a),
 * jeder Ton Bit fuer Bit — neu mit `LUMIVIZ_HAMMER_BEZUG_SCHREIBEN=1`.
 *
 * 31d-7 B (US5 a): der Stoss je Saite — die Moden, im Chor flachere Einbrueche, bei einer Saite unveraendert,
 * leise und laut an ihren Stufen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Strike.hpp"
#include "loop/Recording.hpp"  // schreibeWav
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"  // kurveAusJson: die Saite des Bezugs im Format bis Fassung 20
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"

#include "GrandPianoLayer.hpp"
#include "InstrumentMeasure/GrandPianoMeasurement.hpp"  // messeKanal (HU3-1: Helligkeit je Staerke wie an Salamander)
#include "StringMeasurement.hpp"  // betrag, spitze, cent, db, teilton

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace lumi::loop;
using namespace lumi::core_models::hammer;
using lumi::core_models::velocityRemainder;
using namespace stringtest;

namespace
{

Instrument grandPiano()
{
    Instrument instrument;
    instrument.layers[0] = grandpianotest::grandPianoLayer();
    instrument.keyboard = Keyboard{};
    return instrument;
}

Sound tone(const Instrument& instrument, int height, double durationMs, int velocityLevel = 0)
{
    ToneSpec spec;
    spec.height = height;
    spec.durationMs = static_cast<int>(durationMs);
    spec.velocityLevel = velocityLevel;
    return renderTone(instrument, spec, kStringRate);
}

/// Ein Ton des Fluegels mit dieser Saite (die Pedalwerte der Vorgabe).
Sound toneWith(const HammerString& stringIndex, int height, double durationMs, int velocityLevel = 0)
{
    Instrument instrument = grandPiano();
    grandpianotest::setString(instrument.layers[0], stringIndex);
    return tone(instrument, height, durationMs, velocityLevel);
}

/// Der Pegel des Grundtons im Fenster ab `vonS` (0,2 s lang), in dB.
double level(const Sound& sound, double hz, double fromS)
{
    return db(magnitude(sound, hz, fromS, 0.2));
}

}  // namespace

TEST_CASE("Loop hammer tone 31b course: coupled modes")
{
    const double omega = 2.0 * kPi * 261.6;
    const double sigmaString = 0.25;
    const double sigmaBridge = 0.17;
    SUBCASE("without detune only the unison motion and with the first stage")
    {
        const auto modes = courseModes({omega, omega, omega}, sigmaString, sigmaBridge);
        REQUIRE(modes.size() == 1);
        CHECK(modes[0].lambda.real() == doctest::Approx(-(sigmaString + 3 * sigmaBridge)));
        CHECK(modes[0].lambda.imag() == doctest::Approx(omega));
        CHECK(std::abs(modes[0].share - 1.0) < 1e-12);
    }
    SUBCASE("detuned: Σ g = 1 and the decay rates between the two stages")
    {
        for (const int n : {2, 3})
        {
            CAPTURE(n);
            std::vector<double> omegas;
            for (int j = 0; j < n; ++j) omegas.push_back(omega * std::exp2((j - (n - 1) / 2.0) * 1.0 / 1200.0));
            const auto modes = courseModes(omegas, sigmaString, sigmaBridge);
            REQUIRE(modes.size() == static_cast<std::size_t>(n));
            std::complex<double> sum(0.0, 0.0);
            double lane = 0.0;
            for (const CourseMode& m : modes)
            {
                sum += m.share;
                lane += m.lambda.real();
                CHECK(-m.lambda.real() >= sigmaString - 1e-9);
                CHECK(-m.lambda.real() <= sigmaString + n * sigmaBridge + 1e-9);
            }
            CHECK(std::abs(sum - 1.0) < 1e-9);
            // die Spur von A bleibt: Σ Re λ = −N·σ_s − N·σ_b
            CHECK(lane == doctest::Approx(-n * sigmaString - n * sigmaBridge));
        }
    }
    SUBCASE("one string: one mode with the whole loss")
    {
        const auto modes = courseModes({omega}, sigmaString, sigmaBridge);
        REQUIRE(modes.size() == 1);
        CHECK(modes[0].lambda.real() == doctest::Approx(-(sigmaString + sigmaBridge)));
    }
}

TEST_CASE("Loop hammer tone 31b partials after B")
{
    // E1 hat eine Saite (Vorgabe Chor) — keine Schwebung im Weg; leise angeschlagen, damit die
    // Phantomteiltoene der Laengsschwingung (∝ v²) die hohen Querteiltoene nicht ueberdecken
    const Instrument instrument = grandPiano();
    const int key = 28;
    const double hz = toneHz(key);
    const Sound sound = tone(instrument, key, 3000.0, -30);
    REQUIRE(sound.frames() > kStringRate);
    const double b = valueAtNote(grandpianotest::stringOf(instrument.layers[0]).inharmonicity, key, lumi::core_models::Scale::Logarithmic);
    const double f0 = hz / std::sqrt(1.0 + b);
    // der erste Teilton auf der Tonhoehe
    CHECK(std::abs(cent(peak(sound, hz, 20.0, 0.2, 1.5), hz)) <= 0.75);
    for (const int k : {5, 10, 15})
    {
        CAPTURE(k);
        const double target = k * f0 * std::sqrt(1.0 + b * k * k);
        const double measured = peak(sound, k * hz, 60.0, 0.2, 1.5);
        CAPTURE(cent(target, k * hz));
        CHECK(std::abs(cent(measured, target)) <= 1.0);
    }
}

TEST_CASE("Loop hammer tone 31b loud is brighter and not only louder")
{
    const Instrument instrument = grandPiano();
    const int key = 48;  // C3
    const double hz = toneHz(key);
    const Sound loudness = tone(instrument, key, 1000.0, 0);
    const Sound soft = tone(instrument, key, 1000.0, -20);
    const double fundamentalLoud = partial(loudness, hz, 1);
    const double fundamentalSoft = partial(soft, hz, 1);
    CHECK(fundamentalLoud > fundamentalSoft);
    // der achte Teilton waechst schneller als der Grundton
    const double brightLoud = db(partial(loudness, hz, 8) / fundamentalLoud);
    const double brightSoft = db(partial(soft, hz, 8) / fundamentalSoft);
    MESSAGE("Partial 8 to the fundamental: ff " << brightLoud << " dB, pp " << brightSoft << " dB; fundamental ff/pp "
                                          << db(fundamentalLoud / fundamentalSoft) << " dB");
    CHECK(brightLoud > brightSoft + 3.0);
}

TEST_CASE("Loop hammer tone 31b decay: one string with Decay; three in two stages")
{
    Instrument instrument = grandPiano();
    SUBCASE("one string: the fundamental falls by 60 dB per Decay")
    {
        const int key = 28;
        const double hz = toneHz(key);
        const double t60 = valueAtNote(grandpianotest::stringOf(instrument.layers[0]).decayS, key, lumi::core_models::Scale::Logarithmic);
        const Sound sound = tone(instrument, key, 4000.0);
        const double fall = level(sound, hz, 0.5) - level(sound, hz, 3.5);
        MESSAGE("E1: " << fall << " dB in 3 s, expected " << 60.0 * 3.0 / t60);
        CHECK(fall == doctest::Approx(60.0 * 3.0 / t60).epsilon(0.15));
    }
    SUBCASE("three detuned strings: later slower than early")
    {
        const int key = 60;
        const double hz = toneHz(key);
        HammerString h = grandpianotest::stringOf(instrument.layers[0]);
        h.detuneCent = {{{21, 2.0}, {108, 2.0}}, {}};
        grandpianotest::setString(instrument.layers[0], h);
        const Sound sound = tone(instrument, key, 8000.0);
        const double early = (level(sound, hz, 0.2) - level(sound, hz, 1.2)) / 1.0;
        const double late = (level(sound, hz, 5.0) - level(sound, hz, 7.0)) / 2.0;
        MESSAGE("C4: early " << early << " dB/s, late " << late << " dB/s");
        CHECK(late < 0.7 * early);
        // ohne Verstimmung bleibt es eine Stufe
        h.detuneCent = {{{21, 0.0}, {108, 0.0}}, {}};
        grandpianotest::setString(instrument.layers[0], h);
        const Sound cleaned = tone(instrument, key, 8000.0);
        const double cleanEarly = level(cleaned, hz, 0.2) - level(cleaned, hz, 1.2);
        const double cleanLate = (level(cleaned, hz, 5.0) - level(cleaned, hz, 7.0)) / 2.0;
        CHECK(cleanLate == doctest::Approx(cleanEarly).epsilon(0.1));
    }
}

TEST_CASE("Loop hammer tone 31b damper and undampedFrom")
{
    const Instrument instrument = grandPiano();
    SUBCASE("with damper: quickly silent after the release")
    {
        const int key = 60;
        const Sound sound = tone(instrument, key, 300.0);
        const double previous = level(sound, toneHz(key), 0.1);
        const double after = level(sound, toneHz(key), 0.7);
        MESSAGE("C4 with damper: " << previous - after << " dB");
        CHECK(previous - after > 30.0);
    }
    SUBCASE("without damper (from G6 on): keeps sounding as the string wants")
    {
        const int key = 96;
        REQUIRE(key >= kDefaultUndampedFrom);
        const Sound sound = tone(instrument, key, 300.0);
        const double free = level(sound, toneHz(key), 0.1) - level(sound, toneHz(key), 0.7);
        // dieselbe Taste mit Daempfer
        Instrument all = instrument;
        grandpianotest::setUndampedFrom(all.layers[0], kKeyMax + 1);
        const Sound damped = tone(all, key, 300.0);
        const double with = level(damped, toneHz(key), 0.1) - level(damped, toneHz(key), 0.7);
        MESSAGE("C7 without damper: " << free << " dB, with: " << with << " dB in 0.6 s");
        CHECK(free < with - 30.0);
        // ohne Daempfer faellt sie mit der ersten Stufe (Decay) — nicht schneller
        const double t60 = valueAtNote(grandpianotest::stringOf(instrument.layers[0]).decayS, key, lumi::core_models::Scale::Logarithmic);
        CHECK(free < 60.0 * 0.6 / t60 * 1.15);
    }
}

TEST_CASE("Loop hammer tone 31b the same tone ends at zero")
{
    const Instrument instrument = grandPiano();
    for (const int key : {21, 45, 60, 84, 108})
    {
        CAPTURE(key);
        const Sound a = tone(instrument, key, 500.0);
        const Sound b = tone(instrument, key, 500.0);
        CHECK(a.data == b.data);
        REQUIRE(a.frames() > 0);
        float peakValue = 0.0f;
        bool same = true;
        bool isFinite = true;
        for (std::int64_t i = 0; i < a.frames(); ++i)
        {
            const float l = a.data[static_cast<std::size_t>(2 * i)];
            const float r = a.data[static_cast<std::size_t>(2 * i + 1)];
            same = same && l == r;
            isFinite = isFinite && std::isfinite(l);
            peakValue = std::max(peakValue, std::abs(l));
        }
        CHECK(same);
        CHECK(isFinite);
        CHECK(peakValue > 0.0f);
        CHECK(a.data.back() == 0.0f);
        MESSAGE("Key " << key << ": peak " << peakValue << ", " << a.frames() / double(kStringRate) << " s");
    }
}

TEST_CASE("Loop hammer tone 31b strike against Chabassier; Joly & Chaigne 2013 Tab. IV")
{
    // die groesste Auslenkung je Durchmesser (ADR) fuer dieselben Saiten und Haemmer, gerechnet
    // mit einem anderen Verfahren (finite Differenzen); Durchmesser aus Tab. III
    struct Row
    {
        int key;
        double dMm;
        double tempo;
        double adr;
    };
    const Instrument instrument = grandPiano();
    const HammerString h = grandpianotest::stringOf(instrument.layers[0]);
    for (const Row& z : {Row{27, 1.48, 0.5, 0.568}, Row{27, 1.48, 3.0, 3.59}, Row{36, 0.9502, 1.5, 2.01},
                           Row{53, 1.0525, 0.5, 0.337}, Row{53, 1.0525, 3.0, 2.10}, Row{73, 0.921, 4.5, 2.64},
                           Row{91, 0.794, 1.5, 0.443}})
    {
        CAPTURE(z.key);
        CAPTURE(z.tempo);
        HammerStrike a;
        a.key = z.key;
        a.hz = toneHz(z.key);
        a.velocityLevel = static_cast<int>(std::lround(20.0 * std::log10(z.tempo / kHammerTempoMax)));
        a.hold = kStringRate;
        a.rate = kStringRate;
        HammerMeasurement m;
        std::vector<float> mono;
        computeHammerTone(h, a, mono, kStringRate / 10, &m);
        // die Stufe rundet auf 1 dB: auf das genaue Tempo umrechnen (die Auslenkung waechst etwa mit v)
        const double adr = m.displacementPeakM / (z.dMm * 1e-3) * z.tempo / hammerTempo(a.velocityLevel);
        MESSAGE("Key " << z.key << ", " << z.tempo << " m/s: ADR " << adr << " (Tab. IV " << z.adr << "), contact "
                         << m.contactS * 1e3 << " ms, force " << m.forcePeakN << " N");
        // die Auslenkung liegt unter Chabassiers Werten (modell.md §10, Ursache offen): mit dem Hammer nach RT-0425
        // 0,36 … 0,74 der Tabelle, mit Stulov (HU3-1 c, S159) 0,32 … 0,74 — bewacht wird, dass sie in diesem Band
        // bleibt (Kipppunkt von HU3-1 c: mehr als das Doppelte daneben gegen vorher)
        CHECK(adr > 0.25 * z.adr);
        CHECK(adr < 1.5 * z.adr);
        CHECK(m.contactS > 0.3e-3);
        CHECK(m.contactS < 7e-3);
    }
}

TEST_CASE("Loop hammer tone 31b-2 longitudinal oscillation: phantom partials grow with ES")
{
    // E1, eine Saite: der Phantomteilton bei f10 + f11 liegt dort rund 26 Hz neben f21
    Instrument normal = grandPiano();
    const int key = 28;
    const double hz = toneHz(key);
    const HammerString h = grandpianotest::stringOf(normal.layers[0]);
    const double b = valueAtNote(h.inharmonicity, key, lumi::core_models::Scale::Logarithmic);
    const double f0 = hz / std::sqrt(1.0 + b);
    const auto fk = [&](int k) { return k * f0 * std::sqrt(1.0 + b * k * k); };
    const double phantom = fk(10) + fk(11);
    REQUIRE(fk(21) - phantom > 15.0);
    Instrument stiff = normal;
    const double r = valueAtNote(h.longitudinalRatio, key, lumi::core_models::Scale::Linear);
    HammerString hs = h;
    hs.longitudinalRatio = {{{21, 3.0 * r}, {108, 3.0 * r}}, {}};  // ES neunmal
    grandpianotest::setString(stiff.layers[0], hs);
    const Sound a = tone(normal, key, 2000.0);
    const Sound s = tone(stiff, key, 2000.0);
    const double pa = db(magnitude(a, phantom, 0.05, 0.5));
    const double ps = db(magnitude(s, phantom, 0.05, 0.5));
    const double ga = db(magnitude(a, hz, 0.05, 0.5));
    const double gs = db(magnitude(s, hz, 0.05, 0.5));
    MESSAGE("E1 Phantom f10+f11 (" << phantom << " Hz): " << pa << " dB, with ES ×9: " << ps << " dB; fundamental "
                                   << ga << " / " << gs << " dB");
    CHECK(ps - pa > 12.0);               // neunmal ES: bis +19 dB, die Laengsmoden verschieben etwas
    CHECK(std::abs(gs - ga) < 0.5);      // der Grundton merkt nichts
    // und der Phantomteilton steht ueber dem Rauschboden zwischen den Teiltoenen
    const double interpolated = db(magnitude(a, fk(21) + 0.5 * (fk(22) - fk(21)), 0.05, 0.5));
    CHECK(pa > interpolated + 10.0);
}

TEST_CASE("Loop hammer tone 31b-2 without a DC component")
{
    const Instrument instrument = grandPiano();
    for (const int key : {21, 40, 60})
    {
        CAPTURE(key);
        const Sound k = tone(instrument, key, 1500.0, 0);
        double sum = 0.0;
        double squares = 0.0;
        const std::int64_t frames = std::min<std::int64_t>(k.frames(), kStringRate);
        for (std::int64_t i = 0; i < frames; ++i)
        {
            const double x = k.data[static_cast<std::size_t>(2 * i)];
            sum += x;
            squares += x * x;
        }
        const double mean = sum / frames;
        const double effective = std::sqrt(squares / frames);
        CHECK(std::abs(mean) < 0.02 * effective);
    }
}

TEST_CASE("Loop hammer tone 31b-3 planning: the velocity level in the name and the rest as level")
{
    // ein Takt des Instruments „fluegel" mit drei Noten verschiedener Staerke
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.instrument = QStringLiteral("fluegel");
    m.notes = {Note{0, 4, 60, 1.0}, Note{4, 4, 60, 0.5}, Note{8, 4, 62, 0.3}};
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    const InstrumentLookup withHammer = [](const QString&) { return InstrumentInfo(StringSet{}, true); };
    const InstrumentLookup withoutHammer = [](const QString&) { return InstrumentInfo{}; };

    SUBCASE("with hammer: plane and soundNames name the same tones with their velocity level")
    {
        const Procedure procedure = plane(loop, kStringRate, withHammer);
        QStringList expected = loop.soundNames(withHammer);
        QStringList planned = procedure.soundNames;
        expected.sort();
        planned.sort();
        CHECK(planned == expected);
        REQUIRE(planned.size() == 3);
        // die Stufen 0, −6, −10 (20·lg 0,3 = −10,5)
        int withExtra = 0;
        for (const QString& name : planned)
        {
            ToneSpec tone;
            REQUIRE(parseTone(name, tone));
            CHECK((tone.velocityLevel == 0 || tone.velocityLevel == -6 || tone.velocityLevel == -10));
            if (tone.velocityLevel < 0) ++withExtra;
            CHECK(name.contains(QStringLiteral(":a")) == (tone.velocityLevel < 0));
        }
        CHECK(withExtra == 2);
        // der Pegel jedes Schlags ist der Rest: Note / Stufe — beide Seiten, Muster und Loop auf 1
        for (std::size_t s = 0; s < procedure.voices.size(); ++s)
        {
            const Voice& voice = procedure.voices[s];
            REQUIRE(voice.sound >= 0);
            ToneSpec tone;
            REQUIRE(parseTone(procedure.soundNames[voice.sound], tone));
            const double loudness = tone.velocityLevel == 0 ? 1.0 : tone.velocityLevel == -6 ? 0.5 : 0.3;
            for (const Strike& strike : voice.strikes)
            {
                CHECK(strike.left == doctest::Approx(velocityRemainder(loudness, tone.velocityLevel)));
                CHECK(strike.left * std::pow(10.0, tone.velocityLevel / 20.0) == doctest::Approx(loudness));
            }
        }
        // je Vorkommen (wie mit Pedal) dieselbe Stufe
        CHECK(toneInClip(loop, loop.pattern.front(), 1, 0, 1, true).velocityLevel == -6);
    }
    SUBCASE("without hammer: names and level as so far")
    {
        const Procedure procedure = plane(loop, kStringRate, withoutHammer);
        for (const QString& name : procedure.soundNames) CHECK_FALSE(name.contains(QStringLiteral(":a")));
        CHECK(procedure.soundNames == plane(loop, kStringRate).soundNames);  // wie ohne Auskunft
        bool half = false;
        for (const Voice& voice : procedure.voices)
            for (const Strike& strike : voice.strikes) half = half || strike.left == doctest::Approx(0.5);
        CHECK(half);
        CHECK(toneInClip(loop, loop.pattern.front(), 1, 0, 1).velocityLevel == 0);
    }
    SUBCASE("the info of a real instrument")
    {
        Instrument instrument = grandPiano();
        CHECK(infoOf(instrument).velocityLevelInName);
        instrument.layers[0].an = false;
        CHECK_FALSE(infoOf(instrument).velocityLevelInName);
    }
}

TEST_CASE("Loop hammer tone 31b-3 compute time (reports numbers only)")
{
    // entscheidet HA3 a (Stufen von 1 dB oder genau) und 31e (Mitschwingen im Ton oder auf der
    // Summe); nur unter Release-clang aussagekraeftig. Die Grenze von P6 a (im Bass hoechstens 4,6 % der
    // Echtzeit) prueft Claude am Ende jedes Teilschritts von Hand: drei Laeufe allein nach der Taktprobe
    // (RZ1-1 a, S153 — eine Eichung im selben Lauf bildet das Drosseln des Rechners nicht ab)
    const Instrument instrument = grandPiano();
    struct Probe
    {
        int key;
        double durationMs;
        int velocityLevel;
    };
    double sumMs = 0.0;
    double sumS = 0.0;
    for (const Probe& p : {Probe{21, 500.0, 0}, Probe{21, 4000.0, 0}, Probe{40, 500.0, 0}, Probe{40, 4000.0, -20},
                           Probe{60, 500.0, 0}, Probe{60, 4000.0, 0}, Probe{84, 500.0, 0}, Probe{96, 500.0, 0},
                           Probe{108, 500.0, 0}})
    {
        const auto start = std::chrono::steady_clock::now();
        const Sound k = tone(instrument, p.key, p.durationMs, p.velocityLevel);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        const double s = k.frames() / static_cast<double>(kStringRate);
        sumMs += ms;
        sumS += s;
        MESSAGE("Key " << p.key << ", held " << p.durationMs << " ms, velocity level " << p.velocityLevel << ": " << ms << " ms for "
                         << s << " s tone (" << ms / (1000.0 * s) * 100.0 << " % real time)");
    }
    MESSAGE("together " << sumMs << " ms for " << sumS << " s tone");
    CHECK(sumMs > 0.0);
    // S306: derselbe Ton mit zehn Stuecken des Daempfers (halbes Pedal, alle 300 ms eine andere Stufe) gegen ihn mit einem
    for (const int key : {21, 40, 60})
    {
        lumi::core_models::hammer::HammerStrike a;
        a.key = key;
        a.hz = toneHz(key);
        a.hold = kStringRate / 2;
        a.rate = kStringRate;
        const auto measures = [&] {
            std::vector<float> mono;
            const auto start = std::chrono::steady_clock::now();
            lumi::core_models::hammer::computeHammerTone(grandpianotest::stringOf(instrument.layers[0]), a, mono, 4 * kStringRate);
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        };
        a.dampers = {{a.hold, lumi::core_models::hammer::kDamperSteps}};
        const double free = measures();
        a.dampers.clear();
        for (int i = 0; i < 10; ++i) a.dampers.push_back({a.hold + i * (3 * kStringRate / 10), 14 - i % 2});
        const double pieces = measures();
        MESSAGE("Key " << key << ", 4 s force at the bridge: free " << free << " ms (" << free / 40.0 << " % real time), ten velocity levels "
                         << pieces << " ms (" << pieces / 40.0 << " %)");
    }
}

TEST_CASE("Loop hammer tone HU3-1 Stulov: contact time per key and brightness per strength")
{
    // HU3-1 c (S159): der Hammer nach Stulov & Kartofelev 2009 Gl. 9 mit Hysterese. Kontaktzeit am Fluegel: rund
    // 4 ms im Bass, unter 1 ms im hoechsten Diskant (Askenfelt & Jansson, KTH-Vorlesung). Helligkeit je Staerke: dB
    // von Teilton n gegen den Grundton je dB Pegel des Grundtons ueber die Stufen -30 ... 0 — sie haengt nur am Hammer
    // (Saite und Boden sind linear) und ist an Salamander gemessen (`helligkeit_n`, C4: 0,20 / 0,25 / 0,69 / 0,98 /
    // 0,97 / 1,65 / 1,92; C6: 1,17 / 0,73 / 2,18 / 1,48 / 1,53 / 1,81 / 2,55 fuer n = 2 ... 8). Mit RT-0425 lag das
    // Modell an C6 bei 0,3 fuer alle n (Befund S159: der Hammer wurde mit der Staerke kaum heller).
    const Instrument instrument = grandPiano();
    const HammerString h = grandpianotest::stringOf(instrument.layers[0]);
    const auto strike = [](int key, int velocityLevel) {
        HammerStrike a;
        a.key = key;
        a.hz = toneHz(key);
        a.velocityLevel = velocityLevel;
        a.hold = kStringRate;
        a.rate = kStringRate;
        return a;
    };
    const auto contact = [&](int key, int velocityLevel) {
        HammerMeasurement m;
        std::vector<float> mono;
        computeHammerTone(h, strike(key, velocityLevel), mono, kStringRate / 10, &m);
        return m.contactS;
    };
    std::ostringstream report;
    report << std::fixed << std::setprecision(2) << "HU3-1 Kontakt ms (mf / ff):";
    for (const int key : {21, 36, 48, 60, 72, 84, 96, 108})
        report << ' ' << key << ' ' << contact(key, -12) * 1e3 << " / " << contact(key, 0) * 1e3 << ';';
    MESSAGE(report.str());
    CHECK(contact(108, -12) < 1.0e-3);
    CHECK(contact(108, 0) < 0.7e-3);
    CHECK(contact(21, -12) > 2.5e-3);
    CHECK(contact(21, -12) < 7.0e-3);
    for (const int key : {36, 48, 60, 72, 84, 96})
    {
        CAPTURE(key);
        CHECK(contact(key, 0) < contact(key, -12));  // lauter = kuerzer (nichtlinearer Filz)
    }

    // die Helligkeit je Staerke an der Kraft am Steg (ohne Boden), gemessen wie an Salamander (`verdichte`)
    const auto brightness = [&](int key) {
        // je Teilton n die Paare (Pegel Teilton 1, Teilton n − Teilton 1) ueber die Stufen, an denen beide gefunden
        // sind — wie `verdichte`: mindestens sechs Stufen je Teilton
        std::array<std::vector<double>, 7> reason;
        std::array<std::vector<double>, 7> rel;
        for (int velocityLevel = -30; velocityLevel <= 0; velocityLevel += 2)
        {
            std::vector<float> mono;
            computeHammerTone(h, strike(key, velocityLevel), mono, kStringRate);
            const std::vector<double> d(mono.begin(), mono.end());
            const lumi::measure::ChannelMeasurement m = lumi::measure::measureChannel(d, kStringRate, toneHz(key), lumi::core_models::fft(), false);
            const lumi::measure::PartialBrief* t1 = m.detected ? m.partial(1) : nullptr;
            if (t1 == nullptr) continue;
            for (int n = 2; n <= 8; ++n)
                if (const lumi::measure::PartialBrief* tn = m.partial(n); tn != nullptr)
                {
                    reason[static_cast<std::size_t>(n - 2)].push_back(t1->startDb);
                    rel[static_cast<std::size_t>(n - 2)].push_back(tn->startDb - t1->startDb);
                }
        }
        std::array<double, 7> out{};
        for (std::size_t j = 0; j < 7; ++j)
        {
            CAPTURE(j + 2);
            REQUIRE(reason[j].size() >= 6);
            out[j] = lumi::measure::detail::StraightLines(reason[j], rel[j]).fitOver(0, reason[j].size()).slope;
        }
        return out;
    };
    const std::array<double, 7> salC4{0.20, 0.25, 0.69, 0.98, 0.97, 1.65, 1.92};
    const std::array<double, 7> salC6{1.17, 0.73, 2.18, 1.48, 1.53, 1.81, 2.55};
    const std::array<double, 7> c4 = brightness(60);
    const std::array<double, 7> c6 = brightness(84);
    std::ostringstream bright;
    bright << std::fixed << std::setprecision(2) << "HU3-1 Helligkeit je Staerke, n = 2 ... 8 — C4 Modell:";
    for (const double x : c4) bright << ' ' << x;
    bright << " | Salamander:";
    for (const double x : salC4) bright << ' ' << x;
    bright << " — C6 Modell:";
    for (const double x : c6) bright << ' ' << x;
    bright << " | Salamander:";
    for (const double x : salC6) bright << ' ' << x;
    MESSAGE(bright.str());
    // C4: ab Teilton 4 innerhalb des Doppelten von Salamander. C6 nur gemeldet: seit HS-3 a (S187, Kartofelev & Stulov
    // 2014) wird der Hammer an C6 mit der Staerke kaum heller (0,0 … 0,2 gegen 0,7 … 2,6) — die Zaehigkeit des Filzes
    // ist ein Hochpass gleich fuer jede Staerke (Befund hammer-saite/…_S186_befund_leiser_anschlag_diskant.md §6);
    // offener Punkt HS-4, bis dahin bewusst nicht geprueft
    for (std::size_t j = 2; j < 7; ++j)
    {
        CAPTURE(j + 2);
        CHECK(c4[j] > 0.5 * salC4[j]);
        CHECK(c4[j] < 2.0 * salC4[j]);
    }
}

TEST_CASE("Loop hammer tone 31b listening samples (LUMIVIZ_31B_WAV)")
{
    const QString folder = qEnvironmentVariable("LUMIVIZ_31B_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31B_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    const Instrument instrument = grandPiano();
    const auto place = [&](const QString& name, const std::vector<std::pair<int, int>>& tones, double durationMs, double distanceS) {
        const auto distance = static_cast<std::size_t>(distanceS * kStringRate);
        std::vector<float> sequence;
        std::size_t nr = 0;
        for (const auto& [height, velocityLevel] : tones)
        {
            const Sound k = tone(instrument, height, durationMs, velocityLevel);
            const std::size_t ab = 2 * nr * distance;
            if (sequence.size() < ab + k.data.size()) sequence.resize(ab + k.data.size(), 0.0f);
            for (std::size_t i = 0; i < k.data.size(); ++i) sequence[ab + i] += k.data[i] * 0.5f;
            ++nr;
        }
        REQUIRE(writeWav(QDir(folder).filePath(name + QStringLiteral(".wav")), sequence, kStringRate));
    };
    // die Tasten C1 … C8 je ff, mf, pp
    for (const auto& [name, velocityLevel] : {std::pair{"01_c_ff", 0}, std::pair{"02_c_mf", -12}, std::pair{"03_c_pp", -26}})
    {
        std::vector<std::pair<int, int>> tones;
        for (int height = 24; height <= 108; height += 12) tones.emplace_back(height, velocityLevel);
        place(QString::fromLatin1(name), tones, 1200.0, 1.5);
    }
    // C4 lang: die zweite Stufe des Chors
    place(QStringLiteral("04_c4_lang"), {{60, 0}}, 8000.0, 0.0);
    // A0, E1 (eine Saite), G6 (ohne Daempfer) kurz angeschlagen
    place(QStringLiteral("05_kurz"), {{21, -6}, {28, -6}, {91, -6}, {96, -6}}, 250.0, 1.5);
    MESSAGE("Listening samples in " << folder.toStdString());
}

namespace
{

/// Die Toene des Bezugs (P8 a): eine Saite (A0, D#1), zwei (C2), drei (C4, C6, C7); drei
/// Stufen an C4; mit Daempfer (800 ms gehalten), lange gehalten (6 s) und ohne Daempfer (C7).
struct ReferenceTone
{
    int key;
    int velocityLevel;
    int durationMs;
};

constexpr ReferenceTone kReferenceTones[] = {{21, 0, 800},   {27, -12, 800}, {36, -12, 800},  {60, 0, 800}, {60, -12, 800},
                                    {60, -30, 800}, {60, -12, 6000}, {84, -12, 800}, {96, -12, 800}};

/// So breit ist ein Fenster des Pegelverlaufs, der mit der Pruefsumme abgelegt wird.
constexpr double kReferenceWindowS = 0.5;
struct ReferenceValue
{
    std::int64_t frames = 0;
    std::uint64_t checksum = 0;  ///< FNV-1a ueber die Bytes aller Abtastwerte
    std::vector<double> windowDb;  ///< Effektivwert je Fenster, beide Kanaele, in dB
};

std::string referenceName(const ReferenceTone& t)
{
    return "m" + std::to_string(t.key) + ":a" + std::to_string(t.velocityLevel) + ":d" + std::to_string(t.durationMs);
}

/// Die Plattform des Bezugs (IK2-5 a): unter E1 a rechnen clang und MSVC gleich, Linux weicht im letzten Bit ab.
const char* referencePlatform()
{
#if defined(_WIN32)
    return "windows";
#elif defined(__linux__)
    return "linux";
#else
    return "andere";
#endif
}

QString valuesFile(const QString& name)
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/") + name);
}

ReferenceValue referenceValue(const Sound& sound)
{
    ReferenceValue value;
    value.frames = sound.frames();
    std::uint64_t sum = 1469598103934665603ull;
    for (const float sampleValue : sound.data)
    {
        unsigned char bytes[sizeof(float)];
        std::memcpy(bytes, &sampleValue, sizeof(float));
        for (const unsigned char byte : bytes)
        {
            sum ^= byte;
            sum *= 1099511628211ull;
        }
    }
    value.checksum = sum;
    const auto width = static_cast<std::int64_t>(kReferenceWindowS * kStringRate);
    for (std::int64_t ab = 0; ab < value.frames; ab += width)
    {
        const std::int64_t to = std::min(value.frames, ab + width);
        double squares = 0.0;
        for (std::int64_t i = 2 * ab; i < 2 * to; ++i)
            squares += static_cast<double>(sound.data[static_cast<std::size_t>(i)]) * sound.data[static_cast<std::size_t>(i)];
        const double effective = std::sqrt(squares / static_cast<double>(2 * (to - ab)));
        value.windowDb.push_back(effective > 0.0 ? 20.0 * std::log10(effective) : -300.0);
    }
    return value;
}

/// Das Instrument des Bezugs: Hammer-Saite und Tastatur aus der Datei im Format bis Fassung 20 (`hammerString` mit den
/// Kurven, `keyboard` mit `undampedFrom`) — die Datei haelt den Stand fest, an dem der Bezug haengt, und wird nicht
/// mehr geschrieben (34d). Was sie nicht kennt, ist abgeschaltet (zweite Ebene, ungleicher Stoss, Hysterese).
Instrument referenceInstrument(const QJsonObject& o)
{
    const QJsonObject curves = o.value(QStringLiteral("hammerString")).toObject();
    HammerString stringIndex = defaultHammerString();
    for (const CurveSpec& a : curveSpecs())
    {
        const QString name = QString::fromUtf8(a.name.data(), static_cast<qsizetype>(a.name.size()));
        if (curves.contains(name)) stringIndex.*a.field = curveFromJson(curves.value(name));
    }
    sanitizeHammerString(stringIndex);
    // ohne zweite Ebene, gleich was die Vorgabe spaeter setzt (31d-7: die Datei kennt sie nicht)
    stringIndex.polarizationAngleDegrees = {{{21, 0.0}, {108, 0.0}}, {}};
    stringIndex.polarizationCent = {{{21, 0.0}, {108, 0.0}}, {}};
    stringIndex.horizontalRatio = {{{21, 0.0}, {108, 0.0}}, {}};
    // ebenso ohne ungleichen Stoss (31d-7 B, US5 a 1)
    stringIndex.impulseSoft = {{{21, 0.0}, {108, 0.0}}, {}};
    stringIndex.impulseLoud = {{{21, 0.0}, {108, 0.0}}, {}};
    // und ohne Hysterese (HU3-1 c): die Datei traegt den Hammer nach RT-0425 (Masse, p, Q0), mit ε = 0 rechnet er
    // wie vor S159 als Feder F = Q0·u^p
    stringIndex.hammerHysteresis = {{{21, 0.0}, {108, 0.0}}, {}};
    stringIndex.hammerRelaxationUs = {{{21, 1.0}, {108, 1.0}}, {}};
    Instrument instrument = grandPiano();
    const QJsonObject keyboard = o.value(QStringLiteral("keyboard")).toObject();
    instrument.keyboard = keyboardFromJson(keyboard);
    grandpianotest::setString(instrument.layers[0], stringIndex);
    grandpianotest::setUndampedFrom(instrument.layers[0], keyboard.value(QStringLiteral("undampedFrom")).toInt(kDefaultUndampedFrom));
    return instrument;
}

}  // namespace

TEST_CASE("Loop hammer tone 31d-7 reference: the same tones as before the rebuild")
{
    // IK2-5 a: ein Bezug je Plattform — clang und MSVC rechnen unter E1 a Bit fuer Bit gleich; seit 34d jeder Ton Bit
    // fuer Bit (bis 34c im Chor nur der Pegelverlauf mit Toleranz, die Pruefsummen dort waren aelter als 34c)
    const QString stringPath = valuesFile(QStringLiteral("hammer_bezug_saite.json"));
    const QString valuesPath = valuesFile(QStringLiteral("hammer_bezug_%1.txt").arg(QLatin1String(referencePlatform())));
    const bool write = qEnvironmentVariableIntValue("LUMIVIZ_HAMMER_BEZUG_SCHREIBEN") == 1;

    QFile stringFile(stringPath);
    if (!stringFile.open(QIODevice::ReadOnly)) FAIL("werte/hammer_bezug_saite.json missing");
    const Instrument instrument = referenceInstrument(QJsonDocument::fromJson(stringFile.readAll()).object());

    std::map<std::string, ReferenceValue> values;
    for (const ReferenceTone& t : kReferenceTones) values[referenceName(t)] = referenceValue(tone(instrument, t.key, t.durationMs, t.velocityLevel));

    if (write)
    {
        std::ofstream out(valuesPath.toStdString(), std::ios::binary);
        REQUIRE(out.good());
        out << "# Bezug der Hammer-Toene (31d-7, P8 a; je Plattform, IK2-5 a) unter " << std::string(referencePlatform())
            << " - geschrieben von test_LoopHammerTon.cpp (LUMIVIZ_HAMMER_BEZUG_SCHREIBEN=1)\n"
            << "# Ton\tFrames\tPruefsumme\tdB je " << kReferenceWindowS << " s\n";
        out.precision(6);
        out << std::fixed;
        for (const auto& [name, value] : values)
        {
            out << name << '\t' << value.frames << '\t' << value.checksum << '\t';
            for (std::size_t i = 0; i < value.windowDb.size(); ++i) out << (i > 0 ? "," : "") << value.windowDb[i];
            out << '\n';
        }
        MESSAGE("Reference written: " << values.size() << " tones in " << valuesPath.toStdString());
        return;
    }

    std::ifstream in(valuesPath.toStdString(), std::ios::binary);
    if (!in.good())
        FAIL("werte/hammer_bezug_" << std::string(referencePlatform()) << ".txt missing - write it with LUMIVIZ_HAMMER_BEZUG_SCHREIBEN=1");
    std::map<std::string, ReferenceValue> reference;
    std::string row;
    while (std::getline(in, row))
    {
        if (row.empty() || row[0] == '#') continue;
        std::istringstream parts(row);
        std::string name;
        std::string window;
        ReferenceValue value;
        parts >> name >> value.frames >> value.checksum >> window;
        std::istringstream list(window);
        for (std::string number; std::getline(list, number, ',');) value.windowDb.push_back(std::stod(number));
        reference[name] = value;
    }
    CHECK(reference.size() == values.size());
    for (const ReferenceTone& t : kReferenceTones)
    {
        const std::string name = referenceName(t);
        CAPTURE(name);
        const ReferenceValue& value = values[name];
        const auto found = reference.find(name);
        REQUIRE(found != reference.end());
        const ReferenceValue& target = found->second;
        CHECK(value.frames == target.frames);
        CHECK(value.checksum == target.checksum);
        if (value.checksum != target.checksum && value.windowDb.size() == target.windowDb.size())
        {
            // nur zur Deutung: wie weit der Pegelverlauf daneben liegt
            double largest = 0.0;
            for (std::size_t i = 0; i < target.windowDb.size(); ++i)
                if (target.windowDb[i] > -120.0) largest = std::max(largest, std::abs(value.windowDb[i] - target.windowDb[i]));
            MESSAGE(name << ": at most " << largest << " dB beside the reference (windows above −120 dB)");
        }
    }
}

namespace
{

/// Eine Kurve, die ueberall denselben Wert hat.
lumi::core_models::Curve everywhere(double value)
{
    return {{{kKeyMin, value}, {kKeyMax, value}}, {}};
}

/// Die Steigung des Grundtons in dB/s von `vonS` bis `bisS` (Ausgleichsgerade ueber Fenster von 0,2 s
/// alle 0,1 s) — positiv = er faellt.
double fallJeS(const Sound& sound, double hz, double fromS, double toS)
{
    double sx = 0.0;
    double sy = 0.0;
    double sxx = 0.0;
    double sxy = 0.0;
    int count = 0;
    for (double t = fromS; t <= toS + 1e-9; t += 0.1)
    {
        const double y = level(sound, hz, t);
        sx += t;
        sy += y;
        sxx += t * t;
        sxy += t * y;
        ++count;
    }
    return -(count * sxy - sx * sy) / (count * sxx - sx * sx);
}

/// Die tiefste Stelle der Huellkurve des Grundtons unter ihrer Umgebung (± 0,5 s), in Fenstern von
/// 0,05 s zwischen `vonS` und `bisS`, in dB.
double deepestDip(const Sound& sound, double hz, double fromS, double toS)
{
    std::vector<double> envelope;
    for (double t = fromS; t <= toS; t += 0.05) envelope.push_back(db(magnitude(sound, hz, t, 0.05)));
    double lowest = 0.0;
    const int farEnd = 10;
    for (int i = 0; i < static_cast<int>(envelope.size()); ++i)
    {
        double top = envelope[static_cast<std::size_t>(i)];
        for (int j = std::max(0, i - farEnd); j <= std::min(static_cast<int>(envelope.size()) - 1, i + farEnd); ++j)
            top = std::max(top, envelope[static_cast<std::size_t>(j)]);
        lowest = std::max(lowest, top - envelope[static_cast<std::size_t>(i)]);
    }
    return lowest;
}

}  // namespace

TEST_CASE("Loop hammer tone 31d-7 modes in two planes")
{
    const double omega = 2.0 * kPi * 261.6;
    const std::vector<double> three{omega * std::exp2(-1.0 / 1200.0), omega, omega * std::exp2(1.0 / 1200.0)};
    SUBCASE("with γ = 0 the horizontal plane gets nothing")
    {
        const auto modes = planeModes(three, 1.5, 0.0, 0.2, 0.3, 0.05);
        REQUIRE(modes.size() == 3);  // die drei waagrechten fallen weg
        std::complex<double> sum(0.0, 0.0);
        for (const PlaneMode& m : modes)
        {
            sum += m.share;
            REQUIRE(m.form.size() == 6);
            for (int j = 0; j < 3; ++j) CHECK(std::abs(m.form[static_cast<std::size_t>(2 * j + 1)]) < 1e-12);
        }
        CHECK(std::abs(sum - 1.0) < 1e-9);
        // und dieselben Moden wie der Chor in einer Ebene
        const auto course = courseModes(three, 0.2, 0.3);
        for (const CourseMode& c : course)
        {
            double next = 1e300;
            for (const PlaneMode& m : modes) next = std::min(next, std::abs(m.lambda - c.lambda));
            CHECK(next < 1e-9);
        }
    }
    SUBCASE("rotated: Σ g = 1 and both planes carry")
    {
        const auto modes = planeModes(three, 1.5, 30.0 * kPi / 180.0, 0.2, 0.3, 0.05);
        CHECK(modes.size() == 6);
        std::complex<double> sum(0.0, 0.0);
        for (const PlaneMode& m : modes) sum += m.share;
        CHECK(std::abs(sum - 1.0) < 1e-9);
    }
    SUBCASE("one string rotated but without δ: the hammer hits only the coupled direction")
    {
        const auto modes = planeModes({omega}, 0.0, 30.0 * kPi / 180.0, 0.2, 0.3, 0.0);
        REQUIRE(modes.size() == 1);
        CHECK(modes[0].lambda.real() == doctest::Approx(-0.5));
    }
}

TEST_CASE("Loop hammer tone 31d-7 one string: two stages only with γ and δ")
{
    // C4 mit einer Saite: keine Schwebung im Chor im Weg; δ = 3 Cent schwebt mit 0,45 Hz
    HammerString h = grandpianotest::stringOf(grandPiano().layers[0]);
    h.course = everywhere(1.0);
    const int key = 60;
    const double hz = toneHz(key);
    const auto steps = [&](double gammaDegrees, double deltaCent) {
        h.polarizationAngleDegrees = everywhere(gammaDegrees);
        h.polarizationCent = everywhere(deltaCent);
        const Sound sound = toneWith(h, key, 10000.0);
        return std::pair{fallJeS(sound, hz, 0.2, 1.5), fallJeS(sound, hz, 5.0, 9.0)};
    };
    const auto [early0, late0] = steps(0.0, 0.0);
    const auto [early, late] = steps(30.0, 3.0);
    const auto [earlyWithoutDelta, lateWithoutDelta] = steps(30.0, 0.0);
    MESSAGE("C4, one string: γ = 0 " << early0 << " | " << late0 << " dB/s; γ = 30°, δ = 3 Cent " << early << " | " << late
                                     << " dB/s; γ = 30°, δ = 0 " << earlyWithoutDelta << " | " << lateWithoutDelta << " dB/s");
    CHECK(late0 == doctest::Approx(early0).epsilon(0.1));  // eine Ebene: eine Stufe
    CHECK(late < 0.7 * early);                               // zwei Ebenen, verstimmt: zwei Stufen
    CHECK(lateWithoutDelta == doctest::Approx(earlyWithoutDelta).epsilon(0.1));  // ohne δ keine zweite (Tan §3.5)
}

TEST_CASE("Loop hammer tone 31d-7 the second plane fills the dips")
{
    // C4 mit drei Saiten: in einer Ebene loeschen sich die Moden an den Einbruechen fast aus (31d-6)
    HammerString h = grandpianotest::stringOf(grandPiano().layers[0]);
    const int key = 60;
    const double hz = toneHz(key);
    // gemessen S153 (31d-7 A): in einer Ebene 30,7 dB; mit γ = 20°, δ = 2 Cent 9,6 dB (Salamander 10–20 dB);
    // δ = 0,5 Cent fuellt kaum (21,7 dB); γ = 45° vertieft sie (55,6 dB) — beide Richtungen koppeln dann
    // gleich und loeschen sich wie zwei gleiche Saiten aus
    const double without = deepestDip(toneWith(h, key, 8000.0), hz, 0.5, 7.5);
    h.polarizationAngleDegrees = everywhere(20.0);
    h.polarizationCent = everywhere(2.0);
    const double with = deepestDip(toneWith(h, key, 8000.0), hz, 0.5, 7.5);
    MESSAGE("C4, three strings: deepest dip in one plane " << without << " dB, with γ = 20°, δ = 2 cents " << with << " dB");
    CHECK(with < without - 10.0);
}

TEST_CASE("Loop hammer tone 31d-7 phantoms in the second stage from both planes")
{
    // E1, eine Saite, der Phantomteilton bei f10 + f11 (wie 31b-2). In der zweiten Stufe traegt die
    // schwach gekoppelte Richtung: quer kommt am Steg nur ihr senkrechter Anteil c an, die Spannung kommt
    // aus beiden Ebenen (P5 a). Das Verhaeltnis Phantom / (Teilton 10 · Teilton 11) waechst von frueh
    // nach spaet um rund 1/c² — mit γ = 0 bleibt es.
    HammerString h = grandpianotest::stringOf(grandPiano().layers[0]);
    const int key = 28;
    const double hz = toneHz(key);
    const double b = valueAtNote(h.inharmonicity, key, lumi::core_models::Scale::Logarithmic);
    const double f0 = hz / std::sqrt(1.0 + b);
    const auto fk = [&](int k) { return k * f0 * std::sqrt(1.0 + b * k * k); };
    h.bridgeAngleDegrees = everywhere(10.0);  // die Laengskraft deutlich ueber dem Leck der Fenster
    h.polarizationCent = everywhere(10.0);
    const auto growing = [&](double gammaDegrees) {
        h.polarizationAngleDegrees = everywhere(gammaDegrees);
        const Sound sound = toneWith(h, key, 11000.0);
        // die Spitzen im Fenster gesucht: die zweite Richtung liegt um δ hoeher (bei f10 + f11 rund 5 Hz)
        const auto levelAt = [&](double hzApprox, double fromS) {
            return db(magnitude(sound, peak(sound, hzApprox, 20.0, fromS, 1.0), fromS, 1.0));
        };
        const auto ratio = [&](double fromS) {
            return levelAt(fk(10) + fk(11), fromS) - levelAt(fk(10), fromS) - levelAt(fk(11), fromS);
        };
        return ratio(9.0) - ratio(0.3);
    };
    const double without = growing(0.0);
    const double with = growing(30.0);
    MESSAGE("E1, phantom f10 + f11 against the partials, from 0.3 s to 9 s: γ = 0 " << without << " dB, γ = 30° " << with << " dB");
    CHECK(std::abs(without) < 3.0);
    CHECK(with > without + 6.0);
}

TEST_CASE("Loop hammer tone 31d-7 the horizontal ratio: as computed and never slower than Late decay")
{
    // P3-1 a: σ_H = h·σ_V, der innere Verlust bleibt σ_s = σ_spät. (Befund S153 zu P3 a: mit
    // σ_s = (1 − h)·σ_spät fiel σ_s bei einer Saite ganz heraus, im Chor klangen die Gegenlagen langsamer
    // als *Late decay*.)
    HammerString h = grandpianotest::stringOf(grandPiano().layers[0]);
    const int key = 60;
    const double hz = toneHz(key);
    SUBCASE("in the course: with and without h nothing sounds slower than σ_late")
    {
        // an den Eigenwerten gemessen — am Ton schwebt die zweite Stufe des Chors langsamer als jedes
        // Fenster, eine Gerade dort misst Zufall. A = −σ_s·I − (positiv semidefinit): kein Re λ ueber −σ_s.
        const double omega = 2.0 * kPi * hz;
        const std::vector<double> three{omega * std::exp2(-0.5 / 1200.0), omega, omega * std::exp2(0.5 / 1200.0)};
        const double sigmaEarly = 1.3;
        const double sigmaLate = 0.43;
        const double sigmaV = (sigmaEarly - sigmaLate) / 3.0;
        for (const double ratio : {0.0, 0.5})
        {
            CAPTURE(ratio);
            const auto modes = planeModes(three, 1.5, 20.0 * kPi / 180.0, sigmaLate, sigmaV, ratio * sigmaV);
            double slow = 1e300;
            for (const PlaneMode& m : modes) slow = std::min(slow, -m.lambda.real());
            CHECK(slow >= sigmaLate - 1e-12);
        }
    }
    h.course = everywhere(1.0);
    h.polarizationAngleDegrees = everywhere(30.0);
    h.polarizationCent = everywhere(3.0);
    // die langsamste Mode des Grundtons, wie der Ton sie rechnet (P3-1 a)
    const auto computed = [&](double ratio) {
        const double early = valueAtNote(h.decayS, key, lumi::core_models::Scale::Logarithmic);
        const double late = std::max(early, valueAtNote(h.decayLateS, key, lumi::core_models::Scale::Logarithmic));
        const double sigmaEarly = std::log(1000.0) / early;
        const double sigmaLate = std::log(1000.0) / late;
        const double sigmaV = sigmaEarly - sigmaLate;
        const auto modes =
            planeModes({2.0 * kPi * hz}, 3.0, 30.0 * kPi / 180.0, sigmaLate, sigmaV, ratio * sigmaV);
        double slow = 1e300;
        for (const PlaneMode& m : modes) slow = std::min(slow, -m.lambda.real());
        return 20.0 / std::log(10.0) * slow;  // dB/s
    };
    const auto measured = [&](double ratio) {
        h.horizontalRatio = everywhere(ratio);
        return fallJeS(toneWith(h, key, 14000.0), hz, 7.0, 13.0);
    };
    const double without = measured(0.0);
    const double with = measured(0.5);
    MESSAGE("C4, one string, γ = 30°: second stage h = 0 " << without << " dB/s (computed " << computed(0.0) << "), h = 0,5 "
                                                           << with << " dB/s (computed " << computed(0.5) << ")");
    CHECK(without == doctest::Approx(computed(0.0)).epsilon(0.05));
    CHECK(with == doctest::Approx(computed(0.5)).epsilon(0.05));
    CHECK(with > without * 1.2);  // waagrechter Verlust am Steg verkuerzt die zweite Stufe
}

TEST_CASE("Loop hammer tone 31d-7 B impulse per string: the modes")
{
    // US5 a 2: der Stoss je Saite aus u, und die Anteile vom Hammer zum Steg summieren sich bei γ = 0 fuer jedes u zu 1
    CHECK(impulsePerString(1, 0.5).empty());
    CHECK(impulsePerString(3, 0.0).empty());
    CHECK(impulsePerString(2, 0.25) == std::vector<double>{1.25, 0.75});
    CHECK(impulsePerString(3, 0.25) == std::vector<double>{1.25, 1.0, 0.75});
    const double omega = 2.0 * kPi * 261.6;
    const std::vector<double> three{omega * std::exp2(-1.0 / 1200.0), omega, omega * std::exp2(1.0 / 1200.0)};
    for (const double u : {0.0, 0.3, 0.8})
    {
        CAPTURE(u);
        const auto modes = planeModes(three, 1.5, 0.0, 0.2, 0.3, 0.05, impulsePerString(3, u));
        std::complex<double> sum(0.0, 0.0);
        for (const PlaneMode& m : modes) sum += m.share;
        CHECK(std::abs(sum - 1.0) < 1e-9);
    }
}

TEST_CASE("Loop hammer tone 31d-7 B impulse per string: at the tone")
{
    // US5 a 3: im Chor flachere Einbrueche; bei einer Saite aendert u nichts; leise und laut an ihren Stufen
    HammerString h = grandpianotest::stringOf(grandPiano().layers[0]);
    const int key = 60;
    const double hz = toneHz(key);
    SUBCASE("C4 with three strings: the unequal impulse fills the dips")
    {
        const double same = deepestDip(toneWith(h, key, 8000.0), hz, 0.5, 7.5);
        h.impulseSoft = everywhere(0.25);
        h.impulseLoud = everywhere(0.25);
        const double unequal = deepestDip(toneWith(h, key, 8000.0), hz, 0.5, 7.5);
        MESSAGE("C4, three strings: deepest dip with equal impulse " << same << " dB, with u = 0.25 " << unequal << " dB");
        CHECK(unequal < same - 10.0);
    }
    SUBCASE("one string: u changes nothing — bit for bit")
    {
        h.course = everywhere(1.0);
        const Sound without = toneWith(h, key, 3000.0);
        h.impulseSoft = everywhere(0.5);
        h.impulseLoud = everywhere(0.7);
        const Sound with = toneWith(h, key, 3000.0);
        REQUIRE(without.data.size() == with.data.size());
        CHECK(std::memcmp(without.data.data(), with.data.data(), without.data.size() * sizeof(float)) == 0);
    }
    SUBCASE("soft at velocity level −16 and loud at −4; linear in between; fixed at the limits")
    {
        const auto withU = [&](double soft, double loudness, int velocityLevel) {
            h.impulseSoft = everywhere(soft);
            h.impulseLoud = everywhere(loudness);
            return toneWith(h, key, 1500.0, velocityLevel);
        };
        const auto same = [](const Sound& a, const Sound& b) {
            REQUIRE(a.data.size() == b.data.size());
            float largest = 0.0f;
            float distance = 0.0f;
            for (std::size_t i = 0; i < a.data.size(); ++i)
            {
                largest = std::max(largest, std::abs(a.data[i]));
                distance = std::max(distance, std::abs(a.data[i] - b.data[i]));
            }
            return distance <= 1e-5f * largest;
        };
        CHECK(same(withU(0.5, 0.0, kImpulseLevelSoft), withU(0.5, 0.5, kImpulseLevelSoft)));
        CHECK(same(withU(0.5, 0.0, kImpulseLevelLoud), withU(0.0, 0.0, kImpulseLevelLoud)));
        CHECK(same(withU(0.5, 0.0, -10), withU(0.25, 0.25, -10)));  // die Mitte
        CHECK(same(withU(0.5, 0.0, -30), withU(0.5, 0.5, -30)));    // unter leise: leise
        CHECK(same(withU(0.5, 0.0, 0), withU(0.0, 0.0, 0)));        // ueber laut: laut
        CHECK_FALSE(same(withU(0.5, 0.0, -10), withU(0.0, 0.0, -10)));  // der Stoss wirkt ueberhaupt
    }
}
