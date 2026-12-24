/**
 ****************************************************************************************
 * @file   test_PublishExchange.cpp
 * @brief  Publish and data backup, loop stage 33e: patterns, clips and lanes as
 *         files (`.lvpattern`, `.lvclip`, `.lvtrack`; decision PE1-1 a, S167)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The inventory from `PackageInventory.hpp` (own things, files in a free place, bundled ones);
 * the folders `patterns` and `tracks` of sender and receiver in throwaway folders
 * (`setExchangeBaseForTests`).
 ****************************************************************************************
 */

#include "PackageInventory.hpp"

#include "loop/Exchange.hpp"
#include "package/Import.hpp"
#include "package/Packing.hpp"

#include <optional>

namespace
{

/// The folder `patterns`/`tracks` below `basis` as long as it lives.
struct ExchangeBase
{
    explicit ExchangeBase(const QString& basis) { lp::setExchangeBaseForTests(basis); }
    ~ExchangeBase() { lp::setExchangeBaseForTests({}); }
};

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish exchange 33e: the kinds — extension; text; area")
    {
        CHECK(pb::kindOfFile(QStringLiteral("a.lvpattern")) == pb::Kind::Pattern);
        CHECK(pb::kindOfFile(QStringLiteral("a.LVCLIP")) == pb::Kind::Clip);
        CHECK(pb::kindOfFile(QStringLiteral("a.lvtrack")) == pb::Kind::Lane);
        CHECK(pb::kindText(pb::Kind::Pattern) == QStringLiteral("lvpattern"));
        CHECK(pb::kindFromText(QStringLiteral("lvtrack")) == pb::Kind::Lane);
        CHECK(pb::exchangeKind(pb::Kind::Clip) == lp::ExchangeKind::Clip);
        CHECK_FALSE(pb::exchangeKind(pb::Kind::Loop).has_value());
        CHECK(pb::areaFolder(pb::Kind::Pattern) == QStringLiteral("patterns"));
        CHECK(pb::areaFolder(pb::Kind::Clip) == QStringLiteral("tracks"));
        CHECK(pb::areaId(pb::Kind::Lane) == QStringLiteral("tracks"));
    }

    TEST_CASE("Publish exchange 33e: an own pattern — collected; packed; at the receiver in patterns")
    {
        const PublishApp app;
        const Inventory b;
        const QString sender = QDir(b.tmp.path()).filePath(QStringLiteral("absender"));
        std::optional<ExchangeBase> basis(std::in_place, sender);

        // the drum pattern D of the inventory as a .lvpattern of its own
        lp::Loop loop;
        REQUIRE(lp::loadLoop(b.loopFile, loop));
        const QString file = QDir(lp::ownExchangeFolder(lp::ExchangeKind::Pattern)).filePath(QStringLiteral("drums.lvpattern"));
        REQUIRE(QDir().mkpath(QFileInfo(file).absolutePath()));
        REQUIRE(lp::saveExchange(lp::ExchangeKind::Pattern, *lp::patternFile(loop, QStringLiteral("D")), file));

        const pb::FoundItem foundItem = pb::collect(file);
        REQUIRE_MESSAGE(foundItem.ok, foundItem.errorText.toStdString());
        CHECK(foundItem.kind == pb::Kind::Pattern);
        CHECK(foundItem.mainName == QStringLiteral("drums"));
        // it names what D names: the kit mein (and in it bass with kick and herz), pump_bass with
        // snare_hit, the kick on the disk, the own kick
        CHECK(foundItem.find(pb::Kind::Kit, QStringLiteral("mein")) != nullptr);
        CHECK(foundItem.find(pb::Kind::Instrument, QStringLiteral("pump_bass")) != nullptr);
        CHECK(foundItem.find(pb::Kind::Sample, QStringLiteral("snare_hit")) != nullptr);
        REQUIRE(foundItem.missing.size() == 1);
        CHECK(foundItem.missing.front().ref == QStringLiteral("user:gibt_es_nicht"));

        const QString package = QDir(b.tmp.path()).filePath(pb::packageName(foundItem));
        CHECK(QFileInfo(package).fileName() == QStringLiteral("drums.lvpattern.lvdata"));
        REQUIRE(pb::pack(foundItem, package, QStringLiteral("1.2.3")).ok);

        // the receiver: own folders, an own patterns
        const Receiver e(b.tmp.path());
        basis.reset();
        const ExchangeBase atReceiver(QDir(b.tmp.path()).filePath(QStringLiteral("empfaenger")));
        const pb::PackageContent content = pb::openPackage(package);
        REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
        CHECK(content.kind == pb::Kind::Pattern);
        CHECK_FALSE(content.needsTarget());
        const pb::PackageResult result = pb::importPackage(package, {});
        REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
        const QString target = QDir(lp::ownExchangeFolder(lp::ExchangeKind::Pattern)).filePath(QStringLiteral("drums.lvpattern"));
        CHECK(QFileInfo(result.mainFile) == QFileInfo(target));

        // the pattern now names only the receiver's own things
        lp::Loop part;
        REQUIRE(lp::loadExchange(target, lp::ExchangeKind::Pattern, part));
        const lp::Pattern& d = part.pattern.at(0);
        CHECK(d.kit == QStringLiteral("user:mein"));
        CHECK(d.lanes.at(1).instrument == QStringLiteral("user:pump_bass"));
        CHECK(d.lanes.at(4).sound == QStringLiteral("user:kick_2"));
        lp::Instrument pump;
        REQUIRE(lp::fetchInstrument(QStringLiteral("user:pump_bass"), pump));
        CHECK(pump.layers.at(0).sample == QStringLiteral("user:snare_hit"));
    }
}
