/**
 ****************************************************************************************
 * @file   test_TextTags.cpp
 * @brief  Vorlagen des Text-Knotens: Tags einsetzen, wahlfreie Abschnitte
 *
 * @details
 * Session 86. Reine Zeichenkettenarbeit (`TextTags.hpp`) — die Verdrahtung vom
 * Titelwechsel bis ins Bild prüft `test_FeldSteuerungGl` („Text S86: Tags").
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
    // ohne Platzhalter bleibt der Text, wie er ist
    CHECK(replaceTags("EINS;ZWEI", t) == "EINS;ZWEI");
    CHECK_FALSE(hasPlaceholder("EINS;ZWEI"));
    CHECK(hasPlaceholder("a {title}"));
}

TEST_CASE("TextTags: an unknown name and an open bracket stay literal")
{
    const SongTags t = full();
    CHECK(replaceTags("{titel}", t) == "{titel}");        // Tippfehler faellt auf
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
    // mehrere Platzhalter in einem Abschnitt: einer leer genuegt
    t = full();
    t.album.clear();
    CHECK(replaceTags("{title}[ ({album}, {year})]", t) == "Blue Monday");
    // ausserhalb eines Abschnitts bleibt ein leerer Tag einfach leer
    CHECK(replaceTags("{album}|{title}", t) == "|Blue Monday");
    // nichts geladen: alles leer
    CHECK(replaceTags(templateValue, SongTags{}) == "");
}

TEST_CASE("TextTags: a semicolon in the tag separates no words")
{
    SongTags t = full();
    t.artist = "A; B";
    // das Semikolon der VORLAGE trennt weiter, das im Wert wird zum Komma
    CHECK(replaceTags("{artist};{title}", t) == "A, B;Blue Monday");
}
