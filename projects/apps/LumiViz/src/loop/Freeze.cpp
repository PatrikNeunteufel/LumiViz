/**
 * @file Freeze.cpp
 * @brief Loop: Freeze — der Fingerabdruck eines Clips (Stufe 30d; Dateien ueber ihren Inhalt seit FZ2 a)
 */

#include "loop/Freeze.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/Sample.hpp"
#include "loop/ToneJob.hpp"
#include "loop/WaveSound.hpp"
#include "loop/Waveform.hpp"
#include "shape/Contour.hpp"

#include "audio/WavFile.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>
#include <set>

namespace lumi::loop
{

namespace
{

/// Namen, die nicht klingen, werden fest — so teilen gleiche Clips einen Abdruck.
constexpr char kClipName[] = "clip";
constexpr char kPlaceholderName[] = "~tail";

/// Der Inhalts-Hash einer Datei, gemerkt zu Ort, Groesse und Aenderungszeit (FZ2 a): gelesen
/// wird nur, wenn sich davon etwas geaendert hat. Von jedem Thread aus benutzbar.
struct FileRevision
{
    qint64 size = -1;
    qint64 time = -1;
    QByteArray hash;
};

std::mutex& contentLock()
{
    static std::mutex lock;
    return lock;
}

std::map<QString, FileRevision>& contents()
{
    static std::map<QString, FileRevision> remembered;
    return remembered;
}

/// Leer = keine Datei.
QByteArray contentOf(const QString& file)
{
    const QFileInfo info(file);
    if (file.isEmpty() || !info.isFile()) return {};
    const QString filePath = QDir::cleanPath(info.absoluteFilePath());
    const qint64 size = info.size();
    const qint64 time = info.lastModified().toMSecsSinceEpoch();
    {
        const std::lock_guard<std::mutex> support(contentLock());
        const auto place = contents().find(filePath);
        if (place != contents().end() && place->second.size == size && place->second.time == time) return place->second.hash;
    }
    QFile readFile(filePath);
    if (!readFile.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&readFile)) return {};
    const QByteArray result = hash.result().toHex();
    const std::lock_guard<std::mutex> support(contentLock());
    contents()[filePath] = FileRevision{size, time, result};
    return result;
}

/// Ein Verweis auf eine Datei, ersetzt durch ihren Inhalt; fehlt sie, bleibt die Nennung.
QString link(const QString& soundRef, const QString& file)
{
    const QByteArray hash = contentOf(file);
    return hash.isEmpty() ? QStringLiteral("missing:") + soundRef : QStringLiteral("content:") + QString::fromLatin1(hash);
}

/// SPT-4 (TP1-4 a): klingt nach dem Ende des Clips ein Echo, das dem Tempo folgt? Sein eigenes,
/// oder eines in den Kanaelen, die ihn steuern (Stufe 15l) — sie laufen mit, solange er nachklingt.
bool echoRingsOn(const Loop& loop, int channel, const LoopClip& clip, const std::vector<int>& sources)
{
    const auto withEcho = [](const LoopClip& c) {
        if (!c.effectsActive()) return false;
        return std::any_of(c.effects.series.begin(), c.effects.series.end(), [](const ClipEffectBlock& b) {
            const auto* echo = std::get_if<ClipEcho>(&b);
            return echo != nullptr && echo->an;
        });
    };
    if (withEcho(clip)) return true;
    for (const int source : sources)
    {
        if (source == channel || source < 0 || source >= static_cast<int>(loop.channels.size())) continue;
        const auto& clips = loop.channels[static_cast<std::size_t>(source)].clips;
        if (std::any_of(clips.begin(), clips.end(), withEcho)) return true;
    }
    return false;
}

/// Je Instrument einmal: es selbst mit seinen Samples und Zeichnungen, aus dem Inhalt.
class Instruments
{
public:
    QString content(const QString& soundRef)
    {
        const auto [place, fresh] = m_remembered.try_emplace(soundRef);
        if (!fresh) return place->second;
        Instrument instrument;
        if (!holeInstrument(soundRef, instrument))
        {
            place->second = QStringLiteral("missing:") + soundRef;
            return place->second;
        }
        for (Layer& layer : instrument.layers)
        {
            if (layer.oscillation == Oscillation::Sample) layer.sample = link(layer.sample, sampleFile(layer.sample));
            // 34k-7e: der Koerper einer Kern-Schicht, wie jede Datei aus ihrem Inhalt (FZ2 a)
            if (isCoreLayer(layer) && !layer.bodyRef.isEmpty()) layer.bodyRef = link(layer.bodyRef, soundboardFile(layer.bodyRef));
            if (layer.oscillation == Oscillation::Form)
            {
                shape::Drawing drawing;
                layer.form = shape::getDrawing(layer.form, drawing)
                                   ? QStringLiteral("shape:") +
                                         QString::fromLatin1(QCryptographicHash::hash(
                                                                 QJsonDocument(shape::alsJson(drawing)).toJson(QJsonDocument::Compact),
                                                                 QCryptographicHash::Sha1)
                                                                 .toHex())
                                   : QStringLiteral("missing:") + layer.form;
            }
        }
        place->second = QStringLiteral("instrument:") +
                      QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(alsJson(instrument)).toJson(QJsonDocument::Compact),
                                                                   QCryptographicHash::Sha1)
                                              .toHex());
        return place->second;
    }

private:
    std::map<QString, QString> m_remembered;
};

}  // namespace

std::optional<Loop> fingerprintVersion(const Loop& loop, ClipPlace place, const InstrumentLookup& strings)
{
    const int nr = findClip(loop, place);
    if (nr < 0) return std::nullopt;
    Loop copy = loop;
    // FZ8 a (S259): die Toene der Saiten an der Stelle im ganzen Loop — sie gehen ueber die Namen in den Abdruck
    const std::optional<Loop> imLoop = clipVersion(loop, place, strings);
    if (!imLoop) return std::nullopt;
    LoopClip clip = imLoop->channels.front().clips.front();
    const int startImLoop = clip.startBar;
    // die Stelle im Loop klingt nicht: der Clip allein auf Takt 0 — ausser er bekommt ein
    // Steuersignal (Stufe 15l): dann klingt, wo er zu den genannten Kanaelen liegt
    const std::vector<int> sources = controlSources(loop, place.channel, clip);
    if (sources.empty()) clip.startBar = 0;
    clip.frozen.clear();  // die Marke klingt nicht (30f) — sonst aenderte das Einfrieren den Abdruck
    copy.channels[static_cast<std::size_t>(place.channel)].clips = {clip};
    // SPT-4 (TP1-4 a): von der Tempo-Spur nur, was der Clip hoert — die Takte mit allen
    // Wiederholungen, verschoben auf seinen Anfang, mit dem Tempo dort als Vorgabe. Klingt ein
    // Echo nach (sein Abstand ist ein Notenwert, er gleitet mit dem Tempo), reicht der
    // Ausschnitt ueber den Nachklang. Ohne Spur bleibt alles wie bis Fassung 19.
    if (!loop.tempo.empty())
    {
        const double perBar = loop.stepsPerBar();
        const double start = static_cast<double>(startImLoop) * perBar;
        const double end = start + static_cast<double>(loop.clipBars(clip)) * perBar;
        double to = end;
        if (echoRingsOn(loop, place.channel, clip, sources))
        {
            const TempoMap axis = loop.timeline();
            to = axis.stepAtMs(axis.msAt(end) + static_cast<double>(kTailMaxMs));
        }
        // mit Steuersignal bleibt der Clip an seinem Takt — die Spur dann ab dem Anfang des Loops
        const double from = sources.empty() ? start : 0.0;
        const TempoExcerpt out = tempoExcerpt(loop.tempo, loop.bpm, loop.stepsPerBeat, from, to);
        copy.bpm = out.bpm;
        copy.tempo = out.points;
    }
    std::optional<Loop> version = clipVersion(copy, ClipPlace{place.channel, clip.startBar}, strings);
    if (!version || version->pattern.size() < 2 || version->channels.size() < 2) return std::nullopt;

    // was nicht klingt, faellt weg oder wird fest: der eigene Kanal mit dem Muster `clip`
    // und Kennung 1, die genannten Kanaele (15l) mit `clip~1` … und Kennung 2 …, dahinter der
    // Platz `~tail` ohne Kennung — Namen, Kennungen und Marken anderswo im Loop klingen nicht
    version->tags = {};
    version->limiter = true;
    const QString placeholderPattern = version->channels.back().clips.front().pattern;
    std::map<QString, QString> newPatternNames;
    for (std::size_t i = 0; i < version->pattern.size(); ++i)
    {
        Pattern& pattern = version->pattern[i];
        const QString fresh = i == 0                         ? QString::fromLatin1(kClipName)
                            : pattern.name == placeholderPattern ? QString::fromLatin1(kPlaceholderName)
                                                         : QStringLiteral("%1~%2").arg(QLatin1String(kClipName)).arg(i);
        newPatternNames[pattern.name] = fresh;
        pattern.name = fresh;
        pattern.kit.clear();
    }
    std::map<int, int> newIds;
    for (std::size_t k = 0; k + 1 < version->channels.size(); ++k)
        newIds[version->channels[k].id] = static_cast<int>(k) + 1;
    for (std::size_t k = 0; k < version->channels.size(); ++k)
    {
        Channel& channel = version->channels[k];
        channel.name.clear();
        channel.id = k + 1 < version->channels.size() ? static_cast<int>(k) + 1 : 0;
        for (LoopClip& c : channel.clips)
        {
            c.pattern = newPatternNames[c.pattern];
            c.frozen.clear();
            for (ClipEffectBlock& effectBlock : c.effects.series)
                if (auto* sidechain = std::get_if<ClipSidechain>(&effectBlock))
                {
                    const auto matches = newIds.find(sidechain->channel);
                    sidechain->channel = matches != newIds.end() ? matches->second : 0;
                }
        }
    }
    return version;
}

QByteArray clipFingerprint(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings)
{
    const std::optional<Loop> version = fingerprintVersion(loop, place, strings);
    if (!version || rate <= 0) return {};
    const QStringList names = version->soundNames(strings);  // mit den Nennungen: zum Nachschlagen

    // jeder Verweis auf eine Datei wird ihr Inhalt (FZ2 a)
    Instruments instruments;
    Loop content = *version;
    for (Pattern& pattern : content.pattern)
    {
        if (!pattern.instrument.isEmpty()) pattern.instrument = instruments.content(pattern.instrument);
        // ein Wave-Muster (Stufe 15c): seine Datei als Inhalt; die Herkunft klingt nicht
        if (!pattern.wave.file.isEmpty()) pattern.wave.file = link(pattern.wave.file, soundFile(pattern.wave.file));
        pattern.wave.origin = Origin{};
        for (Track& lane : pattern.lanes)
        {
            if (!lane.instrument.isEmpty())
                lane.instrument = instruments.content(lane.instrument);
            else if (!lane.sound.isEmpty())
                lane.sound = link(lane.sound, soundFile(lane.sound));
        }
    }

    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QByteArrayView("lumiviz-freeze|"));
    hash.addData(QByteArray::number(kSoundRevision) + '|' + QByteArray::number(rate) + '|');
    hash.addData(QJsonDocument(alsJson(content)).toJson(QJsonDocument::Compact));
    for (const QString& name : names)
    {
        hash.addData(QByteArrayView("|"));
        if (isTone(name))
        {
            ToneSpec tone;
            if (!parseTone(name, tone))
            {
                hash.addData(name.toUtf8());
                continue;
            }
            tone.instrument = instruments.content(tone.instrument);
            hash.addData(toneSound(tone).toUtf8());
        }
        else if (SympatheticWindow window; parseSympatheticSound(name, window))
        {
            // 31e-2: ein Fenster des Mitschwingens — das Instrument und jeder seiner Toene als Inhalt, wie ein Ton
            window.instrument = instruments.content(window.instrument);
            for (SympatheticTone& t : window.tones)
                if (ToneSpec tone; parseTone(t.tone, tone))
                {
                    tone.instrument = instruments.content(tone.instrument);
                    t.tone = toneSound(tone);
                }
            hash.addData(sympatheticSound(window).toUtf8());
        }
        else if (WaveSound wave; parseWaveSound(name, wave))
        {
            wave.file = link(wave.file, soundFile(wave.file));  // Stufe 15c
            hash.addData(waveSoundName(wave).toUtf8());
        }
        else
            hash.addData(link(name, soundFile(name)).toUtf8());
    }
    return hash.result().toHex();
}

// --- die Dateien (Stufe 30e) ----------------------------------------------------------

namespace
{

constexpr char kFrozenLimit[] = "loop/frozenMB";

QString& frozenFolderInTest()
{
    static QString folder;
    return folder;
}

/// Heisst die Datei wie ein Abdruck (40 Hex-Zeichen, `.wav`)?
bool isFrozenName(const QString& name)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{40}\\.wav$"));
    return pattern.match(name).hasMatch();
}

/// Die eingefrorenen Wellenformen im Ordner, die am laengsten nicht gespielte zuerst.
QFileInfoList frozenFiles()
{
    const QString folder = frozenFolder();
    if (folder.isEmpty()) return {};
    QFileInfoList all = QDir(folder).entryInfoList({QStringLiteral("*.wav")}, QDir::Files, QDir::Time | QDir::Reversed);
    all.erase(std::remove_if(all.begin(), all.end(), [](const QFileInfo& i) { return !isFrozenName(i.fileName()); }),
               all.end());
    return all;
}

}  // namespace

QString frozenFolder()
{
    if (!frozenFolderInTest().isEmpty()) return frozenFolderInTest();
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return basis.isEmpty() ? QString() : QDir(basis).filePath(QStringLiteral("frozen"));
}

void setFrozenFolderForTests(const QString& folder)
{
    frozenFolderInTest() = folder;
}

QString frozenFile(const QByteArray& fingerprint)
{
    const QString folder = frozenFolder();
    const QString name = QString::fromLatin1(fingerprint) + QStringLiteral(".wav");
    if (folder.isEmpty() || !isFrozenName(name)) return {};
    return QDir(folder).filePath(name);
}

namespace
{

/// Abdruecke, deren Datei sich nicht lesen liess (30f) — bis sie neu abgelegt werden.
std::mutex& unreadableLock()
{
    static std::mutex lock;
    return lock;
}

std::set<QByteArray>& unreadable()
{
    static std::set<QByteArray> fingerprints;
    return fingerprints;
}

std::atomic<std::uint64_t>& frozenCounter()
{
    static std::atomic<std::uint64_t> counter{0};
    return counter;
}

/// Liegt die Wellenform zum Abdruck vor — und liess sie sich bisher lesen?
bool isPresent(const QByteArray& fingerprint)
{
    {
        const std::lock_guard<std::mutex> support(unreadableLock());
        if (unreadable().contains(fingerprint)) return false;
    }
    const QString file = frozenFile(fingerprint);
    return !file.isEmpty() && QFileInfo(file).isFile();
}

}  // namespace

bool storeFrozen(const QByteArray& fingerprint, const std::vector<float>& stereo, int rate)
{
    const QString file = frozenFile(fingerprint);
    if (file.isEmpty() || !QDir().mkpath(QFileInfo(file).absolutePath())) return false;
    if (!audio::writeWav(file, stereo, rate, audio::WavDepth::Float32).written) return false;
    {
        const std::lock_guard<std::mutex> support(unreadableLock());
        unreadable().erase(fingerprint);
    }
    enforceFrozenLimit();
    ++frozenCounter();
    return true;
}

FrozenStoreResult storeFrozenData(const QByteArray& fingerprint, const QByteArray& wav, int rate)
{
    const QString file = frozenFile(fingerprint);
    if (file.isEmpty() || rate <= 0 || !QDir().mkpath(QFileInfo(file).absolutePath())) return FrozenStoreResult::Invalid;
    if (isPresent(fingerprint)) return FrozenStoreResult::AlreadyThere;
    // erst neben dem Ziel unter einem Namen, der nicht wie ein Abdruck heisst, lesen, dann umbenennen
    const QString part = file + QStringLiteral(".part");
    {
        QFile target(part);
        if (!target.open(QIODevice::WriteOnly) || target.write(wav) != wav.size()) return FrozenStoreResult::Invalid;
    }
    const std::optional<audio::WavContent> content = audio::readWav(part);
    if (!content || content->rate != rate || content->stereo.empty())
    {
        (void)QFile::remove(part);
        return FrozenStoreResult::Invalid;
    }
    (void)QFile::remove(file);  // eine, die sich nicht lesen liess
    if (!QFile::rename(part, file))
    {
        (void)QFile::remove(part);
        return FrozenStoreResult::Invalid;
    }
    {
        const std::lock_guard<std::mutex> support(unreadableLock());
        unreadable().erase(fingerprint);
    }
    enforceFrozenLimit();
    ++frozenCounter();
    return FrozenStoreResult::Stored;
}

std::uint64_t frozenRevision()
{
    return frozenCounter().load();
}

std::optional<std::vector<float>> holeFrozen(const QByteArray& fingerprint, int rate)
{
    const QString file = frozenFile(fingerprint);
    if (file.isEmpty() || !QFileInfo(file).isFile()) return std::nullopt;
    std::optional<audio::WavContent> content = audio::readWav(file);
    if (!content || content->rate != rate) return std::nullopt;
    // gerade gespielt: die Aenderungszeit ist der letzte Gebrauch
    QFile time(file);
    if (time.open(QIODevice::ReadWrite)) (void)time.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    return std::move(content->stereo);
}

FrozenStatus frozenStatus()
{
    FrozenStatus status;
    for (const QFileInfo& info : frozenFiles())
    {
        ++status.files;
        status.bytes += info.size();
    }
    return status;
}

int clearFrozen()
{
    int deleted = 0;
    for (const QFileInfo& info : frozenFiles())
        if (QFile::remove(info.absoluteFilePath())) ++deleted;
    ++frozenCounter();
    return deleted;
}

void enforceFrozenLimit()
{
    enforceFrozenLimit(static_cast<qint64>(rememberedFrozenLimitMb()) << 20);
}

void enforceFrozenLimit(qint64 limit)
{
    const QFileInfoList all = frozenFiles();
    qint64 sum = 0;
    for (const QFileInfo& info : all) sum += info.size();
    for (const QFileInfo& info : all)
    {
        if (sum <= limit) break;
        if (QFile::remove(info.absoluteFilePath()))
        {
            sum -= info.size();
            ++frozenCounter();
        }
    }
}

int rememberedFrozenLimitMb()
{
    const int mb = QSettings().value(QLatin1String(kFrozenLimit), kFrozenDefaultMb).toInt();
    return std::clamp(mb, kFrozenMinMb, kFrozenMaxMb);
}

void rememberFrozenLimitMb(int mb)
{
    mb = std::clamp(mb, kFrozenMinMb, kFrozenMaxMb);
    QSettings settings;
    if (mb == kFrozenDefaultMb)
        settings.remove(QLatin1String(kFrozenLimit));
    else
        settings.setValue(QLatin1String(kFrozenLimit), mb);
    enforceFrozenLimit();
}

// --- abspielen (Stufe 30f) -------------------------------------------------------------

Frozen frozenOf(const Loop& loop, int rate, const InstrumentLookup& strings)
{
    Frozen frozen;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        for (const LoopClip& clip : loop.channels[k].clips)
        {
            if (clip.frozen.isEmpty()) continue;
            const ClipPlace place{static_cast<int>(k), clip.startBar};
            // der jetzige Abdruck, nicht der gespeicherte (FV2 a)
            const QByteArray fingerprint = clipFingerprint(loop, place, rate, strings);
            if (!isPresent(fingerprint)) continue;
            const QString file = frozenFile(fingerprint);
            // gebraucht: die Aenderungszeit ist der letzte Gebrauch (auch wenn der Klang
            // dann aus dem Tonspeicher kommt)
            QFile time(file);
            if (time.open(QIODevice::ReadWrite)) (void)time.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
            frozen[{place.channel, place.startBar}] = QString::fromLatin1(fingerprint);
        }
    return frozen;
}

void forgetFrozen(const QByteArray& fingerprint)
{
    {
        const std::lock_guard<std::mutex> support(unreadableLock());
        unreadable().insert(fingerprint);
    }
    if (const QString file = frozenFile(fingerprint); !file.isEmpty()) (void)QFile::remove(file);
    ++frozenCounter();
}

// --- bedienen (Stufe 30g) --------------------------------------------------------------

namespace
{

LoopClip* clipAn(Loop& loop, ClipPlace place)
{
    const int nr = findClip(loop, place);
    return nr < 0 ? nullptr : &loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(nr)];
}

}  // namespace

FrozenState frozenState(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings)
{
    const int nr = findClip(loop, place);
    if (nr < 0) return FrozenState::Off;
    const LoopClip& clip = loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(nr)];
    if (clip.frozen.isEmpty()) return FrozenState::Off;
    const QByteArray now = clipFingerprint(loop, place, rate, strings);
    if (isPresent(now)) return FrozenState::Frozen;
    return QString::fromLatin1(now) == clip.frozen ? FrozenState::Missing : FrozenState::Changed;
}

std::vector<ClipPlace> setFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places, int rate, const InstrumentLookup& strings)
{
    std::vector<ClipPlace> toCompute;
    for (const ClipPlace& place : places)
    {
        LoopClip* clip = clipAn(loop, place);
        if (clip == nullptr) continue;
        // der Abdruck sieht die Marke nicht: es ist gleich, ob sie vorher schon stand
        const QByteArray now = clipFingerprint(loop, place, rate, strings);
        if (now.isEmpty()) continue;
        clip->frozen = QString::fromLatin1(now);
        if (!isPresent(now)) toCompute.push_back(place);
    }
    return toCompute;
}

std::vector<ClipPlace> refreshFrozenMarkers(Loop& loop, int rate, const InstrumentLookup& strings)
{
    std::vector<ClipPlace> marked;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        for (const LoopClip& clip : loop.channels[k].clips)
            if (!clip.frozen.isEmpty()) marked.push_back(ClipPlace{static_cast<int>(k), clip.startBar});
    return setFrozenMarkers(loop, marked, rate, strings);
}

void removeFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places)
{
    for (const ClipPlace& place : places)
        if (LoopClip* clip = clipAn(loop, place)) clip->frozen.clear();
}

std::vector<ClipPlace> missingFrozen(const Loop& loop, int rate, const InstrumentLookup& strings)
{
    std::vector<ClipPlace> missing;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        for (const LoopClip& clip : loop.channels[k].clips)
        {
            const ClipPlace place{static_cast<int>(k), clip.startBar};
            if (!clip.frozen.isEmpty() && frozenState(loop, place, rate, strings) == FrozenState::Missing)
                missing.push_back(place);
        }
    return missing;
}

// --- messen (Stufe 30h) ----------------------------------------------------------------

std::optional<double> clipComputeTimeMs(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings)
{
    const std::optional<Loop> version = clipVersion(loop, place, strings);
    if (!version || rate <= 0) return std::nullopt;
    // die Klaenge, wie der Clip sie live braucht — die Schluessel findet der Tonauftrag, ohne zu laden
    ToneJob lookUp(version->soundNames(strings), rate, {});
    return lookUp.cachedComputeTimeMs();
}

std::optional<ClipComputeTime> clipComputeTime(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings)
{
    const std::optional<Loop> version = clipVersion(loop, place, strings);
    if (!version || rate <= 0) return std::nullopt;
    ToneJob lookUp(version->soundNames(strings), rate, {});
    const ToneJob::ComputeTime r = lookUp.computeTimeSoFar();
    if (r.measuredCount == 0) return r.open == 0 ? std::optional<ClipComputeTime>(ClipComputeTime{}) : std::nullopt;
    return ClipComputeTime{r.measuredMs + r.open * r.measuredMs / r.measuredCount, r.open > 0};
}

namespace
{
constexpr char kFreezeHint[] = "loop/freezeHintS";
constexpr char kFreezeHintWaiting[] = "loop/freezeHintWaiting";
}  // namespace

double rememberedFreezeHintS()
{
    const double s = QSettings().value(QLatin1String(kFreezeHint), kFreezeHintDefaultS).toDouble();
    return std::clamp(s, kFreezeHintMinS, kFreezeHintMaxS);
}

void rememberFreezeHintS(double seconds)
{
    seconds = std::clamp(seconds, kFreezeHintMinS, kFreezeHintMaxS);
    QSettings settings;
    if (std::abs(seconds - kFreezeHintDefaultS) < 1e-9)
        settings.remove(QLatin1String(kFreezeHint));
    else
        settings.setValue(QLatin1String(kFreezeHint), seconds);
}

FreezeHintKind rememberedFreezeHintKind()
{
    return QSettings().value(QLatin1String(kFreezeHintWaiting), false).toBool() ? FreezeHintKind::Waiting
                                                                                  : FreezeHintKind::Work;
}

void rememberFreezeHintKind(FreezeHintKind art)
{
    QSettings settings;
    if (art == FreezeHintKind::Work)
        settings.remove(QLatin1String(kFreezeHintWaiting));
    else
        settings.setValue(QLatin1String(kFreezeHintWaiting), true);
}

bool frozenMissing(const QStringList& names, const Sounds& sounds)
{
    for (qsizetype i = 0; i < names.size(); ++i)
        if (!fingerprintOfSound(names[i]).isEmpty() &&
            (static_cast<std::size_t>(i) >= sounds.size() || sounds[static_cast<std::size_t>(i)] == nullptr))
            return true;
    return false;
}

}  // namespace lumi::loop
