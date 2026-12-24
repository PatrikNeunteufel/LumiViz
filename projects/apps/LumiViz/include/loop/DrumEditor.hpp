/**
 * @file DrumEditor.hpp
 * @brief Loop: der Drum-Editor — das Schritt-Raster einer Basis, als eigenes
 *        Fenster (docs/audio/Loop_Konzept.md §4d, Stufe 6b)
 *
 * Oeffnet sich ueber „Edit base" am Clip (Entscheid Patrik S108, L8 a: die
 * Aenderung gilt fuer alle Clips der Basis). **Kopf:** Basis und Zahl ihrer
 * Clips, Takte des Musters, „Play pattern", die Spitze der Summe (L6 a).
 * **Raster des ganzen Loops:** Schlaege je Takt, Schritte je Schlag, Swing.
 * **Spuren:** je Spur Stumm, Name, Klang, Lautstaerke, Panorama und ihre
 * Schritte; darunter die Lautstaerke je Schritt der angeklickten Spur.
 *
 * **Der Klang einer Spur** (Stufe 11c, Schritt 2; Entscheid K1 a, Skizze
 * gebilligt S115): die Auswahl nennt die Klaenge des **Kit**, die eigenen
 * Samples unter **My samples**, und darunter **Instrument...** (das Fenster
 * Instruments), **Sample file...** (mit der Frage aus S2 a) und **Record
 * sample...** (das Fenster Record sample). Spielt die Spur ein Instrument,
 * steht sein Titel in der Auswahl, und der Knopf **…** daneben oeffnet ein
 * kleines Feld mit **Note**, **Length**, **Play**, **Browse...** und **Edit
 * instrument...**.
 *
 * Der Editor aendert den Loop nicht selbst: er meldet die neue Fassung mit
 * `bearbeitet`, das Loop-Panel fuehrt sie ueber Undo aus und gibt sie mit
 * `setLoop` zurueck.
 */
#pragma once

#include "loop/Selection.hpp"
#include "loop/Editing.hpp"  // ClipOrt
#include "loop/DrumKit.hpp"  // KitOptionen
#include "loop/Loop.hpp"
#include "UI/widgets/Achse.hpp"  // Mitlaufen

#include <QPoint>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class IAudioEngine;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QMenu;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;
class QToolButton;
class QVBoxLayout;
class QWheelEvent;

namespace lumi::loop
{

class RecordingWindow;
struct DrumKit;
class InstrumentCreator;
class InstrumentPalette;
class KitWindow;
class SoundSelection;
class GridRow;
struct Instrument;
struct Layer;

/// Das Raster: je Spur eine Zeile Schritte, darunter die Lautstaerke je Schritt
/// der angeklickten Spur. Ein Klick schaltet einen Schritt an (volle
/// Lautstaerke) oder aus; mit gedrueckter Taste weitergezogen bekommen die
/// ueberfahrenen Schritte derselben Spur denselben Zustand. In der unteren
/// Zeile zieht man die Lautstaerke. Gemeldet wird beim Loslassen, einmal.
class StepGrid : public QWidget
{
    Q_OBJECT

public:
    explicit StepGrid(QWidget* parent = nullptr);

    void setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat);
    [[nodiscard]] const Pattern& pattern() const { return m_pattern; }
    void setTrack(int track);
    [[nodiscard]] int track() const { return m_track; }
    /// Die Abspielmarke: der Schritt im Muster (mit Bruchteil); unter null = keine.
    void setMarker(double step);
    /// Weitere Stellen im Muster, an denen der Composer diesen Loop zugleich
    /// spielt — die leiseren Clips, blasser (S130, Entscheid Patrik W8 a).
    void setSecondaryMarkers(std::vector<double> steps);
    [[nodiscard]] const std::vector<double>& secondaryMarkers() const { return m_secondaryMarkers; }

    // --- Mehrere Schritte zugleich (Stufe 13b, Skizze §4i) -------------------
    // Markiert wird mit Shift+Ziehen (ein Bereich, auch ueber mehrere Spuren)
    // und Ctrl+Klick (ein Schritt dazu oder heraus). Ein Klick in die Zeile
    // der Takte setzt die Einfuegemarke. Alles Folgende loesen auch Tasten und
    // das Menue des Rechtsklicks aus.
    [[nodiscard]] const std::vector<StepPlace>& marked() const { return m_markers; }
    [[nodiscard]] bool isMarked(int track, int step) const;
    void mark(const std::vector<StepPlace>& places);
    void toggleMark(int track, int step);
    void markAll();
    /// Der Schritt, an dem Ctrl+V einfuegt (0 bis zur Laenge des Musters).
    /// Gesetzt mit Shift+Klick in die Zeile der Takte (Entscheid Patrik B4 b, S124).
    void setInsertMarker(int step);
    [[nodiscard]] int insertMarker() const { return m_insertMarker; }
    /// Wo **Play pattern** beginnt und wohin ein Klick in die Zeile der Takte
    /// springt, solange das Muster spielt (B4 b); 0 = der Anfang.
    void setPlayhead(int step);
    [[nodiscard]] int playhead() const { return m_playhead; }
    [[nodiscard]] bool hasCopy() const { return !m_copy.empty(); }
    /// Die markierten Schritte merken. false = nichts markiert.
    bool copy();
    /// Merken und leeren.
    bool cutOut();
    /// Das Gemerkte an der Einfuegemarke einfuegen, in der Spur, in der die
    /// kopierte Auswahl begann; die Marke rueckt um die eingefuegte Laenge
    /// weiter. `ersetzen` (Entscheid Patrik S113, V1 a) schreibt auch die
    /// leeren Schritte der Kopie; false legt nur dazu.
    bool paste(bool replace = true);
    /// Dasselbe an einer bestimmten Stelle („Paste here"); die Marke bleibt.
    bool insertAt(StepPlace target, bool replace = true);
    /// Die markierten Schritte direkt hinter sich selbst noch einmal einfuegen.
    bool duplicate();
    bool clearMarked();
    /// Die markierten versetzen; am Rand haelt die ganze Auswahl an (V3 a).
    /// Mehrere Schritte hintereinander gehen von der Stelle aus, an der die
    /// Auswahl beim ersten stand: was sie unterwegs ueberfaehrt, bleibt.
    bool shift(int trackOffset, int stepOffset);
    /// Die markierten in der Zeit im Kreis versetzen (Alt+Pfeil).
    bool rotate(int stepOffset);
    /// Was beim letzten Einfuegen nicht gepasst hat; leer = alles.
    [[nodiscard]] const QString& message() const { return m_message; }
    /// Der Haken „Right-click deletes" (Wunsch Patrik S113): an = der
    /// Rechtsklick auf einen gesetzten Schritt schaltet ihn sofort aus; aus =
    /// er oeffnet immer das Menue, in dem es dafuer einen Eintrag gibt.
    void setRightClickDeletes(bool an) { m_rightClickDeletes = an; }
    [[nodiscard]] bool rightClickDeletes() const { return m_rightClickDeletes; }
    /// Einen Schritt ausschalten (das Menue: „Clear this step"). false = er war aus.
    bool clearStep(StepPlace place);

    // --- Zoom (Entscheid Patrik E-Z1 a, S135) — dieselben Gesten wie die Zeitachse (S102) --
    // Ctrl+Rad zoomt die Zeit, Alt+Rad die Hoehe der Spuren, Ctrl+Alt+Rad beides, um die
    // Stelle unter der Maus. Die Hoehe geht nicht unter 100 %: links stehen in jeder
    // Spur Bedienelemente, die so hoch sind (von Claude gesetzt, S135). „Fit": das
    // ganze Muster in der Breite, die Spuren in Normalhoehe — sie sind immer alle zu sehen.
    static constexpr double kStepWidthMin = 4.0;
    static constexpr double kStepWidthMax = 96.0;
    static constexpr int kRowPercentMin = 100;
    [[nodiscard]] int stepWidth() const { return static_cast<int>(m_stepWidth + 0.5); }
    [[nodiscard]] int rowHeight() const { return kRowHeight * m_rowPercent / 100; }
    [[nodiscard]] int rowPercent() const { return m_rowPercent; }
    /// Die Zeit zoomen: `faktor` ueber 1 = hinein. `xFest` im Raster; die Stelle dort
    /// meldet `gezoomt` vorher und nachher — das Fenster rollt so, dass sie stehen bleibt.
    void zoomTime(double factor, int fixedX);
    /// Die Hoehe der Spuren in Prozent (100 … `Achse::kHoeheMax`); meldet `hoeheGeaendert`.
    void setRowPercent(int percent);
    /// **Fit:** das ganze Muster auf `sichtBreite`, die Spuren in Normalhoehe.
    void fitTo(int viewWidth);
    [[nodiscard]] bool zoomChanged() const { return stepWidth() != kStepWidth || m_rowPercent != 100; }

    // --- Geometrie (auch fuer Tests) ----------------------------------------
    static constexpr int kHeaderHeight = 18;    ///< die Zeile mit den Takten
    static constexpr int kRowHeight = 26;  ///< je Spur ohne Zoom — so hoch wie ihre Kopfzeile links
    static constexpr int kGapHeight = 30;    ///< zwischen den Spuren und der Lautstaerke (links: „Add track")
    static constexpr int kLoudnessHeight = 52;    ///< die Lautstaerke je Schritt
    static constexpr int kStepWidth = 12;  ///< ohne Zoom
    static constexpr int kStepGap = 2;
    static constexpr int kBeatGap = 5;    ///< zusaetzlich zwischen zwei Schlaegen
    [[nodiscard]] int xFromStep(int step) const;
    /// Die Abspielmarke in Schritten des Musters; -1 = keine.
    [[nodiscard]] double marker() const { return m_marker; }
    /// Der Schritt unter `x`; -1 = keiner (eine Luecke, ausserhalb).
    [[nodiscard]] int stepAt(int x) const;
    [[nodiscard]] int yFromTrack(int track) const { return kHeaderHeight + track * rowHeight(); }
    /// Oberkante der Zeile mit der Lautstaerke je Schritt.
    [[nodiscard]] int loudnessTop() const;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

Q_SIGNALS:
    void trackSelected(int track);
    /// Die Schritte sind geaendert: das Muster danach und ein Wort fuer Undo.
    void changed(const lumi::loop::Pattern& fresh, const QString& was);
    /// Marken, Einfuegemarke oder Meldung haben sich geaendert.
    void selectionChanged();
    /// Ein Klick in die Zeile der Takte hat die Abspielstelle gesetzt (B4 b).
    void playheadSelected(int step);
    /// E-Z1 a: die Zeit ist gezoomt — die Stelle unter der Maus lag bei `xVorher`
    /// im Raster und liegt jetzt bei `xNachher`.
    void zoomed(int xBefore, int xAfter);
    /// E-Z1 a: die Spuren sind hoeher oder niedriger geworden.
    void heightChanged();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    [[nodiscard]] int steps() const;
    void paintAt(QPoint place);
    /// Der Schritt, der `x` am naechsten liegt — auch in einer Luecke und am Rand.
    [[nodiscard]] int stepNear(int x) const;
    /// Die Spur unter `y`, auf die vorhandenen begrenzt; -1 = es gibt keine.
    [[nodiscard]] int trackNear(int y) const;
    void frameTo(QPoint place);
    /// Eine eigene Aenderung uebernehmen: zeigen, melden, die Marken setzen.
    void apply(const Pattern& fresh, const std::vector<StepPlace>& markers, const QString& was);
    bool moveMarked(int trackOffset, int stepOffset, bool wrapAround);

    Pattern m_pattern;
    double m_stepWidth = kStepWidth;  ///< E-Z1 a: der Zoom der Zeit
    int m_rowPercent = 100;                ///< E-Z1 a: der Zoom der Hoehe
    int m_radRest = 0;  ///< was vom Mausrad noch keine ganze Raste ergab (Hoehen-Zoom)
    /// Wie weit ein Schritt im Schnitt reicht (Breite, Luft, Anteil der Schlag-Luft).
    [[nodiscard]] double stepExtent() const;
    int m_beats = 4;
    int m_perBeat = 4;
    int m_track = -1;
    double m_marker = -1.0;
    std::vector<double> m_secondaryMarkers;  ///< W8 a: die blasseren Marken

    /// Was die gedrueckte Maus gerade tut.
    enum class Drag
    {
        None,
        Set,   ///< Schritte anschalten
        Delete, ///< Schritte ausschalten
        Loudness,     ///< die Lautstaerke je Schritt ziehen
        Frame,   ///< mit Shift: einen Bereich markieren
    };
    Drag m_drag = Drag::None;
    int m_dragTrack = -1;
    Pattern m_beforeDrag;

    bool m_rightClickDeletes = false;
    bool m_rightClickDeleted = false;  ///< der Rechtsklick hat eben einen Schritt geleert: kein Menue dazu
    std::vector<StepPlace> m_markers;
    std::vector<StepPlace> m_beforeFrame;  ///< die Marken beim Druck (mit Ctrl bleiben sie)
    StepPlace m_frameStart;
    int m_insertMarker = 0;
    int m_playhead = 0;  ///< B4 b
    StepCopy m_copy;
    int m_copyTrack = 0;  ///< die Spur, in der die kopierte Auswahl begann
    QString m_message;
    // Mehrere Pfeiltasten hintereinander: gerechnet wird vom Stand beim ersten
    // Druck, mit dem ganzen Versatz seither.
    Pattern m_moveBase;
    std::vector<StepPlace> m_movePlaces;
    Pattern m_moveResult;
    std::vector<StepPlace> m_moveMarkers;
    int m_moveTrack = 0;
    int m_moveStep = 0;
    bool m_moveWrapAround = false;
    bool m_moveValid = false;
};

class DrumEditor : public QWidget
{
    Q_OBJECT

public:
    explicit DrumEditor(QWidget* parent = nullptr);

    /// Diese Basis des Loops zeigen. false = es gibt sie nicht (oder sie ist
    /// kein Drumkit) — der Editor bleibt, wie er war.
    bool showPattern(const Loop& loop, const QString& pattern);
    /// Eine andere Fassung desselben Loops (nach einer Aenderung, nach Undo).
    /// Heisst die Basis jetzt anders, folgt der Editor ihr; gibt es sie nicht
    /// mehr, schliesst er sich.
    void setLoop(const Loop& loop);
    [[nodiscard]] const QString& pattern() const { return m_pattern; }
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] StepGrid* grid() const { return m_grid; }

    /// Die Klaenge des Kits fuer die Auswahl je Spur (`kit:<Name>`).
    void setKitSounds(const QStringList& sounds);
    /// Spielt gerade dieses Muster allein — und wo steht es (Schritt im Muster)?
    void setPlaying(bool isPlaying, double step);
    /// Ein Satz am Ende der Kopfzeile: warum Play pattern gerade still ist (der Composer
    /// hat den Ton, die Klaenge werden gerechnet — Stufe 29d). Leer = kein Hinweis.
    void setHint(const QString& text);
    /// Die Marke allein, ohne den Knopf Play pattern (S127, W1 a): das Arrangement
    /// oder der Composer spielt dieses Muster gerade; -1 = keine. Mit `art` folgt
    /// der Ausschnitt ihr (W3 a) — nicht, solange am Rollbalken gezogen wird.
    /// `neben`: die Stellen der leiseren Clips desselben Loops im Composer,
    /// blasser gezeichnet (S130, W8 a); der Ausschnitt folgt nur `schritt`.
    void showMarker(double step, lumi::ui::Achse::Mitlaufen art, std::vector<double> beside = {});
    /// Wo das Raster gerade steht (der Rollbalken), in Pixeln — fuer Tests.
    [[nodiscard]] int rollX() const;
    /// Die Spitze der Summe, solange etwas spielt; unter null = keine Anzeige.
    void setPeak(double peak);

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -----------------
    void setBars(int bars);
    /// Der Swing offset des Musters (Stufe 15a, RS1-1 a) — Raster und Swing des Loops
    /// stellt das Loop-Panel ein (RS1 a).
    void setSwingOffset(double offset);
    void addTrack();
    void deleteTrack(int track);
    void renameTrack(int track, const QString& name);
    /// Die Spur an einen anderen Platz legen (S127, Entscheid Patrik 7b a) — auch
    /// durch Ziehen am Namen oder Rechtsklick „Move track up/down". Schritte,
    /// Klang und Auswahl gehen mit; ein Undo-Schritt.
    void moveTrack(int from, int to);
    /// Die Zeile einer Spur (Name, Klang, Regler); nullptr = gibt es nicht. Fuer Tests.
    [[nodiscard]] QWidget* trackRow(int track) const;
    /// Die Spur, die gerade am Namen gezogen wird, und wo sie landete (-1 = keine).
    [[nodiscard]] int draggedTrack() const { return m_trackDrag; }
    [[nodiscard]] int trackTarget() const { return m_trackTarget; }
    /// Die Spur spielt diesen Klang: `kit:<Name>`, `user:<name>` oder der Pfad
    /// einer Tondatei. Spielte sie ein Instrument, spielt sie es danach nicht
    /// mehr — Note und Length stehen wieder auf ihrer Vorgabe.
    void setSound(int track, const QString& sound);
    void setLoudness(int track, double loudness);
    void setPan(int track, double pan);
    void setMuted(int track, bool muted);

    // --- der Klang einer Spur: Instrument, Datei, Aufnahme (Stufe 11c, Schritt 2) ---
    /// Die Spur spielt dieses Instrument (genannt wie in einem Muster). Spielte
    /// sie bisher keins, steht die Note nach seiner Art (Bass und Drums C2,
    /// sonst C4) und Length auf 250 ms (K2 a); spielte sie schon eins, bleiben
    /// beide. Der Klang der Spur bleibt daneben stehen.
    void setTrackInstrument(int track, const QString& soundRef);
    /// **Note** und **Length** einer Instrument-Spur; bei einer anderen Spur geschieht nichts.
    void setNote(int track, int height);
    void setDuration(int track, int ms);
    /// Eine gewaehlte Tondatei nehmen (Entscheid S2 a): zu den eigenen Samples
    /// kopiert (`user:<name>`) oder am Ort gelassen (ihr Pfad). false = die
    /// Kopie gelang nicht.
    bool takeSampleFile(int track, const QString& filePath, bool copy);
    /// **Play** im Feld hinter „…": einen Schlag der Spur anspielen
    /// (`spurTonVerlangt`). false = die Spur spielt kein Instrument.
    bool playTrack(int track);
    /// **Instrument...** und **Browse...**: das Fenster Instruments fuer diese
    /// Spur oeffnen (es entsteht beim ersten Mal); **Use** dort setzt das
    /// Instrument in die Spur. `zeigen` false fuellt es nur (fuer Tests).
    /// false = die Spur gibt es nicht.
    bool openPalette(int track, bool showWindow = true);
    /// Das Fenster; nullptr, solange es noch nie geoeffnet wurde.
    [[nodiscard]] InstrumentPalette* palette() const;
    /// **Edit instrument...**: den Creator mit dem Instrument der Spur oeffnen.
    /// Speichert er, nennt die Spur danach, was er gespeichert hat. false =
    /// die Spur spielt kein Instrument, oder es laesst sich nicht finden.
    bool openCreator(int track, bool showWindow = true);
    [[nodiscard]] InstrumentCreator* creator() const;
    /// **Edit sound...** (Stufe 11c, Schritt 3; Entscheid K1 a): aus dem, was
    /// die Spur spielt, ein Instrument machen und im Creator oeffnen. Ein
    /// Klang des Kits, ein eigenes Sample oder eine Tondatei wird ein neues
    /// Instrument der Art Drums mit einer Sample-Schicht (`instrumentAusKlang`)
    /// — am Loop aendert sich nichts, bis der Creator speichert: dann spielt
    /// die Spur das Instrument, die Note auf dem Root note der Schicht, Length
    /// so lang wie die Aufnahme (K2 a). Spielt die Spur schon ein Instrument,
    /// ist es dasselbe wie Edit instrument.... false = die Spur spielt nichts.
    bool editSound(int track, bool showWindow = true);
    /// Das Instrument, das „Edit sound..." aus einem Klang macht: eine
    /// Sample-Schicht, die die Aufnahme bei C4 spielt, wie sie ist.
    [[nodiscard]] static Instrument instrumentFromSound(const QString& sound);
    /// Wer die Audio-Engine nennt, ueber die „Record sample" aufnimmt — hier
    /// und im Creator.
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// **Record sample...**: das Fenster oeffnen (von vorn); was dort mit Save
    /// and use gespeichert wird, ist danach der Klang der Spur. false = die
    /// Spur gibt es nicht.
    bool openRecording(int track, bool showWindow = true);
    [[nodiscard]] RecordingWindow* recordingWindow() const;
    /// Der Knopf **…** einer Instrument-Spur: das Feld mit Note, Length, Play,
    /// Browse..., Edit instrument.... false = die Spur spielt kein Instrument.
    bool openDetail(int track, bool showWindow = true);
    /// Das Feld; nullptr, solange es noch nie geoeffnet wurde.
    [[nodiscard]] QWidget* detail() const { return m_detail; }
    /// Die Spur, fuer die das Feld gerade gilt; -1 = keine.
    [[nodiscard]] int detailTrack() const { return m_detailTrack; }
    /// Was die Auswahl „Sound" einer Spur anbietet, von oben nach unten: je
    /// Klang seine Nennung, die Ueberschriften als `[Kit]`, `[My samples]`,
    /// die drei Wege darunter bei ihrem Text; das Instrument einer Spur als
    /// `instrument:<Nennung>`. Trennlinien fehlen.
    [[nodiscard]] QStringList soundLines(int track) const;

    // --- Kits (Stufe 21b; Entscheide K1 a bis K5 a, Skizze gezeigt S123) -----
    // Im Kopf der Knopf **Kit: <Titel> ▾** (nach einer Aenderung von Hand mit
    // „(changed)", K4 a); sein Menue: Built-in kits, My kits, Save as kit...,
    // Edit kits... (das Fenster Kits, Stufe 21c). Darunter zwei Haken (K10 a, S124),
    // die das Programm merkt: Add all roles of the kit, Remove empty tracks the
    // kit doesn't have. Eine Spur, deren Rolle das Kit nicht hat, traegt im
    // Etikett ein * in der Hinweisfarbe; eine Zeile unter dem Raster sagt, was es
    // heisst (K11 a). Je Spur das Etikett **Role**: ein
    // Klick waehlt die Rolle; eine geratene steht in Klammern, eine, die das
    // Kit nicht hat, durchgestrichen (K2 a). **Add track** bietet die Rollen
    // des Kits an, die keine Spur hat.

    /// Das Kit anwenden (`wendeKitAn`, DrumKit.hpp): jede Spur bekommt den Klang
    /// ihrer Rolle, die Schritte bleiben; mit den Haken (`kitOptionen`) kommen
    /// fehlende Rollen dazu und leere fremde Spuren fallen weg — ein Schritt
    /// fuer Undo. false = kein Kit dieses Namens.
    bool applyKit(const QString& soundRef);
    /// Die Rolle einer Spur setzen; leer = keine. Eine ungueltige wird nicht gesetzt.
    void setRole(int track, const QString& role);
    /// Eine Spur fuer eine Rolle des Kits anlegen, mit dessen Klang und leeren
    /// Schritten (Add track, K2 a). -1 = das Muster nennt kein Kit, oder es hat die Rolle nicht.
    int trackFromKit(const QString& role);
    /// **Save as kit...**: die Spuren als eigenes Kit mit diesem Titel speichern
    /// (`kitAusMuster`); danach nennt das Muster es. Leer = nicht gespeichert
    /// (kein gueltiger Name, oder vergeben und `ueberschreiben` aus); sonst die Nennung.
    QString saveAsKit(const QString& title, bool overwrite = false);
    /// Was der Knopf Kit zeigt.
    [[nodiscard]] QString kitText() const;
    /// Die Rollen des Kits, die keine Spur hat (die Eintraege oben in Add track).
    [[nodiscard]] QStringList missingRoles() const;
    /// Das Etikett Role einer Spur, wie es dasteht.
    [[nodiscard]] QString roleLabel(int track) const;
    /// Steht das Etikett durchgestrichen (die Rolle fehlt im Kit)?
    [[nodiscard]] bool roleMissingInKit(int track) const;
    /// Das Menue des Knopfs Kit von oben nach unten: Ueberschriften als
    /// `[Built-in kits]`, `[My kits]`, je Kit seine Nennung (das gewaehlte mit
    /// `*` davor), dann die Eintraege bei ihrem Text.
    [[nodiscard]] QStringList kitLines() const;
    /// Was der letzte Kitwechsel getan hat (die Zeile unter dem Kopf); leer = keiner.
    [[nodiscard]] QString kitMessage() const;
    /// Die beiden Haken im Menue (K10 a); das Programm merkt sie, beide sind zuerst an.
    [[nodiscard]] static KitOptions kitOptions();
    static void setKitOptions(const KitOptions& options);
    /// Die Zeile unter dem Raster, die das * erklaert; leer = keine Spur ohne Gegenstueck im Kit.
    [[nodiscard]] QString foreignLine() const;
    // --- Groesse und Lage (S125, Offene_Punkte §6 Loop) ---------------------
    /// Das Fenster merkt Groesse und Lage beim Verstecken und stellt sie beim
    /// Bauen wieder her. Die Test-Exe schaltet das ab (sonst hinge der Ausgang
    /// der Tests an dem, was im Programm zuletzt stand).
    static void setGeometryRemembered(bool an);
    /// Groesse und Lage jetzt merken (das Verstecken ruft es; fuer Tests).
    void rememberGeometry() const;

    // --- Effekte beim Abspielen (Entscheid Patrik E1 a, S124) ------------------
    // Play pattern spielt mit den Effekten des Bezugsclips: der im Loop
    // markierte, wenn er dieses Muster spielt, sonst der erste der Basis. Der
    // Knopf **FX** im Kopf schaltet dessen Reihe an oder aus — derselbe Schalter
    // wie im Loop (die Marke „fx" steht dann matt).
    /// Welcher Clip im Loop markiert ist (das Panel sagt es); leer = keiner.
    void setMarkedClip(std::optional<ClipPlace> place);
    /// Der Clip, dessen Effekte gelten; leer = die Basis hat keinen Clip.
    [[nodiscard]] std::optional<ClipPlace> referenceClip() const;
    /// Der Knopf FX: den Schalter des Bezugsclips setzen (ein Schritt fuer Undo).
    /// false = kein Bezugsclip, oder er stand schon so.
    bool setEffectsOn(bool an);
    /// **Edit kits...** (Stufe 21c, K7 a): das Fenster Kits oeffnen, auf dem Kit
    /// des Musters (sonst dem ersten). `zeigen` false fuellt es nur (fuer Tests).
    void openKits(bool showWindow = true);
    /// Das Fenster; nullptr, solange es noch nie geoeffnet wurde.
    [[nodiscard]] KitWindow* kitWindow() const;
    /// Das Menue des Rechtsklicks auf eine Spur (Edit sound, Rename track..., Remove
    /// track); oeffentlich fuer Tests (S125), gezeigt ueber `lumi::ui::zeigeMenue`.
    void trackMenu(int track, QPoint place);
    /// Nach einem Import (S125): die Spuren mit ihrer Auswahl Sound, das Fenster
    /// Instruments und die Liste im Fenster Kits neu lesen.
    void rereadOwn();

Q_SIGNALS:
    /// Eine Aenderung ist fertig: die neue Fassung des Loops und ein Wort fuer Undo.
    void edited(const lumi::loop::Loop& fresh, const QString& was);
    /// „Play pattern" / „Stop": dieses Muster allein spielen, oder anhalten.
    void playRequested(bool play);
    /// Einen Schlag dieser Spur des Musters anspielen (Play im Feld hinter „…").
    void trackToneRequested(const QString& pattern, int track);
    /// Ein Klick in die Zeile der Takte (B4 b): spielt das Muster allein, springt es dorthin.
    void playheadSelected(int step);
    /// Creator und Fenster Instruments wollen einen Ton eines Instruments hoeren.
    void instrumentToneRequested(const QString& soundRef, int height);
    /// Der Creator spielt an (seit Stufe 24d mit den Noten nach *Play as*):
    /// `klingtMs` > 0 von „Repeat note" — so lang darf es klingen.
    void instrumentPreviewRequested(const QString& soundRef, const Pattern& notes, int soundingMs);
    /// Eine Datei, die ein Klang nennt, ist neu geschrieben (ein Instrument im
    /// Creator, eine Aufnahme unter demselben Namen): wer spielt, laedt neu.
    void soundsChanged();
    /// Der Creator braucht die Daten einer Aufnahme: dekodieren und merken, noch im Signal.
    void sampleRequested(const QString& soundRef);
    /// Das Fenster Instruments bittet um Undo (false) oder Redo (true).
    void undoRequested(bool repeat);
    /// Das Fenster Kits will Schlaege hoeren: je Spur einen, einen Schlag nach dem anderen.
    void kitAuditionRequested(const std::vector<lumi::loop::Track>& tracks);

protected:
    /// Ein Klick in die Kopfzeile einer Spur waehlt sie.
    bool eventFilter(QObject* object, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    /// Esc bricht das Ziehen einer Spur ab.
    void keyPressEvent(QKeyEvent* event) override;

private:
    /// Die Bedienelemente einer Spur, links neben ihrer Zeile im Raster.
    struct TrackRow
    {
        QWidget* series = nullptr;
        QToolButton* muted = nullptr;
        QLabel* name = nullptr;
        QToolButton* role = nullptr;  ///< das Etikett Role (Stufe 21b)
        SoundSelection* sound = nullptr;
        QToolButton* more = nullptr;  ///< „…": nur an einer Instrument-Spur zu sehen
        QSlider* loudness = nullptr;
        QSlider* pan = nullptr;
    };
    void setupUI();
    /// Kopf, Raster und Spuren aus `m_loop` neu fuellen.
    void showAll();
    void buildTracks(const Pattern& pattern);
    /// E-Z1 a: die Kopfzeilen der Spuren so hoch wie die Spuren im Raster, die Flaeche darum mit.
    void fitTrackHeight();
    /// Was in der Auswahl gewaehlt wurde: ein Klang — oder einer der drei Wege darunter.
    void soundSelected(int track, const QString& choice);
    void askForSampleFile(int track);
    void selectTrack(int track);
    /// Das Feld hinter „…" aus der Spur fuellen; spielt sie kein Instrument mehr, schliesst es.
    void showDetail();
    [[nodiscard]] const Pattern* basis() const { return m_loop.findPattern(m_pattern); }
    /// Die Spur des gezeigten Musters; nullptr = es gibt sie nicht.
    [[nodiscard]] const Track* trackAt(int track) const;
    /// Eine Spur aendern und die neue Fassung melden. false = es gibt sie
    /// nicht, oder es hat sich nichts geaendert.
    bool changeTrack(int track, const QString& was, const std::function<void(Track&)>& tu);

    /// Das Ziehen einer Spur am Namen (7b a): das Ziel unter der Maus bestimmen
    /// und den Strich setzen; `ende` = losgelassen (verschieben) oder abgebrochen.
    void dragTrackTo(QPoint global);
    void finishTrackDrag(bool applyMove);

    Loop m_loop;
    QString m_pattern;
    QStringList m_kitSounds;
    bool m_playing = false;
    int m_trackDrag = -1;            ///< die Spur, die am Namen gezogen wird (7b)
    int m_trackTarget = -1;           ///< der Platz, auf den sie fiele
    QPoint m_trackDragStart;         ///< wo gedrueckt wurde (global)
    QWidget* m_trackDropLine = nullptr;  ///< der Strich, der zeigt, wo sie landet
    std::function<IAudioEngine*()> m_engineProvider;
    QPointer<InstrumentPalette> m_palette;
    QPointer<InstrumentCreator> m_creator;
    QPointer<RecordingWindow> m_recording;
    QPointer<KitWindow> m_kits;
    int m_paletteTrack = -1;   ///< fuer diese Spur waehlt das Fenster Instruments; -1 = keine
    int m_creatorTrack = -1;   ///< das Instrument dieser Spur ist im Creator offen
    /// „Edit sound..." hat fuer diese Spur ein neues Instrument geoeffnet: beim
    /// ersten Save wird sie zur Instrument-Spur — wenn sie dann noch
    /// `m_wandelKlang` spielt. -1 = nichts steht aus.
    int m_convertTrack = -1;
    QString m_convertSound;
    /// Den Creator anlegen, wenn es ihn noch nicht gibt.
    void setUpCreator();
    /// So lang ist die Aufnahme einer Sample-Schicht ab Sample start, in den Grenzen von Length.
    [[nodiscard]] int recordingMs(const Layer& layer);
    int m_recordingTrack = -1;  ///< fuer diese Spur nimmt „Record sample" auf
    QWidget* m_detail = nullptr;  ///< das Feld hinter „…"
    int m_detailTrack = -1;
    QComboBox* m_detailNote = nullptr;
    QSpinBox* m_detailDuration = nullptr;
    QLabel* m_detailTitle = nullptr;

    // --- Kits (Stufe 21b)
    QPushButton* m_kitButton = nullptr;
    QLabel* m_kitLine = nullptr;
    QString m_kitMessage;
    /// Das Kit, das das gezeigte Muster nennt. false = keines, oder es fehlt.
    bool currentKit(DrumKit& kit) const;
    void showKit();
    void fillKitMenu(QMenu* menu);
    void roleMenu(int track);
    void newTrackClicked();

    QLabel* m_basisName = nullptr;
    QLabel* m_users = nullptr;
    QSpinBox* m_bars = nullptr;
    QPushButton* m_play = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_hint = nullptr;
    GridRow* m_gridRow = nullptr;  ///< Raster des Loops und Swing offset (Stufe 15a)
    QVBoxLayout* m_trackColumn = nullptr;
    std::vector<TrackRow> m_tracks;
    QPushButton* m_newTrack = nullptr;
    QLabel* m_loudnessName = nullptr;
    QLabel* m_emptyHint = nullptr;  ///< steht da, solange das Muster keine Spur hat
    QLabel* m_foreignLine = nullptr;   ///< „* not in the kit …" (K11 a)
    QLabel* m_selectionLine = nullptr; ///< wie man markiert — oder was markiert ist und was die Tasten tun
    QCheckBox* m_rightClickDeletes = nullptr;  ///< „Right-click deletes"
    QCheckBox* m_repeat = nullptr;    ///< „Repeat when lengthening" (B2 a)
    std::optional<ClipPlace> m_marked;  ///< E1 a: der im Loop markierte Clip
    QPushButton* m_fx = nullptr;         ///< E1 a: der Knopf FX
    void showFx();
    void showSelection();
    QScrollArea* m_scrollArea = nullptr;
    StepGrid* m_grid = nullptr;
};

}  // namespace lumi::loop
