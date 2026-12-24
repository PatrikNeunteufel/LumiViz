/**
 ****************************************************************************************
 * @file   test_LyricsSource.cpp
 * @brief  Search order of the lyrics sources (decision Patrik 2a, S86)
 *
 * @details
 * Synchronized before unsynchronized, close to the song before far — checked on real files in
 * a throwaway folder. The user folder is a parameter, the test does not touch
 * the real one.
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

    // nothing there
    CHECK(findLyrics(t, userFolder).empty());

    // 6: .txt in the user folder
    write(remote + ".txt", kPlain);
    CHECK(findLyrics(t, userFolder).source == "user folder: New Order - Blue Monday.txt");
    CHECK_FALSE(findLyrics(t, userFolder).synced);
    // 5: .txt beside the song beats 6
    write(beside + ".txt", kPlain);
    CHECK(findLyrics(t, userFolder).source == "07 - Blue Monday.txt");
    // 4: embedded unsynchronized beats 5
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, userFolder).source == "embedded");
    // 3: .lrc in the user folder (with times) beats everything unsynchronized
    write(remote + ".lrc", kSync);
    CHECK(findLyrics(t, userFolder).source == "user folder: New Order - Blue Monday.lrc");
    CHECK(findLyrics(t, userFolder).synced);
    // 2: .lrc beside the song beats 3
    write(beside + ".lrc", kSync);
    CHECK(findLyrics(t, userFolder).source == "07 - Blue Monday.lrc");
    // the find from a file names its path (button "Open folder" in the editor) …
    CHECK(QString::fromStdString(findLyrics(t, userFolder).file) ==
          QFileInfo(beside + ".lrc").absoluteFilePath());
    // 1: embedded synchronized beats 2
    t.lyricsSynced = "[00:02.00]sylt\n";
    CHECK(findLyrics(t, userFolder).source == "embedded (synced)");
    // … embedded text has no file
    CHECK(findLyrics(t, userFolder).file.empty());
}

TEST_CASE("LyricsSource: synced is what carries timestamps — not the extension")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.flac";
    t.title = "Lied";

    // an .lrc WITHOUT time markers is unsynchronized and loses against embedded text
    write(tmp.path() + "/lied.lrc", kPlain);
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, QString()).source == "embedded");
    // without embedded text it is taken as unsynchronized text
    t.lyricsPlain.clear();
    CHECK(findLyrics(t, QString()).source == "lied.lrc");
    CHECK_FALSE(findLyrics(t, QString()).synced);
    // an embedded running text WITH time markers counts as synchronized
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

    // Saving and finding again via the search (the way of the online find
    // and of a later synchronizing afterwards)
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

// --- Online fetch (decisions 3a/4a): request, response, storage place — without network

TEST_CASE("LyricsOnline: request only with title AND artist; duration in seconds")
{
    TrackInfo t;
    t.title = "I Want to Live";
    CHECK(lumi::audio::lrclibUrl(t).isEmpty());  // Artist missing: do not ask at all
    t.artist = "Borislav Slavov";
    t.album = "Baldur's Gate 3";
    t.durationMs = 233400;
    const QString url = lumi::audio::lrclibUrl(t).toString(QUrl::FullyEncoded);
    CHECK(url.startsWith("https://lrclib.net/api/get?"));
    CHECK(url.contains("track_name=I%20Want%20to%20Live"));
    CHECK(url.contains("artist_name=Borislav%20Slavov"));
    CHECK(url.contains("duration=233"));
    // Special characters: & and + must not break up the request
    t.title = "Rock & Roll + More";
    const QString u2 = lumi::audio::lrclibUrl(t).toString(QUrl::FullyEncoded);
    CHECK(u2.contains("track_name=Rock%20%26%20Roll%20%2B%20More"));
    // A duration outside 1..3600 s is left out instead of rejected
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
    // Origin for the file: service and id (the fetch appends the date)
    CHECK(both.origin == "LRCLIB id 3396226");
    // saved and found again via the local search, the text still carries the
    // remark — the origin is known even after a restart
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

    // Default user folder: name from artist and title; synchronized .lrc, otherwise .txt
    CHECK(lyricsTarget(t, true, LyricsStore::UserFolder, userFolder) ==
          userFolder + "/Wer - Lied.lrc");
    CHECK(lyricsTarget(t, false, LyricsStore::UserFolder, userFolder) ==
          userFolder + "/Wer - Lied.txt");
    // beside the song: the name of the song
    bool usedFallback = true;
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, userFolder, &usedFallback) ==
          tmp.path() + "/musik/07 - Lied.lrc");
    CHECK_FALSE(usedFallback);
    // The folder of the song does not exist (not writable): user folder, reported
    t.filePath = tmp.path() + "/gibt-es-nicht/07 - Lied.mp3";
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, userFolder, &usedFallback) ==
          userFolder + "/Wer - Lied.lrc");
    CHECK(usedFallback);
}

// --- S87: alternatives, applying, block list (request by Patrik)

TEST_CASE("LyricsOnline: search — free terms; candidates with duration and text")
{
    using lumi::audio::lrclibSearchUrl;
    CHECK(lrclibSearchUrl("", "Wer").isEmpty());  // no search without a title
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
    REQUIRE(k.size() == 3);  // the entry without an id is dropped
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

    // first a synchronized version, then an unsynchronized one: the old .lrc must
    // go, otherwise it would win against the new .txt in the search order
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

    // an .lrc created BY THE USER (without a remark) stays in place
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
    lumi::audio::blockLyrics(7, "doppelt", userFolder);  // no second entry
    CHECK(lumi::audio::lyricsBlockList(userFolder).size() == 1);

    // the automatic fetch returns the same entry: do not take it again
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
    // blocked: the search could know another version — second stage
    CHECK(status == LyricsFetch::Loading);
    // … it returns only the same, blocked entry: nothing
    online.response(t, 200, -1, "[" + response + "]");
    CHECK(findings == 0);
    CHECK(status == LyricsFetch::NotFound);
    CHECK_FALSE(QFile::exists(userFolder + "/Wer - Lied.txt"));

    // released (Settings → Audio): it comes back
    lumi::audio::unblockLyrics(7, userFolder);
    CHECK_FALSE(lumi::audio::lyricsBlocked(7, userFolder));
    online.search(TrackInfo{});  // new attempt: first stage again
    online.response(t, 200, -1, response);
    CHECK(findings == 1);

    // an own file (without a remark) is never discarded
    write(userFolder + "/eigen.lrc", kSync);
    CHECK_FALSE(lumi::audio::discardLyrics(t, "", (userFolder + "/eigen.lrc").toStdString(),
                                              userFolder));
    CHECK(QFile::exists(userFolder + "/eigen.lrc"));
}

// S87, finding Patrik: the service never found "Try (Video Version)" by "Schiller feat. Nadia Ali" —
// without the additions it did. Second stage: search without them,
// only an entry with a matching duration is applied.
TEST_CASE("LyricsOnline: not found -> search without additions; only with a matching duration")
{
    using lumi::audio::LyricsFetch;
    using lumi::audio::lyricsArtistWithoutExtra;
    using lumi::audio::lyricsTitleWithoutExtra;
    CHECK(lyricsTitleWithoutExtra("Try (Video Version)") == "Try");
    CHECK(lyricsTitleWithoutExtra("Creep [live]") == "Creep");
    CHECK(lyricsTitleWithoutExtra("Gettin' Over (Feat. Chris Willis) (Remix)") == "Gettin' Over");
    CHECK(lyricsTitleWithoutExtra("Lied") == "Lied");
    CHECK(lyricsTitleWithoutExtra("(Intro)") == "(Intro)");  // otherwise nothing would remain
    CHECK(lyricsArtistWithoutExtra("Schiller feat. Nadia Ali") == "Schiller");
    CHECK(lyricsArtistWithoutExtra("David Guetta ft Akon") == "David Guetta");
    CHECK(lyricsArtistWithoutExtra("Republica;Jonny Male;Dave Arch") == "Republica");
    CHECK(lyricsArtistWithoutExtra("Daft Punk") == "Daft Punk");
    CHECK(lyricsArtistWithoutExtra("Featherstone") == "Featherstone");  // no "feat"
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

    // 404 for the full title: do not give up but search without the additions
    online.response(t, 404, -1, QByteArray());
    CHECK(status == LyricsFetch::Loading);
    CHECK(findings == 0);
    // the search: the remix (420 s) fails, of the matching ones the synchronized one wins
    online.response(t, 200, -1, search);
    REQUIRE(findings == 1);
    CHECK(status == LyricsFetch::Found);
    CHECK(lumi::audio::lrclibId(foundItem.origin) == 23);
    CHECK(foundItem.synced);

    // no version with a matching duration: apply nothing — a human decides that
    TrackInfo longLength = t;
    longLength.filePath = tmp.path() + "/y.mp3";
    longLength.durationMs = 300000;
    online.search(TrackInfo{});
    online.response(longLength, 404, -1, QByteArray());
    online.response(longLength, 200, -1, search);
    CHECK(findings == 1);
    CHECK(status == LyricsFetch::NotFound);

    // a title WITHOUT additions: 404 stays 404, no second request
    TrackInfo simple = t;
    simple.title = "Try";
    simple.artist = "Schiller";
    online.search(TrackInfo{});
    online.response(simple, 404, -1, QByteArray());
    CHECK(status == LyricsFetch::NotFound);
}

// S87, finding Patrik: the same song on two albums ("feat." against "Feat." —
// the same file name on Windows). Whoever selected a text for one version
// overwrote that of the other; on the next load the old
// one was there again. The duration in the file keeps the versions apart.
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

    // the first one gets the shared name, with its duration in the file
    const ly::Lyrics firstFile = lumi::audio::applyLyrics(brief, a, userFolder);
    CHECK(QFileInfo(QString::fromStdString(firstFile.file)).fileName() ==
          "Wer - Lied (feat. X).lrc");
    CHECK(findLyrics(brief, userFolder).lengthMs == 181000);
    // this file does NOT apply to the second one (61 s difference) …
    CHECK(findLyrics(longLength, userFolder).empty());
    // … and its text ends up under the name of the version
    const ly::Lyrics secondFile = lumi::audio::applyLyrics(longLength, b, userFolder);
    CHECK(QFileInfo(QString::fromStdString(secondFile.file)).fileName() ==
          "Wer - Lied (Feat. X) [4-02].lrc");
    CHECK(findLyrics(brief, userFolder).rows.at(0).text == "kurze Fassung");
    CHECK(findLyrics(longLength, userFolder).rows.at(0).text == "lange Fassung");

    // a new choice for the long version leaves the short one untouched
    ly::Lyrics c = ly::readLrc("[00:01.00]bessere lange Fassung\n");
    c.origin = "LRCLIB id 3";
    (void)lumi::audio::applyLyrics(longLength, c, userFolder);
    CHECK(findLyrics(brief, userFolder).rows.at(0).text == "kurze Fassung");
    CHECK(findLyrics(longLength, userFolder).rows.at(0).text == "bessere lange Fassung");

    // same duration (±2.5 s) = the same recording: they share the text
    TrackInfo twin = brief;
    twin.filePath = tmp.path() + "/c/lied.mp3";
    twin.durationMs = 182500;
    CHECK(findLyrics(twin, userFolder).rows.at(0).text == "kurze Fassung");

    // a file WITHOUT a duration (created by the user, older) applies to all
    write(userFolder + "/Wer - Anderes.lrc", kSync);
    TrackInfo x;
    x.filePath = tmp.path() + "/x.mp3";
    x.title = "Anderes";
    x.artist = "Wer";
    x.durationMs = 99000;
    CHECK(lumi::audio::lyricsFit(findLyrics(x, userFolder), x));
    CHECK_FALSE(findLyrics(x, userFolder).empty());
}

// --- S87: the service often answers with 503 "try again shortly" — without
// a retry the text appeared only the next time the song was played

TEST_CASE("LyricsOnline: the waiting time grows; Retry-After has priority; after five it is over")
{
    using lumi::audio::lyricsWaitTimeMs;
    CHECK(lyricsWaitTimeMs(1, 1) == 2000);
    CHECK(lyricsWaitTimeMs(2, 1) == 5000);
    CHECK(lyricsWaitTimeMs(5, -1) == 40000);
    CHECK(lyricsWaitTimeMs(6, 1) == -1);   // give up
    CHECK(lyricsWaitTimeMs(0, 1) == -1);
    CHECK(lyricsWaitTimeMs(1, 30) == 30000);  // the service wants a longer rest
    CHECK(lyricsWaitTimeMs(1, 600) == -1);    // nobody waits that long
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

    // busy: no find, but no end either — it waits
    online.response(t, 503, 1, QByteArray());
    REQUIRE(states.size() == 1);
    CHECK(states.back() == LyricsFetch::Waiting);
    CHECK(findings == 0);

    // the retry succeeds: a find for the SAME title, saved, reported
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
    online.response(t, 0, -1, QByteArray());  // no network
    CHECK(status == LyricsFetch::Failed);

    // five retries are scheduled, the sixth refusal ends the search
    for (int i = 0; i < 5; ++i)
    {
        online.response(t, 503, 1, QByteArray());
        CHECK(status == LyricsFetch::Waiting);
    }
    online.response(t, 503, 1, QByteArray());
    CHECK(status == LyricsFetch::Failed);
    CHECK(findings == 0);
    // no lyrics saved — only the memo "nothing found online" (S88)
    CHECK(QDir(tmp.path()).entryList(QDir::Files) == QStringList{"notfound.json"});
}

// S88: until S87 a title without a text triggered a request every time it was played.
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

    // Cross-check: without a memo nothing applies, and there is no file
    CHECK_FALSE(lyricsMiss(t, userFolder, tag));
    CHECK_FALSE(QFile::exists(userFolder + "/notfound.json"));

    // not found: 7 days; notation and whitespace do not count
    lumi::audio::rememberLyricsMiss(t, false, userFolder, tag);
    CHECK(lyricsMiss(t, userFolder, tag));
    TrackInfo large = t;
    large.title = " LIED ";
    CHECK(lyricsMiss(large, userFolder, tag));
    CHECK(lyricsMiss(t, userFolder, tag.addDays(6)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(7)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(-1)));  // clock set back
    // another version (duration, album) is another title
    TrackInfo other = t;
    other.durationMs = 260000;
    CHECK_FALSE(lyricsMiss(other, userFolder, tag));
    other = t;
    other.album = "Andere Platte";
    CHECK_FALSE(lyricsMiss(other, userFolder, tag));

    // instrumental: 30 days; the new memo replaces the old one
    lumi::audio::rememberLyricsMiss(t, true, userFolder, tag);
    CHECK(lyricsMiss(t, userFolder, tag.addDays(29)));
    CHECK_FALSE(lyricsMiss(t, userFolder, tag.addDays(30)));

    // What has expired drops out of the file on the next write
    TrackInfo later = t;
    later.title = "Spaeter";
    lumi::audio::rememberLyricsMiss(later, false, userFolder, tag.addDays(40));
    CHECK(lumi::audio::forgetLyricsMisses(userFolder, tag.addDays(40)) == 1);
    CHECK_FALSE(QFile::exists(userFolder + "/notfound.json"));
    CHECK_FALSE(lyricsMiss(later, userFolder, tag.addDays(40)));

    // the fetch sets the memo itself: 404, instrumental, no matching duration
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
    online.response(extra, 404, -1, QByteArray());  // -> second stage
    CHECK_FALSE(lyricsMiss(extra, userFolder));  // not decided yet
    online.response(extra, 200, -1, "[]");
    CHECK(status == LyricsFetch::NotFound);
    CHECK(lyricsMiss(extra, userFolder));

    // no memo for "busy" and for network errors — that says nothing about the title
    (void)lumi::audio::forgetLyricsMisses(userFolder);
    online.search(TrackInfo{});
    online.response(t, 503, 1, QByteArray());
    online.response(t, 0, -1, QByteArray());
    CHECK(status == LyricsFetch::Failed);
    CHECK_FALSE(lyricsMiss(t, userFolder));

    // a release in the block list forgets the memos (it should take effect immediately)
    lumi::audio::blockLyrics(7, "Wer - Lied", userFolder);
    lumi::audio::rememberLyricsMiss(t, false, userFolder);
    lumi::audio::unblockLyrics(7, userFolder);
    CHECK_FALSE(lyricsMiss(t, userFolder));
}

// S88 (decision Patrik a): offset per title in offsets.json — the same for every
// source, no lyrics file is touched for it.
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

    // Cross-check: without a store 0, and reading creates nothing
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 0);
    CHECK_FALSE(QDir(userFolder).exists());

    REQUIRE(setLyricsTitleOffset(t, -350, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == -350);
    TrackInfo large = t;
    large.artist = "WER";
    large.filePath = tmp.path() + "/anderswo/x.mp3";  // the path does not count
    CHECK(lyricsTitleOffsetMs(large, userFolder) == -350);
    // another version (duration) has its own offset
    TrackInfo longLength = t;
    longLength.durationMs = 260000;
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 0);
    REQUIRE(setLyricsTitleOffset(longLength, 500, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == -350);
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 500);

    // setting anew replaces (no second entry), 0 removes
    REQUIRE(setLyricsTitleOffset(t, 120, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 120);
    REQUIRE(setLyricsTitleOffset(t, 0, userFolder));
    CHECK(lyricsTitleOffsetMs(t, userFolder) == 0);
    CHECK(lyricsTitleOffsetMs(longLength, userFolder) == 500);
    REQUIRE(setLyricsTitleOffset(longLength, 0, userFolder));
    CHECK_FALSE(QFile::exists(userFolder + "/offsets.json"));  // nothing left to record

    // a title without a name cannot be recorded
    CHECK_FALSE(setLyricsTitleOffset(TrackInfo{}, 100, userFolder));
}

// S88 ("Lyrics file…", decision Patrik: copy): the selected file afterwards lies
// under the name of the title in the user folder, the original stays.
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

    // Cross-check: before that there is nothing for the title
    CHECK(findLyrics(t, userFolder).empty());

    // synchronized -> .lrc, byte for byte (including header lines the model does not know)
    const char* content = "[ar:Wer]\n[ti:Lied]\n[00:01.00]synchron\n";
    write(foreign + "/irgendein name.lrc", content);
    auto z = assignLyrics(t, foreign + "/irgendein name.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.lrc");
    CHECK_FALSE(z.covered);
    CHECK(z.valid.synced);
    CHECK(z.valid.rows.at(0).text == "synchron");
    CHECK(QFile::exists(foreign + "/irgendein name.lrc"));  // the original stays
    {
        QFile f(z.target);
        REQUIRE(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray(content));
    }

    // once more with a different file: the copy is replaced
    write(foreign + "/besser.lrc", "[00:02.00]besser\n");
    z = assignLyrics(t, foreign + "/besser.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.valid.rows.at(0).text == "besser");

    // the file is already in its place: fine, nothing is lost
    z = assignLyrics(t, userFolder + "/Wer - Lied.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.valid.rows.at(0).text == "besser");

    // unsynchronized -> .txt; the user's own .lrc beside it stays in place and wins: hidden
    write(foreign + "/nur text.lrc", "nur Text\n");  // extension .lrc, but without time markers
    z = assignLyrics(t, foreign + "/nur text.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.txt");
    CHECK(z.covered);
    CHECK(z.valid.rows.at(0).text == "besser");
    CHECK(QFile::exists(userFolder + "/Wer - Lied.lrc"));

    // an .lrc FETCHED by LumiViz gives way to the assigned .txt
    QFile::remove(userFolder + "/Wer - Lied.lrc");
    QFile::remove(userFolder + "/Wer - Lied.txt");
    write(userFolder + "/Wer - Lied.lrc",
             "[re:LumiViz]\n[source:LRCLIB id 7, fetched 2026-10-01]\n[00:01.00]geholt\n");
    REQUIRE_FALSE(findLyrics(t, userFolder).origin.empty());  // the remark is read
    z = assignLyrics(t, foreign + "/nur text.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK_FALSE(z.covered);
    CHECK_FALSE(QFile::exists(userFolder + "/Wer - Lied.lrc"));
    CHECK(z.valid.rows.at(0).text == "nur Text");

    // embedded synchronized text takes priority: copied, but hidden
    TrackInfo embedded = t;
    embedded.lyricsSynced = "[00:01.00]aus der Datei\n";
    z = assignLyrics(embedded, foreign + "/besser.lrc", userFolder);
    REQUIRE(z.ok);
    CHECK(z.covered);
    CHECK(z.valid.rows.at(0).text == "aus der Datei");

    // nothing readable, a missing file, a title without a name: nothing is touched
    write(foreign + "/leer.txt", "   \n");
    const QStringList previous = QDir(userFolder).entryList(QDir::Files);
    CHECK_FALSE(assignLyrics(t, foreign + "/leer.txt", userFolder).ok);
    CHECK_FALSE(assignLyrics(t, foreign + "/gibt es nicht.lrc", userFolder).ok);
    TrackInfo nameless;
    nameless.filePath = t.filePath;
    CHECK_FALSE(assignLyrics(nameless, foreign + "/besser.lrc", userFolder).ok);
    CHECK(QDir(userFolder).entryList(QDir::Files) == previous);
}

// The way via `search` needs the setting "Search lyrics online" — in
// isolated QSettings, the real ones stay untouched.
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

        // Cross-check: without a memo search() schedules the request (the pause is running)
        online.search(t);
        CHECK(status == LyricsFetch::Loading);
        online.search(TrackInfo{});  // cancel before anything goes out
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
