/**
 * @file ClipLoudness.cpp
 * @brief Composer: measure the loudness of an audio clip, remember songs (§9g, G5-3 a)
 */

#include "composer/ClipLoudness.hpp"

#include "audio/IAudioEngine.hpp"
#include "loop/Freeze.hpp"      // frozenOf, frozenMissing (stage 30f)
#include "loop/Instrument.hpp"  // instrumentInfo (stage 23b)
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/OpenLoops.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <vector>

namespace lumi::composer
{

// =============================================================================
// Measuring
// =============================================================================

std::optional<audio::Loudness> measureSong(IAudioEngine& engine, const QString& file, std::int64_t onsetMs,
                                  std::int64_t durationMs, int rate, const MeasurementProgress& progress)
{
    if (rate <= 0) return std::nullopt;
    audio::LoudnessMeasurement measurement(rate);
    const double total = durationMs > 0 ? static_cast<double>(durationMs) * rate / 1000.0 : 0.0;
    double soFar = 0.0;
    const bool done = engine.decodeStereoChunks(
        file, rate, std::max<std::int64_t>(0, onsetMs), std::max<std::int64_t>(0, durationMs),
        [&](const float* stereo, std::size_t frames) {
            measurement.feed(stereo, frames);
            soFar += static_cast<double>(frames);
            return !progress || progress(total > 0.0 ? std::min(1.0, soFar / total) : 0.0);
        });
    if (!done) return std::nullopt;
    return measurement.result();
}

std::shared_ptr<const loop::Program> prepareLoop(const QString& file, IAudioEngine& engine, int rate)
{
    if (rate <= 0) return nullptr;
    // like the audio routing: what the loop panel has open, even unsaved
    loop::Loop loaded;
    if (!loop::getOpenLoop(file, loaded) && !loop::loadLoop(file, loaded)) return nullptr;
    loaded.sanitize();
    // the strings of the instruments (stage 23b): the same info for names and program
    const loop::InstrumentLookup strings = loop::instrumentInfo();
    // frozen clips (stage 30f) as in the audio routing; if a waveform could not be
    // loaded, `frozenOf` no longer names its clip afterwards — once more, it plays live
    loop::Frozen frozen = loop::frozenOf(loaded, rate, strings);
    QStringList names = loaded.soundNames(strings, frozen);
    loop::Sounds loadedSounds = loop::loadSounds(names, engine, rate);
    if (loop::frozenMissing(names, loadedSounds))
    {
        frozen = loop::frozenOf(loaded, rate, strings);
        names = loaded.soundNames(strings, frozen);
        loadedSounds = loop::loadSounds(names, engine, rate);
    }
    auto sounds = std::make_shared<const loop::Sounds>(std::move(loadedSounds));
    auto program = loop::buildProgram(loaded, rate, std::move(sounds), strings, frozen);
    if (program == nullptr || program->procedure.passFrames <= 0) return nullptr;
    return program;
}

std::optional<audio::Loudness> measureLoop(const std::shared_ptr<const loop::Program>& program, int rate,
                                  const MeasurementProgress& progress)
{
    if (program == nullptr || rate <= 0 || program->procedure.passFrames <= 0) return std::nullopt;
    // a sound generator of its own; `prepareLoop` built the program specially —
    // it shares its effect memory with no playback
    loop::SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(0);

    const std::int64_t pass = program->procedure.passFrames;
    constexpr int kBlock = 1024;
    std::vector<float> block(2 * kBlock);
    audio::LoudnessMeasurement measurement(rate);
    for (std::int64_t position = 0; position < 2 * pass; position += kBlock)
    {
        const int frames = static_cast<int>(std::min<std::int64_t>(kBlock, 2 * pass - position));
        generator.render(block.data(), frames);
        // the first pass only sounds as a lead-in (L3b a); measuring starts with the second
        const std::int64_t fromHere = std::max<std::int64_t>(0, pass - position);
        if (fromHere < frames)
            measurement.feed(block.data() + 2 * fromHere, static_cast<std::size_t>(frames - fromHere));
        if (progress && !progress(static_cast<double>(position + frames) / static_cast<double>(2 * pass)))
            return std::nullopt;
    }
    return measurement.result();
}

// =============================================================================
// Remembered songs
// =============================================================================

namespace
{
QString& fileForTests()
{
    static QString file;
    return file;
}

constexpr int kVersion = 1;
}  // namespace

QString SongLoudnesses::defaultFile()
{
    if (!fileForTests().isEmpty()) return fileForTests();
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (folder.isEmpty()) return {};
    return QDir(folder).filePath(QStringLiteral("composer_loudness.json"));
}

void SongLoudnesses::setFileForTests(const QString& file)
{
    fileForTests() = file;
}

SongLoudnesses::SongLoudnesses() : SongLoudnesses(defaultFile()) {}

SongLoudnesses::SongLoudnesses(QString file) : m_file(std::move(file))
{
    QFile f(m_file);
    if (m_file.isEmpty() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    if (root.value(QStringLiteral("version")).toInt() != kVersion) return;  // a foreign version: measure again
    for (const QJsonValue& v : root.value(QStringLiteral("songs")).toArray())
    {
        const QJsonObject o = v.toObject();
        audio::Loudness l;
        l.lufs = o.value(QStringLiteral("lufs")).toDouble(audio::kLufsSilence);
        l.peakDb = o.value(QStringLiteral("peak")).toDouble(audio::kLufsSilence);
        l.silence = o.value(QStringLiteral("silent")).toBool(true);
        m_values[o.value(QStringLiteral("key")).toString()] = l;
    }
}

QString SongLoudnesses::key(const QString& song, std::int64_t onsetMs, std::int64_t durationMs, int rate)
{
    const QFileInfo info(song);
    if (!info.exists()) return {};
    // size and modification time: a replaced file is measured again
    return QStringLiteral("%1|%2|%3|%4|%5|%6")
        .arg(QDir::cleanPath(info.absoluteFilePath()))
        .arg(info.size())
        .arg(info.lastModified().toMSecsSinceEpoch())
        .arg(onsetMs)
        .arg(durationMs)
        .arg(rate);
}

std::optional<audio::Loudness> SongLoudnesses::fetch(const QString& song, std::int64_t onsetMs, std::int64_t durationMs,
                                             int rate) const
{
    const QString s = key(song, onsetMs, durationMs, rate);
    if (s.isEmpty()) return std::nullopt;
    const auto present = m_values.find(s);
    if (present == m_values.end()) return std::nullopt;
    return present->second;
}

void SongLoudnesses::remember(const QString& song, std::int64_t onsetMs, std::int64_t durationMs, int rate,
                           const audio::Loudness& value)
{
    const QString s = key(song, onsetMs, durationMs, rate);
    if (s.isEmpty()) return;
    m_values[s] = value;
    m_changed = true;
}

void SongLoudnesses::forget(const QString& song)
{
    const QString start = QDir::cleanPath(QFileInfo(song).absoluteFilePath()) + QLatin1Char('|');
    for (auto it = m_values.begin(); it != m_values.end();)
    {
        if (it->first.startsWith(start))
        {
            it = m_values.erase(it);
            m_changed = true;
        }
        else
            ++it;
    }
}

bool SongLoudnesses::write()
{
    if (!m_changed) return true;
    if (m_file.isEmpty()) return false;
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QJsonArray songs;
    for (const auto& [s, l] : m_values)
    {
        QJsonObject o;
        o.insert(QStringLiteral("key"), s);
        o.insert(QStringLiteral("lufs"), l.lufs);
        o.insert(QStringLiteral("peak"), l.peakDb);
        o.insert(QStringLiteral("silent"), l.silence);
        songs.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), QStringLiteral("LumiViz composer loudness cache"));
    root.insert(QStringLiteral("version"), kVersion);
    root.insert(QStringLiteral("songs"), songs);
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit()) return false;
    m_changed = false;
    return true;
}

}  // namespace lumi::composer
