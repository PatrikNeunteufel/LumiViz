/**
 ****************************************************************************************
 * @file   LyricsOnline.cpp
 * @brief  Fetch lyrics from the network (LRCLIB) — only if explicitly enabled
 ****************************************************************************************
 */

#include "audio/LyricsOnline.hpp"

#include "audio/LyricsSource.hpp"

#include <BasicLogger.h>

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStringList>
#include <QUrlQuery>

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

namespace lumi::audio
{

using lumi::multieffect::lyrics::Songtext;

bool lyricsOnlineAllowed()
{
    return QSettings().value(QStringLiteral("lyrics/onlineSearch"), false).toBool();
}

LyricsStore lyricsStore()
{
    return QSettings().value(QStringLiteral("lyrics/saveLocation"), 0).toInt() == 1
               ? LyricsStore::BesideSong
               : LyricsStore::UserFolder;
}

QUrl lrclibUrl(const TrackInfo& track)
{
    const QString title = track.title.trimmed();
    const QString interpret = track.artist.trimmed();
    if (title.isEmpty() || interpret.isEmpty()) return QUrl();  // both are mandatory
    // QUrlQuery encodes `&` and `=` itself; `%` and `+` must be encoded
    // beforehand (the server would take a `+` for a space).
    const auto value = [](QString v) {
        v.replace(QLatin1Char('%'), QStringLiteral("%25"));
        v.replace(QLatin1Char('+'), QStringLiteral("%2B"));
        return v;
    };
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), value(title));
    q.addQueryItem(QStringLiteral("artist_name"), value(interpret));
    if (!track.album.trimmed().isEmpty())
        q.addQueryItem(QStringLiteral("album_name"), value(track.album.trimmed()));
    // Duration in seconds, allowed 1..3600 — outside of that leave it out instead of being rejected
    const int seconds = (track.durationMs + 500) / 1000;
    if (seconds >= 1 && seconds <= 3600)
        q.addQueryItem(QStringLiteral("duration"), QString::number(seconds));
    QUrl url(QStringLiteral("https://lrclib.net/api/get"));
    url.setQuery(q);
    return url;
}

Songtext lyricsFromLrclib(const QByteArray& json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    if (o.isEmpty() || o.value(QStringLiteral("instrumental")).toBool()) return {};
    // synced before unsynced — the same rule as for the local sources
    for (const char* field : {"syncedLyrics", "plainLyrics"})
    {
        const QString text = o.value(QLatin1String(field)).toString();
        if (text.trimmed().isEmpty()) continue;
        Songtext s = lumi::multieffect::lyrics::leseLrc(text.toStdString());
        if (s.leer()) continue;
        s.quelle = "LRCLIB";
        // Origin for the file: service and id of the entry; the date
        // is appended by the fetch (done)
        const qint64 id = static_cast<qint64>(o.value(QStringLiteral("id")).toDouble());
        s.herkunft = id > 0 ? "LRCLIB id " + std::to_string(id) : std::string("LRCLIB");
        return s;
    }
    return {};
}

QString lyricsTarget(const TrackInfo& track, bool synced, LyricsStore store,
                     const QString& userFolder, bool* usedFallback)
{
    if (usedFallback != nullptr) *usedFallback = false;
    const QString extension = synced ? QStringLiteral(".lrc") : QStringLiteral(".txt");
    if (store == LyricsStore::BesideSong && !track.filePath.isEmpty())
    {
        const QFileInfo song(track.filePath);
        if (QFileInfo(song.absolutePath()).isWritable())
            return song.dir().absoluteFilePath(song.completeBaseName() + extension);
        if (usedFallback != nullptr) *usedFallback = true;
    }
    // S87: if the shared name is occupied by another version, this one
    // gets its own (`… [m-ss]`)
    const QString basis = lyricsUserBase(track, userFolder);
    return basis.isEmpty() ? QString() : basis + extension;
}

QUrl lrclibSearchUrl(const QString& title, const QString& interpret)
{
    if (title.trimmed().isEmpty()) return QUrl();
    const auto value = [](QString v) {  // like lrclibUrl: encode % and + beforehand
        v.replace(QLatin1Char('%'), QStringLiteral("%25"));
        v.replace(QLatin1Char('+'), QStringLiteral("%2B"));
        return v;
    };
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), value(title.trimmed()));
    if (!interpret.trimmed().isEmpty())
        q.addQueryItem(QStringLiteral("artist_name"), value(interpret.trimmed()));
    QUrl url(QStringLiteral("https://lrclib.net/api/search"));
    url.setQuery(q);
    return url;
}

QString lyricsTitleWithoutExtra(const QString& title)
{
    static const QRegularExpression brackets(QStringLiteral("\\s*[\\(\\[][^\\)\\]]*[\\)\\]]"));
    QString brief = title;
    brief.remove(brackets);
    brief = brief.simplified();
    return brief.isEmpty() ? title.simplified() : brief;
}

QString lyricsArtistWithoutExtra(const QString& interpret)
{
    static const QRegularExpression gast(
        // no comma: "Earth, Wind & Fire" is ONE artist
        QStringLiteral("\\s*(?:;|\\s(?:feat\\.?|ft\\.?|featuring)\\s).*$"),
        QRegularExpression::CaseInsensitiveOption);
    QString brief = interpret;
    brief.remove(gast);
    brief = brief.simplified();
    return brief.isEmpty() ? interpret.simplified() : brief;
}

int selectCandidate(const std::vector<LyricsCandidate>& candidates, const TrackInfo& track,
                   const QString& userFolder)
{
    const int expected = (track.durationMs + 500) / 1000;
    if (expected <= 0) return -1;  // without a duration no version can be justified
    int best = -1;
    for (int i = 0; i < static_cast<int>(candidates.size()); ++i)
    {
        const LyricsCandidate& k = candidates[static_cast<std::size_t>(i)];
        if (k.text.leer() || std::abs(k.durationSec - expected) > 2) continue;
        if (lyricsBlocked(k.id, userFolder)) continue;
        if (best < 0 ||
            (k.text.synchron && !candidates[static_cast<std::size_t>(best)].text.synchron))
            best = i;
    }
    return best;
}

std::vector<LyricsCandidate> candidatesFromLrclib(const QByteArray& json)
{
    std::vector<LyricsCandidate> out;
    const QJsonArray list = QJsonDocument::fromJson(json).array();
    out.reserve(static_cast<std::size_t>(list.size()));
    for (const QJsonValue& v : list)
    {
        const QJsonObject o = v.toObject();
        LyricsCandidate k;
        k.id = static_cast<qint64>(o.value(QStringLiteral("id")).toDouble());
        if (k.id <= 0) continue;
        k.title = o.value(QStringLiteral("trackName")).toString();
        k.interpret = o.value(QStringLiteral("artistName")).toString();
        k.album = o.value(QStringLiteral("albumName")).toString();
        k.durationSec = static_cast<int>(o.value(QStringLiteral("duration")).toDouble() + 0.5);
        k.instrumental = o.value(QStringLiteral("instrumental")).toBool();
        k.text = lyricsFromLrclib(QJsonDocument(o).toJson(QJsonDocument::Compact));
        out.push_back(std::move(k));
    }
    return out;
}

qint64 lrclibId(const std::string& origin)
{
    static const QRegularExpression re(QStringLiteral("^LRCLIB id (\\d+)"));
    const auto m = re.match(QString::fromStdString(origin));
    return m.hasMatch() ? m.captured(1).toLongLong() : 0;
}

namespace
{
/// Does the file carry a LumiViz origin note? (only then may it be removed)
bool fetchedByLumiViz(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    return !lumi::multieffect::lyrics::leseLrc(f.readAll().toStdString()).herkunft.empty();
}

QString blockListFile(const QString& userFolder)
{
    return userFolder + QStringLiteral("/blocked.json");
}

void writeBlockList(const std::vector<LyricsBlock>& list, const QString& userFolder)
{
    QJsonArray a;
    for (const LyricsBlock& s : list)
        a.append(QJsonObject{{QStringLiteral("id"), static_cast<double>(s.id)},
                             {QStringLiteral("title"), s.title}});
    QDir().mkpath(userFolder);
    QFile f(blockListFile(userFolder));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(a).toJson(QJsonDocument::Indented));
}
}  // namespace

Songtext applyLyrics(const TrackInfo& track, Songtext text, const QString& userFolder)
{
    text.herkunft += ", fetched " + QDate::currentDate().toString(Qt::ISODate).toStdString();
    // for WHICH version the text applies: the duration of this title (`[length:]`)
    if (track.durationMs > 0) text.laengeMs = track.durationMs;
    bool usedFallback = false;
    const LyricsStore store = lyricsStore();
    const QString target = lyricsTarget(track, text.synchron, store, userFolder, &usedFallback);
    QString saved;
    if (!target.isEmpty() && saveLyrics(text, target)) saved = target;
    if (usedFallback)
        BasicLogger::logInfo("Lyrics: folder of the song is not writable — saved to the user "
                             "folder instead");
    // the earlier version with the other extension: remove it if LumiViz fetched it
    if (!saved.isEmpty())
    {
        const QString other = lyricsTarget(track, !text.synchron, store, userFolder);
        if (!other.isEmpty() && other != saved && fetchedByLumiViz(other))
            QFile::remove(other);
    }
    text.quelle = saved.isEmpty()
                      ? "LRCLIB (not saved)"
                      : "LRCLIB, saved: " + QFileInfo(saved).fileName().toStdString();
    text.datei = saved.toStdString();
    return text;
}

std::vector<LyricsBlock> lyricsBlockList(const QString& userFolder)
{
    std::vector<LyricsBlock> out;
    QFile f(blockListFile(userFolder));
    if (!f.open(QIODevice::ReadOnly)) return out;
    for (const QJsonValue& v : QJsonDocument::fromJson(f.readAll()).array())
    {
        const QJsonObject o = v.toObject();
        const auto id = static_cast<qint64>(o.value(QStringLiteral("id")).toDouble());
        if (id > 0) out.push_back({id, o.value(QStringLiteral("title")).toString()});
    }
    return out;
}

bool lyricsBlocked(qint64 id, const QString& userFolder)
{
    if (id <= 0) return false;
    const auto list = lyricsBlockList(userFolder);
    return std::any_of(list.begin(), list.end(),
                       [id](const LyricsBlock& s) { return s.id == id; });
}

void blockLyrics(qint64 id, const QString& title, const QString& userFolder)
{
    if (id <= 0 || lyricsBlocked(id, userFolder)) return;
    auto list = lyricsBlockList(userFolder);
    list.push_back({id, title});
    writeBlockList(list, userFolder);
}

void unblockLyrics(qint64 id, const QString& userFolder)
{
    auto list = lyricsBlockList(userFolder);
    const auto newEnd = std::remove_if(list.begin(), list.end(),
                                        [id](const LyricsBlock& s) { return s.id == id; });
    if (newEnd == list.end()) return;
    list.erase(newEnd, list.end());
    writeBlockList(list, userFolder);
    // S88: the unblocked entry may have been the reason for a memo "nothing
    // suitable" — the unblocking should take effect at once
    (void)forgetLyricsMisses(userFolder);
}

bool discardLyrics(const TrackInfo& track, const std::string& origin,
                      const std::string& file, const QString& userFolder)
{
    if (origin.empty()) return false;  // self-created or embedded: never delete
    const QString filePath = QString::fromStdString(file);
    if (!filePath.isEmpty() && fetchedByLumiViz(filePath)) QFile::remove(filePath);
    blockLyrics(lrclibId(origin), lyricsName(track), userFolder);
    return true;
}

// --- S88: memo "nothing found online" ----------------------------------------

namespace
{
struct Memo
{
    QString key;
    QString title;  ///< `<Interpret> - <Titel>`, only for reading in the file
    bool instrumental = false;
    QDate date;
};

QString memoFile(const QString& userFolder)
{
    return userFolder + QStringLiteral("/notfound.json");
}

bool isMemoValid(const Memo& m, const QDate& today)
{
    if (!m.date.isValid()) return false;
    const qint64 alter = m.date.daysTo(today);  // < 0: clock was set back — does not count
    return alter >= 0 && alter < (m.instrumental ? kLyricsMemoDaysInstrumental
                                                 : kLyricsMemoDaysNotFound);
}

std::vector<Memo> readMemos(const QString& userFolder)
{
    std::vector<Memo> out;
    QFile f(memoFile(userFolder));
    if (!f.open(QIODevice::ReadOnly)) return out;
    for (const QJsonValue& v : QJsonDocument::fromJson(f.readAll()).array())
    {
        const QJsonObject o = v.toObject();
        Memo m;
        m.key = o.value(QStringLiteral("key")).toString();
        m.title = o.value(QStringLiteral("title")).toString();
        m.instrumental = o.value(QStringLiteral("reason")).toString() ==
                         QStringLiteral("instrumental");
        m.date = QDate::fromString(o.value(QStringLiteral("date")).toString(), Qt::ISODate);
        if (!m.key.isEmpty()) out.push_back(std::move(m));
    }
    return out;
}

void writeMemos(const std::vector<Memo>& list, const QString& userFolder)
{
    QJsonArray a;
    for (const Memo& m : list)
        a.append(QJsonObject{
            {QStringLiteral("key"), m.key},
            {QStringLiteral("title"), m.title},
            {QStringLiteral("reason"),
             m.instrumental ? QStringLiteral("instrumental") : QStringLiteral("notfound")},
            {QStringLiteral("date"), m.date.toString(Qt::ISODate)}});
    QDir().mkpath(userFolder);
    QFile f(memoFile(userFolder));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(a).toJson(QJsonDocument::Indented));
}
}  // namespace

bool lyricsMiss(const TrackInfo& track, const QString& userFolder,
                         const QDate& today)
{
    // the same details that the request carries (`lrclibUrl`)
    const QString key = lyricsKey(track);
    const auto list = readMemos(userFolder);
    return std::any_of(list.begin(), list.end(), [&](const Memo& m) {
        return m.key == key && isMemoValid(m, today);
    });
}

void rememberLyricsMiss(const TrackInfo& track, bool instrumental,
                              const QString& userFolder, const QDate& today)
{
    if (track.title.trimmed().isEmpty()) return;
    const QString key = lyricsKey(track);
    auto list = readMemos(userFolder);
    // the earlier entry of this title and everything expired: out
    list.erase(std::remove_if(list.begin(), list.end(),
                               [&](const Memo& m) {
                                   return m.key == key || !isMemoValid(m, today);
                               }),
                list.end());
    list.push_back({key, lyricsName(track), instrumental, today});
    writeMemos(list, userFolder);
}

int forgetLyricsMisses(const QString& userFolder, const QDate& today)
{
    const auto list = readMemos(userFolder);
    const auto validCount = std::count_if(list.begin(), list.end(),
                                      [&](const Memo& m) { return isMemoValid(m, today); });
    QFile::remove(memoFile(userFolder));
    return static_cast<int>(validCount);
}

namespace
{
std::mutex g_titleMutex;
TrackInfo g_runningTitle;
}  // namespace

void setRunningTitle(const TrackInfo& track)
{
    const std::lock_guard<std::mutex> lock(g_titleMutex);
    g_runningTitle = track;
}

TrackInfo runningTitle()
{
    const std::lock_guard<std::mutex> lock(g_titleMutex);
    return g_runningTitle;
}

int lyricsWaitTimeMs(int attempt, int retryAfterSec)
{
    // Patrik's run 2026-10-01: 19 of 62 requests came back with 503 and
    // `Retry-After: 1`; the same request mostly succeeded 8–17 s later,
    // for some titles not even after 80 s. Hence growing intervals
    // and an end.
    static constexpr int kStepsMs[] = {2000, 5000, 10000, 20000, 40000};
    static constexpr int kSteps = static_cast<int>(std::size(kStepsMs));
    if (attempt < 1 || attempt > kSteps) return -1;
    if (retryAfterSec > 120) return -1;  // nobody waits that long for a line
    return std::max(kStepsMs[attempt - 1], std::max(0, retryAfterSec) * 1000);
}

namespace
{
constexpr int kBreathingPauseMs = 400;  ///< Interval between title change and request
}

LyricsOnline::LyricsOnline(QObject* parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LyricsOnline::send);
}

void LyricsOnline::search(const TrackInfo& track)
{
    // one request at a time; the new title counts. Deregister first, then
    // abort: abort() reports `finished` immediately, and `done` should recognize the
    // aborted reply as superseded, not as an error.
    m_timer.stop();
    if (QNetworkReply* old = std::exchange(m_running, nullptr)) old->abort();
    m_track = track;
    m_attempt = 0;
    m_step = 0;
    Q_EMIT state(track.filePath, LyricsFetch::Ruhe);

    if (track.filePath.isEmpty() || !lyricsOnlineAllowed()) return;
    if (lrclibUrl(track).isEmpty()) return;  // title or artist is missing

    // S88: the service recently had nothing for this title — do not ask again
    // at every playback
    if (lyricsMiss(track, m_folder.isEmpty() ? lyricsFolder() : m_folder))
    {
        BasicLogger::logInfo("Lyrics: not asked again, nothing was found online recently — " +
                             track.title.toStdString());
        Q_EMIT state(track.filePath, LyricsFetch::NichtGefunden);
        return;
    }

    // the service asked for a pause: do not discard, but ask after it
    const qint64 restMs = m_pauseUntil.isValid()
                              ? QDateTime::currentDateTimeUtc().msecsTo(m_pauseUntil)
                              : 0;
    if (restMs > kBreathingPauseMs)
    {
        Q_EMIT state(track.filePath, LyricsFetch::Wartet);
        m_timer.start(static_cast<int>(restMs));
        return;
    }
    // Short pause before the request (lrclib.net/docs, "Request Throttling":
    // 200–500 ms between requests): so jumping through the list does
    // not trigger a request per title — the next change stops the timer.
    Q_EMIT state(track.filePath, LyricsFetch::Laedt);
    m_timer.start(kBreathingPauseMs);
}

void LyricsOnline::send()
{
    const QUrl url = m_step == 1
                         ? lrclibSearchUrl(lyricsTitleWithoutExtra(m_track.title),
                                         lyricsArtistWithoutExtra(m_track.artist))
                         : lrclibUrl(m_track);
    if (url.isEmpty() || !lyricsOnlineAllowed()) return;  // switched off in the meantime

    if (m_net == nullptr) m_net = new QNetworkAccessManager(this);
    QNetworkRequest req(url);
    // required: program name, version and project page (lrclib.net/docs)
    req.setRawHeader("User-Agent",
                     QStringLiteral("LumiViz v%1 (https://github.com/PatrikNeunteufel/LumiViz)")
                         .arg(QCoreApplication::applicationVersion())
                         .toUtf8());
    req.setTransferTimeout(15000);
    QNetworkReply* reply = m_net->get(req);
    m_running = reply;
    Q_EMIT state(m_track.filePath, LyricsFetch::Laedt);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { done(reply); });
}

void LyricsOnline::done(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != m_running) return;  // superseded by a newer search
    m_running = nullptr;
    response(m_track, reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
            reply->hasRawHeader("Retry-After") ? reply->rawHeader("Retry-After").toInt() : -1,
            reply->readAll());
}

void LyricsOnline::response(const TrackInfo& track, int status, int retryAfterSec,
                             const QByteArray& body)
{
    m_timer.stop();
    m_track = track;
    const std::string name = track.title.toStdString();
    if (status == 429 || status == 503)
    {
        // "again right away": Retry-After applies to every request, also the
        // one for the next title; for this title the request is repeated automatically
        if (retryAfterSec > 0)
            m_pauseUntil = QDateTime::currentDateTimeUtc().addSecs(retryAfterSec);
        ++m_attempt;
        const int waitMs = lyricsWaitTimeMs(m_attempt, retryAfterSec);
        if (waitMs < 0)
        {
            BasicLogger::logInfo("Lyrics: LRCLIB stays busy (HTTP " + std::to_string(status) +
                                 "), giving up — " + name);
            Q_EMIT state(track.filePath, LyricsFetch::Fehlgeschlagen);
            return;
        }
        BasicLogger::logInfo("Lyrics: LRCLIB busy (HTTP " + std::to_string(status) +
                             "), retry " + std::to_string(m_attempt) + " in " +
                             std::to_string(waitMs / 1000) + " s — " + name);
        Q_EMIT state(track.filePath, LyricsFetch::Wartet);
        m_timer.start(waitMs);
        return;
    }
    const QString folder = m_folder.isEmpty() ? lyricsFolder() : m_folder;
    // S87 (finding by Patrik: the service never found "Try (Video Version)" by "Schiller feat.
    // Nadia Ali"): second stage — the search without additions in title
    // and artist. `always` = also with unchanged terms (the entry
    // of the first stage is blocked, there may be another one).
    const auto secondStep = [&](bool always) {
        if (m_step != 0) return false;
        const bool shortened = lyricsTitleWithoutExtra(track.title) != track.title.simplified() ||
                              lyricsArtistWithoutExtra(track.artist) != track.artist.simplified();
        if (!shortened && !always) return false;
        m_step = 1;
        m_attempt = 0;
        BasicLogger::logInfo("Lyrics: searching without additions — " + name);
        Q_EMIT state(track.filePath, LyricsFetch::Laedt);
        m_timer.start(kBreathingPauseMs);
        return true;
    };
    if (status == 404)  // the service does not know the title
    {
        if (secondStep(false)) return;
        rememberLyricsMiss(track, false, folder);
        BasicLogger::logInfo("Lyrics: not found online — " + name);
        Q_EMIT state(track.filePath, LyricsFetch::NichtGefunden);
        return;
    }
    if (status != 200)  // no network, timeout, other error
    {
        BasicLogger::logInfo("Lyrics: online search failed (HTTP " + std::to_string(status) +
                             ") — " + name);
        Q_EMIT state(track.filePath, LyricsFetch::Fehlgeschlagen);
        return;
    }

    Songtext text;
    if (m_step == 1)
    {
        // Search: only an entry whose duration matches the title — otherwise
        // the user decides via "Alternatives…"
        const auto candidates = candidatesFromLrclib(body);
        const int choice = selectCandidate(candidates, track, folder);
        if (choice < 0)
        {
            rememberLyricsMiss(track, false, folder);
            BasicLogger::logInfo("Lyrics: no entry with a matching duration (" +
                                 std::to_string(candidates.size()) +
                                 " found — see Alternatives) — " + name);
            Q_EMIT state(track.filePath, LyricsFetch::NichtGefunden);
            return;
        }
        text = candidates[static_cast<std::size_t>(choice)].text;
    }
    else
    {
        text = lyricsFromLrclib(body);
        if (text.leer())  // entered as instrumental or without text
        {
            if (secondStep(false)) return;
            rememberLyricsMiss(
                track,
                QJsonDocument::fromJson(body).object().value(QStringLiteral("instrumental")).toBool(),
                folder);
            BasicLogger::logInfo("Lyrics: entry without text (instrumental?) — " + name);
            Q_EMIT state(track.filePath, LyricsFetch::NichtGefunden);
            return;
        }
        // S87: discarded as wrong ("Wrong lyrics") — do not fetch again;
        // the search may know another version with a matching duration
        if (lyricsBlocked(lrclibId(text.herkunft), folder))
        {
            if (secondStep(true)) return;
            BasicLogger::logInfo("Lyrics: the entry found online is blocked — " + name);
            Q_EMIT state(track.filePath, LyricsFetch::NichtGefunden);
            return;
        }
    }
    text = applyLyrics(track, std::move(text), folder);
    BasicLogger::logInfo("Lyrics: fetched from LRCLIB — " + name);
    Q_EMIT found(track.filePath, text, QString::fromStdString(text.datei));
    Q_EMIT state(track.filePath, LyricsFetch::Gefunden);
}

}  // namespace lumi::audio
