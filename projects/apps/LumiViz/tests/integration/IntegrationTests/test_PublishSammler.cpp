/**
 * @file test_PublishSammler.cpp
 * @brief Publish, Stufe P-A: was ein Ding nennt — der Sammler
 *        (docs/core-services/Publish_Konzept.md §2a, §3; Entscheide P1 a, P3 a)
 *
 * Ohne Ton, ohne Fenster. Die eigenen Instrumente, Samples, Kits und Formen
 * liegen in Wegwerf-Ordnern; das Mitgelieferte liest der Test vom Arbeitsordner
 * aus — die Test-Exe aus dem Projekt-Root starten.
 */

#include "PaketBestand.hpp"

TEST_SUITE("Publish")
{
    TEST_CASE("Publish Sammler: die Art einer Datei")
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

    TEST_CASE("Publish Sammler: ein Loop — Eigenes, freie Orte, Mitgeliefertes, Fehlendes, jede Datei einmal")
    {
        const PublishApp app;
        const Bestand b;
        const pb::FoundItem fund = pb::collect(b.loopDatei);
        REQUIRE_MESSAGE(fund.ok, fund.errorText.toStdString());
        CHECK(fund.art == pb::Art::Loop);
        CHECK(fund.title == QStringLiteral("titan"));
        CHECK(fund.mainName.isEmpty());  // ein Loop kommt dorthin, wo der Empfaenger ihn ablegt

        QStringList gefunden;
        for (const pb::Dependency& z : fund.dependencies) gefunden << pb::artText(z.art) + QLatin1Char(':') + z.name;
        // nach Art, darin nach Name; bass dreimal genannt, kick viermal — je einmal da
        CHECK(gefunden == QStringList{QStringLiteral("lvinst:bass"), QStringLiteral("lvinst:pump_bass"),
                                      QStringLiteral("lvkit:mein"), QStringLiteral("lvcontour:herz"),
                                      QStringLiteral("sample:kick"), QStringLiteral("sample:kick_2"),
                                      QStringLiteral("sample:snare_hit")});

        const pb::Dependency* kick = fund.find(pb::Art::Sample, QStringLiteral("kick"));
        REQUIRE(kick != nullptr);
        CHECK(kick->origin == pb::Origin::Own);  // die eigene behaelt ihren Namen
        CHECK(kick->refs == QStringList{QStringLiteral("user:kick")});
        CHECK(kick->namedBy.contains(QStringLiteral("titan")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Bass")));
        CHECK(kick->namedBy.contains(QStringLiteral("Mein Kit")));

        const pb::Dependency* kick2 = fund.find(pb::Art::Sample, QStringLiteral("kick_2"));
        REQUIRE(kick2 != nullptr);
        CHECK(kick2->origin == pb::Origin::FreePlace);  // auf der Platte, gleicher Dateiname
        CHECK(QFileInfo(kick2->file) == QFileInfo(b.freiKick));

        const pb::Dependency* pump = fund.find(pb::Art::Instrument, QStringLiteral("pump_bass"));
        REQUIRE(pump != nullptr);
        CHECK(pump->origin == pb::Origin::FreePlace);
        CHECK(pump->namedBy == QStringList{QStringLiteral("titan")});

        // was das Instrument neben dem Loop nennt, kommt mit: das Sample von der Platte
        const pb::Dependency* snare = fund.find(pb::Art::Sample, QStringLiteral("snare_hit"));
        REQUIRE(snare != nullptr);
        CHECK(snare->namedBy == QStringList{QStringLiteral("Pump Bass")});
        CHECK(QFileInfo(snare->refs.value(0)) == QFileInfo(b.snareDatei));

        const pb::Dependency* herz = fund.find(pb::Art::Contour, QStringLiteral("herz"));
        REQUIRE(herz != nullptr);
        CHECK(herz->namedBy == QStringList{QStringLiteral("Mein Bass")});

        // Mitgeliefertes nur beim Namen; kit:snare spielt nicht (das Instrument spielt) und fehlt hier
        CHECK(fund.bundled == std::vector<pb::Ref>{{pb::Art::Contour, QStringLiteral("heart")},
                                                            {pb::Art::Sample, QStringLiteral("kit:hat_closed")},
                                                            {pb::Art::Sample, QStringLiteral("lib:clap_707")},
                                                            {pb::Art::Instrument, QStringLiteral("piano")}});

        REQUIRE(fund.missing.size() == 1);
        CHECK(fund.missing.front() == pb::MissingItem{pb::Art::Sample, QStringLiteral("user:gibt_es_nicht"),
                                                QStringLiteral("titan")});
    }

    TEST_CASE("Publish Sammler: ein Instrument — sein Name, was es nennt; als Pfad im eigenen Ordner zaehlt eigen")
    {
        const PublishApp app;
        const Bestand b;

        const pb::FoundItem pump = pb::collect(b.pumpDatei);
        REQUIRE(pump.ok);
        CHECK(pump.art == pb::Art::Instrument);
        CHECK(pump.title == QStringLiteral("Pump Bass"));
        CHECK(pump.mainName == QStringLiteral("pump_bass"));
        REQUIRE(pump.dependencies.size() == 1);
        CHECK(pump.dependencies.front().name == QStringLiteral("snare_hit"));
        CHECK(pump.bundled == std::vector<pb::Ref>{{pb::Art::Contour, QStringLiteral("heart")}});

        // das eigene Instrument, als Datei gewaehlt: es heisst weiter bass
        const pb::FoundItem bass = pb::collect(QDir(b.instrumente).filePath(QStringLiteral("bass.lvinst")));
        REQUIRE(bass.ok);
        CHECK(bass.mainName == QStringLiteral("bass"));
        REQUIRE(bass.dependencies.size() == 2);
        CHECK(bass.dependencies[0].art == pb::Art::Contour);
        CHECK(bass.dependencies[1].art == pb::Art::Sample);

        // ein eigenes Sample, als Pfad genannt, zaehlt als eigen und behaelt seinen Namen
        lp::Instrument perPfad;
        perPfad.titel = QStringLiteral("Per Pfad");
        perPfad.schichten = {sampleSchicht(QDir(b.samples).filePath(QStringLiteral("kick.wav")))};
        const QString datei = QDir(b.frei).filePath(QStringLiteral("per_pfad.lvinst"));
        REQUIRE(lp::speichereInstrument(perPfad, datei));
        const pb::FoundItem fund = pb::collect(datei);
        REQUIRE(fund.dependencies.size() == 1);
        CHECK(fund.dependencies.front().origin == pb::Origin::Own);
        CHECK(fund.dependencies.front().name == QStringLiteral("kick"));
    }

    TEST_CASE("Publish Sammler: ein Kit, eine Form, ein Sample; was sich nicht veroeffentlichen laesst")
    {
        const PublishApp app;
        const Bestand b;

        const pb::FoundItem kit = pb::collect(QDir(b.kits).filePath(QStringLiteral("mein.lvkit")));
        REQUIRE(kit.ok);
        CHECK(kit.title == QStringLiteral("Mein Kit"));
        CHECK(kit.mainName == QStringLiteral("mein"));
        QStringList namen;
        for (const pb::Dependency& z : kit.dependencies) namen << z.name;
        CHECK(namen == QStringList{QStringLiteral("bass"), QStringLiteral("herz"), QStringLiteral("kick")});

        const pb::FoundItem herz = pb::collect(QDir(b.konturen).filePath(QStringLiteral("herz.lvcontour")));
        REQUIRE(herz.ok);
        CHECK(herz.title == QStringLiteral("Herz"));
        CHECK(herz.dependencies.empty());

        const pb::FoundItem snare = pb::collect(b.snareDatei);
        REQUIRE(snare.ok);
        CHECK(snare.art == pb::Art::Sample);
        CHECK(snare.mainName == QStringLiteral("snare_hit"));

        const pb::FoundItem fehlt = pb::collect(QDir(b.frei).filePath(QStringLiteral("gibt_es_nicht.lvloop")));
        CHECK_FALSE(fehlt.ok);
        CHECK(fehlt.errorText.contains(QStringLiteral("not found")));

        const pb::FoundItem fremd = pb::collect(QDir(b.frei).filePath(QStringLiteral("notiz.txt")));
        CHECK_FALSE(fremd.ok);
        CHECK_FALSE(fremd.errorText.isEmpty());
    }
}
