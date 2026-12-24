/**
 * @file InstrumentCreator.hpp
 * @brief Loop: der Instrument-Creator — die Bausteine eines gerechneten
 *        Instruments als Regler, als eigenes Fenster
 *        (docs/audio/Loop_Konzept.md §4f, Stufe 10b; Skizze gebilligt,
 *        Patrik S110; Entscheide I2 b und I3 a)
 *
 * **Kopf:** Name, die Vorlage, Reset, Save, Save as..., Level des ganzen
 * Instruments, Peak; darunter Type, Genres, Description und die Zeile
 * **Tuning** (`SaitenZeile`, Stufe 23e) — die Saiten des Instruments.
 * **Links (Stufe 10c; Skizze gebilligt, Patrik S111):** die Liste der
 * Schichten — Haken (an oder stumm), Name, Schwingung, Lautstaerke und
 * Versatz; darunter Add layer, Add layer from instrument..., Duplicate,
 * Remove, hinauf und hinunter.
 * **Mitte (seit Stufe 16c; Skizze gebilligt, Patrik S118, Entscheid S1 a):**
 * die gewaehlte Schicht — ihr Name, darunter die Zeile **Signal path**
 * (`SignalWeg`): fest Source, dann die Bausteine der Reihe (Filter, Drive,
 * Envelope), der Knopf + Add, fest Level. Unter der Zeile stehen die Regler
 * des gewaehlten Kastens und, bei einem Baustein, ← Move, Move →, Remove.
 * Source zeigt Transpose, Start offset, Oscillator (Waveform, Voices, Detune,
 * Pitch sweep — bei Sine die Obertoene, bei Plucked string Damping) und
 * Vibrato; Level den Regler Level. Ziehen ordnet die Bausteine um.
 * **Plucked string (Stufe 23e; Skizze gebilligt, Patrik S132):** unter
 * Waveform die Auswahl Model (Classic, Extended KS, Waveguide). Bei Classic
 * steht Damping wie bisher; sonst die Gruppen **String** (zuerst das
 * Saitenbild mit den ziehbaren Marken pluck, neck, bridge; dann Pluck position,
 * Pluck, Ring time, High damping, Stiffness, String variation) und **Body**
 * (Body, Body amount); bei Waveguide dazu **Pickups** (Pickup select, je
 * Tonabnehmer Type und Position, Cable mit der Resonanz daneben). Der Kasten
 * Source nennt das Verfahren.
 * **Rechts:** das Bild einer Schwingung und die Huellkurve einer Note — die
 * Summe aller Schichten als Linie, die gewaehlte gestrichelt — und eine
 * kleine Klaviatur zum Anspielen; „Selected layer only" laesst die gewaehlte
 * allein hoeren.
 * **Eine Schicht der Art Sample (Stufe 11a; Skizze gebilligt, Patrik S115):**
 * unter Waveform stehen File mit **File...**, Root note, Fine tune, Sample
 * start und der Sustain loop mit Loop from und Loop to; Voices, Detune und
 * Vibrato fehlen. Rechts zeigt das obere Bild die Aufnahme, mit einer roten
 * Marke fuer Sample start und einem blauen Bereich fuer den Sustain loop —
 * beide lassen sich im Bild ziehen.
 *
 * **Eine Schicht der Art Shape (Stufe 19e; Skizze gebilligt, Patrik S120):**
 * unter Waveform stehen Shape mit **Browse...**, Contour (eine Kontur der
 * Datei oder „All, one path"), Harmonics, Harmonics envelope, Angle, Start und
 * die Haken Stereo XY und Reverse; darunter wie sonst Voices, Detune, Pitch
 * sweep. Rechts steht unter One cycle das Bild „Shape, as it plays".
 *
 * Der Creator arbeitet an einer Kopie. Erst **Save** schreibt die Datei
 * `.lvinst` — ein mitgeliefertes Instrument laesst sich nur unter neuem Namen
 * speichern (Save as...). Zum Anspielen schreibt er die Kopie in eine
 * Vorhoer-Datei und nennt sie dem, der spielt.
 */
#pragma once

#include "loop/Fundamental.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"  // Muster: was die Tasten spielen (Stufe 24d)
#include "loop/Sample.hpp"
#include "shape/Contour.hpp"
#include "shape/ToneShape.hpp"

#include <QPoint>
#include <QPolygonF>
#include <QString>
#include <QWidget>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class IAudioEngine;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QHideEvent;
class QPushButton;
class QScrollArea;
class QSlider;
class QTimer;
class QToolButton;

namespace lumi::loop
{

class RecordingWindow;
class ShapeWindow;
class CoreView;
class StringImage;
class StringRow;
class SignalPath;
class StrumRow;

/// Eine Kurve als Bild: Werte von -1 bis 1 (oder 0 bis 1), ueber die Breite
/// verteilt; auf Wunsch ein senkrechter Strich an einer Stelle.
class CurveImage : public QWidget
{
    Q_OBJECT

public:
    explicit CurveImage(QWidget* parent = nullptr);
    /// `nurOben`: die Werte sind Betraege (0 bis 1), die Nulllinie liegt unten.
    /// `marke`: 0 bis 1 = ein Strich an dieser Stelle der Breite; unter null = keiner.
    void setValues(std::vector<float> values, bool topOnly, double marker = -1.0, const QString& markerText = {});
    [[nodiscard]] const std::vector<float>& values() const { return m_values; }
    /// Eine zweite Kurve, gestrichelt unter der ersten; leer = keine.
    void setSecond(std::vector<float> values);
    [[nodiscard]] const std::vector<float>& second() const { return m_second; }
    [[nodiscard]] QSize sizeHint() const override { return {260, 96}; }

    /// Die Werte als Flaeche zeichnen, gespiegelt um die Nulllinie — so sieht
    /// eine Aufnahme aus (die Werte sind dann Betraege, 0 bis 1).
    void setMirrored(bool an);
    [[nodiscard]] bool mirrored() const { return m_mirrored; }

    // --- Griffe zum Ziehen (Stufe 11a: das Bild einer Aufnahme) ---------------
    /// Welcher Griff: der Anfang (rot), der Bereich von und bis (blau).
    enum Handle : int
    {
        NoHandle = -1,
        HandleStart = 0,
        HandleFrom,
        HandleTo,
    };
    /// Die Griffe als Stellen der Breite, 0 bis 1; unter null = diesen gibt es
    /// nicht. Der Bereich zwischen `von` und `bis` ist hinterlegt.
    void setHandles(double start, double from, double to);
    [[nodiscard]] double grip(Handle which) const;
    /// Die Stelle (0 bis 1) unter einem x, und das x einer Stelle.
    [[nodiscard]] double positionAt(int x) const;
    [[nodiscard]] int xOf(double position) const;
    /// Der Griff unter einem x; `KeinGriff` = keiner in Reichweite.
    [[nodiscard]] Handle handleAt(int x) const;
    /// So weit neben einem Griff greift die Maus ihn noch.
    static constexpr int kHandleReach = 6;
    /// Der Bereich als Zuschnitt (Fenster „Record sample", Stufe 11b): nicht
    /// das Innere ist hinterlegt, sondern was ausserhalb liegt ist grau, und
    /// die beiden Griffe sind rot.
    void setOutsideGray(bool an);
    [[nodiscard]] bool outsideGray() const { return m_outsideGray; }
    /// Eine blaue Linie an einer Stelle (0 bis 1) — wo gerade gespielt wird;
    /// unter null = keine. Sie laesst sich nicht greifen.
    void setPositionCursor(double position);
    [[nodiscard]] double pointer() const { return m_cursor; }

Q_SIGNALS:
    /// Ein Griff wird gezogen: er soll an diese Stelle (0 bis 1).
    void handleDragged(int which, double position);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] QPolygonF line(const std::vector<float>& values) const;

    std::vector<float> m_values;
    std::vector<float> m_second;
    bool m_topOnly = false;
    double m_marker = -1.0;
    QString m_markerText;
    bool m_mirrored = false;
    bool m_outsideGray = false;
    double m_cursor = -1.0;
    double m_handles[3] = {-1.0, -1.0, -1.0};
    Handle m_dragged = NoHandle;
};

/// „Shape, as it plays" (Stufe 19e; Skizze gebilligt, Patrik S120): die
/// Zeichnung gestrichelt, darueber die Form mit der eingestellten Zahl von
/// Harmonischen, und ein Pfeil fuer Angle — die Richtung, aus der der Ton von
/// der Form abgenommen wird.
class ShapeImage : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeImage(QWidget* parent = nullptr);
    /// `form` = nullptr: nichts zu zeigen (keine Form genannt oder nicht gefunden).
    void setForm(const std::shared_ptr<const shape::ToneShape>& form, double harmonics, double angleDegrees);
    /// Die Zeichnung und die Form, wie sie spielt — als geschlossene Zuege in
    /// den Koordinaten der Form (−1 … 1, y nach oben); leer = nichts zu zeigen.
    [[nodiscard]] const QPolygonF& drawing() const { return m_drawing; }
    [[nodiscard]] const QPolygonF& outline() const { return m_outline; }
    [[nodiscard]] double angleDegrees() const { return m_angleDegrees; }
    [[nodiscard]] QSize sizeHint() const override { return {260, 150}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QPolygonF m_drawing;
    QPolygonF m_outline;
    double m_angleDegrees = 0.0;
};

/// Zwei Oktaven Tasten, C3 bis C5: ein Klick verlangt den Ton.
class KeyStrip : public QWidget
{
    Q_OBJECT

public:
    explicit KeyStrip(QWidget* parent = nullptr);
    static constexpr int kLow = 48;  ///< C3
    static constexpr int kHigh = 72;  ///< C5
    /// Die Tonhoehe unter dem Punkt; -1 = keine.
    [[nodiscard]] int pitchAt(QPoint place) const;
    /// Ein Punkt auf der Taste dieser Tonhoehe (fuer Tests).
    [[nodiscard]] QPoint placeOf(int height) const;
    [[nodiscard]] QSize sizeHint() const override { return {260, 48}; }
    /// Eine Taste hervorheben — die Tonhoehe, die „Repeat note" gerade spielt
    /// (Wunsch Patrik S116); -1 = keine.
    void setSelected(int height);
    [[nodiscard]] int selected() const { return m_selected; }
    /// Seit 34m-9 (NT1 a, Skizze S273): die Tasten, die das Instrument spielt (`kernSpielbareTasten`; leer = alle). Die
    /// uebrigen sind schraffiert und geben beim Klick keinen Ton; eine Taste mit Naturton traegt seine Nummer.
    void setPlayable(std::vector<core_models::PlayableKey> keys);
    [[nodiscard]] bool isPlaying(int height) const;
    /// Der Tooltip ueber dieser Taste (leer bei einer spielbaren; fuer Tests).
    [[nodiscard]] QString hintOf(int height) const;

Q_SIGNALS:
    void key(int height);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] QRect keyRect(int height) const;
    [[nodiscard]] int naturalToneOf(int height) const;
    int m_pressed = -1;
    int m_selected = -1;
    std::vector<core_models::PlayableKey> m_playable;
};

class InstrumentCreator : public QWidget
{
    Q_OBJECT

public:
    explicit InstrumentCreator(QWidget* parent = nullptr);
    /// Bricht nicht ab, wartet: eine laufende Messung des Pegels endet erst mit ihrem Instrument (CR1 a).
    ~InstrumentCreator() override;

    /// Dieses Instrument zeigen — eine Kopie. Sein `name` sagt, woher es
    /// kommt: ein mitgeliefertes (Name) oder eine eigene Datei (Pfad).
    void openInstrument(const Instrument& instrument);
    /// Die Kopie, wie die Regler sie gerade stellen.
    [[nodiscard]] const Instrument& instrument() const { return m_instrument; }
    /// Weicht die Kopie von dem ab, was geoeffnet oder zuletzt gespeichert wurde?
    [[nodiscard]] bool changed() const;
    /// Die eigene Datei, in die Save schreibt; leer = es gibt keine (ein
    /// mitgeliefertes Instrument: nur Save as...).
    [[nodiscard]] const QString& file() const { return m_file; }

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    /// Die Kopie aendern; Bilder, Regler und Titel ziehen nach.
    void change(const std::function<void(Instrument&)>& tu);

    // --- die Schichten (Stufe 10c) --------------------------------------------
    /// Der Platz der gewaehlten Schicht; ihre Regler stehen in der Mitte.
    [[nodiscard]] int selected() const { return m_selected; }
    [[nodiscard]] const Layer& layer() const { return m_instrument.layers[static_cast<std::size_t>(m_selected)]; }
    void select(int slot);
    /// Die gewaehlte Schicht aendern.
    void changeLayer(const std::function<void(Layer&)>& tu);
    /// Eine neue Schicht mit Grundeinstellung, sie ist danach gewaehlt.
    /// false = das Instrument traegt schon `kSchichtenMax`.
    bool newLayer();
    /// Die Schichten eines anderen Instruments dazunehmen — kopiert, nicht
    /// verbunden; eine ohne Namen heisst wie das Instrument. So viele kamen
    /// dazu (was ueber `kSchichtenMax` geht, bleibt weg); die erste davon ist
    /// danach gewaehlt.
    int layersFrom(const Instrument& source);
    /// Die gewaehlte Schicht noch einmal, gleich dahinter. false = kein Platz.
    bool duplicate();
    /// Die gewaehlte Schicht entfernen. false = es ist die einzige.
    bool remove();
    /// Die gewaehlte Schicht einen Platz hinauf (-1) oder hinunter (+1).
    bool slide(int direction);
    /// Anspielen nur mit der gewaehlten Schicht — auch wenn sie stumm ist.
    void setSelectedOnly(bool an);
    [[nodiscard]] bool selectedOnly() const { return m_selectedOnly; }
    /// Wie eine Schicht in der Liste heisst: „2 Shimmer" oder „Layer 2".
    [[nodiscard]] static QString layerTitle(const Layer& layer, int slot);
    /// Zurueck auf das, was geoeffnet oder zuletzt gespeichert wurde.
    void reset();
    /// In die eigene Datei schreiben — ein eigenes Instrument an seinen Platz
    /// im Benutzerordner, eine Datei an freiem Ort dorthin. false = es gibt
    /// keine (ein mitgeliefertes: `speichereAlsEigenes`), oder das Schreiben
    /// gelang nicht.
    bool save();

    // --- Match level (Stufe 27f, Entscheid Patrik LL14 a) -------------------
    /// Die Standardprobe jetzt messen und die Anzeige stellen — gemerkt, im
    /// Vordergrund (vor Match und Save, die den Wert brauchen). Nach einer
    /// Aenderung geschieht es von selbst, kurz verzoegert, auf einem Thread.
    void measureDistance();
    /// Was der Takt nach einer Aenderung tut (CR1 a, wie IP1 a im Fenster
    /// *Instruments*): Gemerktes sofort zeigen, sonst auf einem Thread messen
    /// und solange *Measuring loudness...* zeigen. Laeuft schon eine Messung,
    /// misst der Creator danach das Instrument, wie es dann ist.
    void startMeasurement();
    /// Ob gerade auf dem Thread gemessen wird.
    [[nodiscard]] bool isStillMeasuring() const { return m_measurement != nullptr; }
    /// Warten, bis keine Messung mehr laeuft, und das Ergebnis zeigen (fuer Tests).
    void waitForDistance();
    /// Der zuletzt gemessene Abstand zum Bezug in dB (positiv = lauter); leer =
    /// nicht zu messen (Drums, Sample ohne Aufnahme, still).
    [[nodiscard]] std::optional<double> distance() const { return m_distance; }
    /// „Match": Level so, dass die Standardprobe auf dem Bezug liegt — ein Schritt.
    /// false = nicht zu messen, oder es liegt schon dort.
    bool match();
    /// Vor Save und Save as...: weicht es mehr als `kBezugToleranzDb` ab, fragen —
    /// *Match and save*, *Save as it is* oder abbrechen. false = abgebrochen.
    bool askForLevel();
    /// Als neue Datei an freiem Ort schreiben; sie ist danach die Datei des
    /// Creators. Seit S117 fuehrt kein Knopf mehr hierher (Save as... fragt
    /// nach dem Namen); `speichere` schreibt so eine geladene Datei an ihren Ort.
    bool saveAs(const QString& filePath);
    /// Der Satz im Dialog „Save instrument": wohin die Kopie kommt und was
    /// bleibt, wie es ist — je nachdem, ob das Instrument neu, mitgeliefert
    /// oder schon eine eigene Datei ist.
    [[nodiscard]] QString copySentence() const;
    /// Unter diesem Titel als eigenes Instrument in den Benutzerordner
    /// schreiben (Stufe 14b, Entscheid P2 a): die Datei heisst
    /// `eigenerName(titel)`, das Instrument danach `user:<name>`; ein
    /// vorhandenes mit dem Namen wird ersetzt. false = aus dem Titel wird
    /// kein Name, oder das Schreiben gelang nicht.
    bool saveAsOwn(const QString& title);
    /// Der Titel, den Save fuer eine eigene Kopie vorschlaegt: der eigene —
    /// oder mit einer Zahl dahinter, wenn er noch der der Vorlage ist
    /// („House Piano 2", die erste, die es unter den eigenen nicht gibt).
    [[nodiscard]] QString suggestedTitle() const;
    /// Wie das Instrument nach dem Speichern heisst: `user:<name>` oder der
    /// Pfad seiner Datei; leer = noch nie gespeichert.
    [[nodiscard]] QString soundRef() const;
    /// Die Genres aus einem Text mit Kommas — ohne Leeres, ohne Doppelte.
    [[nodiscard]] static QStringList genresFrom(const QString& text);
    /// Einen Ton mit den Einstellungen anspielen, wie sie gerade stehen: die
    /// Kopie kommt in die Vorhoer-Datei, `vorhoerenVerlangt` nennt sie — mit den
    /// Noten nach *Play as* (Stufe 24d). false = die Datei liess sich nicht
    /// schreiben.
    bool audition(int height);

    // --- Spielweisen (Stufe 24d; Skizze gebilligt, Patrik S134, S-W8 a) ----------
    /// **Play as** unter der Klaviatur: wie ein Tastenklick spielt. Wird nicht
    /// gespeichert; nur bei einem Instrument mit Tuning zu sehen.
    enum class PlayAs : int
    {
        Normal = 0,
        Up = 1,       ///< *Up stroke*
        PalmMute = 2,
        Tapping = 3,
        Harmonic = 4,  ///< der angeklickte Ton als Flageolett
        Chord = 5,    ///< *Strum chord*: die leeren Saiten mit Strum des Instruments
        // Stufe 26g (S-L3 a Folge): die verbundenen — sie kommen auf dem angeklickten Ton an
        // (von Claude gesetzt: ein Ganzton darunter angeschlagen, nach einem Achtel weiter)
        HammerOn = 6,  ///< *Hammer-on*: ein Ganzton tiefer, dann per Legato der Ton
        Slide = 7,     ///< *Slide*: ein Ganzton tiefer, dann hinauf gleitend
        Bend = 8,      ///< *Bend*: ein Ganzton tiefer angeschlagen und zum Ton gebogen (full)
    };
    void setPlayAs(PlayAs as);
    [[nodiscard]] PlayAs playAs() const { return m_playAs; }
    /// Die Noten, die ein Klick auf `hoehe` spielt: jede an Schritt 0, mit Saite
    /// und Artikulationen; dazu Strum und Anschlaege wie im Muster. Laenge und
    /// Schritt setzt, wer spielt — ausser bei *Hammer-on* und *Slide*: zwei Noten an
    /// Schritt 0 und 2 (Laengen 2 und 4, ein Schritt ein Sechzehntel), die das Panel
    /// so spielt (`LoopPanel::spieleCreatorNoten`).
    [[nodiscard]] Pattern previewNotes(int height) const;
    /// Die Zeile Strum unter Tuning (fuer Tests).
    [[nodiscard]] StrumRow* strumRow() const { return m_strumRow; }
    /// Die Vorhoer-Datei (im Ordner fuer Zwischendateien).
    [[nodiscard]] static QString previewFile();

    // --- die Aufnahme einer Sample-Schicht (Stufe 11a) -------------------------
    /// Die Aufnahme der gewaehlten Schicht setzen: ein eigenes Sample
    /// (`user:<name>`) oder der Pfad einer Tondatei. Eine andere Aufnahme
    /// beginnt von vorn: Sample start 0, kein Sustain loop.
    void setSample(const QString& soundRef);
    /// Eine gewaehlte Tondatei nehmen (Entscheid S2 a): zu den eigenen Samples
    /// kopiert (`user:<name>`) oder am Ort gelassen (ihr Pfad). false = die
    /// Kopie gelang nicht.
    bool takeSampleFile(const QString& filePath, bool copy);
    /// So lang ist die Aufnahme der gewaehlten Schicht, in Millisekunden;
    /// 0 = keine genannt oder nicht zu laden.
    [[nodiscard]] double sampleLengthMs();
    /// Der Sustain loop der gewaehlten Schicht an oder aus; beim ersten
    /// Einschalten liegt er auf dem mittleren Teil der Aufnahme.
    void setLoop(bool an);

    // --- die Form einer Shape-Schicht (Stufe 19e) --------------------------------
    /// Die Form der gewaehlten Schicht setzen: eine mitgelieferte beim Namen,
    /// eine eigene (`user:<name>`) oder der Pfad einer `.lvcontour`. Eine
    /// andere Form hat andere Konturen: Contour steht danach auf „All, one path".
    void setShape(const QString& soundRef);
    /// Das Bild „Shape, as it plays" (fuer Tests).
    [[nodiscard]] ShapeImage* shapeImage() const { return m_shapeImage; }
    /// **Edit...** neben Shape (Stufe 20a): die Form der gewaehlten Schicht im
    /// Fenster Edit shape oeffnen. Nach Save oder Save as... spielt die Schicht
    /// das Ergebnis. false = keine Shape-Schicht, oder ihre Form ist nicht zu lesen.
    bool openShapeEditing(bool showWindow = true);
    /// **New shape...** im Menue hinter Browse...: das Fenster leer oeffnen;
    /// was dort mit Save as... gespeichert wird, spielt danach die gewaehlte
    /// Schicht. false = keine Shape-Schicht.
    bool openNewShape(bool showWindow = true);
    /// Das Fenster Edit shape; nullptr, solange es nie geoeffnet wurde.
    [[nodiscard]] ShapeWindow* shapeWindow() const { return m_shapeWindow; }
    /// Was der Creator nach dem letzten Speichern aus Edit shape sagt („2
    /// contours did not fit ..."); leer = nichts.
    [[nodiscard]] const QString& shapeMessage() const { return m_shapeMessage; }

    // --- die Farbe einer Schicht (Stufe 20d, F1 a) --------------------------------
    /// Die eigene Farbe der Schicht auf `platz` setzen (`#rrggbb`); leer =
    /// Automatic, die abgeleitete.
    void setLayerColor(int slot, const QString& color);

    // --- Detect und Reference tone (Stufe 11a, Schritt 3) ----------------------
    /// **Detect:** den Grundton der Aufnahme der gewaehlten Schicht messen, ab
    /// Sample start. Das Ergebnis steht danach unter Root note („Detected: A3
    /// +12 ct" oder „No clear pitch found") — uebernommen wird erst mit Apply.
    /// false = kein klarer Ton, oder keine Aufnahme geladen.
    bool measure();
    /// Was zuletzt fuer die gewaehlte Schicht und ihre Aufnahme gemessen wurde;
    /// `gefunden` ist false, wenn nichts gemessen oder nichts gefunden ist.
    [[nodiscard]] Fundamental measured() const;
    /// **Apply:** das Gemessene uebernehmen — Root note und Fine tune. false =
    /// es gibt nichts zu uebernehmen.
    bool applyMeasured();
    /// **Reference tone:** die Klaviatur spielt die gewaehlte Sample-Schicht
    /// allein und dazu einen Sinus derselben Note — zum Stimmen nach Gehoer.
    void setReferenceTone(bool an);
    [[nodiscard]] bool referenceTone() const { return m_referenceTone; }

    // --- Repeat note (Wunsch Patrik S116) ----------------------------------------
    /// **Repeat note:** an = der zuletzt angeklickte Ton (anfangs C4) spielt
    /// immer wieder, mit den Einstellungen, wie sie gerade stehen — so hoert
    /// man jede Aenderung beim naechsten Schlag. Ein Klick auf eine Taste
    /// wechselt die Tonhoehe; sie ist auf der Klaviatur hervorgehoben, solange
    /// es laeuft. Endet, wenn das Fenster zugeht.
    void setRepeat(bool an);
    [[nodiscard]] bool isRepeating() const;
    /// Die Tonhoehe, die wiederholt wird (auch die zuletzt angeklickte ohne Repeat).
    [[nodiscard]] int repeatPitch() const { return m_repeatPitch; }
    /// So lang ist ein Schlag im Tempo des Loops, in Millisekunden — der
    /// Editor nennt es.
    void setBeatMs(double ms);
    /// **every n beats** (Wunsch Patrik S116: „bei delay usw will man etwas
    /// mehr hoeren"): der Abstand zwischen zwei Toenen in Schlaegen — 1, 2, 4,
    /// 8 oder 16, vorbelegt 2. So lang darf der Ton auch klingen.
    void setRepeatBeats(int beats);
    [[nodiscard]] int repeatBeats() const { return m_repeatBeats; }
    /// Der Abstand in Millisekunden: die Schlaege im Tempo des Loops, mindestens 250 ms.
    [[nodiscard]] int repeatMs() const;

    // --- Signal path (Stufe 16c) -------------------------------------------------
    /// Was in der Zeile gewaehlt ist — seine Regler stehen darunter: Source,
    /// Level oder der Platz eines Bausteins in `schicht().reihe` (ab 0).
    static constexpr int kPositionSource = -1;
    static constexpr int kPositionLevel = -2;
    /// Eine Kern-Schicht (Stufe 34d, FU3 a): ihre Zeile heisst Core, Body, Level — Source ist dort *Core*, dies
    /// *Body* (der Koerper an der Schicht, FU1 a). Bausteine hat sie nicht: der Kern rechnet den ganzen Ton.
    static constexpr int kPositionBody = -3;
    [[nodiscard]] int position() const { return m_position; }
    /// Einen Kasten waehlen; was es nicht gibt, waehlt Source.
    void selectPosition(int position);
    /// **+ Add:** ein neuer Filter (Low-pass, Cutoff × 4) oder Drive (30 %)
    /// hinter dem gewaehlten Baustein — bei Source vorn, bei Level hinten; er
    /// ist danach gewaehlt. false = die Reihe traegt schon `kBausteineMax`.
    bool insertFilter();
    bool insertDrive();
    /// **← Move / Move →:** den gewaehlten Baustein einen Platz nach vorn (-1)
    /// oder hinten (+1). false = kein Baustein gewaehlt, oder er steht am Rand.
    bool shiftEffectBlock(int direction);
    /// Ziehen: den Baustein vom Platz `von` an den Platz `nach` der Reihe; er
    /// ist danach gewaehlt. false = einen der Plaetze gibt es nicht.
    bool moveEffectBlock(int from, int to);
    /// **Remove:** den gewaehlten Baustein entfernen. false = keiner gewaehlt —
    /// oder es ist die Envelope: sie bleibt, jede Schicht hat genau eine.
    bool removeEffectBlock();
    /// Die Zeile selbst (fuer Tests).
    [[nodiscard]] SignalPath* signalPath() const { return m_path; }
    /// Die Ansicht einer Kern-Schicht unter der Zeile (Kasten Core oder Body; FU3 a, seit 31g zum Bearbeiten).
    [[nodiscard]] CoreView* coreView() const { return m_coreView; }
    /// *Retune* (31g, IK2-11 a, IK2-13 a): die gestimmten Werte der gewaehlten Kern-Schicht und ihren Bezug neu rechnen,
    /// auf einem eigenen Faden; das Ergebnis kommt in die Schicht, wenn ihre Werte noch dieselben sind. false = es
    /// laeuft schon, oder die Schicht rechnet kein Kern.
    bool retune();
    [[nodiscard]] bool isTuning() const { return m_tuning != nullptr; }
    /// *Cancel*: das Signal setzen; am naechsten Schritt endet der Faden, und die Werte bleiben, wie sie sind.
    void cancelTuning();
    /// Fuer Tests: warten, bis *Retune* fertig ist, und das Ergebnis uebernehmen.
    void waitForTuning();

    // --- Play at (31g, §6a 7) -----------------------------------------------------
    /// Mit welcher Anschlagstufe ein Tastenklick spielt, −40 (pp) … 0 dB (ff); nur mit einer Kern-Schicht zu sehen und
    /// nicht gespeichert.
    void setPlayVelocityLevel(int velocityLevel);
    [[nodiscard]] int playVelocityLevel() const { return m_playVelocityLevel; }

    // --- Tuning (Stufe 23e) --------------------------------------------------------
    /// Die Zeile Tuning unter Type / Genres / Description: die Saiten des
    /// Instruments (`Instrument::saiten`).
    [[nodiscard]] StringRow* stringRow() const { return m_stringRow; }
    /// Das Saitenbild der Gruppe String (fuer Tests).
    [[nodiscard]] StringImage* stringImage() const { return m_stringImage; }

    // --- Gruppen ein- und ausklappen (Wunsch Patrik S116) -----------------------
    /// Die Gruppen Oscillator und Vibrato (unter Source) lassen sich an
    /// ihrer Ueberschrift ein- und ausklappen; das Programm merkt die Stellung
    /// (`loop/creatorFolded/<schluessel>`), sie gilt fuer jede Schicht und jedes
    /// Instrument. `schluessel`: `oscillator`, `string`, `body`, `pickups` (Stufe 23e), `vibrato` — Envelope und Filter
    /// sind seit Stufe 16c Bausteine der Zeile Signal path, keine Gruppen mehr.
    void setGroupClosed(const QString& key, bool zu);
    [[nodiscard]] bool groupClosed(const QString& key) const;
    /// Nur fuer Tests: aus = die Stellung wird weder gelesen noch gemerkt.
    static void setRememberGroups(bool an);

    // --- Record... (Stufe 11b, Schritt 3) --------------------------------------
    /// Wer die Audio-Engine nennt, ueber die das Fenster „Record sample"
    /// aufnimmt und spielt — gefragt wird, wenn es sich oeffnet. Ohne ihn (oder
    /// nennt er keine) sagt das Fenster, dass es nicht aufnehmen kann.
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// **Record...:** das Fenster „Record sample" oeffnen (von vorn: keine
    /// Aufnahme). Was dort mit Save as... gespeichert wird, ist danach die
    /// Aufnahme der gewaehlten Schicht. false = die gewaehlte Schicht ist
    /// keine Sample-Schicht.
    bool openRecording(bool showWindow = true);
    /// **Edit...** (Stufe 17b; Entscheide M1 a, M3 a, M4 a, Patrik S119): was
    /// die gewaehlte Schicht spielt, im selben Fenster oeffnen — ein eigenes
    /// Sample, einen Klang des Kits, eine Datei an freiem Ort. Nach Save oder
    /// Save as... spielt die Schicht das Ergebnis; ihr Sample start und ihre
    /// Schleife ruecken um das vorn Weggeschnittene mit. false = keine
    /// Sample-Schicht, kein Sample, seine Daten sind nicht zu laden, oder es
    /// ist zu lang (`bearbeitenHindernis`).
    bool openEditing(bool showWindow = true);
    /// Warum Edit... das Sample der gewaehlten Schicht nicht oeffnet, obwohl
    /// es da ist: es ist laenger als `AufnahmeFenster::kHoechstensSekunden`.
    /// Leer = kein Hindernis (oder nichts zu oeffnen).
    [[nodiscard]] QString editObstacle();
    /// Das Fenster „Record sample"; nullptr, solange Record... noch nie gedrueckt wurde.
    [[nodiscard]] RecordingWindow* recordingWindow() const { return m_recording; }

Q_SIGNALS:
    /// Die Daten dieser Aufnahme werden gebraucht (fuer das Bild und die
    /// Laenge): wer eine Audio-Engine hat, dekodiert sie und merkt sie
    /// (`merkeSampleDaten`, Sample.hpp) — noch waehrend des Signals.
    void sampleRequested(const QString& soundRef);
    /// Das Instrument ist gespeichert und heisst jetzt so: `user:<name>` oder
    /// der Pfad seiner Datei (Save, Save as...).
    void saved(const QString& soundRef);
    /// Anspielen: das Instrument beim Pfad seiner Vorhoer-Datei, die Noten nach
    /// *Play as* (`vorhoerNoten`, seit Stufe 24d; bis dahin `tonVerlangt` mit
    /// einer Tonhoehe). `klingtMs` > 0 von „Repeat note": so lang darf es
    /// klingen — bis das naechste kommt —, damit ein langer Ausklang ganz zu
    /// hoeren ist; 0 = die uebliche Laenge.
    void previewRequested(const QString& soundRef, const Pattern& notes, int soundingMs);

protected:
    /// Das Mausrad ueber einem Regler der Schicht rollt das Feld, statt ihn zu verstellen.
    bool eventFilter(QObject* object, QEvent* event) override;
    /// Das Fenster ist zu: „Repeat note" endet.
    void hideEvent(QHideEvent* event) override;
    /// Ungespeichertes: Save, Discard oder Cancel.
    void closeEvent(QCloseEvent* event) override;

private:
    /// Ein Regler mit seinem Wert daneben.
    struct Control
    {
        QLabel* name = nullptr;
        QSlider* slider = nullptr;
        QLabel* value = nullptr;
        std::function<int(const Layer&)> read;
        std::function<QString(const Layer&)> text;
    };
    void setupUI();
    /// Ein Regler der gewaehlten Schicht.
    Control& control(QGridLayout* gridLayout, const QString& name, const char* id, int from, int to,
                   std::function<int(const Layer&)> read, std::function<void(Layer&, int)> write,
                   std::function<QString(const Layer&)> text);
    /// Save bei einem mitgelieferten oder neuen Instrument und Save as... bei
    /// jedem (Entscheid E1 a, S117): nach dem Namen der eigenen Kopie fragen
    /// und sie in den Benutzerordner schreiben. false = abgebrochen.
    bool askForName();
    /// Das Menue hinter „Add layer from instrument...".
    void showSources();
    void showList();
    /// Die Kopie fuer die Bilder: je Schicht eine Stimme ohne Vibrato;
    /// `nurGewaehlte` = nur die gewaehlte Schicht, eingeschaltet.
    [[nodiscard]] Instrument forImage(bool selectedOnly) const;
    /// Regler, Sichtbarkeit, Bilder, Titel aus `m_instrument`.
    void showAll();
    void showImages();
    /// Das Menue hinter „File...": die eigenen Samples und „From file...".
    void showSampleSelection();
    /// „From file...": die Datei waehlen und nach S2 a fragen.
    void askForSampleFile();
    /// Die gemerkten Daten einer Aufnahme; fehlen sie, einmal verlangen.
    [[nodiscard]] std::shared_ptr<const SampleData> holeSample(const QString& soundRef);

    Instrument m_instrument;
    Instrument m_preset;   ///< wie geoeffnet oder zuletzt gespeichert
    QString m_file;
    QString m_ownName;  ///< der Name im Benutzerordner; leer = kein eigenes (`user:<name>`)
    QString m_origin;     ///< „based on …"
    int m_selected = 0;
    bool m_selectedOnly = false;

    QListWidget* m_list = nullptr;
    QPushButton* m_new = nullptr;
    QPushButton* m_newFrom = nullptr;
    QPushButton* m_duplicate = nullptr;
    QPushButton* m_removeButton = nullptr;
    QPushButton* m_up = nullptr;
    QPushButton* m_down = nullptr;
    QLabel* m_layerHeader = nullptr;
    QLineEdit* m_layerName = nullptr;
    QSlider* m_total = nullptr;      ///< Level des ganzen Instruments
    QLabel* m_totalValue = nullptr;
    QLabel* m_legend = nullptr;
    QCheckBox* m_selectionOnly = nullptr;
    QLineEdit* m_title = nullptr;
    QLabel* m_originRow = nullptr;
    QPushButton* m_undoStack = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_saveAs = nullptr;
    QPushButton* m_publish = nullptr;
    QLabel* m_peak = nullptr;
    QPushButton* m_match = nullptr;  ///< Match (27f)
    QLabel* m_distanceRow = nullptr;     ///< wie weit es vom Bezug liegt (27f)
    QTimer* m_measurementTimer = nullptr;         ///< misst kurz nach einer Aenderung
    std::optional<double> m_distance;
    /// Die Messung des Pegels auf ihrem Thread (CR1 a); in InstrumentCreator.cpp.
    struct Measurement;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = es wird nicht gemessen
    QTimer* m_measurementDoneTimer = nullptr;      ///< sieht nach, ob die Messung fertig ist
    /// Den Abstand zeigen: Zeile, Farbe, Match.
    void showDistance(const std::optional<double>& distance);
    /// Ist die Messung fertig, ihr Ergebnis zeigen — wenn das Instrument noch so ist, sonst neu messen.
    void checkMeasurement();
    // die zweite Zeile im Kopf (Stufe 14b): fuer das Fenster „Instruments"
    QComboBox* m_art = nullptr;
    QLineEdit* m_genres = nullptr;
    QLineEdit* m_description = nullptr;
    QComboBox* m_waveform = nullptr;
    std::vector<Control> m_controls;
    std::vector<std::size_t> m_sineOnly;     ///< Plaetze in `m_regler`: die Obertoene
    /// Was die gezupfte Saite nicht kennt: Voices, Detune, Decay, Sustain, Filter, Vibrato.
    std::vector<std::size_t> m_notString;
    std::size_t m_damping = 0;             ///< Platz des Reglers Damping (nur Saite)
    // --- nur Sample (Stufe 11a)
    std::vector<std::size_t> m_sampleOnly;    ///< Plaetze: Fine tune, Sample start, Loop from, Loop to
    std::vector<std::size_t> m_notSample;  ///< was eine Aufnahme nicht kennt: Voices, Detune, Vibrato
    std::vector<std::size_t> m_pitchSweepOnly;    ///< Pitch sweep, Sweep time: nicht bei Saite und Rauschen (Stufe 11d)
    std::size_t m_controlSweepTime = 0;         ///< Platz von Sweep time: grau, solange Pitch sweep auf 0 steht
    QLabel* m_filterArtName = nullptr;       ///< „Type" in der Gruppe Filter (Stufe 11e)
    QComboBox* m_filterArt = nullptr;        ///< Low-pass, High-pass, Band-pass
    std::size_t m_controlResonance = 0;        ///< Platz von Resonance: grau, solange Cutoff auf „open" steht
    std::size_t m_controlStart = 0;
    std::size_t m_controlFrom = 0;
    std::size_t m_controlTo = 0;
    std::vector<QWidget*> m_sampleRows;    ///< was sonst nur bei Sample zu sehen ist
    QLabel* m_sampleName = nullptr;
    QPushButton* m_sampleSelection = nullptr;
    QComboBox* m_rootNote = nullptr;
    QCheckBox* m_loopCheckBox = nullptr;
    // --- nur Shape (Stufe 19e)
    std::vector<std::size_t> m_shapeOnly;      ///< Plaetze: Harmonics, Harmonics envelope, Angle, Start
    std::vector<QWidget*> m_shapeRows;      ///< was sonst nur bei Shape zu sehen ist
    QLabel* m_formName = nullptr;
    QPushButton* m_shapeSelection = nullptr;
    QPushButton* m_shapeEdit = nullptr;  ///< Edit... (Stufe 20a)
    ShapeWindow* m_shapeWindow = nullptr;
    void setUpShapeWindow();
    /// Was das Fenster gespeichert hat, in die gewaehlte Schicht setzen — mit
    /// Use as: Layers je weiterer angehakter Kontur eine Kopie (L1 a).
    void applyShape(const QString& soundRef);
    QString m_shapeMessage;
    /// Das Menue der Farbe einer Schicht: Colour... und Automatic.
    void showColorMenu(int slot, QPoint wo);
    /// Wo in der Liste der Farbpunkt einer Schicht steht (in Punkten des Viewports).
    [[nodiscard]] QRect colorDotRect(int slot) const;
    QComboBox* m_shapeContour = nullptr;
    QCheckBox* m_formStereo = nullptr;
    QCheckBox* m_shapeBackward = nullptr;
    /// Die Zeichnung der gewaehlten Schicht, einmal je Nennung gelesen (fuer
    /// die Zeile Contour); `m_formGefunden` = sie liess sich lesen.
    QString m_shapeRead;
    bool m_shapeReadPresent = false;
    std::uint64_t m_shapeVersion = 0;  ///< `shape::zeichnungFassung` beim Lesen
    bool m_shapeFound = false;
    shape::Drawing m_shapeDrawing;
    void readShape(const QString& soundRef);
    /// Das Menue hinter „Browse...": die mitgelieferten und die eigenen Formen, „From file...".
    void showShapeSelection();
    ShapeImage* m_shapeImage = nullptr;
    QLabel* m_shapeImageTitle = nullptr;
    QLabel* m_shapeLegend = nullptr;
    QWidget* m_vibratoTitle = nullptr;       ///< die Ueberschrift Vibrato: weg, wenn kein Regler darunter steht
    /// Eine Gruppe von Zeilen unter einer Ueberschrift, die sich einklappen laesst.
    struct Group
    {
        QString key;         ///< `oscillator`, `vibrato`
        QToolButton* header = nullptr;
        int row = 0;              ///< die Zeile der Ueberschrift im Gitter
        bool zu = false;
        int end = -1;              ///< die erste Zeile, die nicht mehr dazugehoert; -1 = bis zur naechsten Ueberschrift
    };
    std::vector<Group> m_groups;
    QGridLayout* m_grid = nullptr;
    QScrollArea* m_scrollArea = nullptr;  ///< die Regler der Schicht: rollt, wenn sie nicht ins Fenster passen
    QCheckBox* m_repeat = nullptr;  ///< „Repeat note"
    QComboBox* m_repeatInterval = nullptr;  ///< „every n beats"
    int m_repeatBeats = 2;
    QTimer* m_repeatTimer = nullptr;
    int m_repeatPitch = 60;           ///< C4, bis eine Taste angeklickt wird
    double m_beatMs = 500.0;           ///< ein Schlag bei 120 BPM
    /// Was eingeklappt ist, ausblenden; die Pfeile der Ueberschriften stellen.
    void foldGroups();
    // --- Signal path (Stufe 16c)
    int m_position = kPositionSource;
    int m_positionFor = 0;  ///< fuer diese Schicht gilt `m_stelle`; eine andere beginnt bei Source
    SignalPath* m_path = nullptr;
    CoreView* m_coreView = nullptr;  ///< statt der Regler, wenn eine Kern-Schicht Core oder Body zeigt (FU3 a)
    struct Tuning;
    std::unique_ptr<Tuning> m_tuning;  ///< *Retune* laeuft (31g)
    /// Das Signal setzen und auf den Faden warten (Schliessen, anderes Instrument, Ende des Programms): das Fenster
    /// ueberlebt er nie (Bootstrap_Integration.md §6).
    void finishTuning();
    QTimer* m_tuningDoneTimer = nullptr;       ///< sieht nach, ob es fertig ist
    void checkTuning();
    int m_playVelocityLevel = 0;                  ///< Play at
    QWidget* m_velocityLevelRow = nullptr;
    QSlider* m_velocityLevelSlider = nullptr;
    QLabel* m_stepsValue = nullptr;
    QLabel* m_unmeasured = nullptr;        ///< die Marke *Unmeasured* neben Type (Z2 a, IK2-9)
    QLabel* m_pathTitle = nullptr;      ///< „Signal path — Layer 1 "Body"“
    QLabel* m_positionTitle = nullptr;  ///< der Name des gewaehlten Kastens ueber seinen Reglern
    QPushButton* m_moveEffectBlockLeft = nullptr;
    QPushButton* m_moveEffectBlockRight = nullptr;
    QPushButton* m_removeEffectBlock = nullptr;
    /// Zeilen des Gitters, die zu einem Kasten gehoeren: von (einschliesslich) bis (ausschliesslich).
    struct Section
    {
        int from = 0;
        int to = 0;
    };
    Section m_levelRows;
    Section m_sourceRows;
    Section m_envelopeRows;
    Section m_filterRows;
    Section m_driveRows;
    /// Der gewaehlte Baustein dieser Schicht, wenn er ein Filter (ein Drive) ist; sonst nullptr.
    [[nodiscard]] const LayerFilter* selectedFilter(const Layer& layer) const;
    [[nodiscard]] LayerFilter* selectedFilter(Layer& layer) const;
    [[nodiscard]] const LayerDrive* selectedDrive(const Layer& layer) const;
    [[nodiscard]] LayerDrive* selectedDrive(Layer& layer) const;
    /// Die Zeilen des Gitters, deren Regler zum gewaehlten Kasten gehoeren.
    [[nodiscard]] const Section& selectedSection() const;
    /// Einen Baustein hinter dem gewaehlten einsetzen (`fuegeFilterEin`, `fuegeDriveEin`).
    bool paste(const LayerEffectBlock& effectBlock);
    /// Die Kaesten der Zeile, ihr Titel, die Knoepfe Move und Remove.
    void showPath();
    /// Im Gitter nur zeigen, was zum gewaehlten Kasten gehoert.
    void showPosition();
    /// Das Menue hinter + Add.
    void showAddMenu(QPoint bottom);
    QLabel* m_waveTitle = nullptr;
    QLabel* m_imageHint = nullptr;
    QString m_sampleAttempted;                ///< diese Aufnahme liess sich nicht laden: nicht bei jedem Zug neu fragen
    // --- Detect und Reference tone (Schritt 3)
    /// Fuer welche Schicht und Aufnahme `m_gemessen` gilt (`messSchluessel`); leer = nichts gemessen.
    QString m_measuredFor;
    Fundamental m_measured;
    [[nodiscard]] QString measurementKey() const;
    QPushButton* m_detect = nullptr;
    QLabel* m_detectText = nullptr;
    QPushButton* m_detectApply = nullptr;
    QCheckBox* m_reference = nullptr;
    bool m_referenceTone = false;
    // --- Record... (Stufe 11b)
    QPushButton* m_sampleRecording = nullptr;
    RecordingWindow* m_recording = nullptr;
    // --- Edit... (Stufe 17b)
    QPushButton* m_sampleEdit = nullptr;
    QString m_edited;  ///< das Sample, fuer das Edit... das Fenster geoeffnet hat; leer = Record...
    void setUpRecording();
    void showRecording();
    /// Was das Fenster gespeichert hat, in die gewaehlte Schicht setzen.
    void applySample(const QString& soundRef, double trimmedFrontMs);
    std::function<IAudioEngine*()> m_engineProvider;
    CurveImage* m_waveImage = nullptr;
    CurveImage* m_envelopeImage = nullptr;
    KeyStrip* m_keys = nullptr;
    StringRow* m_stringRow = nullptr;  ///< die Zeile Tuning (Stufe 23e)
    QCheckBox* m_noises = nullptr;     ///< *Mechanical noises* (S303, GR2 a, UF12 a): nur mit Tastatur
    // --- Spielweisen (Stufe 24d, S-W8 a: N, O, P)
    StrumRow* m_strumRow = nullptr;      ///< N: die Strum-Vorgabe des Instruments
    QWidget* m_playTitle = nullptr;         ///< O: die Ueberschrift Playing
    std::vector<std::size_t> m_playOnly;     ///< Plaetze in `m_regler`: Up level, Mute, Tap level, Touch
    std::vector<QWidget*> m_playHints;   ///< die Zeilen in Klartext unter den Reglern
    // --- In a legato (Stufe 25c-4, S-L13 a): im Kasten Source, nur mit Tuning
    QComboBox* m_legatoSelection = nullptr;       ///< Own note / Follow string
    QLabel* m_legatoHint = nullptr;       ///< der Satz darunter, was die Wahl bewirkt
    std::vector<QWidget*> m_legatoRows;    ///< Name, Auswahl, Satz
    QComboBox* m_playAsSelection = nullptr;     ///< P: Play as
    QWidget* m_playAsRow = nullptr;
    PlayAs m_playAs = PlayAs::Normal;
    // --- die Saite nach der Physik (Stufe 23e): Model, die Gruppen String und Body
    QComboBox* m_stringModel = nullptr;     ///< Model: Classic, Extended KS, Waveguide
    std::vector<QWidget*> m_modelRow;     ///< Name und Auswahl Model: nur bei Plucked string
    QWidget* m_stringTitle = nullptr;        ///< die Ueberschrift String
    QWidget* m_bodyTitle = nullptr;        ///< die Ueberschrift Body
    QComboBox* m_body = nullptr;           ///< Body: None, Acoustic guitar (Parlor), Classical guitar
    std::vector<QWidget*> m_bodyRow;     ///< Name und Auswahl Body
    std::vector<std::size_t> m_physicsOnly;    ///< Plaetze in `m_regler`: die Regler von String und Body
    std::size_t m_controlBodyAmount = 0;    ///< Body amount: grau ohne Korpus
    StringImage* m_stringImage = nullptr;      ///< das Saitenbild, die erste Zeile der Gruppe String
    // --- die Gruppe Pickups, nur bei Waveguide (Stufe 23e, Nachtrag S-U3 a)
    QWidget* m_pickupTitle = nullptr;
    std::vector<QWidget*> m_pickupRows;          ///< Pickup select, Neck, Bridge, die Resonanz
    QButtonGroup* m_pickupSelection = nullptr;          ///< Neck, Both, Bridge
    std::array<QComboBox*, 2> m_pickupKind{};       ///< Type je Platz (Neck, Bridge)
    std::array<QDoubleSpinBox*, 2> m_pickupPlacement{}; ///< Position je Platz, mm vom Steg
    std::vector<std::size_t> m_waveguideOnly;      ///< Plaetze in `m_regler`: Cable
    QLabel* m_resonanceText = nullptr;                ///< „Resonance: neck ≈ 4.1 kHz · bridge ≈ 2.9 kHz"
};

}  // namespace lumi::loop
