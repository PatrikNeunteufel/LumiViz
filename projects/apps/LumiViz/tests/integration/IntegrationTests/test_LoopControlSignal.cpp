/**
 ****************************************************************************************
 * @file   test_LoopSteuersignal.cpp
 * @brief  Loop: das Steuersignal aus einem Kanal und der Baustein Sidechain
 *         (docs/audio/Loop_Konzept.md §4p, Stufe 15l; Entscheide Patrik WV5 a, ST1 a, ST2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton und ohne Engine: der kleine Loop hat einen Kanal Pad (ein gehaltener Ton 0,5 ueber
 * das ganze Muster, mit einem Sidechain) und einen Kanal Kick (0,8 fuer 100 ms am Anfang).
 * Die Faelle pruefen die Kennung der Kanaele und die Datei (Fassung 17), den Kreis, die
 * Rechnung im Klangerzeuger gegen eine Huelle von Hand, Freeze und Abdruck, den Austausch
 * und das Fenster *Clip effects*. `LUMIVIZ_SIDECHAIN_BILD=<datei.png>` legt ein Bild des
 * Fensters mit dem Baustein Sidechain ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Exchange.hpp"
#include "loop/ClipEffectWindow.hpp"
#include "loop/Freeze.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/SignalPath.hpp"
#include "loop/Waveform.hpp"

#include <QApplication>
#include <QComboBox>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QSlider>
#include <QStackedWidget>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;
constexpr int kPass = 88200;  ///< vier Takte zu einem Schlag bei 120 BPM
constexpr int kKickFrames = 4410;  ///< 100 ms
constexpr float kKick = 0.8f;
constexpr float kPad = 0.5f;

Pattern drumPattern(const QString& name, const QString& sound)
{
    Pattern m;
    m.name = name;
    m.lanes = {{name.left(1), sound, 1.0, 0.0, false}};
    m.rows = {{1.0}};
    return m;
}

/// Pad (Kanal 0) mit einem Sidechain, der Kick (Kanal 1) nennt; Lautstaerke des Loops 1.
Loop controlLoop(double depthDb = 12.0)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    loop.pattern = {drumPattern(QStringLiteral("Pad"), QStringLiteral("pad.wav")),
                   drumPattern(QStringLiteral("Kick"), QStringLiteral("kick.wav")),
                   drumPattern(QStringLiteral("Hat"), QStringLiteral("hat.wav"))};
    loop.channels = {{QStringLiteral("Pad"), true, {LoopClip{QStringLiteral("Pad"), 0, 1}}},
                    {QStringLiteral("Kick"), true, {LoopClip{QStringLiteral("Kick"), 0, 1}}}};
    loop.sanitize();
    loop.channels[0].clips[0].effects.series = {ClipSidechain{true, loop.channels[1].id, depthDb, 0.1, 10.0}};
    loop.sanitize();
    return loop;
}

ClipSidechain& sidechainIn(Loop& loop, int channel)
{
    return std::get<ClipSidechain>(loop.channels[static_cast<std::size_t>(channel)].clips[0].effects.series[0]);
}

std::shared_ptr<const Sounds> soundsFor(const QStringList& names)
{
    Sounds all;
    for (const QString& name : names)
    {
        Sound sound;
        if (name == QStringLiteral("kick.wav"))
            sound.data.assign(2 * kKickFrames, kKick);
        else if (name == QStringLiteral("pad.wav"))
            sound.data.assign(2 * kPass, kPad);
        else
            sound.data.assign(2 * 1000, 0.3f);
        all.push_back(std::make_shared<const Sound>(std::move(sound)));
    }
    return std::make_shared<const Sounds>(std::move(all));
}

/// Einen Durchlauf aus dem Klangerzeuger, in Bloecken wie der Mixer.
std::vector<float> play(const Loop& loop, int block = 441, int frames = kPass)
{
    SoundGenerator generator;
    generator.setProgram(buildProgram(loop, kRate, soundsFor(loop.soundNames())));
    std::vector<float> values(2 * static_cast<std::size_t>(frames));
    for (int position = 0; position < frames; position += block)
        generator.render(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(block, frames - position));
    return values;
}

/// Der Faktor des Sidechains je Abtastwert, von Hand: die Huelle folgt der Spitze des Kicks
/// mit Attack und Release (Tiefpaesse erster Ordnung), der Ton faellt um Tiefe mal Huelle dB.
std::vector<double> factorByHand(double depthDb, double attackMs, double releaseMs, int frames = kPass)
{
    const double a = 1.0 - std::exp(-1000.0 / (attackMs * kRate));
    const double r = 1.0 - std::exp(-1000.0 / (releaseMs * kRate));
    std::vector<double> factor(static_cast<std::size_t>(frames));
    double envelope = 0.0;
    for (int f = 0; f < frames; ++f)
    {
        const double peak = f < kKickFrames ? kKick : 0.0;
        envelope += (peak > envelope ? a : r) * (peak - envelope);
        factor[static_cast<std::size_t>(f)] = std::pow(10.0, -depthDb * std::min(envelope, 1.0) / 20.0);
    }
    return factor;
}

double largestDistance(const std::vector<float>& a, const std::vector<float>& b, std::size_t to)
{
    double distance = 0.0;
    for (std::size_t i = 0; i < std::min({to, a.size(), b.size()}); ++i)
        distance = std::max(distance, std::abs(static_cast<double>(a[i]) - b[i]));
    return distance;
}

}  // namespace

TEST_CASE("Loop control signal 15l: id per channel; file version 17; the effect block Sidechain")
{
    Loop loop = controlLoop();
    CHECK(loop.channels[0].id == 1);
    CHECK(loop.channels[1].id == 2);
    CHECK(channelWithId(loop, 2) == 1);
    CHECK(channelWithId(loop, 0) == -1);
    CHECK(channelWithId(loop, 9) == -1);
    CHECK(controlId(loop.channels[0].clips[0].effects.series[0]) == 2);
    CHECK(controlId(ClipEffectBlock(ClipHall{})) == 0);

    SUBCASE("the file: id per channel; sidechain with all fields; the same when read again")
    {
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray channels = json.value(QStringLiteral("channels")).toArray();
        CHECK(channels[0].toObject().value(QStringLiteral("id")).toInt() == 1);
        CHECK(channels[1].toObject().value(QStringLiteral("id")).toInt() == 2);
        const QJsonObject effectBlock =
            channels[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject().value(QStringLiteral("path")).toArray()[0].toObject();
        CHECK(effectBlock.value(QStringLiteral("type")).toString() == QStringLiteral("sidechain"));
        CHECK(effectBlock.value(QStringLiteral("on")).toBool());
        CHECK(effectBlock.value(QStringLiteral("channel")).toInt() == 2);
        CHECK(effectBlock.value(QStringLiteral("depth")).toDouble() == 12.0);
        CHECK(effectBlock.value(QStringLiteral("attack")).toDouble() == 0.1);
        CHECK(effectBlock.value(QStringLiteral("release")).toDouble() == 10.0);
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == loop);
    }
    SUBCASE("Version 16 without id: sanitize assigns the ids in the sequence of the channels")
    {
        QJsonObject json = alsJson(loop);
        json[QStringLiteral("version")] = 16;
        QJsonArray channels = json.value(QStringLiteral("channels")).toArray();
        for (int i = 0; i < channels.size(); ++i)
        {
            QJsonObject k = channels[i].toObject();
            k.remove(QStringLiteral("id"));
            k[QStringLiteral("clips")] = QJsonArray{QJsonObject{{QStringLiteral("pattern"), k.value(QStringLiteral("name"))}}};
            channels[i] = k;
        }
        json[QStringLiteral("channels")] = channels;
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.channels[0].id == 1);
        CHECK(loaded.channels[1].id == 2);
    }
    SUBCASE("the limits: depth; attack; release; an id below 0 becomes none")
    {
        sidechainIn(loop, 0) = ClipSidechain{true, -3, 99.0, 0.0, 99999.0};
        loop.sanitize();
        const ClipSidechain& s = sidechainIn(loop, 0);
        CHECK(s.channel == 0);
        CHECK(s.depthDb == kSidechainDepthMaxDb);
        CHECK(s.attackMs == kSidechainAttackMinMs);
        CHECK(s.releaseMs == kSidechainReleaseMaxMs);
    }
    SUBCASE("Renaming and moving do not change the id")
    {
        loop.channels[1].name = QStringLiteral("Bass drum");
        std::swap(loop.channels[0], loop.channels[1]);
        loop.sanitize();
        CHECK(loop.channels[0].id == 2);
        CHECK(loop.channels[1].id == 1);
        CHECK(controlChannel(loop, 1, loop.channels[1].clips[0].effects.series[0]) == 0);
    }
    SUBCASE("duplicate and missing ids: the first one stays and the next one lies above every link")
    {
        Channel copy = loop.channels[1];
        copy.name = QStringLiteral("Kick 2");
        loop.channels.push_back(copy);  // dieselbe Kennung 2
        Channel without;
        without.name = QStringLiteral("Neu");
        loop.channels.push_back(without);
        sidechainIn(loop, 0).channel = 7;  // ein Verweis auf einen geloeschten Kanal
        loop.sanitize();
        CHECK(loop.channels[1].id == 2);
        CHECK(loop.channels[2].id == 8);
        CHECK(loop.channels[3].id == 9);
        CHECK(freeId(loop) == 10);
    }
}

TEST_CASE("Loop control signal 15l: a circle gives no signal and is in the report")
{
    Loop loop = controlLoop();
    const ClipEffectBlock padNamesKick = loop.channels[0].clips[0].effects.series[0];
    CHECK(controlChannel(loop, 0, padNamesKick) == 1);

    SUBCASE("the own channel is a circle")
    {
        sidechainIn(loop, 0).channel = loop.channels[0].id;
        CHECK(controlChannel(loop, 0, loop.channels[0].clips[0].effects.series[0]) == -1);
        QStringList report;
        loop.sanitize(&report);
        CHECK(report.contains(QStringLiteral("Sidechain in a loop: Pad from Pad")));
    }
    SUBCASE("two channels that name each other — also through an effect block that is switched off")
    {
        loop.channels[1].clips[0].effects.series = {ClipSidechain{false, loop.channels[0].id, 6.0, 5.0, 100.0}};
        CHECK(controlChannel(loop, 0, padNamesKick) == -1);
        CHECK(controlChannel(loop, 1, loop.channels[1].clips[0].effects.series[0]) == -1);
        QStringList report;
        loop.sanitize(&report);
        CHECK(report.contains(QStringLiteral("Sidechain in a loop: Pad from Kick")));
        CHECK(report.contains(QStringLiteral("Sidechain in a loop: Kick from Pad")));
        // und es klingt wie ohne Sidechain
        CHECK(plane(loop, kRate).taps.empty());
    }
    SUBCASE("a channel that does not exist")
    {
        sidechainIn(loop, 0).channel = 42;
        CHECK(controlChannel(loop, 0, loop.channels[0].clips[0].effects.series[0]) == -1);
        QStringList report;
        loop.sanitize(&report);
        CHECK(report.contains(QStringLiteral("Sidechain channel not found: 42 (channel Pad)")));
    }
}

TEST_CASE("Loop control signal 15l: the sound generator lowers the pad with the kick — before fader and switch")
{
    const std::vector<double> factor = factorByHand(12.0, 0.1, 10.0);

    SUBCASE("without an effective sidechain bit for bit as without the effect block")
    {
        Loop without = controlLoop();
        without.channels[0].clips[0].effects.series.clear();
        Loop out = controlLoop();
        sidechainIn(out, 0).an = false;
        CHECK(plane(out, kRate).taps.empty());
        const std::vector<float> a = play(without);
        const std::vector<float> b = play(out);
        // ohne eingeschalteten Baustein hat der Clip keinen Bus und der Kick keinen Abgriff
        CHECK(largestDistance(a, b, a.size()) == 0.0);
        CHECK(a[2 * 1000] == kKick + kPad);
        CHECK(a[2 * 10000] == kPad);
    }
    SUBCASE("the kick switched off: only the pad is heard; lowered in time with the kick")
    {
        Loop loop = controlLoop();
        loop.channels[1].an = false;
        const Procedure procedure = plane(loop, kRate);
        REQUIRE(procedure.taps.size() == 1u);
        CHECK(procedure.taps[0].channel == 1);
        CHECK(procedure.taps[0].factor == 0.0f);  // er klingt nicht, er steuert
        REQUIRE(procedure.buses.size() == 1u);
        CHECK(procedure.buses[0].controller == std::vector<int>{0});
        const std::vector<float> played = play(loop);
        double distance = 0.0;
        for (int f = 0; f < kPass; ++f)
            distance = std::max(distance, std::abs(played[2 * static_cast<std::size_t>(f)] - kPad * factor[static_cast<std::size_t>(f)]));
        MESSAGE("largest distance to the envelope by hand: " << distance);
        CHECK(distance < 1.0e-5);
        // auf dem Plateau: Huelle 0,8, also 12 · 0,8 = 9,6 dB leiser
        CHECK(played[2 * 3000] == doctest::Approx(kPad * std::pow(10.0, -9.6 / 20.0)).epsilon(1.0e-4));
        CHECK(played[2 * 30000] == doctest::Approx(kPad).epsilon(1.0e-6));

        SUBCASE("the fader of the kick does not count — tapped before the fader")
        {
            Loop softer = loop;
            softer.channels[1].gainDb = -20.0;
            CHECK(play(softer) == played);
        }
        SUBCASE("computed in other blocks: the same values")
        {
            CHECK(play(loop, 4096) == played);
            CHECK(play(loop, 37) == played);
        }
        SUBCASE("the kick switched on with fader: plus the kick times fader — the pad stays lowered the same")
        {
            Loop an = loop;
            an.channels[1].an = true;
            an.channels[1].gainDb = -6.0;
            const std::vector<float> withKick = play(an);
            const double fader = std::pow(10.0, -6.0 / 20.0);
            CHECK(withKick[2 * 1000] - played[2 * 1000] == doctest::Approx(kKick * fader).epsilon(1.0e-5));
            CHECK(withKick[2 * 30000] == played[2 * 30000]);
        }
    }
    SUBCASE("the sequence: the named channel computes first even when it stands further down and is controlled itself")
    {
        Loop loop = controlLoop();
        // Hat (Kanal 2, aus) steuert Kick; Kick (Kanal 1) steuert Pad (Kanal 0)
        loop.channels.push_back({QStringLiteral("Hat"), false, {LoopClip{QStringLiteral("Hat"), 0, 1}}});
        loop.sanitize();
        loop.channels[1].clips[0].effects.series = {ClipSidechain{true, loop.channels[2].id, 0.0, 5.0, 100.0}};
        loop.sanitize();
        loop.channels[1].an = false;
        const Procedure procedure = plane(loop, kRate);
        REQUIRE(procedure.taps.size() == 2u);
        CHECK(procedure.taps[0].channel == 2);  // Hat zuerst — Kick braucht ihn
        CHECK(procedure.taps[1].channel == 1);
        CHECK(procedure.taps[1].buses.size() == 1u);
        // Tiefe 0: der Kick bleibt, wie er ist — der Pad wie im Fall oben
        const std::vector<float> played = play(loop);
        CHECK(played[2 * 3000] == doctest::Approx(kPad * std::pow(10.0, -9.6 / 20.0)).epsilon(1.0e-4));
    }
}

TEST_CASE("Loop control signal 15l: Freeze takes the named channel along and the fingerprint follows it")
{
    Loop loop = controlLoop();
    loop.channels[1].an = false;  // live: nur der Pad klingt
    const ClipPlace pad{0, 0};

    SUBCASE("the version: the named channel switched off without fader; computed as live")
    {
        const std::optional<Loop> version = clipVersion(loop, pad, {});
        REQUIRE(version.has_value());
        REQUIRE(version->channels.size() == 3u);  // Pad, Kick, Platz fuer den Nachklang
        CHECK(version->channels[1].name == QStringLiteral("Kick"));
        CHECK_FALSE(version->channels[1].an);
        CHECK(version->findPattern(QStringLiteral("Kick")) != nullptr);
        const auto sounds = soundsFor(version->soundNames());
        const std::optional<Waveform> waveform = computeClip(loop, pad, kRate, sounds, {});
        REQUIRE(waveform.has_value());
        const std::vector<float> live = play(loop);
        CHECK(largestDistance(waveform->sound.data, live, 2 * static_cast<std::size_t>(kPass)) == 0.0);
    }
    SUBCASE("the fingerprint")
    {
        const QByteArray reason = clipFingerprint(loop, pad, kRate, {});
        REQUIRE_FALSE(reason.isEmpty());
        const auto fingerprint = [&](const Loop& different) { return clipFingerprint(different, pad, kRate, {}); };

        Loop renamed = loop;
        renamed.channels[1].name = QStringLiteral("Bass drum");
        renamed.pattern[1].name = QStringLiteral("Bum");
        renamed.channels[1].clips[0].pattern = QStringLiteral("Bum");
        renamed.sanitize();
        CHECK(fingerprint(renamed) == reason);  // Namen klingen nicht
        Loop switchControl = loop;
        switchControl.channels[1].an = true;
        switchControl.channels[1].gainDb = -9.0;
        CHECK(fingerprint(switchControl) == reason);  // Schalter und Fader des genannten Kanals auch nicht
        Loop id = loop;
        id.channels[1].id = 40;
        sidechainIn(id, 0).channel = 40;
        CHECK(fingerprint(id) == reason);  // die Kennung auch nicht

        Loop otherKick = loop;
        otherKick.pattern[1].rows[0][8] = 1.0;  // ein zweiter Schlag
        CHECK(fingerprint(otherKick) != reason);
        Loop lower = loop;
        sidechainIn(lower, 0).depthDb = 6.0;
        CHECK(fingerprint(lower) != reason);
        // mit Steuersignal klingt, wo der Clip zum Kick liegt
        Loop later = loop;
        later.channels[0].clips[0].startBar = 4;
        later.sanitize();
        CHECK(clipFingerprint(later, ClipPlace{0, 4}, kRate, {}) != reason);
        // ohne wirksamen Sidechain nicht (der Clip allein auf Takt 0, wie bis 15k)
        Loop without = loop;
        sidechainIn(without, 0).an = false;
        Loop withoutLater = later;
        sidechainIn(withoutLater, 0).an = false;
        CHECK(fingerprint(without) == clipFingerprint(withoutLater, ClipPlace{0, 4}, kRate, {}));
    }
}

TEST_CASE("Loop control signal 15l: exchange — a link out of the file becomes none")
{
    const Loop loop = controlLoop();

    SUBCASE(".lvclip into another loop that happens to have the same id")
    {
        const std::optional<Loop> part = clipFile(loop, 0, 0);
        REQUIRE(part.has_value());
        Loop target = controlLoop();  // Kanal 1 hat Kennung 2 — wie Kick in der Quelle, aber ein anderer Loop
        const Insertion e = insertInto(target, *part, ExchangeKind::Clip, -1, 8);
        CHECK(e.withoutControlSignal == 1);
        REQUIRE(e.channel >= 0);
        const LoopClip& clip = target.channels[static_cast<std::size_t>(e.channel)].clips.back();
        CHECK(std::get<ClipSidechain>(clip.effects.series[0]).channel == 0);
    }
    SUBCASE(".lvtrack: the channel gets a new id and a link to itself follows it")
    {
        Loop source = loop;
        source.channels[1].clips[0].effects.series = {ClipSidechain{true, source.channels[1].id, 6.0, 5.0, 100.0}};
        const std::optional<Loop> part = trackFile(source, 1);
        REQUIRE(part.has_value());
        Loop target = loop;
        const Insertion e = insertInto(target, *part, ExchangeKind::Lane);
        CHECK(e.withoutControlSignal == 0);
        const Channel& fresh = target.channels[static_cast<std::size_t>(e.channel)];
        CHECK(fresh.id == 3);
        CHECK(std::get<ClipSidechain>(fresh.clips[0].effects.series[0]).channel == 3);
        // der Pad nennt weiter den alten Kick
        CHECK(controlChannel(target, 0, target.channels[0].clips[0].effects.series[0]) == 1);
    }
}

TEST_CASE("Loop control signal 15l: the window Clip effects — Add Sidechain; Channel; hint for a circle")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    Loop loop = controlLoop();
    loop.channels[0].clips[0].effects.series.clear();
    ClipEffectWindow window;  // nicht gezeigt
    QObject::connect(&window, &ClipEffectWindow::edited, &window, [&](const Loop& fresh, const QString&) {
        loop = fresh;
        window.showState(loop, window.places());
    });
    window.signalPath()->resize(1200, 40);
    auto* channel = window.findChild<QComboBox*>(QStringLiteral("fxSidechainChannel"));
    auto* hint = window.findChild<QLabel*>(QStringLiteral("fxSidechainHint"));
    auto* depth = window.findChild<QSlider*>(QStringLiteral("fxSidechainDepth"));
    auto* depthValue = window.findChild<QLabel*>(QStringLiteral("fxSidechainDepthValue"));
    auto* sides = window.findChild<QStackedWidget*>(QStringLiteral("fxPages"));
    for (QObject* part : std::initializer_list<QObject*>{channel, hint, depth, depthValue, sides}) REQUIRE(part != nullptr);

    window.showState(loop, {{0, 0}});
    REQUIRE(window.newEffectBlock(ClipSidechain{}));
    REQUIRE(loop.channels[0].clips[0].effects.series.size() == 1u);
    CHECK(sides->currentIndex() == 5);  // die Seite Sidechain
    CHECK(window.signalPath()->boxes()[1].title == QStringLiteral("Sidechain"));
    CHECK(window.signalPath()->boxes()[1].value == QString::fromUtf8("no channel · -12 dB"));
    // None und jeder Kanal ausser dem eigenen
    REQUIRE(channel->count() == 2);
    CHECK(channel->itemText(0) == QStringLiteral("None"));
    CHECK(channel->itemText(1) == QStringLiteral("Kick"));
    CHECK(channel->currentIndex() == 0);
    CHECK(depthValue->text() == QStringLiteral("-12 dB"));

    channel->setCurrentIndex(1);
    Q_EMIT channel->activated(1);
    CHECK(std::get<ClipSidechain>(loop.channels[0].clips[0].effects.series[0]).channel == loop.channels[1].id);
    CHECK(window.signalPath()->boxes()[1].value == QString::fromUtf8("Kick · -12 dB"));
    CHECK(hint->isHidden());
    depth->setValue(20);
    CHECK(std::get<ClipSidechain>(loop.channels[0].clips[0].effects.series[0]).depthDb == 20.0);

    SUBCASE("a circle: the hint says why no signal arrives")
    {
        loop.channels[1].clips[0].effects.series = {ClipSidechain{true, loop.channels[0].id, 6.0, 5.0, 100.0}};
        window.showState(loop, {{0, 0}});
        window.selectPosition(0);
        CHECK_FALSE(hint->isHidden());
        CHECK(hint->text().startsWith(QStringLiteral("No signal")));
    }
    SUBCASE("the image of the window")
    {
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();
        QCoreApplication::processEvents();
        const QImage image = window.grab().toImage();
        CHECK_FALSE(image.isNull());
        const QString file = qEnvironmentVariable("LUMIVIZ_SIDECHAIN_BILD");
        if (!file.isEmpty()) CHECK(image.save(file));
    }
}
