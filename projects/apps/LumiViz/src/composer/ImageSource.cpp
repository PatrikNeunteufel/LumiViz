/**
 * @file Bildquelle.cpp
 * @brief Composer: die Komposition als Bildquelle der App (Stufe C2a)
 */

#include "composer/ImageSource.hpp"

#include "composer/Playback.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <QFileInfo>
#include <QOpenGLContext>
#include <QOpenGLFunctions>

#include <algorithm>

namespace lumi::composer
{

namespace
{

// GL_NVX_gpu_memory_info (NVIDIA)
constexpr GLenum kMemoryTotalNvx = 0x9048;  // GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX
constexpr GLenum kMemoryFreeNvx = 0x9049;    // GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX

// GL_ATI_meminfo (AMD)
constexpr GLenum kTextureFreeAti = 0x87FC;  // TEXTURE_FREE_MEMORY_ATI

/// Freier Grafikspeicher in kB; negativ = der Treiber nennt ihn nicht.
int freeMemoryKb(QOpenGLContext& context, int* totalKb)
{
    QOpenGLFunctions* f = context.functions();
    if (context.hasExtension(QByteArrayLiteral("GL_ATI_meminfo")))
    {
        // AMD: vier Werte, der erste ist der freie Texturspeicher in kB; eine
        // Gesamtgroesse nennt die Erweiterung nicht
        GLint values[4] = {-1, -1, -1, -1};
        f->glGetIntegerv(kTextureFreeAti, values);
        if (totalKb != nullptr) *totalKb = -1;
        return values[0];
    }
    if (!context.hasExtension(QByteArrayLiteral("GL_NVX_gpu_memory_info"))) return -1;
    GLint free = -1;
    f->glGetIntegerv(kMemoryFreeNvx, &free);
    if (totalKb != nullptr)
    {
        GLint total = -1;
        f->glGetIntegerv(kMemoryTotalNvx, &total);
        *totalKb = total;
    }
    return free;
}

}  // namespace

QStringList Measurement::alsText() const
{
    QStringList z;
    if (images == 0)
    {
        z << QStringLiteral("Composer: summary — no frame computed");
        return z;
    }
    z << QStringLiteral("Composer: summary — %1 frames computed in %2 s (%3 per second)")
             .arg(images)
             .arg(durationSeconds, 0, 'f', 1)
             .arg(durationSeconds > 0.0 ? images / durationSeconds : 0.0, 0, 'f', 1);
    z << QStringLiteral("  on %1, image %2 x %3").arg(gpu).arg(size.width()).arg(size.height());
    z << QStringLiteral("  compute (CPU side): mean %1 ms, longest %2 ms at %3 s, first frame %4 ms, "
                        "longest after the first %5 ms at %6 s")
             .arg(computeMeanMs(), 0, 'f', 3)
             .arg(computeMaxMs, 0, 'f', 1)
             .arg(static_cast<double>(computeMaxPositionMs) / 1000.0, 0, 'f', 2)
             .arg(firstFrameMs, 0, 'f', 1)
             .arg(laterMaxMs, 0, 'f', 1)
             .arg(static_cast<double>(laterMaxPositionMs) / 1000.0, 0, 'f', 2);
    z << QStringLiteral("  present (CPU side): mean %1 ms, longest %2 ms")
             .arg(drawMeanMs(), 0, 'f', 3)
             .arg(drawMaxMs, 0, 'f', 2);
    z << QStringLiteral("  renderers at once: at most %1").arg(rendererMax);
    if (memoryFreeBeforeKb >= 0 && memoryFreeLowestKb >= 0)
    {
        z << QStringLiteral("  video memory (driver, whole system): free before %1 MB, lowest %2 MB, "
                            "difference %3 MB, total %4")
                 .arg(memoryFreeBeforeKb / 1024)
                 .arg(memoryFreeLowestKb / 1024)
                 .arg((memoryFreeBeforeKb - memoryFreeLowestKb) / 1024)
                 .arg(memoryTotalKb >= 0 ? QStringLiteral("%1 MB").arg(memoryTotalKb / 1024)
                                            : QStringLiteral("unknown"));
    }
    else
    {
        z << QStringLiteral("  video memory: not available (driver has neither "
                            "GL_NVX_gpu_memory_info nor GL_ATI_meminfo)");
    }
    return z;
}

ImageSource::ImageSource() = default;

ImageSource::ImageSource(Clock clock) : m_clock(std::move(clock)) {}

ImageSource::~ImageSource() = default;

// =============================================================================
// Steuerung
// =============================================================================

void ImageSource::setComposition(Composition composition)
{
    m_sanitizeReport.clear();
    composition.sanitize(&m_sanitizeReport);
    m_clock.stop();
    m_clock.setLengthMs(composition.length());
    m_clock.setOverlapMs(composition.overlap());
    m_clock.toStart();
    m_pending = std::move(composition);
    m_newComposition = true;
    m_replaceOnly = false;
    ++m_requestNumber;  // erst mit dem naechsten Bild gilt wieder, was `festerRenderer` sagt
}

// =============================================================================
// Ein Clip fuer Effect Chain festhalten (C3c)
// =============================================================================

void ImageSource::pinClip(int channel, int clip)
{
    if (channel == m_pinnedChannel && clip == m_pinnedClip) return;
    m_pinnedChannel = channel;
    m_pinnedClip = clip;
    ++m_requestNumber;
}

const MultiEffectVisualizer* ImageSource::pinnedRendererViewOnly() const
{
    const MultiEffectVisualizer* renderer = nullptr;
    if (m_playback != nullptr)
    {
        const auto fixed = m_playback->fixed();
        renderer = m_playback->rendererOf(fixed.first, fixed.second);
    }
    // Zwischen Aufraeumen und Anlegen (der GL-Kontext war weg) wartet er geparkt.
    if (renderer == nullptr && m_park.adoptable) renderer = m_park.parked.get();
    return renderer;
}

MultiEffectVisualizer* ImageSource::pinnedRenderer()
{
    auto* renderer = const_cast<MultiEffectVisualizer*>(pinnedRendererViewOnly());
    if (renderer == nullptr) return nullptr;
    m_park.protectedRenderer = renderer;
    // Ein frueher herausgegebener, inzwischen geparkter Renderer ist damit frei.
    if (m_park.parked != nullptr && m_park.parked.get() != renderer && !m_park.adoptable)
        m_clearParking = true;
    return renderer;
}

void ImageSource::renamePinnedClip(const QString& file)
{
    if (m_playback != nullptr) m_playback->renamePinnedClip(file);
}

void ImageSource::releaseHold()
{
    m_park.protectedRenderer = nullptr;
    // Ein geparkter Renderer, den kein Clip wiederbekommt, kann jetzt gehen —
    // geloescht wird auf dem Render-Thread (er hat den GL-Kontext).
    if (m_park.parked != nullptr && !m_park.adoptable) m_clearParking = true;
}

void ImageSource::replaceComposition(Composition composition)
{
    const bool wasRunning = m_clock.running();
    // im Fenster der Schleife die hintere Stelle: danach laufen wieder beide
    const std::int64_t position = m_clock.returnMs();
    // Wartet schon eine ganz neue Komposition, bleibt es dabei: dann ist das
    // hier deren geaenderte Fassung, und alte Renderer gehoeren ihr nicht.
    const bool entirelyNew = m_newComposition && !m_replaceOnly;
    setComposition(std::move(composition));
    m_replaceOnly = !entirelyNew;
    m_clock.jumpTo(position);  // geklemmt, falls die Komposition kuerzer wurde
    if (wasRunning && (m_clock.lengthMs() <= 0 || m_clock.positionMs() < m_clock.lengthMs())) m_clock.start();
}

int ImageSource::rendererCount() const
{
    return m_playback != nullptr ? m_playback->rendererCount() : 0;
}

int ImageSource::mixedClips() const
{
    return m_playback != nullptr ? m_playback->mixedClips() : 0;
}

bool ImageSource::karaokeOverlaid() const
{
    return m_playback != nullptr && m_playback->karaokeOverlaid();
}

void ImageSource::setKaraokeLayer(lumi::multieffect::ChainNode layer)
{
    m_karaokeLayer = std::move(layer);
    m_karaokeLayerNew = true;
}

const MultiEffectVisualizer* ImageSource::karaokeHolderViewOnly() const
{
    return m_playback != nullptr ? m_playback->karaokeHolder() : nullptr;
}

QStringList ImageSource::startUpText() const
{
    QStringList z;
    if (m_measurement.longFramesTotal > 0)
    {
        QStringList parts;
        for (const Measurement::LongFrame& b : m_measurement.longFrames)
            parts << QStringLiteral("%1 s: %2 ms")
                         .arg(static_cast<double>(b.positionMs) / 1000.0, 0, 'f', 2)
                         .arg(b.ms, 0, 'f', 0);
        z << QStringLiteral("  long frames after the first (over %1 ms): %2 — %3")
                 .arg(Measurement::kLongMs, 0, 'f', 0)
                 .arg(m_measurement.longFramesTotal)
                 .arg(parts.join(QStringLiteral(", ")));
    }
    // Nach dem Aufraeumen (App beendet, Fenster abgedockt) gibt es die
    // Wiedergabe nicht mehr — dann gilt, was sie zuletzt wusste.
    if (m_playback == nullptr) return z + m_lastStartUp;
    for (const StartUp& a : m_playback->startUps())
    {
        z << QStringLiteral("  start-up at %1 s, CH%2 clip %3 (%4): load %5 ms, initialize %6 ms, "
                            "first frame %7 ms, second frame %8 ms, total %9 ms — %10")
                 .arg(static_cast<double>(a.positionMs) / 1000.0, 0, 'f', 2)
                 .arg(a.channel + 1)
                 .arg(a.clip + 1)
                 .arg(a.prewarmed ? QStringLiteral("warmed up") : QStringLiteral("on entry"))
                 .arg(a.loadMs, 0, 'f', 1)
                 .arg(a.creationMs, 0, 'f', 1)
                 .arg(a.firstFrameMs, 0, 'f', 1)
                 .arg(a.secondFrameMs, 0, 'f', 1)
                 .arg(a.sumMs(), 0, 'f', 1)
                 .arg(QFileInfo(a.file).fileName());
    }
    return z;
}

QStringList ImageSource::report() const
{
    QStringList all = m_sanitizeReport;
    if (m_playback != nullptr) all += m_playback->report();
    return all;
}

// =============================================================================
// IVisualizer (Render-Thread)
// =============================================================================

void ImageSource::initialize()
{
    m_playback = std::make_unique<Playback>();
    m_playback->setParkingSlot(&m_park);
    m_karaokeLayerNew = m_karaokeLayer.has_value();  // die neue Wiedergabe kennt sie noch nicht
    m_supplied.clear();
    m_frameValid = false;
    m_lastPosition = -1;
    // Eine vor dem Anlegen gesetzte Komposition wartet in m_wartend; eine vor
    // einem cleanup schon uebernommene wird wieder vorgelegt.
    m_newComposition = true;
    m_created = true;
}

void ImageSource::resize(const QSize& size)
{
    m_size = size;
}

void ImageSource::cleanup()
{
    if (m_playback != nullptr)
    {
        // Der Anlauf je Clip fuer die Zusammenfassung beim Beenden der App:
        // nur die Zeilen der Clips, ohne die Zeile der langen Bilder davor
        m_lastStartUp = startUpText();
        if (m_measurement.longFramesTotal > 0 && !m_lastStartUp.isEmpty()) m_lastStartUp.removeFirst();
        // Die Komposition ueberlebt das Aufraeumen — ausser es wartet schon
        // eine neuere.
        if (!m_newComposition)
        {
            m_pending = m_playback->composition();
            m_sameAfterCreation = true;  // der festgehaltene Clip ist noch derselbe
        }
        // entlaedt alle Renderer (braucht den GL-Kontext); einen, an dem die
        // Oberflaeche haengt, parkt sie stattdessen in m_park
        m_playback.reset();
    }
    m_supplied.clear();
    m_frameValid = false;
    m_created = false;
}

void ImageSource::render(float deltaTime)
{
    mirrorState();  // fuer die Anzeige im Panel, auch wenn nichts gerechnet wird
    QOpenGLContext* context = QOpenGLContext::currentContext();
    if (!m_created || m_playback == nullptr || context == nullptr || m_size.isEmpty()) return;

    // Ein freigegebener, geparkter Renderer geht hier — mit dem GL-Kontext.
    if (m_clearParking)
    {
        if (m_park.parked != nullptr && m_park.parked.get() != m_park.protectedRenderer &&
            !m_park.adoptable)
            m_park.parked.reset();
        m_clearParking = false;
    }

    // Die Karaoke-Ebene der App (S101) geht an die Wiedergabe weiter.
    if (m_karaokeLayerNew && m_karaokeLayer.has_value())
    {
        m_playback->setKaraokeLayer(*m_karaokeLayer);
        m_karaokeLayerNew = false;
    }

    const int requestNumber = m_requestNumber.load();  // was dieses Bild verarbeitet
    bool fresh = false;
    if (m_newComposition)
    {
        if (m_replaceOnly)
        {
            // Eine bearbeitete Fassung behaelt die Renderer ihrer Clips (C3c):
            // das Visual laeuft weiter, statt von vorn zu beginnen. Das
            // Festhalten folgt dabei seinem Renderer an den neuen Platz —
            // und mit ihm der Wunsch, wenn die GUI inzwischen nichts anderes
            // verlangt hat (sie nennt denselben Clip sonst gleich selbst
            // unter seiner neuen Nummer).
            const std::pair<int, int> previous = m_playback->fixed();
            m_playback->replaceComposition(std::move(m_pending));
            if (std::pair<int, int>{m_pinnedChannel, m_pinnedClip} == previous)
            {
                const auto fixed = m_playback->fixed();
                m_pinnedChannel = fixed.first;
                m_pinnedClip = fixed.second;
            }
        }
        else
        {
            // Dieselbe Komposition nach dem Verlust des GL-Kontexts: der
            // festgehaltene Clip bekommt seinen geparkten Renderer wieder.
            const bool sameComposition = m_sameAfterCreation;
            const bool adoptable = m_park.adoptable;
            m_playback->setComposition(std::move(m_pending));
            if (sameComposition)
            {
                m_playback->setPinned(m_pinnedChannel, m_pinnedClip, false);
                m_park.adoptable = adoptable;
            }
        }
        m_sameAfterCreation = false;
        m_pending = Composition{};
        m_newComposition = false;
        m_replaceOnly = false;
        m_supplied.clear();
        fresh = true;
    }
    // Der Wunsch der GUI: einen (anderen) Clip festhalten
    if (m_playback->fixed() != std::pair<int, int>{m_pinnedChannel, m_pinnedClip})
        m_playback->setPinned(m_pinnedChannel, m_pinnedClip, true);
    // Ein neuer Wunsch rechnet einmal — auch bei stehender Uhr —, damit der
    // festgehaltene Clip seinen Renderer bekommt.
    if (requestNumber != m_appliedNumber.load()) fresh = true;
    // Haengt Effect Chain an einem Clip, wird auch bei stehender Uhr jedes
    // Bild gerechnet (mit Zeitschritt null): eine Aenderung an seiner Kette
    // soll sofort zu sehen sein, nicht erst nach Play.
    if (m_park.protectedRenderer != nullptr) fresh = true;

    const bool running = m_clock.running();
    const std::int64_t position = m_clock.positionMs();
    // Steht die Uhr, stehen die Clips — die Karaoke-Ebene aber laeuft weiter
    // (Befund Patrik S94): solange sie an ist (und ein Bild danach, damit sie
    // auch wieder verschwindet), wird neu gemischt, ohne die Clips zu rechnen.
    const bool karaoke = MultiEffectVisualizer::karaokeEbene();
    const bool clipsStopped = !running && !fresh && m_frameValid && position == m_lastPosition &&
                             m_size == m_lastSize;
    if (!clipsStopped || karaoke || m_lastKaraoke)
    {
        m_lastKaraoke = karaoke;
        if (m_measurement.images == 0)
        {
            m_runtime.start();
            m_measurement.gpu = QString::fromLatin1(
                reinterpret_cast<const char*>(context->functions()->glGetString(GL_RENDERER)));
            m_measurement.memoryFreeBeforeKb = freeMemoryKb(*context, &m_measurement.memoryTotalKb);
            m_measurement.memoryFreeLowestKb = m_measurement.memoryFreeBeforeKb;
        }
        QElapsedTimer clock;
        clock.start();
        // Steht die Uhr, laeuft auch die Zeit der Visuals nicht weiter.
        // Ueberlappung in der Schleife (S99): im Fenster die zweite Stelle, und
        // wie lange es bis zum Umschlag dauert (zum Vorwaermen der ersten Clips)
        Playback::LoopPlacement loop;
        loop.secondMs = m_clock.secondPositionMs();
        if (running && m_clock.loop() && m_clock.lengthMs() > 0)
            loop.wrapInMs = m_clock.roundTripMs() - position;
        m_frameValid = m_playback->render(position, (running || clipsStopped) ? deltaTime : 0.0f,
                                            m_size, clipsStopped, loop);
        const double ms = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
        m_lastPosition = position;
        m_lastSize = m_size;
        ++m_computed;
        supplyNew();

        // Der festgehaltene Clip (C3c): hat er einen anderen Renderer als im
        // Bild davor, merkt es die GUI am Zaehler; der Wunsch ist verarbeitet.
        {
            const auto fixed = m_playback->fixed();
            MultiEffectVisualizer* const now = m_playback->rendererOf(fixed.first, fixed.second);
            if (now != m_lastPinned)
            {
                m_lastPinned = now;
                ++m_pinRevision;
            }
            m_appliedNumber.store(requestNumber);
        }

        // --- Messung (C2a)
        if (m_measurement.images == 0)
        {
            m_measurement.firstFrameMs = ms;
        }
        else
        {
            if (ms > m_measurement.laterMaxMs)
            {
                m_measurement.laterMaxMs = ms;
                m_measurement.laterMaxPositionMs = position;
            }
            if (ms > Measurement::kLongMs)
            {
                ++m_measurement.longFramesTotal;
                if (static_cast<int>(m_measurement.longFrames.size()) < Measurement::kLongFramesMax)
                    m_measurement.longFrames.push_back({position, ms, m_playback->rendererCount()});
            }
        }
        ++m_measurement.images;
        m_measurement.durationSeconds = static_cast<double>(m_runtime.nsecsElapsed()) / 1.0e9;
        m_measurement.computeSumMs += ms;
        if (ms > m_measurement.computeMaxMs)
        {
            m_measurement.computeMaxMs = ms;
            m_measurement.computeMaxPositionMs = position;
        }
        m_measurement.size = m_size;
        m_measurement.rendererMax = std::max(m_measurement.rendererMax, m_playback->rendererCount());
        if (m_measurement.memoryFreeBeforeKb >= 0)
        {
            const int free = freeMemoryKb(*context, nullptr);
            if (free >= 0) m_measurement.memoryFreeLowestKb = std::min(m_measurement.memoryFreeLowestKb, free);
        }
    }

    const unsigned int target =
        m_target >= 0 ? static_cast<unsigned int>(m_target) : context->defaultFramebufferObject();
    if (m_frameValid)
    {
        QElapsedTimer clock;
        clock.start();
        m_playback->mixer().drawInto(target, m_size);
        const double ms = static_cast<double>(clock.nsecsElapsed()) / 1.0e6;
        ++m_measurement.drawn;
        m_measurement.drawSumMs += ms;
        m_measurement.drawMaxMs = std::max(m_measurement.drawMaxMs, ms);
    }
    else
    {
        QOpenGLFunctions* f = context->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, target);
        f->glViewport(0, 0, m_size.width(), m_size.height());
        f->glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        f->glClear(GL_COLOR_BUFFER_BIT);
    }
}

// =============================================================================
// Audiodaten
// =============================================================================

void ImageSource::updateSpectrum(const float* spectrum, int count)
{
    if (spectrum == nullptr || count <= 0) return;
    m_spectrum.assign(spectrum, spectrum + count);
    if (m_playback == nullptr) return;
    m_playback->forEachRenderer([&](MultiEffectVisualizer& r) {
        r.updateSpectrum(spectrum, count);
        ++m_audioPassed;
    });
}

void ImageSource::updateWaveform(const float* waveform, int count)
{
    if (waveform == nullptr || count <= 0) return;
    m_waveform.assign(waveform, waveform + count);
    if (m_playback == nullptr) return;
    m_playback->forEachRenderer([&](MultiEffectVisualizer& r) {
        r.updateWaveform(waveform, count);
        ++m_audioPassed;
    });
}

void ImageSource::updateAudioStereo(const float* specInterleaved, int binsPerCh,
                                   const float* waveInterleaved, int frames, int channels)
{
    const int channelCount = std::max(1, channels);
    if (specInterleaved != nullptr && binsPerCh > 0)
        m_spectrumStereo.assign(specInterleaved,
                                specInterleaved + static_cast<size_t>(binsPerCh) * channelCount);
    else
        m_spectrumStereo.clear();
    if (waveInterleaved != nullptr && frames > 0)
        m_waveStereo.assign(waveInterleaved, waveInterleaved + static_cast<size_t>(frames) * channelCount);
    else
        m_waveStereo.clear();
    m_stereoBins = binsPerCh;
    m_stereoFrames = frames;
    m_stereoChannels = channelCount;
    if (m_playback == nullptr) return;
    m_playback->forEachRenderer([&](MultiEffectVisualizer& r) {
        r.updateAudioStereo(specInterleaved, binsPerCh, waveInterleaved, frames, channels);
        ++m_audioPassed;
    });
}

void ImageSource::passAll(MultiEffectVisualizer& renderer)
{
    if (!m_spectrum.empty())
    {
        renderer.updateSpectrum(m_spectrum.data(), static_cast<int>(m_spectrum.size()));
        ++m_audioPassed;
    }
    if (!m_waveform.empty())
    {
        renderer.updateWaveform(m_waveform.data(), static_cast<int>(m_waveform.size()));
        ++m_audioPassed;
    }
    if (m_stereoChannels > 0)
    {
        renderer.updateAudioStereo(m_spectrumStereo.empty() ? nullptr : m_spectrumStereo.data(),
                                   m_stereoBins,
                                   m_waveStereo.empty() ? nullptr : m_waveStereo.data(),
                                   m_stereoFrames, m_stereoChannels);
        ++m_audioPassed;
    }
}

void ImageSource::supplyNew()
{
    std::vector<MultiEffectVisualizer*> now;
    m_playback->forEachRenderer([&](MultiEffectVisualizer& r) {
        now.push_back(&r);
        if (std::find(m_supplied.begin(), m_supplied.end(), &r) == m_supplied.end())
            passAll(r);
    });
    m_supplied = std::move(now);
}

}  // namespace lumi::composer
