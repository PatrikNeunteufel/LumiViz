/**
 * @file WaveEditor.hpp
 * @brief Loop: der **Wave editor** — Datei, Ausschnitt, Lage, Gain, Blenden und die Spur
 *        Expression eines Wave-Musters, als eigenes Fenster (docs/audio/Loop_Konzept.md
 *        §4p, Stufe 15d; Skizze SK15-1 a gebilligt, Patrik S168)
 *
 * Wie Drum- und Instrument-Editor: ein Fenster, die Basis wechselt darin. **Kopf:** Base
 * mit der Zahl ihrer Clips, Fit, Bars, Play pattern, FX, Peak. **Zeile Datei:** File (die
 * Nennung, Laenge, Rate, Kanaele), Browse..., Record..., Edit sample..., Gain, Fade in, Fade
 * out. **Zeile Tempo:** Reference tempo, Set to loop tempo, Follow tempo, Pitch method.
 * **Zeile Raster:** das Raster des Loops (ohne Swing offset). **Flaeche** (`WaveFlaeche`)
 * ueber einem Taktlineal: oben die Spur Expression, in der Mitte die Welle, unten die Spur
 * Autotune.
 *
 * **Spur Autotune** (Stufe 15i, WV4 a): die gemessene Tonhoehe (pYIN, im Hintergrund gemessen und
 * je Datei gemerkt) gestrichelt, die korrigierte fein darueber, die Zielnoten als Kaesten; unter
 * der Flaeche Key, Scale, *Detect notes*, Strength, Speed und *Selected section only*. Findet
 * *Detect notes* eine Stimme, schlaegt der Editor *Voice* vor (WV6 a).
 *
 * *Follow tempo* (Stufe 15j) dehnt auf das Tempo des Loops; die Welle zeigt die Datei dann
 * gedehnt, die Griffe und Zielnoten folgen.
 *
 * Er aendert den Loop nicht selbst: er meldet die neue Fassung mit `bearbeitet`, das
 * Loop-Panel fuehrt sie ueber Undo aus und gibt sie mit `setLoop` zurueck.
 */
#pragma once

#include "loop/Editing.hpp"  // ClipOrt
#include "loop/Loop.hpp"
#include "loop/PYin.hpp"        // Tonhoehenverlauf
#include "loop/ToneJob.hpp"  // Dekodierer

#include <QPointer>
#include <QRectF>
#include <QString>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

class IAudioEngine;
class QPainter;
class QTimer;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QScrollBar;
class QSpinBox;

namespace lumi::loop
{

class RecordingWindow;
class GridRow;

/// Was von einer Tondatei zu zeigen ist: ihre Spitzen und was sie ist.
struct WaveImage
{
    /// Je `kSpitzenFrames` Abtastwerte der Betrag der groessten Spitze (beide Seiten), 0 … 1.
    std::vector<float> peaks;
    double seconds = 0.0;  ///< die Laenge der Datei; 0 = nicht zu lesen
    int rate = 0;           ///< ihre Abtastrate (aus dem Kopf einer WAV); 0 = unbekannt
    int channels = 0;        ///< ihre Kanaele (aus dem Kopf einer WAV); 0 = unbekannt

    /// So viele Abtastwerte bei `kBildRate` fasst eine Spitze.
    static constexpr int kPeakFrames = 256;
    /// In dieser Rate wird zum Zeigen dekodiert.
    static constexpr int kImageRate = 22050;
};

/// Das Bild einer Datei rechnen: dekodiert ueber `dekodierer` (bis `maxSekunden`), Rate und
/// Kanaele aus dem Kopf, wenn es eine WAV ist. Leer (sekunden 0) = nicht zu lesen.
[[nodiscard]] WaveImage waveImageOf(const QString& file, const Decoder& decoder, double maxSeconds = 3600.0);
/// Die groesste Spitze zwischen den Sekunden `von` und `bis` der Datei; 0 ausserhalb.
[[nodiscard]] float wavePeak(const WaveImage& image, double from, double to);

/// Die Flaeche: Taktlineal, Spuren Expression und Pitch, Welle, Spur Autotune. Sie rollt
/// selbst waagrecht (`setRoll`); ihr Muster haelt sie bis zum Loslassen, dann meldet sie es
/// einmal.
///
/// Welle: der Ausschnitt farbig, der Rest der Datei grau, ausserhalb des Musters
/// schraffiert. An seinen Kanten zieht man den Ausschnitt (der Ton bleibt, wo er ist); in
/// ihm verschiebt man die ganze Welle — sie rastet in Schritten, mit Shift in Bruchteilen.
/// Spuren wie im Instrument-Editor: ein Klick setzt einen Punkt auf den Schritt (mit Alt
/// frei) und zieht ihn weiter, ein Punkt laesst sich ziehen, ein Doppelklick nimmt ihn weg;
/// im Menue *Delete point* und *Clear lane*. Pitch (Stufe 15f) zeigt ±`kPitchBereich`
/// Halbtoene und rastet auf ganze Halbtoene, mit Shift auf Hundertstel. Ein Klick ins Lineal
/// waehlt die Stelle, an der *Play pattern* beginnt.
///
/// Spur Autotune (Stufe 15i): ein Klick waehlt eine Zielnote; ziehen verschiebt sie in der Zeit
/// und in Halbtoenen (mit Shift in Cent), an ihren Kanten kuerzt oder verlaengert man sie;
/// Ziehen auf freier Flaeche legt eine neue an (Ton unter der Maus, Strength und Speed der
/// Vorgabe); Ctrl+Klick teilt sie, ein Doppelklick oder Entf nimmt sie weg; im Menue *Split
/// here*, *Join with next*, *Delete note*, *Clear notes*.
class WaveCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit WaveCanvas(QWidget* parent = nullptr);

    void setPattern(const Pattern& pattern, const Loop& loop);
    [[nodiscard]] const Pattern& pattern() const { return m_pattern; }
    void setImage(WaveImage image);
    [[nodiscard]] const WaveImage& image() const { return m_image; }
    /// Der gemessene Tonhoehenverlauf der Datei (Stufe 15i); leer = (noch) keiner.
    void setContour(PitchContour contour);
    [[nodiscard]] const PitchContour& contour() const { return m_contour; }
    /// Die gewaehlte Zielnote (Platz in `autotune.abschnitte`); −1 = keine.
    [[nodiscard]] int selectedNote() const { return m_note; }
    void selectNote(int note);
    /// Die Abspielmarke im Muster (Schritt mit Bruchteil); unter null = keine.
    void setMarker(double step);
    [[nodiscard]] double marker() const { return m_marker; }

    // --- Lage und Masse (auch fuer Tests) ----------------------------------------
    [[nodiscard]] double stepWidth() const { return m_stepWidth; }
    void setStepWidth(double pixel);
    /// Das ganze Muster in der Breite.
    void fitTo();
    /// Der erste sichtbare Schritt.
    [[nodiscard]] double roll() const { return m_roll; }
    void setRoll(double step);
    [[nodiscard]] double steps() const;
    [[nodiscard]] double xFromStep(double step) const;
    [[nodiscard]] double stepOfX(double x) const;
    /// Wo die Sekunde `sekunde` der Datei im Muster liegt, in Schritten.
    [[nodiscard]] double stepOfFile(double seconds) const;
    /// Das Ende des Ausschnitts in Sekunden der Datei (bei `ende` 0 ihr Ende).
    [[nodiscard]] double excerptEnd() const;

    static constexpr int kRulerHeight = 18;
    static constexpr int kLaneHeight = 40;
    static constexpr int kAutotuneHeight = 120;
    /// Die Spur Autotune zeigt mindestens so viele Halbtoene (von Claude gesetzt, 15i).
    static constexpr int kAutotuneToneMin = 12;
    static constexpr int kHandleReach = 5;  ///< so weit neben einer Kante greift man sie
    /// Die Spur Pitch zeigt so viele Halbtoene nach oben und unten (von Claude gesetzt, 15f);
    /// was weiter reicht, steht gekappt am Rand.
    static constexpr double kPitchRange = 12.0;
    [[nodiscard]] int laneTop(ControlLane lane = ControlLane::Expression) const
    {
        return kRulerHeight + (lane == ControlLane::Pitch ? kLaneHeight : 0);
    }
    [[nodiscard]] int waveTop() const { return kRulerHeight + 2 * kLaneHeight; }
    [[nodiscard]] int waveBottom() const { return height() - kAutotuneHeight; }
    /// Die Spur unter `y`: Expression oder Pitch; liegt `y` in keiner, ist `*getroffen` false.
    [[nodiscard]] ControlLane laneAt(int y, bool* hit = nullptr) const;

    /// Der Wert der Spur unter `y` (Pitch auf ganze Halbtoene, mit `fein` auf Hundertstel); der
    /// Punkt unter dem Ort (−1 = keiner).
    [[nodiscard]] double laneValueOfY(int y, ControlLane lane = ControlLane::Expression, bool fine = false) const;
    [[nodiscard]] int lanePointAt(QPoint place, ControlLane lane = ControlLane::Expression) const;

    // --- Spur Autotune (Stufe 15i) -------------------------------------------------
    [[nodiscard]] int autotuneTop() const { return waveBottom(); }
    /// Der tiefste und hoechste gezeigte Ton (MIDI): aus Messung und Zielnoten, mindestens
    /// `kAutotuneTonMin` Halbtoene.
    [[nodiscard]] int lowestTone() const { return m_lowestTone; }
    [[nodiscard]] int highestTone() const { return m_highestTone; }
    [[nodiscard]] double yOfMidi(double midi) const;
    [[nodiscard]] double midiOfY(double y) const;
    [[nodiscard]] double xOfFile(double seconds) const { return xFromStep(stepOfFile(seconds)); }
    [[nodiscard]] double fileOfX(double x) const;
    /// Die Zielnote unter dem Ort (−1 = keine).
    [[nodiscard]] int noteAt(QPoint place) const;
    /// Findet der Verlauf im Ausschnitt (oder zwischen `von` und `bis`, Sekunden der Datei)
    /// mindestens einen gesungenen Rahmen? Ohne Verlauf false.
    [[nodiscard]] bool sungInExcerpt() const;
    [[nodiscard]] bool sungBetween(double from, double to) const;

Q_SIGNALS:
    /// Ein Zug ist fertig: das neue Muster und ein Wort fuer Undo.
    void changed(const lumi::loop::Pattern& fresh, const QString& was);
    /// Ein Klick ins Lineal: dort beginnt *Play pattern*.
    void playheadSelected(int step);
    /// Die Breite eines Schritts hat sich geaendert (Ctrl+Rad, Fit) — der Rollbalken folgt.
    void scaleChanged();
    /// Eine andere Zielnote ist gewaehlt (−1 = keine) — Strength und Speed zeigen sie.
    void noteSelected(int note);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    enum class Drag
    {
        None,
        Start,  ///< die linke Kante des Ausschnitts
        End,    ///< die rechte Kante
        Placement,    ///< die ganze Welle
        Point,   ///< ein Punkt einer Spur (`m_spur`)
        Note,        ///< eine Zielnote, in Zeit und Ton
        NoteStart,  ///< ihre linke Kante
        NoteEnd,    ///< ihre rechte Kante
        NewNote,    ///< eine neue, aufgezogen auf freier Flaeche
    };
    /// Was in der Spur Autotune unter dem Ort zu greifen ist.
    [[nodiscard]] Drag noteHandleAt(QPoint place, int* note) const;
    void dragNote(QPoint place, bool fine);
    void computeToneRange();
    void drawAutotune(QPainter& p, const QRectF& lane);
    void noteMenu(QContextMenuEvent* event);
    /// Wert und Lage einer Spur: unten, oben, der Wert ohne Punkte.
    [[nodiscard]] static double laneBottom(ControlLane lane);
    [[nodiscard]] static double laneUpperLimit(ControlLane lane);
    [[nodiscard]] double yOfValue(ControlLane lane, double value) const;
    /// Was unter dem Ort in der Welle zu greifen ist.
    [[nodiscard]] Drag handleAt(QPoint place) const;
    void showCursor(QPoint place);
    void dragWave(QPoint place, bool free);
    void dragLanePoint(QPoint place, bool free, bool fine);
    [[nodiscard]] double stepMs() const { return m_stepMs; }
    /// So viele Sekunden der Datei liegen in einem Schritt — mit *Follow tempo* mal den Faktor (15j).
    [[nodiscard]] double filePerStep() const { return m_stepMs / 1000.0 * m_tempo; }
    void notify(const QString& was);

    Pattern m_pattern;
    Pattern m_before;  ///< vor dem Zug — gemeldet wird nur, was sich geaendert hat
    double m_stepMs = 125.0;  ///< ein Schritt beim Tempo des Loops
    double m_tempo = 1.0;        ///< Stufe 15j: `waveTempoFaktor` des Musters
    int m_stepsPerBar = 16;
    WaveImage m_image;
    double m_marker = -1.0;
    double m_stepWidth = 12.0;
    double m_roll = 0.0;
    Drag m_drag = Drag::None;
    int m_point = -1;          ///< beim Ziehen eines Punkts: sein Platz in der Spur
    ControlLane m_lane = ControlLane::Expression;  ///< die Spur dieses Punkts
    double m_dragStep = 0.0;  ///< wo der Zug begann, in Schritten
    // Stufe 15i
    PitchContour m_contour;
    int m_note = -1;            ///< die gewaehlte Zielnote
    int m_lowestTone = 48;
    int m_highestTone = 72;
    double m_dragSecond = 0.0;  ///< wo ein Zug in der Spur Autotune begann, in Sekunden der Datei
    double m_dragMidi = 0.0;     ///< und auf welchem Ton
};

class WaveEditor : public QWidget
{
    Q_OBJECT

public:
    explicit WaveEditor(QWidget* parent = nullptr);
    ~WaveEditor() override;

    /// Diese Basis des Loops zeigen. false = es gibt sie nicht (oder sie ist kein
    /// Wave-Muster) — der Editor bleibt, wie er war.
    bool showState(const Loop& loop, const QString& pattern);
    /// Eine andere Fassung desselben Loops (nach einer Aenderung, nach Undo). Heisst die
    /// Basis jetzt anders, folgt der Editor ihr; gibt es sie nicht mehr, schliesst er sich.
    void setLoop(const Loop& loop);
    [[nodiscard]] const QString& pattern() const { return m_pattern; }
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] WaveCanvas* area() const { return m_canvas; }
    [[nodiscard]] GridRow* gridRow() const { return m_gridRow; }

    /// Womit die Datei zum Zeigen dekodiert wird (das Loop-Panel reicht den der Engine).
    /// Ohne ihn zeigt die Flaeche keine Welle.
    void setDecoder(Decoder decoder);
    /// Wer die Engine nennt, ueber die das Fenster *Record sample* spielt (Stufe 15e).
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// *Edit sample...*: das eigene Sample im Fenster *Record sample* oeffnen (wie im
    /// Instrument-Creator). Speichert es, gilt danach die neue Fassung — unter neuem Namen
    /// (*Save as...*) nennt das Muster diesen; was vorn weggeschnitten wurde, rueckt den
    /// Ausschnitt mit, der Ton bleibt, wo er ist. false = kein eigenes Sample, nicht zu lesen
    /// oder laenger als das Fenster fasst. `zeigen` false fuellt es nur (fuer Tests).
    bool openSampleEdit(bool showWindow = true);
    [[nodiscard]] RecordingWindow* recordingWindow() const;
    /// Ein Satz in der Zeile Datei: warum Play pattern gerade still ist. Leer = keiner.
    void setHint(const QString& text);

    /// Spielt gerade dieses Muster allein — und wo steht es (Schritt im Muster)?
    void setPlaying(bool isPlaying, double step);
    /// Die Marke allein, ohne den Knopf Play pattern; −1 = keine.
    void showMarker(double step);
    /// Die Spitze der Summe, solange etwas spielt; unter null = keine Anzeige.
    void setPeak(double peak);
    /// Welcher Clip im Loop markiert ist (E1 a); leer = keiner.
    void setMarkedClip(std::optional<ClipPlace> place);
    [[nodiscard]] std::optional<ClipPlace> referenceClip() const;
    /// Der Knopf FX: der Schalter des Bezugsclips. false = kein Bezugsclip, oder er stand schon so.
    bool setEffectsOn(bool an);

    // --- was die Bedienelemente ausloesen (auch fuer Tests) ------------------------
    void setBars(int bars);
    /// Eine Nennung als Datei setzen (`user:`, `lib:` oder ein Pfad).
    void setFile(const QString& soundRef);
    /// Was Browse... nach der Rueckfrage S2 a tut: zu den eigenen Samples kopieren und
    /// `user:<name>` setzen, oder den Pfad. false = nicht zu kopieren; das Muster bleibt.
    bool takeFile(const QString& filePath, bool copy);
    void setGain(double db);
    void setFadeIn(double ms);
    void setFadeOut(double ms);
    void setReferenceBpm(double bpm);
    /// *Set to loop tempo*.
    void setReferenceToLoop();
    /// *Follow tempo* (Stufe 15j): auf das Tempo des Loops gedehnt, die Tonhoehe bleibt.
    void setFollowsTempo(bool an);
    void setPitchKind(PitchKind art);

    // --- Spur Autotune (Stufe 15i) ---------------------------------------------------
    /// Key und Scale fuer *Detect notes*.
    void setMusicalKey(int rootNote, Scale scale);
    /// Strength (0 … 1) und Speed (ms): der gewaehlten Zielnote, ohne Wahl die Vorgabe am Muster.
    void setStrength(double strength);
    void setSpeed(double ms);
    /// *Detect notes*: im Ausschnitt — mit *Selected section only* und einer gewaehlten Note nur in
    /// ihrer Zeit — die Zielnoten neu. false = noch nichts gemessen oder nichts gefunden.
    bool detectNotes();
    void setSelectedOnly(bool an);
    /// Ist der Verlauf gemessen? Und bis er es ist warten (Tests).
    [[nodiscard]] bool pitchReady() const;
    void waitForPitch();
    /// Hat *Detect notes* eine Stimme gefunden, waehrend *General* gilt? Dann steht *Use Voice* da.
    [[nodiscard]] bool voiceSuggested() const;
    [[nodiscard]] QString autotuneHint() const;

    /// Wie die Datei in der Zeile steht: Titel, Laenge, Rate, Kanaele (fuer Tests).
    [[nodiscard]] QString fileText() const;
    [[nodiscard]] QString fileInfoText() const;
    /// Der Hinweis hinter Follow tempo: „plays 1.25× as fast when on“.
    [[nodiscard]] QString tempoHint() const;

    /// Groesse und Lage merken (wie die anderen Editoren); in der Test-Exe aus.
    static void setGeometryRemembered(bool an);

Q_SIGNALS:
    /// Eine Aenderung ist fertig: die neue Fassung des Loops und ein Wort fuer Undo.
    void edited(const lumi::loop::Loop& fresh, const QString& was);
    /// „Play pattern" / „Stop".
    void playRequested(bool play);
    /// Ein Klick ins Lineal: spielt das Muster allein, springt es dorthin.
    void playheadSelected(int step);
    /// *Edit sample...* hat die Datei neu geschrieben: wer spielt, laedt den Klang neu.
    void soundsChanged();
    /// *Record...* (Stufe 15k-1): in dieses Muster aufnehmen, am laufenden Loop.
    void recordingRequested();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void setupUI();
    void showAll();
    void showFx();
    void loadImage();
    void fitScrollBars();
    [[nodiscard]] const Pattern* basis() const { return m_loop.findPattern(m_pattern); }
    /// Das Muster aendern und melden; false = es aenderte sich nichts.
    bool change(const QString& was, const std::function<void(Pattern&)>& modification);
    /// Was das Fenster *Record sample* gespeichert hat.
    void takeEdited(const QString& soundRef, double trimmedFrontMs);
    /// Stufe 15i: den Verlauf der Datei messen (im Hintergrund, gemerkt je Inhalt).
    void startPitch(const QString& file, const QString& status);
    void pollPitch();
    void showAutotune();

    struct Measurement;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = es wird nicht gemessen
    QTimer* m_measurementDoneTimer = nullptr;
    QString m_contourSource;  ///< fuer welche Datei (und welchen Stand) der Verlauf gilt
    bool m_voiceSuggestion = false;
    QComboBox* m_rootNote = nullptr;
    QComboBox* m_scale = nullptr;
    QPushButton* m_detect = nullptr;
    QSpinBox* m_strength = nullptr;
    QSpinBox* m_speed = nullptr;
    QCheckBox* m_selectedOnly = nullptr;
    QLabel* m_autotuneHint = nullptr;
    QPushButton* m_useVoice = nullptr;

    std::function<IAudioEngine*()> m_engineProvider;
    QPointer<RecordingWindow> m_recording;
    QString m_edited;  ///< das Sample, das *Edit sample...* geoeffnet hat
    QLabel* m_hint = nullptr;

    Loop m_loop;
    QString m_pattern;
    bool m_playing = false;
    bool m_shown = false;
    std::optional<ClipPlace> m_marked;
    Decoder m_decoder;
    QString m_imageSource;  ///< fuer welche Datei (und welchen Stand) das Bild gilt

    QLabel* m_basisName = nullptr;
    QLabel* m_users = nullptr;
    QSpinBox* m_bars = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_fx = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_file = nullptr;
    QLabel* m_fileInfo = nullptr;
    QPushButton* m_browse = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_sampleEdit = nullptr;
    QDoubleSpinBox* m_gain = nullptr;
    QSpinBox* m_fadeIn = nullptr;
    QSpinBox* m_fadeOut = nullptr;
    QDoubleSpinBox* m_reference = nullptr;
    QPushButton* m_referenceToLoop = nullptr;
    QCheckBox* m_follows = nullptr;
    QLabel* m_followsHint = nullptr;
    QComboBox* m_pitch = nullptr;
    GridRow* m_gridRow = nullptr;
    WaveCanvas* m_canvas = nullptr;
    QScrollBar* m_rollX = nullptr;
    QLabel* m_help = nullptr;
};

}  // namespace lumi::loop
