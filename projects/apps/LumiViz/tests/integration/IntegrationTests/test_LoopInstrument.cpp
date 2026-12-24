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

using looptest::klaengeOhneEngine;
using looptest::liesWav;
using looptest::repoWurzel;

/// Ein Loop mit einem Instrument-Muster von vier Takten (64 Schritte) in einem Kanal.
Loop notenLoop(std::vector<Note> noten, const QString& instrument = QStringLiteral("organ"))
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("M");
    m.art = PatternKind::Instrument;
    m.instrument = instrument;
    m.notes = std::move(noten);
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

float spitze(const std::vector<float>& daten)
{
    float groesster = 0.0f;
    for (const float wert : daten) groesster = std::max(groesster, std::abs(wert));
    return groesster;
}

/// Die Periode eines Tons in Abtastwerten, aus der Autokorrelation eines
/// Ausschnitts — die Verschiebung mit der groessten Uebereinstimmung.
int periode(const Sound& klang, int ab, int laenge, int von, int bis)
{
    int beste = von;
    double bestWert = -1e30;
    for (int lag = von; lag <= bis; ++lag)
    {
        double summe = 0.0;
        for (int i = 0; i < laenge; ++i)
            summe += static_cast<double>(klang.data[static_cast<std::size_t>(2 * (ab + i))]) *
                     klang.data[static_cast<std::size_t>(2 * (ab + i + lag))];
        if (summe > bestWert)
        {
            bestWert = summe;
            beste = lag;
        }
    }
    return beste;
}

/// Stereo-Werte als WAV mit 16 Bit schreiben (fuer die Hoerproben).
bool schreibeWav(const QString& pfad, const std::vector<float>& daten, int rate)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    const auto bytes = static_cast<std::uint32_t>(daten.size() * 2);
    const auto u32 = [&datei](std::uint32_t wert) { datei.write(reinterpret_cast<const char*>(&wert), 4); };
    const auto u16 = [&datei](std::uint16_t wert) { datei.write(reinterpret_cast<const char*>(&wert), 2); };
    datei.write("RIFF");
    u32(36 + bytes);
    datei.write("WAVEfmt ");
    u32(16);
    u16(1);
    u16(2);
    u32(static_cast<std::uint32_t>(rate));
    u32(static_cast<std::uint32_t>(rate) * 4);
    u16(4);
    u16(16);
    datei.write("data");
    u32(bytes);
    for (const float wert : daten)
    {
        const auto ganz = static_cast<std::int16_t>(std::lround(std::clamp(wert, -1.0f, 1.0f) * 32767.0f));
        datei.write(reinterpret_cast<const char*>(&ganz), 2);
    }
    return true;
}

}  // namespace

TEST_SUITE("LoopInstrument")
{
    TEST_CASE("Loop Instrument: Noten im Modell — richte und die Namen der Toene und die Datei")
    {
        // --- die Namen der Toene
        CHECK(toneSound(QStringLiteral("piano"), 60, 500) == QStringLiteral("inst:piano:60:500"));
        CHECK(isTone(QStringLiteral("inst:piano:60:500")));
        CHECK_FALSE(isTone(QStringLiteral("kit:kick")));
        QString instrument;
        int hoehe = 0;
        int ms = 0;
        REQUIRE(parseTone(QStringLiteral("inst:bass:33:125"), instrument, hoehe, ms));
        CHECK(instrument == QStringLiteral("bass"));
        CHECK(hoehe == 33);
        CHECK(ms == 125);
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:33"), instrument, hoehe, ms));
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:x:125"), instrument, hoehe, ms));
        CHECK_FALSE(parseTone(QStringLiteral("inst:bass:33:0"), instrument, hoehe, ms));
        CHECK_FALSE(parseTone(QStringLiteral("kit:kick"), instrument, hoehe, ms));

        // --- richte: in die Grenzen, sortiert, je Schritt und Tonhoehe eine, nichts ueber das Ende
        Loop loop = notenLoop({{8, 4, 64, 1.0},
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
        const QJsonObject erstes = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
        CHECK(erstes.value(QStringLiteral("kind")).toString() == QStringLiteral("instrument"));
        CHECK(erstes.value(QStringLiteral("instrument")).toString() == QStringLiteral("piano"));
        CHECK(erstes.value(QStringLiteral("notes")).toArray().size() == 5);
        CHECK_FALSE(erstes.contains(QStringLiteral("tracks")));
        const QJsonObject zweites = json.value(QStringLiteral("patterns")).toArray().at(1).toObject();
        CHECK(zweites.value(QStringLiteral("kind")).toString() == QStringLiteral("drumkit"));
        CHECK_FALSE(zweites.contains(QStringLiteral("notes")));

        Loop gelesen;
        QStringList bericht;
        REQUIRE(fromJson(json, gelesen, {}, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(gelesen == loop);

        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("noten.lvloop"));
        REQUIRE(saveLoop(loop, pfad));
        Loop ausDatei;
        REQUIRE(loadLoop(pfad, ausDatei));
        CHECK(ausDatei == loop);
        // je Note eine Zeile
        QFile datei(pfad);
        REQUIRE(datei.open(QIODevice::ReadOnly));
        CHECK(datei.readAll().contains("[0, 4, 60, 0.8]"));
    }

    TEST_CASE("Loop Instrument: neuer Instrument-Clip — und das Raster nimmt die Noten mit")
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
        Loop grob = loop;
        REQUIRE(setGrid(grob, 4, 2));
        const std::vector<Note>& g = grob.pattern[0].notes;
        REQUIRE(g.size() == 3);
        CHECK(g[0] == Note{0, 2, 60, 1.0});
        CHECK(g[1] == Note{3, 1, 62, 1.0});
        CHECK(g[2] == Note{8, 4, 65, 1.0});

        // auf 8 Schritte je Schlag: alles bleibt, die Laengen verdoppeln sich
        Loop fein = loop;
        REQUIRE(setGrid(fein, 4, 8));
        const std::vector<Note>& f = fein.pattern[0].notes;
        REQUIRE(f.size() == 4);
        CHECK(f[1] == Note{12, 4, 62, 1.0});
        CHECK(f[2] == Note{18, 2, 64, 1.0});
        CHECK(f[3] == Note{32, 16, 65, 1.0});

        // 3 Schlaege je Takt: was im vierten Schlag lag, geht; der zweite Takt beginnt bei Schritt 12
        Loop drei = loop;
        m = patternIn(drei, drei.pattern[0].name);
        m->notes.push_back({13, 2, 67, 1.0});  // vierter Schlag des ersten Takts
        drei.sanitize();
        REQUIRE(setGrid(drei, 3, 4));
        const std::vector<Note>& d = drei.pattern[0].notes;
        REQUIRE(d.size() == 4);
        CHECK(d[3] == Note{12, 8, 65, 1.0});
    }

    TEST_CASE("Loop Instrument: der Rechenkern spielt Noten als Stimmen — ein Akkord klingt zusammen")
    {
        // ein Akkord aus drei Toenen auf Schritt 0, ein vierter Ton auf Schritt 8, der erste noch einmal auf 16
        Loop loop = notenLoop({{0, 4, 60, 1.0}, {0, 4, 64, 0.5}, {0, 4, 67, 1.0}, {8, 2, 72, 1.0}, {16, 4, 60, 1.0}});
        loop.pattern[0].loudness = 0.5;
        loop.pattern[0].pan = 0.5;
        const Procedure ablauf = plane(loop, kRate);
        CHECK(ablauf.soundNames.size() == 4);  // 60 kommt zweimal vor, mit derselben Dauer
        REQUIRE(ablauf.voices.size() == 4);
        // die Stimme des Tons 60: zwei Schlaege, 16 Schritte auseinander
        const Voice& erste = ablauf.voices[0];
        CHECK(ablauf.soundNames[erste.sound] == QStringLiteral("inst:organ:60:500"));
        REQUIRE(erste.strikes.size() == 2);
        CHECK(erste.strikes[0].frame == 0);
        CHECK(erste.strikes[1].frame == std::llround(16 * ablauf.stepFrames));
        // Lautstaerke: Note mal Muster mal Loop; Panorama nach rechts nimmt links zurueck
        CHECK(erste.strikes[0].left == doctest::Approx(0.25f));
        CHECK(erste.strikes[0].right == doctest::Approx(0.5f));
        CHECK(ablauf.voices[1].strikes[0].right == doctest::Approx(0.25f));
        CHECK(ablauf.voices[3].strikes[0].frame == std::llround(8 * ablauf.stepFrames));
        CHECK(ablauf.passFrames == std::llround(64 * ablauf.stepFrames));

        // rechne: mit Klaengen aus lauter Einsen addieren sich die drei Toene des Akkords
        Sound eins;
        eins.data.assign(2 * 1000, 1.0f);
        const Sounds klaenge(4, std::make_shared<const Sound>(std::move(eins)));
        std::vector<float> block(2 * 100);
        compute(ablauf, klaenge, 0, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.25f + 0.125f + 0.25f));  // links
        CHECK(block[1] == doctest::Approx(0.5f + 0.25f + 0.5f));     // rechts
        // nach dem Ende der Klaenge ist es still, bis der naechste Ton kommt
        compute(ablauf, klaenge, 2000, 100, block.data());
        CHECK(block[0] == doctest::Approx(0.0f));

        // ein stummes Muster hat keine Stimme, der Durchlauf bleibt gleich lang
        loop.pattern[0].muted = true;
        const Procedure stumm = plane(loop, kRate);
        CHECK(stumm.voices.empty());
        CHECK(stumm.passFrames == ablauf.passFrames);

        // Swing verschiebt den Einsatz auf einem ungeraden Schritt
        Loop geswungen = notenLoop({{1, 1, 60, 1.0}});
        geswungen.swing = 1.0;
        const Procedure s = plane(geswungen, kRate);
        REQUIRE(s.voices.size() == 1);
        CHECK(s.voices[0].strikes[0].frame == std::llround(1.5 * s.stepFrames));
    }

    TEST_CASE("Loop Instrument: die Datei .lvinst — hin und zurueck — und ein Muster nennt sie beim Pfad")
    {
        const InstrumentApp app;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());

        // --- jedes mitgelieferte Instrument uebersteht JSON und Datei
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            Instrument gelesen;
            gelesen.name = instrument.name;
            REQUIRE(fromJson(alsJson(instrument), gelesen));
            CHECK(gelesen == instrument);
        }
        Instrument eigenes = *findInstrument(QStringLiteral("organ"));
        eigenes.title = QStringLiteral("My organ");
        eigenes.layers[0].overtones = {1.0, 0.0, 0.5};
        eigenes.layers[0].releaseMs = 300.0;
        const QString pfad = ordner.filePath(QStringLiteral("my_organ.lvinst"));
        const std::uint64_t fassung = instrumentRevision();
        REQUIRE(saveInstrument(eigenes, pfad));
        CHECK(instrumentRevision() == fassung + 1);  // wer Toene gerechnet hat, sieht: neu rechnen
        Instrument ausDatei;
        REQUIRE(loadInstrument(pfad, ausDatei));
        CHECK(ausDatei.name == pfad);  // eine eigene Datei heisst wie ihr Pfad
        ausDatei.name = eigenes.name;
        CHECK(ausDatei == eigenes);

        // --- Werte ausserhalb kommen in ihre Grenzen; ein fremdes Format ist kein Instrument
        QJsonObject wild = alsJson(eigenes);
        QJsonObject wildeSchicht = wild.value(QStringLiteral("layers")).toArray().at(0).toObject();
        wildeSchicht[QStringLiteral("voices")] = 9;
        wildeSchicht[QStringLiteral("sustain")] = 5.0;
        wildeSchicht[QStringLiteral("waveform")] = QStringLiteral("gibt es nicht");
        wildeSchicht[QStringLiteral("transpose")] = 99;
        wildeSchicht[QStringLiteral("startOffset")] = -5.0;
        // seit Fassung 7 steht Drive in der Reihe `path`
        wildeSchicht[QStringLiteral("path")] =
            QJsonArray{QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 7.0}},
                       QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}}};
        wild[QStringLiteral("layers")] = QJsonArray{wildeSchicht};
        wild[QStringLiteral("level")] = 99.0;  // seit Stufe 27c bis +24 dB (LL6 a)
        Instrument gezaehmt;
        REQUIRE(fromJson(wild, gezaehmt));
        REQUIRE(gezaehmt.layers.size() == 1);
        CHECK(gezaehmt.loudness == doctest::Approx(kInstrumentLoudnessMax));
        CHECK(gezaehmt.layers[0].voices == 3);
        CHECK(gezaehmt.layers[0].hold == doctest::Approx(1.0));
        CHECK(gezaehmt.layers[0].oscillation == Oscillation::Sinus);  // die Vorgabe
        CHECK(gezaehmt.layers[0].offsetSemitones == 24);
        CHECK(gezaehmt.layers[0].onsetMs == doctest::Approx(0.0));
        CHECK(gezaehmt.layers[0].drive().value == doctest::Approx(1.0));
        QJsonObject fremd = alsJson(eigenes);
        fremd[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(fremd, gezaehmt));
        CHECK_FALSE(loadInstrument(ordner.filePath(QStringLiteral("fehlt.lvinst")), gezaehmt));

        // --- holen: ein mitgeliefertes beim Namen, ein eigenes beim Pfad
        CHECK(isInstrumentFile(pfad));
        CHECK_FALSE(isInstrumentFile(QStringLiteral("piano")));
        Instrument geholt;
        REQUIRE(holeInstrument(QStringLiteral("piano"), geholt));
        CHECK(geholt.title == QStringLiteral("Piano"));
        REQUIRE(holeInstrument(pfad, geholt));
        CHECK(geholt.title == QStringLiteral("My organ"));
        CHECK_FALSE(holeInstrument(QStringLiteral("tuba"), geholt));
        CHECK_FALSE(holeInstrument(ordner.filePath(QStringLiteral("fehlt.lvinst")), geholt));

        // --- der Name eines Tons traegt den Pfad, auch mit Doppelpunkt
        const QString ton = toneSound(pfad, 60, 250);
        QString instrument;
        int hoehe = 0;
        int ms = 0;
        REQUIRE(parseTone(ton, instrument, hoehe, ms));
        CHECK(instrument == pfad);
        CHECK(hoehe == 60);
        CHECK(ms == 250);

        // --- im Loop: der Pfad steht relativ zur Datei, wie der eines Samples
        Loop loop = notenLoop({{0, 4, 60, 1.0}}, pfad);
        CHECK(loop.soundNames() == QStringList{toneSound(pfad, 60, 500)});
        const QJsonObject json = alsJson(loop, ordner.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("my_organ.lvinst"));
        Loop gelesen;
        QStringList bericht;
        REQUIRE(fromJson(json, gelesen, ordner.path(), &bericht));
        CHECK(bericht.isEmpty());
        CHECK(QFileInfo(gelesen.pattern[0].instrument) == QFileInfo(pfad));
        // fehlt die Datei, steht es im Bericht
        REQUIRE(QFile::remove(pfad));
        bericht.clear();
        REQUIRE(fromJson(json, gelesen, ordner.path(), &bericht));
        REQUIRE(bericht.size() == 1);
        CHECK(bericht[0].startsWith(QStringLiteral("File not found: ")));
    }

    TEST_CASE("Loop Instrument: Fassung 3 — Art, Genres und Beschreibung; aeltere Dateien lesen sich ohne sie")
    {
        // --- die acht Arten, in der Reihenfolge des Fensters; was es nicht gibt, ist „Unusual"
        const auto& arten = instrumentKinds();
        REQUIRE(arten.size() == 9);  // seit S115 mit „Drums“ (K3 a; test_LoopDrumQuellen.cpp)
        CHECK(QLatin1String(arten.front().key) == QLatin1String("keys"));
        CHECK(QLatin1String(arten.back().key) == QLatin1String("unusual"));
        CHECK(validKind(QStringLiteral("bass")) == QStringLiteral("bass"));
        CHECK(validKind(QStringLiteral("BASS")) == QStringLiteral("bass"));
        CHECK(validKind(QString()) == QStringLiteral("unusual"));
        CHECK(validKind(QStringLiteral("tuba section")) == QStringLiteral("unusual"));
        CHECK(kindTitle(QStringLiteral("pads")) == QStringLiteral("Pads and strings"));
        CHECK(kindTitle(QStringLiteral("gibt es nicht")) == QStringLiteral("Unusual"));

        // --- hin und zurueck
        Instrument eins;
        eins.title = QStringLiteral("My bass");
        eins.art = QStringLiteral("bass");
        eins.genres = {QStringLiteral("Funk"), QStringLiteral("Disco")};
        eins.description = QStringLiteral("A plucked string with a thump.");
        const QJsonObject json = alsJson(eins);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // geschrieben wird die juengste (seit S116: 5)
        CHECK(json.value(QStringLiteral("category")).toString() == QStringLiteral("bass"));
        CHECK(json.value(QStringLiteral("genres")).toArray().size() == 2);
        CHECK(json.value(QStringLiteral("description")).toString() == eins.description);
        Instrument gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == eins);

        // --- die Felder duerfen fehlen; Genres ohne Doppelte und ohne Leeres; eine fremde Art bleibt stehen
        QJsonObject karg = json;
        karg.remove(QStringLiteral("category"));
        karg.remove(QStringLiteral("genres"));
        karg.remove(QStringLiteral("description"));
        REQUIRE(fromJson(karg, gelesen));
        CHECK(gelesen.art.isEmpty());
        CHECK(gelesen.genres.isEmpty());
        CHECK(gelesen.description.isEmpty());
        CHECK(validKind(gelesen.art) == QStringLiteral("unusual"));
        QJsonObject unsauber = json;
        unsauber[QStringLiteral("genres")] =
            QJsonArray{QStringLiteral(" Funk "), QStringLiteral("funk"), QString(), 7, QStringLiteral("House")};
        unsauber[QStringLiteral("category")] = QStringLiteral("tuba section");
        REQUIRE(fromJson(unsauber, gelesen));
        CHECK(gelesen.genres == QStringList{QStringLiteral("Funk"), QStringLiteral("House")});
        CHECK(gelesen.art == QStringLiteral("tuba section"));

        // --- eine Datei der Fassung 2 (ohne die Felder) liest sich wie bisher
        QJsonObject zwei = karg;
        zwei[QStringLiteral("version")] = 2;
        REQUIRE(fromJson(zwei, gelesen));
        CHECK(gelesen.title == QStringLiteral("My bass"));
        CHECK(gelesen.layers == eins.layers);

        // --- jedes mitgelieferte Instrument traegt eine der acht Arten und einen Satz
        const InstrumentApp app;
        int ohneGenre = 0;
        std::map<QString, int> jeArt;
        for (const Instrument& instrument : instruments())
        {
            CAPTURE(instrument.name.toStdString());
            CHECK(validKind(instrument.art) == instrument.art);
            CHECK(instrument.description.size() > 10);
            CHECK(instrument.description.endsWith(QLatin1Char('.')));
            if (instrument.genres.isEmpty()) ++ohneGenre;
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
        CHECK(ohneGenre == 36);  // S302 (31h-1): die Glasfluegel spielt kein Loop; S273 (34m-10): trombone und trumpet spielt brass_demo (Jazz); S244 (34k-10): die fuenf Zupfinstrumente des Kerns spielt plucked_strings_demo (Folk); S192 (34j-9): die vier Zungeninstrumente spielt free_reeds_demo (Folk); S181 (34i): die vier aus Klasse 1 spielt keys_demo (Jazz); seit S124 mit den drei Besen, seit S133 die acht *_old (kein Loop nutzt sie); S179 (34h): die
                                 // fuenf Trommeln ausser timpani und tabla (membrane_demo spielt die beiden als Instrument)
        CHECK(findInstrument(QStringLiteral("slap_bass"))->genres == QStringList{QStringLiteral("Funk")});
        // seit S138 (26h) spielt die Guitar auch in tabs_demo (Blues)
        CHECK(findInstrument(QStringLiteral("guitar"))->genres == QStringList{QStringLiteral("Blues"), QStringLiteral("Folk")});
        CHECK(findInstrument(QStringLiteral("violin"))->genres.isEmpty());
    }

    TEST_CASE("Loop Instrument: eigene im Benutzerordner — user:<name>, ein eigener Raum (P2 a)")
    {
        const InstrumentApp app;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString ordner = QDir(tmp.path()).filePath(QStringLiteral("instruments"));
        setOwnInstrumentFolderForTests(ordner);
        struct Zurueck
        {
            ~Zurueck() { setOwnInstrumentFolderForTests(QString()); }
        } zurueck;

        // --- der Name: klein, a–z, Ziffern, `_`
        CHECK(ownName(QStringLiteral("Mein Bass 2")) == QStringLiteral("mein_bass_2"));
        CHECK(ownName(QStringLiteral("  Glühen -- (warm)  ")) == QStringLiteral("gl_hen_warm"));
        CHECK(ownName(QStringLiteral("../../raus")) == QStringLiteral("raus"));
        CHECK(ownName(QStringLiteral("???")).isEmpty());
        CHECK(isOwnName(QStringLiteral("mein_bass_2")));
        for (const char* nein : {"", "Mein Bass", "a/b", "..", "a..b", "_a", "a_", "a__b", "c:x"})
        {
            CAPTURE(nein);
            CHECK_FALSE(isOwnName(QString::fromLatin1(nein)));
        }
        CHECK(isOwnInstrument(QStringLiteral("user:mein_bass")));
        CHECK_FALSE(isOwnInstrument(QStringLiteral("piano")));
        CHECK_FALSE(isInstrumentFile(QStringLiteral("user:mein_bass")));

        // --- ohne Ordner: leer, kein Fehler
        CHECK(ownInstruments().empty());
        Instrument geholt;
        CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), geholt));

        // --- speichern legt den Ordner an; das Instrument heisst danach user:<name>
        Instrument bass = *findInstrument(QStringLiteral("slap_bass"));
        bass.title = QStringLiteral("Mein Bass");
        bass.genres = {QStringLiteral("Funk")};
        const std::uint64_t vorher = instrumentRevision();
        REQUIRE(saveOwn(bass, QStringLiteral("mein_bass")));
        CHECK(bass.name == QStringLiteral("user:mein_bass"));
        CHECK(QFileInfo::exists(QDir(ordner).filePath(QStringLiteral("mein_bass.lvinst"))));
        CHECK(instrumentRevision() > vorher);  // wer Toene gerechnet hat, rechnet neu
        CHECK_FALSE(saveOwn(bass, QStringLiteral("../raus")));
        CHECK_FALSE(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("raus.lvinst"))));

        REQUIRE(holeInstrument(QStringLiteral("user:mein_bass"), geholt));
        CHECK(geholt == bass);
        // ein Muster kann nichts ausserhalb des Ordners nennen
        CHECK_FALSE(holeInstrument(QStringLiteral("user:../instruments/mein_bass"), geholt));
        CHECK_FALSE(holeInstrument(QStringLiteral("user:"), geholt));

        // --- ein eigenes `piano` verdraengt das mitgelieferte nicht
        Instrument meinPiano = *findInstrument(QStringLiteral("organ"));
        meinPiano.title = QStringLiteral("Piano");
        REQUIRE(saveOwn(meinPiano, QStringLiteral("piano")));
        REQUIRE(holeInstrument(QStringLiteral("piano"), geholt));
        CHECK(geholt == *findInstrument(QStringLiteral("piano")));
        REQUIRE(holeInstrument(QStringLiteral("user:piano"), geholt));
        CHECK(geholt.layers == findInstrument(QStringLiteral("organ"))->layers);
        CHECK(instruments().size() == 143);  // S302 (31h-1): zwei Glasfluegel; S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S262 (GS-4): classical_guitar_6d; S243 (34k-9): fuenf aus Klasse 2; S192 (34j-8): vier aus Klasse 10; S181 (34i): vier aus Klasse 1;  // die mitgelieferten bleiben, wie sie sind

        // --- die Liste: nach Titel, jedes Mal neu gelesen; was kein Muster nennen kann, fehlt
        {
            QFile fremd(QDir(ordner).filePath(QStringLiteral("Von Hand.lvinst")));
            REQUIRE(fremd.open(QIODevice::WriteOnly));
            fremd.write(QJsonDocument(alsJson(bass)).toJson());
        }
        const std::vector<Instrument> eigene = ownInstruments();
        REQUIRE(eigene.size() == 2);
        CHECK(eigene[0].title == QStringLiteral("Mein Bass"));
        CHECK(eigene[0].name == QStringLiteral("user:mein_bass"));
        CHECK(eigene[1].name == QStringLiteral("user:piano"));

        // --- im Loop steht der Name, wie er ist; fehlt das Instrument, sagt es der Bericht des Kits
        Loop loop = notenLoop({{0, 4, 40, 1.0}}, QStringLiteral("user:mein_bass"));
        const QJsonObject json = alsJson(loop, tmp.path());
        CHECK(json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("instrument")).toString() ==
              QStringLiteral("user:mein_bass"));
        Loop gelesen;
        QStringList bericht;
        REQUIRE(fromJson(json, gelesen, tmp.path(), &bericht));
        CHECK(bericht.isEmpty());
        CHECK(gelesen.pattern[0].instrument == QStringLiteral("user:mein_bass"));

        // --- loeschen
        REQUIRE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(deleteOwn(QStringLiteral("mein_bass")));
        CHECK_FALSE(holeInstrument(QStringLiteral("user:mein_bass"), geholt));
        CHECK(ownInstruments().size() == 1);
    }

    TEST_CASE("Loop Instrument: Pan je Schicht — in der Mitte bleibt jeder Wert und zur Seite wird die andere leiser")
    {
        // Stufe 18 (Entscheid Z3 a, Patrik S119; das Gesetz von Spur und Muster, Rechenkern.cpp):
        // links min(1, 1 - pan), rechts min(1, 1 + pan). Ohne Qt-Anwendung, an einem gerechneten Ton.
        Instrument mitte;
        mitte.layers[0].oscillation = Oscillation::Sawtooth;
        mitte.layers[0].voices = 2;
        mitte.layers[0].detuneCent = 7.0;
        const Sound ton = renderTone(mitte, 57, 200.0, kRate);
        REQUIRE(ton.frames() > 1000);
        bool gleich = true;
        float spitze = 0.0f;
        for (std::size_t i = 0; i + 1 < ton.data.size(); i += 2)
        {
            gleich = gleich && ton.data[i] == ton.data[i + 1];
            spitze = std::max(spitze, std::abs(ton.data[i]));
        }
        CHECK(gleich);  // in der Mitte sind beide Seiten gleich
        REQUIRE(spitze > 0.05f);

        const auto mitPan = [&](double pan) {
            Instrument seitlich = mitte;
            seitlich.layers[0].pan = pan;
            return renderTone(seitlich, 57, 200.0, kRate);
        };
        // jede Seite ist der Ton der Mitte mal ihrem Faktor — nichts anderes
        const auto pruefe = [&](double pan, float links, float rechts) {
            CAPTURE(pan);
            const Sound seitlich = mitPan(pan);
            REQUIRE(seitlich.data.size() == ton.data.size());
            bool passt = true;
            for (std::size_t i = 0; i + 1 < ton.data.size() && passt; i += 2)
                passt = seitlich.data[i] == ton.data[i] * links && seitlich.data[i + 1] == ton.data[i + 1] * rechts;
            CHECK(passt);
        };
        pruefe(0.0, 1.0f, 1.0f);    // Bit fuer Bit der Ton ohne Pan
        pruefe(-0.5, 1.0f, 0.5f);   // halb links: links voll, rechts halb
        pruefe(0.5, 0.5f, 1.0f);
        pruefe(-1.0, 1.0f, 0.0f);   // ganz links: rechts schweigt
        pruefe(1.0, 0.0f, 1.0f);
        pruefe(-3.0, 1.0f, 0.0f);   // ausserhalb: wie ganz links

        // zwei Schichten, eine links und eine rechts: die Seiten tragen Verschiedenes
        Instrument breit = mitte;
        breit.layers.push_back(mitte.layers[0]);
        breit.layers[0].pan = -1.0;
        breit.layers[1].pan = 1.0;
        breit.layers[1].offsetSemitones = 7;
        const Sound beide = renderTone(breit, 57, 200.0, kRate);
        Instrument nurOben = mitte;
        nurOben.layers[0].offsetSemitones = 7;
        const Sound oben = renderTone(nurOben, 57, 200.0, kRate);
        REQUIRE(beide.data.size() >= ton.data.size());
        bool linksIstUnten = true;
        bool rechtsIstOben = true;
        for (std::size_t i = 0; i + 1 < ton.data.size() && i + 1 < oben.data.size(); i += 2)
        {
            linksIstUnten = linksIstUnten && beide.data[i] == ton.data[i];
            rechtsIstOben = rechtsIstOben && beide.data[i + 1] == oben.data[i + 1];
        }
        CHECK(linksIstUnten);
        CHECK(rechtsIstOben);
    }

    TEST_CASE("Loop Instrument: Schichten — die Datei der Fassung 2 und der Ton als Summe")
    {
        const InstrumentApp app;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const Instrument orgel = *findInstrument(QStringLiteral("organ"));
        const Instrument saege = *findInstrument(QStringLiteral("lead"));

        // --- die Datei: Fassung 2 mit der Liste `layers`; hin und zurueck
        Instrument zwei = orgel;
        zwei.title = QStringLiteral("Two");
        zwei.loudness = 0.8;
        zwei.layers[0].name = QStringLiteral("Body");
        Layer oben = saege.layers[0];
        oben.name = QStringLiteral("Shimmer");
        oben.loudness = 0.35;
        oben.offsetSemitones = 12;
        oben.onsetMs = 40.0;
        oben.holeDrive().value = 0.5;
        zwei.layers.push_back(oben);
        const QJsonObject json = alsJson(zwei);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        CHECK(kInstrumentFormatVersion == 25);  // seit S303: `noises` im Block `keyboard` (25, GR2 a, test_LoopGeraeusche.cpp); seit S181: der Umfang in der Tafel des Kerns, kein `range` im Block `keyboard` (24, KL4 a, test_InstrumentModelsKlasse1.cpp); seit S180: die Quellen je Wert ohne Kurve, `coreSources` (23, QM1 a, test_InstrumentQuellen.cpp); seit S177: die Quellen je Kurve, `sources` (22, Stufe 34f-1, WZ1 a); seit S176: der Kern einer Schicht, `core`, `coreParams`, `body` (21, Stufe 34d, IK2-4 a, test_LoopHammerSaite.cpp); seit S159: die Hysterese des Hammers nach Stulov (20, HU3-1 c, test_LoopHammerSaite.cpp); seit S154: der Stoss je Saite der Hammer-Saite (19, Stufe 31d-7 B, US4 a, test_LoopHammerSaite.cpp); seit S153: die zweite Schwingungsebene der Hammer-Saite (18, Stufe 31d-7, P7 a, test_LoopHammerSaite.cpp); seit S150: der Koerper am Resonanzboden (17, Stufe 31c-7, SB1 a, test_LoopHammerSaite.cpp); seit S146: die Hammer-Saite und die Tastatur (16, Stufe 31a, test_LoopHammerSaite.cpp); seit S140: der Vibratohebel am Saitensatz (15, Stufe 28c-2a, test_LoopSaiteSpuren.cpp), Pitch range je Schicht (14, Stufe 28c-1b, test_LoopVibratoPitch.cpp); seit S139: level ueber 1 (13, Stufe 27c); seit S136: Fretless, Slide time, Legato level (12, Stufe 25c); S134: Strum am Instrument und Playing an der Saite (11, Stufe 24a, test_LoopSpielweise.cpp); S132: die Saiten des Instruments (10, Stufe 23a, test_LoopSaiten.cpp); S121: die Schwingung Shape (9, Stufe 19c, test_ShapeTon.cpp); S120: Pan je Schicht und acht Schichten (8, Stufe 18); S118: die Reihe `path` je Schicht (7, test_LoopBausteine.cpp); S116: Art und Resonanz des Filters (6), Rauschen und Pitch sweep (5); S115: Sample als Schicht (test_LoopSample.cpp); S114: Art, Genres, Beschreibung
        CHECK(json.value(QStringLiteral("level")).toDouble() == doctest::Approx(0.8));
        CHECK_FALSE(json.contains(QStringLiteral("waveform")));  // oben stehen nur Titel und Level
        REQUIRE(json.value(QStringLiteral("layers")).toArray().size() == 2);
        const QJsonObject zweite = json.value(QStringLiteral("layers")).toArray().at(1).toObject();
        CHECK(zweite.value(QStringLiteral("name")).toString() == QStringLiteral("Shimmer"));
        CHECK(zweite.value(QStringLiteral("transpose")).toInt() == 12);
        CHECK(zweite.value(QStringLiteral("startOffset")).toDouble() == doctest::Approx(40.0));
        CHECK_FALSE(zweite.contains(QStringLiteral("drive")));  // seit Fassung 7 in der Reihe `path`
        const QJsonArray weg = zweite.value(QStringLiteral("path")).toArray();
        const auto istDrive = [](const QJsonValue& baustein) {
            return baustein.toObject().value(QStringLiteral("type")).toString() == QStringLiteral("drive") &&
                   baustein.toObject().value(QStringLiteral("amount")).toDouble() == doctest::Approx(0.5);
        };
        CHECK(std::count_if(weg.begin(), weg.end(), istDrive) == 1);
        CHECK(zweite.value(QStringLiteral("on")).toBool());
        Instrument gelesen;
        gelesen.name = zwei.name;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == zwei);
        const QString pfad = ordner.filePath(QStringLiteral("two.lvinst"));
        REQUIRE(saveInstrument(zwei, pfad));
        Instrument ausDatei;
        REQUIRE(loadInstrument(pfad, ausDatei));
        ausDatei.name = zwei.name;
        CHECK(ausDatei == zwei);

        // --- Fassung 1 ist flach: eine Schicht, `level` ist ihre Lautstaerke
        QJsonObject flach;
        flach[QStringLiteral("format")] = QStringLiteral("lumiviz-instrument");
        flach[QStringLiteral("version")] = 1;
        flach[QStringLiteral("title")] = QStringLiteral("Flat");
        flach[QStringLiteral("waveform")] = QStringLiteral("saw");
        flach[QStringLiteral("voices")] = 2;
        flach[QStringLiteral("level")] = 0.6;
        Instrument alt;
        REQUIRE(fromJson(flach, alt));
        REQUIRE(alt.layers.size() == 1);
        CHECK(alt.loudness == 1.0);
        CHECK(alt.layers[0].loudness == doctest::Approx(0.6));
        CHECK(alt.layers[0].oscillation == Oscillation::Sawtooth);
        CHECK(alt.layers[0].voices == 2);
        CHECK(alt.layers[0].offsetSemitones == 0);
        CHECK(alt.layers[0].drive().value == 0.0);
        flach.remove(QStringLiteral("version"));  // ohne Nummer: Fassung 1
        REQUIRE(fromJson(flach, alt));
        CHECK(alt.layers[0].oscillation == Oscillation::Sawtooth);

        // --- Pan je Schicht (Stufe 18, Fassung 8): steht in der Datei; in einer aelteren fehlt
        // es, dann steht die Schicht in der Mitte; ein Wert ausserhalb kommt in seine Grenzen
        CHECK(zweite.value(QStringLiteral("pan")).toDouble() == 0.0);
        {
            Instrument seitlich = zwei;
            seitlich.layers[1].pan = -0.4;
            const QJsonObject mitPan = alsJson(seitlich);
            CHECK(mitPan.value(QStringLiteral("layers")).toArray().at(1).toObject().value(QStringLiteral("pan")).toDouble() ==
                  doctest::Approx(-0.4));
            Instrument zurueck;
            zurueck.name = seitlich.name;
            REQUIRE(fromJson(mitPan, zurueck));
            CHECK(zurueck == seitlich);
            QJsonObject alteDatei = mitPan;
            alteDatei[QStringLiteral("version")] = 7;
            QJsonArray ohnePan;
            for (const QJsonValue& schicht : mitPan.value(QStringLiteral("layers")).toArray())
            {
                QJsonObject eintrag = schicht.toObject();
                eintrag.remove(QStringLiteral("pan"));
                ohnePan.append(eintrag);
            }
            alteDatei[QStringLiteral("layers")] = ohnePan;
            REQUIRE(fromJson(alteDatei, zurueck));
            CHECK(zurueck.layers[1].pan == 0.0);
            QJsonObject wild = mitPan;
            QJsonArray zuWeit = mitPan.value(QStringLiteral("layers")).toArray();
            QJsonObject eintrag = zuWeit.at(1).toObject();
            eintrag[QStringLiteral("pan")] = 7.0;
            zuWeit[1] = eintrag;
            wild[QStringLiteral("layers")] = zuWeit;
            REQUIRE(fromJson(wild, zurueck));
            CHECK(zurueck.layers[1].pan == 1.0);  // ausserhalb: in die Grenzen geholt
        }

        // --- mehr als acht Schichten (bis Stufe 17: vier): die uebrigen bleiben weg; ohne Liste eine mit Grundeinstellung
        CHECK(kLayersMax == 8);
        QJsonObject viele = json;
        QJsonArray zehn;
        for (int i = 0; i < 10; ++i) zehn.append(zweite);
        viele[QStringLiteral("layers")] = zehn;
        Instrument gekuerzt;
        REQUIRE(fromJson(viele, gekuerzt));
        CHECK(gekuerzt.layers.size() == static_cast<std::size_t>(kLayersMax));
        viele.remove(QStringLiteral("layers"));
        REQUIRE(fromJson(viele, gekuerzt));
        REQUIRE(gekuerzt.layers.size() == 1);
        CHECK(gekuerzt.layers[0] == Layer{});

        // --- eine Fassung von morgen liest das Programm nicht — und sagt es
        QJsonObject morgen = json;
        morgen[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        bool zuNeu = false;
        Instrument bleibt = orgel;
        CHECK_FALSE(fromJson(morgen, bleibt, &zuNeu));
        CHECK(zuNeu);
        CHECK(bleibt == orgel);
        QJsonObject fremd = json;
        fremd[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(fremd, bleibt, &zuNeu));
        CHECK_FALSE(zuNeu);
        const QString pfadMorgen = ordner.filePath(QStringLiteral("morgen.lvinst"));
        {
            QFile datei(pfadMorgen);
            REQUIRE(datei.open(QIODevice::WriteOnly));
            datei.write(QJsonDocument(morgen).toJson());
        }
        CHECK_FALSE(holeInstrument(pfadMorgen, bleibt, &zuNeu));
        CHECK(zuNeu);
        papp::PappMischEngine engine;
        QStringList bericht;
        const Sounds stumm = loadSounds({toneSound(pfadMorgen, 60, 250), toneSound(pfadMorgen, 62, 250)}, engine, kRate, &bericht);
        CHECK(stumm[0] == nullptr);
        CHECK(bericht == QStringList{QStringLiteral("Instrument needs a newer LumiViz: ") + QDir::toNativeSeparators(pfadMorgen)});

        // --- der Ton: die Summe der Schichten, jede an ihrer Tonhoehe und ab ihrem Einsatz
        Instrument unten = orgel;  // nur die erste Schicht
        unten.loudness = 1.0;  // die Summe Bit fuer Bit: ohne Volume des Instruments (Stufe 27c)
        Instrument nurOben = orgel;
        nurOben.loudness = 1.0;
        nurOben.layers = {oben};
        nurOben.layers[0].onsetMs = 0.0;
        Instrument summe = orgel;
        summe.loudness = 1.0;
        summe.layers.push_back(oben);
        const Sound a = renderTone(unten, 57, 500.0, kRate);
        const Sound b = renderTone(nurOben, 57, 460.0, kRate);  // 40 ms spaeter, endet mit der Note
        const Sound beide = renderTone(summe, 57, 500.0, kRate);
        const auto versatz = static_cast<std::size_t>(2 * std::llround(40.0 * kRate / 1000.0));
        REQUIRE(beide.data.size() == std::max(a.data.size(), versatz + b.data.size()));
        bool gleich = true;
        for (std::size_t i = 0; i < beide.data.size(); ++i)
        {
            float soll = i < a.data.size() ? a.data[i] : 0.0f;
            if (i >= versatz && i - versatz < b.data.size()) soll += b.data[i - versatz];
            if (beide.data[i] != soll) gleich = false;
        }
        CHECK(gleich);
        CHECK(std::abs(beide.data[beide.data.size() - 2]) < 0.002f);  // endet bei null
        // die obere Schicht liegt eine Oktave hoeher: A3 plus 12 ist A4, 100 Abtastwerte je Schwingung
        const int p = periode(b, 6000, 4000, 80, 125);
        CHECK(p >= 98);
        CHECK(p <= 103);
        // der Versatz gilt auch fuer die Saite
        Instrument gezupft = *findInstrument(QStringLiteral("guitar"));
        gezupft.layers[0].offsetSemitones = -12;
        const int pSaite = periode(renderTone(gezupft, 69, 500.0, kRate), 2000, 4000, 160, 250);
        CHECK(pSaite >= 197);
        CHECK(pSaite <= 204);

        // --- eine stumme Schicht zaehlt nicht; ist keine an, ist der Ton still und so lang wie die Note
        Instrument halb = summe;
        halb.layers[1].an = false;
        CHECK(renderTone(halb, 57, 500.0, kRate).data == a.data);
        halb.layers[0].an = false;
        const Sound still = renderTone(halb, 57, 500.0, kRate);
        CHECK(still.frames() == 22050);
        CHECK(spitze(still.data) == 0.0f);

        // --- Level des ganzen Instruments
        Instrument leiser = unten;
        leiser.loudness = 0.5;
        CHECK(spitze(renderTone(leiser, 57, 500.0, kRate).data) == doctest::Approx(0.5f * spitze(a.data)));

        // --- Drive: 0 ist aus (dieselben Werte), mehr formt um und bleibt unter dem alten Betrag
        Instrument sinus;
        sinus.layers[0].hold = 1.0;
        const Sound rein = renderTone(sinus, 57, 500.0, kRate);
        Instrument verzerrt = sinus;
        verzerrt.layers[0].holeDrive().value = 1.0;
        const Sound hart = renderTone(verzerrt, 57, 500.0, kRate);
        REQUIRE(hart.data.size() == rein.data.size());
        CHECK(hart.data != rein.data);
        CHECK(spitze(hart.data) <= spitze(rein.data) + 0.001f);
        // die Flaeche waechst: der Sinus wird zum Rechteck hin gedrueckt
        double flaecheRein = 0.0;
        double flaecheHart = 0.0;
        for (std::size_t i = 2 * 4000; i < 2 * 12000; i += 2)
        {
            flaecheRein += std::abs(rein.data[i]);
            flaecheHart += std::abs(hart.data[i]);
        }
        CHECK(flaecheHart > 1.3 * flaecheRein);
        const int pHart = periode(hart, 6000, 4000, 160, 250);  // die Tonhoehe bleibt
        CHECK(pHart >= 198);
        CHECK(pHart <= 203);
        // hoechstens `kTonMaxSekunden`, auch mit Einsatz
        Instrument lang = summe;
        lang.layers[1].onsetMs = 1000.0;
        CHECK(renderTone(lang, 60, 60000.0, 8000).frames() == static_cast<std::int64_t>(kToneMaxSeconds * 8000));
    }

    TEST_CASE("Loop Instrument: ladeKlaenge rechnet die Toene — ein unbekanntes Instrument steht im Bericht")
    {
        const InstrumentApp app;
        papp::PappMischEngine engine;  // wird fuer Toene nicht gefragt
        // ein eigenes Instrument als Datei
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString pfad = ordner.filePath(QStringLiteral("eigen.lvinst"));
        Instrument eigenes = *findInstrument(QStringLiteral("lead"));
        REQUIRE(saveInstrument(eigenes, pfad));
        const QString fehlt = ordner.filePath(QStringLiteral("fehlt.lvinst"));

        QStringList bericht;
        const QStringList namen = {QStringLiteral("inst:piano:60:250"), QStringLiteral("inst:tuba:60:250"),
                                   QStringLiteral("inst:guitar:45:500"), QStringLiteral("inst:tuba:62:250"),
                                   toneSound(pfad, 60, 250), toneSound(fehlt, 60, 250)};
        const Sounds klaenge = loadSounds(namen, engine, kRate, &bericht);
        REQUIRE(klaenge.size() == 6);
        REQUIRE(klaenge[0] != nullptr);
        REQUIRE(klaenge[2] != nullptr);
        REQUIRE(klaenge[4] != nullptr);
        CHECK(klaenge[0]->frames() > 11025);
        CHECK(klaenge[1] == nullptr);
        CHECK(klaenge[2]->frames() > 22050);
        // die eigene Datei klingt wie das Instrument, aus dem sie gespeichert wurde
        CHECK(klaenge[4]->data == renderTone(eigenes, 60, 250.0, kRate).data);
        CHECK(klaenge[5] == nullptr);
        // einmal je Instrument, nicht je Ton
        CHECK(bericht == QStringList{QStringLiteral("Instrument not found: tuba"),
                                     QStringLiteral("Instrument not found: ") + QDir::toNativeSeparators(fehlt)});
        CHECK(soundFile(namen[0]).isEmpty());  // ein Ton hat keine Datei
    }

    TEST_CASE("Loop Instrument: das Beispiel house_demo laedt ohne Bericht und bleibt unter 1")
    {
        const InstrumentApp app;
        const QString pfad = repoWurzel().filePath(QStringLiteral("asset/loop/house_demo.lvloop"));
        Loop loop;
        QStringList bericht;
        REQUIRE(loadLoop(pfad, loop, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("House demo"));
        CHECK(loop.bpm == doctest::Approx(124.0));
        CHECK(loop.passBars() == 24);
        QStringList gespielt;
        for (const Pattern& m : loop.pattern)
        {
            if (m.art != PatternKind::Instrument) continue;
            CAPTURE(m.instrument.toStdString());
            CHECK(findInstrument(m.instrument) != nullptr);
            CHECK_FALSE(m.notes.empty());
            gespielt << m.instrument;
        }
        gespielt.sort();
        // jedes der sieben Instrumente fuer House kommt vor
        CHECK(gespielt == QStringList{QStringLiteral("acid_bass"), QStringLiteral("chord_stab"),
                                      QStringLiteral("house_organ"), QStringLiteral("house_piano"),
                                      QStringLiteral("pluck"), QStringLiteral("sub_bass"), QStringLiteral("warm_pad")});

        const Procedure ablauf = plane(loop, kRate);
        const Sounds klaenge = klaengeOhneEngine(ablauf);
        for (std::size_t i = 0; i < klaenge.size(); ++i)
        {
            CAPTURE(ablauf.soundNames[static_cast<qsizetype>(i)].toStdString());
            CHECK((klaenge[i] != nullptr && klaenge[i]->frames() > 0));
        }
        std::vector<float> alles(static_cast<std::size_t>(ablauf.passFrames) * 2);
        compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), alles.data());
        const float groesster = spitze(alles);
        MESSAGE("house_demo.lvloop: " << ablauf.soundNames.size() << " Klaenge, ein Durchlauf " << ablauf.passFrames
                                      << " Abtastwerte, groesster Betrag " << std::to_string(groesster));
        CHECK(groesster > 0.2f);
        CHECK(groesster < 1.0f);
        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !ordner.isEmpty())
        {
            REQUIRE(QDir().mkpath(ordner));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("house_demo.wav")), alles, kRate));
        }
    }

    TEST_CASE("Loop Instrument: das Beispiel effects_demo spielt fuenf Clips mit Effekten und bleibt unter 1")
    {
        // Stufe 12b (S113): house_demo mit Effekten an fuenf Clips — durch den
        // Klangerzeuger gerechnet, denn die Effekte sitzen dort (G1 b)
        const InstrumentApp app;
        const QString pfad = repoWurzel().filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        Loop loop;
        QStringList bericht;
        REQUIRE(loadLoop(pfad, loop, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("Effects demo"));
        CHECK(loop.passBars() == 24);
        // dieselbe Basis zweimal im Kanal Drums, nur der zweite Clip mit Hall
        REQUIRE(loop.channels[0].clips.size() == 2u);
        CHECK(loop.channels[0].clips[0].pattern == loop.channels[0].clips[1].pattern);
        CHECK(!loop.channels[0].clips[0].effects.anyOn());
        CHECK(loop.channels[0].clips[1].effects.value<ClipHall>().an);

        const Procedure ablauf = plane(loop, kRate);
        CHECK(ablauf.buses.size() == 5u);
        const auto klaenge = std::make_shared<const Sounds>(klaengeOhneEngine(ablauf));
        const int frames = static_cast<int>(ablauf.passFrames);
        std::vector<float> trocken(static_cast<std::size_t>(frames) * 2);
        compute(ablauf, *klaenge, 0, frames, trocken.data());

        SoundGenerator erzeuger;
        erzeuger.setProgram(buildProgram(loop, kRate, klaenge));
        std::vector<float> alles(static_cast<std::size_t>(frames) * 2);
        for (int stelle = 0; stelle < frames; stelle += 441)
            erzeuger.render(alles.data() + 2 * static_cast<std::ptrdiff_t>(stelle), std::min(441, frames - stelle));
        const float groesster = spitze(alles);
        MESSAGE("effects_demo.lvloop: fuenf Clips mit Effekten, ein Durchlauf " << frames << " Abtastwerte, groesster Betrag "
                                                                               << std::to_string(groesster) << " (ohne Effekte "
                                                                               << std::to_string(spitze(trocken)) << ")");
        CHECK(groesster > 0.2f);
        CHECK(groesster < 1.0f);
        CHECK(alles != trocken);
        // die ersten vier Takte spielen nur Clips ohne Effekte: dort aendert sich nichts
        const auto vierTakte = static_cast<std::ptrdiff_t>(2 * std::llround(4 * 16 * ablauf.stepFrames));
        CHECK(std::equal(alles.begin(), alles.begin() + vierTakte, trocken.begin()));
        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !ordner.isEmpty())
        {
            REQUIRE(QDir().mkpath(ordner));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("effects_demo.wav")), alles, kRate));
        }
    }

    TEST_CASE("Loop Instrument: die fuenf Beispiele aus S111 laden ohne Bericht und bleiben unter 1")
    {
        const InstrumentApp app;
        QStringList gespielt;
        for (const char* name : {"bells_demo", "synthwave_demo", "rock_demo", "strange_demo", "ambient_demo"})
        {
            CAPTURE(name);
            const QString pfad = repoWurzel().filePath(QStringLiteral("asset/loop/%1.lvloop").arg(QLatin1String(name)));
            Loop loop;
            QStringList bericht;
            REQUIRE(loadLoop(pfad, loop, &bericht));
            CHECK(bericht.isEmpty());
            CHECK_FALSE(loop.tags.title.isEmpty());
            CHECK(loop.passBars() == 16);
            for (const Pattern& m : loop.pattern)
            {
                if (m.art != PatternKind::Instrument) continue;
                CAPTURE(m.instrument.toStdString());
                CHECK(findInstrument(m.instrument) != nullptr);
                CHECK_FALSE(m.notes.empty());
                gespielt << m.instrument;
            }
            const Procedure ablauf = plane(loop, kRate);
            const Sounds klaenge = klaengeOhneEngine(ablauf);
            for (std::size_t i = 0; i < klaenge.size(); ++i)
            {
                CAPTURE(ablauf.soundNames[static_cast<qsizetype>(i)].toStdString());
                CHECK((klaenge[i] != nullptr && klaenge[i]->frames() > 0));
            }
            std::vector<float> alles(static_cast<std::size_t>(ablauf.passFrames) * 2);
            compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), alles.data());
            const float groesster = spitze(alles);
            MESSAGE(std::string(name) << ".lvloop: " << ablauf.soundNames.size() << " Klaenge, ein Durchlauf " << ablauf.passFrames
                         << " Abtastwerte, groesster Betrag " << std::to_string(groesster));
            CHECK(groesster > 0.2f);
            CHECK(groesster < 1.0f);
            if (const QString ordner = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !ordner.isEmpty())
            {
                REQUIRE(QDir().mkpath(ordner));
                CHECK(schreibeWav(QDir(ordner).filePath(QLatin1String(name) + QStringLiteral(".wav")), alles, kRate));
            }
        }
        // jedes der sechzehn Instrumente aus Schichten kommt in einem der Beispiele vor
        for (const char* name : {"bell", "tine_piano", "brass", "flute", "super_saw", "fifth_pad", "overdrive_guitar",
                                 "synth_kalimba", "synth_marimba", "cascade", "siren", "alien_choir", "broken_radio", "ghost",
                                 "growl_bass", "reverse_swell"})
        {
            CAPTURE(name);
            CHECK(gespielt.contains(QLatin1String(name)));
        }
    }

    TEST_CASE("Loop Instrument: die Genre-Beispiele unter asset/loop/genres laden ohne Bericht und bleiben unter 1")
    {
        const InstrumentApp app;
        const QDir ordner(repoWurzel().filePath(QStringLiteral("asset/loop/genres")));
        const QStringList dateien = ordner.entryList({QStringLiteral("*.lvloop")}, QDir::Files, QDir::Name);
        // neunzehn aus `asset/loop/make_genres.py`; wer eines dazulegt, braucht hier nichts zu aendern
        CHECK(dateien.size() >= 19);
        QStringList gespielt;
        for (const QString& datei : dateien)
        {
            CAPTURE(datei.toStdString());
            Loop loop;
            QStringList bericht;
            REQUIRE(loadLoop(ordner.filePath(datei), loop, &bericht));
            CHECK(bericht.isEmpty());
            CHECK_FALSE(loop.tags.title.isEmpty());
            CHECK_FALSE(loop.tags.genre.isEmpty());
            CHECK(loop.passBars() >= 12);
            for (const Pattern& m : loop.pattern)
            {
                if (m.art != PatternKind::Instrument) continue;
                CAPTURE(m.instrument.toStdString());
                CHECK(findInstrument(m.instrument) != nullptr);
                CHECK_FALSE(m.notes.empty());
                gespielt << m.instrument;
            }
            const Procedure ablauf = plane(loop, kRate);
            const Sounds klaenge = klaengeOhneEngine(ablauf);
            for (std::size_t i = 0; i < klaenge.size(); ++i)
            {
                CAPTURE(ablauf.soundNames[static_cast<qsizetype>(i)].toStdString());
                CHECK((klaenge[i] != nullptr && klaenge[i]->frames() > 0));
            }
            std::vector<float> alles(static_cast<std::size_t>(ablauf.passFrames) * 2);
            compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), alles.data());
            const float groesster = spitze(alles);
            MESSAGE(datei.toStdString() << ": " << loop.bpm << " BPM, " << loop.passBars() << " Takte, "
                                        << ablauf.soundNames.size() << " Klaenge, groesster Betrag "
                                        << std::to_string(groesster));
            CHECK(groesster > 0.3f);
            CHECK(groesster < 0.9f);
            if (const QString ziel = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV"); !ziel.isEmpty())
            {
                REQUIRE(QDir().mkpath(ziel + QStringLiteral("/genres")));
                CHECK(schreibeWav(QDir(ziel + QStringLiteral("/genres")).filePath(QFileInfo(datei).completeBaseName() + QStringLiteral(".wav")),
                                  alles, kRate));
            }
        }
        // jedes der neunzehn Instrumente aus `make_genres.py` kommt in einem der Beispiele vor
        for (const char* name : {"trance_lead", "trance_pluck", "rolling_bass", "hoover", "clavinet", "slap_bass",
                                 "clean_guitar", "muted_guitar", "round_bass", "bass_808", "reese_bass", "upright_bass",
                                 "nylon_guitar", "sax", "synth_vibraphone", "steel_drum", "cowbell", "synth_conga", "clave"})
        {
            CAPTURE(name);
            CHECK(gespielt.contains(QLatin1String(name)));
        }
    }

    TEST_CASE("Loop Instrument: das Beispiel instrument_demo laedt ohne Bericht und bleibt unter 1")
    {
        const InstrumentApp app;
        const QString pfad = repoWurzel().filePath(QStringLiteral("asset/loop/instrument_demo.lvloop"));
        Loop loop;
        QStringList bericht;
        REQUIRE(loadLoop(pfad, loop, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(loop.tags.title == QStringLiteral("Instrument demo"));
        CHECK(loop.passBars() == 16);
        int instrumentMuster = 0;
        for (const Pattern& m : loop.pattern)
        {
            if (m.art != PatternKind::Instrument) continue;
            ++instrumentMuster;
            CHECK(findInstrument(m.instrument) != nullptr);
            CHECK_FALSE(m.notes.empty());
        }
        CHECK(instrumentMuster == 5);

        const Procedure ablauf = plane(loop, kRate);
        const Sounds klaenge = klaengeOhneEngine(ablauf);
        for (std::size_t i = 0; i < klaenge.size(); ++i)
        {
            CAPTURE(ablauf.soundNames[static_cast<qsizetype>(i)].toStdString());
            CHECK((klaenge[i] != nullptr && klaenge[i]->frames() > 0));
        }
        std::vector<float> alles(static_cast<std::size_t>(ablauf.passFrames) * 2);
        compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), alles.data());
        const float groesster = spitze(alles);
        MESSAGE("instrument_demo.lvloop: " << ablauf.soundNames.size() << " Klaenge, ein Durchlauf "
                                           << ablauf.passFrames << " Abtastwerte, groesster Betrag "
                                           << std::to_string(groesster));
        CHECK(groesster > 0.2f);
        CHECK(groesster < 1.0f);
        // ohne Gedaechtnis: ein Stueck aus der Mitte ergibt dieselben Werte
        std::vector<float> mitte(2 * 3000);
        compute(ablauf, klaenge, 500000, 3000, mitte.data());
        CHECK(std::equal(mitte.begin(), mitte.end(), alles.begin() + 2 * 500000));

        // --- Hoerproben auf Wunsch
        const QString ordner = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_WAV");
        if (ordner.isEmpty())
        {
            MESSAGE("LUMIVIZ_INSTRUMENT_WAV nicht gesetzt — keine Hoerproben");
            return;
        }
        REQUIRE(QDir().mkpath(ordner));
        // das Beispiel: zwei Durchlaeufe, damit der Uebergang zu hoeren ist
        std::vector<float> zweimal(alles.size() * 2);
        compute(ablauf, klaenge, 0, static_cast<int>(2 * ablauf.passFrames), zweimal.data());
        CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("instrument_demo.wav")), zweimal, kRate));
        // je Instrument: eine Tonleiter ueber zwei Oktaven, dann ein Akkord
        for (const Instrument& instrument : instruments())
        {
            const int grund = instrument.name.contains(QStringLiteral("bass")) ? 36 : 60;
            std::vector<Note> noten;
            const int stufen[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24};
            int schritt = 0;
            for (const int stufe : stufen)
            {
                noten.push_back({schritt, 2, grund + stufe, 0.9});
                schritt += 2;
            }
            schritt += 2;
            for (const int stufe : {0, 4, 7, 12}) noten.push_back({schritt, 16, grund + stufe, 0.7});
            Loop probe = notenLoop(noten, instrument.name);
            probe.loudness = 0.6;
            const Procedure a = plane(probe, kRate);
            const Sounds k = klaengeOhneEngine(a);
            std::vector<float> werte(static_cast<std::size_t>(a.passFrames) * 2);
            compute(a, k, 0, static_cast<int>(a.passFrames), werte.data());
            MESSAGE(instrument.title.toStdString() << ": Hoerprobe, groesster Betrag " << std::to_string(spitze(werte)));
            CHECK(schreibeWav(QDir(ordner).filePath(instrument.name + QStringLiteral(".wav")), werte, kRate));
        }
    }

    // Stufe 11e (Skizze gebilligt, Entscheid H1 b, Patrik S116). Ohne Qt-Anwendung. Gemessen wird an einem
    // gehaltenen Sinus: was der Filter von ihm uebrig laesst, ist seine Wirkung bei dieser einen Frequenz.
    TEST_CASE("Loop Instrument 11e: der Filter — Hochpass, Bandpass und Resonanz; der Tiefpass ohne Resonanz bleibt, wie er war")
    {
        const auto sinus = [](double cutoff, FilterArt art, double resonanz) {
            Instrument instrument;
            Layer& s = instrument.layers[0];
            s.attackMs = 0.0;
            s.hold = 1.0;
            s.releaseMs = 20.0;
            s.holeFilter().partial = cutoff;
            s.holeFilter().art = art;
            s.holeFilter().resonance = resonanz;
            return instrument;
        };
        // der groesste Betrag, nachdem der Filter eingeschwungen ist (ab 200 ms); A3, 220 Hz
        const auto bleibt = [](const Instrument& instrument) {
            const Sound klang = renderTone(instrument, 57, 500.0, kRate);
            float groesster = 0.0f;
            for (std::int64_t t = 8820; t < 22050; ++t) groesster = std::max(groesster, std::abs(klang.data[static_cast<std::size_t>(2 * t)]));
            return static_cast<double>(groesster);
        };
        const double offen = bleibt(sinus(0.0, FilterArt::LowPass, 0.0));
        CHECK(offen == doctest::Approx(0.5).epsilon(0.001));
        // Cutoff auf „open": die Art zaehlt nicht — Abtastwert fuer Abtastwert derselbe Ton
        CHECK(renderTone(sinus(0.0, FilterArt::HighPass, 0.7), 57, 300.0, kRate).data ==
              renderTone(sinus(0.0, FilterArt::LowPass, 0.0), 57, 300.0, kRate).data);

        // --- der Tiefpass ohne Resonanz ist der von frueher: zwei Stufen erster Ordnung, an der Grenze die Haelfte
        {
            const Instrument alt = sinus(1.0, FilterArt::LowPass, 0.0);
            const Sound klang = renderTone(alt, 57, 300.0, kRate);
            // nachgerechnet, wie der Rechenkern es bis Stufe 11d tat
            const double a = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * toneHz(57) / kRate);
            double f1 = 0.0;
            double f2 = 0.0;
            double groessteAbweichung = 0.0;
            const Sound roh = renderTone(sinus(0.0, FilterArt::LowPass, 0.0), 57, 300.0, kRate);
            for (std::int64_t t = 0; t < 4410; ++t)  // im gehaltenen Teil: die Huellkurve steht auf 1
            {
                const double wert = t == 0 ? 0.0 : static_cast<double>(roh.data[static_cast<std::size_t>(2 * t)]) / 0.5;
                f1 += a * (wert - f1);
                f2 += a * (f1 - f2);
                if (t > 0) groessteAbweichung = std::max(groessteAbweichung, std::abs(f2 * 0.5 - klang.data[static_cast<std::size_t>(2 * t)]));
            }
            CHECK(groessteAbweichung < 2e-4);  // bis auf die Rundung der Werte auf float
            CHECK(bleibt(alt) < 0.3);
            CHECK(bleibt(alt) > 0.2);
        }

        // --- Hochpass: weit unter der Grenze bleibt fast nichts, weit darueber alles
        CHECK(bleibt(sinus(8.0, FilterArt::HighPass, 0.0)) < 0.012);   // 220 Hz gegen 1760 Hz: ein Vierundsechzigstel
        CHECK(bleibt(sinus(8.0, FilterArt::HighPass, 0.0)) > 0.004);
        CHECK(bleibt(sinus(0.2, FilterArt::HighPass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        // der Tiefpass dagegen laesst denselben Ton unter derselben Grenze durch
        CHECK(bleibt(sinus(8.0, FilterArt::LowPass, 0.0)) > 0.45);

        // --- Bandpass: an der Grenze voll, daneben weniger — und mit Resonanz wird das Band schmaler
        CHECK(bleibt(sinus(1.0, FilterArt::Bandpass, 0.0)) == doctest::Approx(0.5).epsilon(0.03));
        const double breit = bleibt(sinus(8.0, FilterArt::Bandpass, 0.0));
        const double schmal = bleibt(sinus(8.0, FilterArt::Bandpass, 1.0));
        CHECK(breit == doctest::Approx(0.5 * 0.177).epsilon(0.08));  // Guete 0,707, ein Achtel der Grenze
        CHECK(schmal < breit / 10.0);
        CHECK(bleibt(sinus(1.0, FilterArt::Bandpass, 1.0)) == doctest::Approx(0.5).epsilon(0.03));  // die Spitze bleibt

        // --- Resonanz am Tiefpass: an der Grenze betont, darunter leiser gestellt (die Spitze laeuft nicht davon)
        const double betont = bleibt(sinus(1.0, FilterArt::LowPass, 1.0));
        CHECK(betont == doctest::Approx(0.5 * 2.83).epsilon(0.05));  // Guete 11,3, um ein Viertel leiser gestellt
        CHECK(bleibt(sinus(8.0, FilterArt::LowPass, 1.0)) == doctest::Approx(0.5 * 0.25).epsilon(0.05));
        CHECK(bleibt(sinus(1.0, FilterArt::LowPass, 0.5)) > bleibt(sinus(1.0, FilterArt::LowPass, 0.25)));
        // ein Hauch Resonanz ist ein anderer Tiefpass als keiner: an der Grenze 0,707 statt der Haelfte
        CHECK(bleibt(sinus(1.0, FilterArt::LowPass, 0.01)) > bleibt(sinus(1.0, FilterArt::LowPass, 0.0)) + 0.05);
        // am Hochpass genauso
        CHECK(bleibt(sinus(1.0, FilterArt::HighPass, 1.0)) == doctest::Approx(0.5 * 2.83).epsilon(0.05));

        // --- Rauschen durch den Hochpass: die Tiefen fehlen — das Vorzeichen wechselt oefter
        {
            Instrument rausch = sinus(0.0, FilterArt::LowPass, 0.0);
            rausch.layers[0].oscillation = Oscillation::WhiteNoise;
            const auto wechsel = [](const Sound& klang) {
                int zahl = 0;
                for (std::int64_t t = 1001; t < 5000; ++t)
                    if (klang.data[static_cast<std::size_t>(2 * (t - 1))] * klang.data[static_cast<std::size_t>(2 * t)] < 0.0f) ++zahl;
                return zahl;
            };
            const int weiss = wechsel(renderTone(rausch, 81, 200.0, kRate));
            rausch.layers[0].holeFilter().partial = 8.0;  // A5 mal acht: 7040 Hz
            rausch.layers[0].holeFilter().art = FilterArt::HighPass;
            const Sound hell = renderTone(rausch, 81, 200.0, kRate);
            CHECK(wechsel(hell) > weiss + 300);  // gemessen: 2449 gegen 1953
            rausch.layers[0].holeFilter().art = FilterArt::LowPass;
            CHECK(wechsel(renderTone(rausch, 81, 200.0, kRate)) < weiss - 300);
        }

        // --- die Datei: Art und Resonanz stehen seit Fassung 7 am Filter in der Reihe `path`
        //     (`filterType`, `resonance`), in Fassung 6 flach an der Schicht (`filterType`, `filterResonance`)
        Instrument instrument = sinus(4.6, FilterArt::Bandpass, 0.15);
        instrument.layers.push_back(Layer{});
        instrument.layers[1].holeFilter().art = FilterArt::HighPass;
        const QJsonObject json = alsJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
        const QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(schichten.size() == 2);
        const auto ersterFilter = [](const QJsonValue& schicht) {
            for (const QJsonValue& baustein : schicht.toObject().value(QStringLiteral("path")).toArray())
                if (baustein.toObject().value(QStringLiteral("type")).toString() == QStringLiteral("filter"))
                    return baustein.toObject();
            return QJsonObject{};
        };
        CHECK(ersterFilter(schichten.at(0)).value(QStringLiteral("filterType")).toString() == QStringLiteral("bandpass"));
        CHECK(ersterFilter(schichten.at(0)).value(QStringLiteral("resonance")).toDouble() == doctest::Approx(0.15));
        CHECK(ersterFilter(schichten.at(1)).value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
        Instrument gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == instrument);
        // dieselbe Schicht, wie Fassung 6 sie schrieb: flach
        QJsonObject sechs = schichten.at(0).toObject();
        sechs.remove(QStringLiteral("path"));
        sechs[QStringLiteral("filterCutoff")] = 4.6;
        sechs[QStringLiteral("filterType")] = QStringLiteral("bandpass");
        sechs[QStringLiteral("filterResonance")] = 0.15;
        QJsonObject alsSechs = json;
        alsSechs[QStringLiteral("version")] = 6;
        alsSechs[QStringLiteral("layers")] = QJsonArray{sechs};
        REQUIRE(fromJson(alsSechs, gelesen));
        CHECK(gelesen.layers[0] == instrument.layers[0]);
        // Werte in ihren Grenzen; eine unbekannte Art ist der Tiefpass
        QJsonObject wild = alsSechs;
        QJsonObject schicht = sechs;
        schicht[QStringLiteral("filterType")] = QStringLiteral("notch");
        schicht[QStringLiteral("filterResonance")] = 7.0;
        wild[QStringLiteral("layers")] = QJsonArray{schicht};
        REQUIRE(fromJson(wild, gelesen));
        CHECK(gelesen.layers[0].filter().art == FilterArt::LowPass);
        CHECK(gelesen.layers[0].filter().resonance == 1.0);
        // eine Datei der Fassung 5 kennt die Felder nicht: der Tiefpass von frueher
        QJsonObject alt = json;
        alt[QStringLiteral("version")] = 5;
        QJsonObject ohne = sechs;
        ohne.remove(QStringLiteral("filterType"));
        ohne.remove(QStringLiteral("filterResonance"));
        alt[QStringLiteral("layers")] = QJsonArray{ohne};
        REQUIRE(fromJson(alt, gelesen));
        CHECK(gelesen.layers[0].filter().art == FilterArt::LowPass);
        CHECK(gelesen.layers[0].filter().resonance == 0.0);
        CHECK(gelesen.layers[0].filter().partial == doctest::Approx(4.6));

        // --- `LUMIVIZ_11E_WAV=<Ordner>` legt Hoerproben ab: Snare, Clap und Hi-Hat aus Rauschen mit Filter,
        //     ein Bass mit Resonanz und Filter-Huellkurve
        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_11E_WAV"); !ordner.isEmpty())
        {
            REQUIRE(QDir().mkpath(ordner));
            const auto schlag = [](Oscillation welle, double laut, double decayMs) {
                Layer s;
                s.oscillation = welle;
                s.loudness = laut;
                s.attackMs = 0.0;
                s.decayMs = decayMs;
                s.hold = 0.0;
                s.releaseMs = 30.0;
                return s;
            };
            const auto mitFilter = [](Layer s, FilterArt art, double cutoff, double resonanz) {
                s.holeFilter().art = art;
                s.holeFilter().partial = cutoff;
                s.holeFilter().resonance = resonanz;
                return s;
            };
            const auto viermal = [](const Instrument& i, int hoehe, double dauerMs) {
                const Sound einer = renderTone(i, hoehe, dauerMs, kRate);
                std::vector<float> alle;
                for (int n = 0; n < 4; ++n)
                {
                    alle.insert(alle.end(), einer.data.begin(), einer.data.end());
                    alle.resize(alle.size() + static_cast<std::size_t>(2 * kRate / 4), 0.0f);
                }
                return alle;
            };
            // Snare bei F#3 (185 Hz): zwei Sinus und Rauschen ueber 1800 Hz (mal 9,7)
            Instrument snare;
            snare.layers = {schlag(Oscillation::Sinus, 0.6, 180.0), schlag(Oscillation::Sinus, 0.35, 110.0),
                               mitFilter(schlag(Oscillation::WhiteNoise, 0.9, 250.0), FilterArt::HighPass, 9.7, 0.0)};
            snare.layers[1].offsetSemitones = 10;
            // Clap bei C4 (262 Hz): Rauschen um 1200 Hz (mal 4,6), drei kurze Schlaege und der Ausklang
            Instrument clap;
            clap.layers.clear();
            for (const auto& [einsatz, decay] : {std::pair{0.0, 10.0}, std::pair{10.0, 10.0}, std::pair{20.0, 10.0}, std::pair{30.0, 210.0}})
            {
                Layer s = mitFilter(schlag(Oscillation::WhiteNoise, 1.0, decay), FilterArt::Bandpass, 4.6, 0.15);
                s.onsetMs = einsatz;
                clap.layers.push_back(s);
            }
            // Hi-Hat bei C5 (523 Hz): Rauschen ueber 7000 Hz (mal 13,4)
            Instrument hat;
            hat.layers = {mitFilter(schlag(Oscillation::WhiteNoise, 1.0, 70.0), FilterArt::HighPass, 13.4, 0.0)};
            Instrument hatOffen = hat;
            hatOffen.layers[0].decayMs = 450.0;
            // ein Bass: Saege, Tiefpass mit Resonanz, die Huellkurve oeffnet ihn
            Instrument bass;
            bass.layers = {mitFilter(schlag(Oscillation::Sawtooth, 0.8, 300.0), FilterArt::LowPass, 2.0, 0.7)};
            bass.layers[0].holeFilter().envelope = 14.0;
            Instrument bassOhne = bass;
            bassOhne.layers[0].holeFilter().resonance = 0.0;
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("snare_zwei_sinus_und_rauschen_hochpass.wav")), viermal(snare, 54, 280.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("clap_rauschen_bandpass_vier_schichten.wav")), viermal(clap, 60, 330.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("hat_zu_rauschen_hochpass.wav")), viermal(hat, 72, 90.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("hat_offen_rauschen_hochpass.wav")), viermal(hatOffen, 72, 480.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("bass_saege_tiefpass_resonanz_70.wav")), viermal(bass, 36, 320.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("bass_dasselbe_ohne_resonanz.wav")), viermal(bassOhne, 36, 320.0), kRate));
        }
    }

    // Stufe 11d (Skizze gebilligt, Entscheide N1 und N2, Patrik S116). Ohne Qt-Anwendung.
    TEST_CASE("Loop Instrument 11d: Rauschen — eine feste Folge ohne Tonhoehe; Pitch sweep — die Note faellt oder steigt auf ihren Ton")
    {
        // so oft wechselt das Vorzeichen zwischen zwei Abtastwerten
        const auto wechsel = [](const Sound& klang, std::int64_t von, std::int64_t bis) {
            int zahl = 0;
            for (std::int64_t t = von + 1; t < bis && t < klang.frames(); ++t)
                if (klang.data[static_cast<std::size_t>(2 * (t - 1))] * klang.data[static_cast<std::size_t>(2 * t)] < 0.0f) ++zahl;
            return zahl;
        };
        const auto staerke = [](const Sound& klang) {
            double summe = 0.0;
            for (const float wert : klang.data) summe += static_cast<double>(wert) * wert;
            return std::sqrt(summe / static_cast<double>(std::max<std::size_t>(1, klang.data.size())));
        };
        const auto gehalten = [](Oscillation welle) {
            Instrument instrument;
            Layer& s = instrument.layers[0];
            s.oscillation = welle;
            s.attackMs = 0.0;
            s.hold = 1.0;
            s.releaseMs = 20.0;
            return instrument;
        };

        // --- Rauschen: bei jeder Note dieselben Werte, beide Seiten gleich, halb ausgesteuert wie jede Schwingung
        Instrument rausch = gehalten(Oscillation::WhiteNoise);
        const Sound tief = renderTone(rausch, 48, 200.0, kRate);
        const Sound hoch = renderTone(rausch, 72, 200.0, kRate);
        REQUIRE(tief.frames() == 8820 + 882);
        CHECK(tief.data == hoch.data);                                // keine Tonhoehe
        CHECK(renderTone(rausch, 48, 200.0, kRate).data == tief.data);  // derselbe Ton, dieselben Werte
        CHECK(spitze(tief.data) <= 0.5f);
        CHECK(spitze(tief.data) > 0.49f);
        {
            // das Zaehlwerk des Kits (`rauschen` in asset/loop/kit/make_kit.py), ab der Saat 22222;
            // der erste Abtastwert ist still (die Huellkurve beginnt bei null), der zweite voll
            std::uint32_t folge = 22222u;
            folge = folge * 1664525u + 1013904223u;
            folge = folge * 1664525u + 1013904223u;
            const double zweiter = static_cast<double>(folge >> 8) / 8388608.0 - 1.0;
            CHECK(tief.data[0] == 0.0f);
            CHECK(tief.data[2] == doctest::Approx(0.5 * zweiter).epsilon(1e-5));
            CHECK(tief.data[3] == tief.data[2]);
        }
        // weisses Rauschen: das Vorzeichen wechselt bei rund jedem zweiten Abtastwert, der Mittelwert liegt bei null
        const int w = wechsel(tief, 1000, 5000);
        CHECK(w > 1800);
        CHECK(w < 2200);
        double mittel = 0.0;
        for (std::int64_t t = 0; t < 8820; ++t) mittel += tief.data[static_cast<std::size_t>(2 * t)];
        CHECK(std::abs(mittel / 8820.0) < 0.01);
        // Transpose bewegt ohne Filter nichts; der Filter folgt der Note — tiefer ist dumpfer und leiser
        rausch.layers[0].offsetSemitones = 12;
        CHECK(renderTone(rausch, 48, 200.0, kRate).data == tief.data);
        rausch.layers[0].offsetSemitones = 0;
        rausch.layers[0].holeFilter().partial = 4.0;
        const Sound dumpf = renderTone(rausch, 48, 200.0, kRate);
        const Sound hell = renderTone(rausch, 72, 200.0, kRate);
        CHECK(dumpf.data != hell.data);
        CHECK(staerke(dumpf) < staerke(hell));
        CHECK(staerke(hell) < staerke(tief));
        CHECK(wechsel(dumpf, 1000, 5000) < wechsel(hell, 1000, 5000));
        // Pitch sweep kennt das Rauschen nicht
        rausch.layers[0].holeFilter().partial = 0.0;
        rausch.layers[0].pitchStartHt = 24.0;
        CHECK(renderTone(rausch, 48, 200.0, kRate).data == tief.data);

        // --- Pitch sweep an einem Sinus: A3, 220 Hz — in 20 ms knapp neun Nulldurchgaenge
        Instrument ton = gehalten(Oscillation::Sinus);
        const Sound gerade = renderTone(ton, 57, 600.0, kRate);
        const int anfang = 882;  // 20 ms
        CHECK(wechsel(gerade, 0, anfang) >= 8);
        CHECK(wechsel(gerade, 0, anfang) <= 9);
        // eine Oktave darueber beginnen, nach 90 ms angekommen: am Anfang deutlich mehr Durchgaenge
        ton.layers[0].pitchStartHt = 12.0;
        ton.layers[0].pitchTimeMs = 90.0;
        const Sound faellt = renderTone(ton, 57, 600.0, kRate);
        REQUIRE(faellt.frames() == gerade.frames());
        CHECK(wechsel(faellt, 0, anfang) >= 14);
        CHECK(wechsel(faellt, 0, anfang) <= 16);
        // und nach 400 ms auf dem Ton: in 100 ms 44 Durchgaenge, wie ohne
        CHECK(wechsel(faellt, 17640, 22050) >= 43);
        CHECK(wechsel(faellt, 17640, 22050) <= 45);
        CHECK(wechsel(gerade, 17640, 22050) >= 43);
        CHECK(wechsel(gerade, 17640, 22050) <= 45);
        CHECK(spitze(faellt.data) == doctest::Approx(spitze(gerade.data)).epsilon(0.01));  // nicht lauter
        // eine Oktave darunter beginnen: sie steigt — am Anfang weniger Durchgaenge
        ton.layers[0].pitchStartHt = -12.0;
        const Sound steigt = renderTone(ton, 57, 600.0, kRate);
        CHECK(wechsel(steigt, 0, anfang) >= 5);
        CHECK(wechsel(steigt, 0, anfang) <= 6);
        CHECK(wechsel(steigt, 17640, 22050) >= 43);
        CHECK(wechsel(steigt, 17640, 22050) <= 45);
        // 0 st oder keine Zeit: Abtastwert fuer Abtastwert wie ohne
        ton.layers[0].pitchStartHt = 0.0;
        ton.layers[0].pitchTimeMs = 500.0;
        CHECK(renderTone(ton, 57, 600.0, kRate).data == gerade.data);
        ton.layers[0].pitchStartHt = 12.0;
        ton.layers[0].pitchTimeMs = 0.0;
        CHECK(renderTone(ton, 57, 600.0, kRate).data == gerade.data);
        // was ueber die Grenzen geht, gilt wie die Grenze
        ton.layers[0].pitchTimeMs = 90.0;
        ton.layers[0].pitchStartHt = kPitchStartMax;
        const Sound ganzOben = renderTone(ton, 57, 600.0, kRate);
        ton.layers[0].pitchStartHt = 500.0;
        CHECK(renderTone(ton, 57, 600.0, kRate).data == ganzOben.data);
        // eine Saege mit Pitch sweep bleibt unter der halben Abtastrate: kein Wert ueber dem Pegel
        Instrument saege = gehalten(Oscillation::Sawtooth);
        saege.layers[0].pitchStartHt = 36.0;
        saege.layers[0].pitchTimeMs = 90.0;
        CHECK(spitze(renderTone(saege, 72, 300.0, kRate).data) <= 0.5f);
        // die gezupfte Saite kennt ihn nicht
        Instrument saite = gehalten(Oscillation::String);
        const Sound gezupft = renderTone(saite, 57, 300.0, kRate);
        saite.layers[0].pitchStartHt = 12.0;
        CHECK(renderTone(saite, 57, 300.0, kRate).data == gezupft.data);

        // --- die Datei: Fassung 5 mit `noise`, `pitchStart`, `pitchTime`
        Instrument beides = gehalten(Oscillation::WhiteNoise);
        beides.title = QStringLiteral("Zap");
        beides.layers.push_back(Layer{});
        beides.layers[1].pitchStartHt = -7.0;
        beides.layers[1].pitchTimeMs = 250.0;
        const QJsonObject json = alsJson(beides);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // die Felder gibt es seit Fassung 5
        const QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
        REQUIRE(schichten.size() == 2);
        CHECK(schichten.at(0).toObject().value(QStringLiteral("waveform")).toString() == QStringLiteral("noise"));
        CHECK(schichten.at(1).toObject().value(QStringLiteral("pitchStart")).toDouble() == doctest::Approx(-7.0));
        CHECK(schichten.at(1).toObject().value(QStringLiteral("pitchTime")).toDouble() == doctest::Approx(250.0));
        Instrument gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == beides);
        // Werte in ihren Grenzen
        QJsonObject wild = json;
        QJsonObject schicht = schichten.at(1).toObject();
        schicht[QStringLiteral("pitchStart")] = 99.0;
        schicht[QStringLiteral("pitchTime")] = -5.0;
        QJsonObject tiefer = schicht;
        tiefer[QStringLiteral("pitchStart")] = -99.0;
        tiefer[QStringLiteral("pitchTime")] = 99999.0;
        wild[QStringLiteral("layers")] = QJsonArray{schicht, tiefer};
        REQUIRE(fromJson(wild, gelesen));
        CHECK(gelesen.layers[0].pitchStartHt == kPitchStartMax);
        CHECK(gelesen.layers[0].pitchTimeMs == 0.0);
        CHECK(gelesen.layers[1].pitchStartHt == kPitchStartMin);
        CHECK(gelesen.layers[1].pitchTimeMs == kPitchTimeMaxMs);
        // eine Datei der Fassung 4 kennt die Felder nicht: kein Pitch sweep
        QJsonObject alt = json;
        alt[QStringLiteral("version")] = 4;
        QJsonObject ohne = schichten.at(1).toObject();
        ohne.remove(QStringLiteral("pitchStart"));
        ohne.remove(QStringLiteral("pitchTime"));
        alt[QStringLiteral("layers")] = QJsonArray{ohne};
        REQUIRE(fromJson(alt, gelesen));
        CHECK(gelesen.layers[0].pitchStartHt == 0.0);
        CHECK(gelesen.layers[0] == Layer{});

        // --- `LUMIVIZ_11D_WAV=<Ordner>` legt Hoerproben ab: eine Kick und ein Tom aus den neuen Bausteinen
        //     (Werte wie im Rechenversuch zum Kit, Loop_Konzept §4h; Decay des Klicks 10 ms, kuerzer
        //     stellt der Regler nicht), dazu ein steigender Ton
        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_11D_WAV"); !ordner.isEmpty())
        {
            REQUIRE(QDir().mkpath(ordner));
            const auto schlag = [](Oscillation welle, double laut, double decayMs) {
                Layer s;
                s.oscillation = welle;
                s.loudness = laut;
                s.attackMs = 0.0;
                s.decayMs = decayMs;
                s.hold = 0.0;
                s.releaseMs = 30.0;
                return s;
            };
            const auto viermal = [](const Instrument& instrument, int hoehe, double dauerMs) {
                const Sound einer = renderTone(instrument, hoehe, dauerMs, kRate);
                std::vector<float> alle;
                for (int i = 0; i < 4; ++i)
                {
                    alle.insert(alle.end(), einer.data.begin(), einer.data.end());
                    alle.resize(alle.size() + static_cast<std::size_t>(2 * kRate / 4), 0.0f);  // eine Viertelsekunde Pause
                }
                return alle;
            };
            Instrument kick;
            kick.layers = {schlag(Oscillation::Sinus, 1.0, 480.0), schlag(Oscillation::WhiteNoise, 0.25, 10.0)};
            kick.layers[0].pitchStartHt = 22.0;
            kick.layers[0].pitchTimeMs = 105.0;
            Instrument kickDrive = kick;
            kickDrive.layers[0].holeDrive().value = 0.19;
            Instrument tomtom;
            tomtom.layers = {schlag(Oscillation::Sinus, 1.0, 420.0), schlag(Oscillation::WhiteNoise, 0.15, 10.0)};
            tomtom.layers[0].pitchStartHt = 10.0;
            tomtom.layers[0].pitchTimeMs = 120.0;
            Instrument zap;
            zap.layers = {schlag(Oscillation::Sawtooth, 0.7, 300.0)};
            zap.layers[0].pitchStartHt = -24.0;
            zap.layers[0].pitchTimeMs = 250.0;
            Instrument klick;
            klick.layers = {schlag(Oscillation::WhiteNoise, 1.0, 60.0)};
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("kick_sinus_faellt_22st_und_klick.wav")), viermal(kick, 30, 450.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("kick_dasselbe_mit_drive.wav")), viermal(kickDrive, 30, 450.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("tom_sinus_faellt_10st_und_klick.wav")), viermal(tomtom, 45, 400.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("zap_saege_steigt_24st.wav")), viermal(zap, 60, 350.0), kRate));
            CHECK(schreibeWav(QDir(ordner).filePath(QStringLiteral("rauschen_allein_decay_60ms.wav")), viermal(klick, 60, 200.0), kRate));
        }
    }

    // Stufe 11f (Entscheid K1 a, Patrik S115): sechs gerechnete Drum-Instrumente neben dem Kit
    // (`asset/loop/make_drums.py`). Gerechnet wie eine Drum-Spur sie spielt: Note C2, Length 250 ms.
    // `LUMIVIZ_11F_WAV=<Ordner>` legt je Instrument einen Schlag ab (`<name>.wav`) — den vergleicht
    // `.claude/handover/hoerproben_11f/vergleich.py` mit dem Klang des Kits.
    TEST_CASE("Loop Instrument 11f: sechs gerechnete Drum-Instrumente — Art Drums, fuer die Note C2 gebaut")
    {
        const InstrumentApp app;
        // so oft wechselt das Vorzeichen in der ersten Zehntelsekunde: tief wenig, Rauschen oft
        const auto wechsel = [](const Sound& klang) {
            int zahl = 0;
            const std::int64_t bis = std::min<std::int64_t>(klang.frames(), kRate / 10);
            for (std::int64_t t = 1; t < bis; ++t)
                if ((klang.data[static_cast<std::size_t>(2 * t)] < 0.0f) != (klang.data[static_cast<std::size_t>(2 * (t - 1))] < 0.0f))
                    ++zahl;
            return zahl;
        };
        // die Zeit, nach der der Schlag unter ein Zehntel seiner Spitze gefallen ist und dort bleibt
        const auto klingtMs = [](const Sound& klang) {
            const float grenze = 0.1f * spitze(klang.data);
            std::int64_t letzter = 0;
            for (std::int64_t t = 0; t < klang.frames(); ++t)
                if (std::abs(klang.data[static_cast<std::size_t>(2 * t)]) > grenze) letzter = t;
            return static_cast<double>(letzter) * 1000.0 / kRate;
        };
        const int note = 36;  // C2: was eine Drum-Spur einem Instrument der Art Drums vorbelegt
        // `LUMIVIZ_DRUM_KANDIDATEN=<Ordner>`: jede `.lvinst` dort wie eine Drum-Spur rechnen und als
        // `<name>.wav` daneben ablegen — so lassen sich Reihen von Varianten gegen das Kit messen,
        // bevor eine davon nach `asset/loop/instruments` kommt (Stufe 16e)
        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_DRUM_KANDIDATEN"); !ordner.isEmpty())
        {
            int gerechnet = 0;
            for (const QString& datei : QDir(ordner).entryList({QStringLiteral("*.lvinst")}, QDir::Files))
            {
                Instrument kandidat;
                REQUIRE(loadInstrument(QDir(ordner).filePath(datei), kandidat));
                CHECK(schreibeWav(QDir(ordner).filePath(QFileInfo(datei).completeBaseName() + QStringLiteral(".wav")),
                                  renderTone(kandidat, note, kTrackDurationMs, kRate).data, kRate));
                ++gerechnet;
            }
            MESSAGE(gerechnet << " Kandidaten gerechnet in " << ordner.toStdString());
        }
        std::map<QString, Sound> klang;
        for (const char* name : {"drum_kick", "drum_tom", "drum_snare", "drum_clap", "drum_hat_closed", "drum_hat_open"})
        {
            const std::string welches = name;
            CAPTURE(welches);
            const Instrument* instrument = findInstrument(QString::fromLatin1(name));
            REQUIRE(instrument != nullptr);
            CHECK(instrument->art == QStringLiteral("drums"));
            CHECK(instrument->description.contains(QStringLiteral("C2")));
            // nur Bausteine des Creators: keine Aufnahme, keine Saite
            for (const Layer& schicht : instrument->layers)
            {
                CHECK(schicht.oscillation != Oscillation::Sample);
                CHECK(schicht.hold == 0.0);
                CHECK(schicht.decayMs >= 10.0);  // kuerzer stellt der Regler nicht
            }
            Sound einer = renderTone(*instrument, note, kTrackDurationMs, kRate);
            REQUIRE(einer.frames() > 0);
            // etwa gleich laut untereinander (gemessen 0,42 bis 0,58) — leiser als ein Klang des Kits (0,9)
            CHECK(spitze(einer.data) > 0.35f);
            CHECK(spitze(einer.data) < 0.7f);
            CHECK(renderTone(*instrument, note, kTrackDurationMs, kRate).data == einer.data);  // kein Zufall
            klang[QString::fromLatin1(name)] = std::move(einer);
        }
        // tief gegen hoch: Kick und Tom schwingen langsam, die Hi-Hats sind Rauschen ueber 7 kHz
        CHECK(wechsel(klang[QStringLiteral("drum_kick")]) < 60);
        CHECK(wechsel(klang[QStringLiteral("drum_tom")]) < 120);
        CHECK(wechsel(klang[QStringLiteral("drum_kick")]) < wechsel(klang[QStringLiteral("drum_tom")]));
        CHECK(wechsel(klang[QStringLiteral("drum_hat_closed")]) > 1200);
        CHECK(wechsel(klang[QStringLiteral("drum_snare")]) > wechsel(klang[QStringLiteral("drum_tom")]));
        // kurz gegen lang
        CHECK(klingtMs(klang[QStringLiteral("drum_hat_closed")]) < 80.0);
        CHECK(klingtMs(klang[QStringLiteral("drum_hat_open")]) > 2.5 * klingtMs(klang[QStringLiteral("drum_hat_closed")]));
        CHECK(klingtMs(klang[QStringLiteral("drum_kick")]) > 150.0);
        // der Clap setzt dreimal neu an, bevor er ausklingt: nach 5 ms leiser als nach 12 ms
        {
            const Sound& clap = klang[QStringLiteral("drum_clap")];
            const auto pegel = [&clap](double vonMs, double bisMs) {
                float groesster = 0.0f;
                for (auto t = static_cast<std::int64_t>(vonMs * kRate / 1000.0); t < static_cast<std::int64_t>(bisMs * kRate / 1000.0); ++t)
                    groesster = std::max(groesster, std::abs(clap.data[static_cast<std::size_t>(2 * t)]));
                return groesster;
            };
            CHECK(pegel(7.0, 9.5) < pegel(10.5, 14.0));
            CHECK(pegel(17.0, 19.5) < pegel(20.5, 24.0));
        }
        // eine andere Note verschiebt den Schlag — die Instrumente sind fuer C2 gebaut
        CHECK(wechsel(renderTone(*findInstrument(QStringLiteral("drum_kick")), note + 12, kTrackDurationMs, kRate)) >
              wechsel(klang[QStringLiteral("drum_kick")]));

        if (const QString ordner = qEnvironmentVariable("LUMIVIZ_11F_WAV"); !ordner.isEmpty())
        {
            REQUIRE(QDir().mkpath(ordner));
            for (const auto& [name, einer] : klang)
                CHECK(schreibeWav(QDir(ordner).filePath(name + QStringLiteral(".wav")), einer.data, kRate));
        }
    }
}
