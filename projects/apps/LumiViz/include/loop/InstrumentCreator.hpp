/**
 * @file InstrumentCreator.hpp
 * @brief Loop: the Instrument Creator — the building blocks of a computed
 *        instrument as controls, in a window of its own
 *        (docs/audio/Loop_Konzept.md §4f, stage 10b; sketch approved,
 *        Patrik S110; decisions I2 b and I3 a)
 *
 * **Header:** name, the preset, Reset, Save, Save as..., Level of the whole
 * instrument, Peak; below it Type, Genres, Description and the row
 * **Tuning** (`StringRow`, stage 23e) — the strings of the instrument.
 * **Left (stage 10c; sketch approved, Patrik S111):** the list of
 * layers — check box (on or muted), name, oscillation, volume and
 * offset; below it Add layer, Add layer from instrument..., Duplicate,
 * Remove, up and down.
 * **Middle (since stage 16c; sketch approved, Patrik S118, decision S1 a):**
 * the selected layer — its name, below it the row **Signal path**
 * (`SignalPath`): fixed Source, then the effect blocks of the chain (Filter, Drive,
 * Envelope), the button + Add, fixed Level. Below the row are the controls
 * of the selected box and, for an effect block, ← Move, Move →, Remove.
 * Source shows Transpose, Start offset, Oscillator (Waveform, Voices, Detune,
 * Pitch sweep — for Sine the overtones, for Plucked string Damping) and
 * Vibrato; Level the Level control. Dragging reorders the effect blocks.
 * **Plucked string (stage 23e; sketch approved, Patrik S132):** below
 * Waveform the selection Model (Classic, Extended KS, Waveguide). For Classic
 * there is Damping as before; otherwise the groups **String** (first the
 * string image with the draggable markers pluck, neck, bridge; then Pluck position,
 * Pluck, Ring time, High damping, Stiffness, String variation) and **Body**
 * (Body, Body amount); for Waveguide also **Pickups** (Pickup select, per
 * pickup Type and Position, Cable with the resonance next to it). The
 * Source box names the method.
 * **Right:** the image of one oscillation and the envelope of a note — the
 * sum of all layers as a line, the selected one dashed — and a
 * small keyboard for auditioning; "Selected layer only" lets the selected one
 * be heard alone.
 * **A layer of the kind Sample (stage 11a; sketch approved, Patrik S115):**
 * below Waveform are File with **File...**, Root note, Fine tune, Sample
 * start and the Sustain loop with Loop from and Loop to; Voices, Detune and
 * Vibrato are missing. On the right the upper image shows the recording, with a red
 * marker for Sample start and a blue range for the Sustain loop —
 * both can be dragged in the image.
 *
 * **A layer of the kind Shape (stage 19e; sketch approved, Patrik S120):**
 * below Waveform are Shape with **Browse...**, Contour (a contour of the
 * file or "All, one path"), Harmonics, Harmonics envelope, Angle, Start and
 * the check boxes Stereo XY and Reverse; below them as usual Voices, Detune, Pitch
 * sweep. On the right, below One cycle, is the image "Shape, as it plays".
 *
 * The Creator works on a copy. Only **Save** writes the
 * `.lvinst` file — a bundled instrument can only be saved under a new name
 * (Save as...). For auditioning it writes the copy to a
 * preview file and names it to whoever plays.
 */
#pragma once

#include "loop/Fundamental.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"  // pattern: what the keys play (stage 24d)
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

/// A curve as an image: values from -1 to 1 (or 0 to 1), spread over the
/// width; on request a vertical line at one position.
class CurveImage : public QWidget
{
    Q_OBJECT

public:
    explicit CurveImage(QWidget* parent = nullptr);
    /// `topOnly`: the values are magnitudes (0 to 1), the zero line is at the bottom.
    /// `marker`: 0 to 1 = a line at this position of the width; below zero = none.
    void setValues(std::vector<float> values, bool topOnly, double marker = -1.0, const QString& markerText = {});
    [[nodiscard]] const std::vector<float>& values() const { return m_values; }
    /// A second curve, dashed below the first; empty = none.
    void setSecond(std::vector<float> values);
    [[nodiscard]] const std::vector<float>& second() const { return m_second; }
    [[nodiscard]] QSize sizeHint() const override { return {260, 96}; }

    /// Draw the values as an area, mirrored about the zero line — this is what
    /// a recording looks like (the values are then magnitudes, 0 to 1).
    void setMirrored(bool on);
    [[nodiscard]] bool mirrored() const { return m_mirrored; }

    // --- Handles for dragging (stage 11a: the image of a recording) ---------------
    /// Which handle: the start (red), the range from and to (blue).
    enum Handle : int
    {
        NoHandle = -1,
        HandleStart = 0,
        HandleFrom,
        HandleTo,
    };
    /// The handles as positions of the width, 0 to 1; below zero = this one does not
    /// exist. The range between `from` and `to` has a colored background.
    void setHandles(double start, double from, double to);
    [[nodiscard]] double grip(Handle which) const;
    /// The position (0 to 1) under an x, and the x of a position.
    [[nodiscard]] double positionAt(int x) const;
    [[nodiscard]] int xOf(double position) const;
    /// The handle under an x; `NoHandle` = none within reach.
    [[nodiscard]] Handle handleAt(int x) const;
    /// How far beside a handle the mouse still grabs it.
    static constexpr int kHandleReach = 6;
    /// The range as a crop ("Record sample" window, stage 11b): instead of a
    /// background for the inside, what lies outside is gray, and
    /// the two handles are red.
    void setOutsideGray(bool on);
    [[nodiscard]] bool outsideGray() const { return m_outsideGray; }
    /// A blue line at a position (0 to 1) — where playback currently is;
    /// below zero = none. It cannot be grabbed.
    void setPositionCursor(double position);
    [[nodiscard]] double pointer() const { return m_cursor; }

Q_SIGNALS:
    /// A handle is being dragged: it should go to this position (0 to 1).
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

/// "Shape, as it plays" (stage 19e; sketch approved, Patrik S120): the
/// drawing dashed, over it the shape with the number of harmonics that is
/// set, and an arrow for Angle — the direction from which the tone is
/// taken from the shape.
class ShapeImage : public QWidget
{
    Q_OBJECT

public:
    explicit ShapeImage(QWidget* parent = nullptr);
    /// `form` = nullptr: nothing to show (no shape named or not found).
    void setShape(const std::shared_ptr<const shape::ToneShape>& shape, double harmonics, double angleDegrees);
    /// The drawing and the shape as it plays — as closed strokes in
    /// the coordinates of the shape (−1 … 1, y upward); empty = nothing to show.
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

/// Two octaves of keys, C3 to C5: a click requests the tone.
class KeyStrip : public QWidget
{
    Q_OBJECT

public:
    explicit KeyStrip(QWidget* parent = nullptr);
    static constexpr int kLow = 48;  ///< C3
    static constexpr int kHigh = 72;  ///< C5
    /// The pitch under the point; -1 = none.
    [[nodiscard]] int pitchAt(QPoint place) const;
    /// A point on the key of this pitch (for tests).
    [[nodiscard]] QPoint placeOf(int height) const;
    [[nodiscard]] QSize sizeHint() const override { return {260, 48}; }
    /// Highlight a key — the pitch "Repeat note" is currently playing
    /// (request Patrik S116); -1 = none.
    void setSelected(int height);
    [[nodiscard]] int selected() const { return m_selected; }
    /// Since 34m-9 (NT1 a, sketch S273): the keys the instrument plays (`corePlayableKeys`; empty = all). The
    /// others are hatched and make no tone when clicked; a key with a natural tone carries its number.
    void setPlayable(std::vector<core_models::PlayableKey> keys);
    [[nodiscard]] bool isPlaying(int height) const;
    /// The tooltip over this key (empty for a playable one; for tests).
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
    /// Does not cancel, waits: a running level measurement ends only with its instrument (CR1 a).
    ~InstrumentCreator() override;

    /// Show this instrument — a copy. Its `name` says where it comes
    /// from: a bundled one (name) or an own file (path).
    void openInstrument(const Instrument& instrument);
    /// The copy as the controls currently set it.
    [[nodiscard]] const Instrument& instrument() const { return m_instrument; }
    /// Does the copy differ from what was opened or last saved?
    [[nodiscard]] bool changed() const;
    /// The own file Save writes to; empty = there is none (a
    /// bundled instrument: only Save as...).
    [[nodiscard]] const QString& file() const { return m_file; }

    // --- what the controls trigger (also for tests) -------------------
    /// Change the copy; images, controls and title follow.
    void change(const std::function<void(Instrument&)>& action);

    // --- the layers (stage 10c) --------------------------------------------
    /// The slot of the selected layer; its controls are in the middle.
    [[nodiscard]] int selected() const { return m_selected; }
    [[nodiscard]] const Layer& layer() const { return m_instrument.layers[static_cast<std::size_t>(m_selected)]; }
    void select(int slot);
    /// Change the selected layer.
    void changeLayer(const std::function<void(Layer&)>& action);
    /// A new layer with basic settings; it is selected afterwards.
    /// false = the instrument already carries `kLayersMax`.
    bool newLayer();
    /// Add the layers of another instrument — copied, not
    /// linked; one without a name is named like the instrument. Returns how many were
    /// added (what exceeds `kLayersMax` is left out); the first of them is
    /// selected afterwards.
    int layersFrom(const Instrument& source);
    /// The selected layer once more, right behind it. false = no room.
    bool duplicate();
    /// Remove the selected layer. false = it is the only one.
    bool remove();
    /// Move the selected layer one slot up (-1) or down (+1).
    bool slide(int direction);
    /// Audition with the selected layer only — even if it is muted.
    void setSelectedOnly(bool on);
    [[nodiscard]] bool selectedOnly() const { return m_selectedOnly; }
    /// What a layer is called in the list: "2 Shimmer" or "Layer 2".
    [[nodiscard]] static QString layerTitle(const Layer& layer, int slot);
    /// Back to what was opened or last saved.
    void reset();
    /// Write to the own file — an own instrument to its place
    /// in the user folder, a file in any other location there. false = there is
    /// none (a bundled one: `saveAsOwn`), or writing
    /// did not succeed.
    bool save();

    // --- Match level (stage 27f, decision Patrik LL14 a) -------------------
    /// Measure the standard probe now and set the display — remembered, in the
    /// foreground (before Match and Save, which need the value). After a
    /// change it happens by itself, slightly delayed, on a thread.
    void measureDistance();
    /// What the timer tick does after a change (CR1 a, like IP1 a in the
    /// *Instruments* window): show what is remembered at once, otherwise measure on a thread
    /// and show *Measuring loudness...* meanwhile. If a measurement is already running,
    /// the Creator afterwards measures the instrument as it is then.
    void startMeasurement();
    /// Whether a measurement is running on the thread right now.
    [[nodiscard]] bool isStillMeasuring() const { return m_measurement != nullptr; }
    /// Wait until no measurement is running any more, and show the result (for tests).
    void waitForDistance();
    /// The most recently measured distance from the reference in dB (positive = louder); empty =
    /// cannot be measured (drums, sample without a recording, silent).
    [[nodiscard]] std::optional<double> distance() const { return m_distance; }
    /// "Match": set Level so that the standard probe sits at the reference — one step.
    /// false = cannot be measured, or it is there already.
    bool match();
    /// Before Save and Save as...: if it deviates by more than `kReferenceToleranceDb`, ask —
    /// *Match and save*, *Save as it is* or cancel. false = cancelled.
    bool askForLevel();
    /// Write as a new file in a free place; it is the creator's file afterwards. Since S117 no
    /// button leads here any more (Save as... asks for the name); `save` writes a file loaded
    /// that way back to its place.
    bool saveAs(const QString& filePath);
    /// The sentence in the "Save instrument" dialog: where the copy goes and what stays as it
    /// is — depending on whether the instrument is new, bundled or already a file of the user's own.
    [[nodiscard]] QString copySentence() const;
    /// Write to the user folder under this title as an own instrument (stage 14b, decision P2 a):
    /// the file is called `ownName(title)`, the instrument `user:<name>` afterwards; an existing
    /// one with that name is replaced. false = the title yields no name, or writing failed.
    bool saveAsOwn(const QString& title);
    /// The title Save suggests for an own copy: its own one — or with a number after it if it is
    /// still that of the preset ("House Piano 2", the first one that does not exist among the own ones).
    [[nodiscard]] QString suggestedTitle() const;
    /// What the instrument is called after saving: `user:<name>` or the path of its file;
    /// empty = never saved yet.
    [[nodiscard]] QString soundRef() const;
    /// The genres from a text with commas — without empty ones, without duplicates.
    [[nodiscard]] static QStringList genresFrom(const QString& text);
    /// Audition a tone with the settings as they are right now: the copy goes into the preview
    /// file, `previewRequested` names it — with the notes according to *Play as* (stage 24d).
    /// false = the file could not be written.
    bool audition(int height);

    // --- Articulations (stage 24d; sketch approved, Patrik S134, S-W8 a) ----------
    /// **Play as** below the keyboard: how a click on a key plays. It is not saved; only visible
    /// for an instrument with tuning.
    enum class PlayAs : int
    {
        Normal = 0,
        Up = 1,       ///< *Up stroke*
        PalmMute = 2,
        Tapping = 3,
        Harmonic = 4,  ///< the clicked tone as a flageolet
        Chord = 5,    ///< *Strum chord*: the open strings with the instrument's Strum
        // Stage 26g (S-L3 a, follow-up): the connected ones — they arrive at the clicked tone
        // (set by Claude: struck a whole tone below, moving on after an eighth)
        HammerOn = 6,  ///< *Hammer-on*: a whole tone lower, then the tone by legato
        Slide = 7,     ///< *Slide*: a whole tone lower, then gliding up
        Bend = 8,      ///< *Bend*: struck a whole tone lower and bent up to the tone (full)
        // Stage 36-8g (BO26 a): a bowed instrument has *Arco* (= `Normal`), these, and *Slide*
        Spiccato = 9,
        Tremolo = 10,
        ColLegno = 11,
        Pizzicato = 12,
        Legato = 13,   ///< a whole tone lower, then the tone under the same stroke
    };
    /// A way the instrument does not offer becomes `Normal`.
    void setPlayAs(PlayAs as);
    [[nodiscard]] PlayAs playAs() const { return m_playAs; }
    /// The notes a click on `height` plays: each at step 0, with string and articulations; plus
    /// Strum and strokes as in the pattern. Length and step are set by whoever plays — except for
    /// *Hammer-on* and *Slide*: two notes at steps 0 and 2 (lengths 2 and 4, one step being a
    /// sixteenth), which the panel plays as they are (`LoopPanel::playCreatorNotes`).
    [[nodiscard]] Pattern previewNotes(int height) const;
    /// The Strum row below Tuning (for tests).
    [[nodiscard]] StrumRow* strumRow() const { return m_strumRow; }
    /// The preview file (in the folder for temporary files).
    [[nodiscard]] static QString previewFile();

    // --- the recording of a sample layer (stage 11a) -------------------------
    /// Set the recording of the selected layer: an own sample (`user:<name>`) or the path of an
    /// audio file. A different recording starts afresh: Sample start 0, no Sustain loop.
    void setSample(const QString& soundRef);
    /// Take a chosen audio file (decision S2 a): copied to the own samples (`user:<name>`) or left
    /// in place (its path). false = copying failed.
    bool takeSampleFile(const QString& filePath, bool copy);
    /// The length of the selected layer's recording, in milliseconds; 0 = none named, or it
    /// cannot be loaded.
    [[nodiscard]] double sampleLengthMs();
    /// The Sustain loop of the selected layer on or off; when first switched on it lies on the
    /// middle part of the recording.
    void setLoop(bool on);

    // --- the shape of a Shape layer (stage 19e) --------------------------------
    /// Set the shape of the selected layer: a bundled one by name, an own one (`user:<name>`) or
    /// the path of a `.lvcontour`. A different shape has different contours: Contour is at
    /// "All, one path" afterwards.
    void setShape(const QString& soundRef);
    /// The image "Shape, as it plays" (for tests).
    [[nodiscard]] ShapeImage* shapeImage() const { return m_shapeImage; }
    /// **Edit...** next to Shape (stage 20a): open the shape of the selected layer in the Edit shape
    /// window. After Save or Save as... the layer plays the result. false = not a Shape layer, or
    /// its shape cannot be read.
    bool openShapeEditing(bool showWindow = true);
    /// **New shape...** in the menu behind Browse...: open the window empty; whatever is saved
    /// there with Save as... is then played by the selected layer. false = not a Shape layer.
    bool openNewShape(bool showWindow = true);
    /// The Edit shape window; nullptr as long as it has never been opened.
    [[nodiscard]] ShapeWindow* shapeWindow() const { return m_shapeWindow; }
    /// What the creator says after the last save from Edit shape ("2 contours did not fit ...");
    /// empty = nothing.
    [[nodiscard]] const QString& shapeMessage() const { return m_shapeMessage; }

    // --- the colour of a layer (stage 20d, F1 a) --------------------------------
    /// Set the own colour of the layer at `slot` (`#rrggbb`); empty = Automatic, the derived one.
    void setLayerColor(int slot, const QString& color);

    // --- Detect and Reference tone (stage 11a, step 3) ----------------------
    /// **Detect:** measure the fundamental of the selected layer's recording, from Sample start on.
    /// The result is then shown below Root note ("Detected: A3 +12 ct" or "No clear pitch
    /// found") — it is applied only with Apply. false = no clear tone, or no recording loaded.
    bool measure();
    /// What was most recently measured for the selected layer and its recording; `found` is false
    /// if nothing was measured or nothing was found.
    [[nodiscard]] Fundamental measured() const;
    /// **Apply:** apply what was measured — Root note and Fine tune. false = there is nothing to
    /// apply.
    bool applyMeasured();
    /// **Reference tone:** the keyboard plays the selected sample layer alone, together with a sine
    /// of the same note — for tuning by ear.
    void setReferenceTone(bool on);
    [[nodiscard]] bool referenceTone() const { return m_referenceTone; }

    // --- Repeat note (request by Patrik S116) ----------------------------------------
    /// **Repeat note:** on = the most recently clicked tone (initially C4) plays again and again, with
    /// the settings as they are right now — so every change is heard at the next beat. A click on a
    /// key changes the pitch; it is highlighted on the keyboard as long as this runs. Ends when the
    /// window closes.
    void setRepeat(bool on);
    [[nodiscard]] bool isRepeating() const;
    /// The pitch being repeated (without Repeat, too, the most recently clicked one).
    [[nodiscard]] int repeatPitch() const { return m_repeatPitch; }
    /// The length of a beat at the loop's tempo, in milliseconds — told by the editor.
    void setBeatMs(double ms);
    /// **every n beats** (request by Patrik, S116: "with delay etc. you want to hear a bit more"):
    /// the distance between two tones in beats — 1, 2, 4, 8 or 16, preset to 2. The tone may
    /// also sound that long.
    void setRepeatBeats(int beats);
    [[nodiscard]] int repeatBeats() const { return m_repeatBeats; }
    /// The distance in milliseconds: the beats at the loop's tempo, at least 250 ms.
    [[nodiscard]] int repeatMs() const;

    // --- Signal path (stage 16c) -------------------------------------------------
    /// What is selected in the row — its controls are below it: Source, Level or the slot of an
    /// effect block in `layer().series` (from 0).
    static constexpr int kPositionSource = -1;
    static constexpr int kPositionLevel = -2;
    /// A core layer (stage 34d, FU3 a): its row reads Core, Body, Level — there Source is *Core*, and this is
    /// *Body* (the body at the layer, FU1 a). It has no effect blocks: the core computes the whole tone.
    static constexpr int kPositionBody = -3;
    [[nodiscard]] int position() const { return m_position; }
    /// Select a box; anything that does not exist selects Source.
    void selectPosition(int position);
    /// **+ Add:** a new filter (Low-pass, Cutoff × 4) or Drive (30 %) behind the selected effect
    /// block — at the front for Source, at the back for Level; it is selected afterwards. false = the
    /// chain already holds `kEffectBlocksMax`.
    bool insertFilter();
    bool insertDrive();
    /// **← Move / Move →:** move the selected effect block one slot to the front (-1) or to the back
    /// (+1). false = no effect block selected, or it is at the edge.
    bool shiftEffectBlock(int direction);
    /// Dragging: move the effect block from slot `from` to slot `to` of the chain; it is selected
    /// afterwards. false = one of the slots does not exist.
    bool moveEffectBlock(int from, int to);
    /// **Remove:** remove the selected effect block. false = none selected — or it is the Envelope:
    /// it stays, every layer has exactly one.
    bool removeEffectBlock();
    /// The row itself (for tests).
    [[nodiscard]] SignalPath* signalPath() const { return m_path; }
    /// The view of a core layer below the row (box Core or Body; FU3 a, editable since 31g).
    [[nodiscard]] CoreView* coreView() const { return m_coreView; }
    /// *Retune* (31g, IK2-11 a, IK2-13 a): recompute the tuned values of the selected core layer and their reference,
    /// on a thread of its own; the result goes into the layer if its values are still the same. false = it is
    /// already running, or the layer computes no core.
    bool retune();
    [[nodiscard]] bool isTuning() const { return m_tuning != nullptr; }
    /// *Cancel*: set the signal; the thread ends at the next step, and the values stay as they are.
    void cancelTuning();
    /// For tests: wait until *Retune* is done, and apply the result.
    void waitForTuning();

    // --- Play at (31g, §6a 7) -----------------------------------------------------
    /// The velocity level a click on a key plays with, −40 (pp) … 0 dB (ff); only visible with a core layer and
    /// not saved.
    void setPlayVelocityLevel(int velocityLevel);
    [[nodiscard]] int playVelocityLevel() const { return m_playVelocityLevel; }

    // --- Tuning (stage 23e) --------------------------------------------------------
    /// The Tuning row below Type / Genres / Description: the strings of the instrument
    /// (`Instrument::strings`).
    [[nodiscard]] StringRow* stringRow() const { return m_stringRow; }
    /// The string image of the String group (for tests).
    [[nodiscard]] StringImage* stringImage() const { return m_stringImage; }

    // --- Folding and unfolding groups (request by Patrik, S116) -----------------------
    /// The groups Oscillator and Vibrato (below Source) can be folded and unfolded at their
    /// heading; the program remembers the state (`loop/creatorFolded/<key>`), it applies to
    /// every layer and every instrument. `key`: `oscillator`, `string`, `body`, `pickups` (stage 23e),
    /// `vibrato` — since stage 16c Envelope and Filter are effect blocks of the Signal path row, no
    /// longer groups.
    void setGroupClosed(const QString& key, bool closed);
    [[nodiscard]] bool groupClosed(const QString& key) const;
    /// For tests only: off = the state is neither read nor remembered.
    static void setRememberGroups(bool on);

    // --- Record... (stage 11b, step 3) --------------------------------------
    /// Names the audio engine through which the "Record sample" window records and plays — it is
    /// asked when the window opens. Without it (or if it names none) the window says that it
    /// cannot record.
    void setEngineProvider(std::function<IAudioEngine*()> provider);
    /// **Record...:** open the "Record sample" window (afresh: no recording). Whatever is saved
    /// there with Save as... is then the recording of the selected layer. false = the selected
    /// layer is not a sample layer.
    bool openRecording(bool showWindow = true);
    /// **Edit...** (stage 17b; decisions M1 a, M3 a, M4 a, Patrik S119): open what the selected layer
    /// plays in the same window — an own sample, a sound of the kit, a file in a free place. After
    /// Save or Save as... the layer plays the result; its Sample start and its loop move along by
    /// what was cut off at the front. false = not a sample layer, no sample, its data cannot be
    /// loaded, or it is too long (`editObstacle`).
    bool openEditing(bool showWindow = true);
    /// Why Edit... does not open the selected layer's sample although it is there: it is longer than
    /// `RecordingWindow::kMaxSeconds`. Empty = no obstacle (or nothing to open).
    [[nodiscard]] QString editObstacle();
    /// The "Record sample" window; nullptr as long as Record... has never been pressed.
    [[nodiscard]] RecordingWindow* recordingWindow() const { return m_recording; }

Q_SIGNALS:
    /// The data of this recording are needed (for the image and the length): whoever has an audio
    /// engine decodes them and remembers them (`rememberSampleData`, Sample.hpp) — still during the
    /// signal.
    void sampleRequested(const QString& soundRef);
    /// The instrument is saved and is now called this: `user:<name>` or the path of its file
    /// (Save, Save as...).
    void saved(const QString& soundRef);
    /// Audition: the instrument by the path of its preview file, the notes according to *Play as*
    /// (`previewNotes`, since stage 24d; until then `toneRequested` with one pitch). `soundingMs` > 0
    /// from "Repeat note": it may sound that long — until the next one comes —, so that a long
    /// release tail can be heard in full; 0 = the usual length.
    void previewRequested(const QString& soundRef, const Pattern& notes, int soundingMs);

protected:
    /// The mouse wheel over a control of the layer scrolls the area instead of changing the control.
    bool eventFilter(QObject* object, QEvent* event) override;
    /// The window is closed: "Repeat note" ends.
    void hideEvent(QHideEvent* event) override;
    /// Unsaved changes: Save, Discard or Cancel.
    void closeEvent(QCloseEvent* event) override;

private:
    /// A control with its value beside it.
    struct Control
    {
        QLabel* name = nullptr;
        QSlider* slider = nullptr;
        QLabel* value = nullptr;
        std::function<int(const Layer&)> read;
        std::function<QString(const Layer&)> text;
    };
    void setupUI();
    /// A control of the selected layer.
    Control& control(QGridLayout* gridLayout, const QString& name, const char* id, int from, int to,
                   std::function<int(const Layer&)> read, std::function<void(Layer&, int)> write,
                   std::function<QString(const Layer&)> text);
    /// Save for a bundled or new instrument and Save as... for any (decision E1 a, S117): ask for
    /// the name of the own copy and write it to the user folder. false = cancelled.
    bool askForName();
    /// The menu behind "Add layer from instrument...".
    void showSources();
    void showList();
    /// The copy for the images: one voice per layer without vibrato; `selectedOnly` = only the
    /// selected layer, switched on.
    [[nodiscard]] Instrument forImage(bool selectedOnly) const;
    /// Controls, visibility, images, title from `m_instrument`.
    void showAll();
    void showImages();
    /// The menu behind "File...": the own samples and "From file...".
    void showSampleSelection();
    /// "From file...": choose the file and ask according to S2 a.
    void askForSampleFile();
    /// The remembered data of a recording; if they are missing, request them once.
    [[nodiscard]] std::shared_ptr<const SampleData> fetchSample(const QString& soundRef);

    Instrument m_instrument;
    Instrument m_preset;   ///< as opened or last saved
    QString m_file;
    QString m_ownName;  ///< the name in the user folder; empty = not an own one (`user:<name>`)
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
    QSlider* m_total = nullptr;      ///< Level of the whole instrument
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
    QLabel* m_distanceRow = nullptr;     ///< how far it is from the reference (27f)
    QTimer* m_measurementTimer = nullptr;         ///< measures shortly after a change
    std::optional<double> m_distance;
    /// The level measurement on its thread (CR1 a); in InstrumentCreator.cpp.
    struct Measurement;
    std::unique_ptr<Measurement> m_measurement;  ///< nullptr = no measurement is running
    QTimer* m_measurementDoneTimer = nullptr;      ///< checks whether the measurement is done
    /// Show the distance: row, colour, Match.
    void showDistance(const std::optional<double>& distance);
    /// When the measurement is done, show its result — if the instrument is still the same, otherwise measure again.
    void checkMeasurement();
    // the second row in the header (stage 14b): for the "Instruments" window
    QComboBox* m_kind = nullptr;
    QLineEdit* m_genres = nullptr;
    QLineEdit* m_description = nullptr;
    QComboBox* m_waveform = nullptr;
    std::vector<Control> m_controls;
    std::vector<std::size_t> m_sineOnly;     ///< Slots in `m_controls`: the overtones
    /// What the plucked string does not know: Voices, Detune, Decay, Sustain, Filter, Vibrato.
    std::vector<std::size_t> m_notString;
    std::size_t m_damping = 0;             ///< Slot of the Damping control (string only)
    // --- sample only (stage 11a)
    std::vector<std::size_t> m_sampleOnly;    ///< Slots: Fine tune, Sample start, Loop from, Loop to
    std::vector<std::size_t> m_notSample;  ///< what a recording does not know: Voices, Detune, Vibrato
    std::vector<std::size_t> m_pitchSweepOnly;    ///< Pitch sweep, Sweep time: not for string and noise (stage 11d)
    std::size_t m_controlSweepTime = 0;         ///< Slot of Sweep time: gray as long as Pitch sweep is at 0
    QLabel* m_filterKindName = nullptr;       ///< "Type" in the Filter group (stage 11e)
    QComboBox* m_filterKind = nullptr;        ///< Low-pass, High-pass, Band-pass
    std::size_t m_controlResonance = 0;        ///< Slot of Resonance: gray as long as Cutoff is at "open"
    std::size_t m_controlStart = 0;
    std::size_t m_controlFrom = 0;
    std::size_t m_controlTo = 0;
    std::vector<QWidget*> m_sampleRows;    ///< what else is only visible for a sample
    QLabel* m_sampleName = nullptr;
    QPushButton* m_sampleSelection = nullptr;
    QComboBox* m_rootNote = nullptr;
    QCheckBox* m_loopCheckBox = nullptr;
    // --- Shape only (stage 19e)
    std::vector<std::size_t> m_shapeOnly;      ///< Slots: Harmonics, Harmonics envelope, Angle, Start
    std::vector<QWidget*> m_shapeRows;      ///< what else is only visible for Shape
    QLabel* m_shapeName = nullptr;
    QPushButton* m_shapeSelection = nullptr;
    QPushButton* m_shapeEdit = nullptr;  ///< Edit... (stage 20a)
    ShapeWindow* m_shapeWindow = nullptr;
    void setUpShapeWindow();
    /// Put what the window saved into the selected layer — with Use as: Layers, one copy per
    /// further checked contour (L1 a).
    void applyShape(const QString& soundRef);
    QString m_shapeMessage;
    /// The menu for the colour of a layer: Colour... and Automatic.
    void showColorMenu(int slot, QPoint where);
    /// Where in the list the colour dot of a layer is (in points of the viewport).
    [[nodiscard]] QRect colorDotRect(int slot) const;
    QComboBox* m_shapeContour = nullptr;
    QCheckBox* m_shapeStereo = nullptr;
    QCheckBox* m_shapeBackward = nullptr;
    /// The drawing of the selected layer, read once per reference (for the Contour row);
    /// `m_shapeFound` = it could be read.
    QString m_shapeRead;
    bool m_shapeReadPresent = false;
    std::uint64_t m_shapeVersion = 0;  ///< `shape::drawingVersion` at the time of reading
    bool m_shapeFound = false;
    shape::Drawing m_shapeDrawing;
    void readShape(const QString& soundRef);
    /// The menu behind "Browse...": the bundled and the own shapes, "From file...".
    void showShapeSelection();
    ShapeImage* m_shapeImage = nullptr;
    QLabel* m_shapeImageTitle = nullptr;
    QLabel* m_shapeLegend = nullptr;
    QWidget* m_vibratoTitle = nullptr;       ///< the Vibrato heading: gone if there is no control below it
    /// A group of rows below a heading that can be folded.
    struct Group
    {
        QString key;         ///< `oscillator`, `vibrato`
        QToolButton* header = nullptr;
        int row = 0;              ///< the row of the heading in the grid layout
        bool closed = false;
        int end = -1;              ///< the first row that no longer belongs to it; -1 = up to the next heading
    };
    std::vector<Group> m_groups;
    QGridLayout* m_grid = nullptr;
    QScrollArea* m_scrollArea = nullptr;  ///< the controls of the layer: scrolls if they do not fit into the window
    QCheckBox* m_repeat = nullptr;  ///< „Repeat note"
    QComboBox* m_repeatInterval = nullptr;  ///< „every n beats"
    int m_repeatBeats = 2;
    QTimer* m_repeatTimer = nullptr;
    int m_repeatPitch = 60;           ///< C4 until a key is clicked
    double m_beatMs = 500.0;           ///< one beat at 120 BPM
    /// Hide what is folded; set the arrows of the headings.
    void foldGroups();
    // --- Signal path (stage 16c)
    int m_position = kPositionSource;
    int m_positionFor = 0;  ///< `m_position` applies to this layer; another one starts at Source
    SignalPath* m_path = nullptr;
    CoreView* m_coreView = nullptr;  ///< instead of the controls when a core layer shows Core or Body (FU3 a)
    struct Tuning;
    std::unique_ptr<Tuning> m_tuning;  ///< *Retune* is running (31g)
    /// Set the signal and wait for the thread (closing, another instrument, end of the program): it never outlives
    /// the window (Bootstrap_Integration.md §6).
    void finishTuning();
    QTimer* m_tuningDoneTimer = nullptr;       ///< checks whether it is done
    /// 36-9d: the pictures of a section take about a second (every player is computed) — they follow once the values rest.
    QTimer* m_imagesTimer = nullptr;
    void checkTuning();
    int m_playVelocityLevel = 0;                  ///< Play at
    QWidget* m_velocityLevelRow = nullptr;
    QSlider* m_velocityLevelSlider = nullptr;
    QLabel* m_stepsValue = nullptr;
    QLabel* m_unmeasured = nullptr;        ///< the *Unmeasured* mark next to Type (Z2 a, IK2-9)
    QLabel* m_pathTitle = nullptr;      ///< „Signal path — Layer 1 "Body"“
    QLabel* m_positionTitle = nullptr;  ///< the name of the selected box above its controls
    QPushButton* m_moveEffectBlockLeft = nullptr;
    QPushButton* m_moveEffectBlockRight = nullptr;
    QPushButton* m_removeEffectBlock = nullptr;
    /// Rows of the grid layout that belong to a box: from (inclusive) to (exclusive).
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
    /// The selected effect block of this layer if it is a filter (a drive); otherwise nullptr.
    [[nodiscard]] const LayerFilter* selectedFilter(const Layer& layer) const;
    [[nodiscard]] LayerFilter* selectedFilter(Layer& layer) const;
    [[nodiscard]] const LayerDrive* selectedDrive(const Layer& layer) const;
    [[nodiscard]] LayerDrive* selectedDrive(Layer& layer) const;
    /// The rows of the grid layout whose controls belong to the selected box.
    [[nodiscard]] const Section& selectedSection() const;
    /// Insert an effect block behind the selected one (`insertFilter`, `insertDrive`).
    bool paste(const LayerEffectBlock& effectBlock);
    /// The boxes of the row, their title, the buttons Move and Remove.
    void showPath();
    /// Show only what belongs to the selected box in the grid layout.
    void showPosition();
    /// The menu behind + Add.
    void showAddMenu(QPoint bottom);
    QLabel* m_waveTitle = nullptr;
    QLabel* m_imageHint = nullptr;
    QString m_sampleAttempted;                ///< this recording could not be loaded: do not ask again at every drag
    // --- Detect and Reference tone (step 3)
    /// The layer and recording `m_measured` applies to (`measurementKey`); empty = nothing measured.
    QString m_measuredFor;
    Fundamental m_measured;
    [[nodiscard]] QString measurementKey() const;
    QPushButton* m_detect = nullptr;
    QLabel* m_detectText = nullptr;
    QPushButton* m_detectApply = nullptr;
    QCheckBox* m_reference = nullptr;
    bool m_referenceTone = false;
    // --- Record... (stage 11b)
    QPushButton* m_sampleRecording = nullptr;
    RecordingWindow* m_recording = nullptr;
    // --- Edit... (stage 17b)
    QPushButton* m_sampleEdit = nullptr;
    QString m_edited;  ///< the sample for which Edit... has opened the window; empty = Record...
    void setUpRecording();
    void showRecording();
    /// Put what the window saved into the selected layer.
    void applySample(const QString& soundRef, double trimmedFrontMs);
    std::function<IAudioEngine*()> m_engineProvider;
    CurveImage* m_waveImage = nullptr;
    CurveImage* m_envelopeImage = nullptr;
    KeyStrip* m_keys = nullptr;
    StringRow* m_stringRow = nullptr;  ///< the Tuning row (stage 23e)
    QCheckBox* m_noises = nullptr;     ///< *Mechanical noises* (S303, GR2 a, UF12 a): only with a keyboard
    // --- Articulations (stage 24d, S-W8 a: N, O, P)
    StrumRow* m_strumRow = nullptr;      ///< N: the instrument's default Strum
    QWidget* m_playTitle = nullptr;         ///< O: the Playing heading
    std::vector<std::size_t> m_playOnly;     ///< Slots in `m_controls`: Up level, Mute, Tap level, Touch
    std::vector<QWidget*> m_playHints;   ///< the rows in plain text below the controls
    // --- In a legato (stage 25c-4, S-L13 a): in the Source box, only with tuning
    QComboBox* m_legatoSelection = nullptr;       ///< Own note / Follow string
    QLabel* m_legatoHint = nullptr;       ///< the sentence below it saying what the choice does
    std::vector<QWidget*> m_legatoRows;    ///< Name, selection, sentence
    QComboBox* m_playAsSelection = nullptr;     ///< P: Play as
    QWidget* m_playAsRow = nullptr;
    PlayAs m_playAs = PlayAs::Normal;
    bool m_playAsBowed = false;  ///< the ways in the choice are those of a bow (36-8g)
    /// The entries of *Play as* for the kind of instrument.
    void fillPlayAs();
    // --- the string according to physics (stage 23e): Model, the groups String and Body
    QComboBox* m_stringModel = nullptr;     ///< Model: Classic, Extended KS, Waveguide
    std::vector<QWidget*> m_modelRow;     ///< Name and selection of Model: only for Plucked string
    QWidget* m_stringTitle = nullptr;        ///< the String heading
    QWidget* m_bodyTitle = nullptr;        ///< the Body heading
    QComboBox* m_body = nullptr;           ///< Body: None, Acoustic guitar (Parlor), Classical guitar
    std::vector<QWidget*> m_bodyRow;     ///< Name and selection of Body
    std::vector<std::size_t> m_physicsOnly;    ///< Slots in `m_controls`: the controls of String and Body
    std::size_t m_controlBodyAmount = 0;    ///< Body amount: gray without a body
    StringImage* m_stringImage = nullptr;      ///< the string image, the first row of the String group
    // --- the Pickups group, only for Waveguide (stage 23e, addendum S-U3 a)
    QWidget* m_pickupTitle = nullptr;
    std::vector<QWidget*> m_pickupRows;          ///< Pickup select, Neck, Bridge, the resonance
    QButtonGroup* m_pickupSelection = nullptr;          ///< Neck, Both, Bridge
    std::array<QComboBox*, 2> m_pickupKind{};       ///< Type per slot (Neck, Bridge)
    std::array<QDoubleSpinBox*, 2> m_pickupPlacement{}; ///< Position per slot, mm from the bridge
    std::vector<std::size_t> m_waveguideOnly;      ///< Slots in `m_controls`: Cable
    QLabel* m_resonanceText = nullptr;                ///< „Resonance: neck ≈ 4.1 kHz · bridge ≈ 2.9 kHz"
};

}  // namespace lumi::loop
