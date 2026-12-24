/**
 * @file PaketBestand.hpp
 * @brief Publish: der Bestand der Tests zu Sammler, Packen und Import — eigene
 *        Instrumente, Samples, Kits und Formen in Wegwerf-Ordnern, dazu ein
 *        Loop wie Titanium (Instrument neben sich, Samples auf der Platte,
 *        Mitgeliefertes, eine fehlende Datei); seit Stufe 30i derselbe Loop mit
 *        zwei eingefrorenen Clips (`FrozenBestand`)
 */
#pragma once

#include <doctest.h>

#include "loop/DrumKit.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "package/Packing.hpp"
#include "package/Collector.hpp"
#include "shape/Contour.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>

#include <vector>

namespace
{

namespace lp = lumi::loop;
namespace pb = lumi::package;

struct PublishApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Ein Benutzerordner in einem Wegwerf-Ordner, dazu `frei/` und `loops/`.
struct Store
{
    QTemporaryDir tmp;
    QString instruments, samples, kits, contours, free, loops;

    Store()
    {
        REQUIRE(tmp.isValid());
        const QDir root(tmp.path());
        instruments = root.filePath(QStringLiteral("user/instruments"));
        samples = root.filePath(QStringLiteral("user/samples"));
        kits = root.filePath(QStringLiteral("user/kits"));
        contours = root.filePath(QStringLiteral("user/contours"));
        free = root.filePath(QStringLiteral("frei"));
        loops = root.filePath(QStringLiteral("loops"));
        for (const QString& o : {instruments, samples, kits, contours, free, loops}) REQUIRE(QDir().mkpath(o));
        lp::setOwnInstrumentFolderForTests(instruments);
        lp::setOwnSampleFolderForTests(samples);
        lp::setOwnKitFolderForTests(kits);
        lumi::shape::setOwnContourFolderForTests(contours);
    }
    ~Store()
    {
        lp::setOwnInstrumentFolderForTests(QString());
        lp::setOwnSampleFolderForTests(QString());
        lp::setOwnKitFolderForTests(QString());
        lumi::shape::setOwnContourFolderForTests(QString());
    }
};

void place(const QString& filePath, const QByteArray& content)
{
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
}

lp::Layer sampleLayer(const QString& sample)
{
    lp::Layer s;
    s.oscillation = lp::Oscillation::Sample;
    s.sample = sample;
    return s;
}

lp::Layer shapeLayer(const QString& form)
{
    lp::Layer s;
    s.oscillation = lp::Oscillation::Form;
    s.form = form;
    return s;
}

lp::Track lane(const QString& name, const QString& sound, const QString& instrument = {})
{
    lp::Track s(name, sound);
    s.instrument = instrument;
    return s;
}

/// Der Titanium-Fall und mehr: ein Loop, der eigene Dinge, Dateien neben sich
/// und auf der Platte, Mitgeliefertes und etwas Fehlendes nennt.
struct Inventory : Store
{
    QString loopFile, pumpFile, snareFile, freeKick;

    Inventory()
    {
        // eigene: das Sample kick, die Form herz, das Instrument bass (nennt beide), das Kit mein
        place(QDir(samples).filePath(QStringLiteral("kick.wav")), "eigener kick");
        lumi::shape::Drawing heart;
        heart.title = QStringLiteral("Herz");
        REQUIRE(lumi::shape::saveDrawing(heart, QDir(contours).filePath(QStringLiteral("herz.lvcontour"))));
        lp::Instrument bass;
        bass.title = QStringLiteral("Mein Bass");
        bass.layers = {sampleLayer(QStringLiteral("user:kick")), shapeLayer(QStringLiteral("user:herz"))};
        REQUIRE(lp::saveInstrument(bass, QDir(instruments).filePath(QStringLiteral("bass.lvinst"))));

        // an freiem Ort: zwei Samples auf der Platte, ein Instrument neben dem Loop
        snareFile = QDir(free).filePath(QStringLiteral("Snare Hit.wav"));
        place(snareFile, "snare");
        freeKick = QDir(free).filePath(QStringLiteral("kick.wav"));
        place(freeKick, "ein anderer kick");
        lp::Instrument pump;
        pump.title = QStringLiteral("Pump Bass");
        pump.layers = {sampleLayer(snareFile), shapeLayer(QStringLiteral("heart"))};
        pumpFile = QDir(loops).filePath(QStringLiteral("pump_bass.lvinst"));
        REQUIRE(lp::saveInstrument(pump, pumpFile));

        lp::DrumKit kit;
        kit.title = QStringLiteral("Mein Kit");
        lp::KitSound k1;
        k1.role = QStringLiteral("kick");
        k1.sound = QStringLiteral("user:kick");
        lp::KitSound k2;
        k2.role = QStringLiteral("snare");
        k2.sound = QStringLiteral("kit:snare");  // steht neben dem Instrument, spielt nicht
        k2.instrument = QStringLiteral("user:bass");
        kit.sounds = {k1, k2};
        REQUIRE(lp::saveKit(QDir(kits).filePath(QStringLiteral("mein.lvkit")), kit));

        lp::Loop loop;
        lp::Pattern drums;
        drums.name = QStringLiteral("D");
        drums.kit = QStringLiteral("user:mein");
        drums.lanes = {lane(QStringLiteral("Kick"), QStringLiteral("user:kick")),
                        lane(QStringLiteral("Snare"), QString(), pumpFile),
                        lane(QStringLiteral("Clap"), QStringLiteral("lib:clap_707")),
                        lane(QStringLiteral("Hat"), QStringLiteral("kit:hat_closed")),
                        lane(QStringLiteral("Tief"), freeKick),
                        lane(QStringLiteral("Weg"), QStringLiteral("user:gibt_es_nicht"))};
        lp::Pattern piano;
        piano.name = QStringLiteral("P");
        piano.art = lp::PatternKind::Instrument;
        piano.instrument = QStringLiteral("piano");
        lp::Pattern own;
        own.name = QStringLiteral("B");
        own.art = lp::PatternKind::Instrument;
        own.instrument = QStringLiteral("user:bass");
        loop.pattern = {drums, piano, own};
        loop.sanitize();
        loopFile = QDir(loops).filePath(QStringLiteral("titan.lvloop"));
        REQUIRE(lp::saveLoop(loop, loopFile));
    }
};

/// Die eigenen Ordner des Empfaengers; solange er lebt, gelten sie.
struct Receiver
{
    QString instruments, samples, kits, contours, loops;

    explicit Receiver(const QString& root)
    {
        const QDir w(root);
        instruments = w.filePath(QStringLiteral("empfaenger/instruments"));
        samples = w.filePath(QStringLiteral("empfaenger/samples"));
        kits = w.filePath(QStringLiteral("empfaenger/kits"));
        contours = w.filePath(QStringLiteral("empfaenger/contours"));
        loops = w.filePath(QStringLiteral("empfaenger/loops"));
        for (const QString& o : {instruments, samples, kits, contours, loops}) REQUIRE(QDir().mkpath(o));
        lp::setOwnInstrumentFolderForTests(instruments);
        lp::setOwnSampleFolderForTests(samples);
        lp::setOwnKitFolderForTests(kits);
        lumi::shape::setOwnContourFolderForTests(contours);
    }
    ~Receiver()
    {
        lp::setOwnInstrumentFolderForTests(QString());
        lp::setOwnSampleFolderForTests(QString());
        lp::setOwnKitFolderForTests(QString());
        lumi::shape::setOwnContourFolderForTests(QString());
    }
};

/// Packt den Loop des Bestands; zurueck: der Pfad des Pakets.
[[maybe_unused]] QString packTitan(const Inventory& b)
{
    const pb::FoundItem foundItem = pb::collect(b.loopFile);
    REQUIRE(foundItem.ok);
    const QString target = QDir(b.tmp.path()).filePath(pb::packageName(foundItem));
    REQUIRE(pb::pack(foundItem, target, QStringLiteral("1.2.3")).ok);
    return target;
}

// --- eingefrorene Clips (Stufe 30i) ------------------------------------------------------

[[maybe_unused]] constexpr int kFreezeRate = 44100;

/// Eigene Einstellungen (`LumiVizTest` / `PublishFreeze`) — die Grenze des Ordners `frozen`.
struct FreezeSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    FreezeSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("PublishFreeze"));
        QSettings().clear();
    }
    ~FreezeSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Solange er lebt, ist `pfad` der Ordner `frozen`.
struct FrozenFolder
{
    QString filePath;
    explicit FrozenFolder(const QString& p) : filePath(p) { lp::setFrozenFolderForTests(filePath); }
    ~FrozenFolder() { lp::setFrozenFolderForTests({}); }
};

/// Packt den Loop mit den Wellenformen zu `abdruecke` (aus dem Ordner `frozen`, der gerade gilt).
[[maybe_unused]] QString packWith(const Inventory& b, const std::vector<QByteArray>& fingerprints, const QString& name,
                                  pb::PackResult* result = nullptr)
{
    const pb::FoundItem foundItem = pb::collect(b.loopFile);
    REQUIRE(foundItem.ok);
    const QString target = QDir(b.tmp.path()).filePath(name);
    const pb::PackResult e = pb::pack(foundItem, target, QStringLiteral("1.2.3"), fingerprints);
    REQUIRE_MESSAGE(e.ok, e.errorText.toStdString());
    if (result != nullptr) *result = e;
    return target;
}

/// Eine Wellenform von `n` Abtastwerten je Kanal mit dem Wert `wert`.
[[maybe_unused]] std::vector<float> waveform(float value, std::size_t n = 1000)
{
    return std::vector<float>(2 * n, value);
}

/// Der Bestand mit Kanaelen: Bass (Muster B, ab Takt 5) und Drums (Muster D) eingefroren,
/// Piano (Muster P) live. Die Wellenformen liegen noch nicht.
struct FrozenInventory : Inventory
{
    QByteArray bass, drums;  ///< die Abdruecke beim Absender
    QString sender = QDir(tmp.path()).filePath(QStringLiteral("frozen_absender"));
    QString receiver = QDir(tmp.path()).filePath(QStringLiteral("frozen_empfaenger"));

    FrozenInventory()
    {
        lp::Loop loop;
        REQUIRE(lp::loadLoop(loopFile, loop));
        const auto channel = [](const QString& name, const QString& pattern, int start) {
            lp::Channel k;
            k.name = name;
            lp::LoopClip clip;
            clip.pattern = pattern;
            clip.startBar = start;
            k.clips = {clip};
            return k;
        };
        loop.channels = {channel(QStringLiteral("Bass"), QStringLiteral("B"), 4), channel(QStringLiteral("Drums"), QStringLiteral("D"), 0),
                        channel(QStringLiteral("Piano"), QStringLiteral("P"), 0)};
        loop.sanitize();
        const FrozenFolder folder(sender);
        const lp::InstrumentLookup strings = lp::instrumentInfo();
        const std::vector<lp::ClipPlace> toCompute =
            lp::setFrozenMarkers(loop, {lp::ClipPlace{0, 4}, lp::ClipPlace{1, 0}}, kFreezeRate, strings);
        CHECK(toCompute.size() == 2);
        bass = lp::clipFingerprint(loop, lp::ClipPlace{0, 4}, kFreezeRate, strings);
        drums = lp::clipFingerprint(loop, lp::ClipPlace{1, 0}, kFreezeRate, strings);
        REQUIRE(bass.size() == 40);
        REQUIRE(drums.size() == 40);
        REQUIRE(bass != drums);
        REQUIRE(lp::saveLoop(loop, loopFile));
    }
};

}  // namespace
