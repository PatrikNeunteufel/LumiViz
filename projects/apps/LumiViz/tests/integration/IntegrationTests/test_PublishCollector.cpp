/**
 * @file test_PublishCollector.cpp
 * @brief Publish, stage P-A: what a thing refers to — the collector
 *        (docs/core-services/Publish_Konzept.md §2a, §3; decisions P1 a, P3 a)
 *
 * Without sound, without a window. The own instruments, samples, kits and shapes
 * lie in throwaway folders; the test reads the bundled things from the working
 * folder — start the test exe from the project root.
 */

#include "PackageInventory.hpp"

TEST_SUITE("Publish")
{
    TEST_CASE("Publish collector: the kind of a file")
    {
        CHECK(pb::kindOfFile(QStringLiteral("a/b.lvinst")) == pb::Kind::Instrument);
        CHECK(pb::kindOfFile(QStringLiteral("a/b.LVKIT")) == pb::Kind::Kit);
        CHECK(pb::kindOfFile(QStringLiteral("b.lvloop")) == pb::Kind::Loop);
        CHECK(pb::kindOfFile(QStringLiteral("b.lvcontour")) == pb::Kind::Contour);
        CHECK(pb::kindOfFile(QStringLiteral("b.flac")) == pb::Kind::Sample);
        CHECK(pb::kindOfFile(QStringLiteral("b.wav")) == pb::Kind::Sample);
        CHECK_FALSE(pb::kindOfFile(QStringLiteral("b.lvfx")).has_value());  // stage P-B
        CHECK_FALSE(pb::kindOfFile(QStringLiteral("b.txt")).has_value());
        CHECK(pb::kindText(pb::Kind::Instrument) == QStringLiteral("lvinst"));
        CHECK(pb::kindText(pb::Kind::Sample) == QStringLiteral("sample"));
    }

    TEST_CASE("Publish collector: a loop — own; free places; bundled; missing; every file once")
    {
        const PublishApp app;
        const Inventory b;
        const pb::FoundItem foundItem = pb::collect(b.loopFile);
        REQUIRE_MESSAGE(foundItem.ok, foundItem.errorText.toStdString());
        CHECK(foundItem.kind == pb::Kind::Loop);
        CHECK(foundItem.title == QStringLiteral("titan"));
        CHECK(foundItem.mainName.isEmpty());  // a loop goes where the receiver stores it

        QStringList found;
        for (const pb::Dependency& z : foundItem.dependencies) found << pb::kindText(z.kind) + QLatin1Char(':') + z.name;
        // by kind, within it by name; bass named three times, kick four times — each there once
        CHECK(found == QStringList{QStringLiteral("lvinst:bass"), QStringLiteral("lvinst:pump_bass"),
                                      QStringLiteral("lvkit:mein"), QStringLiteral("lvcontour:herz"),
                                      QStringLiteral("sample:kick"), QStringLiteral("sample:kick_2"),
                                      QStringLiteral("sample:snare_hit")});

        const pb::Dependency* kick = foundItem.find(pb::Kind::Sample, QStringLiteral("kick"));
        REQUIRE(kick != nullptr);
        CHECK(kick->origin == pb::Origin::Own);  // the own one keeps its name
        CHECK(kick->refs == QStringList{QStringLiteral("user:kick")});
        CHECK(kick->namedBy.contains(QStringLiteral("titan")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Bass")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Kit")));

        const pb::Dependency* kick2 = foundItem.find(pb::Kind::Sample, QStringLiteral("kick_2"));
        REQUIRE(kick2 != nullptr);
        CHECK(kick2->origin == pb::Origin::FreePlace);  // on the disk, same file name
        CHECK(QFileInfo(kick2->file) == QFileInfo(b.freeKick));

        const pb::Dependency* pump = foundItem.find(pb::Kind::Instrument, QStringLiteral("pump_bass"));
        REQUIRE(pump != nullptr);
        CHECK(pump->origin == pb::Origin::FreePlace);
        CHECK(pump->namedBy == QStringList{QStringLiteral("titan")});

        // what the instrument next to the loop names comes along: the sample from the disk
        const pb::Dependency* snare = foundItem.find(pb::Kind::Sample, QStringLiteral("snare_hit"));
        REQUIRE(snare != nullptr);
        CHECK(snare->namedBy == QStringList{QStringLiteral("Pump Bass")});
        CHECK(QFileInfo(snare->refs.value(0)) == QFileInfo(b.snareFile));

        const pb::Dependency* heart = foundItem.find(pb::Kind::Contour, QStringLiteral("herz"));
        REQUIRE(heart != nullptr);
        CHECK(heart->namedBy == QStringList{QStringLiteral("Mein Bass")});

        // bundled things by name only; kit:snare does not play (the instrument plays) and is missing here
        CHECK(foundItem.bundled == std::vector<pb::Ref>{{pb::Kind::Contour, QStringLiteral("heart")},
                                                            {pb::Kind::Sample, QStringLiteral("kit:hat_closed")},
                                                            {pb::Kind::Sample, QStringLiteral("lib:clap_707")},
                                                            {pb::Kind::Instrument, QStringLiteral("piano")}});

        REQUIRE(foundItem.missing.size() == 1);
        CHECK(foundItem.missing.front() == pb::MissingItem{pb::Kind::Sample, QStringLiteral("user:gibt_es_nicht"),
                                                QStringLiteral("titan")});
    }

    TEST_CASE("Publish collector: an instrument — its name; what it names; as a path in the own folder it counts as own")
    {
        const PublishApp app;
        const Inventory b;

        const pb::FoundItem pump = pb::collect(b.pumpFile);
        REQUIRE(pump.ok);
        CHECK(pump.kind == pb::Kind::Instrument);
        CHECK(pump.title == QStringLiteral("Pump Bass"));
        CHECK(pump.mainName == QStringLiteral("pump_bass"));
        REQUIRE(pump.dependencies.size() == 1);
        CHECK(pump.dependencies.front().name == QStringLiteral("snare_hit"));
        CHECK(pump.bundled == std::vector<pb::Ref>{{pb::Kind::Contour, QStringLiteral("heart")}});

        // the own instrument, selected as a file: it is still called bass
        const pb::FoundItem bass = pb::collect(QDir(b.instruments).filePath(QStringLiteral("bass.lvinst")));
        REQUIRE(bass.ok);
        CHECK(bass.mainName == QStringLiteral("bass"));
        REQUIRE(bass.dependencies.size() == 2);
        CHECK(bass.dependencies[0].kind == pb::Kind::Contour);
        CHECK(bass.dependencies[1].kind == pb::Kind::Sample);

        // an own sample, named as a path, counts as own and keeps its name
        lp::Instrument byPath;
        byPath.title = QStringLiteral("Per Pfad");
        byPath.layers = {sampleLayer(QDir(b.samples).filePath(QStringLiteral("kick.wav")))};
        const QString file = QDir(b.free).filePath(QStringLiteral("per_pfad.lvinst"));
        REQUIRE(lp::saveInstrument(byPath, file));
        const pb::FoundItem foundItem = pb::collect(file);
        REQUIRE(foundItem.dependencies.size() == 1);
        CHECK(foundItem.dependencies.front().origin == pb::Origin::Own);
        CHECK(foundItem.dependencies.front().name == QStringLiteral("kick"));
    }

    TEST_CASE("Publish collector: a kit; a shape; a sample; what cannot be published")
    {
        const PublishApp app;
        const Inventory b;

        const pb::FoundItem kit = pb::collect(QDir(b.kits).filePath(QStringLiteral("mein.lvkit")));
        REQUIRE(kit.ok);
        CHECK(kit.title == QStringLiteral("Mein Kit"));
        CHECK(kit.mainName == QStringLiteral("mein"));
        QStringList names;
        for (const pb::Dependency& z : kit.dependencies) names << z.name;
        CHECK(names == QStringList{QStringLiteral("bass"), QStringLiteral("herz"), QStringLiteral("kick")});

        const pb::FoundItem heart = pb::collect(QDir(b.contours).filePath(QStringLiteral("herz.lvcontour")));
        REQUIRE(heart.ok);
        CHECK(heart.title == QStringLiteral("Herz"));
        CHECK(heart.dependencies.empty());

        const pb::FoundItem snare = pb::collect(b.snareFile);
        REQUIRE(snare.ok);
        CHECK(snare.kind == pb::Kind::Sample);
        CHECK(snare.mainName == QStringLiteral("snare_hit"));

        const pb::FoundItem missing = pb::collect(QDir(b.free).filePath(QStringLiteral("gibt_es_nicht.lvloop")));
        CHECK_FALSE(missing.ok);
        CHECK(missing.errorText.contains(QStringLiteral("not found")));

        const pb::FoundItem foreign = pb::collect(QDir(b.free).filePath(QStringLiteral("notiz.txt")));
        CHECK_FALSE(foreign.ok);
        CHECK_FALSE(foreign.errorText.isEmpty());
    }
}
