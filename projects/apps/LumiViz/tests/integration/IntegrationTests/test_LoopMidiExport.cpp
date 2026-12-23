/**
 ****************************************************************************************
 * @file   test_LoopMidiExport.cpp
 * @brief  Loop, Stufe 35f: ein Loop als MIDI-Datei — Schreiben, Export, hin und zurueck
 *         durch den Import, und ueber das Panel (docs/audio/Loop_Konzept.md §4r; ME1 a bis ME5 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton. Die Instrumente und Kits liest der Test vom Arbeitsordner aus. Der letzte Fall geht
 * durch das Panel wie im Programm (Knopf, Rechtsklick, Dateiwahl ersetzt); kein Fenster erscheint.
 * `LUMIVIZ_MIDI_EXPORT_BILD=<datei.png>` legt ein Bild des Panels ab und eines des Kanal-Menues
 * (`_menu`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "PappTon.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/MidiExport.hpp"
#include "loop/MidiFenster.hpp"
#include "loop/MidiLoop.hpp"
#include "loop/MidiSchreiben.hpp"
#include "loop/Taktachse.hpp"
#include "loop/Tonspeicher.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::loop;
using namespace lumi::loop::midi;

namespace
{

/// Wie in test_LoopMidiFenster: Generatoren und Dekodieren aus Pappe.
class ExportPappEngine : public papp::PappMischEngine
{
public:
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator*) override
    {
        Stream s;
        s.datei = QStringLiteral("<generator>");
        s.dauer = INT_MAX;
        s.haelt = true;
        m_streams.push_back(s);
        return letzter();
    }
    [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override { return std::vector<float>(200, 0.5f); }
};

/// Eine Note, wie sie klingt: Anfang und Dauer in Schritten ab dem Anfang des Loops.
struct Gespielt
{
    double anfang = 0.0;
    double dauer = 0.0;
    int hoehe = 60;
    double laut = 1.0;
};

std::vector<Gespielt> gespielt(const Loop& loop, const QString& kanalName)
{
    std::vector<Gespielt> aus;
    const int jeTakt = loop.schritteJeTakt();
    for (const Kanal& k : loop.kanaele)
    {
        if (k.name != kanalName) continue;
        for (const LoopClip& clip : k.clips)
        {
            const Muster* m = loop.findeMuster(clip.muster);
            if (m == nullptr || m->art != MusterArt::Instrument) continue;
            for (int r = 0; r < clip.wiederholungen; ++r)
                for (const Note& n : m->noten)
                    aus.push_back({static_cast<double>((clip.startTakt + r * m->takte) * jeTakt) + notenAnfang(n), notenDauer(n), n.hoehe,
                                   n.laut * m->laut});
        }
    }
    std::sort(aus.begin(), aus.end(), [](const Gespielt& a, const Gespielt& b) { return a.anfang != b.anfang ? a.anfang < b.anfang : a.hoehe < b.hoehe; });
    return aus;
}

/// Je Schlag eines Drum-Kanals: Schritt ab dem Anfang, Art der Rolle, Lautstaerke.
struct DrumSchlag
{
    int schritt = 0;
    QString art;
    double laut = 1.0;
};

std::vector<DrumSchlag> schlaege(const Loop& loop, const QString& kanalName)
{
    std::vector<DrumSchlag> aus;
    const int jeTakt = loop.schritteJeTakt();
    for (const Kanal& k : loop.kanaele)
    {
        if (k.name != kanalName) continue;
        for (const LoopClip& clip : k.clips)
        {
            const Muster* m = loop.findeMuster(clip.muster);
            if (m == nullptr || m->art != MusterArt::Drumkit) continue;
            for (int r = 0; r < clip.wiederholungen; ++r)
                for (std::size_t s = 0; s < m->zeilen.size() && s < m->spuren.size(); ++s)
                    for (std::size_t i = 0; i < m->zeilen[s].size(); ++i)
                        if (m->zeilen[s][i] > 0.0)
                            aus.push_back({(clip.startTakt + r * m->takte) * jeTakt + static_cast<int>(i), leseRolle(m->spuren[s].rolle)->art,
                                           m->zeilen[s][i]});
        }
    }
    std::sort(aus.begin(), aus.end(), [](const DrumSchlag& a, const DrumSchlag& b) { return a.schritt != b.schritt ? a.schritt < b.schritt : a.art < b.art; });
    return aus;
}

const Muster& erstesMuster(const Loop& loop, const QString& kanalName)
{
    for (const Kanal& k : loop.kanaele)
        if (k.name == kanalName && !k.clips.empty())
            if (const Muster* m = loop.findeMuster(k.clips[0].muster)) return *m;
    FAIL("kein Muster fuer " << kanalName.toStdString());
    static const Muster kLeer;
    return kLeer;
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

Spur spurAusKit(const DrumKit& kit, const char* art)
{
    const KitKlang* klang = kit.fuer(Rolle{QString::fromLatin1(art), 1});
    REQUIRE(klang != nullptr);
    return spurAusKitKlang(*klang);
}

/// Klavier (2 Takte, zweimal, mit Sustain, Expression, Una corda), Floete (1 Takt, dreimal ab Takt 2, mit Pitch), Drums
/// aus dem Kit `classic` (1 Takt, viermal), ein ausgeschalteter Kanal; 100 BPM, ab Takt 3 ein Sprung auf 120.
Loop probe()
{
    Loop loop;
    loop.tags.titel = QStringLiteral("Probe");
    loop.bpm = 100.0;
    loop.tempo = {{32.0, 100.0}, {32.0, 120.0}};

    Muster klavier;
    klavier.name = QStringLiteral("Klavier");
    klavier.art = MusterArt::Instrument;
    klavier.instrument = QStringLiteral("grand_piano");
    klavier.takte = 2;
    klavier.pan = 0.5;
    Note n1{0, 4, 60};
    n1.laut = 0.5;
    Note n2{2, 2, 64};
    n2.laut = 0.81;
    n2.versatzAnfang = 0.3;
    Note n3{5, 3, 67};
    n3.versatzEnde = -0.5;
    Note n4{16, 8, 48};
    n4.laut = 0.2;
    klavier.noten = {n1, n2, n3, n4};
    klavier.zeitspuren.von(Steuerspur::Sustain) = {{4.0, 0.0}, {4.0, 1.0}, {20.0, 1.0}, {20.0, 0.0}};
    klavier.zeitspuren.von(Steuerspur::Expression) = {{0.0, 1.0}, {8.0, 0.5}, {16.0, 0.5}, {16.0, 1.0}};
    klavier.zeitspuren.schalter = {{QStringLiteral("unaCorda"), {{8.0, 1.0}, {24.0, 0.0}}}};

    Muster floete;
    floete.name = QStringLiteral("Floete");
    floete.art = MusterArt::Instrument;
    floete.instrument = QStringLiteral("flute");
    floete.takte = 1;
    Note f1{0, 4, 72};
    Note f2{8, 8, 74};
    f2.laut = 0.6;
    floete.noten = {f1, f2};
    floete.zeitspuren.von(Steuerspur::Pitch) = {{4.0, 0.0}, {12.0, 1.0}};

    DrumKit kit;
    REQUIRE(holeKit(QStringLiteral("classic"), kit));
    Muster drums;
    drums.name = QStringLiteral("Drums");
    drums.art = MusterArt::Drumkit;
    drums.kit = QStringLiteral("classic");
    drums.takte = 1;
    drums.spuren = {spurAusKit(kit, "kick"), spurAusKit(kit, "snare"), spurAusKit(kit, "hat")};
    drums.zeilen = {std::vector<double>(16, 0.0), std::vector<double>(16, 0.0), std::vector<double>(16, 0.0)};
    drums.zeilen[0][0] = drums.zeilen[0][8] = 1.0;
    drums.zeilen[1][4] = drums.zeilen[1][12] = 0.7;
    for (std::size_t i = 0; i < 16; i += 2) drums.zeilen[2][i] = 0.5;

    loop.muster = {klavier, floete, drums};
    loop.kanaele = {{QStringLiteral("Klavier"), true, {{QStringLiteral("Klavier"), 0, 2}}},
                    {QStringLiteral("Floete"), true, {{QStringLiteral("Floete"), 1, 3}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("Drums"), 0, 4}}},
                    {QStringLiteral("Aus"), false, {{QStringLiteral("Floete"), 0, 1}}}};
    loop.kanaele[0].gainDb = -6.0;
    loop.richte();
    return loop;
}

}  // namespace

TEST_CASE("Loop MIDI 35f: Schreiben und Lesen geben dieselbe Datei")
{
    MidiDatei d;
    d.format = 1;
    d.spuren = 3;
    d.ticksJeViertel = 960;
    d.titel = "Titel mit Ümlaut";
    d.stimmen = {{1, 0, 0, "Piano", {{0, 960, 60, 100}, {0, 1920, 64, 90}, {960, 2880, 60, 1}}, {"lumiviz:instrument=grand_piano"}},
                 {2, 0, 2, "Mix", {{100, 200, 40, 127}}, {"lumiviz:instrument=bass", "lumiviz:kit=classic"}},
                 {2, 0, 9, "Mix", {{0, 240, 36, 80}, {480, 720, 38, 70}}, {"lumiviz:instrument=bass", "lumiviz:kit=classic"}}};
    MidiKanal piano;
    piano.regler = {{0, 7, 100}, {0, 101, 0}, {0, 100, 0}, {0, 6, 12}, {0, 38, 50}, {480, 64, 127}, {480, 64, 0}, {960, 11, 3}};
    piano.biegung = {{0, 0, -8192}, {500, 0, 8191}, {600, 0, 0}};
    piano.programme = {{0, 0, 5}, {1500, 0, 7}};
    MidiKanal bass;
    bass.kanal = 2;
    bass.programme = {{0, 0, 33}};
    MidiKanal leer;  // ein Kanal ohne Noten: seine Werte stehen in Spur 0
    leer.kanal = 5;
    leer.regler = {{10, 10, 0}};
    d.kanaele = {piano, bass, leer};
    d.tempo = {{0, 60'000'000.0 / 500'000.0}, {1920, 60'000'000.0 / 428'571.0}};
    d.taktarten = {{0, 3, 4}, {2880, 6, 8}};
    d.ende = 2880;

    const std::string bytes = schreibeMidi(d);
    MidiFehler fehler = MidiFehler::Keiner;
    const auto gelesen = liesMidi(bytes, &fehler);
    REQUIRE(gelesen);
    CHECK(fehler == MidiFehler::Keiner);
    CHECK(gelesen->titel == d.titel);
    CHECK(gelesen->stimmen == d.stimmen);
    CHECK(gelesen->kanaele == d.kanaele);
    CHECK(gelesen->tempo == d.tempo);
    CHECK(gelesen->taktarten == d.taktarten);
    CHECK(*gelesen == d);
    CHECK(bytes.substr(8, 6) == std::string("\0\x01\0\x03\x03\xC0", 6));  // Format 1, drei Spuren, 960
}

TEST_CASE("Loop MIDI 35f: ein Loop als MIDI und zurueck durch den Import")
{
    const Loop loop = probe();
    const MidiExport e = alsMidi(loop);
    const MidiDatei& d = e.datei;
    CHECK(e.meldungen == MidiExportMeldungen{});

    // --- die Datei: Spur 0 und je eingeschaltetem Kanal eine; Drums auf 10
    CHECK(d.titel == "Probe");
    CHECK(d.spuren == 4);
    REQUIRE(d.stimmen.size() == 3);
    CHECK(d.stimmen[0].name == "Klavier");
    CHECK(d.stimmen[0].kanal == 0);
    CHECK(d.stimmen[0].texte == std::vector<std::string>{"lumiviz:instrument=grand_piano"});
    CHECK(d.stimmen[1].kanal == 1);
    CHECK(d.stimmen[2].kanal == kSchlagzeugKanal);
    CHECK(d.stimmen[2].texte == std::vector<std::string>{"lumiviz:kit=classic"});
    CHECK(d.stimmen[0].noten.size() == 8);  // zwei Wiederholungen
    CHECK(d.stimmen[1].noten.size() == 6);  // drei
    CHECK(d.stimmen[2].noten.size() == 4 * (2 + 2 + 8));
    REQUIRE(d.tempo.size() == 2);
    CHECK(d.tempo[0].bpm == doctest::Approx(100.0));
    CHECK(d.tempo[1].tick == 32 * 240);
    CHECK(d.tempo[1].bpm == doctest::Approx(120.0));
    CHECK(d.taktarten == std::vector<MidiTaktart>{{0, 4, 4}});
    // Staerke v = round(127 · √laut): 0,5 → 90, 0,81 → 114, 1 → 127, 0,2 → 57
    CHECK(d.stimmen[0].noten[0].staerke == 90);
    // RPN 0 vor dem ersten Pitch Bend der Floete
    const MidiKanal* floete = d.findeKanal(0, 1);
    REQUIRE(floete != nullptr);
    const double bereich = [] {
        Instrument f;
        REQUIRE(holeInstrument(QStringLiteral("flute"), f));
        return pitchBereichHt(f);
    }();
    REQUIRE(bereich > 0.0);
    CHECK(std::count_if(floete->regler.begin(), floete->regler.end(), [](const MidiWert& w) { return w.nummer == 101; }) == 2);
    CHECK(floete->programme == std::vector<MidiWert>{{0, 0, programmFuer(QStringLiteral("flute"))}});

    // --- geschrieben und gelesen: dieselbe Datei
    const std::string bytes = schreibeMidi(d);
    const auto gelesen = liesMidi(bytes);
    REQUIRE(gelesen);
    CHECK(*gelesen == d);

    // --- durch den Import: dieselben Instrumente (ueber die Texte), dieselben Noten, Verlaeufe, Fader, Tempo
    MidiOptionen o = vorschlag(*gelesen);
    REQUIRE(o.stimmen.size() == 3);
    CHECK(o.stimmen[0].instrument == QStringLiteral("grand_piano"));
    CHECK(o.stimmen[1].instrument == QStringLiteral("flute"));
    CHECK(o.stimmen[2].kit == QStringLiteral("classic"));
    o.schritteJeSchlag = 4;
    const auto [wieder, m] = alsLoop(*gelesen, o);
    CHECK(m == MidiMeldungen{});
    CHECK(wieder.bpm == 100.0);
    REQUIRE(wieder.tempo.size() == 2);
    CHECK(wieder.tempo[0].stelle == doctest::Approx(32.0));
    CHECK(wieder.tempo[1].bpm == doctest::Approx(120.0));
    CHECK(wieder.tags.titel == QStringLiteral("Probe"));
    REQUIRE(wieder.kanaele.size() == 3);
    CHECK(wieder.kanaele[0].name == QStringLiteral("Klavier"));
    CHECK(std::abs(wieder.kanaele[0].gainDb - -6.0) < 0.1);
    CHECK(wieder.kanaele[1].gainDb == 0.0);
    CHECK(std::abs(erstesMuster(wieder, QStringLiteral("Klavier")).pan - 0.5) <= 1.0 / 63.0);

    double zeitFehler = 0.0;
    double staerkeFehler = 0.0;
    for (const QString& name : {QStringLiteral("Klavier"), QStringLiteral("Floete")})
    {
        const std::vector<Gespielt> vorher = gespielt(loop, name);
        const std::vector<Gespielt> nachher = gespielt(wieder, name);
        REQUIRE(vorher.size() == nachher.size());
        for (std::size_t i = 0; i < vorher.size(); ++i)
        {
            CHECK(nachher[i].hoehe == vorher[i].hoehe);
            zeitFehler = std::max({zeitFehler, std::abs(nachher[i].anfang - vorher[i].anfang),
                                   std::abs(nachher[i].anfang + nachher[i].dauer - vorher[i].anfang - vorher[i].dauer)});
            staerkeFehler = std::max(staerkeFehler, std::abs(std::sqrt(nachher[i].laut) - std::sqrt(vorher[i].laut)));
        }
    }
    MESSAGE("groesster Zeitfehler " << zeitFehler * 240.0 << " Ticks, Staerke " << staerkeFehler * 127.0 << " Stufen von 127");
    CHECK(zeitFehler <= 0.5 / 240.0 + 1e-9);   // ein halber Tick
    CHECK(staerkeFehler <= 0.5 / 127.0 + 1e-9);  // eine halbe Stufe

    // Drums: dieselben Schlaege mit denselben Rollen
    const std::vector<DrumSchlag> vorherSchlaege = schlaege(loop, QStringLiteral("Drums"));
    const std::vector<DrumSchlag> nachherSchlaege = schlaege(wieder, QStringLiteral("Drums"));
    REQUIRE(vorherSchlaege.size() == nachherSchlaege.size());
    for (std::size_t i = 0; i < vorherSchlaege.size(); ++i)
    {
        CHECK(nachherSchlaege[i].schritt == vorherSchlaege[i].schritt);
        CHECK(nachherSchlaege[i].art == vorherSchlaege[i].art);
        CHECK(std::abs(std::sqrt(nachherSchlaege[i].laut) - std::sqrt(vorherSchlaege[i].laut)) <= 0.5 / 127.0 + 1e-9);
    }

    // Verlaeufe: an jeder Stelle wie vorher (neben einem Sprung nicht genau auf ihm)
    const Muster& klavier = erstesMuster(wieder, QStringLiteral("Klavier"));
    const Muster& klavierVorher = erstesMuster(loop, QStringLiteral("Klavier"));
    const auto vergleiche = [&](const Muster& a, const Muster& b, Steuerspur spur, double von, double bis, double laenge, double grenze) {
        double fehler = 0.0;
        for (double x = von; x < bis; x += 0.25)
        {
            if (std::abs(x - std::round(x)) < 1e-9 && std::fmod(x, 4.0) == 0.0) continue;  // Spruenge liegen auf Schlaegen
            const double soll = kurveBei(b.zeitspuren.von(spur), std::fmod(x - von, laenge), spurVorgabe(spur));
            const double ist = kurveBei(a.zeitspuren.von(spur), x, spurVorgabe(spur));
            fehler = std::max(fehler, std::abs(ist - soll));
        }
        CHECK(fehler <= grenze);
        return fehler;
    };
    CHECK(vergleiche(klavier, klavierVorher, Steuerspur::Sustain, 0.0, 64.0, 32.0, 0.0) == 0.0);
    MESSAGE("Expression: groesster Fehler " << vergleiche(klavier, klavierVorher, Steuerspur::Expression, 0.0, 64.0, 32.0, 0.01));
    const Muster& floeteMuster = erstesMuster(wieder, QStringLiteral("Floete"));
    const Muster& floeteVorher = erstesMuster(loop, QStringLiteral("Floete"));
    // die Floete beginnt bei Takt 2 (Schritt 16); das Muster des Imports zaehlt ab dem Anfang des Loops
    MESSAGE("Pitch: groesster Fehler " << vergleiche(floeteMuster, floeteVorher, Steuerspur::Pitch, 16.0, 64.0, 16.0, 0.01 * bereich));
    REQUIRE(klavier.zeitspuren.schalter.size() == 1);
    const std::vector<SpurPunkt>& una = klavier.zeitspuren.schalter[0].punkte;
    CHECK(stufeBei(una, 7.5) == 0.0);
    CHECK(stufeBei(una, 8.5) == 1.0);
    CHECK(stufeBei(una, 24.5) == 0.0);
    CHECK(stufeBei(una, 40.5) == 1.0);  // zweite Wiederholung
}

TEST_CASE("Loop MIDI 35f: Swing und Tempo-Rampe — jede Note zur Zeit des Rechenkerns")
{
    Loop loop;
    loop.bpm = 90.0;
    loop.swing = 0.6;
    loop.tempo = {{0.0, 90.0, 3}, {32.0, 150.0, 3}};
    Muster m;
    m.name = QStringLiteral("Lauf");
    m.art = MusterArt::Instrument;
    m.instrument = QStringLiteral("flute");
    m.takte = 3;
    for (int s = 0; s < 48; ++s)
    {
        Note n{s, 1, 60 + s % 12};
        n.versatzAnfang = (s % 3) * 0.2;
        m.noten.push_back(n);
    }
    loop.muster = {m};
    loop.kanaele = {{QStringLiteral("Lauf"), true, {{QStringLiteral("Lauf"), 0, 1}}}};
    loop.richte();

    const MidiExport e = alsMidi(loop);
    const MidiDatei& d = e.datei;
    REQUIRE(d.stimmen.size() == 1);
    CHECK(d.tempo.size() == 33);  // je Schritt der Rampe eines, danach fest
    const Tempoachse achse = loop.zeitachse();
    double schrittFehler = 0.0;
    for (int k = 0; k <= 48; ++k) schrittFehler = std::max(schrittFehler, std::abs(msVon(d, k * 240.0) - achse.msBei(k)));
    double notenFehler = 0.0;
    for (std::size_t i = 0; i < m.noten.size(); ++i)
    {
        const Note& n = loop.muster[0].noten[i];
        const double schritt = n.schritt;
        const bool versetzt = n.schritt % 2 == 1;
        const double soll =
            achse.msBei(schritt) + (versetzt ? loop.swing * 0.5 * achse.schrittMsBei(schritt) : 0.0) + n.versatzAnfang * achse.schrittMsBei(schritt);
        notenFehler = std::max(notenFehler, std::abs(msVon(d, static_cast<double>(d.stimmen[0].noten[i].anfang)) - soll));
    }
    MESSAGE("Tempo-Rampe: Schritte bis " << schrittFehler << " ms, Noten bis " << notenFehler << " ms neben dem Rechenkern");
    CHECK(schrittFehler < 0.01);
    CHECK(notenFehler < 0.4);  // ein halber Tick bei 150 BPM: 0,21 ms
}

TEST_CASE("Loop MIDI 35f: Meldungen, ausgeschaltete Kanaele, ein Kanal allein, mehr als 15 Kanaele")
{
    Loop loop;
    Muster ton;
    ton.name = QStringLiteral("Ton");
    ton.art = MusterArt::Instrument;
    ton.instrument = QStringLiteral("flute");
    ton.takte = 1;
    Note a{0, 2, 60};
    a.artikulationen = 1;
    Note b{4, 2, 62};
    b.bend = {{0.0, 0.0}, {1.0, 2.0}};
    ton.noten = {a, b, Note{8, 2, 64}};
    ton.zeitspuren.von(Steuerspur::Vibrato) = {{0.0, 30.0}};
    Muster welle;
    welle.name = QStringLiteral("Welle");
    welle.art = MusterArt::Wave;
    welle.takte = 1;
    welle.wave.datei = QStringLiteral("gibt_es_nicht.wav");
    LoopClip mitHall(QStringLiteral("Ton"), 0, 2);
    mitHall.effekte.reihe = {ClipHall{true}};
    loop.muster = {ton, welle};
    loop.kanaele = {{QStringLiteral("Eins"), true, {mitHall}},
                    {QStringLiteral("Welle"), true, {{QStringLiteral("Welle"), 0, 1}}},
                    {QStringLiteral("Aus"), false, {{QStringLiteral("Ton"), 0, 1}}}};
    loop.richte();

    const MidiExport e = alsMidi(loop);
    MidiExportMeldungen erwartet;
    erwartet.waveClips = 1;
    erwartet.effekte = 1;
    erwartet.artikulationen = 2;  // je gespielte Note
    erwartet.saitenBend = 2;
    erwartet.andereSpuren = 1;
    CHECK(e.meldungen == erwartet);
    CHECK(exportTexte(e.meldungen).size() == 5);
    REQUIRE(e.datei.stimmen.size() == 1);  // die Welle traegt keine Noten, der ausgeschaltete Kanal fehlt
    CHECK(e.datei.stimmen[0].name == "Eins");

    // ein Kanal allein — auch ausgeschaltet
    const MidiExport allein = alsMidi(loop, QStringLiteral("Titel"), 2);
    REQUIRE(allein.datei.stimmen.size() == 1);
    CHECK(allein.datei.stimmen[0].name == "Aus");
    CHECK(allein.datei.titel == "Titel");
    CHECK(alsMidi(loop, {}, 1).datei.stimmen.empty());

    // 17 Kanaele mit Noten und Drums: 1 … 9, 11 … 16, dann wieder 1 und 2; die Drums auf 10
    Loop viele;
    viele.muster = {ton};
    Muster drums;
    drums.name = QStringLiteral("Drums");
    drums.art = MusterArt::Drumkit;
    drums.takte = 1;
    drums.spuren = {{QStringLiteral("Kick"), QStringLiteral("kit:kick")}};
    drums.zeilen = {std::vector<double>(16, 0.0)};
    drums.zeilen[0][0] = 1.0;
    viele.muster.push_back(drums);
    for (int i = 0; i < 17; ++i) viele.kanaele.push_back({QStringLiteral("K%1").arg(i), true, {{QStringLiteral("Ton"), 0, 1}}});
    viele.kanaele.push_back({QStringLiteral("Drums"), true, {{QStringLiteral("Drums"), 0, 1}}});
    viele.richte();
    const MidiExport v = alsMidi(viele);
    CHECK(v.meldungen.geteilteKanaele == 2);
    REQUIRE(v.datei.stimmen.size() == 18);
    std::vector<int> kanaele;
    for (const MidiStimme& s : v.datei.stimmen) kanaele.push_back(s.kanal);
    CHECK(kanaele == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 0, 1, 9});
    CHECK(v.datei.stimmen.back().noten.at(0).hoehe == 36);  // Kick auf seiner Taste
}

TEST_CASE("Loop MIDI 35f: das Programm nach dem Instrument")
{
    CHECK(programmFuer(QStringLiteral("grand_piano")) == 0);
    CHECK(programmFuer(QStringLiteral("flute")) == 72);  // das erste der Tabelle, das zur Floete fuehrt (Piccolo)
    CHECK(programmFuer(QStringLiteral("finger_bass")) == 33);
    CHECK(programmFuer(QStringLiteral("gibt_es_nicht")) == 0);
    // die Rolle einer Taste und zurueck
    CHECK(rolleDerTaste(42) == Rolle{QStringLiteral("hat"), 1});
    CHECK(rolleDerTaste(46) == Rolle{QStringLiteral("open hat"), 1});
}

TEST_CASE("Loop MIDI 35f: Export MIDI... und Export track as MIDI... im Panel, Speichern schlaegt den Namen der MIDI-Datei vor")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());

    const QString org = QCoreApplication::organizationName();
    const QString appName = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopMidiExport"));
    QSettings().clear();
    ServiceContainer dienste;
    dienste.registerSingleton<IAudioEngine>([](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new ExportPappEngine); });
    dienste.registerSingleton<IAudioPlayer>([](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new papp::PappPlayer); });
    dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });

    QString antwort;
    QString vorschlag;
    QString filter;
    bool speichern = false;
    QString waehle;
    QStringList meldungen;
    Taktachse::setzeDateiwahlFuerTests([&](bool s, const QString&, const QString& v, const QString& f) {
        speichern = s;
        vorschlag = v;
        filter = f;
        return antwort;
    });
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& dialog) {
        if (auto* box = qobject_cast<QMessageBox*>(&dialog)) meldungen << box->text();
        // das Fenster des Imports: so, wie es vorschlaegt
        return static_cast<int>(qobject_cast<MidiFenster*>(&dialog) != nullptr ? QDialog::Accepted : QDialog::Rejected);
    });
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        QString bild = qEnvironmentVariable("LUMIVIZ_MIDI_EXPORT_BILD");
        if (!bild.isEmpty())
        {
            bild.insert(bild.lastIndexOf(QLatin1Char('.')), QStringLiteral("_menu"));
            menue.adjustSize();
            CHECK(menue.grab().save(bild));
        }
        for (QAction* a : menue.actions())
            if (a->text() == waehle) return a;
        return nullptr;
    });

    {
        LoopPanel panel(dienste);  // nicht gezeigt
        panel.resize(1100, 320);
        auto* knopf = panel.findChild<QPushButton*>(QStringLiteral("loopExportMidi"));
        REQUIRE(knopf != nullptr);
        CHECK(knopf->text() == QStringLiteral("Export MIDI..."));
        knopf->click();  // ohne Loop: nichts
        CHECK(vorschlag.isEmpty());

        // --- die Probe als MIDI-Datei, ohne Titel: der Import nimmt den Namen der Datei
        Loop quelle = probe();
        quelle.tags.titel.clear();
        const std::string bytes = schreibeMidi(alsMidi(quelle).datei);
        const QString midiPfad = ordner.filePath(QStringLiteral("meine probe.mid"));
        {
            QFile f(midiPfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(bytes.data(), static_cast<qint64>(bytes.size()));
        }
        QSettings().setValue(QStringLiteral("loop/lastDir"), ordner.path());
        REQUIRE(panel.ladeMidi(midiPfad));
        CHECK(panel.loop().tags.titel == QStringLiteral("meine probe"));
        CHECK(panel.vorschlagName() == QStringLiteral("meine probe"));
        REQUIRE(panel.loop().kanaele.size() == 3);
        CHECK(panel.loop().findeMuster(panel.loop().kanaele[1].clips[0].muster)->instrument == QStringLiteral("flute"));

        if (QString bild = qEnvironmentVariable("LUMIVIZ_MIDI_EXPORT_BILD"); !bild.isEmpty()) CHECK(panel.grab().save(bild));

        // --- Save As...: der Name der MIDI-Datei im letzten Ordner der Loops
        antwort.clear();
        panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"))->click();
        CHECK(speichern);
        CHECK(QFileInfo(vorschlag) == QFileInfo(ordner.filePath(QStringLiteral("meine probe.lvloop"))));

        // --- Export MIDI...: der Name des Loops, Filter MIDI; die Datei liest sich wie die Quelle
        antwort = ordner.filePath(QStringLiteral("export.mid"));
        knopf->click();
        CHECK(speichern);
        CHECK(QFileInfo(vorschlag).fileName() == QStringLiteral("meine probe.mid"));
        CHECK(filter.contains(QStringLiteral("*.mid")));
        CHECK(meldungen.isEmpty());  // nichts weggelassen
        QString meldung;
        const auto exportiert = liesMidiDatei(antwort, &meldung);
        INFO(meldung.toStdString());
        REQUIRE(exportiert);
        CHECK(exportiert->stimmen.size() == 3);
        CHECK(exportiert->titel == "meine probe");

        // --- Export track as MIDI... am Namen der Floete: vorgeschlagen im Ordner des letzten Exports
        waehle = QStringLiteral("Export track as MIDI...");
        antwort = ordner.filePath(QStringLiteral("floete"));  // ohne Endung: .mid kommt dazu
        Taktachse* achse = panel.taktachse();
        achse->resize(1100, 300);
        const QPoint ort(10, achse->clipRechteck(1, 0).center().y());
        QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, achse->mapToGlobal(ort));
        QCoreApplication::sendEvent(achse, &ereignis);
        CHECK(QFileInfo(vorschlag) == QFileInfo(ordner.filePath(QStringLiteral("meine probe - Floete.mid"))));
        const auto spur = liesMidiDatei(antwort + QStringLiteral(".mid"));
        REQUIRE(spur);
        REQUIRE(spur->stimmen.size() == 1);
        CHECK(spur->stimmen[0].name == "Floete");

        // --- Save: danach gilt die Datei, nicht mehr der Name des MIDI
        antwort = ordner.filePath(QStringLiteral("gespeichert.lvloop"));
        panel.findChild<QPushButton*>(QStringLiteral("loopSave"))->click();
        CHECK(panel.datei() == antwort);
        antwort.clear();
        panel.findChild<QPushButton*>(QStringLiteral("loopSaveAs"))->click();
        CHECK(QFileInfo(vorschlag) == QFileInfo(ordner.filePath(QStringLiteral("gespeichert.lvloop"))));
        CHECK(panel.vorschlagName() == QStringLiteral("gespeichert"));
    }

    Taktachse::setzeDateiwahlFuerTests({});
    lumi::ui::setzeDialogBeobachterFuerTests({});
    lumi::ui::setzeMenueBeobachterFuerTests({});
    tonspeicher().leere();
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(appName);
}
