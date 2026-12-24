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

struct WithApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Zwei Takte zu 16 Schritten (125 ms); das Pedal getreten in den Schritten 0–6 und 8–14.
Loop pianoLoop(int repeats = 1)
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
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, repeats)}}};
    loop.sanitize();
    return loop;
}

/// Name -> Schlaege der Geraeusche eines Ablaufs.
std::map<QString, std::vector<Strike>> noises(const Procedure& procedure)
{
    std::map<QString, std::vector<Strike>> out;
    for (const Voice& s : procedure.voices)
        if (s.sound >= 0 && isNoiseSound(procedure.soundNames[s.sound]))
        {
            CHECK_FALSE(s.cuts);
            CHECK(std::is_sorted(s.strikes.begin(), s.strikes.end(), [](const Strike& a, const Strike& b) { return a.frame < b.frame; }));
            out[procedure.soundNames[s.sound]] = s.strikes;
        }
    return out;
}

double db(double factor)
{
    return 20.0 * std::log10(factor);
}

}  // namespace

TEST_SUITE("LoopNoises")
{
    TEST_CASE("Loop noises GR2 a: the file carries noises and an older one has none")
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

    TEST_CASE("Loop noises GR2 a: all sounds of the set are present and appear in no selection")
    {
        WithApp app;
        QStringList names;
        for (int key = kKeyboardMin; key <= kKeyboardMax; ++key) names << QStringLiteral("noise:grand_rel_%1").arg(key, 3, 10, QLatin1Char('0'));
        for (const char* n : {"down_1", "down_2", "up_1", "up_2"}) names << QStringLiteral("noise:grand_pedal_") + QLatin1String(n);
        for (const QString& name : names)
        {
            CAPTURE(name.toStdString());
            CHECK(QFileInfo(soundFile(name)).isFile());
            const Sound k = looptest::readWav(soundFile(name));
            CHECK(k.frames() > kRate / 4);
            CHECK(k.frames() < kRate);
        }
        for (const QString& name : librarySounds()) CHECK_FALSE(name.contains(QStringLiteral("grand_rel")));
        CHECK(soundFile(QStringLiteral("noise:../kit/kick")).isEmpty());
        CHECK(soundFile(QStringLiteral("noise:")).isEmpty());
    }

    TEST_CASE("Loop noises GR2 a: release at the end of every note and pedal at every change")
    {
        WithApp app;
        const InstrumentLookup strings = instrumentInfo();
        const Loop loop = pianoLoop();
        const Procedure procedure = plane(loop, kRate, strings);
        CHECK(procedure.soundNames == loop.soundNames(strings));
        const auto g = noises(procedure);
        REQUIRE(g.size() == 7);
        const auto frame = [&](const char* name) {
            const auto place = g.find(QLatin1String("noise:grand_") + QLatin1String(name));
            REQUIRE(place != g.end());
            REQUIRE(place->second.size() == 1);
            return place->second.front().frame;
        };
        const auto step = [&](double s) { return std::llround(s * procedure.stepFrames); };
        // die Taste geht am Ende der Note hoch, auch wenn das Pedal den Ton haelt
        CHECK(frame("rel_048") == step(4));
        CHECK(frame("rel_064") == step(8));
        CHECK(frame("rel_060") == procedure.passFrames - 1);  // am Ende des Durchlaufs: noch in ihm
        CHECK(frame("pedal_down_1") == 0);
        CHECK(frame("pedal_up_1") == step(6));
        CHECK(frame("pedal_down_2") == step(8));
        CHECK(frame("pedal_up_2") == step(14));

        // der Clip allein plant dieselben (Sanduhr, Freeze, Bounce)
        const std::optional<Loop> version = clipVersion(loop, {0, 0}, strings);
        REQUIRE(version.has_value());
        const auto alone = noises(plane(*version, kRate, strings));
        REQUIRE(alone.size() == g.size());
        for (const auto& [name, beats] : g)
        {
            REQUIRE(alone.contains(name));
            CHECK(alone.at(name).size() == beats.size());
        }

        // eingefroren und stumm: keine; zweimal wiederholt: doppelt so viele
        CHECK(noisesInChannel(loop, 0, strings, {{{0, 0}, QStringLiteral("x")}}).empty());
        Loop muted = loop;
        muted.pattern[0].muted = true;
        CHECK(noisesInChannel(muted, 0, strings).empty());
        CHECK(noisesInChannel(pianoLoop(2), 0, strings).size() == 14);
        CHECK(noisesInChannel(loop, 0, {}).empty());
    }

    TEST_CASE("Loop noises GR2 a: the level after the SFZ; on the Level of the instrument; with pattern and pan")
    {
        const NoiseInfo a{KeyNoises::GrandPiano, 4.7215};
        CHECK(db(releaseFactor(a, 1.0, 0.0)) == doctest::Approx(-3.85 - 37.0));
        CHECK(db(releaseFactor(a, 1.0, 1.5)) == doctest::Approx(-3.85 - 40.0));
        CHECK(db(releaseFactor(a, 0.1, 0.0)) == doctest::Approx(-3.85 - 37.0 - 16.4));
        CHECK(releaseFactor(a, 0.0, 0.0) == 0.0);
        CHECK(db(pedalFactor(a, true)) == doctest::Approx(-3.85 - 20.0));
        CHECK(db(pedalFactor(a, false)) == doctest::Approx(-3.85 - 19.0));
        CHECK(pedalFactor({KeyNoises::GrandPiano, 2.36075}, true) == doctest::Approx(0.5 * pedalFactor(a, true)));

        WithApp app;
        Loop loop = pianoLoop();
        loop.pattern[0].loudness = 0.5;
        loop.pattern[0].pan = 1.0;
        loop.loudness = 0.5;
        const InstrumentLookup strings = instrumentInfo();
        const auto g = noises(plane(loop, kRate, strings));
        const Strike& ab = g.at(QStringLiteral("noise:grand_pedal_down_1")).front();
        CHECK(ab.left == doctest::Approx(0.0));
        CHECK(ab.right == doctest::Approx(0.25 * pedalFactor(*strings(QStringLiteral("grand_piano")).noises, true)));
    }

    TEST_CASE("Loop noises GR2 a: switched off everything else stays as it was")
    {
        WithApp app;
        const InstrumentLookup strings = instrumentInfo();
        for (const char* with : {"grand_piano", "grand_piano_glass", "grand_piano_glass_thin"}) CHECK(strings(QLatin1String(with)).noises);
        for (const char* without : {"upright_piano", "honky_tonk_piano", "concert_harp", "trumpet", "piano"})
            CHECK_FALSE(strings(QLatin1String(without)).noises);

        const InstrumentLookup out = [strings](const QString& n) {
            InstrumentInfo a = strings(n);
            a.noises.reset();
            return a;
        };
        const Loop loop = pianoLoop();
        const Procedure with = plane(loop, kRate, strings);
        const Procedure without = plane(loop, kRate, out);
        CHECK(noises(without).empty());
        std::vector<const Voice*> remaining;
        for (const Voice& s : with.voices)
            if (!isNoiseSound(with.soundNames[s.sound])) remaining.push_back(&s);
        REQUIRE(remaining.size() == without.voices.size());
        for (std::size_t i = 0; i < remaining.size(); ++i)
        {
            CHECK(with.soundNames[remaining[i]->sound] == without.soundNames[without.voices[i].sound]);
            REQUIRE(remaining[i]->strikes.size() == without.voices[i].strikes.size());
            for (std::size_t k = 0; k < remaining[i]->strikes.size(); ++k)
            {
                CHECK(remaining[i]->strikes[k].frame == without.voices[i].strikes[k].frame);
                CHECK(remaining[i]->strikes[k].left == without.voices[i].strikes[k].left);
            }
        }
    }

    TEST_CASE("Loop noises GR2 a: when computed the pedal sounds at its position")
    {
        WithApp app;
        const InstrumentLookup strings = instrumentInfo();
        Loop loop = pianoLoop();
        loop.pattern[0].notes.clear();  // nur das Pedal
        loop.sanitize();
        const Procedure procedure = plane(loop, kRate, strings);
        const Sounds sounds = looptest::soundsWithoutEngine(procedure);
        std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames));
        compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
        const auto peak = [&](double fromS, double toS) {
            float m = 0.0f;
            for (auto i = static_cast<std::size_t>(fromS * kRate) * 2; i < static_cast<std::size_t>(toS * kRate) * 2; ++i) m = std::max(m, std::abs(out[i]));
            return static_cast<double>(m);
        };
        const Sound ab = looptest::readWav(soundFile(QStringLiteral("noise:grand_pedal_down_1")));
        float target = 0.0f;
        for (const float v : ab.data) target = std::max(target, std::abs(v));
        CHECK(peak(0.0, 0.5) == doctest::Approx(target * pedalFactor(*strings(QStringLiteral("grand_piano")).noises, true)).epsilon(0.01));
        CHECK(peak(0.51, 0.74) == 0.0);  // zwischen Treten (0 s, 0,5 s lang) und Loslassen (0,75 s) nichts
        CHECK(peak(0.75, 1.0) > 0.0);
    }

    TEST_CASE("Loop noises UF12 a: the check mark in the Instrument Creator")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        const Instrument* grandPiano = findInstrument(QStringLiteral("grand_piano"));
        const Instrument* piano = findInstrument(QStringLiteral("upright_piano"));
        const Instrument* harp = findInstrument(QStringLiteral("piano"));
        REQUIRE(grandPiano != nullptr);
        REQUIRE(piano != nullptr);
        REQUIRE(harp != nullptr);
        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        auto* checkBox = creator.findChild<QCheckBox*>(QStringLiteral("creatorNoises"));
        REQUIRE(checkBox != nullptr);
        creator.openInstrument(*grandPiano);
        CHECK_FALSE(checkBox->isHidden());
        CHECK(checkBox->isChecked());
        CHECK(creator.instrument() == *grandPiano);  // Oeffnen aendert nichts
        checkBox->setChecked(false);
        CHECK(creator.instrument().keyboard->noises == KeyNoises::None);
        checkBox->setChecked(true);
        CHECK(creator.instrument() == *grandPiano);
        creator.openInstrument(*piano);
        CHECK_FALSE(checkBox->isHidden());
        CHECK_FALSE(checkBox->isChecked());
        creator.openInstrument(*harp);  // das einfache Piano hat keine Tastatur
        CHECK(checkBox->isHidden());
        // `LUMIVIZ_CREATOR_NOISES_BILD=<datei.png>` legt ein Bild ab
        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_NOISES_BILD"); !target.isEmpty())
        {
            creator.openInstrument(*grandPiano);
            creator.resize(1400, 900);
            CHECK(creator.grab().save(target));
        }
    }
}
