/**
 ****************************************************************************************
 * @file   LyricsModel.hpp
 * @brief  Songtext als Datenmodell: Zeilen mit Zeit, Stimme und Wort-Zeiten; LRC lesen/schreiben
 *
 * @details
 * Session 86 (Entscheide Patrik 1a–7a, `docs/Offene_Punkte.md` „Songtexte").
 * Das Modell ist die EINE Schnittstelle zwischen allem, was einen Songtext
 * liefert, und allem, was ihn zeigt:
 *
 * @code
 *   Datei (.lrc/.txt) ─┐
 *   eingebettete Tags ─┤                         ┌─ Lyrics-Knoten (Bild)
 *   Online-Abruf ──────┼─►  Songtext  ──────────►┤
 *   Nachsynchronisieren┘   (dieses Modell)       └─ schreibeLrc() -> .lrc
 *   (von Hand, Skript, KI)
 * @endcode
 *
 * Ob ein Text **synchron** ist, steht im Inhalt, nicht in der Dateiendung: er
 * ist es, sobald Zeilen eine Zeit tragen. Eine `.lrc` ohne Zeitmarken ist ein
 * unsynchroner Text, ein eingebetteter Fliesstext mit `[mm:ss.xx]`-Marken ein
 * synchroner. Ein Werkzeug, das einen unsynchronen Text nachtraeglich mit
 * Zeiten versieht (Mitklopfen, Skript, KI-Ausrichtung), fuellt also nur
 * `Zeile::zeitMs` und ruft `schreibeLrc()` — der Knoten merkt keinen
 * Unterschied.
 *
 * ## Gelesenes LRC
 *
 * - Zeilen-Zeitmarken `[mm:ss]`, `[mm:ss.xx]`, `[mm:ss.xxx]`, `[mm:ss:xx]`,
 *   mehrere je Zeile (Wiederholungen).
 * - Wort-Zeitmarken `<mm:ss.xx>` im Text (erweitertes LRC) -> `Zeile::worte`.
 * - `[source:…]` -> `Songtext::herkunft` (eigene Kopfzeile von LumiViz fuer
 *   aus dem Netz geholte Texte; beim Schreiben steht `[re:LumiViz]` davor).
 * - `[offset:±ms]` -> `Songtext::versatzMs`; ein positiver Wert laesst den Text
 *   FRUEHER erscheinen (wirksame Zeit = Marke − Versatz). Uebrige Kopfzeilen
 *   (`[ar:]`, `[ti:]`, `[al:]`, `[by:]`, `[length:]` …) werden uebergangen.
 * - Stimm-Marken am Zeilenanfang (Duette, Entscheid 7a): `v1:`, `v2:`,
 *   `v1+v2:` sowie `M:`, `F:`, `D:`. Eine Marke gilt bis zur naechsten.
 *
 * Reine Zeichenkettenarbeit, ohne Qt — in Unit-Tests ohne GL pruefbar.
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

/// Wer eine Zeile singt (Duette).
enum class Voice : std::uint8_t
{
    None,  ///< keine Marke im Text
    One,
    Two,
    Both
};

/// Ein Wort mit eigener Zeit (erweitertes LRC, SYLT). `text` traegt seine
/// Leerzeichen — die Worte einer Zeile aneinandergereiht ergeben `Zeile::text`.
struct Word
{
    std::int64_t timeMs = 0;
    std::string text;

    [[nodiscard]] bool operator==(const Word&) const = default;
};

struct Row
{
    std::int64_t timeMs = -1;  ///< Beginn in ms; -1 = ohne Zeit (unsynchron)
    std::string text;          ///< leer = Pause/Leerzeile
    Voice voice = Voice::None;
    std::vector<Word> words;   ///< leer = keine Wort-Zeiten

    [[nodiscard]] bool operator==(const Row&) const = default;
};

struct Lyrics
{
    std::vector<Row> rows;
    bool synced = false;       ///< mindestens eine Zeile traegt eine Zeit
    std::int64_t offsetMs = 0;  ///< `[offset:]` — positiv = Text frueher
    std::string source;          ///< Herkunft fuer die Anzeige ("file.lrc", "embedded" …)
    /// Herkunft eines aus dem Netz geholten Texts, wie sie in der Datei steht
    /// (Kopfzeile `[source:…]`, Entscheid Patrik S86): Dienst, Kennung des
    /// Eintrags, Datum — z. B. "LRCLIB id 3396226, fetched 2026-10-01". Leer =
    /// kein Vermerk (selbst angelegt, eingebettet).
    std::string origin;
    /// Dauer des Titels, fuer den der Text gilt (LRC-Kopfzeile `[length:mm:ss]`),
    /// 0 = nicht angegeben. S87: zwei Fassungen eines Songs tragen im
    /// Benutzerordner denselben Namen `<Interpret> - <Titel>` — die Dauer
    /// haelt sie auseinander (`audio/SongtextQuelle`).
    std::int64_t lengthMs = 0;
    /// Absoluter Pfad der Datei, aus der der Text stammt; leer = eingebettet
    /// oder ohne Datei. Fuer „Ordner oeffnen" im Editor des Lyrics-Knotens.
    std::string file;

    [[nodiscard]] bool empty() const { return rows.empty(); }
    [[nodiscard]] bool operator==(const Lyrics&) const = default;
};

/// Stand eines Online-Abrufs fuer den laufenden Titel (S87). Steht beim
/// Modell, weil ihn der Abruf (`audio/SongtextOnline`) setzt und die
/// Oberflaeche ihn zeigt — beide kennen sonst nur dieses Modell.
enum class Fetch : std::uint8_t
{
    Idle,           ///< es wird nicht gefragt (lokal gefunden, abgeschaltet, Angaben fehlen)
    Loading,          ///< Anfrage unterwegs
    Waiting,         ///< der Dienst bat um Geduld — die Wiederholung ist angesetzt
    Found,       ///< Text da
    NotFound,  ///< der Dienst kennt den Titel nicht oder fuehrt ihn ohne Text
    Failed  ///< kein Netz, Fehler, oder nach allen Wiederholungen aufgegeben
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

/// "mm:ss", "mm:ss.xx", "mm:ss.xxx", "mm:ss:xx" -> ms; -1 = keine Zeit.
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

/// Stimm-Marke am Anfang von `s` abtrennen; false = keine.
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

/// Text mit Wort-Zeitmarken `<mm:ss.xx>` in Klartext + Worte zerlegen.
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
            const std::size_t zu = raw.find('>', i + 1);
            if (zu != std::string_view::npos)
            {
                const std::int64_t t = time(raw.substr(i + 1, zu - i - 1));
                if (t >= 0)
                {
                    storeLine();
                    running = t;
                    markers = true;
                    i = zu + 1;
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
 * LRC oder Fliesstext lesen. Ohne eine einzige Zeilen-Zeitmarke ist das
 * Ergebnis unsynchron: jede Textzeile wird eine `Zeile` ohne Zeit (Leerzeilen
 * bleiben als Strophentrenner erhalten, am Anfang und Ende entfallen sie).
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

        // fuehrende [..]-Marken: Zeiten sammeln, Kopfzeilen auswerten
        std::vector<std::int64_t> times;
        bool header = false;
        while (!row.empty() && row.front() == '[')
        {
            const std::size_t zu = row.find(']');
            if (zu == std::string_view::npos) break;
            const std::string_view inner = row.substr(1, zu - 1);
            const std::int64_t t = detail::time(inner);
            if (t >= 0)
            {
                times.push_back(t);
            }
            else
            {
                const std::size_t dp = inner.find(':');
                if (dp == std::string_view::npos) break;  // "[Refrain]" ist Text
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
            row = detail::trim(row.substr(zu + 1));
        }
        if (header && times.empty() && row.empty()) continue;  // reine Kopfzeile

        Voice here = voice;
        if (detail::voiceMarker(row, here)) voice = here;

        if (times.empty())
        {
            Row z;
            z.voice = voice;
            detail::words(row, -1, z);
            z.words.clear();  // Wort-Zeiten ohne Zeilen-Zeit sind wertlos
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
    // unsynchron: Leerzeilen am Rand weg, innen als Strophentrenner behalten
    while (!withoutTime.empty() && withoutTime.front().text.empty()) withoutTime.erase(withoutTime.begin());
    while (!withoutTime.empty() && withoutTime.back().text.empty()) withoutTime.pop_back();
    out.rows = std::move(withoutTime);
    return out;
}

/// Als LRC schreiben (UTF-8). Zeilen ohne Zeit gehen als blosser Text hinaus.
[[nodiscard]] inline std::string writeLrc(const Lyrics& s)
{
    std::string out;
    // Herkunftsvermerk zuerst — Kopfzeilen, die kein Leser als Text zeigt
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
                // das erste Wort traegt die Zeilen-Zeit — keine doppelte Marke
                if (i > 0 || z.words[i].timeMs != z.timeMs)
                    out += "<" + detail::timeText(z.words[i].timeMs) + ">";
                out += z.words[i].text;
            }
        }
        out += "\n";
    }
    return out;
}

/// Index der laufenden Zeile bei Abspielposition `posMs`; -1 = vor der ersten
/// oder Text unsynchron. Der LRC-Versatz ist eingerechnet.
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

/// Wie viele Worte der Zeile bei `posMs` schon gesungen sind (0..worte.size()).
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

/// Zahl der Worte einer Zeile (S90): mit Wort-Zeiten die Zahl der Wort-
/// Eintraege, sonst die durch Leerraum getrennten Stuecke des Texts.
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

/// Die Worte einer Zeile als Stuecke, die aneinandergereiht wieder den Text
/// ergeben (S90): mit Wort-Zeiten die Wort-Eintraege, sonst am Leerraum
/// getrennt — jedes Wort traegt den Leerraum, der ihm folgt (das erste auch
/// den davor).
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
        if (!empty && blankAfterWord)  // ein neues Wort beginnt: das vorige ablegen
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
