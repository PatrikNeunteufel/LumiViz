/**
 ****************************************************************************************
 * @file   test_LoopInstrumentTones.cpp
 * @brief  Loop: every tone of the bundled instruments has its pitch and its length
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound, without a window, without the audio engine: the tones are computed and counted.
 * Until S304 (TA1 a) in `test_LoopInstrument.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "LoopWithoutEngine.hpp"
#include "FakeTone.hpp"
#include "loop/Editing.hpp"
#include "loop/Soundboard.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <map>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Qt application for one case: the program folder from which the program looks for
/// `asset/loop` (the kit and the bundled instruments).
struct InstrumentApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

using looptest::soundsWithoutEngine;
using looptest::readWav;
using looptest::repoRoot;

/// A loop with an instrument pattern of four bars (64 steps) in one channel.
Loop noteLoop(std::vector<Note> notes, const QString& instrument = QStringLiteral("organ"))
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("M");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.notes = std::move(notes);
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

float peak(const std::vector<float>& data)
{
    float largest = 0.0f;
    for (const float value : data) largest = std::max(largest, std::abs(value));
    return largest;
}

/// The period of a tone in samples, from the autocorrelation of an
/// excerpt — the shift with the largest agreement.
int period(const Sound& sound, int begin, int length, int from, int to)
{
    int best = from;
    double bestValue = -1e30;
    for (int lag = from; lag <= to; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i < length; ++i)
            sum += static_cast<double>(sound.data[static_cast<std::size_t>(2 * (begin + i))]) *
                     sound.data[static_cast<std::size_t>(2 * (begin + i + lag))];
        if (sum > bestValue)
        {
            bestValue = sum;
            best = lag;
        }
    }
    return best;
}

/// Write stereo values as a WAV with 16 bits (for the listening samples).
bool writeWav(const QString& filePath, const std::vector<float>& data, int rate)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const auto bytes = static_cast<std::uint32_t>(data.size() * 2);
    const auto u32 = [&file](std::uint32_t value) { file.write(reinterpret_cast<const char*>(&value), 4); };
    const auto u16 = [&file](std::uint16_t value) { file.write(reinterpret_cast<const char*>(&value), 2); };
    file.write("RIFF");
    u32(36 + bytes);
    file.write("WAVEfmt ");
    u32(16);
    u16(1);
    u16(2);
    u32(static_cast<std::uint32_t>(rate));
    u32(static_cast<std::uint32_t>(rate) * 4);
    u16(4);
    u16(16);
    file.write("data");
    u32(bytes);
    for (const float value : data)
    {
        const auto whole = static_cast<std::int16_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
        file.write(reinterpret_cast<const char*>(&whole), 2);
    }
    return true;
}

}  // namespace

TEST_SUITE("LoopInstrumentTones")
{
    TEST_CASE("Loop instrument: every computed tone has its pitch and its length and ends at zero")
    {
        CHECK(toneHz(69) == doctest::Approx(440.0));
        CHECK(toneHz(57) == doctest::Approx(220.0));
        CHECK(toneName(60) == QStringLiteral("C4"));
        CHECK(toneName(61) == QStringLiteral("C#4"));
        CHECK(toneName(kPitchMin) == QStringLiteral("A0"));  // since S132 (S-T1 a) the key range of a piano; until then C1
        CHECK(toneName(kPitchMax) == QStringLiteral("C8"));  // until then C7

        // the bundled instruments: the files under asset/loop/instruments, sorted by title
        const InstrumentApp app;  // the program folder for the search for the folder
        CHECK(QDir(instrumentFolder()).dirName() == QStringLiteral("instruments"));
        const std::vector<Instrument>& all = instruments();
        // seven general ones and seven for House (request Patrik S110), plus sixteen made of
        // layers, seven of them unusual, and nineteen for the genre examples
        // (request Patrik S111), six computed drums (stage 11f, S117); S123: eleven made of shapes,
        // thirteen from bundled samples, eleven more drums (six computed, five from samples)
        // and three brushes (S124, stage 21d)
        // S178 (34g, KS4 a): nine from the core `bar`; the replicas marimba, vibraphone, kalimba are called synth_<name>
        // S179 (34h, TM4 a): seven from the core `membrane`; the replica conga is called synth_conga
        // with LUMIVIZ_LOCAL_INSTRUMENTS=1 those that are only on this computer come on top (36-10d)
        REQUIRE(std::count_if(all.begin(), all.end(), [](const Instrument& i) { return !isLocalInstrument(i.name); }) == 159);  // S331 (38-9): flute, alto_flute, shakuhachi, pipe_organ; S326 (37-9): six reed instruments; S323 (36-10c): three string sections; S323 (36-10b): violin, viola, cello; S302 (31h-1): grand_piano_glass, grand_piano_glass_thin; S274 (34m-9): alphorn;
                                     // S273 (34m-9): trombone, trumpet; S262 (GS-4): classical_guitar_6d; S243 (34k-9):
                                     // harpsichord, concert_harp, classical_guitar, lute, oud; S192 (34j-8): accordion,
                                     // harmonium, melodica, harmonica; S181 (34i): upright_piano, honky_tonk_piano,
                                     // electric_grand_piano, clavinet_modal; S157 (31d-8): grand_piano; S133 (stage
                                     // 23g): eight old ones as <name>_old, six new ones (S-G3 a)
        for (std::size_t i = 1; i < all.size(); ++i)
            CHECK(all[i - 1].title.compare(all[i].title, Qt::CaseInsensitive) <= 0);
        CHECK(all.front().title == QStringLiteral("808 Bass"));  // digits come before letters
        CHECK(all.back().title == QStringLiteral("Xylophone"));
        for (const char* name : {"bass", "guitar", "lead", "organ", "piano", "synth_strings", "synth_violin", "acid_bass",
                                 "chord_stab", "house_organ", "house_piano", "pluck", "sub_bass", "warm_pad",
                                 "bell", "tine_piano", "brass", "synth_flute", "super_saw", "fifth_pad", "overdrive_guitar",
                                 "synth_kalimba", "synth_marimba", "cascade", "siren", "alien_choir", "broken_radio", "ghost",
                                 "growl_bass", "reverse_swell",
                                 "trance_lead", "trance_pluck", "rolling_bass", "hoover", "clavinet", "slap_bass",
                                 "clean_guitar", "muted_guitar", "round_bass", "bass_808", "reese_bass", "upright_bass",
                                 "nylon_guitar", "synth_sax", "synth_vibraphone", "steel_drum", "cowbell", "synth_conga", "clave",
                                 "drum_kick", "drum_tom", "drum_snare", "drum_clap", "drum_hat_closed", "drum_hat_open",
                                 "shape_heart_pad", "shape_rings_choir", "shape_infinity_drone", "shape_gear_bass",
                                 "shape_moon_bass", "shape_star_lead", "shape_bolt_pluck", "shape_flower_flute",
                                 "shape_smiley_keys", "shape_atom_bell", "shape_cat",
                                 "female_choir", "hum_pad", "vocal_lead", "vocal_chop", "harp", "koto",
                                 "dulcimer", "thumb_piano", "sampled_shakuhachi", "sampled_alto_sax", "sampled_alto_flute", "angel_harp",
                                 "wind_voices", "drum_kick_808", "drum_tom_low", "drum_tom_high", "drum_shaker",
                                 "drum_ride", "drum_crash", "drum_kick_punch", "drum_snare_fat", "drum_clap_stack",
                                 "drum_hat_shake", "drum_beatbox_kick", "drum_brush_tap", "drum_brush_slap",
                                 "drum_brush_sweep", "grand_piano", "grand_piano_glass", "grand_piano_glass_thin", "marimba", "xylophone", "vibraphone", "glockenspiel",
                                 "tubular_bells", "celesta", "kalimba", "tine_electric_piano", "reed_electric_piano",
                                 "low_tom", "timpani", "bass_drum", "snare_drum", "tabla", "conga", "bongo", "synth_conga"})
        {
            CAPTURE(name);
            const Instrument* found = findInstrument(QString::fromLatin1(name));
            REQUIRE(found != nullptr);
            CHECK(found->name == QString::fromLatin1(name));  // a bundled one is called like its file
            CHECK_FALSE(found->title.isEmpty());
        }
        CHECK(findInstrument(QStringLiteral("house_piano"))->title == QStringLiteral("House Piano"));
        CHECK(findInstrument(QStringLiteral("tuba")) == nullptr);
        CHECK(findInstrument(instrumentDefault()) != nullptr);  // the instrument of a new pattern exists
        CHECK(findInstrument(QStringLiteral("guitar"))->layers[0].oscillation == Oscillation::String);
        CHECK(findInstrument(QStringLiteral("synth_strings"))->layers[0].voices == 3);

        for (const Instrument& instrument : all)
        {
            CAPTURE(instrument.name.toStdString());
            CHECK(findInstrument(instrument.name) == &instrument);
            // one to four layers, all on; the first lies on the note and starts at once
            REQUIRE_FALSE(instrument.layers.empty());
            CHECK(instrument.layers.size() <= static_cast<std::size_t>(kLayersMax));
            // (not the six drums from stage 11f: they are built for the note C2 and carry where
            // the strike belongs as Transpose — their pitch is checked by the case "Loop Instrument 11f")
            // (S128, decisions Patrik C2 a and C2-G a: Cowbell and Clave are recordings, their fundamental lies on the
            // note of the loops — 81 and 84 —, not on the pitch of the strike; the values are pinned down by
            // test_LoopValues)
            const bool strike = instrument.kind == QStringLiteral("drums") || instrument.name == QStringLiteral("cowbell") ||
                                instrument.name == QStringLiteral("clave");
            if (!strike) CHECK(instrument.layers[0].offsetSemitones == 0);
            CHECK(instrument.layers[0].onsetMs == 0.0);
            double longestReleaseTail = 0.0;
            double vibrato = 0.0;
            for (const Layer& layer : instrument.layers)
            {
                CHECK(layer.on);
                longestReleaseTail = std::max(longestReleaseTail, layer.releaseMs);
                vibrato = std::max(vibrato, layer.vibratoCent);
            }
            // A4, held half a second: as long as the note and the longest release tail;
            // sample layers (S123) get their recording from the WAV file beforehand
            looptest::rememberSamplesWithoutEngine(instrument);
            // S274 (NT1 a): if A4 does not sound on the instrument (the alphorn plays only its natural tones), the key
            // is silent, and the next playable one is computed; its pitch (n · F♯1) is checked by
            // test_InstrumentModelsBrass; S326 (37-9): the same for the bassoon, whose fingerings end at F4 (pitch:
            // test_InstrumentModelsReedPipe)
            const auto playable = corePlayableKeys(instrument);
            const bool naturalTonesOnly = !keyIsSounding(playable, 69);
            int probe = 69;
            if (naturalTonesOnly)
            {
                for (const auto& t : playable)
                    if (std::abs(t.note - 69) < std::abs(probe - 69) || probe == 69) probe = t.note;
                CHECK(peak(renderTone(instrument, 69, 500.0, kRate).data) == 0.0f);
            }
            const Sound tone = renderTone(instrument, probe, 500.0, kRate);
            const std::int64_t releaseTail = std::llround(std::max(5.0, longestReleaseTail) * kRate / 1000.0);
            // the hammer string (S157, 31d-8: grand_piano) computes its length itself — held, then the
            // tail under the damper and the response of the soundboard (checked in test_LoopHammerTone.cpp)
            const bool hammer = isCoreLayer(instrument.layers[0]);
            if (hammer)
                CHECK(tone.frames() > 22050);
            else
                CHECK(tone.frames() == 22050 + releaseTail);
            const float largest = peak(tone.data);
            MESSAGE(instrument.title.toStdString() << ": A4, " << tone.frames() << " samples, peak "
                                                   << std::to_string(largest));
            CHECK(largest > 0.05f);
            // Since stage 27c the Volume of the instruments is at the reference (LL2 a; the loudness is pinned down by
            // test_LoopLevel.cpp), the protection against clipping sits at the output (LL7 a) — a
            // peak above 0.75 is no longer an error there. The drums stay as they are until stage 27d.
            // S179 (34h-6): the kit drums of the core `membrane` are at the reference like every core instrument (peak
            // around 2 at ff); the Volume of their kit makes them softer (modelled_drums: bass drum 0.42) — the limit
            // does not apply to them
            const bool drum = instrument.kind == QLatin1String("drums") &&
                              !(isCoreLayer(instrument.layers[0]) && instrument.layers[0].coreName == QStringLiteral("membrane"));
            if (drum) CHECK(largest <= 0.75f);
            bool isFinite = true;
            bool bothSame = true;
            for (std::size_t i = 0; i + 1 < tone.data.size(); i += 2)
            {
                if (!std::isfinite(tone.data[i])) isFinite = false;
                if (tone.data[i] != tone.data[i + 1]) bothSame = false;
            }
            CHECK(isFinite);
            // both sides equal — unless a layer sits to the side with Pan or plays Stereo XY
            // (S123: instruments made of shapes, such as Rings Choir and Atom Bell), or the hammer string sounds
            // through a body with listening points left and right (31c-7; S244: harp, harpsichord, lute, oud have one
            // listening point and sound the same on both sides — the number of listening points is in the body, not in
            // the test)
            const bool stereo = std::any_of(instrument.layers.begin(), instrument.layers.end(), [](const Layer& s) {
                if (s.pan != 0.0 || s.stereoXY) return true;
                if (!isCoreLayer(s) || s.bodyRef.isEmpty()) return false;
                const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardOf(s.bodyRef);
                return noiseFloor && noiseFloor->left != noiseFloor->right;
            });
            CHECK(bothSame == !stereo);
            // the sound ends at zero: no click at the end
            CHECK(std::abs(tone.data[tone.data.size() - 2]) < 0.002f);
            // the pitch: 440 Hz are 100.2 samples per oscillation — with vibrato it fluctuates
            // by as many cents as the instrument states (the siren: 100)
            const double fluctuation = std::exp2(std::max(vibrato, 20.0) / 1200.0);
            // S178 (34g): the bar instruments of the core `bar` are inharmonic (glockenspiel and celesta 1 : 2.76 :
            // 5.40), the tubular bells sound an octave below mode 4 (IC) — the period does not fit there; what is
            // checked on the tone is that the first mode lies where the core puts it (f_1 = f_Note · fundamentalRatio),
            // an octave lower at half the height
            const bool isToneBar = isCoreLayer(instrument.layers[0]) && instrument.layers[0].coreName == QStringLiteral("bar");
            if (isToneBar)
            {
                const lumi::core_models::tonebar::ToneBarPerformance performance = lumi::core_models::tonebar::performanceFrom(instrument.layers[0].coreValues);
                const auto firstMode = [&](const Sound& k, int note) {
                    const double f1 = 440.0 * std::exp2((note - 69) / 12.0) *
                                      lumi::core_models::valueAtNote(performance.fundamentalPerNote, std::clamp(note, performance.noteMin, performance.noteMax), lumi::core_models::Scale::Linear);
                    double bestF = f1, bestMagnitude = -1.0;
                    const std::size_t begin = 2400, n = 16384;
                    for (double f = 0.95 * f1; f <= 1.05 * f1; f *= 1.0005)
                    {
                        std::complex<double> s(0.0, 0.0);
                        for (std::size_t i = 0; i < n && 2 * (begin + i) < k.data.size(); ++i)
                        {
                            const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
                            s += w * k.data[2 * (begin + i)] * std::polar(1.0, -2.0 * std::numbers::pi * f * static_cast<double>(begin + i) / kRate);
                        }
                        if (std::abs(s) > bestMagnitude)
                        {
                            bestMagnitude = std::abs(s);
                            bestF = f;
                        }
                    }
                    return 1200.0 * std::log2(bestF / f1);
                };
                CHECK(std::abs(firstMode(tone, 69)) < 15.0);
                CHECK(std::abs(firstMode(renderTone(instrument, 57, 500.0, kRate), 57)) < 15.0);
            }
            // S179 (34h): the drums of the core `membrane` play one tone for the whole role (the note selects nothing) —
            // the timpani puts its (1,1) on the note within its key range C3–G3; both are checked by
            // test_InstrumentModelsMembrane at the core (A4 and A3 lie outside, the period does not fit there)
            const bool isDrumCore = isCoreLayer(instrument.layers[0]) && instrument.layers[0].coreName == QStringLiteral("membrane");
            if (!strike && !isDrumCore && !naturalTonesOnly &&
                !(isToneBar && (instrument.name == QStringLiteral("glockenspiel") || instrument.name == QStringLiteral("celesta") ||
                                instrument.name == QStringLiteral("tubular_bells"))))
            {
                // 36-10c: counted from the beat — a section begins `lead` before it, its onsets are spread around it (BO38 a)
                const int p = period(tone, 6000 + static_cast<int>(tone.lead), 4000, 80, 125);
                CHECK(p >= std::floor(100.2 / fluctuation) - 1);
                CHECK(p <= std::ceil(100.2 * fluctuation) + 1);
                // an octave lower, twice the period
                const Sound low = renderTone(instrument, 57, 500.0, kRate);
                if (keyIsSounding(playable, 57))
                {
                    const int pLow = period(low, 6000 + static_cast<int>(low.lead), 4000, 160, 250);
                    CHECK(pLow >= std::floor(200.5 / fluctuation) - 1);
                    CHECK(pLow <= std::ceil(200.5 * fluctuation) + 1);
                }
                else
                {
                    // S326 (37-9): the oboe begins at A#3 — A3 is silent, the octave above has half the period
                    CHECK(peak(low.data) == 0.0f);
                    const Sound high = renderTone(instrument, 81, 500.0, kRate);
                    const int pHigh = period(high, 6000 + static_cast<int>(high.lead), 4000, 40, 62);
                    CHECK(pHigh >= std::floor(50.1 / fluctuation) - 1);
                    CHECK(pHigh <= std::ceil(50.1 * fluctuation) + 1);
                }
            }
            // the same call gives the same values
            CHECK(renderTone(instrument, probe, 500.0, kRate).data == tone.data);
            // the edges of the key range and another sample rate compute without nonsense
            for (const int height : {kPitchMin, kPitchMax})
            {
                const Sound rim = renderTone(instrument, height, 200.0, 48000);
                CHECK(rim.frames() > 9600);
                bool edgeFinite = true;
                for (const float value : rim.data)
                    if (!std::isfinite(value)) edgeFinite = false;
                CHECK(edgeFinite);
                if (drum) CHECK(peak(rim.data) <= 0.9f);
            }
        }
        // a longer note is a longer sound; without a duration or rate there is none
        CHECK(renderTone(all[0], 60, 1000.0, kRate).frames() > renderTone(all[0], 60, 500.0, kRate).frames());
        CHECK(renderTone(all[0], 60, 0.0, kRate).frames() == 0);
        CHECK(renderTone(all[0], 60, 500.0, 0).frames() == 0);
        // at most `kToneMaxSeconds`
        CHECK(renderTone(*findInstrument(QStringLiteral("organ")), 60, 60000.0, 8000).frames() ==
              static_cast<std::int64_t>(kToneMaxSeconds * 8000));
    }
}
