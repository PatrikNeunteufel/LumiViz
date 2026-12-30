/**
 * @file LoopPlayer.cpp
 * @brief Loop: a loop plays alone, without a composer (stage 5b; tones in the background since stage 29d)
 */

#include "loop/LoopPlayer.hpp"

#include "audio/IAudioPlayer.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lumi::loop
{

namespace
{

LoopPlayer* g_playingInstance = nullptr;

/// LS2-1 a (S253): this much margin is added to the estimated remaining time of a tone before it counts as in time.
constexpr double kAheadMargin = 1.2;
constexpr double kNever = std::numeric_limits<double>::infinity();

/// S276: the frame in the pass for a position in steps — with a tempo lane via the timeline like the compute core
/// (SPT-3), without one `step * stepFrames` as before.
double frameOfStep(const std::vector<TempoPoint>& tempo, double bpm, int perBeat, int rate, double stepFrames,
                       double step)
{
    if (tempo.empty() || rate <= 0 || bpm <= 0.0 || perBeat <= 0) return step * stepFrames;
    return TempoMap(bpm, perBeat, tempo).frameAt(step, rate);
}

/// Decode via the engine (TV3 a) — on the threads of a job.
Decoder decoderOf(IAudioEngine& engine)
{
    return [&engine](const QString& file, int rate, double maxSeconds) { return engine.decodeStereo(file, rate, maxSeconds); };
}

}  // namespace

LoopPlayer::LoopPlayer(Priority priority) : m_priority(std::move(priority))
{
    m_loop.sanitize();
}

LoopPlayer::~LoopPlayer()
{
    stop(false);
    // the threads of the jobs end here — before the engine (Bootstrap_Integration.md §6.7)
    m_aheadJob.reset();
    m_discarded.clear();
}

LoopPlayer* LoopPlayer::playingInstance()
{
    return g_playingInstance;
}

AudioStreamHandle audioMixer()
{
    return g_playingInstance != nullptr ? g_playingInstance->mixer() : INVALID_STREAM;
}

void LoopPlayer::setLoop(const Loop& loop)
{
    m_loop = loop;
    m_loop.sanitize();
    m_jobOnsets.procedure.reset();  // S323: planned for the loop as it was
    m_aheadOnsets.procedure.reset();
    if (isPlaying()) loadProgram(false);
}

LoopPlayer::SoundSet LoopPlayer::currentSet(int rate) const
{
    // the strings of the instruments (stage 23b): the same info for names and program;
    // a newly saved instrument file gives different tones; frozen clips (stage 30f)
    // play their waveform if it is available for the current fingerprint
    const InstrumentLookup strings = instrumentInfo();
    Frozen frozen = frozenOf(m_loop, rate, strings);
    QStringList names = m_loop.soundNames(strings, frozen);
    return {std::move(names), rate, instrumentRevision(), std::move(frozen)};
}

LoopPlayer::Onsets LoopPlayer::onsetsOf(const SoundSet& set) const
{
    Onsets e;
    e.procedure = std::make_shared<const Procedure>(plane(m_loop, set.rate, instrumentInfo(), set.frozen));
    const Procedure& procedure = *e.procedure;
    e.pass = procedure.passFrames;
    e.stepFrames = procedure.stepFrames;
    e.tempo = procedure.tempo;
    e.bpm = procedure.bpm;
    e.stepsPerBeat = procedure.stepsPerBeat;
    e.rate = procedure.rate;
    e.leads.assign(static_cast<std::size_t>(set.names.size()), 0.0);
    if (procedure.soundNames != set.names)
    {
        // not the same names (should not happen): wait for all of them as under H2 a
        e.frames.assign(static_cast<std::size_t>(set.names.size()), 0.0);
        return e;
    }
    e.frames.assign(static_cast<std::size_t>(set.names.size()), kNever);
    for (const Voice& voice : procedure.voices)
        if (voice.sound >= 0 && !voice.strikes.empty())
        {
            double& f = e.frames[static_cast<std::size_t>(voice.sound)];
            f = std::min(f, static_cast<double>(voice.strikes.front().frame));
            double& lead = e.leads[static_cast<std::size_t>(voice.sound)];
            lead = std::max(lead, static_cast<double>(voice.lead));
        }
    return e;
}

std::unique_ptr<ToneJob> LoopPlayer::newJob(const SoundSet& set, IAudioEngine& engine, Onsets& onset) const
{
    auto job = std::make_unique<ToneJob>(set.names, set.rate, decoderOf(engine));
    onset = onsetsOf(set);
    std::vector<double> needed = onset.frames;  // LS2 a: what sounds first is computed first
    for (std::size_t i = 0; i < needed.size(); ++i) needed[i] = std::max(0.0, needed[i] - onset.leads[i]);
    job->setSequence(needed);
    return job;
}

std::optional<double> LoopPlayer::fromStart(std::size_t i) const
{
    if (i >= m_jobOnsets.frames.size() || !std::isfinite(m_jobOnsets.frames[i])) return std::nullopt;
    const double e = m_jobOnsets.frames[i];
    const auto d = static_cast<double>(m_jobOnsets.pass);
    const double lead = m_jobOnsets.leads[i];
    if (d <= 0.0) return std::max(0.0, e - lead);
    return std::max(0.0, std::fmod(e - static_cast<double>(m_startFrame) + d, d) - lead);
}

bool LoopPlayer::safelyAhead(const ToneJob::Estimate& s) const
{
    const double rate = std::max(1, m_jobSet.rate);
    for (std::size_t i = 0; i < s.endS.size(); ++i)
    {
        const std::optional<double> from = fromStart(i);
        if (!from) continue;                 // never needed
        if (!s.endS[i]) return false;      // cannot be estimated yet
        if (*s.endS[i] > 0.0 && *s.endS[i] * kAheadMargin > *from / rate) return false;
    }
    return true;
}

const Procedure& LoopPlayer::plannedForJob()
{
    if (m_jobOnsets.procedure == nullptr)
        m_jobOnsets.procedure =
            std::make_shared<const Procedure>(plane(m_loop, m_jobSet.rate, instrumentInfo(), m_jobSet.frozen));
    return *m_jobOnsets.procedure;
}

void LoopPlayer::playAhead(const ToneJob::Estimate& s)
{
    // the limit: the first onset of a tone that is not there yet
    std::int64_t to = std::numeric_limits<std::int64_t>::max();
    for (std::size_t i = 0; i < s.endS.size(); ++i)
    {
        if (s.endS[i] && *s.endS[i] <= 0.0) continue;  // done
        if (const std::optional<double> from = fromStart(i)) to = std::min(to, m_startFrame + static_cast<std::int64_t>(std::floor(*from)));
    }
    auto sounds = std::make_shared<const Sounds>(m_job->soundsSoFar());
    m_generator.setProgram(buildProgram(m_loop, plannedForJob(), std::move(sounds), to));
}

void LoopPlayer::checkAhead()
{
    if (m_job == nullptr || m_job->done() || !(m_isWaiting || m_partial)) return;  // done: `switchOver`
    const int doneCount = m_job->doneCount();
    if (m_isWaiting)
    {
        const ToneJob::Estimate s = m_job->estimate();
        if (!safelyAhead(s)) return;
        // LS2 a: safely ahead — play what is there from the start position on
        m_isWaiting = false;
        m_partial = true;
        const Onsets& e = m_jobOnsets;
        std::int64_t start = std::llround(
            frameOfStep(e.tempo, e.bpm, e.stepsPerBeat, e.rate, e.stepFrames, std::max(0.0, m_startStep)));
        if (m_jobOnsets.pass > 0) start %= m_jobOnsets.pass;
        m_startFrame = start;
        playAhead(m_job->estimate());
        m_generator.setPosition(m_startFrame);
        m_partialDoneCount = doneCount;
        return;
    }
    if (doneCount != m_partialDoneCount)
    {
        playAhead(m_job->estimate());
        m_partialDoneCount = doneCount;
    }
}

double LoopPlayer::preparationShare() const
{
    return m_job != nullptr ? m_job->estimate().share : 1.0;
}

std::optional<double> LoopPlayer::preparationRemainingS() const
{
    return m_job != nullptr ? m_job->estimate().restS : std::nullopt;
}

bool LoopPlayer::isHalted() const
{
    if (!isPlayingAhead()) return false;
    const std::shared_ptr<const Program> p = m_generator.program();
    return p != nullptr && m_generator.position() >= p->readyUntil;
}

bool LoopPlayer::takeSounds(ToneJob& job, const SoundSet& set)
{
    m_report = job.report();
    Sounds sounds = job.sounds();
    if (frozenMissing(set.names, sounds))
    {
        // a waveform could not be read (30f): plan again, the clip plays live
        m_sounds.reset();
        m_set = {};
        return false;
    }
    m_sounds = std::make_shared<const Sounds>(std::move(sounds));
    m_set = set;
    return true;
}

void LoopPlayer::discard(std::unique_ptr<ToneJob>& job)
{
    if (job == nullptr) return;
    job->abort();
    m_discarded.push_back(std::move(job));
}

void LoopPlayer::cleanUp()
{
    // one that is at rest no longer blocks on destruction
    std::erase_if(m_discarded, [](const std::unique_ptr<ToneJob>& a) { return a->isResting(); });
}

void LoopPlayer::loadProgram(bool fromStart)
{
    // the limiter on the mixer of the loop (27e-3, LL7 a): as the loop says
    m_engine->setMixerLimiter(m_mixer, m_loop.limiter);
    m_frozenSeen = frozenRevision();
    const int rate = m_engine->getSampleRate();
    const SoundSet set = currentSet(rate);
    if (m_sounds != nullptr && set == m_set)
    {
        // the same sounds: the program right away, a running job is obsolete
        discard(m_job);
        m_isWaiting = false;
        m_partial = false;
        m_generator.setProgram(buildProgram(m_loop, rate, m_sounds, instrumentInfo(), m_set.frozen));
        return;
    }
    if (m_job == nullptr || !(m_jobSet == set))
    {
        discard(m_job);
        if (m_aheadJob != nullptr && m_aheadSet == set)
        {
            // what is being computed ahead is exactly this: adopt it instead of starting anew
            m_job = std::move(m_aheadJob);
            m_jobOnsets = std::move(m_aheadOnsets);
        }
        else
        {
            Onsets onset;
            std::unique_ptr<ToneJob> job = newJob(set, *m_engine, onset);
            if (job->fromCache())
            {
                // TV6 a: everything in memory — immediately, without the background (a frozen
                // waveform then comes from memory: `takeSounds` succeeds)
                (void)takeSounds(*job, set);
                m_isWaiting = false;
                m_partial = false;
                m_generator.setProgram(buildProgram(m_loop, rate, m_sounds, instrumentInfo(), m_set.frozen));
                return;
            }
            job->start();
            m_job = std::move(job);
            m_jobOnsets = std::move(onset);
        }
        m_jobSet = set;
        m_partialDoneCount = -1;  // if it plays ahead, it supplies the sounds of the new job as they arrive
    }
    if (fromStart)
    {
        // silent until the tones are there (H2 a); the old program belonged to another loop
        m_generator.setProgram(nullptr);
        m_isWaiting = true;
        m_partial = false;
        m_startStep = 0.0;
    }
    if (m_partial) m_partialDoneCount = -1;  // the loop has changed: rebuild the ahead program
    switchOver();  // maybe it is already done
}

void LoopPlayer::switchOver()
{
    if (m_job == nullptr || !m_job->done()) return;
    const bool taken = takeSounds(*m_job, m_jobSet);
    discard(m_job);  // done: its threads are just finishing
    if (!taken)
    {
        // a frozen waveform was missing (30f): plan again — `frozenOf` no longer names its
        // clip, it plays live; until then what was sounding keeps sounding
        const bool wasWaiting = m_isWaiting;
        loadProgram(false);
        if (wasWaiting && !m_isWaiting)
        {
            // right away from memory: start, as after waiting
            m_generator.setPosition(0);
            if (m_startStep > 0.0) (void)jumpTo(m_startStep);
        }
        return;
    }
    m_generator.setProgram(buildProgram(m_loop, plannedForJob(), m_sounds));  // `m_set` is now the set of the job
    m_partial = false;  // LS2 a: everything there — continue without a limit, the position stays
    if (m_isWaiting)
    {
        m_isWaiting = false;
        m_generator.setPosition(0);
        if (m_startStep > 0.0) (void)jumpTo(m_startStep);
    }
}

bool LoopPlayer::start(IAudioEngine& engine, IAudioPlayer& player)
{
    if (!mayPlay()) return false;
    if (isPlaying())
    {
        m_generator.setPosition(0);
        m_startStep = 0.0;
        return true;
    }
    // there is only one audio output: another loop player hands it over
    if (g_playingInstance != nullptr) g_playingInstance->stop(false);

    const AudioStreamHandle mixer = engine.createMixer();
    if (mixer == INVALID_STREAM) return false;
    const AudioStreamHandle source = engine.mixerAddGenerator(mixer, &m_generator);
    if (source == INVALID_STREAM)
    {
        engine.freeStream(mixer);
        return false;
    }
    m_engine = &engine;
    m_player = &player;
    m_mixer = mixer;
    m_source = source;
    m_playerWasPlaying = player.isPlaying();
    if (m_playerWasPlaying) player.pause();
    m_loudness = -1.0f;
    g_playingInstance = this;

    loadProgram(true);
    if (!m_isWaiting) m_generator.setPosition(0);
    bar();  // the volume is set before the first block can be heard
    engine.setSourcePaused(m_source, false);
    engine.play(m_mixer);
    return true;
}

void LoopPlayer::preload(IAudioEngine& engine)
{
    if (isPlaying()) return;
    const SoundSet set = currentSet(engine.getSampleRate());
    if ((m_sounds != nullptr && set == m_set) || (m_aheadJob != nullptr && m_aheadSet == set)) return;
    discard(m_aheadJob);
    Onsets onset;
    std::unique_ptr<ToneJob> job = newJob(set, engine, onset);
    if (job->fromCache())
    {
        (void)takeSounds(*job, set);
        return;
    }
    job->start();
    m_aheadJob = std::move(job);
    m_aheadSet = set;
    m_aheadOnsets = std::move(onset);
}

void LoopPlayer::waitForTones()
{
    if (m_job == nullptr) return;
    m_job->wait();
    switchOver();
}

void LoopPlayer::stop(bool playerResumes)
{
    if (!isPlaying()) return;
    discard(m_job);
    m_isWaiting = false;
    m_partial = false;
    m_engine->mixerRemoveSource(m_source);
    m_engine->freeStream(m_mixer);
    IAudioPlayer* player = m_player;
    const bool advance = playerResumes && m_playerWasPlaying;
    m_engine = nullptr;
    m_player = nullptr;
    m_mixer = INVALID_STREAM;
    m_source = INVALID_STREAM;
    m_playerWasPlaying = false;
    if (g_playingInstance == this) g_playingInstance = nullptr;
    if (advance) player->play();
}

void LoopPlayer::bar()
{
    cleanUp();
    if (m_aheadJob != nullptr && m_aheadJob->done())
    {
        // computed ahead: the sounds are ready for the next Play
        (void)takeSounds(*m_aheadJob, m_aheadSet);  // if a waveform was missing: Play plans again
        discard(m_aheadJob);
    }
    if (!isPlaying()) return;
    if (!mayPlay())
    {
        // the composer has taken over: it now controls the player as well
        stop(false);
        return;
    }
    switchOver();
    checkAhead();  // LS2 a: start earlier, supply the rest ahead
    // a frozen waveform has become available or gone (stage 30g): plan again
    if (isPlaying() && m_frozenSeen != frozenRevision()) loadProgram(false);
    // the player is silent; its volume, its mute and its level apply
    // to the mixer of the loop
    if (m_player->isPlaying()) m_player->pause();
    const float loudness = m_player->isMuted() ? 0.0f : m_player->volume() * m_player->level();
    if (loudness != m_loudness)
    {
        m_engine->setVolume(m_mixer, loudness);
        m_loudness = loudness;
    }
}

bool LoopPlayer::jumpTo(double step)
{
    if (!isPlaying()) return false;
    if (m_isWaiting)
    {
        // no program yet: it starts there once the tones are there
        m_startStep = std::max(0.0, step);
        return true;
    }
    const std::shared_ptr<const Program> program = m_generator.program();
    if (program == nullptr || program->procedure.stepFrames <= 0.0) return false;
    const Procedure& a = program->procedure;
    std::int64_t frame =
        std::llround(frameOfStep(a.tempo, a.bpm, a.stepsPerBeat, a.rate, a.stepFrames, std::max(0.0, step)));
    if (program->procedure.passFrames > 0) frame %= program->procedure.passFrames;
    if (m_partial && m_job != nullptr)
    {
        // LS2 a: when playing ahead the limit applies from the new position
        m_startFrame = frame;
        playAhead(m_job->estimate());
    }
    m_generator.setPosition(frame);
    return true;
}

double LoopPlayer::positionSteps() const
{
    if (!isPlaying()) return 0.0;
    const std::shared_ptr<const Program> program = m_generator.program();
    if (program == nullptr || program->procedure.stepFrames <= 0.0) return 0.0;
    const Procedure& a = program->procedure;
    const auto frame = static_cast<double>(m_generator.positionInPass());
    // S276: with a tempo lane via the timeline (ComputeCore.hpp, `Procedure::tempo`) — otherwise the marker ran too
    // slowly in the faster part of the Guilmant and jumped to the start at three quarters of the lanes
    if (a.tempo.empty() || a.rate <= 0) return frame / a.stepFrames;
    return a.timeline().stepAtMs(frame * 1000.0 / a.rate);
}

}  // namespace lumi::loop
