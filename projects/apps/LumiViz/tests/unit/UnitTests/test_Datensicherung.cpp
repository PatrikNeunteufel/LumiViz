/**
 * @file test_Datensicherung.cpp
 * @brief Die eigenen Daten exportieren und importieren — die Regeln, in zwei
 *        Wegwerf-Ordnern, ohne App und ohne Registry
 *        (docs/core-services/Datenablage_Konzept.md, Stufe A4; Entscheide
 *        D6 a, D7 a, E1 a)
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "core/ZipArchive.hpp"
#include "loop/Instrument.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>

namespace
{

namespace ds = lumi::core::databackup;

void lege(const QString& wurzel, const QString& rel, const QByteArray& inhalt)
{
    const QString pfad = QDir(wurzel).filePath(rel);
    REQUIRE(QDir().mkpath(QFileInfo(pfad).absolutePath()));
    QFile datei(pfad);
    REQUIRE(datei.open(QIODevice::WriteOnly));
    datei.write(inhalt);
}

QByteArray lies(const QString& wurzel, const QString& rel)
{
    QFile datei(QDir(wurzel).filePath(rel));
    return datei.open(QIODevice::ReadOnly) ? datei.readAll() : QByteArray("<fehlt>");
}

bool gibtEs(const QString& wurzel, const QString& rel)
{
    return QFileInfo::exists(QDir(wurzel).filePath(rel));
}

/// Ein Benutzerordner mit etwas in fuenf Bereichen — und mit Dateien, die
/// nie mitgehen duerfen.
void fuelle(const QString& wurzel)
{
    lege(wurzel, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "neon");
    lege(wurzel, QStringLiteral("presets/visuals/superscope/Spiral 3.json"), "spiral");
    lege(wurzel, QStringLiteral("presets/smoothing/Weich.json"), "weich");
    lege(wurzel, QStringLiteral("presets/gradients/Sunset.json"), "sunset");
    lege(wurzel, QStringLiteral("nodepresets/simpleScope/Ring.json"), "ring");
    lege(wurzel, QStringLiteral("karaoke/test.lvkar"), "kar");
    lege(wurzel, QStringLiteral("karaoke/trails/Gl\u00fchen.lvtrail"), "trail");
    lege(wurzel, QStringLiteral("karaoke/current.lvkar"), "laufender stand");
    lege(wurzel, QStringLiteral("lyrics/Lied.lrc"), "[00:01.00]la");
    lege(wurzel, QStringLiteral("lyrics/offsets.json"), "{}");
    lege(wurzel, QStringLiteral("lyrics/notfound.json"), "{}");
    // nichts davon gehoert in einen Export
    lege(wurzel, QStringLiteral("session.m3u8"), "playlist");
    lege(wurzel, QStringLiteral("testaufnahmen/clip.mp4"), "video");
}

QStringList alleBereiche()
{
    QStringList ids;
    for (const ds::Area& bereich : ds::areas()) ids << bereich.id;
    return ids;
}

struct Ordner
{
    QTemporaryDir tmp;
    QString quelle;  ///< der Benutzerordner, aus dem exportiert wird
    QString ziel;    ///< der Benutzerordner, in den importiert wird
    QString datei;

    Ordner()
    {
        REQUIRE(tmp.isValid());
        quelle = QDir(tmp.path()).filePath(QStringLiteral("quelle"));
        ziel = QDir(tmp.path()).filePath(QStringLiteral("ziel"));
        datei = QDir(tmp.path()).filePath(QStringLiteral("sicherung.lvdata"));
        REQUIRE(QDir().mkpath(quelle));
        REQUIRE(QDir().mkpath(ziel));
    }
};

const ds::ImportArea* finde(const ds::Content& inhalt, const QString& id)
{
    for (const ds::ImportArea& bereich : inhalt.areas)
        if (bereich.id == id) return &bereich;
    return nullptr;
}

}  // namespace

TEST_CASE("Datensicherung: die Bereiche — feste Namen, jeder mit Ordner, nur die Songtexte anfangs aus")
{
    const auto& bereiche = ds::areas();
    // seit S167 dazu „Patterns" und „Tracks and clips" (Loop, Stufe 33, PE1-1 a); S137: „Chords" (Loop, Stufe 26a);
    // S123: „Kits" (Stufe 21a); S120: „Shapes" (Klang aus einer Form, Stufe 19a); S115: „Samples" (Loop, Stufe 11a)
    REQUIRE(bereiche.size() == 15);
    CHECK(ds::findArea(QStringLiteral("kits"))->folder == QStringList{QStringLiteral("kits")});
    CHECK(ds::findArea(QStringLiteral("chords"))->folder == QStringList{QStringLiteral("chords")});
    CHECK(ds::findArea(QStringLiteral("patterns"))->folder == QStringList{QStringLiteral("patterns")});
    CHECK(ds::findArea(QStringLiteral("tracks"))->folder == QStringList{QStringLiteral("tracks")});
    QStringList ids;
    for (const ds::Area& bereich : bereiche)
    {
        CAPTURE(bereich.id.toStdString());
        CHECK_FALSE(bereich.title.isEmpty());
        CHECK_FALSE(bereich.folder.isEmpty());
        CHECK_FALSE(ids.contains(bereich.id));
        ids << bereich.id;
        CHECK(bereich.initiallyOn == (bereich.id != QLatin1String("lyrics")));
        CHECK(ds::findArea(bereich.id) == &bereich);
    }
    CHECK(ds::findArea(QStringLiteral("gibt_es_nicht")) == nullptr);
    // kein Bereich nimmt die Testaufnahmen
    for (const ds::Area& bereich : bereiche) CHECK_FALSE(bereich.folder.contains(QStringLiteral("testaufnahmen")));
}

TEST_CASE("Datensicherung: sammle — mit Unterordnern, ohne laufenden Stand und Zwischenspeicher")
{
    const Ordner ordner;
    fuelle(ordner.quelle);

    const auto visuals = ds::collect(ordner.quelle, *ds::findArea(QStringLiteral("visuals")));
    REQUIRE(visuals.size() == 3);  // zwei unter visuals, eines unter smoothing
    CHECK(visuals[0].rel == QStringLiteral("presets/smoothing/Weich.json"));
    CHECK(visuals[1].rel == QStringLiteral("presets/visuals/equalizer/Neon bars.json"));
    CHECK(visuals[1].size == 4);
    CHECK(visuals[1].changed.isValid());

    const auto karaoke = ds::collect(ordner.quelle, *ds::findArea(QStringLiteral("karaoke")));
    REQUIRE(karaoke.size() == 2);  // ohne current.lvkar
    for (const ds::File& datei : karaoke) CHECK_FALSE(datei.rel.endsWith(QStringLiteral("current.lvkar")));

    const auto lyrics = ds::collect(ordner.quelle, *ds::findArea(QStringLiteral("lyrics")));
    REQUIRE(lyrics.size() == 2);  // der Text und die Versaetze, ohne notfound.json

    CHECK(ds::collect(ordner.quelle, *ds::findArea(QStringLiteral("instruments"))).empty());  // Ordner fehlt
    CHECK(ds::collect(QString(), *ds::findArea(QStringLiteral("visuals"))).empty());
}

TEST_CASE("Datensicherung: Export und Import in einen leeren Ordner — alles kommt an, sonst nichts")
{
    const Ordner ordner;
    fuelle(ordner.quelle);

    const ds::ExportResult exportiert =
        ds::exportData(ordner.quelle, {alleBereiche(), false}, {}, ordner.datei, QStringLiteral("0.12.0"));
    REQUIRE_MESSAGE(exportiert.ok, exportiert.errorText.toStdString());
    CHECK(exportiert.files == 9);
    CHECK(exportiert.areas == 5);

    const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
    CHECK(inhalt.version == ds::kVersion);
    CHECK(inhalt.appVersion == QStringLiteral("0.12.0"));
    CHECK(inhalt.exported.isValid());
    CHECK_FALSE(inhalt.hasSettings);
    CHECK(inhalt.omitted == 0);
    // nur die Bereiche, die in der Datei stecken, in der Reihenfolge des Dialogs
    REQUIRE(inhalt.areas.size() == 5);
    CHECK(inhalt.areas[0].id == QStringLiteral("visuals"));
    CHECK(inhalt.areas[1].id == QStringLiteral("gradients"));
    CHECK(inhalt.areas[2].id == QStringLiteral("nodepresets"));
    CHECK(inhalt.areas[3].id == QStringLiteral("karaoke"));
    CHECK(inhalt.areas[4].id == QStringLiteral("lyrics"));
    for (const ds::ImportArea& bereich : inhalt.areas)
    {
        CHECK(bereich.takenCount() == 0);
        for (const ds::ImportFile& datei : bereich.files) CHECK(datei.state == ds::State::New);
    }

    const ds::ImportResult importiert = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), {}, {}});
    REQUIRE_MESSAGE(importiert.ok, importiert.errorText.toStdString());
    CHECK(importiert.imported == 9);
    CHECK(importiert.replaced + importiert.renamed + importiert.skipped + importiert.same == 0);

    CHECK(lies(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Neon bars.json")) == "neon");
    CHECK(lies(ordner.ziel, QStringLiteral("karaoke/trails/Gl\u00fchen.lvtrail")) == "trail");
    CHECK(lies(ordner.ziel, QStringLiteral("lyrics/offsets.json")) == "{}");
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("karaoke/current.lvkar")));
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("lyrics/notfound.json")));
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("session.m3u8")));
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("testaufnahmen")));

    // die Zeit der Datei kommt mit (ein Zip haelt sie auf zwei Sekunden genau)
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    CHECK(qAbs(QFileInfo(QDir(ordner.quelle).filePath(neon))
                   .lastModified()
                   .secsTo(QFileInfo(QDir(ordner.ziel).filePath(neon)).lastModified())) <= 2);
}

TEST_CASE("Datensicherung: nur gewaehlte Bereiche — im Export und im Import")
{
    const Ordner ordner;
    fuelle(ordner.quelle);

    // Export: nur zwei Bereiche
    const auto exportiert = ds::exportData(ordner.quelle, {{QStringLiteral("gradients"), QStringLiteral("karaoke")}, false},
                                           {}, ordner.datei, QStringLiteral("0.12.0"));
    REQUIRE(exportiert.ok);
    CHECK(exportiert.files == 3);
    const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE(inhalt.ok);
    REQUIRE(inhalt.areas.size() == 2);
    CHECK(finde(inhalt, QStringLiteral("visuals")) == nullptr);

    // Import: davon nur einer
    const auto importiert = ds::importData(ordner.datei, ordner.ziel, {{QStringLiteral("gradients")}, {}, {}});
    REQUIRE(importiert.ok);
    CHECK(importiert.imported == 1);
    CHECK(gibtEs(ordner.ziel, QStringLiteral("presets/gradients/Sunset.json")));
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("karaoke")));

    // ein gewaehlter Bereich ohne Dateien ist kein Fehler: das Archiv traegt ihn nur nicht
    const auto leer = ds::exportData(ordner.quelle, {{QStringLiteral("instruments")}, false}, {}, ordner.datei,
                                     QStringLiteral("0.12.0"));
    REQUIRE(leer.ok);
    CHECK(leer.files == 0);
    CHECK(ds::openFile(ordner.datei, ordner.ziel).areas.empty());
}

TEST_CASE("Datensicherung: gleiche Namen — erkannt, gleiche Bytes zaehlen nicht (D7 a)")
{
    const Ordner ordner;
    fuelle(ordner.quelle);
    REQUIRE(ds::exportData(ordner.quelle, {alleBereiche(), false}, {}, ordner.datei, QStringLiteral("0.12.0")).ok);

    // am Ziel: eine Datei gleich, eine mit anderem Inhalt, eine eigene dazu
    lege(ordner.ziel, QStringLiteral("presets/gradients/Sunset.json"), "sunset");
    lege(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "meine fassung");
    lege(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Nur hier.json"), "eigen");

    const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE(inhalt.ok);
    const ds::ImportArea* gradients = finde(inhalt, QStringLiteral("gradients"));
    REQUIRE(gradients != nullptr);
    CHECK(gradients->takenCount() == 0);
    CHECK(gradients->files.front().state == ds::State::Same);

    const ds::ImportArea* visuals = finde(inhalt, QStringLiteral("visuals"));
    REQUIRE(visuals != nullptr);
    CHECK(visuals->takenCount() == 1);
    const auto neon = std::find_if(visuals->files.begin(), visuals->files.end(),
                                   [](const ds::ImportFile& d) { return d.rel.endsWith(QStringLiteral("Neon bars.json")); });
    REQUIRE(neon != visuals->files.end());
    CHECK(neon->state == ds::State::NameTaken);
    CHECK(neon->size == 4);
    CHECK(neon->ownSize == 13);
    CHECK(neon->ownChanged.isValid());

    // das Ansehen schreibt nichts
    CHECK(lies(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Neon bars.json")) == "meine fassung");
    CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("nodepresets")));
}

TEST_CASE("Datensicherung: die drei Regeln fuer den ganzen Import")
{
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    const auto bereite = [&](const Ordner& ordner) {
        fuelle(ordner.quelle);
        REQUIRE(ds::exportData(ordner.quelle, {alleBereiche(), false}, {}, ordner.datei, QStringLiteral("0.12.0")).ok);
        lege(ordner.ziel, neon, "meine fassung");
        lege(ordner.ziel, QStringLiteral("presets/gradients/Sunset.json"), "sunset");  // gleich
    };

    SUBCASE("Keep mine: die eigene bleibt, der Rest kommt")
    {
        const Ordner ordner;
        bereite(ordner);
        const auto e = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), ds::Rule::KeepMine, {}});
        REQUIRE(e.ok);
        CHECK(e.skipped == 1);
        CHECK(e.same == 1);
        CHECK(e.imported == 7);
        CHECK(e.replaced == 0);
        CHECK(e.renamed == 0);
        CHECK(lies(ordner.ziel, neon) == "meine fassung");
    }
    SUBCASE("Replace mine: die importierte ersetzt")
    {
        const Ordner ordner;
        bereite(ordner);
        const auto e = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), ds::Rule::Replace, {}});
        REQUIRE(e.ok);
        CHECK(e.replaced == 1);
        CHECK(e.same == 1);
        CHECK(e.imported == 7);
        CHECK(lies(ordner.ziel, neon) == "neon");
    }
    SUBCASE("Keep both: die importierte bekommt eine Zahl, die eigene bleibt")
    {
        const Ordner ordner;
        bereite(ordner);
        const auto e = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), ds::Rule::KeepBoth, {}});
        REQUIRE(e.ok);
        CHECK(e.renamed == 1);
        CHECK(e.same == 1);
        CHECK(lies(ordner.ziel, neon) == "meine fassung");
        CHECK(lies(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Neon bars_2.json")) == "neon");

        // ist die _2 schon da, wird es die _3
        lege(ordner.ziel, neon, "wieder anders");
        const auto nochmal = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), ds::Rule::KeepBoth, {}});
        REQUIRE(nochmal.ok);
        CHECK(nochmal.renamed == 1);
        CHECK(lies(ordner.ziel, QStringLiteral("presets/visuals/equalizer/Neon bars_3.json")) == "neon");
    }
}

TEST_CASE("Datensicherung: Keep both — der neue Name ist ein eigener Name, das Programm findet die Datei (S125, P6 a)")
{
    // Instrumente, Samples, Kits und Formen nennt ein Muster als `user:<name>`; der
    // Name darf nur a-z, Ziffern und `_` tragen (`istEigenerName`) — sonst uebergeht
    // das Programm die Datei (Publish_Konzept.md §2b)
    namespace lp = lumi::loop;
    const Ordner ordner;
    lp::Instrument ihres;
    ihres.titel = QStringLiteral("Bass aus der Sicherung");
    lp::Instrument meines;
    meines.titel = QStringLiteral("Mein Bass");
    REQUIRE(QDir().mkpath(QDir(ordner.quelle).filePath(QStringLiteral("instruments"))));
    REQUIRE(QDir().mkpath(QDir(ordner.ziel).filePath(QStringLiteral("instruments"))));
    REQUIRE(lp::speichereInstrument(ihres, QDir(ordner.quelle).filePath(QStringLiteral("instruments/bass.lvinst"))));
    REQUIRE(lp::speichereInstrument(meines, QDir(ordner.ziel).filePath(QStringLiteral("instruments/bass.lvinst"))));
    const QStringList andere = {QStringLiteral("samples/kick.wav"), QStringLiteral("kits/rock.lvkit"),
                                QStringLiteral("contours/herz.lvcontour")};
    for (const QString& rel : andere)
    {
        lege(ordner.quelle, rel, "aus der sicherung");
        lege(ordner.ziel, rel, "meine");
    }

    const QStringList ids = {QStringLiteral("instruments"), QStringLiteral("samples"), QStringLiteral("kits"),
                             QStringLiteral("shapes")};
    REQUIRE(ds::exportData(ordner.quelle, {ids, false}, {}, ordner.datei, QStringLiteral("0.12.0")).ok);
    const auto e = ds::importData(ordner.datei, ordner.ziel, {ids, ds::Rule::KeepBoth, {}});
    REQUIRE(e.ok);
    CHECK(e.renamed == 4);

    for (const QString& unter : {QStringLiteral("instruments"), QStringLiteral("samples"), QStringLiteral("kits"),
                                 QStringLiteral("contours")})
    {
        const QStringList dateien = QDir(QDir(ordner.ziel).filePath(unter)).entryList(QDir::Files, QDir::Name);
        CHECK(dateien.size() == 2);
        for (const QString& datei : dateien)
        {
            CAPTURE(datei.toStdString());
            CHECK(lp::istEigenerName(QFileInfo(datei).completeBaseName()));
        }
    }

    // die Liste der eigenen Instrumente zeigt beide
    lp::setzeEigenenInstrumentOrdnerFuerTests(QDir(ordner.ziel).filePath(QStringLiteral("instruments")));
    struct Zurueck
    {
        ~Zurueck() { lumi::loop::setzeEigenenInstrumentOrdnerFuerTests(QString()); }
    } zurueck;
    QStringList titel;
    for (const lp::Instrument& instrument : lp::eigeneInstrumente()) titel << instrument.titel;
    titel.sort();
    CHECK(titel == QStringList{QStringLiteral("Bass aus der Sicherung"), QStringLiteral("Mein Bass")});
}

TEST_CASE("Datensicherung: je Datei entscheiden — was fehlt, behaelt die eigene")
{
    const Ordner ordner;
    fuelle(ordner.quelle);
    REQUIRE(ds::exportData(ordner.quelle, {alleBereiche(), false}, {}, ordner.datei, QStringLiteral("0.12.0")).ok);
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    const QString spiral = QStringLiteral("presets/visuals/superscope/Spiral 3.json");
    const QString ring = QStringLiteral("nodepresets/simpleScope/Ring.json");
    const QString sunset = QStringLiteral("presets/gradients/Sunset.json");
    for (const QString& rel : {neon, spiral, ring, sunset}) lege(ordner.ziel, rel, "meine");

    ds::ImportSelection wahl{alleBereiche(), ds::Rule::PerFile, {}};
    wahl.perFile[neon] = ds::Choice::Imported;
    wahl.perFile[spiral] = ds::Choice::Both;
    wahl.perFile[ring] = ds::Choice::Mine;
    // sunset steht nicht in der Liste

    const auto e = ds::importData(ordner.datei, ordner.ziel, wahl);
    REQUIRE(e.ok);
    CHECK(e.replaced == 1);
    CHECK(e.renamed == 1);
    CHECK(e.skipped == 2);
    CHECK(lies(ordner.ziel, neon) == "neon");
    CHECK(lies(ordner.ziel, spiral) == "meine");
    CHECK(lies(ordner.ziel, QStringLiteral("presets/visuals/superscope/Spiral 3_2.json")) == "spiral");
    CHECK(lies(ordner.ziel, ring) == "meine");
    CHECK(lies(ordner.ziel, sunset) == "meine");
}

TEST_CASE("Datensicherung: nameMitZahl — `_<zahl>` vor der Endung, die erste freie Zahl (seit S125, P6 a)")
{
    const auto nie = [](const QString&) { return false; };
    CHECK(ds::nameWithNumber(QStringLiteral("a/b/Neon.json"), nie) == QStringLiteral("a/b/Neon_2.json"));
    CHECK(ds::nameWithNumber(QStringLiteral("Neon.v2.json"), nie) == QStringLiteral("Neon.v2_2.json"));
    CHECK(ds::nameWithNumber(QStringLiteral("a/ohne_endung"), nie) == QStringLiteral("a/ohne_endung_2"));
    CHECK(ds::nameWithNumber(QStringLiteral("a/.versteckt"), nie) == QStringLiteral("a/.versteckt_2"));
    const auto bisVier = [](const QString& name) {
        return name.contains(QStringLiteral("_2.")) || name.contains(QStringLiteral("_3.")) ||
               name.contains(QStringLiteral("_4."));
    };
    CHECK(ds::nameWithNumber(QStringLiteral("a/Neon.json"), bisVier) == QStringLiteral("a/Neon_5.json"));
    // ein langer eigener Name bleibt ein eigener Name: der Stamm wird auf 60 gekuerzt
    const QString lang(64, QLatin1Char('b'));
    const QString neu = ds::nameWithNumber(QStringLiteral("instruments/") + lang + QStringLiteral(".lvinst"), nie);
    CHECK(neu == QStringLiteral("instruments/") + QString(60, QLatin1Char('b')) + QStringLiteral("_2.lvinst"));
    CHECK(lumi::loop::istEigenerName(QFileInfo(neu).completeBaseName()));
}

TEST_CASE("Datensicherung: ein Archiv schreibt nur in die Ordner der Bereiche")
{
    const Ordner ordner;
    using lumi::core::ZipEntry;
    const QByteArray manifest =
        QJsonDocument(QJsonObject{{QStringLiteral("format"), QLatin1String(ds::kFormat)},
                                  {QStringLiteral("version"), ds::kVersion},
                                  {QStringLiteral("appVersion"), QStringLiteral("0.12.0")}})
            .toJson();
    const std::vector<ZipEntry> boese = {
        {QStringLiteral("manifest.json"), manifest, {}},
        {QStringLiteral("data/presets/gradients/Gut.json"), "gut", {}},
        {QStringLiteral("data/presets/gradients/../../../raus.txt"), "x", {}},
        {QStringLiteral("data/../raus2.txt"), "x", {}},
        {QStringLiteral("data//presets/gradients/Leer.json"), "x", {}},
        // Namen mit Laufwerk oder `\` nimmt schon miniz beim Schreiben nicht an —
        // ein solches Archiv laesst sich hier nicht bauen; `pfadInOrdnung` lehnt sie trotzdem ab
        {QStringLiteral("data/session.m3u8"), "x", {}},              // kein Bereich
        {QStringLiteral("data/testaufnahmen/clip.mp4"), "x", {}},    // kein Bereich
        {QStringLiteral("data/karaoke/current.lvkar"), "x", {}},     // der laufende Stand
        {QStringLiteral("data/lyrics/notfound.json"), "x", {}},      // Zwischenspeicher
        {QStringLiteral("irgendwo/anders.txt"), "x", {}},            // nicht unter data/
    };
    REQUIRE(lumi::core::writeZip(ordner.datei, boese));

    const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
    CHECK(inhalt.omitted == 8);
    REQUIRE(inhalt.areas.size() == 1);
    CHECK(inhalt.areas.front().files.size() == 1);

    const auto e = ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), ds::Rule::Replace, {}});
    REQUIRE(e.ok);
    CHECK(e.imported == 1);
    CHECK(lies(ordner.ziel, QStringLiteral("presets/gradients/Gut.json")) == "gut");
    // sonst liegt im ganzen Wegwerf-Ordner nichts Neues: nur die Sicherung, `quelle` und `ziel`
    CHECK(QDir(ordner.tmp.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size() == 3);
    CHECK(QDir(ordner.ziel).entryList(QDir::AllEntries | QDir::NoDotAndDotDot) == QStringList{QStringLiteral("presets")});
    CHECK(QDir(QDir(ordner.ziel).filePath(QStringLiteral("presets/gradients")))
              .entryList(QDir::Files) == QStringList{QStringLiteral("Gut.json")});
}

TEST_CASE("Datensicherung: fremde, neuere und kaputte Dateien werden abgelehnt und gemeldet")
{
    const Ordner ordner;
    using lumi::core::ZipEntry;

    SUBCASE("kein Zip")
    {
        lege(ordner.tmp.path(), QStringLiteral("sicherung.lvdata"), "kein archiv");
        const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
        CHECK_FALSE(inhalt.ok);
        CHECK_FALSE(inhalt.errorText.isEmpty());
        CHECK_FALSE(ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), {}, {}}).ok);
    }
    SUBCASE("ein Zip ohne Manifest")
    {
        REQUIRE(lumi::core::writeZip(ordner.datei, {{QStringLiteral("data/presets/gradients/A.json"), "a", {}}}));
        CHECK_FALSE(ds::openFile(ordner.datei, ordner.ziel).ok);
        CHECK_FALSE(ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), {}, {}}).ok);
        CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("presets")));
    }
    SUBCASE("ein anderes Format")
    {
        REQUIRE(lumi::core::writeZip(
            ordner.datei, {{QStringLiteral("manifest.json"), R"({"format":"etwas-anderes","version":1})", {}}}));
        CHECK_FALSE(ds::openFile(ordner.datei, ordner.ziel).ok);
    }
    SUBCASE("eine neuere Fassung: die Meldung nennt die LumiViz-Version")
    {
        const QByteArray manifest =
            QJsonDocument(QJsonObject{{QStringLiteral("format"), QLatin1String(ds::kFormat)},
                                      {QStringLiteral("version"), ds::kVersion + 1},
                                      {QStringLiteral("appVersion"), QStringLiteral("9.9.9")}})
                .toJson();
        REQUIRE(lumi::core::writeZip(ordner.datei,
                                        {{QStringLiteral("manifest.json"), manifest, {}},
                                         {QStringLiteral("data/presets/gradients/A.json"), "a", {}}}));
        const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
        CHECK_FALSE(inhalt.ok);
        CHECK(inhalt.errorText.contains(QStringLiteral("9.9.9")));
        CHECK_FALSE(ds::importData(ordner.datei, ordner.ziel, {alleBereiche(), {}, {}}).ok);
        CHECK_FALSE(gibtEs(ordner.ziel, QStringLiteral("presets")));
    }
    SUBCASE("ohne Benutzerordner wird nichts importiert")
    {
        fuelle(ordner.quelle);
        REQUIRE(ds::exportData(ordner.quelle, {alleBereiche(), false}, {}, ordner.datei, QStringLiteral("0.12.0")).ok);
        CHECK_FALSE(ds::importData(ordner.datei, QString(), {alleBereiche(), {}, {}}).ok);
    }
}

TEST_CASE("Datensicherung: die Einstellungen — nur was mitgehen darf, hin und zurueck")
{
    // die Liste (Datenablage_Konzept.md §4a)
    for (const char* mit : {"shortcuts/view.screenshot", "effectPalette/favorites", "effectPalette/recent",
                            "instrumentPalette/favorites", "instrumentPalette/recent",
                            "presets/chain/favorites", "presets/karaoke/favorites", "player/shuffle",
                            "composer/atEnd", "composer/muteProfile", "milkdrop/pufferWechsel", "editor/indentWidth",
                            "lyrics/onlineSearch", "karaoke/enabled", "loop/drumRightClickDeletes",
                            "configpanel/preview/equalizer/stage:1"})
    {
        CAPTURE(mit);
        CHECK(ds::isSettingIncluded(QString::fromLatin1(mit)));
    }
    for (const char* ohne : {"shadertoy/apiKey", "DockManager/State", "panels/loop/geometry", "effectPalette/geometry",
                             "karaoke/trailSplitter", "loop/lastDir", "loop/lastFile", "composer/lastDir",
                             "effectPalette/presetGroupDir", "editor/shaderFileDir/isffilter", "import/imageSearchDir", "import/searchDirs",
                             "screenshot/baseDir", "player/resumeFile", "player/resumePositionMs",
                             "composer/session/file", "playlist/sessionIndex", "presets/chain/current",
                             "presets/chain/recent", "karaoke/currentPreset", "ui/lastVisualizer",
                             "data/bundledFromProjectFirst", "panels/import_browser/lastPreset",
                             "instrumentPalette/geometry", "etwas/neues"})
    {
        CAPTURE(ohne);
        CHECK_FALSE(ds::isSettingIncluded(QString::fromLatin1(ohne)));
    }

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    QSettings quelle(QDir(tmp.path()).filePath(QStringLiteral("quelle.ini")), QSettings::IniFormat);
    quelle.setValue(QStringLiteral("player/shuffle"), true);
    quelle.setValue(QStringLiteral("composer/newClipSeconds"), 12);
    quelle.setValue(QStringLiteral("composer/rowHeightPercent"), 87.5);
    quelle.setValue(QStringLiteral("composer/muteProfile"), QStringLiteral("Weich"));
    quelle.setValue(QStringLiteral("presets/chain/favorites"),
                    QStringList{QStringLiteral("D:/Presets/a.lvfx"), QStringLiteral("D:/Presets/b \u00fc.lvfx")});
    quelle.setValue(QStringLiteral("shortcuts/view.screenshot"), QStringLiteral("Ctrl+P"));
    quelle.setValue(QStringLiteral("shadertoy/apiKey"), QStringLiteral("GEHEIM"));
    quelle.setValue(QStringLiteral("loop/lastDir"), QStringLiteral("D:/Loops"));
    quelle.setValue(QStringLiteral("DockManager/State"), QByteArray("\x01\x02\x03", 3));

    const QJsonObject werte = ds::readSettings(quelle);
    CHECK(werte.size() == 6);
    CHECK_FALSE(werte.contains(QStringLiteral("shadertoy/apiKey")));
    CHECK_FALSE(werte.contains(QStringLiteral("loop/lastDir")));
    CHECK_FALSE(werte.contains(QStringLiteral("DockManager/State")));
    // der Schluessel steht auch nicht als Text im JSON
    CHECK_FALSE(QJsonDocument(werte).toJson().contains("GEHEIM"));

    // ein Import, in dem jemand mehr untergebracht hat, setzt trotzdem nur die Liste
    QJsonObject untergeschoben = werte;
    untergeschoben.insert(QStringLiteral("shadertoy/apiKey"), QStringLiteral("FREMD"));
    untergeschoben.insert(QStringLiteral("loop/lastDir"), QStringLiteral("X:/fremd"));
    QSettings ziel(QDir(tmp.path()).filePath(QStringLiteral("ziel.ini")), QSettings::IniFormat);
    ziel.setValue(QStringLiteral("shadertoy/apiKey"), QStringLiteral("MEINER"));
    ziel.setValue(QStringLiteral("player/shuffle"), false);
    ziel.setValue(QStringLiteral("player/repeatMode"), 2);  // steht nicht im Import: bleibt
    CHECK(ds::writeSettings(ziel, untergeschoben) == 6);

    CHECK(ziel.value(QStringLiteral("player/shuffle")).toBool() == true);
    CHECK(ziel.value(QStringLiteral("composer/newClipSeconds")).toInt() == 12);
    CHECK(ziel.value(QStringLiteral("composer/rowHeightPercent")).toDouble() == doctest::Approx(87.5));
    CHECK(ziel.value(QStringLiteral("composer/muteProfile")).toString() == QStringLiteral("Weich"));
    CHECK(ziel.value(QStringLiteral("presets/chain/favorites")).toStringList() ==
          QStringList{QStringLiteral("D:/Presets/a.lvfx"), QStringLiteral("D:/Presets/b \u00fc.lvfx")});
    CHECK(ziel.value(QStringLiteral("shortcuts/view.screenshot")).toString() == QStringLiteral("Ctrl+P"));
    CHECK(ziel.value(QStringLiteral("shadertoy/apiKey")).toString() == QStringLiteral("MEINER"));
    CHECK_FALSE(ziel.contains(QStringLiteral("loop/lastDir")));
    CHECK(ziel.value(QStringLiteral("player/repeatMode")).toInt() == 2);
}

TEST_CASE("Datensicherung: Einstellungen im Archiv — nur wenn gewaehlt, und sie kommen wieder heraus")
{
    const Ordner ordner;
    fuelle(ordner.quelle);
    const QJsonObject werte{{QStringLiteral("player/shuffle"), true},
                            {QStringLiteral("composer/muteProfile"), QStringLiteral("Weich")}};

    REQUIRE(ds::exportData(ordner.quelle, {{QStringLiteral("gradients")}, false}, werte, ordner.datei,
                           QStringLiteral("0.12.0"))
                .ok);
    CHECK_FALSE(ds::openFile(ordner.datei, ordner.ziel).hasSettings);

    REQUIRE(ds::exportData(ordner.quelle, {{QStringLiteral("gradients")}, true}, werte, ordner.datei,
                           QStringLiteral("0.12.0"))
                .ok);
    const ds::Content inhalt = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE(inhalt.ok);
    CHECK(inhalt.hasSettings);
    CHECK(inhalt.settings == werte);
    CHECK(inhalt.omitted == 0);

    // nur Einstellungen, kein Bereich: auch das ist eine Datei
    REQUIRE(ds::exportData(ordner.quelle, {{}, true}, werte, ordner.datei, QStringLiteral("0.12.0")).ok);
    const ds::Content nurEinstellungen = ds::openFile(ordner.datei, ordner.ziel);
    REQUIRE(nurEinstellungen.ok);
    CHECK(nurEinstellungen.areas.empty());
    CHECK(nurEinstellungen.hasSettings);
}
