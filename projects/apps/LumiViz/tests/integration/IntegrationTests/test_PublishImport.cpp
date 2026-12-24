/**
 * @file test_PublishImport.cpp
 * @brief Publish, Stufe P-A: ein Paket ansehen und einlesen
 *        (docs/core-services/Publish_Konzept.md §3; Entscheide P3 a, P5 a, P6 a)
 *
 * Ohne Ton, ohne Fenster. Der Absender ist der Bestand aus `PaketBestand.hpp`;
 * der Empfaenger hat eigene Ordner im selben Wegwerf-Ordner.
 */

#include "PaketBestand.hpp"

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

QByteArray liesBytes(const QString& pfad)
{
    QFile datei(pfad);
    return datei.open(QIODevice::ReadOnly) ? datei.readAll() : QByteArray("<fehlt>");
}

const pb::PackageFile* findeDatei(const pb::PackageContent& inhalt, const QString& pfad)
{
    for (const pb::PackageFile& d : inhalt.files)
        if (d.filePath == pfad) return &d;
    return nullptr;
}

/// Das Manifest eines Pakets aendern und das Paket neu schreiben.
void aendereManifest(const QString& paket, const std::function<void(QJsonObject&)>& aendere)
{
    std::vector<lumi::core::ZipEntry> eintraege;
    REQUIRE(lumi::core::readZip(paket, eintraege));
    for (auto& e : eintraege)
    {
        if (e.name != QStringLiteral("manifest.json")) continue;
        QJsonObject m = QJsonDocument::fromJson(e.data).object();
        aendere(m);
        e.data = QJsonDocument(m).toJson();
    }
    REQUIRE(lumi::core::writeZip(paket, eintraege));
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish Import: ein Loop in einen leeren Benutzerordner — alles kommt an und klingt, wie es soll")
    {
        const PublishApp app;
        const Bestand b;
        const QString paket = packeTitan(b);
        CHECK(pb::isPackage(paket));
        const Empfaenger e(b.tmp.path());

        const pb::PackageContent inhalt = pb::openPackage(paket);
        REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
        CHECK(inhalt.art == pb::Art::Loop);
        CHECK(inhalt.needsTarget());
        CHECK(inhalt.fileName() == QStringLiteral("titan.lvloop"));
        CHECK(inhalt.appVersion == QStringLiteral("1.2.3"));
        CHECK(inhalt.files.size() == 7);
        CHECK(inhalt.taken() == 0);
        CHECK(inhalt.bundled.size() == 4);
        CHECK(inhalt.bundledMissingHere.empty());
        REQUIRE(inhalt.missing.size() == 1);
        CHECK(inhalt.missing.front().ref == QStringLiteral("user:gibt_es_nicht"));
        const pb::PackageFile* pump = findeDatei(inhalt, QStringLiteral("data/instruments/pump_bass.lvinst"));
        REQUIRE(pump != nullptr);
        CHECK_FALSE(pump->ownAtSender);
        CHECK(pump->namedBy == QStringList{QStringLiteral("titan")});

        // ohne Ablageort fuer den Loop geht nichts
        const pb::PackageResult ohneZiel = pb::importPackage(paket, {});
        CHECK_FALSE(ohneZiel.ok);
        CHECK(QDir(e.instrumente).isEmpty());

        const QString loopZiel = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        const pb::PackageResult ergebnis = pb::importPackage(paket, {{}, loopZiel});
        REQUIRE_MESSAGE(ergebnis.ok, ergebnis.errorText.toStdString());
        CHECK(ergebnis.fresh == 7);
        CHECK(ergebnis.renamed + ergebnis.replaced + ergebnis.same + ergebnis.ownTaken == 0);
        CHECK(ergebnis.mainFile == loopZiel);

        // der Loop nennt nur noch eigene Dinge des Empfaengers — und die gibt es
        lp::Loop loop;
        REQUIRE(lp::ladeLoop(loopZiel, loop));
        CHECK(loop.muster.at(0).kit == QStringLiteral("user:mein"));
        CHECK(loop.muster.at(0).spuren.at(1).instrument == QStringLiteral("user:pump_bass"));
        CHECK(loop.muster.at(2).instrument == QStringLiteral("user:bass"));
        lp::Instrument pumpInstrument;
        REQUIRE(lp::holeInstrument(QStringLiteral("user:pump_bass"), pumpInstrument));
        CHECK(pumpInstrument.schichten.at(0).sample == QStringLiteral("user:snare_hit"));
        CHECK(liesBytes(lp::sampleDatei(QStringLiteral("user:snare_hit"))) == "snare");
        CHECK(liesBytes(lp::sampleDatei(QStringLiteral("user:kick_2"))) == "ein anderer kick");
        lp::DrumKit kit;
        REQUIRE(lp::holeKit(QStringLiteral("user:mein"), kit));
        CHECK(kit.klaenge.at(1).instrument == QStringLiteral("user:bass"));
        lumi::shape::Drawing herz;
        CHECK(lumi::shape::getDrawing(QStringLiteral("user:herz"), herz));

        // ein zweiter Import: alles ist gleich, nichts wird geschrieben
        const pb::PackageContent nochmal = pb::openPackage(paket);
        REQUIRE(nochmal.ok);
        CHECK(nochmal.taken() == 0);
        const pb::PackageResult zweiter = pb::importPackage(paket, {{}, loopZiel});
        REQUIRE(zweiter.ok);
        CHECK(zweiter.same == 7);
        CHECK(zweiter.renamed == 0);
    }

    TEST_CASE("Publish Import: gleiche Namen — Keep both benennt um und schreibt mit, Use mine und Replace mine (P6 a)")
    {
        const PublishApp app;
        const Bestand b;
        const QString paket = packeTitan(b);
        const Empfaenger e(b.tmp.path());
        // beim Empfaenger: ein anderer bass, derselbe kick, eine andere snare_hit unter anderer Endung
        lp::Instrument seiner;
        seiner.titel = QStringLiteral("Empfaenger Bass");
        REQUIRE(lp::speichereInstrument(seiner, QDir(e.instrumente).filePath(QStringLiteral("bass.lvinst"))));
        lege(QDir(e.samples).filePath(QStringLiteral("kick.wav")), "eigener kick");
        lege(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac")), "andere snare");

        const pb::PackageContent inhalt = pb::openPackage(paket);
        REQUIRE(inhalt.ok);
        CHECK(inhalt.taken() == 2);
        CHECK(findeDatei(inhalt, QStringLiteral("data/samples/kick.wav"))->state == ds::State::Same);
        const pb::PackageFile* snare = findeDatei(inhalt, QStringLiteral("data/samples/snare_hit.wav"));
        REQUIRE(snare != nullptr);
        CHECK(snare->state == ds::State::NameTaken);
        CHECK(QFileInfo(snare->ownFile).fileName() == QStringLiteral("snare_hit.flac"));

        const QString loopZiel = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        SUBCASE("Keep both (Vorgabe): bass_2 und snare_hit_2, das Paket nennt sie")
        {
            const pb::PackageResult ergebnis = pb::importPackage(paket, {{}, loopZiel});
            REQUIRE_MESSAGE(ergebnis.ok, ergebnis.errorText.toStdString());
            CHECK(ergebnis.renamed == 2);
            CHECK(ergebnis.same == 1);
            CHECK(ergebnis.fresh == 4);
            CHECK(ergebnis.renamings.contains(QStringLiteral("bass → bass_2")));

            lp::Instrument eigener;
            REQUIRE(lp::holeInstrument(QStringLiteral("user:bass"), eigener));
            CHECK(eigener.titel == QStringLiteral("Empfaenger Bass"));  // die eigene bleibt
            lp::Instrument mitgebracht;
            REQUIRE(lp::holeInstrument(QStringLiteral("user:bass_2"), mitgebracht));
            CHECK(mitgebracht.titel == QStringLiteral("Mein Bass"));
            CHECK(mitgebracht.schichten.at(0).sample == QStringLiteral("user:kick"));  // gleich: die eigene

            lp::Loop loop;
            REQUIRE(lp::ladeLoop(loopZiel, loop));
            CHECK(loop.muster.at(2).instrument == QStringLiteral("user:bass_2"));
            lp::DrumKit kit;
            REQUIRE(lp::holeKit(QStringLiteral("user:mein"), kit));
            CHECK(kit.klaenge.at(1).instrument == QStringLiteral("user:bass_2"));
            lp::Instrument pump;
            REQUIRE(lp::holeInstrument(QStringLiteral("user:pump_bass"), pump));
            CHECK(pump.schichten.at(0).sample == QStringLiteral("user:snare_hit_2"));
            CHECK(liesBytes(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac"))) == "andere snare");
            CHECK(liesBytes(lp::sampleDatei(QStringLiteral("user:snare_hit_2"))) == "snare");
        }
        SUBCASE("Use mine fuer bass, Replace mine fuer snare_hit")
        {
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.perFile[QStringLiteral("data/instruments/bass.lvinst")] = ds::Choice::Mine;
            wahl.perFile[QStringLiteral("data/samples/snare_hit.wav")] = ds::Choice::Imported;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.ownTaken == 1);
            CHECK(ergebnis.replaced == 1);
            CHECK(ergebnis.renamed == 0);

            lp::Loop loop;
            REQUIRE(lp::ladeLoop(loopZiel, loop));
            CHECK(loop.muster.at(2).instrument == QStringLiteral("user:bass"));
            lp::Instrument eigener;
            REQUIRE(lp::holeInstrument(QStringLiteral("user:bass"), eigener));
            CHECK(eigener.titel == QStringLiteral("Empfaenger Bass"));
            CHECK_FALSE(QFileInfo::exists(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac"))));
            CHECK(liesBytes(lp::sampleDatei(QStringLiteral("user:snare_hit"))) == "snare");
        }
    }

    TEST_CASE("Publish Import: abgewiesen — eine Datensicherung, ein verdorbener Pfad; Mitgeliefertes, das hier fehlt")
    {
        const PublishApp app;
        const Bestand b;
        const QString paket = packeTitan(b);
        const Empfaenger e(b.tmp.path());

        // eine Datensicherung (Fassung 1) ist kein Paket
        const QString sicherung = QDir(b.tmp.path()).filePath(QStringLiteral("sicherung.lvdata"));
        REQUIRE(ds::exportData(QDir(b.tmp.path()).filePath(QStringLiteral("user")), {{QStringLiteral("samples")}, false},
                               {}, sicherung, QStringLiteral("1.2.3"))
                    .ok);
        CHECK_FALSE(pb::isPackage(sicherung));
        const pb::PackageContent keins = pb::openPackage(sicherung);
        CHECK_FALSE(keins.ok);
        CHECK(keins.errorText.contains(QStringLiteral("backup")));

        SUBCASE("ein Pfad, der hinausfuehrt")
        {
            aendereManifest(paket, [](QJsonObject& m) {
                QJsonObject p = m.value(QStringLiteral("package")).toObject();
                QJsonArray dateien = p.value(QStringLiteral("files")).toArray();
                QJsonObject erste = dateien.at(0).toObject();
                erste.insert(QStringLiteral("path"), QStringLiteral("data/instruments/../../raus.lvinst"));
                dateien.replace(0, erste);
                p.insert(QStringLiteral("files"), dateien);
                m.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            CHECK_FALSE(inhalt.ok);
            CHECK(inhalt.errorText.contains(QStringLiteral("damaged")));
            CHECK_FALSE(pb::importPackage(paket, {{}, QDir(e.loops).filePath(QStringLiteral("t.lvloop"))}).ok);
            CHECK(QDir(e.instrumente).isEmpty());
        }
        SUBCASE("eine neuere Fassung")
        {
            aendereManifest(paket, [](QJsonObject& m) { m.insert(QStringLiteral("version"), 3); });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            CHECK_FALSE(inhalt.ok);
            CHECK(inhalt.errorText.contains(QStringLiteral("newer")));
        }
        SUBCASE("Mitgeliefertes, das es hier nicht gibt, wird genannt")
        {
            aendereManifest(paket, [](QJsonObject& m) {
                QJsonObject p = m.value(QStringLiteral("package")).toObject();
                QJsonArray mit = p.value(QStringLiteral("bundled")).toArray();
                mit.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("sample")},
                                       {QStringLiteral("reference"), QStringLiteral("lib:gibt_es_hier_nicht")}});
                mit.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("lvinst")},
                                       {QStringLiteral("reference"), QStringLiteral("gibt_es_hier_nicht")}});
                p.insert(QStringLiteral("bundled"), mit);
                m.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            REQUIRE(inhalt.ok);
            CHECK(inhalt.bundledMissingHere ==
                  std::vector<pb::Ref>{{pb::Art::Sample, QStringLiteral("lib:gibt_es_hier_nicht")},
                                           {pb::Art::Instrument, QStringLiteral("gibt_es_hier_nicht")}});
        }
    }
}
