/**
 ****************************************************************************************
 * @file   test_LoopInstrument.cpp
 * @brief  Loop, Stufe 9a: Instrument-Muster — Noten im Modell und in der Datei,
 *         die gerechneten Instrumente, Noten im Rechenkern
 *         (docs/audio/Loop_Konzept.md §4f, Entscheid I1 c)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine: die Toene werden gerechnet und
 * nachgezaehlt. `LUMIVIZ_INSTRUMENT_WAV=<Ordner>` legt Hoerproben ab — je
 * Instrument eine Tonleiter mit Akkord und einen Durchlauf des Beispiels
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

/// Qt-Anwendung fuer einen Fall: der Programmordner, von dem aus das Programm
/// `asset/loop` sucht (das Kit und die mitgelieferten Instrumente).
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

/// Ein Loop mit einem Instrument-Muster von vier Takten (64 Schritte) in einem Kanal.
Loop noteLoop(std::vector<Note> notes, const QString& instrument = QStringLiteral("organ"))
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("M");
    m.art = PatternKind::Instrument;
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

/// Die Periode eines Tons in Abtastwerten, aus der Autokorrelation eines
/// Ausschnitts — die Verschiebung mit der groessten Uebereinstimmung.
int period(const Sound& sound, int ab, int length, int from, int to)
{
    int best = from;
    double bestValue = -1e30;
    for (int lag = from; lag <= to; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i < length; ++i)
            sum += static_cast<double>(sound.data[static_cast<std::size_t>(2 * (ab + i))]) *
                     sound.data[static_cast<std::size_t>(2 * (ab + i + lag))];
        if (sum > bestValue)
        {
            bestValue = sum;
            best = lag;
        }
    }
    return best;
}

/// Stereo-Werte als WAV mit 16 Bit schreiben (fuer die Hoerproben).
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
        // --- die Namen der Toene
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

        // --- richte: in die Grenzen, sortiert, je Schritt und Tonhoehe eine, nichts ueber das Ende
        Loop loop = noteLoop({{8, 4, 64, 1.0},
                               {0, 4, 60, 0.8},
                               {0, 2, 60, 0.5},      // dieselbe Stelle und Tonhoehe: die erste bleibt
                               {0, 4, 200, 1.0},     // zu hoch: der oberste Ton (C8)
                               {4, 0, 10, 2.0},      // Laenge 0, zu tief, zu laut
                               {60, 16, 62, 1.0},    // reicht ueber das Ende: wird kuerzer
                               {64, 4, 62, 1.0},     // beginnt hinter dem Ende: geht
                               {-1, 4, 62, 1.0},     // vor dem Anfang: geht
                               {12, 4, 62, 0.0}},    // ohne Lautstaerke: geht
                              QString());
        const Pattern& m = loop.pattern[0];
        CHECK(m.instrument == QStringLiteral("piano"));  // ohne Angabe das erste der Auswahl
        REQUIRE(m.notes.size() == 5);
        CHECK(m.notes[0] == Note{0, 4, 60, 0.8});
        CHECK(m.notes[1] == Note{0, 4, kPitchMax, 1.0});
        CHECK(m.notes[2] == Note{4, 1, kPitchMin, 1.0});
        CHECK(m.notes[3] == Note{8, 4, 64, 1.0});
        CHECK(m.notes[4] == Note{60, 4, 62, 1.0});
        CHECK(m.lanes.empty());
        CHECK(m.rows.empty());

        // --- die Klaenge: je Tonhoehe und Dauer einer; 120 BPM, ein Schritt sind 125 ms
        CHECK(loop.noteMs(m.notes[0]) == 500);
        CHECK(loop.noteMs(m.notes[2]) == 125);
        CHECK(loop.soundNames() == QStringList{QStringLiteral("inst:piano:60:500"), toneSound(QStringLiteral("piano"), kPitchMax, 500),
                                               toneSound(QStringLiteral("piano"), kPitchMin, 125), QStringLiteral("inst:piano:64:500"),
                                               QStringLiteral("inst:piano:62:500")});
        CHECK(toneSound(QStringLiteral("piano"), 60, 500) == QStringLiteral("inst:piano:60:500"));
        // die Dauer haengt am Tempo
        loop.bpm = 60.0;
        CHECK(loop.soundNames().first() == QStringLiteral("inst:piano:60:1000"));
        loop.bpm = 120.0;

        // --- die Datei: hin und zurueck, neben einem Drumkit-Muster
        Pattern drums;
        drums.name = QStringLiteral("D");
        drums.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
        loop.pattern.push_back(drums);
        loop.pattern[0].loudness = 0.8;
        loop.pattern[0].pan = -0.25;
        loop.pattern[0].muted = true;
        loop.channels[0].clips.push_back({QStringLiteral("D"), 4, 1});
        loop.sanitize();
        const QJsonObject json = alsJson(loop);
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
        // je Note eine Zeile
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
        CHECK(loop.pattern[0].art == PatternKind::Instrument);
        CHECK(loop.pattern[0].instrument == QStringLiteral("piano"));
        CHECK(loop.pattern[0].bars == kBarsNew);
        CHECK(loop.pattern[0].notes.empty());
        REQUIRE(newClip(loop, 0, 4) == 1);  // die Vorgabe bleibt das Drumkit
        CHECK(loop.pattern[1].art == PatternKind::Drumkit);

        // 4 Schritte je Schlag: Einsatz auf dem Schlag, auf der Haelfte, auf einem Viertel
        Pattern* m = patternIn(loop, loop.pattern[0].name);
        REQUIRE(m != nullptr);
        m->notes = {{0, 4, 60, 1.0}, {6, 2, 62, 1.0}, {9, 1, 64, 1.0}, {16, 8, 65, 1.0}};
        loop.sanitize();

        // auf 2 Schritte je Schlag: das Viertel gibt es nicht mehr, die Laengen halbieren sich
        Loop coarse = loop;
        REQUIRE(setGrid(coarse, 4, 2));
        const std::vector<Note>& g = coarse.pattern[0].notes;
        REQUIRE(g.size() == 3);
        CHECK(g[0] == Note{0, 2, 60, 1.0});
        CHECK(g[1] == Note{3, 1, 62, 1.0});
        CHECK(g[2] == Note{8, 4, 65, 1.0});

        // auf 8 Schritte je Schlag: alles bleibt, die Laengen verdoppeln sich
        Loop fine = loop;
        REQUIRE(setGrid(fine, 4, 8));
        const std::vector<Note>& f = fine.pattern[0].notes;
        REQUIRE(f.size() == 4);
        CHECK(f[1] == Note{12, 4, 62, 1.0});
        CHECK(f[2] == Note{18, 2, 64, 1.0});
        CHECK(f[3] == Note{32, 16, 65, 1.0});

        // 3 Schlaege je Takt: was im vierten Schlag lag, geht; der zweite Takt beginnt bei Schritt 12
        Loop three = loop;
        m = patternIn(three, three.pattern[0].name);
        m->notes.push_back({13, 2, 67, 1.0});  // vierter Schlag des ersten Takts
        three.sanitize();
        REQUIRE(setGrid(three, 3, 4));
        const std::vector<Note>& d = three.pattern[0].notes;
        REQUIRE(d.size() == 4);
        CHECK(d[3] == Note{12, 8, 65, 1.0});
    }

    TEST_CASE("Loop Instrument: the loop core plays notes as voices — a chord sounds together")
    {
        // ein Akkord aus drei Toenen auf Schritt 0, ein vierter Ton auf Schritt 8, der erste noch einmal auf 16
        Loop loop = noteLoop({{0, 4, 60, 1.0}, {0, 4, 64, 0.5}, {0, 4, 67, 1.0}, {8, 2, 72, 1.0}, {16, 4, 60, 1.0}});
        loop.pattern[0].loudness = 0.5;
        loop.pattern[0].pan = 0.5;
        const Procedure procedure = plane(loop, kRate);
        CHECK(procedure.soundNames.size() == 4);  // 60 kommt zweimal vor, mit derselben Dauer
        REQUIRE(procedure.voices.size() == 4);
        // die Stimme des Tons 60: zwei Schlaege, 16 Schritte auseinander
        const Voice& first = procedure.voices[0];
        CHECK(procedure.soundNames[first.sound] == QStringLiteral("inst:organ:60:500"));
        REQUIRE(first.strikes.size() == 2);
        CHECK(first.strikes[0].frame == 0);
        CHECK(first.strikes[1].frame == std::llround(16 * procedure.stepFrames));
        // Lautstaerke: Note mal Muster mal Loop; Panorama nach rechts nimmt links zurueck
        CHECK(first.strikes[0].left == doctest::Approx(0.25f));
        CHECK(first.strikes[0].right == doctest::Approx(0.5f));
        CHECK(procedure.voices[1].strikes[0].right == doctest::Approx(0.25f));
        CHECK(procedure.voices[3].strikes[0].frame == std::llround(8 * procedure.stepFrames));
        CHECK(procedure.passFrames == std::llround(64 * procedure.stepFrames));

        // rechne: mit Klaengen aus lauter Einsen addieren sich die drei Toene des Akkords
        Sound one;
        one.data.assign(2 * 1000, 1.0f);
        const Sounds sounds(4, std::make_shared<const Sound>(std::move(one)));
        std::vector<float> block(2 * 100);
        compute(procedure, sounds, 0, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.25f + 0.125f + 0.25f));  // links
        CHECK(block[1] == doctest::Approx(0.5f + 0.25f + 0.5f));     // rechts
        // nach dem Ende der Klaenge ist es still, bis der naechste Ton kommt
        compute(procedure, sounds, 2000, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.0f));

        // ein stummes Muster hat keine Stimme, der Durchlauf bleibt gleich lang
        loop.pattern[0].muted = true;
        const Procedure muted = plane(loop, kRate);
        CHECK(muted.voices.empty());
        CHECK(muted.passFrames == procedure.passFrames);

        // Swing verschiebt den Einsatz auf einem ungeraden Schritt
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

        // --- jedes mitgelieferte Instrument uebersteht JSON und Datei
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            Instrument loaded;
            loaded.name = instrument.name;
            REQUIRE(fromJson(alsJson(instrument), loaded));
            CHECK(loaded == instrument);
        }
        Instrument own = *findInstrument(QStringLiteral("organ"));
        own.title = QStringLiteral("My organ");
        own.layers[0].overtones = {1.0, 0.0, 0.5};
        own.layers[0].releaseMs = 300.0;
        const QString filePath = folder.filePath(QStringLiteral("my_organ.lvinst"));
        const std::uint64_t version = instrumentRevision();
        REQUIRE(saveInstrument(own, filePath));
        CHECK(instrumentRevision() == version + 1);  // wer Toene gerechnet hat, sieht: neu rechnen
        Instrument fromFile;
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile.name == filePath);  // eine eigene Datei heisst wie ihr Pfad
        fromFile.name = own.name;
        CHECK(fromFile == own);

        // --- Werte ausserhalb kommen in ihre Grenzen; ein fremdes Format ist kein Instrument
        QJsonObject wild = alsJson(own);
        QJsonObject wildLayer = wild.value(QStringLiteral("layers")).toArray().at(0).toObject();
        wildLayer[QStringLiteral("voices")] = 9;
        wildLayer[QStringLiteral("sustain")] = 5.0;
        wildLayer[QStringLiteral("waveform")] = QStringLiteral("gibt es nicht");
        wildLayer[QStringLiteral("transpose")] = 99;
        wildLayer[QStringLiteral("startOffset")] = -5.0;
        // seit Fassung 7 steht Drive in der Reihe `path`
        wildLayer[QStringLiteral("path")] =
            QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 7.0}},
                       QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}}};
        wild[QStringLiteral("layers")] = QJsonArray{wildLayer};
        wild[QStringLiteral("level")] = 99.0;  // seit Stufe 27c bis +24 dB (LL6 a)
        Instrument tamed;
        REQUIRE(fromJson(wild, tamed));
        REQUIRE(tamed.layers.size() == 1);
        CHECK(tamed.loudness == doctest::Approx(kInstrumentLoudnessMax));
        CHECK(tamed.layers[0].voices == 3);
        CHECK(tamed.layers[0].hold == doctest::Approx(1.0));
        CHECK(tamed.layers[0].oscillation == Oscillation::Sinus);  // die Vorgabe
        CHECK(tamed.layers[0].offsetSemitones == 24);
        CHECK(tamed.layers[0].onsetMs == doctest::Approx(0.0));
        CHECK(tamed.layers[0].drive().value == doctest::Approx(1.0));
        QJsonObject foreign = alsJson(own);
        foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(foreign, tamed));
        CHECK_FALSE(loadInstrument(folder.filePath(QStringLiteral("fehlt.lvinst")), tamed));

        // --- holen: ein mitgeliefertes beim Namen, ein eigenes beim Pfad
        CHECK(isInstrumentFile(filePath));
        CHECK_FALSE(isInstrumentFile(QStringLiteral("piano")));
        Instrument fetched;
        REQUIRE(holeInstrument(QStringLiteral("piano"), fetched));
        CHECK(fetched.title == QStringLiteral("Piano"));
        REQUIRE(holeInstrument(filePath, fetched));
        CHECK(fetched.title == QStringLiteral("My organ"));
        CHECK_FALSE(holeInstrument(QStringLiteral("tuba"), fetched));
        CHECK_FALSE(holeInstrument(folder.filePath(QStringLiteral("fehlt.lvinst")), fetched));

        // --- der Name eines Tons traegt den Pfad, auch mit Doppelpunkt
        const QString tone = toneSound(filePath, 60, 250);
        QString instrument;
        int height = 0;
        int ms = 0;
        REQUIRE(parseTone(tone, instrument, height, ms));
        CHECK(instrument == filePath);
        CHECK(height == 60);
        CHECK(ms == 250);

        // --- im Loop: der Pfad steht relativ zur Datei, wie der eines Samples
        Loop loop = noteLoop({{0, 4, 60, 1.0}}, filePath);
        CHECK(loop.soundNames() == QStringList{toneSound(filePath, 60, 500)});
        const QJsonObject json = alsJson(loop, folder.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("my_organ.lvinst"));
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, folder.path(), &report));
        CHECK(report.isEmpty());
        CHECK(QFileInfo(loaded.pattern[0].instrument) == QFileInfo(filePath));
        // fehlt die Datei, steht es im Bericht
        REQUIRE(QFile::remove(filePath));
        report.clear();
        REQUIRE(fromJson(json, loaded, folder.path(), &report));
        REQUIRE(report.size() == 1);
        CHECK(report[0].startsWith(QStringLiteral("File not found: ")));
    }

    TEST_CASE("Loop Instrument: version 3 — kind; genres and description; older files read without them")
    {
        // --- die acht Arten, in der Reihenfolge des Fensters; was es nicht gibt, ist „Unusual"
        const auto& kinds = instrumentKinds();
        REQUIRE(kinds.size() == 9);  // seit S115 mit „Drums“ (K3 a; test_LoopDrumQuellen.cpp)
        CHECK(QLatin1String(kinds.front().key) == QLatin1String("keys"));
        CHECK(QLatin1String(kinds.back().key) == QLatin1String("unusual"));
        CHECK(validKind(QStringLiteral("bass")) == QStringLiteral("bass"));
        CHECK(validKind(QStringLiteral("BASS")) == QStringLiteral("bass"));
        CHECK(validKind(QString()) == QStringLiteral("unusual"));
        CHECK(validKind(QStringLiteral("tuba section")) == QStringLiteral("unusual"));
        CHECK(kindTitle(QStringLiteral("pads")) == QStringLiteral("Pads and strings"));
        CHECK(kindTitle(QStringLiteral("gibt es nicht")) == QStringLiteral("Unusual"));

        // --- hin und zurueck
        Instrument one;
        one.title = QStringLiteral("My bass");
        one.art = QStringLiteral("bass");
        one.genres = {QStringLiteral("Funk"), QStringLiteral("Disco")};
        one.description = QStringLiteral("A plucked string with a thump.");
        const QJsonObject json = alsJson(one);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste (seit S116: 5)
        CHECK(json.value(QStringLiteral("category")).toString() == QStringLiteral("bass"));
        CHECK(json.value(QStringLiteral("genres")).toArray().size() == 2);
        CHECK(json.value(QStringLiteral("description")).toString() == one.description);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == one);

        // --- die Felder duerfen fehlen; Genres ohne Doppelte und ohne Leeres; eine fremde Art bleibt stehen
        QJsonObject karg = json;
        karg.remove(QStringLiteral("category"));
        karg.remove(QStringLiteral("genres"));
        karg.remove(QStringLiteral("description"));
        REQUIRE(fromJson(karg, loaded));
        CHECK(loaded.art.isEmpty());
        CHECK(loaded.genres.isEmpty());
        CHECK(loaded.description.isEmpty());
        CHECK(validKind(loaded.art) == QStringLiteral("unusual"));
        QJsonObject unclean = json;
        unclean[QStringLiteral("genres")] =
            QJsonArray{QStringLiteral(" Funk "), QStringLiteral("funk"), QString(), 7, QStringLiteral("House")};
        unclean[QStringLiteral("category")] = QStringLiteral("tuba section");
        REQUIRE(fromJson(unclean, loaded));
        CHECK(loaded.genres == QStringList{QStringLiteral("Funk"), QStringLiteral("House")});
        CHECK(loaded.art == QStringLiteral("tuba section"));

        // --- eine Datei der Fassung 2 (ohne die Felder) liest sich wie bisher
        QJsonObject two = karg;
        two[QStringLiteral("version")] = 2;
        REQUIRE(fromJson(two, loaded));
        CHECK(loaded.title == QStringLiteral("My bass"));
        CHECK(loaded.layers == one.layers);

        // --- jedes mitgelieferte Instrument traegt eine der acht Arten und einen Satz
        const InstrumentApp app;
        int withoutGenre = 0;
        std::map<QString, int> jeArt;
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            CHECK(validKind(instrument.art) == instrument.art);
            CHECK(instrument.description.size() > 10);
            CHECK(instrument.description.endsWith(QLatin1Char('.')));
            if (instrument.genres.isEmpty()) ++withoutGenre;
            ++jeArt[instrument.art];
        }
        // nach dem Titel zugeordnet (asset/loop/instrument_katalog.py) — wer eines dazulegt, stellt die Zahl nach
        // (S123: aus Formen, aus Samples und elf Drums dazu)
        CHECK(jeArt[QStringLiteral("keys")] == 22);  // S302 (31h-1): zwei Glasfluegel; S243 (34k-9): harpsichord; S192 (34j-8): accordion, harmonium; S181 (34i): vier aus Klasse 1; S178 (34g): celesta, tine/reed_electric_piano; S157: grand_piano; S133: clavinet_old
        CHECK(jeArt[QStringLiteral("bass")] == 15);  // S133: slap_bass_old, upright_bass_old, finger_bass
        CHECK(jeArt[QStringLiteral("lead")] == 7);
        CHECK(jeArt[QStringLiteral("pads")] == 9);
        CHECK(jeArt[QStringLiteral("plucked")] == 27);  // S262 (GS-4): classical_guitar_6d; S243 (34k-9): concert_harp, classical_guitar, lute, oud; S133: fuenf Gitarren *_old, fuenf neue
        CHECK(jeArt[QStringLiteral("wind")] == 12);  // S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S192 (34j-8): melodica, harmonica
        CHECK(jeArt[QStringLiteral("percussion")] == 20);  // S179 (34h): timpani, tabla, conga, bongo; S178 (34g): sechs Stabspiele
        CHECK(jeArt[QStringLiteral("drums")] == 23);  // S179 (34h): low_tom, bass_drum, snare_drum; Stufe 11f, S123, drei Besen S124
        CHECK(jeArt[QStringLiteral("unusual")] == 8);
        // die Genres sind aus den mitgelieferten Loops gezaehlt: Violin steht in keinem (Guitar bis S136,
        // seither in strum_demo), die Drums auch nicht (gezaehlt werden nur Instrument-Muster, keine
        // Drum-Spuren), Flower Flute (S123) auch nicht
        CHECK(withoutGenre == 36);  // S302 (31h-1): die Glasfluegel spielt kein Loop; S273 (34m-10): trombone und trumpet spielt brass_demo (Jazz); S244 (34k-10): die fuenf Zupfinstrumente des Kerns spielt plucked_strings_demo (Folk); S192 (34j-9): die vier Zungeninstrumente spielt free_reeds_demo (Folk); S181 (34i): die vier aus Klasse 1 spielt keys_demo (Jazz); seit S124 mit den drei Besen, seit S133 die acht *_old (kein Loop nutzt sie); S179 (34h): die
                                 // fuenf Trommeln ausser timpani und tabla (membrane_demo spielt die beiden als Instrument)
        CHECK(findInstrument(QStringLiteral("slap_bass"))->genres == QStringList{QStringLiteral("Funk")});
        // seit S138 (26h) spielt die Guitar auch in tabs_demo (Blues)
        CHECK(findInstrument(QStringLiteral("guitar"))->genres == QStringList{QStringLiteral("Blues"), QStringLiteral("Folk")});
        CHECK(findInstrument(QStringLiteral("violin"))->genres.isEmpty());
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

        // --- der Name: klein, a–z, Ziffern, `_`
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

        // --- ohne Ordner: leer, kein Fehler
        CHECK(ownInstruments().empty());
        Instrument fetched;
        CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), fetched));

        // --- speichern legt den Ordner an; das Instrument heisst danach user:<name>
        Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
        bass.title = QStringLiteral("Mein Bass");
        bass.genres = {QStringLiteral("Funk")};
        const std::uint64_t previous = instrumentRevision();
        REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
        CHECK(bass.name == QStringLiteral("user:mein_bass"));
        CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("mein_bass.lvinst"))));
        CHECK(instrumentRevision() > previous);  // wer Toene gerechnet hat, rechnet neu
        CHECK_FALSE(saveOwn(bass, QStringLiteral("../raus")));
        CHECK_FALSE(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("raus.lvinst"))));

        REQUIRE(holeInstrument(QStringLiteral("user:mein_bass"), fetched));
        CHECK(fetched == bass);
        // ein Muster kann nichts ausserhalb des Ordners nennen
        CHECK_FALSE(holeInstrument(QStringLiteral("user:../instruments/mein_bass"), fetched));
        CHECK_FALSE(holeInstrument(QStringLiteral("user:"), fetched));

        // --- ein eigenes `piano` verdraengt das mitgelieferte nicht
        Instrument myPiano = *findInstrument(QStringLiteral("organ"));
        myPiano.title = QStringLiteral("Piano");
        REQUIRE(saveOwn(myPiano, QStringLiteral("piano")));
        REQUIRE(holeInstrument(QStringLiteral("piano"), fetched));
        CHECK(fetched == *findInstrument(QStringLiteral("piano")));
        REQUIRE(holeInstrument(QStringLiteral("user:piano"), fetched));
        CHECK(fetched.layers == findInstrument(QStringLiteral("organ"))->layers);
        CHECK(instruments().size() == 143);  // S302 (31h-1): zwei Glasfluegel; S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S262 (GS-4): classical_guitar_6d; S243 (34k-9): fuenf aus Klasse 2; S192 (34j-8): vier aus Klasse 10; S181 (34i): vier aus Klasse 1;  // die mitgelieferten bleiben, wie sie sind

        // --- die Liste: nach Titel, jedes Mal neu gelesen; was kein Muster nennen kann, fehlt
        {
            QFile foreign(QDir(folder).filePath(QStringLiteral("Von Hand.lvinst")));
            REQUIRE(foreign.open(QIODevice::WriteOnly));
            foreign.write(QJsonDocument(alsJson(bass)).toJson());
        }
        const std::vector<Instrument> own = ownInstruments();
        REQUIRE(own.size() == 2);
        CHECK(own[0].title == QStringLiteral("Mein Bass"));
        CHECK(own[0].name == QStringLiteral("user:mein_bass"));
        CHECK(own[1].name == QStringLiteral("user:piano"));

        // --- im Loop steht der Name, wie er ist; fehlt das Instrument, sagt es der Bericht des Kits
        Loop loop = noteLoop({{0, 4, 40, 1.0}}, QStringLiteral("user:mein_bass"));
        const QJsonObject json = alsJson(loop, tmp.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("user:mein_bass"));
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, tmp.path(), &report));
        CHECK(report.isEmpty());
        CHECK(loaded.pattern[0].instrument == QStringLiteral("user:mein_bass"));

        // --- loeschen
        REQUIRE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), fetched));
        CHECK(ownInstruments().size() == 1);
    }

    TEST_CASE("Loop Instrument: Pan per layer — in the center every value stays and to the side the other one gets softer")
    {
        // Stufe 18 (Entscheid Z3 a, Patrik S119; das Gesetz von Spur und Muster, Rechenkern.cpp):
        // links min(1, 1 - pan), rechts min(1, 1 + pan). Ohne Qt-Anwendung, an einem gerechneten Ton.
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
        CHECK(same);  // in der Mitte sind beide Seiten gleich
        REQUIRE(peak > 0.05f);

        const auto withPan = [&](double pan) {
            Instrument offCenter = center;
            offCenter.layers[0].pan = pan;
            return renderTone(offCenter, 57, 200.0, kRate);
        };
        // jede Seite ist der Ton der Mitte mal ihrem Faktor — nichts anderes
        const auto check = [&](double pan, float left, float right) {
            CAPTURE(pan);
            const Sound offCenter = withPan(pan);
            REQUIRE(offCenter.data.size() == tone.data.size());
            bool fits = true;
            for (std::size_t i = 0; i + 1 < tone.data.size() && fits; i += 2)
                fits = offCenter.data[i] == tone.data[i] * left && offCenter.data[i + 1] == tone.data[i + 1] * right;
            CHECK(fits);
        };
        check(0.0, 1.0f, 1.0f);    // Bit fuer Bit der Ton ohne Pan
        check(-0.5, 1.0f, 0.5f);   // halb links: links voll, rechts halb
        check(0.5, 0.5f, 1.0f);
        check(-1.0, 1.0f, 0.0f);   // ganz links: rechts schweigt
        check(1.0, 0.0f, 1.0f);
        check(-3.0, 1.0f, 0.0f);   // ausserhalb: wie ganz links

        // zwei Schichten, eine links und eine rechts: die Seiten tragen Verschiedenes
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

        // --- die Datei: Fassung 2 mit der Liste `layers`; hin und zurueck
        Instrument two = organ;
        two.title = QStringLiteral("Two");
        two.loudness = 0.8;
        two.layers[0].name = QStringLiteral("Body");
        Layer top = sawtooth.layers[0];
        top.name = QStringLiteral("Shimmer");
        top.loudness = 0.35;
        top.offsetSemitones = 12;
        top.onsetMs = 40.0;
        top.holeDrive().value = 0.5;
        two.layers.push_back(top);
        const QJsonObject json = alsJson(two);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        CHECK(kInstrumentFormatVersion == 25);  // seit S303: `noises` im Block `keyboard` (25, GR2 a, test_LoopGeraeusche.cpp); seit S181: der Umfang in der Tafel des Kerns, kein `range` im Block `keyboard` (24, KL4 a, test_InstrumentModelsKlasse1.cpp); seit S180: die Quellen je Wert ohne Kurve, `coreSources` (23, QM1 a, test_InstrumentQuellen.cpp); seit S177: die Quellen je Kurve, `sources` (22, Stufe 34f-1, WZ1 a); seit S176: der Kern einer Schicht, `core`, `coreParams`, `body` (21, Stufe 34d, IK2-4 a, test_LoopHammerSaite.cpp); seit S159: die Hysterese des Hammers nach Stulov (20, HU3-1 c, test_LoopHammerSaite.cpp); seit S154: der Stoss je Saite der Hammer-Saite (19, Stufe 31d-7 B, US4 a, test_LoopHammerSaite.cpp); seit S153: die zweite Schwingungsebene der Hammer-Saite (18, Stufe 31d-7, P7 a, test_LoopHammerSaite.cpp); seit S150: der Koerper am Resonanzboden (17, Stufe 31c-7, SB1 a, test_LoopHammerSaite.cpp); seit S146: die Hammer-Saite und die Tastatur (16, Stufe 31a, test_LoopHammerSaite.cpp); seit S140: der Vibratohebel am Saitensatz (15, Stufe 28c-2a, test_LoopSaiteSpuren.cpp), Pitch range je Schicht (14, Stufe 28c-1b, test_LoopVibratoPitch.cpp); seit S139: level ueber 1 (13, Stufe 27c); seit S136: Fretless, Slide time, Legato level (12, Stufe 25c); S134: Strum am Instrument und Playing an der Saite (11, Stufe 24a, test_LoopSpielweise.cpp); S132: die Saiten des Instruments (10, Stufe 23a, test_LoopSaiten.cpp); S121: die Schwingung Shape (9, Stufe 19c, test_ShapeTon.cpp); S120: Pan je Schicht und acht Schichten (8, Stufe 18); S118: die Reihe `path` je Schicht (7, test_LoopBausteine.cpp); S116: Art und Resonanz des Filters (6), Rauschen und Pitch sweep (5); S115: Sample als Schicht (test_LoopSample.cpp); S114: Art, Genres, Beschreibung
        CHECK(json.value(QStringLiteral("level")).toDouble() == doctest::Approx(0.8));
        CHECK_FALSE(json.contains(QStringLiteral("waveform")));  // oben stehen nur Titel und Level
        REQUIRE(json.value(QStringLiteral("layers")).toArray().size() == 2);
        const QJsonObject second = json.value(QStringLiteral("layers")).toArray().at(1).toObject();
        CHECK(second.value(QStringLiteral("name")).toString() == QStringLiteral("Shimmer"));
        CHECK(second.value(QStringLiteral("transpose")).toInt() == 12);
        CHECK(second.value(QStringLiteral("startOffset")).toDouble() == doctest::Approx(40.0));
        CHECK_FALSE(second.contains(QStringLiteral("drive")));  // seit Fassung 7 in der Reihe `path`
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

        // --- Fassung 1 ist flach: eine Schicht, `level` ist ihre Lautstaerke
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
        flat.remove(QStringLiteral("version"));  // ohne Nummer: Fassung 1
        REQUIRE(fromJson(flat, old));
        CHECK(old.layers[0].oscillation == Oscillation::Sawtooth);

        // --- Pan je Schicht (Stufe 18, Fassung 8): steht in der Datei; in einer aelteren fehlt
        // es, dann steht die Schicht in der Mitte; ein Wert ausserhalb kommt in seine Grenzen
        CHECK(second.value(QStringLiteral("pan")).toDouble() == 0.0);
        {
            Instrument offCenter = two;
            offCenter.layers[1].pan = -0.4;
            const QJsonObject withPan = alsJson(offCenter);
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
            CHECK(back.layers[1].pan == 1.0);  // ausserhalb: in die Grenzen geholt
        }

        // --- mehr als acht Schichten (bis Stufe 17: vier): die uebrigen bleiben weg; ohne Liste eine mit Grundeinstellung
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

        // --- eine Fassung von morgen liest das Programm nicht — und sagt es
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
        CHECK_FALSE(holeInstrument(tomorrowPath, stays, &tooNew));
        CHECK(tooNew);
        fake::FakeMixEngine engine;
        QStringList report;
        const Sounds muted = loadSounds({toneSound(tomorrowPath, 60, 250), toneSound(tomorrowPath, 62, 250)}, engine, kRate, &report);
        CHECK(muted[0] == nullptr);
        CHECK(report == QStringList{QStringLiteral("Instrument needs a newer LumiViz: ") + QDir::toNativeSeparators(tomorrowPath)});

        // --- der Ton: die Summe der Schichten, jede an ihrer Tonhoehe und ab ihrem Einsatz
        Instrument bottom = organ;  // nur die erste Schicht
        bottom.loudness = 1.0;  // die Summe Bit fuer Bit: ohne Volume des Instruments (Stufe 27c)
        Instrument topOnly = organ;
        topOnly.loudness = 1.0;
        topOnly.layers = {top};
        topOnly.layers[0].onsetMs = 0.0;
        Instrument sum = organ;
        sum.loudness = 1.0;
        sum.layers.push_back(top);
        const Sound a = renderTone(bottom, 57, 500.0, kRate);
        const Sound b = renderTone(topOnly, 57, 460.0, kRate);  // 40 ms spaeter, endet mit der Note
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
        CHECK(std::abs(both.data[both.data.size() - 2]) < 0.002f);  // endet bei null
        // die obere Schicht liegt eine Oktave hoeher: A3 plus 12 ist A4, 100 Abtastwerte je Schwingung
        const int p = period(b, 6000, 4000, 80, 125);
        CHECK(p >= 98);
        CHECK(p <= 103);
        // der Versatz gilt auch fuer die Saite
        Instrument plucked = *findInstrument(QStringLiteral("guitar"));
        plucked.layers[0].offsetSemitones = -12;
        const int pString = period(renderTone(plucked, 69, 500.0, kRate), 2000, 4000, 160, 250);
        CHECK(pString >= 197);
        CHECK(pString <= 204);

        // --- eine stumme Schicht zaehlt nicht; ist keine an, ist der Ton still und so lang wie die Note
        Instrument half = sum;
        half.layers[1].an = false;
        CHECK(renderTone(half, 57, 500.0, kRate).data == a.data);
        half.layers[0].an = false;
        const Sound still = renderTone(half, 57, 500.0, kRate);
        CHECK(still.frames() == 22050);
        CHECK(peak(still.data) == 0.0f);

        // --- Level des ganzen Instruments
        Instrument softer = bottom;
        softer.loudness = 0.5;
        CHECK(peak(renderTone(softer, 57, 500.0, kRate).data) == doctest::Approx(0.5f * peak(a.data)));

        // --- Drive: 0 ist aus (dieselben Werte), mehr formt um und bleibt unter dem alten Betrag
        Instrument sinus;
        sinus.layers[0].hold = 1.0;
        const Sound cleaned = renderTone(sinus, 57, 500.0, kRate);
        Instrument distorted = sinus;
        distorted.layers[0].holeDrive().value = 1.0;
        const Sound hard = renderTone(distorted, 57, 500.0, kRate);
        REQUIRE(hard.data.size() == cleaned.data.size());
        CHECK(hard.data != cleaned.data);
        CHECK(peak(hard.data) <= peak(cleaned.data) + 0.001f);
        // die Flaeche waechst: der Sinus wird zum Rechteck hin gedrueckt
        double areaClean = 0.0;
        double areaHard = 0.0;
        for (std::size_t i = 2 * 4000; i < 2 * 12000; i += 2)
        {
            areaClean += std::abs(cleaned.data[i]);
            areaHard += std::abs(hard.data[i]);
        }
        CHECK(areaHard > 1.3 * areaClean);
        const int pHard = period(hard, 6000, 4000, 160, 250);  // die Tonhoehe bleibt
        CHECK(pHard >= 198);
        CHECK(pHard <= 203);
        // hoechstens `kTonMaxSekunden`, auch mit Einsatz
        Instrument longLength = sum;
        longLength.layers[1].onsetMs = 1000.0;
        CHECK(renderTone(longLength, 60, 60000.0, 8000).frames() == static_cast<std::int64_t>(kToneMaxSeconds * 8000));
    }

    TEST_CASE("Loop Instrument: loadSounds computes the tones — an unknown instrument is in the report")
    {
        const InstrumentApp app;
        fake::FakeMixEngine engine;  // wird fuer Toene nicht gefragt
        // ein eigenes Instrument als Datei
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
        // die eigene Datei klingt wie das Instrument, aus dem sie gespeichert wurde
        CHECK(sounds[4]->data == renderTone(own, 60, 250.0, kRate).data);
        CHECK(sounds[5] == nullptr);
        // einmal je Instrument, nicht je Ton
        CHECK(report == QStringList{QStringLiteral("Instrument not found: tuba"),
                                     QStringLiteral("Instrument not found: ") + QDir::toNativeSeparators(missing)});
        CHECK(soundFile(names[0]).isEmpty());  // ein Ton hat keine Datei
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
            if (m.art != PatternKind::Instrument) continue;
            CAPTURE(m.instrument.toStdString());
            CHECK(findInstrument(m.instrument) != nullptr);
            CHECK_FALSE(m.notes.empty());
            played << m.instrument;
        }
        played.sort();
        // jedes der sieben Instrumente fuer House kommt vor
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
        // Stufe 12b (S113): house_demo mit Effekten an fuenf Clips — durch den
        // Klangerzeuger gerechnet, denn die Effekte sitzen dort (G1 b)
        const InstrumentApp app;
        const QString filePath = repoRoot().filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK(report.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("Effects demo"));
        CHECK(loop.passBars() == 24);
        // dieselbe Basis zweimal im Kanal Drums, nur der zweite Clip mit Hall
        REQUIRE(loop.channels[0].clips.size() == 2u);
        CHECK(loop.channels[0].clips[0].pattern == loop.channels[0].clips[1].pattern);
        CHECK(!loop.channels[0].clips[0].effects.anyOn());
        CHECK(loop.channels[0].clips[1].effects.value<ClipHall>().an);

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
        // die ersten vier Takte spielen nur Clips ohne Effekte: dort aendert sich nichts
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
                if (m.art != PatternKind::Instrument) continue;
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
        // jedes der sechzehn Instrumente aus Schichten kommt in einem der Beispiele vor
        for (const char* name : {"bell", "tine_piano", "brass", "flute", "super_saw", "fifth_pad", "overdrive_guitar",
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
        // neunzehn aus `asset/loop/make_genres.py`; wer eines dazulegt, braucht hier nichts zu aendern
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
                if (m.art != PatternKind::Instrument) continue;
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
        // jedes der neunzehn Instrumente aus `make_genres.py` kommt in einem der Beispiele vor
        for (const char* name : {"trance_lead", "trance_pluck", "rolling_bass", "hoover", "clavinet", "slap_bass",
                                 "clean_guitar", "muted_guitar", "round_bass", "bass_808", "reese_bass", "upright_bass",
                                 "nylon_guitar", "sax", "synth_vibraphone", "steel_drum", "cowbell", "synth_conga", "clave"})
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
            if (m.art != PatternKind::Instrument) continue;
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
        // ohne Gedaechtnis: ein Stueck aus der Mitte ergibt dieselben Werte
        std::vector<float> center(2 * 3000);
        compute(procedure, sounds, 500000, 3000, center.data());
        CHECK(std::equal(center.begin(), center.end(), all.begin() + 2 * 500000));

        // --- Hoerproben auf Wunsch
        const QString folder = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV");
        if (folder.isEmpty())
        {
            MESSAGE("LUMIVIZ_INSTRUMENT_WAV not set — no listening samples");
            return;
        }
        REQUIRE(QDir().mkpath(folder));
        // das Beispiel: zwei Durchlaeufe, damit der Uebergang zu hoeren ist
        std::vector<float> twice(all.size() * 2);
        compute(procedure, sounds, 0, static_cast<int>(2 * procedure.passFrames), twice.data());
        CHECK(writeWav(QDir(folder).filePath(QStringLiteral("instrument_demo.wav")), twice, kRate));
        // je Instrument: eine Tonleiter ueber zwei Oktaven, dann ein Akkord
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

    // Stufe 11e (Skizze gebilligt, Entscheid H1 b, Patrik S116). Ohne Qt-Anwendung. Gemessen wird an einem
    // gehaltenen Sinus: was der Filter von ihm uebrig laesst, ist seine Wirkung bei dieser einen Frequenz.
    TEST_CASE("Loop Instrument 11e: the filter — high-pass; band-pass and resonance; the low-pass without resonance stays as it was")
    {
        const auto sinus = [](double cutoff, FilterArt art, double resonance) {
            Instrument instrument;
            Layer& s = instrument.layers[0];
            s.attackMs = 0.0;
            s.hold = 1.0;
            s.releaseMs = 20.0;
            s.holeFilter().partial = cutoff;
            s.holeFilter().art = art;
            s.holeFilter().resonance = resonance;
            return instrument;
        };
        // der groesste Betrag, nachdem der Filter eingeschwungen ist (ab 200 ms); A3, 220 Hz
        const auto stays = [](const Instrument& instrument) {
            const Sound sound = renderTone(instrument, 57, 500.0, kRate);
            float largest = 0.0f;
            for (std::int64_t t = 8820; t < 22050; ++t) largest = std::max(largest, std::abs(sound.data[static_cast<std::size_t>(2 * t)]));
            return static_cast<double>(largest);
        };
        const double open = stays(sinus(0.0, FilterArt::LowPass, 0.0));
        CHECK(open == doctest::Approx(0.5).epsilon(0.001));
        // Cutoff auf „open": die Art zaehlt nicht — Abtastwert fuer Abtastwert derselbe Ton
        CHECK(renderTone(sinus(0.0, FilterArt::HighPass, 0.7), 57, 300.0, kRate).data ==
              renderTone(sinus(0.0, FilterArt::LowPass, 0.0), 57, 300.0, kRate).data);

        // --- der Tiefpass ohne Resonanz ist der von frueher: zwei Stufen erster Ordnung, an der Grenze die Haelfte
        {
            const Instrument old = sinus(1.0, FilterArt::LowPass, 0.0);
            const Sound sound = renderTone(old, 57, 300.0, kRate);
            // nachgerechnet, wie der Rechenkern es bis Stufe 11d tat
            const double a = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * toneHz(57) / kRate);
            double f1 = 0.0;
            double f2 = 0.0;
            double largestDeviation = 0.0;
            const Sound raw = renderTone(sinus(0.0, FilterArt::LowPass, 0.0), 57, 300.0, kRate);
            for (std::int64_t t = 0; t < 4410; ++t)  // im gehaltenen Teil: die Huellkurve steht auf 1
            {
                const double value = t == 0 ? 0.0 : static_cast<double>(raw.data[static_cast<std::size_t>(2 * t)]) / 0.5;
                f1 += a * (value - f1);
                f2 += a * (f1 - f2);
                if (t > 0) largestDeviation = std::max(largestDeviation, std::abs(f2 * 0.5 - sound.data[static_cast<std::size_t>(2 * t)]));
            }
            CHECK(largestDeviation < 2e-4);  // bis auf die Rundung der Werte auf float
            CHECK(stays(old) < 0.3);
            CHECK(stays(old) > 0.2);
        }

        // --- Hochpass: weit unter der Grenze bleibt fast nichts, weit darueber alles
        CHECK(stays(sinus(8.0, FilterArt::HighPass, 0.0)) < 0.012);   // 220 Hz gegen 1760 Hz: ein Vierundsechzigstel
        CHECK(stays(sinus(8.0, FilterArt::HighPass, 0.0)) > 0.004);
        CHECK(stays(sinus(0.2, FilterArt::HighPass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        // der Tiefpass dagegen laesst denselben Ton unter derselben Grenze durch
        CHECK(stays(sinus(8.0, FilterArt::LowPass, 0.0)) > 0.45);

        // --- Bandpass: an der Grenze voll, daneben weniger — und mit Resonanz wird das Band schmaler
        CHECK(stays(sinus(1.0, FilterArt::Bandpass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        const double wide = stays(sinus(8.0, FilterArt::Bandpass, 0.0));
        const double narrow = stays(sinus(8.0, FilterArt::Bandpass, 1.0));
        CHECK(wide == doctest::Approx(0.5 * 0.177).epsilon(0.08));  // Guete 0,707, ein Achtel der Grenze
        CHECK(narrow < wide / 10.0);
        CHECK(stays(sinus(1.0, FilterArt::Bandpass, 1.0)) == doctest::Approx(0.5).epsilon(0.03));  // die Spitze bleibt

        // --- Resonanz am Tiefpass: an der Grenze betont, darunter leiser gestellt (die Spitze laeuft nicht davon)
        const double emphasized = stays(sinus(1.0, FilterArt::LowPass, 1.0));
        CHECK(emphasized == doctest::Approx(0.5 * 2.83).epsilon(0.05));  // Guete 11,3, um ein Viertel leiser gestellt
        CHECK(stays(sinus(8.0, FilterArt::LowPass, 1.0)) == doctest::Approx(0.5 * 0.25).epsilon(0.05));
        CHECK(stays(sinus(1.0, FilterArt::LowPass, 0.5)) > stays(sinus(1.0, FilterArt::LowPass, 0.25)));
        // ein Hauch Resonanz ist ein anderer Tiefpass als keiner: an der Grenze 0,707 statt der Haelfte
        CHECK(stays(sinus(1.0, FilterArt::LowPass, 0.01)) > stays(sinus(1.0, FilterArt::LowPass, 0.0)) + 0.05);
        // am Hochpass genauso
        CHECK(stays(sinus(1.0, FilterArt::HighPass, 1.0)) == doctest::Approx(0.5 * 2.83).epsilon(0.05));

        // --- Rauschen durch den Hochpass: die Tiefen fehlen — das Vorzeichen wechselt oefter
        {
            Instrument noise = sinus(0.0, FilterArt::LowPass, 0.0);
            noise.layers[0].oscillation = Oscillation::WhiteNoise;
            const auto changes = [](const Sound& sound) {
                int number = 0;
                for (std::int64_t t = 1001; t < 5000; ++t)
                    if (sound.data[static_cast<std::size_t>(2 * (t - 1))] * sound.data[static_cast<std::size_t>(2 * t)] < 0.0f) ++number;
                return number;
            };
            const int white = changes(renderTone(noise, 81, 200.0, kRate));
            noise.layers[0].holeFilter().partial = 8.0;  // A5 mal acht: 7040 Hz
            noise.layers[0].holeFilter().art = FilterArt::HighPass;
            const Sound bright = renderTone(noise, 81, 200.0, kRate);
            CHECK(changes(bright) > white + 300);  // gemessen: 2449 gegen 1953
            noise.layers[0].holeFilter().art = FilterArt::LowPass;
            CHECK(changes(renderTone(noise, 81, 200.0, kRate)) < white - 300);
        }

        // --- die Datei: Art und Resonanz stehen seit Fassung 7 am Filter in der Reihe `path`
        //     (`filterType`, `resonance`), in Fassung 6 flach an der Schicht (`filterType`, `filterResonance`)
        Instrument instrument = sinus(4.6, FilterArt::Bandpass, 0.15);
        instrument.layers.push_back(Layer{});
        instrument.layers[1].holeFilter().art = FilterArt::HighPass;
        const QJsonObject json = alsJson(instrument);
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
        // dieselbe Schicht, wie Fassung 6 sie schrieb: flach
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
        // Werte in ihren Grenzen; eine unbekannte Art ist der Tiefpass
        QJsonObject wild = asSix;
        QJsonObject layer = six;
        layer[QStringLiteral("filterType")] = QStringLiteral("notch");
        layer[QStringLiteral("filterResonance")] = 7.0;
        wild[QStringLiteral("layers")] = QJsonArray{layer};
        REQUIRE(fromJson(wild, loaded));
        CHECK(loaded.layers[0].filter().art == FilterArt::LowPass);
        CHECK(loaded.layers[0].filter().resonance == 1.0);
        // eine Datei der Fassung 5 kennt die Felder nicht: der Tiefpass von frueher
        QJsonObject old = json;
        old[QStringLiteral("version")] = 5;
        QJsonObject without = six;
        without.remove(QStringLiteral("filterType"));
        without.remove(QStringLiteral("filterResonance"));
        old[QStringLiteral("layers")] = QJsonArray{without};
        REQUIRE(fromJson(old, loaded));
        CHECK(loaded.layers[0].filter().art == FilterArt::LowPass);
        CHECK(loaded.layers[0].filter().resonance == 0.0);
        CHECK(loaded.layers[0].filter().partial == doctest::Approx(4.6));

        // --- `LUMIVIZ_11E_WAV=<Ordner>` legt Hoerproben ab: Snare, Clap und Hi-Hat aus Rauschen mit Filter,
        //     ein Bass mit Resonanz und Filter-Huellkurve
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
            const auto withFilter = [](Layer s, FilterArt art, double cutoff, double resonance) {
                s.holeFilter().art = art;
                s.holeFilter().partial = cutoff;
                s.holeFilter().resonance = resonance;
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
            // Snare bei F#3 (185 Hz): zwei Sinus und Rauschen ueber 1800 Hz (mal 9,7)
            Instrument snare;
            snare.layers = {strike(Oscillation::Sinus, 0.6, 180.0), strike(Oscillation::Sinus, 0.35, 110.0),
                               withFilter(strike(Oscillation::WhiteNoise, 0.9, 250.0), FilterArt::HighPass, 9.7, 0.0)};
            snare.layers[1].offsetSemitones = 10;
            // Clap bei C4 (262 Hz): Rauschen um 1200 Hz (mal 4,6), drei kurze Schlaege und der Ausklang
            Instrument clap;
            clap.layers.clear();
            for (const auto& [onset, decay] : {std::pair{0.0, 10.0}, std::pair{10.0, 10.0}, std::pair{20.0, 10.0}, std::pair{30.0, 210.0}})
            {
                Layer s = withFilter(strike(Oscillation::WhiteNoise, 1.0, decay), FilterArt::Bandpass, 4.6, 0.15);
                s.onsetMs = onset;
                clap.layers.push_back(s);
            }
            // Hi-Hat bei C5 (523 Hz): Rauschen ueber 7000 Hz (mal 13,4)
            Instrument has;
            has.layers = {withFilter(strike(Oscillation::WhiteNoise, 1.0, 70.0), FilterArt::HighPass, 13.4, 0.0)};
            Instrument hatOpen = has;
            hatOpen.layers[0].decayMs = 450.0;
            // ein Bass: Saege, Tiefpass mit Resonanz, die Huellkurve oeffnet ihn
            Instrument bass;
            bass.layers = {withFilter(strike(Oscillation::Sawtooth, 0.8, 300.0), FilterArt::LowPass, 2.0, 0.7)};
            bass.layers[0].holeFilter().envelope = 14.0;
            Instrument bassWithout = bass;
            bassWithout.layers[0].holeFilter().resonance = 0.0;
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("snare_zwei_sinus_und_rauschen_hochpass.wav")), fourTimes(snare, 54, 280.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("clap_rauschen_bandpass_vier_schichten.wav")), fourTimes(clap, 60, 330.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("hat_zu_rauschen_hochpass.wav")), fourTimes(has, 72, 90.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("hat_offen_rauschen_hochpass.wav")), fourTimes(hatOpen, 72, 480.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("bass_saege_tiefpass_resonanz_70.wav")), fourTimes(bass, 36, 320.0), kRate));
            CHECK(writeWav(QDir(folder).filePath(QStringLiteral("bass_dasselbe_ohne_resonanz.wav")), fourTimes(bassWithout, 36, 320.0), kRate));
        }
    }

    // Stufe 11d (Skizze gebilligt, Entscheide N1 und N2, Patrik S116). Ohne Qt-Anwendung.
    TEST_CASE("Loop Instrument 11d: white noise — a fixed sequence without pitch; Pitch sweep — the note falls or rises to its tone")
    {
        // so oft wechselt das Vorzeichen zwischen zwei Abtastwerten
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

        // --- Rauschen: bei jeder Note dieselben Werte, beide Seiten gleich, halb ausgesteuert wie jede Schwingung
        Instrument noise = held(Oscillation::WhiteNoise);
        const Sound low = renderTone(noise, 48, 200.0, kRate);
        const Sound high = renderTone(noise, 72, 200.0, kRate);
        REQUIRE(low.frames() == 8820 + 882);
        CHECK(low.data == high.data);                                // keine Tonhoehe
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);  // derselbe Ton, dieselben Werte
        CHECK(peak(low.data) <= 0.5f);
        CHECK(peak(low.data) > 0.49f);
        {
            // das Zaehlwerk des Kits (`rauschen` in asset/loop/kit/make_kit.py), ab der Saat 22222;
            // der erste Abtastwert ist still (die Huellkurve beginnt bei null), der zweite voll
            std::uint32_t sequence = 22222u;
            sequence = sequence * 1664525u + 1013904223u;
            sequence = sequence * 1664525u + 1013904223u;
            const double second = static_cast<double>(sequence >> 8) / 8388608.0 - 1.0;
            CHECK(low.data[0] == 0.0f);
            CHECK(low.data[2] == doctest::Approx(0.5 * second).epsilon(1e-5));
            CHECK(low.data[3] == low.data[2]);
        }
        // weisses Rauschen: das Vorzeichen wechselt bei rund jedem zweiten Abtastwert, der Mittelwert liegt bei null
        const int w = changes(low, 1000, 5000);
        CHECK(w > 1800);
        CHECK(w < 2200);
        double mean = 0.0;
        for (std::int64_t t = 0; t < 8820; ++t) mean += low.data[static_cast<std::size_t>(2 * t)];
        CHECK(std::abs(mean / 8820.0) < 0.01);
        // Transpose bewegt ohne Filter nichts; der Filter folgt der Note — tiefer ist dumpfer und leiser
        noise.layers[0].offsetSemitones = 12;
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);
        noise.layers[0].offsetSemitones = 0;
        noise.layers[0].holeFilter().partial = 4.0;
        const Sound dull = renderTone(noise, 48, 200.0, kRate);
        const Sound bright = renderTone(noise, 72, 200.0, kRate);
        CHECK(dull.data != bright.data);
        CHECK(strength(dull) < strength(bright));
        CHECK(strength(bright) < strength(low));
        CHECK(changes(dull, 1000, 5000) < changes(bright, 1000, 5000));
        // Pitch sweep kennt das Rauschen nicht
        noise.layers[0].holeFilter().partial = 0.0;
        noise.layers[0].pitchStartHt = 24.0;
        CHECK(renderTone(noise, 48, 200.0, kRate).data == low.data);

        // --- Pitch sweep an einem Sinus: A3, 220 Hz — in 20 ms knapp neun Nulldurchgaenge
        Instrument tone = held(Oscillation::Sinus);
        const Sound even = renderTone(tone, 57, 600.0, kRate);
        const int start = 882;  // 20 ms
        CHECK(changes(even, 0, start) >= 8);
        CHECK(changes(even, 0, start) <= 9);
        // eine Oktave darueber beginnen, nach 90 ms angekommen: am Anfang deutlich mehr Durchgaenge
        tone.layers[0].pitchStartHt = 12.0;
        tone.layers[0].pitchTimeMs = 90.0;
        const Sound falls = renderTone(tone, 57, 600.0, kRate);
        REQUIRE(falls.frames() == even.frames());
        CHECK(changes(falls, 0, start) >= 14);
        CHECK(changes(falls, 0, start) <= 16);
        // und nach 400 ms auf dem Ton: in 100 ms 44 Durchgaenge, wie ohne
        CHECK(changes(falls, 17640, 22050) >= 43);
        CHECK(changes(falls, 17640, 22050) <= 45);
        CHECK(changes(even, 17640, 22050) >= 43);
        CHECK(changes(even, 17640, 22050) <= 45);
        CHECK(peak(falls.data) == doctest::Approx(peak(even.data)).epsilon(0.01));  // nicht lauter
        // eine Oktave darunter beginnen: sie steigt — am Anfang weniger Durchgaenge
        tone.layers[0].pitchStartHt = -12.0;
        const Sound rises = renderTone(tone, 57, 600.0, kRate);
        CHECK(changes(rises, 0, start) >= 5);
        CHECK(changes(rises, 0, start) <= 6);
        CHECK(changes(rises, 17640, 22050) >= 43);
        CHECK(changes(rises, 17640, 22050) <= 45);
        // 0 st oder keine Zeit: Abtastwert fuer Abtastwert wie ohne
        tone.layers[0].pitchStartHt = 0.0;
        tone.layers[0].pitchTimeMs = 500.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == even.data);
        tone.layers[0].pitchStartHt = 12.0;
        tone.layers[0].pitchTimeMs = 0.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == even.data);
        // was ueber die Grenzen geht, gilt wie die Grenze
        tone.layers[0].pitchTimeMs = 90.0;
        tone.layers[0].pitchStartHt = kPitchStartMax;
        const Sound atVeryTop = renderTone(tone, 57, 600.0, kRate);
        tone.layers[0].pitchStartHt = 500.0;
        CHECK(renderTone(tone, 57, 600.0, kRate).data == atVeryTop.data);
        // eine Saege mit Pitch sweep bleibt unter der halben Abtastrate: kein Wert ueber dem Pegel
        Instrument sawtooth = held(Oscillation::Sawtooth);
        sawtooth.layers[0].pitchStartHt = 36.0;
        sawtooth.layers[0].pitchTimeMs = 90.0;
        CHECK(peak(renderTone(sawtooth, 72, 300.0, kRate).data) <= 0.5f);
        // die gezupfte Saite kennt ihn nicht
        Instrument stringIndex = held(Oscillation::String);
        const Sound plucked = renderTone(stringIndex, 57, 300.0, kRate);
        stringIndex.layers[0].pitchStartHt = 12.0;
        CHECK(renderTone(stringIndex, 57, 300.0, kRate).data == plucked.data);

        // --- die Datei: Fassung 5 mit `noise`, `pitchStart`, `pitchTime`
        Instrument bothOscillations = held(Oscillation::WhiteNoise);
        bothOscillations.title = QStringLiteral("Zap");
        bothOscillations.layers.push_back(Layer{});
        bothOscillations.layers[1].pitchStartHt = -7.0;
        bothOscillations.layers[1].pitchTimeMs = 250.0;
        const QJsonObject json = alsJson(bothOscillations);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // die Felder gibt es seit Fassung 5
        const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(layers.size() == 2);
        CHECK(layers.at(0).toObject().value(QStringLiteral("waveform")).toString() == QStringLiteral("noise"));
        CHECK(layers.at(1).toObject().value(QStringLiteral("pitchStart")).toDouble() == doctest::Approx(-7.0));
        CHECK(layers.at(1).toObject().value(QStringLiteral("pitchTime")).toDouble() == doctest::Approx(250.0));
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == bothOscillations);
        // Werte in ihren Grenzen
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
        // eine Datei der Fassung 4 kennt die Felder nicht: kein Pitch sweep
        QJsonObject old = json;
        old[QStringLiteral("version")] = 4;
        QJsonObject without = layers.at(1).toObject();
        without.remove(QStringLiteral("pitchStart"));
        without.remove(QStringLiteral("pitchTime"));
        old[QStringLiteral("layers")] = QJsonArray{without};
        REQUIRE(fromJson(old, loaded));
        CHECK(loaded.layers[0].pitchStartHt == 0.0);
        CHECK(loaded.layers[0] == Layer{});

        // --- `LUMIVIZ_11D_WAV=<Ordner>` legt Hoerproben ab: eine Kick und ein Tom aus den neuen Bausteinen
        //     (Werte wie im Rechenversuch zum Kit, Loop_Konzept §4h; Decay des Klicks 10 ms, kuerzer
        //     stellt der Regler nicht), dazu ein steigender Ton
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
                    all.resize(all.size() + static_cast<std::size_t>(2 * kRate / 4), 0.0f);  // eine Viertelsekunde Pause
                }
                return all;
            };
            Instrument kick;
            kick.layers = {strike(Oscillation::Sinus, 1.0, 480.0), strike(Oscillation::WhiteNoise, 0.25, 10.0)};
            kick.layers[0].pitchStartHt = 22.0;
            kick.layers[0].pitchTimeMs = 105.0;
            Instrument kickDrive = kick;
            kickDrive.layers[0].holeDrive().value = 0.19;
            Instrument tomtom;
            tomtom.layers = {strike(Oscillation::Sinus, 1.0, 420.0), strike(Oscillation::WhiteNoise, 0.15, 10.0)};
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

    // Stufe 11f (Entscheid K1 a, Patrik S115): sechs gerechnete Drum-Instrumente neben dem Kit
    // (`asset/loop/make_drums.py`). Gerechnet wie eine Drum-Spur sie spielt: Note C2, Length 250 ms.
    // `LUMIVIZ_11F_WAV=<Ordner>` legt je Instrument einen Schlag ab (`<name>.wav`) — den vergleicht
    // `.claude/handover/hoerproben_11f/vergleich.py` mit dem Klang des Kits.
    TEST_CASE("Loop Instrument 11f: six computed drum instruments — kind Drums; built for the note C2")
    {
        const InstrumentApp app;
        // so oft wechselt das Vorzeichen in der ersten Zehntelsekunde: tief wenig, Rauschen oft
        const auto changes = [](const Sound& sound) {
            int number = 0;
            const std::int64_t to = std::min<std::int64_t>(sound.frames(), kRate / 10);
            for (std::int64_t t = 1; t < to; ++t)
                if ((sound.data[static_cast<std::size_t>(2 * t)] < 0.0f) != (sound.data[static_cast<std::size_t>(2 * (t - 1))] < 0.0f))
                    ++number;
            return number;
        };
        // die Zeit, nach der der Schlag unter ein Zehntel seiner Spitze gefallen ist und dort bleibt
        const auto soundingMs = [](const Sound& sound) {
            const float limit = 0.1f * peak(sound.data);
            std::int64_t last = 0;
            for (std::int64_t t = 0; t < sound.frames(); ++t)
                if (std::abs(sound.data[static_cast<std::size_t>(2 * t)]) > limit) last = t;
            return static_cast<double>(last) * 1000.0 / kRate;
        };
        const int note = 36;  // C2: was eine Drum-Spur einem Instrument der Art Drums vorbelegt
        // `LUMIVIZ_DRUM_KANDIDATEN=<Ordner>`: jede `.lvinst` dort wie eine Drum-Spur rechnen und als
        // `<name>.wav` daneben ablegen — so lassen sich Reihen von Varianten gegen das Kit messen,
        // bevor eine davon nach `asset/loop/instruments` kommt (Stufe 16e)
        if (const QString folder = qEnvironmentVariable("LUMIVIZ_DRUM_KANDIDATEN"); !folder.isEmpty())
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
            CHECK(instrument->art == QStringLiteral("drums"));
            CHECK(instrument->description.contains(QStringLiteral("C2")));
            // nur Bausteine des Creators: keine Aufnahme, keine Saite
            for (const Layer& layer : instrument->layers)
            {
                CHECK(layer.oscillation != Oscillation::Sample);
                CHECK(layer.hold == 0.0);
                CHECK(layer.decayMs >= 10.0);  // kuerzer stellt der Regler nicht
            }
            Sound single = renderTone(*instrument, note, kTrackDurationMs, kRate);
            REQUIRE(single.frames() > 0);
            // etwa gleich laut untereinander (gemessen 0,42 bis 0,58) — leiser als ein Klang des Kits (0,9)
            CHECK(peak(single.data) > 0.35f);
            CHECK(peak(single.data) < 0.7f);
            CHECK(renderTone(*instrument, note, kTrackDurationMs, kRate).data == single.data);  // kein Zufall
            sound[QString::fromLatin1(name)] = std::move(single);
        }
        // tief gegen hoch: Kick und Tom schwingen langsam, die Hi-Hats sind Rauschen ueber 7 kHz
        CHECK(changes(sound[QStringLiteral("drum_kick")]) < 60);
        CHECK(changes(sound[QStringLiteral("drum_tom")]) < 120);
        CHECK(changes(sound[QStringLiteral("drum_kick")]) < changes(sound[QStringLiteral("drum_tom")]));
        CHECK(changes(sound[QStringLiteral("drum_hat_closed")]) > 1200);
        CHECK(changes(sound[QStringLiteral("drum_snare")]) > changes(sound[QStringLiteral("drum_tom")]));
        // kurz gegen lang
        CHECK(soundingMs(sound[QStringLiteral("drum_hat_closed")]) < 80.0);
        CHECK(soundingMs(sound[QStringLiteral("drum_hat_open")]) > 2.5 * soundingMs(sound[QStringLiteral("drum_hat_closed")]));
        CHECK(soundingMs(sound[QStringLiteral("drum_kick")]) > 150.0);
        // der Clap setzt dreimal neu an, bevor er ausklingt: nach 5 ms leiser als nach 12 ms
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
        // eine andere Note verschiebt den Schlag — die Instrumente sind fuer C2 gebaut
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
