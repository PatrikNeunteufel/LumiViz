/**
 ****************************************************************************************
 * @file   TextTags.hpp
 * @brief  Vorlagen im Text-Knoten: Tags des laufenden Titels einsetzen
 *
 * @details
 * Session 86 (Wunsch Patrik, `Offene_Punkte` „Text-Knoten ausbauen"): der Text
 * eines Text-Knotens darf Platzhalter tragen, die beim Zeichnen durch die Tags
 * des laufenden Titels ersetzt werden.
 *
 * @code
 * [{artist} – ]{title}[ ({year})]
 * @endcode
 *
 * - `{name}` — Platzhalter; Namen ohne Rücksicht auf Groß-/Kleinschreibung:
 *   `title`, `artist`, `album`, `year`, `genre`, `track`, `file`. Ein
 *   unbekannter Name bleibt wörtlich stehen (ein Tippfehler fällt so auf).
 * - `[ … ]` — wahlfreier Abschnitt: er entfällt ganz, wenn ein Platzhalter
 *   darin leer ist. So hinterlässt ein fehlendes Jahr kein „ ()". Ein
 *   Abschnitt ohne Platzhalter bleibt wörtlich stehen, samt Klammern.
 * - Ein `;` in einem Tag-Wert wird zum Komma — das Semikolon trennt die Wörter
 *   des Text-Knotens.
 *
 * Reine Zeichenkettenarbeit, ohne Qt — in Unit-Tests ohne GL prüfbar.
 ****************************************************************************************
 */

#pragma once

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace lumi::multieffect::texttags
{

/// Tags des laufenden Titels (UTF-8). Leer = nicht vorhanden.
struct SongTags
{
    std::string title;
    std::string artist;
    std::string album;
    std::string year;
    std::string genre;
    std::string track;
    std::string file;  ///< Dateiname ohne Pfad und Endung

    [[nodiscard]] bool operator==(const SongTags&) const = default;
};

/// Die Namen der Platzhalter (Reihenfolge wie im Editor-Menue).
inline constexpr std::array<std::string_view, 7> kNames = {
    "title", "artist", "album", "year", "genre", "track", "file"};

/// Wert eines Platzhalters; nullptr = Name unbekannt.
[[nodiscard]] inline const std::string* value(const SongTags& t, std::string_view name)
{
    std::string tiny(name);
    for (char& c : tiny) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (tiny == "title") return &t.title;
    if (tiny == "artist") return &t.artist;
    if (tiny == "album") return &t.album;
    if (tiny == "year") return &t.year;
    if (tiny == "genre") return &t.genre;
    if (tiny == "track") return &t.track;
    if (tiny == "file") return &t.file;
    return nullptr;
}

/// Traegt die Vorlage ueberhaupt einen Platzhalter? (Schnelltest je Frame)
[[nodiscard]] inline bool hasPlaceholder(std::string_view templateValue)
{
    return templateValue.find('{') != std::string_view::npos;
}

namespace detail
{
/// Setzt die Platzhalter in `s` ein; `leer` meldet, ob einer leer war,
/// `gefunden`, ob es ueberhaupt einen bekannten gab.
inline std::string substitute(std::string_view s, const SongTags& t, bool& empty, bool& found)
{
    std::string out;
    for (std::size_t i = 0; i < s.size();)
    {
        if (s[i] == '{')
        {
            const std::size_t zu = s.find('}', i + 1);
            if (zu != std::string_view::npos)
            {
                if (const std::string* w = value(t, s.substr(i + 1, zu - i - 1)))
                {
                    found = true;
                    if (w->empty()) empty = true;
                    for (const char c : *w) out += c == ';' ? ',' : c;
                    i = zu + 1;
                    continue;
                }
            }
        }
        out += s[i++];
    }
    return out;
}
}  // namespace detail

/// Vorlage mit den Tags fuellen (siehe Dateikopf).
[[nodiscard]] inline std::string replaceTags(std::string_view templateValue, const SongTags& t)
{
    std::string out;
    for (std::size_t i = 0; i < templateValue.size();)
    {
        if (templateValue[i] == '[')
        {
            const std::size_t zu = templateValue.find(']', i + 1);
            if (zu != std::string_view::npos)
            {
                bool empty = false;
                bool found = false;
                const std::string inner =
                    detail::substitute(templateValue.substr(i + 1, zu - i - 1), t, empty, found);
                if (!found)
                    out += templateValue.substr(i, zu - i + 1);  // kein Platzhalter: woertlich
                else if (!empty)
                    out += inner;
                i = zu + 1;
                continue;
            }
        }
        // bis zum naechsten '[' (oder Ende) am Stueck einsetzen
        const std::size_t next = templateValue.find('[', i + 1);
        const std::size_t end = next == std::string_view::npos ? templateValue.size() : next;
        bool empty = false;
        bool found = false;
        out += detail::substitute(templateValue.substr(i, end - i), t, empty, found);
        i = end;
    }
    return out;
}

}  // namespace lumi::multieffect::texttags
