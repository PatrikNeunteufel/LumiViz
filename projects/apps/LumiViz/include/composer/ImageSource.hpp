/**
 * @file Bildquelle.hpp
 * @brief Composer: die Komposition als Bildquelle der App
 *        (docs/ui/Composer_Konzept.md §5, §12.2 Naht R3, Stufe C2a)
 *
 * Die Bildquelle setzt sich ueber die Composer-Naht R3 an die Stelle des einen
 * Renderers: der Render-Thread ruft sie je Bild, sie fragt ihre Uhr nach der
 * Stelle, laesst die Wiedergabe das Bild dieser Stelle rechnen und zeichnet
 * das Gemischte ins Fenster. Audiodaten reicht sie an die Renderer der Clips
 * weiter.
 *
 * **Steht die Uhr, stehen die Clips:** gerechnet werden sie nur, wenn die Uhr
 * laeuft oder sich Stelle, Groesse oder Komposition geaendert haben. Sonst
 * wird das letzte Gemischte noch einmal gezeigt. **Die Karaoke-Ebene laeuft
 * dabei weiter** — auch in einer Luecke und nach dem Ende der Komposition.
 *
 * Threads: `initialize` / `render` / `resize` / `cleanup` und die
 * Audio-Aufrufe kommen vom Render-Thread. Die Steuerung (`setKomposition`,
 * `uhr()`, Auskunft) ruft der GUI-Thread — **unter dem Render-Mutex** der
 * Fassade, wie jeder Zugriff auf einen laufenden Visualizer.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/Clock.hpp"
#include "composer/Playback.hpp"
#include "visualizers/IVisualizer.hpp"

#include <QElapsedTimer>
#include <QSize>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

class MultiEffectVisualizer;

namespace lumi::composer
{

class Playback;

/// Was die Bildquelle ueber ihre Laufzeit mitfuehrt (C2a, Messung). Die Zeiten
/// sind CPU-seitig — wie lange die GL-Aufrufe dauern, nicht wie lange die GPU
/// rechnet; die GPU-Last zeigt die Bildrate bei Frame Mode Unlimited.
struct Measurement
{
    int images = 0;               ///< wirklich gerechnete Bilder
    double durationSeconds = 0.0;   ///< vom ersten bis zum letzten gerechneten Bild
    double computeSumMs = 0.0;  ///< Wiedergabe: Clips rechnen und mischen
    double computeMaxMs = 0.0;
    std::int64_t computeMaxPositionMs = 0;  ///< Stelle des laengsten Bilds
    double firstFrameMs = 0.0;            ///< enthaelt das Anlegen der ersten Renderer
    double laterMaxMs = 0.0;            ///< laengstes Bild NACH dem ersten (Ruck beim Vorwaermen)
    std::int64_t laterMaxPositionMs = 0;
    double drawSumMs = 0.0;         ///< das Gemischte ins Ziel
    double drawMaxMs = 0.0;
    int drawn = 0;
    int rendererMax = 0;  ///< hoechste Zahl gleichzeitiger Renderer (samt Karaoke-Traeger)
    /// Freier Grafikspeicher laut Treiber (GL_NVX_gpu_memory_info), in kB;
    /// negativ = der Treiber nennt ihn nicht. Der Wert gilt fuer das ganze
    /// System — andere Programme zaehlen mit.
    int memoryFreeBeforeKb = -1;
    int memoryFreeLowestKb = -1;
    int memoryTotalKb = -1;
    /// Jedes Bild nach dem ersten, das laenger als `kLangMs` brauchte: Stelle
    /// und Dauer (hoechstens `kLangeMax` Eintraege, danach wird nur gezaehlt).
    static constexpr double kLongMs = 50.0;
    static constexpr int kLongFramesMax = 40;
    struct LongFrame
    {
        std::int64_t positionMs = 0;
        double ms = 0.0;
        int renderer = 0;  ///< Renderer nach diesem Bild
    };
    std::vector<LongFrame> longFrames;
    int longFramesTotal = 0;
    QString gpu;      ///< GL_RENDERER — auf welcher GPU gemessen wurde
    QSize size;    ///< Bildgroesse des letzten gerechneten Bilds

    [[nodiscard]] double computeMeanMs() const { return images > 0 ? computeSumMs / images : 0.0; }
    [[nodiscard]] double drawMeanMs() const
    {
        return drawn > 0 ? drawSumMs / drawn : 0.0;
    }
    /// Die Zusammenfassung als Zeilen fuer das Log.
    [[nodiscard]] QStringList alsText() const;
};

class ImageSource : public IVisualizer
{
public:
    ImageSource();
    /// Mit eigener Uhr (Test: austauschbare Zeitquelle).
    explicit ImageSource(Clock clock);
    ~ImageSource() override;
    ImageSource(const ImageSource&) = delete;
    ImageSource& operator=(const ImageSource&) = delete;

    // --- Steuerung (GUI-Thread, unter dem Render-Mutex) --------------------

    /// Neue Komposition: die Uhr haelt am Anfang, ihre Laenge ist die der
    /// Komposition. Die Renderer der alten werden mit dem naechsten Bild
    /// entladen (das braucht den GL-Kontext).
    void setComposition(Composition composition);
    /// Bearbeiten (C3a): dieselbe Komposition in geaenderter Fassung — die
    /// Uhr behaelt Stelle und Lauf, die Clips behalten ihre Renderer (C3c).
    void replaceComposition(Composition composition);
    [[nodiscard]] Clock& clock() { return m_clock; }
    [[nodiscard]] const Clock& clock() const { return m_clock; }

    /// Wohin das Gemischte gezeichnet wird. Vorgabe (negativ): der
    /// Standard-Framebuffer des Kontexts, also das Fenster.
    void setTarget(int framebuffer) { m_target = framebuffer; }

    // --- Stand der Uhr fuer die Anzeige (C2b) — OHNE Mutex lesbar -----------
    /// Den Stand der Uhr festhalten. Ruft der Render-Thread je Bild und die
    /// GUI-Seite nach jedem Eingriff in die Uhr (unter dem Render-Mutex).
    void mirrorState()
    {
        m_stateStamp.store(wallClockMs());
        m_statePosition.store(m_clock.positionMs());
        m_stateRunning.store(m_clock.running());
        m_stateAtEnd.store(m_clock.atEnd());
        m_stateLength.store(m_clock.lengthMs());
        m_stateLoop.store(m_clock.loop());
        m_stateSecond.store(m_clock.secondPositionMs());
        m_stateOverlap.store(m_clock.overlapMs());
        m_stateWrapped.store(m_clock.wrapped());
    }
    [[nodiscard]] std::int64_t statePositionMs() const { return m_statePosition.load(); }
    /// Die Stelle im hinteren Fenster, die in der Schleife zugleich laeuft
    /// (Ueberlappung, S99); -1 = keine.
    [[nodiscard]] std::int64_t stateSecondPositionMs() const { return m_stateSecond.load(); }
    /// Laenge und wirksame Ueberlappung, wie die Uhr sie hat — fuer die Anzeige.
    [[nodiscard]] std::int64_t stateLengthMs() const { return m_stateLength.load(); }
    [[nodiscard]] std::int64_t stateOverlapMs() const { return m_stateOverlap.load(); }
    /// Beide Stellen JETZT, aus dem gespiegelten Stand hochgerechnet.
    struct Positions
    {
        std::int64_t positionMs = 0;
        std::int64_t secondMs = -1;
        std::int64_t wrapInMs = -1;  ///< bis die Schleife umschlaegt; -1 = sie tut es nicht
    };
    [[nodiscard]] Positions statePositionsNow() const
    {
        Positions now{m_statePosition.load(), m_stateSecond.load(), -1};
        if (!m_stateRunning.load()) return now;
        const std::int64_t raw = now.positionMs + std::max<std::int64_t>(0, wallClockMs() - m_stateStamp.load());
        const std::int64_t length = m_stateLength.load();
        if (length <= 0) return {raw, -1, -1};
        if (!m_stateLoop.load()) return {std::min(raw, length), -1, -1};
        const std::int64_t window = m_stateOverlap.load();
        const std::int64_t roundTrip = length - window;
        now.positionMs = raw % roundTrip;
        // schlug die Schleife seit dem letzten Bild um, ist das Ende jetzt da
        const bool endReached = m_stateWrapped.load() || raw >= roundTrip;
        now.secondMs = window > 0 && endReached && now.positionMs < window ? now.positionMs + roundTrip : -1;
        now.wrapInMs = roundTrip - now.positionMs;
        return now;
    }
    /// Die Stelle der Uhr JETZT, aus dem gespiegelten Stand hochgerechnet —
    /// fuer den Ton (C5b). Der gespiegelte Stand ist so alt wie das letzte
    /// Bild; rechnet der Render-Thread ein langes (ein Preset laedt), laege
    /// die Stelle um dessen Dauer zurueck, und der Ton wuerde an eine
    /// veraltete Stelle gesetzt (Befund im Hoertest S98, im Log neben
    /// „RenderThread: render 139 ms"). Gilt fuer die Wanduhr der Vorgabe.
    [[nodiscard]] std::int64_t statePositionNowMs() const { return statePositionsNow().positionMs; }
    [[nodiscard]] bool stateRunning() const { return m_stateRunning.load(); }
    /// Die Uhr ist am Ende von selbst zum Stehen gekommen.
    [[nodiscard]] bool stateAtEnd() const { return m_stateAtEnd.load(); }

    // --- Ein Clip fuer Effect Chain festhalten (C3c) — GUI unter dem Mutex ---
    //
    // Ablauf der GUI-Seite: `haltFest` (Wunsch) → warten, bis `festAngewandt`
    // → `festerRenderer` (ab da ist er geschuetzt) → die Oberflaeche daran
    // binden. Loesen: erst die Oberflaeche woanders binden, dann `gibFrei`.

    /// Diesen Clip festhalten: er behaelt einen Renderer, auch wenn er nicht
    /// laeuft. (-1, -1) = keinen. Wirkt mit dem naechsten Bild.
    void pinClip(int channel, int clip);
    /// Hat der Render-Thread den letzten Wunsch (und eine wartende Fassung
    /// der Komposition) schon verarbeitet? OHNE Mutex lesbar.
    [[nodiscard]] bool pinApplied() const { return m_appliedNumber.load() == m_requestNumber.load(); }
    /// Der Renderer des festgehaltenen Clips, nullptr = (noch) keiner. Was
    /// hier herausgegeben wird, loescht die Bildquelle nicht, bis `gibFrei`
    /// gerufen ist — auch nicht, wenn sein Clip verschwindet oder der
    /// GL-Kontext geht.
    [[nodiscard]] MultiEffectVisualizer* pinnedRenderer();
    /// Derselbe Zeiger, nur zum Vergleichen: nichts wird dadurch geschuetzt.
    [[nodiscard]] const MultiEffectVisualizer* pinnedRendererViewOnly() const;
    /// Die Oberflaeche haengt nicht mehr am herausgegebenen Renderer.
    void releaseHold();
    /// Die Kette des festgehaltenen Clips wurde unter diesem Namen gespeichert
    /// (C3c Schritt 2) — VOR `ersetzeKomposition` mit dem neuen Verweis rufen,
    /// dann behaelt der Clip seinen Renderer.
    void renamePinnedClip(const QString& file);
    /// Zaehlt jedes Mal, wenn der festgehaltene Clip einen anderen Renderer
    /// hat als im Bild davor (auch: keinen mehr). OHNE Mutex lesbar.
    [[nodiscard]] int pinRevision() const { return m_pinRevision.load(); }

    // --- Auskunft (Stand des letzten Bilds) --------------------------------
    [[nodiscard]] std::int64_t lastPositionMs() const { return m_lastPosition; }
    [[nodiscard]] int rendererCount() const;
    [[nodiscard]] int mixedClips() const;
    /// Lag die Karaoke-Ebene im letzten Bild ueber dem Gemischten?
    [[nodiscard]] bool karaokeOverlaid() const;
    /// Die Karaoke-Ebene der App (S101) — GUI unter dem Mutex. Der Traeger
    /// der Wiedergabe bekommt sie mit dem naechsten Bild, auch nach einem
    /// Verlust des GL-Kontexts wieder.
    void setKaraokeLayer(lumi::multieffect::ChainNode layer);
    /// Der Renderer, der die Karaoke-Ebene rechnet — nur zum Ansehen (Tests).
    [[nodiscard]] const MultiEffectVisualizer* karaokeHolderViewOnly() const;
    /// Was beim Richten und beim Anlegen der Renderer auffiel.
    [[nodiscard]] QStringList report() const;
    /// Wie viele Bilder wirklich gerechnet wurden (nicht nur noch einmal gezeigt).
    [[nodiscard]] int computedFrames() const { return m_computed; }
    /// Zeiten, Renderer und Grafikspeicher seit dem Anlegen dieser Bildquelle.
    [[nodiscard]] const Measurement& measurement() const { return m_measurement; }
    /// Der Anlauf je Clip als Zeilen fuer das Log: Laden, Anlegen, erstes und
    /// zweites Bild — eine Zeile je angelegtem Renderer der laufenden Komposition.
    [[nodiscard]] QStringList startUpText() const;
    /// Wie oft Audiodaten an einen Renderer gereicht wurden (Test).
    [[nodiscard]] int debugAudioPassed() const { return m_audioPassed; }

    // --- IVisualizer -------------------------------------------------------
    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("composer"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Composer"); }
    [[nodiscard]] QString visualizerDescription() const override
    {
        return QStringLiteral("Plays a composition: visual clips on channels, mixed over time");
    }

    void initialize() override;
    void render(float deltaTime) override;
    void resize(const QSize& size) override;
    void cleanup() override;
    [[nodiscard]] bool isInitialized() const override { return m_created; }

    void updateSpectrum(const float* spectrum, int count) override;
    void updateWaveform(const float* waveform, int count) override;
    void updateAudioStereo(const float* specInterleaved, int binsPerCh,
                           const float* waveInterleaved, int frames, int channels) override;

private:
    /// Renderer, die seit dem letzten Bild dazukamen, bekommen die zuletzt
    /// gereichten Audiodaten — sonst warten sie bis zum naechsten Snapshot.
    void supplyNew();
    void passAll(MultiEffectVisualizer& renderer);

    Clock m_clock;
    [[nodiscard]] static std::int64_t wallClockMs()
    {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
    std::atomic<std::int64_t> m_statePosition{0};
    std::atomic<std::int64_t> m_stateStamp{0};
    std::atomic<std::int64_t> m_stateLength{0};
    std::atomic<bool> m_stateLoop{false};
    std::atomic<std::int64_t> m_stateSecond{-1};
    std::atomic<std::int64_t> m_stateOverlap{0};
    std::atomic<bool> m_stateWrapped{false};
    std::atomic<bool> m_stateRunning{false};
    std::atomic<bool> m_stateAtEnd{false};
    std::unique_ptr<Playback> m_playback;  ///< lebt zwischen initialize und cleanup
    Composition m_pending;                     ///< gesetzt, aber noch nicht uebernommen
    bool m_newComposition = false;
    bool m_replaceOnly = false;  ///< die wartende ist die bearbeitete Fassung der laufenden

    // der festgehaltene Clip (C3c)
    int m_pinnedChannel = -1;  ///< der Wunsch der GUI
    int m_pinnedClip = -1;
    ParkingSlot m_park;
    bool m_clearParking = false;  ///< der geparkte Renderer ist frei: mit dem naechsten Bild loeschen
    bool m_sameAfterCreation = false;  ///< nach cleanup wartet dieselbe Komposition wieder
    std::atomic<int> m_requestNumber{0};     ///< zaehlt Wuensche und neue Fassungen (GUI)
    std::atomic<int> m_appliedNumber{0};  ///< was der Render-Thread davon verarbeitet hat
    std::atomic<int> m_pinRevision{0};
    MultiEffectVisualizer* m_lastPinned = nullptr;  ///< nur zum Vergleichen, nie benutzen
    QStringList m_sanitizeReport;
    QStringList m_lastStartUp;  ///< Anlauf-Zeilen der Clips beim letzten cleanup

    QSize m_size;
    QSize m_lastSize;
    std::int64_t m_lastPosition = -1;
    bool m_frameValid = false;  ///< der Mischer haelt ein gueltiges Bild
    bool m_lastKaraoke = false;  ///< lag die Karaoke-Ebene im letzten gerechneten Bild an?
    std::optional<lumi::multieffect::ChainNode> m_karaokeLayer;  ///< die Ebene der App (S101)
    bool m_karaokeLayerNew = false;  ///< die Wiedergabe hat sie noch nicht
    bool m_created = false;
    int m_target = -1;
    int m_computed = 0;
    int m_audioPassed = 0;
    Measurement m_measurement;
    QElapsedTimer m_runtime;  ///< ab dem ersten gerechneten Bild

    // zuletzt gereichte Audiodaten
    std::vector<float> m_spectrum;
    std::vector<float> m_waveform;
    std::vector<float> m_spectrumStereo;
    std::vector<float> m_waveStereo;
    int m_stereoBins = 0;
    int m_stereoFrames = 0;
    int m_stereoChannels = 0;
    std::vector<MultiEffectVisualizer*> m_supplied;  ///< Renderer des letzten Bilds
};

}  // namespace lumi::composer
