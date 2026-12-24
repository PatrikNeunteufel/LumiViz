/**
 ****************************************************************************************
 * @file   TextTags.hpp
 * @brief  Templates in the Text node: insert tags of the current title
 *
 * @details
 * Session 86 (request by Patrik, `Offene_Punkte` "Text-Knoten ausbauen"): the text
 * of a Text node may carry placeholders that are replaced by the tags of the
 * current title on drawing.
 *
 * @code
 * [{artist} – ]{title}[ ({year})]
 * @endcode
 *
 * - `{name}` — placeholder; names are not case-sensitive:
 *   `title`, `artist`, `album`, `year`, `genre`, `track`, `file`. An
 *   unknown name stays as written (so a typo is noticed).
 * - `[ … ]` — optional section: it is dropped completely if a placeholder
 *   in it is empty. So a missing year does not leave " ()" behind. A
 *   section without a placeholder stays as written, including the brackets.
 * - A `;` in a tag value becomes a comma — the semicolon separates the words
 *   of the Text node.
 *
 * Pure string work, without Qt — testable in unit tests without GL.
 ****************************************************************************************
 */

#pragma once

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace lumi::multieffect::texttags
{

/// Tags of the current title (UTF-8). Empty = not present.
struct SongTags
{
    std::string title;
    std::string artist;
    std::string album;
    std::string year;
    std::string genre;
    std::string track;
    std::string file;  ///< File name without path and extension

    [[nodiscard]] bool operator==(const SongTags&) const = default;
};

/// The names of the placeholders (order as in the editor menu).
inline constexpr std::array<std::string_view, 7> kNames = {
    "title", "artist", "album", "year", "genre", "track", "file"};

/// Value of a placeholder; nullptr = name unknown.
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

/// Does the template carry a placeholder at all? (quick test per frame)
[[nodiscard]] inline bool hasPlaceholder(std::string_view templateValue)
{
    return templateValue.find('{') != std::string_view::npos;
}

namespace detail
{
/// Inserts the placeholders into `s`; `empty` reports whether one was empty,
/// `found` whether there was a known one at all.
inline std::string substitute(std::string_view s, const SongTags& t, bool& empty, bool& found)
{
    std::string out;
    for (std::size_t i = 0; i < s.size();)
    {
        if (s[i] == '{')
        {
            const std::size_t closeAt = s.find('}', i + 1);
            if (closeAt != std::string_view::npos)
            {
                if (const std::string* w = value(t, s.substr(i + 1, closeAt - i - 1)))
                {
                    found = true;
                    if (w->empty()) empty = true;
                    for (const char c : *w) out += c == ';' ? ',' : c;
                    i = closeAt + 1;
                    continue;
                }
            }
        }
        out += s[i++];
    }
    return out;
}
}  // namespace detail

/// Fill the template with the tags (see the file header).
[[nodiscard]] inline std::string replaceTags(std::string_view templateValue, const SongTags& t)
{
    std::string out;
    for (std::size_t i = 0; i < templateValue.size();)
    {
        if (templateValue[i] == '[')
        {
            const std::size_t closeAt = templateValue.find(']', i + 1);
            if (closeAt != std::string_view::npos)
            {
                bool empty = false;
                bool found = false;
                const std::string inner =
                    detail::substitute(templateValue.substr(i + 1, closeAt - i - 1), t, empty, found);
                if (!found)
                    out += templateValue.substr(i, closeAt - i + 1);  // no placeholder: as written
                else if (!empty)
                    out += inner;
                i = closeAt + 1;
                continue;
            }
        }
        // insert in one piece up to the next '[' (or the end)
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
