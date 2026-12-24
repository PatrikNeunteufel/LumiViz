/**
 ****************************************************************************************
 * @file   LyricsOnline.hpp
 * @brief  Fetch lyrics from the network (LRCLIB) — only if explicitly enabled
 *
 * @details
 * Session 86, decisions Patrik 3a/4a: the online search is an **opt-in**
 * (`lyrics/onlineSearch`, default off), runs only if no local source
 * delivers a text, and **saves** what it finds — depending on the setting
 * `lyrics/saveLocation` in the user folder (default) or next to the song.
 *
 * Service: **LRCLIB**, `GET https://lrclib.net/api/get` (documentation
 * https://lrclib.net/docs, read on 2026-10-01):
 * - no API key; required is a `User-Agent` with program name,
 *   version and project page;
 * - mandatory: `track_name` and `artist_name`; recommended `album_name` and
 *   `duration` in seconds (1..3600) — a match requires the duration within
 *   ±2 s;
 * - reply: `syncedLyrics` (LRC with line time marks) and `plainLyrics`,
 *   both `null` with `instrumental: true`; no match = 404;
 * - 429 with `Retry-After` must be obeyed — no request until then.
 *
 * Session 87, finding from the run of 2026-10-01 (62 requests): 19 times there came
 * **503 with `Retry-After: 1`** — the service is busy, the same request
 * mostly succeeds seconds later. The documentation (read again on
 * 2026-10-01) says so itself: "503 ServerOverloaded — The server is temporarily
 * busy; retry after the Retry-After header (usually 1 second)", and on 404:
 * a background service may fetch missing titles later, they are then there at
 * a later request. Also "Request Throttling": requests one after another
 * and 200–500 ms apart — hence the pause before the first request.
 * `/api/search`: `q` OR `track_name` is mandatory, `artist_name` optional,
 * at most 20 entries, the reply is a JSON array of the same records. Without a retry the text appeared only
 * at the next playback. That is why `LyricsOnline` asks again by itself for the running
 * title (`lyricsWaitTimeMs`) and reports the status
 * (`LyricsFetch`).
 *
 * **Privacy:** a request sends artist, title, album and duration of the
 * running title to lrclib.net. Without the setting nothing goes out.
 * The rights to the texts are held by third parties; the documentation of the service
 * says nothing about that — texts are saved only locally, for the user's own use.
 ****************************************************************************************
 */

#pragma once

#include "audio/AudioEvents.hpp"
#include "audio/LyricsSource.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <vector>

#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

namespace lumi::audio
{

/// Where an online find is saved (decision 4a). Values = QSettings.
enum class LyricsStore
{
    UserFolder = 0,  ///< `lyricsFolder()/<Interpret> - <Titel>` (default)
    BesideSong = 1     ///< `<Song>` with `.lrc`/`.txt`
};

/// Settings (QSettings): opt-in and save location.
[[nodiscard]] bool lyricsOnlineAllowed();
[[nodiscard]] LyricsStore lyricsStore();

/// Request URL for `track`; empty if title or artist are missing (both
/// are mandatory) — then no request is made at all.
[[nodiscard]] QUrl lrclibUrl(const TrackInfo& track);

/// Read the reply of `/api/get`: synced before unsynced. Empty for
/// instrumental, missing fields or broken JSON.
[[nodiscard]] lumi::multieffect::lyrics::Songtext lyricsFromLrclib(const QByteArray& json);

/**
 * Target path of a find (without writing it): synced `.lrc`, unsynced
 * `.txt`. Next to the song only if the folder is writable — otherwise the
 * user folder (`usedFallback` reports that). Empty if no name can be formed.
 */
[[nodiscard]] QString lyricsTarget(const TrackInfo& track, bool synced, LyricsStore store,
                                   const QString& userFolder, bool* usedFallback = nullptr);

// --- S87: alternatives, applying, block list ---------------------------------
//
// Requested by Patrik: it should be possible to replace a wrong text (two versions
// of a song, titles with additions like "(Feat. …)"). `/api/search` delivers
// several entries; the search terms can be chosen freely. "Wrong lyrics"
// discards the shown text AND blocks its id, "take a better
// one" replaces it without blocking.

/// Search URL (`/api/search`) for a freely chosen title and artist; empty without a
/// title. The artist is optional here.
[[nodiscard]] QUrl lrclibSearchUrl(const QString& title, const QString& interpret);

/// Title without additions in brackets: "Try (Video Version)" -> "Try",
/// "Creep [live]" -> "Creep". If nothing is left, the title comes back
/// unchanged. (S87, finding by Patrik: the service never found such
/// titles, but did without the addition.)
[[nodiscard]] QString lyricsTitleWithoutExtra(const QString& title);

/// Artist without guests: "Schiller feat. Nadia Ali" -> "Schiller",
/// "Republica;Jonny Male" -> "Republica".
[[nodiscard]] QString lyricsArtistWithoutExtra(const QString& interpret);

/// Select the one for `track` from the entries of a search: with text, not
/// blocked, duration within ±2 s as in the service itself; synced before unsynced.
/// -1 = none — then the user decides ("Alternatives…").
[[nodiscard]] int selectCandidate(const std::vector<struct LyricsCandidate>& candidates,
                                 const TrackInfo& track,
                                 const QString& userFolder = lyricsFolder());

/// An entry from the search.
struct LyricsCandidate
{
    qint64 id = 0;
    QString title;
    QString interpret;
    QString album;
    int durationSec = 0;
    bool instrumental = false;
    lumi::multieffect::lyrics::Songtext text;  ///< empty for instrumental / without text
};

/// Read the reply of `/api/search` (a JSON array); broken JSON = empty.
[[nodiscard]] std::vector<LyricsCandidate> candidatesFromLrclib(const QByteArray& json);

/// Id from an origin note ("LRCLIB id 7, fetched …"); 0 = none.
[[nodiscard]] qint64 lrclibId(const std::string& origin);

/**
 * Apply a find for `track`: append the date to the origin note, save according to the
 * setting, set `source`/`file`. An earlier file of the same title
 * fetched by LumiViz with the OTHER extension is removed — otherwise
 * an old `.lrc` would win against a newly selected `.txt`. Files without
 * an origin note (self-created) stay untouched.
 */
[[nodiscard]] lumi::multieffect::lyrics::Songtext applyLyrics(
    const TrackInfo& track, lumi::multieffect::lyrics::Songtext text,
    const QString& userFolder = lyricsFolder());

/// A blocked entry: the fetch no longer takes it.
struct LyricsBlock
{
    qint64 id = 0;
    QString title;  ///< `<Interpret> - <Titel>` for display
};

/// Block list (`blocked.json` in the user folder of the lyrics).
[[nodiscard]] std::vector<LyricsBlock> lyricsBlockList(
    const QString& userFolder = lyricsFolder());
void blockLyrics(qint64 id, const QString& title,
                    const QString& userFolder = lyricsFolder());
void unblockLyrics(qint64 id, const QString& userFolder = lyricsFolder());
[[nodiscard]] bool lyricsBlocked(qint64 id, const QString& userFolder = lyricsFolder());

/**
 * "Wrong lyrics": discard the shown text that was fetched from the network — delete the
 * file and block the id. Only for texts WITH an origin note
 * (a self-created file is never deleted); otherwise `false`.
 */
bool discardLyrics(const TrackInfo& track, const std::string& origin,
                      const std::string& file,
                      const QString& userFolder = lyricsFolder());

// --- S88: memo "nothing found online" ----------------------------------------
//
// Up to S87 every title without text triggered a request at EVERY playback
// (404, instrumental, no version with matching duration). The memo records the
// result; as long as it is valid, nothing goes out for this title. It
// expires because the service can add missing titles later (lrclib.net/docs
// on 404, read 2026-10-01). Unblocking in the block list should take effect
// at once: `unblockLyrics` therefore forgets all memos (the blocked
// entry may have been the reason for "nothing suitable").
// "Alternatives…" searches independently of the memo.

/// How long a memo is valid (days): "not found" short, "instrumental"
/// longer — that is a statement of the service, not an absence.
inline constexpr int kLyricsMemoDaysNotFound = 7;
inline constexpr int kLyricsMemoDaysInstrumental = 30;

/// Is there a valid memo for `track` (`notfound.json` in the user folder of the
/// lyrics)? Key: artist, title, album and duration in seconds —
/// the same details that the request carries.
[[nodiscard]] bool lyricsMiss(const TrackInfo& track,
                                       const QString& userFolder = lyricsFolder(),
                                       const QDate& today = QDate::currentDate());

/// Set a memo for `track` (replaces an earlier one); expired entries
/// are dropped from the file in the process.
void rememberLyricsMiss(const TrackInfo& track, bool instrumental,
                              const QString& userFolder = lyricsFolder(),
                              const QDate& today = QDate::currentDate());

/// Forget all memos (Settings → Audio); returns how many were still valid.
int forgetLyricsMisses(const QString& userFolder = lyricsFolder(),
                                const QDate& today = QDate::currentDate());

/// The running title as last reported by the player — for
/// tools of the user interface (alternatives, re-syncing). Thread-safe.
void setRunningTitle(const TrackInfo& track);
[[nodiscard]] TrackInfo runningTitle();

/**
 * Wait time in ms before retry no. `attempt` (1 = first) after 429/503;
 * -1 = give up. The intervals grow (2, 5, 10, 20, 40 s); a longer
 * `Retry-After` (`retryAfterSec`, <= 0 = not given) takes precedence, one above
 * two minutes ends the search.
 */
[[nodiscard]] int lyricsWaitTimeMs(int attempt, int retryAfterSec);

/// Status of the online fetch for the running title (the model carries it,
/// the user interface shows it). `Found` comes immediately after `found`.
using LyricsFetch = lumi::multieffect::lyrics::Abruf;

/**
 * Fetches the lyrics of a title. One request at a time; a new search
 * discards the running one. If the service answers with 429/503, the request for the same
 * title is repeated automatically (`lyricsWaitTimeMs`). If the service does not know
 * the title (404) and it carries additions ("(Video Version)",
 * "feat. …"), a search without them follows; from it only an entry
 * whose duration matches is applied (`selectCandidate`). A title for which the service
 * had nothing is remembered and not requested again for a while
 * (`lyricsMiss`, S88). Lives in the GUI thread.
 */
class LyricsOnline : public QObject
{
    Q_OBJECT

public:
    explicit LyricsOnline(QObject* parent = nullptr);

    /// Searches the text for `track` (if the setting allows it and title
    /// and artist are known). Feedback via `found` and `state`.
    /// An empty `track` only cancels.
    void search(const TrackInfo& track);

    /// Evaluates a reply of the service (`retryAfterSec` < 0 = header
    /// missing). Called by the network reply; public so that tests can go this
    /// way without a network.
    void response(const TrackInfo& track, int status, int retryAfterSec, const QByteArray& body);

    /// Replace the user folder for finds (tests — the real one stays untouched).
    void setUserFolder(const QString& folder) { m_folder = folder; }

Q_SIGNALS:
    /// A text was found and saved (`filePath` empty = saving
    /// failed, the text still applies for this session).
    void found(const QString& songPath,
                  const lumi::multieffect::lyrics::Songtext& text, const QString& filePath);

    /// The status of the fetch for `songPath` has changed.
    void state(const QString& songPath, lumi::audio::LyricsFetch status);

private:
    void send();
    void done(QNetworkReply* reply);

    QNetworkAccessManager* m_net = nullptr;
    QNetworkReply* m_running = nullptr;
    QTimer m_timer;        ///< scheduled retry or end of the requested pause
    TrackInfo m_track;     ///< the title currently concerned
    int m_attempt = 0;     ///< Retries for `m_track`
    /// 0 = `/api/get` with the tags; 1 = `/api/search` without additions in title
    /// and artist, after the service did not know the full title (S87)
    int m_step = 0;
    QString m_folder;      ///< empty = `lyricsFolder()`
    QDateTime m_pauseUntil;  ///< `Retry-After` of the service: no request until then
};

}  // namespace lumi::audio
