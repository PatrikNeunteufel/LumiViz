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

void place(const QString& root, const QString& rel, const QByteArray& content)
{
    const QString filePath = QDir(root).filePath(rel);
    REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QByteArray read(const QString& root, const QString& rel)
{
    QFile file(QDir(root).filePath(rel));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<fehlt>");
}

bool exists(const QString& root, const QString& rel)
{
    return QFileInfo::exists(QDir(root).filePath(rel));
}

/// Ein Benutzerordner mit etwas in fuenf Bereichen — und mit Dateien, die
/// nie mitgehen duerfen.
void fill(const QString& root)
{
    place(root, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "neon");
    place(root, QStringLiteral("presets/visuals/superscope/Spiral 3.json"), "spiral");
    place(root, QStringLiteral("presets/smoothing/Weich.json"), "weich");
    place(root, QStringLiteral("presets/gradients/Sunset.json"), "sunset");
    place(root, QStringLiteral("nodepresets/simpleScope/Ring.json"), "ring");
    place(root, QStringLiteral("karaoke/test.lvkar"), "kar");
    place(root, QStringLiteral("karaoke/trails/Gl\u00fchen.lvtrail"), "trail");
    place(root, QStringLiteral("karaoke/current.lvkar"), "laufender stand");
    place(root, QStringLiteral("lyrics/Lied.lrc"), "[00:01.00]la");
    place(root, QStringLiteral("lyrics/offsets.json"), "{}");
    place(root, QStringLiteral("lyrics/notfound.json"), "{}");
    // nichts davon gehoert in einen Export
    place(root, QStringLiteral("session.m3u8"), "playlist");
    place(root, QStringLiteral("testaufnahmen/clip.mp4"), "video");
}

QStringList allAreas()
{
    QStringList ids;
    for (const ds::Area& range : ds::areas()) ids << range.id;
    return ids;
}

struct Folder
{
    QTemporaryDir tmp;
    QString source;  ///< der Benutzerordner, aus dem exportiert wird
    QString target;    ///< der Benutzerordner, in den importiert wird
    QString file;

    Folder()
    {
        REQUIRE(tmp.isValid());
        source = QDir(tmp.path()).filePath(QStringLiteral("quelle"));
        target = QDir(tmp.path()).filePath(QStringLiteral("ziel"));
        file = QDir(tmp.path()).filePath(QStringLiteral("sicherung.lvdata"));
        REQUIRE(QDir().mkpath(source));
        REQUIRE(QDir().mkpath(target));
    }
};

const ds::ImportArea* find(const ds::Content& content, const QString& id)
{
    for (const ds::ImportArea& range : content.areas)
        if (range.id == id) return &range;
    return nullptr;
}

}  // namespace

TEST_CASE("Data backup: the areas — fixed names; each with a folder; only the lyrics off at first")
{
    const auto& areas = ds::areas();
    // seit S167 dazu „Patterns" und „Tracks and clips" (Loop, Stufe 33, PE1-1 a); S137: „Chords" (Loop, Stufe 26a);
    // S123: „Kits" (Stufe 21a); S120: „Shapes" (Klang aus einer Form, Stufe 19a); S115: „Samples" (Loop, Stufe 11a)
    REQUIRE(areas.size() == 15);
    CHECK(ds::findArea(QStringLiteral("kits"))->folder == QStringList{QStringLiteral("kits")});
    CHECK(ds::findArea(QStringLiteral("chords"))->folder == QStringList{QStringLiteral("chords")});
    CHECK(ds::findArea(QStringLiteral("patterns"))->folder == QStringList{QStringLiteral("patterns")});
    CHECK(ds::findArea(QStringLiteral("tracks"))->folder == QStringList{QStringLiteral("tracks")});
    QStringList ids;
    for (const ds::Area& range : areas)
    {
        CAPTURE(range.id.toStdString());
        CHECK_FALSE(range.title.isEmpty());
        CHECK_FALSE(range.folder.isEmpty());
        CHECK_FALSE(ids.contains(range.id));
        ids << range.id;
        CHECK(range.initiallyOn == (range.id != QLatin1String("lyrics")));
        CHECK(ds::findArea(range.id) == &range);
    }
    CHECK(ds::findArea(QStringLiteral("gibt_es_nicht")) == nullptr);
    // kein Bereich nimmt die Testaufnahmen
    for (const ds::Area& range : areas) CHECK_FALSE(range.folder.contains(QStringLiteral("testaufnahmen")));
}

TEST_CASE("Data backup: collect — with subfolders; without current status and cache")
{
    const Folder folder;
    fill(folder.source);

    const auto visuals = ds::collect(folder.source, *ds::findArea(QStringLiteral("visuals")));
    REQUIRE(visuals.size() == 3);  // zwei unter visuals, eines unter smoothing
    CHECK(visuals[0].rel == QStringLiteral("presets/smoothing/Weich.json"));
    CHECK(visuals[1].rel == QStringLiteral("presets/visuals/equalizer/Neon bars.json"));
    CHECK(visuals[1].size == 4);
    CHECK(visuals[1].changed.isValid());

    const auto karaoke = ds::collect(folder.source, *ds::findArea(QStringLiteral("karaoke")));
    REQUIRE(karaoke.size() == 2);  // ohne current.lvkar
    for (const ds::File& file : karaoke) CHECK_FALSE(file.rel.endsWith(QStringLiteral("current.lvkar")));

    const auto lyrics = ds::collect(folder.source, *ds::findArea(QStringLiteral("lyrics")));
    REQUIRE(lyrics.size() == 2);  // der Text und die Versaetze, ohne notfound.json

    CHECK(ds::collect(folder.source, *ds::findArea(QStringLiteral("instruments"))).empty());  // Ordner fehlt
    CHECK(ds::collect(QString(), *ds::findArea(QStringLiteral("visuals"))).empty());
}

TEST_CASE("Data backup: export and import into an empty folder — everything arrives and nothing else")
{
    const Folder folder;
    fill(folder.source);

    const ds::ExportResult exported =
        ds::exportData(folder.source, {allAreas(), false}, {}, folder.file, QStringLiteral("0.12.0"));
    REQUIRE_MESSAGE(exported.ok, exported.errorText.toStdString());
    CHECK(exported.files == 9);
    CHECK(exported.areas == 5);

    const ds::Content content = ds::openFile(folder.file, folder.target);
    REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
    CHECK(content.version == ds::kVersion);
    CHECK(content.appVersion == QStringLiteral("0.12.0"));
    CHECK(content.exported.isValid());
    CHECK_FALSE(content.hasSettings);
    CHECK(content.omitted == 0);
    // nur die Bereiche, die in der Datei stecken, in der Reihenfolge des Dialogs
    REQUIRE(content.areas.size() == 5);
    CHECK(content.areas[0].id == QStringLiteral("visuals"));
    CHECK(content.areas[1].id == QStringLiteral("gradients"));
    CHECK(content.areas[2].id == QStringLiteral("nodepresets"));
    CHECK(content.areas[3].id == QStringLiteral("karaoke"));
    CHECK(content.areas[4].id == QStringLiteral("lyrics"));
    for (const ds::ImportArea& range : content.areas)
    {
        CHECK(range.takenCount() == 0);
        for (const ds::ImportFile& file : range.files) CHECK(file.state == ds::State::New);
    }

    const ds::ImportResult imported = ds::importData(folder.file, folder.target, {allAreas(), {}, {}});
    REQUIRE_MESSAGE(imported.ok, imported.errorText.toStdString());
    CHECK(imported.imported == 9);
    CHECK(imported.replaced + imported.renamed + imported.skipped + imported.same == 0);

    CHECK(read(folder.target, QStringLiteral("presets/visuals/equalizer/Neon bars.json")) == "neon");
    CHECK(read(folder.target, QStringLiteral("karaoke/trails/Gl\u00fchen.lvtrail")) == "trail");
    CHECK(read(folder.target, QStringLiteral("lyrics/offsets.json")) == "{}");
    CHECK_FALSE(exists(folder.target, QStringLiteral("karaoke/current.lvkar")));
    CHECK_FALSE(exists(folder.target, QStringLiteral("lyrics/notfound.json")));
    CHECK_FALSE(exists(folder.target, QStringLiteral("session.m3u8")));
    CHECK_FALSE(exists(folder.target, QStringLiteral("testaufnahmen")));

    // die Zeit der Datei kommt mit (ein Zip haelt sie auf zwei Sekunden genau)
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    CHECK(qAbs(QFileInfo(QDir(folder.source).filePath(neon))
                   .lastModified()
                   .secsTo(QFileInfo(QDir(folder.target).filePath(neon)).lastModified())) <= 2);
}

TEST_CASE("Data backup: only selected areas — in the export and in the import")
{
    const Folder folder;
    fill(folder.source);

    // Export: nur zwei Bereiche
    const auto exported = ds::exportData(folder.source, {{QStringLiteral("gradients"), QStringLiteral("karaoke")}, false},
                                           {}, folder.file, QStringLiteral("0.12.0"));
    REQUIRE(exported.ok);
    CHECK(exported.files == 3);
    const ds::Content content = ds::openFile(folder.file, folder.target);
    REQUIRE(content.ok);
    REQUIRE(content.areas.size() == 2);
    CHECK(find(content, QStringLiteral("visuals")) == nullptr);

    // Import: davon nur einer
    const auto imported = ds::importData(folder.file, folder.target, {{QStringLiteral("gradients")}, {}, {}});
    REQUIRE(imported.ok);
    CHECK(imported.imported == 1);
    CHECK(exists(folder.target, QStringLiteral("presets/gradients/Sunset.json")));
    CHECK_FALSE(exists(folder.target, QStringLiteral("karaoke")));

    // ein gewaehlter Bereich ohne Dateien ist kein Fehler: das Archiv traegt ihn nur nicht
    const auto empty = ds::exportData(folder.source, {{QStringLiteral("instruments")}, false}, {}, folder.file,
                                     QStringLiteral("0.12.0"));
    REQUIRE(empty.ok);
    CHECK(empty.files == 0);
    CHECK(ds::openFile(folder.file, folder.target).areas.empty());
}

TEST_CASE("Data backup: equal names — detected; equal bytes do not count (D7 a)")
{
    const Folder folder;
    fill(folder.source);
    REQUIRE(ds::exportData(folder.source, {allAreas(), false}, {}, folder.file, QStringLiteral("0.12.0")).ok);

    // am Ziel: eine Datei gleich, eine mit anderem Inhalt, eine eigene dazu
    place(folder.target, QStringLiteral("presets/gradients/Sunset.json"), "sunset");
    place(folder.target, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "meine fassung");
    place(folder.target, QStringLiteral("presets/visuals/equalizer/Nur hier.json"), "eigen");

    const ds::Content content = ds::openFile(folder.file, folder.target);
    REQUIRE(content.ok);
    const ds::ImportArea* gradients = find(content, QStringLiteral("gradients"));
    REQUIRE(gradients != nullptr);
    CHECK(gradients->takenCount() == 0);
    CHECK(gradients->files.front().state == ds::State::Same);

    const ds::ImportArea* visuals = find(content, QStringLiteral("visuals"));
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
    CHECK(read(folder.target, QStringLiteral("presets/visuals/equalizer/Neon bars.json")) == "meine fassung");
    CHECK_FALSE(exists(folder.target, QStringLiteral("nodepresets")));
}

TEST_CASE("Data backup: the three rules for the whole import")
{
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    const auto prepare = [&](const Folder& folder) {
        fill(folder.source);
        REQUIRE(ds::exportData(folder.source, {allAreas(), false}, {}, folder.file, QStringLiteral("0.12.0")).ok);
        place(folder.target, neon, "meine fassung");
        place(folder.target, QStringLiteral("presets/gradients/Sunset.json"), "sunset");  // gleich
    };

    SUBCASE("Keep mine: your own stays and the rest arrives")
    {
        const Folder folder;
        prepare(folder);
        const auto e = ds::importData(folder.file, folder.target, {allAreas(), ds::Rule::KeepMine, {}});
        REQUIRE(e.ok);
        CHECK(e.skipped == 1);
        CHECK(e.same == 1);
        CHECK(e.imported == 7);
        CHECK(e.replaced == 0);
        CHECK(e.renamed == 0);
        CHECK(read(folder.target, neon) == "meine fassung");
    }
    SUBCASE("Replace mine: the imported one replaces")
    {
        const Folder folder;
        prepare(folder);
        const auto e = ds::importData(folder.file, folder.target, {allAreas(), ds::Rule::Replace, {}});
        REQUIRE(e.ok);
        CHECK(e.replaced == 1);
        CHECK(e.same == 1);
        CHECK(e.imported == 7);
        CHECK(read(folder.target, neon) == "neon");
    }
    SUBCASE("Keep both: the imported one gets a number and your own stays")
    {
        const Folder folder;
        prepare(folder);
        const auto e = ds::importData(folder.file, folder.target, {allAreas(), ds::Rule::KeepBoth, {}});
        REQUIRE(e.ok);
        CHECK(e.renamed == 1);
        CHECK(e.same == 1);
        CHECK(read(folder.target, neon) == "meine fassung");
        CHECK(read(folder.target, QStringLiteral("presets/visuals/equalizer/Neon bars_2.json")) == "neon");

        // ist die _2 schon da, wird es die _3
        place(folder.target, neon, "wieder anders");
        const auto again = ds::importData(folder.file, folder.target, {allAreas(), ds::Rule::KeepBoth, {}});
        REQUIRE(again.ok);
        CHECK(again.renamed == 1);
        CHECK(read(folder.target, QStringLiteral("presets/visuals/equalizer/Neon bars_3.json")) == "neon");
    }
}

TEST_CASE("Data backup: Keep both — the new name is a name of its own and the program finds the file (S125; P6 a)")
{
    // Instrumente, Samples, Kits und Formen nennt ein Muster als `user:<name>`; der
    // Name darf nur a-z, Ziffern und `_` tragen (`istEigenerName`) — sonst uebergeht
    // das Programm die Datei (Publish_Konzept.md §2b)
    namespace lp = lumi::loop;
    const Folder folder;
    lp::Instrument theirs;
    theirs.title = QStringLiteral("Bass aus der Sicherung");
    lp::Instrument mine;
    mine.title = QStringLiteral("Mein Bass");
    REQUIRE(QDir().mkpath(QDir(folder.source).filePath(QStringLiteral("instruments"))));
    REQUIRE(QDir().mkpath(QDir(folder.target).filePath(QStringLiteral("instruments"))));
    REQUIRE(lp::saveInstrument(theirs, QDir(folder.source).filePath(QStringLiteral("instruments/bass.lvinst"))));
    REQUIRE(lp::saveInstrument(mine, QDir(folder.target).filePath(QStringLiteral("instruments/bass.lvinst"))));
    const QStringList other = {QStringLiteral("samples/kick.wav"), QStringLiteral("kits/rock.lvkit"),
                                QStringLiteral("contours/herz.lvcontour")};
    for (const QString& rel : other)
    {
        place(folder.source, rel, "aus der sicherung");
        place(folder.target, rel, "meine");
    }

    const QStringList ids = {QStringLiteral("instruments"), QStringLiteral("samples"), QStringLiteral("kits"),
                             QStringLiteral("shapes")};
    REQUIRE(ds::exportData(folder.source, {ids, false}, {}, folder.file, QStringLiteral("0.12.0")).ok);
    const auto e = ds::importData(folder.file, folder.target, {ids, ds::Rule::KeepBoth, {}});
    REQUIRE(e.ok);
    CHECK(e.renamed == 4);

    for (const QString& below : {QStringLiteral("instruments"), QStringLiteral("samples"), QStringLiteral("kits"),
                                 QStringLiteral("contours")})
    {
        const QStringList files = QDir(QDir(folder.target).filePath(below)).entryList(QDir::Files, QDir::Name);
        CHECK(files.size() == 2);
        for (const QString& file : files)
        {
            CAPTURE(file.toStdString());
            CHECK(lp::isOwnName(QFileInfo(file).completeBaseName()));
        }
    }

    // die Liste der eigenen Instrumente zeigt beide
    lp::setOwnInstrumentFolderForTests(QDir(folder.target).filePath(QStringLiteral("instruments")));
    struct Restore
    {
        ~Restore() { lumi::loop::setOwnInstrumentFolderForTests(QString()); }
    } back;
    QStringList title;
    for (const lp::Instrument& instrument : lp::ownInstruments()) title << instrument.title;
    title.sort();
    CHECK(title == QStringList{QStringLiteral("Bass aus der Sicherung"), QStringLiteral("Mein Bass")});
}

TEST_CASE("Data backup: decide per file — what is missing keeps your own")
{
    const Folder folder;
    fill(folder.source);
    REQUIRE(ds::exportData(folder.source, {allAreas(), false}, {}, folder.file, QStringLiteral("0.12.0")).ok);
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    const QString spiral = QStringLiteral("presets/visuals/superscope/Spiral 3.json");
    const QString ring = QStringLiteral("nodepresets/simpleScope/Ring.json");
    const QString sunset = QStringLiteral("presets/gradients/Sunset.json");
    for (const QString& rel : {neon, spiral, ring, sunset}) place(folder.target, rel, "meine");

    ds::ImportSelection choice{allAreas(), ds::Rule::PerFile, {}};
    choice.perFile[neon] = ds::Choice::Imported;
    choice.perFile[spiral] = ds::Choice::Both;
    choice.perFile[ring] = ds::Choice::Mine;
    // sunset steht nicht in der Liste

    const auto e = ds::importData(folder.file, folder.target, choice);
    REQUIRE(e.ok);
    CHECK(e.replaced == 1);
    CHECK(e.renamed == 1);
    CHECK(e.skipped == 2);
    CHECK(read(folder.target, neon) == "neon");
    CHECK(read(folder.target, spiral) == "meine");
    CHECK(read(folder.target, QStringLiteral("presets/visuals/superscope/Spiral 3_2.json")) == "spiral");
    CHECK(read(folder.target, ring) == "meine");
    CHECK(read(folder.target, sunset) == "meine");
}

TEST_CASE("Data backup: nameWithNumber — `_<number>` before the extension; the first free number (since S125; P6 a)")
{
    const auto never = [](const QString&) { return false; };
    CHECK(ds::nameWithNumber(QStringLiteral("a/b/Neon.json"), never) == QStringLiteral("a/b/Neon_2.json"));
    CHECK(ds::nameWithNumber(QStringLiteral("Neon.v2.json"), never) == QStringLiteral("Neon.v2_2.json"));
    CHECK(ds::nameWithNumber(QStringLiteral("a/ohne_endung"), never) == QStringLiteral("a/ohne_endung_2"));
    CHECK(ds::nameWithNumber(QStringLiteral("a/.versteckt"), never) == QStringLiteral("a/.versteckt_2"));
    const auto upToFour = [](const QString& name) {
        return name.contains(QStringLiteral("_2.")) || name.contains(QStringLiteral("_3.")) ||
               name.contains(QStringLiteral("_4."));
    };
    CHECK(ds::nameWithNumber(QStringLiteral("a/Neon.json"), upToFour) == QStringLiteral("a/Neon_5.json"));
    // ein langer eigener Name bleibt ein eigener Name: der Stamm wird auf 60 gekuerzt
    const QString longLength(64, QLatin1Char('b'));
    const QString fresh = ds::nameWithNumber(QStringLiteral("instruments/") + longLength + QStringLiteral(".lvinst"), never);
    CHECK(fresh == QStringLiteral("instruments/") + QString(60, QLatin1Char('b')) + QStringLiteral("_2.lvinst"));
    CHECK(lumi::loop::isOwnName(QFileInfo(fresh).completeBaseName()));
}

TEST_CASE("Data backup: an archive writes only into the folders of the areas")
{
    const Folder folder;
    using lumi::core::ZipEntry;
    const QByteArray manifest =
        QJsonDocument(QJsonObject{{QStringLiteral("format"), QLatin1String(ds::kFormat)},
                                  {QStringLiteral("version"), ds::kVersion},
                                  {QStringLiteral("appVersion"), QStringLiteral("0.12.0")}})
            .toJson();
    const std::vector<ZipEntry> malicious = {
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
    REQUIRE(lumi::core::writeZip(folder.file, malicious));

    const ds::Content content = ds::openFile(folder.file, folder.target);
    REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
    CHECK(content.omitted == 8);
    REQUIRE(content.areas.size() == 1);
    CHECK(content.areas.front().files.size() == 1);

    const auto e = ds::importData(folder.file, folder.target, {allAreas(), ds::Rule::Replace, {}});
    REQUIRE(e.ok);
    CHECK(e.imported == 1);
    CHECK(read(folder.target, QStringLiteral("presets/gradients/Gut.json")) == "gut");
    // sonst liegt im ganzen Wegwerf-Ordner nichts Neues: nur die Sicherung, `quelle` und `ziel`
    CHECK(QDir(folder.tmp.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size() == 3);
    CHECK(QDir(folder.target).entryList(QDir::AllEntries | QDir::NoDotAndDotDot) == QStringList{QStringLiteral("presets")});
    CHECK(QDir(QDir(folder.target).filePath(QStringLiteral("presets/gradients")))
              .entryList(QDir::Files) == QStringList{QStringLiteral("Gut.json")});
}

TEST_CASE("Data backup: foreign; newer and broken files are rejected and reported")
{
    const Folder folder;
    using lumi::core::ZipEntry;

    SUBCASE("not a zip")
    {
        place(folder.tmp.path(), QStringLiteral("sicherung.lvdata"), "kein archiv");
        const ds::Content content = ds::openFile(folder.file, folder.target);
        CHECK_FALSE(content.ok);
        CHECK_FALSE(content.errorText.isEmpty());
        CHECK_FALSE(ds::importData(folder.file, folder.target, {allAreas(), {}, {}}).ok);
    }
    SUBCASE("a zip without a manifest")
    {
        REQUIRE(lumi::core::writeZip(folder.file, {{QStringLiteral("data/presets/gradients/A.json"), "a", {}}}));
        CHECK_FALSE(ds::openFile(folder.file, folder.target).ok);
        CHECK_FALSE(ds::importData(folder.file, folder.target, {allAreas(), {}, {}}).ok);
        CHECK_FALSE(exists(folder.target, QStringLiteral("presets")));
    }
    SUBCASE("another format")
    {
        REQUIRE(lumi::core::writeZip(
            folder.file, {{QStringLiteral("manifest.json"), R"({"format":"etwas-anderes","version":1})", {}}}));
        CHECK_FALSE(ds::openFile(folder.file, folder.target).ok);
    }
    SUBCASE("a newer version: the message names the LumiViz version")
    {
        const QByteArray manifest =
            QJsonDocument(QJsonObject{{QStringLiteral("format"), QLatin1String(ds::kFormat)},
                                      {QStringLiteral("version"), ds::kVersion + 1},
                                      {QStringLiteral("appVersion"), QStringLiteral("9.9.9")}})
                .toJson();
        REQUIRE(lumi::core::writeZip(folder.file,
                                        {{QStringLiteral("manifest.json"), manifest, {}},
                                         {QStringLiteral("data/presets/gradients/A.json"), "a", {}}}));
        const ds::Content content = ds::openFile(folder.file, folder.target);
        CHECK_FALSE(content.ok);
        CHECK(content.errorText.contains(QStringLiteral("9.9.9")));
        CHECK_FALSE(ds::importData(folder.file, folder.target, {allAreas(), {}, {}}).ok);
        CHECK_FALSE(exists(folder.target, QStringLiteral("presets")));
    }
    SUBCASE("without a user folder nothing is imported")
    {
        fill(folder.source);
        REQUIRE(ds::exportData(folder.source, {allAreas(), false}, {}, folder.file, QStringLiteral("0.12.0")).ok);
        CHECK_FALSE(ds::importData(folder.file, QString(), {allAreas(), {}, {}}).ok);
    }
}

TEST_CASE("Data backup: the settings — only what may go along; there and back")
{
    // die Liste (Datenablage_Konzept.md §4a)
    for (const char* with : {"shortcuts/view.screenshot", "effectPalette/favorites", "effectPalette/recent",
                            "instrumentPalette/favorites", "instrumentPalette/recent",
                            "presets/chain/favorites", "presets/karaoke/favorites", "player/shuffle",
                            "composer/atEnd", "composer/muteProfile", "milkdrop/pufferWechsel", "editor/indentWidth",
                            "lyrics/onlineSearch", "karaoke/enabled", "loop/drumRightClickDeletes",
                            "configpanel/preview/equalizer/stage:1"})
    {
        CAPTURE(with);
        CHECK(ds::isSettingIncluded(QString::fromLatin1(with)));
    }
    for (const char* without : {"shadertoy/apiKey", "DockManager/State", "panels/loop/geometry", "effectPalette/geometry",
                             "karaoke/trailSplitter", "loop/lastDir", "loop/lastFile", "composer/lastDir",
                             "effectPalette/presetGroupDir", "editor/shaderFileDir/isffilter", "import/imageSearchDir", "import/searchDirs",
                             "screenshot/baseDir", "player/resumeFile", "player/resumePositionMs",
                             "composer/session/file", "playlist/sessionIndex", "presets/chain/current",
                             "presets/chain/recent", "karaoke/currentPreset", "ui/lastVisualizer",
                             "data/bundledFromProjectFirst", "panels/import_browser/lastPreset",
                             "instrumentPalette/geometry", "etwas/neues"})
    {
        CAPTURE(without);
        CHECK_FALSE(ds::isSettingIncluded(QString::fromLatin1(without)));
    }

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    QSettings source(QDir(tmp.path()).filePath(QStringLiteral("quelle.ini")), QSettings::IniFormat);
    source.setValue(QStringLiteral("player/shuffle"), true);
    source.setValue(QStringLiteral("composer/newClipSeconds"), 12);
    source.setValue(QStringLiteral("composer/rowHeightPercent"), 87.5);
    source.setValue(QStringLiteral("composer/muteProfile"), QStringLiteral("Weich"));
    source.setValue(QStringLiteral("presets/chain/favorites"),
                    QStringList{QStringLiteral("D:/Presets/a.lvfx"), QStringLiteral("D:/Presets/b \u00fc.lvfx")});
    source.setValue(QStringLiteral("shortcuts/view.screenshot"), QStringLiteral("Ctrl+P"));
    source.setValue(QStringLiteral("shadertoy/apiKey"), QStringLiteral("GEHEIM"));
    source.setValue(QStringLiteral("loop/lastDir"), QStringLiteral("D:/Loops"));
    source.setValue(QStringLiteral("DockManager/State"), QByteArray("\x01\x02\x03", 3));

    const QJsonObject values = ds::readSettings(source);
    CHECK(values.size() == 6);
    CHECK_FALSE(values.contains(QStringLiteral("shadertoy/apiKey")));
    CHECK_FALSE(values.contains(QStringLiteral("loop/lastDir")));
    CHECK_FALSE(values.contains(QStringLiteral("DockManager/State")));
    // der Schluessel steht auch nicht als Text im JSON
    CHECK_FALSE(QJsonDocument(values).toJson().contains("GEHEIM"));

    // ein Import, in dem jemand mehr untergebracht hat, setzt trotzdem nur die Liste
    QJsonObject smuggledIn = values;
    smuggledIn.insert(QStringLiteral("shadertoy/apiKey"), QStringLiteral("FREMD"));
    smuggledIn.insert(QStringLiteral("loop/lastDir"), QStringLiteral("X:/fremd"));
    QSettings target(QDir(tmp.path()).filePath(QStringLiteral("ziel.ini")), QSettings::IniFormat);
    target.setValue(QStringLiteral("shadertoy/apiKey"), QStringLiteral("MEINER"));
    target.setValue(QStringLiteral("player/shuffle"), false);
    target.setValue(QStringLiteral("player/repeatMode"), 2);  // steht nicht im Import: bleibt
    CHECK(ds::writeSettings(target, smuggledIn) == 6);

    CHECK(target.value(QStringLiteral("player/shuffle")).toBool() == true);
    CHECK(target.value(QStringLiteral("composer/newClipSeconds")).toInt() == 12);
    CHECK(target.value(QStringLiteral("composer/rowHeightPercent")).toDouble() == doctest::Approx(87.5));
    CHECK(target.value(QStringLiteral("composer/muteProfile")).toString() == QStringLiteral("Weich"));
    CHECK(target.value(QStringLiteral("presets/chain/favorites")).toStringList() ==
          QStringList{QStringLiteral("D:/Presets/a.lvfx"), QStringLiteral("D:/Presets/b \u00fc.lvfx")});
    CHECK(target.value(QStringLiteral("shortcuts/view.screenshot")).toString() == QStringLiteral("Ctrl+P"));
    CHECK(target.value(QStringLiteral("shadertoy/apiKey")).toString() == QStringLiteral("MEINER"));
    CHECK_FALSE(target.contains(QStringLiteral("loop/lastDir")));
    CHECK(target.value(QStringLiteral("player/repeatMode")).toInt() == 2);
}

TEST_CASE("Data backup: settings in the archive — only if selected and they come out again")
{
    const Folder folder;
    fill(folder.source);
    const QJsonObject values{{QStringLiteral("player/shuffle"), true},
                            {QStringLiteral("composer/muteProfile"), QStringLiteral("Weich")}};

    REQUIRE(ds::exportData(folder.source, {{QStringLiteral("gradients")}, false}, values, folder.file,
                           QStringLiteral("0.12.0"))
                .ok);
    CHECK_FALSE(ds::openFile(folder.file, folder.target).hasSettings);

    REQUIRE(ds::exportData(folder.source, {{QStringLiteral("gradients")}, true}, values, folder.file,
                           QStringLiteral("0.12.0"))
                .ok);
    const ds::Content content = ds::openFile(folder.file, folder.target);
    REQUIRE(content.ok);
    CHECK(content.hasSettings);
    CHECK(content.settings == values);
    CHECK(content.omitted == 0);

    // nur Einstellungen, kein Bereich: auch das ist eine Datei
    REQUIRE(ds::exportData(folder.source, {{}, true}, values, folder.file, QStringLiteral("0.12.0")).ok);
    const ds::Content settingsOnly = ds::openFile(folder.file, folder.target);
    REQUIRE(settingsOnly.ok);
    CHECK(settingsOnly.areas.empty());
    CHECK(settingsOnly.hasSettings);
}
