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

#include "PaketBestand.hpp"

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

QByteArray liesBytes(const QString& pfad)
{
    QFile datei(pfad);
    return datei.open(QIODevice::ReadOnly) ? datei.readAll() : QByteArray("<fehlt>");
}

/// Das Paket umbauen: Manifest und Eintraege.
void aenderePaket(const QString& paket, const std::function<void(QJsonObject&, std::vector<lumi::core::ZipEntry>&)>& aendere)
{
    std::vector<lumi::core::ZipEntry> eintraege;
    REQUIRE(lumi::core::readZip(paket, eintraege));
    QJsonObject manifest;
    for (const auto& e : eintraege)
        if (e.name == QStringLiteral("manifest.json")) manifest = QJsonDocument::fromJson(e.data).object();
    aendere(manifest, eintraege);
    for (auto& e : eintraege)
        if (e.name == QStringLiteral("manifest.json")) e.data = QJsonDocument(manifest).toJson();
    REQUIRE(lumi::core::writeZip(paket, eintraege));
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish Freeze 30i: die Wellenformen gehen mit und kommen an, wo sie passen (FP1 a, FP3 a)")
    {
        const PublishApp app;
        const FreezeEinstellungen einstellungen;
        const FrozenBestand b;
        const QString& absender = b.absender;
        const QString& empfaenger = b.empfaenger;
        const lp::InstrumentVon saiten = lp::instrumentAuskunft();

        // beim Absender: zwei Clips mit Marke, die Wellenformen fehlen noch
        std::vector<pb::FrozenPart> teile;
        {
            const FrozenOrdner ordner(absender);
            teile = pb::frozenParts(b.loopDatei, kRate, saiten);
            REQUIRE(teile.size() == 2);
            CHECK(teile[0].label == QStringLiteral("Bass · bar 5"));
            CHECK(teile[0].fingerprint == b.bass);
            CHECK(teile[0].file.isEmpty());
            CHECK(teile[1].label == QStringLiteral("Drums · bar 1"));
            CHECK(teile[1].fingerprint == b.drums);

            REQUIRE(lp::legeFrozen(b.bass, welle(0.25f), kRate));
            REQUIRE(lp::legeFrozen(b.drums, welle(-0.5f, 1500), kRate));
            teile = pb::frozenParts(b.loopDatei, kRate, saiten);
            REQUIRE(teile.size() == 2);
            CHECK(teile[0].file == lp::frozenDatei(b.bass));
            CHECK(teile[0].size == QFileInfo(lp::frozenDatei(b.bass)).size());
            CHECK(teile[1].size > teile[0].size);
            // eine andere Rate: ein anderer Abdruck, keine Datei
            const std::vector<pb::FrozenPart> anders = pb::frozenParts(b.loopDatei, 48000, saiten);
            REQUIRE(anders.size() == 2);
            CHECK(anders[0].fingerprint != b.bass);
            CHECK(anders[0].file.isEmpty());
        }

        // packen: ohne und mit Wellenformen
        pb::PackResult ohne, mit;
        (void)packeMit(b, {}, QStringLiteral("ohne.lvloop.lvdata"), &ohne);
        QString paket;
        {
            const FrozenOrdner ordner(absender);
            paket = packeMit(b, {b.bass, b.drums, b.bass}, QStringLiteral("titan.lvloop.lvdata"), &mit);
        }
        CHECK(ohne.frozen == 0);
        CHECK(mit.frozen == 2);  // jeder Abdruck einmal
        CHECK(mit.files == ohne.files + 2);
        CHECK(mit.size == ohne.size + teile[0].size + teile[1].size);
        CHECK(pb::frozenPath(b.bass) == QStringLiteral("frozen/") + QString::fromLatin1(b.bass) + QStringLiteral(".wav"));

        const Empfaenger e(b.tmp.path());
        const FrozenOrdner ordner(empfaenger);
        const pb::PackageContent inhalt = pb::openPackage(paket);
        REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
        CHECK(inhalt.frozen == 2);
        CHECK(inhalt.frozenSize == teile[0].size + teile[1].size);
        CHECK(inhalt.files.size() == 7);  // die Wellenformen sind keine Dateien des Benutzerordners

        const QString loopZiel = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        pb::PackageSelection wahl{{}, loopZiel};
        wahl.rate = kRate;
        const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
        REQUIRE_MESSAGE(ergebnis.ok, ergebnis.errorText.toStdString());
        CHECK(ergebnis.frozenClips == 2);
        CHECK(ergebnis.frozenPlaced == 2);
        CHECK(ergebnis.frozenReady == 2);
        CHECK(liesBytes(lp::frozenDatei(b.bass)) == liesBytes(QDir(absender).filePath(QString::fromLatin1(b.bass) + ".wav")));
        CHECK(lp::holeFrozen(b.drums, kRate).has_value());

        // der Loop beim Empfaenger nennt andere Dateien — und ergibt dieselben Abdruecke
        lp::Loop loop;
        REQUIRE(lp::ladeLoop(loopZiel, loop));
        loop.richte();
        CHECK(lp::clipAbdruck(loop, lp::ClipOrt{0, 4}, kRate, lp::instrumentAuskunft()) == b.bass);
        CHECK(lp::eingefrorenVon(loop, kRate, lp::instrumentAuskunft()).size() == 2);

        // ein zweiter Import: die Dateien liegen schon da und bleiben
        const pb::PackageResult zweiter = pb::importPackage(paket, wahl);
        REQUIRE(zweiter.ok);
        CHECK(zweiter.frozenPlaced == 0);
        CHECK(zweiter.frozenReady == 2);

        // ohne Rate (0): nichts abgelegt, nichts gezaehlt
        pb::PackageSelection ohneRate{{}, QDir(e.loops).filePath(QStringLiteral("titan_3.lvloop"))};
        const pb::PackageResult still = pb::importPackage(paket, ohneRate);
        REQUIRE(still.ok);
        CHECK(still.frozenClips == 0);
        CHECK(still.frozenPlaced == 0);
    }

    TEST_CASE("Publish Freeze 30i: Keep both, Use mine, andere Rate, vorhandene Datei, fremde Wellenform (FP3 a)")
    {
        const PublishApp app;
        const FreezeEinstellungen einstellungen;
        const FrozenBestand b;
        const QString& absender = b.absender;
        const QString& empfaenger = b.empfaenger;
        QString paket;
        {
            const FrozenOrdner ordner(absender);
            REQUIRE(lp::legeFrozen(b.bass, welle(0.25f), kRate));
            REQUIRE(lp::legeFrozen(b.drums, welle(-0.5f), kRate));
            paket = packeMit(b, {b.bass, b.drums}, QStringLiteral("titan.lvloop.lvdata"));
        }
        const Empfaenger e(b.tmp.path());
        const FrozenOrdner ordner(empfaenger);
        // beim Empfaenger ein anderer bass: der Name ist vergeben
        lp::Instrument seiner;
        seiner.titel = QStringLiteral("Empfaenger Bass");
        REQUIRE(lp::speichereInstrument(seiner, QDir(e.instrumente).filePath(QStringLiteral("bass.lvinst"))));
        const QString loopZiel = QDir(e.loops).filePath(QStringLiteral("titan.lvloop"));
        const QString bassPfad = QStringLiteral("data/instruments/bass.lvinst");

        SUBCASE("Keep both: bass_2 heisst anders, klingt gleich — beide Wellenformen passen")
        {
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.rate = kRate;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.renamed == 1);
            CHECK(ergebnis.frozenPlaced == 2);
            CHECK(ergebnis.frozenReady == 2);
        }
        SUBCASE("Use mine: der eigene bass klingt anders — der Clip Bass wird hier gerechnet")
        {
            pb::PackageSelection wahl{{{bassPfad, ds::Choice::Mine}}, loopZiel};
            wahl.rate = kRate;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.ownTaken == 1);
            CHECK(ergebnis.frozenClips == 2);
            CHECK(ergebnis.frozenPlaced == 1);
            CHECK(ergebnis.frozenReady == 1);
            CHECK_FALSE(QFileInfo::exists(lp::frozenDatei(b.bass)));
            CHECK(QFileInfo::exists(lp::frozenDatei(b.drums)));
        }
        SUBCASE("eine andere Ausgaberate: kein Abdruck passt, nichts wird abgelegt")
        {
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.rate = 48000;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.frozenClips == 2);
            CHECK(ergebnis.frozenPlaced == 0);
            CHECK(ergebnis.frozenReady == 0);
            CHECK(lp::frozenStand().dateien == 0);
        }
        SUBCASE("eine eigene Datei gleichen Namens bleibt")
        {
            REQUIRE(lp::legeFrozen(b.drums, welle(0.75f, 3000), kRate));
            const QByteArray eigene = liesBytes(lp::frozenDatei(b.drums));
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.rate = kRate;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.frozenPlaced == 1);
            CHECK(ergebnis.frozenReady == 2);
            CHECK(liesBytes(lp::frozenDatei(b.drums)) == eigene);
        }
        SUBCASE("eine Wellenform, die zu keinem Clip gehoert, bleibt draussen; eine kaputte auch")
        {
            const QByteArray fremd(40, 'a');
            const QByteArray kaputt = b.drums;
            aenderePaket(paket, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>& eintraege) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                QJsonArray frozen = p.value(QStringLiteral("frozen")).toArray();
                frozen.append(QJsonObject{{QStringLiteral("path"), pb::frozenPath(fremd)},
                                          {QStringLiteral("fingerprint"), QString::fromLatin1(fremd)}});
                p.insert(QStringLiteral("frozen"), frozen);
                manifest.insert(QStringLiteral("package"), p);
                QByteArray wav;
                for (const auto& e : eintraege)
                    if (e.name == pb::frozenPath(b.bass)) wav = e.data;
                eintraege.push_back({pb::frozenPath(fremd), wav, QDateTime()});
                for (auto& e : eintraege)
                    if (e.name == pb::frozenPath(kaputt)) e.data = "keine WAV";
            });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
            CHECK(inhalt.frozen == 3);
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.rate = kRate;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.frozenPlaced == 1);  // nur Bass
            CHECK(ergebnis.frozenReady == 1);
            CHECK_FALSE(QFileInfo::exists(lp::frozenDatei(fremd)));
            CHECK_FALSE(QFileInfo::exists(lp::frozenDatei(kaputt)));
            CHECK(lp::frozenStand().dateien == 1);
            CHECK(QDir(empfaenger).entryList(QDir::Files).size() == 1);  // kein `.part` liegt herum
        }
        SUBCASE("ein Eintrag, dessen Pfad nicht zum Abdruck passt: das Paket ist beschaedigt")
        {
            aenderePaket(paket, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>&) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                QJsonArray frozen = p.value(QStringLiteral("frozen")).toArray();
                QJsonObject erster = frozen.at(0).toObject();
                erster.insert(QStringLiteral("path"), QStringLiteral("data/samples/kick.wav"));
                frozen.replace(0, erster);
                p.insert(QStringLiteral("frozen"), frozen);
                manifest.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            CHECK_FALSE(inhalt.ok);
            CHECK(inhalt.errorText.contains(QStringLiteral("damaged")));
        }
        SUBCASE("ein Paket ohne Wellenformen (wie vor 30i): die Clips werden hier gerechnet")
        {
            aenderePaket(paket, [&](QJsonObject& manifest, std::vector<lumi::core::ZipEntry>&) {
                QJsonObject p = manifest.value(QStringLiteral("package")).toObject();
                p.remove(QStringLiteral("frozen"));
                manifest.insert(QStringLiteral("package"), p);
            });
            const pb::PackageContent inhalt = pb::openPackage(paket);
            REQUIRE(inhalt.ok);
            CHECK(inhalt.frozen == 0);
            pb::PackageSelection wahl{{}, loopZiel};
            wahl.rate = kRate;
            const pb::PackageResult ergebnis = pb::importPackage(paket, wahl);
            REQUIRE(ergebnis.ok);
            CHECK(ergebnis.frozenClips == 2);
            CHECK(ergebnis.frozenPlaced == 0);
            CHECK(ergebnis.frozenReady == 0);
        }
    }

    TEST_CASE("Publish Freeze 30i: eine Wellenform, die beim Packen fehlt, bleibt draussen; nur ein Loop traegt welche")
    {
        const PublishApp app;
        const FreezeEinstellungen einstellungen;
        const FrozenBestand b;
        const FrozenOrdner ordner(b.absender);
        REQUIRE(lp::legeFrozen(b.drums, welle(-0.5f), kRate));
        pb::PackResult ergebnis;
        (void)packeMit(b, {b.bass, b.drums}, QStringLiteral("titan.lvloop.lvdata"), &ergebnis);
        CHECK(ergebnis.frozen == 1);

        // ein Instrument-Paket nimmt keine Wellenform mit
        const pb::FoundItem fund = pb::collect(QDir(b.instrumente).filePath(QStringLiteral("bass.lvinst")));
        REQUIRE(fund.ok);
        const pb::PackResult instrument =
            pb::pack(fund, QDir(b.tmp.path()).filePath(QStringLiteral("bass.lvinst.lvdata")), QStringLiteral("1.2.3"), {b.drums});
        REQUIRE(instrument.ok);
        CHECK(instrument.frozen == 0);
    }
}
