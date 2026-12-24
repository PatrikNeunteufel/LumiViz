/**
 ****************************************************************************************
 * @file   test_LoopZupfKern.cpp
 * @brief  Tests: die App spielt den Kern `pluckedString` mit Saitensatz (Stufe 34k-8e, ZG2 a, EX1 a)
 *
 * @details
 * - 34k-8e-1 (S240): ein Instrument mit einer Kern-Schicht, deren Kern einen Saitensatz kann (Gitarre, Laute, Oud),
 *   uebernimmt leere Saiten, Mensur, bundlos und die Grenze der Buende aus dem Kern (`uebernimmKernSaiten`); die Datei
 *   traegt davon nur Capo, Saitenwahl und Strum; greifbar ist eine Note bis zur Grenze des Instruments.
 * - 34k-8e-2 (S240): der Auftrag aus der Angabe des Tons (`auftragAmSteg`) gleicht einem von Hand gebauten — Richtung,
 *   Palm mute, Tapping, Flageolett (Bund an der gegriffenen Stelle), Kette mit Legato und Slide, Bend und Vibrato als Spuren,
 *   Einsatz, Versatz, Harfe ohne Spielweise; der Ton der App ist Bit fuer Bit der Ton des Kerns mit diesem Auftrag; die
 *   Spuren im Editor nach der Auskunft des Kerns (EX1 a).
 * - 34k-8e-3 (S240): das Instrument als eigene Datei, geladen wie im Programm, durch Planung (Saitenwahl, Kette als ein Ton
 *   `:p1`) und Rechenkern; die Glieder spielen ohne Schicht mit Own note nichts, eine Note ueber der Grenze bekommt keine Saite.
 * - 34k-8f-1 (S240): der Instrument-Editor mit einer Laute des Kerns — acht Tab-Linien, Bund tippen bis zur Grenze des
 *   Instruments (12, mit Capo darunter); `LUMIVIZ_EDITOR_KERN_BILD=<datei.png>` legt ein Bild ab.
 * - 34k-8f-2 (S240, GR1 a): Waechter — zu jedem Instrument des Kerns mit Saitensatz gibt es eine mitgelieferte Sammlung
 *   mit genau seiner Stimmung; nur Griffbilder in der Grenze (mit Capo weniger); das Fenster Chords mit einer Laute des
 *   Kerns. `LUMIVIZ_CHORD_KERN_BILD=<datei.png>` legt ein Bild ab.
 * - 34k-8f-3 (S240, Skizze gebilligt): der Creator mit einer Laute des Kerns — die Zeile Tuning nennt den Kern und sperrt
 *   seinen Satz, Capo und String choice bleiben (gespeichert und wieder geladen), kein Tremolo arm, Frets 12; Play as
 *   Hammer-on spielt zwei Noten. `LUMIVIZ_CREATOR_KERN_BILD=<datei.png>` legt ein Bild ab.
 * - 34k-8g-1 (S241): Messfall `LUMIVIZ_8G_MESSUNG=<datei.md>` — alle Spielweisen (Down, Up, Palm mute, Flageolett, Tapping,
 *   Hammer-on, Pull-off, Slide, Bend, Vibrato, Strum Down / Up, mit Capo) an Gitarre, Laute, Oud ueber Planung und Rechenkern:
 *   Lautheit, Spitze, Rechenzeit; ohne Variable nur eine Meldung.
 * - GS-5-1 (S258, GS12 a): die Schalter-Spuren eines Musters setzen die Spuren des Kerns am Anfang jeder Note — die Pedale der
 *   Harfe; ohne Punkte heisst jeder Ton wie bisher.
 * - GS-5-4 (S259, GS13 a): *Harmonic* an der Harfe — die Planung gibt den Teilton 2 (Name `:h2`, Auftrag an den Kern).
 * - GS-5-5 (S259, GS14 a): *Let ring* an der Harfe — bis zum naechsten Zupf derselben Saite unter dem Diagramm oder zum
 *   Wechsel ihres Pedals, wie der Saitenplan ueber die Naht des Durchlaufs.
 * - GS-5-3 (S258, GS15 a): der Instrument-Editor mit der Spur Pedals der Harfe — Wechsel, Vorschlag, rote Noten, das
 *   Fenster ueber einen Klick in die Spur. `LUMIVIZ_HARFE_PEDALE_BILD=<datei.png>` legt ein Bild ab.
 * - S304 (31g, RG1 a, RG2 a): die Register des Cembalos — Auskunft, das Manual an der Note durch Datei, Planung und Ton, stumm
 *   ohne Register; der Instrument-Editor mit den fuenf Spuren, dem Menue Manual und der Hinweiszeile.
 *   `LUMIVIZ_CEMBALO_REGISTER_BILD=<datei.png>` legt ein Bild ab.
 *
 * Ohne Fenster; die Faelle 8e-2 rechnen Toene des Kerns mit Koerper (einige Sekunden).
 ****************************************************************************************
 */
#include <doctest.h>

#include "ZupfInstrument.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "loop/Soundboard.hpp"
#include "LoopOhneEngine.hpp"  // klaengeOhneEngine
#include "loop/Chord.hpp"
#include "loop/ChordWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/StringRow.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringPlan.hpp"
#include "loop/BridgeTone.hpp"
#include "loop/StrumRow.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include "UI/widgets/Bedienhilfe.hpp"
#include "InstrumentModels/pluck/Pedals.hpp"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QSettings>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>

#include "AudioCore/Loudness.hpp"
#include "loop/Articulation.hpp"
#include "loop/TimeLane.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using lumi::loop::Instrument;
using lumi::loop::Saitensatz;

TEST_CASE("Loop 34k-8e-1 Saitensatz aus dem Kern (ZG2 a)")
{
    const QJsonObject inst = zupftest::gestimmteInstrumente();

    // Gitarre, Laute, Oud: der Satz des Kerns, Capo, Saitenwahl und Strum bleiben
    struct Fall
    {
        const char* name;
        int buende;
        bool bundlos;
        double mensurMm;
    };
    for (const Fall& f : {Fall{"classical_guitar", 19, false, 650.0}, Fall{"lute", 12, false, 625.0}, Fall{"oud", 16, true, 600.0}})  // Oud GS7-3-1 a (S260)
    {
        CAPTURE(f.name);
        Instrument i = zupftest::zupfInstrument(f.name, inst, QStringLiteral("lib:") + QString::fromLatin1(f.name));
        REQUIRE(lumi::loop::saitenVomKern(i));
        const lumi::core_models::CoreStringSet satz = lumi::loop::kernSaitensatz(i);
        REQUIRE(satz.isStringSet());
        CHECK_FALSE(i.saiten.istSaiteninstrument());  // die Hilfe uebernimmt nicht selbst
        i.saiten.capo = 2;
        i.saiten.wahl = lumi::loop::Saitenwahl::Hand;
        i.saiten.strum.spreadMs = 12.0;
        i.saiten.hebelRunterHt = 2.0;  // ein Hebel, den der Kern nicht hat, faellt weg
        i.saiten.leer = {40, 45};      // was die Datei sonst nennt, geht unter
        lumi::loop::uebernimmKernSaiten(i);
        CHECK(i.saiten.leer == satz.openStrings);
        CHECK(i.saiten.mensurMm == doctest::Approx(f.mensurMm));
        CHECK(i.saiten.bundlos == f.bundlos);
        CHECK(i.saiten.buende == f.buende);
        CHECK(i.saiten.hebelRunterHt == 0.0);
        CHECK(i.saiten.hebelHochHt == 0.0);
        CHECK(i.saiten.capo == 2);
        CHECK(i.saiten.wahl == lumi::loop::Saitenwahl::Hand);
        CHECK(i.saiten.strum.spreadMs == doctest::Approx(12.0));

        // die Datei: nur Capo, Saitenwahl, Strum; gelesen ist es dasselbe Instrument
        const QJsonObject o = lumi::loop::alsJson(i);
        const QJsonObject saiten = o.value(QStringLiteral("strings")).toObject();
        CHECK(saiten.contains(QStringLiteral("capo")));
        CHECK(saiten.contains(QStringLiteral("stringChoice")));
        CHECK(saiten.contains(QStringLiteral("strum")));
        for (const char* weg : {"open", "scale", "fretless", "tremoloDown", "tremoloUp"})
        {
            CAPTURE(weg);
            CHECK_FALSE(saiten.contains(QString::fromLatin1(weg)));
        }
        Instrument gelesen;
        REQUIRE(lumi::loop::ausJson(o, gelesen));
        CHECK(gelesen.saiten == i.saiten);
        CHECK(gelesen == i);

        // greifbar bis zur Grenze des Instruments, gezaehlt ohne Capo; mit Capo 2 bleiben buende − 2 Buende darueber
        const int hoechste = static_cast<int>(satz.openStrings.size()) - 1;
        const int leer = satz.openStrings.back();
        CHECK(lumi::loop::hoechsterBund(i.saiten) == f.buende - 2);
        CHECK(lumi::loop::greifbarAuf(i.saiten, hoechste, leer + f.buende));
        CHECK_FALSE(lumi::loop::greifbarAuf(i.saiten, hoechste, leer + f.buende + 1));
        i.saiten.capo = 0;
        CHECK(lumi::loop::greifbarAuf(i.saiten, hoechste, leer + f.buende));
        CHECK_FALSE(lumi::loop::greifbarAuf(i.saiten, hoechste, leer + f.buende + 1));
        // ein kuenstliches Flageolett nur, solange der Knoten auf dem Griffbrett liegt
        CHECK(lumi::loop::flageolettAuf(i.saiten, hoechste, leer + f.buende).teilton > 0);
        CHECK(lumi::loop::flageolettAuf(i.saiten, hoechste, leer + f.buende + 1).teilton == 0);
    }

    // Harfe und Cembalo: kein Saitensatz des Kerns — die Saiten bleiben, wie sie sind
    for (const char* name : {"concert_harp", "harpsichord"})
    {
        CAPTURE(name);
        Instrument i = zupftest::zupfInstrument(name, inst, {});
        CHECK_FALSE(lumi::loop::saitenVomKern(i));
        CHECK_FALSE(lumi::loop::kernSaitensatz(i).isStringSet());
        lumi::loop::uebernimmKernSaiten(i);
        CHECK(i.saiten == Saitensatz{});
    }

    // ein Instrument ohne Kern: keine Grenze des Instruments, 24 Buende ab dem Capo wie bisher
    Saitensatz gitarre;
    gitarre.leer = {40, 45, 50, 55, 59, 64};
    gitarre.capo = 3;
    CHECK(lumi::loop::hoechsterBund(gitarre) == lumi::loop::kBuendeMax);
    CHECK(lumi::loop::greifbarAuf(gitarre, 5, 64 + 3 + lumi::loop::kBuendeMax));
    CHECK_FALSE(lumi::loop::greifbarAuf(gitarre, 5, 64 + 3 + lumi::loop::kBuendeMax + 1));

    // die Saitenwahl haelt sich an die Grenze: auf der Laute liegt E5 (76) auf keiner Saite in 12 Buenden
    Instrument laute = zupftest::zupfInstrument("lute", inst, {});
    lumi::loop::uebernimmKernSaiten(laute);
    const int hoechsteLeer = laute.saiten.leer.back();
    bool irgendwo = false;
    for (int s = 0; s < laute.saiten.anzahl(); ++s) irgendwo = irgendwo || lumi::loop::greifbarAuf(laute.saiten, s, hoechsteLeer + 13);
    CHECK_FALSE(irgendwo);
}

namespace
{
namespace lk = lumi::core_models;

/// Eine Note wie `kern::einzelnote` bei 48 kHz, gehalten `ende` Frames, auf `saite` am `bund`.
lk::ToneJob note(int hoehe, int saite, int bund, lk::Frames ende = 48000, int stufe = 0)
{
    lk::ToneJob a = lk::singleNote(hoehe, lumi::loop::tonHz(hoehe), stufe, ende, 0, 48000.0);
    a.notes.front().stringIndex = saite;
    a.notes.front().fret = bund;
    return a;
}

/// Ein gebundenes Glied hinter der letzten Note: die vorige endet bei `beginn`.
void glied(lk::ToneJob& a, lk::Frames beginn, int hoehe, int bund, lk::Slur bindung)
{
    lk::ChainNote n = a.notes.back();
    a.notes.back().end = beginn;
    n.start = beginn;
    n.note = hoehe;
    n.hz = lumi::loop::tonHz(hoehe);
    n.fret = bund;
    n.slur = bindung;
    n.tapped = false;
    n.partial = 1;
    a.notes.push_back(n);
}
}  // namespace

TEST_CASE("Loop 34k-8e-2 Auftrag aus der Angabe des Tons (ZG1 a, ZG3 b)")
{
    using lumi::loop::TonAngabe;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    Instrument gitarre = zupftest::zupfInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    lumi::loop::uebernimmKernSaiten(gitarre);
    REQUIRE(gitarre.saiten.leer == std::vector<int>{40, 45, 50, 55, 59, 64});
    const lumi::loop::Schicht& s = gitarre.schichten.front();
    REQUIRE(lumi::loop::kernSpieltSaiten(s));
    REQUIRE(lumi::loop::folgtDerSaite(s));
    const auto auftrag = [&](const TonAngabe& a, int ton, std::int64_t einsatz = 0) {
        return lumi::loop::auftragAmSteg(gitarre, s, ton, lumi::loop::tonHz(ton), &a, 48000, einsatz, 48000, 48000);
    };
    TonAngabe g;  // G-Saite (3), 2. Bund
    g.instrument = QStringLiteral("x");
    g.hoehe = 57;
    g.dauerMs = 1000;
    g.saite = 3;

    SUBCASE("Down, Up, Palm mute, Tapping")
    {
        CHECK(auftrag(g, 57) == note(57, 3, 2));
        TonAngabe up = g;
        up.richtung = lumi::loop::Richtung::Auf;
        lk::ToneJob e = note(57, 3, 2);
        e.notes.front().direction = lk::StrokeDirection::Up;
        CHECK(auftrag(up, 57) == e);
        TonAngabe pm = g;
        pm.artikulationen = lumi::loop::kPalmMute | lumi::loop::kTapping;
        e = note(57, 3, 2);
        e.notes.front().damped = true;
        e.notes.front().tapped = true;
        CHECK(auftrag(pm, 57) == e);
    }
    SUBCASE("Flageolett: der Bund zaehlt die gegriffene Stelle")
    {
        TonAngabe h = g;  // E-Saite (5), natuerlich am 12. Bund: klingt 76, gegriffen leer
        h.saite = 5;
        h.hoehe = 76;
        h.teilton = 2;
        lk::ToneJob e = note(76, 5, 0);
        e.notes.front().partial = 2;
        CHECK(auftrag(h, 76) == e);
        h.hoehe = 64 + 2 + 19;  // gegriffen am 2. Bund, Teilton 3
        h.teilton = 3;
        e = note(85, 5, 2);
        e.notes.front().partial = 3;
        CHECK(auftrag(h, 85) == e);
    }
    SUBCASE("Kette: Hammer-on, dann Slide zurueck; Stufe; Einsatz; Versatz")
    {
        TonAngabe k = g;
        k.anschlagStufe = -6;
        k.verlauf = {{250, 59, false}, {500, 57, true}, {1200, 60, false}};  // der letzte liegt hinter dem Ende
        lk::ToneJob e = note(57, 3, 2, 48000, -6);
        glied(e, 12000, 59, 4, lk::Slur::Legato);
        glied(e, 24000, 57, 2, lk::Slur::Slide);
        CHECK(auftrag(k, 57) == e);
        CHECK(lk::checkJob(auftrag(k, 57)).empty());
        // die Schicht setzt 100 ms spaeter ein: die Wechsel ruecken nach vorn, das Ende zaehlt ab dem Einsatz
        e = note(57, 3, 2, 48000, -6);
        glied(e, 12000 - 4800, 59, 4, lk::Slur::Legato);
        glied(e, 24000 - 4800, 57, 2, lk::Slur::Slide);
        CHECK(auftrag(k, 57, 4800) == e);
        // eine versetzte Schicht: ohne Saite und Bund, die Kette um den Versatz hoeher
        e = note(69, -1, -1, 48000, -6);
        glied(e, 12000, 71, -1, lk::Slur::Legato);
        glied(e, 24000, 69, -1, lk::Slur::Slide);
        CHECK(auftrag(k, 69) == e);
        // Palm mute bleibt ueber die Kette liegen, ein getippter Kopf bindet die Glieder nicht an
        k.artikulationen = lumi::loop::kPalmMute | lumi::loop::kTapping;
        const lk::ToneJob mit = auftrag(k, 57);
        REQUIRE(mit.notes.size() == 3);
        CHECK(mit.notes[0].tapped);
        CHECK(mit.notes[1].damped);
        CHECK_FALSE(mit.notes[1].tapped);
    }
    SUBCASE("Bend und Vibrato als Spuren, Pitch nicht")
    {
        TonAngabe b = g;
        b.biegung = {{0, 0}, {200, 4}};
        b.vibrato = {{100, 30}};
        b.tonhoehe = {{0, 100}};
        b.kernSpuren = {};
        lk::ToneJob e = note(57, 3, 2);
        e.lanes.push_back({std::string(lk::lane::kBend), {{0, 0.0}, {9600, 200.0}}});
        e.lanes.push_back({std::string(lk::lane::kVibrato), {{4800, 30.0}}});
        CHECK(auftrag(b, 57) == e);
    }
    SUBCASE("Harfe: Saite und Bund liest sie nicht, Spielweise und Kette gibt es nicht")
    {
        const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, {});
        const lumi::loop::Schicht& h = harfe.schichten.front();
        CHECK_FALSE(lumi::loop::kernSpieltSaiten(h));
        CHECK_FALSE(lumi::loop::folgtDerSaite(h));
        TonAngabe a = g;
        a.richtung = lumi::loop::Richtung::Auf;
        a.verlauf = {{250, 59, false}};
        a.biegung = {{0, 0}, {200, 4}};
        CHECK(lumi::loop::auftragAmSteg(harfe, h, 57, lumi::loop::tonHz(57), &a, 48000, 0, 48000, 48000) ==
              lk::singleNote(57, lumi::loop::tonHz(57), 0, 48000, 0, 48000.0));
    }
    SUBCASE("Spuren im Editor nach der Auskunft des Kerns (EX1 a)")
    {
        CHECK_FALSE(lumi::loop::traegtSpur(gitarre, lumi::loop::Steuerspur::Expression));
        CHECK_FALSE(lumi::loop::traegtSpur(gitarre, lumi::loop::Steuerspur::Pitch));
        CHECK(lumi::loop::traegtSpur(gitarre, lumi::loop::Steuerspur::Vibrato));
        CHECK_FALSE(lumi::loop::traegtSpur(gitarre, lumi::loop::Steuerspur::Sustain));
        // eine Schicht mit Own note daneben traegt sie wie bisher
        Instrument mit = gitarre;
        mit.schichten.push_back(lumi::loop::Schicht{});
        CHECK(lumi::loop::traegtSpur(mit, lumi::loop::Steuerspur::Expression));
        CHECK(lumi::loop::traegtSpur(mit, lumi::loop::Steuerspur::Pitch));
    }
}

TEST_CASE("Loop 34k-8e-2 der Ton der App ist der Ton des Kerns (Bit fuer Bit)")
{
    using lumi::loop::TonAngabe;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    Instrument gitarre = zupftest::zupfInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    lumi::loop::uebernimmKernSaiten(gitarre);
    const lumi::loop::Schicht& s = gitarre.schichten.front();
    const std::shared_ptr<const lumi::core_models::ToneCore> kern = lumi::loop::tonkernFuer(s);
    REQUIRE(kern != nullptr);
    const std::shared_ptr<const lumi::loop::BodenImKlang> boden = lumi::loop::bodenVon(s.koerper);
    REQUIRE(boden != nullptr);
    constexpr int kRate = 48000;
    const auto grenze = static_cast<std::int64_t>(lumi::loop::kTonMaxSekunden * kRate);

    TonAngabe g;
    g.instrument = QStringLiteral("x");
    g.hoehe = 57;
    g.dauerMs = 1000;
    g.saite = 3;
    TonAngabe kette = g;  // Hammer-on, Slide, Bend und Vibrato, mit Up und Palm mute
    kette.richtung = lumi::loop::Richtung::Auf;
    kette.artikulationen = lumi::loop::kPalmMute;
    kette.verlauf = {{250, 59, false}, {500, 57, true}};
    kette.biegung = {{600, 0}, {800, 4}};
    kette.vibrato = {{0, 20}};
    TonAngabe flageolett = g;
    flageolett.saite = 5;
    flageolett.hoehe = 76;
    flageolett.teilton = 2;
    for (const TonAngabe* a : {&g, &kette, &flageolett})
    {
        CAPTURE(a->hoehe);
        CAPTURE(a->verlauf.size());
        lumi::core_models::ToneJob auftrag =
            lumi::loop::auftragAmSteg(gitarre, s, a->hoehe, lumi::loop::tonHz(a->hoehe), a, std::llround(a->dauerMs * kRate / 1000.0), 0, kRate, kRate);
        auftrag.bridge = boden->steg;
        std::vector<float> soll = lumi::core_models::resample(lumi::loop::rechneStegTon(*kern, auftrag, *boden, grenze).stereo, 2, kRate, kRate);
        const lumi::loop::Klang ist = lumi::loop::rendereTon(gitarre, *a, kRate);
        REQUIRE(ist.frames() > kRate);
        CHECK(ist.daten == soll);
        MESSAGE(a->hoehe << " mit " << a->verlauf.size() << " Wechseln: " << static_cast<double>(ist.frames()) / kRate << " s");
    }
    // die Spielweise erreicht den Ton: Up, die Kette und das Flageolett klingen anders als die Note selbst
    const lumi::loop::Klang note = lumi::loop::rendereTon(gitarre, g, kRate);
    TonAngabe up = g;
    up.richtung = lumi::loop::Richtung::Auf;
    CHECK(lumi::loop::rendereTon(gitarre, up, kRate).daten != note.daten);
    CHECK(lumi::loop::rendereTon(gitarre, kette, kRate).daten != note.daten);
}

TEST_CASE("Loop 34k-8e-3 das Instrument im Programm: Datei, Planung, Rechenkern")
{
    using namespace lumi::loop;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;

    // die Datei: gespeichert ohne den Satz, geladen mit dem Satz des Kerns
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    Instrument gitarre = zupftest::zupfInstrument("classical_guitar", inst, QStringLiteral("lib:classical_guitar"));
    uebernimmKernSaiten(gitarre);
    REQUIRE(speichereInstrument(gitarre, ordner.filePath(QStringLiteral("kern_gitarre.lvinst"))));
    const QString name = QStringLiteral("user:kern_gitarre");
    Instrument geladen;
    REQUIRE(holeInstrument(name, geladen));
    Instrument erwartet = gitarre;  // das Laden setzt Name und Titel aus der Datei
    erwartet.name = name;
    erwartet.titel = QStringLiteral("kern_gitarre");
    CHECK(geladen == erwartet);
    const InstrumentVon auskunft = instrumentAuskunft();
    CHECK(auskunft(name).saiten == gitarre.saiten);
    CHECK(auskunft(name).stufeImNamen);

    // ein Lauf: A3 auf der G-Saite, Hammer-on auf H3, Slide zurueck; dazu C6 — ueber dem 19. Bund der E-Saite
    Loop loop;  // 120 BPM: ein Schritt 125 ms
    Muster m;
    m.name = QStringLiteral("Lauf");
    m.art = MusterArt::Instrument;
    m.instrument = name;
    m.takte = 1;
    Note hammer{2, 2, 59};
    hammer.artikulationen = kLegato;
    Note slide{4, 4, 57};
    slide.artikulationen = kSlide;
    m.noten = {Note{0, 2, 57}, hammer, slide, Note{10, 4, 84}};
    loop.muster.push_back(m);
    loop.kanaele = {{QStringLiteral("Gitarre"), true, {{m.name, 0, 1}}}};
    loop.richte();

    const std::vector<ClipToene> toene = toeneImKanal(loop, 0, auskunft);
    REQUIRE(toene.size() == 1);
    REQUIRE(toene[0].size() == 1);
    const std::vector<GeplanterTon>& runde = toene[0][0];
    REQUIRE(runde.size() == 4);
    REQUIRE(runde[0].zusatz.size() == 1);
    const TonAngabe& saite = runde[0].zusatz.front();
    CHECK(saite.teil == TonTeil::Folgend);
    CHECK(saite.saite == 3);
    CHECK(saite.verlauf == std::vector<TonWechsel>{{250, 59, false}, {500, 57, true}});
    // der Auftrag des Kopfs: drei Noten auf der G-Saite, gebunden
    const Schicht& s = geladen.schichten.front();
    const lumi::core_models::ToneJob a = auftragAmSteg(geladen, s, 57, tonHz(57), &saite, std::llround(saite.dauerMs * 48.0), 0, 48000, 48000);
    REQUIRE(a.notes.size() == 3);
    CHECK(a.notes[1].slur == lumi::core_models::Slur::Legato);
    CHECK(a.notes[2].slur == lumi::core_models::Slur::Slide);
    for (const lumi::core_models::ChainNote& n : a.notes) CHECK(n.stringIndex == 3);
    // C6 liegt auf keiner Saite in 19 Buenden: ohne Saite und Bund an den Kern
    const lumi::core_models::ToneJob hoch = auftragAmSteg(geladen, s, 84, tonHz(84), &runde[3], 48000, 0, 48000, 48000);
    CHECK(hoch.notes.front().stringIndex == -1);
    CHECK(hoch.notes.front().fret == -1);

    // die Klaenge wie im Programm: der Ton der Saite ist der Ton der Kette, die Glieder spielen nichts (keine Schicht mit Own note)
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
    REQUIRE(klaenge.size() == static_cast<std::size_t>(ablauf.klangNamen.size()));
    int folgend = 0, eigen = 0;
    for (qsizetype i = 0; i < ablauf.klangNamen.size(); ++i)
    {
        TonAngabe t;
        REQUIRE(zerlegeTon(ablauf.klangNamen[i], t));
        CAPTURE(ablauf.klangNamen[i].toStdString());
        const std::shared_ptr<const Klang>& k = klaenge[static_cast<std::size_t>(i)];
        REQUIRE(k != nullptr);
        double spitze = 0.0;
        for (const float v : k->daten) spitze = std::max(spitze, std::abs(static_cast<double>(v)));
        if (t.teil == TonTeil::Folgend)
        {
            ++folgend;
            CHECK(spitze > 1e-3);
            CHECK(k->daten == rendereTon(gitarre, t, 48000).daten);
        }
        else if (t.teil == TonTeil::Eigen)
        {
            ++eigen;
            CHECK(spitze == 0.0);
        }
        MESSAGE(ablauf.klangNamen[i].toStdString() << ": Spitze " << spitze);
    }
    CHECK(folgend == 1);
    CHECK(eigen > 0);  // Kopf und Glieder je mit ihren Schichten mit Own note (gleiche Namen stehen einmal)

    // der Rechenkern spielt den Durchlauf
    REQUIRE(ablauf.durchlaufFrames > 0);
    std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
    rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
    double spitze = 0.0;
    for (const float v : aus) spitze = std::max(spitze, std::abs(static_cast<double>(v)));
    CHECK(spitze > 1e-3);
}

TEST_CASE("Loop GS-5-1 Schalter-Spuren erreichen den Kern: die Pedale der Harfe (GS12 a)")
{
    // Die Schalter-Spuren eines Musters setzen die Spuren des Kerns am Anfang jeder Note (`schalterAmAnschlag`): die Auskunft
    // nennt die Schalter der Kern-Schicht mit dem Bereich ihrer Angabe in der Tafel; vor dem ersten Punkt gilt die Tafel; ohne
    // Punkte heisst jeder Ton wie bisher; der Ton der App rechnet unter dem Diagramm der Spur.
    using namespace lumi::loop;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(speichereInstrument(harfe, ordner.filePath(QStringLiteral("kern_harfe.lvinst"))));
    const QString name = QStringLiteral("user:kern_harfe");
    const InstrumentVon auskunft = instrumentAuskunft();
    const InstrumentAuskunft a = auskunft(name);
    CHECK_FALSE(a.saiten.istSaiteninstrument());
    for (const char* p : {"pedalA", "pedalB", "pedalC", "pedalD", "pedalE", "pedalF", "pedalG"})
    {
        CAPTURE(p);
        const auto k = std::find_if(a.schalter.begin(), a.schalter.end(), [&](const KernSchalter& s) { return s.name == QLatin1String(p); });
        REQUIRE(k != a.schalter.end());
        CHECK(k->von == -1.0);
        CHECK(k->bis == 1.0);
        CHECK(k->ganzzahl);
    }
    for (const KernSchalter& s : a.schalter) CHECK(s.name != QLatin1String("bend"));  // Steuer-Spuren sind keine Schalter

    // ein Takt: Des4 an 0, 4 und 8; pedalC ab 0 auf ♯ (aus 1,4 gerundet), ab 4 auf ♮; pedalD ab 4 auf ♭; pedalE ohne Punkte
    Loop loop;
    Muster m;
    m.name = QStringLiteral("Pedale");
    m.art = MusterArt::Instrument;
    m.instrument = name;
    m.takte = 1;
    m.noten = {Note{0, 2, 61}, Note{4, 2, 61}, Note{8, 2, 61}};
    loop.muster.push_back(m);
    loop.kanaele = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.richte();
    const Muster ohne = loop.muster.front();
    loop.muster.front().zeitspuren.schalter = {SchalterSpur{QStringLiteral("pedalD"), {{4.0, -1.0}}},
                                               SchalterSpur{QStringLiteral("pedalC"), {{0.0, 1.4}, {4.0, 0.0}}},
                                               SchalterSpur{QStringLiteral("pedalE"), {}}};
    const Muster& mit = loop.muster.front();
    CHECK(spieltJeVorkommen(mit));
    CHECK_FALSE(spieltJeVorkommen(ohne));
    CHECK(schalterAmAnschlag(mit, 0, a.schalter) == std::vector<KernSpurWert>{{QStringLiteral("pedalC"), 1.0}});
    CHECK(schalterAmAnschlag(mit, 1, a.schalter) ==
          std::vector<KernSpurWert>{{QStringLiteral("pedalC"), 0.0}, {QStringLiteral("pedalD"), -1.0}});
    CHECK(schalterAmAnschlag(mit, 1, {}).empty());  // ein Instrument ohne diese Schalter: keine Wirkung
    // ohne Punkte derselbe Ton wie vorher (Bit fuer Bit derselbe Name)
    for (std::size_t i = 0; i < ohne.noten.size(); ++i)
        CHECK(tonKlang(tonImClip(loop, ohne, 1, 0, i, a)) == tonKlang(tonImClip(loop, ohne, 1, 0, i, a.stufeImNamen)));

    // die Planung nennt die Toene mit den Werten, und der Ton rechnet unter dem Diagramm
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    int mitD = 0;
    for (const QString& k : ablauf.klangNamen) mitD += k.contains(QStringLiteral("pedalD=-1")) ? 1 : 0;
    CHECK(mitD == 1);  // die Noten an 4 und 8 sind gleich und stehen einmal
    const TonAngabe vorne = tonImClip(loop, mit, 1, 0, 0, a), hinten = tonImClip(loop, mit, 1, 0, 1, a);
    const Schicht& s = harfe.schichten.front();
    const lumi::core_models::ToneJob av = auftragAmSteg(harfe, s, 61, tonHz(61), &vorne, 24000, 0, 48000, 48000);
    const lumi::core_models::ToneJob ah = auftragAmSteg(harfe, s, 61, tonHz(61), &hinten, 24000, 0, 48000, 48000);
    const lumi::core_models::CoreType* typ = lumi::core_models::cores().type("pluckedString");
    REQUIRE(typ != nullptr);
    namespace kz = lumi::core_models::pluck;
    const kz::PluckPerformance spiel = kz::performanceFrom(s.kernWerte);
    CHECK(kz::diagramFrom(spiel, av) == kz::Pedals{1, 0, 0, 0, 0, 0, 0});
    CHECK(kz::diagramFrom(spiel, ah) == kz::Pedals{0, -1, 0, 0, 0, 0, 0});
    // Des4 auf der C-Saite in ♯ gegen die D-Saite in ♭: ein anderer Stegpunkt, ein anderer Ton
    CHECK(kz::playedHarpString(spiel, 61, kz::diagramFrom(spiel, av)) == kz::HarpString{60, 1});
    CHECK(kz::playedHarpString(spiel, 61, kz::diagramFrom(spiel, ah)) == kz::HarpString{62, -1});
    CHECK(rendereTon(harfe, vorne, 48000).daten != rendereTon(harfe, hinten, 48000).daten);
}

TEST_CASE("Loop GS-5-4 Harmonic an der Harfe: die Planung gibt den Teilton 2 (GS13 a)")
{
    // Eine Note mit *Harmonic* in klingender Hoehe: an der Harfe (Pedalmechanik, kein Saitensatz) traegt ihr Ton den Teilton 2
    // im Namen und im Auftrag an den Kern; ohne *Harmonic* und am Cembalo bleibt alles wie bisher.
    using namespace lumi::loop;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    const Instrument cembalo = zupftest::zupfInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord"));
    REQUIRE(speichereInstrument(harfe, ordner.filePath(QStringLiteral("kern_harfe.lvinst"))));
    REQUIRE(speichereInstrument(cembalo, ordner.filePath(QStringLiteral("kern_cembalo.lvinst"))));
    const InstrumentVon auskunft = instrumentAuskunft();
    const InstrumentAuskunft ah = auskunft(QStringLiteral("user:kern_harfe")), ac = auskunft(QStringLiteral("user:kern_cembalo"));
    REQUIRE(ah.harfe.has_value());
    CHECK(ah.harfe->noteMin < ah.harfe->noteMax);
    CHECK(ah.harfe->noteMin > 0);  // aus der Tafel gelesen, nicht die Vorgabe
    CHECK_FALSE(ac.harfe.has_value());
    CHECK_FALSE(auskunft(QStringLiteral("classical_guitar")).harfe.has_value());  // die Gitarre plant der Saitenplan

    // C5 klingend mit Harmonic (die C4-Saite), dahinter C5 ohne
    Loop loop;
    Muster m;
    m.name = QStringLiteral("Flageolett");
    m.art = MusterArt::Instrument;
    m.instrument = QStringLiteral("user:kern_harfe");
    m.takte = 1;
    Note flag{0, 4, 72};
    flag.artikulationen = kHarmonic;
    m.noten = {flag, Note{8, 4, 72}};
    loop.muster.push_back(m);
    loop.kanaele = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.richte();
    const Muster& mu = loop.muster.front();
    const TonAngabe mit = tonImClip(loop, mu, 1, 0, 0, ah), ohne = tonImClip(loop, mu, 1, 0, 1, ah);
    CHECK(mit.teilton == 2);
    CHECK(ohne.teilton == 1);
    CHECK(tonKlang(mit).contains(QStringLiteral(":h2")));
    CHECK_FALSE(tonKlang(ohne).contains(QStringLiteral(":h")));
    CHECK(tonImClip(loop, mu, 1, 0, 0, ac).teilton == 1);  // am Cembalo kein Flageolett
    // die Planung nennt den Ton mit dem Teilton
    // (ohne Spuren nimmt `klangNamen` einen eigenen Weg; jeder Schlag muss seinen Klang dort finden)
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    int mitH = 0;
    for (const QString& k : ablauf.klangNamen) mitH += k.contains(QStringLiteral(":h2")) ? 1 : 0;
    CHECK(mitH == 1);
    REQUIRE_FALSE(ablauf.stimmen.empty());
    for (const auto& stimme : ablauf.stimmen) CHECK(stimme.klang >= 0);
    // der Auftrag an den Kern traegt ihn, und der Ton ist ein anderer als C5 gezupft
    const Schicht& s = harfe.schichten.front();
    CHECK(auftragAmSteg(harfe, s, 72, tonHz(72), &mit, 24000, 0, 48000, 48000).notes.front().partial == 2);
    CHECK(auftragAmSteg(harfe, s, 72, tonHz(72), &ohne, 24000, 0, 48000, 48000).notes.front().partial == 1);
    CHECK(rendereTon(harfe, mit, 48000).daten != rendereTon(harfe, ohne, 48000).daten);
}

TEST_CASE("Loop S304 Register des Cembalos: die App nennt ihre Schalter nur dort (RG1 a, RG2 a)")
{
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const auto schalterVon = [&](const char* name) {
        return lumi::loop::kernSchalter(zupftest::zupfInstrument(name, inst, QStringLiteral("lib:") + QString::fromLatin1(name)));
    };
    const std::map<QString, double> vorgaben = {{QStringLiteral("buffStop"), 0.0}, {QStringLiteral("coupler"), 1.0},
                                                {QStringLiteral("eightBack"), 1.0}, {QStringLiteral("eightFront"), 0.0},
                                                {QStringLiteral("fourFoot"), 0.0}};
    int register_ = 0;
    for (const lumi::loop::KernSchalter& k : schalterVon("harpsichord"))
    {
        CAPTURE(k.name.toStdString());
        if (const auto v = vorgaben.find(k.name); v != vorgaben.end())
        {
            ++register_;
            CHECK(k.vorgabe == v->second);
            CHECK(k.von == 0.0);
            CHECK(k.bis == 1.0);
            CHECK(k.ganzzahl);
        }
    }
    CHECK(register_ == 5);
    for (const char* andere : {"concert_harp", "classical_guitar"})
        for (const lumi::loop::KernSchalter& k : schalterVon(andere)) CHECK(vorgaben.count(k.name) == 0);
}

TEST_CASE("Loop GS-5-5 Let ring an der Harfe: bis zum naechsten Zupf derselben Saite oder zum Wechsel ihres Pedals (GS14 a)")
{
    // Die Saite einer Note unter dem Diagramm der Pedal-Spuren (dieselbe Regel wie der Kern); *Let ring* haelt bis zum
    // naechsten Anschlag derselben Saite oder zum naechsten Wechsel ihres Pedals, nach dem letzten im Clip der naechste
    // Durchlauf (wie der Saitenplan); dort daempft der Ton ab (`endeMs`). Noten ohne *Let ring* bleiben, wie sie waren.
    using namespace lumi::loop;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(speichereInstrument(harfe, ordner.filePath(QStringLiteral("kern_harfe.lvinst"))));
    const InstrumentVon auskunft = instrumentAuskunft();
    const InstrumentAuskunft a = auskunft(QStringLiteral("user:kern_harfe"));
    REQUIRE(a.harfe.has_value());
    REQUIRE(a.harfe->tafel == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});

    Loop loop;
    REQUIRE(loop.schritteJeTakt() >= 16);
    const double schrittMs = 60000.0 / loop.bpm / loop.schritteJeSchlag;
    const double durchlaufMs = loop.schritteJeTakt() * schrittMs;
    Muster m;
    m.name = QStringLiteral("Klingen");
    m.art = MusterArt::Instrument;
    m.instrument = QStringLiteral("user:kern_harfe");
    m.takte = 1;
    const auto klingt = [](int schritt, int laenge, int hoehe) {
        Note n{schritt, laenge, hoehe};
        n.artikulationen = kLetRing;
        return n;
    };
    m.noten = {klingt(0, 1, 60),   // C4: die C-Saite spielt sonst nichts — bis zum naechsten Durchlauf
               klingt(2, 1, 64),   // E4: pedalE wechselt an 6
               klingt(4, 1, 62),   // D4: pedalD wechselt an 7, vor dem Des4 auf derselben Saite an 8
               Note{8, 1, 61},     // Des4 unter D♭: die D-Saite, nicht die C-Saite
               klingt(10, 4, 67),  // G4, notiert 4 Schritte: der naechste Zupf der G-Saite an 12
               Note{12, 1, 67}};
    m.zeitspuren.schalter = {SchalterSpur{QStringLiteral("pedalE"), {{6.0, -1.0}}}, SchalterSpur{QStringLiteral("pedalD"), {{7.0, -1.0}}}};
    loop.muster.push_back(m);
    loop.kanaele = {{QStringLiteral("Harfe"), true, {{m.name, 0, 1}}}};
    loop.richte();
    const Muster& mu = loop.muster.front();
    REQUIRE(mu.noten.size() == 6u);

    // die Saiten unter dem Diagramm an jedem Anfang
    CHECK(harfenDiagrammBei(mu, 0.0, *a.harfe) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    CHECK(harfenDiagrammBei(mu, 8.0, *a.harfe) == std::array<int, 7>{0, -1, -1, 0, 0, 0, 0});
    const std::array<int, 6> saiten = {60, 64, 62, 62, 67, 67};
    for (std::size_t i = 0; i < saiten.size(); ++i)
    {
        CAPTURE(i);
        CHECK(harfenSaiteDerNote(mu, i, *a.harfe) == saiten[i]);
    }
    // der Kern waehlt dieselbe Saite (PD3 a)
    namespace kz = lumi::core_models::pluck;
    const kz::PluckPerformance spiel = kz::performanceFrom(harfe.schichten.front().kernWerte);
    CHECK(kz::playedHarpString(spiel, 61, kz::Pedals{0, -1, -1, 0, 0, 0, 0}).naturalNote == 62);
    CHECK(kz::playedHarpString(spiel, 61, kz::Pedals{1, 0, 0, 0, 0, 0, 0}).naturalNote == 60);

    // das Ende je Note
    const auto ms = [&](double schritte) { return static_cast<int>(std::lround(schritte * schrittMs)); };
    const std::array<int, 6> ende = {static_cast<int>(std::lround(durchlaufMs)), ms(4), ms(3), 0, ms(2), 0};
    for (std::size_t i = 0; i < ende.size(); ++i)
    {
        CAPTURE(i);
        const TonAngabe ton = tonImClip(loop, mu, 1, 0, i, a);
        CHECK(ton.endeMs == ende[i]);
        CHECK(ton.dauerMs == std::max(loop.notenMs(mu.noten[i]), ende[i]));
    }
    // ohne Harfe (dieselbe Auskunft ohne `harfe`) haelt Let ring nichts: der Ton wie bisher
    InstrumentAuskunft ohneHarfe = a;
    ohneHarfe.harfe.reset();
    CHECK(tonImClip(loop, mu, 1, 0, 0, ohneHarfe).endeMs == 0);
    // zwei Durchlaeufe: die C-Saite klingt bis zu ihrem Anschlag im zweiten, E4 im zweiten bis zum Wechsel dort
    CHECK(tonImClip(loop, mu, 2, 0, 0, a).endeMs == static_cast<int>(std::lround(durchlaufMs)));
    CHECK(tonImClip(loop, mu, 2, 1, 1, a).endeMs == ms(4));

    // die Planung nennt jeden Ton so, wie der Rechenkern ihn schlaegt
    CHECK(spieltJeVorkommen(mu, a));
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    REQUIRE_FALSE(ablauf.stimmen.empty());
    for (const auto& stimme : ablauf.stimmen) CHECK(stimme.klang >= 0);
    int mitEnde = 0;
    for (const QString& k : ablauf.klangNamen) mitEnde += k.contains(QStringLiteral(":e")) ? 1 : 0;
    CHECK(mitEnde == 4);

    // ohne Pedal-Spuren: das Muster spielte bisher nicht je Vorkommen (einfacher Weg in `klangNamen`) — mit Let ring an der
    // Harfe jetzt doch, an jedem anderen Instrument nicht
    loop.muster.front().zeitspuren.schalter.clear();
    const Muster& ohneSpuren = loop.muster.front();
    CHECK_FALSE(spieltJeVorkommen(ohneSpuren));
    CHECK(spieltJeVorkommen(ohneSpuren, a));
    CHECK_FALSE(spieltJeVorkommen(ohneSpuren, ohneHarfe));
    const Ablauf ohne = plane(loop, 48000, auskunft);
    for (const auto& stimme : ohne.stimmen) CHECK(stimme.klang >= 0);
    // die D-Saite haelt jetzt bis zum Des4 (ohne Pedal D♭ spielt es die C-Saite: C4 endet dort)
    CHECK(tonImClip(loop, ohneSpuren, 1, 0, 0, a).endeMs == ms(8));
    CHECK(tonImClip(loop, ohneSpuren, 1, 0, 2, a).endeMs == static_cast<int>(std::lround(durchlaufMs)));
}

TEST_CASE("Loop GS-5-5 Planung des ganzen Faure in kurzer Zeit (S259)")
{
    // S259: das Laden von `impromptu_op86_demo` hing im Programm (Fenster ohne Rueckmeldung) — die Planung rechnete je
    // Note mit *Let ring* die Saite jeder anderen Note neu (quadratisch in der Zahl der Noten). Der Spieler plant beim
    // Laden auf dem Fenster-Thread (`klangNamen`, `plane`): beides zusammen muss im Bruchteil einer Sekunde fertig sein.
    using namespace lumi::loop;
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Loop loop;
    QStringList fehler;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/impromptu_op86_demo.lvloop"), loop, &fehler));
    loop.richte();
    REQUIRE(loop.muster.size() == 1u);
    // 3755 Noten in den Daten; `richte` haelt dieselbe Hoehe an derselben Stelle nur einmal (Takt 207: Db5 doppelt)
    REQUIRE(loop.muster.front().noten.size() >= 3750u);
    const InstrumentVon auskunft = instrumentAuskunft();
    REQUIRE(auskunft(QStringLiteral("concert_harp")).harfe.has_value());
    const auto anfang = std::chrono::steady_clock::now();
    const QStringList namen = loop.klangNamen(auskunft);
    const auto mitte = std::chrono::steady_clock::now();
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    const auto ende = std::chrono::steady_clock::now();
    const double namenS = std::chrono::duration<double>(mitte - anfang).count();
    const double planS = std::chrono::duration<double>(ende - mitte).count();
    MESSAGE("Faure: " << namen.size() << " Klaenge, klangNamen " << namenS << " s, plane " << planS << " s");
    CHECK(namen.size() > 2000);
    CHECK(namenS + planS < 0.5);
    for (const Stimme& stimme : ablauf.stimmen) CHECK(stimme.klang >= 0);
}

TEST_CASE("Loop 34k-10 die Anschlagstufe am Kern mit Saitensatz: der Ton traegt sie, die Planung rechnet nur den Rest als Pegel")
{
    // S244: der Saitenplan setzte die Stufe nicht — `plane` rechnet fuer einen Kern mit `stufeImNamen` nur den Rest als
    // Pegel (wie an der Hammer-Saite), Gitarre, Laute, Oud spielten jede Note mit Stufe 0. Jetzt wie ohne Saiten: die Note
    // laut 0,25 traegt die Stufe ihres Anschlags im Namen, ihr Ton ist ein anderer als der der Note laut 1 (die Farbe folgt
    // `tiltPerStep`), und das Verhaeltnis der Spitzen im Durchlauf folgt dem Anschlag, nicht nur dem Rest.
    using namespace lumi::loop;
    const InstrumentVon auskunft = instrumentAuskunft();
    REQUIRE(auskunft(QStringLiteral("classical_guitar")).stufeImNamen);
    REQUIRE(auskunft(QStringLiteral("classical_guitar")).saiten.istSaiteninstrument());
    Loop loop;  // 120 BPM: ein Schritt 125 ms
    Muster m;
    m.name = QStringLiteral("Staerke");
    m.art = MusterArt::Instrument;
    m.instrument = QStringLiteral("classical_guitar");
    m.takte = 1;
    Note leise{0, 6, 57};
    leise.laut = 0.25;
    leise.saite = 3;
    Note laut{8, 6, 57};
    laut.laut = 1.0;
    laut.saite = 3;
    m.noten = {leise, laut};
    loop.muster.push_back(m);
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();

    const std::vector<ClipToene> toene = toeneImKanal(loop, 0, auskunft);
    REQUIRE(toene.size() == 1);
    REQUIRE(toene[0].size() == 1);
    REQUIRE(toene[0][0].size() == 2);
    const int stufe = lumi::core_models::velocityLevelOf(0.25);
    REQUIRE(stufe < 0);
    CHECK(toene[0][0][0].anschlagStufe == stufe);
    CHECK(toene[0][0][1].anschlagStufe == 0);
    bool mitStufe = false;
    for (const QString& n : loop.klangNamen(auskunft))
        if (n.contains(QStringLiteral(":a%1").arg(stufe))) mitStufe = true;
    CHECK(mitStufe);

    // die Klaenge: zwei verschiedene; der leise ist nicht nur der laute mal einem Faktor
    const Ablauf ablauf = plane(loop, 48000, auskunft);
    const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
    REQUIRE(klaenge.size() == 2);
    REQUIRE(klaenge[0] != nullptr);
    REQUIRE(klaenge[1] != nullptr);
    CHECK(klaenge[0]->daten != klaenge[1]->daten);
    const auto spitze = [](const std::vector<float>& x, std::size_t von, std::size_t bis) {
        double s = 0.0;
        for (std::size_t i = von; i < bis && i < x.size(); ++i) s = std::max(s, std::abs(static_cast<double>(x[i])));
        return s;
    };
    // welcher Klang welcher ist: der leise traegt die Stufe im Namen
    const std::size_t iLeise = ablauf.klangNamen[0].contains(QStringLiteral(":a%1").arg(stufe)) ? 0 : 1;
    const std::size_t iLaut = 1 - iLeise;
    REQUIRE(ablauf.klangNamen[static_cast<qsizetype>(iLeise)].contains(QStringLiteral(":a%1").arg(stufe)));
    const double klangAbstand = 20.0 * std::log10(spitze(klaenge[iLaut]->daten, 0, klaenge[iLaut]->daten.size()) /
                                                  spitze(klaenge[iLeise]->daten, 0, klaenge[iLeise]->daten.size()));
    std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
    rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
    const std::size_t eineSekunde = 2 * 48000;  // die laute Note beginnt nach 8 Schritten = 1 s (Stereo)
    const double dbLeise = 20.0 * std::log10(spitze(aus, 0, eineSekunde));
    const double dbLaut = 20.0 * std::log10(spitze(aus, eineSekunde, aus.size()));
    const double rest = 20.0 * std::log10(lumi::core_models::velocityRemainder(0.25, stufe));
    MESSAGE("Stufe " << stufe << ": Klaenge " << klangAbstand << " dB auseinander, Rest " << rest << " dB; im Durchlauf leise " << dbLeise
                     << " dB, laut " << dbLaut << " dB, Unterschied " << dbLaut - dbLeise << " dB");
    CHECK(klangAbstand > 6.0);  // die Stufe steckt im Ton (ohne sie waeren beide Klaenge gleich)
    CHECK(std::abs((dbLaut - dbLeise) - (klangAbstand - rest)) < 0.5);  // der Durchlauf: Ton mit Stufe, dazu nur der Rest
}

namespace
{
struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

void taste(QWidget& ziel, Qt::Key key, const QString& text)
{
    QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(&ziel, &e);
}

/// Ein Loop mit „Mel" auf `instrument`: eine Note auf Schritt 0.
lumi::loop::Loop probe(const QString& instrument, int hoehe)
{
    using namespace lumi::loop;
    Loop loop;
    Muster mel;
    mel.name = QStringLiteral("Mel");
    mel.art = MusterArt::Instrument;
    mel.instrument = instrument;
    mel.noten = {Note{0, 4, hoehe, 1.0, -1}};
    loop.muster = {mel};
    loop.kanaele = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}}}};
    loop.richte();
    return loop;
}
}  // namespace

TEST_CASE("Loop 34k-8f-1 Instrument-Editor: Tabs einer Laute des Kerns bis zur Grenze des Instruments")
{
    using namespace lumi::loop;
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    Instrument laute = zupftest::zupfInstrument("lute", inst, QStringLiteral("lib:lute"));
    uebernimmKernSaiten(laute);
    REQUIRE(laute.saiten.anzahl() == 8);
    REQUIRE(laute.saiten.buende == 12);
    const int hoch = laute.saiten.leer.back();  // der hoechste Chor (g')
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("laute.lvinst"));
    REQUIRE(speichereInstrument(laute, datei));

    InstrumentEditor editor;
    Loop loop = probe(datei, hoch);
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 32 * NotenRaster::kSchrittBreite, 600);
    const auto mel = [&]() -> const Muster& { return *loop.findeMuster(QStringLiteral("Mel")); };
    const auto hat = [&](int schritt, int hoehe) {
        for (const Note& n : mel().noten)
            if (n.schritt == schritt && n.hoehe == hoehe) return true;
        return false;
    };

    // acht Linien, eine je Chor — der Satz kommt aus dem Kern (die Datei traegt ihn nicht)
    CHECK(raster->tabAn());
    CHECK(raster->tabHoehe() == 8 * NotenRaster::kTabZeile + 2 * NotenRaster::kTabRand);

    // „1", „2": der 12. Bund ist der letzte — eine Note
    raster->setzeTabMarke(8, 7);
    taste(*raster, Qt::Key_1, QStringLiteral("1"));
    taste(*raster, Qt::Key_2, QStringLiteral("2"));
    CHECK(gemeldet == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 12")});
    CHECK(hat(8, hoch + 12));
    // „1", „3": den 13. gibt es nicht — die zweite Ziffer beginnt neu (Bund 3)
    raster->setzeTabMarke(10, 7);
    gemeldet.clear();
    taste(*raster, Qt::Key_1, QStringLiteral("1"));
    taste(*raster, Qt::Key_3, QStringLiteral("3"));
    CHECK(gemeldet == QStringList{QStringLiteral("Fret 1"), QStringLiteral("Fret 3")});
    CHECK_FALSE(hat(10, hoch + 13));
    CHECK(hat(10, hoch + 3));
    CHECK_FALSE(raster->setzeBund(13));
    CHECK(raster->setzeBund(12));

    // mit Capo 3 bleiben 9 Buende ueber dem Capo
    laute.saiten.capo = 3;
    const QString capoDatei = QDir(ordner.path()).filePath(QStringLiteral("laute_capo.lvinst"));
    REQUIRE(speichereInstrument(laute, capoDatei));
    InstrumentEditor mitCapo;
    REQUIRE(mitCapo.zeige(probe(capoDatei, hoch + 3), QStringLiteral("Mel")));
    mitCapo.raster()->setzeTabMarke(8, 7);
    CHECK_FALSE(mitCapo.raster()->setzeBund(10));
    CHECK(mitCapo.raster()->setzeBund(9));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_KERN_BILD"); !ziel.isEmpty())
    {
        raster->setzeTabMarke(12, 3);
        taste(*raster, Qt::Key_5, QStringLiteral("5"));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        raster->zeigeHoehe(hoch);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }
}

TEST_CASE("Loop GS-5-3 Instrument-Editor: die Spur Pedals der Harfe (GS15 a)")
{
    // Die Zeile Pedals erscheint nur mit Pedalmechanik; ein Wechsel schreibt nur die Pedale, die sich aendern; eine Note,
    // die unter dem Diagramm nicht spielbar ist, faellt auf; das Fenster setzt und entfernt einen Wechsel; ein Klick in die
    // Spur oeffnet es am Schritt. `LUMIVIZ_HARFE_PEDALE_BILD=<datei.png>` legt ein Bild ab.
    using namespace lumi::loop;
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    REQUIRE(harfenPedale(harfe) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("harfe.lvinst"));
    REQUIRE(speichereInstrument(harfe, datei));
    Instrument laute = zupftest::zupfInstrument("lute", inst, QStringLiteral("lib:lute"));
    CHECK_FALSE(harfenPedale(laute).has_value());

    // Des4 an 0, D4 an 4, F4 an 8
    Loop loop = probe(datei, 61);
    loop.muster.front().noten.push_back(Note{4, 4, 62, 1.0, -1});
    loop.muster.front().noten.push_back(Note{8, 4, 65, 1.0, -1});
    loop.richte();
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 32 * NotenRaster::kSchrittBreite, 600);
    REQUIRE(raster->hatHarfenPedale());
    const NotenRaster::LeistenSpur pedale{Steuerspur::Sustain, {}, true};
    const std::vector<NotenRaster::LeistenSpur> angeboten = raster->angeboteneSpuren();
    CHECK(std::find(angeboten.begin(), angeboten.end(), pedale) != angeboten.end());
    CHECK_FALSE(raster->spurSichtbar(pedale));  // SK1 a: ohne Werte aus
    raster->setzeSpurSichtbar(pedale, true);
    const auto mel = [&]() -> const Muster& { return *loop.findeMuster(QStringLiteral("Mel")); };
    const auto punkteVon = [&](const char* name) {
        for (const SchalterSpur& s : mel().zeitspuren.schalter)
            if (s.art == QLatin1String(name)) return s.punkte;
        return std::vector<SpurPunkt>{};
    };

    // C-Dur der Tafel: Des4 ist ohne Pedal nicht spielbar (der Kern nimmt dann die Saite der Taste, PD3 a), D4 und F4 sind es
    CHECK(raster->pedalStand(0.0) == std::array<int, 7>{0, 0, 0, 0, 0, 0, 0});
    CHECK_FALSE(raster->pedalSpielbar(0));
    CHECK(raster->pedalSpielbar(1));
    CHECK(raster->pedalSpielbar(2));
    // Des-Dur an 0: nur D, E, G, A, H wechseln; D4 ist nicht mehr spielbar
    const std::array<int, 7> des = {0, -1, -1, 0, -1, -1, -1};
    REQUIRE(raster->setzePedalWechsel(0.0, des));
    CHECK(gemeldet.back() == QStringLiteral("Pedals"));
    CHECK(punkteVon("pedalC").empty());
    CHECK(punkteVon("pedalD") == std::vector<SpurPunkt>{{0.0, -1.0}});
    CHECK(raster->pedalStand(5.0) == des);
    CHECK(raster->pedalWechsel() == std::vector<double>{0.0});
    CHECK(raster->pedalSpielbar(0));
    CHECK_FALSE(raster->pedalSpielbar(1));
    CHECK(raster->pedalSpielbar(2));
    CHECK_FALSE(raster->setzePedalWechsel(0.0, des));  // aendert nichts
    // Suggest from notes an 4: D4 und F4 brauchen D ♮
    const std::array<int, 7> vorschlag = raster->pedalVorschlag(4.0);
    CHECK(lumi::core_models::pluck::playable(62, vorschlag));
    CHECK(lumi::core_models::pluck::playable(65, vorschlag));
    // an 4 nur D ♮: ein Punkt, nur in pedalD
    std::array<int, 7> mitD = des;
    mitD[1] = 0;
    REQUIRE(raster->setzePedalWechsel(4.0, mitD));
    CHECK(punkteVon("pedalD") == std::vector<SpurPunkt>{{0.0, -1.0}, {4.0, 0.0}});
    CHECK(punkteVon("pedalE") == std::vector<SpurPunkt>{{0.0, -1.0}});
    CHECK(raster->pedalSpielbar(1));

    // ein Klick in die Spur an Schritt 8 oeffnet das Fenster dort; Fa♯ gesetzt, OK
    const std::vector<NotenRaster::LeistenSpur> sichtbar = raster->sichtbareSpuren();
    const int nr = static_cast<int>(std::find(sichtbar.begin(), sichtbar.end(), pedale) - sichtbar.begin());
    REQUIRE(nr < static_cast<int>(sichtbar.size()));
    QString titel;
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        titel = d.windowTitle();
        auto* fis = d.findChild<QRadioButton*>(QStringLiteral("harpPedal_F_1"));
        REQUIRE(fis != nullptr);
        fis->setChecked(true);
        return static_cast<int>(QDialog::Accepted);
    });
    const QPoint ort(raster->xVonStelle(8.0) + 4, raster->spurOben(nr) + NotenRaster::kSpurHoehe / 2);
    QMouseEvent druck(QEvent::MouseButtonPress, QPointF(ort), QPointF(raster->mapToGlobal(ort)), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &druck);
    CHECK(titel == QStringLiteral("Pedals from bar 1"));
    CHECK(punkteVon("pedalF") == std::vector<SpurPunkt>{{8.0, 1.0}});
    CHECK_FALSE(raster->pedalSpielbar(2));  // F4 unter Fis nicht mehr
    // ein Klick auf das Diagramm an 8: Remove change
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        auto* weg = d.findChild<QPushButton*>(QStringLiteral("harpPedalsRemove"));
        REQUIRE(weg != nullptr);
        CHECK(weg->isEnabled());
        weg->click();
        return d.result();
    });
    const QPoint aufDiagramm(raster->xVonStelle(8.0) + NotenRaster::kPedalBreite / 2, ort.y());
    QMouseEvent zweiter(QEvent::MouseButtonPress, QPointF(aufDiagramm), QPointF(raster->mapToGlobal(aufDiagramm)), Qt::LeftButton,
                        Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &zweiter);
    lumi::ui::setzeDialogBeobachterFuerTests({});
    CHECK(punkteVon("pedalF").empty());
    CHECK(raster->pedalWechsel() == std::vector<double>{0.0, 4.0});
    // ohne Pedalmechanik keine Spur
    raster->setzeHarfenPedale(std::nullopt);
    const std::vector<NotenRaster::LeistenSpur> ohne = raster->angeboteneSpuren();
    CHECK(std::find(ohne.begin(), ohne.end(), pedale) == ohne.end());
    raster->setzeHarfenPedale(harfenPedale(harfe));
    raster->setzeSpurSichtbar(pedale, true);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_HARFE_PEDALE_BILD"); !ziel.isEmpty())
    {
        REQUIRE(raster->setzePedalWechsel(8.0, std::array<int, 7>{1, 0, -1, 1, -1, -1, -1}));  // Do♯ Fa♯: F4 rot
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();
        raster->zeigeHoehe(63);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }
}

TEST_CASE("Loop S304 Manual: von der Note bis zum Ton, stumm ohne Register (RG1 a, RG2 a)")
{
    using namespace lumi::loop;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const Instrument cembalo = zupftest::zupfInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord"));
    REQUIRE(speichereInstrument(cembalo, ordner.filePath(QStringLiteral("kern_cembalo.lvinst"))));
    const InstrumentVon auskunft = instrumentAuskunft();
    const InstrumentAuskunft a = auskunft(QStringLiteral("user:kern_cembalo"));
    REQUIRE(hatManuale(a.schalter));

    // dieselbe Taste unten an 0 und 8, oben an 4 und 12; *8' front* erst ab 8
    Loop loop = probe(QStringLiteral("user:kern_cembalo"), 60);
    loop.muster.front().noten = {Note{0, 2, 60}, Note{4, 2, 60, 1.0, -1, kOberesManual}, Note{8, 2, 60},
                                 Note{12, 2, 60, 1.0, -1, kOberesManual}};
    loop.muster.front().zeitspuren.schalter = {SchalterSpur{QStringLiteral("eightFront"), {{8.0, 1.0}}}};
    loop.richte();
    Loop gelesen;
    REQUIRE(ausJson(alsJson(loop), gelesen));
    CHECK(gelesen.muster.front().noten == loop.muster.front().noten);

    const Muster& m = loop.muster.front();
    const bool klingt[] = {true, false, true, true};
    std::vector<TonAngabe> toene;
    for (std::size_t i = 0; i < 4; ++i)
    {
        CAPTURE(i);
        CHECK(registerKlingt(m, i, a.schalter) == klingt[i]);
        toene.push_back(tonImClip(loop, m, 1, 0, i, a));
        CHECK(((toene.back().artikulationen & kOberesManual) != 0) == (i % 2 == 1));
        const QString name = tonKlang(toene.back());
        CHECK(name.contains(QStringLiteral(":o")) == (i % 2 == 1));
        TonAngabe zurueckgelesen;
        REQUIRE(zerlegeTon(name, zurueckgelesen));
        CHECK(tonKlang(zurueckgelesen) == name);
        const lumi::core_models::ToneJob auftrag = auftragAmSteg(cembalo, cembalo.schichten.front(), 60, tonHz(60), &toene.back(), 24000, 0, 48000, 48000);
        CHECK(auftrag.notes.front().manual == (i % 2 == 1 ? lumi::core_models::Manual::Top : lumi::core_models::Manual::Bottom));
    }
    // die Planung nennt jeden der vier Toene einmal
    CHECK(plane(loop, 48000, auskunft).klangNamen.size() == 4);
    // nur das Bit, ohne Spur: auch dann zwei Toene (die Namen kommen je Vorkommen)
    Loop nurBit = loop;
    nurBit.muster.front().zeitspuren.schalter.clear();
    CHECK(spieltJeVorkommen(nurBit.muster.front(), a));
    CHECK(plane(nurBit, 48000, auskunft).klangNamen.size() == 2);
    // ein Instrument ohne Manuale liest das Bit nicht
    const Instrument harfe = zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp"));
    const InstrumentAuskunft h = auskunftVon(harfe);
    CHECK_FALSE(hatManuale(h.schalter));
    CHECK(registerKlingt(m, 1, h.schalter));
    CHECK((tonImClip(loop, m, 1, 0, 1, h).artikulationen & kOberesManual) == 0);

    const auto spitze = [&](const TonAngabe& t) {
        double s = 0.0;
        for (const float x : rendereTon(cembalo, t, 48000).daten) s = std::max(s, static_cast<double>(std::abs(x)));
        return s;
    };
    const double unten = spitze(toene[0]), stumm = spitze(toene[1]), beide = spitze(toene[2]), oben = spitze(toene[3]);
    MESSAGE("Spitzen: unten ", unten, ", oben ohne Register ", stumm, ", unten gekoppelt ", beide, ", oben ", oben);
    CHECK(stumm == 0.0);
    CHECK(unten > 0.01);
    CHECK(oben > 0.01);
    CHECK(beide > unten);
    CHECK(rendereTon(cembalo, toene[0], 48000).daten != rendereTon(cembalo, toene[3], 48000).daten);
}

TEST_CASE("Loop S304 Instrument-Editor: Spuren der Register und Menue Manual am Cembalo (Skizze S304)")
{
    using namespace lumi::loop;
    using LeistenSpur = NotenRaster::LeistenSpur;
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("cembalo.lvinst"));
    REQUIRE(speichereInstrument(zupftest::zupfInstrument("harpsichord", inst, QStringLiteral("lib:harpsichord")), datei));
    Loop loop = probe(datei, 60);
    loop.muster.front().noten = {Note{0, 4, 60}, Note{4, 4, 62}, Note{8, 4, 64}, Note{12, 4, 62}};
    loop.richte();
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, QStringLiteral("Mel")));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 32 * NotenRaster::kSchrittBreite, 600);
    raster->zeigeHoehe(62);
    REQUIRE(raster->hatZweiManuale());

    // die fuenf Haken am Ende, in fester Reihenfolge, mit Namen — auch wenn ein Register Punkte traegt
    const auto register_ = [&] {
        QStringList namen;
        for (const LeistenSpur& s : raster->angeboteneSpuren())
            if (NotenRaster::registerPlatz(s) >= 0) namen << NotenRaster::spurName(s);
        return namen;
    };
    const QStringList soll = {QString::fromUtf8("8\u2032 back"), QString::fromUtf8("8\u2032 front"), QString::fromUtf8("4\u2032"),
                              QStringLiteral("Coupler"), QStringLiteral("Buff stop")};
    CHECK(register_() == soll);
    for (const LeistenSpur& s : raster->angeboteneSpuren()) CHECK_FALSE(s.schalter.startsWith(QStringLiteral("pedal")));
    REQUIRE(editor.spurHaken().size() == raster->angeboteneSpuren().size());
    for (int i = 0; i < 5; ++i) CHECK(editor.spurHaken()[editor.spurHaken().size() - 5 + static_cast<std::size_t>(i)]->text().startsWith(soll[i]));
    const LeistenSpur vorn{Steuerspur::Sustain, QStringLiteral("eightFront")}, hinten{Steuerspur::Sustain, QStringLiteral("eightBack")};
    CHECK(raster->spurWertText(vorn, 0.0) == QStringLiteral("Off"));
    CHECK(raster->spurWertText(vorn, 1.0) == QStringLiteral("On"));

    // ein Klick oben in die Spur 8' front an Schritt 4 zieht das Register
    raster->setzeSpurSichtbar(hinten, true);
    raster->setzeSpurSichtbar(vorn, true);
    const std::vector<LeistenSpur> sichtbar = raster->sichtbareSpuren();
    const int nr = static_cast<int>(std::find(sichtbar.begin(), sichtbar.end(), vorn) - sichtbar.begin());
    const QPoint inSpur(raster->xVonStelle(4.0) + 1, raster->spurOben(nr) + 5);
    for (const QEvent::Type art : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease})
    {
        QMouseEvent maus(art, QPointF(inSpur), QPointF(raster->mapToGlobal(inSpur)), Qt::LeftButton,
                         art == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(raster, &maus);
    }
    const auto mel = [&]() -> const Muster& { return *loop.findeMuster(QStringLiteral("Mel")); };
    REQUIRE(mel().zeitspuren.schalter.size() == 1);
    CHECK(mel().zeitspuren.schalter.front().art == QStringLiteral("eightFront"));
    CHECK(mel().zeitspuren.schalter.front().punkte == std::vector<SpurPunkt>{{4.0, 1.0}});
    CHECK(register_() == soll);

    // das Menue: Lower gilt; Upper fuer zwei markierte Noten, davon die an 0 stumm
    const auto rechtsklick = [&] {
        const QPoint ort(raster->xVonSchritt(4) + 6, raster->yVonHoehe(62) + NotenRaster::kZeilenHoehe / 2);
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, ort, raster->mapToGlobal(ort));
        QCoreApplication::sendEvent(raster, &rechts);
    };
    raster->markiere({NotenOrt{0, 60}, NotenOrt{4, 62}});
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        auto* manual = menue.findChild<QMenu*>(QStringLiteral("instrumentManualMenu"));
        REQUIRE(manual != nullptr);
        REQUIRE(manual->actions().size() == 2);
        CHECK(manual->actions()[0]->text() == QStringLiteral("Lower"));
        CHECK(manual->actions()[0]->isChecked());
        CHECK_FALSE(manual->actions()[1]->isChecked());
        return manual->actions()[1];
    });
    rechtsklick();
    lumi::ui::setzeMenueBeobachterFuerTests({});
    CHECK(gemeldet.back() == QStringLiteral("Upper manual"));
    CHECK((mel().noten[0].artikulationen & kOberesManual) != 0);
    CHECK((mel().noten[1].artikulationen & kOberesManual) != 0);
    CHECK((mel().noten[2].artikulationen & kOberesManual) == 0);
    CHECK_FALSE(raster->setzeManual(true));  // aendert nichts
    CHECK_FALSE(raster->registerAn(0));
    CHECK(raster->registerAn(1));
    CHECK(raster->registerAn(2));
    CHECK(raster->manualText(0) == QString::fromUtf8("C4 · upper manual · silent — no stop of this manual is on"));
    CHECK(raster->manualText(1) == QString::fromUtf8("D4 · upper manual"));
    CHECK(raster->manualText(2) == QString::fromUtf8("E4 · lower manual"));

    // die Hinweiszeile nennt die Note unter der Maus, sonst die Zeichen
    auto* hinweis = editor.findChild<QLabel*>(QStringLiteral("instrumentManualHint"));
    REQUIRE(hinweis != nullptr);
    CHECK_FALSE(hinweis->isHidden());
    CHECK(hinweis->text().startsWith(QStringLiteral("U = upper manual")));
    const QPoint aufNote(raster->xVonSchritt(0) + 6, raster->yVonHoehe(60) + NotenRaster::kZeilenHoehe / 2);
    QMouseEvent ueber(QEvent::MouseMove, QPointF(aufNote), QPointF(raster->mapToGlobal(aufNote)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(raster, &ueber);
    CHECK(hinweis->text() == raster->manualText(0));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CEMBALO_REGISTER_BILD"); !ziel.isEmpty())
    {
        for (const char* n : {"fourFoot", "coupler"}) raster->setzeSpurSichtbar(LeistenSpur{Steuerspur::Sustain, QLatin1String(n)}, true);
        raster->markiere({NotenOrt{8, 64}});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1280, 820);
        editor.show();
        raster->zeigeHoehe(62);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }

    // an der Harfe: keine Manuale, kein Menue, keine Hinweiszeile
    const QString harfe = QDir(ordner.path()).filePath(QStringLiteral("harfe.lvinst"));
    REQUIRE(speichereInstrument(zupftest::zupfInstrument("concert_harp", inst, QStringLiteral("lib:concert_harp")), harfe));
    InstrumentEditor andere;
    REQUIRE(andere.zeige(probe(harfe, 60), QStringLiteral("Mel")));
    CHECK_FALSE(andere.raster()->hatZweiManuale());
    CHECK(andere.findChild<QLabel*>(QStringLiteral("instrumentManualHint"))->isHidden());
    andere.raster()->markiere({NotenOrt{0, 60}});
    CHECK_FALSE(andere.raster()->setzeManual(true));
}

TEST_CASE("Loop 34k-8f-2 Chords: Griffbilder der Instrumente des Kerns (GR1 a)")
{
    using namespace lumi::loop;
    Anwendung anwendung;
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopZupfKernChords"));
    QSettings().clear();
    AkkordFenster::setzeSpielartMerken(false);
    const QJsonObject inst = zupftest::gestimmteInstrumente();

    // der Waechter: je Instrument des Kerns mit Saitensatz eine Sammlung mit seiner Stimmung, jedes Griffbild in der Grenze
    struct Fall
    {
        const char* vorlage;
        const char* sammlung;
        int zahl;
        int capo;  // so hoch, dass Griffbilder herausfallen (S260: die Oud mit 16 Buenden greift bis zum 10. Bund)
    };
    for (const Fall& f : {Fall{"classical_guitar", "guitar", 2069, 6}, Fall{"lute", "lute", 468, 6}, Fall{"oud", "oud", 468, 10}})
    {
        CAPTURE(f.vorlage);
        Instrument i = zupftest::zupfInstrument(f.vorlage, inst, {});
        uebernimmKernSaiten(i);
        REQUIRE(i.saiten.istSaiteninstrument());
        const std::vector<Akkord> alle = mitgelieferteAkkorde(i.saiten);
        CHECK(static_cast<int>(alle.size()) == f.zahl);  // rot, wenn sich die Stimmung im Kern aendert: make_chords.py nachziehen
        for (const Akkord& a : alle)
        {
            CAPTURE(a.name.toStdString());
            CHECK(a.name.startsWith(QLatin1String(f.sammlung) + QLatin1Char('/')));
            CHECK(a.istGriffbild());
            CHECK(a.leer == i.saiten.leer);
            CHECK(*std::max_element(a.buende.begin(), a.buende.end()) <= i.saiten.buende);
            CHECK(toeneDesGriffbilds(a, i.saiten).has_value());
        }
        // mit Capo nur, was ueber dem Capo in der Grenze liegt
        i.saiten.capo = f.capo;
        const std::vector<Akkord> mitCapo = mitgelieferteAkkorde(i.saiten);
        CHECK(mitCapo.size() < alle.size());
        CHECK_FALSE(mitCapo.empty());
        for (const Akkord& a : mitCapo) CHECK(*std::max_element(a.buende.begin(), a.buende.end()) <= i.saiten.buende - f.capo);
        MESSAGE(std::string(f.vorlage) << ": " << alle.size() << " Griffbilder, mit Capo " << f.capo << " " << mitCapo.size());
    }

    // das Fenster mit einer Laute des Kerns: die Lagen der Laute, keine der Gitarre
    Instrument laute = zupftest::zupfInstrument("lute", inst, {});
    uebernimmKernSaiten(laute);
    AkkordFenster fenster;
    const Strum strum;
    fenster.setzeZiel(QStringLiteral("Mel"), QStringLiteral("Lute"), laute.saiten, strum, 4);
    fenster.liesNeu();
    REQUIRE(fenster.waehleOrdner(QStringLiteral("root:0:major")));
    CHECK(fenster.galerieZeilen() == QStringList{QStringLiteral("[C major · 3]"), QStringLiteral("lute/c_major_1"),
                                                 QStringLiteral("lute/c_major_2"), QStringLiteral("lute/c_major_3")});
    REQUIRE(fenster.waehle(QStringLiteral("lute/c_major_1")));
    auto* gerechnet = fenster.findChild<QLabel*>(QStringLiteral("chordComputed"));
    REQUIRE(gerechnet != nullptr);
    CHECK(gerechnet->isVisibleTo(&fenster));
    // ein Capo, das die Grenze verschiebt, liest neu: nur Lagen, die ueber ihm noch in die 12 Buende passen
    Saitensatz capo = laute.saiten;
    capo.capo = 9;
    fenster.setzeZiel(QStringLiteral("Mel"), QStringLiteral("Lute"), capo, strum, 4);
    REQUIRE(fenster.waehleOrdner(QStringLiteral("root:0")));
    for (const QString& zeile : fenster.galerieZeilen())
    {
        if (zeile.startsWith(QLatin1Char('['))) continue;
        Akkord a;
        REQUIRE(holeAkkord(zeile, a));
        CHECK(passtZu(a, capo));
    }

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CHORD_KERN_BILD"); !ziel.isEmpty())
    {
        fenster.setzeZiel(QStringLiteral("Mel"), QStringLiteral("Lute"), laute.saiten, strum, 4);
        REQUIRE(fenster.waehleOrdner(QStringLiteral("root:0")));
        REQUIRE(fenster.waehle(QStringLiteral("lute/c_major_1")));
        fenster.setAttribute(Qt::WA_DontShowOnScreen);
        fenster.show();
        QCoreApplication::processEvents();
        CHECK(fenster.grab().save(ziel));
        fenster.hide();
    }
    QSettings().clear();
}

TEST_CASE("Loop 34k-8f-3 Creator: die Zeile Tuning einer Laute des Kerns (ZG2 a)")
{
    using namespace lumi::loop;
    Anwendung anwendung;
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    Instrument laute = zupftest::zupfInstrument("lute", inst, QStringLiteral("lib:lute"));
    const QString datei = QDir(ordner.path()).filePath(QStringLiteral("laute.lvinst"));
    REQUIRE(speichereInstrument(laute, datei));
    Instrument geladen;
    REQUIRE(holeInstrument(datei, geladen));

    InstrumentCreator creator;
    creator.oeffne(geladen);
    CHECK_FALSE(creator.geaendert());
    SaitenZeile* zeile = creator.saitenZeile();
    REQUIRE(zeile != nullptr);
    CHECK(zeile->vomKern());
    CHECK(zeile->saiten().leer == std::vector<int>{38, 41, 43, 48, 53, 57, 62, 67});

    // gezeigt, aber gesperrt: Stimmung (der Kern statt der Auswahl), Saiten, Toene, Scale, Fretless; Frets 12; kein Hebel
    auto* kern = zeile->findChild<QLabel*>(QStringLiteral("creatorTuningCore"));
    REQUIRE(kern != nullptr);
    CHECK_FALSE(kern->isHidden());
    CHECK(kern->text() == QStringLiteral("From core: Plucked string"));
    CHECK(zeile->findChild<QComboBox*>(QStringLiteral("creatorTuning"))->isHidden());
    CHECK_FALSE(zeile->findChild<QSpinBox*>(QStringLiteral("creatorStringCount"))->isEnabled());
    for (int i = 1; i <= 8; ++i) CHECK_FALSE(zeile->findChild<QSpinBox*>(QStringLiteral("creatorString%1").arg(i))->isEnabled());
    CHECK_FALSE(zeile->findChild<QDoubleSpinBox*>(QStringLiteral("creatorScale"))->isEnabled());
    CHECK_FALSE(zeile->findChild<QCheckBox*>(QStringLiteral("creatorFretless"))->isEnabled());
    auto* frets = zeile->findChild<QSpinBox*>(QStringLiteral("creatorFrets"));
    REQUIRE(frets != nullptr);
    CHECK(frets->value() == 12);
    CHECK_FALSE(frets->isEnabled());
    CHECK(zeile->findChild<QCheckBox*>(QStringLiteral("creatorTremoloArm"))->isHidden());
    // was gesperrt ist, aendert auch der Weg ueber die Setter nicht
    zeile->setzeTon(0, 40);
    zeile->setzeAnzahl(6);
    zeile->setzeMensur(650.0);
    zeile->setzeHebel(true);
    zeile->waehleVorlage(0);
    CHECK(creator.instrument().saiten == geladen.saiten);
    CHECK_FALSE(creator.geaendert());

    // frei: Capo (hoechstens die Buende des Instruments) und String choice — gespeichert und wieder geladen
    auto* capo = zeile->findChild<QSpinBox*>(QStringLiteral("creatorCapo"));
    REQUIRE(capo != nullptr);
    CHECK(capo->isEnabled());
    capo->setValue(3);
    zeile->setzeWahl(Saitenwahl::Hand);
    CHECK(creator.instrument().saiten.capo == 3);
    CHECK(creator.instrument().saiten.wahl == Saitenwahl::Hand);
    CHECK(creator.instrument().saiten.leer == geladen.saiten.leer);
    CHECK(creator.geaendert());
    REQUIRE(creator.speichere());
    Instrument wieder;
    REQUIRE(holeInstrument(datei, wieder));
    CHECK(wieder.saiten.capo == 3);
    CHECK(wieder.saiten.wahl == Saitenwahl::Hand);
    CHECK(wieder.saiten.leer == geladen.saiten.leer);
    CHECK(wieder.saiten.buende == 12);

    // Play as: Hammer-on spielt zwei Noten, die zweite gebunden; Strum und die Planung nehmen den Satz des Kerns
    auto* wahl = creator.findChild<QComboBox*>(QStringLiteral("creatorPlayAs"));
    REQUIRE(wahl != nullptr);
    CHECK_FALSE(wahl->isHidden());
    wahl->setCurrentIndex(wahl->findData(static_cast<int>(InstrumentCreator::SpielAls::HammerOn)));
    Q_EMIT wahl->activated(wahl->currentIndex());
    const Muster m = creator.vorhoerNoten(60);
    REQUIRE(m.noten.size() == 2);
    CHECK(m.noten[1].hoehe == 60);
    CHECK(m.noten[1].artikulationen == kLegato);
    auto* strum = creator.findChild<StrumZeile*>();
    REQUIRE(strum != nullptr);
    CHECK_FALSE(strum->isHidden());

    // ohne Kern-Schicht: die Zeile wieder frei, die Grenze faellt weg
    Instrument ohne = geladen;
    ohne.schichten = {Schicht{}};
    creator.oeffne(ohne);
    CHECK_FALSE(zeile->vomKern());
    CHECK(creator.instrument().saiten.buende == 0);
    CHECK(zeile->findChild<QSpinBox*>(QStringLiteral("creatorString1"))->isEnabled());
    CHECK(zeile->findChild<QSpinBox*>(QStringLiteral("creatorFrets"))->parentWidget()->isHidden());

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_KERN_BILD"); !ziel.isEmpty())
    {
        creator.oeffne(wieder);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.resize(1400, 900);
        creator.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        CHECK(creator.grab().save(ziel));
        creator.hide();
    }
}

TEST_CASE("Loop 34k-8g-1b RA1 a: der Kern rechnet nur bis zum Ende des Tons, was bleibt, ist Bit fuer Bit dasselbe")
{
    // RA1 a (S241): ein Ton mit Ende (`endeMs`) wurde bis −60 dB gerechnet (bis 30 s) und erst dann abgeschnitten. Jetzt endet die
    // Rechnung `kGrenzeNachEndeS` hinter dem Ende. Soll: der Ton ohne Ende, von Hand abgedaempft wie in `rendereTon`.
    using namespace lumi::loop;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    const auto abgedaempft = [](Klang k, double endeMs, int rate) {
        const std::int64_t ende = std::max<std::int64_t>(1, std::llround(endeMs * static_cast<double>(rate) / 1000.0));
        if (k.frames() <= ende) return k;
        const std::int64_t blende = std::min<std::int64_t>(ende, std::max<std::int64_t>(1, std::llround(kAbdaempfenMs * rate / 1000.0)));
        for (std::int64_t f = ende - blende; f < ende; ++f)
        {
            const auto faktor = static_cast<float>(static_cast<double>(ende - f) / static_cast<double>(blende + 1));
            k.daten[static_cast<std::size_t>(2 * f)] *= faktor;
            k.daten[static_cast<std::size_t>(2 * f + 1)] *= faktor;
        }
        k.daten.resize(static_cast<std::size_t>(2 * ende));
        return k;
    };
    struct Fall
    {
        const char* vorlage;
        int hoehe, saite;
        int dauerMs, endeMs;
        int artikulationen;
        int rate;
    };
    for (const Fall& f : {Fall{"classical_guitar", 57, 3, 1000, 2000, 0, 48000},     // klingt ueber das Ende hinaus
                          Fall{"classical_guitar", 57, 3, 1000, 1000, 0, 44100},     // umgesetzt, Ende mit der Note
                          Fall{"classical_guitar", 57, 3, 1000, 6000, kPalmMute, 48000},  // endet vorher von selbst
                          Fall{"lute", 55, 4, 500, 1500, 0, 48000},
                          Fall{"oud", 52, 3, 500, 800, 0, 44100}})
    {
        CAPTURE(f.vorlage);
        CAPTURE(f.endeMs);
        CAPTURE(f.rate);
        Instrument i = zupftest::zupfInstrument(f.vorlage, inst, QStringLiteral("lib:") + QString::fromLatin1(f.vorlage));
        uebernimmKernSaiten(i);
        TonAngabe t;
        t.instrument = QStringLiteral("x");
        t.hoehe = f.hoehe;
        t.saite = f.saite;
        t.dauerMs = f.dauerMs;
        t.artikulationen = f.artikulationen;
        TonAngabe mitEnde = t;
        mitEnde.endeMs = f.endeMs;
        const auto t0 = std::chrono::steady_clock::now();
        const Klang ohne = rendereTon(i, t, f.rate);
        const auto t1 = std::chrono::steady_clock::now();
        const Klang mit = rendereTon(i, mitEnde, f.rate);
        const auto t2 = std::chrono::steady_clock::now();
        REQUIRE(ohne.frames() > 0);
        const Klang soll = abgedaempft(ohne, f.endeMs, f.rate);
        CHECK(mit.frames() == soll.frames());
        CHECK(mit.daten == soll.daten);
        MESSAGE(std::string(f.vorlage) << " " << f.hoehe << ", Ende " << f.endeMs << " ms, " << f.rate << " Hz: ohne Ende " << ohne.frames() / static_cast<double>(f.rate)
                          << " s in " << std::chrono::duration<double>(t1 - t0).count() << " s, mit Ende " << mit.frames() / static_cast<double>(f.rate)
                          << " s in " << std::chrono::duration<double>(t2 - t1).count() << " s");
    }
}

TEST_CASE("Loop 34k-8g-1 Messfall: alle Spielweisen ueber den Weg der App (LUMIVIZ_8G_MESSUNG)")
{
    // 8g-1 (S241): was nur die App tut — Gitarre, Laute, Oud als eigene Datei, geladen wie im Programm, je Spielweise ein Loop
    // (ein Takt, 120 BPM) durch Planung (Saitenwahl, Strum, Kette als ein Ton) und Rechenkern, mit Koerper und mitschwingenden
    // Saiten. Die Note auf der mittleren Saite am 2. Bund, eine Sekunde; der Akkord der erste Dur-Akkord der mitgelieferten
    // Sammlung des Instruments, ohne und mit Capo 2. Je Spielweise:
    // - Lautheit des Durchlaufs (EBU R128 aus `AudioCore`): integriert, Momentary-Maximum, gegen Down am Momentary-Maximum (das
    //   Flageolett gegen die leere Saite); der lauteste Einzelton mit seiner Note;
    // - Spitze in dBFS und gegen Down: die Testinstrumente tragen noch keinen gemessenen Pegel (der kommt mit der `.lvinst` in
    //   34k-9), eine absolute Grenze wie LV1 a gilt hier nicht;
    // - Rechenzeit: die Toene des Durchlaufs (`rendereTon`, ein Thread), das Kleinere aus zwei Laeufen (der erste laedt Koerper
    //   und Tafel), gegen die Dauer der gerechneten Toene.
    // Geprueft wird nur: kein Durchlauf still, keine Zahl unendlich. Ergebnis als Tabelle nach `<datei.md>`; `LUMIVIZ_34K_NUR`
    // waehlt Instrumente. Ohne Variable nur diese Meldung.
    using namespace lumi::loop;
    const char* ziel = std::getenv("LUMIVIZ_8G_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_8G_MESSUNG=<datei.md> misst alle Spielweisen an Gitarre, Laute, Oud ueber Planung und Rechenkern (Lautheit, Spitze, Rechenzeit)");
        return;
    }
    const std::string nur = std::getenv("LUMIVIZ_34K_NUR") != nullptr ? std::getenv("LUMIVIZ_34K_NUR") : "";
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(ordner.path());
    struct Zurueck
    {
        ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    const QJsonObject inst = zupftest::gestimmteInstrumente();
    constexpr int kRate = 48000;

    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# Gezupfte Saite — Spielweisen über den Weg der App (34k-8g-1)\n\n"
          "> Geschrieben vom Testfall `Loop 34k-8g-1 Messfall` (`LUMIVIZ_8G_MESSUNG`), nicht von Hand. Gitarre, Laute, Oud als eigene "
          "Datei, geladen wie im Programm; je Spielweise ein Loop (ein Takt, 120 BPM, 2 s) durch Planung und Rechenkern, mit Körper und "
          "mitschwingenden Saiten. Die Note auf der mittleren Saite am 2. Bund, 1 s; Ketten wechseln nach 250 ms; der Akkord ist der "
          "erste Dur-Akkord der mitgelieferten Sammlung. *gegen* = Momentary-Maximum gegen Down (das Flageolett gegen die leere "
          "Saite); *Spitze* = Sample-Spitze des Durchlaufs — die Testinstrumente tragen noch keinen gemessenen Pegel (der kommt mit "
          "der `.lvinst` in 34k-9), deshalb zählt nur *Spitze gegen Down*; *lautester Ton* = Momentary-Maximum des lautesten "
          "Einzeltons mit seiner Note; *Rechenzeit* = Töne des Durchlaufs auf einem Thread, das Kleinere aus zwei Läufen, gegen die "
          "Dauer der gerechneten Töne; *davon Kern* = derselbe Auftrag nur am Kern (Aufbau und Schleife über die Länge des Klangs, "
          "ohne Faltung mit dem Körper); *Steg s* = derselbe Auftrag durch `rechneStegTon` (Kern, Faltung, Ende am Druck); "
          "*Ton s* = `rendereTon` mit schon geladenem Instrument; *Tondauer* = Summe der Längen der gerechneten Klänge.\n\n";
    md << "| Instrument | Spielweise | Töne | LUFS integriert | Momentary max | gegen LU | Spitze dBFS | Spitze gegen Down dB | lautester Ton LUFS (Note) | Rechenzeit s (% der Tondauer) | davon Kern s (%) | Steg s | Ton s | Tondauer s |\n"
          "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    const auto zahl = [](double x, int stellen) {
        if (!std::isfinite(x) || x <= lumi::audio::kLufsSilence) return std::string("—");
        std::ostringstream o;
        o << std::fixed << std::setprecision(stellen) << x;
        return o.str();
    };

    for (const std::string vorlage : {"classical_guitar", "lute", "oud"})
    {
        if (!nur.empty() && ("," + nur + ",").find("," + vorlage + ",") == std::string::npos) continue;
        CAPTURE(vorlage);
        // das Instrument als eigene Datei, einmal ohne, einmal mit Capo 2
        Instrument i = zupftest::zupfInstrument(vorlage, inst, QStringLiteral("lib:") + QString::fromStdString(vorlage));
        uebernimmKernSaiten(i);
        REQUIRE(i.saiten.istSaiteninstrument());
        const QString datei = QStringLiteral("kern_") + QString::fromStdString(vorlage);
        REQUIRE(speichereInstrument(i, ordner.filePath(datei + QStringLiteral(".lvinst"))));
        Instrument mitCapo = i;
        mitCapo.saiten.capo = 2;
        REQUIRE(speichereInstrument(mitCapo, ordner.filePath(datei + QStringLiteral("_capo.lvinst"))));
        const QString name = QStringLiteral("user:") + datei, nameCapo = name + QStringLiteral("_capo");
        const InstrumentVon auskunft = instrumentAuskunft();
        REQUIRE(auskunft(name).saiten == i.saiten);
        REQUIRE(auskunft(nameCapo).saiten.capo == 2);

        const int s = i.saiten.anzahl() / 2;
        const int h = i.saiten.leer[static_cast<std::size_t>(s)] + 2;
        const auto note = [&](int schritt, int laenge, int hoehe, int art = 0) {
            Note n{schritt, laenge, hoehe};
            n.saite = s;
            n.artikulationen = art;
            return n;
        };
        // der erste Dur-Akkord der Sammlung, die das Instrument mit und ohne Capo spielen kann
        const std::vector<Akkord> akkorde = mitgelieferteAkkorde(mitCapo.saiten);
        const auto dur = std::find_if(akkorde.begin(), akkorde.end(), [](const Akkord& a) { return a.art == QLatin1String("major"); });
        REQUIRE(dur != akkorde.end());
        const std::vector<Note> griff = akkordNoten(*dur, i.saiten, 0, 8, 0), griffCapo = akkordNoten(*dur, mitCapo.saiten, 0, 8, 0);
        REQUIRE(griff.size() >= 3);
        REQUIRE(griffCapo.size() == griff.size());

        struct Spielweise
        {
            std::string name;
            bool capo = false;
            std::vector<Note> noten;
            std::vector<Anschlag> anschlaege;
            std::vector<SpurPunkt> vibrato;
        };
        std::vector<Spielweise> alle;
        alle.push_back({"Down", false, {note(0, 8, h)}, {}, {}});
        alle.push_back({"Up", false, {note(0, 8, h)}, {Anschlag{0, Anschlagart::Auf, -1.0}}, {}});
        alle.push_back({"Palm mute", false, {note(0, 8, h, kPalmMute)}, {}, {}});
        alle.push_back({"Down leer", false, {note(0, 8, h - 2)}, {}, {}});
        alle.push_back({"Harmonic (12. Bund)", false, {note(0, 8, h - 2 + 12, kHarmonic)}, {}, {}});
        alle.push_back({"Tapping", false, {note(0, 8, h, kTapping)}, {}, {}});
        alle.push_back({"Hammer-on 2 → 4", false, {note(0, 2, h), note(2, 6, h + 2, kLegato)}, {}, {}});
        alle.push_back({"Pull-off 4 → 2", false, {note(0, 2, h + 2), note(2, 6, h, kLegato)}, {}, {}});
        alle.push_back({"Slide 2 → 4", false, {note(0, 2, h), note(2, 6, h + 2, kSlide)}, {}, {}});
        Note bend = note(0, 8, h);
        bend.bend = {{0.0, 0.0}, {0.3, 1.0}};
        alle.push_back({"Bend 1 Halbton", false, {bend}, {}, {}});
        alle.push_back({"Vibrato 30 Cent", false, {note(0, 8, h)}, {}, {{0.0, 30.0}}});
        alle.push_back({"Strum Down " + dur->titel.toStdString(), false, griff, {Anschlag{0, Anschlagart::Ab, -1.0}}, {}});
        alle.push_back({"Strum Up " + dur->titel.toStdString(), false, griff, {Anschlag{0, Anschlagart::Auf, -1.0}}, {}});
        alle.push_back({"Strum Down, Capo 2", true, griffCapo, {Anschlag{0, Anschlagart::Ab, -1.0}}, {}});

        double downMomentan = lumi::audio::kLufsSilence, downSpitze = lumi::audio::kLufsSilence, leerMomentan = lumi::audio::kLufsSilence;
        for (const Spielweise& w : alle)
        {
            CAPTURE(w.name);
            Loop loop;
            Muster m;
            m.name = QStringLiteral("Probe");
            m.art = MusterArt::Instrument;
            m.instrument = w.capo ? nameCapo : name;
            m.takte = 1;
            m.noten = w.noten;
            m.anschlaege = w.anschlaege;
            m.zeitspuren.von(Steuerspur::Vibrato) = w.vibrato;
            loop.muster.push_back(m);
            loop.kanaele = {{QStringLiteral("Probe"), true, {{m.name, 0, 1}}}};
            loop.richte();

            const Ablauf ablauf = plane(loop, kRate, auskunft);
            // zweimal gerechnet, das Kleinere: der erste Lauf eines Instruments laedt Koerper und Tafel
            Klaenge klaenge;
            double sekunden = 1e9;
            for (int lauf = 0; lauf < 2; ++lauf)
            {
                const auto t0 = std::chrono::steady_clock::now();
                klaenge = looptest::klaengeOhneEngine(ablauf);
                sekunden = std::min(sekunden, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            double tondauer = 0.0, lautesterTon = lumi::audio::kLufsSilence, kernAllein = 0.0, stegTon = 0.0, nurTon = 0.0;
            int toene = 0;
            QString lautesterName;
            for (std::size_t k = 0; k < klaenge.size(); ++k)
            {
                const std::shared_ptr<const Klang>& klang = klaenge[k];
                if (klang == nullptr || klang->frames() == 0) continue;
                tondauer += static_cast<double>(klang->frames()) / kRate;
                ++toene;
                const QString& kname = ablauf.klangNamen[static_cast<qsizetype>(k)];
                const double einzeln = lumi::audio::measureLoudness(klang->daten, kRate).momentaryMaxLufs;
                if (einzeln > lautesterTon) lautesterTon = einzeln, lautesterName = kname;
                // derselbe Auftrag nur am Kern (Aufbau und Schleife ueber die Laenge des Klangs), ohne Faltung mit dem Koerper
                TonAngabe ta;
                Instrument geladen;
                if (zerlegeTon(kname, ta) && ta.teil != TonTeil::Eigen && holeInstrument(ta.instrument, geladen))
                {
                    const Schicht& sk = geladen.schichten.front();
                    const std::shared_ptr<const lumi::core_models::ToneCore> tk = tonkernFuer(sk);
                    const std::shared_ptr<const BodenImKlang> bk = bodenVon(sk.koerper);
                    if (tk != nullptr && bk != nullptr)
                    {
                        // wie `rechneAmSteg` in Instrument.cpp: bei der festen Rate des Kerns (RU1 a)
                        const double fest = lumi::core_models::cores().type(sk.kernName.toStdString())->info.fixedRate;
                        const int kernRate = fest > 0.0 ? static_cast<int>(fest) : kRate;
                        lumi::core_models::ToneJob a = auftragAmSteg(geladen, sk, ta.hoehe, tonHz(ta.hoehe), &ta, std::llround(ta.dauerMs * kRate / 1000.0), 0,
                                                                 kRate, kernRate);
                        a.bridge = bk->steg;
                        double bester = 1e9;
                        for (int lauf = 0; lauf < 2; ++lauf)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            const std::unique_ptr<lumi::core_models::BridgeCalculation> r = tk->beginAtBridge(a);
                            std::vector<lumi::core_models::BridgeForce> kraft;
                            if (r) r->advance(klang->frames() * kernRate / kRate, kraft);
                            bester = std::min(bester, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        kernAllein += bester;
                        // derselbe Auftrag durch `rechneStegTon` (Kern, Faltung mit dem Koerper, Ende am Druck)
                        double besterSteg = 1e9;
                        for (int lauf = 0; lauf < 2; ++lauf)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            (void)rechneStegTon(*tk, a, *bk, klang->frames() * kernRate / kRate);
                            besterSteg = std::min(besterSteg, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        stegTon += besterSteg;
                        // der ganze Ton mit schon geladenem Instrument (ohne `holeInstrument`)
                        double besterTon = 1e9;
                        for (int lauf = 0; lauf < 2; ++lauf)
                        {
                            const auto t0 = std::chrono::steady_clock::now();
                            (void)rendereTon(geladen, ta, kRate);
                            besterTon = std::min(besterTon, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        }
                        nurTon += besterTon;
                    }
                }
            }
            REQUIRE(ablauf.durchlaufFrames > 0);
            std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
            rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
            const lumi::audio::Loudness l = lumi::audio::measureLoudness(aus, kRate);
            if (w.name == "Down") downMomentan = l.momentaryMaxLufs, downSpitze = l.peakDb;
            if (w.name == "Down leer") leerMomentan = l.momentaryMaxLufs;
            const bool flageolett = w.name.rfind("Harmonic", 0) == 0;
            const double bezug = flageolett ? leerMomentan : downMomentan;
            const double gegen = w.name == "Down" ? std::nan("") : l.momentaryMaxLufs - bezug;
            TonAngabe t;
            const int lautesteHoehe = zerlegeTon(lautesterName, t) ? t.hoehe : -1;

            CHECK(l.momentaryMaxLufs > lumi::audio::kLufsSilence);
            CHECK(std::isfinite(l.peakDb));
            CHECK(std::isfinite(sekunden));
            md << "| " << vorlage << " | " << w.name << " | " << toene << " | " << zahl(l.lufs, 1) << " | " << zahl(l.momentaryMaxLufs, 1)
               << " | " << zahl(gegen, 1) << (flageolett ? " (leer)" : "") << " | " << zahl(l.peakDb, 1) << " | "
               << zahl(w.name == "Down" ? std::nan("") : l.peakDb - downSpitze, 1) << " | " << zahl(lautesterTon, 1) << " ("
               << lautesteHoehe << ") | " << zahl(sekunden, 2) << " (" << zahl(tondauer > 0.0 ? 100.0 * sekunden / tondauer : std::nan(""), 1)
               << " %) | " << zahl(kernAllein, 2) << " (" << zahl(tondauer > 0.0 ? 100.0 * kernAllein / tondauer : std::nan(""), 1) << " %) | "
               << zahl(stegTon, 2) << " | " << zahl(nurTon, 2) << " | " << zahl(tondauer, 2) << " |\n";
            md.flush();
            MESSAGE(vorlage << " " << w.name << ": " << toene << " Toene, Momentary max " << l.momentaryMaxLufs << " LUFS, Spitze " << l.peakDb
                            << " dBFS, " << sekunden << " s fuer " << tondauer << " s Ton");
        }
    }
}

TEST_CASE("Loop GS-4 Messfall: LU je dB Stufe am Modell (CA3, LUMIVIZ_CA3_MESSUNG)")
{
    // CA3 a (S262): die Tafel der Iowa-Gitarre (GS7-4 a) wird um den Faktor des Modells geweitet (wie GS7-4-1 a an der
    // Oud). Je Instrument acht Lagen, je ein Ton von 1 s ueber Planung und Rechenkern (Saite waehlt das Programm), mit
    // Staerke 0 dB und −10 dB; LU je dB = Unterschied des Momentary-Maximums / 10. Die Oud ist die Gegenprobe des
    // Verfahrens (S260: Median 0,736). Ohne Variable nur diese Meldung.
    using namespace lumi::loop;
    const char* ziel = std::getenv("LUMIVIZ_CA3_MESSUNG");
    if (ziel == nullptr || *ziel == '\0')
    {
        MESSAGE("LUMIVIZ_CA3_MESSUNG=<datei.md> misst LU je dB Stufe an classical_guitar_6d und oud (Median ueber acht Lagen)");
        return;
    }
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    constexpr int kRate = 48000;
    const InstrumentVon auskunft = instrumentAuskunft();
    std::ofstream md(ziel, std::ios::binary);
    REQUIRE(md.good());
    md << "# LU je dB Stufe am Modell (CA3, S262)\n\n> Geschrieben vom Testfall `Loop GS-4 Messfall` (`LUMIVIZ_CA3_MESSUNG`). "
          "Je Lage ein Ton von 1 s (120 BPM, 8 Schritte) ueber Planung und Rechenkern, Staerke 0 und −10 dB; Momentary-Maximum "
          "(EBU R128).\n\n| Instrument | Note | 0 dB LUFS | −10 dB LUFS | LU je dB |\n|---|---|---|---|---|\n";
    const std::map<std::string, std::vector<int>> lagen = {{"classical_guitar_6d", {40, 45, 50, 55, 60, 65, 70, 76}},
                                                           {"oud", {40, 45, 50, 55, 60, 65, 70, 74}}};
    for (const auto& [name, hoehen] : lagen)
    {
        CAPTURE(name);
        REQUIRE(auskunft(QString::fromStdString(name)).saiten.istSaiteninstrument());
        std::vector<double> faktoren;
        for (const int hoehe : hoehen)
        {
            double lufs[2] = {0.0, 0.0};
            for (int k = 0; k < 2; ++k)
            {
                Loop loop;
                Muster m;
                m.name = QStringLiteral("Probe");
                m.art = MusterArt::Instrument;
                m.instrument = QString::fromStdString(name);
                m.takte = 1;
                Note n{0, 8, hoehe};
                n.laut = k == 0 ? 1.0 : std::pow(10.0, -10.0 / 20.0);
                m.noten = {n};
                loop.muster.push_back(m);
                loop.kanaele = {{QStringLiteral("Probe"), true, {{m.name, 0, 1}}}};
                loop.richte();
                const Ablauf ablauf = plane(loop, kRate, auskunft);
                const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
                REQUIRE(ablauf.durchlaufFrames > 0);
                std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
                rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
                lufs[k] = lumi::audio::measureLoudness(aus, kRate).momentaryMaxLufs;
                CHECK(lufs[k] > lumi::audio::kLufsSilence);
            }
            const double faktor = (lufs[0] - lufs[1]) / 10.0;
            faktoren.push_back(faktor);
            md << "| " << name << " | " << hoehe << " | " << lufs[0] << " | " << lufs[1] << " | " << faktor << " |\n";
        }
        std::sort(faktoren.begin(), faktoren.end());
        const double median = 0.5 * (faktoren[3] + faktoren[4]);
        md << "| " << name << " | **Median** | | | **" << median << "** |\n";
        md.flush();
        MESSAGE(name << ": Median " << median << " LU je dB (" << faktoren.front() << " … " << faktoren.back() << ")");
    }
}

TEST_CASE("Loop GS-4 Capricho: Griffe der Planung (CA1, S262)")
{
    // CA1 a (S262): Vor dem Bau der Saiten aus der Lage des Barres zaehlen, wie viele Toene die Planung schon auf die
    // Saite der Lage legt. Der Fall schreibt je Note den Griff der Planung (`greifeNoten`) und prueft, dass jede
    // gebundene Note (Legato, Slide) ihre vorige auf derselben Saite findet und die Flageoletts am 7. Bund den dritten
    // Teilton spielen. Mit `LUMIVIZ_CA1_GRIFFE=<datei.tsv>` schreibt er die Griffe als Tabelle.
    using namespace lumi::loop;
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Loop loop;
    QStringList fehler;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/capricho_arabe_demo.lvloop"), loop, &fehler));
    loop.richte();
    REQUIRE(loop.muster.size() == 1u);
    const Muster& muster = loop.muster.front();
    const InstrumentVon auskunft = instrumentAuskunft();
    const Saitensatz saiten = auskunft(muster.instrument).saiten;
    REQUIRE(saiten.anzahl() == 6);
    CHECK(saiten.leer.front() == 38);  // D2: die sechste Saite in D
    const std::vector<Griff> griffe = greifeNoten(muster, saiten);
    REQUIRE(griffe.size() == muster.noten.size());
    int verbunden = 0, fehlt = 0, flageoletts = 0;
    for (std::size_t i = 0; i < griffe.size(); ++i)
    {
        const Note& n = muster.noten[i];
        if ((n.artikulationen & kVerbunden) != 0)
        {
            ++verbunden;
            if (griffe[i].verbindungFehlt)
            {
                ++fehlt;
                MESSAGE("ohne vorige Note: Schritt " << n.schritt << " Hoehe " << n.hoehe);
            }
        }
        if ((n.artikulationen & kHarmonic) != 0 && n.schritt == 0)
        {
            ++flageoletts;
            CHECK(griffe[i].teilton == 3);
        }
    }
    CHECK(fehlt == 0);
    CHECK(flageoletts == 3);
    MESSAGE(muster.noten.size() << " Noten, " << verbunden << " gebunden, davon ohne vorige Note " << fehlt);

    const QString ziel = qEnvironmentVariable("LUMIVIZ_CA1_GRIFFE");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_CA1_GRIFFE nicht gesetzt: keine Tabelle geschrieben");
        return;
    }
    std::ofstream aus(ziel.toStdString());
    REQUIRE(aus.good());
    aus << "schritt\tversatz\thoehe\tartikulationen\tsaite_gesetzt\tsaite\tbund\tgreifbar\tteilton\n";
    for (std::size_t i = 0; i < griffe.size(); ++i)
    {
        const Note& n = muster.noten[i];
        const Griff& g = griffe[i];
        aus << n.schritt << '\t' << n.versatzAnfang << '\t' << n.hoehe << '\t' << n.artikulationen << '\t' << n.saite << '\t'
            << g.saite << '\t' << g.bund << '\t' << (g.greifbar ? 1 : 0) << '\t' << g.teilton << '\n';
    }
}
