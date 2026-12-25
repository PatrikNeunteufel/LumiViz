/**
 * @file PitchCache.cpp
 * @brief Loop: measure and remember the pitch contour of a file once (stage 15g, S169)
 */

#include "loop/PitchCache.hpp"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

#include <map>
#include <mutex>

namespace lumi::loop
{

namespace
{

QString& folderInTest()
{
    static QString folder;
    return folder;
}

std::mutex& cacheLock()
{
    static std::mutex m;
    return m;
}

std::map<QByteArray, PitchContour>& remembered()
{
    static std::map<QByteArray, PitchContour> contours;
    return contours;
}

const QByteArray kHeader = QByteArrayLiteral("LVPITCH");

}  // namespace

QString pitchFolder()
{
    if (!folderInTest().isEmpty()) return folderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("pitch"));
}

void setPitchFolderForTests(const QString& folder)
{
    folderInTest() = folder;
}

QByteArray pitchFingerprint(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArray::number(kPitchVersion));
    hash.addData(QByteArrayLiteral("|"));
    if (!hash.addData(&file)) return {};
    return hash.result().toHex();
}

bool writePitchContour(const QString& file, const PitchContour& contour)
{
    if (contour.hz.size() != contour.voiced.size()) return false;
    QSaveFile out(file);
    if (!out.open(QIODevice::WriteOnly)) return false;
    QDataStream s(&out);
    s.setByteOrder(QDataStream::LittleEndian);
    s.setFloatingPointPrecision(QDataStream::SinglePrecision);
    s.writeRawData(kHeader.constData(), static_cast<int>(kHeader.size()));
    s << static_cast<qint32>(kPitchVersion) << static_cast<qint32>(contour.rate) << static_cast<qint32>(contour.step)
      << static_cast<qint64>(contour.hz.size());
    for (std::size_t i = 0; i < contour.hz.size(); ++i) s << contour.hz[i] << contour.voiced[i];
    return s.status() == QDataStream::Ok && out.commit();
}

std::optional<PitchContour> readPitchContour(const QString& file)
{
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly)) return std::nullopt;
    QDataStream s(&in);
    s.setByteOrder(QDataStream::LittleEndian);
    s.setFloatingPointPrecision(QDataStream::SinglePrecision);
    QByteArray header(kHeader.size(), '\0');
    if (s.readRawData(header.data(), static_cast<int>(header.size())) != kHeader.size() || header != kHeader) return std::nullopt;
    qint32 version = 0;
    qint32 rate = 0;
    qint32 step = 0;
    qint64 frame = 0;
    s >> version >> rate >> step >> frame;
    // another version or nonsensical numbers: not this measurement
    if (s.status() != QDataStream::Ok || version != kPitchVersion || rate <= 0 || step <= 0 || frame < 0 ||
        frame * 8 > in.size())
        return std::nullopt;
    PitchContour v;
    v.rate = rate;
    v.step = step;
    v.hz.resize(static_cast<std::size_t>(frame));
    v.voiced.resize(static_cast<std::size_t>(frame));
    for (qint64 i = 0; i < frame; ++i) s >> v.hz[static_cast<std::size_t>(i)] >> v.voiced[static_cast<std::size_t>(i)];
    if (s.status() != QDataStream::Ok) return std::nullopt;
    return v;
}

std::optional<PitchContour> pitchContourOf(const QString& filePath, const Decoder& decoder, int rate)
{
    const QByteArray fingerprint = pitchFingerprint(filePath);
    if (fingerprint.isEmpty()) return std::nullopt;
    {
        const std::lock_guard<std::mutex> lock(cacheLock());
        if (const auto present = remembered().find(fingerprint); present != remembered().end()) return present->second;
    }
    const QString folder = pitchFolder();
    const QString file = folder.isEmpty() ? QString() : QDir(folder).filePath(QString::fromLatin1(fingerprint) + QStringLiteral(".lvpitch"));
    std::optional<PitchContour> contour = file.isEmpty() ? std::nullopt : readPitchContour(file);
    if (!contour)
    {
        // measure anew — outside the lock, the measurement takes time
        if (!decoder) return std::nullopt;
        const std::vector<float> stereo = decoder(filePath, rate, 3600.0 * 24.0);
        if (stereo.empty()) return std::nullopt;
        contour = measurePitchContour(stereo, rate);
        if (!file.isEmpty() && QDir().mkpath(folder)) (void)writePitchContour(file, *contour);
    }
    const std::lock_guard<std::mutex> lock(cacheLock());
    remembered()[fingerprint] = *contour;
    return contour;
}

void forgetPitchContours()
{
    const std::lock_guard<std::mutex> lock(cacheLock());
    remembered().clear();
}

}  // namespace lumi::loop
