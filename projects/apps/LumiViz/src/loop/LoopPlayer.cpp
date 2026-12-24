/**
 * @file Spieler.cpp
 * @brief Loop: ein Loop spielt allein, ohne Composer (Stufe 5b; Toene im Hintergrund seit Stufe 29d)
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

/// LS2-1 a (S253): auf die geschaetzte Restzeit eines Tons kommt so viel Zuschlag, bevor er als rechtzeitig gilt.
constexpr double kAheadMargin = 1.2;
constexpr double kNever = std::numeric_limits<double>::infinity();

/// S276: der Frame im Durchlauf zu einer Stelle in Schritten — mit Tempo-Spur ueber die Zeitachse wie der Rechenkern
/// (SPT-3), ohne `schritt * schrittFrames` wie bisher.
double frameOfStep(const std::vector<TempoPoint>& tempo, double bpm, int perBeat, int rate, double stepFrames,
                       double step)
{
    if (tempo.empty() || rate <= 0 || bpm <= 0.0 || perBeat <= 0) return step * stepFrames;
    return TempoMap(bpm, perBeat, tempo).frameAt(step, rate);
}

/// Dekodieren ueber die Engine (TV3 a) — auf den Threads eines Auftrags.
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
    // die Threads der Auftraege enden hier — vor der Engine (Bootstrap_Integration.md §6.7)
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
    if (isPlaying()) loadProgram(false);
}

LoopPlayer::SoundSet LoopPlayer::currentSet(int rate) const
{
    // die Saiten der Instrumente (Stufe 23b): dieselbe Auskunft fuer Namen und Programm;
    // eine neu gespeicherte Instrument-Datei gibt andere Toene; eingefrorene Clips (Stufe 30f)
    // spielen ihre Wellenform, wenn sie zum jetzigen Abdruck vorliegt
    const InstrumentLookup strings = instrumentInfo();
    Frozen frozen = frozenOf(m_loop, rate, strings);
    QStringList names = m_loop.soundNames(strings, frozen);
    return {std::move(names), rate, instrumentRevision(), std::move(frozen)};
}

LoopPlayer::Onsets LoopPlayer::onsetsOf(const SoundSet& set) const
{
    Onsets e;
    const Procedure procedure = plane(m_loop, set.rate, instrumentInfo(), set.frozen);
    e.pass = procedure.passFrames;
    e.stepFrames = procedure.stepFrames;
    e.tempo = procedure.tempo;
    e.bpm = procedure.bpm;
    e.stepsPerBeat = procedure.stepsPerBeat;
    e.rate = procedure.rate;
    if (procedure.soundNames != set.names)
    {
        // nicht dieselben Namen (sollte nicht vorkommen): auf alle warten wie nach H2 a
        e.frames.assign(static_cast<std::size_t>(set.names.size()), 0.0);
        return e;
    }
    e.frames.assign(static_cast<std::size_t>(set.names.size()), kNever);
    for (const Voice& voice : procedure.voices)
        if (voice.sound >= 0 && !voice.strikes.empty())
        {
            double& f = e.frames[static_cast<std::size_t>(voice.sound)];
            f = std::min(f, static_cast<double>(voice.strikes.front().frame));
        }
    return e;
}

std::unique_ptr<ToneJob> LoopPlayer::newJob(const SoundSet& set, IAudioEngine& engine, Onsets& onset) const
{
    auto job = std::make_unique<ToneJob>(set.names, set.rate, decoderOf(engine));
    onset = onsetsOf(set);
    job->setSequence(onset.frames);  // LS2 a: was zuerst klingt, wird zuerst gerechnet
    return job;
}

std::optional<double> LoopPlayer::abStart(std::size_t i) const
{
    if (i >= m_jobOnsets.frames.size() || !std::isfinite(m_jobOnsets.frames[i])) return std::nullopt;
    const double e = m_jobOnsets.frames[i];
    const auto d = static_cast<double>(m_jobOnsets.pass);
    if (d <= 0.0) return e;
    return std::fmod(e - static_cast<double>(m_startFrame) + d, d);
}

bool LoopPlayer::safelyAhead(const ToneJob::Estimate& s) const
{
    const double rate = std::max(1, m_jobSet.rate);
    for (std::size_t i = 0; i < s.endS.size(); ++i)
    {
        const std::optional<double> ab = abStart(i);
        if (!ab) continue;                 // nie gebraucht
        if (!s.endS[i]) return false;      // noch nicht zu schaetzen
        if (*s.endS[i] > 0.0 && *s.endS[i] * kAheadMargin > *ab / rate) return false;
    }
    return true;
}

void LoopPlayer::playAhead(const ToneJob::Estimate& s)
{
    // die Grenze: der erste Einsatz eines Tons, der noch nicht da ist
    std::int64_t to = std::numeric_limits<std::int64_t>::max();
    for (std::size_t i = 0; i < s.endS.size(); ++i)
    {
        if (s.endS[i] && *s.endS[i] <= 0.0) continue;  // fertig
        if (const std::optional<double> ab = abStart(i)) to = std::min(to, m_startFrame + static_cast<std::int64_t>(std::floor(*ab)));
    }
    auto sounds = std::make_shared<const Sounds>(m_job->soundsSoFar());
    m_generator.setProgram(buildProgram(m_loop, m_jobSet.rate, std::move(sounds), instrumentInfo(), m_jobSet.frozen, to));
}

void LoopPlayer::checkAhead()
{
    if (m_job == nullptr || m_job->done() || !(m_isWaiting || m_partial)) return;  // fertig: `schalteUm`
    const int doneCount = m_job->doneCount();
    if (m_isWaiting)
    {
        const ToneJob::Estimate s = m_job->estimate();
        if (!safelyAhead(s)) return;
        // LS2 a: sicher voraus — von der Startstelle an spielen, was da ist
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
        // eine Wellenform liess sich nicht lesen (30f): neu planen, der Clip spielt live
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
    // wer ruht, blockiert nicht mehr beim Zerstoeren
    std::erase_if(m_discarded, [](const std::unique_ptr<ToneJob>& a) { return a->isResting(); });
}

void LoopPlayer::loadProgram(bool fromStart)
{
    // der Begrenzer am Mixer des Loops (27e-3, LL7 a): wie der Loop es sagt
    m_engine->setMixerLimiter(m_mixer, m_loop.limiter);
    m_frozenSeen = frozenRevision();
    const int rate = m_engine->getSampleRate();
    const SoundSet set = currentSet(rate);
    if (m_sounds != nullptr && set == m_set)
    {
        // dieselben Klaenge: das Programm gleich, ein laufender Auftrag ist ueberholt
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
            // was vorab rechnet, ist genau das: uebernehmen statt neu anzufangen
            m_job = std::move(m_aheadJob);
            m_jobOnsets = std::move(m_aheadOnsets);
        }
        else
        {
            Onsets onset;
            std::unique_ptr<ToneJob> job = newJob(set, *m_engine, onset);
            if (job->fromCache())
            {
                // TV6 a: alles im Speicher — sofort, ohne Hintergrund (eine eingefrorene
                // Wellenform kommt dann aus dem Speicher: `nimmKlaenge` gelingt)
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
        m_partialDoneCount = -1;  // spielt er vorab, reicht er die Klaenge des neuen Auftrags nach
    }
    if (fromStart)
    {
        // bis die Toene da sind, still (H2 a); das alte Programm gehoerte zu einem anderen Loop
        m_generator.setProgram(nullptr);
        m_isWaiting = true;
        m_partial = false;
        m_startStep = 0.0;
    }
    if (m_partial) m_partialDoneCount = -1;  // der Loop hat sich geaendert: das Programm vorab neu bauen
    switchOver();  // vielleicht ist er schon fertig
}

void LoopPlayer::switchOver()
{
    if (m_job == nullptr || !m_job->done()) return;
    const bool taken = takeSounds(*m_job, m_jobSet);
    discard(m_job);  // fertig: seine Threads laufen gerade aus
    if (!taken)
    {
        // eine eingefrorene Wellenform fehlte (30f): neu planen — `eingefrorenVon` nennt ihren
        // Clip nicht mehr, er spielt live; bis dahin klingt, was klang
        const bool wasWaiting = m_isWaiting;
        loadProgram(false);
        if (wasWaiting && !m_isWaiting)
        {
            // gleich aus dem Speicher: beginnen, wie nach dem Warten
            m_generator.setPosition(0);
            if (m_startStep > 0.0) (void)jumpTo(m_startStep);
        }
        return;
    }
    const int rate = m_set.rate;
    m_generator.setProgram(buildProgram(m_loop, rate, m_sounds, instrumentInfo(), m_set.frozen));
    m_partial = false;  // LS2 a: alles da — ohne Grenze weiter, die Stelle bleibt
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
    // es gibt nur einen Ton: ein anderer Spieler gibt ihn ab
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
    bar();  // die Lautstaerke steht, bevor der erste Block zu hoeren ist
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
        // vorab gerechnet: die Klaenge stehen fuer das naechste Play bereit
        (void)takeSounds(*m_aheadJob, m_aheadSet);  // fehlte eine Wellenform: Play plant neu
        discard(m_aheadJob);
    }
    if (!isPlaying()) return;
    if (!mayPlay())
    {
        // der Composer hat uebernommen: er fuehrt jetzt auch den Player
        stop(false);
        return;
    }
    switchOver();
    checkAhead();  // LS2 a: frueher beginnen, vorab nachreichen
    // eine eingefrorene Wellenform liegt neu vor oder ging (Stufe 30g): neu planen
    if (isPlaying() && m_frozenSeen != frozenRevision()) loadProgram(false);
    // der Player schweigt; seine Lautstaerke, sein Mute und sein Pegel gelten
    // fuer den Mixer des Loops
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
        // noch kein Programm: dort beginnt er, wenn die Toene da sind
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
        // LS2 a: vorab gilt die Grenze ab der neuen Stelle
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
    // S276: mit Tempo-Spur ueber die Zeitachse (Rechenkern.hpp, `Ablauf::tempo`) — sonst lief die Marke im
    // schnelleren Teil des Guilmant zu langsam und sprang bei drei Vierteln der Spuren zum Anfang
    if (a.tempo.empty() || a.rate <= 0) return frame / a.stepFrames;
    return a.timeline().stepAtMs(frame * 1000.0 / a.rate);
}

}  // namespace lumi::loop
