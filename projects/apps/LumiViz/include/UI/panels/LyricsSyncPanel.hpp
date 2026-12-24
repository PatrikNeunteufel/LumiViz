/**
 ****************************************************************************************
 * @file   LyricsSyncPanel.hpp
 * @brief  Songtext nachsynchronisieren: Zeiten je Zeile mitklopfen und nachstellen
 *
 * @details
 * Session 87 (Idee Patrik S86): einen unsynchronen Text synchron machen —
 * oder einen synchronen nachstellen. Das Panel arbeitet am Text des laufenden
 * Titels (derselbe, den der Lyrics-Knoten zeigt):
 *
 * - **Mitklopfen:** „Tap" (Knopf, Enter oder T — seit S92 im ganzen Panel,
 *   ausser in Eingabefeldern) gibt der markierten Zeile die Abspielposition
 *   und rueckt zur naechsten Textzeile.
 * - **Sprungleiste** (S92): unter der Wellenform, ueber den ganzen Titel.
 * - **Kontextmenue** (S92): in der Liste und im Wort-Streifen, je nach Zeile.
 * - **Nachstellen:** markierte Zeilen ±100 ms, „ab hier" ±100 ms, Zeit
 *   loeschen, Zeit von Hand eintragen (F2 in der Spalte Time).
 * - **Vorhoeren:** Doppelklick auf eine Zeile springt im Titel kurz davor; der
 *   Knopf „▶" der Zeile springt genau auf ihre Zeit.
 * - **Spielzeit und Wellenform:** oben laeuft die Spielzeit mit; die Wellenform
 *   zeigt einen Ausschnitt von einigen Sekunden um die Abspielposition (Marke
 *   in der Mitte) mit den Zeiten der Zeilen als Striche — der Einsatz ist zu
 *   sehen, bevor er zu hoeren ist. Ein Klick in die Wellenform springt dorthin.
 * - **Vorschau:** jede Aenderung geht sofort an den Lyrics-Knoten — man sieht
 *   im Bild, was man tut. Gespeichert ist damit noch nichts.
 * - **Speichern** schreibt eine `.lrc` ueber `audio::speichereSongtext`: neben
 *   die Quelldatei (gleicher Name), bei eingebettetem Text nach der
 *   Einstellung „Save fetched lyrics". Die Suche findet sie ab dann von
 *   selbst (`.lrc` vor `.txt`).
 *
 * Gespeichert wird nur, wenn jede Textzeile eine Zeit hat: der LRC-Leser
 * verwirft Zeilen ohne Zeit, sobald eine andere eine traegt. Leerzeilen ohne
 * Zeit entfallen.
 *
 * Wechselt der Titel, waehrend ungespeicherte Zeiten da sind, bleibt die
 * Arbeit stehen (Hinweis im Panel) — sie wird nie stillschweigend verworfen.
 *
 * - **Track offset** (S88): verschiebt den ganzen Text dieses Titels, ohne
 *   Zeiten oder Datei anzufassen; liegt in `offsets.json`, wirkt sofort.
 *
 * - **Undo / Redo** (S88): jeder Schritt an den Zeiten laesst sich
 *   zuruecknehmen (Ctrl+Z / Ctrl+Y in der Liste), bis zum Laden oder Speichern.
 *
 * Nicht in dieser Stufe: Wort-Zeiten, automatisches Verteilen.
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include "audio/AudioEvents.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"

#include <QString>

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QTimer;

class LyricsSyncPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit LyricsSyncPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~LyricsSyncPanel() override;

    /// Zur Zeile springen: genau auf ihre Zeit (`vorlaufMs` = 0, Knopf „▶" der
    /// Zeile) oder kurz davor (Doppelklick). false = die Zeile hat keine Zeit.
    bool jumpToRow(int firstRow, int preRollMs);

    /// Spielzeit als Text: `1:23.4 / 3:45`.
    [[nodiscard]] static QString playTimeText(std::int64_t posMs, int durationMs);

    [[nodiscard]] int preferredArea() const override;

    /// Vorlauf beim Vorhoeren: so viele ms vor der Zeile setzt der Sprung an
    /// (Vorgabe; einstellbar seit S92, s. `setzeVorlaufMs`).
    static constexpr int kPreRollMs = 1500;
    static constexpr int kPreRollMaxMs = 10000;

    /// S92 (Wunsch Patrik): Vorlauf des Doppelklicks einstellen — Feld
    /// „Pre-roll" und Untermenue im Kontextmenue; gemerkt ueber den Neustart
    /// (QSettings `lyricsSync/prerollMs`). 0 = genau auf die Zeile.
    void setPreRollMs(int ms);
    [[nodiscard]] int preRollMs() const { return m_preRollMs; }

    /// S92: zum Wort `wort` der markierten Zeile springen (`vorlaufMs` davor).
    /// false = das Wort hat keine Zeit.
    bool jumpToWord(int word, int preRollMs);

    /// S92 (Wunsch Patrik): Kontextmenue der Zeilenliste — die Eintraege
    /// richten sich nach der Zeile unter dem Zeiger: mit Zeit (springen,
    /// verschieben, Zeit loeschen), ohne Zeit (zur letzten Zeile mit Zeit
    /// davor), mit Wort-Zeiten (Clear word times), Textzeile (Tap, Voice).
    /// Immer da: Pre-roll, Words, Follow playback, Undo / Redo. `reihe` < 0 =
    /// freie Flaeche (nur die allgemeinen Eintraege).
    void fillLineMenu(class QMenu& menu, int firstRow);
    /// S92: Kontextmenue des Wort-Streifens fuer das Wort `wort` der
    /// markierten Zeile (springen, Tap, verschieben, Wort-Zeiten loeschen).
    void fillWordMenu(class QMenu& menu, int word);
    /// Schritt der Knoepfe „−"/„+".
    static constexpr int kStepMs = 100;

    /// Text des Titels in die Liste nehmen (verwirft die Arbeitskopie).
    void load(const TrackInfo& track, const lumi::multieffect::lyrics::Songtext& text);

    /// Der markierten Zeile die Position `posMs` geben und zur naechsten
    /// Textzeile ruecken. false = keine Zeile markiert.
    bool tap(std::int64_t posMs);

    /// Zeiten verschieben: der markierten Zeilen, oder (`abHier`) aller Zeilen
    /// ab der ersten markierten. Zeilen ohne Zeit bleiben ohne.
    void shiftLines(int deltaMs, bool fromHere);

    /// Zeit der markierten Zeilen loeschen.
    void deleteTime();

    /// S90 (LB5, Duett): die Stimme der markierten Textzeilen setzen — Knoepfe
    /// „Voice 1 / 2 / Both" und die Tasten 1 / 2 / 3 in der Liste. Die Stimme
    /// bestimmt die Farbe der Zeile; gespeichert wird sie als Marke am
    /// Zeilenanfang (`v1:`, `v2:`, `v1+v2:`).
    void setVoice(lumi::multieffect::lyrics::Stimme voice);

    /// S90 (LB5-2, Entscheide L6-1 a / L6-2 a): Wort-Zeiten klopfen. Mit dem
    /// Schalter „Words" zeigt ein Streifen unter der Liste die Worte der
    /// markierten Zeile; `tippe` gibt dann dem gewaehlten Wort die Zeit und
    /// rueckt zum naechsten — nach dem letzten zur naechsten Textzeile. Das
    /// erste Wort traegt die Zeit der Zeile. Gespeichert wird eine Zeile nur
    /// dann mit Wort-Zeiten, wenn ALLE ihre Worte eine haben.
    void setWordMode(bool an);
    [[nodiscard]] bool wordMode() const;
    /// Das Wort der markierten Zeile waehlen, das der naechste Tap trifft.
    void selectWord(int index);
    [[nodiscard]] int selectedWord() const { return m_word; }
    /// Zeilen, die Wort-Zeiten haben, aber nicht fuer alle Worte.
    [[nodiscard]] int openWordLines() const;
    /// Die Wort-Zeiten der markierten Zeilen loeschen (die Zeit der Zeile bleibt).
    void deleteWordTimes();

    /// Arbeitskopie als Songtext: nur Zeilen mit Zeit, nach Zeit geordnet.
    [[nodiscard]] lumi::multieffect::lyrics::Songtext asLyrics() const;

    /// Textzeilen ohne Zeit (Leerzeilen zaehlen nicht).
    [[nodiscard]] int openLines() const;

    /// Wohin gespeichert wuerde; leer = es gibt nichts zu speichern.
    [[nodiscard]] QString targetPath() const;

    /// Speichern; false = noch offene Zeilen, kein Ziel oder Schreibfehler.
    bool save();

    [[nodiscard]] bool changed() const { return m_changed; }

    /// S88: den letzten Schritt (Klopfen, Verschieben, Zeit loeschen, Zeit von
    /// Hand) zuruecknehmen bzw. wieder herstellen — Knoepfe und Ctrl+Z /
    /// Ctrl+Y in der Liste. Die Geschichte gilt fuer die Arbeitskopie: Laden
    /// und Speichern leeren sie. false = nichts zurueckzunehmen.
    bool undo();
    bool repeat();

    /// S88: Versatz, der nur fuer den Titel des Panels gilt (`offsets.json`,
    /// `audio::setzeSongtextTitelVersatz`) — sofort wirksam und gespeichert,
    /// unabhaengig von „Save". Ohne Titel geschieht nichts.
    void setTitleOffset(int ms);

    /// S91 (LB5-3, Entscheid L6-4 a): langsamer abspielen, damit sich Zeilen
    /// und Worte klopfen lassen — `prozent` 50..100 geht als Tempo an den
    /// Player (ueber die Abtastrate, der Ton wird tiefer). Die Zeiten bleiben
    /// Zeit im Titel: ein Tap bei halbem Tempo gilt bei vollem genauso.
    /// Entscheid T1 a: das Tempo gilt nur, solange das Panel sichtbar ist —
    /// verborgen spielt der Player mit 100 %, der Schieber behaelt seinen Wert
    /// und gilt wieder, sobald das Panel gezeigt wird. Ein Titelwechsel
    /// aendert nichts.
    void setTempo(int percent);
    static constexpr int kTempoMin = 50;

    /// Benutzerordner ersetzen (Tests — der echte bleibt unberuehrt).
    void setUserFolder(const QString& folder) { m_folder = folder; }

protected:
    void onActivate() override;
    void onDeactivate() override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void setupUI();
    void fillList();
    void showRow(int firstRow);
    void showStatus();
    void adjustStatusHeight();  ///< Mindesthoehe der Statuszeile fuer die jetzige Breite
    void showPosition();
    void preview();
    void adoptRunning(bool forced);
    [[nodiscard]] QList<int> markedRows() const;
    void showTitleOffset();
    void showWords();  ///< den Wort-Streifen aus der markierten Zeile fuellen
    /// Worte der Zeile fuer den Streifen: ihre Wort-Eintraege, sonst am
    /// Leerraum getrennt und ohne Zeit (-1).
    [[nodiscard]] static std::vector<lumi::multieffect::lyrics::Wort> wordsOf(
        const lumi::multieffect::lyrics::Zeile& z);
    class QListWidget* m_wordList = nullptr;
    QCheckBox* m_wordsOn = nullptr;
    QPushButton* m_wordClear = nullptr;
    int m_word = 0;  ///< Index des Worts, das der naechste Tap trifft
    /// Versatz, mit dem der Knoten rechnet: `[offset:]` der Datei + der des Titels.
    [[nodiscard]] std::int64_t offset() const { return m_text.versatzMs + m_titleOffsetMs; }

    /// Ein Stand der Arbeitskopie fuer Rueckgaengig (S88).
    struct Revision
    {
        std::vector<lumi::multieffect::lyrics::Zeile> rows;
        bool changed = false;
        int firstRow = -1;  ///< erste markierte Reihe — nach dem Zuruecknehmen wieder markiert
    };
    static constexpr std::size_t kHistoryMax = 200;
    [[nodiscard]] Revision currentStatus() const;
    void remember(Revision previous);           ///< den Stand VOR einer Aenderung festhalten
    void setStatus(const Revision& s);
    std::vector<Revision> m_undoStack;
    std::vector<Revision> m_before;
    lumi::multieffect::lyrics::Songtext m_loaded;  ///< der Text, wie er geladen wurde
    QPushButton* m_undo = nullptr;
    QPushButton* m_redo = nullptr;

    std::int64_t m_titleOffsetMs = 0;       ///< Versatz nur dieses Titels (S88)
    class QSpinBox* m_offsetField = nullptr;
    class QSlider* m_tempo = nullptr;        ///< Abspieltempo in Prozent (S91)
    QLabel* m_tempoText = nullptr;
    int m_preRollMs = kPreRollMs;            ///< Vorlauf des Doppelklicks (S92)
    class QDoubleSpinBox* m_preRoll = nullptr;
    class QSlider* m_bar = nullptr;       ///< Sprungleiste ueber den ganzen Titel (S92)
    void applyTempo();  ///< sichtbar: Wert des Schiebers an den Player; verborgen: 100 %
    TrackInfo m_track;
    lumi::multieffect::lyrics::Songtext m_text;  ///< Arbeitskopie, Reihenfolge der Datei
    bool m_changed = false;
    bool m_filling = false;  ///< Liste wird gerade gefuellt (itemChanged ignorieren)
    int m_running = -1;     ///< Reihe an der Abspielposition
    QString m_folder;

    void loadWaveform(const QString& filePath);

    QLabel* m_headPitch = nullptr;
    QLabel* m_time = nullptr;            ///< laufende Spielzeit
    class LyricsWaveform* m_waveform = nullptr;  ///< Ausschnitt um die Abspielposition
    QString m_wavePath;                 ///< Datei, deren Huellkurve geladen ist / wird
    std::thread m_loadThread;             ///< dekodiert die Huellkurve
    std::shared_ptr<std::atomic<bool>> m_cancel;
    QLabel* m_status = nullptr;
    QTableWidget* m_list = nullptr;
    QPushButton* m_tap = nullptr;
    QPushButton* m_save = nullptr;
    QCheckBox* m_follow = nullptr;
    QTimer* m_clock = nullptr;
};
