/**
 ****************************************************************************************
 * @file   test_LyricsModel.cpp
 * @brief  Songtext-Modell: LRC lesen und schreiben, laufende Zeile, Worte, Stimmen
 *
 * @details
 * Session 86. Reine Zeichenkettenarbeit (`LyricsModel.hpp`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/LyricsModel.hpp"

using namespace lumi::multieffect::lyrics;

TEST_CASE("LyricsModel: Zeitmarken in allen Schreibweisen, Kopfzeilen, Sortierung")
{
    const Lyrics s = readLrc("[ar:New Order]\n"
                               "[ti:Blue Monday]\n"
                               "[00:12.50]zweite\n"
                               "[00:05]erste\n"
                               "[01:02.345]vierte\r\n"
                               "[00:30:07]dritte\n");
    REQUIRE(s.synced);
    REQUIRE(s.rows.size() == 4);
    CHECK(s.rows[0].text == "erste");
    CHECK(s.rows[0].timeMs == 5000);
    CHECK(s.rows[1].timeMs == 12500);
    CHECK(s.rows[2].text == "dritte");
    CHECK(s.rows[2].timeMs == 30070);
    CHECK(s.rows[3].timeMs == 62345);
    CHECK(s.rows[3].text == "vierte");  // \r abgeschnitten
}

TEST_CASE("LyricsModel: mehrere Marken je Zeile wiederholen sie; leere Zeile bleibt")
{
    const Lyrics s = readLrc("[00:10.00][00:40.00]Refrain\n[00:20.00]\n");
    REQUIRE(s.rows.size() == 3);
    CHECK(s.rows[0].text == "Refrain");
    CHECK(s.rows[1].text.empty());  // Pause: die Anzeige wird leer
    CHECK(s.rows[1].timeMs == 20000);
    CHECK(s.rows[2].text == "Refrain");
    CHECK(s.rows[2].timeMs == 40000);
}

TEST_CASE("LyricsModel: ohne Zeitmarke unsynchron — auch in einer .lrc")
{
    const Lyrics s = readLrc("\n\nErste Zeile\nZweite Zeile\n\nNeue Strophe\n[Refrain]\n\n");
    CHECK_FALSE(s.synced);
    REQUIRE(s.rows.size() == 5);
    CHECK(s.rows[0].text == "Erste Zeile");
    CHECK(s.rows[2].text.empty());           // Strophentrenner bleibt
    CHECK(s.rows[4].text == "[Refrain]");    // eckige Klammer ohne Zeit ist Text
    CHECK(s.rows[0].timeMs == -1);
    CHECK(lineAt(s, 99999) == -1);
}

TEST_CASE("LyricsModel: laufende Zeile und Versatz")
{
    Lyrics s = readLrc("[00:10.00]a\n[00:20.00]b\n[00:30.00]c\n");
    CHECK(lineAt(s, 0) == -1);       // vor der ersten Zeile
    CHECK(lineAt(s, 9999) == -1);
    CHECK(lineAt(s, 10000) == 0);
    CHECK(lineAt(s, 19999) == 0);
    CHECK(lineAt(s, 20000) == 1);
    CHECK(lineAt(s, 999999) == 2);

    // [offset:+500]: der Text erscheint 500 ms FRUEHER
    s = readLrc("[offset:500]\n[00:10.00]a\n");
    CHECK(s.offsetMs == 500);
    CHECK(lineAt(s, 9400) == -1);
    CHECK(lineAt(s, 9500) == 0);
    s = readLrc("[offset:-500]\n[00:10.00]a\n");
    CHECK(lineAt(s, 10000) == -1);
    CHECK(lineAt(s, 10500) == 0);
}

TEST_CASE("LyricsModel: Wort-Zeitmarken (erweitertes LRC)")
{
    const Lyrics s = readLrc("[00:10.00]How <00:10.50>does <00:11.20>it feel\n");
    REQUIRE(s.rows.size() == 1);
    const Row& z = s.rows[0];
    CHECK(z.text == "How does it feel");
    REQUIRE(z.words.size() == 3);
    CHECK(z.words[0].text == "How ");
    CHECK(z.words[0].timeMs == 10000);  // das erste Stueck traegt die Zeilen-Zeit
    CHECK(z.words[1].timeMs == 10500);
    CHECK(z.words[2].text == "it feel");
    CHECK(wordsAt(s, z, 9000) == 0);
    CHECK(wordsAt(s, z, 10000) == 1);
    CHECK(wordsAt(s, z, 10700) == 2);
    CHECK(wordsAt(s, z, 60000) == 3);
    // ohne Wort-Marken bleibt die Liste leer
    CHECK(readLrc("[00:10.00]a < b\n").rows[0].words.empty());
    CHECK(readLrc("[00:10.00]a < b\n").rows[0].text == "a < b");
}

TEST_CASE("LyricsModel: Stimm-Marken fuer Duette gelten bis zur naechsten")
{
    const Lyrics s = readLrc("[00:01.00]ohne\n"
                               "[00:02.00]v1: sie\n"
                               "[00:03.00]noch sie\n"
                               "[00:04.00]V2: er\n"
                               "[00:05.00]v1+v2: beide\n"
                               "[00:06.00]F: zweite\n"
                               "[00:07.00]D: wieder beide\n"
                               "[00:08.00]M: erste\n");
    REQUIRE(s.rows.size() == 8);
    CHECK(s.rows[0].voice == Voice::None);
    CHECK(s.rows[1].voice == Voice::One);
    CHECK(s.rows[1].text == "sie");
    CHECK(s.rows[2].voice == Voice::One);  // gilt weiter
    CHECK(s.rows[3].voice == Voice::Two);
    CHECK(s.rows[4].voice == Voice::Both);
    CHECK(s.rows[4].text == "beide");
    CHECK(s.rows[5].voice == Voice::Two);
    CHECK(s.rows[6].voice == Voice::Both);
    CHECK(s.rows[7].voice == Voice::One);
}

TEST_CASE("LyricsModel: schreiben und wieder lesen ergibt dasselbe")
{
    Lyrics s = readLrc("[offset:-250]\n"
                         "[00:10.00]v1: How <00:10.50>does <00:11.20>it feel\n"
                         "[00:20.00]v2: To treat me\n"
                         "[00:30.00]\n"
                         "[00:40.00]v1+v2: like you do\n");
    const std::string lrc = writeLrc(s);
    const Lyrics wieder = readLrc(lrc);
    CHECK(wieder == s);
    CHECK(lrc.find("[offset:-250]") == 0);

    // Nachsynchronisieren: ein unsynchroner Text bekommt Zeiten und ist danach synchron
    Lyrics roh = readLrc("eins\nzwei\n");
    REQUIRE_FALSE(roh.synced);
    roh.rows[0].timeMs = 1500;
    roh.rows[1].timeMs = 4250;
    const Lyrics fertig = readLrc(writeLrc(roh));
    CHECK(fertig.synced);
    CHECK(fertig.rows[1].timeMs == 4250);
    CHECK(lineAt(fertig, 2000) == 0);
}

TEST_CASE("LyricsModel: Herkunftsvermerk steht in der Datei und nicht im Text")
{
    // synchron: Kopfzeilen vorweg, die Zeilen bleiben unberuehrt
    Lyrics s = readLrc("[00:05.00]eins\n[00:09.00]zwei\n");
    s.origin = "LRCLIB id 3396226, fetched 2026-10-01";
    const std::string lrc = writeLrc(s);
    CHECK(lrc.find("[re:LumiViz]\n[source:LRCLIB id 3396226, fetched 2026-10-01]\n") == 0);
    const Lyrics wieder = readLrc(lrc);
    CHECK(wieder.origin == "LRCLIB id 3396226, fetched 2026-10-01");
    REQUIRE(wieder.rows.size() == 2);  // die Kopfzeilen sind KEINE Textzeilen
    CHECK(wieder.rows[0].text == "eins");
    CHECK(wieder == s);

    // unsynchron (.txt): derselbe Vermerk, der Block beginnt weiter mit der ersten Zeile
    Lyrics roh = readLrc("erste Zeile\nzweite Zeile\n");
    roh.origin = "LRCLIB id 7, fetched 2026-10-01";
    const Lyrics txt = readLrc(writeLrc(roh));
    CHECK_FALSE(txt.synced);
    REQUIRE(txt.rows.size() == 2);
    CHECK(txt.rows[0].text == "erste Zeile");
    CHECK(txt.origin == "LRCLIB id 7, fetched 2026-10-01");

    // ohne Vermerk wird nichts geschrieben — selbst angelegte Dateien bleiben, wie sie sind
    CHECK(writeLrc(readLrc("[00:05.00]eins\n")).find("[re:") == std::string::npos);
}

TEST_CASE("LyricsModel: UTF-8-BOM und kaputte Marken")
{
    const Lyrics s = readLrc("\xEF\xBB\xBF[00:01.00]mit BOM\n[00:99.00]keine Zeit\n[xx]\n");
    REQUIRE(s.synced);
    REQUIRE(s.rows.size() == 1);  // die Zeilen ohne gueltige Zeit fallen im synchronen Text weg
    CHECK(s.rows[0].text == "mit BOM");
    CHECK(readLrc("").empty());
}
