/**
 * @file ToneJob.hpp
 * @brief Loop: load the sounds of a loop — in the background on several cores
 *        (docs/audio/Spielweisen_Konzept.md §4.5, stage 29c; decisions H1 a, TV3 a)
 *
 * A job gets sound names (`Loop::soundNames`, `Procedure::soundNames`) and
 * a rate and delivers one sound per name: from the tone cache, computed
 * (`renderTone`), decoded or — `frozen:<fingerprint>`, since stage 30f — read as a
 * frozen waveform from the folder `frozen`. Every name is loaded once, even if it
 * occurs several times. Decoding goes through a `Decoder` — a function,
 * not the whole engine (TV3 a); it must be callable from several threads at
 * once.
 *
 * Two ways with the same work: `computeHere` loads on the calling thread
 * (this is how `loadSounds` loads), `start` on a pool of threads (cores − 1);
 * then `doneCount`/`total` show the progress, `abort` stops, `done`
 * says whether everything is there. The report is in the order of the names, no matter
 * which thread found what first.
 *
 * Life cycle (Bootstrap_Integration.md §6.7): a job whose decoder
 * uses an engine is cancelled and destroyed before the engine shuts down;
 * the destructor cancels and waits for its threads.
 */
#pragma once

#include "loop/ComputeCore.hpp"
#include "loop/ToneState.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

namespace lumi::loop
{

/// Decode a file: completely, stereo, at `rate`, at most `maxSeconds`. Empty = not readable.
using Decoder = std::function<std::vector<float>(const QString& file, int rate, double maxSeconds)>;

class ToneJob
{
public:
    ToneJob(QStringList names, int rate, Decoder decoder);
    ~ToneJob();
    ToneJob(const ToneJob&) = delete;
    ToneJob& operator=(const ToneJob&) = delete;

    /// Only look (TV6 a): if every sound is already in the tone cache, the job is
    /// done afterwards without anything having been computed or decoded — true. Otherwise false; what was
    /// found is remembered, and `computeHere` or `start` load the rest. Fetches the
    /// instruments (their files) but decodes nothing.
    [[nodiscard]] bool fromCache();
    /// Load everything on the calling thread; afterwards the job is done.
    void computeHere();
    /// Load in the background, on `threads` threads (0 = cores − 1, at least one).
    void start(int threads = 0);
    /// LS2 a (S253): the order in which things are computed — per name (order of the names) a rank, smaller first: the
    /// first onset in frames at the rate of the job (a window of the sympathetic resonance moves within it by its
    /// forces). If a name occurs several times, its smallest rank applies; equal ranks
    /// stay in the order of the names. Before `start`; without a call the order of the names.
    void setSequence(const std::vector<double>& rankPerName);

    /// LS1-1 a (S253): what the job estimates while computing.
    struct Estimate
    {
        /// 0 … 1, weighted by the (estimated) compute time per sound, not by the number
        double share = 0.0;
        /// this many seconds until everything is done; empty = cannot be estimated yet
        std::optional<double> restS;
        /// per name (order of the names): done in this many seconds, 0 = done; empty = cannot be estimated
        std::vector<std::optional<double>> endS;
    };
    /// The estimate now. A sound that is computing right now and reports its share (`ToneState`) takes the elapsed time
    /// divided by the share; one without a report, and every one still waiting, takes as long as the finished sounds of its
    /// instrument on average (those fetched from the cache do not count) — without a finished one, as long as the
    /// longest running one of its instrument, otherwise it cannot be estimated. If one without a report has already
    /// been running longer than this mean, the estimate adds the elapsed time once more (S304). The waiting ones are
    /// distributed in order over the threads. Only a finished sound has the end 0.
    [[nodiscard]] Estimate estimate() const;
    /// Per name the sound, if it is already done (otherwise `nullptr`) — safe while computing.
    [[nodiscard]] Sounds soundsSoFar() const;

    /// Stop: no new name is started; a tone that is computed in pieces (`ToneState`) stops in the middle of the tone
    /// and is not valid. Does not wait.
    void abort();
    /// Wait until all threads are done or cancelled.
    void wait();

    [[nodiscard]] bool done() const { return m_doneCount.load() == total(); }
    /// No thread of the job is working any more (done or stopped after `abort`) —
    /// then the destructor does not block.
    [[nodiscard]] bool isResting() const { return m_running.load() == 0; }
    [[nodiscard]] bool cancelled() const { return m_cancel.load(); }
    [[nodiscard]] int doneCount() const { return m_doneCount.load(); }
    /// The distinct names — this much is to be done.
    [[nodiscard]] int total() const { return static_cast<int>(m_uniqueNames.size()); }

    /// One sound per name, in the order of the names; `nullptr` = cannot be loaded
    /// (or not there yet). Complete only after `wait` or `computeHere`.
    [[nodiscard]] Sounds sounds() const;
    /// What could not be loaded, in the order of the names, every line once.
    [[nodiscard]] QStringList report() const;

    /// The sum of the times the sounds took to compute or decode, as
    /// the tone cache remembered them (stage 30h, F4 a, FZ6 a) — every name once; what cannot
    /// be loaded does not count. Empty = one is not in the cache. Loads nothing.
    [[nodiscard]] std::optional<double> cachedComputeTimeMs();
    /// FZ9 a (S259): like `cachedComputeTimeMs`, but also while only a part has been measured.
    struct ComputeTime
    {
        double measuredMs = 0.0;  ///< the sum of the measured ones
        int measuredCount = 0;         ///< this many names with a time
        int open = 0;            ///< this many names to load without a time
    };
    [[nodiscard]] ComputeTime computeTimeSoFar();

    /// This many threads compute in a job when `start` chooses the number: cores − 1, at least one — cores, not
    /// logical processors (LS3-1 a, S253); if their number cannot be determined, the logical ones.
    [[nodiscard]] static int computeThreads();

private:
    struct Shared;  ///< fetched once per instrument, under a lock
    struct Fetched;
    /// Per single name what happens during computation (LS1-1 a) — the thread writes, `estimate` reads.
    struct Run
    {
        std::atomic<int> phase{0};          ///< 0 waits, 1 computes, 2 done (then `m_result` applies)
        std::atomic<bool> computed{false}; ///< actually computed or decoded, not from the cache
        std::atomic<double> startS{0.0};   ///< since `m_start`
        std::atomic<double> durationS{0.0};
        ToneState status;
        QString kind;                        ///< the instrument of a tone; empty for a file
    };
    [[nodiscard]] double sinceStartS() const;
    void work();
    /// true = the sound was computed or decoded (not fetched from the cache)
    bool load(std::size_t single);
    /// Fetch the sound from the cache without computing; the key for `load`.
    /// `fetched` = the instrument of a tone (nullptr for a file).
    bool fromCache(std::size_t single, QString& key, Fetched*& fetched);

    QStringList m_names;
    int m_rate = 0;
    Decoder m_decoder;
    std::vector<QString> m_uniqueNames;           ///< every name once
    std::vector<std::size_t> m_slot;         ///< per name: its index in `m_uniqueNames`
    std::vector<std::shared_ptr<const Sound>> m_result;  ///< per single name
    std::vector<QStringList> m_reportLines;        ///< per single name its report
    std::unique_ptr<Shared> m_shared;
    std::unique_ptr<Run[]> m_runs;            ///< per single name
    std::vector<std::size_t> m_sequence;         ///< the indices in `m_uniqueNames` in the order of computation
    std::chrono::steady_clock::time_point m_start = std::chrono::steady_clock::now();
    std::atomic<std::size_t> m_next{0};
    std::atomic<int> m_doneCount{0};
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_running{0};            ///< Threads that are still working
    std::vector<std::thread> m_threads;
};

}  // namespace lumi::loop
