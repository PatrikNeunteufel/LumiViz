/**
 ****************************************************************************************
 * @file   LyricsSource.cpp
 * @brief  Find the lyrics for a title — local sources in a fixed order
 ****************************************************************************************
 */

#include "audio/LyricsSource.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QStringList>

namespace lumi::audio
{

namespace
{
using lumi::multieffect::lyrics::Lyrics;

/// Read a text file: UTF-8, otherwise Latin-1 (old .lrc collections).
QString readText(const QString& filePath)
{
    QFile f(filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return QString();
    const QByteArray raw = f.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(raw);
    return utf8.hasError() ? QString::fromLatin1(raw) : text;
}

Lyrics read(const QString& text, const QString& source)
{
    if (text.trimmed().isEmpty()) return {};
    Lyrics s = lumi::multieffect::lyrics::readLrc(text.toStdString());
    if (!s.empty()) s.source = source.toStdString();
    return s;
}

/// Read a file and record its path in the result ("Open folder").
Lyrics readFile(const QString& filePath, const QString& source)
{
    Lyrics s = read(readText(filePath), source);
    if (!s.empty()) s.file = QFileInfo(filePath).absoluteFilePath().toStdString();
    return s;
}
}  // namespace

QString lyricsFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
           QStringLiteral("/lyrics");
}

QString lyricsName(const TrackInfo& track)
{
    if (track.title.trimmed().isEmpty()) return QString();
    QString name = track.artist.trimmed().isEmpty()
                       ? track.title.trimmed()
                       : track.artist.trimmed() + QStringLiteral(" - ") + track.title.trimmed();
    static const QString kForbidden = QStringLiteral("<>:\"/\\|?*");
    for (QChar& c : name)
    {
        if (c.unicode() < 0x20 || kForbidden.contains(c)) c = QLatin1Char('_');
    }
    while (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) name.chop(1);
    return name;
}

bool lyricsFit(const Lyrics& text, const TrackInfo& track)
{
    if (text.lengthMs <= 0 || track.durationMs <= 0) return true;
    const std::int64_t diff = text.lengthMs - static_cast<std::int64_t>(track.durationMs);
    return diff >= -2500 && diff <= 2500;
}

namespace
{
/// Name of the version: `<artist> - <title> [m-ss]`.
QString versionName(const QString& name, const TrackInfo& track)
{
    const int seconds = (track.durationMs + 500) / 1000;
    return QStringLiteral("%1 [%2-%3]").arg(name).arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}
}  // namespace

QString lyricsUserBase(const TrackInfo& track, const QString& userFolder)
{
    const QString name = lyricsName(track);
    if (name.isEmpty() || userFolder.isEmpty()) return QString();
    const QString basis = userFolder + QLatin1Char('/') + name;
    // The shared name is occupied by ANOTHER version (the duration in the
    // file does not match): this one gets its own name.
    for (const char* extension : {".lrc", ".txt"})
    {
        const Lyrics s = read(readText(basis + QLatin1String(extension)), QString());
        if (!s.empty() && !lyricsFit(s, track))
            return userFolder + QLatin1Char('/') + versionName(name, track);
    }
    return basis;
}

Lyrics findLyrics(const TrackInfo& track, const QString& userFolder)
{
    if (track.filePath.isEmpty()) return {};
    const QFileInfo song(track.filePath);
    const QString beside = song.dir().absoluteFilePath(song.completeBaseName());
    const QString name = lyricsName(track);
    const QString remote =
        name.isEmpty() || userFolder.isEmpty() ? QString() : userFolder + QLatin1Char('/') + name;

    // Every source is read at most once; an unsynced find waits
    // until it is certain that no synced source follows.
    Lyrics unsynced;
    const auto check = [&](Lyrics s) -> bool {
        if (s.empty()) return false;
        if (s.synced)
        {
            unsynced = std::move(s);  // return as the result
            return true;
        }
        if (unsynced.empty()) unsynced = std::move(s);
        return false;
    };

    // 1 — embedded synced (SYLT; or embedded text with time marks)
    if (check(read(track.lyricsSynced, QStringLiteral("embedded (synced)"))))
        return unsynced;
    Lyrics embedded = read(track.lyricsPlain, QStringLiteral("embedded"));
    if (embedded.synced)
    {
        embedded.source = "embedded (synced)";
        return embedded;
    }
    // 2 — .lrc next to the song
    Lyrics lrcBeside =
        readFile(beside + QStringLiteral(".lrc"), song.completeBaseName() + QStringLiteral(".lrc"));
    if (lrcBeside.synced) return lrcBeside;
    // User folder (S87): the shared name `<artist> - <title>` applies
    // only if its duration matches this title (or is missing); otherwise
    // the file of this version `… [m-ss]`. Two versions of a song would
    // otherwise overwrite each other (finding by Patrik: "Gettin' Over"
    // on two albums, titles differing only in feat./Feat.).
    const auto fromUserFolder = [&](const QString& extension) -> Lyrics {
        for (const QString& naturalNote : {name, versionName(name, track)})
        {
            Lyrics s = readFile(userFolder + QLatin1Char('/') + naturalNote + extension,
                                   QStringLiteral("user folder: ") + naturalNote + extension);
            if (!s.empty() && lyricsFit(s, track)) return s;
        }
        return {};
    };
    // 3 — .lrc in the user folder
    Lyrics lrcRemote;
    if (!remote.isEmpty())
    {
        lrcRemote = fromUserFolder(QStringLiteral(".lrc"));
        if (lrcRemote.synced) return lrcRemote;
    }
    // 4 — embedded unsynced
    if (!embedded.empty()) return embedded;
    // 5 — .txt next to the song, otherwise the .lrc there without time marks
    Lyrics txt =
        readFile(beside + QStringLiteral(".txt"), song.completeBaseName() + QStringLiteral(".txt"));
    if (!txt.empty()) return txt;
    if (!lrcBeside.empty()) return lrcBeside;
    // 6 — .txt in the user folder, otherwise the .lrc there without time marks
    if (!remote.isEmpty())
    {
        txt = fromUserFolder(QStringLiteral(".txt"));
        if (!txt.empty()) return txt;
        if (!lrcRemote.empty()) return lrcRemote;
    }
    return {};
}

bool saveLyrics(const Lyrics& text, const QString& filePath)
{
    if (filePath.isEmpty() || text.empty()) return false;
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile f(filePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const std::string lrc = lumi::multieffect::lyrics::writeLrc(text);
    f.write(lrc.data(), static_cast<qint64>(lrc.size()));
    return f.commit();
}

LyricsAssignment assignLyrics(const TrackInfo& track, const QString& sourcePath,
                                  const QString& userFolder)
{
    LyricsAssignment z;
    const Lyrics loaded = read(readText(sourcePath), QString());
    if (loaded.empty()) return z;  // nothing readable: touch nothing
    const QString basis = lyricsUserBase(track, userFolder);
    if (basis.isEmpty() || track.filePath.isEmpty()) return z;
    const QString extension = loaded.synced ? QStringLiteral(".lrc") : QStringLiteral(".txt");
    const QString target = basis + extension;

    // copy unchanged (header lines and encoding stay as they are);
    // if the file is already in its place, there is nothing to do
    if (QFileInfo(sourcePath).absoluteFilePath() != QFileInfo(target).absoluteFilePath())
    {
        if (!QDir().mkpath(QFileInfo(target).absolutePath())) return z;
        if (QFile::exists(target) && !QFile::remove(target)) return z;
        if (!QFile::copy(sourcePath, target)) return z;
    }
    // the earlier version with the other extension: remove it if LumiViz fetched
    // it (origin note) — the user's own file stays
    const QString other = basis + (loaded.synced ? QStringLiteral(".txt")
                                                     : QStringLiteral(".lrc"));
    if (QFile::exists(other) && !read(readText(other), QString()).origin.empty())
        QFile::remove(other);

    z.ok = true;
    z.target = QFileInfo(target).absoluteFilePath();
    z.valid = findLyrics(track, userFolder);
    z.covered = QString::fromStdString(z.valid.file) != z.target;
    return z;
}

QString lyricsKey(const TrackInfo& track)
{
    return QStringList{track.artist.simplified().toLower(), track.title.simplified().toLower(),
                       track.album.simplified().toLower(),
                       QString::number((track.durationMs + 500) / 1000)}
        .join(QLatin1Char('|'));
}

namespace
{
QString offsetFile(const QString& userFolder)
{
    return userFolder + QStringLiteral("/offsets.json");
}

QJsonArray readOffsets(const QString& userFolder)
{
    QFile f(offsetFile(userFolder));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).array();
}
}  // namespace

int lyricsTitleOffsetMs(const TrackInfo& track, const QString& userFolder)
{
    if (track.title.trimmed().isEmpty()) return 0;
    const QString key = lyricsKey(track);
    for (const QJsonValue& v : readOffsets(userFolder))
    {
        const QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("key")).toString() == key)
            return o.value(QStringLiteral("offsetMs")).toInt();
    }
    return 0;
}

bool setLyricsTitleOffset(const TrackInfo& track, int ms, const QString& userFolder)
{
    if (track.title.trimmed().isEmpty() || userFolder.isEmpty()) return false;
    const QString key = lyricsKey(track);
    QJsonArray fresh;
    for (const QJsonValue& v : readOffsets(userFolder))
        if (v.toObject().value(QStringLiteral("key")).toString() != key) fresh.append(v);
    if (ms != 0)
        fresh.append(QJsonObject{{QStringLiteral("key"), key},
                               {QStringLiteral("title"), lyricsName(track)},
                               {QStringLiteral("offsetMs"), ms}});
    if (fresh.isEmpty())  // nothing left to record: do not leave an empty file behind
        return !QFile::exists(offsetFile(userFolder)) ||
               QFile::remove(offsetFile(userFolder));
    if (!QDir().mkpath(userFolder)) return false;
    QSaveFile f(offsetFile(userFolder));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(fresh).toJson(QJsonDocument::Indented));
    return f.commit();
}

QString shownLyricsSource(const std::string& source)
{
    const QString text = QString::fromStdString(source);
    if (text == QLatin1String("embedded")) return QCoreApplication::translate("lumi::audio", "embedded");
    // The longer beginning comes first: "LRCLIB (not saved)" before "LRCLIB".
    for (const char* beginning : {QT_TRANSLATE_NOOP("lumi::audio", "LRCLIB (not saved)"), QT_TRANSLATE_NOOP("lumi::audio", "LRCLIB, saved: "),
                                  QT_TRANSLATE_NOOP("lumi::audio", "user folder: "), QT_TRANSLATE_NOOP("lumi::audio", "synced in LumiViz: "),
                                  QT_TRANSLATE_NOOP("lumi::audio", "embedded (synced)")})
        if (text.startsWith(QLatin1String(beginning)))
            return QCoreApplication::translate("lumi::audio", beginning) + text.mid(static_cast<qsizetype>(qstrlen(beginning)));
    return text;
}

}  // namespace lumi::audio
