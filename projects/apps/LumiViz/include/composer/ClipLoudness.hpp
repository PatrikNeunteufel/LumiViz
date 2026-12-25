/**
 * @file ClipLoudness.hpp
 * @brief Composer: measure the loudness of an audio clip and remember measured
 *        songs (Composer_Konzept §9g, decisions Patrik L3b a, G5-3 a)
 *
 * What is measured is what the clip plays, without the level curve (L3b a): for a
 * song the excerpt from `onsetMs`, decoded piece by piece; for a loop one pass,
 * after one has been precomputed and discarded (so that echo and reverb of the
 * previous one ring along). The measuring itself may run in a thread of its own;
 * preparing a loop may not (it loads sounds through the engine and reads what the
 * loop panel has open).
 */
#pragma once

#include "AudioCore/Loudness.hpp"

#include <QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>

class IAudioEngine;

namespace lumi::loop
{
struct Program;
}

namespace lumi::composer
{

/// Reports the progress of a measurement, 0…1; false = cancel.
using MeasurementProgress = std::function<bool(double share)>;

/// Measure a song: `durationMs` from `onsetMs` (0 = to the end), at `rate`.
/// nullopt = not readable or cancelled. May run in a thread of its own.
[[nodiscard]] std::optional<audio::Loudness> measureSong(IAudioEngine& engine, const QString& file, std::int64_t onsetMs,
                                                std::int64_t durationMs, int rate, const MeasurementProgress& progress);

/// Prepare a loop for measuring: the version the loop panel has open, otherwise
/// the file; with its sounds at `rate`. nullptr = not a loop or nothing to
/// play. **Only in the user interface thread.**
[[nodiscard]] std::shared_ptr<const loop::Program> prepareLoop(const QString& file, IAudioEngine& engine,
                                                                   int rate);

/// Measure a prepared loop: two passes, the second is measured. Without the
/// engine; may run in a thread of its own. A program from `prepareLoop`
/// measures **once** — the memory of its effects belongs to this measurement;
/// prepare again for a new measurement.
[[nodiscard]] std::optional<audio::Loudness> measureLoop(const std::shared_ptr<const loop::Program>& program, int rate,
                                                const MeasurementProgress& progress);

/// Measured songs, remembered in a file (G5-3 a) — also across a restart.
/// An entry is valid as long as size and modification time of the file are
/// the same; loops are never remembered. Only in the user interface thread.
class SongLoudnesses
{
public:
    /// The file in the user's cache folder.
    [[nodiscard]] static QString defaultFile();
    /// A different file for tests; empty = back to the default.
    static void setFileForTests(const QString& file);

    SongLoudnesses();
    explicit SongLoudnesses(QString file);

    [[nodiscard]] std::optional<audio::Loudness> fetch(const QString& song, std::int64_t onsetMs, std::int64_t durationMs,
                                               int rate) const;
    void remember(const QString& song, std::int64_t onsetMs, std::int64_t durationMs, int rate, const audio::Loudness& value);
    /// Forget the entries for this song (Measure again).
    void forget(const QString& song);
    /// Write if something has changed. false = cannot be written.
    bool write();
    [[nodiscard]] int count() const { return static_cast<int>(m_values.size()); }

private:
    [[nodiscard]] static QString key(const QString& song, std::int64_t onsetMs, std::int64_t durationMs,
                                            int rate);
    QString m_file;
    std::map<QString, audio::Loudness> m_values;
    bool m_changed = false;
};

}  // namespace lumi::composer
