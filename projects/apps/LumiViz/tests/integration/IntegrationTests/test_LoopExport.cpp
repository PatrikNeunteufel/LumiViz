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

#include "LoopOhneEngine.hpp"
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

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopExport"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Leert den Tonspeicher zu Beginn und am Ende — Klaenge aus diesem Dekodierer sollen
/// keinem anderen Fall begegnen.
struct LeererSpeicher
{
    LeererSpeicher() { toneCache().clear(); }
    ~LeererSpeicher() { toneCache().clear(); }
};

/// Dateien ohne Engine lesen (die Kit-WAVs sind 44,1 kHz).
Decoder ohneEngine()
{
    return [](const QString& datei, int, double) { return looptest::liesWav(datei).data; };
}

QString beispielPfad(const char* datei)
{
    return looptest::repoWurzel().filePath(QStringLiteral("asset/loop/") + QLatin1String(datei));
}

Loop beispiel(const char* datei)
{
    Loop loop;
    REQUIRE(loadLoop(beispielPfad(datei), loop));
    loop.sanitize();
    return loop;
}

/// Die Klaenge zu Namen, ohne Engine — wie der Auftrag sie laedt.
std::shared_ptr<const Sounds> klaengeZu(const QStringList& namen)
{
    ToneJob auftrag(namen, kRate, ohneEngine());
    auftrag.computeHere();
    return std::make_shared<const Sounds>(auftrag.sounds());
}

ExportResult fuehreAus(const ExportRequest& wunsch)
{
    ExportJob auftrag(wunsch, ohneEngine());
    auftrag.wait();
    REQUIRE(auftrag.finished());
    REQUIRE(auftrag.result().has_value());
    return *auftrag.result();
}

int clipIndex(const Loop& loop, int kanal, const QString& muster)
{
    const auto& clips = loop.channels[static_cast<std::size_t>(kanal)].clips;
    for (std::size_t i = 0; i < clips.size(); ++i)
        if (clips[i].pattern == muster) return static_cast<int>(i);
    return -1;
}

}  // namespace

TEST_SUITE("Loop Export")
{
    TEST_CASE("Loop Export 30c Auftrag: ein Clip — die Datei gleicht der Rechnung Bit fuer Bit")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        LeererSpeicher speicher;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const Loop loop = beispiel("effects_demo.lvloop");
        const ClipPlace echo{2, 4};  // Keys, Piano stabs mit Echo

        ExportRequest wunsch;
        wunsch.art = ExportArt::Clip;
        wunsch.loop = loop;
        wunsch.clip = echo;
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("clip.wav"));
        wunsch.rate = kRate;
        const ExportResult e = fuehreAus(wunsch);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.wav.written);
        CHECK(e.frames > e.clipFrames);  // mit Nachklang
        CHECK(e.bytes == 58 + e.frames * 8);
        CHECK(e.report.isEmpty());

        const InstrumentLookup saiten = instrumentInfo();
        const std::optional<Waveform> welle =
            computeClip(loop, echo, kRate, klaengeZu(clipVersion(loop, echo, saiten)->soundNames(saiten)), saiten);
        REQUIRE(welle.has_value());
        const std::optional<lumi::audio::WavContent> gelesen = lumi::audio::readWav(wunsch.file);
        REQUIRE(gelesen.has_value());
        CHECK(gelesen->rate == kRate);
        CHECK(gelesen->stereo == welle->sound.data);

        // ein zweiter Export laedt alles aus dem Tonspeicher
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("clip2.wav"));
        ExportJob zweiter(wunsch, ohneEngine());
        zweiter.wait();
        CHECK(zweiter.status().tonesDone == zweiter.status().tonesTotal);
        CHECK(lumi::audio::readWav(wunsch.file)->stereo == welle->sound.data);
    }

    TEST_CASE("Loop Export 30c, WX9 a: der ganze Loop — nahtlos und mit Nachklang, Passes, Limiter")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        LeererSpeicher speicher;
        const Loop loop = beispiel("effects_demo.lvloop");
        REQUIRE(loop.limiter);
        const InstrumentLookup saiten = instrumentInfo();
        const std::int64_t durchlauf = plane(loop, kRate, saiten).passFrames;

        // --- nahtlos, zwei Durchlaeufe: genau so lang, unter der Decke, beide gleich
        const auto nahtlosKlaenge = klaengeZu(loopSoundNames(loop, LoopEnd::Seamless, 2, saiten));
        const std::optional<Waveform> nahtlos = computeLoop(loop, LoopEnd::Seamless, 2, kRate, nahtlosKlaenge, saiten);
        REQUIRE(nahtlos.has_value());
        CHECK(nahtlos->sound.frames() == 2 * durchlauf);
        CHECK(nahtlos->clipFrames == 2 * durchlauf);
        CHECK_FALSE(nahtlos->tailTruncated);
        float spitze = 0.0f;
        for (const float w : nahtlos->sound.data) spitze = std::max(spitze, std::abs(w));
        CHECK(spitze <= MasterLimiter::kCeiling + 1e-6f);
        double abstand = 0.0;
        for (std::int64_t i = 0; i < 2 * durchlauf; ++i)
            abstand = std::max(abstand, static_cast<double>(std::abs(nahtlos->sound.data[static_cast<std::size_t>(i)] -
                                                                     nahtlos->sound.data[static_cast<std::size_t>(i + 2 * durchlauf)])));
        MESSAGE("nahtlos: groesste Abweichung zwischen den beiden Durchlaeufen " << abstand << ", Spitze " << spitze);
        CHECK(abstand < 1e-3);
        // der erste Durchlauf eines Exports aus der Stille klingt am Anfang anders: ihm fehlt der Nachklang
        const std::optional<Waveform> einmal = computeLoop(loop, LoopEnd::Seamless, 1, kRate, nahtlosKlaenge, saiten);
        REQUIRE(einmal.has_value());
        CHECK(einmal->sound.frames() == durchlauf);

        // --- mit Nachklang: die Clips dreimal hintereinander, dahinter Platz
        const std::optional<Loop> fassung = loopVersion(loop, 3);
        REQUIRE(fassung.has_value());
        REQUIRE(fassung->channels.size() == loop.channels.size() + 1);
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            CHECK(fassung->channels[k].clips.size() == 3 * loop.channels[k].clips.size());
        CHECK_FALSE(fassung->channels.back().an);
        CHECK(fassung->passBars() > 3 * loop.passBars());
        const std::optional<Waveform> mitNachklang =
            computeLoop(loop, LoopEnd::Tail, 2, kRate, klaengeZu(loopSoundNames(loop, LoopEnd::Tail, 2, saiten)), saiten);
        REQUIRE(mitNachklang.has_value());
        CHECK(mitNachklang->clipFrames == 2 * durchlauf);
        CHECK(mitNachklang->sound.frames() > mitNachklang->clipFrames);
        CHECK_FALSE(mitNachklang->tailTruncated);
        MESSAGE("mit Nachklang: " << (mitNachklang->sound.frames() - mitNachklang->clipFrames) * 1000 / kRate << " ms hinter zwei Durchlaeufen");

        // --- der Auftrag schreibt 16 Bit: genau die Durchlaeufe
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        ExportRequest wunsch;
        wunsch.art = ExportArt::Loop;
        wunsch.loop = loop;
        wunsch.end = LoopEnd::Seamless;
        wunsch.passes = 2;
        wunsch.depth = lumi::audio::WavDepth::Pcm16;
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("loop.wav"));
        wunsch.rate = kRate;
        const ExportResult e = fuehreAus(wunsch);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.frames == 2 * durchlauf);
        CHECK(e.wav.truncated == 0);  // der Limiter hielt alles unter der Decke
        CHECK(lumi::audio::readWav(wunsch.file)->depth == lumi::audio::WavDepth::Pcm16);
    }

    TEST_CASE("Loop Export 30c, WX3 a: ein Loop-Clip des Composers — 24 Bit, Versatz und Laenge")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        LeererSpeicher speicher;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const Loop loop = beispiel("effects_demo.lvloop");
        ExportRequest wunsch;
        wunsch.art = ExportArt::Excerpt;
        wunsch.loop = loop;
        wunsch.offsetMs = 3000.0;
        wunsch.lengthMs = 7500.0;
        wunsch.depth = lumi::audio::WavDepth::Pcm24;
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("ausschnitt.wav"));
        wunsch.rate = kRate;
        const ExportResult e = fuehreAus(wunsch);
        REQUIRE(e.errorText.isEmpty());
        CHECK(e.frames == std::llround(7500.0 * kRate / 1000.0));
        CHECK(e.frames == e.clipFrames);

        const InstrumentLookup saiten = instrumentInfo();
        const std::optional<Waveform> welle =
            computeExcerpt(loop, 3000.0, 7500.0, kRate, klaengeZu(loop.soundNames(saiten)), saiten);
        REQUIRE(welle.has_value());
        const std::vector<float> gelesen = lumi::audio::readWav(wunsch.file)->stereo;
        REQUIRE(gelesen.size() == welle->sound.data.size());
        double abweichung = 0.0;
        for (std::size_t i = 0; i < gelesen.size(); ++i)
            abweichung = std::max(abweichung, static_cast<double>(std::abs(gelesen[i] - std::clamp(welle->sound.data[i], -1.0f, 1.0f))));
        CHECK(abweichung <= 0.5 / 8388607.0 + 1e-7);
    }

    TEST_CASE("Loop Export 30c Auftrag: Abbruch schreibt nichts, ein falscher Ort meldet sich")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        LeererSpeicher speicher;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());

        ExportRequest wunsch;
        wunsch.art = ExportArt::Loop;
        wunsch.loop = beispiel("tabs_demo.lvloop");  // viele Saitentoene: das Laden dauert
        wunsch.end = LoopEnd::Tail;
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("abgebrochen.wav"));
        wunsch.rate = kRate;
        {
            ExportJob auftrag(wunsch, ohneEngine());
            auftrag.abort();
            auftrag.wait();
            CHECK(auftrag.status().phase == ExportPhase::Cancelled);
            CHECK(auftrag.finished());
        }
        CHECK_FALSE(QFileInfo::exists(wunsch.file));

        wunsch.loop = beispiel("effects_demo.lvloop");
        wunsch.art = ExportArt::Clip;
        wunsch.clip = ClipPlace{2, 4};
        wunsch.file = QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht/x.wav"));
        ExportJob falsch(wunsch, ohneEngine());
        falsch.wait();
        CHECK(falsch.status().phase == ExportPhase::Error);
        CHECK(falsch.result()->errorText == QStringLiteral("The file could not be written."));

        wunsch.clip = ClipPlace{2, 5};  // dort liegt keiner
        ExportJob ohneClip(wunsch, ohneEngine());
        ohneClip.wait();
        CHECK(ohneClip.status().phase == ExportPhase::Error);
        CHECK(ohneClip.result()->errorText == QStringLiteral("The clip is not in the loop any more."));
    }

    TEST_CASE("Loop Export 30c: der Vorschlag fuer den Dateinamen")
    {
        const Loop loop = beispiel("effects_demo.lvloop");
        ExportRequest wunsch;
        wunsch.loop = loop;
        wunsch.art = ExportArt::Clip;
        wunsch.clip = ClipPlace{2, 4};
        CHECK(exportName(QStringLiteral("effects_demo"), wunsch) == QStringLiteral("effects_demo_Piano stabs_bar5.wav"));
        wunsch.art = ExportArt::Loop;
        CHECK(exportName(QStringLiteral("effects_demo"), wunsch) == QStringLiteral("effects_demo.wav"));
        wunsch.art = ExportArt::Excerpt;
        wunsch.offsetMs = 72500.0;
        CHECK(exportName(QStringLiteral("effects_demo"), wunsch) == QStringLiteral("effects_demo_1-13.wav"));
        wunsch.art = ExportArt::Loop;
        CHECK(exportName(QStringLiteral("a/b:c?"), wunsch) == QStringLiteral("a_b_c_.wav"));
        CHECK(depthText(lumi::audio::WavDepth::Pcm24) == QStringLiteral("24-bit"));
    }

    TEST_CASE("Loop Export 30c, WX6 a: das Fenster — Wahl, Export, Ergebnis, gemerkt, Abbruch")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        LeererSpeicher speicher;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        QStringList gezeigt;
        ExportWindow::setFolderRevealerForTests([&gezeigt](const QString& datei) { gezeigt << datei; });

        ExportRequest clip;
        clip.art = ExportArt::Clip;
        clip.loop = beispiel("effects_demo.lvloop");
        clip.clip = ClipPlace{2, 4};
        clip.rate = kRate;
        const QString ziel = QDir(tmp.path()).filePath(QStringLiteral("piano.wav"));
        {
            ExportWindow fenster(clip, QStringLiteral("effects_demo"), QStringLiteral("Keys · Piano stabs, bars 5–8"),
                                  ohneEngine());
            CHECK(fenster.windowTitle() == QStringLiteral("Export audio"));
            CHECK(fenster.findChild<QLabel*>(QStringLiteral("exportClip"))->text() == QStringLiteral("Keys · Piano stabs, bars 5–8"));
            CHECK(fenster.findChild<QLabel*>(QStringLiteral("exportContains"))->text() ==
                  QStringLiteral("the clip with its effects, expression and tail — without channel fader and loop volume"));
            CHECK(fenster.findChild<QSpinBox*>(QStringLiteral("exportPasses")) == nullptr);  // nur beim ganzen Loop
            auto* datei = fenster.findChild<QLineEdit*>(QStringLiteral("exportFile"));
            REQUIRE(datei != nullptr);
            CHECK(datei->text().endsWith(QStringLiteral("effects_demo_Piano stabs_bar5.wav")));
            CHECK(fenster.findChild<QRadioButton*>(QStringLiteral("exportFormatFloat"))->isChecked());

            datei->setText(QDir::toNativeSeparators(ziel));
            fenster.findChild<QRadioButton*>(QStringLiteral("exportFormat24"))->setChecked(true);
            REQUIRE(fenster.start());
            CHECK_FALSE(fenster.start());  // solange der Auftrag da ist, beginnt kein zweiter
            fenster.waitForEnd();
            REQUIRE(fenster.exportResult().has_value());
            CHECK(fenster.exportResult()->errorText.isEmpty());
            const QString status = fenster.findChild<QLabel*>(QStringLiteral("exportStatus"))->text();
            MESSAGE("Ergebnis: " << status.toStdString());
            CHECK(status.startsWith(QStringLiteral("Exported ")));
            CHECK(status.contains(QStringLiteral("(tail ")));
            CHECK(status.contains(QStringLiteral("24-bit")));
            CHECK(QFileInfo::exists(ziel));
            auto* ordner = fenster.findChild<QPushButton*>(QStringLiteral("exportShowFolder"));
            REQUIRE(ordner != nullptr);
            CHECK_FALSE(ordner->isHidden());
            CHECK(fenster.findChild<QPushButton*>(QStringLiteral("exportStart"))->isHidden());
            ordner->click();
            CHECK(gezeigt == QStringList{QDir::toNativeSeparators(ziel)});
        }
        // --- gemerkt: Format und Ordner; die Datei gibt es schon
        CHECK(QSettings().value(QStringLiteral("loop/exportFormat")).toString() == QStringLiteral("pcm24"));
        {
            ExportWindow wieder(clip, QStringLiteral("effects_demo"), QString(), ohneEngine());
            CHECK(wieder.findChild<QRadioButton*>(QStringLiteral("exportFormat24"))->isChecked());
            auto* datei = wieder.findChild<QLineEdit*>(QStringLiteral("exportFile"));
            CHECK(QFileInfo(QDir::fromNativeSeparators(datei->text())).absolutePath() == QFileInfo(ziel).absolutePath());
            datei->setText(QDir::toNativeSeparators(ziel));
            CHECK(wieder.findChild<QLabel*>(QStringLiteral("exportStatus"))->text() ==
                  QStringLiteral("This file exists and will be replaced."));
        }

        // --- der ganze Loop: Ending und Passes, mit Nachklang dreimal
        ExportRequest ganz = clip;
        ganz.art = ExportArt::Loop;
        {
            ExportWindow fenster(ganz, QStringLiteral("effects_demo"), QStringLiteral("effects_demo"), ohneEngine());
            CHECK(fenster.findChild<QLabel*>(QStringLiteral("exportContains"))->text() ==
                  QStringLiteral("the whole loop as you hear it here — with faders, loop volume and limiter"));
            auto* nahtlos = fenster.findChild<QRadioButton*>(QStringLiteral("exportSeamless"));
            auto* nachklang = fenster.findChild<QRadioButton*>(QStringLiteral("exportWithTail"));
            auto* passes = fenster.findChild<QSpinBox*>(QStringLiteral("exportPasses"));
            REQUIRE(nahtlos != nullptr);
            REQUIRE(nachklang != nullptr);
            REQUIRE(passes != nullptr);
            CHECK(nahtlos->isChecked());
            CHECK(passes->value() == 1);
            CHECK(passes->maximum() == kPassesMax);
            nachklang->setChecked(true);
            passes->setValue(3);
            fenster.findChild<QLineEdit*>(QStringLiteral("exportFile"))
                ->setText(QDir::toNativeSeparators(QDir(tmp.path()).filePath(QStringLiteral("ganz"))));
            REQUIRE(fenster.start());
            fenster.waitForEnd();
            REQUIRE(fenster.exportResult().has_value());
            CHECK(fenster.exportResult()->errorText.isEmpty());
            CHECK(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("ganz.wav"))));  // .wav kommt dazu
            CHECK(fenster.findChild<QLabel*>(QStringLiteral("exportStatus"))->text().contains(QStringLiteral("(tail ")));
        }
        CHECK(QSettings().value(QStringLiteral("loop/exportEnding")).toString() == QStringLiteral("tail"));
        CHECK(QSettings().value(QStringLiteral("loop/exportPasses")).toInt() == 3);

        // --- Cancel waehrend des Exports: das Fenster bleibt, geschrieben wird nichts
        toneCache().clear();
        ExportRequest lang = ganz;
        lang.loop = beispiel("tabs_demo.lvloop");
        {
            ExportWindow fenster(lang, QStringLiteral("tabs_demo"), QStringLiteral("tabs_demo"), ohneEngine());
            const QString abgebrochen = QDir(tmp.path()).filePath(QStringLiteral("abgebrochen.wav"));
            fenster.findChild<QLineEdit*>(QStringLiteral("exportFile"))->setText(QDir::toNativeSeparators(abgebrochen));
            REQUIRE(fenster.start());
            fenster.findChild<QPushButton*>(QStringLiteral("exportCancel"))->click();
            fenster.waitForEnd();
            CHECK(fenster.findChild<QLabel*>(QStringLiteral("exportStatus"))->text() ==
                  QStringLiteral("Export cancelled — nothing was written."));
            CHECK_FALSE(QFileInfo::exists(abgebrochen));
            CHECK_FALSE(fenster.findChild<QPushButton*>(QStringLiteral("exportStart"))->isHidden());
        }
        ExportWindow::setFolderRevealerForTests({});
    }

    TEST_CASE("Loop Export 30c, WX6 a, WX8 a: ueber das Loop-Panel und den Composer")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        LeererSpeicher speicher;
        // jedes Fenster Export audio wird gefangen und nicht gezeigt
        QStringList clips;
        QStringList enthalten;
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
            if (auto* fenster = qobject_cast<ExportWindow*>(&d))
            {
                clips << fenster->findChild<QLabel*>(QStringLiteral("exportClip"))->text();
                enthalten << fenster->findChild<QLabel*>(QStringLiteral("exportContains"))->text();
            }
            return static_cast<int>(QDialog::Rejected);
        });

        // --- das Loop-Panel: der Knopf in der Datei-Zeile und der Eintrag am Clip
        ServiceContainer dienste;
        {
            LoopPanel panel(dienste);  // nicht gezeigt
            panel.resize(900, 300);
            auto* knopf = panel.findChild<QPushButton*>(QStringLiteral("loopExportAudio"));
            REQUIRE(knopf != nullptr);
            CHECK(knopf->text() == QStringLiteral("Export audio..."));
            CHECK_FALSE(panel.openExport());  // noch kein Loop
            REQUIRE(panel.load(beispielPfad("effects_demo.lvloop")));
            knopf->click();
            CHECK(clips == QStringList{QStringLiteral("effects_demo")});
            CHECK(enthalten.back().startsWith(QStringLiteral("the whole loop")));

            BarRuler& achse = *panel.barRuler();
            achse.resize(900, 220);
            const Loop& loop = achse.loop();
            const int piano = clipIndex(loop, 2, QStringLiteral("Piano stabs"));
            REQUIRE(piano >= 0);
            const LoopClip& c = loop.channels[2].clips[static_cast<std::size_t>(piano)];
            achse.select(2, piano);
            REQUIRE(achse.requestExport());
            CHECK(clips.back() == QStringLiteral("Keys · Piano stabs, bars %1–%2").arg(c.startBar + 1).arg(c.startBar + loop.clipBars(c)));
            CHECK(enthalten.back().startsWith(QStringLiteral("the clip with its effects")));
        }

        // --- der Composer: der Eintrag am Loop-Clip, auch ohne Edit, und das Fenster dazu
        using namespace lumi::composer;
        Komposition k = neueKomposition();
        REQUIRE(fuegeKanalEin(k, {}, KanalArt::Audio) == 1);
        REQUIRE(fuegeSongEin(k, 1, beispielPfad("effects_demo.lvloop"), 10000, 20000) == 0);
        ComposerPanel panel(dienste);
        panel.zeitachse()->resize(900, 320);
        panel.zeitachse()->setKomposition(k, true);
        (void)panel.zeitachse()->grab();
        QStringList namen;
        lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
            QAction* exportEintrag = nullptr;
            for (QAction* a : menue.actions())
            {
                namen << a->objectName();
                if (a->objectName() == QStringLiteral("composerExportLoopAudio")) exportEintrag = a;
            }
            return exportEintrag;
        });
        Zeitachse& achse = *panel.zeitachse();
        REQUIRE_FALSE(achse.bearbeiten());
        const QPoint ort(achse.xVon(20000), achse.yVonZeile(1) + 4);
        QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, achse.mapToGlobal(ort));
        QCoreApplication::sendEvent(&achse, &ereignis);
        CHECK(namen.contains(QStringLiteral("composerExportLoopAudio")));
        REQUIRE(clips.size() == 3);
        CHECK(clips.back().startsWith(QStringLiteral("effects_demo in ")));
        CHECK(enthalten.back() ==
              QStringLiteral("the loop from 0:00 for 0:20, with its faders — without the composition's gain, fades and limiter"));
        CHECK_FALSE(panel.oeffneLoopExport(0, 0));  // kein Audio-Kanal
        lumi::ui::setzeMenueBeobachterFuerTests({});
        lumi::ui::setzeDialogBeobachterFuerTests({});
    }
}
