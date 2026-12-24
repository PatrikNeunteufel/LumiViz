/**
 ****************************************************************************************
 * @file   LoopOhneEngine.hpp
 * @brief  Loop-Tests: die Klaenge eines Ablaufs ohne Audio-Engine — Toene
 *         gerechnet, das Kit aus seinen WAV-Dateien im Repo
 *
 * @details
 * Wer einen Loop ohne Ton und ohne BASS rechnen will, braucht seine Klaenge:
 * die Toene der Instrumente rechnet das Programm selbst (`rendereTon`), die
 * Schlaege des Kits liest `liesWav` aus `asset/loop/kit`. Die mitgelieferten
 * Instrumente findet das Programm nur mit einer `QCoreApplication`. Welche
 * Loops mitgeliefert sind, sagt `mitgelieferteLoops` aus `asset/Asset.cmake`.
 ****************************************************************************************
 */

#pragma once

#include "loop/Noises.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"  // die Fenster des Mitschwingens (31e-2)
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"
#include "loop/ToneJob.hpp"  // rechenThreads (S259, GS19 a)
#include "loop/ToneCache.hpp"  // instrumentAbdruck (31e-2)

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

/// .../projects/apps/LumiViz/tests/common/TestSupport -> Wurzel des Repos
inline QDir repoRoot()
{
    QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) root.cdUp();
    return root;
}

/// Die mitgelieferten Loops, sortiert, als volle Pfade: was `asset/Asset.cmake` im Block
/// `lumi_asset(loop ...)` nennt — dieselbe Liste, nach der der Bau neben die Exe kopiert
/// (Entscheid Patrik S129, W1 a). Arbeitsdateien unter `asset/loop` (test.lvloop, DDdemo.lvloop,
/// ...) gehoeren nicht dazu. Leer = Block nicht gefunden; der Aufrufer prueft die Zahl.
inline QStringList bundledLoops()
{
    QFile file(repoRoot().filePath(QStringLiteral("asset/Asset.cmake")));
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QString text = QString::fromUtf8(file.readAll());

    // Woerter, Klammern und Zeichenketten; Kommentare (# bis Zeilenende) fallen weg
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

    // lumi_asset ( loop [NUR <Muster>...] [OHNE <Name>...] )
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
            if (parts[j] == QLatin1String("NUR")) target = &pattern;
            else if (parts[j] == QLatin1String("OHNE")) target = &without;
            else if (parts[j] == QLatin1String("NACH")) target = nullptr;
            else if (target != nullptr) *target << parts[j];
        }
    }
    if (!found) return {};

    const QDir range(repoRoot().filePath(QStringLiteral("asset/loop")));
    QStringList loops;
    if (pattern.isEmpty())  // ohne NUR: alles, mit allen Unterordnern
    {
        QDirIterator run(range.path(), {QStringLiteral("*.lvloop")}, QDir::Files, QDirIterator::Subdirectories);
        while (run.hasNext()) loops << run.next();
    }
    else  // je Muster EIN Ordner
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

/// GS19-1 a (Patrik S259): die ganzen Stuecke unter `modelled_instruments/full/` rechnen die Faelle, die jeden
/// mitgelieferten Loop durchrechnen (*Loop Werte*, LV1 a, Beleg L3b), nur mit
/// `LUMIVIZ_GANZE_STUECKE=1`. Gefahren werden sie nach einer Aenderung an einem Kern, den ein ganzes Stueck spielt —
/// Loop Werte und LV1 a, nur die betroffenen Stuecke, nur Release-clang — und vor einer Auslieferung; nicht im Lauf am
/// Ende einer Stufe (Patrik S304: der Aufwand stand in keinem Verhaeltnis zu den Funden).
inline bool computeWholePieces()
{
    return qEnvironmentVariableIntValue("LUMIVIZ_GANZE_STUECKE") == 1;
}

inline bool isWholePiece(const QString& filePath)
{
    return filePath.contains(QStringLiteral("modelled_instruments/full/"));
}

/// Die mitgelieferten Loops zum Durchrechnen: ohne die ganzen Stuecke, ausser mit dem Schalter. `ausgelassen` nimmt
/// die Namen der ausgelassenen auf — der Aufrufer meldet sie.
inline QStringList bundledLoopsToCompute(QStringList* omitted = nullptr)
{
    QStringList loops = bundledLoops();
    if (computeWholePieces()) return loops;
    for (const QString& filePath : loops)
        if (isWholePiece(filePath) && omitted) *omitted << QFileInfo(filePath).completeBaseName();
    loops.removeIf([](const QString& filePath) { return isWholePiece(filePath); });
    return loops;
}

/// Eine WAV-Datei mit 16 Bit lesen, Stereo (eine Mono-Datei auf beide Seiten).
/// Leer = nicht zu lesen.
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

/// Die WAV-Datei eines mitgelieferten Klangs im Repo: `kit:` unter
/// `asset/loop/kit`, `lib:` unter `asset/loop/samples` (S123). Leer = keiner.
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

/// Die Aufnahmen der Sample-Schichten eines Instruments merken, aus den WAV-Dateien
/// im Repo — ohne Engine (S123: Instrumente aus mitgelieferten Samples). Die Dateien
/// haben 44100 Hz; so werden sie gemerkt, das Programm rechnet von dort um.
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

/// Klaenge als Werte in die geteilte Form des Rechenkerns (Stufe 29b, TV4 a):
/// ein leerer wird `nullptr`.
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
/// S259 (GS19 a): gemerkte Klaenge ueber Faelle hinweg (nur auf Wunsch, `merken`), je Name und Rate, bis zur Grenze.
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

/// Die Klaenge eines Ablaufs ohne Audio-Engine: Toene gerechnet, das Kit und
/// die mitgelieferten Samples aus ihren WAV-Dateien. Was sich nicht findet,
/// bleibt `nullptr`. Am Tonspeicher vorbei.
///
/// Seit S259 (GS19 a): jeder Name einmal, die Toene mit `rendereTon` auf so vielen Threads wie die App
/// (`Tonauftrag::rechenThreads`) — dieselbe Rechnung je Ton, Bit fuer Bit wie nacheinander. Instrumente holen und Samples
/// merken bleibt auf dem rufenden Thread (nicht threadsicher). `merken` behaelt die Klaenge fuer spaetere Aufrufe im selben
/// Lauf (bis 8 GB) — nur, wo sich mitgelieferte Instrumente nicht aendern (`test_LoopWerte`: *Loop Werte* und LV1 a
/// rechnen dieselben Loops; ein ganzes Stueck kostet sonst je Fall Stunden).
inline lumi::loop::Sounds soundsWithoutEngine(const lumi::loop::Procedure& procedure, bool remember = false)
{
    using namespace lumi::loop;
    const qsizetype count = procedure.soundNames.size();
    Sounds result(static_cast<std::size_t>(count));
    struct Task
    {
        ToneSpec tone;
        std::shared_ptr<const Instrument> instrument;
        std::vector<qsizetype> slotList;  ///< alle Stellen dieses Namens
        std::shared_ptr<const Sound> sound;
        std::optional<SympatheticWindow> window;  ///< 31e-2: ein Fenster des Mitschwingens (nach den Toenen gerechnet)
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
        ToneSpec tone;  // seit Stufe 23b mit Saite und Ende
        SympatheticWindow window;
        const bool sympatheticResonance = parseSympatheticSound(name, window);
        if (sympatheticResonance) tone.instrument = window.instrument;
        if (sympatheticResonance || parseTone(name, tone))
        {
            // mitgeliefert, eigen (`user:`) oder eine Datei neben dem Loop — je Instrument einmal geholt
            auto inst = instruments.find(tone.instrument);
            if (inst == instruments.end())
            {
                Instrument found;
                const bool da = holeInstrument(tone.instrument, found);
                if (da) rememberSamplesWithoutEngine(found);
                inst = instruments.emplace(tone.instrument, da ? std::make_shared<const Instrument>(std::move(found)) : nullptr).first;
            }
            if (inst->second == nullptr) continue;  // bleibt nullptr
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
    // die Toene parallel; jeder Thread nimmt die naechste offene Aufgabe. 31e-2: danach die Fenster des Mitschwingens — sie
    // finden die Kraft der Toene im Tonspeicher (`legeKraftAb`)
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
                    const ForceFingerprintOnThread amThread(fingerprint);  // 31e-2: die Kraft des Tons unter diesem Abdruck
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
