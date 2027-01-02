/**
 ****************************************************************************************
 * @file   test_LoopInstrument.cpp
 * @brief  Loop, stage 9a: instrument patterns — notes in the model and in the file,
 *         the computed instruments, notes in the tone core
 *         (docs/audio/Loop_Konzept.md §4f, decision I1 c)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without an audio engine: the tones are computed and
 * counted. `LUMIVIZ_INSTRUMENT_WAV=<folder>` stores listening samples — per
 * instrument a scale with a chord and one pass of the example
 * `asset/loop/instrument_demo.lvloop`.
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

/// Qt application for one case: the program folder from which the program
/// looks for `asset/loop` (the kit and the bundled instruments).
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
/// excerpt — the shift with the greatest agreement.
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

/// Write stereo values as WAV with 16 bit (for the listening samples).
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

TEST_SUITE("LoopInstrument")
{
    TEST_CASE("Loop Instrument: notes in the model — sanitize and the names of the tones and the file")
    {
        // --- the names of the tones
        CHECK(toneSound(QStringLiteral("piano"), 60, 500) == QStringLiteral("inst:piano:60:500"));
        CHECK(isTone(QStringLiteral("inst:piano:60:500")));
        CHECK_FALSE(isTone(QStringLiteral("kit:kick")));
        QString instrument;
        int height = 0;
        int ms = 0;
        REQUIRE(parseTone(QStringLiteral("inst:bass:33:125"), instrument, height, ms));
        CHECK(instrument == QStringLiteral("bass"));
        CHECK(height == 33);
        CHECK(ms == 125);
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:33"), instrument, height, ms));
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:x:125"), instrument, height, ms));
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:33:0"), instrument, height, ms));
        CHECK_FALSE(parseTone(QStringLiteral("kit:kick"), instrument, height, ms));

        // --- sanitize: into the limits, sorted, one per step and pitch, nothing beyond the end
        Loop loop = noteLoop({{8, 4, 64, 1.0},
                               {0, 4, 60, 0.8},
                               {0, 2, 60, 0.5},      // the same position and pitch: the first one stays
                               {0, 4, 200, 1.0},     // too high: the top tone (C8)
                               {4, 0, 10, 2.0},      // length 0, too low, too loud
                               {60, 16, 62, 1.0},    // reaches beyond the end: becomes shorter
                               {64, 4, 62, 1.0},     // starts behind the end: goes
                               {-1, 4, 62, 1.0},     // before the start: goes
                               {12, 4, 62, 0.0}},    // without volume: goes
                              QString());
        const Pattern& m = loop.pattern[0];
        CHECK(m.instrument == QStringLiteral("piano"));  // without a spec the first one of the selection
        REQUIRE(m.notes.size() == 5);
        CHECK(m.notes[0] == Note{0, 4, 60, 0.8});
        CHECK(m.notes[1] == Note{0, 4, kPitchMax, 1.0});
        CHECK(m.notes[2] == Note{4, 1, kPitchMin, 1.0});
        CHECK(m.notes[3] == Note{8, 4, 64, 1.0});
        CHECK(m.notes[4] == Note{60, 4, 62, 1.0});
        CHECK(m.lanes.empty());
        CHECK(m.rows.empty());

        // --- the sounds: one per pitch and duration; 120 BPM, one step is 125 ms
        CHECK(loop.noteMs(m.notes[0]) == 500);
        CHECK(loop.noteMs(m.notes[2]) == 125);
        CHECK(loop.soundNames() == QStringList{QStringLiteral("inst:piano:60:500"), toneSound(QStringLiteral("piano"), kPitchMax, 500),
                                               toneSound(QStringLiteral("piano"), kPitchMin, 125), QStringLiteral("inst:piano:64:500"),
                                               QStringLiteral("inst:piano:62:500")});
        CHECK(toneSound(QStringLiteral("piano"), 60, 500) == QStringLiteral("inst:piano:60:500"));
        // the duration depends on the tempo
        loop.bpm = 60.0;
        CHECK(loop.soundNames().first() == QStringLiteral("inst:piano:60:1000"));
        loop.bpm = 120.0;

        // --- the file: there and back, beside a drum kit pattern
        Pattern drums;
        drums.name = QStringLiteral("D");
        drums.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
        loop.pattern.push_back(drums);
        loop.pattern[0].loudness = 0.8;
        loop.pattern[0].pan = -0.25;
        loop.pattern[0].muted = true;
        loop.channels[0].clips.push_back({QStringLiteral("D"), 4, 1});
        loop.sanitize();
        const QJsonObject json = asJson(loop);
        const QJsonObject first = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
        CHECK(first.value(QStringLiteral("kind")).toString() == QStringLiteral("instrument"));
        CHECK(first.value(QStringLiteral("instrument")).toString() == QStringLiteral("piano"));
        CHECK(first.value(QStringLiteral("notes")).toArray().size() == 5);
        CHECK_FALSE(first.contains(QStringLiteral("tracks")));
        const QJsonObject second = json.value(QStringLiteral("patterns")).toArray().at(1).toObject();
        CHECK(second.value(QStringLiteral("kind")).toString() == QStringLiteral("drumkit"));
        CHECK_FALSE(second.contains(QStringLiteral("notes")));

        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, {}, &report));
        CHECK(report.isEmpty());
        CHECK(loaded == loop);

        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("noten.lvloop"));
        REQUIRE(saveLoop(loop, filePath));
        Loop fromFile;
        REQUIRE(loadLoop(filePath, fromFile));
        CHECK(fromFile == loop);
        // one line per note
        QFile file(filePath);
        REQUIRE(file.open(QIODevice::ReadOnly));
        CHECK(file.readAll().contains("[0, 4, 60, 0.8]"));
    }

    TEST_CASE("Loop Instrument: new instrument clip — and the grid takes the notes along")
    {
        Loop loop;
        (void)addChannel(loop);
        REQUIRE(newClip(loop, 0, 0, PatternKind::Instrument) == 0);
        REQUIRE(loop.pattern.size() == 1);
        CHECK(loop.pattern[0].kind == PatternKind::Instrument);
        CHECK(loop.pattern[0].instrument == QStringLiteral("piano"));
        CHECK(loop.pattern[0].bars == kBarsNew);
        CHECK(loop.pattern[0].notes.empty());
        REQUIRE(newClip(loop, 0, 4) == 1);  // the default stays the drum kit
        CHECK(loop.pattern[1].kind == PatternKind::Drumkit);

        // 4 steps per beat: onset on the beat, on the half, on a quarter
        Pattern* m = patternIn(loop, loop.pattern[0].name);
        REQUIRE(m != nullptr);
        m->notes = {{0, 4, 60, 1.0}, {6, 2, 62, 1.0}, {9, 1, 64, 1.0}, {16, 8, 65, 1.0}};
        loop.sanitize();

        // to 2 steps per beat: the quarter no longer exists, the lengths are halved
        Loop coarse = loop;
        REQUIRE(setGrid(coarse, 4, 2));
        const std::vector<Note>& g = coarse.pattern[0].notes;
        REQUIRE(g.size() == 3);
        CHECK(g[0] == Note{0, 2, 60, 1.0});
        CHECK(g[1] == Note{3, 1, 62, 1.0});
        CHECK(g[2] == Note{8, 4, 65, 1.0});

        // to 8 steps per beat: everything stays, the lengths are doubled
        Loop fine = loop;
        REQUIRE(setGrid(fine, 4, 8));
        const std::vector<Note>& f = fine.pattern[0].notes;
        REQUIRE(f.size() == 4);
        CHECK(f[1] == Note{12, 4, 62, 1.0});
        CHECK(f[2] == Note{18, 2, 64, 1.0});
        CHECK(f[3] == Note{32, 16, 65, 1.0});

        // 3 beats per bar: what lay in the fourth beat goes; the second bar starts at step 12
        Loop three = loop;
        m = patternIn(three, three.pattern[0].name);
        m->notes.push_back({13, 2, 67, 1.0});  // fourth beat of the first bar
        three.sanitize();
        REQUIRE(setGrid(three, 3, 4));
        const std::vector<Note>& d = three.pattern[0].notes;
        REQUIRE(d.size() == 4);
        CHECK(d[3] == Note{12, 8, 65, 1.0});
    }

    TEST_CASE("Loop Instrument: the loop core plays notes as voices — a chord sounds together")
    {
        // a chord of three tones on step 0, a fourth tone on step 8, the first once more on 16
        Loop loop = noteLoop({{0, 4, 60, 1.0}, {0, 4, 64, 0.5}, {0, 4, 67, 1.0}, {8, 2, 72, 1.0}, {16, 4, 60, 1.0}});
        loop.pattern[0].loudness = 0.5;
        loop.pattern[0].pan = 0.5;
        const Procedure procedure = plane(loop, kRate);
        CHECK(procedure.soundNames.size() == 4);  // 60 occurs twice, with the same duration
        REQUIRE(procedure.voices.size() == 4);
        // the voice of tone 60: two strikes, 16 steps apart
        const Voice& first = procedure.voices[0];
        CHECK(procedure.soundNames[first.sound] == QStringLiteral("inst:organ:60:500"));
        REQUIRE(first.strikes.size() == 2);
        CHECK(first.strikes[0].frame == 0);
        CHECK(first.strikes[1].frame == std::llround(16 * procedure.stepFrames));
        // Volume: note times pattern times loop; panning to the right reduces the left
        CHECK(first.strikes[0].left == doctest::Approx(0.25f));
        CHECK(first.strikes[0].right == doctest::Approx(0.5f));
        CHECK(procedure.voices[1].strikes[0].right == doctest::Approx(0.25f));
        CHECK(procedure.voices[3].strikes[0].frame == std::llround(8 * procedure.stepFrames));
        CHECK(procedure.passFrames == std::llround(64 * procedure.stepFrames));

        // compute: with sounds made only of ones the three tones of the chord add up
        Sound one;
        one.data.assign(2 * 1000, 1.0f);
        const Sounds sounds(4, std::make_shared<const Sound>(std::move(one)));
        std::vector<float> block(2 * 100);
        compute(procedure, sounds, 0, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.25f + 0.125f + 0.25f));  // left
        CHECK(block[1] == doctest::Approx(0.5f + 0.25f + 0.5f));     // right
        // after the end of the sounds it is silent until the next tone comes
        compute(procedure, sounds, 2000, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.0f));

        // a muted pattern has no voice, the pass stays equally long
        loop.pattern[0].muted = true;
        const Procedure muted = plane(loop, kRate);
        CHECK(muted.voices.empty());
        CHECK(muted.passFrames == procedure.passFrames);

        // Swing shifts the onset on an odd step
        Loop swung = noteLoop({{1, 1, 60, 1.0}});
        swung.swing = 1.0;
        const Procedure s = plane(swung, kRate);
        REQUIRE(s.voices.size() == 1);
        CHECK(s.voices[0].strikes[0].frame == std::llround(1.5 * s.stepFrames));
    }

    TEST_CASE("Loop Instrument: the file .lvinst — there and back — and a pattern names it by path")
    {
        const InstrumentApp app;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());

        // --- every bundled instrument survives JSON and file
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            Instrument loaded;
            loaded.name = instrument.name;
            REQUIRE(fromJson(asJson(instrument), loaded));
            CHECK(loaded == instrument);
        }
        Instrument own = *findInstrument(QStringLiteral("organ"));
        own.title = QStringLiteral("My organ");
        own.layers[0].overtones = {1.0, 0.0, 0.5};
        own.layers[0].releaseMs = 300.0;
        const QString filePath = folder.filePath(QStringLiteral("my_organ.lvinst"));
        const std::uint64_t version = instrumentRevision();
        REQUIRE(saveInstrument(own, filePath));
        CHECK(instrumentRevision() == version + 1);  // whoever has computed tones sees: compute anew
        Instrument fromFile;
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile.name == filePath);  // an own file is named by its path
        fromFile.name = own.name;
        CHECK(fromFile == own);

        // --- values outside are brought into their limits; a foreign format is not an instrument
        QJsonObject wild = asJson(own);
        QJsonObject wildLayer = wild.value(QStringLiteral("layers")).toArray().at(0).toObject();
        wildLayer[QStringLiteral("voices")] = 9;
        wildLayer[QStringLiteral("sustain")] = 5.0;
        wildLayer[QStringLiteral("waveform")] = QStringLiteral("gibt es nicht");
        wildLayer[QStringLiteral("transpose")] = 99;
        wildLayer[QStringLiteral("startOffset")] = -5.0;
        // since version 7 Drive is in the chain `path`
        wildLayer[QStringLiteral("path")] =
            QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 7.0}},
                       QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}}};
        wild[QStringLiteral("layers")] = QJsonArray{wildLayer};
        wild[QStringLiteral("level")] = 99.0;  // since stage 27c up to +24 dB (LL6 a)
        Instrument tamed;
        REQUIRE(fromJson(wild, tamed));
        REQUIRE(tamed.layers.size() == 1);
        CHECK(tamed.loudness == doctest::Approx(kInstrumentLoudnessMax));
        CHECK(tamed.layers[0].voices == 3);
        CHECK(tamed.layers[0].hold == doctest::Approx(1.0));
        CHECK(tamed.layers[0].oscillation == Oscillation::Sine);  // the default
        CHECK(tamed.layers[0].offsetSemitones == 24);
        CHECK(tamed.layers[0].onsetMs == doctest::Approx(0.0));
        CHECK(tamed.layers[0].drive().value == doctest::Approx(1.0));
        QJsonObject foreign = asJson(own);
        foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(foreign, tamed));
        CHECK_FALSE(loadInstrument(folder.filePath(QStringLiteral("fehlt.lvinst")), tamed));

        // --- getting: a bundled one by name, an own one by path
        CHECK(isInstrumentFile(filePath));
        CHECK_FALSE(isInstrumentFile(QStringLiteral("piano")));
        Instrument fetched;
        REQUIRE(fetchInstrument(QStringLiteral("piano"), fetched));
        CHECK(fetched.title == QStringLiteral("Piano"));
        REQUIRE(fetchInstrument(filePath, fetched));
        CHECK(fetched.title == QStringLiteral("My organ"));
        CHECK_FALSE(fetchInstrument(QStringLiteral("tuba"), fetched));
        CHECK_FALSE(fetchInstrument(folder.filePath(QStringLiteral("fehlt.lvinst")), fetched));

        // --- the name of a tone carries the path, even with a colon
        const QString tone = toneSound(filePath, 60, 250);
        QString instrument;
        int height = 0;
        int ms = 0;
        REQUIRE(parseTone(tone, instrument, height, ms));
        CHECK(instrument == filePath);
        CHECK(height == 60);
        CHECK(ms == 250);

        // --- in the loop: the path is relative to the file, like that of a sample
        Loop loop = noteLoop({{0, 4, 60, 1.0}}, filePath);
        CHECK(loop.soundNames() == QStringList{toneSound(filePath, 60, 500)});
        const QJsonObject json = asJson(loop, folder.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("my_organ.lvinst"));
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, folder.path(), &report));
        CHECK(report.isEmpty());
        CHECK(QFileInfo(loaded.pattern[0].instrument) == QFileInfo(filePath));
        // if the file is missing, the report says so
        REQUIRE(QFile::remove(filePath));
        report.clear();
        REQUIRE(fromJson(json, loaded, folder.path(), &report));
        REQUIRE(report.size() == 1);
        CHECK(report[0].startsWith(QStringLiteral("File not found: ")));
    }

    TEST_CASE("Loop Instrument: version 3 — kind; genres and description; older files read without them")
    {
        // --- the eight kinds, in the order of the window; what does not exist is "Unusual"
        const auto& kinds = instrumentKinds();
        REQUIRE(kinds.size() == 9);  // since S115 with "Drums" (K3 a; test_LoopDrumSources.cpp)
        CHECK(QLatin1String(kinds.front().key) == QLatin1String("keys"));
        CHECK(QLatin1String(kinds.back().key) == QLatin1String("unusual"));
        CHECK(validKind(QStringLiteral("bass")) == QStringLiteral("bass"));
        CHECK(validKind(QStringLiteral("BASS")) == QStringLiteral("bass"));
        CHECK(validKind(QString()) == QStringLiteral("unusual"));
        CHECK(validKind(QStringLiteral("tuba section")) == QStringLiteral("unusual"));
        CHECK(kindTitle(QStringLiteral("pads")) == QStringLiteral("Pads and strings"));
        CHECK(kindTitle(QStringLiteral("gibt es nicht")) == QStringLiteral("Unusual"));

        // --- there and back
        Instrument one;
        one.title = QStringLiteral("My bass");
        one.kind = QStringLiteral("bass");
        one.genres = {QStringLiteral("Funk"), QStringLiteral("Disco")};
        one.description = QStringLiteral("A plucked string with a thump.");
        const QJsonObject json = asJson(one);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // the latest one is written (since S116: 5)
        CHECK(json.value(QStringLiteral("category")).toString() == QStringLiteral("bass"));
        CHECK(json.value(QStringLiteral("genres")).toArray().size() == 2);
        CHECK(json.value(QStringLiteral("description")).toString() == one.description);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == one);

        // --- the fields may be missing; genres without duplicates and without empty ones; a foreign kind stays
        QJsonObject karg = json;
        karg.remove(QStringLiteral("category"));
        karg.remove(QStringLiteral("genres"));
        karg.remove(QStringLiteral("description"));
        REQUIRE(fromJson(karg, loaded));
        CHECK(loaded.kind.isEmpty());
        CHECK(loaded.genres.isEmpty());
        CHECK(loaded.description.isEmpty());
        CHECK(validKind(loaded.kind) == QStringLiteral("unusual"));
        QJsonObject unclean = json;
        unclean[QStringLiteral("genres")] =
            QJsonArray{QStringLiteral(" Funk "), QStringLiteral("funk"), QString(), 7, QStringLiteral("House")};
        unclean[QStringLiteral("category")] = QStringLiteral("tuba section");
        REQUIRE(fromJson(unclean, loaded));
        CHECK(loaded.genres == QStringList{QStringLiteral("Funk"), QStringLiteral("House")});
        CHECK(loaded.kind == QStringLiteral("tuba section"));

        // --- a file of version 2 (without the fields) reads as before
        QJsonObject two = karg;
        two[QStringLiteral("version")] = 2;
        REQUIRE(fromJson(two, loaded));
        CHECK(loaded.title == QStringLiteral("My bass"));
        CHECK(loaded.layers == one.layers);

        // --- every bundled instrument carries one of the eight kinds and a sentence
        const InstrumentApp app;
        int withoutGenre = 0;
        std::map<QString, int> perKind;
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            CHECK(validKind(instrument.kind) == instrument.kind);
            CHECK(instrument.description.size() > 10);
            CHECK(instrument.description.endsWith(QLatin1Char('.')));
            if (instrument.genres.isEmpty()) ++withoutGenre;
            ++perKind[instrument.kind];
        }
        // assigned by title (asset/loop/instrument_catalog.py) — whoever adds one updates the count
        // (S123: plus those from shapes, from samples and eleven drums)
        CHECK(perKind[QStringLiteral("keys")] == 23);  // S331 (38-9): pipe_organ; S302 (31h-1): two glass grand pianos; S243 (34k-9): harpsichord;
                                                     // S192 (34j-8): accordion, harmonium; S181 (34i): four from family
                                                     // 1; S178 (34g): celesta, tine/reed_electric_piano; S157:
                                                     // grand_piano; S133: clavinet_old
        CHECK(perKind[QStringLiteral("bass")] == 15);  // S133: slap_bass_old, upright_bass_old, finger_bass
        CHECK(perKind[QStringLiteral("lead")] == 7);
        CHECK(perKind[QStringLiteral("pads")] == 15);  // S323 (36-10c): three string sections; S323 (36-10b): violin, viola, cello
        CHECK(perKind[QStringLiteral("plucked")] == 27);  // S262 (GS-4): classical_guitar_6d; S243 (34k-9): concert_harp,
                                                        // classical_guitar, lute, oud; S133: five guitars *_old, five
                                                        // new ones
        CHECK(perKind[QStringLiteral("wind")] == 21);  // S331 (38-9): flute, alto_flute, shakuhachi; S326 (37-9): six reed instruments; S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S192 (34j-8): melodica, harmonica
        CHECK(perKind[QStringLiteral("percussion")] == 20);  // S179 (34h): timpani, tabla, conga, bongo; S178 (34g): six
                                                           // mallet instruments
        CHECK(perKind[QStringLiteral("drums")] == 23);  // S179 (34h): low_tom, bass_drum, snare_drum; stage 11f, S123,
                                                      // three brushes S124
        CHECK(perKind[QStringLiteral("unusual")] == 8);
        // the genres are counted from the bundled loops: Synth Violin is in none (Guitar until S136,
        // since then in strum_demo), neither are the drums (only instrument patterns are counted, no
        // drum tracks), nor is Flower Flute (S123)
        CHECK(withoutGenre == 36);  // S323 (36-10e): bowed_strings_demo (Classical) plays violin, viola, cello and their sections; S302 (31h-1): no loop plays the glass grand pianos; S273 (34m-10): brass_demo
                                    // (Jazz) plays trombone and trumpet; S244 (34k-10): plucked_strings_demo (Folk)
                                    // plays the five plucked instruments of the core; S192 (34j-9): free_reeds_demo
                                    // (Folk) plays the four reed instruments; S181 (34i): keys_demo (Jazz) plays the
                                    // four from family 1; since S124 with the three brushes, since S133 the eight *_old
                                    // (no loop uses them); S179 (34h): the
                                    // five drums except timpani and tabla (membrane_demo plays those two as an instrument)
        CHECK(findInstrument(QStringLiteral("slap_bass"))->genres == QStringList{QStringLiteral("Funk")});
        // since S138 (26h) the Guitar also plays in tabs_demo (Blues)
        CHECK(findInstrument(QStringLiteral("guitar"))->genres == QStringList{QStringLiteral("Blues"), QStringLiteral("Folk")});
        CHECK(findInstrument(QStringLiteral("synth_violin"))->genres.isEmpty());
    }

    TEST_CASE("Loop Instrument: own ones in the user folder — user:<name>; a space of its own (P2 a)")
    {
        const InstrumentApp app;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString folder = QDir(tmp.path()).filePath(QStringLiteral("instruments"));
        setOwnInstrumentFolderForTests(folder);
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        // --- the name: lower case, a–z, digits, `_`
        CHECK(ownName(QStringLiteral("Mein Bass 2")) == QStringLiteral("mein_bass_2"));
        CHECK(ownName(QStringLiteral("  Glühen -- (warm)  ")) == QStringLiteral("gl_hen_warm"));
        CHECK(ownName(QStringLiteral("../../raus")) == QStringLiteral("raus"));
        CHECK(ownName(QStringLiteral("???")).isEmpty());
        CHECK(isOwnName(QStringLiteral("mein_bass_2")));
        for (const char* rejected : {"", "Mein Bass", "a/b", "..", "a..b", "_a", "a_", "a__b", "c:x"})
        {
            CAPTURE(rejected);
            CHECK_FALSE(isOwnName(QString::fromLatin1(rejected)));
        }
        CHECK(isOwnInstrument(QStringLiteral("user:mein_bass")));
        CHECK_FALSE(isOwnInstrument(QStringLiteral("piano")));
        CHECK_FALSE(isInstrumentFile(QStringLiteral("user:mein_bass")));

        // --- without a folder: empty, not an error
        CHECK(ownInstruments().empty());
        Instrument fetched;
        CHECK_FALSE(fetchInstrument(QStringLiteral("user:mein_bass"), fetched));

        // --- saving creates the folder; the instrument is then named user:<name>
        Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
        bass.title = QStringLiteral("Mein Bass");
        bass.genres = {QStringLiteral("Funk")};
        const std::uint64_t previous = instrumentRevision();
        REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
        CHECK(bass.name == QStringLiteral("user:mein_bass"));
        CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("mein_bass.lvinst"))));
        CHECK(instrumentRevision() > previous);  // whoever has computed tones computes them anew
        CHECK_FALSE(saveOwn(bass, QStringLiteral("../raus")));
        CHECK_FALSE(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("raus.lvinst"))));

        REQUIRE(fetchInstrument(QStringLiteral("user:mein_bass"), fetched));
        CHECK(fetched == bass);
        // a pattern cannot refer to anything outside the folder
        CHECK_FALSE(fetchInstrument(QStringLiteral("user:../instruments/mein_bass"), fetched));
        CHECK_FALSE(fetchInstrument(QStringLiteral("user:"), fetched));

        // --- an own `piano` does not displace the bundled one
        Instrument myPiano = *findInstrument(QStringLiteral("organ"));
        myPiano.title = QStringLiteral("Piano");
        REQUIRE(saveOwn(myPiano, QStringLiteral("piano")));
        REQUIRE(fetchInstrument(QStringLiteral("piano"), fetched));
        CHECK(fetched == *findInstrument(QStringLiteral("piano")));
        REQUIRE(fetchInstrument(QStringLiteral("user:piano"), fetched));
        CHECK(fetched.layers == findInstrument(QStringLiteral("organ"))->layers);
        CHECK(instruments().size() == 159);  // S331 (38-9): flute, alto_flute, shakuhachi, pipe_organ; S326 (37-9): six reed instruments; S323 (36-10c): three string sections; S323 (36-10b): violin, viola, cello; S302 (31h-1): two glass grand pianos; S274 (34m-9): alphorn; S273
                                             // (34m-9): trombone, trumpet; S262 (GS-4): classical_guitar_6d; S243
                                             // (34k-9): five from family 2; S192 (34j-8): four from family 10; S181
                                             // (34i): four from family 1;  // the bundled ones stay as they are

        // --- the list: by title, read anew each time; what no pattern can refer to is missing
        {
            QFile foreign(QDir(folder).filePath(QStringLiteral("Von Hand.lvinst")));
            REQUIRE(foreign.open(QIODevice::WriteOnly));
            foreign.write(QJsonDocument(asJson(bass)).toJson());
        }
        const std::vector<Instrument> own = ownInstruments();
        REQUIRE(own.size() == 2);
        CHECK(own[0].title == QStringLiteral("Mein Bass"));
        CHECK(own[0].name == QStringLiteral("user:mein_bass"));
        CHECK(own[1].name == QStringLiteral("user:piano"));

        // --- in the loop the name stands as it is; if the instrument is missing, the report of the kit says so
        Loop loop = noteLoop({{0, 4, 40, 1.0}}, QStringLiteral("user:mein_bass"));
        const QJsonObject json = asJson(loop, tmp.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("user:mein_bass"));
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, tmp.path(), &report));
        CHECK(report.isEmpty());
        CHECK(loaded.pattern[0].instrument == QStringLiteral("user:mein_bass"));

        // --- deleting
        REQUIRE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(fetchInstrument(QStringLiteral("user:mein_bass"), fetched));
        CHECK(ownInstruments().size() == 1);
    }

    TEST_CASE("Loop Instrument: Pan per layer — in the center every value stays and to the side the other one gets softer")
    {
        // Stage 18 (decision Z3 a, Patrik S119; the law of track and pattern, ComputeCore.cpp):
        // left min(1, 1 - pan), right min(1, 1 + pan). Without a Qt application, on a computed tone.
        Instrument center;
        center.layers[0].oscillation = Oscillation::Sawtooth;
        center.layers[0].voices = 2;
        center.layers[0].detuneCent = 7.0;
        const Sound tone = renderTone(center, 57, 200.0, kRate);
        REQUIRE(tone.frames() > 1000);
        bool same = true;
        float peak = 0.0f;
        for (std::size_t i = 0; i + 1 < tone.data.size(); i += 2)
        {
            same = same && tone.data[i] == tone.data[i + 1];
            peak = std::max(peak, std::abs(tone.data[i]));
        }
        CHECK(same);  // in the center both sides are the same
        REQUIRE(peak > 0.05f);

        const auto withPan = [&](double pan) {
            Instrument offCenter = center;
            offCenter.layers[0].pan = pan;
            return renderTone(offCenter, 57, 200.0, kRate);
        };
        // each side is the tone of the center times its factor — nothing else
        const auto check = [&](double pan, float left, float right) {
            CAPTURE(pan);
            const Sound offCenter = withPan(pan);
            REQUIRE(offCenter.data.size() == tone.data.size());
            bool fits = true;
            for (std::size_t i = 0; i + 1 < tone.data.size() && fits; i += 2)
                fits = offCenter.data[i] == tone.data[i] * left && offCenter.data[i + 1] == tone.data[i + 1] * right;
            CHECK(fits);
        };
        check(0.0, 1.0f, 1.0f);    // bit for bit the tone without pan
        check(-0.5, 1.0f, 0.5f);   // half left: left full, right half
        check(0.5, 0.5f, 1.0f);
        check(-1.0, 1.0f, 0.0f);   // fully left: the right is silent
        check(1.0, 0.0f, 1.0f);
        check(-3.0, 1.0f, 0.0f);   // outside: like fully left

        // two layers, one left and one right: the sides carry different things
        Instrument wide = center;
        wide.layers.push_back(center.layers[0]);
        wide.layers[0].pan = -1.0;
        wide.layers[1].pan = 1.0;
        wide.layers[1].offsetSemitones = 7;
        const Sound both = renderTone(wide, 57, 200.0, kRate);
        Instrument topOnly = center;
        topOnly.layers[0].offsetSemitones = 7;
        const Sound top = renderTone(topOnly, 57, 200.0, kRate);
        REQUIRE(both.data.size() >= tone.data.size());
        bool leftIsBottom = true;
        bool rightIsTop = true;
        for (std::size_t i = 0; i + 1 < tone.data.size() && i + 1 < top.data.size(); i += 2)
        {
            leftIsBottom = leftIsBottom && both.data[i] == tone.data[i];
            rightIsTop = rightIsTop && both.data[i + 1] == top.data[i + 1];
        }
        CHECK(leftIsBottom);
        CHECK(rightIsTop);
    }

    TEST_CASE("Loop Instrument: layers — the file of version 2 and the tone as a sum")
    {
        const InstrumentApp app;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const Instrument organ = *findInstrument(QStringLiteral("organ"));
        const Instrument sawtooth = *findInstrument(QStringLiteral("lead"));

        // --- the file: version 2 with the list `layers`; there and back
        Instrument two = organ;
        two.title = QStringLiteral("Two");
        two.loudness = 0.8;
        two.layers[0].name = QStringLiteral("Body");
        Layer top = sawtooth.layers[0];
        top.name = QStringLiteral("Shimmer");
        top.loudness = 0.35;
        top.offsetSemitones = 12;
        top.onsetMs = 40.0;
        top.fetchDrive().value = 0.5;
        two.layers.push_back(top);
        const QJsonObject json = asJson(two);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        CHECK(kInstrumentFormatVersion == 26);  // since S303: `noises` in the block `keyboard` (25, GR2 a,
                                                // test_LoopNoises.cpp); since S181: the key range in the table of the
                                                // core, no `range` in the block `keyboard` (24, KL4 a,
                                                // test_InstrumentModelsFamily1.cpp); since S180: the sources per value
                                                // without a curve, `coreSources` (23, QM1 a,
                                                // test_InstrumentSources.cpp); since S177: the sources per curve,
                                                // `sources` (22, stage 34f-1, WZ1 a); since S176: the core of a layer,
                                                // `core`, `coreParams`, `body` (21, stage 34d, IK2-4 a,
                                                // test_LoopHammerString.cpp); since S159: the hysteresis of the hammer
                                                // after Stulov (20, HU3-1 c, test_LoopHammerString.cpp); since S154:
                                                // the impulse per string of the hammer string (19, stage 31d-7 B, US4
                                                // a, test_LoopHammerString.cpp); since S153: the second plane of
                                                // oscillation of the hammer string (18, stage 31d-7, P7 a,
                                                // test_LoopHammerString.cpp); since S150: the body at the soundboard
                                                // (17, stage 31c-7, SB1 a, test_LoopHammerString.cpp); since S146: the
                                                // hammer string and the keyboard (16, stage 31a,
                                                // test_LoopHammerString.cpp); since S140: the tremolo arm at the string
                                                // set (15, stage 28c-2a, test_LoopStringLanes.cpp), Pitch range per
                                                // layer (14, stage 28c-1b, test_LoopVibratoPitch.cpp); since S139:
                                                // level above 1 (13, stage 27c); since S136: Fretless, Slide time,
                                                // Legato level (12, stage 25c); S134: Strum at the instrument and
                                                // Playing at the string (11, stage 24a, test_LoopArticulation.cpp);
                                                // S132: the strings of the instrument (10, stage 23a,
                                                // test_LoopStringSets.cpp); S121: the oscillation Shape (9, stage 19c,
                                                // test_ShapeTone.cpp); S120: Pan per layer and eight layers (8, stage
                                                // 18); S118: the chain `path` per layer (7, test_LoopEffectBlocks.cpp);
                                                // S116: kind and resonance of the filter (6), noise and Pitch sweep
                                                // (5); S115: sample as a layer (test_LoopSample.cpp); S114: kind,
                                                // genres, description
        CHECK(json.value(QStringLiteral("level")).toDouble() == doctest::Approx(0.8));
        CHECK_FALSE(json.contains(QStringLiteral("waveform")));  // at the top there are only title and level
        REQUIRE(json.value(QStringLiteral("layers")).toArray().size() == 2);
        const QJsonObject second = json.value(QStringLiteral("layers")).toArray().at(1).toObject();
        CHECK(second.value(QStringLiteral("name")).toString() == QStringLiteral("Shimmer"));
        CHECK(second.value(QStringLiteral("transpose")).toInt() == 12);
        CHECK(second.value(QStringLiteral("startOffset")).toDouble() == doctest::Approx(40.0));
        CHECK_FALSE(second.contains(QStringLiteral("drive")));  // since version 7 in the chain `path`
        const QJsonArray path = second.value(QStringLiteral("path")).toArray();
        const auto isDrive = [](const QJsonValue& effectBlock) {
            return effectBlock.toObject().value(QStringLiteral("type")).toString() == QStringLiteral("drive") &&
                   effectBlock.toObject().value(QStringLiteral("amount")).toDouble() == doctest::Approx(0.5);
        };
        CHECK(std::count_if(path.begin(), path.end(), isDrive) == 1);
        CHECK(second.value(QStringLiteral("on")).toBool());
        Instrument loaded;
        loaded.name = two.name;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == two);
        const QString filePath = folder.filePath(QStringLiteral("two.lvinst"));
        REQUIRE(saveInstrument(two, filePath));
        Instrument fromFile;
        REQUIRE(loadInstrument(filePath, fromFile));
        fromFile.name = two.name;
        CHECK(fromFile == two);

        // --- version 1 is flat: one layer, `level` is its volume
        QJsonObject flat;
        flat[QStringLiteral("format")] = QStringLiteral("lumiviz-instrument");
        flat[QStringLiteral("version")] = 1;
        flat[QStringLiteral("title")] = QStringLiteral("Flat");
        flat[QStringLiteral("waveform")] = QStringLiteral("saw");
        flat[QStringLiteral("voices")] = 2;
        flat[QStringLiteral("level")] = 0.6;
        Instrument old;
        REQUIRE(fromJson(flat, old));
        REQUIRE(old.layers.size() == 1);
        CHECK(old.loudness == 1.0);
        CHECK(old.layers[0].loudness == doctest::Approx(0.6));
        CHECK(old.layers[0].oscillation == Oscillation::Sawtooth);
        CHECK(old.layers[0].voices == 2);
        CHECK(old.layers[0].offsetSemitones == 0);
        CHECK(old.layers[0].drive().value == 0.0);
        flat.remove(QStringLiteral("version"));  // without a number: version 1
        REQUIRE(fromJson(flat, old));
        CHECK(old.layers[0].oscillation == Oscillation::Sawtooth);

        // --- Pan per layer (stage 18, version 8): is in the file; in an older one it is missing,
        // then the layer is in the center; a value outside is brought into its limits
        CHECK(second.value(QStringLiteral("pan")).toDouble() == 0.0);
        {
            Instrument offCenter = two;
            offCenter.layers[1].pan = -0.4;
            const QJsonObject withPan = asJson(offCenter);
            CHECK(withPan.value(QStringLiteral("layers")).toArray().at(1).toObject().value(QStringLiteral("pan")).toDouble() ==
                  doctest::Approx(-0.4));
            Instrument back;
            back.name = offCenter.name;
            REQUIRE(fromJson(withPan, back));
            CHECK(back == offCenter);
            QJsonObject oldFile = withPan;
            oldFile[QStringLiteral("version")] = 7;
            QJsonArray withoutPan;
            for (const QJsonValue& layer : withPan.value(QStringLiteral("layers")).toArray())
            {
                QJsonObject entry = layer.toObject();
                entry.remove(QStringLiteral("pan"));
                withoutPan.append(entry);
            }
            oldFile[QStringLiteral("layers")] = withoutPan;
            REQUIRE(fromJson(oldFile, back));
            CHECK(back.layers[1].pan == 0.0);
            QJsonObject wild = withPan;
            QJsonArray tooFar = withPan.value(QStringLiteral("layers")).toArray();
            QJsonObject entry = tooFar.at(1).toObject();
            entry[QStringLiteral("pan")] = 7.0;
            tooFar[1] = entry;
            wild[QStringLiteral("layers")] = tooFar;
            REQUIRE(fromJson(wild, back));
            CHECK(back.layers[1].pan == 1.0);  // outside: brought into the limits
        }

        // --- more than eight layers (until stage 17: four): the remaining ones are left out; without a list one with
        // basic settings
        CHECK(kLayersMax == 8);
        QJsonObject many = json;
        QJsonArray ten;
        for (int i = 0; i < 10; ++i) ten.append(second);
        many[QStringLiteral("layers")] = ten;
        Instrument shortened;
        REQUIRE(fromJson(many, shortened));
        CHECK(shortened.layers.size() == static_cast<std::size_t>(kLayersMax));
        many.remove(QStringLiteral("layers"));
        REQUIRE(fromJson(many, shortened));
        REQUIRE(shortened.layers.size() == 1);
        CHECK(shortened.layers[0] == Layer{});

        // --- the program does not read a version from tomorrow — and says so
        QJsonObject tomorrow = json;
        tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool tooNew = false;
        Instrument stays = organ;
        CHECK_FALSE(fromJson(tomorrow, stays, &tooNew));
        CHECK(tooNew);
        CHECK(stays == organ);
        QJsonObject foreign = json;
        foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(foreign, stays, &tooNew));
        CHECK_FALSE(tooNew);
        const QString tomorrowPath = folder.filePath(QStringLiteral("morgen.lvinst"));
        {
            QFile file(tomorrowPath);
            REQUIRE(file.open(QIODevice::WriteOnly));
            file.write(QJsonDocument(tomorrow).toJson());
        }
        CHECK_FALSE(fetchInstrument(tomorrowPath, stays, &tooNew));
        CHECK(tooNew);
        fake::FakeMixEngine engine;
        QStringList report;
        const Sounds muted = loadSounds({toneSound(tomorrowPath, 60, 250), toneSound(tomorrowPath, 62, 250)}, engine, kRate, &report);
        CHECK(muted[0] == nullptr);
        CHECK(report == QStringList{QStringLiteral("Instrument needs a newer LumiViz: ") + QDir::toNativeSeparators(tomorrowPath)});

        // --- the tone: the sum of the layers, each at its pitch and from its onset
        Instrument bottom = organ;  // only the first layer
        bottom.loudness = 1.0;  // the sum bit for bit: without Volume of the instrument (stage 27c)
        Instrument topOnly = organ;
        topOnly.loudness = 1.0;
        topOnly.layers = {top};
        topOnly.layers[0].onsetMs = 0.0;
        Instrument sum = organ;
        sum.loudness = 1.0;
        sum.layers.push_back(top);
        const Sound a = renderTone(bottom, 57, 500.0, kRate);
        const Sound b = renderTone(topOnly, 57, 460.0, kRate);  // 40 ms later, ends with the note
        const Sound both = renderTone(sum, 57, 500.0, kRate);
        const auto offset = static_cast<std::size_t>(2 * std::llround(40.0 * kRate / 1000.0));
        REQUIRE(both.data.size() == std::max(a.data.size(), offset + b.data.size()));
        bool same = true;
        for (std::size_t i = 0; i < both.data.size(); ++i)
        {
            float target = i < a.data.size() ? a.data[i] : 0.0f;
            if (i >= offset && i - offset < b.data.size()) target += b.data[i - offset];
            if (both.data[i] != target) same = false;
        }
        CHECK(same);
        CHECK(std::abs(both.data[both.data.size() - 2]) < 0.002f);  // ends at zero
        // the upper layer lies one octave higher: A3 plus 12 is A4, 100 samples per oscillation
        const int p = period(b, 6000, 4000, 80, 125);
        CHECK(p >= 98);
        CHECK(p <= 103);
        // the offset also applies to the string
        Instrument plucked = *findInstrument(QStringLiteral("guitar"));
        plucked.layers[0].offsetSemitones = -12;
        const int pString = period(renderTone(plucked, 69, 500.0, kRate), 2000, 4000, 160, 250);
        CHECK(pString >= 197);
        CHECK(pString <= 204);

        // --- a muted layer does not count; if none is on, the tone is silent and as long as the note
        Instrument half = sum;
        half.layers[1].on = false;
        CHECK(renderTone(half, 57, 500.0, kRate).data == a.data);
        half.layers[0].on = false;
        const Sound silent = renderTone(half, 57, 500.0, kRate);
        CHECK(silent.frames() == 22050);
        CHECK(peak(silent.data) == 0.0f);

        // --- Level of the whole instrument
        Instrument softer = bottom;
        softer.loudness = 0.5;
        CHECK(peak(renderTone(softer, 57, 500.0, kRate).data) == doctest::Approx(0.5f * peak(a.data)));

        // --- Drive: 0 is off (the same values), more reshapes and stays below the old magnitude
        Instrument sine;
        sine.layers[0].hold = 1.0;
        const Sound cleaned = renderTone(sine, 57, 500.0, kRate);
        Instrument distorted = sine;
        distorted.layers[0].fetchDrive().value = 1.0;
        const Sound hard = renderTone(distorted, 57, 500.0, kRate);
        REQUIRE(hard.data.size() == cleaned.data.size());
        CHECK(hard.data != cleaned.data);
        CHECK(peak(hard.data) <= peak(cleaned.data) + 0.001f);
        // the area grows: the sine is pushed toward the square wave
        double areaClean = 0.0;
        double areaHard = 0.0;
        for (std::size_t i = 2 * 4000; i < 2 * 12000; i += 2)
        {
            areaClean += std::abs(cleaned.data[i]);
            areaHard += std::abs(hard.data[i]);
        }
        CHECK(areaHard > 1.3 * areaClean);
        const int pHard = period(hard, 6000, 4000, 160, 250);  // the pitch stays
        CHECK(pHard >= 198);
        CHECK(pHard <= 203);
        // at most `kToneMaxSeconds`, even with an onset
        Instrument longLength = sum;
        longLength.layers[1].onsetMs = 1000.0;
        CHECK(renderTone(longLength, 60, 60000.0, 8000).frames() == static_cast<std::int64_t>(kToneMaxSeconds * 8000));
    }

    TEST_CASE("Loop Instrument: loadSounds computes the tones — an unknown instrument is in the report")
    {
        const InstrumentApp app;
        fake::FakeMixEngine engine;  // is not asked for tones
        // an own instrument as a file
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("eigen.lvinst"));
        Instrument own = *findInstrument(QStringLiteral("lead"));
        REQUIRE(saveInstrument(own, filePath));
        const QString missing = folder.filePath(QStringLiteral("fehlt.lvinst"));

        QStringList report;
        const QStringList names = {QStringLiteral("inst:piano:60:250"), QStringLiteral("inst:tuba:60:250"),
                                   QStringLiteral("inst:guitar:45:500"), QStringLiteral("inst:tuba:62:250"),
                                   toneSound(filePath, 60, 250), toneSound(missing, 60, 250)};
        const Sounds sounds = loadSounds(names, engine, kRate, &report);
        REQUIRE(sounds.size() == 6);
        REQUIRE(sounds[0] != nullptr);
        REQUIRE(sounds[2] != nullptr);
        REQUIRE(sounds[4] != nullptr);
        CHECK(sounds[0]->frames() > 11025);
        CHECK(sounds[1] == nullptr);
        CHECK(sounds[2]->frames() > 22050);
        // the own file sounds like the instrument it was saved from
        CHECK(sounds[4]->data == renderTone(own, 60, 250.0, kRate).data);
        CHECK(sounds[5] == nullptr);
        // once per instrument, not per tone
        CHECK(report == QStringList{QStringLiteral("Instrument not found: tuba"),
                                     QStringLiteral("Instrument not found: ") + QDir::toNativeSeparators(missing)});
        CHECK(soundFile(names[0]).isEmpty());  // a tone has no file
    }

    TEST_CASE("Loop Instrument: the example house_demo loads without a report and stays below 1")
    {
        const InstrumentApp app;
        const QString filePath = repoRoot().filePath(QStringLiteral("asset/loop/house_demo.lvloop"));
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK(report.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("House demo"));
        CHECK(loop.bpm == doctest::Approx(124.0));
        CHECK(loop.passBars() == 24);
        QStringList played;
        for (const Pattern& m : loop.pattern)
        {
            if (m.kind != PatternKind::Instrument) continue;
            CAPTURE(m.instrument.toStdString());
            CHECK(findInstrument(m.instrument) != nullptr);
            CHECK_FALSE(m.notes.empty());
            played << m.instrument;
        }
        played.sort();
        // each of the seven instruments for House occurs
        CHECK(played == QStringList{QStringLiteral("acid_bass"), QStringLiteral("chord_stab"),
                                      QStringLiteral("house_organ"), QStringLiteral("house_piano"),
                                      QStringLiteral("pluck"), QStringLiteral("sub_bass"), QStringLiteral("warm_pad")});

        const Procedure procedure = plane(loop, kRate);
        const Sounds sounds = soundsWithoutEngine(procedure);
        for (std::size_t i = 0; i < sounds.size(); ++i)
        {
            CAPTURE(procedure.soundNames[static_cast<qsizetype>(i)].toStdString());
            CHECK((sounds[i] != nullptr && sounds[i]->frames() > 0));
        }
        std::vector<float> all(static_cast<std::size_t>(procedure.passFrames) * 2);
        compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), all.data());
        const float largest = peak(all);
        MESSAGE("house_demo.lvloop: " << procedure.soundNames.size() << " sounds, one pass " << procedure.passFrames
                                      << " samples, largest magnitude " << std::to_string(largest));
        CHECK(largest > 0.2f);
        CHECK(largest < 1.0f);
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !folder.isEmpty())
        {
            REQUIRE(QDir().mkpath(folder));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("house_demo.wav")), all, kRate));
        }
    }

    TEST_CASE("Loop Instrument: the example effects_demo plays five clips with effects and stays below 1")
    {
        // Stage 12b (S113): house_demo with effects on five clips — computed through the
        // sound generator, because the effects sit there (G1 b)
        const InstrumentApp app;
        const QString filePath = repoRoot().filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK(report.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("Effects demo"));
        CHECK(loop.passBars() == 24);
        // the same base twice in the channel Drums, only the second clip with reverb
        REQUIRE(loop.channels[0].clips.size() == 2u);
        CHECK(loop.channels[0].clips[0].pattern == loop.channels[0].clips[1].pattern);
        CHECK(!loop.channels[0].clips[0].effects.anyOn());
        CHECK(loop.channels[0].clips[1].effects.value<ClipHall>().on);

        const Procedure procedure = plane(loop, kRate);
        CHECK(procedure.buses.size() == 5u);
        const auto sounds = std::make_shared<const Sounds>(soundsWithoutEngine(procedure));
        const int frames = static_cast<int>(procedure.passFrames);
        std::vector<float> dry(static_cast<std::size_t>(frames) * 2);
        compute(procedure, *sounds, 0, frames, dry.data());

        SoundGenerator generator;
        generator.setProgram(buildProgram(loop, kRate, sounds));
        std::vector<float> all(static_cast<std::size_t>(frames) * 2);
        for (int position = 0; position < frames; position += 441)
            generator.render(all.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(441, frames - position));
        const float largest = peak(all);
        MESSAGE("effects_demo.lvloop: five clips with effects, one pass " << frames << " samples, largest magnitude "
                                                                               << std::to_string(largest) << " (without effects "
                                                                               << std::to_string(peak(dry)) << ")");
        CHECK(largest > 0.2f);
        CHECK(largest < 1.0f);
        CHECK(all != dry);
        // the first four bars play only clips without effects: nothing changes there
        const auto fourBars = static_cast<std::ptrdiff_t>(2 * std::llround(4 * 16 * procedure.stepFrames));
        CHECK(std::equal(all.begin(), all.begin() + fourBars, dry.begin()));
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !folder.isEmpty())
        {
            REQUIRE(QDir().mkpath(folder));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("effects_demo.wav")), all, kRate));
        }
    }

    TEST_CASE("Loop Instrument: the five examples from S111 load without a report and stay below 1")
    {
        const InstrumentApp app;
        QStringList played;
        for (const char* name : {"bells_demo", "synthwave_demo", "rock_demo", "strange_demo", "ambient_demo"})
        {
            CAPTURE(name);
            const QString filePath = repoRoot().filePath(QStringLiteral("asset/loop/%1.lvloop").arg(QLatin1String(name)));
            Loop loop;
            QStringList report;
            REQUIRE(loadLoop(filePath, loop, &report));
            CHECK(report.isEmpty());
            CHECK_FALSE(loop.tags.title.isEmpty());
            CHECK(loop.passBars() == 16);
            for (const Pattern& m : loop.pattern)
            {
                if (m.kind != PatternKind::Instrument) continue;
                CAPTURE(m.instrument.toStdString());
                CHECK(findInstrument(m.instrument) != nullptr);
                CHECK_FALSE(m.notes.empty());
                played << m.instrument;
            }
            const Procedure procedure = plane(loop, kRate);
            const Sounds sounds = soundsWithoutEngine(procedure);
            for (std::size_t i = 0; i < sounds.size(); ++i)
            {
                CAPTURE(procedure.soundNames[static_cast<qsizetype>(i)].toStdString());
                CHECK((sounds[i] != nullptr && sounds[i]->frames() > 0));
            }
            std::vector<float> all(static_cast<std::size_t>(procedure.passFrames) * 2);
            compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), all.data());
            const float largest = peak(all);
            MESSAGE(std::string(name) << ".lvloop: " << procedure.soundNames.size() << " sounds, one pass " << procedure.passFrames
                         << " samples, largest magnitude " << std::to_string(largest));
            CHECK(largest > 0.2f);
            CHECK(largest < 1.0f);
            if (const QString folder = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !folder.isEmpty())
            {
                REQUIRE(QDir().mkpath(folder));
                CHECK(writeWav(QDir(folder).filePath(QLatin1String(name) + QStringLiteral(".wav")), all, kRate));
            }
        }
        // each of the sixteen instruments made of layers occurs in one of the examples
        for (const char* name : {"bell", "tine_piano", "brass", "synth_flute", "super_saw", "fifth_pad", "overdrive_guitar",
                                 "synth_kalimba", "synth_marimba", "cascade", "siren", "alien_choir", "broken_radio", "ghost",
                                 "growl_bass", "reverse_swell"})
        {
            CAPTURE(name);
            CHECK(played.contains(QLatin1String(name)));
        }
    }

    TEST_CASE("Loop Instrument: the genre examples under asset/loop/genres load without a report and stay below 1")
    {
        const InstrumentApp app;
        const QDir folder(repoRoot().filePath(QStringLiteral("asset/loop/genres")));
        const QStringList files = folder.entryList({QStringLiteral("*.lvloop")}, QDir::Files, QDir::Name);
        // nineteen from `asset/loop/make_genres.py`; whoever adds one does not need to change anything here
        CHECK(files.size() >= 19);
        QStringList played;
        for (const QString& file : files)
        {
            CAPTURE(file.toStdString());
            Loop loop;
            QStringList report;
            REQUIRE(loadLoop(folder.filePath(file), loop, &report));
            CHECK(report.isEmpty());
            CHECK_FALSE(loop.tags.title.isEmpty());
            CHECK_FALSE(loop.tags.genre.isEmpty());
            CHECK(loop.passBars() >= 12);
            for (const Pattern& m : loop.pattern)
            {
                if (m.kind != PatternKind::Instrument) continue;
                CAPTURE(m.instrument.toStdString());
                CHECK(findInstrument(m.instrument) != nullptr);
                CHECK_FALSE(m.notes.empty());
                played << m.instrument;
            }
            const Procedure procedure = plane(loop, kRate);
            const Sounds sounds = soundsWithoutEngine(procedure);
            for (std::size_t i = 0; i < sounds.size(); ++i)
            {
                CAPTURE(procedure.soundNames[static_cast<qsizetype>(i)].toStdString());
                CHECK((sounds[i] != nullptr && sounds[i]->frames() > 0));
            }
            std::vector<float> all(static_cast<std::size_t>(procedure.passFrames) * 2);
            compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), all.data());
            const float largest = peak(all);
            MESSAGE(file.toStdString() << ": " << loop.bpm << " BPM, " << loop.passBars() << " bars, "
                                        << procedure.soundNames.size() << " sounds, largest magnitude "
                                        << std::to_string(largest));
            CHECK(largest > 0.3f);
            CHECK(largest < 0.9f);
            if (const QString target = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !target.isEmpty())
            {
                REQUIRE(QDir().mkpath(target + QStringLiteral("/genres")));
                CHECK(writeWav(QDir(target + QStringLiteral("/genres")).filePath(QFileInfo(file).completeBaseName() + QStringLiteral(".wav")),
                                  all, kRate));
            }
        }
        // each of the nineteen instruments from `make_genres.py` occurs in one of the examples
        for (const char* name : {"trance_lead", "trance_pluck", "rolling_bass", "hoover", "clavinet", "slap_bass",
                                 "clean_guitar", "muted_guitar", "round_bass", "bass_808", "reese_bass", "upright_bass",
                                 "nylon_guitar", "synth_sax", "synth_vibraphone", "steel_drum", "cowbell", "synth_conga", "clave"})
        {
            CAPTURE(name);
            CHECK(played.contains(QLatin1String(name)));
        }
    }

    TEST_CASE("Loop Instrument: the example instrument_demo loads without a report and stays below 1")
    {
        const InstrumentApp app;
        const QString filePath = repoRoot().filePath(QStringLiteral("asset/loop/instrument_demo.lvloop"));
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK(report.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("Instrument demo"));
        CHECK(loop.passBars() == 16);
        int instrumentPatterns = 0;
        for (const Pattern& m : loop.pattern)
        {
            if (m.kind != PatternKind::Instrument) continue;
            ++instrumentPatterns;
            CHECK(findInstrument(m.instrument) != nullptr);
            CHECK_FALSE(m.notes.empty());
        }
        CHECK(instrumentPatterns == 5);

        const Procedure procedure = plane(loop, kRate);
        const Sounds sounds = soundsWithoutEngine(procedure);
        for (std::size_t i = 0; i < sounds.size(); ++i)
        {
            CAPTURE(procedure.soundNames[static_cast<qsizetype>(i)].toStdString());
            CHECK((sounds[i] != nullptr && sounds[i]->frames() > 0));
        }
        std::vector<float> all(static_cast<std::size_t>(procedure.passFrames) * 2);
        compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), all.data());
        const float largest = peak(all);
        MESSAGE("instrument_demo.lvloop: " << procedure.soundNames.size() << " sounds, one pass "
                                           << procedure.passFrames << " samples, largest magnitude "
                                           << std::to_string(largest));
        CHECK(largest > 0.2f);
        CHECK(largest < 1.0f);
        // without memory: a section from the middle yields the same values
        std::vector<float> center(2 * 3000);
        compute(procedure, sounds, 500000, 3000, center.data());
        CHECK(std::equal(center.begin(), center.end(), all.begin() + 2 * 500000));

        // --- listening samples on request
        const QString folder = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV");
        if (folder.isEmpty())
        {
            MESSAGE("LUMIVIZ_INSTRUMENT_WAV not set — no listening samples");
            return;
        }
        REQUIRE(QDir().mkpath(folder));
        // the example: two passes, so that the transition can be heard
        std::vector<float> twice(all.size() * 2);
        compute(procedure, sounds, 0, static_cast<int>(2 * procedure.passFrames), twice.data());
        CHECK(writeWav(QDir(folder).filePath(QStringLiteral("instrument_demo.wav")), twice, kRate));
        // per instrument: a scale over two octaves, then a chord
        for (const Instrument& instrument : instruments())
        {
            const int reason = instrument.name.contains(QStringLiteral("bass")) ? 36 : 60;
            std::vector<Note> notes;
            const int steps[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24};
            int step = 0;
            for (const int velocityLevel : steps)
            {
                notes.push_back({step, 2, reason + velocityLevel, 0.9});
                step += 2;
            }
            step += 2;
            for (const int velocityLevel : {0, 4, 7, 12}) notes.push_back({step, 16, reason + velocityLevel, 0.7});
            Loop probe = noteLoop(notes, instrument.name);
            probe.loudness = 0.6;
            const Procedure a = plane(probe, kRate);
            const Sounds k = soundsWithoutEngine(a);
            std::vector<float> values(static_cast<std::size_t>(a.passFrames) * 2);
            compute(a, k, 0, static_cast<int>(a.passFrames), values.data());
            MESSAGE(instrument.title.toStdString() << ": listening sample, largest magnitude " << std::to_string(peak(values)));
            CHECK(writeWav(QDir(folder).filePath(instrument.name + QStringLiteral(".wav")), values, kRate));
        }
    }

    // Stage 11e (sketch approved, decision H1 b, Patrik S116). Without a Qt application. Measured on a
    // held sine: what the filter leaves of it is its effect at this one frequency.
    TEST_CASE("Loop Instrument 11e: the filter — high-pass; band-pass and resonance; the low-pass without resonance stays as it was")
    {
        const auto sine = [](double cutoff, FilterKind kind, double resonance) {
            Instrument instrument;
            Layer& s = instrument.layers[0];
            s.attackMs = 0.0;
            s.hold = 1.0;
            s.releaseMs = 20.0;
            s.fetchFilter().partial = cutoff;
            s.fetchFilter().kind = kind;
            s.fetchFilter().resonance = resonance;
            return instrument;
        };
        // the largest magnitude after the filter has settled (from 200 ms); A3, 220 Hz
        const auto stays = [](const Instrument& instrument) {
            const Sound sound = renderTone(instrument, 57, 500.0, kRate);
            float largest = 0.0f;
            for (std::int64_t t = 8820; t < 22050; ++t) largest = std::max(largest, std::abs(sound.data[static_cast<std::size_t>(2 * t)]));
            return static_cast<double>(largest);
        };
        const double open = stays(sine(0.0, FilterKind::LowPass, 0.0));
        CHECK(open == doctest::Approx(0.5).epsilon(0.001));
        // Cutoff at "open": the kind does not count — sample for sample the same tone
        CHECK(renderTone(sine(0.0, FilterKind::HighPass, 0.7), 57, 300.0, kRate).data ==
              renderTone(sine(0.0, FilterKind::LowPass, 0.0), 57, 300.0, kRate).data);

        // --- the low-pass without resonance is the earlier one: two first-order stages, half at the cutoff
        {
            const Instrument old = sine(1.0, FilterKind::LowPass, 0.0);
            const Sound sound = renderTone(old, 57, 300.0, kRate);
            // recalculated the way the tone core did it until stage 11d
            const double a = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * toneHz(57) / kRate);
            double f1 = 0.0;
            double f2 = 0.0;
            double largestDeviation = 0.0;
            const Sound raw = renderTone(sine(0.0, FilterKind::LowPass, 0.0), 57, 300.0, kRate);
            for (std::int64_t t = 0; t < 4410; ++t)  // in the held part: the envelope is at 1
            {
                const double value = t == 0 ? 0.0 : static_cast<double>(raw.data[static_cast<std::size_t>(2 * t)]) / 0.5;
                f1 += a * (value - f1);
                f2 += a * (f1 - f2);
                if (t > 0) largestDeviation = std::max(largestDeviation, std::abs(f2 * 0.5 - sound.data[static_cast<std::size_t>(2 * t)]));
            }
            CHECK(largestDeviation < 2e-4);  // except for the rounding of the values to float
            CHECK(stays(old) < 0.3);
            CHECK(stays(old) > 0.2);
        }

        // --- High-pass: far below the cutoff almost nothing remains, far above it everything
        CHECK(stays(sine(8.0, FilterKind::HighPass, 0.0)) < 0.012);   // 220 Hz against 1760 Hz: one sixty-fourth
        CHECK(stays(sine(8.0, FilterKind::HighPass, 0.0)) > 0.004);
        CHECK(stays(sine(0.2, FilterKind::HighPass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        // the low-pass by contrast lets the same tone below the same cutoff through
        CHECK(stays(sine(8.0, FilterKind::LowPass, 0.0)) > 0.45);

        // --- Band-pass: full at the cutoff, less beside it — and with resonance the band becomes narrower
        CHECK(stays(sine(1.0, FilterKind::Bandpass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        const double wide = stays(sine(8.0, FilterKind::Bandpass, 0.0));
        const double narrow = stays(sine(8.0, FilterKind::Bandpass, 1.0));
        CHECK(wide == doctest::Approx(0.5 * 0.177).epsilon(0.08));  // Q factor 0.707, one eighth of the cutoff
        CHECK(narrow < wide / 10.0);
        CHECK(stays(sine(1.0, FilterKind::Bandpass, 1.0)) == doctest::Approx(0.5).epsilon(0.03));  // the peak stays

        // --- Resonance at the low-pass: emphasized at the cutoff, set softer below it (the peak does not run away)
        const double emphasized = stays(sine(1.0, FilterKind::LowPass, 1.0));
        CHECK(emphasized == doctest::Approx(0.5 * 2.83).epsilon(0.05));  // Q factor 11.3, set softer by a quarter
        CHECK(stays(sine(8.0, FilterKind::LowPass, 1.0)) == doctest::Approx(0.5 * 0.25).epsilon(0.05));
        CHECK(stays(sine(1.0, FilterKind::LowPass, 0.5)) > stays(sine(1.0, FilterKind::LowPass, 0.25)));
        // a touch of resonance is a different low-pass than none: 0.707 at the cutoff instead of half
        CHECK(stays(sine(1.0, FilterKind::LowPass, 0.01)) > stays(sine(1.0, FilterKind::LowPass, 0.0)) + 0.05);
        // the same at the high-pass
        CHECK(stays(sine(1.0, FilterKind::HighPass, 1.0)) == doctest::Approx(0.5 * 2.83).epsilon(0.05));

        // --- Noise through the high-pass: the lows are missing — the sign changes more often
        {
            Instrument noise = sine(0.0, FilterKind::LowPass, 0.0);
            noise.layers[0].oscillation = Oscillation::WhiteNoise;
            const auto changes = [](const Sound& sound) {
                int number = 0;
                for (std::int64_t t = 1001; t < 5000; ++t)
                    if (sound.data[static_cast<std::size_t>(2 * (t - 1))] * sound.data[static_cast<std::size_t>(2 * t)] < 0.0f) ++number;
                return number;
            };
            const int white = changes(renderTone(noise, 81, 200.0, kRate));
            noise.layers[0].fetchFilter().partial = 8.0;  // A5 times eight: 7040 Hz
            noise.layers[0].fetchFilter().kind = FilterKind::HighPass;
            const Sound bright = renderTone(noise, 81, 200.0, kRate);
            CHECK(changes(bright) > white + 300);  // measured: 2449 against 1953
            noise.layers[0].fetchFilter().kind = FilterKind::LowPass;
            CHECK(changes(renderTone(noise, 81, 200.0, kRate)) < white - 300);
        }

        // --- the file: since version 7 kind and resonance are at the Filter in the chain `path`
        //     (`filterType`, `resonance`), in version 6 flat at the layer (`filterType`, `filterResonance`)
        Instrument instrument = sine(4.6, FilterKind::Bandpass, 0.15);
        instrument.layers.push_back(Layer{});
        instrument.layers[1].fetchFilter().kind = FilterKind::HighPass;
        const QJsonObject json = asJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(layers.size() == 2);
        const auto firstFilter = [](const QJsonValue& layer) {
            for (const QJsonValue& effectBlock : layer.toObject().value(QStringLiteral("path")).toArray())
                if (effectBlock.toObject().value(QStringLiteral("type")).toString() == QStringLiteral("filter"))
                    return effectBlock.toObject();
            return QJsonObject{};
        };
        CHECK(firstFilter(layers.at(0)).value(QStringLiteral("filterType")).toString() == QStringLiteral("bandpass"));
        CHECK(firstFilter(layers.at(0)).value(QStringLiteral("resonance")).toDouble() == doctest::Approx(0.15));
        CHECK(firstFilter(layers.at(1)).value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == instrument);
        // the same layer as version 6 wrote it: flat
        QJsonObject six = layers.at(0).toObject();
        six.remove(QStringLiteral("path"));
        six[QStringLiteral("filterCutoff")] = 4.6;
        six[QStringLiteral("filterType")] = QStringLiteral("bandpass");
        six[QStringLiteral("filterResonance")] = 0.15;
        QJsonObject asSix = json;
        asSix[QStringLiteral("version")] = 6;
        asSix[QStringLiteral("layers")] = QJsonArray{six};
        REQUIRE(fromJson(asSix, loaded));
        CHECK(loaded.layers[0] == instrument.layers[0]);
        // values within their limits; an unknown kind is the low-pass
        QJsonObject wild = asSix;
        QJsonObject layer = six;
        layer[QStringLiteral("filterType")] = QStringLiteral("notch");
        layer[QStringLiteral("filterResonance")] = 7.0;
        wild[QStringLiteral("layers")] = QJsonArray{layer};
        REQUIRE(fromJson(wild, loaded));
        CHECK(loaded.layers[0].filter().kind == FilterKind::LowPass);
        CHECK(loaded.layers[0].filter().resonance == 1.0);
        // a file of version 5 does not know the fields: the earlier low-pass
        QJsonObject old = json;
        old[QStringLiteral("version")] = 5;
        QJsonObject without = six;
        without.remove(QStringLiteral("filterType"));
        without.remove(QStringLiteral("filterResonance"));
        old[QStringLiteral("layers")] = QJsonArray{without};
        REQUIRE(fromJson(old, loaded));
        CHECK(loaded.layers[0].filter().kind == FilterKind::LowPass);
        CHECK(loaded.layers[0].filter().resonance == 0.0);
        CHECK(loaded.layers[0].filter().partial == doctest::Approx(4.6));

        // --- `LUMIVIZ_11E_WAV=<folder>` stores listening samples: snare, clap and hi-hat from noise with a filter,
        //     a bass with resonance and a filter envelope
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_11E_WAV"); !folder.isEmpty())
        {
            REQUIRE(QDir().mkpath(folder));
            const auto strike = [](Oscillation waveform, double loudness, double decayMs) {
                Layer s;
                s.oscillation = waveform;
                s.loudness = loudness;
                s.attackMs = 0.0;
                s.decayMs = decayMs;
                s.hold = 0.0;
                s.releaseMs = 30.0;
                return s;
            };
            const auto withFilter = [](Layer s, FilterKind kind, double cutoff, double resonance) {
                s.fetchFilter().kind = kind;
                s.fetchFilter().partial = cutoff;
                s.fetchFilter().resonance = resonance;
                return s;
            };
            const auto fourTimes = [](const Instrument& i, int height, double durationMs) {
                const Sound single = renderTone(i, height, durationMs, kRate);
                std::vector<float> all;
                for (int n = 0; n < 4; ++n)
                {
                    all.insert(all.end(), single.data.begin(), single.data.end());
                    all.resize(all.size() + static_cast<std::size_t>(2 * kRate / 4), 0.0f);
                }
                return all;
            };
            // Snare at F#3 (185 Hz): two sines and noise above 1800 Hz (times 9.7)
            Instrument snare;
            snare.layers = {strike(Oscillation::Sine, 0.6, 180.0), strike(Oscillation::Sine, 0.35, 110.0),
                               withFilter(strike(Oscillation::WhiteNoise, 0.9, 250.0), FilterKind::HighPass, 9.7, 0.0)};
            snare.layers[1].offsetSemitones = 10;
            // Clap at C4 (262 Hz): noise around 1200 Hz (times 4.6), three short strikes and the release tail
            Instrument clap;
            clap.layers.clear();
            for (const auto& [onset, decay] : {std::pair{0.0, 10.0}, std::pair{10.0, 10.0}, std::pair{20.0, 10.0}, std::pair{30.0, 210.0}})
            {
                Layer s = withFilter(strike(Oscillation::WhiteNoise, 1.0, decay), FilterKind::Bandpass, 4.6, 0.15);
                s.onsetMs = onset;
                clap.layers.push_back(s);
            }
            // Hi-hat at C5 (523 Hz): noise above 7000 Hz (times 13.4)
            Instrument has;
            has.layers = {withFilter(strike(Oscillation::WhiteNoise, 1.0, 70.0), FilterKind::HighPass, 13.4, 0.0)};
            Instrument hatOpen = has;
            hatOpen.layers[0].decayMs = 450.0;
            // a bass: sawtooth, low-pass with resonance, the envelope opens it
            Instrument bass;
            bass.layers = {withFilter(strike(Oscillation::Sawtooth, 0.8, 300.0), FilterKind::LowPass, 2.0, 0.7)};
            bass.layers[0].fetchFilter().envelope = 14.0;
            Instrument bassWithout = bass;
            bassWithout.layers[0].fetchFilter().resonance = 0.0;
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("snare_zwei_sinus_und_rauschen_hochpass.wav")), fourTimes(snare, 54, 280.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("clap_rauschen_bandpass_vier_schichten.wav")), fourTimes(clap, 60, 330.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("hat_zu_rauschen_hochpass.wav")), fourTimes(has, 72, 90.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("hat_offen_rauschen_hochpass.wav")), fourTimes(hatOpen, 72, 480.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("bass_saege_tiefpass_resonanz_70.wav")), fourTimes(bass, 36, 320.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("bass_dasselbe_ohne_resonanz.wav")), fourTimes(bassWithout, 36, 320.0), kRate));
        }
    }

    // Stage 11d (sketch approved, decisions N1 and N2, Patrik S116). Without a Qt application.
    TEST_CASE("Loop Instrument 11d: white noise — a fixed sequence without pitch; Pitch sweep — the note falls or rises to its tone")
    {
        // how often the sign changes between two samples
        const auto changes = [](const Sound& sound, std::int64_t from, std::int64_t to) {
            int number = 0;
            for (std::int64_t t = from + 1; t < to && t < sound.frames(); ++t)
                if (sound.data[static_cast<std::size_t>(2 * (t - 1))] * sound.data[static_cast<std::size_t>(2 * t)] < 0.0f) ++number;
            return number;
        };
        const auto strength = [](const Sound& sound) {
            double sum = 0.0;
            for (const float value : sound.data) sum += static_cast<double>(value) * value;
            return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, sound.data.size())));
        };
        const auto held = [](Oscillation waveform) {
            Instrument instrument;
            Layer& s = instrument.layers[0];
            s.oscillation = waveform;
            s.attackMs = 0.0;
            s.hold = 1.0;
            s.releaseMs = 20.0;
            return instrument;
        };

        // --- Noise: the same values at every note, both sides the same, driven at half level like every oscillation
        Instrument noise = held(Oscillation::WhiteNoise);
        const Sound low = renderTone(noise, 48, 200.0, kRate);
        const Sound high = renderTone(noise, 72, 200.0, kRate);
        REQUIRE(low.frames() == 8820 + 882);
        CHECK(low.data == high.data);                                // no pitch
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);  // the same tone, the same values
        CHECK(peak(low.data) <= 0.5f);
        CHECK(peak(low.data) > 0.49f);
        {
            // the counter of the kit (`whiteNoise` in asset/loop/kit/make_kit.py), from the seed 22222;
            // the first sample is silent (the envelope starts at zero), the second full
            std::uint32_t sequence = 22222u;
            sequence = sequence * 1664525u + 1013904223u;
            sequence = sequence * 1664525u + 1013904223u;
            const double second = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
            CHECK(low.data[0] == 0.0f);
            CHECK(low.data[2] == doctest::Approx(0.5 * second).epsilon(1e-5));
            CHECK(low.data[3] == low.data[2]);
        }
        // white noise: the sign changes at about every second sample, the mean is near zero
        const int w = changes(low, 1000, 5000);
        CHECK(w > 1800);
        CHECK(w < 2200);
        double mean = 0.0;
        for (std::int64_t t = 0; t < 8820; ++t) mean += low.data[static_cast<std::size_t>(2 * t)];
        CHECK(std::abs(mean / 8820.0) < 0.01);
        // without a filter Transpose moves nothing; the filter follows the note — lower is duller and softer
        noise.layers[0].offsetSemitones = 12;
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);
        noise.layers[0].offsetSemitones = 0;
        noise.layers[0].fetchFilter().partial = 4.0;
        const Sound dull = renderTone(noise, 48, 200.0, kRate);
        const Sound bright = renderTone(noise, 72, 200.0, kRate);
        CHECK(dull.data != bright.data);
        CHECK(strength(dull) < strength(bright));
        CHECK(strength(bright) < strength(low));
        CHECK(changes(dull, 1000, 5000) < changes(bright, 1000, 5000));
        // the noise does not know Pitch sweep
        noise.layers[0].fetchFilter().partial = 0.0;
        noise.layers[0].pitchStartHt = 24.0;
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);

        // --- Pitch sweep on a sine: A3, 220 Hz — in 20 ms just under nine zero crossings
        Instrument tone = held(Oscillation::Sine);
        const Sound even = renderTone(tone, 57, 600.0, kRate);
        const int start = 882;  // 20 ms
        CHECK(changes(even, 0, start) >= 8);
        CHECK(changes(even, 0, start) <= 9);
        // starting one octave above, arrived after 90 ms: clearly more crossings at the start
        tone.layers[0].pitchStartHt = 12.0;
        tone.layers[0].pitchTimeMs = 90.0;
        const Sound falls = renderTone(tone, 57, 600.0, kRate);
        REQUIRE(falls.frames() == even.frames());
        CHECK(changes(falls, 0, start) >= 14);
        CHECK(changes(falls, 0, start) <= 16);
        // and on the tone after 400 ms: 44 crossings in 100 ms, as without
        CHECK(changes(falls, 17640, 22050) >= 43);
        CHECK(changes(falls, 17640, 22050) <= 45);
        CHECK(changes(even, 17640, 22050) >= 43);
        CHECK(changes(even, 17640, 22050) <= 45);
        CHECK(peak(falls.data) == doctest::Approx(peak(even.data)).epsilon(0.01));  // not louder
        // starting one octave below: it rises — fewer crossings at the start
        tone.layers[0].pitchStartHt = -12.0;
        const Sound rises = renderTone(tone, 57, 600.0, kRate);
        CHECK(changes(rises, 0, start) >= 5);
        CHECK(changes(rises, 0, start) <= 6);
        CHECK(changes(rises, 17640, 22050) >= 43);
        CHECK(changes(rises, 17640, 22050) <= 45);
        // 0 st or no time: sample for sample as without
        tone.layers[0].pitchStartHt = 0.0;
        tone.layers[0].pitchTimeMs = 500.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == even.data);
        tone.layers[0].pitchStartHt = 12.0;
        tone.layers[0].pitchTimeMs = 0.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == even.data);
        // what goes beyond the limits counts as the limit
        tone.layers[0].pitchTimeMs = 90.0;
        tone.layers[0].pitchStartHt = kPitchStartMax;
        const Sound atVeryTop = renderTone(tone, 57, 600.0, kRate);
        tone.layers[0].pitchStartHt = 500.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == atVeryTop.data);
        // a sawtooth with Pitch sweep stays below half the sample rate: no value above the level
        Instrument sawtooth = held(Oscillation::Sawtooth);
        sawtooth.layers[0].pitchStartHt = 36.0;
        sawtooth.layers[0].pitchTimeMs = 90.0;
        CHECK(peak(renderTone(sawtooth, 72, 300.0, kRate).data) <= 0.5f);
        // the plucked string does not know it
        Instrument stringIndex = held(Oscillation::String);
        const Sound plucked = renderTone(stringIndex, 57, 300.0, kRate);
        stringIndex.layers[0].pitchStartHt = 12.0;
        CHECK(renderTone(stringIndex, 57, 300.0, kRate).data == plucked.data);

        // --- the file: version 5 with `noise`, `pitchStart`, `pitchTime`
        Instrument bothOscillations = held(Oscillation::WhiteNoise);
        bothOscillations.title = QStringLiteral("Zap");
        bothOscillations.layers.push_back(Layer{});
        bothOscillations.layers[1].pitchStartHt = -7.0;
        bothOscillations.layers[1].pitchTimeMs = 250.0;
        const QJsonObject json = asJson(bothOscillations);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // the fields exist since version 5
        const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(layers.size() == 2);
        CHECK(layers.at(0).toObject().value(QStringLiteral("waveform")).toString() == QStringLiteral("noise"));
        CHECK(layers.at(1).toObject().value(QStringLiteral("pitchStart")).toDouble() == doctest::Approx(-7.0));
        CHECK(layers.at(1).toObject().value(QStringLiteral("pitchTime")).toDouble() == doctest::Approx(250.0));
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == bothOscillations);
        // values within their limits
        QJsonObject wild = json;
        QJsonObject layer = layers.at(1).toObject();
        layer[QStringLiteral("pitchStart")] = 99.0;
        layer[QStringLiteral("pitchTime")] = -5.0;
        QJsonObject lower = layer;
        lower[QStringLiteral("pitchStart")] = -99.0;
        lower[QStringLiteral("pitchTime")] = 99999.0;
        wild[QStringLiteral("layers")] = QJsonArray{layer, lower};
        REQUIRE(fromJson(wild, loaded));
        CHECK(loaded.layers[0].pitchStartHt == kPitchStartMax);
        CHECK(loaded.layers[0].pitchTimeMs == 0.0);
        CHECK(loaded.layers[1].pitchStartHt == kPitchStartMin);
        CHECK(loaded.layers[1].pitchTimeMs == kPitchTimeMaxMs);
        // a file of version 4 does not know the fields: no Pitch sweep
        QJsonObject old = json;
        old[QStringLiteral("version")] = 4;
        QJsonObject without = layers.at(1).toObject();
        without.remove(QStringLiteral("pitchStart"));
        without.remove(QStringLiteral("pitchTime"));
        old[QStringLiteral("layers")] = QJsonArray{without};
        REQUIRE(fromJson(old, loaded));
        CHECK(loaded.layers[0].pitchStartHt == 0.0);
        CHECK(loaded.layers[0] == Layer{});

        // --- `LUMIVIZ_11D_WAV=<folder>` stores listening samples: a kick and a tom from the new building blocks
        //     (values as in the computing experiment on the kit, Loop_Konzept §4h; Decay of the click 10 ms, the
        //     control does not go any shorter), plus a rising tone
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_11D_WAV"); !folder.isEmpty())
        {
            REQUIRE(QDir().mkpath(folder));
            const auto strike = [](Oscillation waveform, double loudness, double decayMs) {
                Layer s;
                s.oscillation = waveform;
                s.loudness = loudness;
                s.attackMs = 0.0;
                s.decayMs = decayMs;
                s.hold = 0.0;
                s.releaseMs = 30.0;
                return s;
            };
            const auto fourTimes = [](const Instrument& instrument, int height, double durationMs) {
                const Sound single = renderTone(instrument, height, durationMs, kRate);
                std::vector<float> all;
                for (int i = 0; i < 4; ++i)
                {
                    all.insert(all.end(), single.data.begin(), single.data.end());
                    all.resize(all.size() + static_cast<std::size_t>(2 * kRate / 4), 0.0f);  // a quarter second of pause
                }
                return all;
            };
            Instrument kick;
            kick.layers = {strike(Oscillation::Sine, 1.0, 480.0), strike(Oscillation::WhiteNoise, 0.25, 10.0)};
            kick.layers[0].pitchStartHt = 22.0;
            kick.layers[0].pitchTimeMs = 105.0;
            Instrument kickDrive = kick;
            kickDrive.layers[0].fetchDrive().value = 0.19;
            Instrument tomtom;
            tomtom.layers = {strike(Oscillation::Sine, 1.0, 420.0), strike(Oscillation::WhiteNoise, 0.15, 10.0)};
            tomtom.layers[0].pitchStartHt = 10.0;
            tomtom.layers[0].pitchTimeMs = 120.0;
            Instrument zap;
            zap.layers = {strike(Oscillation::Sawtooth, 0.7, 300.0)};
            zap.layers[0].pitchStartHt = -24.0;
            zap.layers[0].pitchTimeMs = 250.0;
            Instrument click;
            click.layers = {strike(Oscillation::WhiteNoise, 1.0, 60.0)};
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("kick_sinus_faellt_22st_und_klick.wav")), fourTimes(kick, 30, 450.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("kick_dasselbe_mit_drive.wav")), fourTimes(kickDrive, 30, 450.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("tom_sinus_faellt_10st_und_klick.wav")), fourTimes(tomtom, 45, 400.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("zap_saege_steigt_24st.wav")), fourTimes(zap, 60, 350.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("rauschen_allein_decay_60ms.wav")), fourTimes(click, 60, 200.0), kRate));
        }
    }

    // Stage 11f (decision K1 a, Patrik S115): six computed drum instruments beside the kit
    // (`asset/loop/make_drums.py`). Computed as a drum track plays them: note C2, Length 250 ms.
    // `LUMIVIZ_11F_WAV=<folder>` stores one strike per instrument (`<name>.wav`) — which
    // `.claude/handover/hoerproben_11f/vergleich.py` compares with the sound of the kit.
    TEST_CASE("Loop Instrument 11f: six computed drum instruments — kind Drums; built for the note C2")
    {
        const InstrumentApp app;
        // how often the sign changes in the first tenth of a second: little when low, often for noise
        const auto changes = [](const Sound& sound) {
            int number = 0;
            const std::int64_t to = std::min<std::int64_t>(sound.frames(), kRate / 10);
            for (std::int64_t t = 1; t < to; ++t)
                if ((sound.data[static_cast<std::size_t>(2 * t)] < 0.0f) != (sound.data[static_cast<std::size_t>(2 * (t - 1))] < 0.0f))
                    ++number;
            return number;
        };
        // the time after which the strike has fallen below a tenth of its peak and stays there
        const auto soundingMs = [](const Sound& sound) {
            const float limit = 0.1f * peak(sound.data);
            std::int64_t last = 0;
            for (std::int64_t t = 0; t < sound.frames(); ++t)
                if (std::abs(sound.data[static_cast<std::size_t>(2 * t)]) > limit) last = t;
            return static_cast<double>(last) * 1000.0 / kRate;
        };
        const int note = 36;  // C2: what a drum track presets for an instrument of the kind Drums
        // `LUMIVIZ_DRUM_CANDIDATES=<folder>`: compute each `.lvinst` there like a drum track and store it as
        // `<name>.wav` beside it — this way series of variants can be measured against the kit
        // before one of them goes to `asset/loop/instruments` (stage 16e)
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_DRUM_CANDIDATES"); !folder.isEmpty())
        {
            int computed = 0;
            for (const QString& file : QDir(folder).entryList({QStringLiteral("*.lvinst")}, QDir::Files))
            {
                Instrument candidate;
                REQUIRE(loadInstrument(QDir(folder).filePath(file), candidate));
                CHECK(writeWav(QDir(folder).filePath(QFileInfo(file).completeBaseName() + QStringLiteral(".wav")),
                                  renderTone(candidate, note, kTrackDurationMs, kRate).data, kRate));
                ++computed;
            }
            MESSAGE(computed << " candidates computed in " << folder.toStdString());
        }
        std::map<QString, Sound> sound;
        for (const char* name : {"drum_kick", "drum_tom", "drum_snare", "drum_clap", "drum_hat_closed", "drum_hat_open"})
        {
            const std::string whichOne = name;
            CAPTURE(whichOne);
            const Instrument* instrument = findInstrument(QString::fromLatin1(name));
            REQUIRE(instrument != nullptr);
            CHECK(instrument->kind == QStringLiteral("drums"));
            CHECK(instrument->description.contains(QStringLiteral("C2")));
            // only building blocks of the Creator: no recording, no string
            for (const Layer& layer : instrument->layers)
            {
                CHECK(layer.oscillation != Oscillation::Sample);
                CHECK(layer.hold == 0.0);
                CHECK(layer.decayMs >= 10.0);  // the control does not go any shorter
            }
            Sound single = renderTone(*instrument, note, kTrackDurationMs, kRate);
            REQUIRE(single.frames() > 0);
            // about equally loud among each other (measured 0.42 to 0.58) — softer than a sound of the kit (0.9)
            CHECK(peak(single.data) > 0.35f);
            CHECK(peak(single.data) < 0.7f);
            CHECK(renderTone(*instrument, note, kTrackDurationMs, kRate).data == single.data);  // no randomness
            sound[QString::fromLatin1(name)] = std::move(single);
        }
        // low against high: kick and tom oscillate slowly, the hi-hats are noise above 7 kHz
        CHECK(changes(sound[QStringLiteral("drum_kick")]) < 60);
        CHECK(changes(sound[QStringLiteral("drum_tom")]) < 120);
        CHECK(changes(sound[QStringLiteral("drum_kick")]) < changes(sound[QStringLiteral("drum_tom")]));
        CHECK(changes(sound[QStringLiteral("drum_hat_closed")]) > 1200);
        CHECK(changes(sound[QStringLiteral("drum_snare")]) > changes(sound[QStringLiteral("drum_tom")]));
        // short against long
        CHECK(soundingMs(sound[QStringLiteral("drum_hat_closed")]) < 80.0);
        CHECK(soundingMs(sound[QStringLiteral("drum_hat_open")]) > 2.5 * soundingMs(sound[QStringLiteral("drum_hat_closed")]));
        CHECK(soundingMs(sound[QStringLiteral("drum_kick")]) > 150.0);
        // the clap starts afresh three times before it fades away: softer after 5 ms than after 12 ms
        {
            const Sound& clap = sound[QStringLiteral("drum_clap")];
            const auto level = [&clap](double fromMs, double toMs) {
                float largest = 0.0f;
                for (auto t = static_cast<std::int64_t>(fromMs * kRate / 1000.0); t < static_cast<std::int64_t>(toMs * kRate / 1000.0); ++t)
                    largest = std::max(largest, std::abs(clap.data[static_cast<std::size_t>(2 * t)]));
                return largest;
            };
            CHECK(level(7.0, 9.5) < level(10.5, 14.0));
            CHECK(level(17.0, 19.5) < level(20.5, 24.0));
        }
        // a different note shifts the strike — the instruments are built for C2
        CHECK(changes(renderTone(*findInstrument(QStringLiteral("drum_kick")), note + 12, kTrackDurationMs, kRate)) >
              changes(sound[QStringLiteral("drum_kick")]));

        if (const QString folder = qEnvironmentVariable("LUMIVIZ_11F_WAV"); !folder.isEmpty())
        {
            REQUIRE(QDir().mkpath(folder));
            for (const auto& [name, single] : sound)
                CHECK(writeWav(QDir(folder).filePath(name + QStringLiteral(".wav")), single.data, kRate));
        }
    }
}
