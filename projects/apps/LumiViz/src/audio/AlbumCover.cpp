/**
 ****************************************************************************************
 * @file   AlbumCover.cpp
 * @brief  Albumcover lesen: ID3v2, FLAC, MP4 und Ordner-Dateien (S84)
 ****************************************************************************************
 */

#include "audio/AlbumCover.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>

#include <cstdint>
#include <utility>

namespace lumi::audio
{
namespace
{

/// Obergrenze fuer einen Tag/Block: schuetzt vor kaputten Groessenangaben.
constexpr qint64 kMaxBytes = 32LL * 1024 * 1024;

/// Frontcover laut ID3/FLAC-Bildtyp.
constexpr int kFront = 3;

std::uint32_t be32(const char* p)
{
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    return (std::uint32_t{u[0]} << 24) | (std::uint32_t{u[1]} << 16) |
           (std::uint32_t{u[2]} << 8) | std::uint32_t{u[3]};
}

std::uint32_t be24(const char* p)
{
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    return (std::uint32_t{u[0]} << 16) | (std::uint32_t{u[1]} << 8) | std::uint32_t{u[2]};
}

/// ID3v2.4 und Kopfgroesse: 4 × 7 Bit („syncsafe").
std::uint32_t syncsafe(const char* p)
{
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    return (std::uint32_t{u[0] & 0x7Fu} << 21) | (std::uint32_t{u[1] & 0x7Fu} << 14) |
           (std::uint32_t{u[2] & 0x7Fu} << 7) | std::uint32_t{u[3] & 0x7Fu};
}

/// Unsynchronisation rueckgaengig: jedes 0xFF 0x00 wird 0xFF.
QByteArray removeUnsync(const QByteArray& in)
{
    QByteArray out;
    out.reserve(in.size());
    for (qsizetype i = 0; i < in.size(); ++i)
    {
        out.append(in[i]);
        if (static_cast<unsigned char>(in[i]) == 0xFF && i + 1 < in.size() && in[i + 1] == 0)
            ++i;
    }
    return out;
}

/// Bester Kandidat: Frontcover vor allem anderen, sonst das erste Bild.
struct Selection
{
    QByteArray image;
    bool front = false;
    void take(QByteArray data, int type)
    {
        if (data.isEmpty() || front) return;
        if (type == kFront || image.isEmpty())
        {
            image = std::move(data);
            front = type == kFront;
        }
    }
};

/// Ende eines Textes in `rahmen` ab `pos`: bei UTF-16 (Kodierung 1/2) zwei
/// Nullbytes auf gerader Grenze, sonst eines. Gibt die Position DANACH.
qsizetype behindText(const QByteArray& frame, qsizetype pos, int encoding)
{
    const bool wide = encoding == 1 || encoding == 2;
    if (!wide)
    {
        const qsizetype null = frame.indexOf('\0', pos);
        return null < 0 ? -1 : null + 1;
    }
    for (qsizetype i = pos; i + 1 < frame.size(); i += 2)
        if (frame[i] == 0 && frame[i + 1] == 0) return i + 2;
    return -1;
}

/// Inhalt eines APIC-/PIC-Rahmens → Bild (Typ in `typ`).
QByteArray apicImage(const QByteArray& frame, bool v22, int& type)
{
    if (frame.size() < 4) return {};
    const int encoding = static_cast<unsigned char>(frame[0]);
    qsizetype pos = 1;
    if (v22)
    {
        pos += 3;  // Bildformat, 3 Zeichen („JPG"/„PNG")
    }
    else
    {
        const qsizetype null = frame.indexOf('\0', pos);  // MIME ist immer Latin-1
        if (null < 0) return {};
        const QByteArray mime = frame.mid(pos, null - pos);
        if (mime == "-->") return {};  // nur ein Verweis (URL), kein Bild
        pos = null + 1;
    }
    if (pos >= frame.size()) return {};
    type = static_cast<unsigned char>(frame[pos]);
    pos = behindText(frame, pos + 1, encoding);
    if (pos < 0 || pos >= frame.size()) return {};
    return frame.mid(pos);
}

/// ID3v2-Tag am Dateianfang lesen. `tagEnde` = Bytes bis hinter den Tag
/// (0 = kein ID3), damit FLAC dahinter weitersuchen kann.
QByteArray id3Cover(QFile& f, qint64& tagEnd)
{
    tagEnd = 0;
    f.seek(0);
    const QByteArray header = f.read(10);
    if (header.size() < 10 || !header.startsWith("ID3")) return {};
    const int version = static_cast<unsigned char>(header[3]);
    const int flags = static_cast<unsigned char>(header[5]);
    const qint64 size = syncsafe(header.constData() + 6);
    tagEnd = 10 + size + ((flags & 0x10) != 0 ? 10 : 0);  // Fusszeile (v2.4)
    if (version < 2 || version > 4 || size > kMaxBytes) return {};

    QByteArray tag = f.read(size);
    // v2.2/v2.3: Unsynchronisation gilt fuer den ganzen Tag; v2.4: je Rahmen.
    if ((flags & 0x80) != 0 && version < 4) tag = removeUnsync(tag);

    qsizetype pos = 0;
    if ((flags & 0x40) != 0 && version >= 3 && tag.size() >= 4)  // erweiterter Kopf
        pos = version == 3 ? 4 + be32(tag.constData()) : syncsafe(tag.constData());

    const bool v22 = version == 2;
    const int idLength = v22 ? 3 : 4;
    const int headerLength = v22 ? 6 : 10;
    Selection selection;
    while (pos + headerLength <= tag.size())
    {
        const char* r = tag.constData() + pos;
        if (r[0] == 0) break;  // Auffuellung
        const QByteArray id(r, idLength);
        const qint64 length = v22 ? be24(r + 3) : version == 4 ? syncsafe(r + 4) : be32(r + 4);
        const int rflags = v22 ? 0 : static_cast<unsigned char>(r[9]);
        pos += headerLength;
        if (length <= 0 || pos + length > tag.size()) break;
        if (id == (v22 ? QByteArray("PIC") : QByteArray("APIC")))
        {
            QByteArray content = tag.mid(pos, length);
            if (version == 4)
            {
                if ((rflags & 0x01) != 0) content.remove(0, 4);  // Datenlaengen-Angabe
                if ((rflags & 0x02) != 0) content = removeUnsync(content);
            }
            const bool packed = !v22 && (version == 4 ? (rflags & 0x08) : (rflags & 0x80)) != 0;
            const bool encrypted =
                !v22 && (version == 4 ? (rflags & 0x04) : (rflags & 0x40)) != 0;
            if (!packed && !encrypted)
            {
                // Zwei Schritte: `typ` setzt apicBild — in EINEM Aufruf waere
                // die Auswertungsreihenfolge der Argumente offen (MSVC las 0).
                int type = 0;
                QByteArray image = apicImage(content, v22, type);
                selection.take(std::move(image), type);
            }
        }
        pos += length;
    }
    return selection.image;
}

/// FLAC-Metadaten ab `start` (hinter einem etwaigen ID3-Kopf): Block 6.
QByteArray flacCover(QFile& f, qint64 start)
{
    f.seek(start);
    if (f.read(4) != "fLaC") return {};
    Selection selection;
    for (int block = 0; block < 128; ++block)
    {
        const QByteArray header = f.read(4);
        if (header.size() < 4) break;
        const bool last = (static_cast<unsigned char>(header[0]) & 0x80) != 0;
        const int art = static_cast<unsigned char>(header[0]) & 0x7F;
        const qint64 length = be24(header.constData() + 1);
        if (art == 6 && length <= kMaxBytes)
        {
            const QByteArray b = f.read(length);
            if (b.size() < 32) break;
            const int type = static_cast<int>(be32(b.constData()));
            qint64 pos = 4;
            const qint64 mimeLength = be32(b.constData() + pos);
            pos += 4 + mimeLength;
            if (pos + 4 > b.size()) break;
            const qint64 descriptionLength = be32(b.constData() + pos);
            pos += 4 + descriptionLength + 16;  // Beschreibung, Breite/Hoehe/Tiefe/Farben
            if (pos + 4 > b.size()) break;
            const qint64 dataLength = be32(b.constData() + pos);
            pos += 4;
            if (pos + dataLength > b.size()) break;
            selection.take(b.mid(pos, dataLength), type);
        }
        else if (!f.seek(f.pos() + length))
        {
            break;
        }
        if (last || selection.front) break;
    }
    return selection.image;
}

/// MP4: Box-Baum `moov/udta/meta/ilst/covr/data` ablaufen.
QByteArray mp4Box(QFile& f, qint64 start, qint64 end, const QList<QByteArray>& filePath, int depth)
{
    qint64 pos = start;
    while (pos + 8 <= end)
    {
        f.seek(pos);
        const QByteArray header = f.read(8);
        if (header.size() < 8) return {};
        qint64 size = be32(header.constData());
        const QByteArray type = header.mid(4, 4);
        qint64 content = pos + 8;
        if (size == 1)  // 64-Bit-Groesse
        {
            const QByteArray large = f.read(8);
            if (large.size() < 8) return {};
            size = (static_cast<qint64>(be32(large.constData())) << 32) |
                      be32(large.constData() + 4);
            content += 8;
        }
        else if (size == 0)
        {
            size = end - pos;  // bis zum Ende
        }
        if (size < 8 || pos + size > end) return {};
        if (type == filePath[depth])
        {
            if (depth + 1 == filePath.size())  // `data`: 4 Typ + 4 Locale, dann Bild
            {
                const qint64 length = pos + size - content - 8;
                if (length <= 0 || length > kMaxBytes) return {};
                f.seek(content + 8);
                return f.read(length);
            }
            // `meta` ist eine „full box": 4 Bytes Version/Flags vor den Kindern
            const qint64 children = content + (type == "meta" ? 4 : 0);
            return mp4Box(f, children, pos + size, filePath, depth + 1);
        }
        pos += size;
    }
    return {};
}

QByteArray mp4Cover(QFile& f)
{
    f.seek(4);
    if (f.read(4) != "ftyp") return {};
    static const QList<QByteArray> kPath = {"moov", "udta", "meta", "ilst", "covr", "data"};
    return mp4Box(f, 0, f.size(), kPath, 0);
}

QImage downscaled(const QImage& image, int edge)
{
    if (image.isNull() || edge <= 0) return image;
    return image.scaled(edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

}  // namespace

QByteArray embeddedCover(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    qint64 id3End = 0;
    QByteArray image = id3Cover(f, id3End);
    if (image.isEmpty()) image = flacCover(f, id3End);
    if (image.isEmpty()) image = mp4Cover(f);
    return image;
}

QString folderCover(const QString& folder)
{
    const QDir dir(folder);
    // Reihenfolge = Vorrang: die ueblichen Namen der Player/Ripper.
    for (const char* naturalNote : {"cover", "folder", "front", "albumart*"})
    {
        QStringList pattern;
        for (const char* extension : {"jpg", "jpeg", "png"})
            pattern << QStringLiteral("%1.%2").arg(QLatin1String(naturalNote), QLatin1String(extension));
        const QFileInfoList matches =
            dir.entryInfoList(pattern, QDir::Files, QDir::Name | QDir::IgnoreCase);
        if (!matches.isEmpty()) return matches.first().absoluteFilePath();
    }
    return {};
}

QImage coverPreview(const QString& filePath, int edge)
{
    QImage image = QImage::fromData(embeddedCover(filePath));
    if (image.isNull())
    {
        const QString file = folderCover(QFileInfo(filePath).absolutePath());
        if (!file.isEmpty()) image.load(file);
    }
    return downscaled(image, edge);
}

// =============================================================================
// CoverLader
// =============================================================================

CoverLoader::CoverLoader(QObject* parent) : QObject(parent)
{
    m_worker = new QObject();
    m_worker->moveToThread(&m_thread);
    m_thread.setObjectName(QStringLiteral("CoverLader"));
    m_thread.start(QThread::LowPriority);
}

CoverLoader::~CoverLoader()
{
    m_job = -1;  // laufende Schleife bricht beim naechsten Titel ab
    m_thread.quit();
    m_thread.wait();
    delete m_worker;
}

int CoverLoader::load(const QStringList& paths, int edge)
{
    const int jobNumber = ++m_job;
    QMetaObject::invokeMethod(
        m_worker,
        [this, jobNumber, paths, edge]() {
            // Ordner-Cover je Ordner nur einmal suchen und laden.
            QHash<QString, QImage> folderImage;
            for (const QString& filePath : paths)
            {
                if (m_job.load() != jobNumber) break;
                QImage image = QImage::fromData(embeddedCover(filePath));
                if (image.isNull())
                {
                    const QString folder = QFileInfo(filePath).absolutePath();
                    auto it = folderImage.find(folder);
                    if (it == folderImage.end())
                    {
                        QImage o;
                        const QString file = folderCover(folder);
                        if (!file.isEmpty()) o.load(file);
                        it = folderImage.insert(folder, downscaled(o, edge));
                    }
                    image = *it;
                }
                else
                {
                    image = downscaled(image, edge);
                }
                if (!image.isNull()) Q_EMIT loaded(jobNumber, filePath, image);
            }
            Q_EMIT done(jobNumber);
        },
        Qt::QueuedConnection);
    return jobNumber;
}

}  // namespace lumi::audio
