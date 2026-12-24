/**
 * @file test_PublishSammler.cpp
 * @brief Publish, Stufe P-A: was ein Ding nennt — der Sammler
 *        (docs/core-services/Publish_Konzept.md §2a, §3; Entscheide P1 a, P3 a)
 *
 * Ohne Ton, ohne Fenster. Die eigenen Instrumente, Samples, Kits und Formen
 * liegen in Wegwerf-Ordnern; das Mitgelieferte liest der Test vom Arbeitsordner
 * aus — die Test-Exe aus dem Projekt-Root starten.
 */

#include "PackageInventory.hpp"

TEST_SUITE("Publish")
{
    TEST_CASE("Publish collector: the kind of a file")
    {
        CHECK(pb::kindOfFile(QStringLiteral("a/b.lvinst")) == pb::Art::Instrument);
        CHECK(pb::kindOfFile(QStringLiteral("a/b.LVKIT")) == pb::Art::Kit);
        CHECK(pb::kindOfFile(QStringLiteral("b.lvloop")) == pb::Art::Loop);
        CHECK(pb::kindOfFile(QStringLiteral("b.lvcontour")) == pb::Art::Contour);
        CHECK(pb::kindOfFile(QStringLiteral("b.flac")) == pb::Art::Sample);
        CHECK(pb::kindOfFile(QStringLiteral("b.wav")) == pb::Art::Sample);
        CHECK_FALSE(pb::kindOfFile(QStringLiteral("b.lvfx")).has_value());  // Stufe P-B
        CHECK_FALSE(pb::kindOfFile(QStringLiteral("b.txt")).has_value());
        CHECK(pb::artText(pb::Art::Instrument) == QStringLiteral("lvinst"));
        CHECK(pb::artText(pb::Art::Sample) == QStringLiteral("sample"));
    }

    TEST_CASE("Publish collector: a loop — own; free places; bundled; missing; every file once")
    {
        const PublishApp app;
        const Inventory b;
        const pb::FoundItem foundItem = pb::collect(b.loopFile);
        REQUIRE_MESSAGE(foundItem.ok, foundItem.errorText.toStdString());
        CHECK(foundItem.art == pb::Art::Loop);
        CHECK(foundItem.title == QStringLiteral("titan"));
        CHECK(foundItem.mainName.isEmpty());  // ein Loop kommt dorthin, wo der Empfaenger ihn ablegt

        QStringList found;
        for (const pb::Dependency& z : foundItem.dependencies) found << pb::artText(z.art) + QLatin1Char(':') + z.name;
        // nach Art, darin nach Name; bass dreimal genannt, kick viermal — je einmal da
        CHECK(found == QStringList{QStringLiteral("lvinst:bass"), QStringLiteral("lvinst:pump_bass"),
                                      QStringLiteral("lvkit:mein"), QStringLiteral("lvcontour:herz"),
                                      QStringLiteral("sample:kick"), QStringLiteral("sample:kick_2"),
                                      QStringLiteral("sample:snare_hit")});

        const pb::Dependency* kick = foundItem.find(pb::Art::Sample, QStringLiteral("kick"));
        REQUIRE(kick != nullptr);
        CHECK(kick->origin == pb::Origin::Own);  // die eigene behaelt ihren Namen
        CHECK(kick->refs == QStringList{QStringLiteral("user:kick")});
        CHECK(kick->namedBy.contains(QStringLiteral("titan")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Bass")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Kit")));

        const pb::Dependency* kick2 = foundItem.find(pb::Art::Sample, QStringLiteral("kick_2"));
        REQUIRE(kick2 != nullptr);
        CHECK(kick2->origin == pb::Origin::FreePlace);  // auf der Platte, gleicher Dateiname
        CHECK(QFileInfo(kick2->file) == QFileInfo(b.freeKick));

        const pb::Dependency* pump = foundItem.find(pb::Art::Instrument, QStringLiteral("pump_bass"));
        REQUIRE(pump != nullptr);
        CHECK(pump->origin == pb::Origin::FreePlace);
        CHECK(pump->namedBy == QStringList{QStringLiteral("titan")});

        // was das Instrument neben dem Loop nennt, kommt mit: das Sample von der Platte
        const pb::Dependency* snare = foundItem.find(pb::Art::Sample, QStringLiteral("snare_hit"));
        REQUIRE(snare != nullptr);
        CHECK(snare->namedBy == QStringList{QStringLiteral("Pump Bass")});
        CHECK(QFileInfo(snare->refs.value(0)) == QFileInfo(b.snareFile));

        const pb::Dependency* heart = foundItem.find(pb::Art::Contour, QStringLiteral("herz"));
        REQUIRE(heart != nullptr);
        CHECK(heart->namedBy == QStringList{QStringLiteral("Mein Bass")});

        // Mitgeliefertes nur beim Namen; kit:snare spielt nicht (das Instrument spielt) und fehlt hier
        CHECK(foundItem.bundled == std::vector<pb::Ref>{{pb::Art::Contour, QStringLiteral("heart")},
                                                            {pb::Art::Sample, QStringLiteral("kit:hat_closed")},
                                                            {pb::Art::Sample, QStringLiteral("lib:clap_707")},
                                                            {pb::Art::Instrument, QStringLiteral("piano")}});

        REQUIRE(foundItem.missing.size() == 1);
        CHECK(foundItem.missing.front() == pb::MissingItem{pb::Art::Sample, QStringLiteral("user:gibt_es_nicht"),
                                                QStringLiteral("titan")});
    }

    TEST_CASE("Publish collector: an instrument — its name; what it names; as a path in the own folder it counts as own")
    {
        const PublishApp app;
        const Inventory b;

        const pb::FoundItem pump = pb::collect(b.pumpFile);
        REQUIRE(pump.ok);
        CHECK(pump.art == pb::Art::Instrument);
        CHECK(pump.title == QStringLiteral("Pump Bass"));
        CHECK(pump.mainName == QStringLiteral("pump_bass"));
        REQUIRE(pump.dependencies.size() == 1);
        CHECK(pump.dependencies.front().name == QStringLiteral("snare_hit"));
        CHECK(pump.bundled == std::vector<pb::Ref>{{pb::Art::Contour, QStringLiteral("heart")}});

        // das eigene Instrument, als Datei gewaehlt: es heisst weiter bass
        const pb::FoundItem bass = pb::collect(QDir(b.instruments).filePath(QStringLiteral("bass.lvinst")));
        REQUIRE(bass.ok);
        CHECK(bass.mainName == QStringLiteral("bass"));
        REQUIRE(bass.dependencies.size() == 2);
        CHECK(bass.dependencies[0].art == pb::Art::Contour);
        CHECK(bass.dependencies[1].art == pb::Art::Sample);

        // ein eigenes Sample, als Pfad genannt, zaehlt als eigen und behaelt seinen Namen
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
        CHECK(snare.art == pb::Art::Sample);
        CHECK(snare.mainName == QStringLiteral("snare_hit"));

        const pb::FoundItem missing = pb::collect(QDir(b.free).filePath(QStringLiteral("gibt_es_nicht.lvloop")));
        CHECK_FALSE(missing.ok);
        CHECK(missing.errorText.contains(QStringLiteral("not found")));

        const pb::FoundItem foreign = pb::collect(QDir(b.free).filePath(QStringLiteral("notiz.txt")));
        CHECK_FALSE(foreign.ok);
        CHECK_FALSE(foreign.errorText.isEmpty());
    }
}
