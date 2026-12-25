/**
 ****************************************************************************************
 * @file   test_LyricsModel.cpp
 * @brief  Lyrics model: reading and writing LRC, current line, words, voices
 *
 * @details
 * Session 86. Pure string work (`LyricsModel.hpp`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/LyricsModel.hpp"

using namespace lumi::multieffect::lyrics;

TEST_CASE("LyricsModel: timestamps in all notations; header lines; sorting")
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
    CHECK(s.rows[3].text == "vierte");  // \r cut off
}

TEST_CASE("LyricsModel: several stamps per line repeat it; an empty line stays")
{
    const Lyrics s = readLrc("[00:10.00][00:40.00]Refrain\n[00:20.00]\n");
    REQUIRE(s.rows.size() == 3);
    CHECK(s.rows[0].text == "Refrain");
    CHECK(s.rows[1].text.empty());  // Pause: the display becomes empty
    CHECK(s.rows[1].timeMs == 20000);
    CHECK(s.rows[2].text == "Refrain");
    CHECK(s.rows[2].timeMs == 40000);
}

TEST_CASE("LyricsModel: without a timestamp unsynced — even in a .lrc")
{
    const Lyrics s = readLrc("\n\nErste Zeile\nZweite Zeile\n\nNeue Strophe\n[Refrain]\n\n");
    CHECK_FALSE(s.synced);
    REQUIRE(s.rows.size() == 5);
    CHECK(s.rows[0].text == "Erste Zeile");
    CHECK(s.rows[2].text.empty());           // the verse separator stays
    CHECK(s.rows[4].text == "[Refrain]");    // a square bracket without a time is text
    CHECK(s.rows[0].timeMs == -1);
    CHECK(lineAt(s, 99999) == -1);
}

TEST_CASE("LyricsModel: current line and offset")
{
    Lyrics s = readLrc("[00:10.00]a\n[00:20.00]b\n[00:30.00]c\n");
    CHECK(lineAt(s, 0) == -1);       // before the first line
    CHECK(lineAt(s, 9999) == -1);
    CHECK(lineAt(s, 10000) == 0);
    CHECK(lineAt(s, 19999) == 0);
    CHECK(lineAt(s, 20000) == 1);
    CHECK(lineAt(s, 999999) == 2);

    // [offset:+500]: the text appears 500 ms EARLIER
    s = readLrc("[offset:500]\n[00:10.00]a\n");
    CHECK(s.offsetMs == 500);
    CHECK(lineAt(s, 9400) == -1);
    CHECK(lineAt(s, 9500) == 0);
    s = readLrc("[offset:-500]\n[00:10.00]a\n");
    CHECK(lineAt(s, 10000) == -1);
    CHECK(lineAt(s, 10500) == 0);
}

TEST_CASE("LyricsModel: word timestamps (extended LRC)")
{
    const Lyrics s = readLrc("[00:10.00]How <00:10.50>does <00:11.20>it feel\n");
    REQUIRE(s.rows.size() == 1);
    const Row& z = s.rows[0];
    CHECK(z.text == "How does it feel");
    REQUIRE(z.words.size() == 3);
    CHECK(z.words[0].text == "How ");
    CHECK(z.words[0].timeMs == 10000);  // the first piece carries the time of the line
    CHECK(z.words[1].timeMs == 10500);
    CHECK(z.words[2].text == "it feel");
    CHECK(wordsAt(s, z, 9000) == 0);
    CHECK(wordsAt(s, z, 10000) == 1);
    CHECK(wordsAt(s, z, 10700) == 2);
    CHECK(wordsAt(s, z, 60000) == 3);
    // without word markers the list stays empty
    CHECK(readLrc("[00:10.00]a < b\n").rows[0].words.empty());
    CHECK(readLrc("[00:10.00]a < b\n").rows[0].text == "a < b");
}

TEST_CASE("LyricsModel: voice marks for duets apply until the next one")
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
    CHECK(s.rows[2].voice == Voice::One);  // still applies
    CHECK(s.rows[3].voice == Voice::Two);
    CHECK(s.rows[4].voice == Voice::Both);
    CHECK(s.rows[4].text == "beide");
    CHECK(s.rows[5].voice == Voice::Two);
    CHECK(s.rows[6].voice == Voice::Both);
    CHECK(s.rows[7].voice == Voice::One);
}

TEST_CASE("LyricsModel: writing and reading again gives the same")
{
    Lyrics s = readLrc("[offset:-250]\n"
                         "[00:10.00]v1: How <00:10.50>does <00:11.20>it feel\n"
                         "[00:20.00]v2: To treat me\n"
                         "[00:30.00]\n"
                         "[00:40.00]v1+v2: like you do\n");
    const std::string lrc = writeLrc(s);
    const Lyrics again = readLrc(lrc);
    CHECK(again == s);
    CHECK(lrc.find("[offset:-250]") == 0);

    // Synchronizing afterwards: an unsynchronized text gets times and is synchronized after that
    Lyrics raw = readLrc("eins\nzwei\n");
    REQUIRE_FALSE(raw.synced);
    raw.rows[0].timeMs = 1500;
    raw.rows[1].timeMs = 4250;
    const Lyrics done = readLrc(writeLrc(raw));
    CHECK(done.synced);
    CHECK(done.rows[1].timeMs == 4250);
    CHECK(lineAt(done, 2000) == 0);
}

TEST_CASE("LyricsModel: the origin remark is in the file and not in the text")
{
    // synchronized: header lines first, the lines stay untouched
    Lyrics s = readLrc("[00:05.00]eins\n[00:09.00]zwei\n");
    s.origin = "LRCLIB id 3396226, fetched 2026-10-01";
    const std::string lrc = writeLrc(s);
    CHECK(lrc.find("[re:LumiViz]\n[source:LRCLIB id 3396226, fetched 2026-10-01]\n") == 0);
    const Lyrics again = readLrc(lrc);
    CHECK(again.origin == "LRCLIB id 3396226, fetched 2026-10-01");
    REQUIRE(again.rows.size() == 2);  // the header lines are NOT text lines
    CHECK(again.rows[0].text == "eins");
    CHECK(again == s);

    // unsynchronized (.txt): the same remark, the block still begins with the first line
    Lyrics raw = readLrc("erste Zeile\nzweite Zeile\n");
    raw.origin = "LRCLIB id 7, fetched 2026-10-01";
    const Lyrics txt = readLrc(writeLrc(raw));
    CHECK_FALSE(txt.synced);
    REQUIRE(txt.rows.size() == 2);
    CHECK(txt.rows[0].text == "erste Zeile");
    CHECK(txt.origin == "LRCLIB id 7, fetched 2026-10-01");

    // without a remark nothing is written — files created by the user stay as they are
    CHECK(writeLrc(readLrc("[00:05.00]eins\n")).find("[re:") == std::string::npos);
}

TEST_CASE("LyricsModel: UTF-8 BOM and broken stamps")
{
    const Lyrics s = readLrc("\xEF\xBB\xBF[00:01.00]mit BOM\n[00:99.00]keine Zeit\n[xx]\n");
    REQUIRE(s.synced);
    REQUIRE(s.rows.size() == 1);  // the lines without a valid time are dropped in the synchronized text
    CHECK(s.rows[0].text == "mit BOM");
    CHECK(readLrc("").empty());
}
