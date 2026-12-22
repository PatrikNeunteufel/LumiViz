/**
 ****************************************************************************************
 * @file   test_LoopGeraeusche.cpp
 * @brief  Loop, S303: Loslass- und Pedalgeraeusche des Fluegels (docs/audio/Spielweisen_Konzept.md §4.1, UF10 a, GR2 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Engine; die Dateien aus `asset/loop` (die Test-Exe aus dem Projekt-Root starten).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Geraeusche.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Rechenkern.hpp"
#include "loop/Wellenform.hpp"

#include "LoopOhneEngine.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct MitApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Zwei Takte zu 16 Schritten (125 ms); das Pedal getreten in den Schritten 0–6 und 8–14.
Loop klavierLoop(int wiederholungen = 1)
{
    Loop loop;
    loop.laut = 1.0;
    Muster m;
    m.name = QStringLiteral("P");
    m.art = MusterArt::Instrument;
    m.takte = 2;
    m.instrument = QStringLiteral("grand_piano");
    m.noten = {Note{0, 4, 48, 0.6}, Note{4, 4, 64, 0.5}, Note{28, 4, 60, 1.0}};
    m.zeitspuren.von(Steuerspur::Sustain) = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}, {8.0, 0.0}, {8.0, 1.0}, {14.0, 1.0}, {14.0, 0.0}};
    loop.muster = {m};
    loop.kanaele = {Kanal{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, wiederholungen)}}};
    loop.richte();
    return loop;
}

/// Name -> Schlaege der Geraeusche eines Ablaufs.
std::map<QString, std::vector<Schlag>> geraeusche(const Ablauf& ablauf)
{
    std::map<QString, std::vector<Schlag>> aus;
    for (const Stimme& s : ablauf.stimmen)
        if (s.klang >= 0 && istGeraeuschKlang(ablauf.klangNamen[s.klang]))
        {
            CHECK_FALSE(s.schneidet);
            CHECK(std::is_sorted(s.schlaege.begin(), s.schlaege.end(), [](const Schlag& a, const Schlag& b) { return a.frame < b.frame; }));
            aus[ablauf.klangNamen[s.klang]] = s.schlaege;
        }
    return aus;
}

double db(double faktor)
{
    return 20.0 * std::log10(faktor);
}

}  // namespace

TEST_SUITE("LoopGeraeusche")
{
    TEST_CASE("Loop Geraeusche GR2 a: die Datei traegt noises, eine aeltere hat keine")
    {
        Tastatur t;
        CHECK(t.geraeusche == TastenGeraeusche::Keine);
        CHECK(tastaturAlsJson(t).value(QStringLiteral("noises")).toString() == QStringLiteral("none"));  // immer geschrieben
        t.geraeusche = TastenGeraeusche::Fluegel;
        QJsonObject o = tastaturAlsJson(t);
        CHECK(o.value(QStringLiteral("noises")).toString() == QStringLiteral("grand"));
        CHECK(tastaturAusJson(o) == t);
        o[QStringLiteral("noises")] = QStringLiteral("wurst");
        CHECK(tastaturAusJson(o).geraeusche == TastenGeraeusche::Keine);
        o.remove(QStringLiteral("noises"));
        CHECK(tastaturAusJson(o).geraeusche == TastenGeraeusche::Keine);
    }

    TEST_CASE("Loop Geraeusche GR2 a: alle Klaenge des Satzes liegen da und stehen in keiner Auswahl")
    {
        MitApp app;
        QStringList namen;
        for (int taste = kTastaturMin; taste <= kTastaturMax; ++taste) namen << QStringLiteral("noise:grand_rel_%1").arg(taste, 3, 10, QLatin1Char('0'));
        for (const char* n : {"down_1", "down_2", "up_1", "up_2"}) namen << QStringLiteral("noise:grand_pedal_") + QLatin1String(n);
        for (const QString& name : namen)
        {
            CAPTURE(name.toStdString());
            CHECK(QFileInfo(klangDatei(name)).isFile());
            const Klang k = looptest::liesWav(klangDatei(name));
            CHECK(k.frames() > kRate / 4);
            CHECK(k.frames() < kRate);
        }
        for (const QString& name : bibliotheksKlaenge()) CHECK_FALSE(name.contains(QStringLiteral("grand_rel")));
        CHECK(klangDatei(QStringLiteral("noise:../kit/kick")).isEmpty());
        CHECK(klangDatei(QStringLiteral("noise:")).isEmpty());
    }

    TEST_CASE("Loop Geraeusche GR2 a: Loslassen am Ende jeder Note, Pedal an jedem Wechsel")
    {
        MitApp app;
        const InstrumentVon saiten = instrumentAuskunft();
        const Loop loop = klavierLoop();
        const Ablauf ablauf = plane(loop, kRate, saiten);
        CHECK(ablauf.klangNamen == loop.klangNamen(saiten));
        const auto g = geraeusche(ablauf);
        REQUIRE(g.size() == 7);
        const auto frame = [&](const char* name) {
            const auto ort = g.find(QLatin1String("noise:grand_") + QLatin1String(name));
            REQUIRE(ort != g.end());
            REQUIRE(ort->second.size() == 1);
            return ort->second.front().frame;
        };
        const auto schritt = [&](double s) { return std::llround(s * ablauf.schrittFrames); };
        // die Taste geht am Ende der Note hoch, auch wenn das Pedal den Ton haelt
        CHECK(frame("rel_048") == schritt(4));
        CHECK(frame("rel_064") == schritt(8));
        CHECK(frame("rel_060") == ablauf.durchlaufFrames - 1);  // am Ende des Durchlaufs: noch in ihm
        CHECK(frame("pedal_down_1") == 0);
        CHECK(frame("pedal_up_1") == schritt(6));
        CHECK(frame("pedal_down_2") == schritt(8));
        CHECK(frame("pedal_up_2") == schritt(14));

        // der Clip allein plant dieselben (Sanduhr, Freeze, Bounce)
        const std::optional<Loop> fassung = clipFassung(loop, {0, 0}, saiten);
        REQUIRE(fassung.has_value());
        const auto allein = geraeusche(plane(*fassung, kRate, saiten));
        REQUIRE(allein.size() == g.size());
        for (const auto& [name, schlaege] : g)
        {
            REQUIRE(allein.contains(name));
            CHECK(allein.at(name).size() == schlaege.size());
        }

        // eingefroren und stumm: keine; zweimal wiederholt: doppelt so viele
        CHECK(geraeuscheImKanal(loop, 0, saiten, {{{0, 0}, QStringLiteral("x")}}).empty());
        Loop stumm = loop;
        stumm.muster[0].stumm = true;
        CHECK(geraeuscheImKanal(stumm, 0, saiten).empty());
        CHECK(geraeuscheImKanal(klavierLoop(2), 0, saiten).size() == 14);
        CHECK(geraeuscheImKanal(loop, 0, {}).empty());
    }

    TEST_CASE("Loop Geraeusche GR2 a: der Pegel nach der SFZ, am Level des Instruments, mit Muster und Panorama")
    {
        const GeraeuschAuskunft a{TastenGeraeusche::Fluegel, 4.7215};
        CHECK(db(loslassFaktor(a, 1.0, 0.0)) == doctest::Approx(-3.85 - 37.0));
        CHECK(db(loslassFaktor(a, 1.0, 1.5)) == doctest::Approx(-3.85 - 40.0));
        CHECK(db(loslassFaktor(a, 0.1, 0.0)) == doctest::Approx(-3.85 - 37.0 - 16.4));
        CHECK(loslassFaktor(a, 0.0, 0.0) == 0.0);
        CHECK(db(pedalFaktor(a, true)) == doctest::Approx(-3.85 - 20.0));
        CHECK(db(pedalFaktor(a, false)) == doctest::Approx(-3.85 - 19.0));
        CHECK(pedalFaktor({TastenGeraeusche::Fluegel, 2.36075}, true) == doctest::Approx(0.5 * pedalFaktor(a, true)));

        MitApp app;
        Loop loop = klavierLoop();
        loop.muster[0].laut = 0.5;
        loop.muster[0].pan = 1.0;
        loop.laut = 0.5;
        const InstrumentVon saiten = instrumentAuskunft();
        const auto g = geraeusche(plane(loop, kRate, saiten));
        const Schlag& ab = g.at(QStringLiteral("noise:grand_pedal_down_1")).front();
        CHECK(ab.links == doctest::Approx(0.0));
        CHECK(ab.rechts == doctest::Approx(0.25 * pedalFaktor(*saiten(QStringLiteral("grand_piano")).geraeusche, true)));
    }

    TEST_CASE("Loop Geraeusche GR2 a: abgeschaltet bleibt alles andere, wie es war")
    {
        MitApp app;
        const InstrumentVon saiten = instrumentAuskunft();
        for (const char* mit : {"grand_piano", "grand_piano_glass", "grand_piano_glass_thin"}) CHECK(saiten(QLatin1String(mit)).geraeusche);
        for (const char* ohne : {"upright_piano", "honky_tonk_piano", "concert_harp", "trumpet", "piano"})
            CHECK_FALSE(saiten(QLatin1String(ohne)).geraeusche);

        const InstrumentVon aus = [saiten](const QString& n) {
            InstrumentAuskunft a = saiten(n);
            a.geraeusche.reset();
            return a;
        };
        const Loop loop = klavierLoop();
        const Ablauf mit = plane(loop, kRate, saiten);
        const Ablauf ohne = plane(loop, kRate, aus);
        CHECK(geraeusche(ohne).empty());
        std::vector<const Stimme*> uebrige;
        for (const Stimme& s : mit.stimmen)
            if (!istGeraeuschKlang(mit.klangNamen[s.klang])) uebrige.push_back(&s);
        REQUIRE(uebrige.size() == ohne.stimmen.size());
        for (std::size_t i = 0; i < uebrige.size(); ++i)
        {
            CHECK(mit.klangNamen[uebrige[i]->klang] == ohne.klangNamen[ohne.stimmen[i].klang]);
            REQUIRE(uebrige[i]->schlaege.size() == ohne.stimmen[i].schlaege.size());
            for (std::size_t k = 0; k < uebrige[i]->schlaege.size(); ++k)
            {
                CHECK(uebrige[i]->schlaege[k].frame == ohne.stimmen[i].schlaege[k].frame);
                CHECK(uebrige[i]->schlaege[k].links == ohne.stimmen[i].schlaege[k].links);
            }
        }
    }

    TEST_CASE("Loop Geraeusche GR2 a: gerechnet klingt das Pedal an seiner Stelle")
    {
        MitApp app;
        const InstrumentVon saiten = instrumentAuskunft();
        Loop loop = klavierLoop();
        loop.muster[0].noten.clear();  // nur das Pedal
        loop.richte();
        const Ablauf ablauf = plane(loop, kRate, saiten);
        const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
        std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames));
        rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
        const auto spitze = [&](double vonS, double bisS) {
            float m = 0.0f;
            for (auto i = static_cast<std::size_t>(vonS * kRate) * 2; i < static_cast<std::size_t>(bisS * kRate) * 2; ++i) m = std::max(m, std::abs(aus[i]));
            return static_cast<double>(m);
        };
        const Klang ab = looptest::liesWav(klangDatei(QStringLiteral("noise:grand_pedal_down_1")));
        float soll = 0.0f;
        for (const float v : ab.daten) soll = std::max(soll, std::abs(v));
        CHECK(spitze(0.0, 0.5) == doctest::Approx(soll * pedalFaktor(*saiten(QStringLiteral("grand_piano")).geraeusche, true)).epsilon(0.01));
        CHECK(spitze(0.51, 0.74) == 0.0);  // zwischen Treten (0 s, 0,5 s lang) und Loslassen (0,75 s) nichts
        CHECK(spitze(0.75, 1.0) > 0.0);
    }

    TEST_CASE("Loop Geraeusche UF12 a: der Haken im Instrument-Creator")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        const Instrument* fluegel = findeInstrument(QStringLiteral("grand_piano"));
        const Instrument* klavier = findeInstrument(QStringLiteral("upright_piano"));
        const Instrument* harfe = findeInstrument(QStringLiteral("piano"));
        REQUIRE(fluegel != nullptr);
        REQUIRE(klavier != nullptr);
        REQUIRE(harfe != nullptr);
        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        auto* haken = creator.findChild<QCheckBox*>(QStringLiteral("creatorNoises"));
        REQUIRE(haken != nullptr);
        creator.oeffne(*fluegel);
        CHECK_FALSE(haken->isHidden());
        CHECK(haken->isChecked());
        CHECK(creator.instrument() == *fluegel);  // Oeffnen aendert nichts
        haken->setChecked(false);
        CHECK(creator.instrument().tastatur->geraeusche == TastenGeraeusche::Keine);
        haken->setChecked(true);
        CHECK(creator.instrument() == *fluegel);
        creator.oeffne(*klavier);
        CHECK_FALSE(haken->isHidden());
        CHECK_FALSE(haken->isChecked());
        creator.oeffne(*harfe);  // das einfache Piano hat keine Tastatur
        CHECK(haken->isHidden());
        // `LUMIVIZ_CREATOR_NOISES_BILD=<datei.png>` legt ein Bild ab
        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_NOISES_BILD"); !ziel.isEmpty())
        {
            creator.oeffne(*fluegel);
            creator.resize(1400, 900);
            CHECK(creator.grab().save(ziel));
        }
    }
}
