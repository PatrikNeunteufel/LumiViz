/**
 * @file Wiedergabe.cpp
 * @brief Composer: Wiedergabe einer Komposition (Stufe C1b)
 */

#include "composer/Playback.hpp"

#include "visualizers/MultiEffectVisualizer.hpp"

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

/// Preset ueber den Ladeweg seiner Endung.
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
    // Ein geparkter Renderer gehoert dem Clip, der festgehalten WAR.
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
    // eine andere Komposition: das Festhalten galt der alten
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

    // Zweite Exemplare (Schleife, S99) ueberstehen das Bearbeiten nicht: ihr
    // Clip kann an anderem Platz liegen — im Fenster entsteht ein neues.
    for (auto& [key, run] : m_freshRuns) throwAway(run, false);
    m_freshRuns.clear();

    const MultiEffectVisualizer* const pinnedBefore = rendererOf(m_pinned.first, m_pinned.second);
    std::map<Key, Run> old = std::move(m_runs);
    m_runs.clear();
    // Welcher alte Renderer gehoert zu welchem neuen Clip? Ein Platz
    // (Kanal, Nummer) sagt es nicht — verschwindet ein Nachbar, ruecken die
    // Nummern nach. Darum: alle Paare „alter Clip — neuer Clip mit derselben
    // Datei", das mit dem kleinsten Abstand der Startzeiten zuerst (bei
    // Gleichstand der gleiche Platz), jeder Renderer und jeder Clip nur einmal.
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
        // den Knoten umhaengen statt den Lauf zu verschieben (die Leinwand laesst sich nicht bewegen)
        auto nodes = old.extract(source);
        nodes.key() = p.to;
        m_runs.insert(std::move(nodes));
    }
    // ohne Clip: entladen. Auch der festgehaltene bekommt seinen nicht wieder —
    // seinen Clip gibt es nicht mehr.
    for (auto& [key, run] : old) throwAway(run, false);
    m_composition = std::move(composition);

    // Das Festhalten folgt seinem Renderer an den neuen Platz.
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
    // An diesem Renderer haengt die Oberflaeche: parken statt loeschen (C3c).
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
    // Der festgehaltene Clip bekommt seinen geparkten Renderer wieder — samt
    // der Kette, wie sie zuletzt war (auch ungespeicherte Aenderungen).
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
        m_report.append(QStringLiteral("Clip could not be loaded: %1")
                             .arg(QDir::toNativeSeparators(clip.file)));
        run.defective = true;
        return run;
    }
    const double loadMs = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
    clock.restart();
    // Die Ebene legt der Mischer einmal ueber alles (Composer-Naht R2)
    renderer->setKaraokeAuslassen(true);
    renderer->initialize();
    renderer->resize(size);
    run.renderer = std::move(renderer);

    // --- Messung (C2a): was der Anlauf kostet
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

    // --- 1. Wer laeuft, wer wird vorgewaermt, wer geht?
    struct Due
    {
        Key key;
        const VisualClip* clip;
        bool running;
        double level;  ///< nur fuer laufende
        bool fresh = false;            ///< das zweite Exemplar des Clips (`m_frische`)
        std::int64_t imClipMs = -1;     ///< die Stelle im Clip, an der er gemischt wird
    };
    std::vector<Due> due;
    const std::int64_t secondMs = loop.secondMs;
    for (int k = 0; k < static_cast<int>(m_composition.channels.size()); ++k)
    {
        const Channel& channel = m_composition.channels[static_cast<size_t>(k)];
        if (channel.art != ChannelKind::Visual || !channel.an) continue;
        // Im Fenster der Schleife liegen in einem Kanal zwei Clips zugleich:
        // der des Endes zuerst, der des Anfangs darueber — der Neue kommt
        // obenauf, wie ein hoeherer Kanal. Ausserhalb gibt es nur einen Durchgang.
        for (const bool backOnly : {true, false})
        {
            if (backOnly && secondMs < 0) continue;
            for (int c = 0; c < static_cast<int>(channel.clips.size()); ++c)
            {
                const VisualClip& clip = channel.clips[static_cast<size_t>(c)];
                if (!clip.an) continue;  // ausgeschaltet (S126, D1 c): wie in einem ausgeschalteten Kanal
                const bool front = positionMs >= clip.startMs && positionMs < clip.endMs;
                const bool back = secondMs >= clip.startMs && secondMs < clip.endMs;
                if (backOnly != (back && !front)) continue;
                if (front || back)
                {
                    // Ein Clip in beiden Fenstern laeuft einmal durch; es gilt
                    // der hoehere der zwei Pegel (Entscheid Patrik S99).
                    // Dazu die Blende der GANZEN Komposition an der jeweiligen
                    // Stelle: am Anfang herauf, am Ende herunter — im Fenster
                    // ergibt das eine Ueberblendung.
                    const std::int64_t frontInClip = positionMs - clip.startMs;
                    const std::int64_t backInClip = secondMs - clip.startMs;
                    const double levelFront =
                        front ? clip.levelAt(frontInClip) * m_composition.visualLevelAt(positionMs) : 0.0;
                    const double levelBack =
                        back ? clip.levelAt(backInClip) * m_composition.visualLevelAt(secondMs) : 0.0;
                    // Visuals overlap themselves (Haken der Komposition): im
                    // Fenster zwei Exemplare — das alte spielt das Ende, ein
                    // frisches darueber den Anfang, jedes mit seinem Pegel.
                    // Der festgehaltene Clip (Effect Chain haengt an ihm)
                    // laeuft immer nur einmal.
                    const bool mayOverlap = m_composition.visualsOverlap && Key{k, c} != m_pinned;
                    if (front && back && mayOverlap)
                    {
                        due.push_back({{k, c}, &clip, true, levelBack, false, backInClip});
                        due.push_back({{k, c}, &clip, true, levelFront, true, frontInClip});
                        continue;
                    }
                    due.push_back({{k, c}, &clip, true, std::max(levelFront, levelBack), false,
                                    back ? backInClip : frontInClip});
                    // ... und kurz vor dem Umschlag wird das frische Exemplar
                    // vorgewaermt: der Clip laeuft ueber den Umschlag hinweg
                    // und beginnt in der naechsten Runde innerhalb des Vorlaufs
                    if (front && !back && mayOverlap && m_preRollMs > 0 && m_composition.overlap() > 0 &&
                        loop.wrapInMs >= 0 && loop.wrapInMs + clip.startMs <= m_preRollMs &&
                        clip.endMs > positionMs + loop.wrapInMs)
                        due.push_back({{k, c}, &clip, false, 0.0, true, -1});
                    continue;
                }
                bool soon = m_preRollMs > 0 && positionMs < clip.startMs &&
                            positionMs >= clip.startMs - m_preRollMs;
                // ueber den Umschlag der Schleife hinweg: der Clip beginnt in
                // der naechsten Runde innerhalb des Vorlaufs
                if (!soon && m_preRollMs > 0 && loop.wrapInMs >= 0)
                    soon = loop.wrapInMs + clip.startMs <= m_preRollMs;
                if (soon) due.push_back({{k, c}, &clip, false, 0.0});
            }
        }
    }
    // Der festgehaltene Clip (C3c) ist immer dran — wie ein vorgewaermter,
    // auch weit weg von seiner Zeit und in einem ausgeschalteten Kanal.
    if (m_pinned.first >= 0 && m_pinned.first < static_cast<int>(m_composition.channels.size()))
    {
        const Channel& channel = m_composition.channels[static_cast<size_t>(m_pinned.first)];
        const bool already = std::any_of(due.begin(), due.end(),
                                       [&](const Due& d) { return d.key == m_pinned; });
        if (!already && channel.art == ChannelKind::Visual && m_pinned.second >= 0 &&
            m_pinned.second < static_cast<int>(channel.clips.size()))
            due.push_back({m_pinned, &channel.clips[static_cast<size_t>(m_pinned.second)], false, 0.0});
    }
    // Zweite Exemplare, die niemand mehr braucht. Hinter dem Fenster laeuft
    // EINES weiter: das, dessen letzte Stelle im Clip der jetzigen am
    // naechsten liegt — nach einer Runde das frische (es rueckt nach
    // `m_laeufe`), nach „Loop aus" im Fenster das alte.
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
        if (single != due.end() && it->second.renderer != nullptr && it->second.imClipMs >= 0)
        {
            const std::int64_t toFresh = std::llabs(it->second.imClipMs - single->imClipMs);
            advances = old == m_runs.end() || old->second.imClipMs < 0 ||
                     toFresh < std::llabs(old->second.imClipMs - single->imClipMs);
        }
        if (advances)
        {
            if (old != m_runs.end())
            {
                throwAway(old->second, false);
                m_runs.erase(old);
            }
            // den Knoten umhaengen (die Leinwand laesst sich nicht bewegen)
            auto nodes = m_freshRuns.extract(it++);
            m_runs.insert(std::move(nodes));
        }
        else
        {
            throwAway(it->second, false);
            it = m_freshRuns.erase(it);
        }
    }
    // Entladen: was weder laeuft noch bald dran ist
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

    // --- 2. Vorwaermen: anlegen und EIN Bild rechnen (kompiliert das Preset).
    //     Mit Delta 0, damit die Zeit des Visuals nicht vorlaeuft; ganz frisch
    //     ist der Clip an seinem Start dann nicht mehr — er hat ein Bild hinter sich.
    for (const Due& d : due)
    {
        if (d.running) continue;
        const bool fresh = (d.fresh ? m_freshRuns : m_runs).count(d.key) == 0;
        Run& run = ensureRun(d.key, *d.clip, size, positionMs, true, d.fresh);
        // Baut der Renderer noch an einer Movement-Tabelle (Scheiben-Betrieb),
        // rechnet er weiter Bilder, bis sie steht — sonst kaeme der Rest des
        // Baus erst, wenn der Clip schon zu sehen ist.
        if (run.renderer != nullptr && (fresh || run.renderer->movementTabelleImBau()))
            compute(run, 0.0f, size);
    }

    // --- 3. Laufende Clips rechnen und mischen (dran ist in Kanalreihenfolge)
    if (!m_mixer.begin(size)) return false;
    for (const Due& d : due)
    {
        if (!d.running) continue;
        Run& run = ensureRun(d.key, *d.clip, size, positionMs, false, d.fresh);
        if (run.renderer == nullptr) continue;
        run.imClipMs = d.imClipMs;
        // Auch bei Pegel 0 weiterrechnen: das Visual lebt, nur sieht man es nicht.
        // Steht die Uhr, bleibt sein letztes Bild stehen — ausser es hat noch
        // keins oder die Groesse hat sich geaendert.
        if (!clipsStopped || run.images == 0 || run.canvas.size() != size)
            compute(run, clipsStopped ? 0.0f : deltaSeconds, size);
        m_mixer.blend(run.canvas, d.level, d.clip->mixMode);
        ++m_mixed;
    }

    // --- 4. Karaoke-Ebene einmal ueber das Gemischte
    if (MultiEffectVisualizer::karaokeEbene())
    {
        if (m_karaokeHolder == nullptr)
        {
            m_karaokeHolder = std::make_unique<MultiEffectVisualizer>();
            m_karaokeHolder->initialize();
            m_karaokeHolder->resize(size);
            m_karaokeLayerNew = m_karaokeLayer.has_value();  // statt des Stands der Ablage
        }
        // Die Ebene der App (S101): was im Panel Karaoke geladen oder
        // eingestellt wurde, gilt auch hier.
        if (m_karaokeLayerNew && m_karaokeLayer.has_value())
        {
            m_karaokeHolder->karaokeKette() = *m_karaokeLayer;
            (void)m_karaokeHolder->recompileKaraoke();
            m_karaokeLayerNew = false;
        }
        // Der Traeger rechnet nur die Ebene; sein eigenes Bild wird verworfen.
        m_karaokeCanvas.render(*m_karaokeHolder, deltaSeconds, size);
        // Die Zeile KARAOKE (S101, Entscheid Patrik KS1: a): der Pegel ihrer
        // Kurve an der laufenden Stelle; bei null liegt nichts auf.
        const auto level = static_cast<float>(m_composition.karaokeLevelAt(positionMs));
        if (m_karaokeHolder->debugKaraokeGezeichnet() && level > 0.0f)
        {
            m_mixer.bind();
            m_karaokeHolder->legeKaraokeEbeneAuf(level);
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

void Playback::forEachRenderer(const std::function<void(MultiEffectVisualizer&)>& tu)
{
    for (auto& [key, run] : m_runs)
        if (run.renderer != nullptr) tu(*run.renderer);
    for (auto& [key, run] : m_freshRuns)
        if (run.renderer != nullptr) tu(*run.renderer);
    if (m_karaokeHolder != nullptr) tu(*m_karaokeHolder);
}

}  // namespace lumi::composer
