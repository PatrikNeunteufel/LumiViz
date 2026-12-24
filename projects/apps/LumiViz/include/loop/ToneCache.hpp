/**
 * @file ToneCache.hpp
 * @brief Loop: one cache per tone for the whole program
 *        (docs/audio/Spielweisen_Konzept.md §4.5, stage 29b; decisions H1 a, H3 a,
 *        TV2 a, TV4 a)
 *
 * What has been computed or decoded once is kept here — the Loop panel, the composer and
 * all clips of the same loop share it, an edit computes only the new
 * tones. The cache is in memory and has a limit; when it is
 * reached, the least recently used tone is evicted. A program that still holds a
 * discarded tone keeps it until it releases it.
 *
 * The key is a fingerprint of the inputs (TV2 a): the tone name, the
 * rate and `instrumentFingerprint` — if an instrument changes, its
 * tones get new keys, the old ones drop out over time. Usable from every
 * thread.
 */
#pragma once

#include "loop/Instrument.hpp"
#include "loop/ComputeCore.hpp"

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace lumi::loop
{

/// The limit as long as nothing else is set (H3 a): 1 GB.
inline constexpr std::size_t kToneCacheDefaultBytes = std::size_t{1} << 30;

/// What the cache currently holds and what it has done so far.
struct ToneCacheStatus
{
    std::size_t tones = 0;        ///< Entries
    std::size_t bytes = 0;        ///< their samples together
    std::uint64_t matches = 0;    ///< `fetch` found the tone
    std::uint64_t stored = 0;     ///< `store` took in a new one
    std::uint64_t discarded = 0;  ///< evicted at the limit
};

class ToneCache
{
public:
    /// The tone for the key, nullptr = none. A found one counts as just used. FZ9 a (S259): also one that
    /// was evicted at the limit but is still held by a program or job — it does not go back into the cache (otherwise
    /// it would displace others) but is not computed a second time.
    [[nodiscard]] std::shared_ptr<const Sound> fetch(const QString& key);
    /// Take in a tone (an existing one with the same key is replaced), with the
    /// time it took to compute or decode. After that the limit applies.
    void store(const QString& key, std::shared_ptr<const Sound> sound, double computeTimeMs);
    /// The measured time of the tone (basis for F4 a); empty = never measured. FZ9 a (S259): the time stays when the tone
    /// is evicted at the limit — it is a measurement, not a cache; only `clear` forgets it.
    [[nodiscard]] std::optional<double> computeTimeMs(const QString& key) const;

    void setLimit(std::size_t bytes);
    [[nodiscard]] std::size_t limit() const;
    [[nodiscard]] ToneCacheStatus status() const;
    /// Forget everything, the counters too (for tests and after an import).
    void clear();

private:
    struct Entry
    {
        QString key;
        std::shared_ptr<const Sound> sound;
        std::size_t bytes = 0;
        double computeTimeMs = 0.0;
    };
    void enforceLimit();  ///< under the lock

    mutable std::mutex m_lock;
    std::list<Entry> m_recentOrder;  ///< at the front the most recently used one
    std::map<QString, std::list<Entry>::iterator> m_places;
    /// FZ9 a: per key the measured time — also for tones evicted at the limit
    std::map<QString, double> m_times;
    /// FZ9 a: per key the tone as long as someone holds it — also after it was evicted at the limit
    std::map<QString, std::weak_ptr<const Sound>> m_held;
    std::size_t m_limit = kToneCacheDefaultBytes;
    ToneCacheStatus m_status;
};

/// The one cache of the program.
[[nodiscard]] ToneCache& toneCache();

/// 31e-2: compute a tone once — if another thread is computing it right now under the same key, this waits for that
/// result instead of computing it a second time (a window of the sympathetic resonance needs the force of the tones
/// that the job computes at the same time). The result goes into the cache if `valid` is empty or says true (LS1 a: a
/// cancelled tone is not valid).
[[nodiscard]] std::shared_ptr<const Sound> computeOnce(const QString& key, const std::function<Sound()>& compute,
                                                        const std::function<bool()>& valid = {});

/// What can be set for the limit in the Settings (stage 29f, TS1 a): 0.25 to 64 GB.
inline constexpr int kToneCacheMinMb = 256;
inline constexpr int kToneCacheMaxMb = 64 * 1024;

/// The limit from the Settings (`loop/soundMemoryMB`) in MB, without an entry the default;
/// clamped to the settable range.
[[nodiscard]] int rememberedToneCacheLimitMb();
/// Remember the limit in the Settings (clamped) and pass it to the cache — a smaller one
/// applies immediately. The default itself is not entered.
void rememberToneCacheLimitMb(int mb);

/// The fingerprint of an instrument (TV2 a): a hash over the instrument as it
/// would be written to the file, per sample layer the place, size and modification time
/// of the file, and per shape layer the content of the drawing.
[[nodiscard]] QByteArray instrumentFingerprint(const Instrument& instrument);

/// The key of a computed tone (`inst:…`).
[[nodiscard]] QString toneKey(const QString& toneName, int rate, const QByteArray& fingerprint);

/// The key of a decoded sound (`kit:`, `lib:`, user sample, file):
/// name, rate, place, size and modification time of the file.
[[nodiscard]] QString soundKey(const QString& soundName, const QString& file, int rate);

}  // namespace lumi::loop
