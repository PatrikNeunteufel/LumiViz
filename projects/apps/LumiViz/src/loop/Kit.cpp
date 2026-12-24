/**
 * @file Kit.cpp
 * @brief Loop: find and load the sounds of a track (stage 5)
 */

#include "loop/Kit.hpp"

#include "core/Bundled.hpp"
#include "loop/Noises.hpp"
#include "loop/Instrument.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/Sample.hpp"
#include "loop/ToneJob.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <utility>

namespace lumi::loop
{

namespace
{

constexpr int kPrefixLength = 4;  // "kit:" and "lib:"

/// `asset/loop/<below>` — next to the exe or in the project folder
/// (core/Bundled.hpp, S114).
QString searchBelowLoop(const QString& below)
{
    const QString loop = lumi::core::bundled::folder(QStringLiteral("loop"));
    return loop.isEmpty() ? QString() : loop + QLatin1Char('/') + below;
}

/// The WAV files of a bundled folder as `<prefix><Name>`, sorted by name.
QStringList soundsIn(const QString& folder, const QString& prefix)
{
    if (folder.isEmpty()) return {};
    QStringList sounds;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        const QString sound = prefix + QFileInfo(file).completeBaseName();
        if (!soundFile(sound).isEmpty()) sounds << sound;  // only names that `soundFile` accepts as well
    }
    return sounds;
}

}  // namespace

QString kitFolder()
{
    // resolved once and remembered
    static const QString kFolder = searchBelowLoop(QStringLiteral("kit"));
    return kFolder;
}

QString libraryFolder()
{
    static const QString kFolder = searchBelowLoop(QStringLiteral("samples"));
    return kFolder;
}

QStringList kitSounds()
{
    return soundsIn(kitFolder(), QStringLiteral("kit:"));
}

QStringList librarySounds()
{
    return soundsIn(libraryFolder(), QStringLiteral("lib:"));
}

QString soundFile(const QString& sound)
{
    if (isTone(sound) || isSympatheticSound(sound)) return {};  // a computed tone has no file (31e-2: neither does a
                                                                // window)
    if (isNoiseSound(sound))
    {
        // S303 (GR2 a): the noises of the mechanics are in a subfolder — they are in no selection
        const QString noise = noiseName(sound);
        if (noise.isEmpty() || libraryFolder().isEmpty()) return {};
        return QDir(libraryFolder()).filePath(QStringLiteral("noises/") + noise + QStringLiteral(".wav"));
    }
    if (isOwnSound(sound)) return ownSampleFile(sound.mid(static_cast<int>(qstrlen(kSamplePrefix))));
    if (!isBundledSound(sound)) return sound;
    const QString name = sound.mid(kPrefixLength);
    const bool allowed = !name.isEmpty() && std::all_of(name.begin(), name.end(), [](QChar z) {
        return (z >= QLatin1Char('a') && z <= QLatin1Char('z')) || (z >= QLatin1Char('0') && z <= QLatin1Char('9')) ||
               z == QLatin1Char('_');
    });
    const QString folder = isKitSound(sound) ? kitFolder() : libraryFolder();
    if (!allowed || folder.isEmpty()) return {};
    return QDir(folder).filePath(name + QStringLiteral(".wav"));
}

Sounds loadSounds(const QStringList& names, IAudioEngine& engine, int rate, QStringList* report)
{
    // since stage 29c the same work as in the background, here on the calling thread
    ToneJob job(names, rate, [&engine](const QString& file, int r, double maxSeconds) {
        return engine.decodeStereo(file, r, maxSeconds);
    });
    job.computeHere();
    if (report != nullptr)
        for (const QString& row : job.report())
            if (!report->contains(row)) report->append(row);
    return job.sounds();
}

}  // namespace lumi::loop
