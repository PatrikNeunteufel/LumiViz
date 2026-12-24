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

#include "loop/Noises.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Waveform.hpp"

#include "LoopWithoutEngine.hpp"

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
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = 2;
    m.instrument = QStringLiteral("grand_piano");
    m.notes = {Note{0, 4, 48, 0.6}, Note{4, 4, 64, 0.5}, Note{28, 4, 60, 1.0}};
    m.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}, {8.0, 0.0}, {8.0, 1.0}, {14.0, 1.0}, {14.0, 0.0}};
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, wiederholungen)}}};
    loop.sanitize();
    return loop;
}

/// Name -> Schlaege der Geraeusche eines Ablaufs.
std::map<QString, std::vector<Strike>> geraeusche(const Procedure& ablauf)
{
    std::map<QString, std::vector<Strike>> aus;
    for (const Voice& s : ablauf.voices)
        if (s.sound >= 0 && isNoiseSound(ablauf.soundNames[s.sound]))
        {
            CHECK_FALSE(s.cuts);
            CHECK(std::is_sorted(s.strikes.begin(), s.strikes.end(), [](const Strike& a, const Strike& b) { return a.frame < b.frame; }));
            aus[ablauf.soundNames[s.sound]] = s.strikes;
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
        Keyboard t;
        CHECK(t.noises == KeyNoises::None);
        CHECK(keyboardToJson(t).value(QStringLiteral("noises")).toString() == QStringLiteral("none"));  // immer geschrieben
        t.noises = KeyNoises::GrandPiano;
        QJsonObject o = keyboardToJson(t);
        CHECK(o.value(QStringLiteral("noises")).toString() == QStringLiteral("grand"));
        CHECK(keyboardFromJson(o) == t);
        o[QStringLiteral("noises")] = QStringLiteral("wurst");
        CHECK(keyboardFromJson(o).noises == KeyNoises::None);
        o.remove(QStringLiteral("noises"));
        CHECK(keyboardFromJson(o).noises == KeyNoises::None);
    }

    TEST_CASE("Loop Geraeusche GR2 a: alle Klaenge des Satzes liegen da und stehen in keiner Auswahl")
    {
        MitApp app;
        QStringList namen;
        for (int taste = kKeyboardMin; taste <= kKeyboardMax; ++taste) namen << QStringLiteral("noise:grand_rel_%1").arg(taste, 3, 10, QLatin1Char('0'));
        for (const char* n : {"down_1", "down_2", "up_1", "up_2"}) namen << QStringLiteral("noise:grand_pedal_") + QLatin1String(n);
        for (const QString& name : namen)
        {
            CAPTURE(name.toStdString());
            CHECK(QFileInfo(soundFile(name)).isFile());
            const Sound k = looptest::liesWav(soundFile(name));
            CHECK(k.frames() > kRate / 4);
            CHECK(k.frames() < kRate);
        }
        for (const QString& name : librarySounds()) CHECK_FALSE(name.contains(QStringLiteral("grand_rel")));
        CHECK(soundFile(QStringLiteral("noise:../kit/kick")).isEmpty());
        CHECK(soundFile(QStringLiteral("noise:")).isEmpty());
    }

    TEST_CASE("Loop Geraeusche GR2 a: Loslassen am Ende jeder Note, Pedal an jedem Wechsel")
    {
        MitApp app;
        const InstrumentLookup saiten = instrumentInfo();
        const Loop loop = klavierLoop();
        const Procedure ablauf = plane(loop, kRate, saiten);
        CHECK(ablauf.soundNames == loop.soundNames(saiten));
        const auto g = geraeusche(ablauf);
        REQUIRE(g.size() == 7);
        const auto frame = [&](const char* name) {
            const auto ort = g.find(QLatin1String("noise:grand_") + QLatin1String(name));
            REQUIRE(ort != g.end());
            REQUIRE(ort->second.size() == 1);
            return ort->second.front().frame;
        };
        const auto schritt = [&](double s) { return std::llround(s * ablauf.stepFrames); };
        // die Taste geht am Ende der Note hoch, auch wenn das Pedal den Ton haelt
        CHECK(frame("rel_048") == schritt(4));
        CHECK(frame("rel_064") == schritt(8));
        CHECK(frame("rel_060") == ablauf.passFrames - 1);  // am Ende des Durchlaufs: noch in ihm
        CHECK(frame("pedal_down_1") == 0);
        CHECK(frame("pedal_up_1") == schritt(6));
        CHECK(frame("pedal_down_2") == schritt(8));
        CHECK(frame("pedal_up_2") == schritt(14));

        // der Clip allein plant dieselben (Sanduhr, Freeze, Bounce)
        const std::optional<Loop> fassung = clipVersion(loop, {0, 0}, saiten);
        REQUIRE(fassung.has_value());
        const auto allein = geraeusche(plane(*fassung, kRate, saiten));
        REQUIRE(allein.size() == g.size());
        for (const auto& [name, schlaege] : g)
        {
            REQUIRE(allein.contains(name));
            CHECK(allein.at(name).size() == schlaege.size());
        }

        // eingefroren und stumm: keine; zweimal wiederholt: doppelt so viele
        CHECK(noisesInChannel(loop, 0, saiten, {{{0, 0}, QStringLiteral("x")}}).empty());
        Loop stumm = loop;
        stumm.pattern[0].muted = true;
        CHECK(noisesInChannel(stumm, 0, saiten).empty());
        CHECK(noisesInChannel(klavierLoop(2), 0, saiten).size() == 14);
        CHECK(noisesInChannel(loop, 0, {}).empty());
    }

    TEST_CASE("Loop Geraeusche GR2 a: der Pegel nach der SFZ, am Level des Instruments, mit Muster und Panorama")
    {
        const NoiseInfo a{KeyNoises::GrandPiano, 4.7215};
        CHECK(db(releaseFactor(a, 1.0, 0.0)) == doctest::Approx(-3.85 - 37.0));
        CHECK(db(releaseFactor(a, 1.0, 1.5)) == doctest::Approx(-3.85 - 40.0));
        CHECK(db(releaseFactor(a, 0.1, 0.0)) == doctest::Approx(-3.85 - 37.0 - 16.4));
        CHECK(releaseFactor(a, 0.0, 0.0) == 0.0);
        CHECK(db(pedalFactor(a, true)) == doctest::Approx(-3.85 - 20.0));
        CHECK(db(pedalFactor(a, false)) == doctest::Approx(-3.85 - 19.0));
        CHECK(pedalFactor({KeyNoises::GrandPiano, 2.36075}, true) == doctest::Approx(0.5 * pedalFactor(a, true)));

        MitApp app;
        Loop loop = klavierLoop();
        loop.pattern[0].loudness = 0.5;
        loop.pattern[0].pan = 1.0;
        loop.loudness = 0.5;
        const InstrumentLookup saiten = instrumentInfo();
        const auto g = geraeusche(plane(loop, kRate, saiten));
        const Strike& ab = g.at(QStringLiteral("noise:grand_pedal_down_1")).front();
        CHECK(ab.left == doctest::Approx(0.0));
        CHECK(ab.right == doctest::Approx(0.25 * pedalFactor(*saiten(QStringLiteral("grand_piano")).noises, true)));
    }

    TEST_CASE("Loop Geraeusche GR2 a: abgeschaltet bleibt alles andere, wie es war")
    {
        MitApp app;
        const InstrumentLookup saiten = instrumentInfo();
        for (const char* mit : {"grand_piano", "grand_piano_glass", "grand_piano_glass_thin"}) CHECK(saiten(QLatin1String(mit)).noises);
        for (const char* ohne : {"upright_piano", "honky_tonk_piano", "concert_harp", "trumpet", "piano"})
            CHECK_FALSE(saiten(QLatin1String(ohne)).noises);

        const InstrumentLookup aus = [saiten](const QString& n) {
            InstrumentInfo a = saiten(n);
            a.noises.reset();
            return a;
        };
        const Loop loop = klavierLoop();
        const Procedure mit = plane(loop, kRate, saiten);
        const Procedure ohne = plane(loop, kRate, aus);
        CHECK(geraeusche(ohne).empty());
        std::vector<const Voice*> uebrige;
        for (const Voice& s : mit.voices)
            if (!isNoiseSound(mit.soundNames[s.sound])) uebrige.push_back(&s);
        REQUIRE(uebrige.size() == ohne.voices.size());
        for (std::size_t i = 0; i < uebrige.size(); ++i)
        {
            CHECK(mit.soundNames[uebrige[i]->sound] == ohne.soundNames[ohne.voices[i].sound]);
            REQUIRE(uebrige[i]->strikes.size() == ohne.voices[i].strikes.size());
            for (std::size_t k = 0; k < uebrige[i]->strikes.size(); ++k)
            {
                CHECK(uebrige[i]->strikes[k].frame == ohne.voices[i].strikes[k].frame);
                CHECK(uebrige[i]->strikes[k].left == ohne.voices[i].strikes[k].left);
            }
        }
    }

    TEST_CASE("Loop Geraeusche GR2 a: gerechnet klingt das Pedal an seiner Stelle")
    {
        MitApp app;
        const InstrumentLookup saiten = instrumentInfo();
        Loop loop = klavierLoop();
        loop.pattern[0].notes.clear();  // nur das Pedal
        loop.sanitize();
        const Procedure ablauf = plane(loop, kRate, saiten);
        const Sounds klaenge = looptest::klaengeOhneEngine(ablauf);
        std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.passFrames));
        compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), aus.data());
        const auto spitze = [&](double vonS, double bisS) {
            float m = 0.0f;
            for (auto i = static_cast<std::size_t>(vonS * kRate) * 2; i < static_cast<std::size_t>(bisS * kRate) * 2; ++i) m = std::max(m, std::abs(aus[i]));
            return static_cast<double>(m);
        };
        const Sound ab = looptest::liesWav(soundFile(QStringLiteral("noise:grand_pedal_down_1")));
        float soll = 0.0f;
        for (const float v : ab.data) soll = std::max(soll, std::abs(v));
        CHECK(spitze(0.0, 0.5) == doctest::Approx(soll * pedalFactor(*saiten(QStringLiteral("grand_piano")).noises, true)).epsilon(0.01));
        CHECK(spitze(0.51, 0.74) == 0.0);  // zwischen Treten (0 s, 0,5 s lang) und Loslassen (0,75 s) nichts
        CHECK(spitze(0.75, 1.0) > 0.0);
    }

    TEST_CASE("Loop Geraeusche UF12 a: der Haken im Instrument-Creator")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        const Instrument* fluegel = findInstrument(QStringLiteral("grand_piano"));
        const Instrument* klavier = findInstrument(QStringLiteral("upright_piano"));
        const Instrument* harfe = findInstrument(QStringLiteral("piano"));
        REQUIRE(fluegel != nullptr);
        REQUIRE(klavier != nullptr);
        REQUIRE(harfe != nullptr);
        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        auto* haken = creator.findChild<QCheckBox*>(QStringLiteral("creatorNoises"));
        REQUIRE(haken != nullptr);
        creator.openInstrument(*fluegel);
        CHECK_FALSE(haken->isHidden());
        CHECK(haken->isChecked());
        CHECK(creator.instrument() == *fluegel);  // Oeffnen aendert nichts
        haken->setChecked(false);
        CHECK(creator.instrument().keyboard->noises == KeyNoises::None);
        haken->setChecked(true);
        CHECK(creator.instrument() == *fluegel);
        creator.openInstrument(*klavier);
        CHECK_FALSE(haken->isHidden());
        CHECK_FALSE(haken->isChecked());
        creator.openInstrument(*harfe);  // das einfache Piano hat keine Tastatur
        CHECK(haken->isHidden());
        // `LUMIVIZ_CREATOR_NOISES_BILD=<datei.png>` legt ein Bild ab
        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_NOISES_BILD"); !ziel.isEmpty())
        {
            creator.openInstrument(*fluegel);
            creator.resize(1400, 900);
            CHECK(creator.grab().save(ziel));
        }
    }
}
