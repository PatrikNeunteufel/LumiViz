/**
 * @file Kit.cpp
 * @brief Loop: die Klaenge einer Spur finden und laden (Stufe 5)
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

constexpr int kPrefixLength = 4;  // "kit:" und "lib:"

/// `asset/loop/<unter>` — neben der Exe oder im Projektordner
/// (core/Mitgeliefert.hpp, S114).
QString searchBelowLoop(const QString& below)
{
    const QString loop = lumi::core::bundled::folder(QStringLiteral("loop"));
    return loop.isEmpty() ? QString() : loop + QLatin1Char('/') + below;
}

/// Die WAV-Dateien eines mitgelieferten Ordners als `<vorsatz><Name>`, nach Namen sortiert.
QStringList soundsIn(const QString& folder, const QString& prefix)
{
    if (folder.isEmpty()) return {};
    QStringList sounds;
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        const QString sound = prefix + QFileInfo(file).completeBaseName();
        if (!soundFile(sound).isEmpty()) sounds << sound;  // nur Namen, die `klangDatei` auch annimmt
    }
    return sounds;
}

}  // namespace

QString kitFolder()
{
    // einmal aufgeloest und gemerkt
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
    if (isTone(sound) || isSympatheticSound(sound)) return {};  // ein gerechneter Ton hat keine Datei (31e-2: ein Fenster ebenso)
    if (isNoiseSound(sound))
    {
        // S303 (GR2 a): die Geraeusche der Mechanik liegen in einem Unterordner — sie stehen in keiner Auswahl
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
    // seit Stufe 29c dieselbe Arbeit wie im Hintergrund, hier auf dem rufenden Thread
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
