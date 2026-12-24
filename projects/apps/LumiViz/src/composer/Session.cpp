/**
 * @file Sitzung.cpp
 * @brief Composer: die geladene Komposition eines Fensters und ihr Transport (Stufe C2b)
 */

#include "composer/Session.hpp"

#include "UI/widgets/VisualizerWidget.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "composer/AppConnection.hpp"  // AusgeschalteterClipEvent (S130)
#include "composer/Editing.hpp"
#include "composer/ImageSource.hpp"
#include "loop/Freeze.hpp"      // eingefrorenVon (Stufe 30f)
#include "loop/Instrument.hpp"  // instrumentAuskunft, instrumentFassung (Stufe 29e)
#include "loop/Loop.hpp"
#include "loop/OpenLoops.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSettings>
#include <QTimer>

#include <BasicLogger.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>

namespace lumi::composer
{

namespace
{
const QLatin1String kResume("composer/resume");
const QLatin1String kLoop("composer/loop");
const QLatin1String kOpenHolds("composer/openHolds");
const QLatin1String kAtEnd("composer/atEnd");
const QLatin1String kPlayerResumes("composer/playerResumes");
const QLatin1String kResumesWhenSwitchedOn("composer/resumesWhenSwitchedOn");
const QLatin1String kNewClip("composer/newClipSeconds");
const QLatin1String kFollowPlayheadOn("composer/scrollWithPlayheadOn");
const QLatin1String kFollowPlayheadKind("composer/scrollWithPlayhead");
const QLatin1String kSync("composer/syncEffectChain");
const QLatin1String kSichttestPlays("composer/sichttestPlaysAfterLoad");
// der Stand ueber den Neustart
const QLatin1String kStateFile("composer/session/file");
const QLatin1String kStateOn("composer/session/on");
const QLatin1String kStatePosition("composer/session/positionMs");
const QLatin1String kStateWasRunning("composer/session/wasPlaying");

constexpr int kIntervalMs = 33;
}  // namespace

// =============================================================================
// Anlegen
// =============================================================================

Session::Session(VisualizerWidget& widget) : QObject(&widget), m_widget(widget)
{
    m_loop = QSettings().value(kLoop, false).toBool();

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &Session::onTick);

    // Beim geordneten Beenden: den Stand fuer den naechsten Start festhalten
    // und die Messung einer noch laufenden Komposition ins Log schreiben
    // (Befund S94 — sonst kaeme sie nie dorthin). Der Render-Thread ist dann
    // schon angehalten, die Bildquelle lebt noch.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
        saveState();
        releaseAudio(false);  // solange Player und Engine noch leben: die Playlist haengt wieder
        detachChain();  // die Panels nicht an einem Clip haengen lassen, wenn alles abgebaut wird
        logMeasurement();
    });
    m_sync = QSettings().value(kSync, false).toBool();
}

Session& Session::forWidget(VisualizerWidget& widget)
{
    if (Session* da = find(widget)) return *da;
    return *new Session(widget);  // Kind des Fensters
}

Session* Session::find(const VisualizerWidget& widget)
{
    return widget.findChild<Session*>(QString(), Qt::FindDirectChildrenOnly);
}

ImageSource* Session::source() const
{
    return dynamic_cast<ImageSource*>(m_widget.imageSource());
}

// =============================================================================
// Die Komposition
// =============================================================================

bool Session::load(const QString& filePath, QStringList* report)
{
    Composition fresh;
    // C5: die Laenge der Songs kennt die Audio-Engine — ein Ton-Clip reicht nie
    // ueber seinen Song hinaus, einer aus einer alten Datei bis zu dessen Schluss
    SongLength length;
    if (IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>())
        length = [engine](const QString& file) {
            return static_cast<std::int64_t>(engine->probeDurationMs(file));
        };
    if (!loadComposition(filePath, fresh, report, length)) return false;
    fresh.sanitize();  // was das Panel zeigt, ist was laeuft
    // S100: eine Datei ohne Kanalfarben bekommt sie hier, nach der Reihenfolge
    // der Kanaele — sie gilt damit nicht als geaendert, die Farben stehen beim
    // naechsten Speichern in der Datei
    fresh.assignColors();

    setAn(false);
    m_composition = std::move(fresh);
    m_saved = m_composition;
    m_file = QFileInfo(filePath).absoluteFilePath();
    m_loaded = true;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // eine andere Komposition laeuft nicht „weiter"
    prepareTones();     // H1 a: die Toene der Loop-Clips schon jetzt, im Hintergrund
    Q_EMIT compositionChanged();
    Q_EMIT changed();
    return true;
}

bool Session::openFile(const QString& filePath, QStringList* report)
{
    if (!load(filePath, report)) return false;
    setAn(true);
    BasicLogger::logInfo("Composer: composition started: " +
                         QDir::toNativeSeparators(filePath).toStdString());
    if (!openHolds()) play();
    return true;
}

void Session::fresh()
{
    setAn(false);
    m_composition = newComposition();
    m_saved = m_composition;
    m_file.clear();
    m_loaded = true;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // eine andere Komposition laeuft nicht „weiter"
    BasicLogger::logInfo("Composer: new composition");
    Q_EMIT compositionChanged();
    Q_EMIT changed();
}

void Session::unload()
{
    if (!m_loaded) return;
    setAn(false);
    m_composition = Composition{};
    m_saved = Composition{};
    m_file.clear();
    m_loaded = false;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // eine andere Komposition laeuft nicht „weiter"
    BasicLogger::logInfo("Composer: composition closed");
    Q_EMIT compositionChanged();
    Q_EMIT changed();
}

// =============================================================================
// Bearbeiten und Speichern
// =============================================================================

void Session::applyComposition(Composition fresh)
{
    if (!m_loaded) return;
    fresh.sanitize();
    fresh.assignColors();  // in der Sitzung hat jeder Kanal seine Farbe (S100), wie nach dem Laden
    if (same(fresh, m_composition)) return;
    m_composition = std::move(fresh);
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->replaceComposition(m_composition);
        q->mirrorState();
    }
    m_positionMs = std::clamp<std::int64_t>(m_positionMs, 0, lengthMs());
    prepareTones();  // ein neuer Loop-Clip bringt neue Toene (Stufe 29e)
    Q_EMIT compositionEdited();
    Q_EMIT changed();
}

bool Session::unsaved() const
{
    return m_loaded && !same(m_composition, m_saved);
}

bool Session::save()
{
    return m_loaded && saveTo(m_file);
}

bool Session::saveTo(const QString& filePath)
{
    if (!m_loaded || filePath.isEmpty()) return false;
    if (!saveComposition(m_composition, filePath)) return false;
    m_saved = m_composition;
    m_file = QFileInfo(filePath).absoluteFilePath();
    BasicLogger::logInfo("Composer: composition saved: " +
                         QDir::toNativeSeparators(m_file).toStdString());
    Q_EMIT changed();
    return true;
}

// =============================================================================
// Composer on
// =============================================================================

void Session::setAn(bool an)
{
    if (an == this->an()) return;
    if (an)
    {
        if (!m_loaded) return;
        // Gesetzt wird vor der Uebergabe an den Render-Thread — danach nur
        // noch unter dem Render-Mutex.
        auto fresh = std::make_unique<ImageSource>();
        fresh->setComposition(m_composition);
        fresh->clock().setLoop(m_loop);
        fresh->clock().jumpTo(m_positionMs);
        // Einstellung (Wunsch Patrik S98): lief die Komposition, als der Composer
        // ausgeschaltet wurde, laeuft sie beim Einschalten weiter
        if (m_ranBeforeOff && resumesWhenSwitchedOn())
        {
            // H2 a: erst, wenn die Toene der Loop-Clips da sind — sonst wartet sie (Stufe 29e)
            prepareTones();
            if (tonesPresent())
                fresh->clock().start();
            else
                m_isWaitingForTones = true;
        }
        m_ranBeforeOff = false;
        fresh->mirrorState();
        {
            // die Karaoke-Ebene der App schon fuer das erste Bild (S101)
            QMutexLocker support(&m_widget.renderMutex());
            m_karaokeSource = nullptr;
            syncKaraoke(*fresh);
        }
        m_widget.setImageSource(std::move(fresh));
        if (!this->an()) return;  // das Fenster hat keinen Render-Thread
        m_tickTimer->start();
        m_pinRevision = -1;
        bindChain();  // Effect Chain: an den angeklickten Clip oder zur Ruhe
        BasicLogger::logInfo("Composer: on");
    }
    else
    {
        m_ranBeforeOff = running() || m_isWaitingForTones;
        m_isWaitingForTones = false;
        detachChain();  // Effect Chain zurueck an die Kette, BEVOR die Renderer der Clips gehen
        releaseAudio();  // der Player gehoert wieder der Playlist
        logMeasurement();
        {
            QMutexLocker support(&m_widget.renderMutex());
            m_positionMs = source()->clock().returnMs();  // im Fenster der Schleife die hintere Stelle
        }
        m_tickTimer->stop();
        m_widget.setImageSource(nullptr);
        BasicLogger::logInfo("Composer: off");
    }
    Q_EMIT changed();
}

// =============================================================================
// Sync on Effect Chain (C3c)
// =============================================================================

namespace
{
IEventBus* g_bus = nullptr;
}  // namespace

void Session::setBus(IEventBus* bus)
{
    g_bus = bus;
}

void Session::setSync(bool an)
{
    if (an == m_sync) return;
    m_sync = an;
    QSettings().setValue(kSync, an);
    bindChain();
    Q_EMIT changed();
}

void Session::selectClip(int channel, int clip)
{
    if (channel == m_selectedChannel && clip == m_selectedClip) return;
    m_selectedChannel = channel;
    m_selectedClip = clip;
    // Nicht sofort: mitten in einem Bearbeitungsschritt nennt die Auswahl den
    // Clip schon unter seiner neuen Nummer, die Bildquelle kennt die neue
    // Fassung aber noch nicht. Der naechste Takt sieht beides zusammen.
    m_bindingPending = true;
}

namespace
{
int g_reportingDepth = 0;  ///< > 0: eine Sitzung verschickt gerade ihre Bindung (Naht N16)

/// Fuer die Dauer einer Meldung der Bindung — der Bus stellt sofort zu.
struct ReportingBinding
{
    ReportingBinding() { ++g_reportingDepth; }
    ~ReportingBinding() { --g_reportingDepth; }
    ReportingBinding(const ReportingBinding&) = delete;
    ReportingBinding& operator=(const ReportingBinding&) = delete;
};
}  // namespace

bool Session::isReportingBinding()
{
    return g_reportingDepth > 0;
}

void Session::reportChain()
{
    if (g_bus == nullptr) return;
    IVisualizer* chain = m_widget.visualizer();
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{
        chain != nullptr ? chain->visualizerId().toStdString() : std::string(),
        chain != nullptr ? chain->visualizerName().toStdString() : std::string(),
        static_cast<void*>(chain), &m_widget.renderMutex()});
}

void Session::reportNothing()
{
    if (g_bus == nullptr) return;
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{std::string(), std::string(), nullptr,
                                          &m_widget.renderMutex()});
}

void Session::syncKaraoke(ImageSource& q)
{
    // Die Ebene gehoert dem Renderer der App: an ihm haengt das Panel Karaoke,
    // auch waehrend eine Komposition das Bild liefert. Ist es kein Multi
    // Effect, gibt es keine Ebene zu reichen — der Traeger behaelt, was er hat.
    const auto* app = dynamic_cast<const MultiEffectVisualizer*>(m_widget.visualizer());
    if (app == nullptr)
    {
        m_karaokeSource = nullptr;
        return;
    }
    if (app == m_karaokeSource && app->karaokeFassung() == m_karaokeVersion) return;
    m_karaokeSource = app;
    m_karaokeVersion = app->karaokeFassung();
    q.setKaraokeLayer(app->karaokeKette());
}

void Session::detachChain()
{
    if (m_binding == Slur::Chain) return;
    reportChain();
    m_binding = Slur::Chain;
    m_bound = nullptr;
    m_bindingPending = false;
}

void Session::bindChain()
{
    if (g_bus == nullptr) return;
    ImageSource* q = source();
    if (q == nullptr)  // Composer aus: die Kette der App
    {
        detachChain();
        return;
    }

    if (!m_sync || m_selectedChannel < 0)  // ruht
    {
        if (m_binding != Slur::Idle)
        {
            // Erst an die Kette: Visualizer Config uebergeht „nichts" und
            // hinge sonst weiter an einem Clip. Dann Effect Chain an nichts.
            reportChain();
            reportNothing();
        }
        {
            QMutexLocker support(&m_widget.renderMutex());
            q->pinClip(-1, -1);
            q->releaseHold();
        }
        m_binding = Slur::Idle;
        m_bound = nullptr;
        m_bindingPending = false;
        return;
    }

    // Der angeklickte Clip: festhalten, und sobald der Render-Thread so weit
    // ist, an seinen Renderer.
    const MultiEffectVisualizer* target = nullptr;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->pinClip(m_selectedChannel, m_selectedClip);
        if (!q->pinApplied())
        {
            m_bindingPending = true;  // bis dahin bleibt, was ist — es ist geschuetzt
            return;
        }
        target = q->pinnedRendererViewOnly();
    }
    m_bindingPending = target == nullptr;  // (noch) kein Renderer: der Takt versucht es wieder
    if (m_binding == Slur::Clip && target == m_bound) return;

    // Weg vom bisherigen, bevor er freigegeben wird.
    reportChain();
    if (target == nullptr)
    {
        reportNothing();
        QMutexLocker support(&m_widget.renderMutex());
        q->releaseHold();
        m_binding = Slur::Idle;
        m_bound = nullptr;
        return;
    }
    MultiEffectVisualizer* renderer = nullptr;
    {
        QMutexLocker support(&m_widget.renderMutex());
        renderer = q->pinnedRenderer();  // ab hier geschuetzt
    }
    if (renderer == nullptr)
    {
        reportNothing();
        m_binding = Slur::Idle;
        m_bound = nullptr;
        m_bindingPending = true;
        return;
    }
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{renderer->visualizerId().toStdString(),
                                          renderer->visualizerName().toStdString(),
                                          static_cast<void*>(static_cast<IVisualizer*>(renderer)),
                                          &m_widget.renderMutex()});
    m_binding = Slur::Clip;
    m_bound = renderer;
}

// -----------------------------------------------------------------------------
// Die Kette eines Clips speichern (C3c Schritt 2)
// -----------------------------------------------------------------------------

QString Session::boundFile() const
{
    // Ist die Bindung gerade im Umbruch (eine neue Auswahl, noch nicht
    // verarbeitet), nennt die Auswahl womoeglich schon einen anderen Clip.
    if (m_binding != Slur::Clip || m_bindingPending) return {};
    if (m_selectedChannel < 0 || m_selectedChannel >= static_cast<int>(m_composition.channels.size())) return {};
    const auto& clips = m_composition.channels[static_cast<std::size_t>(m_selectedChannel)].clips;
    if (m_selectedClip < 0 || m_selectedClip >= static_cast<int>(clips.size())) return {};
    return clips[static_cast<std::size_t>(m_selectedClip)].file;
}

bool Session::boundChainHasHostGroup() const
{
    if (m_binding != Slur::Clip || m_bound == nullptr) return false;
    QMutexLocker support(&m_widget.renderMutex());
    return lumi::multieffect::chainHasHostGroup(m_bound->chain());
}

std::vector<std::pair<int, int>> Session::otherClipsWithFile() const
{
    std::vector<std::pair<int, int>> other;
    const QString file = boundFile();
    if (file.isEmpty()) return other;
    for (int k = 0; k < static_cast<int>(m_composition.channels.size()); ++k)
    {
        const auto& clips = m_composition.channels[static_cast<std::size_t>(k)].clips;
        for (int c = 0; c < static_cast<int>(clips.size()); ++c)
        {
            if (k == m_selectedChannel && c == m_selectedClip) continue;
            if (QFileInfo(clips[static_cast<std::size_t>(c)].file) == QFileInfo(file))
                other.emplace_back(k, c);
        }
    }
    return other;
}

bool Session::saveClipChain(const QString& filePath, const std::vector<std::pair<int, int>>& alsoThese)
{
    const QString old = boundFile();
    ImageSource* q = source();
    if (old.isEmpty() || q == nullptr || m_bound == nullptr || filePath.isEmpty()) return false;
    // nur Speichern unter: das Original bleibt, wie es ist
    if (QFileInfo(filePath) == QFileInfo(old)) return false;
    const QString fresh = QFileInfo(filePath).absoluteFilePath();
    {
        QMutexLocker support(&m_widget.renderMutex());
        if (!m_bound->saveChainFile(fresh)) return false;
        m_bound->merkeKettenStand();  // ab jetzt gilt die Kette als gespeichert
        q->renamePinnedClip(fresh);   // sein Renderer gehoert jetzt zur neuen Datei
    }
    Composition version = m_composition;
    version.channels[static_cast<std::size_t>(m_selectedChannel)]
        .clips[static_cast<std::size_t>(m_selectedClip)]
        .file = fresh;
    for (const auto& [k, c] : alsoThese)
    {
        if (k < 0 || k >= static_cast<int>(version.channels.size())) continue;
        auto& clips = version.channels[static_cast<std::size_t>(k)].clips;
        if (c < 0 || c >= static_cast<int>(clips.size())) continue;
        if (QFileInfo(clips[static_cast<std::size_t>(c)].file) == QFileInfo(old))
            clips[static_cast<std::size_t>(c)].file = fresh;
    }
    BasicLogger::logInfo("Composer: clip preset saved as " + QDir::toNativeSeparators(fresh).toStdString());
    applyComposition(version);
    return true;
}

// =============================================================================
// Transport
// =============================================================================

void Session::play()
{
    if (!m_loaded) return;
    setAn(true);
    if (source() == nullptr) return;
    // H2 a (Stufe 29e): erst, wenn die Toene aller Loop-Clips da sind — bis dahin steht die Uhr
    prepareTones();
    if (!tonesPresent())
    {
        m_isWaitingForTones = true;
        Q_EMIT changed();
        return;
    }
    m_isWaitingForTones = false;
    startClock();
}

void Session::startClock()
{
    ImageSource* q = source();
    if (q == nullptr) return;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().start();
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::waitForTones()
{
    if (m_tones != nullptr) m_tones->wait();
    if (m_isWaitingForTones && tonesPresent())
    {
        m_isWaitingForTones = false;
        startClock();
    }
}

void Session::discardTones()
{
    if (m_tones == nullptr) return;
    m_tones->abort();
    m_tonesDiscarded.push_back(std::move(m_tones));
}

bool Session::tonesPresent()
{
    if (m_tones == nullptr) return true;
    if (!m_tones->done()) return false;
    discardTones();  // fertig: die Toene liegen im Speicher, seine Threads laufen aus
    return true;
}

void Session::prepareTones()
{
    std::erase_if(m_tonesDiscarded, [](const std::unique_ptr<lumi::loop::ToneJob>& a) { return a->isResting(); });
    IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>();
    if (engine == nullptr || !m_loaded) return;  // ohne Engine kein Ton: nichts zu warten
    // die Toene aller Loop-Clips der eingeschalteten Audio-Kanaele, je Loop-Datei einmal gelesen
    const lumi::loop::InstrumentLookup strings = lumi::loop::instrumentInfo();
    const int rate = engine->getSampleRate();
    QStringList names;
    QStringList loaded;
    for (const Channel& channel : m_composition.channels)
    {
        if (channel.art != ChannelKind::Audio || !channel.an) continue;
        for (const Clip& clip : channel.clips)
        {
            if (!clip.an || !isLoop(clip.file) || loaded.contains(clip.file)) continue;
            loaded << clip.file;
            lumi::loop::Loop loop;
            if (!lumi::loop::getOpenLoop(clip.file, loop) && !lumi::loop::loadLoop(clip.file, loop)) continue;
            loop.sanitize();
            // eingefrorene Clips (Stufe 30f): ihre Wellenform statt ihrer Toene
            names << loop.soundNames(strings, lumi::loop::frozenOf(loop, rate, strings));
        }
    }
    const std::uint64_t version = lumi::loop::instrumentRevision();
    if (m_tonesChecked && names == m_toneNames && rate == m_tonesRate && version == m_tonesVersion) return;
    discardTones();
    m_tonesChecked = true;
    m_toneNames = names;
    m_tonesRate = rate;
    m_tonesVersion = version;
    if (names.isEmpty()) return;
    auto job = std::make_unique<lumi::loop::ToneJob>(
        names, rate, [engine](const QString& file, int r, double maxSeconds) { return engine->decodeStereo(file, r, maxSeconds); });
    if (job->fromCache()) return;  // alles im Speicher: nichts zu warten
    job->start();
    m_tones = std::move(job);
}

void Session::pause()
{
    m_isWaitingForTones = false;
    ImageSource* q = source();
    if (q == nullptr) return;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().stop();
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::stop()
{
    m_isWaitingForTones = false;
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().stop();
        q->clock().toStart();
        q->mirrorState();
    }
    m_positionMs = 0;
    Q_EMIT changed();
}

void Session::jumpTo(std::int64_t positionMs)
{
    if (!m_loaded) return;
    positionMs = std::clamp<std::int64_t>(positionMs, 0, lengthMs());
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().jumpTo(positionMs);
        q->mirrorState();
    }
    m_positionMs = positionMs;
    Q_EMIT changed();
}

bool Session::running() const
{
    const ImageSource* q = source();
    return q != nullptr && q->stateRunning();
}

std::int64_t Session::positionMs() const
{
    const ImageSource* q = source();
    return q != nullptr ? q->statePositionMs() : m_positionMs;
}

std::int64_t Session::secondPositionMs() const
{
    const ImageSource* q = source();
    return q != nullptr ? q->stateSecondPositionMs() : -1;
}

void Session::setLoop(bool an)
{
    if (an == m_loop) return;
    m_loop = an;
    QSettings().setValue(kLoop, an);
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().setLoop(an);
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::onTick()
{
    ImageSource* q = source();
    if (q == nullptr)
    {
        m_tickTimer->stop();
        return;
    }
    // Rechnet der Render-Thread gerade nicht (Fenster verdeckt), spiegelt
    // niemand den Stand — dann hier, aber ohne auf ihn zu warten.
    if (m_widget.renderMutex().tryLock())
    {
        q->mirrorState();
        syncKaraoke(*q);  // S101: was im Panel Karaoke geschah, gilt auch hier
        m_widget.renderMutex().unlock();
    }
    // Effect Chain (C3c): nachholen, was noch offen ist — und folgen, wenn der
    // festgehaltene Clip einen anderen Renderer hat (oder keinen mehr).
    if (m_bindingPending || q->pinRevision() != m_pinRevision)
    {
        m_pinRevision = q->pinRevision();
        bindChain();
        q = source();
        if (q == nullptr) return;
    }
    // H2 a (Stufe 29e): Play wartete auf die Toene der Loop-Clips — jetzt sind sie da
    if (m_isWaitingForTones && tonesPresent())
    {
        m_isWaitingForTones = false;
        startClock();
    }
    routeAudio(*q);  // C5: der Audiokanal fuehrt den Player
    if (q->stateAtEnd())
    {
        switch (atEnd())
        {
            case AtEnd::Hold:
                break;
            case AtEnd::ToStart:
                stop();
                break;
            case AtEnd::ComposerOff:
                setAn(false);
                m_positionMs = 0;
                Q_EMIT changed();
                return;
        }
    }
    Q_EMIT bar();
}

// =============================================================================
// Der Audiokanal (C5)
// =============================================================================

namespace
{
Session* g_leadingSession = nullptr;  ///< wer den Player fuehrt — es gibt nur einen Player
}  // namespace

Session::~Session()
{
    if (g_leadingSession == this) g_leadingSession = nullptr;
}

Session* Session::leadingSession()
{
    return g_leadingSession;
}

void Session::routeAudio(ImageSource& q)
{
    IAudioPlayer* player = m_widget.serviceContainer().tryResolve<IAudioPlayer>();
    IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>();
    if (player == nullptr || engine == nullptr || m_composition.audioChannel() < 0)
    {
        releaseAudio();  // kein Player, keine Engine oder kein eingeschalteter Audio-Kanal
        return;
    }
    if (!m_audio.isLeading())
    {
        if (g_leadingSession != nullptr && g_leadingSession != this) return;  // eine andere Sitzung hat ihn
        if (m_audioFailed) return;
        if (!m_audio.apply(*engine, *player))
        {
            m_audioFailed = true;
            BasicLogger::logWarning("Composer: the audio engine has no mixer — audio channels stay silent");
            return;
        }
        g_leadingSession = this;
        m_songWasRunning = false;
        m_reportedRunning = -1;
        m_positionTicks = 0;
        m_audioState = {};
        BasicLogger::logInfo("Composer: the audio channels play through the mixer");
        Q_EMIT changed();
    }
    // Die Uhr fuehrt: die Stelle aus dem gespiegelten Stand, auf JETZT
    // hochgerechnet — ohne auf den Render-Thread zu warten, und ohne dass ein
    // langes Bild dort die Stelle veralten laesst.
    const bool running = q.stateRunning();
    // In der Schleife mit Ueberlappung (S99) kommen die zweite Stelle und die
    // Zeit bis zum Umschlag dazu.
    const ImageSource::Positions positions = q.statePositionsNow();
    AudioRouting::Result result = m_audio.bar(m_composition, positions.positionMs, running,
                                                LoopPlacement{positions.secondMs, positions.wrapInMs});
    IEventBus* bus = m_widget.serviceContainer().tryResolve<IEventBus>();
    // Der Player hat dazwischengefunkt (etwa ein Doppelklick im Audio Browser)
    // und ist wieder angehalten: seine Meldungen gelten nicht — den laufenden
    // Song und „laeuft" noch einmal melden.
    if (result.playerHalted)
    {
        m_reportedRunning = -1;
        if (result.hasSong && !result.songChanged && m_audioState.hasSong)
        {
            result.songChanged = true;
            result.song = m_audioState.song;
        }
    }

    // Der ausgeschaltete Clip ist vorbei (S130, C1 c): das zuerst melden — ein
    // Songwechsel im selben Takt kommt danach und gilt.
    if (!result.hasDisabled && m_audioState.hasDisabled)
    {
        m_audioState.hasDisabled = false;
        m_audioState.out = {};
        if (bus != nullptr) bus->publish(DisabledClipEvent{});
    }

    // Der laufende Song geht dieselben Wege wie ein Titel des Players — ueber
    // den Bus: der Songwechsel (Tags, Songtext, Tag View, Audio Browser,
    // Player-Panel), die Stelle im Song und „laeuft" (Player-Panel, Renderer).
    if (result.songChanged)
    {
        m_audioState.hasSong = true;
        m_audioState.song = result.song;
        if (bus != nullptr)
        {
            TrackChangedEvent event;
            event.track = result.song;
            bus->publish(event);
        }
        BasicLogger::logInfo("Composer: current song: " +
                             QFileInfo(result.song.filePath).fileName().toStdString());
    }
    // „laeuft" am Bus heisst: die KOMPOSITION laeuft (Entscheid Patrik S98: der
    // Play-Knopf des Player-Panels zeigt, was ein Druck auf ihn tut — auch in
    // einer Luecke).
    if (bus != nullptr && m_reportedRunning != (running ? 1 : 0))
    {
        PlaybackStateEvent state;
        state.state = running ? PlaybackState::Playing : PlaybackState::Paused;
        state.previousState = m_reportedRunning == 1 ? PlaybackState::Playing : PlaybackState::Paused;
        m_reportedRunning = running ? 1 : 0;
        bus->publish(state);
        m_songWasRunning = !result.songRunning;  // der Renderer hoert am Bus mit: gleich richtigstellen
    }
    // Die Stelle im Song: an den Renderer in jedem Takt, an den Bus etwa
    // zehnmal je Sekunde — und sofort nach einem Songwechsel oder Sprung. In
    // einer Luecke kommt keine: der Balken des Player-Panels haelt.
    if (result.hasSong)
    {
        const int position = static_cast<int>(result.songPositionMs);
        const bool jump = std::abs(position - m_audioState.positionMs) > 500;
        ++m_positionTicks;
        if (result.songChanged ||
            (position != m_audioState.positionMs && (m_positionTicks >= 3 || jump)))
        {
            m_positionTicks = 0;
            m_audioState.positionMs = position;
            if (bus != nullptr)
            {
                PlaybackPositionEvent place;
                place.positionMs = position;
                place.durationMs = result.songDurationMs;
                place.progress = result.songDurationMs > 0
                                   ? static_cast<float>(position) / static_cast<float>(result.songDurationMs)
                                   : 0.0f;
                bus->publish(place);
            }
        }
        MultiEffectVisualizer::notifyPlayPosition(result.songPositionMs);
    }
    // Nur ein ausgeschalteter Clip an der Stelle (S130, C1 c): an das
    // Player-Panel allein, mit seiner Stelle etwa zehnmal je Sekunde — nicht an
    // den Renderer und nicht als Songwechsel.
    if (result.hasDisabled)
    {
        const bool fresh = result.disabledChanged || !m_audioState.hasDisabled || result.playerHalted;
        if (result.disabledChanged)
        {
            m_audioState.out = result.out;
        }
        m_audioState.hasDisabled = true;
        const int position = static_cast<int>(result.disabledPositionMs);
        const bool jump = std::abs(position - m_audioState.disabledPositionMs) > 500;
        ++m_disabledTicks;
        if (fresh || (position != m_audioState.disabledPositionMs && (m_disabledTicks >= 3 || jump)))
        {
            m_disabledTicks = 0;
            m_audioState.disabledPositionMs = position;
            if (bus != nullptr)
            {
                DisabledClipEvent event;
                event.clip = m_audioState.out;
                event.positionMs = position;
                bus->publish(event);
            }
        }
    }
    // Dem Renderer gilt „laeuft" fuer den SONG: in einer Luecke und nach dem
    // Ende eines Songs zaehlen Karaoke und Lyrics nicht weiter.
    if (result.songRunning != m_songWasRunning || result.songChanged)
    {
        m_songWasRunning = result.songRunning;
        MultiEffectVisualizer::notifyPlayState(m_songWasRunning);
    }
}

bool Session::seekInSong(double share)
{
    // zeigt das Player-Panel einen ausgeschalteten Clip (S130, C1 c), gilt der Klick ihm
    const std::int64_t target = m_audioState.hasDisabled ? m_audio.positionInDisabled(m_composition, share)
                                                : m_audio.positionInRunning(m_composition, share);
    if (target < 0) return false;
    jumpTo(target);
    return true;
}

void Session::releaseAudio(bool notifyBus)
{
    m_audioFailed = false;
    if (!m_audio.isLeading()) return;
    const int repositionCount = m_audio.repositionCount();
    // Einstellung (Wunsch Patrik S98): spielte der Player, als der Composer den
    // Ton uebernahm, spielt er jetzt weiter — nicht beim Beenden der App
    m_audio.releaseHold(notifyBus && playerResumesPlaying());
    if (g_leadingSession == this) g_leadingSession = nullptr;
    BasicLogger::logInfo("Composer: the player is back with the playlist (audio sources realigned " +
                         std::to_string(repositionCount) + " times)");
    // Der Titel des Players gilt wieder als laufender Song — sonst zeigten
    // Karaoke und Tag View weiter den letzten Song der Komposition.
    if (notifyBus)
    {
        IAudioPlayer* player = m_widget.serviceContainer().tryResolve<IAudioPlayer>();
        IEventBus* bus = m_widget.serviceContainer().tryResolve<IEventBus>();
        const bool isPlaying = player != nullptr && player->isPlaying();
        if (player != nullptr && player->hasTrack())
        {
            if (bus != nullptr)
            {
                TrackChangedEvent event;
                event.track = player->currentTrack();
                event.playlistIndex = player->playlistIndex();
                bus->publish(event);
                PlaybackPositionEvent place;
                place.positionMs = player->positionMs();
                place.durationMs = player->durationMs();
                place.progress = player->positionFraction();
                bus->publish(place);
            }
            MultiEffectVisualizer::notifyPlayPosition(player->positionMs());
        }
        // Der Player hat keinen Titel (Entscheid Patrik S99: a): ein leerer
        // Songwechsel — sonst zeigten Player-Panel, Tag View, Karaoke und Audio
        // Browser weiter den letzten Song der Komposition. Nur, wenn ueberhaupt
        // einer gemeldet war.
        else if (bus != nullptr && (m_audioState.hasSong || m_audioState.hasDisabled))
        {
            bus->publish(TrackChangedEvent{});
        }
        // auch ohne Titel im Player: das Player-Panel erfaehrt, dass der
        // Composer den Ton nicht mehr fuehrt (Play-Knopf, Loop-Knopf)
        if (bus != nullptr)
        {
            PlaybackStateEvent state;
            state.state = isPlaying ? PlaybackState::Playing : PlaybackState::Paused;
            state.previousState = m_reportedRunning == 1 ? PlaybackState::Playing : PlaybackState::Paused;
            bus->publish(state);
        }
        MultiEffectVisualizer::notifyPlayState(isPlaying);
        m_songWasRunning = false;
        m_reportedRunning = -1;
        m_audioState = {};
    }
    Q_EMIT changed();
}

bool Session::jumpToSong(bool before)
{
    const std::int64_t target = AudioRouting::songStart(m_composition, positionMs(), before);
    if (target < 0) return false;
    jumpTo(target);
    return true;
}

// =============================================================================
// Einstellungen
// =============================================================================

bool Session::resumeAn()
{
    return QSettings().value(kResume, false).toBool();
}

void Session::setResume(bool an)
{
    QSettings().setValue(kResume, an);
}

bool Session::openHolds()
{
    return QSettings().value(kOpenHolds, false).toBool();
}

void Session::setOpenHolds(bool holds)
{
    QSettings().setValue(kOpenHolds, holds);
}

bool Session::playerResumesPlaying()
{
    return QSettings().value(kPlayerResumes, true).toBool();
}

void Session::setPlayerResumesPlaying(bool an)
{
    QSettings().setValue(kPlayerResumes, an);
}

bool Session::resumesWhenSwitchedOn()
{
    return QSettings().value(kResumesWhenSwitchedOn, true).toBool();
}

void Session::setResumesWhenSwitchedOn(bool an)
{
    QSettings().setValue(kResumesWhenSwitchedOn, an);
}

std::int64_t Session::newClipMs()
{
    const int seconds = QSettings().value(kNewClip, static_cast<int>(kNewClipMs / 1000)).toInt();
    return static_cast<std::int64_t>(std::clamp(seconds, 1, 600)) * 1000;
}

void Session::setNewClipSeconds(int seconds)
{
    QSettings().setValue(kNewClip, std::clamp(seconds, 1, 600));
}

bool Session::followPlayheadOn()
{
    return QSettings().value(kFollowPlayheadOn, true).toBool();
}

void Session::setFollowPlayheadOn(bool an)
{
    QSettings().setValue(kFollowPlayheadOn, an);
}

bool Session::followPlayheadPageWise()
{
    return QSettings().value(kFollowPlayheadKind, 0).toInt() == 1;
}

void Session::setFollowPlayheadPageWise(bool pageWise)
{
    QSettings().setValue(kFollowPlayheadKind, pageWise ? 1 : 0);
}

bool Session::sichttestPlaysAfterLoad()
{
    return QSettings().value(kSichttestPlays, false).toBool();
}

void Session::setSichttestPlaysAfterLoad(bool an)
{
    QSettings().setValue(kSichttestPlays, an);
}

AtEnd Session::atEnd()
{
    const int value = QSettings().value(kAtEnd, 0).toInt();
    return value == 1 ? AtEnd::ToStart : value == 2 ? AtEnd::ComposerOff : AtEnd::Hold;
}

void Session::setAtEnd(AtEnd art)
{
    QSettings().setValue(kAtEnd, static_cast<int>(art));
}

// =============================================================================
// Ueber den Neustart
// =============================================================================

void Session::saveState() const
{
    std::int64_t position = m_positionMs;
    bool wasRunning = false;
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        position = q->clock().returnMs();  // im Fenster der Schleife die hintere Stelle
        wasRunning = q->clock().running();
    }
    QSettings s;
    s.setValue(kStateFile, m_loaded ? m_file : QString());
    s.setValue(kStateOn, an());
    s.setValue(kStatePosition, static_cast<qlonglong>(position));
    s.setValue(kStateWasRunning, wasRunning);
}

bool Session::redo(QStringList* report)
{
    QSettings s;
    const QString file = s.value(kStateFile).toString();
    if (file.isEmpty() || !QFileInfo::exists(file)) return false;
    if (!load(file, report)) return false;
    BasicLogger::logInfo("Composer: restored composition: " +
                         QDir::toNativeSeparators(file).toStdString());
    if (!resumeAn()) return true;  // im Panel, Composer aus — die Effektkette laeuft

    jumpTo(s.value(kStatePosition, 0).toLongLong());
    if (s.value(kStateOn, false).toBool())
    {
        setAn(true);
        if (s.value(kStateWasRunning, false).toBool()) play();
        BasicLogger::logInfo("Composer: resumed at " + std::to_string(positionMs() / 1000) + " s");
    }
    return true;
}

void Session::logMeasurement()
{
    QStringList rows;
    {
        QMutexLocker support(&m_widget.renderMutex());
        const ImageSource* q = source();
        if (q == nullptr) return;
        rows = q->measurement().alsText() + q->startUpText();
    }
    for (const QString& row : rows) BasicLogger::logInfo(row.toStdString());
}

}  // namespace lumi::composer
