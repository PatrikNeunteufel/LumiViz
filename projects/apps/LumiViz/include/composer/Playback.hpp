/**
 * @file Wiedergabe.hpp
 * @brief Composer: eine Komposition an einer Stelle der Zeitachse zum Bild
 *        machen (docs/ui/Composer_Konzept.md §5, Stufe C1b)
 *
 * Je laufendem Clip ein eigener Renderer; der Mischer fuehrt ihre Bilder
 * zusammen, von unten nach oben in Kanalreihenfolge, jeder Clip mit dem Pegel
 * aus seiner Kurve und seiner Mischart. Der Grund ist Schwarz.
 *
 *  - **Vorwaermen:** kurz vor seinem Start wird der Renderer eines Clips
 *    angelegt und rechnet ein Bild — das Kompilieren faellt nicht in den
 *    ersten sichtbaren Moment.
 *  - **Entladen:** endet ein Clip (oder springt die Stelle weg), wird sein
 *    Renderer weggeworfen. Betritt man ihn wieder, beginnt er frisch.
 *  - **Karaoke-Ebene:** die Renderer der Clips lassen sie aus; ein eigener
 *    Renderer rechnet sie, und sie wird einmal ueber das Gemischte gelegt.
 *
 * Kein Panel, keine Uhr: wer zeichnet, nennt die Stelle. Braucht einen
 * aktuellen GL-Kontext — auch beim Zerstoeren.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/Mixer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QSize>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class MultiEffectVisualizer;

namespace lumi::composer
{

/// Was das Anlegen eines Renderers gekostet hat (C2a, Messung). CPU-seitig:
/// wie lange die Aufrufe dauern — das Uebersetzen der Shader steckt je nach
/// Treiber im Anlegen oder im ersten Bild.
struct StartUp
{
    int channel = 0;
    int clip = 0;
    QString file;
    std::int64_t positionMs = 0;  ///< Stelle der Zeitachse beim Anlegen
    bool prewarmed = false;   ///< vor dem Start angelegt (sonst beim Betreten)
    double loadMs = 0.0;       ///< Datei lesen, Kette bauen, Skripte uebersetzen (ohne GL)
    double creationMs = 0.0;     ///< initialize + resize (GL)
    double firstFrameMs = 0.0;
    double secondFrameMs = 0.0;  ///< 0 = noch nicht gerechnet

    [[nodiscard]] double sumMs() const { return loadMs + creationMs + firstFrameMs; }
};

/// Ein Renderer, an dem die Oberflaeche haengt (C3c), darf nicht verschwinden,
/// solange sie ihn hat: was die Wiedergabe fallen laesst, wird hier geparkt —
/// GL aufgeraeumt, das Objekt samt seiner Kette lebt. Geloescht wird erst,
/// wenn die Oberflaeche ihn freigegeben hat.
struct ParkingSlot
{
    MultiEffectVisualizer* protectedRenderer = nullptr;      ///< den hat die Oberflaeche
    std::unique_ptr<MultiEffectVisualizer> parked;   ///< aufgeraeumt, aber am Leben
    bool adoptable = false;  ///< der geparkte gehoert dem festgehaltenen Clip: er bekommt ihn wieder
};

class Playback
{
public:
    Playback();
    ~Playback();
    Playback(const Playback&) = delete;
    Playback& operator=(const Playback&) = delete;

    /// Neue Komposition: alle Renderer werden entladen.
    void setComposition(Composition composition);
    /// Bearbeiten (C3c): dieselbe Komposition in geaenderter Fassung. Ein
    /// Renderer bleibt, wenn es seinen Clip — dieselbe Datei — noch gibt, auch
    /// an anderem Platz; das Visual laeuft dann ohne Neubeginn weiter. Nur wer
    /// keinen Clip mehr hat, wird entladen.
    void replaceComposition(Composition composition);
    [[nodiscard]] const Composition& composition() const { return m_composition; }

    /// So lange vor seinem Start wird ein Clip vorgewaermt (Vorgabe 2 s; 0 = nie).
    void setPreRollMs(std::int64_t ms) { m_preRollMs = ms < 0 ? 0 : ms; }
    [[nodiscard]] std::int64_t preRollMs() const { return m_preRollMs; }

    /// Das Bild der Stelle `stelleMs` rechnen. `deltaSekunden` ist die Zeit
    /// seit dem letzten Bild (fuer die Bewegung in den Visuals; die PEGEL
    /// kommen allein aus der Stelle). false = der Mischer liess sich nicht
    /// anlegen. Das Ergebnis haelt `mischer()`.
    ///
    /// `clipsStehen` (die Uhr steht): die Clips werden nicht neu gerechnet —
    /// ihr letztes Bild wird noch einmal gemischt —, die Karaoke-Ebene aber
    /// laeuft mit `deltaSekunden` weiter (Befund Patrik S94: der Songtext darf
    /// nicht stehen bleiben, wenn die Komposition haelt oder zu Ende ist).
    ///
    /// `schleife` (Ueberlappung in der Schleife, S99): siehe `Schleifenlage`.
    using LoopPlacement = lumi::composer::LoopPlacement;
    bool render(std::int64_t positionMs, float deltaSeconds, QSize size,
                 bool clipsStopped = false, LoopPlacement loop = {});
    [[nodiscard]] Mixer& mixer() { return m_mixer; }

    /// Alle Renderer wegwerfen (etwa bevor der GL-Kontext geht).
    void unloadAll();

    // --- Auskunft (Panel, Tests) -------------------------------------------
    [[nodiscard]] int rendererCount() const
    {
        return static_cast<int>(m_runs.size() + m_freshRuns.size());
    }
    /// Das zweite, frisch gestartete Exemplar eines Clips, der in beiden
    /// Fenstern der Schleife liegt (`Komposition::bilderDoppelt`, S99);
    /// nullptr = er hat keins.
    [[nodiscard]] MultiEffectVisualizer* secondRendererOf(int channel, int clip) const
    {
        const auto place = m_freshRuns.find({channel, clip});
        return place != m_freshRuns.end() ? place->second.renderer.get() : nullptr;
    }
    /// Clips, die im letzten Bild gemischt wurden.
    [[nodiscard]] int mixedClips() const { return m_mixed; }
    /// Hat der Clip gerade einen Renderer (laufend oder vorgewaermt)?
    [[nodiscard]] bool hasRenderer(int channel, int clip) const
    {
        return m_runs.count({channel, clip}) != 0;
    }
    /// Der Renderer des Clips, nullptr = er hat gerade keinen.
    [[nodiscard]] MultiEffectVisualizer* rendererOf(int channel, int clip) const
    {
        const auto place = m_runs.find({channel, clip});
        return place != m_runs.end() ? place->second.renderer.get() : nullptr;
    }
    // --- Ein Clip, der festgehalten wird (C3c: Effect Chain haengt an ihm) -----

    /// Den Clip festhalten: er hat immer einen Renderer, auch wenn er gerade
    /// nicht laeuft, und der wird nicht entladen. (-1, -1) = keinen. Beim
    /// Bearbeiten (`ersetzeKomposition`) folgt das Festhalten seinem Renderer.
    /// `andererClip` false: derselbe Clip wie zuvor (eine neue Wiedergabe nach
    /// dem Verlust des GL-Kontexts) — ein geparkter Renderer bleibt seiner.
    void setPinned(int channel, int clip, bool otherClip = true);
    [[nodiscard]] std::pair<int, int> fixed() const { return m_pinned; }
    /// Die Kette des festgehaltenen Clips wurde unter diesem Namen gespeichert:
    /// sein Renderer gehoert ab jetzt zu dieser Datei. So behaelt er ihn, wenn
    /// gleich die Fassung der Komposition mit dem neuen Verweis kommt.
    void renamePinnedClip(const QString& file);
    /// Wo ein geschuetzter Renderer bleibt, wenn die Wiedergabe ihn fallen
    /// laesst (der Besitzer ist die Bildquelle).
    void setParkingSlot(ParkingSlot* parkingSlot) { m_park = parkingSlot; }

    /// Lag die Karaoke-Ebene im letzten Bild ueber dem Gemischten?
    [[nodiscard]] bool karaokeOverlaid() const { return m_karaokeOverlaid; }
    /// Die Karaoke-Ebene der App (S101): der Traeger bekommt sie mit dem
    /// naechsten Bild eingesetzt — und wieder, wenn er neu angelegt wird. Die
    /// Knoten behalten ihre Ids, damit das Bild des Trails eine Einstellung
    /// uebersteht. Ohne Aufruf zeigt der Traeger, was beim Anlegen in der
    /// Ablage stand.
    void setKaraokeLayer(lumi::multieffect::ChainNode layer)
    {
        m_karaokeLayer = std::move(layer);
        m_karaokeLayerNew = true;
    }
    /// Der Renderer, der die Karaoke-Ebene rechnet — nur zum Ansehen (Tests);
    /// nullptr, solange die Ebene aus ist.
    [[nodiscard]] const MultiEffectVisualizer* karaokeHolder() const { return m_karaokeHolder.get(); }
    /// Was beim Anlegen der Renderer schiefging (fehlende / unlesbare Dateien).
    [[nodiscard]] const QStringList& report() const { return m_report; }
    /// Jeder angelegte Renderer dieser Komposition, in der Reihenfolge des
    /// Anlegens — auch die schon wieder entladenen.
    [[nodiscard]] const std::vector<StartUp>& startUps() const { return m_startUps; }

    /// Jeden vorhandenen Renderer besuchen — etwa um Audiodaten zu reichen.
    void forEachRenderer(const std::function<void(MultiEffectVisualizer&)>& tu);

private:
    struct Run
    {
        std::unique_ptr<MultiEffectVisualizer> renderer;
        Canvas canvas;
        bool defective = false;  ///< Datei liess sich nicht laden — nicht jedes Bild neu versuchen
        int startUp = -1;      ///< Platz in m_anlaeufe
        int images = 0;       ///< gerechnete Bilder (fuer die Messung der ersten zwei)
        /// Die Stelle im Clip, an der dieser Lauf zuletzt gemischt wurde; -1 =
        /// noch nie. Daran entscheidet sich nach dem Fenster der Schleife,
        /// welches von zwei Exemplaren weiterlaeuft (S99).
        std::int64_t imClipMs = -1;
    };
    using Key = std::pair<int, int>;  ///< (Kanal, Clip)

    /// `frisch`: das zweite Exemplar des Clips (`m_frische`) statt des ersten.
    Run& ensureRun(const Key& s, const VisualClip& clip, QSize size,
                  std::int64_t positionMs, bool prewarmed, bool fresh = false);
    /// Ein Bild des Laufs rechnen; die ersten zwei werden gemessen.
    void compute(Run& run, float deltaSeconds, QSize size);
    /// Den Renderer des Laufs aufgeben. Ein geschuetzter wird nur aufgeraeumt
    /// und geparkt, nicht geloescht; `warFest` = er gehoerte dem festgehaltenen
    /// Clip, der ihn wiederbekommt.
    void throwAway(Run& run, bool wasPinned);

    Key m_pinned{-1, -1};
    ParkingSlot* m_park = nullptr;
    Composition m_composition;
    Mixer m_mixer;
    std::map<Key, Run> m_runs;
    /// Zweite Exemplare (Visuals overlap themselves, S99): ein Clip, der im
    /// vorderen UND im hinteren Fenster der Schleife liegt, laeuft im Fenster
    /// zweimal — das alte Exemplar (`m_laeufe`) spielt das Ende, das frische
    /// hier den Anfang. Hinter dem Fenster rueckt das frische nach `m_laeufe`.
    std::map<Key, Run> m_freshRuns;
    std::unique_ptr<MultiEffectVisualizer> m_karaokeHolder;
    Canvas m_karaokeCanvas;
    std::optional<lumi::multieffect::ChainNode> m_karaokeLayer;  ///< die Ebene der App (S101)
    bool m_karaokeLayerNew = false;  ///< der Traeger hat sie noch nicht
    std::int64_t m_preRollMs = 2000;
    int m_mixed = 0;
    bool m_karaokeOverlaid = false;
    QStringList m_report;
    std::vector<StartUp> m_startUps;
};

}  // namespace lumi::composer
