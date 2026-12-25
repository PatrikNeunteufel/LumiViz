/**
 * @file Playback.cpp
 * @brief Composer: playback of a composition (stage C1b)
 */

#include "composer/Playback.hpp"

#include "visualizers/MultiEffectVisualizer.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>

#include <algorithm>
#include <cstdlib>
#include <map>

namespace lumi::composer
{

namespace
{

/// Preset through the loading path of its extension.
bool loadPreset(MultiEffectVisualizer& renderer, const QString& file)
{
    const QString extension = QFileInfo(file).suffix().toLower();
    if (extension == QLatin1String("avs")) return renderer.loadAvsFile(file);
    if (extension == QLatin1String("milk")) return renderer.loadMilkFile(file);
    return renderer.loadChainFile(file);
}

}  // namespace

Playback::Playback() = default;

Playback::~Playback()
{
    unloadAll();
}

void Playback::setPinned(int channel, int clip, bool otherClip)
{
    const Key fresh{channel, clip};
    // A parked renderer belongs to the clip that WAS pinned.
    if (otherClip && fresh != m_pinned && m_park != nullptr) m_park->adoptable = false;
    m_pinned = fresh;
}

void Playback::renamePinnedClip(const QString& file)
{
    if (m_pinned.first < 0 || m_pinned.first >= static_cast<int>(m_composition.channels.size())) return;
    auto& clips = m_composition.channels[static_cast<size_t>(m_pinned.first)].clips;
    if (m_pinned.second < 0 || m_pinned.second >= static_cast<int>(clips.size())) return;
    clips[static_cast<size_t>(m_pinned.second)].file = file;
}

void Playback::setComposition(Composition composition)
{
    unloadAll();
    // a different composition: the pin applied to the old one
    m_pinned = {-1, -1};
    if (m_park != nullptr) m_park->adoptable = false;
    m_report.clear();
    m_startUps.clear();
    composition.sanitize(&m_report);
    m_composition = std::move(composition);
}

void Playback::replaceComposition(Composition composition)
{
    composition.sanitize(&m_report);
    const auto clipOf = [](const Composition& k, const Key& s) -> const VisualClip* {
        if (s.first < 0 || s.first >= static_cast<int>(k.channels.size())) return nullptr;
        const auto& clips = k.channels[static_cast<size_t>(s.first)].clips;
        if (s.second < 0 || s.second >= static_cast<int>(clips.size())) return nullptr;
        return &clips[static_cast<size_t>(s.second)];
    };

    // Second instances (loop, S99) do not survive editing: their clip may lie in a
    // different slot — in the window a new one is created.
    for (auto& [key, run] : m_freshRuns) throwAway(run, false);
    m_freshRuns.clear();

    const MultiEffectVisualizer* const pinnedBefore = rendererOf(m_pinned.first, m_pinned.second);
    std::map<Key, Run> old = std::move(m_runs);
    m_runs.clear();
    // Which old renderer belongs to which new clip? A slot (channel, number) does
    // not tell — if a neighbor disappears, the numbers move up. Therefore: all
    // pairs "old clip — new clip with the same file", the one with the smallest
    // distance of the start times first (on a tie the same slot), each renderer
    // and each clip only once.
    struct Pair
    {
        std::int64_t distance;
        bool otherSlot;
        Key from;
        Key to;
    };
    std::vector<Pair> pairs;
    for (const auto& [key, run] : old)
    {
        const VisualClip* previous = clipOf(m_composition, key);
        if (run.renderer == nullptr || previous == nullptr) continue;
        for (int k = 0; k < static_cast<int>(composition.channels.size()); ++k)
        {
            const auto& clips = composition.channels[static_cast<size_t>(k)].clips;
            for (int c = 0; c < static_cast<int>(clips.size()); ++c)
            {
                const VisualClip& fresh = clips[static_cast<size_t>(c)];
                if (fresh.file != previous->file) continue;
                pairs.push_back({std::llabs(fresh.startMs - previous->startMs),
                                 Key{k, c} != key, key, {k, c}});
            }
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.otherSlot < b.otherSlot;
    });
    for (const Pair& p : pairs)
    {
        const auto source = old.find(p.from);
        if (source == old.end() || m_runs.count(p.to) != 0) continue;
        // relink the node instead of moving the run (the canvas cannot be moved)
        auto nodes = old.extract(source);
        nodes.key() = p.to;
        m_runs.insert(std::move(nodes));
    }
    // without a clip: unload. The pinned one does not get its renderer back either —
    // its clip no longer exists.
    for (auto& [key, run] : old) throwAway(run, false);
    m_composition = std::move(composition);

    // The pin follows its renderer to the new slot.
    if (pinnedBefore != nullptr)
    {
        m_pinned = {-1, -1};
        for (const auto& [key, run] : m_runs)
            if (run.renderer.get() == pinnedBefore) m_pinned = key;
        if (m_pinned.first < 0 && m_park != nullptr) m_park->adoptable = false;
    }
}

void Playback::throwAway(Run& run, bool wasPinned)
{
    if (run.renderer == nullptr) return;
    run.renderer->cleanup();
    // The user interface is attached to this renderer: park instead of deleting (C3c).
    if (m_park != nullptr && run.renderer.get() == m_park->protectedRenderer)
    {
        m_park->parked = std::move(run.renderer);
        m_park->adoptable = wasPinned;
        return;
    }
    run.renderer.reset();
}

void Playback::unloadAll()
{
    for (auto& [key, run] : m_runs) throwAway(run, key == m_pinned);
    m_runs.clear();
    for (auto& [key, run] : m_freshRuns) throwAway(run, false);
    m_freshRuns.clear();
    if (m_karaokeHolder != nullptr) m_karaokeHolder->cleanup();
    m_karaokeHolder.reset();
    m_mixed = 0;
    m_karaokeOverlaid = false;
}

Playback::Run& Playback::ensureRun(const Key& s, const VisualClip& clip, QSize size,
                                      std::int64_t positionMs, bool prewarmed, bool fresh)
{
    Run& run = fresh ? m_freshRuns[s] : m_runs[s];
    if (run.renderer != nullptr || run.defective) return run;

    QElapsedTimer clock;
    clock.start();
    std::unique_ptr<MultiEffectVisualizer> renderer;
    // The pinned clip gets its parked renderer back — including the chain as it
    // last was (unsaved changes too).
    const bool adopted = !fresh && s == m_pinned && m_park != nullptr && m_park->parked != nullptr &&
                           m_park->adoptable;
    if (adopted)
    {
        renderer = std::move(m_park->parked);
        m_park->adoptable = false;
    }
    else
        renderer = std::make_unique<MultiEffectVisualizer>();
    if (!adopted &&
        (clip.file.isEmpty() || !QFileInfo::exists(clip.file) || !loadPreset(*renderer, clip.file)))
    {
        m_report.append(QCoreApplication::translate("lumi::composer", "Clip could not be loaded: %1")
                             .arg(QDir::toNativeSeparators(clip.file)));
        run.defective = true;
        return run;
    }
    const double loadMs = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
    clock.restart();
    // The mixer places the layer once on top of everything (Composer seam R2)
    renderer->setSkipKaraoke(true);
    renderer->initialize();
    renderer->resize(size);
    run.renderer = std::move(renderer);

    // --- Measurement (C2a): what the start-up costs
    StartUp a;
    a.channel = s.first;
    a.clip = s.second;
    a.file = clip.file;
    a.positionMs = positionMs;
    a.prewarmed = prewarmed;
    a.loadMs = loadMs;
    a.creationMs = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
    run.startUp = static_cast<int>(m_startUps.size());
    run.images = 0;
    m_startUps.push_back(std::move(a));
    return run;
}

void Playback::compute(Run& run, float deltaSeconds, QSize size)
{
    if (run.images >= 2 || run.startUp < 0)
    {
        run.canvas.render(*run.renderer, deltaSeconds, size);
        return;
    }
    QElapsedTimer clock;
    clock.start();
    run.canvas.render(*run.renderer, deltaSeconds, size);
    const double ms = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
    StartUp& a = m_startUps[static_cast<size_t>(run.startUp)];
    (run.images == 0 ? a.firstFrameMs : a.secondFrameMs) = ms;
    ++run.images;
}

bool Playback::render(std::int64_t positionMs, float deltaSeconds, QSize size,
                         bool clipsStopped, LoopPlacement loop)
{
    m_mixed = 0;
    m_karaokeOverlaid = false;
    if (size.isEmpty()) return false;

    // --- 1. Who is running, who gets pre-warmed, who goes?
    struct Due
    {
        Key key;
        const VisualClip* clip;
        bool running;
        double level;  ///< only for running ones
        bool fresh = false;            ///< the second instance of the clip (`m_freshRuns`)
        std::int64_t inClipMs = -1;     ///< the position in the clip at which it is mixed
    };
    std::vector<Due> due;
    const std::int64_t secondMs = loop.secondMs;
    for (int k = 0; k < static_cast<int>(m_composition.channels.size()); ++k)
    {
        const Channel& channel = m_composition.channels[static_cast<size_t>(k)];
        if (channel.kind != ChannelKind::Visual || !channel.on) continue;
        // In the window of the loop two clips lie in one channel at the same time:
        // that of the end first, that of the start above it — the new one goes on
        // top, like a higher channel. Outside there is only one pass.
        for (const bool backOnly : {true, false})
        {
            if (backOnly && secondMs < 0) continue;
            for (int c = 0; c < static_cast<int>(channel.clips.size()); ++c)
            {
                const VisualClip& clip = channel.clips[static_cast<size_t>(c)];
                if (!clip.on) continue;  // switched off (S126, D1 c): as in a disabled channel
                const bool front = positionMs >= clip.startMs && positionMs < clip.endMs;
                const bool back = secondMs >= clip.startMs && secondMs < clip.endMs;
                if (backOnly != (back && !front)) continue;
                if (front || back)
                {
                    // A clip in both windows runs through once; the higher of
                    // the two levels applies (decision Patrik S99).
                    // Plus the fade of the WHOLE composition at the respective
                    // position: up at the start, down at the end — in the
                    // window this results in a crossfade.
                    const std::int64_t frontInClip = positionMs - clip.startMs;
                    const std::int64_t backInClip = secondMs - clip.startMs;
                    const double levelFront =
                        front ? clip.levelAt(frontInClip) * m_composition.visualLevelAt(positionMs) : 0.0;
                    const double levelBack =
                        back ? clip.levelAt(backInClip) * m_composition.visualLevelAt(secondMs) : 0.0;
                    // Visuals overlap themselves (check box of the composition):
                    // in the window two instances — the old one plays the end, a
                    // fresh one above it the start, each with its own level.
                    // The pinned clip (Effect Chain is attached to it) always
                    // runs only once.
                    const bool mayOverlap = m_composition.visualsOverlap && Key{k, c} != m_pinned;
                    if (front && back && mayOverlap)
                    {
                        due.push_back({{k, c}, &clip, true, levelBack, false, backInClip});
                        due.push_back({{k, c}, &clip, true, levelFront, true, frontInClip});
                        continue;
                    }
                    due.push_back({{k, c}, &clip, true, std::max(levelFront, levelBack), false,
                                    back ? backInClip : frontInClip});
                    // ... and shortly before the wrap-around the fresh instance
                    // is pre-warmed: the clip runs across the wrap-around and
                    // starts in the next round within the pre-roll
                    if (front && !back && mayOverlap && m_preRollMs > 0 && m_composition.overlap() > 0 &&
                        loop.wrapInMs >= 0 && loop.wrapInMs + clip.startMs <= m_preRollMs &&
                        clip.endMs > positionMs + loop.wrapInMs)
                        due.push_back({{k, c}, &clip, false, 0.0, true, -1});
                    continue;
                }
                bool soon = m_preRollMs > 0 && positionMs < clip.startMs &&
                            positionMs >= clip.startMs - m_preRollMs;
                // across the wrap-around of the loop: the clip starts in the next
                // round within the pre-roll
                if (!soon && m_preRollMs > 0 && loop.wrapInMs >= 0)
                    soon = loop.wrapInMs + clip.startMs <= m_preRollMs;
                if (soon) due.push_back({{k, c}, &clip, false, 0.0});
            }
        }
    }
    // The pinned clip (C3c) always has its turn — like a pre-warmed one, even far
    // away from its time and in a disabled channel.
    if (m_pinned.first >= 0 && m_pinned.first < static_cast<int>(m_composition.channels.size()))
    {
        const Channel& channel = m_composition.channels[static_cast<size_t>(m_pinned.first)];
        const bool already = std::any_of(due.begin(), due.end(),
                                       [&](const Due& d) { return d.key == m_pinned; });
        if (!already && channel.kind == ChannelKind::Visual && m_pinned.second >= 0 &&
            m_pinned.second < static_cast<int>(channel.clips.size()))
            due.push_back({m_pinned, &channel.clips[static_cast<size_t>(m_pinned.second)], false, 0.0});
    }
    // Second instances nobody needs any more. Beyond the window ONE continues:
    // the one whose last position in the clip is closest to the current one —
    // after a round the fresh one (it moves to `m_runs`), after "loop off" in the
    // window the old one.
    for (auto it = m_freshRuns.begin(); it != m_freshRuns.end();)
    {
        const Key s = it->first;
        const bool stays = std::any_of(due.begin(), due.end(), [&](const Due& d) {
            return d.fresh && d.key == s;
        });
        if (stays)
        {
            ++it;
            continue;
        }
        const auto single = std::find_if(due.begin(), due.end(), [&](const Due& d) {
            return !d.fresh && d.running && d.key == s;
        });
        const auto old = m_runs.find(s);
        bool advances = false;
        if (single != due.end() && it->second.renderer != nullptr && it->second.inClipMs >= 0)
        {
            const std::int64_t toFresh = std::llabs(it->second.inClipMs - single->inClipMs);
            advances = old == m_runs.end() || old->second.inClipMs < 0 ||
                     toFresh < std::llabs(old->second.inClipMs - single->inClipMs);
        }
        if (advances)
        {
            if (old != m_runs.end())
            {
                throwAway(old->second, false);
                m_runs.erase(old);
            }
            // relink the node (the canvas cannot be moved)
            auto nodes = m_freshRuns.extract(it++);
            m_runs.insert(std::move(nodes));
        }
        else
        {
            throwAway(it->second, false);
            it = m_freshRuns.erase(it);
        }
    }
    // Unload: what is neither running nor has its turn soon
    for (auto it = m_runs.begin(); it != m_runs.end();)
    {
        const bool stays = std::any_of(due.begin(), due.end(), [&](const Due& d) {
            return !d.fresh && d.key == it->first;
        });
        if (stays)
        {
            ++it;
            continue;
        }
        throwAway(it->second, false);
        it = m_runs.erase(it);
    }

    // --- 2. Pre-warming: create and compute ONE frame (compiles the preset).
    //     With delta 0, so that the time of the visual does not run ahead; the clip is
    //     then no longer entirely fresh at its start — it has one frame behind it.
    for (const Due& d : due)
    {
        if (d.running) continue;
        const bool fresh = (d.fresh ? m_freshRuns : m_runs).count(d.key) == 0;
        Run& run = ensureRun(d.key, *d.clip, size, positionMs, true, d.fresh);
        // If the renderer is still building a Movement table (slice mode), it keeps
        // computing frames until the table is ready — otherwise the rest of the build
        // would only come when the clip is already visible.
        if (run.renderer != nullptr && (fresh || run.renderer->movementTableBuilding()))
            compute(run, 0.0f, size);
    }

    // --- 3. Compute and mix the running clips (those due are in channel order)
    if (!m_mixer.begin(size)) return false;
    for (const Due& d : due)
    {
        if (!d.running) continue;
        Run& run = ensureRun(d.key, *d.clip, size, positionMs, false, d.fresh);
        if (run.renderer == nullptr) continue;
        run.inClipMs = d.inClipMs;
        // Keep computing even at level 0: the visual lives, it just cannot be seen.
        // If the clock is stopped, its last frame stays — unless it has none yet or
        // the size has changed.
        if (!clipsStopped || run.images == 0 || run.canvas.size() != size)
            compute(run, clipsStopped ? 0.0f : deltaSeconds, size);
        m_mixer.blend(run.canvas, d.level, d.clip->mixMode);
        ++m_mixed;
    }

    // --- 4. Karaoke layer once on top of the mixed image
    if (MultiEffectVisualizer::karaokeLayer())
    {
        if (m_karaokeHolder == nullptr)
        {
            m_karaokeHolder = std::make_unique<MultiEffectVisualizer>();
            m_karaokeHolder->initialize();
            m_karaokeHolder->resize(size);
            m_karaokeLayerNew = m_karaokeLayer.has_value();  // instead of the state of the store
        }
        // The layer of the app (S101): what was loaded or configured in the Karaoke
        // panel applies here too.
        if (m_karaokeLayerNew && m_karaokeLayer.has_value())
        {
            m_karaokeHolder->karaokeChain() = *m_karaokeLayer;
            (void)m_karaokeHolder->recompileKaraoke();
            m_karaokeLayerNew = false;
        }
        // The carrier computes only the layer; its own image is discarded.
        m_karaokeCanvas.render(*m_karaokeHolder, deltaSeconds, size);
        // The KARAOKE row (S101, decision Patrik KS1: a): the level of its curve at
        // the running position; at zero nothing is applied.
        const auto level = static_cast<float>(m_composition.karaokeLevelAt(positionMs));
        if (m_karaokeHolder->debugKaraokeDrawn() && level > 0.0f)
        {
            m_mixer.bind();
            m_karaokeHolder->overlayKaraokeLayer(level);
            m_karaokeOverlaid = true;
        }
    }
    else if (m_karaokeHolder != nullptr)
    {
        m_karaokeHolder->cleanup();
        m_karaokeHolder.reset();
    }
    return true;
}

void Playback::forEachRenderer(const std::function<void(MultiEffectVisualizer&)>& action)
{
    for (auto& [key, run] : m_runs)
        if (run.renderer != nullptr) action(*run.renderer);
    for (auto& [key, run] : m_freshRuns)
        if (run.renderer != nullptr) action(*run.renderer);
    if (m_karaokeHolder != nullptr) action(*m_karaokeHolder);
}

}  // namespace lumi::composer
