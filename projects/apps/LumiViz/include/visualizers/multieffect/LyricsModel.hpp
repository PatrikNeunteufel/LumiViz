/**
 ****************************************************************************************
 * @file   LyricsModel.hpp
 * @brief  Lyrics as a data model: lines with time, voice and word times; read/write LRC
 *
 * @details
 * Session 86 (decisions Patrik 1a–7a, `docs/Offene_Punkte.md` "Songtexte").
 * The model is the ONE interface between everything that delivers lyrics
 * and everything that shows them:
 *
 * @code
 *   File (.lrc/.txt) ──┐
 *   embedded tags ─────┤                         ┌─ Lyrics node (image)
 *   online fetch ──────┼─►  Lyrics  ────────────►┤
 *   later sync ────────┘   (this model)          └─ writeLrc() -> .lrc
 *   (by hand, script, AI)
 * @endcode
 *
 * Whether a text is **synced** is determined by the content, not by the file extension: it
 * is as soon as lines carry a time. An `.lrc` without time markers is an
 * unsynced text, an embedded running text with `[mm:ss.xx]` markers a
 * synced one. A tool that adds times to an unsynced text afterwards
 * (tapping along, script, AI alignment) therefore only fills
 * `Row::timeMs` and calls `writeLrc()` — the node notices no
 * difference.
 *
 * ## LRC as read
 *
 * - Line time markers `[mm:ss]`, `[mm:ss.xx]`, `[mm:ss.xxx]`, `[mm:ss:xx]`,
 *   several per line (repeats).
 * - Word time markers `<mm:ss.xx>` in the text (enhanced LRC) -> `Row::words`.
 * - `[source:…]` -> `Lyrics::origin` (LumiViz's own header line for
 *   texts fetched from the net; on writing, `[re:LumiViz]` precedes it).
 * - `[offset:±ms]` -> `Lyrics::offsetMs`; a positive value makes the text
 *   appear EARLIER (effective time = marker − offset). Other header lines
 *   (`[ar:]`, `[ti:]`, `[al:]`, `[by:]`, `[length:]` …) are skipped.
 * - Voice markers at the start of a line (duets, decision 7a): `v1:`, `v2:`,
 *   `v1+v2:` as well as `M:`, `F:`, `D:`. A marker applies until the next one.
 *
 * Pure string work, without Qt — testable in unit tests without GL.
 ****************************************************************************************
 */

#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::multieffect::lyrics
{

/// Who sings a line (duets).
enum class Voice : std::uint8_t
{
    None,  ///< no marker in the text
    One,
    Two,
    Both
};

/// A word with its own time (enhanced LRC, SYLT). `text` carries its
/// spaces — the words of a line strung together give `Row::text`.
struct Word
{
    std::int64_t timeMs = 0;
    std::string text;

    [[nodiscard]] bool operator==(const Word&) const = default;
};

struct Row
{
    std::int64_t timeMs = -1;  ///< Start in ms; -1 = without time (unsynced)
    std::string text;          ///< empty = pause/blank line
    Voice voice = Voice::None;
    std::vector<Word> words;   ///< empty = no word times

    [[nodiscard]] bool operator==(const Row&) const = default;
};

struct Lyrics
{
    std::vector<Row> rows;
    bool synced = false;       ///< at least one line carries a time
    std::int64_t offsetMs = 0;  ///< `[offset:]` — positive = text earlier
    std::string source;          ///< Origin for the display ("file.lrc", "embedded" …)
    /// Origin of a text fetched from the net, as it is in the file
    /// (header line `[source:…]`, decision Patrik S86): service, ID of the
    /// entry, date — e.g. "LRCLIB id 3396226, fetched 2026-10-01". Empty =
    /// no remark (created by the user, embedded).
    std::string origin;
    /// Duration of the title that the text applies to (LRC header line `[length:mm:ss]`),
    /// 0 = not given. S87: two versions of a song carry the same
    /// name `<artist> - <title>` in the user folder — the duration
    /// keeps them apart (`audio/SongtextQuelle`).
    std::int64_t lengthMs = 0;
    /// Absolute path of the file that the text comes from; empty = embedded
    /// or without a file. For "Open folder" in the editor of the Lyrics node.
    std::string file;

    [[nodiscard]] bool empty() const { return rows.empty(); }
    [[nodiscard]] bool operator==(const Lyrics&) const = default;
};

/// State of an online fetch for the current title (S87). It is part of the
/// model because the fetch (`audio/SongtextOnline`) sets it and the
/// interface shows it — apart from that both know only this model.
enum class Fetch : std::uint8_t
{
    Idle,           ///< no request is made (found locally, switched off, details missing)
    Loading,          ///< Request on its way
    Waiting,         ///< the service asked for patience — the retry is scheduled
    Found,       ///< Text da
    NotFound,  ///< the service does not know the title or lists it without text
    Failed  ///< no network, error, or given up after all retries
};

namespace detail
{
inline std::string_view trim(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

/// "mm:ss", "mm:ss.xx", "mm:ss.xxx", "mm:ss:xx" -> ms; -1 = no time.
inline std::int64_t time(std::string_view s)
{
    std::size_t i = 0;
    const auto number = [&](std::int64_t& out, int& positions) {
        out = 0;
        positions = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])))
        {
            out = out * 10 + (s[i] - '0');
            ++i;
            ++positions;
        }
        return positions > 0;
    };
    std::int64_t min = 0, seconds = 0, fraction = 0;
    int n = 0;
    if (!number(min, n)) return -1;
    if (i >= s.size() || s[i] != ':') return -1;
    ++i;
    if (!number(seconds, n) || seconds > 59) return -1;
    std::int64_t ms = (min * 60 + seconds) * 1000;
    if (i < s.size() && (s[i] == '.' || s[i] == ':'))
    {
        ++i;
        if (!number(fraction, n)) return -1;
        for (; n < 3; ++n) fraction *= 10;  // "5" = 500 ms, "05" = 50 ms
        for (; n > 3; --n) fraction /= 10;
        ms += fraction;
    }
    return i == s.size() ? ms : -1;
}

inline std::string timeText(std::int64_t ms)
{
    if (ms < 0) ms = 0;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld.%02lld", static_cast<long long>(ms / 60000),
                  static_cast<long long>((ms / 1000) % 60),
                  static_cast<long long>((ms % 1000) / 10));
    return buf;
}

/// Split off the voice marker at the start of `s`; false = none.
inline bool voiceMarker(std::string_view& s, Voice& out)
{
    struct Marker
    {
        std::string_view text;
        Voice voice;
    };
    static constexpr Marker kMarkers[] = {
        {"v1+v2:", Voice::Both}, {"v1:", Voice::One}, {"v2:", Voice::Two},
        {"M:", Voice::One},      {"F:", Voice::Two},  {"D:", Voice::Both}};
    for (const Marker& m : kMarkers)
    {
        if (s.size() < m.text.size()) continue;
        bool same = true;
        for (std::size_t k = 0; k < m.text.size() && same; ++k)
            same = std::tolower(static_cast<unsigned char>(s[k])) ==
                     std::tolower(static_cast<unsigned char>(m.text[k]));
        if (!same) continue;
        s.remove_prefix(m.text.size());
        s = trim(s);
        out = m.voice;
        return true;
    }
    return false;
}

/// Split a text with word time markers `<mm:ss.xx>` into plain text + words.
inline void words(std::string_view raw, std::int64_t lineTime, Row& z)
{
    std::string plain;
    std::vector<Word> list;
    std::int64_t running = lineTime;
    std::string piece;
    bool markers = false;
    const auto storeLine = [&] {
        if (piece.empty()) return;
        list.push_back({running, piece});
        plain += piece;
        piece.clear();
    };
    for (std::size_t i = 0; i < raw.size();)
    {
        if (raw[i] == '<')
        {
            const std::size_t closeAt = raw.find('>', i + 1);
            if (closeAt != std::string_view::npos)
            {
                const std::int64_t t = time(raw.substr(i + 1, closeAt - i - 1));
                if (t >= 0)
                {
                    storeLine();
                    running = t;
                    markers = true;
                    i = closeAt + 1;
                    continue;
                }
            }
        }
        piece += raw[i++];
    }
    storeLine();
    z.text = std::string(trim(plain));
    if (markers) z.words = std::move(list);
}
}  // namespace detail

/**
 * Read LRC or running text. Without a single line time marker the
 * result is unsynced: every text line becomes a `Row` without time (blank lines
 * are kept as verse separators, at the start and the end they are dropped).
 */
[[nodiscard]] inline Lyrics readLrc(std::string_view text)
{
    Lyrics out;
    std::vector<Row> withoutTime;
    Voice voice = Voice::None;
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);  // UTF-8-BOM

    std::size_t pos = 0;
    while (pos <= text.size())
    {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) end = text.size();
        std::string_view row = detail::trim(text.substr(pos, end - pos));
        pos = end + 1;

        // leading [..] markers: collect times, evaluate header lines
        std::vector<std::int64_t> times;
        bool header = false;
        while (!row.empty() && row.front() == '[')
        {
            const std::size_t closeAt = row.find(']');
            if (closeAt == std::string_view::npos) break;
            const std::string_view inner = row.substr(1, closeAt - 1);
            const std::int64_t t = detail::time(inner);
            if (t >= 0)
            {
                times.push_back(t);
            }
            else
            {
                const std::size_t dp = inner.find(':');
                if (dp == std::string_view::npos) break;  // "[Refrain]" is text
                std::string name(inner.substr(0, dp));
                for (char& c : name)
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                bool lettersOnly = !name.empty();
                for (const char c : name)
                    lettersOnly =
                        lettersOnly && std::isalpha(static_cast<unsigned char>(c)) != 0;
                if (!lettersOnly) break;
                header = true;
                if (name == "offset")
                {
                    const std::string value(detail::trim(inner.substr(dp + 1)));
                    out.offsetMs = std::atoll(value.c_str());
                }
                else if (name == "source")
                {
                    out.origin = std::string(detail::trim(inner.substr(dp + 1)));
                }
                else if (name == "length")
                {
                    out.lengthMs = std::max<std::int64_t>(
                        0, detail::time(detail::trim(inner.substr(dp + 1))));
                }
            }
            row = detail::trim(row.substr(closeAt + 1));
        }
        if (header && times.empty() && row.empty()) continue;  // header line only

        Voice here = voice;
        if (detail::voiceMarker(row, here)) voice = here;

        if (times.empty())
        {
            Row z;
            z.voice = voice;
            detail::words(row, -1, z);
            z.words.clear();  // Word times without a line time are worthless
            withoutTime.push_back(std::move(z));
            continue;
        }
        for (const std::int64_t t : times)
        {
            Row z;
            z.timeMs = t;
            z.voice = voice;
            detail::words(row, t, z);
            out.rows.push_back(std::move(z));
        }
    }

    if (!out.rows.empty())
    {
        out.synced = true;
        std::stable_sort(out.rows.begin(), out.rows.end(),
                         [](const Row& a, const Row& b) { return a.timeMs < b.timeMs; });
        return out;
    }
    // unsynced: drop blank lines at the edges, keep them inside as verse separators
    while (!withoutTime.empty() && withoutTime.front().text.empty()) withoutTime.erase(withoutTime.begin());
    while (!withoutTime.empty() && withoutTime.back().text.empty()) withoutTime.pop_back();
    out.rows = std::move(withoutTime);
    return out;
}

/// Write as LRC (UTF-8). Lines without time go out as plain text.
[[nodiscard]] inline std::string writeLrc(const Lyrics& s)
{
    std::string out;
    // Remark on the origin first — header lines that no reader shows as text
    if (!s.origin.empty()) out += "[re:LumiViz]\n[source:" + s.origin + "]\n";
    if (s.lengthMs > 0) out += "[length:" + detail::timeText(s.lengthMs) + "]\n";
    if (s.offsetMs != 0) out += "[offset:" + std::to_string(s.offsetMs) + "]\n";
    Voice mostRecent = Voice::None;
    for (const Row& z : s.rows)
    {
        if (z.timeMs >= 0) out += "[" + detail::timeText(z.timeMs) + "]";
        if (z.voice != mostRecent && z.voice != Voice::None)
        {
            out += z.voice == Voice::One   ? "v1: "
                   : z.voice == Voice::Two ? "v2: "
                                              : "v1+v2: ";
            mostRecent = z.voice;
        }
        if (z.words.empty() || z.timeMs < 0)
        {
            out += z.text;
        }
        else
        {
            for (std::size_t i = 0; i < z.words.size(); ++i)
            {
                // the first word carries the line time — no double marker
                if (i > 0 || z.words[i].timeMs != z.timeMs)
                    out += "<" + detail::timeText(z.words[i].timeMs) + ">";
                out += z.words[i].text;
            }
        }
        out += "\n";
    }
    return out;
}

/// Index of the current line at playback position `posMs`; -1 = before the first one
/// or the text is unsynced. The LRC offset is taken into account.
[[nodiscard]] inline int lineAt(const Lyrics& s, std::int64_t posMs)
{
    if (!s.synced) return -1;
    const std::int64_t t = posMs + s.offsetMs;
    int idx = -1;
    int lo = 0;
    int hi = static_cast<int>(s.rows.size()) - 1;
    while (lo <= hi)
    {
        const int center = (lo + hi) / 2;
        if (s.rows[static_cast<std::size_t>(center)].timeMs <= t)
        {
            idx = center;
            lo = center + 1;
        }
        else
        {
            hi = center - 1;
        }
    }
    return idx;
}

/// How many words of the line have already been sung at `posMs` (0..words.size()).
[[nodiscard]] inline int wordsAt(const Lyrics& s, const Row& z, std::int64_t posMs)
{
    const std::int64_t t = posMs + s.offsetMs;
    int n = 0;
    for (const Word& w : z.words)
    {
        if (w.timeMs <= t) ++n;
    }
    return n;
}

/// Number of words of a line (S90): with word times the number of word
/// entries, otherwise the pieces of the text separated by whitespace.
[[nodiscard]] inline int wordCount(const Row& z)
{
    if (!z.words.empty()) return static_cast<int>(z.words.size());
    int n = 0;
    bool inWord = false;
    for (const char c : z.text)
    {
        const bool empty = c == ' ' || c == '\t';
        if (!empty && !inWord) ++n;
        inWord = !empty;
    }
    return n;
}

/// The words of a line as pieces that, strung together, give the text
/// again (S90): with word times the word entries, otherwise split at
/// whitespace — every word carries the whitespace that follows it (the first one also
/// that before it).
[[nodiscard]] inline std::vector<std::string> wordPieces(const Row& z)
{
    std::vector<std::string> out;
    if (!z.words.empty())
    {
        for (const Word& w : z.words) out.push_back(w.text);
        return out;
    }
    std::string piece;
    bool inWord = false;
    bool blankAfterWord = false;
    for (const char c : z.text)
    {
        const bool empty = c == ' ' || c == '\t';
        if (!empty && blankAfterWord)  // a new word begins: store the previous one
        {
            out.push_back(piece);
            piece.clear();
            blankAfterWord = false;
        }
        piece += c;
        if (!empty) inWord = true;
        else if (inWord) blankAfterWord = true;
    }
    if (inWord) out.push_back(piece);
    return out;
}

}  // namespace lumi::multieffect::lyrics
