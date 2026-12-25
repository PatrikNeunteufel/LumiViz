/**
 * @file test_PublishImport.cpp
 * @brief Publish, stage P-A: viewing and importing a package
 *        (docs/core-services/Publish_Konzept.md §3; decisions P3 a, P5 a, P6 a)
 *
 * Without sound, without a window. The sender is the inventory from `PackageInventory.hpp`;
 * the receiver has its own folders in the same throwaway folder.
 */

#include "PackageInventory.hpp"

#include "core/DataBackup.hpp"
#include "core/ZipArchive.hpp"
#include "package/Import.hpp"
#include "package/Packing.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <functional>

namespace
{

namespace ds = lumi::core::databackup;

QByteArray readBytes(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<fehlt>");
}

const pb::PackageFile* findFile(const pb::PackageContent& content, const QString& filePath)
{
    for (const pb::PackageFile& d : content.files)
        if (d.filePath == filePath) return &d;
    return nullptr;
}

/// Change the manifest of a package and write the package again.
void changeManifest(const QString& package, const std::function<void(QJsonObject&)>& change)
{
    std::vector<lumi::core::ZipEntry> entries;
    REQUIRE(lumi::core::readZip(package, entries));
    for (auto& e : entries)
    {
        if (e.name != QStringLiteral("manifest.json")) continue;
        QJsonObject m = QJsonDocument::fromJson(e.data).object();
        change(m);
        e.data = QJsonDocument(m).toJson();
    }
    REQUIRE(lumi::core::writeZip(package, entries));
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish Import: a loop into an empty user folder — everything arrives and sounds as it should")
    {
        const PublishApp app;
        const Inventory b;
        const QString package = packTitan(b);
        CHECK(pb::isPackage(package));
        const Receiver e(b.tmp.path());

        const pb::PackageContent content = pb::openPackage(package);
        REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
        CHECK(content.kind == pb::Kind::Loop);
        CHECK(content.needsTarget());
        CHECK(content.fileName() == QStringLiteral("titan.lvloop"));
        CHECK(content.appVersion == QStringLiteral("1.2.3"));
        CHECK(content.files.size() == 7);
        CHECK(content.taken() == 0);
        CHECK(content.bundled.size() == 4);
        CHECK(content.bundledMissingHere.empty());
        REQUIRE(content.missing.size() == 1);
        CHECK(content.missing.front().ref == QStringLiteral("user:gibt_es_nicht"));
        const pb::PackageFile* pump = findFile(content, QStringLiteral("data/instruments/pump_bass.lvinst"));
        REQUIRE(pump != nullptr);
        CHECK_FALSE(pump->ownAtSender);
        CHECK(pump->namedBy == QStringList{QStringLiteral("titan")});

        // without a storage place for the loop nothing works
        const pb::PackageResult withoutTarget = pb::importPackage(package, {});
        CHECK_FALSE(withoutTarget.ok);
        CHECK(QDir(e.instruments).isEmpty());

        const QString loopTarget = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        const pb::PackageResult result = pb::importPackage(package, {{}, loopTarget});
        REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
        CHECK(result.fresh == 7);
        CHECK(result.renamed + result.replaced + result.same + result.ownTaken == 0);
        CHECK(result.mainFile == loopTarget);

        // the loop now names only the receiver's own things — and they exist
        lp::Loop loop;
        REQUIRE(lp::loadLoop(loopTarget, loop));
        CHECK(loop.pattern.at(0).kit == QStringLiteral("user:mein"));
        CHECK(loop.pattern.at(0).lanes.at(1).instrument == QStringLiteral("user:pump_bass"));
        CHECK(loop.pattern.at(2).instrument == QStringLiteral("user:bass"));
        lp::Instrument pumpInstrument;
        REQUIRE(lp::fetchInstrument(QStringLiteral("user:pump_bass"), pumpInstrument));
        CHECK(pumpInstrument.layers.at(0).sample == QStringLiteral("user:snare_hit"));
        CHECK(readBytes(lp::sampleFile(QStringLiteral("user:snare_hit"))) == "snare");
        CHECK(readBytes(lp::sampleFile(QStringLiteral("user:kick_2"))) == "ein anderer kick");
        lp::DrumKit kit;
        REQUIRE(lp::fetchKit(QStringLiteral("user:mein"), kit));
        CHECK(kit.sounds.at(1).instrument == QStringLiteral("user:bass"));
        lumi::shape::Drawing heart;
        CHECK(lumi::shape::getDrawing(QStringLiteral("user:herz"), heart));

        // a second import: everything is the same, nothing is written
        const pb::PackageContent again = pb::openPackage(package);
        REQUIRE(again.ok);
        CHECK(again.taken() == 0);
        const pb::PackageResult second = pb::importPackage(package, {{}, loopTarget});
        REQUIRE(second.ok);
        CHECK(second.same == 7);
        CHECK(second.renamed == 0);
    }

    TEST_CASE("Publish Import: same names — Keep both renames and rewrites the references; Use mine and Replace mine (P6 a)")
    {
        const PublishApp app;
        const Inventory b;
        const QString package = packTitan(b);
        const Receiver e(b.tmp.path());
        // at the receiver: another bass, the same kick, another snare_hit with a different extension
        lp::Instrument theirs;
        theirs.title = QStringLiteral("Empfaenger Bass");
        REQUIRE(lp::saveInstrument(theirs, QDir(e.instruments).filePath(QStringLiteral("bass.lvinst"))));
        place(QDir(e.samples).filePath(QStringLiteral("kick.wav")), "eigener kick");
        place(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac")), "andere snare");

        const pb::PackageContent content = pb::openPackage(package);
        REQUIRE(content.ok);
        CHECK(content.taken() == 2);
        CHECK(findFile(content, QStringLiteral("data/samples/kick.wav"))->state == ds::State::Same);
        const pb::PackageFile* snare = findFile(content, QStringLiteral("data/samples/snare_hit.wav"));
        REQUIRE(snare != nullptr);
        CHECK(snare->state == ds::State::NameTaken);
        CHECK(QFileInfo(snare->ownFile).fileName() == QStringLiteral("snare_hit.flac"));

        const QString loopTarget = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        SUBCASE("Keep both (default): bass_2 and snare_hit_2 and the package names them")
        {
            const pb::PackageResult result = pb::importPackage(package, {{}, loopTarget});
            REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
            CHECK(result.renamed == 2);
            CHECK(result.same == 1);
            CHECK(result.fresh == 4);
            CHECK(result.renamings.contains(QStringLiteral("bass → bass_2")));

            lp::Instrument own;
            REQUIRE(lp::fetchInstrument(QStringLiteral("user:bass"), own));
            CHECK(own.title == QStringLiteral("Empfaenger Bass"));  // the own one stays
            lp::Instrument broughtAlong;
            REQUIRE(lp::fetchInstrument(QStringLiteral("user:bass_2"), broughtAlong));
            CHECK(broughtAlong.title == QStringLiteral("Mein Bass"));
            CHECK(broughtAlong.layers.at(0).sample == QStringLiteral("user:kick"));  // same: the own one

            lp::Loop loop;
            REQUIRE(lp::loadLoop(loopTarget, loop));
            CHECK(loop.pattern.at(2).instrument == QStringLiteral("user:bass_2"));
            lp::DrumKit kit;
            REQUIRE(lp::fetchKit(QStringLiteral("user:mein"), kit));
            CHECK(kit.sounds.at(1).instrument == QStringLiteral("user:bass_2"));
            lp::Instrument pump;
            REQUIRE(lp::fetchInstrument(QStringLiteral("user:pump_bass"), pump));
            CHECK(pump.layers.at(0).sample == QStringLiteral("user:snare_hit_2"));
            CHECK(readBytes(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac"))) == "andere snare");
            CHECK(readBytes(lp::sampleFile(QStringLiteral("user:snare_hit_2"))) == "snare");
        }
        SUBCASE("Use mine for bass; Replace mine for snare_hit")
        {
            pb::PackageSelection choice{{}, loopTarget};
            choice.perFile[QStringLiteral("data/instruments/bass.lvinst")] = ds::Choice::Mine;
            choice.perFile[QStringLiteral("data/samples/snare_hit.wav")] = ds::Choice::Imported;
            const pb::PackageResult result = pb::importPackage(package, choice);
            REQUIRE(result.ok);
            CHECK(result.ownTaken == 1);
            CHECK(result.replaced == 1);
            CHECK(result.renamed == 0);

            lp::Loop loop;
            REQUIRE(lp::loadLoop(loopTarget, loop));
            CHECK(loop.pattern.at(2).instrument == QStringLiteral("user:bass"));
            lp::Instrument own;
            REQUIRE(lp::fetchInstrument(QStringLiteral("user:bass"), own));
            CHECK(own.title == QStringLiteral("Empfaenger Bass"));
            CHECK_FALSE(QFileInfo::exists(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac"))));
            CHECK(readBytes(lp::sampleFile(QStringLiteral("user:snare_hit"))) == "snare");
        }
    }

    TEST_CASE("Publish Import: rejected — a data backup; a corrupted path; bundled content that is missing here")
    {
        const PublishApp app;
        const Inventory b;
        const QString package = packTitan(b);
        const Receiver e(b.tmp.path());

        // a data backup (version 1) is not a package
        const QString backup = QDir(b.tmp.path()).filePath(QStringLiteral("sicherung.lvdata"));
        REQUIRE(ds::exportData(QDir(b.tmp.path()).filePath(QStringLiteral("user")), {{QStringLiteral("samples")}, false},
                               {}, backup, QStringLiteral("1.2.3"))
                    .ok);
        CHECK_FALSE(pb::isPackage(backup));
        const pb::PackageContent none = pb::openPackage(backup);
        CHECK_FALSE(none.ok);
        CHECK(none.errorText.contains(QStringLiteral("backup")));

        SUBCASE("a path that leads outside")
        {
            changeManifest(package, [](QJsonObject& m) {
                QJsonObject p = m.value(QStringLiteral("package")).toObject();
                QJsonArray files = p.value(QStringLiteral("files")).toArray();
                QJsonObject first = files.at(0).toObject();
                first.insert(QStringLiteral("path"), QStringLiteral("data/instruments/../../raus.lvinst"));
                files.replace(0, first);
                p.insert(QStringLiteral("files"), files);
                m.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent content = pb::openPackage(package);
            CHECK_FALSE(content.ok);
            CHECK(content.errorText.contains(QStringLiteral("damaged")));
            CHECK_FALSE(pb::importPackage(package, {{}, QDir(e.loops).filePath(QStringLiteral("t.lvloop"))}).ok);
            CHECK(QDir(e.instruments).isEmpty());
        }
        SUBCASE("a newer version")
        {
            changeManifest(package, [](QJsonObject& m) { m.insert(QStringLiteral("version"), 3); });
            const pb::PackageContent content = pb::openPackage(package);
            CHECK_FALSE(content.ok);
            CHECK(content.errorText.contains(QStringLiteral("newer")));
        }
        SUBCASE("bundled content that does not exist here is named")
        {
            changeManifest(package, [](QJsonObject& m) {
                QJsonObject p = m.value(QStringLiteral("package")).toObject();
                QJsonArray with = p.value(QStringLiteral("bundled")).toArray();
                with.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("sample")},
                                       {QStringLiteral("reference"), QStringLiteral("lib:gibt_es_hier_nicht")}});
                with.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("lvinst")},
                                       {QStringLiteral("reference"), QStringLiteral("gibt_es_hier_nicht")}});
                p.insert(QStringLiteral("bundled"), with);
                m.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent content = pb::openPackage(package);
            REQUIRE(content.ok);
            CHECK(content.bundledMissingHere ==
                  std::vector<pb::Ref>{{pb::Kind::Sample, QStringLiteral("lib:gibt_es_hier_nicht")},
                                           {pb::Kind::Instrument, QStringLiteral("gibt_es_hier_nicht")}});
        }
    }
}
