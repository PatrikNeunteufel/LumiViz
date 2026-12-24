/**
 * @file Sitzung.hpp
 * @brief Composer: die geladene Komposition eines Fensters und ihr Transport
 *        (docs/ui/Composer_Konzept.md §7, §8, Stufe C2b)
 *
 * **Geladen ist nicht an** (Patrik S95): die Sitzung haelt die Komposition,
 * auch wenn der Composer aus ist — dann liefert die Effektkette das Bild, und
 * im Panel laesst sich vorbereiten. **Composer on** setzt die Bildquelle
 * (Naht R3), aus nimmt sie weg; Komposition und Stelle bleiben.
 *
 * Die Sitzung ist die eine Stelle, ueber die Menue, Panel und Start den
 * Composer bedienen: Laden, Composer on, Play / Pause / Stopp / Sprung, Loop,
 * das Ende (einstellbar) und der Stand ueber den Neustart (Resume).
 *
 * Threads: lebt im GUI-Thread, als Kind des `VisualizerWidget`. Die Uhr liegt
 * in der Bildquelle und wird nur unter dem Render-Mutex angefasst; fuer die
 * Anzeige liest die Sitzung den Stand, den die Bildquelle je Bild spiegelt —
 * ohne zu warten.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"

#include <QObject>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

class IEventBus;
class MultiEffectVisualizer;
class QTimer;
class VisualizerWidget;

namespace lumi::composer
{

class ImageSource;

/// Was am Ende der Komposition geschieht, wenn Loop aus ist (Entscheid Patrik
/// S95: alle drei waehlbar, Vorgabe Halten).
enum class AtEnd : int
{
    Hold = 0,       ///< die Uhr steht am Ende: schwarz, Karaoke laeuft, Composer bleibt an
    ToStart = 1,  ///< an den Anfang springen und halten, wie Stopp
    ComposerOff = 2,  ///< der Composer schaltet sich aus — die Effektkette liefert das Bild
};

class Session : public QObject
{
    Q_OBJECT

public:
    ~Session() override;

    /// Die Sitzung dieses Fensters; beim ersten Aufruf angelegt.
    [[nodiscard]] static Session& forWidget(VisualizerWidget& widget);
    /// Die Sitzung dieses Fensters, wenn es schon eine gibt.
    [[nodiscard]] static Session* find(const VisualizerWidget& widget);

    // --- Die Komposition im Panel -------------------------------------------

    /// Eine `.lvcomp` laden. Der Composer geht dabei aus, die Stelle an den
    /// Anfang. false = keine Komposition; es bleibt alles, wie es war.
    bool load(const QString& filePath, QStringList* report = nullptr);
    /// Oeffnen von Hand (Menue): laden, Composer an und — ausser die
    /// Einstellung „haelt am Anfang" ist gesetzt — sofort abspielen.
    bool openFile(const QString& filePath, QStringList* report = nullptr);
    /// Eine neue, leere Komposition (ein Kanal) ins Panel — noch ohne Datei:
    /// `datei()` ist leer, bis sie mit `speichereNach` einen Namen bekommt.
    /// Der Composer geht dabei aus.
    void fresh();
    /// Composer aus und die Komposition weg.
    void unload();

    [[nodiscard]] bool loaded() const { return m_loaded; }
    [[nodiscard]] const Composition& composition() const { return m_composition; }
    [[nodiscard]] const QString& file() const { return m_file; }

    // --- Bearbeiten und Speichern (C3a) ---------------------------------------

    /// Die geladene Komposition durch eine geaenderte Fassung ersetzen. Datei,
    /// Composer on, Stelle und Lauf bleiben; laeuft sie gerade, sieht man die
    /// Aenderung sofort (die Renderer der Clips legen sich dafuer neu an).
    void applyComposition(Composition fresh);
    /// Weicht die Komposition von dem ab, was in der Datei steht?
    [[nodiscard]] bool unsaved() const;
    /// In die geladene Datei schreiben. false = nichts geladen oder Schreibfehler.
    bool save();
    /// In eine andere Datei schreiben; sie ist danach die geladene.
    bool saveTo(const QString& filePath);
    /// Zaehlt Laden und Entladen — ein Undo-Schritt einer frueheren Ladung
    /// gilt nicht mehr.
    [[nodiscard]] int loadCount() const { return m_loadCount; }

    // --- Composer on ----------------------------------------------------------

    /// An: die Komposition liefert das Bild, an der gemerkten Stelle,
    /// angehalten. Aus: die Effektkette liefert es wieder. Ohne geladene
    /// Komposition bleibt der Composer aus.
    void setAn(bool an);
    [[nodiscard]] bool an() const { return source() != nullptr; }

    // --- Transport ------------------------------------------------------------

    /// Abspielen; schaltet den Composer ein, wenn er aus ist. Am Ende
    /// stehend: von vorn.
    void play();
    void pause();
    /// Anhalten und an den Anfang.
    void stop();
    /// An eine Stelle springen; ob die Uhr laeuft, bleibt. Geht auch bei
    /// ausgeschaltetem Composer — die Stelle gilt dann beim Einschalten.
    void jumpTo(std::int64_t positionMs);

    [[nodiscard]] bool running() const;
    /// Play wartet auf die Toene der Loop-Clips (Stufe 29e, H2 a, TV7 a A): die Uhr
    /// steht noch, sie laeuft an, sobald alles da ist. `pausiere` und `stoppe` brechen ab.
    [[nodiscard]] bool isWaitingForTones() const { return m_isWaitingForTones; }
    /// Wie weit die Toene aller Loop-Clips vorbereitet sind: fertige und alle; 0 und 0 =
    /// nichts offen.
    [[nodiscard]] int tonesPrepared() const { return m_tones != nullptr ? m_tones->doneCount() : 0; }
    [[nodiscard]] int tonesToPrepare() const { return m_tones != nullptr ? m_tones->total() : 0; }
    /// Was die Tonfuehrung waehrend des Spielens rechnet (TV7 a C und D).
    [[nodiscard]] AudioRouting::Preparation audioPreparation() const { return m_audio.preparation(); }
    /// Warten, bis die Toene der Loop-Clips vorbereitet sind — blockiert. Fuer Tests.
    void waitForTones();
    [[nodiscard]] std::int64_t positionMs() const;
    /// Die Stelle im hinteren Fenster, die in der Schleife mit Ueberlappung
    /// zugleich laeuft (S99); -1 = keine, auch bei ausgeschaltetem Composer.
    [[nodiscard]] std::int64_t secondPositionMs() const;
    [[nodiscard]] std::int64_t lengthMs() const { return m_loaded ? m_composition.length() : 0; }

    /// Loop ueber die ganze Komposition; bleibt ueber den Neustart
    /// (`composer/loop`).
    void setLoop(bool an);
    [[nodiscard]] bool loop() const { return m_loop; }

    // --- Sync on Effect Chain (C3c) -------------------------------------------
    //
    // Solange eine Komposition das Bild liefert, haengt Effect Chain (und
    // Visualizer Config) entweder am Renderer des angeklickten Clips — Sync
    // an — oder ruht. Gemeldet wird das ueber `VisualizerChangedEvent`, dem
    // beide Panels ohnehin folgen: keine Naht. Ist der Composer aus, haengen
    // sie wieder an der Kette der App.

    /// Der EventBus der App — einmal gesetzt (vom Composer-Panel). Ohne ihn
    /// bleibt Effect Chain an der Kette der App, wie vor C3c.
    static void setBus(IEventBus* bus);
    /// Schalter „Sync on Effect Chain"; bleibt ueber den Neustart
    /// (`composer/syncEffectChain`).
    void setSync(bool an);
    [[nodiscard]] bool sync() const { return m_sync; }
    /// Der im Composer angeklickte Clip, (-1, -1) = keiner.
    void selectClip(int channel, int clip);

    /// Woran Effect Chain gerade haengt.
    enum class Slur
    {
        Chain,  ///< an der Kette der App (Composer aus — oder kein Bus)
        Idle,   ///< an nichts
        Clip,   ///< am Renderer des angeklickten Clips
    };
    [[nodiscard]] Slur slur() const { return m_binding; }
    /// Der Renderer, an dem Effect Chain haengt (nur bei `Bindung::Clip`).
    [[nodiscard]] MultiEffectVisualizer* boundRenderer() const { return m_bound; }
    /// Verschickt gerade eine Sitzung ihr `VisualizerChangedEvent` (Naht N16,
    /// S101)? Die Editoren der Karaoke-Ebene uebergehen solche Meldungen.
    [[nodiscard]] static bool isReportingBinding();

    // --- Die Kette eines Clips speichern (C3c Schritt 2, Entscheid Patrik S95) --
    //
    // Immer als Speichern unter: das Original bleibt unberuehrt, der Clip
    // zeigt danach auf die neue Datei.

    /// Die Preset-Datei des Clips, an dem Effect Chain haengt (leer = keiner).
    [[nodiscard]] QString boundFile() const;
    /// Hat die Kette dieses Clips eine Host-Gruppe? (bestimmt die Endung)
    [[nodiscard]] bool boundChainHasHostGroup() const;
    /// Die anderen Clips der Komposition, die dieselbe Datei benutzen wie der
    /// gebundene — als (Kanal, Clip).
    [[nodiscard]] std::vector<std::pair<int, int>> otherClipsWithFile() const;
    /// Die Kette des gebundenen Clips nach `pfad` schreiben; er und die Clips
    /// in `auchDiese` zeigen danach auf diese Datei. false = kein Clip
    /// gebunden, `pfad` ist das Original, oder Schreibfehler — dann aendert
    /// sich nichts.
    bool saveClipChain(const QString& filePath,
                            const std::vector<std::pair<int, int>>& alsoThese = {});

    // --- Einstellungen (QSettings unter `composer/…`) -------------------------

    /// Resume after restart (Vorgabe aus).
    [[nodiscard]] static bool resumeAn();
    static void setResume(bool an);
    /// Open Composition haelt am Anfang, statt sofort zu spielen (Vorgabe aus).
    [[nodiscard]] static bool openHolds();
    static void setOpenHolds(bool holds);
    [[nodiscard]] static AtEnd atEnd();
    static void setAtEnd(AtEnd art);
    /// Wechsel zwischen Player und Composer (Wunsch Patrik S98, Vorgabe beide
    /// an): spielte der Player, als der Composer den Ton uebernahm, spielt er
    /// nach dem Freigeben weiter (`composer/playerResumes`); lief die
    /// Komposition, als der Composer ausgeschaltet wurde, laeuft sie beim
    /// Einschalten weiter (`composer/resumesWhenSwitchedOn`).
    [[nodiscard]] static bool playerResumesPlaying();
    static void setPlayerResumesPlaying(bool an);
    [[nodiscard]] static bool resumesWhenSwitchedOn();
    static void setResumesWhenSwitchedOn(bool an);
    /// Laenge eines hineingezogenen Bild-Clips (Wunsch Patrik S98), in
    /// Sekunden einstellbar (`composer/newClipSeconds`, Vorgabe 20, 1 bis 600).
    [[nodiscard]] static std::int64_t newClipMs();
    static void setNewClipSeconds(int seconds);
    /// Mitlaufen der Zeitachse mit der Abspielmarke (S102, Entscheid Patrik
    /// ZO6): der Schalter „Scroll with playhead" des Panels
    /// (`composer/scrollWithPlayheadOn`, Vorgabe an) und die Art
    /// (`composer/scrollWithPlayhead`: 0 = stetig, die Vorgabe — die Marke
    /// bleibt in der Mitte; 1 = seitenweise).
    [[nodiscard]] static bool followPlayheadOn();
    static void setFollowPlayheadOn(bool an);
    [[nodiscard]] static bool followPlayheadPageWise();
    static void setFollowPlayheadPageWise(bool pageWise);
    /// Sichttest-Steuerung (S105, Entscheid Patrik L1: a mit Einstellung): die
    /// Aktion `komposition_laden` haelt am Anfang, Composer aus — die Vorgabe.
    /// An: sie schaltet den Composer ein und spielt ab
    /// (`composer/sichttestPlaysAfterLoad`).
    [[nodiscard]] static bool sichttestPlaysAfterLoad();
    static void setSichttestPlaysAfterLoad(bool an);

    // --- Ueber den Neustart (Konzept §8 „Der Start") --------------------------

    /// Datei, „Composer an", Stelle und „lief gerade" festhalten — immer, auch
    /// ohne Komposition, damit kein frueherer Stand stehen bleibt.
    void saveState() const;
    /// Beim Start: die zuletzt geladene Komposition wieder ins Panel; mit
    /// Resume auch ihr Stand. false = es gab keine (oder die Datei fehlt).
    bool redo(QStringList* report = nullptr);

    /// Die Messung der laufenden Komposition samt Anlauf je Clip ins Log.
    void logMeasurement();

    // --- Die Audio-Kanaele (C5, C5b) -------------------------------------------
    //
    // Ist der Composer an und hat die Komposition einen eingeschalteten
    // Audio-Kanal, fuehrt die Sitzung den Ton (`Tonfuehrung`): die Songs der
    // Ton-Clips laufen in einem Mixer der Audio-Engine und ueberlagern sich,
    // die Uhr fuehrt, der Player schweigt und die Playlist ruht. Den laufenden
    // Song meldet die Sitzung wie der Player (`TrackChangedEvent`, Stelle und
    // „laeuft" an den Renderer). Engine, Player und Bus holt sie sich aus den
    // Diensten des Fensters (Naht N7b) — fehlt Engine oder Player, oder hat
    // die Engine keinen Mixer, bleibt alles, wie es war.

    /// Fuehrt diese Sitzung gerade den Ton?
    [[nodiscard]] bool leadsAudio() const { return m_audio.isLeading(); }
    /// Der Mixer, in dem die Songs der Komposition laufen — Spektrum und
    /// Wellenform der Summe. 0 = die Sitzung fuehrt keinen Ton.
    [[nodiscard]] std::uint32_t audioMixer() const { return m_audio.mixer(); }
    /// Die Stellen im Durchlauf des Loops `datei`, wie der Composer ihn gerade
    /// spielt (ms; S127, W1 a) — der lauteste Clip zuerst, dann die leiseren
    /// (S130, W8 a); leer = er spielt ihn nicht, oder er fuehrt keinen Ton.
    [[nodiscard]] std::vector<double> loopPositionsMs(const QString& file) const
    {
        return m_audio.isLeading() ? m_audio.loopPositionsMs(file) : std::vector<double>{};
    }
    /// Die Sitzung, die den Ton fuehrt — es gibt nur einen Player, also
    /// hoechstens eine. nullptr = keine.
    [[nodiscard]] static Session* leadingSession();
    /// Der zuletzt gemeldete laufende Song und seine Stelle — was das
    /// Player-Panel zeigt, wenn es erst jetzt sichtbar wird. `hatSong` false =
    /// es gab noch keinen.
    struct AudioState
    {
        bool hasSong = false;
        TrackInfo song;
        int positionMs = 0;
        /// an der Stelle liegt nur ein ausgeschalteter Clip (S130, C1 c) — er
        /// ersetzt den laufenden Song nicht, das Player-Panel zeigt ihn daneben
        bool hasDisabled = false;
        TrackInfo out;
        int disabledPositionMs = 0;
    };
    [[nodiscard]] AudioState audioState() const { return m_audioState; }
    /// Im laufenden Song an den `anteil` (0…1) seiner Laenge springen — die
    /// Stelle der Komposition wird daraus gerechnet (Klick in den Balken des
    /// Player-Panels). false = es gibt keinen laufenden Song.
    bool seekInSong(double share);
    /// Zum Anfang des naechsten (`vor`) bzw. vorigen Songs der Komposition
    /// springen. false = es gibt keinen.
    bool jumpToSong(bool before);

Q_SIGNALS:
    /// Eine andere Komposition ist geladen — oder keine mehr.
    void compositionChanged();
    /// Die geladene Komposition wurde bearbeitet (auch: Undo, Redo).
    void compositionEdited();
    /// Komposition, Composer on, Loop, Transport oder der Stand „gespeichert"
    /// haben sich geaendert.
    void changed();
    /// Solange der Composer an ist: etwa 30-mal je Sekunde — die Stelle neu lesen.
    void bar();

private:
    explicit Session(VisualizerWidget& widget);

    [[nodiscard]] ImageSource* source() const;
    void onTick();
    /// Effect Chain dorthin haengen, wohin sie nach Composer on, Sync und
    /// Auswahl gehoert. Was noch nicht geht (der Render-Thread hat den Wunsch
    /// noch nicht verarbeitet), holt der Takt nach.
    void bindChain();
    /// Effect Chain zurueck an die Kette der App — vor allem, was die
    /// Bildquelle wegnimmt.
    void detachChain();
    void reportChain();
    void reportNothing();
    /// Die Karaoke-Ebene (S101): hat sie sich am Renderer der App geaendert —
    /// oder ist es ein anderer Renderer —, bekommt die Bildquelle eine Kopie
    /// fuer ihren Karaoke-Traeger. Unter dem Render-Mutex rufen.
    void syncKaraoke(ImageSource& q);
    /// Je Takt: den Ton uebernehmen oder freigeben, die Fuehrung takten und
    /// den laufenden Song melden.
    void routeAudio(ImageSource& q);
    /// Den Ton freigeben — die Playlist haengt wieder. `melden`: der Titel
    /// des Players gilt wieder als laufender Song (nicht beim Beenden).
    void releaseAudio(bool notifyBus = true);
    /// Die Toene aller Loop-Clips der Komposition vorab rechnen (Stufe 29e, H1 a) —
    /// neu nur, wenn sich ihre Namen, die Rate oder ein Instrument geaendert haben.
    /// Liest dafuer jede Loop-Datei (die offene Fassung des Loop-Panels zuerst).
    void prepareTones();
    /// Ohne neu zu lesen: ist der Auftrag fertig? true = alle Toene da.
    bool tonesPresent();
    /// Die Uhr anwerfen (was `spiele` tut, sobald die Toene da sind).
    void startClock();
    void discardTones();

    AudioRouting m_audio;
    /// Rechnet die Toene aller Loop-Clips (Stufe 29e); nullptr = nichts offen.
    std::unique_ptr<lumi::loop::ToneJob> m_tones;
    QStringList m_toneNames;          ///< wozu `m_toene` (oder der fertige Stand) gehoert
    int m_tonesRate = 0;
    std::uint64_t m_tonesVersion = 0;
    bool m_tonesChecked = false;      ///< `m_toeneNamen` ist einmal ermittelt
    bool m_isWaitingForTones = false;
    /// Abgebrochene Auftraege, die auslaufen; sie enden spaetestens mit der Sitzung.
    std::vector<std::unique_ptr<lumi::loop::ToneJob>> m_tonesDiscarded;
    bool m_audioFailed = false;  ///< die Engine hat keinen Mixer: nicht je Takt neu versuchen
    bool m_ranBeforeOff = false;  ///< die Komposition lief, als der Composer ausgeschaltet wurde
    bool m_songWasRunning = false;    ///< zuletzt an den Renderer gemeldet
    int m_reportedRunning = -1;  ///< „die Komposition laeuft", zuletzt an den Bus gemeldet; -1 = noch nie
    int m_positionTicks = 0;      ///< Takte seit der letzten Stelle an den Bus
    int m_disabledTicks = 0;         ///< dasselbe fuer den ausgeschalteten Clip (S130)
    AudioState m_audioState;

    bool m_sync = false;
    int m_selectedChannel = -1;
    int m_selectedClip = -1;
    Slur m_binding = Slur::Chain;
    MultiEffectVisualizer* m_bound = nullptr;
    bool m_bindingPending = false;  ///< der Takt soll es noch einmal versuchen
    int m_pinRevision = -1;
    const void* m_karaokeSource = nullptr;  ///< wessen Ebene die Bildquelle hat — nur zum Vergleichen
    std::uint64_t m_karaokeVersion = 0;  ///< und in welcher Fassung

    VisualizerWidget& m_widget;
    Composition m_composition;
    Composition m_saved;  ///< was in der Datei steht
    QString m_file;
    int m_loadCount = 0;
    bool m_loaded = false;
    bool m_loop = false;
    std::int64_t m_positionMs = 0;  ///< die Stelle, solange der Composer aus ist
    QTimer* m_tickTimer = nullptr;
};

}  // namespace lumi::composer
