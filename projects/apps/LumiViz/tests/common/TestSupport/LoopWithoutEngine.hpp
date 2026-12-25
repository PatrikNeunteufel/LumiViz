/**
 ****************************************************************************************
 * @file   LoopWithoutEngine.hpp
 * @brief  Loop tests: the sounds of a procedure without an audio engine — tones
 *         computed, the kit from its WAV files in the repo
 *
 * @details
 * Computing a loop without audio output and without BASS still needs its sounds:
 * the program itself computes the tones of the instruments (`renderTone`),
 * `readWav` reads the strikes of the kit from `asset/loop/kit`. The program finds the bundled
 * instruments only with a `QCoreApplication`. `bundledLoops` tells from
 * `asset/Asset.cmake` which loops are bundled.
 ****************************************************************************************
 */

#pragma once

#include "loop/Noises.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"  // the windows of the sympathetic resonance (31e-2)
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"
#include "loop/ToneJob.hpp"  // computeThreads (S259, GS19 a)
#include "loop/ToneCache.hpp"  // instrumentFingerprint (31e-2)

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace looptest
{

/// .../projects/apps/LumiViz/tests/common/TestSupport -> root of the repo
inline QDir repoRoot()
{
    QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) root.cdUp();
    return root;
}

/// The bundled loops, sorted, as full paths: what `asset/Asset.cmake` names in the block
/// `lumi_asset(loop ...)` — the same list the build uses to copy them next to the exe
/// (decision Patrik S129, W1 a). Working files under `asset/loop` (test.lvloop, DDdemo.lvloop,
/// ...) are not part of it. Empty = block not found; the caller checks the count.
inline QStringList bundledLoops()
{
    QFile file(repoRoot().filePath(QStringLiteral("asset/Asset.cmake")));
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QString text = QString::fromUtf8(file.readAll());

    // Words, parentheses and strings; comments (# to end of line) are dropped
    QStringList parts;
    for (qsizetype i = 0; i < text.size();)
    {
        const QChar z = text[i];
        if (z == QLatin1Char('#'))
        {
            while (i < text.size() && text[i] != QLatin1Char('\n')) ++i;
        }
        else if (z == QLatin1Char('"'))
        {
            const qsizetype end = text.indexOf(QLatin1Char('"'), i + 1);
            if (end < 0) return {};
            parts << text.mid(i + 1, end - i - 1);
            i = end + 1;
        }
        else if (z == QLatin1Char('(') || z == QLatin1Char(')'))
        {
            parts << QString(z);
            ++i;
        }
        else if (z.isSpace())
        {
            ++i;
        }
        else
        {
            const qsizetype start = i;
            while (i < text.size() && !text[i].isSpace() && text[i] != QLatin1Char('(') && text[i] != QLatin1Char(')') &&
                   text[i] != QLatin1Char('"') && text[i] != QLatin1Char('#'))
                ++i;
            parts << text.mid(start, i - start);
        }
    }

    // lumi_asset ( loop [ONLY <pattern>...] [WITHOUT <name>...] )
    QStringList pattern;
    QStringList without;
    bool found = false;
    for (qsizetype i = 0; i + 2 < parts.size() && !found; ++i)
    {
        if (parts[i] != QLatin1String("lumi_asset") || parts[i + 1] != QLatin1String("(") || parts[i + 2] != QLatin1String("loop"))
            continue;
        found = true;
        QStringList* target = nullptr;
        for (qsizetype j = i + 3; j < parts.size() && parts[j] != QLatin1String(")"); ++j)
        {
            if (parts[j] == QLatin1String("ONLY")) target = &pattern;
            else if (parts[j] == QLatin1String("WITHOUT")) target = &without;
            else if (parts[j] == QLatin1String("TO")) target = nullptr;
            else if (target != nullptr) *target << parts[j];
        }
    }
    if (!found) return {};

    const QDir range(repoRoot().filePath(QStringLiteral("asset/loop")));
    QStringList loops;
    if (pattern.isEmpty())  // without ONLY: everything, with all subfolders
    {
        QDirIterator run(range.path(), {QStringLiteral("*.lvloop")}, QDir::Files, QDirIterator::Subdirectories);
        while (run.hasNext()) loops << run.next();
    }
    else  // ONE folder per pattern
    {
        for (const QString& single : pattern)
        {
            if (!single.endsWith(QLatin1String(".lvloop"))) continue;
            const qsizetype cut = single.lastIndexOf(QLatin1Char('/'));
            const QDir folder(cut < 0 ? range.path() : range.filePath(single.left(cut)));
            for (const QString& name : folder.entryList({single.mid(cut + 1)}, QDir::Files)) loops << folder.filePath(name);
        }
    }
    loops.removeIf([&](const QString& filePath) { return without.contains(QFileInfo(filePath).fileName()); });
    loops.removeDuplicates();
    loops.sort();
    return loops;
}

/// GS19-1 a (Patrik S259): the cases that compute every bundled loop in full (*Loop values*, LV1 a, evidence L3b)
/// compute the whole pieces under `modelled_instruments/full/` only with
/// `LUMIVIZ_WHOLE_PIECES=1`. They are run after a change to a core that a whole piece plays —
/// Loop values and LV1 a, only the affected pieces, only Release-clang — and before a release; not in the run at the
/// end of a stage (Patrik S304: the effort was out of all proportion to what it found).
inline bool computeWholePieces()
{
    return qEnvironmentVariableIntValue("LUMIVIZ_WHOLE_PIECES") == 1;
}

inline bool isWholePiece(const QString& filePath)
{
    return filePath.contains(QStringLiteral("modelled_instruments/full/"));
}

/// The bundled loops to compute in full: without the whole pieces, unless the switch is set. `omitted` receives
/// the names of the omitted ones — the caller reports them.
inline QStringList bundledLoopsToCompute(QStringList* omitted = nullptr)
{
    QStringList loops = bundledLoops();
    if (computeWholePieces()) return loops;
    for (const QString& filePath : loops)
        if (isWholePiece(filePath) && omitted) *omitted << QFileInfo(filePath).completeBaseName();
    loops.removeIf([](const QString& filePath) { return isWholePiece(filePath); });
    return loops;
}

/// Reads a 16-bit WAV file, stereo (a mono file onto both sides).
/// Empty = not readable.
inline lumi::loop::Sound readWav(const QString& filePath)
{
    lumi::loop::Sound sound;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return sound;
    const QByteArray raw = file.readAll();
    if (raw.size() < 44 || !raw.startsWith("RIFF")) return sound;
    int channels = 1;
    qsizetype position = 12;
    while (position + 8 <= raw.size())
    {
        const QByteArray id = raw.mid(position, 4);
        std::uint32_t size = 0;
        std::memcpy(&size, raw.constData() + position + 4, 4);
        const char* content = raw.constData() + position + 8;
        if (id == "fmt ")
        {
            std::uint16_t k = 1;
            std::memcpy(&k, content + 2, 2);
            channels = k;
        }
        else if (id == "data")
        {
            const auto values = static_cast<qsizetype>(size) / 2;
            for (qsizetype i = 0; i + channels <= values; i += channels)
            {
                std::int16_t left = 0;
                std::int16_t right = 0;
                std::memcpy(&left, content + 2 * i, 2);
                std::memcpy(&right, content + 2 * (i + channels - 1), 2);
                sound.data.push_back(static_cast<float>(left) / 32768.0f);
                sound.data.push_back(static_cast<float>(right) / 32768.0f);
            }
            break;
        }
        position += 8 + static_cast<qsizetype>(size) + (size % 2);
    }
    return sound;
}

/// The WAV file of a bundled sound in the repo: `kit:` under
/// `asset/loop/kit`, `lib:` under `asset/loop/samples` (S123). Empty = none.
inline QString bundledWav(const QString& sound)
{
    using namespace lumi::loop;
    if (isKitSound(sound)) return repoRoot().filePath(QStringLiteral("asset/loop/kit/") + sound.mid(4) + QStringLiteral(".wav"));
    if (isNoiseSound(sound))
        return repoRoot().filePath(QStringLiteral("asset/loop/samples/noises/") + noiseName(sound) + QStringLiteral(".wav"));
    if (isLibrarySound(sound))
        return repoRoot().filePath(QStringLiteral("asset/loop/samples/") + sound.mid(4) + QStringLiteral(".wav"));
    return {};
}

/// Remembers the recordings of the sample layers of an instrument, from the WAV files
/// in the repo — without an engine (S123: instruments made of bundled samples). The files
/// have 44100 Hz; they are remembered that way, the program converts from there.
inline void rememberSamplesWithoutEngine(const lumi::loop::Instrument& instrument)
{
    using namespace lumi::loop;
    for (const Layer& layer : instrument.layers)
    {
        if (layer.oscillation != Oscillation::Sample || layer.sample.isEmpty()) continue;
        if (sampleData(layer.sample) != nullptr) continue;
        const QString wav = bundledWav(layer.sample);
        Sound sound = readWav(wav.isEmpty() ? sampleFile(layer.sample) : wav);
        if (!sound.data.empty()) rememberSampleData(layer.sample, 44100, std::move(sound.data));
    }
}

/// Sounds as values into the shared form of the compute core (stage 29b, TV4 a):
/// an empty one becomes `nullptr`.
inline lumi::loop::Sounds shared(std::vector<lumi::loop::Sound> values)
{
    lumi::loop::Sounds sounds;
    sounds.reserve(values.size());
    for (lumi::loop::Sound& sound : values)
        sounds.push_back(sound.data.empty() ? nullptr : std::make_shared<const lumi::loop::Sound>(std::move(sound)));
    return sounds;
}

namespace detail
{
/// S259 (GS19 a): sounds remembered across cases (only on request, `remember`), per name and rate, up to the limit.
struct SoundMemo
{
    std::mutex lock;
    std::map<std::pair<QString, int>, std::shared_ptr<const lumi::loop::Sound>> sounds;
    std::size_t bytes = 0;
};
inline SoundMemo& soundMemo()
{
    static SoundMemo memo;
    return memo;
}
inline constexpr std::size_t kSoundMemoLimit = std::size_t{8} << 30;
}  // namespace detail

/// The sounds of a procedure without an audio engine: tones computed, the kit and
/// the bundled samples from their WAV files. What is not found
/// stays `nullptr`. Bypasses the tone cache.
///
/// Since S259 (GS19 a): every name once, the tones with `renderTone` on as many threads as the app
/// (`ToneJob::computeThreads`) — the same calculation per tone, bit for bit as one after the other. Fetching
/// instruments and remembering samples stays on the calling thread (not thread-safe). `remember` keeps the sounds for
/// later calls in the same run (up to 8 GB) — only where bundled instruments do not change (`test_LoopValues`: *Loop
/// values* and LV1 a compute the same loops; otherwise a whole piece costs hours per case).
inline lumi::loop::Sounds soundsWithoutEngine(const lumi::loop::Procedure& procedure, bool remember = false)
{
    using namespace lumi::loop;
    const qsizetype count = procedure.soundNames.size();
    Sounds result(static_cast<std::size_t>(count));
    struct Task
    {
        ToneSpec tone;
        std::shared_ptr<const Instrument> instrument;
        std::vector<qsizetype> slotList;  ///< all positions of this name
        std::shared_ptr<const Sound> sound;
        std::optional<SympatheticWindow> window;  ///< 31e-2: a window of the sympathetic resonance (computed after the
                                                  ///< tones)
    };
    std::vector<Task> tasks;
    std::map<QString, std::size_t> taskOf;
    std::map<QString, std::shared_ptr<const Instrument>> instruments;
    detail::SoundMemo& memo = detail::soundMemo();
    for (qsizetype i = 0; i < count; ++i)
    {
        const QString& name = procedure.soundNames[i];
        if (remember)
        {
            const std::lock_guard<std::mutex> lock(memo.lock);
            if (const auto place = memo.sounds.find({name, procedure.rate}); place != memo.sounds.end())
            {
                result[static_cast<std::size_t>(i)] = place->second;
                continue;
            }
        }
        if (const auto place = taskOf.find(name); place != taskOf.end())
        {
            tasks[place->second].slotList.push_back(i);
            continue;
        }
        ToneSpec tone;  // since stage 23b with string and end
        SympatheticWindow window;
        const bool sympatheticResonance = parseSympatheticSound(name, window);
        if (sympatheticResonance) tone.instrument = window.instrument;
        if (sympatheticResonance || parseTone(name, tone))
        {
            // bundled, own (`user:`) or a file next to the loop — fetched once per instrument
            auto inst = instruments.find(tone.instrument);
            if (inst == instruments.end())
            {
                Instrument found;
                const bool present = fetchInstrument(tone.instrument, found);
                if (present) rememberSamplesWithoutEngine(found);
                inst = instruments.emplace(tone.instrument, present ? std::make_shared<const Instrument>(std::move(found)) : nullptr).first;
            }
            if (inst->second == nullptr) continue;  // stays nullptr
            taskOf.emplace(name, tasks.size());
            tasks.push_back({tone, inst->second, {i}, nullptr, sympatheticResonance ? std::optional(window) : std::nullopt});
        }
        else if (isBundledSound(name) || isNoiseSound(name))
        {
            Sound sound = readWav(bundledWav(name));
            taskOf.emplace(name, tasks.size());
            tasks.push_back({{}, nullptr, {i}, sound.data.empty() ? nullptr : std::make_shared<const Sound>(std::move(sound))});
        }
    }
    // the tones in parallel; each thread takes the next open task. 31e-2: then the windows of the sympathetic resonance
    // — they find the force of the tones in the tone cache (`storeForce`)
    for (const bool windowRound : {false, true})
    {
        std::atomic<std::size_t> next{0};
        std::mutex fingerprintLock;
        std::map<const Instrument*, QByteArray> fingerprints;
        const auto work = [&] {
            for (std::size_t a = next++; a < tasks.size(); a = next++)
            {
                Task& task = tasks[a];
                if (task.instrument == nullptr || task.window.has_value() != windowRound) continue;
                Sound sound;
                QByteArray fingerprint;
                {
                    const std::lock_guard<std::mutex> lock(fingerprintLock);
                    auto place = fingerprints.find(task.instrument.get());
                    if (place == fingerprints.end()) place = fingerprints.emplace(task.instrument.get(), instrumentFingerprint(*task.instrument)).first;
                    fingerprint = place->second;
                }
                if (task.window)
                    sound = renderSympatheticResonance(*task.instrument, fingerprint, *task.window, procedure.rate);
                else
                {
                    const ForceFingerprintOnThread onThread(fingerprint);  // 31e-2: the force of the tone under this
                                                                           // fingerprint
                    sound = renderTone(*task.instrument, task.tone, procedure.rate);
                }
                if (!sound.data.empty()) task.sound = std::make_shared<const Sound>(std::move(sound));
            }
        };
        const int threads = std::max(1, std::min<int>(ToneJob::computeThreads(), static_cast<int>(tasks.size())));
        std::vector<std::thread> pool;
        for (int t = 1; t < threads; ++t) pool.emplace_back(work);
        work();
        for (std::thread& t : pool) t.join();
    }
    for (const Task& task : tasks)
    {
        for (const qsizetype slot : task.slotList) result[static_cast<std::size_t>(slot)] = task.sound;
        if (!remember || task.sound == nullptr) continue;
        const std::lock_guard<std::mutex> lock(memo.lock);
        const std::size_t size = task.sound->data.size() * sizeof(float);
        if (memo.bytes + size > detail::kSoundMemoLimit) continue;
        memo.sounds.emplace(std::make_pair(procedure.soundNames[task.slotList.front()], procedure.rate), task.sound);
        memo.bytes += size;
    }
    return result;
}

}  // namespace looptest
