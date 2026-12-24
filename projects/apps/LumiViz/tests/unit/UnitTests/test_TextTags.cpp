/**
 ****************************************************************************************
 * @file   test_TextTags.cpp
 * @brief  Templates of the text node: filling in tags, optional sections
 *
 * @details
 * Session 86. Pure string work (`TextTags.hpp`) — the wiring from the
 * title change to the image is checked by `test_FeldSteuerungGl` ("Text S86: Tags").
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/TextTags.hpp"

using namespace lumi::multieffect::texttags;

namespace
{
SongTags full()
{
    SongTags t;
    t.title = "Blue Monday";
    t.artist = "New Order";
    t.album = "Substance";
    t.year = "1983";
    t.genre = "Synthpop";
    t.track = "7";
    t.file = "07 - Blue Monday";
    return t;
}
}  // namespace

TEST_CASE("TextTags: placeholders are filled in; names ignore case")
{
    const SongTags t = full();
    CHECK(replaceTags("{title}", t) == "Blue Monday");
    CHECK(replaceTags("{Artist} - {TITLE}", t) == "New Order - Blue Monday");
    CHECK(replaceTags("{track}. {title} ({album}, {year}) [{genre}]", t) ==
          "7. Blue Monday (Substance, 1983) Synthpop");
    CHECK(replaceTags("{file}", t) == "07 - Blue Monday");
    // without placeholders the text stays as it is
    CHECK(replaceTags("EINS;ZWEI", t) == "EINS;ZWEI");
    CHECK_FALSE(hasPlaceholder("EINS;ZWEI"));
    CHECK(hasPlaceholder("a {title}"));
}

TEST_CASE("TextTags: an unknown name and an open bracket stay literal")
{
    const SongTags t = full();
    CHECK(replaceTags("{titel}", t) == "{titel}");        // a typo is noticeable
    CHECK(replaceTags("{title", t) == "{title");
    CHECK(replaceTags("a } b", t) == "a } b");
    CHECK(replaceTags("[ohne Platzhalter]", t) == "[ohne Platzhalter]");
    CHECK(replaceTags("[offen {title}", t) == "[offen Blue Monday");
}

TEST_CASE("TextTags: an optional section is dropped if a tag in it is empty")
{
    SongTags t = full();
    const char* templateValue = "[{artist} - ]{title}[ ({year})]";
    CHECK(replaceTags(templateValue, t) == "New Order - Blue Monday (1983)");
    t.year.clear();
    CHECK(replaceTags(templateValue, t) == "New Order - Blue Monday");
    t.artist.clear();
    CHECK(replaceTags(templateValue, t) == "Blue Monday");
    // several placeholders in one section: one empty one is enough
    t = full();
    t.album.clear();
    CHECK(replaceTags("{title}[ ({album}, {year})]", t) == "Blue Monday");
    // outside a section an empty tag simply stays empty
    CHECK(replaceTags("{album}|{title}", t) == "|Blue Monday");
    // nothing loaded: everything empty
    CHECK(replaceTags(templateValue, SongTags{}) == "");
}

TEST_CASE("TextTags: a semicolon in the tag separates no words")
{
    SongTags t = full();
    t.artist = "A; B";
    // the semicolon of the TEMPLATE still separates, the one in the value becomes a comma
    CHECK(replaceTags("{artist};{title}", t) == "A, B;Blue Monday");
}
