/**
 ****************************************************************************************
 * @file   test_LoopFreeze.cpp
 * @brief  Loop: Freeze — the fingerprint of a clip and the sound revision
 *         (docs/audio/Spielweisen_Konzept.md §4.4, stage 30d; decisions F1 a, F3 a,
 *         WX5 a, FZ1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a window; the bundled instruments need a
 * `QCoreApplication`, own files are in a throwaway folder.
 *
 * The first case ties the sound revision to `werte/loop_werte.txt`:
 * `werte/klangfassung.txt` holds the revision and, per entry of `loop_werte.txt`,
 * a fingerprint of its **inputs** (instrument file with samples and
 * drawings, loop file with its instruments and sound files — from the
 * content, not from path or modification time) with the values. If inputs have
 * the same fingerprint but different values, the tone core has changed: then
 * `kSoundRevision` must grow. Changed or new bundled files
 * do not require that (the fingerprint of a clip sees that itself).
 * `LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1` writes the file anew.
 *
 * Since stage 30e also the files in the folder `frozen` (in a throwaway folder through
 * `setFrozenFolderForTests`, the settings in `LumiVizTest` / `LoopFreeze`) and
 * the row *Frozen Clips* in the settings panel; the confirmation of *Clear frozen clips*
 * is answered by the test (`setDialogObserverForTests`).
 *
 * Since stage 30f (FV2 a) the marker `frozen` at the clip: always written, `.lvloop`
 * version 13, not frozen without it, only a fingerprint counts, it does not change the
 * fingerprint.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "LoopWithoutEngine.hpp"
#include "UI/panels/SettingsPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "audio/WavFile.hpp"
#include "loop/Recording.hpp"  // writeWav
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "services/ServiceContainer.hpp"
#include "shape/Contour.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTextStream>

#include <map>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct FreezeApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Own settings (`LumiVizTest` / `LoopFreeze`), empty at the start and at the end.
struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopFreeze"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString valuesFolder()
{
    return testpaths::qFolder().filePath(QStringLiteral("werte"));
}

/// The content of a file, without carriage returns (Git may swap the line endings).
QByteArray content(const QString& filePath)
{
    QFile file(filePath);
    if (filePath.isEmpty() || !file.open(QIODevice::ReadOnly)) return QByteArrayLiteral("-");
    QByteArray raw = file.readAll();
    raw.replace('\r', QByteArray());
    return raw;
}

/// The inputs of an instrument: itself, its recordings and drawings — from the content.
QByteArray instrumentInputs(const Instrument& instrument)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QJsonDocument(asJson(instrument)).toJson(QJsonDocument::Compact));
    for (const Layer& layer : instrument.layers)
    {
        if (layer.oscillation == Oscillation::Sample) hash.addData(content(sampleFile(layer.sample)));
        if (layer.oscillation == Oscillation::Shape)
        {
            lumi::shape::Drawing drawing;
            if (lumi::shape::getDrawing(layer.shape, drawing))
                hash.addData(QJsonDocument(lumi::shape::asJson(drawing)).toJson(QJsonDocument::Compact));
        }
    }
    return hash.result().toHex();
}

/// The inputs of a loop: the file, its instruments and sound files — from the content.
QByteArray loopInputs(const QString& filePath)
{
    Loop loop;
    if (!loadLoop(filePath, loop)) return QByteArrayLiteral("-");
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(content(filePath));
    for (const Pattern& pattern : loop.pattern)
    {
        if (pattern.kind == PatternKind::Instrument)
        {
            Instrument instrument;
            hash.addData(fetchInstrument(pattern.instrument, instrument) ? instrumentInputs(instrument) : QByteArrayLiteral("-"));
        }
        for (const Track& lane : pattern.lanes) hash.addData(content(soundFile(lane.isPlaying())));
    }
    return hash.result().toHex();
}

struct Entry
{
    QByteArray inputs;
    QString values;  ///< the columns from loop_werte.txt, as they stand there
};

/// `loop_werte.txt`: entry -> values (as text).
std::map<QString, QString> readValues()
{
    std::map<QString, QString> values;
    QFile file(QDir(valuesFolder()).filePath(QStringLiteral("loop_werte.txt")));
    REQUIRE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    QTextStream in(&file);
    while (!in.atEnd())
    {
        const QString row = in.readLine();
        if (row.startsWith(QLatin1Char('#')) || row.trimmed().isEmpty()) continue;
        const int tab = row.indexOf(QLatin1Char('\t'));
        if (tab > 0) values[row.left(tab)] = row.mid(tab + 1);
    }
    return values;
}

/// Per entry the inputs as they are now.
std::map<QString, Entry> entriesNow()
{
    std::map<QString, QByteArray> instrumentOf;
    for (const Instrument& instrument : instruments()) instrumentOf[instrument.name] = instrumentInputs(instrument);
    const QDir loops(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
    std::map<QString, Entry> all;
    for (const auto& [name, values] : readValues())
    {
        Entry e;
        e.values = values;
        if (name.startsWith(QLatin1String("inst:")))
        {
            const QString instrument = name.section(QLatin1Char(':'), 1, 1);
            const auto place = instrumentOf.find(instrument);
            e.inputs = place != instrumentOf.end() ? place->second : QByteArrayLiteral("-");
        }
        else if (name.startsWith(QLatin1String("loop:")))
            e.inputs = loopInputs(loops.filePath(name.mid(5)));
        all[name] = e;
    }
    return all;
}

QString soundRevisionFile()
{
    return QDir(valuesFolder()).filePath(QStringLiteral("klangfassung.txt"));
}

Loop probeLoop()
{
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 1;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    reason.rows = {std::vector<double>(16, 0.0)};
    reason.rows[0][0] = 1.0;
    reason.rows[0][8] = 0.7;
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.kind = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 1;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Loop loop;
    loop.pattern = {reason, keys};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 2}}},
                    {QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 1, 1}, {QStringLiteral("Keys"), 4, 2}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("Loop Freeze")
{
    TEST_CASE("Loop Freeze 30d: the sound revision keeps pace with loop_werte.txt")
    {
        FreezeApp app;
        const std::map<QString, Entry> now = entriesNow();
        REQUIRE(now.size() > 300);
        for (const auto& [name, e] : now)
        {
            CAPTURE(name.toStdString());
            CHECK(e.inputs != QByteArrayLiteral("-"));
        }

        if (qEnvironmentVariableIntValue("LUMIVIZ_KLANGFASSUNG_SCHREIBEN") == 1)
        {
            QFile file(soundRevisionFile());
            REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
            QTextStream out(&file);
            out << "# Loop: die Klangfassung (Freeze, Stufe 30d) und je Eintrag aus loop_werte.txt der Abdruck\n";
            out << "# seiner Eingaben mit seinen Werten — geschrieben von test_LoopFreeze.cpp (LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1)\n";
            out << "klangfassung\t" << kSoundRevision << "\n";
            for (const auto& [name, e] : now) out << name << '\t' << QString::fromLatin1(e.inputs) << '\t' << e.values << '\n';
            MESSAGE("klangfassung.txt written again: revision " << kSoundRevision << ", " << now.size() << " entries");
            return;
        }

        QFile file(soundRevisionFile());
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly | QIODevice::Text),
                        "werte/klangfassung.txt missing — write it with LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1");
        QTextStream in(&file);
        int version = -1;
        std::map<QString, Entry> recordedEntries;
        while (!in.atEnd())
        {
            const QStringList parts = in.readLine().split(QLatin1Char('\t'));
            if (parts.size() == 2 && parts[0] == QLatin1String("klangfassung")) version = parts[1].toInt();
            else if (parts.size() >= 3 && !parts[0].startsWith(QLatin1Char('#')))
                recordedEntries[parts[0]] = Entry{parts[1].toLatin1(), parts.mid(2).join(QLatin1Char('\t'))};
        }
        REQUIRE(version > 0);
        REQUIRE_MESSAGE(version <= kSoundRevision, "klangfassung.txt names a higher revision than the program");
        REQUIRE_MESSAGE(version == kSoundRevision, "kSoundRevision has grown — write klangfassung.txt again with "
                                                  "LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1");

        // same inputs, different values: the tone core has changed
        QStringList changed;
        int compared = 0;
        for (const auto& [name, e] : now)
        {
            const auto place = recordedEntries.find(name);
            if (place == recordedEntries.end() || place->second.inputs != e.inputs) continue;
            ++compared;
            if (place->second.values != e.values) changed << name;
        }
        MESSAGE(compared << " entries with equal inputs compared, " << changed.size() << " different");
        CHECK(compared > 300);  // otherwise the case checks nothing
        CHECK_MESSAGE(changed.isEmpty(), "loop_werte.txt has changed with equal inputs ("
                                               << changed.mid(0, 5).join(QStringLiteral(", ")).toStdString()
                                               << " …) — count up kSoundRevision in loop/Freeze.hpp, then "
                                                  "LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1");
    }

    TEST_CASE("Loop Freeze 30d: the fingerprint of a clip — what sounds changes it and what stays live does not")
    {
        FreezeApp app;
        const InstrumentLookup strings = instrumentInfo();
        const Loop loop = probeLoop();
        const ClipPlace keys{1, 1};
        const QByteArray reason = clipFingerprint(loop, keys, kRate, strings);
        REQUIRE(reason.size() == 40);
        CHECK(clipFingerprint(loop, keys, kRate, strings) == reason);  // fixed
        CHECK(clipFingerprint(loop, ClipPlace{1, 2}, kRate, strings).isEmpty());  // there is none there
        CHECK(clipFingerprint(loop, ClipPlace{0, 0}, kRate, strings) != reason);

        const auto with = [&](auto change, ClipPlace place = ClipPlace{1, 1}) {
            Loop fresh = loop;
            change(fresh);
            fresh.sanitize();
            return clipFingerprint(fresh, place, kRate, strings);
        };
        SUBCASE("live and without sound: same fingerprint")
        {
            CHECK(with([](Loop& l) { l.channels[1].gainDb = 6.0; }) == reason);         // Fader
            CHECK(with([](Loop& l) { l.channels[1].on = false; }) == reason);           // Switch of the channel
            CHECK(with([](Loop& l) { l.loudness = 0.9; }) == reason);                      // Volume of the loop
            CHECK(with([](Loop& l) { l.limiter = false; }) == reason);                 // Limiter
            CHECK(with([](Loop& l) { l.tags.title = QStringLiteral("Neu"); }) == reason);
            CHECK(with([](Loop& l) { l.channels[1].name = QStringLiteral("Piano"); }) == reason);
            CHECK(with([](Loop& l) { l.channels[0].clips[0].repeats = 3; }) == reason);  // a different channel
            // the same clip at a different position (the second starts at bar 4) and under a different name
            Loop two = loop;
            two.channels[1].clips[1].repeats = 1;
            two.sanitize();
            CHECK(clipFingerprint(two, ClipPlace{1, 4}, kRate, strings) == reason);
            Loop renamed = loop;
            renamed.pattern[1].name = QStringLiteral("Akkorde");
            for (LoopClip& c : renamed.channels[1].clips) c.pattern = QStringLiteral("Akkorde");
            renamed.sanitize();
            CHECK(clipFingerprint(renamed, keys, kRate, strings) == reason);
        }
        SUBCASE("what sounds: different fingerprint")
        {
            CHECK(with([](Loop& l) { l.pattern[1].notes[0].height = 62; }) != reason);
            CHECK(with([](Loop& l) { l.pattern[1].loudness = 0.5; }) != reason);
            CHECK(with([](Loop& l) { l.bpm = 100.0; }) != reason);
            CHECK(with([](Loop& l) { l.swing = 0.4; }) != reason);
            CHECK(with([](Loop& l) { l.stepsPerBeat = 3; }) != reason);
            CHECK(with([](Loop& l) { l.pattern[1].instrument = QStringLiteral("organ"); }) != reason);
            CHECK(with([](Loop& l) { l.channels[1].clips[0].repeats = 2; }) != reason);
            CHECK(with([](Loop& l) { l.channels[1].clips[0].expression = {LanePoint{0.0, 0.5}}; }) != reason);
            CHECK(with([](Loop& l) {
                      ClipHall hall;
                      hall.on = true;
                      l.channels[1].clips[0].effects.series = {hall};
                  }) != reason);
            CHECK(clipFingerprint(loop, keys, 48000, strings) != reason);  // a different rate
        }
    }

    TEST_CASE("Loop Freeze 30d FZ2 a: a changed file changes the fingerprint and a moved one does not")
    {
        FreezeApp app;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const InstrumentLookup strings = instrumentInfo();
        Loop loop = probeLoop();

        // an own instrument as a file
        const QString inst = QDir(tmp.path()).filePath(QStringLiteral("eigenes.lvinst"));
        Instrument instrument;
        instrument.title = QStringLiteral("Eigenes");
        REQUIRE(saveInstrument(instrument, inst));
        loop.pattern[1].instrument = inst;
        const QByteArray previous = clipFingerprint(loop, ClipPlace{1, 1}, kRate, strings);
        REQUIRE_FALSE(previous.isEmpty());
        instrument.loudness = 0.5;
        REQUIRE(saveInstrument(instrument, inst));
        CHECK(clipFingerprint(loop, ClipPlace{1, 1}, kRate, strings) != previous);

        // a sound file for the drum track
        const QString wav = QDir(tmp.path()).filePath(QStringLiteral("klopf.wav"));
        REQUIRE(writeWav(wav, std::vector<float>(200, 0.25f), kRate));
        loop.pattern[0].lanes[0].sound = wav;
        const QByteArray drums = clipFingerprint(loop, ClipPlace{0, 0}, kRate, strings);
        REQUIRE_FALSE(drums.isEmpty());
        REQUIRE(writeWav(wav, std::vector<float>(400, 0.25f), kRate));
        const QByteArray newDrums = clipFingerprint(loop, ClipPlace{0, 0}, kRate, strings);
        CHECK(newDrums != drums);

        // --- FZ2 a: the same content at a different place or written anew: the same fingerprint
        const QByteArray newInst = clipFingerprint(loop, ClipPlace{1, 1}, kRate, strings);
        const QString elsewhere = QDir(tmp.path()).filePath(QStringLiteral("anderswo"));
        REQUIRE(QDir().mkpath(elsewhere));
        const QString instCopy = QDir(elsewhere).filePath(QStringLiteral("kopie.lvinst"));
        const QString wavCopy = QDir(elsewhere).filePath(QStringLiteral("kopie.wav"));
        REQUIRE(QFile::copy(inst, instCopy));
        REQUIRE(QFile::copy(wav, wavCopy));
        Loop shifted = loop;
        shifted.pattern[1].instrument = instCopy;
        shifted.pattern[0].lanes[0].sound = wavCopy;
        CHECK(clipFingerprint(shifted, ClipPlace{1, 1}, kRate, strings) == newInst);
        CHECK(clipFingerprint(shifted, ClipPlace{0, 0}, kRate, strings) == newDrums);
        // the same bytes written once more (new modification time)
        REQUIRE(writeWav(wav, std::vector<float>(400, 0.25f), kRate));
        CHECK(clipFingerprint(loop, ClipPlace{0, 0}, kRate, strings) == newDrums);
        // a file that is missing gives a fingerprint of its own — and not an empty one
        Loop missing = loop;
        missing.pattern[0].lanes[0].sound = QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav"));
        const QByteArray without = clipFingerprint(missing, ClipPlace{0, 0}, kRate, strings);
        CHECK(without.size() == 40);
        CHECK(without != newDrums);
    }

    TEST_CASE("Loop Freeze 30e: the files — store; read; status; limit by last use; clear")
    {
        FreezeApp app;
        OwnSettings storedSettings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString folder = QDir(tmp.path()).filePath(QStringLiteral("frozen"));
        setFrozenFolderForTests(folder);

        const QByteArray a = QByteArray(40, 'a');
        const QByteArray b = QByteArray(40, 'b');
        const QByteArray c = QByteArray(40, 'c');
        CHECK(frozenFile(QByteArrayLiteral("kein abdruck")).isEmpty());
        CHECK(frozenFile(a) == QDir(folder).filePath(QString::fromLatin1(a) + QStringLiteral(".wav")));
        CHECK(frozenStatus().files == 0);
        CHECK_FALSE(fetchFrozen(a, kRate).has_value());

        // storing creates the folder, 32-bit float, every value exact — even above 0 dB
        const std::vector<float> waveform = {0.5f, -0.5f, 1.5f, -2.0f, 0.25f, 0.0f};
        REQUIRE(storeFrozen(a, waveform, kRate));
        REQUIRE(storeFrozen(b, std::vector<float>(2000, 0.1f), kRate));
        REQUIRE(storeFrozen(c, std::vector<float>(2000, 0.2f), kRate));
        CHECK(lumi::audio::readWav(frozenFile(a))->depth == lumi::audio::WavDepth::Float32);
        const std::optional<std::vector<float>> loaded = fetchFrozen(a, kRate);
        REQUIRE(loaded.has_value());
        CHECK(*loaded == waveform);
        CHECK_FALSE(fetchFrozen(a, 48000).has_value());  // a different rate does not fit
        FrozenStatus status = frozenStatus();
        CHECK(status.files == 3);
        CHECK(status.bytes == 3 * 58 + (6 + 2000 + 2000) * 4);

        // a foreign file in the folder is not part of it
        QFile foreign(QDir(folder).filePath(QStringLiteral("notiz.wav")));
        REQUIRE(foreign.open(QIODevice::WriteOnly));
        foreign.write("x");
        foreign.close();
        CHECK(frozenStatus().files == 3);

        // the limit: the one not played for the longest time goes first (the time is that of the last use)
        const auto setTime = [](const QString& file, int minutesBack) {
            QFile f(file);
            REQUIRE(f.open(QIODevice::ReadWrite));
            REQUIRE(f.setFileTime(QDateTime::currentDateTime().addSecs(-60 * minutesBack), QFileDevice::FileModificationTime));
        };
        setTime(frozenFile(a), 30);
        setTime(frozenFile(b), 20);
        setTime(frozenFile(c), 10);
        (void)fetchFrozen(b, kRate);  // b just played: now a is the oldest, then c
        enforceFrozenLimit(status.bytes - 1);
        CHECK_FALSE(QFileInfo::exists(frozenFile(a)));
        CHECK(QFileInfo::exists(frozenFile(b)));
        CHECK(QFileInfo::exists(frozenFile(c)));
        enforceFrozenLimit(58 + 2000 * 4);
        CHECK_FALSE(QFileInfo::exists(frozenFile(c)));
        CHECK(QFileInfo::exists(frozenFile(b)));

        // the limit from the settings, clamped; the default is not stored there
        CHECK(rememberedFrozenLimitMb() == kFrozenDefaultMb);
        rememberFrozenLimitMb(1);
        CHECK(rememberedFrozenLimitMb() == kFrozenMinMb);
        rememberFrozenLimitMb(kFrozenDefaultMb);
        CHECK_FALSE(QSettings().contains(QStringLiteral("loop/frozenMB")));

        // clearing: only the own ones
        REQUIRE(storeFrozen(a, waveform, kRate));
        CHECK(clearFrozen() == 2);
        CHECK(frozenStatus().files == 0);
        CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("notiz.wav"))));
        setFrozenFolderForTests({});
    }

    TEST_CASE("Loop Freeze 30e FZ3 a: the row Frozen Clips in the settings — limit; status; Clear with confirmation")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setFrozenFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("frozen")));
        REQUIRE(storeFrozen(QByteArray(40, 'd'), std::vector<float>(2 * 1024 * 128, 0.1f), kRate));  // 1 MB

        int response = QMessageBox::Cancel;
        QStringList asked;
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            asked << d.objectName();
            return response;
        });
        ServiceContainer services;
        {
            SettingsPanel settings(services);
            auto* limit = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFrozenLimit"));
            auto* occupied = settings.findChild<QLabel*>(QStringLiteral("loopFrozenOnDisk"));
            auto* clearAction = settings.findChild<QPushButton*>(QStringLiteral("loopFrozenClear"));
            REQUIRE(limit != nullptr);
            REQUIRE(occupied != nullptr);
            REQUIRE(clearAction != nullptr);
            CHECK(limit->value() == doctest::Approx(2.0));
            CHECK(limit->maximum() == doctest::Approx(256.0));
            CHECK_FALSE(limit->keyboardTracking());
            CHECK(occupied->text() == QStringLiteral("on disk: 1 MB · 1 clip"));
            CHECK(clearAction->text() == QStringLiteral("Clear frozen clips"));
            CHECK(limit->toolTip().contains(QStringLiteral("not part of Export...")));

            // if cancelled everything stays; with Yes it goes
            clearAction->click();
            CHECK(asked == QStringList{QStringLiteral("loopFrozenClearQuestion")});
            CHECK(frozenStatus().files == 1);
            response = QMessageBox::Yes;
            clearAction->click();
            CHECK(frozenStatus().files == 0);
            CHECK(occupied->text() == QStringLiteral("on disk: 0 MB · 0 clips"));

            limit->setValue(4.0);
            CHECK(QSettings().value(QStringLiteral("loop/frozenMB")).toInt() == 4096);

            // Stage 30h (FZ5 a D, FZ7 a): the row Freeze hint — threshold and kind, remembered
            auto* threshold = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFreezeHint"));
            auto* kind = settings.findChild<QComboBox*>(QStringLiteral("loopFreezeHintKind"));
            REQUIRE(threshold != nullptr);
            REQUIRE(kind != nullptr);
            CHECK(threshold->value() == doctest::Approx(1.0));
            CHECK(threshold->minimum() == doctest::Approx(0.1));
            CHECK(threshold->maximum() == doctest::Approx(60.0));
            CHECK(kind->count() == 2);
            CHECK(kind->currentText() == QStringLiteral("computing work"));
            threshold->setValue(2.5);
            kind->setCurrentIndex(1);
            CHECK(rememberedFreezeHintS() == doctest::Approx(2.5));
            CHECK(rememberedFreezeHintKind() == FreezeHintKind::Waiting);
        }
        {
            SettingsPanel settings(services);
            CHECK(settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFrozenLimit"))->value() == doctest::Approx(4.0));
            CHECK(settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopFreezeHint"))->value() == doctest::Approx(2.5));
            CHECK(settings.findChild<QComboBox*>(QStringLiteral("loopFreezeHintKind"))->currentText() ==
                  QStringLiteral("waiting time"));
        }
        lumi::ui::setDialogObserverForTests({});
        setFrozenFolderForTests({});
    }

    TEST_CASE("Loop Freeze 30f FV2 a: the marker frozen on the clip — file; version 12; sanitize; fingerprint")
    {
        FreezeApp app;
        const InstrumentLookup strings = instrumentInfo();
        Loop loop = probeLoop();
        const ClipPlace keys{1, 1};
        const QByteArray fingerprint = clipFingerprint(loop, keys, kRate, strings);
        REQUIRE(fingerprint.size() == 40);
        const QString marker = QString::fromLatin1(fingerprint);

        // the marker does not sound: freezing does not change the fingerprint (otherwise a
        // frozen clip would be "changed" immediately)
        loop.channels[1].clips[0].frozen = marker;
        CHECK(clipFingerprint(loop, keys, kRate, strings) == fingerprint);
        CHECK(clipFingerprint(loop, ClipPlace{1, 4}, kRate, strings) == clipFingerprint(probeLoop(), ClipPlace{1, 4}, kRate, strings));

        const auto clipsOf = [](const QJsonObject& json, int channel) {
            return json.value(QStringLiteral("channels")).toArray().at(channel).toObject().value(QStringLiteral("clips")).toArray();
        };

        SUBCASE("always written; version 13; read without loss")
        {
            const QJsonObject json = asJson(loop);
            CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
            const QJsonArray drums = clipsOf(json, 0);
            const QJsonArray pianoKeys = clipsOf(json, 1);
            REQUIRE(drums.size() == 1);
            REQUIRE(pianoKeys.size() == 2);
            CHECK(drums.at(0).toObject().contains(QStringLiteral("frozen")));  // even if empty (memory "Datei-Felder
                                                                               // immer schreiben")
            CHECK(drums.at(0).toObject().value(QStringLiteral("frozen")).toString().isEmpty());
            CHECK(pianoKeys.at(0).toObject().value(QStringLiteral("frozen")).toString() == marker);
            CHECK(pianoKeys.at(1).toObject().contains(QStringLiteral("frozen")));
            CHECK(pianoKeys.at(1).toObject().value(QStringLiteral("frozen")).toString().isEmpty());

            QTemporaryDir folder;
            REQUIRE(folder.isValid());
            const QString filePath = folder.filePath(QStringLiteral("frozen.lvloop"));
            REQUIRE(saveLoop(loop, filePath));
            Loop again;
            QStringList report;
            REQUIRE(loadLoop(filePath, again, &report));
            CHECK(report.isEmpty());
            CHECK(again.channels[1].clips[0].frozen == marker);
            CHECK(again == loop);
        }
        SUBCASE("a file of version 12 without the field: not frozen")
        {
            QJsonObject old = asJson(loop);
            old[QStringLiteral("version")] = 12;
            QJsonArray channels = old.value(QStringLiteral("channels")).toArray();
            for (int k = 0; k < channels.size(); ++k)
            {
                QJsonObject channel = channels.at(k).toObject();
                QJsonArray clips = channel.value(QStringLiteral("clips")).toArray();
                for (int c = 0; c < clips.size(); ++c)
                {
                    QJsonObject clip = clips.at(c).toObject();
                    clip.remove(QStringLiteral("frozen"));
                    clips.replace(c, clip);
                }
                channel[QStringLiteral("clips")] = clips;
                channels.replace(k, channel);
            }
            old[QStringLiteral("channels")] = channels;
            Loop loaded;
            QStringList report;
            REQUIRE(fromJson(old, loaded, {}, &report));
            CHECK(report.isEmpty());
            for (const Channel& channel : loaded.channels)
                for (const LoopClip& clip : channel.clips) CHECK(clip.frozen.isEmpty());
        }
        SUBCASE("sanitize: only a fingerprint counts; otherwise not frozen and a line in the report")
        {
            for (const QString& wrongButton : {QStringLiteral("frozen"), marker.toUpper(), marker.left(39), marker + QLatin1Char('0'),
                                          marker.left(39) + QLatin1Char('g')})
            {
                CAPTURE(wrongButton.toStdString());
                Loop l = loop;
                l.channels[1].clips[0].frozen = wrongButton;
                QStringList report;
                l.sanitize(&report);
                CHECK(l.channels[1].clips[0].frozen.isEmpty());
                CHECK(report.contains(QStringLiteral("Frozen mark not valid: ") + wrongButton));
            }
            Loop correct = loop;
            QStringList report;
            correct.sanitize(&report);
            CHECK(correct.channels[1].clips[0].frozen == marker);
            CHECK(report.isEmpty());
        }
    }
}
