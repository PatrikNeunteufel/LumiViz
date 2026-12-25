/**
 * @file Sample.cpp
 * @brief Loop: user samples (stage 11a)
 */

#include "loop/Sample.hpp"

#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#include <map>
#include <mutex>

namespace lumi::loop
{

namespace
{

const char* const kCopyChoice = "loop/sampleCopyChoice";

QString& sampleFolderInTest()
{
    static QString folder;
    return folder;
}

QString nameFrom(const QString& soundRef)
{
    return soundRef.mid(static_cast<int>(qstrlen(kSamplePrefix)));
}

/// The content of a file as a checksum; empty = not readable.
QByteArray checksum(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash sum(QCryptographicHash::Sha1);
    return sum.addData(&file) ? sum.result() : QByteArray();
}

/// What is remembered, and the status of the file when it was remembered.
struct Entry
{
    std::shared_ptr<const SampleData> data;
    qint64 size = -1;  ///< -1 = there was no file
    QDateTime changed;
};

std::mutex& lockIcon()
{
    static std::mutex singleMutex;
    return singleMutex;
}

std::map<QString, Entry>& remembered()
{
    static std::map<QString, Entry> all;
    return all;
}

/// The key in the cache: the file, if there is one — two refs to
/// the same file share the data —, otherwise the ref.
QString keyOf(const QString& soundRef, qint64& size, QDateTime& changed)
{
    const QString file = sampleFile(soundRef);
    const QFileInfo info(file);
    if (file.isEmpty() || !info.isFile())
    {
        size = -1;
        changed = {};
        return soundRef;
    }
    size = info.size();
    changed = info.lastModified();
    return QDir::cleanPath(info.absoluteFilePath());
}

}  // namespace

bool isOwnSample(const QString& soundRef)
{
    return soundRef.startsWith(QLatin1String(kSamplePrefix));
}

QString ownSampleFolder()
{
    if (!sampleFolderInTest().isEmpty()) return sampleFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("samples"));
}

void setOwnSampleFolderForTests(const QString& folder)
{
    sampleFolderInTest() = folder;
}

const QStringList& sampleExtensions()
{
    // what the audio engine decodes (BASS with BASSFLAC)
    static const QStringList kExtensions = {QStringLiteral("wav"), QStringLiteral("flac"), QStringLiteral("mp3"),
                                          QStringLiteral("ogg"), QStringLiteral("aiff"), QStringLiteral("aif")};
    return kExtensions;
}

QString ownSampleFile(const QString& name)
{
    const QString folder = ownSampleFolder();
    if (folder.isEmpty() || !isOwnName(name)) return {};
    for (const QString& extension : sampleExtensions())
    {
        const QString filePath = QDir(folder).filePath(name + QLatin1Char('.') + extension);
        if (QFileInfo(filePath).isFile()) return filePath;
    }
    return {};
}

QStringList ownSamples()
{
    QStringList all;
    const QString folder = ownSampleFolder();
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) return all;
    QStringList pattern;
    for (const QString& extension : sampleExtensions()) pattern << QStringLiteral("*.") + extension;
    for (const QString& file : QDir(folder).entryList(pattern, QDir::Files, QDir::Name))
    {
        const QString name = QFileInfo(file).completeBaseName();
        if (!isOwnName(name)) continue;  // placed there by hand, with a name that no layer can use
        const QString soundRef = QLatin1String(kSamplePrefix) + name;
        if (!all.contains(soundRef)) all << soundRef;  // the same name with two extensions: once
    }
    all.sort();
    return all;
}

QString sampleFile(const QString& soundRef)
{
    if (soundRef.isEmpty()) return {};
    // a sound of the bundled kit (stage 11c): this is how a track becomes an instrument that sounds anywhere
    // a bundled sample (`lib:`, S123) likewise
    if (isBundledSound(soundRef)) return soundFile(soundRef);
    return isOwnSample(soundRef) ? ownSampleFile(nameFrom(soundRef)) : soundRef;
}

QString sampleTitle(const QString& soundRef)
{
    if (soundRef.isEmpty()) return {};
    if (isBundledSound(soundRef)) return soundRef.mid(4);  // without the prefix "kit:" or "lib:"
    return isOwnSample(soundRef) ? nameFrom(soundRef) : QFileInfo(soundRef).fileName();
}

QString addToOwn(const QString& source)
{
    const QFileInfo info(source);
    const QString folder = ownSampleFolder();
    const QString extension = info.suffix().toLower();
    const QString reason = ownName(info.completeBaseName());
    if (!info.isFile() || folder.isEmpty() || reason.isEmpty() || !sampleExtensions().contains(extension)) return {};
    const QByteArray content = checksum(source);
    if (content.isEmpty() || !QDir().mkpath(folder)) return {};

    for (int number = 1; number < 1000; ++number)
    {
        const QString name = number == 1 ? reason : reason.left(60) + QLatin1Char('_') + QString::number(number);
        const QString present = ownSampleFile(name);
        if (present.isEmpty())
        {
            const QString target = QDir(folder).filePath(name + QLatin1Char('.') + extension);
            if (!QFile::copy(source, target)) return {};
            countInstrumentRevision();  // whoever has computed tones recomputes them
            return QLatin1String(kSamplePrefix) + name;
        }
        // the same file is already there (also: it was chosen from the folder itself)
        if (checksum(present) == content) return QLatin1String(kSamplePrefix) + name;
    }
    return {};
}

bool deleteOwnSample(const QString& name)
{
    const QString filePath = ownSampleFile(name);
    if (filePath.isEmpty()) return false;
    forgetSampleData(QLatin1String(kSamplePrefix) + name);  // as long as the file is still there: its key
    if (!QFile::remove(filePath)) return false;
    countInstrumentRevision();
    return true;
}

SampleCopy sampleCopyChoice()
{
    const QString choice = QSettings().value(QLatin1String(kCopyChoice)).toString();
    if (choice == QLatin1String("copy")) return SampleCopy::Copy;
    if (choice == QLatin1String("keep")) return SampleCopy::InPlace;
    return SampleCopy::Ask;
}

void setSampleCopyChoice(SampleCopy choice)
{
    QSettings settings;
    if (choice == SampleCopy::Ask)
        settings.remove(QLatin1String(kCopyChoice));
    else
        settings.setValue(QLatin1String(kCopyChoice),
                               choice == SampleCopy::Copy ? QStringLiteral("copy") : QStringLiteral("keep"));
}

std::shared_ptr<const SampleData> sampleData(const QString& soundRef)
{
    if (soundRef.isEmpty()) return nullptr;
    qint64 size = -1;
    QDateTime changed;
    const QString key = keyOf(soundRef, size, changed);
    const std::lock_guard<std::mutex> stop(lockIcon());
    const auto place = remembered().find(key);
    if (place == remembered().end()) return nullptr;
    if (place->second.size != size || place->second.changed != changed)
    {
        remembered().erase(place);  // the file has become a different one
        return nullptr;
    }
    return place->second.data;
}

void rememberSampleData(const QString& soundRef, int rate, std::vector<float> stereo)
{
    if (soundRef.isEmpty() || rate <= 0 || stereo.size() < 2) return;
    Entry fresh;
    const QString key = keyOf(soundRef, fresh.size, fresh.changed);
    auto data = std::make_shared<SampleData>();
    data->rate = rate;
    data->sound.data = std::move(stereo);
    fresh.data = std::move(data);
    const std::lock_guard<std::mutex> stop(lockIcon());
    remembered()[key] = std::move(fresh);
}

void forgetSampleData(const QString& soundRef)
{
    qint64 size = -1;
    QDateTime changed;
    const QString key = soundRef.isEmpty() ? QString() : keyOf(soundRef, size, changed);
    const std::lock_guard<std::mutex> stop(lockIcon());
    if (soundRef.isEmpty())
        remembered().clear();
    else
    {
        remembered().erase(key);
        remembered().erase(soundRef);  // in case it was remembered when the file did not exist yet
    }
}

}  // namespace lumi::loop
