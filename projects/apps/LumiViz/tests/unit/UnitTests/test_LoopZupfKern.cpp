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
 *
 * Ohne Fenster; die Faelle 8e-2 rechnen Toene des Kerns mit Koerper (einige Sekunden).
 ****************************************************************************************
 */
#include <doctest.h>

#include "ZupfInstrument.hpp"
#include "InstrumentCore/Umsetzer.hpp"
#include "loop/Boden.hpp"
#include "LoopOhneEngine.hpp"  // klaengeOhneEngine
#include "loop/Akkord.hpp"
#include "loop/AkkordFenster.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/SaitenZeile.hpp"
#include "loop/Loop.hpp"
#include "loop/Rechenkern.hpp"
#include "loop/Saiten.hpp"
#include "loop/Saitenplan.hpp"
#include "loop/StegTon.hpp"
#include "loop/StrumZeile.hpp"

#include <QApplication>
#include <QCheckBox>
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

#include <algorithm>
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
    for (const Fall& f : {Fall{"classical_guitar", 19, false, 650.0}, Fall{"lute", 12, false, 625.0}, Fall{"oud", 12, true, 600.0}})
    {
        CAPTURE(f.name);
        Instrument i = zupftest::zupfInstrument(f.name, inst, QStringLiteral("lib:") + QString::fromLatin1(f.name));
        REQUIRE(lumi::loop::saitenVomKern(i));
        const lumi::kern::KernSaitensatz satz = lumi::loop::kernSaitensatz(i);
        REQUIRE(satz.istSaitensatz());
        CHECK_FALSE(i.saiten.istSaiteninstrument());  // die Hilfe uebernimmt nicht selbst
        i.saiten.capo = 2;
        i.saiten.wahl = lumi::loop::Saitenwahl::Hand;
        i.saiten.strum.spreadMs = 12.0;
        i.saiten.hebelRunterHt = 2.0;  // ein Hebel, den der Kern nicht hat, faellt weg
        i.saiten.leer = {40, 45};      // was die Datei sonst nennt, geht unter
        lumi::loop::uebernimmKernSaiten(i);
        CHECK(i.saiten.leer == satz.leer);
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
        const int hoechste = static_cast<int>(satz.leer.size()) - 1;
        const int leer = satz.leer.back();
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
        CHECK_FALSE(lumi::loop::kernSaitensatz(i).istSaitensatz());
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
namespace lk = lumi::kern;

/// Eine Note wie `kern::einzelnote` bei 48 kHz, gehalten `ende` Frames, auf `saite` am `bund`.
lk::Tonauftrag note(int hoehe, int saite, int bund, lk::Frames ende = 48000, int stufe = 0)
{
    lk::Tonauftrag a = lk::einzelnote(hoehe, lumi::loop::tonHz(hoehe), stufe, ende, 0, 48000.0);
    a.noten.front().saite = saite;
    a.noten.front().bund = bund;
    return a;
}

/// Ein gebundenes Glied hinter der letzten Note: die vorige endet bei `beginn`.
void glied(lk::Tonauftrag& a, lk::Frames beginn, int hoehe, int bund, lk::Bindung bindung)
{
    lk::KettenNote n = a.noten.back();
    a.noten.back().ende = beginn;
    n.beginn = beginn;
    n.note = hoehe;
    n.hz = lumi::loop::tonHz(hoehe);
    n.bund = bund;
    n.bindung = bindung;
    n.getippt = false;
    n.teilton = 1;
    a.noten.push_back(n);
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
        lk::Tonauftrag e = note(57, 3, 2);
        e.noten.front().richtung = lk::Anschlagrichtung::Auf;
        CHECK(auftrag(up, 57) == e);
        TonAngabe pm = g;
        pm.artikulationen = lumi::loop::kPalmMute | lumi::loop::kTapping;
        e = note(57, 3, 2);
        e.noten.front().gedaempft = true;
        e.noten.front().getippt = true;
        CHECK(auftrag(pm, 57) == e);
    }
    SUBCASE("Flageolett: der Bund zaehlt die gegriffene Stelle")
    {
        TonAngabe h = g;  // E-Saite (5), natuerlich am 12. Bund: klingt 76, gegriffen leer
        h.saite = 5;
        h.hoehe = 76;
        h.teilton = 2;
        lk::Tonauftrag e = note(76, 5, 0);
        e.noten.front().teilton = 2;
        CHECK(auftrag(h, 76) == e);
        h.hoehe = 64 + 2 + 19;  // gegriffen am 2. Bund, Teilton 3
        h.teilton = 3;
        e = note(85, 5, 2);
        e.noten.front().teilton = 3;
        CHECK(auftrag(h, 85) == e);
    }
    SUBCASE("Kette: Hammer-on, dann Slide zurueck; Stufe; Einsatz; Versatz")
    {
        TonAngabe k = g;
        k.anschlagStufe = -6;
        k.verlauf = {{250, 59, false}, {500, 57, true}, {1200, 60, false}};  // der letzte liegt hinter dem Ende
        lk::Tonauftrag e = note(57, 3, 2, 48000, -6);
        glied(e, 12000, 59, 4, lk::Bindung::Legato);
        glied(e, 24000, 57, 2, lk::Bindung::Slide);
        CHECK(auftrag(k, 57) == e);
        CHECK(lk::pruefeAuftrag(auftrag(k, 57)).empty());
        // die Schicht setzt 100 ms spaeter ein: die Wechsel ruecken nach vorn, das Ende zaehlt ab dem Einsatz
        e = note(57, 3, 2, 48000, -6);
        glied(e, 12000 - 4800, 59, 4, lk::Bindung::Legato);
        glied(e, 24000 - 4800, 57, 2, lk::Bindung::Slide);
        CHECK(auftrag(k, 57, 4800) == e);
        // eine versetzte Schicht: ohne Saite und Bund, die Kette um den Versatz hoeher
        e = note(69, -1, -1, 48000, -6);
        glied(e, 12000, 71, -1, lk::Bindung::Legato);
        glied(e, 24000, 69, -1, lk::Bindung::Slide);
        CHECK(auftrag(k, 69) == e);
        // Palm mute bleibt ueber die Kette liegen, ein getippter Kopf bindet die Glieder nicht an
        k.artikulationen = lumi::loop::kPalmMute | lumi::loop::kTapping;
        const lk::Tonauftrag mit = auftrag(k, 57);
        REQUIRE(mit.noten.size() == 3);
        CHECK(mit.noten[0].getippt);
        CHECK(mit.noten[1].gedaempft);
        CHECK_FALSE(mit.noten[1].getippt);
    }
    SUBCASE("Bend und Vibrato als Spuren, Pitch nicht")
    {
        TonAngabe b = g;
        b.biegung = {{0, 0}, {200, 4}};
        b.vibrato = {{100, 30}};
        b.tonhoehe = {{0, 100}};
        b.kernSpuren = {};
        lk::Tonauftrag e = note(57, 3, 2);
        e.spuren.push_back({std::string(lk::spur::kBend), {{0, 0.0}, {9600, 200.0}}});
        e.spuren.push_back({std::string(lk::spur::kVibrato), {{4800, 30.0}}});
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
              lk::einzelnote(57, lumi::loop::tonHz(57), 0, 48000, 0, 48000.0));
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
    const std::shared_ptr<const lumi::kern::Tonkern> kern = lumi::loop::tonkernFuer(s);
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
        lumi::kern::Tonauftrag auftrag =
            lumi::loop::auftragAmSteg(gitarre, s, a->hoehe, lumi::loop::tonHz(a->hoehe), a, std::llround(a->dauerMs * kRate / 1000.0), 0, kRate, kRate);
        auftrag.steg = boden->steg;
        std::vector<float> soll = lumi::kern::setzeUm(lumi::loop::rechneStegTon(*kern, auftrag, *boden, grenze).stereo, 2, kRate, kRate);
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
    const lumi::kern::Tonauftrag a = auftragAmSteg(geladen, s, 57, tonHz(57), &saite, std::llround(saite.dauerMs * 48.0), 0, 48000, 48000);
    REQUIRE(a.noten.size() == 3);
    CHECK(a.noten[1].bindung == lumi::kern::Bindung::Legato);
    CHECK(a.noten[2].bindung == lumi::kern::Bindung::Slide);
    for (const lumi::kern::KettenNote& n : a.noten) CHECK(n.saite == 3);
    // C6 liegt auf keiner Saite in 19 Buenden: ohne Saite und Bund an den Kern
    const lumi::kern::Tonauftrag hoch = auftragAmSteg(geladen, s, 84, tonHz(84), &runde[3], 48000, 0, 48000, 48000);
    CHECK(hoch.noten.front().saite == -1);
    CHECK(hoch.noten.front().bund == -1);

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
    };
    for (const Fall& f : {Fall{"classical_guitar", "guitar", 2069}, Fall{"lute", "lute", 468}, Fall{"oud", "oud", 468}})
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
        i.saiten.capo = 6;
        const std::vector<Akkord> mitCapo = mitgelieferteAkkorde(i.saiten);
        CHECK(mitCapo.size() < alle.size());
        CHECK_FALSE(mitCapo.empty());
        for (const Akkord& a : mitCapo) CHECK(*std::max_element(a.buende.begin(), a.buende.end()) <= i.saiten.buende - 6);
        MESSAGE(std::string(f.vorlage) << ": " << alle.size() << " Griffbilder, mit Capo 6 " << mitCapo.size());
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
