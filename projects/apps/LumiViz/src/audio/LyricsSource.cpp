/**
 ****************************************************************************************
 * @file   SongtextQuelle.cpp
 * @brief  Den Songtext zu einem Titel finden — lokale Quellen in fester Reihenfolge
 ****************************************************************************************
 */

#include "audio/LyricsSource.hpp"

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
using lumi::multieffect::lyrics::Songtext;

/// Textdatei lesen: UTF-8, sonst Latin-1 (alte .lrc-Sammlungen).
QString readText(const QString& filePath)
{
    QFile f(filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return QString();
    const QByteArray raw = f.readAll();
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8.decode(raw);
    return utf8.hasError() ? QString::fromLatin1(raw) : text;
}

Songtext read(const QString& text, const QString& source)
{
    if (text.trimmed().isEmpty()) return {};
    Songtext s = lumi::multieffect::lyrics::leseLrc(text.toStdString());
    if (!s.leer()) s.quelle = source.toStdString();
    return s;
}

/// Datei lesen und ihren Pfad am Ergebnis festhalten („Ordner oeffnen").
Songtext readFile(const QString& filePath, const QString& source)
{
    Songtext s = read(readText(filePath), source);
    if (!s.leer()) s.datei = QFileInfo(filePath).absoluteFilePath().toStdString();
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

bool lyricsFit(const Songtext& text, const TrackInfo& track)
{
    if (text.laengeMs <= 0 || track.durationMs <= 0) return true;
    const std::int64_t diff = text.laengeMs - static_cast<std::int64_t>(track.durationMs);
    return diff >= -2500 && diff <= 2500;
}

namespace
{
/// Name der Fassung: `<Interpret> - <Titel> [m-ss]`.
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
    // Der gemeinsame Name ist von einer ANDEREN Fassung belegt (Dauer in der
    // Datei passt nicht): diese bekommt ihren eigenen Namen.
    for (const char* extension : {".lrc", ".txt"})
    {
        const Songtext s = read(readText(basis + QLatin1String(extension)), QString());
        if (!s.leer() && !lyricsFit(s, track))
            return userFolder + QLatin1Char('/') + versionName(name, track);
    }
    return basis;
}

Songtext findLyrics(const TrackInfo& track, const QString& userFolder)
{
    if (track.filePath.isEmpty()) return {};
    const QFileInfo song(track.filePath);
    const QString beside = song.dir().absoluteFilePath(song.completeBaseName());
    const QString name = lyricsName(track);
    const QString remote =
        name.isEmpty() || userFolder.isEmpty() ? QString() : userFolder + QLatin1Char('/') + name;

    // Jede Quelle wird hoechstens einmal gelesen; ein unsynchroner Fund wartet,
    // bis feststeht, dass keine synchrone Quelle dahinter kommt.
    Songtext unsynchron;
    const auto check = [&](Songtext s) -> bool {
        if (s.leer()) return false;
        if (s.synchron)
        {
            unsynchron = std::move(s);  // als Ergebnis zurueckgeben
            return true;
        }
        if (unsynchron.leer()) unsynchron = std::move(s);
        return false;
    };

    // 1 — eingebettet synchron (SYLT; oder eingebetteter Text mit Zeitmarken)
    if (check(read(track.lyricsSynced, QStringLiteral("embedded (synced)"))))
        return unsynchron;
    Songtext embedded = read(track.lyricsPlain, QStringLiteral("embedded"));
    if (embedded.synchron)
    {
        embedded.quelle = "embedded (synced)";
        return embedded;
    }
    // 2 — .lrc neben dem Song
    Songtext lrcBeside =
        readFile(beside + QStringLiteral(".lrc"), song.completeBaseName() + QStringLiteral(".lrc"));
    if (lrcBeside.synchron) return lrcBeside;
    // Benutzerordner (S87): der gemeinsame Name `<Interpret> - <Titel>` gilt
    // nur, wenn seine Dauerangabe zu diesem Titel passt (oder fehlt); sonst
    // die Datei dieser Fassung `… [m-ss]`. Zwei Fassungen eines Songs
    // ueberschrieben sich sonst gegenseitig (Befund Patrik: „Gettin' Over"
    // auf zwei Alben, Titel nur in feat./Feat. verschieden).
    const auto fromUserFolder = [&](const QString& extension) -> Songtext {
        for (const QString& naturalNote : {name, versionName(name, track)})
        {
            Songtext s = readFile(userFolder + QLatin1Char('/') + naturalNote + extension,
                                   QStringLiteral("user folder: ") + naturalNote + extension);
            if (!s.leer() && lyricsFit(s, track)) return s;
        }
        return {};
    };
    // 3 — .lrc im Benutzerordner
    Songtext lrcRemote;
    if (!remote.isEmpty())
    {
        lrcRemote = fromUserFolder(QStringLiteral(".lrc"));
        if (lrcRemote.synchron) return lrcRemote;
    }
    // 4 — eingebettet unsynchron
    if (!embedded.leer()) return embedded;
    // 5 — .txt neben dem Song, sonst die .lrc dort ohne Zeitmarken
    Songtext txt =
        readFile(beside + QStringLiteral(".txt"), song.completeBaseName() + QStringLiteral(".txt"));
    if (!txt.leer()) return txt;
    if (!lrcBeside.leer()) return lrcBeside;
    // 6 — .txt im Benutzerordner, sonst die .lrc dort ohne Zeitmarken
    if (!remote.isEmpty())
    {
        txt = fromUserFolder(QStringLiteral(".txt"));
        if (!txt.leer()) return txt;
        if (!lrcRemote.leer()) return lrcRemote;
    }
    return {};
}

bool saveLyrics(const Songtext& text, const QString& filePath)
{
    if (filePath.isEmpty() || text.leer()) return false;
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile f(filePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const std::string lrc = lumi::multieffect::lyrics::schreibeLrc(text);
    f.write(lrc.data(), static_cast<qint64>(lrc.size()));
    return f.commit();
}

LyricsAssignment assignLyrics(const TrackInfo& track, const QString& sourcePath,
                                  const QString& userFolder)
{
    LyricsAssignment z;
    const Songtext loaded = read(readText(sourcePath), QString());
    if (loaded.leer()) return z;  // nichts Lesbares: nichts anfassen
    const QString basis = lyricsUserBase(track, userFolder);
    if (basis.isEmpty() || track.filePath.isEmpty()) return z;
    const QString extension = loaded.synchron ? QStringLiteral(".lrc") : QStringLiteral(".txt");
    const QString target = basis + extension;

    // unveraendert kopieren (Kopfzeilen und Kodierung bleiben, wie sie sind);
    // liegt die Datei schon an ihrem Platz, ist nichts zu tun
    if (QFileInfo(sourcePath).absoluteFilePath() != QFileInfo(target).absoluteFilePath())
    {
        if (!QDir().mkpath(QFileInfo(target).absolutePath())) return z;
        if (QFile::exists(target) && !QFile::remove(target)) return z;
        if (!QFile::copy(sourcePath, target)) return z;
    }
    // die fruehere Fassung mit der anderen Endung: weg, wenn LumiViz sie geholt
    // hat (Herkunftsvermerk) — eine eigene Datei bleibt liegen
    const QString other = basis + (loaded.synchron ? QStringLiteral(".txt")
                                                     : QStringLiteral(".lrc"));
    if (QFile::exists(other) && !read(readText(other), QString()).herkunft.empty())
        QFile::remove(other);

    z.ok = true;
    z.target = QFileInfo(target).absoluteFilePath();
    z.valid = findLyrics(track, userFolder);
    z.covered = QString::fromStdString(z.valid.datei) != z.target;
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
    if (fresh.isEmpty())  // nichts mehr festzuhalten: keine leere Datei liegen lassen
        return !QFile::exists(offsetFile(userFolder)) ||
               QFile::remove(offsetFile(userFolder));
    if (!QDir().mkpath(userFolder)) return false;
    QSaveFile f(offsetFile(userFolder));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(fresh).toJson(QJsonDocument::Indented));
    return f.commit();
}

}  // namespace lumi::audio
