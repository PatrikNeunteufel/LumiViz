/**
 * @file Tonfuehrung.hpp
 * @brief Composer: die Audio-Kanaele im Mixer (docs/ui/Composer_Konzept.md
 *        §4 und §8, Stufe C5b)
 *
 * Die Songs aller eingeschalteten Audio-Kanaele laufen als Quellen in EINEM
 * Mixer der Audio-Engine und ueberlagern sich, jeder mit seiner Pegelkurve
 * (Entscheide Patrik S97):
 *
 * - **Die Uhr fuehrt — immer.** Je Takt nennt die Sitzung die Stelle der Uhr;
 *   die Fuehrung haelt die Quellen daran: an die Stelle gesetzt wird eine
 *   Quelle beim Einstieg in ihren Clip, nach einem Sprung der Uhr und wenn sie
 *   der Uhr davongelaufen ist. Haelt die Uhr, haelt der Mixer.
 * - **Der Pegel** eines Clips ist die Lautstaerke seiner Quelle im Mix, je Takt.
 *   Lautstaerke und Mute des Players gelten fuer den ganzen Mixer.
 * - **Der laufende Song** ist der Clip mit dem hoechsten Wert der Pegelkurve
 *   an der Stelle; bei Gleichstand bleibt der bisherige, sonst gilt der
 *   oberste Kanal. Die Fuehrung nennt ihn im Ergebnis des Takts — wer taktet,
 *   meldet ihn weiter (Karaoke, Tags, Tag View …).
 *
 * **Loops** (`.lvloop`, S109, docs/audio/Loop_Konzept.md §4e): ein Loop liegt
 * als Clip im Audio-Kanal wie ein Song. Seine Quelle ist keine Datei, sondern
 * ein eigener Klangerzeuger im Mixer; er wiederholt sich, bis der Clip endet.
 * An der Uhr bleibt er nach derselben Regel wie ein Song (Entscheid Patrik
 * S109, T1 a) — verglichen und gesetzt wird die Stelle des Klangerzeugers
 * selbst. Hat das Loop-Panel dieselbe Datei offen, spielt der Clip dessen
 * Fassung, auch die ungespeicherte, und folgt jeder Aenderung (L7 a). Ein
 * Loop zaehlt als laufender Song wie jeder andere (Entscheid Patrik S109):
 * Titel und die uebrigen Tags stehen in der `.lvloop` (`LoopTags`), seine
 * Laenge ist ein Durchlauf.
 *
 * Solange die Fuehrung den Ton hat, schweigt der Player und die Playlist
 * ruht: sie wird am Player ausgehaengt (`setPlaylist(nullptr)`) und beim
 * Freigeben wieder eingehaengt.
 *
 * Kein Qt-Objekt, kein Thread, keine Uhr, kein Ereignis-Bus. Laeuft gegen
 * `IAudioEngine` und `IAudioPlayer` — im Test gegen beide aus Pappe.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "composer/Composition.hpp"
#include "loop/ToneJob.hpp"

#include <QString>

#include <cstdint>
#include <memory>
#include <vector>

class IAudioPlayer;
class IPlaylist;

namespace lumi::composer
{

class AudioRouting
{
public:
    /// So weit darf eine Quelle von ihrem Grundabstand zur Uhr abweichen, bevor
    /// sie nachgesetzt wird. Der Grundabstand ist die Latenz der Ausgabe: er
    /// wird nach jedem Setzen einmal gemessen (nach der Schonfrist) und gilt
    /// dann als „richtig". Von mir gesetzt (S98), nicht entschieden: jedes
    /// Nachsetzen ist zu hoeren.
    static constexpr std::int64_t kToleranceMs = 80;
    /// Nach einem Setzen wird die Quelle so lange nicht geprueft; danach wird
    /// zuerst ihr Grundabstand gemessen.
    static constexpr std::int64_t kGracePeriodMs = 500;
    /// Ein Schritt der Uhr zwischen zwei Takten, der groesser ist, gilt als Sprung.
    static constexpr std::int64_t kJumpMs = 1500;
    /// So lange vor seinem Anfang wird ein Song geoeffnet (angehalten), damit
    /// das Oeffnen der Datei den Einsatz nicht verzoegert. Von mir gesetzt (S98).
    static constexpr std::int64_t kPreRollMs = 2000;
    /// „Previous" innerhalb der ersten Sekunden eines Songs geht zum Song davor.
    static constexpr std::int64_t kBackMs = 3000;

    AudioRouting() = default;
    ~AudioRouting() { releaseHold(false); }
    AudioRouting(const AudioRouting&) = delete;
    AudioRouting& operator=(const AudioRouting&) = delete;

    /// Den Ton uebernehmen: ein Mixer entsteht, der Player wird angehalten,
    /// die Playlist ruht. false = die Engine hat keinen Mixer — dann bleibt
    /// alles, wie es war. Ein zweiter Aufruf bei laufender Fuehrung tut nichts.
    bool apply(IAudioEngine& engine, IAudioPlayer& player);
    /// Den Ton freigeben: Quellen und Mixer gehen, die Playlist haengt wieder.
    /// Mit `playerWeiter` spielt der Player weiter, wenn er beim Uebernehmen
    /// spielte; sonst bleibt er angehalten.
    void releaseHold(bool playerResumes = false);
    [[nodiscard]] bool isLeading() const { return m_engine != nullptr; }
    /// Der Mixer — Spektrum und Wellenform der Summe (Naht N13). INVALID_STREAM = keiner.
    [[nodiscard]] AudioStreamHandle mixer() const { return m_mixer; }

    struct Result
    {
        bool hasSong = false;          ///< an der Stelle laeuft ein Song
        bool songChanged = false;   ///< ein anderer als im letzten Takt — `song` ist neu
        TrackInfo song;                ///< der laufende Song (nur bei `songGewechselt` gefuellt)
        std::int64_t songPositionMs = 0; ///< die Stelle im laufenden Song
        int songDurationMs = 0;           ///< seine Laenge
        bool songRunning = false;       ///< die Uhr laeuft und der Song ist nicht zu Ende
        /// An der Stelle ist kein Song zu hoeren, aber ein ausgeschalteter
        /// Ton-Clip liegt dort (S130, Entscheid Patrik C1 c) — das Player-Panel
        /// nennt ihn mit „(off)". Er ist kein laufender Song: `hatSong` bleibt false.
        bool hasDisabled = false;
        bool disabledChanged = false;    ///< ein anderer (oder neu) seit dem letzten Takt — `aus` ist neu
        TrackInfo out;                 ///< der ausgeschaltete Clip (nur bei `ausGewechselt` gefuellt)
        std::int64_t disabledPositionMs = 0;  ///< die Stelle in ihm
        int disabledDurationMs = 0;            ///< seine Laenge
        /// Der Player spielte doch (jemand hat ihn gestartet) und wurde in
        /// diesem Takt angehalten — seine Meldungen haben die des laufenden
        /// Songs ueberschrieben, wer taktet, meldet ihn noch einmal.
        bool playerHalted = false;
    };
    /// Ein Takt: `stelleMs` ist die Stelle der Uhr, `laeuft`, ob sie laeuft.
    ///
    /// `schleife` (Ueberlappung in der Schleife, S99): im Fenster spielen die
    /// Songs der vorderen und der hinteren Stelle zugleich. Ein Song, der in
    /// beiden liegt, bekommt eine zweite Quelle (`Komposition::songsDoppelt`)
    /// — sonst spielt er sein Ende aus und springt danach. Vor dem Umschlag
    /// werden die ersten Songs der naechsten Runde geoeffnet. Der Umschlag
    /// selbst ist kein Sprung: eine Quelle, deren Song weiterlaeuft, wird
    /// nicht neu gesetzt.
    Result bar(const Composition& composition, std::int64_t positionMs, bool running,
                  LoopPlacement loop = {});

    /// Die Stelle der Komposition, an der im zuletzt gemeldeten laufenden Song
    /// der `anteil` (0…1) seiner Laenge zu hoeren ist — fuer den Klick in den
    /// Balken des Player-Panels. Bleibt im Clip des Songs (geklemmt). -1 = es
    /// gab noch keinen laufenden Song, oder sein Clip ist nicht mehr da.
    [[nodiscard]] std::int64_t positionInRunning(const Composition& composition, double share) const;
    /// Dasselbe im ausgeschalteten Clip, den der letzte Takt gemeldet hat
    /// (`Ergebnis::hatAus`, S130). -1 = der letzte Takt meldete keinen.
    [[nodiscard]] std::int64_t positionInDisabled(const Composition& composition, double share) const;

    /// Wie oft eine Quelle nachgesetzt wurde, weil sie der Uhr davonlief —
    /// seit dem Uebernehmen.
    [[nodiscard]] int repositionCount() const { return m_repositionCount; }
    /// Was die Loop-Clips im Hintergrund rechnen (Stufe 29e, TV7 a): fertige und alle
    /// Klaenge ihrer Auftraege; `luecken` = mindestens einer spielt ohne die fehlenden
    /// Noten (D), sonst klingt das bisherige Programm (C). 0 und 0 = nichts zu rechnen.
    struct Preparation
    {
        int doneCount = 0;
        int total = 0;
        bool gaps = false;
    };
    [[nodiscard]] Preparation preparation() const;
    /// Warten, bis die Auftraege der Loop-Clips fertig sind, und umschalten — blockiert.
    /// Fuer Tests.
    void waitForTones();
    /// Wie viele Quellen der Mixer gerade hat (auch die im Vorlauf).
    [[nodiscard]] int sources() const;
    /// Wie viele davon Loops sind.
    [[nodiscard]] int loops() const;
    /// Die Stelle in einem Durchlauf des Loops `datei` (ms), wie sie im
    /// letzten Takt zu hoeren war — fuer die Marke im Panel Loop und in den
    /// Editoren (S127, Entscheide Patrik W1 a, W2 a). Spielen mehrere Clips
    /// dieses Loops zugleich, die des lautesten (Pegelkurve, ohne Gain); -1 =
    /// kein Clip dieses Loops liegt an der Stelle.
    [[nodiscard]] double loopPositionMs(const QString& file) const;
    /// Alle Stellen, an denen der letzte Takt den Loop `datei` spielte (S130,
    /// Entscheid Patrik W8 a): zuerst die des lautesten Clips (wie
    /// `loopStelleMs`), dann die leiseren nach ihrem Pegel. Leer = keiner.
    [[nodiscard]] std::vector<double> loopPositionsMs(const QString& file) const;

    /// Der Anfang des naechsten (`vor`) bzw. vorigen Songs der Komposition,
    /// von `stelleMs` aus — fuer Next / Previous. Zurueck: mitten in einem
    /// Song zuerst an dessen Anfang, in seinen ersten Sekunden zum Song davor.
    /// -1 = es gibt keinen.
    [[nodiscard]] static std::int64_t songStart(const Composition& composition, std::int64_t positionMs,
                                                 bool before);

private:
    /// Woran ein Ton-Clip wiedererkannt wird; leer = keiner.
    struct Key
    {
        QString file;
        std::int64_t startMs = -1;
        std::int64_t onsetMs = 0;
        [[nodiscard]] bool operator==(const Key& o) const
        {
            return file == o.file && startMs == o.startMs && onsetMs == o.onsetMs;
        }
    };
    /// Was ein Loop-Clip ausser dem Handle braucht: sein Klangerzeuger, sein
    /// Loop und dessen Klaenge (in der .cpp).
    struct LoopSource;
    /// Ein Ton-Clip im Mixer.
    struct Source
    {
        Key key;
        AudioStreamHandle handle = INVALID_STREAM;  ///< INVALID_STREAM = liess sich nicht oeffnen
        std::shared_ptr<LoopSource> loop;           ///< nur bei einem Loop-Clip
        int durationMs = 0;
        bool imClip = false;             ///< die Uhr stand im letzten Takt in seinem Clip
        float level = -1.0f;             ///< zuletzt gesetzt
        /// Die Stelle im Song, an der die Quelle im letzten Takt sein sollte —
        /// daran wird sie im naechsten wiedererkannt (zwei Quellen desselben
        /// Songs im Fenster der Schleife) und ein Sprung bemerkt.
        std::int64_t targetMs = 0;
        std::int64_t setAtMs = 0;   ///< Stelle ihrer Stimme auf der Zeitachse beim letzten Setzen
        bool hasBaseOffset = false;           ///< der Grundabstand ist seit dem letzten Setzen gemessen
        std::int64_t baseOffsetMs = 0;        ///< Stelle der Quelle minus Uhr, wie sie die Ausgabe-Latenz ergibt
        bool taken = false;           ///< in diesem Takt einer Stimme zugeordnet
    };

    IAudioEngine* m_engine = nullptr;
    IAudioPlayer* m_player = nullptr;
    IPlaylist* m_playlist = nullptr;  ///< die ausgehaengte Playlist
    bool m_playerWasPlaying = false;     ///< er spielte, als die Fuehrung ihn anhielt
    AudioStreamHandle m_mixer = INVALID_STREAM;
    std::vector<Source> m_sources;
    /// Loops, deren Quelle eben aus dem Mixer genommen wurde: ihr Klangerzeuger
    /// lebt noch ein paar Takte — ein Rueckruf des Ton-Threads, der beim
    /// Entfernen schon lief, soll ihn nicht ohne Boden finden.
    struct Replaced
    {
        std::shared_ptr<LoopSource> loop;
        int bars = 0;
    };
    std::vector<Replaced> m_replaced;
    /// Auftraege der Loops, die abgebrochen sind und auslaufen (Stufe 29e); sie
    /// enden spaetestens mit der Fuehrung — vor der Engine (Bootstrap_Integration §6.7).
    std::vector<std::unique_ptr<lumi::loop::ToneJob>> m_discarded;
    /// Den Auftrag eines Loops abbrechen und auslaufen lassen.
    void discardJob(LoopSource& loop);
    float m_loudness = -1.0f;             ///< zuletzt am Mixer gesetzt
    int m_limiter = -1;               ///< Limiter zuletzt am Mixer: 1 an, 0 aus, −1 noch nicht gesetzt
    /// Je Loop-Datei des letzten Takts: Stelle im Durchlauf und Pegel ihres lautesten Clips.
    struct LoopPosition
    {
        QString file;
        double ms = 0.0;
        double level = -1.0;
    };
    std::vector<LoopPosition> m_loopPositions;

    Key m_running;             ///< der laufende Song des letzten Takts
    int m_runningDurationMs = 0;         ///< seine Laenge
    Key m_off;                 ///< der ausgeschaltete Clip des letzten Takts (S130); leer = keiner
    int m_disabledDurationMs = 0;             ///< seine Laenge
    bool m_disabledIsLoop = false;           ///< er ist ein Loop: die Stelle laeuft im Durchlauf um
    bool m_ranLast = false;       ///< die Uhr lief im letzten Takt
    int m_repositionCount = 0;
};

}  // namespace lumi::composer
