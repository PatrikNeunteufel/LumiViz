/**
 ****************************************************************************************
 * @file   test_LoopExport.cpp
 * @brief  Loop: *Export audio…* — der Auftrag, das Fenster, der Weg ueber Loop-Panel
 *         und Composer (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30c; Entscheide
 *         WX2 a bis WX9 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster; die Klaenge der Dateien liest ein
 * Dekodierer ohne Engine (`looptest::liesWav`), die Dateien entstehen in
 * Wegwerf-Ordnern, die Einstellungen in `LumiVizTest` / `LoopExport`. Der
 * Tonspeicher wird zu Beginn und am Ende jedes Falls geleert (er gilt fuer das
 * ganze Programm). Gerechnet an `effects_demo` und `tabs_demo`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "audio/Limiter.hpp"
#include "audio/WavFile.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Composition.hpp"
#include "loop/ExportJob.hpp"
#include "loop/ExportWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/BarRuler.hpp"
#include "loop/ToneCache.hpp"
#include "loop/Waveform.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopExport"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Leert den Tonspeicher zu Beginn und am Ende — Klaenge aus diesem Dekodierer sollen
/// keinem anderen Fall begegnen.
struct EmptyCache
{
    EmptyCache() { toneCache().clear(); }
    ~EmptyCache() { toneCache().clear(); }
};

/// Dateien ohne Engine lesen (die Kit-WAVs sind 44,1 kHz).
Decoder withoutEngine()
{
    return [](const QString& file, int, double) { return looptest::readWav(file).data; };
}

QString examplePath(const char* file)
{
    return looptest::repoRoot().filePath(QStringLiteral("asset/loop/") + QLatin1String(file));
}

Loop example(const char* file)
{
    Loop loop;
    REQUIRE(loadLoop(examplePath(file), loop));
    loop.sanitize();
    return loop;
}

/// Die Klaenge zu Namen, ohne Engine — wie der Auftrag sie laedt.
std::shared_ptr<const Sounds> soundsFor(const QStringList& names)
{
    ToneJob job(names, kRate, withoutEngine());
    job.computeHere();
    return std::make_shared<const Sounds>(job.sounds());
}

ExportResult execute(const ExportRequest& request)
{
    ExportJob job(request, withoutEngine());
    job.wait();
    REQUIRE(job.finished());
    REQUIRE(job.result().has_value());
    return *job.result();
}

int clipIndex(const Loop& loop, int channel, const QString& pattern)
{
    const auto& clips = loop.channels[static_cast<std::size_t>(channel)].clips;
    for (std::size_t i = 0; i < clips.size(); ++i)
        if (clips[i].pattern == pattern) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_SUITE("Loop Export")
{
    TEST_CASE("Loop Export 30c job: one clip — the file equals the calculation bit for bit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        EmptyCache memory;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const Loop loop = example("effects_demo.lvloop");
        const ClipPlace echo{2, 4};  // Keys, Piano stabs mit Echo

        ExportRequest request;
        request.art = ExportArt::Clip;
        request.loop = loop;
        request.clip = echo;
        request.file = QDir(tmp.path()).filePath(QStringLiteral("clip.wav"));
        request.rate = kRate;
        const ExportResult e = execute(request);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.wav.written);
        CHECK(e.frames > e.clipFrames);  // mit Nachklang
        CHECK(e.bytes == 58 + e.frames * 8);
        CHECK(e.report.isEmpty());

        const InstrumentLookup strings = instrumentInfo();
        const std::optional<Waveform> waveform =
            computeClip(loop, echo, kRate, soundsFor(clipVersion(loop, echo, strings)->soundNames(strings)), strings);
        REQUIRE(waveform.has_value());
        const std::optional<lumi::audio::WavContent> loaded = lumi::audio::readWav(request.file);
        REQUIRE(loaded.has_value());
        CHECK(loaded->rate == kRate);
        CHECK(loaded->stereo == waveform->sound.data);

        // ein zweiter Export laedt alles aus dem Tonspeicher
        request.file = QDir(tmp.path()).filePath(QStringLiteral("clip2.wav"));
        ExportJob second(request, withoutEngine());
        second.wait();
        CHECK(second.status().tonesDone == second.status().tonesTotal);
        CHECK(lumi::audio::readWav(request.file)->stereo == waveform->sound.data);
    }

    TEST_CASE("Loop Export 30c WX9 a: the whole loop — seamless and with tail; Passes; Limiter")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        EmptyCache memory;
        const Loop loop = example("effects_demo.lvloop");
        REQUIRE(loop.limiter);
        const InstrumentLookup strings = instrumentInfo();
        const std::int64_t pass = plane(loop, kRate, strings).passFrames;

        // --- nahtlos, zwei Durchlaeufe: genau so lang, unter der Decke, beide gleich
        const auto seamlessSounds = soundsFor(loopSoundNames(loop, LoopEnd::Seamless, 2, strings));
        const std::optional<Waveform> seamless = computeLoop(loop, LoopEnd::Seamless, 2, kRate, seamlessSounds, strings);
        REQUIRE(seamless.has_value());
        CHECK(seamless->sound.frames() == 2 * pass);
        CHECK(seamless->clipFrames == 2 * pass);
        CHECK_FALSE(seamless->tailTruncated);
        float peak = 0.0f;
        for (const float w : seamless->sound.data) peak = std::max(peak, std::abs(w));
        CHECK(peak <= MasterLimiter::kCeiling + 1e-6f);
        double distance = 0.0;
        for (std::int64_t i = 0; i < 2 * pass; ++i)
            distance = std::max(distance, static_cast<double>(std::abs(seamless->sound.data[static_cast<std::size_t>(i)] -
                                                                     seamless->sound.data[static_cast<std::size_t>(i + 2 * pass)])));
        MESSAGE("seamless: largest deviation between the two passes " << distance << ", peak " << peak);
        CHECK(distance < 1e-3);
        // der erste Durchlauf eines Exports aus der Stille klingt am Anfang anders: ihm fehlt der Nachklang
        const std::optional<Waveform> single = computeLoop(loop, LoopEnd::Seamless, 1, kRate, seamlessSounds, strings);
        REQUIRE(single.has_value());
        CHECK(single->sound.frames() == pass);

        // --- mit Nachklang: die Clips dreimal hintereinander, dahinter Platz
        const std::optional<Loop> version = loopVersion(loop, 3);
        REQUIRE(version.has_value());
        REQUIRE(version->channels.size() == loop.channels.size() + 1);
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            CHECK(version->channels[k].clips.size() == 3 * loop.channels[k].clips.size());
        CHECK_FALSE(version->channels.back().an);
        CHECK(version->passBars() > 3 * loop.passBars());
        const std::optional<Waveform> withTail =
            computeLoop(loop, LoopEnd::Tail, 2, kRate, soundsFor(loopSoundNames(loop, LoopEnd::Tail, 2, strings)), strings);
        REQUIRE(withTail.has_value());
        CHECK(withTail->clipFrames == 2 * pass);
        CHECK(withTail->sound.frames() > withTail->clipFrames);
        CHECK_FALSE(withTail->tailTruncated);
        MESSAGE("with tail: " << (withTail->sound.frames() - withTail->clipFrames) * 1000 / kRate << " ms after two passes");

        // --- der Auftrag schreibt 16 Bit: genau die Durchlaeufe
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        ExportRequest request;
        request.art = ExportArt::Loop;
        request.loop = loop;
        request.end = LoopEnd::Seamless;
        request.passes = 2;
        request.depth = lumi::audio::WavDepth::Pcm16;
        request.file = QDir(tmp.path()).filePath(QStringLiteral("loop.wav"));
        request.rate = kRate;
        const ExportResult e = execute(request);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.frames == 2 * pass);
        CHECK(e.wav.truncated == 0);  // der Limiter hielt alles unter der Decke
        CHECK(lumi::audio::readWav(request.file)->depth == lumi::audio::WavDepth::Pcm16);
    }

    TEST_CASE("Loop Export 30c WX3 a: a loop clip of the Composer — 24 bit; offset and length")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        EmptyCache memory;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const Loop loop = example("effects_demo.lvloop");
        ExportRequest request;
        request.art = ExportArt::Excerpt;
        request.loop = loop;
        request.offsetMs = 3000.0;
        request.lengthMs = 7500.0;
        request.depth = lumi::audio::WavDepth::Pcm24;
        request.file = QDir(tmp.path()).filePath(QStringLiteral("ausschnitt.wav"));
        request.rate = kRate;
        const ExportResult e = execute(request);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.frames == std::llround(7500.0 * kRate / 1000.0));
        CHECK(e.frames == e.clipFrames);

        const InstrumentLookup strings = instrumentInfo();
        const std::optional<Waveform> waveform =
            computeExcerpt(loop, 3000.0, 7500.0, kRate, soundsFor(loop.soundNames(strings)), strings);
        REQUIRE(waveform.has_value());
        const std::vector<float> loaded = lumi::audio::readWav(request.file)->stereo;
        REQUIRE(loaded.size() == waveform->sound.data.size());
        double deviation = 0.0;
        for (std::size_t i = 0; i < loaded.size(); ++i)
            deviation = std::max(deviation, static_cast<double>(std::abs(loaded[i] - std::clamp(waveform->sound.data[i], -1.0f, 1.0f))));
        CHECK(deviation <= 0.5 / 8388607.0 + 1e-7);
    }

    TEST_CASE("Loop Export 30c job: cancelling writes nothing and a wrong place is reported")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        EmptyCache memory;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());

        ExportRequest request;
        request.art = ExportArt::Loop;
        request.loop = example("tabs_demo.lvloop");  // viele Saitentoene: das Laden dauert
        request.end = LoopEnd::Tail;
        request.file = QDir(tmp.path()).filePath(QStringLiteral("abgebrochen.wav"));
        request.rate = kRate;
        {
            ExportJob job(request, withoutEngine());
            job.abort();
            job.wait();
            CHECK(job.status().phase == ExportPhase::Cancelled);
            CHECK(job.finished());
        }
        CHECK_FALSE(QFileInfo::exists(request.file));

        request.loop = example("effects_demo.lvloop");
        request.art = ExportArt::Clip;
        request.clip = ClipPlace{2, 4};
        request.file = QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht/x.wav"));
        ExportJob wrongButton(request, withoutEngine());
        wrongButton.wait();
        CHECK(wrongButton.status().phase == ExportPhase::Error);
        CHECK(wrongButton.result()->errorText == QStringLiteral("The file could not be written."));

        request.clip = ClipPlace{2, 5};  // dort liegt keiner
        ExportJob withoutClip(request, withoutEngine());
        withoutClip.wait();
        CHECK(withoutClip.status().phase == ExportPhase::Error);
        CHECK(withoutClip.result()->errorText == QStringLiteral("The clip is not in the loop any more."));
    }

    TEST_CASE("Loop Export 30c: the suggestion for the file name")
    {
        const Loop loop = example("effects_demo.lvloop");
        ExportRequest request;
        request.loop = loop;
        request.art = ExportArt::Clip;
        request.clip = ClipPlace{2, 4};
        CHECK(exportName(QStringLiteral("effects_demo"), request) == QStringLiteral("effects_demo_Piano stabs_bar5.wav"));
        request.art = ExportArt::Loop;
        CHECK(exportName(QStringLiteral("effects_demo"), request) == QStringLiteral("effects_demo.wav"));
        request.art = ExportArt::Excerpt;
        request.offsetMs = 72500.0;
        CHECK(exportName(QStringLiteral("effects_demo"), request) == QStringLiteral("effects_demo_1-13.wav"));
        request.art = ExportArt::Loop;
        CHECK(exportName(QStringLiteral("a/b:c?"), request) == QStringLiteral("a_b_c_.wav"));
        CHECK(depthText(lumi::audio::WavDepth::Pcm24) == QStringLiteral("24-bit"));
    }

    TEST_CASE("Loop Export 30c WX6 a: the window — selection; Export; result; remembered; cancel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        EmptyCache memory;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        QStringList shown;
        ExportWindow::setFolderRevealerForTests([&shown](const QString& file) { shown << file; });

        ExportRequest clip;
        clip.art = ExportArt::Clip;
        clip.loop = example("effects_demo.lvloop");
        clip.clip = ClipPlace{2, 4};
        clip.rate = kRate;
        const QString target = QDir(tmp.path()).filePath(QStringLiteral("piano.wav"));
        {
            ExportWindow window(clip, QStringLiteral("effects_demo"), QStringLiteral("Keys · Piano stabs, bars 5–8"),
                                  withoutEngine());
            CHECK(window.windowTitle() == QStringLiteral("Export audio"));
            CHECK(window.findChild<QLabel*>(QStringLiteral("exportClip"))->text() == QStringLiteral("Keys · Piano stabs, bars 5–8"));
            CHECK(window.findChild<QLabel*>(QStringLiteral("exportContains"))->text() ==
                  QStringLiteral("the clip with its effects, expression and tail — without channel fader and loop volume"));
            CHECK(window.findChild<QSpinBox*>(QStringLiteral("exportPasses")) == nullptr);  // nur beim ganzen Loop
            auto* file = window.findChild<QLineEdit*>(QStringLiteral("exportFile"));
            REQUIRE(file != nullptr);
            CHECK(file->text().endsWith(QStringLiteral("effects_demo_Piano stabs_bar5.wav")));
            CHECK(window.findChild<QRadioButton*>(QStringLiteral("exportFormatFloat"))->isChecked());

            file->setText(QDir::toNativeSeparators(target));
            window.findChild<QRadioButton*>(QStringLiteral("exportFormat24"))->setChecked(true);
            REQUIRE(window.start());
            CHECK_FALSE(window.start());  // solange der Auftrag da ist, beginnt kein zweiter
            window.waitForEnd();
            REQUIRE(window.exportResult().has_value());
            CHECK(window.exportResult()->errorText.isEmpty());
            const QString status = window.findChild<QLabel*>(QStringLiteral("exportStatus"))->text();
            MESSAGE("Result: " << status.toStdString());
            CHECK(status.startsWith(QStringLiteral("Exported ")));
            CHECK(status.contains(QStringLiteral("(tail ")));
            CHECK(status.contains(QStringLiteral("24-bit")));
            CHECK(QFileInfo::exists(target));
            auto* folder = window.findChild<QPushButton*>(QStringLiteral("exportShowFolder"));
            REQUIRE(folder != nullptr);
            CHECK_FALSE(folder->isHidden());
            CHECK(window.findChild<QPushButton*>(QStringLiteral("exportStart"))->isHidden());
            folder->click();
            CHECK(shown == QStringList{QDir::toNativeSeparators(target)});
        }
        // --- gemerkt: Format und Ordner; die Datei gibt es schon
        CHECK(QSettings().value(QStringLiteral("loop/exportFormat")).toString() == QStringLiteral("pcm24"));
        {
            ExportWindow again(clip, QStringLiteral("effects_demo"), QString(), withoutEngine());
            CHECK(again.findChild<QRadioButton*>(QStringLiteral("exportFormat24"))->isChecked());
            auto* file = again.findChild<QLineEdit*>(QStringLiteral("exportFile"));
            CHECK(QFileInfo(QDir::fromNativeSeparators(file->text())).absolutePath() == QFileInfo(target).absolutePath());
            file->setText(QDir::toNativeSeparators(target));
            CHECK(again.findChild<QLabel*>(QStringLiteral("exportStatus"))->text() ==
                  QStringLiteral("This file exists and will be replaced."));
        }

        // --- der ganze Loop: Ending und Passes, mit Nachklang dreimal
        ExportRequest whole = clip;
        whole.art = ExportArt::Loop;
        {
            ExportWindow window(whole, QStringLiteral("effects_demo"), QStringLiteral("effects_demo"), withoutEngine());
            CHECK(window.findChild<QLabel*>(QStringLiteral("exportContains"))->text() ==
                  QStringLiteral("the whole loop as you hear it here — with faders, loop volume and limiter"));
            auto* seamless = window.findChild<QRadioButton*>(QStringLiteral("exportSeamless"));
            auto* tail = window.findChild<QRadioButton*>(QStringLiteral("exportWithTail"));
            auto* passes = window.findChild<QSpinBox*>(QStringLiteral("exportPasses"));
            REQUIRE(seamless != nullptr);
            REQUIRE(tail != nullptr);
            REQUIRE(passes != nullptr);
            CHECK(seamless->isChecked());
            CHECK(passes->value() == 1);
            CHECK(passes->maximum() == kPassesMax);
            tail->setChecked(true);
            passes->setValue(3);
            window.findChild<QLineEdit*>(QStringLiteral("exportFile"))
                ->setText(QDir::toNativeSeparators(QDir(tmp.path()).filePath(QStringLiteral("ganz"))));
            REQUIRE(window.start());
            window.waitForEnd();
            REQUIRE(window.exportResult().has_value());
            CHECK(window.exportResult()->errorText.isEmpty());
            CHECK(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("ganz.wav"))));  // .wav kommt dazu
            CHECK(window.findChild<QLabel*>(QStringLiteral("exportStatus"))->text().contains(QStringLiteral("(tail ")));
        }
        CHECK(QSettings().value(QStringLiteral("loop/exportEnding")).toString() == QStringLiteral("tail"));
        CHECK(QSettings().value(QStringLiteral("loop/exportPasses")).toInt() == 3);

        // --- Cancel waehrend des Exports: das Fenster bleibt, geschrieben wird nichts
        toneCache().clear();
        ExportRequest longLength = whole;
        longLength.loop = example("tabs_demo.lvloop");
        {
            ExportWindow window(longLength, QStringLiteral("tabs_demo"), QStringLiteral("tabs_demo"), withoutEngine());
            const QString cancelled = QDir(tmp.path()).filePath(QStringLiteral("abgebrochen.wav"));
            window.findChild<QLineEdit*>(QStringLiteral("exportFile"))->setText(QDir::toNativeSeparators(cancelled));
            REQUIRE(window.start());
            window.findChild<QPushButton*>(QStringLiteral("exportCancel"))->click();
            window.waitForEnd();
            CHECK(window.findChild<QLabel*>(QStringLiteral("exportStatus"))->text() ==
                  QStringLiteral("Export cancelled — nothing was written."));
            CHECK_FALSE(QFileInfo::exists(cancelled));
            CHECK_FALSE(window.findChild<QPushButton*>(QStringLiteral("exportStart"))->isHidden());
        }
        ExportWindow::setFolderRevealerForTests({});
    }

    TEST_CASE("Loop Export 30c WX6 a and WX8 a: through the Loop panel and the Composer")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        EmptyCache memory;
        // jedes Fenster Export audio wird gefangen und nicht gezeigt
        QStringList clips;
        QStringList contained;
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            if (auto* window = qobject_cast<ExportWindow*>(&d))
            {
                clips << window->findChild<QLabel*>(QStringLiteral("exportClip"))->text();
                contained << window->findChild<QLabel*>(QStringLiteral("exportContains"))->text();
            }
            return static_cast<int>(QDialog::Rejected);
        });

        // --- das Loop-Panel: der Knopf in der Datei-Zeile und der Eintrag am Clip
        ServiceContainer services;
        {
            LoopPanel panel(services);  // nicht gezeigt
            panel.resize(900, 300);
            auto* button = panel.findChild<QPushButton*>(QStringLiteral("loopExportAudio"));
            REQUIRE(button != nullptr);
            CHECK(button->text() == QStringLiteral("Export audio..."));
            CHECK_FALSE(panel.openExport());  // noch kein Loop
            REQUIRE(panel.load(examplePath("effects_demo.lvloop")));
            button->click();
            CHECK(clips == QStringList{QStringLiteral("effects_demo")});
            CHECK(contained.back().startsWith(QStringLiteral("the whole loop")));

            BarRuler& axis = *panel.barRuler();
            axis.resize(900, 220);
            const Loop& loop = axis.loop();
            const int piano = clipIndex(loop, 2, QStringLiteral("Piano stabs"));
            REQUIRE(piano >= 0);
            const LoopClip& c = loop.channels[2].clips[static_cast<std::size_t>(piano)];
            axis.select(2, piano);
            REQUIRE(axis.requestExport());
            CHECK(clips.back() == QStringLiteral("Keys · Piano stabs, bars %1–%2").arg(c.startBar + 1).arg(c.startBar + loop.clipBars(c)));
            CHECK(contained.back().startsWith(QStringLiteral("the clip with its effects")));
        }

        // --- der Composer: der Eintrag am Loop-Clip, auch ohne Edit, und das Fenster dazu
        using namespace lumi::composer;
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertSong(k, 1, examplePath("effects_demo.lvloop"), 10000, 20000) == 0);
        ComposerPanel panel(services);
        panel.timeline()->resize(900, 320);
        panel.timeline()->setComposition(k, true);
        (void)panel.timeline()->grab();
        QStringList names;
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            QAction* exportEntry = nullptr;
            for (QAction* a : menu.actions())
            {
                names << a->objectName();
                if (a->objectName() == QStringLiteral("composerExportLoopAudio")) exportEntry = a;
            }
            return exportEntry;
        });
        Timeline& axis = *panel.timeline();
        REQUIRE_FALSE(axis.edit());
        const QPoint place(axis.xOf(20000), axis.yOfRow(1) + 4);
        QContextMenuEvent event(QContextMenuEvent::Mouse, place, axis.mapToGlobal(place));
        QCoreApplication::sendEvent(&axis, &event);
        CHECK(names.contains(QStringLiteral("composerExportLoopAudio")));
        REQUIRE(clips.size() == 3);
        CHECK(clips.back().startsWith(QStringLiteral("effects_demo in ")));
        CHECK(contained.back() ==
              QStringLiteral("the loop from 0:00 for 0:20, with its faders — without the composition's gain, fades and limiter"));
        CHECK_FALSE(panel.openLoopExport(0, 0));  // kein Audio-Kanal
        lumi::ui::setMenuObserverForTests({});
        lumi::ui::setDialogObserverForTests({});
    }
}
