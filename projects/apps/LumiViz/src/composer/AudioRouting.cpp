/**
 * @file Tonfuehrung.cpp
 * @brief Composer: die Audio-Kanaele im Mixer (Stufe C5b)
 */

#include "composer/AudioRouting.hpp"

#include "audio/AudioPlayer.hpp"  // leseTrackInfo (Naht N14)
#include "audio/IAudioPlayer.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/OpenLoops.hpp"
#include "loop/ToneJob.hpp"

#include <QFileInfo>
#include <QStringList>

#include <BasicLogger.h>

#include <algorithm>
#include <iterator>
#include <cmath>
#include <cstdlib>
#include <string>

namespace lumi::composer
{

// =============================================================================
// Ein Loop als Quelle (S109, Loop_Konzept §4e)
// =============================================================================

struct AudioRouting::LoopSource
{
    lumi::loop::SoundGenerator generator;  ///< die Quelle im Mixer; lebt laenger als sie
    QString file;
    lumi::loop::Loop loop;               ///< gerichtet — was gerade spielt
    std::uint64_t seen = 0;           ///< `offenFassung` beim letzten Blick ins Loop-Panel
    std::shared_ptr<const lumi::loop::Sounds> sounds;
    QStringList soundNames;              ///< die Klaenge, zu denen `klaenge` gehoert
    std::uint64_t instruments = 0;       ///< `instrumentFassung()` beim Laden der Klaenge
    int rate = 0;
    double passMs = 0.0;            ///< ein Durchlauf, wie der Klangerzeuger ihn spielt
    /// Rechnet Toene, die nicht im Speicher lagen (Stufe 29e) — zu `auftragNamen`.
    std::unique_ptr<lumi::loop::ToneJob> job;
    QStringList jobNames;
    std::uint64_t jobInstruments = 0;
    lumi::loop::Frozen jobFrozen;  ///< die eingefrorenen Clips zu `auftragNamen` (Stufe 30f)
    /// Eine eingefrorene Wellenform liess sich nicht laden (30f): im naechsten Takt neu
    /// planen — ihr Clip spielt dann live.
    bool replan = false;
    /// `frozenFassung()` beim letzten Planen (Stufe 30g): liegt eine Wellenform neu vor oder
    /// ging eine, wird neu geplant — auch wenn sich der Loop nicht geaendert hat.
    std::uint64_t frozenSeen = 0;
    /// Er spielt mit Luecken: was fehlte, schweigt, bis der Auftrag fertig ist
    /// (H2 a, TV7 a D). Sonst klingt waehrend des Auftrags das bisherige Programm (C).
    bool incomplete = false;

    /// Den Loop holen: die Fassung, die das Loop-Panel offen hat (auch die
    /// ungespeicherte, L7 a) — sonst die Datei. false = kein Loop.
    bool read()
    {
        seen = lumi::loop::openVersion();
        lumi::loop::Loop fresh;
        if (!lumi::loop::getOpenLoop(file, fresh) && !lumi::loop::loadLoop(file, fresh)) return false;
        fresh.sanitize();
        loop = fresh;
        return true;
    }

    /// Den Loop uebersetzen und dem Klangerzeuger geben; die Klaenge werden
    /// nur neu geladen, wenn sich die Klaenge der Spuren geaendert haben. Seit
    /// Stufe 29e ueber einen Tonauftrag: was im Tonspeicher liegt, sofort —
    /// den Rest im Hintergrund. Bis er da ist, klingt das bisherige Programm
    /// (C); gab es keines, spielt der Clip ohne die fehlenden Noten (D).
    /// `verworfen`: wohin ein ueberholter Auftrag geht, um auszulaufen.
    void build(IAudioEngine& engine, std::vector<std::unique_ptr<lumi::loop::ToneJob>>& discarded)
    {
        rate = engine.getSampleRate();
        frozenSeen = lumi::loop::frozenRevision();
        // die Saiten der Instrumente (Stufe 23b): dieselbe Auskunft fuer Namen und Programm
        const lumi::loop::InstrumentLookup strings = lumi::loop::instrumentInfo();
        // eingefrorene Clips (Stufe 30f) spielen ihre Wellenform, wenn sie zum jetzigen Abdruck vorliegt
        const lumi::loop::Frozen frozen = lumi::loop::frozenOf(loop, rate, strings);
        const QStringList names = loop.soundNames(strings, frozen);
        // auch wenn eine Instrument-Datei neu gespeichert wurde
        const std::uint64_t version = lumi::loop::instrumentRevision();
        const auto discard = [&discarded](std::unique_ptr<lumi::loop::ToneJob>& a) {
            if (a == nullptr) return;
            a->abort();
            discarded.push_back(std::move(a));
        };
        // gehoeren die Klaenge zu diesen Namen? Nur dann passt ein neues Programm zu ihnen —
        // `plane` sucht sie ueber die Namen des Loops (S144: sonst spielte eine Stimme bis zum
        // Ende des Auftrags einen fremden Klang oder schwiege)
        bool fits = sounds != nullptr && names == soundNames;
        if (sounds != nullptr && names == soundNames && version == instruments)
            discard(job);  // dieselben Klaenge: ein laufender Auftrag ist ueberholt
        else if (job == nullptr || names != jobNames || version != jobInstruments)
        {
            discard(job);
            auto fresh = std::make_unique<lumi::loop::ToneJob>(
                names, rate, [&engine](const QString& file, int r, double maxSeconds) {
                    return engine.decodeStereo(file, r, maxSeconds);
                });
            if (fresh->fromCache())
            {
                setSounds(fresh->sounds(), names, version);
                fits = true;
            }
            else
            {
                // D: noch nichts zu spielen — was im Speicher lag, klingt schon, der Rest schweigt
                if (sounds == nullptr)
                {
                    sounds = std::make_shared<const lumi::loop::Sounds>(fresh->sounds());
                    incomplete = true;
                    fits = true;  // die Klaenge dieser Namen, mit Luecken
                }
                fresh->start();
                job = std::move(fresh);
                jobNames = names;
                jobInstruments = version;
                jobFrozen = frozen;
            }
        }
        // C: die Klaenge gehoeren zu einer frueheren Fassung — es klingt das bisherige Programm,
        // bis der Auftrag fertig ist (`pruefe`)
        if (!fits) return;
        const auto program = lumi::loop::buildProgram(loop, rate, sounds, strings, frozen);
        passMs = rate > 0 ? 1000.0 * static_cast<double>(program->procedure.passFrames) / rate : 0.0;
        generator.setProgram(program);
    }

    /// Ist der Auftrag fertig, mit seinen Klaengen neu uebersetzen (je Takt).
    /// true = umgeschaltet.
    bool check(std::vector<std::unique_ptr<lumi::loop::ToneJob>>& discarded)
    {
        if (job == nullptr || !job->done()) return false;
        setSounds(job->sounds(), jobNames, jobInstruments);
        job->abort();  // fertig: seine Threads laufen gerade aus
        discarded.push_back(std::move(job));
        // fehlt eine eingefrorene Wellenform, schweigt ihr Clip bis zum naechsten Takt (30f)
        replan = lumi::loop::frozenMissing(jobNames, *sounds);
        const auto program =
            lumi::loop::buildProgram(loop, rate, sounds, lumi::loop::instrumentInfo(), jobFrozen);
        passMs = rate > 0 ? 1000.0 * static_cast<double>(program->procedure.passFrames) / rate : 0.0;
        generator.setProgram(program);
        return true;
    }

    void setSounds(lumi::loop::Sounds fresh, const QStringList& names, std::uint64_t version)
    {
        sounds = std::make_shared<const lumi::loop::Sounds>(std::move(fresh));
        soundNames = names;
        instruments = version;
        incomplete = false;
    }

    /// Die Stelle im Durchlauf zu einer Stelle im Loop (er wiederholt sich).
    [[nodiscard]] double inPass(std::int64_t targetMs) const
    {
        if (passMs <= 0.0) return 0.0;
        const double rest = std::fmod(static_cast<double>(targetMs), passMs);
        return rest < 0.0 ? rest + passMs : rest;
    }

    void set(std::int64_t targetMs)
    {
        generator.setPosition(std::llround(inPass(targetMs) * rate / 1000.0));
    }

    /// Wie weit der Klangerzeuger neben der Stelle liegt — im Kreis gemessen:
    /// kurz vor dem Ende des Durchlaufs ist nah an seinem Anfang.
    [[nodiscard]] std::int64_t deviationFrom(std::int64_t targetMs) const
    {
        if (passMs <= 0.0 || rate <= 0) return 0;
        const double actual = 1000.0 * static_cast<double>(generator.positionInPass()) / rate;
        double distance = actual - inPass(targetMs);
        if (distance > passMs / 2.0) distance -= passMs;
        if (distance < -passMs / 2.0) distance += passMs;
        return std::llround(distance);
    }

    /// Der Loop als laufender Song: seine Tags, ohne Titel der Dateiname; die
    /// Laenge ist ein Durchlauf.
    [[nodiscard]] TrackInfo alsSong() const
    {
        // dasselbe wie im Panel Loop (S127, 7a); die Laenge ist die des Klangerzeugers
        TrackInfo song = lumi::loop::loopAlsSong(loop, file, rate);
        song.durationMs = static_cast<int>(std::lround(passMs));
        return song;
    }
};

namespace
{
/// So viele Takte lebt der Klangerzeuger einer entfernten Quelle noch.
constexpr int kReplacedTicks = 4;

/// Titel, Kuenstler und Laenge eines ausgeschalteten Ton-Clips (S130, C1 c) —
/// dasselbe, was das Player-Panel zeigte, wenn er spielte. Er hat keine Quelle
/// im Mixer: eine Datei wird dafuer kurz geoeffnet, ein Loop gelesen.
TrackInfo readDisabled(IAudioEngine& engine, const QString& file)
{
    if (isLoop(file))
    {
        lumi::loop::Loop loop;
        if (lumi::loop::getOpenLoop(file, loop) || lumi::loop::loadLoop(file, loop))
        {
            loop.sanitize();
            return lumi::loop::loopAlsSong(loop, file, engine.getSampleRate());
        }
    }
    else if (const AudioStreamHandle h = engine.createStream(file); h != INVALID_STREAM)
    {
        TrackInfo song = readTrackInfo(engine, h, file);
        engine.freeStream(h);
        return song;
    }
    TrackInfo song;  // nicht zu lesen: der Name der Datei, wie auf der Zeitachse
    song.filePath = file;
    song.title = QFileInfo(file).completeBaseName();
    return song;
}
}  // namespace

bool AudioRouting::apply(IAudioEngine& engine, IAudioPlayer& player)
{
    if (isLeading()) return true;
    const AudioStreamHandle mixer = engine.createMixer();
    if (mixer == INVALID_STREAM) return false;  // die Engine hat keinen Mixer
    m_engine = &engine;
    m_player = &player;
    m_mixer = mixer;
    // der Player schweigt, und die Playlist ruht: ohne sie spielt am Titelende
    // nichts von selbst weiter
    m_playerWasPlaying = player.isPlaying();
    if (m_playerWasPlaying) player.pause();
    m_playlist = player.playlist();
    player.setPlaylist(nullptr);
    m_sources.clear();
    m_loopPositions.clear();
    m_loudness = -1.0f;
    m_limiter = -1;
    m_running = {};
    m_runningDurationMs = 0;
    m_off = {};
    m_disabledDurationMs = 0;
    m_disabledIsLoop = false;
    m_ranLast = false;
    m_repositionCount = 0;
    return true;
}

void AudioRouting::releaseHold(bool playerResumes)
{
    if (!isLeading()) return;
    for (const Source& q : m_sources)
    {
        if (q.handle != INVALID_STREAM) m_engine->mixerRemoveSource(q.handle);
        if (q.loop != nullptr) discardJob(*q.loop);
    }
    // die Klangerzeuger der Loops leben, bis der Mixer fort ist
    const std::vector<Source> soFar = std::move(m_sources);
    m_sources.clear();
    m_loopPositions.clear();
    m_engine->freeStream(m_mixer);
    m_replaced.clear();
    m_player->setPlaylist(m_playlist);
    if (playerResumes && m_playerWasPlaying) m_player->play();
    m_playerWasPlaying = false;
    m_engine = nullptr;
    m_player = nullptr;
    m_playlist = nullptr;
    m_mixer = INVALID_STREAM;
}

void AudioRouting::discardJob(LoopSource& loop)
{
    if (loop.job == nullptr) return;
    loop.job->abort();
    m_discarded.push_back(std::move(loop.job));
}

AudioRouting::Preparation AudioRouting::preparation() const
{
    Preparation v;
    for (const Source& q : m_sources)
    {
        if (q.loop == nullptr || q.loop->job == nullptr) continue;
        v.doneCount += q.loop->job->doneCount();
        v.total += q.loop->job->total();
        v.gaps = v.gaps || q.loop->incomplete;
    }
    return v;
}

void AudioRouting::waitForTones()
{
    for (Source& q : m_sources)
    {
        if (q.loop == nullptr || q.loop->job == nullptr) continue;
        q.loop->job->wait();
        (void)q.loop->check(m_discarded);
    }
}

int AudioRouting::sources() const
{
    return static_cast<int>(std::count_if(m_sources.begin(), m_sources.end(),
                                          [](const Source& q) { return q.handle != INVALID_STREAM; }));
}

double AudioRouting::loopPositionMs(const QString& file) const
{
    const std::vector<double> positions = loopPositionsMs(file);
    return positions.empty() ? -1.0 : positions.front();
}

std::vector<double> AudioRouting::loopPositionsMs(const QString& file) const
{
    if (file.isEmpty()) return {};
    const QFileInfo wanted(file);
    std::vector<LoopPosition> matches;
    for (const LoopPosition& l : m_loopPositions)
        if (l.file == file || QFileInfo(l.file) == wanted) matches.push_back(l);
    if (matches.empty()) return {};
    // der lauteste nach der Regel des laufenden Songs (W2 a): bei Gleichstand der erste
    constexpr double kSame = 1e-6;
    std::size_t loudest = 0;
    for (std::size_t i = 1; i < matches.size(); ++i)
        if (matches[i].level > matches[loudest].level + kSame) loudest = i;
    std::rotate(matches.begin(), matches.begin() + static_cast<std::ptrdiff_t>(loudest),
                matches.begin() + static_cast<std::ptrdiff_t>(loudest) + 1);
    // die leiseren danach, die lauteren zuerst
    std::stable_sort(matches.begin() + 1, matches.end(),
                     [](const LoopPosition& a, const LoopPosition& b) { return a.level > b.level; });
    std::vector<double> positions;
    positions.reserve(matches.size());
    for (const LoopPosition& l : matches) positions.push_back(l.ms);
    return positions;
}

int AudioRouting::loops() const
{
    return static_cast<int>(std::count_if(m_sources.begin(), m_sources.end(), [](const Source& q) {
        return q.handle != INVALID_STREAM && q.loop != nullptr;
    }));
}

AudioRouting::Result AudioRouting::bar(const Composition& composition, std::int64_t positionMs, bool running,
                                        LoopPlacement loopStream)
{
    Result result;
    if (!isLeading()) return result;
    IAudioEngine& engine = *m_engine;

    // --- der Player schweigt; seine Lautstaerke und sein Mute gelten fuer den ganzen Mixer
    if (m_player->isPlaying())
    {
        m_player->pause();
        result.playerHalted = true;
    }
    // Lautstaerke und Mute des Players — und sein Pegel (Naht N17): der Mute
    // fuer Durchsagen gilt so auch, wenn der Composer den Ton fuehrt (S101)
    const float loudness = m_player->isMuted() ? 0.0f : m_player->volume() * m_player->level();
    if (loudness != m_loudness)
    {
        engine.setVolume(m_mixer, loudness);
        m_loudness = loudness;
    }
    // der Limiter der Komposition (G4b a, S127): nur bei einem Wechsel an den
    // Mixer — eine Engine ohne Limiter antwortet false, dann bleibt es beim Versuch
    const int limiter = composition.limiter ? 1 : 0;
    if (limiter != m_limiter)
    {
        engine.setMixerLimiter(m_mixer, composition.limiter);
        m_limiter = limiter;
    }

    const bool ranLast = m_ranLast;
    m_ranLast = running;

    // --- Auftraege, die ausgelaufen sind (Stufe 29e): wer ruht, blockiert nicht mehr
    std::erase_if(m_discarded, [](const std::unique_ptr<lumi::loop::ToneJob>& a) { return a->isResting(); });

    // --- Klangerzeuger, deren Quelle vor ein paar Takten ging: jetzt duerfen sie gehen
    for (Replaced& a : m_replaced) --a.bars;
    m_replaced.erase(std::remove_if(m_replaced.begin(), m_replaced.end(),
                                     [](const Replaced& a) { return a.bars <= 0; }),
                      m_replaced.end());

    // --- die Stimmen dieses Takts: jeder Ton-Clip, der spielt oder gleich
    //     beginnt, an seiner Stelle der Zeitachse. Ausserhalb der Schleife ist
    //     das die Stelle der Uhr; im Fenster der Ueberlappung (S99) kommen die
    //     Clips der hinteren Stelle dazu, und vor dem Umschlag die ersten der
    //     naechsten Runde (im Vorlauf, an einer Stelle vor null).
    struct Voice
    {
        const Clip* clip;
        std::int64_t positionMs;  ///< ihre Stelle auf der Zeitachse
        std::int64_t targetMs;    ///< die Stelle im Song, die dort zu hoeren ist
    };
    std::vector<Voice> voices;
    const auto voice = [](const Clip* clip, std::int64_t position) {
        return Voice{clip, position, clip->songPosition(std::max<std::int64_t>(0, position - clip->startMs))};
    };
    const auto has = [&voices](const Clip* clip) {
        return std::find_if(voices.begin(), voices.end(),
                            [clip](const Voice& s) { return s.clip == clip; });
    };
    for (const Clip* clip : composition.audioClipsAt(positionMs, kPreRollMs)) voices.push_back(voice(clip, positionMs));
    if (loopStream.secondMs >= 0)
    {
        for (const Clip* clip : composition.audioClipsAt(loopStream.secondMs))
        {
            const auto front = has(clip);
            if (front == voices.end() || composition.songsOverlap)
                voices.push_back(voice(clip, loopStream.secondMs));
            else
                *front = voice(clip, loopStream.secondMs);  // ohne zweite Quelle spielt er sein Ende aus
        }
    }
    if (loopStream.wrapInMs >= 0 && loopStream.wrapInMs <= kPreRollMs)
    {
        for (const Clip* clip : composition.audioClipsAt(-loopStream.wrapInMs, kPreRollMs))
            if (has(clip) == voices.end() || composition.songsOverlap)
                voices.push_back(voice(clip, -loopStream.wrapInMs));
    }

    // --- die Quellen des Mixers den Stimmen zuordnen. Eine Quelle bleibt bei
    //     der Stimme ihres Clips, deren Stelle im Song ihr am naechsten liegt:
    //     so spielt am Umschlag die laufende Quelle das Ende weiter, und der
    //     Anfang bekommt eine frische — nichts wird dafuer neu gesetzt.
    const auto keyOf = [](const Clip* clip) {
        return Key{clip->file, clip->startMs, clip->onsetMs};
    };
    struct Pair
    {
        std::int64_t distance;
        std::size_t source;
        std::size_t voice;
    };
    std::vector<Pair> pairs;
    for (std::size_t s = 0; s < voices.size(); ++s)
        for (std::size_t q = 0; q < m_sources.size(); ++q)
            if (m_sources[q].key == keyOf(voices[s].clip))
                pairs.push_back({std::llabs(m_sources[q].targetMs - voices[s].targetMs), q, s});
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.distance < b.distance; });
    constexpr std::size_t kNone = static_cast<std::size_t>(-1);
    std::vector<std::size_t> sourceOf(voices.size(), kNone);
    for (Source& q : m_sources) q.taken = false;
    for (const Pair& p : pairs)
    {
        if (m_sources[p.source].taken || sourceOf[p.voice] != kNone) continue;
        m_sources[p.source].taken = true;
        sourceOf[p.voice] = p.source;
    }
    std::vector<Source> sources;  // danach: quellen[i] gehoert zu stimmen[i]
    sources.reserve(voices.size());
    for (std::size_t s = 0; s < voices.size(); ++s)
    {
        if (sourceOf[s] != kNone)
        {
            sources.push_back(m_sources[sourceOf[s]]);
            continue;
        }
        const Clip* clip = voices[s].clip;
        Source q;
        q.key = keyOf(clip);
        q.targetMs = voices[s].targetMs;
        // laesst sie sich nicht oeffnen, bleibt der Eintrag: ein Versuch, dann Stille
        if (isLoop(clip->file))
        {
            // ein Loop: sein eigener Klangerzeuger im Mixer (angehalten eingehaengt).
            // Eine Song-Laenge hat er nicht — `dauerMs` bleibt 0, er endet nie.
            auto loop = std::make_shared<LoopSource>();
            loop->file = clip->file;
            if (loop->read())
            {
                loop->build(engine, m_discarded);
                q.handle = engine.mixerAddGenerator(m_mixer, &loop->generator);
                if (q.handle != INVALID_STREAM)
                {
                    loop->set(std::max<std::int64_t>(0, clip->onsetMs));
                    q.loop = std::move(loop);
                    // War dieser Clip zuletzt der laufende Song, wird er neu
                    // gemeldet: seine Fassung kann seither eine andere sein
                    // (Titel, Laenge) — bei einer Datei aendert sich das nie.
                    if (q.key == m_running) m_running = {};
                }
            }
        }
        else
        {
            q.handle = engine.mixerAddSource(m_mixer, clip->file);
            if (q.handle != INVALID_STREAM)
            {
                q.durationMs = engine.getDurationMs(q.handle);
                engine.setSourcePositionMs(q.handle, static_cast<int>(std::max<std::int64_t>(0, clip->onsetMs)));
            }
        }
        sources.push_back(q);
    }
    for (const Source& q : m_sources)
        if (!q.taken && q.handle != INVALID_STREAM)
        {
            engine.mixerRemoveSource(q.handle);
            if (q.loop != nullptr)
            {
                discardJob(*q.loop);  // er laeuft aus, ohne dass jemand auf ihn wartet
                m_replaced.push_back({q.loop, kReplacedTicks});
            }
        }
    m_sources = std::move(sources);

    // --- je Stimme: Pegel, Stelle, laufen — und wer der laufende Song ist
    m_loopPositions.clear();
    const Clip* best = nullptr;
    const Source* bestSource = nullptr;
    double bestLevel = -1.0;
    std::int64_t bestPosition = 0;
    bool bestAtEnd = false;
    constexpr double kSame = 1e-6;
    for (std::size_t s = 0; s < voices.size(); ++s)
    {
        const Clip* clip = voices[s].clip;
        Source& q = m_sources[s];
        const std::int64_t voicePosition = voices[s].positionMs;
        const std::int64_t target = voices[s].targetMs;
        // Ist diese Stimme gesprungen (Lineal, Stop, ein Sprung im Song)? Ein
        // Schritt im Song, wie ihn kein Takt macht: rueckwaerts oder weit
        // voraus — bei stehender oder eben angelaufener Uhr jede Bewegung.
        // Der Umschlag der Schleife ist keiner: die Stimme des Endes laeuft
        // stetig weiter.
        const std::int64_t step = target - q.targetMs;
        bool jumped = running && ranLast ? (step < -kToleranceMs || step > kJumpMs)
                                            : step != 0;
        q.targetMs = target;
        if (q.handle == INVALID_STREAM) continue;
        // Toene, die im Hintergrund fertig wurden (Stufe 29e): jetzt umschalten
        if (q.loop != nullptr)
        {
            const double previous = q.loop->passMs;
            if (q.loop->check(m_discarded) && q.loop->passMs != previous) jumped = true;
            if (q.loop->replan || q.loop->frozenSeen != lumi::loop::frozenRevision())
            {
                // eine eingefrorene Wellenform fehlte (30f), oder eine liegt neu vor (30g)
                q.loop->replan = false;
                q.loop->build(engine, m_discarded);
            }
        }
        // Ein Loop, den das Loop-Panel offen hat, folgt dessen Fassung (L7 a):
        // geaendert hat sich nur etwas, wenn das Panel seit dem letzten Blick
        // gemeldet hat. Ist der Durchlauf danach anders lang (Tempo, Clips),
        // liegt dieselbe Stelle der Uhr woanders im Loop — dann wird gesetzt.
        if (q.loop != nullptr && lumi::loop::openVersion() != q.loop->seen)
        {
            q.loop->seen = lumi::loop::openVersion();
            lumi::loop::Loop fresh;
            if (lumi::loop::getOpenLoop(clip->file, fresh))
            {
                fresh.sanitize();
                if (!(fresh == q.loop->loop))
                {
                    const double previous = q.loop->passMs;
                    const bool tagsDifferent = !(fresh.tags == q.loop->loop.tags);
                    q.loop->loop = fresh;
                    q.loop->build(engine, m_discarded);
                    if (q.loop->passMs != previous) jumped = true;
                    // der laufende Song heisst jetzt anders: er wird neu gemeldet
                    if ((tagsDifferent || q.loop->passMs != previous) && q.key == m_running) m_running = {};
                }
            }
        }
        const auto deviationFrom = [&engine, &q](std::int64_t position) -> std::int64_t {
            return q.loop != nullptr ? q.loop->deviationFrom(position) : engine.getSourcePositionMs(q.handle) - position;
        };
        const auto setPosition = [&engine, &q](std::int64_t position) {
            if (q.loop != nullptr)
                q.loop->set(position);
            else
                engine.setSourcePositionMs(q.handle, static_cast<int>(position));
        };
        const std::int64_t imClip = voicePosition - clip->startMs;
        // im Vorlauf, oder der Song ist vor dem Ende seines Clips aus: die Quelle haelt
        const bool atEnd = q.durationMs > 0 && target >= q.durationMs;
        if (imClip < 0 || atEnd)
        {
            if (q.imClip)
            {
                engine.setSourcePaused(q.handle, true);
                q.imClip = false;
            }
            if (imClip < 0) continue;
        }
        // die Pegelkurve des Clips mal die Kurven der ganzen Komposition an der
        // Stelle der Stimme — MASTER und, nur fuer den Ton, AUDIO (S101)
        const double levelValue = clip->levelAt(imClip) * composition.audioLevelAt(voicePosition);
        if (!atEnd)
        {
            // zu hoeren ist der Pegel mal das Gain des Clips (S126, L1 a); den
            // laufenden Song bestimmt weiter die Pegelkurve allein (unten)
            const auto level = static_cast<float>(levelValue * clip->gainFactor());
            if (level != q.level)
            {
                engine.setVolume(q.handle, level);
                q.level = level;
            }
            const bool entering = !q.imClip;
            bool set = entering || jumped;
            if (!set && running && std::llabs(voicePosition - q.setAtMs) >= kGracePeriodMs)
            {
                const std::int64_t distance = deviationFrom(target);
                if (!q.hasBaseOffset)
                {
                    // Was die Engine als „zu hoeren" meldet, liegt um die Latenz
                    // der Ausgabe hinter der Uhr (gemessen S98: stetig etwa 45 ms
                    // am Geraet des Rechners; ueber Funk ein Vielfaches). Das ist
                    // der Grundabstand dieser Quelle, kein Davonlaufen.
                    q.baseOffsetMs = distance;
                    q.hasBaseOffset = true;
                }
                else if (std::llabs(distance - q.baseOffsetMs) > kToleranceMs)
                {
                    // die Quelle ist der Uhr davongelaufen (oder sie ihr)
                    set = true;
                    ++m_repositionCount;
                    if (m_repositionCount <= 200 || m_repositionCount % 50 == 0)
                        BasicLogger::logInfo("Composer: audio source realigned to the clock (" +
                                             std::to_string(distance - q.baseOffsetMs) + " ms off its usual " +
                                             std::to_string(q.baseOffsetMs) + " ms, " +
                                             QFileInfo(clip->file).fileName().toStdString() + ", " +
                                             std::to_string(m_repositionCount) + " so far)");
                }
            }
            if (set)
            {
                setPosition(target);
                q.setAtMs = voicePosition;
                q.hasBaseOffset = false;  // nach dem Setzen neu messen
            }
            if (entering)
            {
                engine.setSourcePaused(q.handle, false);
                q.imClip = true;
            }
        }
        // die Stellen je Loop fuer Panel und Editoren (S127, W2 a; S130, W8 a): jeder Clip,
        // mit seinem Pegel — wer der lauteste ist, rechnet `loopStellenMs`
        if (q.loop != nullptr) m_loopPositions.push_back({clip->file, q.loop->inPass(target), levelValue});
        // der laufende Song: der hoechste Wert der Pegelkurve; bei Gleichstand
        // der bisherige, sonst der oberste Kanal (der erste in der Liste)
        const bool same = best != nullptr && std::abs(levelValue - bestLevel) <= kSame;
        if (best == nullptr || (!same && levelValue > bestLevel) || (same && q.key == m_running))
        {
            best = clip;
            bestSource = &q;
            bestLevel = levelValue;
            bestPosition = target;
            bestAtEnd = atEnd;
        }
    }

    // --- haelt die Uhr, haelt der Mixer
    const bool mixerPlaying = engine.isPlaying(m_mixer);
    if (running && !mixerPlaying)
        engine.play(m_mixer);
    else if (!running && mixerPlaying)
        engine.pause(m_mixer);

    if (best != nullptr)
    {
        result.hasSong = true;
        // ein Loop zaehlt als laufender Song (Entscheid Patrik S109): seine
        // Laenge ist ein Durchlauf, seine Stelle die im laufenden Durchlauf
        const LoopSource* loop = bestSource->loop.get();
        result.songPositionMs =
            loop != nullptr ? static_cast<std::int64_t>(loop->inPass(bestPosition)) : bestPosition;
        result.songRunning = running && !bestAtEnd;
        if (!(bestSource->key == m_running))
        {
            m_running = bestSource->key;
            result.songChanged = true;
            result.song =
                loop != nullptr ? loop->alsSong() : readTrackInfo(engine, bestSource->handle, best->file);
            m_runningDurationMs = loop != nullptr ? result.song.durationMs : bestSource->durationMs;
        }
        result.songDurationMs = m_runningDurationMs;
    }

    // --- kein Song zu hoeren: liegt an der Stelle ein ausgeschalteter Ton-Clip
    //     (S130, Entscheid Patrik C1 c)? Der oberste Kanal zuerst, wie beim Song.
    const Clip* muted = nullptr;
    if (best == nullptr)
        for (const Channel& channel : composition.channels)
        {
            if (channel.art != ChannelKind::Audio || !channel.an) continue;
            const auto da = std::find_if(channel.clips.begin(), channel.clips.end(), [positionMs](const Clip& c) {
                return !c.an && c.startMs <= positionMs && positionMs < c.endMs;
            });
            if (da != channel.clips.end())
            {
                muted = &*da;
                break;
            }
        }
    if (muted == nullptr)
    {
        m_off = {};
        return result;
    }
    result.hasDisabled = true;
    if (!(keyOf(muted) == m_off))
    {
        m_off = keyOf(muted);
        result.disabledChanged = true;
        result.out = readDisabled(engine, muted->file);
        m_disabledDurationMs = result.out.durationMs;
        m_disabledIsLoop = isLoop(muted->file);
    }
    const std::int64_t target = muted->songPosition(positionMs - muted->startMs);
    result.disabledPositionMs = m_disabledIsLoop && m_disabledDurationMs > 0 ? target % m_disabledDurationMs : target;
    result.disabledDurationMs = m_disabledDurationMs;
    return result;
}

std::int64_t AudioRouting::positionInDisabled(const Composition& composition, double share) const
{
    if (m_off.startMs < 0 || m_disabledDurationMs <= 0) return -1;
    for (const Channel& channel : composition.channels)
    {
        if (channel.art != ChannelKind::Audio) continue;
        for (const Clip& c : channel.clips)
        {
            if (c.an || !(Key{c.file, c.startMs, c.onsetMs} == m_off)) continue;
            // wie im laufenden Song (bei einem Loop: im ersten Durchlauf des Clips)
            const auto imSong = static_cast<std::int64_t>(std::clamp(share, 0.0, 1.0) * m_disabledDurationMs);
            return std::clamp<std::int64_t>(c.startMs + (imSong - c.onsetMs), c.startMs, c.endMs - 1);
        }
    }
    return -1;
}

std::int64_t AudioRouting::positionInRunning(const Composition& composition, double share) const
{
    if (m_running.startMs < 0 || m_runningDurationMs <= 0) return -1;
    for (const Channel& channel : composition.channels)
    {
        if (channel.art != ChannelKind::Audio || !channel.an) continue;
        for (const Clip& c : channel.clips)
        {
            if (!c.an || !(Key{c.file, c.startMs, c.onsetMs} == m_running)) continue;
            const auto imSong = static_cast<std::int64_t>(std::clamp(share, 0.0, 1.0) * m_runningDurationMs);
            // was vor dem Einsatz oder hinter dem Ende des Clips laege, gibt es in der Komposition nicht
            return std::clamp<std::int64_t>(c.startMs + (imSong - c.onsetMs), c.startMs, c.endMs - 1);
        }
    }
    return -1;
}

std::int64_t AudioRouting::songStart(const Composition& composition, std::int64_t positionMs, bool before)
{
    // die eingeschalteten Songs aller eingeschalteten Audio-Kanaele, nach ihrem Anfang
    std::vector<Clip> clips;
    for (const Channel& channel : composition.channels)
        if (channel.art == ChannelKind::Audio && channel.an)
            std::copy_if(channel.clips.begin(), channel.clips.end(), std::back_inserter(clips),
                         [](const Clip& c) { return c.an; });
    std::stable_sort(clips.begin(), clips.end(),
                     [](const Clip& a, const Clip& b) { return a.startMs < b.startMs; });
    if (before)
    {
        for (const Clip& c : clips)
            if (c.startMs > positionMs) return c.startMs;
        return -1;
    }
    std::int64_t target = -1;
    for (const Clip& c : clips)
    {
        if (c.startMs > positionMs) break;
        // mitten im Song: an seinen Anfang; in seinen ersten Sekunden: zum Song davor
        const bool inside = positionMs < c.endMs;
        if (inside && positionMs - c.startMs <= kBackMs)
            return target >= 0 ? target : c.startMs;
        target = c.startMs;
    }
    return target;
}

}  // namespace lumi::composer
