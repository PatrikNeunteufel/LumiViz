/**
 ****************************************************************************************
 * @file   test_LoopMidiLoop.cpp
 * @brief  Loop, Stufe 35c: aus einer MIDI-Datei ein Arrangement (docs/audio/Loop_Konzept.md §4r;
 *         Entscheide MI1 a bis MI4 a, Patrik S300)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton und ohne Fenster; `MidiDatei` baut der Test von Hand (das Lesen prueft
 * test_LoopMidiDatei). Die Kits und Instrumente liest er vom Arbeitsordner aus. Mit
 * `LUMIVIZ_MIDI_ORDNER=<ordner>` setzt der letzte Fall jede `.mid` darunter um und prueft die
 * Zeit jeder Note gegen die Ticks; `LUMIVIZ_MIDI_LOOPS=<ordner>` legt die `.lvloop` dort ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/MidiLoop.hpp"

#include <QDir>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

using namespace lumi::loop;
using namespace lumi::loop::midi;

namespace
{

/// Eine Datei mit 480 Ticks je Viertel und einer Stimme auf Kanal 1.
MidiDatei datei(std::vector<MidiNote> noten)
{
    MidiDatei d;
    d.format = 1;
    d.spuren = 1;
    d.stimmen.push_back({0, 0, 0, "Piano", std::move(noten)});
    for (const MidiNote& n : d.stimmen[0].noten) d.ende = std::max(d.ende, n.ende);
    return d;
}

MidiOptionen alle(const MidiDatei& d, int schritte = 4)
{
    MidiOptionen o = vorschlag(d);
    o.schritteJeSchlag = schritte;
    return o;
}

/// Die Zeit eines Ticks in Millisekunden nach dem Tempo der Datei.
double msVon(const MidiDatei& d, double tick)
{
    double ms = 0.0;
    double bis = 0.0;
    double bpm = 120.0;
    for (const MidiTempo& t : d.tempo)
    {
        if (static_cast<double>(t.tick) >= tick) break;
        ms += (static_cast<double>(t.tick) - bis) * 60000.0 / bpm / d.ticksJeViertel;
        bis = static_cast<double>(t.tick);
        bpm = t.bpm;
    }
    return ms + (tick - bis) * 60000.0 / bpm / d.ticksJeViertel;
}

/// Alle Noten eines Kanals als Anfang, Ende (Schritte ab dem Anfang des Loops) und Hoehe.
struct Gespielt
{
    double anfang;
    double ende;
    int hoehe;
    double laut;
};
std::vector<Gespielt> gespielt(const Loop& loop, const Kanal& kanal)
{
    std::vector<Gespielt> aus;
    for (const LoopClip& clip : kanal.clips)
    {
        const Muster* m = loop.findeMuster(clip.muster);
        REQUIRE(m != nullptr);
        for (const Note& n : m->noten)
        {
            const double a = clip.startTakt * loop.schritteJeTakt() + notenAnfang(n);
            aus.push_back({a, a + notenDauer(n), n.hoehe, n.laut});
        }
    }
    return aus;
}

}  // namespace

TEST_SUITE("Loop MIDI Umsetzung")
{
    TEST_CASE("Loop MIDI 35c: Noten genau, Staerke 40 lg, Tempo und Taktart")
    {
        MidiDatei d = datei({{0, 480, 60, 127}, {500, 730, 64, 64}, {960, 960, 67, 1}});
        d.tempo = {{0, 100.0}, {960, 80.0}};
        d.taktarten = {{0, 3, 4}};
        const auto [loop, m] = alsLoop(d, alle(d), QStringLiteral("Titel"));
        CHECK(m == MidiMeldungen{});
        CHECK(loop.schlaegeJeTakt == 3);
        CHECK(loop.schritteJeSchlag == 4);
        CHECK(loop.bpm == 100.0);
        CHECK(loop.tempo == std::vector<TempoPunkt>{{8.0, 100.0}, {8.0, 80.0}});  // ein Sprung
        CHECK(loop.tags.titel == QStringLiteral("Titel"));
        REQUIRE(loop.kanaele.size() == 1);
        REQUIRE(loop.muster.size() == 1);
        CHECK(loop.kanaele[0].name == QStringLiteral("Piano"));
        CHECK(loop.muster[0].instrument == QStringLiteral("grand_piano"));
        CHECK(loop.muster[0].takte == 1);
        const std::vector<Note>& noten = loop.muster[0].noten;
        REQUIRE(noten.size() == 3);
        CHECK(noten[0].schritt == 0);
        CHECK(noten[0].laenge == 4);
        CHECK(noten[0].versatzAnfang == 0.0);
        CHECK(noten[0].versatzEnde == 0.0);
        CHECK(noten[0].laut == doctest::Approx(1.0));
        CHECK(noten[1].schritt == 4);
        CHECK(noten[1].versatzAnfang == doctest::Approx(20.0 / 120.0));
        CHECK(notenDauer(noten[1]) == doctest::Approx(230.0 / 120.0));
        CHECK(20.0 * std::log10(noten[1].laut) == doctest::Approx(40.0 * std::log10(64.0 / 127.0)));  // −11,9 dB
        CHECK(notenDauer(noten[2]) == doctest::Approx(0.05));  // Laenge 0 bleibt hoerbar
        CHECK(noten[2].laut > 0.0);
    }

    TEST_CASE("Loop MIDI 35c: einrasten auf den naechsten Schritt, dasselbe zweimal wird eines")
    {
        const MidiDatei d = datei({{0, 100, 60, 80}, {50, 200, 60, 100}, {70, 490, 62, 90}});
        MidiOptionen o = alle(d);
        o.einrasten = true;
        const auto [loop, m] = alsLoop(d, o);
        REQUIRE(loop.muster.size() == 1);
        const std::vector<Note>& noten = loop.muster[0].noten;
        REQUIRE(noten.size() == 2);
        CHECK(m.doppelt == 1);
        CHECK(noten[0].laut == doctest::Approx(std::pow(100.0 / 127.0, 2)));  // die lautere bleibt
        CHECK(noten[0].laenge == 2);
        CHECK(noten[1].schritt == 1);
        CHECK(noten[1].laenge == 3);
        for (const Note& n : noten) CHECK((n.versatzAnfang == 0.0 && n.versatzEnde == 0.0));
    }

    TEST_CASE("Loop MIDI 35c: Taktarten — Achtel, zu grosse, Wechsel, sehr schnelles Tempo")
    {
        MidiDatei d = datei({{0, 720, 60, 80}, {1440, 2880, 62, 80}});
        d.taktarten = {{0, 6, 8}, {1440, 6, 8}, {1500, 3, 4}, {9999, 2, 4}};
        d.tempo = {{0, 90.0}};
        {
            const auto [loop, m] = alsLoop(d, alle(d));
            CHECK(loop.schlaegeJeTakt == 6);
            CHECK(loop.bpm == 180.0);  // der Schlag ist das Achtel
            CHECK(m.taktwechsel == 1);  // dieselbe noch einmal und eine hinter dem Ende zaehlen nicht
            CHECK(loop.zeitachse().msBei(gespielt(loop, loop.kanaele[0])[1].anfang) == doctest::Approx(msVon(d, 1440)));
        }
        d.taktarten = {{0, 18, 16}};
        {
            const auto [loop, m] = alsLoop(d, alle(d));
            CHECK(loop.schlaegeJeTakt == 9);
            CHECK_FALSE(m.taktartErsetzt);
            CHECK(loop.zeitachse().msBei(gespielt(loop, loop.kanaele[0])[1].anfang) == doctest::Approx(msVon(d, 1440)));
        }
        d.taktarten = {{0, 19, 16}};
        CHECK(alsLoop(d, alle(d)).meldungen.taktartErsetzt);
        CHECK(alsLoop(d, alle(d)).loop.schlaegeJeTakt == 4);
        d.taktarten = {{0, 12, 8}};
        d.tempo = {{0, 260.0}};  // 520 Achtel je Minute: in Vierteln zaehlen
        {
            const auto [loop, m] = alsLoop(d, alle(d));
            CHECK(loop.schlaegeJeTakt == 6);
            CHECK(loop.bpm == 260.0);
            CHECK_FALSE(m.tempoGeklemmt);
        }
        d.taktarten = {{0, 3, 4}};
        d.tempo = {{0, 500.0}};
        CHECK(alsLoop(d, alle(d)).meldungen.tempoGeklemmt);
    }

    TEST_CASE("Loop MIDI 35c: Pedale, Expression mit Volume, Pitch Bend mit seinem Bereich")
    {
        MidiDatei d = datei({{0, 1920, 60, 80}});
        MidiKanal k;
        k.regler = {{0, 7, 100},   {0, 101, 0},   {0, 100, 0},  {0, 6, 12},   {0, 10, 127},  {120, 64, 127},
                    {480, 64, 0},  {600, 11, 64}, {960, 7, 50}, {960, 67, 100}, {1000, 67, 100}, {1200, 1, 30}};
        k.biegung = {{960, 0, 0}, {1000, 0, 2048}, {1040, 0, 4096}, {1800, 0, 0}};
        d.kanaele = {k};
        const auto [loop, m] = alsLoop(d, alle(d));
        const Muster& muster = loop.muster.at(0);
        const Zeitspuren& z = muster.zeitspuren;
        const auto wert = [&](Steuerspur spur, double tick) { return kurveBei(z.von(spur), tick / 120.0, spurVorgabe(spur)); };
        CHECK(wert(Steuerspur::Sustain, 119) == 0.0);
        CHECK(wert(Steuerspur::Sustain, 121) == 1.0);
        CHECK(wert(Steuerspur::Sustain, 479) == 1.0);
        CHECK(wert(Steuerspur::Sustain, 481) == 0.0);
        CHECK(z.von(Steuerspur::Sostenuto).empty());
        CHECK(wert(Steuerspur::Expression, 599) == 1.0);
        CHECK(wert(Steuerspur::Expression, 601) == doctest::Approx(64.0 / 127.0));
        CHECK(wert(Steuerspur::Expression, 961) == doctest::Approx(0.5 * 64.0 / 127.0));  // Volume 50 von 100
        CHECK(wert(Steuerspur::Pitch, 980) == doctest::Approx(1.5));                       // dicht: eine Linie
        CHECK(wert(Steuerspur::Pitch, 1040) == doctest::Approx(6.0));                      // halber Weg von 12 Halbtoenen
        CHECK(wert(Steuerspur::Pitch, 1799) == doctest::Approx(6.0));                      // haelt, dann springt es
        CHECK(wert(Steuerspur::Pitch, 1801) == 0.0);
        CHECK(muster.pan == 1.0);
        // die Datei traegt alles: gespeichert und geladen dasselbe
        Loop wieder;
        REQUIRE(ausJson(alsJson(loop), wieder));
        CHECK(wieder == loop);
        CHECK(m.modulation == 1);
        // Stufe 35f (ME4 a): der Fluegel kennt Una corda — die Spur `unaCorda`, ab Tick 960 getreten, nicht gemeldet
        CHECK(m.softPedal == 0);
        REQUIRE(z.schalter.size() == 1);
        CHECK(z.schalter[0].art == QStringLiteral("unaCorda"));
        CHECK(stufeBei(z.schalter[0].punkte, 7.9) == 0.0);
        CHECK(stufeBei(z.schalter[0].punkte, 8.0) == 1.0);
        CHECK(stufeBei(z.schalter[0].punkte, 15.0) == 1.0);
        // ein Instrument ohne Una corda: gemeldet, keine Spur
        MidiOptionen floete = alle(d);
        floete.stimmen[0].instrument = QStringLiteral("flute");
        const auto [ohne, mOhne] = alsLoop(d, floete);
        CHECK(mOhne.softPedal == 1);
        CHECK(ohne.muster.at(0).zeitspuren.schalter.empty());
    }

    TEST_CASE("Loop MIDI 35c: ein Pedal mit Zwischenwerten bleibt ein halbes, die Lautstaerke steht am Fader")
    {
        MidiDatei d = datei({{0, 1920, 60, 80}});
        d.stimmen.push_back({1, 0, 1, "Bass", {{0, 1920, 40, 80}}});
        MidiKanal a;
        a.regler = {{0, 7, 120}, {240, 64, 60}, {480, 64, 127}, {960, 64, 0}};
        MidiKanal b;
        b.kanal = 1;
        b.regler = {{0, 7, 60}};
        b.programme = {{0, 0, 33}};
        d.kanaele = {a, b};
        const auto [loop, m] = alsLoop(d, alle(d));
        REQUIRE(loop.kanaele.size() == 2);
        CHECK(kurveBei(loop.muster[0].zeitspuren.von(Steuerspur::Sustain), 3.0, 0.0) == doctest::Approx(60.0 / 127.0));
        CHECK(loop.kanaele[0].gainDb == 0.0);
        CHECK(loop.kanaele[1].gainDb == doctest::Approx(40.0 * std::log10(0.5)));
        CHECK(loop.muster[1].instrument == QStringLiteral("finger_bass"));
        CHECK(loop.muster[1].zeitspuren.leer());
    }

    TEST_CASE("Loop MIDI 35c: Toene ausserhalb und abgewaehlte Stimmen fehlen, Wechsel des Instruments wird gemeldet")
    {
        MidiDatei d = datei({{0, 480, 20, 80}, {0, 480, 21, 80}, {0, 480, 108, 80}, {0, 480, 109, 80}});
        d.stimmen.push_back({1, 0, 1, "Piano", {{0, 480, 60, 80}}});
        MidiKanal k;
        k.programme = {{0, 0, 40}, {240, 0, 41}};
        d.kanaele = {k};
        CHECK(stimmenNamen(d) == QStringList{QStringLiteral("Piano (ch 1)"), QStringLiteral("Piano (ch 2)")});
        MidiOptionen o = alle(d);
        o.stimmen[1].an = false;
        const auto [loop, m] = alsLoop(d, o);
        REQUIRE(loop.kanaele.size() == 1);
        CHECK(loop.muster[0].noten.size() == 2);
        CHECK(loop.muster[0].instrument == QStringLiteral("violin"));
        CHECK(m.ausserhalb == 2);
        CHECK(m.programmwechsel == 1);
        o.stimmen[0].an = false;
        CHECK(alsLoop(d, o).loop.kanaele.empty());
    }

    TEST_CASE("Loop MIDI 35c: Schlagzeug — Rollen, Ersatz, gerundete und zusammengelegte Schlaege")
    {
        MidiDatei d;
        d.format = 1;
        // Kick, Hat, Hat 30 Ticks daneben, Snare zweimal auf einem Schritt, Crash (classic hat keins)
        d.stimmen.push_back({0, 0, kSchlagzeugKanal, "", {{0, 10, 36, 127}, {0, 10, 42, 64}, {0, 10, 49, 100}, {270, 280, 42, 64},
                                                          {480, 490, 38, 60}, {500, 510, 38, 120}, {1919, 1925, 36, 127}}});
        d.ende = 1925;
        MidiOptionen o = alle(d);
        o.stimmen[0].kit = QStringLiteral("classic");
        const auto [loop, m] = alsLoop(d, o);
        REQUIRE(loop.kanaele.size() == 1);
        CHECK(loop.kanaele[0].name == QStringLiteral("Drums"));
        const Muster& muster = loop.muster.at(0);
        CHECK(muster.art == MusterArt::Drumkit);
        CHECK(muster.kit == QStringLiteral("classic"));
        CHECK(muster.takte == 2);  // der letzte Schlag rundet auf den Anfang des zweiten Takts
        REQUIRE(muster.spuren.size() == 4);
        CHECK(muster.spuren[0].rolle == QStringLiteral("kick"));
        CHECK(muster.spuren[3].name == QStringLiteral("Crash"));
        CHECK(muster.spuren[3].rolle == QStringLiteral("crash"));
        DrumKit classic;
        REQUIRE(holeKit(QStringLiteral("classic"), classic));
        CHECK(muster.spuren[3].spielt() == spurAusKitKlang(*classic.fuer({QStringLiteral("open hat"), 1})).spielt());
        CHECK(m.rollenErsetzt == QStringList{QStringLiteral("Crash → open hat")});
        CHECK(muster.zeilen[0][16] == doctest::Approx(1.0));
        CHECK(muster.zeilen[1][4] == doctest::Approx(std::pow(120.0 / 127.0, 2)));  // der lautere bleibt
        CHECK(muster.zeilen[2][2] > 0.0);
        CHECK(m.schlaegeVerschoben == 2);  // Hat und die zweite Snare; ein Tick daneben zaehlt nicht
        CHECK(m.schlaegeZusammen == 1);
        CHECK(m.schlaegeOhneKlang == 0);
        Loop wieder;
        REQUIRE(ausJson(alsJson(loop), wieder));
        CHECK(wieder == loop);
        // ein Kit, das es nicht gibt: jeder Schlag wird gemeldet, kein leerer Kanal
        o.stimmen[0].kit = QStringLiteral("gibt_es_nicht");
        const auto ohne = alsLoop(d, o);
        CHECK(ohne.meldungen.schlaegeOhneKlang == 7);
        CHECK(ohne.loop.kanaele.empty());
        // der Vorschlag nimmt ein Kit mit Crash
        DrumKit gewaehlt;
        REQUIRE(holeKit(vorschlag(d).stimmen[0].kit, gewaehlt));
        CHECK(gewaehlt.fuer({QStringLiteral("crash"), 1}) != nullptr);
    }

    TEST_CASE("Loop MIDI 35c: lange Stuecke werden dort geteilt, wo nichts darueber klingt")
    {
        std::vector<MidiNote> noten;
        for (int takt = 0; takt < 100; ++takt)
        {
            // jede Note klingt in den naechsten Takt hinein, nur die im 50. und die letzte nicht
            const std::int64_t a = takt * 1920;
            noten.push_back({a, a + (takt == 49 || takt == 99 ? 960 : 2000), 60, 80});
        }
        MidiDatei d = datei(noten);
        MidiKanal k;
        k.regler = {{0, 11, 127}, {90000, 11, 60}};  // im 47. Takt
        d.kanaele = {k};
        const auto [loop, m] = alsLoop(d, alle(d));
        CHECK(m.gekuerzt == 0);
        REQUIRE(loop.kanaele.size() == 1);
        REQUIRE(loop.kanaele[0].clips.size() == 2);
        CHECK(loop.kanaele[0].clips[1].startTakt == 50);
        CHECK(loop.kanaele[0].clips[1].muster == QStringLiteral("Piano 2"));
        CHECK(gespielt(loop, loop.kanaele[0]).size() == 100);
        CHECK(gespielt(loop, loop.kanaele[0])[70].anfang == doctest::Approx(70.0 * 16));
        // die Expression gilt im zweiten Muster von Anfang an weiter
        CHECK(kurveBei(loop.muster[1].zeitspuren.von(Steuerspur::Expression), 0.0, 1.0) == doctest::Approx(60.0 / 127.0));
        // klingt ueberall etwas darueber, wird gekuerzt und gemeldet
        for (MidiNote& n : noten) n.ende = n.anfang + 2000;
        noten.back().ende = noten.back().anfang + 100;
        const auto [hart, meldung] = alsLoop(datei(noten), alle(datei(noten)));
        CHECK(meldung.gekuerzt == 1);
        CHECK(hart.kanaele[0].clips[1].startTakt == 64);
    }

    TEST_CASE("Loop MIDI 35c: Vorauswahl — Raster und die Tabelle der 128 Programme")
    {
        CHECK(vorschlag(datei({{0, 10, 60, 80}, {480, 490, 60, 80}})).schritteJeSchlag == 4);
        CHECK(vorschlag(datei({{0, 10, 60, 80}, {160, 170, 60, 80}, {320, 330, 60, 80}})).schritteJeSchlag == 3);
        CHECK(vorschlag(datei({{0, 10, 60, 80}, {60, 70, 60, 80}, {160, 170, 60, 80}})).schritteJeSchlag == 4);
        CHECK(vorschlag(datei({{0, 10, 60, 80}, {120, 130, 60, 80}, {160, 170, 60, 80}})).schritteJeSchlag == 12);
        CHECK(rasterAnteil(datei({{0, 10, 60, 80}, {121, 170, 60, 80}, {150, 170, 60, 80}, {240, 250, 60, 80}}), 4) == 0.75);
        QStringList fehlt;
        for (int programm = 0; programm < 128; ++programm)
        {
            if (findeInstrument(instrumentFuerProgramm(programm)) == nullptr) fehlt << instrumentFuerProgramm(programm);
            CHECK_FALSE(programmName(programm).isEmpty());
        }
        INFO(fehlt.join(QStringLiteral(", ")).toStdString());
        CHECK(fehlt.isEmpty());
        CHECK(instrumentFuerProgramm(-1) == QStringLiteral("grand_piano"));
        CHECK(programmName(0) == QStringLiteral("Acoustic Grand Piano"));
        CHECK(programmName(127) == QStringLiteral("Gunshot"));
        CHECK(schlagzeugName(35) == QStringLiteral("Kick 2"));
        CHECK(schlagzeugName(56) == QStringLiteral("Cowbell"));
        CHECK(schlagzeugName(81) == QStringLiteral("Open triangle"));
        CHECK(schlagzeugName(24) == QStringLiteral("Drum 24"));
    }

    TEST_CASE("Loop MIDI 35c: Spuren in einen offenen Loop (MI1 a)")
    {
        MidiDatei d = datei({{0, 480, 60, 80}, {1920, 2400, 64, 80}});
        d.tempo = {{0, 90.0}, {960, 70.0}};
        d.taktarten = {{0, 6, 8}};
        Loop ziel;
        ziel.bpm = 130.0;
        ziel.swing = 0.4;
        ziel.schlaegeJeTakt = 4;
        ziel.schritteJeSchlag = 3;
        Muster eigenes;
        eigenes.name = QStringLiteral("Piano");
        eigenes.art = MusterArt::Instrument;
        ziel.muster = {eigenes};
        ziel.kanaele.resize(1);
        ziel.kanaele[0].clips = {LoopClip(QStringLiteral("Piano"), 0, 1)};
        ziel.richte();
        const Loop vorher = ziel;

        MidiOptionen o = alle(d, ziel.schritteJeSchlag);
        CHECK(setzeSpurenEin(ziel, alsLoop(d, o).loop, 4) == 0);  // das Raster der Datei passt nicht
        CHECK(ziel == vorher);
        o.schlaegeJeTakt = ziel.schlaegeJeTakt;
        const Loop teil = alsLoop(d, o).loop;
        CHECK(setzeSpurenEin(ziel, teil, 4) == 1);
        CHECK(ziel.bpm == 130.0);
        CHECK(ziel.tempo.empty());
        REQUIRE(ziel.kanaele.size() == 2);
        CHECK(ziel.kanaele[1].clips[0].startTakt == 4);
        CHECK(ziel.kanaele[1].clips[0].muster == QStringLiteral("Piano_2"));
        const std::vector<Gespielt> toene = gespielt(ziel, ziel.kanaele[1]);
        REQUIRE(toene.size() == 2);
        CHECK(toene[1].anfang == doctest::Approx(4 * 12 + 4 * 3));  // vier Viertel spaeter: ein Viertel ist ein Schlag
        CHECK(swingVon(ziel, *ziel.findeMuster(QStringLiteral("Piano_2"))) == doctest::Approx(0.0));
    }

    TEST_CASE("Loop MIDI 35c Messfall: echte Dateien, die Zeit jeder Note")
    {
        const char* ordner = std::getenv("LUMIVIZ_MIDI_ORDNER");
        if (ordner == nullptr)
        {
            MESSAGE("LUMIVIZ_MIDI_ORDNER nicht gesetzt - nichts umgesetzt");
            return;
        }
        const char* ablage = std::getenv("LUMIVIZ_MIDI_LOOPS");
        for (const auto& eintrag : std::filesystem::recursive_directory_iterator(ordner))
        {
            if (eintrag.path().extension() != ".mid") continue;
            std::ifstream ein(eintrag.path(), std::ios::binary);
            const std::string inhalt{std::istreambuf_iterator<char>(ein), std::istreambuf_iterator<char>()};
            const auto d = liesMidi(inhalt);
            const std::string name = eintrag.path().stem().string();
            INFO(name);
            REQUIRE(d);
            const MidiOptionen o = vorschlag(*d);
            const auto [loop, m] = alsLoop(*d, o, QString::fromStdString(name));
            const Tempoachse achse = loop.zeitachse();
            double groesster = 0.0;
            std::size_t zahl = 0;
            std::size_t stimme = 0;
            for (const Kanal& kanal : loop.kanaele)
            {
                // je Anfang (auf den hundertsten Tick) und Hoehe ist die Note der Datei zu finden
                const QStringList namen = stimmenNamen(*d);
                stimme = static_cast<std::size_t>(namen.indexOf(kanal.name));
                REQUIRE(stimme < d->stimmen.size());
                std::multimap<int, double> anfaenge;
                for (const MidiNote& n : d->stimmen[stimme].noten) anfaenge.emplace(n.hoehe, msVon(*d, static_cast<double>(n.anfang)));
                std::map<int, std::vector<double>> je;
                for (const auto& [hoehe, ms] : anfaenge) je[hoehe].push_back(ms);
                for (auto& [hoehe, liste] : je) std::sort(liste.begin(), liste.end());
                for (const Gespielt& g : gespielt(loop, kanal))
                {
                    const double ms = achse.msBei(g.anfang);
                    const std::vector<double>& liste = je[g.hoehe];
                    const auto it = std::lower_bound(liste.begin(), liste.end(), ms);
                    double ab = 1e9;
                    if (it != liste.end()) ab = std::min(ab, std::abs(*it - ms));
                    if (it != liste.begin()) ab = std::min(ab, std::abs(*std::prev(it) - ms));
                    groesster = std::max(groesster, ab);
                    ++zahl;
                }
            }
            CHECK(groesster < 0.001);  // Millisekunden
            // das Schlagzeug wird ein Drum-Muster ohne Noten: seine Schlaege zaehlen hier nicht (S301, erste Banddatei)
            std::size_t toene = 0;
            for (const MidiStimme& s : d->stimmen)
                if (s.kanal != kSchlagzeugKanal) toene += s.noten.size();
            CHECK(zahl + static_cast<std::size_t>(m.ausserhalb + m.doppelt) == toene);
            MESSAGE(name << ": " << loop.muster.size() << " Muster, " << loop.durchlaufTakte() << " Takte zu " << loop.schlaegeJeTakt
                         << ", Raster " << loop.schritteJeSchlag << " (" << std::lround(100.0 * rasterAnteil(*d, loop.schritteJeSchlag))
                         << " %), Tempo " << loop.bpm << " mit " << loop.tempo.size() / 2 << " Wechseln, ausserhalb " << m.ausserhalb
                         << ", doppelt " << m.doppelt << ", gekuerzt " << m.gekuerzt << ", Soft " << m.softPedal << ", Zeitfehler "
                         << groesster << " ms");
            if (ablage != nullptr)
                CHECK(speichereLoop(loop, QDir(QString::fromLocal8Bit(ablage)).filePath(QString::fromStdString(name) + QStringLiteral(".lvloop"))));
        }
    }
}
