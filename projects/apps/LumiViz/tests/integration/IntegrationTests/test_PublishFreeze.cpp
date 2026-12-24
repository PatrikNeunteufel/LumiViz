/**
 * @file test_PublishFreeze.cpp
 * @brief Publish, Stufe 30i: die Wellenformen eingefrorener Clips gehen mit
 *        (docs/audio/Spielweisen_Konzept.md §4.4; Entscheide F5 a, FP1 a, FP3 a)
 *
 * Ohne Ton, ohne Fenster. Der Absender ist der Bestand aus `PaketBestand.hpp`,
 * dazu Kanaele mit zwei eingefrorenen Clips; der Empfaenger hat eigene Ordner und
 * einen eigenen Ordner `frozen` im selben Wegwerf-Ordner. Die Wellenformen sind
 * kurze Stuecke ohne Klang — es geht um Abdruck und Ablage, nicht um das Rechnen.
 */

#include "PackageInventory.hpp"

#include "core/ZipArchive.hpp"
#include "loop/Freeze.hpp"
#include "package/Import.hpp"
#include "package/Packing.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include <functional>

namespace
{

namespace ds = lumi::core::databackup;

constexpr int kRate = kFreezeRate;

QByteArray readBytes(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<fehlt>");
}

/// Das Paket umbauen: Manifest und Eintraege.
void changePackage(const QString& package, const std::function<void(QJsonObject&, std::vector<lumi::core::ZipEntry>&)>& change)
{
    std::vector<lumi::core::ZipEntry> entries;
    REQUIRE(lumi::core::readZip(package, entries));
    QJsonObject manifest;
    for (const auto& e : entries)
        if (e.name == QStringLiteral("manifest.json")) manifest = QJsonDocument::fromJson(e.data).object();
    change(manifest, entries);
    for (auto& e : entries)
        if (e.name == QStringLiteral("manifest.json")) e.data = QJsonDocument(manifest).toJson();
    REQUIRE(lumi::core::writeZip(package, entries));
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish Freeze 30i: the waveforms go along and arrive where they fit (FP1 a; FP3 a)")
    {
        const PublishApp app;
        const FreezeSettings settings;
        const FrozenInventory b;
        const QString& sender = b.sender;
        const QString& receiver = b.receiver;
        const lp::InstrumentLookup strings = lp::instrumentInfo();

        // beim Absender: zwei Clips mit Marke, die Wellenformen fehlen noch
        std::vector<pb::FrozenPart> parts;
        {
            const FrozenFolder folder(sender);
            parts = pb::frozenParts(b.loopFile, kRate, strings);
            REQUIRE(parts.size() == 2);
            CHECK(parts[0].label == QStringLiteral("Bass · bar 5"));
            CHECK(parts[0].fingerprint == b.bass);
            CHECK(parts[0].file.isEmpty());
            CHECK(parts[1].label == QStringLiteral("Drums · bar 1"));
            CHECK(parts[1].fingerprint == b.drums);

            REQUIRE(lp::storeFrozen(b.bass, waveform(0.25f), kRate));
            REQUIRE(lp::storeFrozen(b.drums, waveform(-0.5f, 1500), kRate));
            parts = pb::frozenParts(b.loopFile, kRate, strings);
            REQUIRE(parts.size() == 2);
            CHECK(parts[0].file == lp::frozenFile(b.bass));
            CHECK(parts[0].size == QFileInfo(lp::frozenFile(b.bass)).size());
            CHECK(parts[1].size > parts[0].size);
            // eine andere Rate: ein anderer Abdruck, keine Datei
            const std::vector<pb::FrozenPart> different = pb::frozenParts(b.loopFile, 48000, strings);
            REQUIRE(different.size() == 2);
            CHECK(different[0].fingerprint != b.bass);
            CHECK(different[0].file.isEmpty());
        }

        // packen: ohne und mit Wellenformen
        pb::PackResult without, with;
        (void)packWith(b, {}, QStringLiteral("ohne.lvloop.lvdata"), &without);
        QString package;
        {
            const FrozenFolder folder(sender);
            package = packWith(b, {b.bass, b.drums, b.bass}, QStringLiteral("titan.lvloop.lvdata"), &with);
        }
        CHECK(without.frozen == 0);
        CHECK(with.frozen == 2);  // jeder Abdruck einmal
        CHECK(with.files == without.files + 2);
        CHECK(with.size == without.size + parts[0].size + parts[1].size);
        CHECK(pb::frozenPath(b.bass) == QStringLiteral("frozen/") + QString::fromLatin1(b.bass) + QStringLiteral(".wav"));

        const Receiver e(b.tmp.path());
        const FrozenFolder folder(receiver);
        const pb::PackageContent content = pb::openPackage(package);
        REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
        CHECK(content.frozen == 2);
        CHECK(content.frozenSize == parts[0].size + parts[1].size);
        CHECK(content.files.size() == 7);  // die Wellenformen sind keine Dateien des Benutzerordners

        const QString loopTarget = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        pb::PackageSelection choice{{}, loopTarget};
        choice.rate = kRate;
        const pb::PackageResult result = pb::importPackage(package, choice);
        REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
        CHECK(result.frozenClips == 2);
        CHECK(result.frozenPlaced == 2);
        CHECK(result.frozenReady == 2);
        CHECK(readBytes(lp::frozenFile(b.bass)) == readBytes(QDir(sender).filePath(QString::fromLatin1(b.bass) + ".wav")));
        CHECK(lp::holeFrozen(b.drums, kRate).has_value());

        // der Loop beim Empfaenger nennt andere Dateien — und ergibt dieselben Abdruecke
        lp::Loop loop;
        REQUIRE(lp::loadLoop(loopTarget, loop));
        loop.sanitize();
        CHECK(lp::clipFingerprint(loop, lp::ClipPlace{0, 4}, kRate, lp::instrumentInfo()) == b.bass);
        CHECK(lp::frozenOf(loop, kRate, lp::instrumentInfo()).size() == 2);

        // ein zweiter Import: die Dateien liegen schon da und bleiben
        const pb::PackageResult second = pb::importPackage(package, choice);
        REQUIRE(second.ok);
        CHECK(second.frozenPlaced == 0);
        CHECK(second.frozenReady == 2);

        // ohne Rate (0): nichts abgelegt, nichts gezaehlt
        pb::PackageSelection withoutRate{{}, QDir(e.loops).filePath(QStringLiteral("titan_3.lvloop"))};
        const pb::PackageResult still = pb::importPackage(package, withoutRate);
        REQUIRE(still.ok);
        CHECK(still.frozenClips == 0);
        CHECK(still.frozenPlaced == 0);
    }

    TEST_CASE("Publish Freeze 30i: Keep both; Use mine; other rate; present file; foreign waveform (FP3 a)")
    {
        const PublishApp app;
        const FreezeSettings settings;
        const FrozenInventory b;
        const QString& sender = b.sender;
        const QString& receiver = b.receiver;
        QString package;
        {
            const FrozenFolder folder(sender);
            REQUIRE(lp::storeFrozen(b.bass, waveform(0.25f), kRate));
            REQUIRE(lp::storeFrozen(b.drums, waveform(-0.5f), kRate));
            package = packWith(b, {b.bass, b.drums}, QStringLiteral("titan.lvloop.lvdata"));
        }
        const Receiver e(b.tmp.path());
        const FrozenFolder folder(receiver);
        // beim Empfaenger ein anderer bass: der Name ist vergeben
        lp::Instrument theirs;
        theirs.title = QStringLiteral("Empfaenger Bass");
        REQUIRE(lp::saveInstrument(theirs, QDir(e.instruments).filePath(QStringLiteral("bass.lvinst"))));
        const QString loopTarget = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        const QString bassPath = QStringLiteral("data/instruments/bass.lvinst");

        SUBCASE("Keep both: bass_2 has another name but sounds the same — both waveforms fit")
        {
            pb::PackageSelection choice{{}, loopTarget};
            choice.rate = kRate;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.renamed == 1);
            CHECK(result.frozenPlaced == 2);
            CHECK(result.frozenReady == 2);
        }
        SUBCASE("Use mine: the own bass sounds different — the clip Bass is computed here")
        {
            pb::PackageSelection choice{{{bassPath, ds::Choice::Mine}}, loopTarget};
            choice.rate = kRate;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.ownTaken == 1);
            CHECK(result.frozenClips == 2);
            CHECK(result.frozenPlaced == 1);
            CHECK(result.frozenReady == 1);
            CHECK_FALSE(QFileInfo::exists(lp::frozenFile(b.bass)));
            CHECK(QFileInfo::exists(lp::frozenFile(b.drums)));
        }
        SUBCASE("another output rate: no fingerprint fits and nothing is stored")
        {
            pb::PackageSelection choice{{}, loopTarget};
            choice.rate = 48000;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.frozenClips == 2);
            CHECK(result.frozenPlaced == 0);
            CHECK(result.frozenReady == 0);
            CHECK(lp::frozenStatus().files == 0);
        }
        SUBCASE("an own file of the same name stays")
        {
            REQUIRE(lp::storeFrozen(b.drums, waveform(0.75f, 3000), kRate));
            const QByteArray own = readBytes(lp::frozenFile(b.drums));
            pb::PackageSelection choice{{}, loopTarget};
            choice.rate = kRate;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.frozenPlaced == 1);
            CHECK(result.frozenReady == 2);
            CHECK(readBytes(lp::frozenFile(b.drums)) == own);
        }
        SUBCASE("a waveform that belongs to no clip stays out; a broken one too")
        {
            const QByteArray foreign(40, 'a');
            const QByteArray broken = b.drums;
            changePackage(package, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>& entries) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                QJsonArray frozen = p.value(QStringLiteral("frozen")).toArray();
                frozen.append(QJsonObject{{QStringLiteral("path"), pb::frozenPath(foreign)},
                                          {QStringLiteral("fingerprint"), QString::fromLatin1(foreign)}});
                p.insert(QStringLiteral("frozen"), frozen);
                manifest.insert(QStringLiteral("package"), p);
                QByteArray wav;
                for (const auto& e : entries)
                    if (e.name == pb::frozenPath(b.bass)) wav = e.data;
                entries.push_back({pb::frozenPath(foreign), wav, QDateTime()});
                for (auto& e : entries)
                    if (e.name == pb::frozenPath(broken)) e.data = "keine WAV";
            });
            const pb::PackageContent content = pb::openPackage(package);
            REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
            CHECK(content.frozen == 3);
            pb::PackageSelection choice{{}, loopTarget};
            choice.rate = kRate;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.frozenPlaced == 1);  // nur Bass
            CHECK(result.frozenReady == 1);
            CHECK_FALSE(QFileInfo::exists(lp::frozenFile(foreign)));
            CHECK_FALSE(QFileInfo::exists(lp::frozenFile(broken)));
            CHECK(lp::frozenStatus().files == 1);
            CHECK(QDir(receiver).entryList(QDir::Files).size() == 1);  // kein `.part` liegt herum
        }
        SUBCASE("an entry whose path does not fit the fingerprint: the package is damaged")
        {
            changePackage(package, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>&) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                QJsonArray frozen = p.value(QStringLiteral("frozen")).toArray();
                QJsonObject first = frozen.at(0).toObject();
                first.insert(QStringLiteral("path"), QStringLiteral("data/samples/kick.wav"));
                frozen.replace(0, first);
                p.insert(QStringLiteral("frozen"), frozen);
                manifest.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent content = pb::openPackage(package);
            CHECK_FALSE(content.ok);
            CHECK(content.errorText.contains(QStringLiteral("damaged")));
        }
        SUBCASE("a package without waveforms (as before 30i): the clips are computed here")
        {
            changePackage(package, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>&) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                p.remove(QStringLiteral("frozen"));
                manifest.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent content = pb::openPackage(package);
            REQUIRE(content.ok);
            CHECK(content.frozen == 0);
            pb::PackageSelection choice{{}, loopTarget};
            choice.rate = kRate;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.frozenClips == 2);
            CHECK(result.frozenPlaced == 0);
            CHECK(result.frozenReady == 0);
        }
    }

    TEST_CASE("Publish Freeze 30i: a waveform that is missing when packing stays out; only a loop carries any")
    {
        const PublishApp app;
        const FreezeSettings settings;
        const FrozenInventory b;
        const FrozenFolder folder(b.sender);
        REQUIRE(lp::storeFrozen(b.drums, waveform(-0.5f), kRate));
        pb::PackResult result;
        (void)packWith(b, {b.bass, b.drums}, QStringLiteral("titan.lvloop.lvdata"), &result);
        CHECK(result.frozen == 1);

        // ein Instrument-Paket nimmt keine Wellenform mit
        const pb::FoundItem foundItem = pb::collect(QDir(b.instruments).filePath(QStringLiteral("bass.lvinst")));
        REQUIRE(foundItem.ok);
        const pb::PackResult instrument =
            pb::pack(foundItem, QDir(b.tmp.path()).filePath(QStringLiteral("bass.lvinst.lvdata")), QStringLiteral("1.2.3"), {b.drums});
        REQUIRE(instrument.ok);
        CHECK(instrument.frozen == 0);
    }
}
