/**
 ****************************************************************************************
 * @file   test_SongtextQuelle.cpp
 * @brief  Suchreihenfolge der Songtext-Quellen (Entscheid Patrik 2a, S86)
 *
 * @details
 * Synchron vor unsynchron, nah am Song vor fern — geprueft an echten Dateien in
 * einem Wegwerf-Ordner. Der Benutzerordner ist ein Parameter, der Test fasst
 * den echten nicht an.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/LyricsOnline.hpp"
#include "audio/LyricsSource.hpp"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>

#include <vector>

using lumi::audio::findLyrics;

namespace
{
void write(const QString& filePath, const char* content)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(content);
}

const char* kSync = "[00:01.00]synchron\n";
const char* kPlain = "unsynchron\n";
}  // namespace

TEST_CASE("LyricsSource: order — synced before unsynced; near before far")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString music = tmp.path() + "/musik";
    const QString userFolder = tmp.path() + "/nutzer";
    QDir().mkpath(music);

    TrackInfo t;
    t.filePath = music + "/07 - Blue Monday.mp3";
    t.title = "Blue Monday";
    t.artist = "New Order";
    const QString beside = music + "/07 - Blue Monday";
    const QString remote = userFolder + "/New Order - Blue Monday";

    // nichts da
    CHECK(findLyrics(t, userFolder).empty());

    // 6: .txt im Benutzerordner
    write(remote + ".txt", kPlain);
    CHECK(findLyrics(t, userFolder).source == "user folder: New Order - Blue Monday.txt");
    CHECK_FALSE(findLyrics(t, userFolder).synced);
    // 5: .txt neben dem Song schlaegt 6
    write(beside + ".txt", kPlain);
    CHECK(findLyrics(t, userFolder).source == "07 - Blue Monday.txt");
    // 4: eingebettet unsynchron schlaegt 5
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, userFolder).source == "embedded");
    // 3: .lrc im Benutzerordner (mit Zeit) schlaegt alles Unsynchrone
    write(remote + ".lrc", kSync);
    CHECK(findLyrics(t, userFolder).source == "user folder: New Order - Blue Monday.lrc");
    CHECK(findLyrics(t, userFolder).synced);
    // 2: .lrc neben dem Song schlaegt 3
    write(beside + ".lrc", kSync);
    CHECK(findLyrics(t, userFolder).source == "07 - Blue Monday.lrc");
    // der Fund aus einer Datei nennt ihren Pfad (Knopf „Open folder" im Editor) …
    CHECK(QString::fromStdString(findLyrics(t, userFolder).file) ==
          QFileInfo(beside + ".lrc").absoluteFilePath());
    // 1: eingebettet synchron schlaegt 2
    t.lyricsSynced = "[00:02.00]sylt\n";
    CHECK(findLyrics(t, userFolder).source == "embedded (synced)");
    // … eingebetteter Text hat keine Datei
    CHECK(findLyrics(t, userFolder).file.empty());
}

TEST_CASE("LyricsSource: synced is what carries timestamps — not the extension")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.flac";
    t.title = "Lied";

    // eine .lrc OHNE Zeitmarken ist unsynchron und verliert gegen eingebetteten Text
    write(tmp.path() + "/lied.lrc", kPlain);
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, QString()).source == "embedded");
    // ohne eingebetteten Text wird sie als unsynchroner Text genommen
    t.lyricsPlain.clear();
    CHECK(findLyrics(t, QString()).source == "lied.lrc");
    CHECK_FALSE(findLyrics(t, QString()).synced);
    // ein eingebetteter Fliesstext MIT Zeitmarken gilt als synchron
    t.lyricsPlain = "[00:03.00]mit Zeit\n";
    CHECK(findLyrics(t, QString()).synced);
    CHECK(findLyrics(t, QString()).source == "embedded (synced)");
}

TEST_CASE("LyricsSource: name in the user folder and saving")
{
    TrackInfo t;
    t.title = "What/Ever: Now?";
    t.artist = "AC/DC";
    CHECK(lumi::audio::lyricsName(t) == "AC_DC - What_Ever_ Now_");
    t.artist.clear();
    CHECK(lumi::audio::lyricsName(t) == "What_Ever_ Now_");
    t.title.clear();
    CHECK(lumi::audio::lyricsName(t).isEmpty());

    // Speichern und ueber die Suche wiederfinden (der Weg des Online-Funds
    // und eines spaeteren Nachsynchronisierens)
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo song;
    song.filePath = tmp.path() + "/x.mp3";
    song.title = "Titel";
    song.artist = "Wer";
    auto text = lumi::multieffect::lyrics::readLrc("[00:05.00]eins\n[00:09.50]zwei\n");
    const QString target = tmp.path() + "/nutzer/" + lumi::audio::lyricsName(song) + ".lrc";
    REQUIRE(lumi::audio::saveLyrics(text, target));
    const auto found = findLyrics(song, tmp.path() + "/nutzer");
    REQUIRE(found.rows.size() == 2);
    CHECK(found.synced);
    CHECK(found.rows[1].timeMs == 9500);
}

// --- Online-Abruf (Entscheide 3a/4a): Anfrage, Antwort, Speicherort — ohne Netz

TEST_CASE("LyricsOnline: request only with title AND artist; duration in seconds")
{
    TrackInfo t;
    t.title = "I Want to Live";
    CHECK(lumi::audio::lrclibUrl(t).isEmpty());  // Interpret fehlt: gar nicht fragen
    t.artist = "Borislav Slavov";
    t.album = "Baldur's Gate 3";
    t.durationMs = 233400;
    const QString url = lumi::audio::lrclibUrl(t).toString(QUrl::FullyEncoded);
    CHECK(url.startsWith("https://lrclib.net/api/get?"));
    CHECK(url.contains("track_name=I%20Want%20to%20Live"));
    CHECK(url.contains("artist_name=Borislav%20Slavov"));
    CHECK(url.contains("duration=233"));
    // Sonderzeichen: & und + duerfen die Anfrage nicht zerlegen
    t.title = "Rock & Roll + More";
    const QString u2 = lumi::audio::lrclibUrl(t).toString(QUrl::FullyEncoded);
    CHECK(u2.contains("track_name=Rock%20%26%20Roll%20%2B%20More"));
    // Dauer ausserhalb 1..3600 s wird weggelassen statt abgewiesen
    t.durationMs = 4000 * 1000;
    CHECK_FALSE(lumi::audio::lrclibUrl(t).toString().contains("duration="));
}

TEST_CASE("LyricsOnline: reply — synced before unsynced; instrumental is empty")
{
    using lumi::audio::lyricsFromLrclib;
    const auto both = lyricsFromLrclib(
        R"({"id":3396226,"instrumental":false,"plainLyrics":"eins\nzwei\n",)"
        R"("syncedLyrics":"[00:17.12] eins\n[00:21.00] zwei\n"})");
    REQUIRE(both.rows.size() == 2);
    CHECK(both.synced);
    CHECK(both.rows[0].timeMs == 17120);
    CHECK(both.rows[0].text == "eins");
    CHECK(both.source == "LRCLIB");
    // Herkunft fuer die Datei: Dienst und Kennung (das Datum haengt der Abruf an)
    CHECK(both.origin == "LRCLIB id 3396226");
    // gespeichert und ueber die lokale Suche wiedergefunden, traegt der Text den
    // Vermerk weiter — auch nach einem Neustart ist die Herkunft bekannt
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        TrackInfo song;
        song.filePath = tmp.path() + "/x.mp3";
        song.title = "Titel";
        song.artist = "Wer";
        REQUIRE(lumi::audio::saveLyrics(both, tmp.path() + "/Wer - Titel.lrc"));
        const auto found = findLyrics(song, tmp.path());
        CHECK(found.origin == "LRCLIB id 3396226");
        CHECK(found.rows.size() == 2);
    }

    const auto textOnly = lyricsFromLrclib(
        R"({"instrumental":false,"plainLyrics":"eins\nzwei\n","syncedLyrics":null})");
    CHECK_FALSE(textOnly.synced);
    CHECK(textOnly.rows.size() == 2);

    CHECK(lyricsFromLrclib(R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})")
              .empty());
    CHECK(lyricsFromLrclib(R"({"message":"Failed to find specified track","statusCode":404})")
              .empty());
    CHECK(lyricsFromLrclib("kein json").empty());
}

TEST_CASE("LyricsOnline: storage place by the setting; alternative when the folder is locked")
{
    using lumi::audio::LyricsStore;
    using lumi::audio::lyricsTarget;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/07 - Lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    QDir().mkpath(tmp.path() + "/musik");
    const QString userFolder = tmp.path() + "/nutzer";

    // Vorgabe Benutzerordner: Name aus Interpret und Titel; synchron .lrc, sonst .txt
    CHECK(lyricsTarget(t, true, LyricsStore::UserFolder, userFolder) ==
          userFolder + "/Wer - Lied.lrc");
    CHECK(lyricsTarget(t, false, LyricsStore::UserFolder, userFolder) ==
          userFolder + "/Wer - Lied.txt");
    // neben dem Song: der Name des Songs
    bool usedFallback = true;
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, userFolder, &usedFallback) ==
          tmp.path() + "/musik/07 - Lied.lrc");
    CHECK_FALSE(usedFallback);
    // Ordner des Songs gibt es nicht (nicht beschreibbar): Benutzerordner, gemeldet
    t.filePath = tmp.path() + "/gibt-es-nicht/07 - Lied.mp3";
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, userFolder, &usedFallback) ==
          userFolder + "/Wer - Lied.lrc");
    CHECK(usedFallback);
}

// --- S87: Alternativen, Uebernehmen, Sperrliste (Wunsch Patrik)

TEST_CASE("LyricsOnline: search — free terms; candidates with duration and text")
{
    using lumi::audio::lrclibSearchUrl;
    CHECK(lrclibSearchUrl("", "Wer").isEmpty());  // ohne Titel keine Suche
    const QString url = lrclibSearchUrl("Gettin' Over You", "David Guetta")
                            .toString(QUrl::FullyEncoded);
    CHECK(url.startsWith("https://lrclib.net/api/search?"));
    CHECK(url.contains("track_name=Gettin'%20Over%20You"));
    CHECK(url.contains("artist_name=David%20Guetta"));
    CHECK_FALSE(lrclibSearchUrl("Nur Titel", "").toString().contains("artist_name"));

    const auto k = lumi::audio::candidatesFromLrclib(
        R"([{"id":11,"trackName":"Lied","artistName":"Wer","albumName":"Eins","duration":181.4,)"
        R"("instrumental":false,"plainLyrics":"a\nb\n","syncedLyrics":"[00:01.00] a\n[00:02.00] b\n"},)"
        R"({"id":12,"trackName":"Lied - Remix","artistName":"Wer","albumName":"Zwei","duration":240,)"
        R"("instrumental":false,"plainLyrics":"a\n","syncedLyrics":null},)"
        R"({"id":13,"trackName":"Lied","artistName":"Wer","albumName":"Drei","duration":200,)"
        R"("instrumental":true,"plainLyrics":null,"syncedLyrics":null},)"
        R"({"trackName":"ohne Kennung"}])");
    REQUIRE(k.size() == 3);  // der Eintrag ohne Kennung faellt weg
    CHECK(k[0].id == 11);
    CHECK(k[0].album == "Eins");
    CHECK(k[0].durationSec == 181);
    CHECK(k[0].text.synced);
    CHECK(k[0].text.origin == "LRCLIB id 11");
    CHECK_FALSE(k[1].text.synced);
    CHECK(k[1].text.rows.size() == 1);
    CHECK(k[2].instrumental);
    CHECK(k[2].text.empty());
    CHECK(lumi::audio::candidatesFromLrclib("kein json").empty());

    CHECK(lumi::audio::lrclibId("LRCLIB id 3396226, fetched 2026-10-01") == 3396226);
    CHECK(lumi::audio::lrclibId("LRCLIB") == 0);
    CHECK(lumi::audio::lrclibId("") == 0);
}

TEST_CASE("LyricsOnline: applying replaces the fetched version but never an own file")
{
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/07 - Lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    // zuerst eine synchrone Fassung, dann eine unsynchrone: die alte .lrc muss
    // weg, sonst gewoenne sie in der Suchreihenfolge gegen die neue .txt
    ly::Lyrics sync = ly::readLrc("[00:01.00]falsch\n");
    sync.origin = "LRCLIB id 1";
    const ly::Lyrics first = lumi::audio::applyLyrics(t, sync, userFolder);
    CHECK(QFile::exists(userFolder + "/Wer - Lied.lrc"));
    CHECK(first.file == (userFolder + "/Wer - Lied.lrc").toStdString());
    CHECK(first.origin.starts_with("LRCLIB id 1, fetched "));

    ly::Lyrics plain = ly::readLrc("richtig\n");
    plain.origin = "LRCLIB id 2";
    const ly::Lyrics second = lumi::audio::applyLyrics(t, plain, userFolder);
    CHECK(QFile::exists(userFolder + "/Wer - Lied.txt"));
    CHECK_FALSE(QFile::exists(userFolder + "/Wer - Lied.lrc"));
    CHECK(findLyrics(t, userFolder).rows.at(0).text == "richtig");
    CHECK(second.source == "LRCLIB, saved: Wer - Lied.txt");

    // eine SELBST angelegte .lrc (ohne Vermerk) bleibt liegen
    QFile::remove(userFolder + "/Wer - Lied.txt");
    write(userFolder + "/Wer - Lied.lrc", kSync);
    (void)lumi::audio::applyLyrics(t, plain, userFolder);
    CHECK(QFile::exists(userFolder + "/Wer - Lied.lrc"));
}

TEST_CASE("LyricsOnline: Wrong lyrics — file gone; id blocked; the fetch no longer takes it")
{
    namespace ly = lumi::multieffect::lyrics;
    using lumi::audio::LyricsFetch;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    CHECK(lumi::audio::lyricsBlockList(userFolder).empty());
    ly::Lyrics s = ly::readLrc("[00:01.00]falsch\n");
    s.origin = "LRCLIB id 7";
    const ly::Lyrics fetched = lumi::audio::applyLyrics(t, s, userFolder);
    REQUIRE(QFile::exists(QString::fromStdString(fetched.file)));

    REQUIRE(lumi::audio::discardLyrics(t, fetched.origin, fetched.file, userFolder));
    CHECK_FALSE(QFile::exists(QString::fromStdString(fetched.file)));
    CHECK(lumi::audio::lyricsBlocked(7, userFolder));
    const auto list = lumi::audio::lyricsBlockList(userFolder);
    REQUIRE(list.size() == 1);
    CHECK(list[0].id == 7);
    CHECK(list[0].title == "Wer - Lied");
    lumi::audio::blockLyrics(7, "doppelt", userFolder);  // kein zweiter Eintrag
    CHECK(lumi::audio::lyricsBlockList(userFolder).size() == 1);

    // der selbsttaetige Abruf liefert denselben Eintrag: nicht wieder nehmen
    lumi::audio::LyricsOnline online;
    online.setUserFolder(userFolder);
    LyricsFetch status = LyricsFetch::Idle;
    int findings = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch z) { status = z; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const ly::Lyrics&, const QString&) { ++findings; });
    const QByteArray response =
        R"({"id":7,"instrumental":false,"plainLyrics":"falsch\n","syncedLyrics":null})";
    online.response(t, 200, -1, response);
    CHECK(findings == 0);
    // gesperrt: die Suche koennte eine andere Fassung kennen — zweite Stufe
    CHECK(status == LyricsFetch::Loading);
    // … sie liefert nur denselben, gesperrten Eintrag: nichts
    online.response(t, 200, -1, "[" + response + "]");
    CHECK(findings == 0);
    CHECK(status == LyricsFetch::NotFound);
    CHECK_FALSE(QFile::exists(userFolder + "/Wer - Lied.txt"));

    // freigegeben (Settings → Audio): er kommt wieder
    lumi::audio::unblockLyrics(7, userFolder);
    CHECK_FALSE(lumi::audio::lyricsBlocked(7, userFolder));
    online.search(TrackInfo{});  // neuer Anlauf: wieder erste Stufe
    online.response(t, 200, -1, response);
    CHECK(findings == 1);

    // eine eigene Datei (ohne Vermerk) wird nie verworfen
    write(userFolder + "/eigen.lrc", kSync);
    CHECK_FALSE(lumi::audio::discardLyrics(t, "", (userFolder + "/eigen.lrc").toStdString(),
                                              userFolder));
    CHECK(QFile::exists(userFolder + "/eigen.lrc"));
}

// S87, Befund Patrik: „Try (Video Version)" von „Schiller feat. Nadia Ali" fand
// der Dienst nie — ohne die Zusaetze schon. Zweite Stufe: Suche ohne sie,
// uebernommen wird nur ein Eintrag mit passender Dauer.
TEST_CASE("LyricsOnline: not found -> search without additions; only with a matching duration")
{
    using lumi::audio::LyricsFetch;
    using lumi::audio::lyricsArtistWithoutExtra;
    using lumi::audio::lyricsTitleWithoutExtra;
    CHECK(lyricsTitleWithoutExtra("Try (Video Version)") == "Try");
    CHECK(lyricsTitleWithoutExtra("Creep [live]") == "Creep");
    CHECK(lyricsTitleWithoutExtra("Gettin' Over (Feat. Chris Willis) (Remix)") == "Gettin' Over");
    CHECK(lyricsTitleWithoutExtra("Lied") == "Lied");
    CHECK(lyricsTitleWithoutExtra("(Intro)") == "(Intro)");  // sonst bliebe nichts
    CHECK(lyricsArtistWithoutExtra("Schiller feat. Nadia Ali") == "Schiller");
    CHECK(lyricsArtistWithoutExtra("David Guetta ft Akon") == "David Guetta");
    CHECK(lyricsArtistWithoutExtra("Republica;Jonny Male;Dave Arch") == "Republica");
    CHECK(lyricsArtistWithoutExtra("Daft Punk") == "Daft Punk");
    CHECK(lyricsArtistWithoutExtra("Featherstone") == "Featherstone");  // kein „feat"
    CHECK(lyricsArtistWithoutExtra("Earth, Wind & Fire") == "Earth, Wind & Fire");

    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Try (Video Version)";
    t.artist = "Schiller feat. Nadia Ali";
    t.durationMs = 215000;

    lumi::audio::LyricsOnline online;
    online.setUserFolder(userFolder);
    LyricsFetch status = LyricsFetch::Idle;
    lumi::multieffect::lyrics::Lyrics foundItem;
    int findings = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch z) { status = z; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const lumi::multieffect::lyrics::Lyrics& s,
                         const QString&) {
                         ++findings;
                         foundItem = s;
                     });

    const QByteArray search =
        R"([{"id":21,"trackName":"Try","artistName":"Schiller","albumName":"Remix","duration":420,)"
        R"("instrumental":false,"plainLyrics":"remix\n","syncedLyrics":null},)"
        R"({"id":22,"trackName":"Try","artistName":"Schiller","albumName":"Single","duration":214,)"
        R"("instrumental":false,"plainLyrics":"single\n","syncedLyrics":null},)"
        R"({"id":23,"trackName":"Try","artistName":"Schiller","albumName":"Album","duration":216,)"
        R"("instrumental":false,"plainLyrics":"album\n","syncedLyrics":"[00:01.00] album\n"}])";

    // 404 zum vollen Titel: nicht aufgeben, sondern ohne Zusaetze suchen
    online.response(t, 404, -1, QByteArray());
    CHECK(status == LyricsFetch::Loading);
    CHECK(findings == 0);
    // die Suche: Remix (420 s) faellt durch, von den passenden gewinnt die synchrone
    online.response(t, 200, -1, search);
    REQUIRE(findings == 1);
    CHECK(status == LyricsFetch::Found);
    CHECK(lumi::audio::lrclibId(foundItem.origin) == 23);
    CHECK(foundItem.synced);

    // keine Fassung mit passender Dauer: nichts uebernehmen — das entscheidet der Mensch
    TrackInfo longLength = t;
    longLength.filePath = tmp.path() + "/y.mp3";
    longLength.durationMs = 300000;
    online.search(TrackInfo{});
    online.response(longLength, 404, -1, QByteArray());
    online.response(longLength, 200, -1, search);
    CHECK(findings == 1);
    CHECK(status == LyricsFetch::NotFound);

    // ein Titel OHNE Zusaetze: 404 bleibt 404, keine zweite Anfrage
    TrackInfo simple = t;
    simple.title = "Try";
    simple.artist = "Schiller";
    online.search(TrackInfo{});
    online.response(simple, 404, -1, QByteArray());
    CHECK(status == LyricsFetch::NotFound);
}

// S87, Befund Patrik: derselbe Song auf zwei Alben („feat." gegen „Feat." —
// unter Windows derselbe Dateiname). Wer fuer die eine Fassung einen Text
// waehlte, ueberschrieb den der anderen; beim naechsten Laden stand wieder
// der alte da. Die Dauer in der Datei haelt die Fassungen auseinander.
TEST_CASE("LyricsSource: two versions of a song no longer share the name")
{
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    TrackInfo brief;
    brief.filePath = tmp.path() + "/a/lied.mp3";
    brief.title = "Lied (feat. X)";
    brief.artist = "Wer";
    brief.durationMs = 181000;
    TrackInfo longLength = brief;
    longLength.filePath = tmp.path() + "/b/lied.mp3";
    longLength.title = "Lied (Feat. X)";
    longLength.durationMs = 242000;

    ly::Lyrics a = ly::readLrc("[00:01.00]kurze Fassung\n");
    a.origin = "LRCLIB id 1";
    ly::Lyrics b = ly::readLrc("[00:01.00]lange Fassung\n");
    b.origin = "LRCLIB id 2";

    // die erste bekommt den gemeinsamen Namen, mit ihrer Dauer in der Datei
    const ly::Lyrics firstFile = lumi::audio::applyLyrics(brief, a, userFolder);
    CHECK(QFileInfo(QString::fromStdString(firstFile.file)).fileName() ==
          "Wer - Lied (feat. X).lrc");
    CHECK(findLyrics(brief, userFolder).lengthMs == 181000);
    // fuer die zweite gilt diese Datei NICHT (61 s Unterschied) …
    CHECK(findLyrics(longLength, userFolder).empty());
    // … und ihr Text landet unter dem Namen der Fassung
    const ly::Lyrics secondFile = lumi::audio::applyLyrics(longLength, b, userFolder);
    CHECK(QFileInfo(QString::fromStdString(secondFile.file)).fileName() ==
          "Wer - Lied (Feat. X) [4-02].lrc");
    CHECK(findLyrics(brief, userFolder).rows.at(0).text == "kurze Fassung");
    CHECK(findLyrics(longLength, userFolder).rows.at(0).text == "lange Fassung");

    // eine neue Wahl fuer die lange Fassung laesst die kurze unberuehrt
    ly::Lyrics c = ly::readLrc("[00:01.00]bessere lange Fassung\n");
    c.origin = "LRCLIB id 3";
    (void)lumi::audio::applyLyrics(longLength, c, userFolder);
    CHECK(findLyrics(brief, userFolder).rows.at(0).text == "kurze Fassung");
    CHECK(findLyrics(longLength, userFolder).rows.at(0).text == "bessere lange Fassung");

    // gleiche Dauer (±2,5 s) = dieselbe Aufnahme: sie teilen sich den Text
    TrackInfo twin = brief;
    twin.filePath = tmp.path() + "/c/lied.mp3";
    twin.durationMs = 182500;
    CHECK(findLyrics(twin, userFolder).rows.at(0).text == "kurze Fassung");

    // eine Datei OHNE Dauerangabe (selbst angelegt, aelter) gilt fuer alle
    write(userFolder + "/Wer - Anderes.lrc", kSync);
    TrackInfo x;
    x.filePath = tmp.path() + "/x.mp3";
    x.title = "Anderes";
    x.artist = "Wer";
    x.durationMs = 99000;
    CHECK(lumi::audio::lyricsFit(findLyrics(x, userFolder), x));
    CHECK_FALSE(findLyrics(x, userFolder).empty());
}

// --- S87: der Dienst antwortet oft mit 503 „gleich noch einmal" — ohne
// Wiederholung erschien der Text erst beim naechsten Abspielen

TEST_CASE("LyricsOnline: the waiting time grows; Retry-After has priority; after five it is over")
{
    using lumi::audio::lyricsWaitTimeMs;
    CHECK(lyricsWaitTimeMs(1, 1) == 2000);
    CHECK(lyricsWaitTimeMs(2, 1) == 5000);
    CHECK(lyricsWaitTimeMs(5, -1) == 40000);
    CHECK(lyricsWaitTimeMs(6, 1) == -1);   // aufgeben
    CHECK(lyricsWaitTimeMs(0, 1) == -1);
    CHECK(lyricsWaitTimeMs(1, 30) == 30000);  // der Dienst will laenger Ruhe
    CHECK(lyricsWaitTimeMs(1, 600) == -1);    // so lange wartet niemand
}

TEST_CASE("LyricsOnline: 503 schedules the repeat and the next reply delivers the text")
{
    using lumi::audio::LyricsFetch;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/07 - Lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    lumi::audio::LyricsOnline online;
    online.setUserFolder(tmp.path() + "/nutzer");
    std::vector<LyricsFetch> states;
    int findings = 0;
    QString foundPath;
    lumi::multieffect::lyrics::Lyrics foundItem;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString& filePath, LyricsFetch s) {
                         CHECK(filePath == t.filePath);
                         states.push_back(s);
                     });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString& filePath, const lumi::multieffect::lyrics::Lyrics& text,
                         const QString&) {
                         ++findings;
                         foundPath = filePath;
                         foundItem = text;
                     });

    // beschaeftigt: kein Fund, aber auch kein Ende — es wird gewartet
    online.response(t, 503, 1, QByteArray());
    REQUIRE(states.size() == 1);
    CHECK(states.back() == LyricsFetch::Waiting);
    CHECK(findings == 0);

    // die Wiederholung gelingt: Fund fuer DENSELBEN Titel, gespeichert, gemeldet
    online.response(t, 200, -1,
                   R"({"id":7,"instrumental":false,"plainLyrics":"eins\n",)"
                   R"("syncedLyrics":"[00:01.00] eins\n"})");
    CHECK(findings == 1);
    CHECK(foundPath == t.filePath);
    CHECK(foundItem.synced);
    CHECK(states.back() == LyricsFetch::Found);
    CHECK(QFile::exists(tmp.path() + "/nutzer/Wer - Lied.lrc"));
}

TEST_CASE("LyricsOnline: 404 and instrumental = not found; permanent 503 gives up")
{
    using lumi::audio::LyricsFetch;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    lumi::audio::LyricsOnline online;
    online.setUserFolder(tmp.path());
    LyricsFetch status = LyricsFetch::Idle;
    int findings = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch s) { status = s; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const lumi::multieffect::lyrics::Lyrics&,
                         const QString&) { ++findings; });

    online.response(t, 404, -1, R"({"message":"Failed to find specified track","statusCode":404})");
    CHECK(status == LyricsFetch::NotFound);
    online.response(t, 200, -1, R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})");
    CHECK(status == LyricsFetch::NotFound);
    online.response(t, 0, -1, QByteArray());  // kein Netz
    CHECK(status == LyricsFetch::Failed);

    // fuenf Wiederholungen werden angesetzt, die sechste Absage beendet die Suche
    for (int i = 0; i < 5; ++i)
    {
        online.response(t, 503, 1, QByteArray());
        CHECK(status == LyricsFetch::Waiting);
    }
    online.response(t, 503, 1, QByteArray());
    CHECK(status == LyricsFetch::Failed);
    CHECK(findings == 0);
    // kein Songtext gespeichert — nur der Merker „online nichts gefunden" (S88)
    CHECK(QDir(tmp.path()).entryList(QDir::Files) == QStringList{"notfound.json"});
}

// S88: bis S87 loeste ein Titel ohne Text bei jedem Abspielen eine Anfrage aus.
TEST_CASE("LyricsOnline: memo — nothing found is not asked again for a while")
{
    using lumi::audio::LyricsFetch;
    using lumi::audio::lyricsMiss;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    const QDate tag(2026, 10, 2);
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.album = "Platte";
    t.durationMs = 200000;

    // Gegenprobe: ohne Merker gilt nichts, und eine Datei gibt es nicht
    CHECK_FALSE(lyricsMiss(t, userFolder, tag));
    CHECK_FALSE(QFile::exists(userFolder + "/notfound.json"));

    // nicht gefunden: 7 Tage; Schreibweise und Leerraum zaehlen nicht
    lumi::audio::rememberLyricsMiss(t, false, userFolder, tag);
    CHECK(lyricsMiss(t, userFolder, tag));
    TrackInfo large = t;
    large.title = " LIED ";
    CHECK(lyricsMiss(large, userFolder, tag));
    CHECK(lyricsMiss(t, userFolder, tag.addDays(6)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(7)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(-1)));  // Uhr zurueckgestellt
    // eine andere Fassung (Dauer, Album) ist ein anderer Titel
    TrackInfo other = t;
    other.durationMs = 260000;
    CHECK_FALSE(lyricsMiss(other, userFolder, tag));
    other = t;
    other.album = "Andere Platte";
    CHECK_FALSE(lyricsMiss(other, userFolder, tag));

    // instrumental: 30 Tage; der neue Merker ersetzt den alten
    lumi::audio::rememberLyricsMiss(t, true, userFolder, tag);
    CHECK(lyricsMiss(t, userFolder, tag.addDays(29)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(30)));

    // Abgelaufenes faellt beim naechsten Schreiben aus der Datei
    TrackInfo later = t;
    later.title = "Spaeter";
    lumi::audio::rememberLyricsMiss(later, false, userFolder, tag.addDays(40));
    CHECK(lumi::audio::forgetLyricsMisses(userFolder, tag.addDays(40)) == 1);
    CHECK_FALSE(QFile::exists(userFolder + "/notfound.json"));
    CHECK_FALSE(lyricsMiss(later, userFolder, tag.addDays(40)));

    // der Abruf setzt den Merker selbst: 404, instrumental, keine passende Dauer
    lumi::audio::LyricsOnline online;
    online.setUserFolder(userFolder);
    LyricsFetch status = LyricsFetch::Idle;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch s) { status = s; });
    online.response(t, 404, -1, QByteArray());
    CHECK(lyricsMiss(t, userFolder));
    CHECK_FALSE(lyricsMiss(t, userFolder, QDate::currentDate().addDays(7)));
    (void)lumi::audio::forgetLyricsMisses(userFolder);
    online.response(t, 200, -1, R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})");
    CHECK(lyricsMiss(t, userFolder, QDate::currentDate().addDays(29)));
    (void)lumi::audio::forgetLyricsMisses(userFolder);
    TrackInfo extra = t;
    extra.title = "Lied (Video Version)";
    online.search(TrackInfo{});
    online.response(extra, 404, -1, QByteArray());  // -> zweite Stufe
    CHECK_FALSE(lyricsMiss(extra, userFolder));  // noch nicht entschieden
    online.response(extra, 200, -1, "[]");
    CHECK(status == LyricsFetch::NotFound);
    CHECK(lyricsMiss(extra, userFolder));

    // kein Merker bei „beschaeftigt" und bei Netzfehlern — das sagt nichts ueber den Titel
    (void)lumi::audio::forgetLyricsMisses(userFolder);
    online.search(TrackInfo{});
    online.response(t, 503, 1, QByteArray());
    online.response(t, 0, -1, QByteArray());
    CHECK(status == LyricsFetch::Failed);
    CHECK_FALSE(lyricsMiss(t, userFolder));

    // eine Freigabe in der Sperrliste vergisst die Merker (sie soll sofort wirken)
    lumi::audio::blockLyrics(7, "Wer - Lied", userFolder);
    lumi::audio::rememberLyricsMiss(t, false, userFolder);
    lumi::audio::unblockLyrics(7, userFolder);
    CHECK_FALSE(lyricsMiss(t, userFolder));
}

// S88 (Entscheid Patrik a): Versatz je Titel in offsets.json — fuer jede
// Quelle gleich, keine Songtext-Datei wird dafuer angefasst.
TEST_CASE("LyricsSource: offset per title — recorded; separate per version; 0 removes it")
{
    using lumi::audio::setLyricsTitleOffset;
    using lumi::audio::lyricsTitleOffsetMs;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;

    // Gegenprobe: ohne Ablage 0, und Lesen legt nichts an
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 0);
    CHECK_FALSE(QDir(userFolder).exists());

    REQUIRE(setLyricsTitleOffset(t, -350, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == -350);
    TrackInfo large = t;
    large.artist = "WER";
    large.filePath = tmp.path() + "/anderswo/x.mp3";  // der Pfad zaehlt nicht
    CHECK(lyricsTitleOffsetMs(large, userFolder) == -350);
    // eine andere Fassung (Dauer) hat ihren eigenen Versatz
    TrackInfo longLength = t;
    longLength.durationMs = 260000;
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 0);
    REQUIRE(setLyricsTitleOffset(longLength, 500, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == -350);
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 500);

    // neu setzen ersetzt (kein zweiter Eintrag), 0 entfernt
    REQUIRE(setLyricsTitleOffset(t, 120, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 120);
    REQUIRE(setLyricsTitleOffset(t, 0, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 0);
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 500);
    REQUIRE(setLyricsTitleOffset(longLength, 0, userFolder));
    CHECK_FALSE(QFile::exists(userFolder + "/offsets.json"));  // nichts mehr festzuhalten

    // ein Titel ohne Namen laesst sich nicht festhalten
    CHECK_FALSE(setLyricsTitleOffset(TrackInfo{}, 100, userFolder));
}

// S88 („Lyrics file…", Entscheid Patrik: kopieren): die gewaehlte Datei liegt
// danach unter dem Namen des Titels im Benutzerordner, das Original bleibt.
TEST_CASE("LyricsSource: Lyrics file — assigning a file = copying it unchanged into the user folder")
{
    using lumi::audio::assignLyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString userFolder = tmp.path() + "/nutzer";
    const QString foreign = tmp.path() + "/sammlung";
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;

    // Gegenprobe: vorher gibt es fuer den Titel nichts
    CHECK(findLyrics(t, userFolder).empty());

    // synchron -> .lrc, Byte fuer Byte (auch Kopfzeilen, die das Modell nicht kennt)
    const char* content = "[ar:Wer]\n[ti:Lied]\n[00:01.00]synchron\n";
    write(foreign + "/irgendein name.lrc", content);
    auto z = assignLyrics(t, foreign + "/irgendein name.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.lrc");
    CHECK_FALSE(z.covered);
    CHECK(z.valid.synced);
    CHECK(z.valid.rows.at(0).text == "synchron");
    CHECK(QFile::exists(foreign + "/irgendein name.lrc"));  // das Original bleibt
    {
        QFile f(z.target);
        REQUIRE(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray(content));
    }

    // noch einmal mit anderer Datei: die Kopie wird ersetzt
    write(foreign + "/besser.lrc", "[00:02.00]besser\n");
    z = assignLyrics(t, foreign + "/besser.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.valid.rows.at(0).text == "besser");

    // die Datei liegt schon an ihrem Platz: in Ordnung, nichts geht verloren
    z = assignLyrics(t, userFolder + "/Wer - Lied.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.valid.rows.at(0).text == "besser");

    // unsynchron -> .txt; die eigene .lrc daneben bleibt liegen und gewinnt: verdeckt
    write(foreign + "/nur text.lrc", "nur Text\n");  // Endung .lrc, aber ohne Zeitmarken
    z = assignLyrics(t, foreign + "/nur text.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.txt");
    CHECK(z.covered);
    CHECK(z.valid.rows.at(0).text == "besser");
    CHECK(QFile::exists(userFolder + "/Wer - Lied.lrc"));

    // eine von LumiViz GEHOLTE .lrc weicht der zugewiesenen .txt
    QFile::remove(userFolder + "/Wer - Lied.lrc");
    QFile::remove(userFolder + "/Wer - Lied.txt");
    write(userFolder + "/Wer - Lied.lrc",
             "[re:LumiViz]\n[source:LRCLIB id 7, fetched 2026-10-01]\n[00:01.00]geholt\n");
    REQUIRE_FALSE(findLyrics(t, userFolder).origin.empty());  // der Vermerk wird gelesen
    z = assignLyrics(t, foreign + "/nur text.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK_FALSE(z.covered);
    CHECK_FALSE(QFile::exists(userFolder + "/Wer - Lied.lrc"));
    CHECK(z.valid.rows.at(0).text == "nur Text");

    // eingebetteter synchroner Text hat Vorrang: kopiert, aber verdeckt
    TrackInfo embedded = t;
    embedded.lyricsSynced = "[00:01.00]aus der Datei\n";
    z = assignLyrics(embedded, foreign + "/besser.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.covered);
    CHECK(z.valid.rows.at(0).text == "aus der Datei");

    // nichts Lesbares, fehlende Datei, Titel ohne Namen: nichts wird angefasst
    write(foreign + "/leer.txt", "   \n");
    const QStringList previous = QDir(userFolder).entryList(QDir::Files);
    CHECK_FALSE(assignLyrics(t, foreign + "/leer.txt", userFolder).ok);
    CHECK_FALSE(assignLyrics(t, foreign + "/gibt es nicht.lrc", userFolder).ok);
    TrackInfo nameless;
    nameless.filePath = t.filePath;
    CHECK_FALSE(assignLyrics(nameless, foreign + "/besser.lrc", userFolder).ok);
    CHECK(QDir(userFolder).entryList(QDir::Files) == previous);
}

// Der Weg ueber `suche` braucht die Einstellung „Search lyrics online" — in
// abgeschotteten QSettings, die echten bleiben unberuehrt.
TEST_CASE("LyricsOnline: memo — search() does not request the remembered title")
{
    using lumi::audio::LyricsFetch;
    const QString org = QCoreApplication::organizationName();
    const QString app = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SongtextMerker"));
    QSettings().clear();
    QSettings().setValue(QStringLiteral("lyrics/onlineSearch"), true);
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        TrackInfo t;
        t.filePath = tmp.path() + "/x.mp3";
        t.title = "Lied";
        t.artist = "Wer";

        lumi::audio::LyricsOnline online;
        online.setUserFolder(tmp.path());
        LyricsFetch status = LyricsFetch::Idle;
        QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                         [&](const QString&, LyricsFetch s) { status = s; });

        // Gegenprobe: ohne Merker setzt suche() die Anfrage an (Atempause laeuft)
        online.search(t);
        CHECK(status == LyricsFetch::Loading);
        online.search(TrackInfo{});  // abbrechen, bevor etwas hinausgeht
        CHECK(status == LyricsFetch::Idle);

        lumi::audio::rememberLyricsMiss(t, false, tmp.path());
        online.search(t);
        CHECK(status == LyricsFetch::NotFound);
        online.search(TrackInfo{});
    }
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(app);
}
