/**
 * @file AudioRouting.cpp
 * @brief Composer: the audio channels in the mixer (stage C5b)
 */

#include "composer/AudioRouting.hpp"

#include "audio/AudioPlayer.hpp"  // readTrackInfo (seam N14)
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
// A loop as a source (S109, Loop_Konzept §4e)
// =============================================================================

struct AudioRouting::LoopSource
{
    lumi::loop::SoundGenerator generator;  ///< the source in the mixer; outlives it
    QString file;
    lumi::loop::Loop loop;               ///< sanitized — what is currently playing
    std::uint64_t seen = 0;           ///< `openVersion` at the last look into the loop panel
    std::shared_ptr<const lumi::loop::Sounds> sounds;
    QStringList soundNames;              ///< the sounds `sounds` belongs to
    std::uint64_t instruments = 0;       ///< `instrumentRevision()` when the sounds were loaded
    int rate = 0;
    double passMs = 0.0;            ///< one pass as the sound generator plays it
    /// Computes tones that were not in the cache (stage 29e) — for `jobNames`.
    std::unique_ptr<lumi::loop::ToneJob> job;
    QStringList jobNames;
    std::uint64_t jobInstruments = 0;
    lumi::loop::Frozen jobFrozen;  ///< the frozen clips for `jobNames` (stage 30f)
    /// A frozen waveform could not be loaded (30f): plan again on the next timer
    /// tick — its clip then plays live.
    bool replan = false;
    /// `frozenRevision()` at the last planning (stage 30g): if a waveform has newly appeared or
    /// gone away, planning is done again — even if the loop has not changed.
    std::uint64_t frozenSeen = 0;
    /// It plays with gaps: what was missing is silent until the job is done
    /// (H2 a, TV7 a D). Otherwise the previous program sounds during the job (C).
    bool incomplete = false;

    /// Get the loop: the version the loop panel has open (even the unsaved one,
    /// L7 a) — otherwise the file. false = not a loop.
    bool read()
    {
        seen = lumi::loop::openVersion();
        lumi::loop::Loop fresh;
        if (!lumi::loop::getOpenLoop(file, fresh) && !lumi::loop::loadLoop(file, fresh)) return false;
        fresh.sanitize();
        loop = fresh;
        return true;
    }

    /// Translate the loop and hand it to the sound generator; the sounds are
    /// reloaded only if the sounds of the tracks have changed. Since stage 29e
    /// through a tone job: what is in the tone cache, immediately — the rest in
    /// the background. Until it is there, the previous program sounds (C); if
    /// there was none, the clip plays without the missing notes (D).
    /// `discarded`: where a superseded job goes to run out.
    void build(IAudioEngine& engine, std::vector<std::unique_ptr<lumi::loop::ToneJob>>& discarded)
    {
        rate = engine.getSampleRate();
        frozenSeen = lumi::loop::frozenRevision();
        // the strings of the instruments (stage 23b): the same info for names and program
        const lumi::loop::InstrumentLookup strings = lumi::loop::instrumentInfo();
        // frozen clips (stage 30f) play their waveform if it exists for the current fingerprint
        const lumi::loop::Frozen frozen = lumi::loop::frozenOf(loop, rate, strings);
        const QStringList names = loop.soundNames(strings, frozen);
        // also if an instrument file has been saved again
        const std::uint64_t version = lumi::loop::instrumentRevision();
        const auto discard = [&discarded](std::unique_ptr<lumi::loop::ToneJob>& a) {
            if (a == nullptr) return;
            a->abort();
            discarded.push_back(std::move(a));
        };
        // do the sounds belong to these names? Only then does a new program fit them —
        // `plane` looks them up by the names of the loop (S144: otherwise a voice would play a
        // foreign sound until the end of the job, or be silent)
        bool fits = sounds != nullptr && names == soundNames;
        if (sounds != nullptr && names == soundNames && version == instruments)
            discard(job);  // the same sounds: a running job is superseded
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
                // D: nothing to play yet — what was in the cache already sounds, the rest is silent
                if (sounds == nullptr)
                {
                    sounds = std::make_shared<const lumi::loop::Sounds>(fresh->sounds());
                    incomplete = true;
                    fits = true;  // the sounds of these names, with gaps
                }
                fresh->start();
                job = std::move(fresh);
                jobNames = names;
                jobInstruments = version;
                jobFrozen = frozen;
            }
        }
        // C: the sounds belong to an earlier version — the previous program sounds until the
        // job is done (`check`)
        if (!fits) return;
        const auto program = lumi::loop::buildProgram(loop, rate, sounds, strings, frozen);
        passMs = rate > 0 ? 1000.0 * static_cast<double>(program->procedure.passFrames) / rate : 0.0;
        generator.setProgram(program);
    }

    /// If the job is done, translate again with its sounds (per timer tick).
    /// true = switched over.
    bool check(std::vector<std::unique_ptr<lumi::loop::ToneJob>>& discarded)
    {
        if (job == nullptr || !job->done()) return false;
        setSounds(job->sounds(), jobNames, jobInstruments);
        job->abort();  // done: its threads are just running out
        discarded.push_back(std::move(job));
        // if a frozen waveform is missing, its clip is silent until the next timer tick (30f)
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

    /// The position in the pass for a position in the loop (it repeats).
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

    /// How far the sound generator is off the position — measured in a circle:
    /// shortly before the end of the pass is close to its start.
    [[nodiscard]] std::int64_t deviationFrom(std::int64_t targetMs) const
    {
        if (passMs <= 0.0 || rate <= 0) return 0;
        const double actual = 1000.0 * static_cast<double>(generator.positionInPass()) / rate;
        double distance = actual - inPass(targetMs);
        if (distance > passMs / 2.0) distance -= passMs;
        if (distance < -passMs / 2.0) distance += passMs;
        return std::llround(distance);
    }

    /// The loop as the running song: its tags, without a title the file name; the
    /// length is one pass.
    [[nodiscard]] TrackInfo asSong() const
    {
        // the same as in the Loop panel (S127, 7a); the length is that of the sound generator
        TrackInfo song = lumi::loop::loopAsSong(loop, file, rate);
        song.durationMs = static_cast<int>(std::lround(passMs));
        return song;
    }
};

namespace
{
/// The sound generator of a removed source lives on for this many timer ticks.
constexpr int kReplacedTicks = 4;

/// Title, artist and length of a disabled audio clip (S130, C1 c) — the same that
/// the Player panel would show if it were playing. It has no source in the mixer:
/// a file is opened briefly for this, a loop is read.
TrackInfo readDisabled(IAudioEngine& engine, const QString& file)
{
    if (isLoop(file))
    {
        lumi::loop::Loop loop;
        if (lumi::loop::getOpenLoop(file, loop) || lumi::loop::loadLoop(file, loop))
        {
            loop.sanitize();
            return lumi::loop::loopAsSong(loop, file, engine.getSampleRate());
        }
    }
    else if (const AudioStreamHandle h = engine.createStream(file); h != INVALID_STREAM)
    {
        TrackInfo song = readTrackInfo(engine, h, file);
        engine.freeStream(h);
        return song;
    }
    TrackInfo song;  // not readable: the name of the file, as on the timeline
    song.filePath = file;
    song.title = QFileInfo(file).completeBaseName();
    return song;
}
}  // namespace

bool AudioRouting::apply(IAudioEngine& engine, IAudioPlayer& player)
{
    if (isLeading()) return true;
    const AudioStreamHandle mixer = engine.createMixer();
    if (mixer == INVALID_STREAM) return false;  // the engine has no mixer
    m_engine = &engine;
    m_player = &player;
    m_mixer = mixer;
    // the player is silent and the playlist rests: without it nothing continues by
    // itself at the end of the track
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
    // the sound generators of the loops live until the mixer is gone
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
    // the loudest by the rule of the running song (W2 a): on a tie the first one
    constexpr double kSame = 1e-6;
    std::size_t loudest = 0;
    for (std::size_t i = 1; i < matches.size(); ++i)
        if (matches[i].level > matches[loudest].level + kSame) loudest = i;
    std::rotate(matches.begin(), matches.begin() + static_cast<std::ptrdiff_t>(loudest),
                matches.begin() + static_cast<std::ptrdiff_t>(loudest) + 1);
    // the softer ones after it, the louder first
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

    // --- the player is silent; its volume and its mute apply to the whole mixer
    if (m_player->isPlaying())
    {
        m_player->pause();
        result.playerHalted = true;
    }
    // Volume and mute of the player — and its level (seam N17): this way the mute
    // for announcements also applies when the Composer controls the audio (S101)
    const float loudness = m_player->isMuted() ? 0.0f : m_player->volume() * m_player->level();
    if (loudness != m_loudness)
    {
        engine.setVolume(m_mixer, loudness);
        m_loudness = loudness;
    }
    // the limiter of the composition (G4b a, S127): passed to the mixer only on a
    // change — an engine without a limiter answers false, then it stays at the attempt
    const int limiter = composition.limiter ? 1 : 0;
    if (limiter != m_limiter)
    {
        engine.setMixerLimiter(m_mixer, composition.limiter);
        m_limiter = limiter;
    }

    const bool ranLast = m_ranLast;
    m_ranLast = running;

    // --- jobs that have run out (stage 29e): one that rests no longer blocks
    std::erase_if(m_discarded, [](const std::unique_ptr<lumi::loop::ToneJob>& a) { return a->isResting(); });

    // --- sound generators whose source went away a few timer ticks ago: now they may go
    for (Replaced& a : m_replaced) --a.bars;
    m_replaced.erase(std::remove_if(m_replaced.begin(), m_replaced.end(),
                                     [](const Replaced& a) { return a.bars <= 0; }),
                      m_replaced.end());

    // --- the voices of this timer tick: every audio clip that is playing or about to
    //     start, at its position on the timeline. Outside the loop that is the
    //     position of the clock; in the window of the overlap (S99) the clips of the
    //     rear position are added, and before the wrap-around the first ones of the
    //     next round (in the pre-roll, at a position before zero).
    struct Voice
    {
        const Clip* clip;
        std::int64_t positionMs;  ///< its position on the timeline
        std::int64_t targetMs;    ///< the position in the song that is heard there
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
                *front = voice(clip, loopStream.secondMs);  // without a second source it plays out its end
        }
    }
    if (loopStream.wrapInMs >= 0 && loopStream.wrapInMs <= kPreRollMs)
    {
        for (const Clip* clip : composition.audioClipsAt(-loopStream.wrapInMs, kPreRollMs))
            if (has(clip) == voices.end() || composition.songsOverlap)
                voices.push_back(voice(clip, -loopStream.wrapInMs));
    }

    // --- assign the sources of the mixer to the voices. A source stays with the
    //     voice of its clip whose position in the song is closest to it: this way
    //     the running source keeps playing the end at the wrap-around, and the start
    //     gets a fresh one — nothing is repositioned for it.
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
    std::vector<Source> sources;  // afterwards: sources[i] belongs to voices[i]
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
        // if it cannot be opened, the entry stays: one attempt, then silence
        if (isLoop(clip->file))
        {
            // a loop: its own sound generator in the mixer (attached stopped).
            // It has no song length — `durationMs` stays 0, it never ends.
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
                    // If this clip was the running song most recently, it is reported
                    // again: its version may have changed since then (title, length) —
                    // with a file that never changes.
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
                discardJob(*q.loop);  // it runs out without anyone waiting for it
                m_replaced.push_back({q.loop, kReplacedTicks});
            }
        }
    m_sources = std::move(sources);

    // --- per voice: level, position, running — and which one is the running song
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
        // Has this voice jumped (ruler, Stop, a jump in the song)? A step in the
        // song that no timer tick makes: backward or far ahead — with the clock
        // stopped or just started, any movement. The wrap-around of the loop is
        // not one: the voice of the end keeps running continuously.
        const std::int64_t step = target - q.targetMs;
        bool jumped = running && ranLast ? (step < -kToleranceMs || step > kJumpMs)
                                            : step != 0;
        q.targetMs = target;
        if (q.handle == INVALID_STREAM) continue;
        // tones that were finished in the background (stage 29e): switch over now
        if (q.loop != nullptr)
        {
            const double previous = q.loop->passMs;
            if (q.loop->check(m_discarded) && q.loop->passMs != previous) jumped = true;
            if (q.loop->replan || q.loop->frozenSeen != lumi::loop::frozenRevision())
            {
                // a frozen waveform was missing (30f), or one has newly appeared (30g)
                q.loop->replan = false;
                q.loop->build(engine, m_discarded);
            }
        }
        // A loop the loop panel has open follows its version (L7 a): something has
        // changed only if the panel has sent a notification since the last look. If
        // the pass has a different length afterwards (tempo, clips), the same position
        // of the clock lies elsewhere in the loop — then it is repositioned.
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
                    // the running song now has a different name: it is reported again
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
        const std::int64_t inClip = voicePosition - clip->startMs;
        // in the pre-roll, or the song is over before the end of its clip: the source holds
        const bool atEnd = q.durationMs > 0 && target >= q.durationMs;
        if (inClip < 0 || atEnd)
        {
            if (q.inClip)
            {
                engine.setSourcePaused(q.handle, true);
                q.inClip = false;
            }
            if (inClip < 0) continue;
        }
        // the level curve of the clip times the curves of the whole composition at the
        // position of the voice — MASTER and, for the audio only, AUDIO (S101)
        const double levelValue = clip->levelAt(inClip) * composition.audioLevelAt(voicePosition);
        if (!atEnd)
        {
            // what is heard is the level times the gain of the clip (S126, L1 a); the
            // running song is still determined by the level curve alone (below)
            const auto level = static_cast<float>(levelValue * clip->gainFactor());
            if (level != q.level)
            {
                engine.setVolume(q.handle, level);
                q.level = level;
            }
            const bool entering = !q.inClip;
            bool set = entering || jumped;
            if (!set && running && std::llabs(voicePosition - q.setAtMs) >= kGracePeriodMs)
            {
                const std::int64_t distance = deviationFrom(target);
                if (!q.hasBaseOffset)
                {
                    // What the engine reports as "heard" lies behind the clock by the
                    // latency of the output (measured S98: steadily about 45 ms on the
                    // computer's device; many times that over wireless). That is the base
                    // distance of this source, not a drift.
                    q.baseOffsetMs = distance;
                    q.hasBaseOffset = true;
                }
                else if (std::llabs(distance - q.baseOffsetMs) > kToleranceMs)
                {
                    // the source has run away from the clock (or the clock from it)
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
                q.hasBaseOffset = false;  // measure again after repositioning
            }
            if (entering)
            {
                engine.setSourcePaused(q.handle, false);
                q.inClip = true;
            }
        }
        // the positions per loop for panel and editors (S127, W2 a; S130, W8 a): every clip,
        // with its level — which one is the loudest is computed by `loopPositionsMs`
        if (q.loop != nullptr) m_loopPositions.push_back({clip->file, q.loop->inPass(target), levelValue});
        // the running song: the highest value of the level curve; on a tie the previous
        // one, otherwise the top channel (the first in the list)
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

    // --- if the clock holds, the mixer holds
    const bool mixerPlaying = engine.isPlaying(m_mixer);
    if (running && !mixerPlaying)
        engine.play(m_mixer);
    else if (!running && mixerPlaying)
        engine.pause(m_mixer);

    if (best != nullptr)
    {
        result.hasSong = true;
        // a loop counts as a running song (decision Patrik S109): its length is one
        // pass, its position the one in the current pass
        const LoopSource* loop = bestSource->loop.get();
        result.songPositionMs =
            loop != nullptr ? static_cast<std::int64_t>(loop->inPass(bestPosition)) : bestPosition;
        result.songRunning = running && !bestAtEnd;
        if (!(bestSource->key == m_running))
        {
            m_running = bestSource->key;
            result.songChanged = true;
            result.song =
                loop != nullptr ? loop->asSong() : readTrackInfo(engine, bestSource->handle, best->file);
            m_runningDurationMs = loop != nullptr ? result.song.durationMs : bestSource->durationMs;
        }
        result.songDurationMs = m_runningDurationMs;
    }

    // --- no song to be heard: is there a disabled audio clip at the position
    //     (S130, decision Patrik C1 c)? The top channel first, as with the song.
    const Clip* muted = nullptr;
    if (best == nullptr)
        for (const Channel& channel : composition.channels)
        {
            if (channel.kind != ChannelKind::Audio || !channel.on) continue;
            const auto present = std::find_if(channel.clips.begin(), channel.clips.end(), [positionMs](const Clip& c) {
                return !c.on && c.startMs <= positionMs && positionMs < c.endMs;
            });
            if (present != channel.clips.end())
            {
                muted = &*present;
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
        if (channel.kind != ChannelKind::Audio) continue;
        for (const Clip& c : channel.clips)
        {
            if (c.on || !(Key{c.file, c.startMs, c.onsetMs} == m_off)) continue;
            // as in the running song (for a loop: in the first pass of the clip)
            const auto inSong = static_cast<std::int64_t>(std::clamp(share, 0.0, 1.0) * m_disabledDurationMs);
            return std::clamp<std::int64_t>(c.startMs + (inSong - c.onsetMs), c.startMs, c.endMs - 1);
        }
    }
    return -1;
}

std::int64_t AudioRouting::positionInRunning(const Composition& composition, double share) const
{
    if (m_running.startMs < 0 || m_runningDurationMs <= 0) return -1;
    for (const Channel& channel : composition.channels)
    {
        if (channel.kind != ChannelKind::Audio || !channel.on) continue;
        for (const Clip& c : channel.clips)
        {
            if (!c.on || !(Key{c.file, c.startMs, c.onsetMs} == m_running)) continue;
            const auto inSong = static_cast<std::int64_t>(std::clamp(share, 0.0, 1.0) * m_runningDurationMs);
            // what would lie before the onset or beyond the end of the clip does not exist in the composition
            return std::clamp<std::int64_t>(c.startMs + (inSong - c.onsetMs), c.startMs, c.endMs - 1);
        }
    }
    return -1;
}

std::int64_t AudioRouting::songStart(const Composition& composition, std::int64_t positionMs, bool before)
{
    // the enabled songs of all enabled audio channels, by their start
    std::vector<Clip> clips;
    for (const Channel& channel : composition.channels)
        if (channel.kind == ChannelKind::Audio && channel.on)
            std::copy_if(channel.clips.begin(), channel.clips.end(), std::back_inserter(clips),
                         [](const Clip& c) { return c.on; });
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
        // in the middle of the song: to its start; in its first seconds: to the song before it
        const bool inside = positionMs < c.endMs;
        if (inside && positionMs - c.startMs <= kBackMs)
            return target >= 0 ? target : c.startMs;
        target = c.startMs;
    }
    return target;
}

}  // namespace lumi::composer
