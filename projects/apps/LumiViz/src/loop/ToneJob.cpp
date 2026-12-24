/**
 * @file Tonauftrag.cpp
 * @brief Loop: die Klaenge eines Loops laden — im Hintergrund auf mehreren Kernen (Stufe 29c)
 */

#include "loop/ToneJob.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/Sample.hpp"
#include "loop/PitchCache.hpp"
#include "loop/ToneCache.hpp"
#include "loop/WaveSound.hpp"

#include <QDir>
#include <QFileInfo>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>  // LS3-1 a: die Zahl der Kerne
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <utility>

namespace lumi::loop
{

namespace
{

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

QString sampleLine(const QString& sample)
{
    return QStringLiteral("Sample not loaded: %1").arg(sample.isEmpty() ? QStringLiteral("(none)") : QDir::toNativeSeparators(sample));
}

}  // namespace

/// Ein Instrument, einmal geholt — mit seinem Fingerabdruck (TV2 a). Wer es zuerst braucht,
/// holt es; wer es zugleich braucht, wartet an seiner Sperre. Die Aufnahmen seiner
/// Sample-Schichten werden erst dekodiert, wenn ein Ton wirklich gerechnet wird.
struct ToneJob::Fetched
{
    std::mutex lock;
    bool fetched = false;
    bool samples = false;  ///< die Aufnahmen sind dekodiert (oder fehlen)
    std::optional<Instrument> instrument;
    QByteArray fingerprint;
    QStringList rows;  ///< was auffiel: Samples, nicht gefunden, zu neu
};

/// Je Instrument ein `Geholt`; verschiedene Instrumente werden nebeneinander geholt.
struct ToneJob::Shared
{
    std::mutex lock;
    std::map<QString, std::unique_ptr<Fetched>> instruments;

    Fetched& entry(const QString& soundRef)
    {
        const std::lock_guard<std::mutex> support(lock);
        std::unique_ptr<Fetched>& place = instruments[soundRef];
        if (place == nullptr) place = std::make_unique<Fetched>();
        return *place;
    }

    /// nullptr = noch nie gebraucht
    const Fetched* find(const QString& soundRef)
    {
        const std::lock_guard<std::mutex> support(lock);
        const auto place = instruments.find(soundRef);
        return place == instruments.end() ? nullptr : place->second.get();
    }
};

ToneJob::ToneJob(QStringList names, int rate, Decoder decoder)
    : m_names(std::move(names)), m_rate(rate), m_decoder(std::move(decoder)), m_shared(std::make_unique<Shared>())
{
    // jeder Name einmal: wer zweimal vorkommt, wird einmal geladen
    std::map<QString, std::size_t> seen;
    m_slot.reserve(static_cast<std::size_t>(m_names.size()));
    for (const QString& name : m_names)
    {
        const auto [place, fresh] = seen.emplace(name, m_uniqueNames.size());
        if (fresh) m_uniqueNames.push_back(name);
        m_slot.push_back(place->second);
    }
    m_result.resize(m_uniqueNames.size());
    m_reportLines.resize(m_uniqueNames.size());
    // LS1-1 a: je einzelnem Namen sein Lauf; das Instrument eines Tons ist die Art, nach der geschaetzt wird
    m_runs = std::make_unique<Run[]>(m_uniqueNames.size());
    m_sequence.resize(m_uniqueNames.size());
    for (std::size_t single = 0; single < m_uniqueNames.size(); ++single)
    {
        m_sequence[single] = single;
        m_runs[single].status.cancel = &m_cancel;
        ToneSpec tone;
        SympatheticWindow window;
        if (isTone(m_uniqueNames[single]) && parseTone(m_uniqueNames[single], tone))
            m_runs[single].art = tone.instrument;
        else if (parseSympatheticSound(m_uniqueNames[single], window))
            m_runs[single].art = QStringLiteral("mit:") + window.instrument;  // 31e-2: ein Fenster rechnet anders lang als ein Ton
    }
}

void ToneJob::setSequence(const std::vector<double>& rankPerName)
{
    if (!m_threads.empty()) return;
    std::vector<double> rank(m_uniqueNames.size(), std::numeric_limits<double>::infinity());
    for (std::size_t i = 0; i < m_slot.size() && i < rankPerName.size(); ++i)
        rank[m_slot[i]] = std::min(rank[m_slot[i]], rankPerName[i]);
    // 31e-2: ein Fenster des Mitschwingens nach den Toenen, deren Kraft es braucht — sein Rang um die Strecke seiner Kraefte
    // spaeter (der Rang zaehlt Frames bei der Rate des Auftrags)
    for (std::size_t single = 0; single < m_uniqueNames.size(); ++single)
        if (SympatheticWindow window; std::isfinite(rank[single]) && parseSympatheticSound(m_uniqueNames[single], window))
        {
            std::int64_t span = 0;
            for (const SympatheticTone& t : window.tones) span = std::max(span, t.to);
            rank[single] += static_cast<double>(span) * m_rate / core_models::hammer::kSympatheticRate;
        }
    std::stable_sort(m_sequence.begin(), m_sequence.end(), [&rank](std::size_t a, std::size_t b) { return rank[a] < rank[b]; });
}

double ToneJob::sinceStartS() const
{
    return std::chrono::duration<double>(Clock::now() - m_start).count();
}

ToneJob::~ToneJob()
{
    abort();
    wait();
}

bool ToneJob::fromCache()
{
    if (!m_threads.empty() || m_doneCount.load() > 0) return done();
    bool all = true;
    for (std::size_t single = 0; single < m_uniqueNames.size(); ++single)
    {
        QString key;
        Fetched* fetched = nullptr;
        if (!fromCache(single, key, fetched)) all = false;
    }
    if (all) m_doneCount = total();
    return all;
}

void ToneJob::computeHere()
{
    work();
}

void ToneJob::start(int threads)
{
    if (!m_threads.empty()) return;
    int number = threads > 0 ? threads : computeThreads();
    number = std::min(std::max(number, 1), total());
    m_start = Clock::now();
    m_running = number;
    for (int t = 0; t < number; ++t)
        m_threads.emplace_back([this] {
            work();
            --m_running;
        });
}

void ToneJob::abort()
{
    m_cancel = true;
}

void ToneJob::wait()
{
    for (std::thread& thread : m_threads)
        if (thread.joinable()) thread.join();
}

void ToneJob::work()
{
    while (!m_cancel.load())
    {
        const std::size_t position = m_next++;
        if (position >= m_sequence.size()) return;
        const std::size_t single = m_sequence[position];
        Run& run = m_runs[single];
        const double start = sinceStartS();
        run.startS.store(start);
        run.phase.store(1, std::memory_order_release);
        bool computed = false;
        {
            const ToneStateOnThread am(&run.status);
            computed = load(single);
        }
        run.durationS.store(sinceStartS() - start);
        run.computed.store(computed);
        run.phase.store(2, std::memory_order_release);
        ++m_doneCount;
    }
}

bool ToneJob::fromCache(std::size_t single, QString& key, Fetched*& fetched)
{
    if (m_result[single] != nullptr) return true;
    const QString& sound = m_uniqueNames[single];
    // 31e-2 (MS1 a): ein Fenster des Mitschwingens holt sein Instrument wie ein Ton
    const bool sympatheticResonance = isSympatheticSound(sound);
    if (sympatheticResonance || isTone(sound))
    {
        ToneSpec tone;  // seit Stufe 23b mit Saite und Ende
        SympatheticWindow window;
        if (sympatheticResonance ? !parseSympatheticSound(sound, window) : !parseTone(sound, tone))
        {
            if (m_reportLines[single].isEmpty()) m_reportLines[single] << QStringLiteral("Instrument not found: %1").arg(sound);
            return true;  // nichts zu laden
        }
        if (sympatheticResonance) tone.instrument = window.instrument;
        fetched = &m_shared->entry(tone.instrument);
        {
            const std::lock_guard<std::mutex> support(fetched->lock);
            if (!fetched->fetched)
            {
                // je Instrument einmal holen — eine eigene Datei wird dabei gelesen
                Instrument fresh;
                bool tooNew = false;
                if (holeInstrument(tone.instrument, fresh, &tooNew))
                {
                    // eine Aufnahme, deren Datei fehlt, faellt schon hier auf — auch wenn
                    // der Ton aus dem Speicher kommt (dort liegt er dann still)
                    for (const Layer& layer : fresh.layers)
                    {
                        if (!layer.an) continue;
                        // Stufe 31c-7 (SB1 a): ein Koerper, den es nicht gibt — der Ton klingt ohne Boden
                        const QString& body = layer.bodyRef;
                        if (isCoreLayer(layer) && !body.isEmpty() && !soundboardOf(body))
                        {
                            const QString row = QStringLiteral("Body not found: %1").arg(body);
                            if (!fetched->rows.contains(row)) fetched->rows << row;
                        }
                        if (layer.oscillation != Oscillation::Sample) continue;
                        const QString file = sampleFile(layer.sample);
                        if ((file.isEmpty() || !QFileInfo(file).isFile()) && !fetched->rows.contains(sampleLine(layer.sample)))
                            fetched->rows << sampleLine(layer.sample);
                    }
                    fetched->fingerprint = instrumentFingerprint(fresh);
                    fetched->instrument = std::move(fresh);
                }
                else
                {
                    fetched->rows << (tooNew ? QStringLiteral("Instrument needs a newer LumiViz: %1")
                                             : QStringLiteral("Instrument not found: %1"))
                                          .arg(tone.instrument.isEmpty() ? sound : QDir::toNativeSeparators(tone.instrument));
                }
                fetched->fetched = true;
            }
        }
        if (!fetched->instrument.has_value()) return true;  // nicht zu laden: still
        key = toneKey(sound, m_rate, fetched->fingerprint);
        m_result[single] = toneCache().hole(key);
        return m_result[single] != nullptr;
    }
    // ein Wave-Muster (Stufe 15c, WV8 a): der Name beschreibt den Klang, der Stand der Datei
    // kommt in den Schluessel — wie bei einer Klangdatei
    if (isWaveSound(sound))
    {
        WaveSound wave;
        const QString file = parseWaveSound(sound, wave) ? soundFile(wave.file) : QString();
        if (file.isEmpty())
        {
            if (m_reportLines[single].isEmpty())
                m_reportLines[single] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(wave.file));
            return true;
        }
        if (!QFileInfo(file).isFile()) return false;  // dekodieren: die Engine meldet, was fehlt
        key = soundKey(sound, file, m_rate);
        m_result[single] = toneCache().hole(key);
        return m_result[single] != nullptr;
    }
    // eine eingefrorene Wellenform (Stufe 30f): ihr Name ist der Abdruck — eine Datei mit
    // diesem Namen aendert sich nie, Rate und Name genuegen als Schluessel
    if (!fingerprintOfSound(sound).isEmpty())
    {
        key = sound + QLatin1Char('|') + QString::number(m_rate);
        m_result[single] = toneCache().hole(key);
        return m_result[single] != nullptr;
    }
    // eine Klangdatei: nur eine, die es gibt, steht im Speicher — an einer anderen liesse
    // sich keine Aenderung erkennen
    const QString file = soundFile(sound);
    if (file.isEmpty())
    {
        if (m_reportLines[single].isEmpty()) m_reportLines[single] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(sound));
        return true;
    }
    if (!QFileInfo(file).isFile()) return false;  // dekodieren: die Engine weiss, was daraus wird
    key = soundKey(sound, file, m_rate);
    m_result[single] = toneCache().hole(key);
    return m_result[single] != nullptr;
}

bool ToneJob::load(std::size_t single)
{
    QString key;
    Fetched* fetched = nullptr;
    if (fromCache(single, key, fetched)) return false;
    const QString& sound = m_uniqueNames[single];
    if (fetched != nullptr)
    {
        // ein Ton: die Aufnahmen seiner Sample-Schichten einmal dekodieren und merken (Stufe 11a)
        {
            const std::lock_guard<std::mutex> support(fetched->lock);
            if (!fetched->samples)
            {
                for (const Layer& layer : fetched->instrument->layers)
                {
                    if (layer.oscillation != Oscillation::Sample || !layer.an) continue;
                    if (sampleData(layer.sample) != nullptr) continue;
                    const QString file = sampleFile(layer.sample);
                    if (!file.isEmpty()) rememberSampleData(layer.sample, kSampleRate, m_decoder(file, kSampleRate, kSoundMaxSeconds));
                    if (sampleData(layer.sample) == nullptr && !fetched->rows.contains(sampleLine(layer.sample)))
                        fetched->rows << sampleLine(layer.sample);
                }
                fetched->samples = true;
            }
        }
        // 31e-2: einmal gerechnet — ein Fenster des Mitschwingens, das die Kraft dieses Tons braucht, wartet auf ihn; in den
        // Speicher kommt er nur, wenn der Auftrag nicht abgebrochen ist (LS1 a)
        const auto valid = [this] { return !m_cancel.load(); };
        std::shared_ptr<const Sound> fresh;
        if (SympatheticWindow window; parseSympatheticSound(sound, window))
            fresh = computeOnce(key, [&] { return renderSympatheticResonance(*fetched->instrument, fetched->fingerprint, window, m_rate); }, valid);
        else
        {
            ToneSpec tone;
            (void)parseTone(sound, tone);
            fresh = computeOnce(
                key,
                [&] {
                    const ForceFingerprintOnThread amThread(fetched->fingerprint);  // 31e-2: die Kraft unter diesem Abdruck ablegen
                    return renderTone(*fetched->instrument, tone, m_rate);
                },
                valid);
        }
        if (m_cancel.load()) return true;  // LS1 a: vielleicht mitten im Ton abgebrochen — der Ton gilt nicht
        m_result[single] = std::move(fresh);
        return true;
    }
    // ein Wave-Muster (Stufe 15c): so viel der Datei dekodieren, wie der Klang braucht, dann schneiden
    if (isWaveSound(sound))
    {
        WaveSound wave;
        (void)parseWaveSound(sound, wave);
        const auto start = Clock::now();
        const std::vector<float> file = m_decoder(soundFile(wave.file), m_rate, waveNeededSeconds(wave));
        if (file.empty())
        {
            m_reportLines[single] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(wave.file));
            return true;
        }
        // Stufe 15i: mit Autotune der Verlauf der ganzen Datei (pYIN, gemerkt je Inhalt)
        std::optional<PitchContour> contour;
        if (!wave.autotune.empty())
        {
            contour = pitchContourOf(soundFile(wave.file), m_decoder, m_rate);
            if (!contour) m_reportLines[single] << QStringLiteral("Pitch not measured, Autotune off: %1").arg(QDir::toNativeSeparators(wave.file));
        }
        auto shared = std::make_shared<const Sound>(computeWave(wave, file, m_rate, contour ? &*contour : nullptr));
        if (!key.isEmpty()) toneCache().store(key, shared, msSince(start));
        m_result[single] = std::move(shared);
        return true;
    }
    // eine eingefrorene Wellenform (Stufe 30f): aus dem Ordner `frozen`. Laesst sie sich nicht
    // lesen, geht sie — wer plant, nimmt den Clip dann live (`frozenFehlt`, `eingefrorenVon`)
    if (const QString fingerprint = fingerprintOfSound(sound); !fingerprint.isEmpty())
    {
        const auto start = Clock::now();
        std::optional<std::vector<float>> waveform = holeFrozen(fingerprint.toLatin1(), m_rate);
        if (waveform && !waveform->empty())
        {
            Sound fresh;
            fresh.data = std::move(*waveform);
            auto shared = std::make_shared<const Sound>(std::move(fresh));
            toneCache().store(key, shared, msSince(start));
            m_result[single] = std::move(shared);
            return true;
        }
        forgetFrozen(fingerprint.toLatin1());
        m_reportLines[single] << QStringLiteral("Frozen clip not readable, playing live: %1").arg(fingerprint);
        return true;
    }
    // ein dekodierter Klang (TV3 a)
    const QString file = soundFile(sound);
    const auto start = Clock::now();
    Sound fresh;
    fresh.data = m_decoder(file, m_rate, kSoundMaxSeconds);
    if (!fresh.data.empty())
    {
        auto shared = std::make_shared<const Sound>(std::move(fresh));
        if (!key.isEmpty()) toneCache().store(key, shared, msSince(start));
        m_result[single] = std::move(shared);
    }
    else
        m_reportLines[single] << QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(sound));
    return true;
}

namespace
{
/// Die Zahl der Kerne (nicht der logischen Prozessoren); 0 = nicht zu erfahren.
int cores()
{
#if defined(_WIN32)
    DWORD length = 0;
    (void)GetLogicalProcessorInformation(nullptr, &length);
    if (length == 0) return 0;
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> info(length / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION));
    if (!GetLogicalProcessorInformation(info.data(), &length)) return 0;
    int number = 0;
    for (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION& i : info)
        if (i.Relationship == RelationProcessorCore) ++number;
    return number;
#else
    return 0;
#endif
}
}  // namespace

int ToneJob::computeThreads()
{
    // LS3-1 a (S253): je Kern ein Thread, einer bleibt frei — zwei Threads je Kern machen jeden Ton fast doppelt so langsam
    // (ein Harfenton 37,2 s auf 31 Threads gegen 22,9 s auf 15), und die Wartezeit haengt am laengsten Ton
    static const int number = [] {
        const int k = cores();
        return std::max(1, (k > 0 ? k : static_cast<int>(std::thread::hardware_concurrency())) - 1);
    }();
    return number;
}

std::optional<double> ToneJob::cachedComputeTimeMs()
{
    double sum = 0.0;
    for (std::size_t single = 0; single < m_uniqueNames.size(); ++single)
    {
        QString key;
        Fetched* fetched = nullptr;
        (void)fromCache(single, key, fetched);
        if (key.isEmpty()) continue;  // nicht zu laden (oder eine Datei, die es nicht gibt): still
        const std::optional<double> time = toneCache().computeTimeMs(key);
        if (!time) return std::nullopt;
        sum += *time;
    }
    return sum;
}

ToneJob::ComputeTime ToneJob::computeTimeSoFar()
{
    ComputeTime r;
    for (std::size_t single = 0; single < m_uniqueNames.size(); ++single)
    {
        QString key;
        Fetched* fetched = nullptr;
        (void)fromCache(single, key, fetched);
        if (key.isEmpty()) continue;
        if (const std::optional<double> time = toneCache().computeTimeMs(key))
        {
            r.measuredMs += *time;
            ++r.measuredCount;
        }
        else
            ++r.open;
    }
    return r;
}

Sounds ToneJob::sounds() const
{
    Sounds sounds;
    sounds.reserve(m_slot.size());
    for (const std::size_t single : m_slot) sounds.push_back(m_result[single]);
    return sounds;
}

Sounds ToneJob::soundsSoFar() const
{
    Sounds sounds;
    sounds.reserve(m_slot.size());
    for (const std::size_t single : m_slot)
        sounds.push_back(m_runs[single].phase.load(std::memory_order_acquire) == 2 ? m_result[single] : nullptr);
    return sounds;
}

ToneJob::Estimate ToneJob::estimate() const
{
    constexpr double kUnknown = std::numeric_limits<double>::infinity();
    constexpr double kReportsFrom = 0.02;  // darunter sagt der gemeldete Anteil noch nichts
    constexpr double kNotYet = 1e-3;  // ein laufender Klang ist nie fertig: 0 s heisst „da“
    const std::size_t n = m_uniqueNames.size();
    const double now = sinceStartS();
    // je Klang: Phase, Verstrichenes, die geschaetzte ganze Dauer (∞ = nicht zu schaetzen)
    std::vector<int> phase(n);
    std::vector<double> elapsed(n, 0.0), duration(n, kUnknown);
    std::map<QString, std::pair<double, int>> donePerKind;  // Summe, Zahl der gerechneten
    std::map<QString, double> runningPerKind;                 // laengste Schaetzung eines laufenden
    for (std::size_t i = 0; i < n; ++i)
    {
        const Run& l = m_runs[i];
        phase[i] = l.phase.load(std::memory_order_acquire);
        if (phase[i] == 2)
        {
            duration[i] = l.durationS.load();
            if (l.computed.load())
            {
                auto& [sum, number] = donePerKind[l.art];
                sum += duration[i];
                ++number;
            }
        }
        else if (phase[i] == 1)
        {
            elapsed[i] = std::max(0.0, now - l.startS.load());
            const double share = l.status.share.load(std::memory_order_relaxed);
            if (share > kReportsFrom)
            {
                duration[i] = elapsed[i] / share;
                runningPerKind[l.art] = std::max(runningPerKind[l.art], duration[i]);
            }
        }
    }
    const auto mean = [&](const QString& art) {
        if (const auto f = donePerKind.find(art); f != donePerKind.end() && f->second.second > 0)
            return f->second.first / f->second.second;
        if (const auto l = runningPerKind.find(art); l != runningPerKind.end()) return l->second;
        return kUnknown;
    };
    for (std::size_t i = 0; i < n; ++i)
        if (phase[i] == 0)
            duration[i] = mean(m_runs[i].art);
        else if (phase[i] == 1 && !std::isfinite(duration[i]))
        {
            // ueber den Mittelwert hinaus sagt er nichts mehr: noch einmal so lange wie bisher (S304) — ein Rest von 0 hiesse
            // „fertig“, der Spieler begaenne ohne den Klang (das erste Fenster des Mitschwingens der Etude, 28 s)
            const double m = mean(m_runs[i].art);
            duration[i] = !std::isfinite(m) ? kUnknown : m > elapsed[i] ? m : 2.0 * elapsed[i];
        }

    // der Balken: was nicht zu schaetzen ist, zaehlt wie der Mittelwert der geschaetzten
    double knownSum = 0.0;
    int known = 0;
    for (std::size_t i = 0; i < n; ++i)
        if (std::isfinite(duration[i]))
        {
            knownSum += duration[i];
            ++known;
        }
    const double fallback = known > 0 ? knownSum / known : 1.0;
    double whole = 0.0, doneShare = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double d = std::isfinite(duration[i]) ? duration[i] : fallback;
        whole += d;
        doneShare += phase[i] == 2 ? d : phase[i] == 1 ? std::min(elapsed[i], d) : 0.0;
    }
    Estimate s;
    s.share = n == 0 || done() ? 1.0 : whole > 0.0 ? std::clamp(doneShare / whole, 0.0, 1.0) : 0.0;

    // das Ende je Klang: die laufenden auf ihren Threads, die wartenden in der Folge auf den naechsten freien
    std::vector<double> end(n, 0.0);
    std::vector<double> free;  // je Thread: frei ab (s ab jetzt)
    for (std::size_t i = 0; i < n; ++i)
        if (phase[i] == 1)
        {
            end[i] = std::isfinite(duration[i]) ? std::max(kNotYet, duration[i] - elapsed[i]) : kUnknown;
            free.push_back(end[i]);
        }
    const std::size_t threads = std::max<std::size_t>(1, m_threads.size());
    while (free.size() < threads) free.push_back(0.0);
    std::sort(free.begin(), free.end());
    for (const std::size_t i : m_sequence)
    {
        if (phase[i] != 0) continue;
        std::pop_heap(free.begin(), free.end(), std::greater<>());  // `frei` als kleinster zuerst
        double& ab = free.back();
        end[i] = ab + duration[i];  // ∞ bleibt ∞
        ab = end[i];
        std::push_heap(free.begin(), free.end(), std::greater<>());
    }
    double rest = 0.0;
    bool allKnown = true;
    s.endS.reserve(m_slot.size());
    for (const std::size_t single : m_slot)
        s.endS.push_back(std::isfinite(end[single]) ? std::optional<double>(end[single]) : std::nullopt);
    for (std::size_t i = 0; i < n; ++i)
    {
        if (!std::isfinite(end[i])) allKnown = false;
        else rest = std::max(rest, end[i]);
    }
    if (allKnown) s.restS = rest;
    return s;
}

QStringList ToneJob::report() const
{
    // in der Reihenfolge der Namen: ein Ton bringt die Zeilen seines Instruments mit
    QStringList all;
    const auto take = [&all](const QStringList& rows) {
        for (const QString& row : rows)
            if (!all.contains(row)) all << row;
    };
    for (const std::size_t single : m_slot)
    {
        take(m_reportLines[single]);
        ToneSpec tone;
        SympatheticWindow window;  // 31e-2: auch ein Fenster bringt die Zeilen seines Instruments mit
        if (isTone(m_uniqueNames[single]) && parseTone(m_uniqueNames[single], tone))
        {
            if (const Fetched* fetched = m_shared->find(tone.instrument)) take(fetched->rows);
        }
        else if (parseSympatheticSound(m_uniqueNames[single], window))
        {
            if (const Fetched* fetched = m_shared->find(window.instrument)) take(fetched->rows);
        }
    }
    return all;
}

}  // namespace lumi::loop
