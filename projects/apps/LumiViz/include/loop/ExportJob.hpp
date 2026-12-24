/**
 * @file ExportJob.hpp
 * @brief Loop: *Export audio…* without the interface — load tones, compute, write
 *        (docs/audio/Spielweisen_Konzept.md §4.4, stage 30c; decisions WX1 a to WX9 a)
 *
 * A job runs on a thread of its own, in three steps: the tones through
 * a `ToneJob` (from the tone cache or computed, on several CPU cores),
 * the waveform (`loop/Wellenform`), the file (`audio::writeWav`). Whoever holds
 * it polls `status` (for example on each tick of a timer) and can cancel it; afterwards
 * the `result` is available.
 *
 * Life cycle (Bootstrap_Integration.md §6.7): the decoder uses the engine —
 * the destructor cancels and waits for the thread; so a job ends before
 * the engine if its holder does.
 */
#pragma once

#include "audio/WavFile.hpp"
#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"
#include "loop/Waveform.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace lumi::loop
{

/// What is exported.
enum class ExportKind
{
    Clip,        ///< a clip in the Loop panel (F3 a)
    Loop,        ///< the whole loop in the Loop panel (WX7 a)
    Excerpt,  ///< a loop clip of the Composer (WX3 a)
};

struct ExportRequest
{
    ExportKind kind = ExportKind::Clip;
    Loop loop;                            ///< sanitized
    ClipPlace clip;                         ///< `Clip` only
    LoopEnd end = LoopEnd::Seamless;    ///< `Loop` only
    int passes = 1;                  ///< `Loop` only
    double offsetMs = 0.0;               ///< `Excerpt` only: the position in the loop where the clip starts
    double lengthMs = 0.0;                ///< `Excerpt` only: the length of the clip
    QString file;
    audio::WavDepth depth = audio::WavDepth::Float32;
    int rate = 44100;
};

enum class ExportPhase
{
    Tones,      ///< the tones are being loaded
    Computing,    ///< the waveform is being rendered
    Writing,  ///< the file
    Done,
    Cancelled,
    Error,
};

struct ExportStatus
{
    ExportPhase phase = ExportPhase::Tones;
    int tonesDone = 0;
    int tonesTotal = 0;
    double share = 0.0;  ///< while computing: 0 … 1
};

struct ExportResult
{
    QString errorText;                      ///< empty = written
    std::int64_t frames = 0;             ///< in the file
    std::int64_t clipFrames = 0;         ///< of which clip or passes, the rest is tail
    bool tailTruncated = false;
    int rate = 0;
    audio::WavResult wav;
    qint64 bytes = 0;                    ///< the size of the file
    QStringList report;                 ///< sounds that could not be loaded
};

class ExportJob
{
public:
    /// Starts immediately, on a thread of its own.
    ExportJob(ExportRequest request, Decoder decoder);
    ~ExportJob();
    ExportJob(const ExportJob&) = delete;
    ExportJob& operator=(const ExportJob&) = delete;

    /// Stop; does not wait. The job then ends with `Cancelled`, without a file.
    void abort();
    /// Wait until the thread is done (for tests).
    void wait();

    [[nodiscard]] ExportStatus status() const;
    /// Finished, cancelled or failed?
    [[nodiscard]] bool finished() const;
    /// Only once `finished`.
    [[nodiscard]] std::optional<ExportResult> result() const;

private:
    void work();
    void endWith(ExportPhase phase, ExportResult result);

    ExportRequest m_request;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_phase{static_cast<int>(ExportPhase::Tones)};
    std::atomic<int> m_tonesDone{0};
    std::atomic<int> m_tonesTotal{0};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;           ///< for the result and the tone job
    std::optional<ExportResult> m_result;
    ToneJob* m_tones = nullptr;         ///< while it is loading (under the lock)
    std::thread m_thread;
};

/// The suggested file name: `<Loop>_<Basis>_bar<N>.wav` for a clip,
/// `<Loop>.wav` for the whole loop, `<Loop>_<m-ss>.wav` for a loop clip of the
/// Composer (the position in the loop). Characters not allowed in file names become `_`.
[[nodiscard]] QString exportName(const QString& loopName, const ExportRequest& request);

/// The kind as text in the window and in the feedback message: "32-bit float", "24-bit", "16-bit".
[[nodiscard]] QString depthText(audio::WavDepth depth);

}  // namespace lumi::loop
