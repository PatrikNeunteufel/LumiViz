/**
 * @file test_PublishPacking.cpp
 * @brief Publish, stage P-A: a found item as a package `.lvdata` version 2
 *        (docs/core-services/Publish_Konzept.md §3; decisions P3 a, P5 a)
 *
 * Without sound, without a window; inventory as in `test_PublishCollector`. The test
 * reads the package back as a zip and checks that every reference to a
 * dependency already reads `user:<name>`.
 */

#include "PackageInventory.hpp"

#include "core/DataBackup.hpp"
#include "core/ZipArchive.hpp"
#include "package/Packing.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <map>

namespace
{

/// The package as name -> bytes.
std::map<QString, QByteArray> readPackage(const QString& file)
{
    std::vector<lumi::core::ZipEntry> entries;
    QString errorText;
    REQUIRE_MESSAGE(lumi::core::readZip(file, entries, &errorText), errorText.toStdString());
    std::map<QString, QByteArray> content;
    for (auto& e : entries) content[e.name] = e.data;
    return content;
}

QJsonObject json(const QByteArray& data)
{
    return QJsonDocument::fromJson(data).object();
}

QStringList names(const std::map<QString, QByteArray>& content)
{
    QStringList all;
    for (const auto& [name, data] : content) all << name;
    return all;
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish packing: a loop — version 2; manifest; files under data/ and package/; references rewritten")
    {
        const PublishApp app;
        const Inventory b;
        const pb::FoundItem foundItem = pb::collect(b.loopFile);
        REQUIRE(foundItem.ok);
        CHECK(pb::packageName(foundItem) == QStringLiteral("titan.lvloop.lvdata"));

        const QString target = QDir(b.tmp.path()).filePath(pb::packageName(foundItem));
        const pb::PackResult e = pb::pack(foundItem, target, QStringLiteral("1.2.3"));
        REQUIRE_MESSAGE(e.ok, e.errorText.toStdString());
        CHECK(e.files == 8);  // the loop and seven dependencies

        const auto content = readPackage(target);
        CHECK(names(content) == QStringList{QStringLiteral("data/contours/herz.lvcontour"),
                                           QStringLiteral("data/instruments/bass.lvinst"),
                                           QStringLiteral("data/instruments/pump_bass.lvinst"),
                                           QStringLiteral("data/kits/mein.lvkit"),
                                           QStringLiteral("data/samples/kick.wav"),
                                           QStringLiteral("data/samples/kick_2.wav"),
                                           QStringLiteral("data/samples/snare_hit.wav"),
                                           QStringLiteral("manifest.json"),
                                           QStringLiteral("package/titan.lvloop")});

        // --- the manifest
        const QJsonObject manifest = json(content.at(QStringLiteral("manifest.json")));
        CHECK(manifest.value(QStringLiteral("format")).toString() == QLatin1String(lumi::core::databackup::kFormat));
        CHECK(manifest.value(QStringLiteral("version")).toInt() == 2);
        CHECK(manifest.value(QStringLiteral("appVersion")).toString() == QStringLiteral("1.2.3"));
        const QJsonObject groups = manifest.value(QStringLiteral("groups")).toObject();
        CHECK(groups.value(QStringLiteral("instruments")).toInt() == 2);
        CHECK(groups.value(QStringLiteral("samples")).toInt() == 3);
        CHECK(groups.value(QStringLiteral("kits")).toInt() == 1);
        CHECK(groups.value(QStringLiteral("shapes")).toInt() == 1);
        const QJsonObject package = manifest.value(QStringLiteral("package")).toObject();
        CHECK(package.value(QStringLiteral("type")).toString() == QStringLiteral("lvloop"));
        CHECK(package.value(QStringLiteral("main")).toString() == QStringLiteral("package/titan.lvloop"));
        CHECK(package.value(QStringLiteral("files")).toArray().size() == 7);
        CHECK(package.value(QStringLiteral("bundled")).toArray().size() == 4);
        const QJsonArray missing = package.value(QStringLiteral("missing")).toArray();
        REQUIRE(missing.size() == 1);
        CHECK(missing.at(0).toObject().value(QStringLiteral("reference")).toString() == QStringLiteral("user:gibt_es_nicht"));
        const QJsonObject pump = package.value(QStringLiteral("files")).toArray().at(1).toObject();
        CHECK(pump.value(QStringLiteral("name")).toString() == QStringLiteral("pump_bass"));
        CHECK(pump.value(QStringLiteral("origin")).toString() == QStringLiteral("elsewhere"));
        CHECK(pump.value(QStringLiteral("namedBy")).toArray().at(0).toString() == QStringLiteral("titan"));

        // --- the loop refers to its dependencies by name, to bundled and missing things as before
        lp::Loop loop;
        QStringList report;
        REQUIRE(lp::fromJson(json(content.at(QStringLiteral("package/titan.lvloop"))), loop, {}, &report));
        const lp::Pattern& drums = loop.pattern.at(0);
        CHECK(drums.kit == QStringLiteral("user:mein"));
        QStringList isPlaying;
        for (const lp::Track& s : drums.lanes) isPlaying << (s.instrument.isEmpty() ? s.sound : s.instrument);
        CHECK(isPlaying == QStringList{QStringLiteral("user:kick"), QStringLiteral("user:pump_bass"),
                                    QStringLiteral("lib:clap_707"), QStringLiteral("kit:hat_closed"),
                                    QStringLiteral("user:kick_2"), QStringLiteral("user:gibt_es_nicht")});
        CHECK(loop.pattern.at(1).instrument == QStringLiteral("piano"));
        CHECK(loop.pattern.at(2).instrument == QStringLiteral("user:bass"));
        // no path of the sender is left in it
        CHECK_FALSE(content.at(QStringLiteral("package/titan.lvloop")).contains(QDir::fromNativeSeparators(b.tmp.path()).toUtf8()));

        // --- the instrument next to the loop names the sample from the disk as user:snare_hit
        lp::Instrument pumpInstrument;
        REQUIRE(lp::fromJson(json(content.at(QStringLiteral("data/instruments/pump_bass.lvinst"))), pumpInstrument));
        CHECK(pumpInstrument.title == QStringLiteral("Pump Bass"));
        CHECK(pumpInstrument.layers.at(0).sample == QStringLiteral("user:snare_hit"));
        CHECK(pumpInstrument.layers.at(1).shape == QStringLiteral("heart"));

        lp::DrumKit kit;
        REQUIRE(lp::fromJson(json(content.at(QStringLiteral("data/kits/mein.lvkit"))), kit));
        REQUIRE(kit.sounds.size() == 2);
        CHECK(kit.sounds[0].sound == QStringLiteral("user:kick"));
        CHECK(kit.sounds[1].instrument == QStringLiteral("user:bass"));

        // samples and shapes go along byte for byte
        CHECK(content.at(QStringLiteral("data/samples/kick.wav")) == "eigener kick");
        CHECK(content.at(QStringLiteral("data/samples/kick_2.wav")) == "ein anderer kick");
        CHECK(content.at(QStringLiteral("data/samples/snare_hit.wav")) == "snare");

        // --- a program that knows only version 1 rejects the package and reports the newer version
        const auto old = lumi::core::databackup::openFile(target, QDir(b.tmp.path()).filePath(QStringLiteral("anderer")));
        CHECK_FALSE(old.ok);
        CHECK(old.errorText.contains(QStringLiteral("1.2.3")));
    }

    TEST_CASE("Publish packing: an instrument — it lies under data/ itself and its name is in the package name")
    {
        const PublishApp app;
        const Inventory b;
        const pb::FoundItem foundItem = pb::collect(b.pumpFile);
        REQUIRE(foundItem.ok);
        CHECK(pb::packageName(foundItem) == QStringLiteral("pump_bass.lvinst.lvdata"));
        CHECK(pb::mainPath(foundItem) == QStringLiteral("data/instruments/pump_bass.lvinst"));
        const QString target = QDir(b.tmp.path()).filePath(pb::packageName(foundItem));
        const pb::PackResult e = pb::pack(foundItem, target, QStringLiteral("1.2.3"));
        REQUIRE(e.ok);
        CHECK(e.files == 2);
        const auto content = readPackage(target);
        CHECK(names(content) == QStringList{QStringLiteral("data/instruments/pump_bass.lvinst"),
                                           QStringLiteral("data/samples/snare_hit.wav"),
                                           QStringLiteral("manifest.json")});
        lp::Instrument pump;
        REQUIRE(lp::fromJson(json(content.at(QStringLiteral("data/instruments/pump_bass.lvinst"))), pump));
        CHECK(pump.layers.at(0).sample == QStringLiteral("user:snare_hit"));

        // a found item that is not ok writes nothing
        const pb::FoundItem broken = pb::collect(QDir(b.free).filePath(QStringLiteral("gibt_es_nicht.lvinst")));
        const QString nothing = QDir(b.tmp.path()).filePath(QStringLiteral("nichts.lvdata"));
        CHECK_FALSE(pb::pack(broken, nothing, QStringLiteral("1.2.3")).ok);
        CHECK_FALSE(QFileInfo::exists(nothing));
    }
}
