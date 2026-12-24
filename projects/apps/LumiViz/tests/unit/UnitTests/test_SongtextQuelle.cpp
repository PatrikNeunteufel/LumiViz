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
void schreibe(const QString& pfad, const char* inhalt)
{
    QDir().mkpath(QFileInfo(pfad).absolutePath());
    QFile f(pfad);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write(inhalt);
}

const char* kSync = "[00:01.00]synchron\n";
const char* kPlain = "unsynchron\n";
}  // namespace

TEST_CASE("SongtextQuelle: Reihenfolge — synchron vor unsynchron, nah vor fern")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString musik = tmp.path() + "/musik";
    const QString nutzer = tmp.path() + "/nutzer";
    QDir().mkpath(musik);

    TrackInfo t;
    t.filePath = musik + "/07 - Blue Monday.mp3";
    t.title = "Blue Monday";
    t.artist = "New Order";
    const QString neben = musik + "/07 - Blue Monday";
    const QString fern = nutzer + "/New Order - Blue Monday";

    // nichts da
    CHECK(findLyrics(t, nutzer).leer());

    // 6: .txt im Benutzerordner
    schreibe(fern + ".txt", kPlain);
    CHECK(findLyrics(t, nutzer).quelle == "user folder: New Order - Blue Monday.txt");
    CHECK_FALSE(findLyrics(t, nutzer).synchron);
    // 5: .txt neben dem Song schlaegt 6
    schreibe(neben + ".txt", kPlain);
    CHECK(findLyrics(t, nutzer).quelle == "07 - Blue Monday.txt");
    // 4: eingebettet unsynchron schlaegt 5
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, nutzer).quelle == "embedded");
    // 3: .lrc im Benutzerordner (mit Zeit) schlaegt alles Unsynchrone
    schreibe(fern + ".lrc", kSync);
    CHECK(findLyrics(t, nutzer).quelle == "user folder: New Order - Blue Monday.lrc");
    CHECK(findLyrics(t, nutzer).synchron);
    // 2: .lrc neben dem Song schlaegt 3
    schreibe(neben + ".lrc", kSync);
    CHECK(findLyrics(t, nutzer).quelle == "07 - Blue Monday.lrc");
    // der Fund aus einer Datei nennt ihren Pfad (Knopf „Open folder" im Editor) …
    CHECK(QString::fromStdString(findLyrics(t, nutzer).datei) ==
          QFileInfo(neben + ".lrc").absoluteFilePath());
    // 1: eingebettet synchron schlaegt 2
    t.lyricsSynced = "[00:02.00]sylt\n";
    CHECK(findLyrics(t, nutzer).quelle == "embedded (synced)");
    // … eingebetteter Text hat keine Datei
    CHECK(findLyrics(t, nutzer).datei.empty());
}

TEST_CASE("SongtextQuelle: synchron ist, was Zeitmarken traegt — nicht die Endung")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    TrackInfo t;
    t.filePath = tmp.path() + "/lied.flac";
    t.title = "Lied";

    // eine .lrc OHNE Zeitmarken ist unsynchron und verliert gegen eingebetteten Text
    schreibe(tmp.path() + "/lied.lrc", kPlain);
    t.lyricsPlain = "eingebettet\n";
    CHECK(findLyrics(t, QString()).quelle == "embedded");
    // ohne eingebetteten Text wird sie als unsynchroner Text genommen
    t.lyricsPlain.clear();
    CHECK(findLyrics(t, QString()).quelle == "lied.lrc");
    CHECK_FALSE(findLyrics(t, QString()).synchron);
    // ein eingebetteter Fliesstext MIT Zeitmarken gilt als synchron
    t.lyricsPlain = "[00:03.00]mit Zeit\n";
    CHECK(findLyrics(t, QString()).synchron);
    CHECK(findLyrics(t, QString()).quelle == "embedded (synced)");
}

TEST_CASE("SongtextQuelle: Name im Benutzerordner und Speichern")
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
    TrackInfo lied;
    lied.filePath = tmp.path() + "/x.mp3";
    lied.title = "Titel";
    lied.artist = "Wer";
    auto text = lumi::multieffect::lyrics::leseLrc("[00:05.00]eins\n[00:09.50]zwei\n");
    const QString ziel = tmp.path() + "/nutzer/" + lumi::audio::lyricsName(lied) + ".lrc";
    REQUIRE(lumi::audio::saveLyrics(text, ziel));
    const auto gefunden = findLyrics(lied, tmp.path() + "/nutzer");
    REQUIRE(gefunden.zeilen.size() == 2);
    CHECK(gefunden.synchron);
    CHECK(gefunden.zeilen[1].zeitMs == 9500);
}

// --- Online-Abruf (Entscheide 3a/4a): Anfrage, Antwort, Speicherort — ohne Netz

TEST_CASE("SongtextOnline: Anfrage nur mit Titel UND Interpret, Dauer in Sekunden")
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

TEST_CASE("SongtextOnline: Antwort — synchron vor unsynchron, instrumental leer")
{
    using lumi::audio::lyricsFromLrclib;
    const auto beide = lyricsFromLrclib(
        R"({"id":3396226,"instrumental":false,"plainLyrics":"eins\nzwei\n",)"
        R"("syncedLyrics":"[00:17.12] eins\n[00:21.00] zwei\n"})");
    REQUIRE(beide.zeilen.size() == 2);
    CHECK(beide.synchron);
    CHECK(beide.zeilen[0].zeitMs == 17120);
    CHECK(beide.zeilen[0].text == "eins");
    CHECK(beide.quelle == "LRCLIB");
    // Herkunft fuer die Datei: Dienst und Kennung (das Datum haengt der Abruf an)
    CHECK(beide.herkunft == "LRCLIB id 3396226");
    // gespeichert und ueber die lokale Suche wiedergefunden, traegt der Text den
    // Vermerk weiter — auch nach einem Neustart ist die Herkunft bekannt
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        TrackInfo lied;
        lied.filePath = tmp.path() + "/x.mp3";
        lied.title = "Titel";
        lied.artist = "Wer";
        REQUIRE(lumi::audio::saveLyrics(beide, tmp.path() + "/Wer - Titel.lrc"));
        const auto gefunden = findLyrics(lied, tmp.path());
        CHECK(gefunden.herkunft == "LRCLIB id 3396226");
        CHECK(gefunden.zeilen.size() == 2);
    }

    const auto nurText = lyricsFromLrclib(
        R"({"instrumental":false,"plainLyrics":"eins\nzwei\n","syncedLyrics":null})");
    CHECK_FALSE(nurText.synchron);
    CHECK(nurText.zeilen.size() == 2);

    CHECK(lyricsFromLrclib(R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})")
              .leer());
    CHECK(lyricsFromLrclib(R"({"message":"Failed to find specified track","statusCode":404})")
              .leer());
    CHECK(lyricsFromLrclib("kein json").leer());
}

TEST_CASE("SongtextOnline: Speicherort nach Einstellung, Ausweichen bei gesperrtem Ordner")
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
    const QString nutzer = tmp.path() + "/nutzer";

    // Vorgabe Benutzerordner: Name aus Interpret und Titel; synchron .lrc, sonst .txt
    CHECK(lyricsTarget(t, true, LyricsStore::UserFolder, nutzer) ==
          nutzer + "/Wer - Lied.lrc");
    CHECK(lyricsTarget(t, false, LyricsStore::UserFolder, nutzer) ==
          nutzer + "/Wer - Lied.txt");
    // neben dem Song: der Name des Songs
    bool ausgewichen = true;
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, nutzer, &ausgewichen) ==
          tmp.path() + "/musik/07 - Lied.lrc");
    CHECK_FALSE(ausgewichen);
    // Ordner des Songs gibt es nicht (nicht beschreibbar): Benutzerordner, gemeldet
    t.filePath = tmp.path() + "/gibt-es-nicht/07 - Lied.mp3";
    CHECK(lyricsTarget(t, true, LyricsStore::BesideSong, nutzer, &ausgewichen) ==
          nutzer + "/Wer - Lied.lrc");
    CHECK(ausgewichen);
}

// --- S87: Alternativen, Uebernehmen, Sperrliste (Wunsch Patrik)

TEST_CASE("SongtextOnline: Suche — freie Begriffe, Kandidaten mit Dauer und Text")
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
    CHECK(k[0].text.synchron);
    CHECK(k[0].text.herkunft == "LRCLIB id 11");
    CHECK_FALSE(k[1].text.synchron);
    CHECK(k[1].text.zeilen.size() == 1);
    CHECK(k[2].instrumental);
    CHECK(k[2].text.leer());
    CHECK(lumi::audio::candidatesFromLrclib("kein json").empty());

    CHECK(lumi::audio::lrclibId("LRCLIB id 3396226, fetched 2026-10-01") == 3396226);
    CHECK(lumi::audio::lrclibId("LRCLIB") == 0);
    CHECK(lumi::audio::lrclibId("") == 0);
}

TEST_CASE("SongtextOnline: Uebernehmen ersetzt die geholte Fassung, nie eine eigene Datei")
{
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/07 - Lied.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    // zuerst eine synchrone Fassung, dann eine unsynchrone: die alte .lrc muss
    // weg, sonst gewoenne sie in der Suchreihenfolge gegen die neue .txt
    ly::Songtext sync = ly::leseLrc("[00:01.00]falsch\n");
    sync.herkunft = "LRCLIB id 1";
    const ly::Songtext erster = lumi::audio::applyLyrics(t, sync, nutzer);
    CHECK(QFile::exists(nutzer + "/Wer - Lied.lrc"));
    CHECK(erster.datei == (nutzer + "/Wer - Lied.lrc").toStdString());
    CHECK(erster.herkunft.starts_with("LRCLIB id 1, fetched "));

    ly::Songtext plain = ly::leseLrc("richtig\n");
    plain.herkunft = "LRCLIB id 2";
    const ly::Songtext zweiter = lumi::audio::applyLyrics(t, plain, nutzer);
    CHECK(QFile::exists(nutzer + "/Wer - Lied.txt"));
    CHECK_FALSE(QFile::exists(nutzer + "/Wer - Lied.lrc"));
    CHECK(findLyrics(t, nutzer).zeilen.at(0).text == "richtig");
    CHECK(zweiter.quelle == "LRCLIB, saved: Wer - Lied.txt");

    // eine SELBST angelegte .lrc (ohne Vermerk) bleibt liegen
    QFile::remove(nutzer + "/Wer - Lied.txt");
    schreibe(nutzer + "/Wer - Lied.lrc", kSync);
    (void)lumi::audio::applyLyrics(t, plain, nutzer);
    CHECK(QFile::exists(nutzer + "/Wer - Lied.lrc"));
}

TEST_CASE("SongtextOnline: Wrong lyrics — Datei weg, Kennung gesperrt, Abruf nimmt sie nicht mehr")
{
    namespace ly = lumi::multieffect::lyrics;
    using lumi::audio::LyricsFetch;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";

    CHECK(lumi::audio::lyricsBlockList(nutzer).empty());
    ly::Songtext s = ly::leseLrc("[00:01.00]falsch\n");
    s.herkunft = "LRCLIB id 7";
    const ly::Songtext geholt = lumi::audio::applyLyrics(t, s, nutzer);
    REQUIRE(QFile::exists(QString::fromStdString(geholt.datei)));

    REQUIRE(lumi::audio::discardLyrics(t, geholt.herkunft, geholt.datei, nutzer));
    CHECK_FALSE(QFile::exists(QString::fromStdString(geholt.datei)));
    CHECK(lumi::audio::lyricsBlocked(7, nutzer));
    const auto liste = lumi::audio::lyricsBlockList(nutzer);
    REQUIRE(liste.size() == 1);
    CHECK(liste[0].id == 7);
    CHECK(liste[0].title == "Wer - Lied");
    lumi::audio::blockLyrics(7, "doppelt", nutzer);  // kein zweiter Eintrag
    CHECK(lumi::audio::lyricsBlockList(nutzer).size() == 1);

    // der selbsttaetige Abruf liefert denselben Eintrag: nicht wieder nehmen
    lumi::audio::LyricsOnline online;
    online.setUserFolder(nutzer);
    LyricsFetch stand = LyricsFetch::Ruhe;
    int funde = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch z) { stand = z; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const ly::Songtext&, const QString&) { ++funde; });
    const QByteArray antwort =
        R"({"id":7,"instrumental":false,"plainLyrics":"falsch\n","syncedLyrics":null})";
    online.response(t, 200, -1, antwort);
    CHECK(funde == 0);
    // gesperrt: die Suche koennte eine andere Fassung kennen — zweite Stufe
    CHECK(stand == LyricsFetch::Laedt);
    // … sie liefert nur denselben, gesperrten Eintrag: nichts
    online.response(t, 200, -1, "[" + antwort + "]");
    CHECK(funde == 0);
    CHECK(stand == LyricsFetch::NichtGefunden);
    CHECK_FALSE(QFile::exists(nutzer + "/Wer - Lied.txt"));

    // freigegeben (Settings → Audio): er kommt wieder
    lumi::audio::unblockLyrics(7, nutzer);
    CHECK_FALSE(lumi::audio::lyricsBlocked(7, nutzer));
    online.search(TrackInfo{});  // neuer Anlauf: wieder erste Stufe
    online.response(t, 200, -1, antwort);
    CHECK(funde == 1);

    // eine eigene Datei (ohne Vermerk) wird nie verworfen
    schreibe(nutzer + "/eigen.lrc", kSync);
    CHECK_FALSE(lumi::audio::discardLyrics(t, "", (nutzer + "/eigen.lrc").toStdString(),
                                              nutzer));
    CHECK(QFile::exists(nutzer + "/eigen.lrc"));
}

// S87, Befund Patrik: „Try (Video Version)" von „Schiller feat. Nadia Ali" fand
// der Dienst nie — ohne die Zusaetze schon. Zweite Stufe: Suche ohne sie,
// uebernommen wird nur ein Eintrag mit passender Dauer.
TEST_CASE("SongtextOnline: nicht gefunden -> Suche ohne Zusaetze, nur bei passender Dauer")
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
    const QString nutzer = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Try (Video Version)";
    t.artist = "Schiller feat. Nadia Ali";
    t.durationMs = 215000;

    lumi::audio::LyricsOnline online;
    online.setUserFolder(nutzer);
    LyricsFetch stand = LyricsFetch::Ruhe;
    lumi::multieffect::lyrics::Songtext fund;
    int funde = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch z) { stand = z; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const lumi::multieffect::lyrics::Songtext& s,
                         const QString&) {
                         ++funde;
                         fund = s;
                     });

    const QByteArray suche =
        R"([{"id":21,"trackName":"Try","artistName":"Schiller","albumName":"Remix","duration":420,)"
        R"("instrumental":false,"plainLyrics":"remix\n","syncedLyrics":null},)"
        R"({"id":22,"trackName":"Try","artistName":"Schiller","albumName":"Single","duration":214,)"
        R"("instrumental":false,"plainLyrics":"single\n","syncedLyrics":null},)"
        R"({"id":23,"trackName":"Try","artistName":"Schiller","albumName":"Album","duration":216,)"
        R"("instrumental":false,"plainLyrics":"album\n","syncedLyrics":"[00:01.00] album\n"}])";

    // 404 zum vollen Titel: nicht aufgeben, sondern ohne Zusaetze suchen
    online.response(t, 404, -1, QByteArray());
    CHECK(stand == LyricsFetch::Laedt);
    CHECK(funde == 0);
    // die Suche: Remix (420 s) faellt durch, von den passenden gewinnt die synchrone
    online.response(t, 200, -1, suche);
    REQUIRE(funde == 1);
    CHECK(stand == LyricsFetch::Gefunden);
    CHECK(lumi::audio::lrclibId(fund.herkunft) == 23);
    CHECK(fund.synchron);

    // keine Fassung mit passender Dauer: nichts uebernehmen — das entscheidet der Mensch
    TrackInfo lang = t;
    lang.filePath = tmp.path() + "/y.mp3";
    lang.durationMs = 300000;
    online.search(TrackInfo{});
    online.response(lang, 404, -1, QByteArray());
    online.response(lang, 200, -1, suche);
    CHECK(funde == 1);
    CHECK(stand == LyricsFetch::NichtGefunden);

    // ein Titel OHNE Zusaetze: 404 bleibt 404, keine zweite Anfrage
    TrackInfo schlicht = t;
    schlicht.title = "Try";
    schlicht.artist = "Schiller";
    online.search(TrackInfo{});
    online.response(schlicht, 404, -1, QByteArray());
    CHECK(stand == LyricsFetch::NichtGefunden);
}

// S87, Befund Patrik: derselbe Song auf zwei Alben („feat." gegen „Feat." —
// unter Windows derselbe Dateiname). Wer fuer die eine Fassung einen Text
// waehlte, ueberschrieb den der anderen; beim naechsten Laden stand wieder
// der alte da. Die Dauer in der Datei haelt die Fassungen auseinander.
TEST_CASE("SongtextQuelle: zwei Fassungen eines Songs teilen sich den Namen nicht mehr")
{
    namespace ly = lumi::multieffect::lyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    TrackInfo kurz;
    kurz.filePath = tmp.path() + "/a/lied.mp3";
    kurz.title = "Lied (feat. X)";
    kurz.artist = "Wer";
    kurz.durationMs = 181000;
    TrackInfo lang = kurz;
    lang.filePath = tmp.path() + "/b/lied.mp3";
    lang.title = "Lied (Feat. X)";
    lang.durationMs = 242000;

    ly::Songtext a = ly::leseLrc("[00:01.00]kurze Fassung\n");
    a.herkunft = "LRCLIB id 1";
    ly::Songtext b = ly::leseLrc("[00:01.00]lange Fassung\n");
    b.herkunft = "LRCLIB id 2";

    // die erste bekommt den gemeinsamen Namen, mit ihrer Dauer in der Datei
    const ly::Songtext ersteDatei = lumi::audio::applyLyrics(kurz, a, nutzer);
    CHECK(QFileInfo(QString::fromStdString(ersteDatei.datei)).fileName() ==
          "Wer - Lied (feat. X).lrc");
    CHECK(findLyrics(kurz, nutzer).laengeMs == 181000);
    // fuer die zweite gilt diese Datei NICHT (61 s Unterschied) …
    CHECK(findLyrics(lang, nutzer).leer());
    // … und ihr Text landet unter dem Namen der Fassung
    const ly::Songtext zweiteDatei = lumi::audio::applyLyrics(lang, b, nutzer);
    CHECK(QFileInfo(QString::fromStdString(zweiteDatei.datei)).fileName() ==
          "Wer - Lied (Feat. X) [4-02].lrc");
    CHECK(findLyrics(kurz, nutzer).zeilen.at(0).text == "kurze Fassung");
    CHECK(findLyrics(lang, nutzer).zeilen.at(0).text == "lange Fassung");

    // eine neue Wahl fuer die lange Fassung laesst die kurze unberuehrt
    ly::Songtext c = ly::leseLrc("[00:01.00]bessere lange Fassung\n");
    c.herkunft = "LRCLIB id 3";
    (void)lumi::audio::applyLyrics(lang, c, nutzer);
    CHECK(findLyrics(kurz, nutzer).zeilen.at(0).text == "kurze Fassung");
    CHECK(findLyrics(lang, nutzer).zeilen.at(0).text == "bessere lange Fassung");

    // gleiche Dauer (±2,5 s) = dieselbe Aufnahme: sie teilen sich den Text
    TrackInfo zwilling = kurz;
    zwilling.filePath = tmp.path() + "/c/lied.mp3";
    zwilling.durationMs = 182500;
    CHECK(findLyrics(zwilling, nutzer).zeilen.at(0).text == "kurze Fassung");

    // eine Datei OHNE Dauerangabe (selbst angelegt, aelter) gilt fuer alle
    schreibe(nutzer + "/Wer - Anderes.lrc", kSync);
    TrackInfo x;
    x.filePath = tmp.path() + "/x.mp3";
    x.title = "Anderes";
    x.artist = "Wer";
    x.durationMs = 99000;
    CHECK(lumi::audio::lyricsFit(findLyrics(x, nutzer), x));
    CHECK_FALSE(findLyrics(x, nutzer).leer());
}

// --- S87: der Dienst antwortet oft mit 503 „gleich noch einmal" — ohne
// Wiederholung erschien der Text erst beim naechsten Abspielen

TEST_CASE("SongtextOnline: Wartezeit waechst, Retry-After geht vor, nach fuenf ist Schluss")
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

TEST_CASE("SongtextOnline: 503 setzt die Wiederholung an, die naechste Antwort liefert den Text")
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
    std::vector<LyricsFetch> staende;
    int funde = 0;
    QString fundPfad;
    lumi::multieffect::lyrics::Songtext fund;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString& pfad, LyricsFetch s) {
                         CHECK(pfad == t.filePath);
                         staende.push_back(s);
                     });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString& pfad, const lumi::multieffect::lyrics::Songtext& text,
                         const QString&) {
                         ++funde;
                         fundPfad = pfad;
                         fund = text;
                     });

    // beschaeftigt: kein Fund, aber auch kein Ende — es wird gewartet
    online.response(t, 503, 1, QByteArray());
    REQUIRE(staende.size() == 1);
    CHECK(staende.back() == LyricsFetch::Wartet);
    CHECK(funde == 0);

    // die Wiederholung gelingt: Fund fuer DENSELBEN Titel, gespeichert, gemeldet
    online.response(t, 200, -1,
                   R"({"id":7,"instrumental":false,"plainLyrics":"eins\n",)"
                   R"("syncedLyrics":"[00:01.00] eins\n"})");
    CHECK(funde == 1);
    CHECK(fundPfad == t.filePath);
    CHECK(fund.synchron);
    CHECK(staende.back() == LyricsFetch::Gefunden);
    CHECK(QFile::exists(tmp.path() + "/nutzer/Wer - Lied.lrc"));
}

TEST_CASE("SongtextOnline: 404 und instrumental = nicht gefunden; Dauer-503 gibt auf")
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
    LyricsFetch stand = LyricsFetch::Ruhe;
    int funde = 0;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch s) { stand = s; });
    QObject::connect(&online, &lumi::audio::LyricsOnline::found, &online,
                     [&](const QString&, const lumi::multieffect::lyrics::Songtext&,
                         const QString&) { ++funde; });

    online.response(t, 404, -1, R"({"message":"Failed to find specified track","statusCode":404})");
    CHECK(stand == LyricsFetch::NichtGefunden);
    online.response(t, 200, -1, R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})");
    CHECK(stand == LyricsFetch::NichtGefunden);
    online.response(t, 0, -1, QByteArray());  // kein Netz
    CHECK(stand == LyricsFetch::Fehlgeschlagen);

    // fuenf Wiederholungen werden angesetzt, die sechste Absage beendet die Suche
    for (int i = 0; i < 5; ++i)
    {
        online.response(t, 503, 1, QByteArray());
        CHECK(stand == LyricsFetch::Wartet);
    }
    online.response(t, 503, 1, QByteArray());
    CHECK(stand == LyricsFetch::Fehlgeschlagen);
    CHECK(funde == 0);
    // kein Songtext gespeichert — nur der Merker „online nichts gefunden" (S88)
    CHECK(QDir(tmp.path()).entryList(QDir::Files) == QStringList{"notfound.json"});
}

// S88: bis S87 loeste ein Titel ohne Text bei jedem Abspielen eine Anfrage aus.
TEST_CASE("SongtextOnline: Merker — nichts gefunden wird eine Weile nicht wieder gefragt")
{
    using lumi::audio::LyricsFetch;
    using lumi::audio::lyricsMiss;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    const QDate tag(2026, 10, 2);
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.album = "Platte";
    t.durationMs = 200000;

    // Gegenprobe: ohne Merker gilt nichts, und eine Datei gibt es nicht
    CHECK_FALSE(lyricsMiss(t, nutzer, tag));
    CHECK_FALSE(QFile::exists(nutzer + "/notfound.json"));

    // nicht gefunden: 7 Tage; Schreibweise und Leerraum zaehlen nicht
    lumi::audio::rememberLyricsMiss(t, false, nutzer, tag);
    CHECK(lyricsMiss(t, nutzer, tag));
    TrackInfo gross = t;
    gross.title = " LIED ";
    CHECK(lyricsMiss(gross, nutzer, tag));
    CHECK(lyricsMiss(t, nutzer, tag.addDays(6)));
    CHECK_FALSE(lyricsMiss(t, nutzer, tag.addDays(7)));
    CHECK_FALSE(lyricsMiss(t, nutzer, tag.addDays(-1)));  // Uhr zurueckgestellt
    // eine andere Fassung (Dauer, Album) ist ein anderer Titel
    TrackInfo andere = t;
    andere.durationMs = 260000;
    CHECK_FALSE(lyricsMiss(andere, nutzer, tag));
    andere = t;
    andere.album = "Andere Platte";
    CHECK_FALSE(lyricsMiss(andere, nutzer, tag));

    // instrumental: 30 Tage; der neue Merker ersetzt den alten
    lumi::audio::rememberLyricsMiss(t, true, nutzer, tag);
    CHECK(lyricsMiss(t, nutzer, tag.addDays(29)));
    CHECK_FALSE(lyricsMiss(t, nutzer, tag.addDays(30)));

    // Abgelaufenes faellt beim naechsten Schreiben aus der Datei
    TrackInfo spaeter = t;
    spaeter.title = "Spaeter";
    lumi::audio::rememberLyricsMiss(spaeter, false, nutzer, tag.addDays(40));
    CHECK(lumi::audio::forgetLyricsMisses(nutzer, tag.addDays(40)) == 1);
    CHECK_FALSE(QFile::exists(nutzer + "/notfound.json"));
    CHECK_FALSE(lyricsMiss(spaeter, nutzer, tag.addDays(40)));

    // der Abruf setzt den Merker selbst: 404, instrumental, keine passende Dauer
    lumi::audio::LyricsOnline online;
    online.setUserFolder(nutzer);
    LyricsFetch stand = LyricsFetch::Ruhe;
    QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                     [&](const QString&, LyricsFetch s) { stand = s; });
    online.response(t, 404, -1, QByteArray());
    CHECK(lyricsMiss(t, nutzer));
    CHECK_FALSE(lyricsMiss(t, nutzer, QDate::currentDate().addDays(7)));
    (void)lumi::audio::forgetLyricsMisses(nutzer);
    online.response(t, 200, -1, R"({"instrumental":true,"plainLyrics":null,"syncedLyrics":null})");
    CHECK(lyricsMiss(t, nutzer, QDate::currentDate().addDays(29)));
    (void)lumi::audio::forgetLyricsMisses(nutzer);
    TrackInfo zusatz = t;
    zusatz.title = "Lied (Video Version)";
    online.search(TrackInfo{});
    online.response(zusatz, 404, -1, QByteArray());  // -> zweite Stufe
    CHECK_FALSE(lyricsMiss(zusatz, nutzer));  // noch nicht entschieden
    online.response(zusatz, 200, -1, "[]");
    CHECK(stand == LyricsFetch::NichtGefunden);
    CHECK(lyricsMiss(zusatz, nutzer));

    // kein Merker bei „beschaeftigt" und bei Netzfehlern — das sagt nichts ueber den Titel
    (void)lumi::audio::forgetLyricsMisses(nutzer);
    online.search(TrackInfo{});
    online.response(t, 503, 1, QByteArray());
    online.response(t, 0, -1, QByteArray());
    CHECK(stand == LyricsFetch::Fehlgeschlagen);
    CHECK_FALSE(lyricsMiss(t, nutzer));

    // eine Freigabe in der Sperrliste vergisst die Merker (sie soll sofort wirken)
    lumi::audio::blockLyrics(7, "Wer - Lied", nutzer);
    lumi::audio::rememberLyricsMiss(t, false, nutzer);
    lumi::audio::unblockLyrics(7, nutzer);
    CHECK_FALSE(lyricsMiss(t, nutzer));
}

// S88 (Entscheid Patrik a): Versatz je Titel in offsets.json — fuer jede
// Quelle gleich, keine Songtext-Datei wird dafuer angefasst.
TEST_CASE("SongtextQuelle: Versatz je Titel — festhalten, je Fassung getrennt, 0 entfernt")
{
    using lumi::audio::setLyricsTitleOffset;
    using lumi::audio::lyricsTitleOffsetMs;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    TrackInfo t;
    t.filePath = tmp.path() + "/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;

    // Gegenprobe: ohne Ablage 0, und Lesen legt nichts an
    CHECK(lyricsTitleOffsetMs(t, nutzer) == 0);
    CHECK_FALSE(QDir(nutzer).exists());

    REQUIRE(setLyricsTitleOffset(t, -350, nutzer));
    CHECK(lyricsTitleOffsetMs(t, nutzer) == -350);
    TrackInfo gross = t;
    gross.artist = "WER";
    gross.filePath = tmp.path() + "/anderswo/x.mp3";  // der Pfad zaehlt nicht
    CHECK(lyricsTitleOffsetMs(gross, nutzer) == -350);
    // eine andere Fassung (Dauer) hat ihren eigenen Versatz
    TrackInfo lang = t;
    lang.durationMs = 260000;
    CHECK(lyricsTitleOffsetMs(lang, nutzer) == 0);
    REQUIRE(setLyricsTitleOffset(lang, 500, nutzer));
    CHECK(lyricsTitleOffsetMs(t, nutzer) == -350);
    CHECK(lyricsTitleOffsetMs(lang, nutzer) == 500);

    // neu setzen ersetzt (kein zweiter Eintrag), 0 entfernt
    REQUIRE(setLyricsTitleOffset(t, 120, nutzer));
    CHECK(lyricsTitleOffsetMs(t, nutzer) == 120);
    REQUIRE(setLyricsTitleOffset(t, 0, nutzer));
    CHECK(lyricsTitleOffsetMs(t, nutzer) == 0);
    CHECK(lyricsTitleOffsetMs(lang, nutzer) == 500);
    REQUIRE(setLyricsTitleOffset(lang, 0, nutzer));
    CHECK_FALSE(QFile::exists(nutzer + "/offsets.json"));  // nichts mehr festzuhalten

    // ein Titel ohne Namen laesst sich nicht festhalten
    CHECK_FALSE(setLyricsTitleOffset(TrackInfo{}, 100, nutzer));
}

// S88 („Lyrics file…", Entscheid Patrik: kopieren): die gewaehlte Datei liegt
// danach unter dem Namen des Titels im Benutzerordner, das Original bleibt.
TEST_CASE("SongtextQuelle: Lyrics file — Datei zuweisen = unveraendert in den Benutzerordner kopieren")
{
    using lumi::audio::assignLyrics;
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString nutzer = tmp.path() + "/nutzer";
    const QString fremd = tmp.path() + "/sammlung";
    TrackInfo t;
    t.filePath = tmp.path() + "/musik/x.mp3";
    t.title = "Lied";
    t.artist = "Wer";
    t.durationMs = 200000;

    // Gegenprobe: vorher gibt es fuer den Titel nichts
    CHECK(findLyrics(t, nutzer).leer());

    // synchron -> .lrc, Byte fuer Byte (auch Kopfzeilen, die das Modell nicht kennt)
    const char* inhalt = "[ar:Wer]\n[ti:Lied]\n[00:01.00]synchron\n";
    schreibe(fremd + "/irgendein name.lrc", inhalt);
    auto z = assignLyrics(t, fremd + "/irgendein name.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.lrc");
    CHECK_FALSE(z.covered);
    CHECK(z.valid.synchron);
    CHECK(z.valid.zeilen.at(0).text == "synchron");
    CHECK(QFile::exists(fremd + "/irgendein name.lrc"));  // das Original bleibt
    {
        QFile f(z.target);
        REQUIRE(f.open(QIODevice::ReadOnly));
        CHECK(f.readAll() == QByteArray(inhalt));
    }

    // noch einmal mit anderer Datei: die Kopie wird ersetzt
    schreibe(fremd + "/besser.lrc", "[00:02.00]besser\n");
    z = assignLyrics(t, fremd + "/besser.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK(z.valid.zeilen.at(0).text == "besser");

    // die Datei liegt schon an ihrem Platz: in Ordnung, nichts geht verloren
    z = assignLyrics(t, nutzer + "/Wer - Lied.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK(z.valid.zeilen.at(0).text == "besser");

    // unsynchron -> .txt; die eigene .lrc daneben bleibt liegen und gewinnt: verdeckt
    schreibe(fremd + "/nur text.lrc", "nur Text\n");  // Endung .lrc, aber ohne Zeitmarken
    z = assignLyrics(t, fremd + "/nur text.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK(QFileInfo(z.target).fileName() == "Wer - Lied.txt");
    CHECK(z.covered);
    CHECK(z.valid.zeilen.at(0).text == "besser");
    CHECK(QFile::exists(nutzer + "/Wer - Lied.lrc"));

    // eine von LumiViz GEHOLTE .lrc weicht der zugewiesenen .txt
    QFile::remove(nutzer + "/Wer - Lied.lrc");
    QFile::remove(nutzer + "/Wer - Lied.txt");
    schreibe(nutzer + "/Wer - Lied.lrc",
             "[re:LumiViz]\n[source:LRCLIB id 7, fetched 2026-10-01]\n[00:01.00]geholt\n");
    REQUIRE_FALSE(findLyrics(t, nutzer).herkunft.empty());  // der Vermerk wird gelesen
    z = assignLyrics(t, fremd + "/nur text.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK_FALSE(z.covered);
    CHECK_FALSE(QFile::exists(nutzer + "/Wer - Lied.lrc"));
    CHECK(z.valid.zeilen.at(0).text == "nur Text");

    // eingebetteter synchroner Text hat Vorrang: kopiert, aber verdeckt
    TrackInfo eingebettet = t;
    eingebettet.lyricsSynced = "[00:01.00]aus der Datei\n";
    z = assignLyrics(eingebettet, fremd + "/besser.lrc", nutzer);
    REQUIRE(z.ok);
    CHECK(z.covered);
    CHECK(z.valid.zeilen.at(0).text == "aus der Datei");

    // nichts Lesbares, fehlende Datei, Titel ohne Namen: nichts wird angefasst
    schreibe(fremd + "/leer.txt", "   \n");
    const QStringList vorher = QDir(nutzer).entryList(QDir::Files);
    CHECK_FALSE(assignLyrics(t, fremd + "/leer.txt", nutzer).ok);
    CHECK_FALSE(assignLyrics(t, fremd + "/gibt es nicht.lrc", nutzer).ok);
    TrackInfo namenlos;
    namenlos.filePath = t.filePath;
    CHECK_FALSE(assignLyrics(namenlos, fremd + "/besser.lrc", nutzer).ok);
    CHECK(QDir(nutzer).entryList(QDir::Files) == vorher);
}

// Der Weg ueber `suche` braucht die Einstellung „Search lyrics online" — in
// abgeschotteten QSettings, die echten bleiben unberuehrt.
TEST_CASE("SongtextOnline: Merker — suche() fragt den gemerkten Titel nicht an")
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
        LyricsFetch stand = LyricsFetch::Ruhe;
        QObject::connect(&online, &lumi::audio::LyricsOnline::state, &online,
                         [&](const QString&, LyricsFetch s) { stand = s; });

        // Gegenprobe: ohne Merker setzt suche() die Anfrage an (Atempause laeuft)
        online.search(t);
        CHECK(stand == LyricsFetch::Laedt);
        online.search(TrackInfo{});  // abbrechen, bevor etwas hinausgeht
        CHECK(stand == LyricsFetch::Ruhe);

        lumi::audio::rememberLyricsMiss(t, false, tmp.path());
        online.search(t);
        CHECK(stand == LyricsFetch::NichtGefunden);
        online.search(TrackInfo{});
    }
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(app);
}
