/**
 * @file InstrumentEditor.hpp
 * @brief Loop: the instrument editor — the notes of a base above a
 *        keyboard, as a window of its own (docs/audio/Loop_Konzept.md §4f,
 *        stage 9b; sketch approved, Patrik S110)
 *
 * Opens via "Edit base" on an instrument clip. **Header:** base and number of
 * its clips, bars of the pattern, "Play pattern", the peak of the sum.
 * **Instrument row:** instrument, volume, pan, mute. **Grid:** on the left the
 * keyboard (A0 to C8, `kPitchMin` … `kPitchMax`), on the right the steps; a note is a
 * bar in the row of its pitch. Below it the volume per note.
 * **Strings (stage 23f; sketch approved, Patrik S133, S-U2 a):** if the
 * instrument carries a tuning, the instrument row has *String choice*, every
 * note shows its string, and below the grid a line explains the signs.
 * **Articulations (stage 24e; sketch approved, Patrik S134, S-W5 a):** below the
 * instrument row the pattern's *Strum* row (H).
 * **Lanes over time (stage 28d; sketch §1a approved, Patrik S140):** below it the
 * *Lanes* row — a check box per lane the instrument carries, plus *Tab*; in the grid
 * the shown lanes below the Strum lane.
 *
 * Like the drum editor it does not change the loop itself: it reports the new
 * version with `edited`, the loop panel executes it via Undo and gives
 * it back with `setLoop`.
 */
#pragma once

#include "loop/Info.hpp"  // CoreSwitch (34m-8)
#include "loop/Selection.hpp"
#include "loop/Editing.hpp"  // ClipPlace
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"  // LungsState (34m-10f-6c)
#include "loop/BowPlan.hpp"  // 36-8f
#include "loop/StringPlan.hpp"  // Grip (stage 23f)
#include "UI/widgets/Axis.hpp"  // Following the playhead
#include "InstrumentCore/ToneCore.hpp"  // PlayableKey (34m-9, NT1 a)

#include <QFont>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QWidget>

#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class IAudioEngine;
class QCheckBox;
class QContextMenuEvent;
class QHelpEvent;
class QMenu;
class QPainter;
class QComboBox;
class QLabel;
class QPushButton;
class QScrollBar;
class QSlider;
class QSpinBox;
class QDoubleSpinBox;
class QTimer;
class QToolButton;

namespace lumi::loop
{

class ChordWindow;
struct Chord;
class InstrumentCreator;
class InstrumentPalette;
class VoiceRow;
class StrumRow;
class GridRow;

/// The grid of the notes. It scrolls by itself — horizontally (long patterns) and
/// vertically (six octaves): keyboard, header and the row of the volumes
/// stay in place.
///
/// A click on a free position sets a note of one step; dragged to the right with the
/// button held it becomes longer. A note is made longer and shorter by dragging its
/// right edge, otherwise it is moved in time and pitch. Right click or Del
/// deletes. A click on a key requests its tone. In the bottom row the volume of the
/// notes that start at the step is dragged. It is reported on release, once.
class NoteGrid : public QWidget
{
    Q_OBJECT

public:
    explicit NoteGrid(QWidget* parent = nullptr);

    void setPattern(const Pattern& pattern, int beatsPerBar, int stepsPerBeat);
    [[nodiscard]] const Pattern& pattern() const { return m_pattern; }
    /// The playback marker: the step in the pattern (with a fraction); below zero = none.
    void setMarker(double step);
    /// Further positions in the pattern at which the composer plays this loop at the
    /// same time — the softer clips, paler (S130, decision Patrik W8 a).
    void setSecondaryMarkers(std::vector<double> steps);
    [[nodiscard]] const std::vector<double>& secondaryMarkers() const { return m_secondaryMarkers; }
    /// The selected note (slot in `pattern().notes`); -1 = none.
    [[nodiscard]] int selection() const;
    /// Delete the selected note — if several are marked, all of them.
    bool deleteSelection();

    // --- Several notes at once (stage 13c, sketch §4i) -----------------------
    // Marking is done with Shift+drag (a frame) and Ctrl+click (add or remove a
    // note); a click on a note marks only that one. If one of several marked
    // ones is dragged, all move along. A click into the row of bars
    // sets the insertion marker.
    [[nodiscard]] const std::vector<NotePlace>& marked() const { return m_markers; }
    [[nodiscard]] bool isMarked(const Note& note) const;
    void mark(const std::vector<NotePlace>& places);
    void toggleMark(NotePlace place);
    void markAll();
    void setInsertMarker(int step);
    [[nodiscard]] int insertMarker() const { return m_pasteButton; }
    /// Where **Play pattern** starts (decision Patrik B4 b, S124): a click into
    /// the row of bars sets it, Shift+click the insertion marker.
    void setPlayhead(int step);
    [[nodiscard]] int playhead() const { return m_playhead; }
    /// The time span Ctrl+C takes along (B3 a): the edges of the frame, with
    /// Ctrl+A the whole pattern; empty = the notes themselves (Ctrl+click).
    [[nodiscard]] std::optional<std::pair<int, int>> timeSpan() const;
    [[nodiscard]] bool hasCopy() const { return !m_copy.empty(); }
    bool copy();
    bool cutOut();
    /// Paste what was copied at the insertion marker, at its pitches; the
    /// marker moves on by the length pasted. The pasted notes are
    /// marked afterwards.
    bool paste();
    /// The same from a particular step on ("Paste here"); the marker stays.
    bool insertAt(int step);
    /// Paste the marked ones once more directly behind themselves.
    bool duplicate();
    /// Shift the marked ones; at the edge the whole selection stops
    /// (decision Patrik S113, V3 a). Several steps in a row start from
    /// the position the selection had at the first one.
    bool shift(int stepOffset, int pitchOffset);
    /// Shift the marked ones in time in a circle (Alt+arrow).
    bool rotate(int stepOffset);
    /// What did not quite fit at the last paste or rotation; empty = everything did.
    [[nodiscard]] const QString& message() const { return m_message; }
    /// The "Right-click deletes" check box (request by Patrik, S113): on = the
    /// right click on a note deletes it at once (it had always been like that since S110);
    /// off = it marks it and opens the menu that contains
    /// "Delete".
    void setRightClickDeletes(bool on) { m_rightClickDeletes = on; }
    [[nodiscard]] bool rightClickDeletes() const { return m_rightClickDeletes; }

    // --- Voices (31g; sketch approved, Patrik S304: HD2 a) --------------------
    // With *Voices* checked every note has the colour of its voice. Hidden notes are shown as a dashed
    // outline: they still sound, but cannot be hit, marked or changed — not even by another note
    // landing on them (then the message has a sentence on it). This is view only and is not in the file.
    /// Another pattern has been opened: everything visible, the check box on if it carries voices.
    void beginVoices();
    void setVoicesOn(bool on);
    [[nodiscard]] bool voicesOn() const { return m_voicesOn; }
    /// Visible or not per number (0 = notes without a voice).
    [[nodiscard]] const std::array<bool, kVoicesMax + 1>& voicesVisible() const { return m_voiceVisible; }
    void setVoiceVisible(int nr, bool visible);
    void showOnlyVoice(int nr);
    void showAllVoices();
    /// The voice new notes get; 0 = none. A hidden one becomes visible by this.
    void setActiveVoice(int nr);
    [[nodiscard]] int activeVoice() const { return m_activeVoice; }
    /// Is the note hidden?
    [[nodiscard]] bool covered(const Note& note) const;
    /// Mark all notes of the voice (it becomes visible).
    void markVoice(int nr);
    /// Give the marked notes this voice. false = nothing marked, it does not exist, or it changes nothing.
    bool setVoice(int nr);
    /// Create a voice (on request with the marked notes in it); its number, 0 = all of them exist already.
    int newVoice(const QString& name, bool withMarked = false);
    bool renameVoice(int nr, const QString& name);
    /// Remove the voice; its notes stay, without one.
    bool removeVoice(int nr);
    /// Ask for the name: `nr` 0 = for a new voice.
    void askVoiceName(int nr, bool withMarked = false);

    // --- Strings (stage 23f; sketch approved, Patrik S133: S-U2 a, S-U2b a) -----
    // If the instrument carries a tuning, every note shows the number of its string
    // (1 = the high one), one set by the user a pin before it, one that cannot be
    // fretted is hatched in red with "!"; the keys of the open strings
    // carry a dot. The menu of the notes has a String submenu.
    /// The strings of the instrument; empty = no strings, nothing of this visible.
    void setStrings(const StringSet& strings);
    [[nodiscard]] const StringSet& strings() const { return m_strings; }
    /// Per note of the pattern (in its order) the grip as chosen by the planning
    /// (`gripNotes`); without strings, only empty ones.
    [[nodiscard]] std::vector<Handle> grips() const;
    /// What a string is called (S-U2b a): the last one of the list is 1.
    [[nodiscard]] static int stringNumber(const StringSet& strings, int position) { return strings.count() - position; }
    /// Set the marked notes to this string (position in `StringSet::empty`),
    /// −1 = Auto. false = nothing marked, no strings, or it changes nothing.
    bool setString(int position);

    // --- Articulations (stage 24e; sketch approved, Patrik S134, S-W5 a) --------
    // I: the notes of a chord are shown shifted by their offset, a fine
    // line connects their onsets (the dot at the one struck first);
    // K: the articulations as abbreviations after the number of the string.
    /// The tempo of the loop: it turns the offset in ms into a distance.
    void setTempo(double bpm);
    /// Per note of the pattern (in its order) the stroke as set by the
    /// planning (`planStrokes`); without strings, only Down without an offset.
    [[nodiscard]] std::vector<StrokePlan> strokes() const;
    /// How far a note with this offset is shown to the right of its step, in pixels.
    [[nodiscard]] int offsetPixels(double offsetMs) const;
    /// The abbreviations of a note: PM (Palm mute), LR (Let ring), T (Tapping), ◇ (Harmonic).
    [[nodiscard]] static QString articulationAbbreviation(int articulations);
    /// J: the *Strum* lane between the row of bars and the notes (S-W14 a;
    /// only with strings) — at every step at which a note starts, an arrow
    /// (S-W15 a), gray from the hand, blue with a pin from the *strokes*, "≡" for
    /// Together, "T" where there are only taps. For a chord a click cycles through
    /// Follow hand → Down → Up → Together, for a single note Follow hand
    /// → Down → Up. false = no strings or no note at this step.
    bool toggleStroke(int step);
    /// L: in the menu of the notes the *Strum* submenu (for the steps at which
    /// marked notes are struck) and the check marks of the articulations (for the
    /// marked notes) — one step for Undo per choice. false = nothing
    /// marked, no strings, or it changes nothing.
    bool setStrokeKind(StrokeKind kind);
    /// *Spread...*: the distance between two strings for these chords; −1 = like the pattern.
    bool setStrokeSpread(double ms);
    /// If all marked notes carry the articulation, it goes away — otherwise all of them get it.
    bool toggleArticulation(int bit);
    // --- 34m-10h-4 (sketch approved, Patrik S296, XB2 a): slurred notes on a blown instrument ------
    // *Legato* is shown as an arc from note to note, *Soft tongue* as an arc with a tick and "ST", *Slide* as a line with
    // an arrow and "SL"; if a note does not slur in spite of its articulation (`slursWithReason`), there is a red "!"
    // before it, and the tooltip says why. The context menu offers *Tongued*, *Legato*, *Soft tongue*, *Slide* as a
    // choice; the keys L, T and S toggle the three on the marked notes.
    /// Does the instrument slur blown notes (`InstrumentInfo::isSlurring`)? Plus its sounding keys (empty = all).
    void setSlurs(bool on, std::vector<int> soundingKeys = {});
    [[nodiscard]] bool isSlurring() const { return m_slurs; }
    /// The slurs of the pattern as set by the planning, with the reason per note; empty if nothing wants to slur.
    [[nodiscard]] Slurs slurs() const;
    /// *Bind to the previous note*: `kLegato`, `kSoft`, `kSlide` or 0 (*Tongued*) on all marked notes; false =
    /// nothing marked, the instrument does not slur, or it changes nothing.
    bool setSlurKind(int bit);
    /// The tooltip of a note for this; empty if it does not want to slur.
    [[nodiscard]] QString slurText(int slot) const;
    /// What is written in the bar of a blown note: ST, SL, Gr, ↘, ↗ — and L only if the legato has no effect.
    [[nodiscard]] static QString brassAbbreviation(int articulations, bool slurred);
    // --- 37-8e (sketch approved, Patrik S326, RO24 a, RO25 a): a reed instrument ------------------------------------
    // The context menu offers *Tongue and sound* (*Staccato*, *Slap*, *Flutter tongue*, *Subtone*) and *Trill* (*None*, *Half
    // step above*, *Whole step above*, *Edit trill...*) between the binding and *Fall*, *Doit*, *Growl*. The note carries •, Slp,
    // Fl, Sub, tr ½ / tr 1; a trill whose upper key the instrument does not play gets the red "!", the tooltip says why.
    // 38-8 (sketch approved, Patrik S331, FL34 a, FL38 a): only what the instrument reads — a flute has no *Slap*, *Subtone* and *Growl*; bits of them
    // stay at the note without a sign. An organ has nothing of it, the menu says why.
    /// Which bits of `kBlown` and `kReedArticulations` and whether trills; `unshaped`: why none (`InstrumentInfo`).
    void setBlownWays(int ways, bool trills, const QString& unshaped = {});
    [[nodiscard]] int blownWays() const { return m_blownWays; }
    [[nodiscard]] bool playsTrills() const { return m_trills; }
    /// The trill of all marked notes, `semitones` above them; 0 = none. Rate and start of a trill already there stay.
    bool setTrill(int semitones);
    /// Rate and start of the trills among the marked notes.
    bool setTrillValues(double rate, double startS);
    /// What is written in the bar of such a note.
    [[nodiscard]] static QString reedAbbreviation(const Note& note, bool slurred);
    /// `tr ½`, `tr 1`; empty = none.
    [[nodiscard]] static QString trillAbbreviation(int semitones);
    /// Does the instrument play the upper key of its trill? True without a trill.
    [[nodiscard]] bool trillSounds(const Note& note) const;
    /// The hint line under the notes of a blown instrument; `lane`: what the ends of its line mean (flutes).
    [[nodiscard]] static QString hintOfBlown(int ways, const QString& lane = {});
    /// `slurText` and what stands in the way of the trill.
    [[nodiscard]] QString playingText(int slot) const;
    /// The name of an articulation in the menu: Palm mute, Let ring, Tapping, Harmonic.
    [[nodiscard]] static QString articulationName(int bit);
    /// The step under the point in the Strum lane at which a note starts; -1 = none.
    [[nodiscard]] int strumAt(QPoint place) const;
    /// Top edge of the Strum lane: directly below the row of bars (S-W14 a).
    [[nodiscard]] int strumTop() const { return kHeaderHeight; }
    /// The height of the Strum lane, on a bowed instrument of the Bow lane in its place (36-8f).
    [[nodiscard]] int strumHeight() const { return m_bow ? (m_bowVisible ? kBowHeight : 0) : m_strings.isStringInstrument() ? kStrumHeight : 0; }

    // --- 36-8f (sketch approved, Patrik S321: BO26 a, BO27 a): a bowed instrument -------------------------------------
    // The *Bow* lane shows per stroke its sign (down, up) and a line over its duration, a tremolo as a zigzag; grey from
    // itself, blue with a dot set by the user, a click goes on to the next choice. A note carries the number of its
    // string and Sp, Tr, CL, Pz, SL; an upright line in it shows where the bow turns; a red "!" says that something
    // does not work that way (`BowObstacle`), the tooltip why. The menu offers *Bowing*, *Bind to previous*, *Stroke* and
    // *String*, the keys L, S and P toggle Legato, Slide and Pizzicato.
    /// The bow of the instrument (`InstrumentInfo::bow`); empty = none.
    void setBow(std::optional<BowInfo> bow);
    [[nodiscard]] bool isBowed() const { return m_bow.has_value(); }
    void setBowVisible(bool visible);
    [[nodiscard]] bool bowVisible() const { return m_bowVisible; }
    /// The plan of the pattern at the tempo of the loop (`bowedClip`); empty without a bow.
    [[nodiscard]] const BowPlan& bowPlan() const;
    /// One stroke in the lane, from turn to turn.
    struct BowSection
    {
        int note = -1;  ///< the slot of the note with which the stroke starts (of several the longest)
        double from = 0.0, to = 0.0;  ///< steps
        bool up = false, set = false, tremolo = false;
    };
    [[nodiscard]] std::vector<BowSection> bowSections() const;
    /// The note whose stroke lies under the point in the lane; -1 = none.
    [[nodiscard]] int bowStrokeAt(QPoint place) const;
    /// Alternate, Down, Up in turn for the stroke that starts with this note.
    bool toggleBowStroke(int slot);
    /// On all marked notes: the way of bowing (a bit of `kBowStyles`, 0 = *Arco*), the slur (`kLegato`, `kSlide`, 0 = a
    /// new stroke), the stroke (`kDownBow`, `kUpBow`, 0 = alternating). false = nothing marked, no bow, no change.
    bool setBowStyle(int bit);
    bool setBowSlur(int bit);
    bool setBowStroke(int bit);
    [[nodiscard]] static QString bowStyleName(int bit);
    /// What is written in the bar after the string: Sp, Tr, CL, Pz, SL — and L only if the legato has no effect.
    [[nodiscard]] static QString bowAbbreviation(int articulations, bool slurred);
    /// Why the note carries a red "!"; empty = it does not.
    [[nodiscard]] QString bowObstacle(int slot) const;
    /// The tooltip of a note and of its stroke.
    [[nodiscard]] QString bowText(int slot) const;
    [[nodiscard]] QString strokeText(int slot) const;

    // --- Tab lines (stage 26c; sketch approved, Patrik S137, S-T5 a A, B, F) --
    // Between the Strum lane and the notes one line per string, the highest at the top;
    // on the left number and tone of the open string. At every note the fret number (without
    // frets the tone name), a pale line shows the duration. A click on a line sets
    // the tab marker; a typed number sets a fret there (two digits shortly after
    // one another: two-digit). Dragging a number to another line: the same
    // tone on the other string. Only with strings, and as long as *Tab* is checked.
    /// The *Tab* check box (F): show the lines or not.
    void setTabOn(bool on);
    [[nodiscard]] bool tabOn() const { return m_tabOn; }
    [[nodiscard]] int tabTop() const { return lanesTop() + lanesHeight(); }
    [[nodiscard]] int tabHeight() const
    {
        return m_strings.isStringInstrument() && m_tabOn ? m_strings.count() * kTabRow + 2 * kTabMargin : 0;
    }
    /// The middle of the line of a string (position in `StringSet::empty`); the highest at the top.
    [[nodiscard]] int tabLineY(int position) const
    {
        return tabTop() + kTabMargin + (m_strings.count() - 1 - position) * kTabRow + kTabRow / 2;
    }
    /// The string (position) under `y` in the tab lines; -1 = none.
    [[nodiscard]] int tabStringAt(int y) const;
    /// The note whose number is under the point (slot in `pattern().notes`); -1 = none.
    [[nodiscard]] int tabNoteAt(QPoint place) const;
    /// The tab marker: a typed fret lands there. Step -1 = none.
    void setTabMarker(int step, int position);
    [[nodiscard]] int tabStep() const { return m_tabStep; }
    [[nodiscard]] int tabString() const { return m_tabString; }
    /// B: set the fret `fret` at the tab marker — if there already is a note on
    /// this string, it gets it; otherwise a new note of one step. The
    /// string is then set at the note (S-M2 a). false = no marker, outside the
    /// frets or the tones, or the same tone already sounds there.
    bool setFret(int fret);
    /// B: put a note on another string (the same tone). false = it changes nothing.
    bool placeOnString(int slot, int position);
    /// D (stage 26e-2, S-T5 a, S-T8 a): set a chord diagram at the step `step` — every
    /// note on its string, one step long (like a typed number, B). Whatever lies at
    /// this step on a string of the chord diagram or plays one of its tones
    /// gives way; the new notes are marked afterwards. One step for Undo.
    /// false = outside the pattern, or the chord diagram does not fit. A voicing
    /// (stage 26f, S-T14 a) sets its lowest tone to `reference`, without strings.
    bool setChord(const Chord& placement, int step, int reference = 0);
    /// What is written at a note in the tab lines: the fret — without frets the
    /// tone name, "!" if it cannot be fretted.
    [[nodiscard]] QString tabText(int slot) const;
    /// Where the amount of a bend is written in the tab lines: above the arrow to the right of the number.
    /// Empty if the note carries no bend — or if another number would be there
    /// (finding S137, short notes): then only the tooltip of the note names it.
    [[nodiscard]] QRect tabBendField(int slot) const;
    // --- Legato, Slide, Bend (stage 26d; S-L3 a A–G, S-T5 a C, E) --------------
    // The check marks *Legato (hammer-on / pull-off)* and *Slide* in the menu (E) set the
    // bits on the marked notes (they exclude each other); shown as an arc with h/p,
    // as a slanted line with an arrow (piano roll) or "/" (tab); without a previous note on the
    // string a red "!". The bend (D, F, G) as a curve in the note up to the tone
    // reached, the target dashed, labelled in whole tones; in the tab lines an arrow.
    /// F: the template for the marked notes — with their amount, "full" without a bend;
    /// `None` takes it away.
    bool setBendTemplate(BendTemplate kind);
    /// F: the amount of the bend of the marked notes: a template keeps its shape,
    /// an own curve is stretched, without a bend it becomes a *Bend*.
    bool setBendHeight(double semitones);
    /// G: the curve for the marked notes (Edit bend...).
    bool setBend(std::vector<BendPoint> points);
    /// The amounts the Bend menu offers, in semitones (½, full, 1½, 2).
    [[nodiscard]] static const std::vector<double>& bendHeights();
    /// The name of a template in the menu.
    [[nodiscard]] static QString bendTemplateName(BendTemplate kind);
    static constexpr int kTabRow = 14;  ///< per string
    static constexpr int kTabMargin = 4;    ///< top and bottom
    /// How long after a digit the next one still counts towards the same fret (two-digit).
    static constexpr int kTabDigitMs = 800;

    // --- Lanes over time (stage 28d; sketch §1a, SK1 a, SK2 a) ------------
    // Below the Strum lane (or the row of bars) one strip per shown lane:
    // Sustain, Sostenuto, Expression, Vibrato, Pitch, then the switches of the pattern.
    // On the left the abbreviation (the full name in the tooltip). Pedals and switches as an area
    // from the bottom, Expression, Vibrato and Pitch as a curve with points, Pitch around a
    // centre line; an empty lane dashed with "Instrument default". A click sets
    // a point on the step (freely with Alt) and keeps dragging it, a point can be
    // dragged (between its neighbours), a double click takes it away; in the menu
    // *Delete point* and *Clear lane*. One step for Undo per drag.
    /// One lane of the strip: a control lane — or with `switchControl` a switch by its name.
    struct StripLane
    {
        ControlLane controller = ControlLane::Sustain;
        QString switchControl;  ///< empty = the control lane
        /// GS-5-3 (GS15 a): the *Pedals* row of the harp — the seven switches `pedalC` … `pedalB` as one diagram
        bool pedals = false;
        /// 34m-10e (AT3-1 a, sketch S280): a line of the core by its name (`breath`, `lip`); empty = none
        QString line;

        [[nodiscard]] bool operator==(const StripLane&) const = default;
    };
    /// Which control lanes the instrument carries (`carriesLane`), how far Pitch
    /// reaches (`instrumentPitchRangeHt`; the lane shows ± that much, 0 = 2) and the depth of the layer's
    /// vibrato (the default of the Vibrato lane, SV1 a; `vibratoCent`).
    void setCarriedLanes(const std::array<bool, kControlLanes>& carries, double instrumentPitchRangeHt, double vibratoCent = 0.0);
    /// The default of a lane (SV1 a): it applies up to the first point and is shown dashed at its height.
    [[nodiscard]] double defaultOfLane(const StripLane& lane) const;
    /// SPT-2 (§4q): the jump whose vertical line lies under the place (the first of its two points); -1 = none.
    [[nodiscard]] int jumpLineAt(int nr, QPoint place) const;
    /// Shift+click on a point: it becomes a jump, the second point at the same position with `value`. false = it
    /// changes nothing (already a jump, a switch, the same value).
    bool setJump(const StripLane& lane, int index, double value);
    /// Double click on a point: its value. false = it changes nothing.
    bool setLaneValue(const StripLane& lane, int index, double value);
    /// What the mouse does at this place in the lanes — the hint line (§4q); empty = not in the lanes.
    [[nodiscard]] QString laneGesture(QPoint place) const;
    [[nodiscard]] bool carries(ControlLane lane) const { return m_carries[static_cast<std::size_t>(lane)]; }
    /// The lanes the *Lanes* row offers: the carried ones and those that carry values
    /// (they only sound where the instrument carries them), then the switches of the pattern.
    [[nodiscard]] std::vector<StripLane> offeredLanes() const;
    /// SK1 a: showing and hiding is view only.
    void setLaneVisible(const StripLane& lane, bool visible);
    [[nodiscard]] bool laneVisible(const StripLane& lane) const;
    /// SK1 a when opening a pattern: the lanes with values on, the others off.
    void showLanesWithValues();
    [[nodiscard]] std::vector<StripLane> visibleLanes() const;
    [[nodiscard]] bool hasValues(const StripLane& lane) const;
    /// SK2 a: the abbreviation in the left column (Sus, Sost, Expr, Vib, Pitch; for a switch
    /// the first six characters of its name) and the full name.
    [[nodiscard]] static QString laneAbbreviation(const StripLane& lane);
    [[nodiscard]] static QString laneName(const StripLane& lane);
    [[nodiscard]] int lanesTop() const { return strumTop() + strumHeight(); }
    [[nodiscard]] int lanesHeight() const { return static_cast<int>(visibleLanes().size()) * kLaneHeight; }
    [[nodiscard]] int laneTop(int nr) const { return lanesTop() + nr * kLaneHeight; }
    /// The lane (slot in `visibleLanes`) under `y`; -1 = none.
    [[nodiscard]] int laneAt(int y) const;
    /// The limits of a lane's values as it is drawn.
    [[nodiscard]] std::pair<double, double> laneRange(const StripLane& lane) const;
    [[nodiscard]] int yOfValue(int nr, double value) const;
    /// The value under `y` in lane `nr`, within its limits (a switch: 0 or 1).
    [[nodiscard]] double valueAt(int nr, int y) const;
    /// The position under `x` in steps: rounded to the nearest step, `free` with a fraction.
    [[nodiscard]] double positionAt(int x, bool free) const;
    [[nodiscard]] int xOfPosition(double position) const
    {
        return kKeyboardWidth + static_cast<int>(std::lround(position * m_stepWidth)) - m_rollX;
    }
    /// The point of lane `nr` under the place (up to `kPointCatch` pixels off); -1 = none.
    [[nodiscard]] int lanePointAt(int nr, QPoint place) const;
    /// Set a point — at the same position it replaces the old one. false = it changes nothing.
    bool setLanePoint(const StripLane& lane, LanePoint point);
    bool deleteLanePoint(const StripLane& lane, int index);
    /// *Clear lane*: all points of the lane gone. false = it was empty.
    bool clearLane(const StripLane& lane);
    /// A value of the lane as text: pedals in percent, Expression with the level in dB
    /// (SK9 a), Vibrato in cents, Pitch in semitones, a switch on/off.
    [[nodiscard]] static QString valueText(const StripLane& lane, double value);
    static constexpr int kLaneHeight = 36;  ///< per shown lane
    static constexpr int kPointCatch = 6;   ///< how close the mouse catches a point

    // --- The pedals of the harp (GS-5-3; sketch approved, Patrik S258: GS15 a, GS15-1 a) ---------
    // If the instrument carries a pedal mechanism, the *Lanes* row offers a *Pedals* lane: at every
    // change position the harp diagram (left D C B, right E F G A; top ♭, middle ♮, bottom ♯), what
    // changes there in blue and as text beside it. A click opens `harpPedalsDialog` (seven pedals
    // with three positions each, *Suggest from notes*, *Remove change*). A note that is not playable
    // under the diagram at its start is marked red. In the file seven switch lanes; before the
    // first point of a pedal the position in the parameter table applies (like `switchesAtOnset`).
    /// The diagram of the parameter table (C D E F G A B, −1 … 1); empty = no pedal mechanism, no lane.
    void setHarpPedals(std::optional<std::array<int, 7>> table);
    // --- 34m-8 (sketch approved, Patrik S271): switches of the core and blown articulation ---------
    // The *Lanes* row offers every switch of the core, even without points (except the pedals of the harp, which
    // have their own row), drawn as steps in the range of the parameter table; a lane with names of the steps
    // (`mute`) shows them as text, an integer one without names the number, any other hundredths.
    void setCoreSwitches(std::vector<CoreSwitch> switchControl);
    // --- 34m-10e (AT3-1 a, sketch approved, Patrik S280): lines of the core ---------------------------------
    // The *Lanes* row offers every line of the core (for brass `breath` and `lip`), even without points, after the
    // control lanes and before the switches; drawn as a line like Expression, in the range of the core, before the
    // first point the default dashed; a line in cents with a centre line at 0. The first point creates the lane
    // in the pattern (as for a switch of the core).
    void setCoreLines(std::vector<CoreLineSpec> lines);
    [[nodiscard]] const CoreLineSpec* coreLineOf(const QString& name) const;
    // --- S304 (31g, RG1 a, RG2 a; sketch approved, Patrik S304): registers and manuals of the harpsichord ----------
    // The registers are in the *Lanes* row after the other lanes in a fixed order (8' back, 8' front, 4',
    // Coupler, Buff stop), with a separator before them. A note on the upper manual carries a "U" and a light border; one
    // at which no register of its manual plucks is shown dashed. The context menu offers *Manual*: *Lower*, *Upper*.
    [[nodiscard]] bool hasTwoManuals() const;
    /// Is the lane a register, the coupler or the buff stop? Its slot in the fixed order, −1 = no.
    [[nodiscard]] static int registerSlot(const StripLane& lane);
    /// Put the marked notes on the upper or lower manual. false = nothing marked, no second manual, no change.
    bool setManual(bool top);
    /// Does at least one register of its manual pluck at the note (slot in `pattern().notes`)? Always, without two manuals.
    [[nodiscard]] bool registerOn(int slot) const;
    /// Tone, manual and whether the note stays silent, in words; empty without a note or without two manuals.
    [[nodiscard]] QString manualText(int slot) const;
    /// A value of the lane as text, with the switches of the core (names of the steps, range); otherwise like `valueText`.
    [[nodiscard]] QString laneValueText(const StripLane& lane, double value) const;
    [[nodiscard]] bool hasHarpPedals() const { return m_pedalTable.has_value(); }
    /// The names of the seven switches in the order C D E F G A B.
    [[nodiscard]] static const std::array<QString, 7>& pedalNames();
    /// The setting of all pedals at `position` (the last point before or at it, otherwise the parameter table).
    [[nodiscard]] std::array<int, 7> pedalState(double position) const;
    /// The positions at which at least one pedal carries a point, ascending.
    [[nodiscard]] std::vector<double> pedalChanges() const;
    /// This diagram at `position`: per pedal a point where it differs from the state before; one that
    /// no longer changes anything is dropped. One step for Undo; false = it changes nothing.
    bool setPedalChange(double position, const std::array<int, 7>& diagram);
    /// *Remove change*: all points at `position`. false = there was none.
    bool removePedalChange(double position);
    /// *Suggest from notes*: a diagram under which the notes from `position` up to the next change
    /// are playable (`suggestedPedals`, the fewest pedals other than ♮).
    [[nodiscard]] std::array<int, 7> pedalSuggestion(double position) const;
    /// Is the note (slot in `pattern().notes`) playable under the diagram at its start? A
    /// flageolet takes the string an octave lower. Always, without pedals.
    [[nodiscard]] bool pedalPlayable(int slot) const;
    /// Since 34m-9 (NT1 a, sketch S273): the keys the instrument plays (`corePlayableKeys`; empty = all). The
    /// rows of the others are hatched, their keys gray; a note there is outlined in red with "!" (like GS15 a).
    void setPlayable(std::vector<lumi::core_models::PlayableKey> keys);
    [[nodiscard]] const std::vector<lumi::core_models::PlayableKey>& playable() const { return m_playable; }
    /// Does the key sound? Without a specification, every one does.
    [[nodiscard]] bool keySoundsHere(int height) const;
    /// The tooltip of a note on a silent key, with the two nearest playable ones (empty if it sounds).
    [[nodiscard]] QString mutedHint(int height) const;
    /// The change whose diagram is under `x`; without one, the step under `x`. −1 = none.
    [[nodiscard]] double pedalPositionAt(int x) const;
    static constexpr int kPedalWidth = 64;  ///< the width of a diagram (four steps without zoom)

    // --- Scrolling ---------------------------------------------------------------
    void setScroll(int x, int y);
    [[nodiscard]] int rollX() const { return m_rollX; }
    /// The playback marker in steps of the pattern; -1 = none.
    [[nodiscard]] double marker() const { return m_marker; }
    [[nodiscard]] int rollY() const { return m_rollY; }
    /// How far it can be scrolled (0 = everything is visible).
    [[nodiscard]] int rollXMax() const;
    [[nodiscard]] int rollYMax() const;
    /// Width and height of the excerpt in which the notes lie.
    [[nodiscard]] int viewWidth() const { return width() - kKeyboardWidth; }
    [[nodiscard]] int viewHeight() const { return loudnessTop() - gridTop(); }
    /// Scroll so that this pitch is in the middle.
    void showPitch(int height);

    // --- Zoom (decision Patrik E-Z1 a, S135) — the same gestures as the timeline (S102) --
    // Ctrl+wheel zooms the time, Alt+wheel the height of the rows, Ctrl+Alt+wheel both, around the
    // position under the mouse; factor and limits of the height from `lumi::ui::Axis`.
    // "Fit" (`fitTo`): the whole pattern in width, the notes in height.
    static constexpr double kStepWidthMin = 4.0;   ///< how narrow a step gets at most
    static constexpr double kStepWidthMax = 96.0;  ///< and how wide
    /// The width of a step and the height of a row as currently set by the zoom.
    [[nodiscard]] int stepWidth() const { return static_cast<int>(m_stepWidth + 0.5); }
    [[nodiscard]] int rowHeight() const { return kRowHeight * m_rowPercent / 100; }
    [[nodiscard]] int rowPercent() const { return m_rowPercent; }
    /// Zoom the time: `factor` above 1 = in; the step under `fixedX` stays in place.
    void zoomTime(double factor, int fixedX);
    /// The height of the rows in percent (`Axis::kPitchMin` … `kPitchMax`); the
    /// pitch under `fixedY` stays in place, -1 = the top edge of the notes.
    void setRowPercent(int percent, int fixedY = -1);
    /// **Fit:** the whole pattern in width, the notes in height (without notes:
    /// 100 % around C4).
    void fitTo();
    /// Does the zoom differ from the normal size (16 px per step, 100 %)?
    [[nodiscard]] bool zoomChanged() const { return stepWidth() != kStepWidth || m_rowPercent != 100; }

    // --- Geometry (also for tests) ------------------------------------------
    static constexpr int kKeyboardWidth = 44;  ///< the keyboard on the left
    static constexpr int kHeaderHeight = 18;     ///< the row with the bars
    static constexpr int kRowHeight = 14;   ///< per pitch, without zoom
    static constexpr int kStepWidth = 16;  ///< without zoom
    static constexpr int kLoudnessHeight = 56;     ///< the volume per note, at the bottom
    static constexpr int kStrumHeight = 20;    ///< Stage 24e (J, S-W14 a): the Strum lane below the header, only with
                                               ///< strings
    static constexpr int kBowHeight = 24;    ///< 36-8f: the Bow lane in its place
    static constexpr int kEdge = 5;          ///< the minimum width of the handle at the end of a note
    static constexpr int kEdgeMax = 9;       ///< and the maximum (a third of the note, in between)
    /// Is `x` on the handle at the end of this note? Its length is dragged there;
    /// the mouse cursor shows it.
    [[nodiscard]] bool atEdge(const Note& note, int x) const;
    [[nodiscard]] int xFromStep(int step) const { return kKeyboardWidth + step * stepWidth() - m_rollX; }
    /// The step under `x`; -1 = none (the keyboard, behind the end).
    [[nodiscard]] int stepAt(int x) const;
    [[nodiscard]] int yOfPitch(int height) const { return gridTop() + (kPitchMax - height) * rowHeight() - m_rollY; }
    /// Top edge of the notes: below the row of bars, (with strings) the Strum lane, the
    /// shown lanes (stage 28d), the tab lines and (34m-10f-6b) the *Breath marks* lane.
    [[nodiscard]] int gridTop() const { return breathTop() + breathHeight(); }

    // --- 34m-10f-6b (sketch AZ1-S a): the *Breath marks* lane, narrow above the notes -----------------
    // Only for an instrument that breathes. A breath mark as a comma "," at its position, its duration beside it.
    // A click creates one (on the step, freely with Alt) and keeps dragging it, a mark can be
    // dragged, a double click sets the duration, a right click deletes. One step for Undo per drag. The part
    // of a note that a mark shortens is dashed (the note itself stays, AZ1 a).
    void setBreathes(bool on);
    [[nodiscard]] bool breathes() const { return m_breathes; }
    [[nodiscard]] int breathTop() const { return tabTop() + tabHeight(); }
    [[nodiscard]] int breathHeight() const { return m_breathes ? kBreathHeight : 0; }
    /// The mark under the place (slot in `timeLanes.breath`, up to `kPointCatch` off); -1 = none.
    [[nodiscard]] int breathMarkAt(QPoint place) const;
    /// The duration of a mark in seconds (`kBreathDurationMinS` … `kBreathDurationMaxS`). false = it changes nothing.
    bool setBreathDuration(int index, double seconds);
    /// 34m-10f-8 (EA1 a): duration and amount (share of the supply, `kBreathAmountMin` … 1) of a mark in one step for Undo.
    /// false = it changes nothing.
    bool setBreathMark(int index, double seconds, double amount);
    bool deleteBreathMark(int index);
    /// Where the note (slot in `pattern().notes`) ends in the first pass, in steps, according to the breath marks
    /// (`breathMs` without a tempo lane); without marks its end.
    [[nodiscard]] double breathEndOf(int slot) const;
    static constexpr int kBreathHeight = 18;

    // --- 34m-10f-6c (sketch AZ1-S a): the *Lungs* lane ----------------------------------------------------------
    // The supply in the first pass of the reference clip as a line from 0 to the full supply (scale on the left, the full
    // supply dashed as the upper limit): it falls during every note, rises at breath marks and gaps, red where it is
    // empty. The note at which it runs out is red, its silent rest dashed. *Lungs* off: grayed out. The levels are
    // computed by the editor on a thread of its own (`lungsStatesInClip`) and passed here.
    struct LungsDisplay
    {
        bool on = false;
        double full = kLungsDefaultL;
        std::vector<LungsState> states;  ///< per note of the pattern (first pass), in the order of the notes
        std::vector<int> ends;            ///< plus `lungsInClip`: −1 sounds in full, 0 silent, otherwise milliseconds
    };
    void setLungsDisplay(LungsDisplay display);
    [[nodiscard]] const LungsDisplay& lungsDisplay() const { return m_lungs; }
    /// Where the note ends because the supply is empty, in steps; its own end if the lungs do not end it.
    [[nodiscard]] double lungsEndOf(int slot) const;
    /// Does the supply run out at this note?
    [[nodiscard]] bool lungsEmptyAt(int slot) const;
    /// The supply in litres at the position (in steps), as the lane shows it; −1 without a display.
    [[nodiscard]] double airSupplyAt(double position) const;
    [[nodiscard]] int yOfLiters(double liters) const;
    static constexpr int kLungsHeight = 56;
    /// The pitch under `y`; -1 = none (the header, the row of the volumes).
    [[nodiscard]] int pitchAt(int y) const;
    /// Top edge of the row with the volume per note.
    [[nodiscard]] int loudnessTop() const { return height() - kLoudnessHeight - lungsHeight(); }
    /// 34m-10f-6c: the *Lungs* lane at the very bottom, below the volume per note.
    [[nodiscard]] int lungsTop() const { return height() - lungsHeight(); }
    [[nodiscard]] int lungsHeight() const { return m_breathes ? kLungsHeight : 0; }
    /// The note under the point (slot in `pattern().notes`); -1 = none.
    [[nodiscard]] int noteAt(QPoint place) const;
    [[nodiscard]] QSize sizeHint() const override { return {kKeyboardWidth + 64 * kStepWidth, 420}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {kKeyboardWidth + 8 * kStepWidth, 200}; }

Q_SIGNALS:
    /// The notes have changed: the pattern afterwards and a word for Undo.
    void changed(const lumi::loop::Pattern& fresh, const QString& what);
    /// A key of the keyboard has been clicked.
    void toneRequested(int height);
    /// The wheel has scrolled (the scroll bars of the window follow).
    void scrolled();
    /// Marks, insertion marker or message have changed.
    void selectionChanged();
    /// A click into the row of bars has set the playhead (B4 b).
    void playheadSelected(int step);
    /// SPT-2 (§4q): the gesture under the mouse in the lanes has changed (empty = outside).
    void gestureChanged(const QString& text);
    /// S304: the note under the mouse with its manual (`manualText`); empty = none.
    void manualChanged(const QString& text);
    /// 31g: voices, their view or the voice for new notes have changed.
    void voicesChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    /// Stage 28d: a double click on a point of a lane takes it away.
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    /// D (stage 26e-2): a chord diagram from the *Chords* window — it lands at the step
    /// under the mouse, in the tab lines and the piano roll.
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    /// The tooltip of a note: its string and its fret — or why it cannot be fretted.
    bool event(QEvent* event) override;

private:
    [[nodiscard]] int steps() const { return m_pattern.bars * m_beats * m_perBeat; }
    [[nodiscard]] bool occupied(int step, int height, int except) const;
    void dragAt(QPoint place);

    Pattern m_pattern;
    int m_beats = 4;
    int m_perBeat = 4;
    double m_marker = -1.0;
    std::vector<double> m_secondaryMarkers;  ///< W8 a: the paler markers
    int m_rollX = 0;
    int m_rollY = 0;
    /// The selected note, recognized by its onset (the slots change when
    /// sorting); step -1 = none.
    int m_selectionStep = -1;
    int m_selectionPitch = -1;

    /// What the pressed mouse is doing right now.
    enum class Drag
    {
        None,
        Length,       ///< the right edge of the selected note
        Move,  ///< the selected note in time and pitch
        Loudness,         ///< the volume of the notes under the mouse
        Frame,       ///< with Shift: a frame that marks notes
        Group,       ///< several marked notes together in time and pitch
        TabString,     ///< Stage 26c: a number in the tab lines to another string
        LanePoint,    ///< Stage 28d: a point of a lane over time
        LaneHandle,    ///< SPT-2: a handle of a jump, only vertically
        LaneJump,   ///< SPT-2: the line of a jump, both points horizontally
        Breath,         ///< 34m-10f-6b: a breath mark
    };
    // --- 31g: the voices (InstrumentEditorVoices.cpp)
    bool m_voicesOn = false;
    int m_activeVoice = 0;
    std::array<bool, kVoicesMax + 1> m_voiceVisible = [] {
        std::array<bool, kVoicesMax + 1> all{};
        all.fill(true);
        return all;
    }();
    [[nodiscard]] bool voicesColored() const;
    [[nodiscard]] int voiceForNew();
    [[nodiscard]] bool hiddenStay(const Pattern& previous, const Pattern& fresh) const;
    void reportHidden();
    void voiceViewChanged();
    void applyVoices(const Pattern& fresh, const QString& what);
    void addVoiceMenu(QMenu& menu);
    void addManualMenu(QMenu& menu);  // S304
    void drawHidden(QPainter& p);
    bool m_breathes = false;   ///< 34m-10f-6b: the Breath marks lane is shown
    LungsDisplay m_lungs;  ///< 34m-10f-6c
    void drawLungs(QPainter& p);
    [[nodiscard]] double stepsPerMs() const;
    int m_breathIndex = -1;   ///< the dragged mark
    void drawBreath(QPainter& p);
    void askBreathDuration(int index);
    [[nodiscard]] QString breathGesture(QPoint place) const;
    [[nodiscard]] bool isLaneDrag() const
    {
        return m_drag == Drag::LanePoint || m_drag == Drag::LaneHandle || m_drag == Drag::LaneJump;
    }
    /// Apply a change of its own: show it, set the marks, report it.
    /// false = it would have changed a hidden note (31g): nothing happens, the message says so.
    bool apply(const Pattern& fresh, const std::vector<NotePlace>& markers, const QString& what);
    bool moveMarked(int stepOffset, int pitchOffset, bool wrapAround);
    /// Put the marks in order: what no longer exists is dropped;
    /// the selected note is among them.
    void alignMarkers();
    /// The note exists, and it is not hidden (31g).
    [[nodiscard]] bool markable(NotePlace place) const;
    void setMessage(const NoteRemainder& rest);
    /// Step and pitch under the point, also outside the grid.
    [[nodiscard]] int stepUnder(int x) const;
    [[nodiscard]] int pitchUnder(int y) const;
    bool m_rightClickDeleted = false;  ///< the right click has just deleted a note: no menu on top of that
    bool m_rightClickDeletes = false;

    std::vector<NotePlace> m_markers;
    std::vector<NotePlace> m_markersBefore;  ///< the marks at the press
    std::optional<std::pair<int, int>> m_timeSpanBefore;  ///< the time span at the press (Ctrl+frame extends it)
    /// B3 a: the time span of the frame — it applies as long as exactly these notes are marked.
    std::optional<std::pair<int, int>> m_timeSpan;
    std::vector<NotePlace> m_timeSpanMarkers;
    QPoint m_frameStart;
    QRect m_frame;          ///< the frame while it is being dragged
    bool m_clickCollects = false;  ///< the press hit one of several marked ones: without a drag only that one stays
    int m_grabPitch = 0;    ///< when dragging the group: the pitch under the mouse at the press
    int m_grabPosition = 0;   ///< and the step
    int m_goodStep = 0;    ///< the last offset of the group that had room
    int m_goodPitch = 0;
    int m_pasteButton = 0;
    int m_playhead = 0;  ///< B4 b
    NoteCopy m_copy;
    QString m_message;
    // several arrow keys in a row: computed from the state at the first press
    Pattern m_moveBase;
    std::vector<NotePlace> m_movePlaces;
    Pattern m_moveResult;
    std::vector<NotePlace> m_moveMarkers;
    int m_moveStep = 0;
    int m_dragPitch = 0;
    bool m_moveWrapAround = false;
    bool m_moveValid = false;
    Drag m_drag = Drag::None;
    int m_grabStep = 0;  ///< when moving: how far behind the onset the note was grabbed
    Pattern m_beforeDrag;
    bool m_new = false;      ///< the drag started with a new note
    int m_key = -1;        ///< the key of the keyboard that is pressed right now; -1 = none
    /// Set the mouse cursor: at the edge of a note the double arrow, on it
    /// the cross, on the keyboard the hand.
    void showCursor(QPoint place);
    StringSet m_strings;  ///< Stage 23f: the strings of the instrument; empty = none
    std::vector<lumi::core_models::PlayableKey> m_playable;  ///< 34m-9 (NT1 a): empty = every key sounds
    double m_bpm = 120.0;  ///< Stage 24e: for the offset of the chord notes
    double m_stepWidth = kStepWidth;  ///< E-Z1 a: the zoom of the time (with a fraction so that it does not drift)
    int m_rowPercent = 100;                ///< E-Z1 a: the zoom of the height
    int m_wheelRest = 0;  ///< what of the mouse wheel did not add up to a whole detent yet (height zoom)
    /// Grips and strokes per note in the order of the pattern — planned on
    /// a sorted copy (during a drag the pattern is not sanitized).
    void plane(std::vector<Handle>* grips, std::vector<StrokePlan>* strokes) const;
    /// The steps at which marked notes are struck, once each, ascending.
    [[nodiscard]] std::vector<int> markedSteps() const;
    /// *Spread...*: the dialog `strumSpreadQuestion` (via `executeDialog`).
    void askSpread(double defaultValue);
    // --- Stage 26c: the tab lines
    bool m_tabOn = true;
    int m_tabStep = -1;   ///< the tab marker; -1 = none
    int m_tabString = -1;
    int m_tabTarget = -1;      ///< when dragging a number: the string under the mouse
    int m_tabDigit = -1;    ///< the digit typed last at this marker; -1 = none
    qint64 m_tabDigitTime = 0;
    /// G: *Edit bend...* — the dialog `bendDialog` (via `executeDialog`).
    void askBend();
    /// The marked notes with this change, one step for Undo; false = it changes nothing.
    bool changeMarked(const std::function<void(Note&)>& change, const QString& what);
    /// … on any instrument.
    bool changeMarkedNotes(const std::function<void(Note&)>& change, const QString& what);
    /// 37-8e: *Edit trill...* — the dialog `trillDialog` (via `executeDialog`).
    void askTrill();
    void addReedMenu(QMenu& menu);
    /// Draw the tab lines (from `paintEvent`).
    void drawTab(QPainter& p, const std::vector<Handle>& grips, const std::vector<StrokePlan>& strokes);
    /// The smaller font of the tab lines.
    [[nodiscard]] QFont tabFont() const;
    /// Per note the field of its number in the tab lines; empty = it is on no string.
    [[nodiscard]] std::vector<QRect> tabFields(const std::vector<Handle>& grips,
                                               const std::vector<StrokePlan>& strokes) const;
    /// The field of the bend amount of note `slot` (see `tabBendField`) for these fields.
    [[nodiscard]] QRect bendField(std::size_t slot, const std::vector<QRect>& fields) const;
    // --- Stage 28d: the lanes over time (InstrumentEditorLanes.cpp)
    std::array<bool, kControlLanes> m_carries{true, true, true, true, true};
    double m_pitchRange = kPitchSemitonesMax;
    double m_vibratoDefault = 0.0;  ///< SV1 a: the depth of the layer's vibrato in cents
    QString m_gesture;                ///< SPT-2: the most recently reported gesture under the mouse
    std::array<bool, kControlLanes> m_controllerVisible{};
    std::vector<QString> m_switchesVisible;  ///< the shown switches, by name
    std::vector<QString> m_linesVisible;    ///< 34m-10e: the shown lines of the core, by name
    std::vector<CoreLineSpec> m_coreLines;  ///< 34m-10e: the lines of the core
    StripLane m_laneDrag;                    ///< when dragging a point: its lane
    int m_laneIndex = -1;                     ///< and its slot in it
    /// The points of a lane in the pattern; nullptr = a switch or a line the pattern does not carry.
    [[nodiscard]] static std::vector<lumi::loop::LanePoint>* pointsOf(Pattern& pattern, const StripLane& lane);
    [[nodiscard]] static const std::vector<lumi::loop::LanePoint>* pointsOf(const Pattern& pattern, const StripLane& lane);
    /// Put a point into the pattern without reporting (at the same position it replaces the
    /// old one); its slot in the lane, -1 = not possible.
    int placeLanePoint(const StripLane& lane, lumi::loop::LanePoint point);
    /// Drag the grabbed point to this position: between its neighbours, in the pattern — as the handle of a jump
    /// only vertically, as the line of a jump both points horizontally (SPT-2).
    void dragLanePoint(QPoint place, bool free);
    /// Create a jump without reporting: the second point at the same position; its slot, -1 = not possible.
    int placeJump(const StripLane& lane, int index);
    /// The field for the value of a point (double click, §4q; `executeDialog`: can be queried in tests).
    void askLaneValue(const StripLane& lane, int index);
    /// Report a change to the lanes (one step for Undo).
    void reportLanes(const QString& what);
    /// Draw the lanes (from `paintEvent`).
    void drawLanes(QPainter& p);
    /// Tooltip, menu and cursor in the lanes; false = the place is not in them.
    bool laneTooltip(const QHelpEvent& help);
    bool laneMenu(const QContextMenuEvent& event);
    // --- GS-5-3: the pedals of the harp
    std::optional<std::array<int, 7>> m_pedalTable;
    // --- 34m-8: the switches of the core, the blown articulation
    std::vector<CoreSwitch> m_coreSwitches;
    int m_blownWays = 0;  ///< 37-8e, 38-8
    bool m_trills = false;
    QString m_unshaped;
    QString m_manualText;  ///< S304: most recently reported (`manualChanged`)
    // --- 34m-10h-4: slurred blown notes
    bool m_slurs = false;
    std::vector<int> m_soundingKeys;
    void drawSlurs(QPainter& p, const Slurs& b, const QColor& color);
    // --- 36-8f: the bow
    std::optional<BowInfo> m_bow;
    bool m_bowVisible = true;
    mutable std::optional<Pattern> m_bowPlanOf;  ///< the pattern, tempo and grid `m_bowPlan` belongs to
    mutable double m_bowPlanBpm = 0.0;
    mutable int m_bowPlanPerBeat = 0;
    mutable BowPlan m_bowPlan;
    bool setStrokeOf(const std::vector<int>& chosen, int bit);
    bool bowKey(int key);
    /// How far a high note of a broken chord is shifted, in pixels.
    [[nodiscard]] int bowOffset(int slot) const;
    void drawBowSigns(QPainter& p, int slot, const QRect& r, const QColor& bright);
    void drawBowSlursAndTurns(QPainter& p, const QColor& color);
    void drawBowLane(QPainter& p);
    void addBowMenu(QMenu& menu);
    [[nodiscard]] const CoreSwitch* coreSwitchOf(const QString& name) const;
    bool m_pedalsVisible = false;
    /// Draw the *Pedals* lane (from `drawLanes`).
    void drawPedals(QPainter& p, int y0);
    /// The `harpPedalsDialog` window at `position` (via `executeDialog`).
    void askPedals(double position);
};

class InstrumentEditor : public QWidget
{
    Q_OBJECT

public:
    explicit InstrumentEditor(QWidget* parent = nullptr);

    /// Show this base of the loop. false = it does not exist (or it is
    /// not an instrument) — the editor stays as it was.
    bool showState(const Loop& loop, const QString& pattern);
    /// Another version of the same loop (after a change, after Undo).
    /// If the base has a different name now, the editor follows it; if it no
    /// longer exists, the editor closes.
    void setLoop(const Loop& loop);
    [[nodiscard]] const QString& pattern() const { return m_pattern; }
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] NoteGrid* grid() const { return m_grid; }

    /// Is this pattern alone playing right now — and where is it (step in the pattern)?
    void setPlaying(bool isPlaying, double step);
    /// The marker alone, without the Play pattern button (S127, W1 a): the arrangement
    /// or the composer is playing this pattern right now; -1 = none. With `art` the
    /// excerpt follows it (W3 a) — not while the scroll bar is being dragged.
    /// `beside`: the positions of the softer clips of the same loop in the composer,
    /// drawn paler (S130, W8 a); the excerpt follows only `step`.
    void showMarker(double step, lumi::ui::Axis::FollowPlayhead kind, std::vector<double> beside = {});
    /// The peak of the sum as long as something plays; below zero = no display.
    void setPeak(double peak);
    /// A sentence below the instrument row: why the keys stay silent right now
    /// (the composer has the audio, the loop is playing). Empty = no hint.
    void setHint(const QString& text);

    // --- what the controls trigger (also for tests) -------------------
    void setBars(int bars);
    void setInstrument(const QString& name);
    /// What Load instrument... does after the confirmation (decision E3 a, S117):
    /// copy the file to the own ones and set it in the pattern as `user:<name>`
    /// — or leave it in place, then its path is in the pattern.
    /// false = cannot be read or cannot be copied; the pattern stays.
    bool takeInstrumentFile(const QString& filePath, bool copy);
    void setLoudness(double loudness);
    void setPan(double pan);
    void setMuted(bool muted);
    /// The Swing offset of the pattern (stage 15a, RS1-1 a) — grid and swing of the loop
    /// are set by the loop panel (RS1 a).
    void setSwingOffset(double offset);
    /// The row with grid and Swing offset (for tests).
    [[nodiscard]] GridRow* gridRow() const { return m_gridRow; }
    /// *String choice* (stage 23f, S-U2 a): the rule of this pattern for notes
    /// without a string of their own. The selection is only there if the instrument carries strings.
    void setStringChoice(StringChoice choice);
    /// H (stage 24e, S-W5 a): Strum of this pattern — Spread, hand and their pattern
    /// per position of a bar. The row is only there if the instrument carries strings.
    void setStrum(const Strum& strum);
    /// The Strum row (for tests).
    [[nodiscard]] StrumRow* strumRow() const { return m_strumRow; }
    /// Stage 28d: the check boxes of the *Lanes* row (for tests), in the order of the lanes.
    [[nodiscard]] const std::vector<QCheckBox*>& laneCheckBoxes() const { return m_laneCheckBoxes; }
    /// 31g: the *Voices* check box and the row below it (for tests).
    [[nodiscard]] QCheckBox* voicesCheckBox() const { return m_voicesCheckBox; }
    [[nodiscard]] VoiceRow* voiceRow() const { return m_voiceRow; }

    // --- 34m-10f-6a (sketch AZ1-S a): the *Breath* row of a core with flow ------
    /// *Lungs* (LV1 a): on = the tone ends when the supply is empty. One step for Undo.
    void setLungs(bool on);
    /// *Spread* (ST1 a): a fixed offset of the intonation per occurrence. One step for Undo.
    void setSpread(bool on);
    /// The supply of the lungs in litres (`kLungsMinL` … `kLungsMaxL`). One step for Undo.
    void setAirSupply(double liters);
    /// *Breathe from notes…* (34m-10f-4, AZ2 a, AZ3 a): sets the breath marks in the background; when it is done and the
    /// loop is still the same, the result arrives as one step for Undo (`edited`). false = the instrument does not breathe
    /// or it is already running.
    bool breatheFromNotes();
    /// Is *Breathe from notes…* still running? (for tests)
    [[nodiscard]] bool isStillBreathing() const { return m_breathJob != nullptr; }
    /// Waits until *Breathe from notes…* and the summary are done, and applies the results (for tests).
    void waitForBreath();
    /// The *Breath* row and its parts (for tests).
    [[nodiscard]] QWidget* breathRow() const { return m_breathRow; }
    [[nodiscard]] QCheckBox* lungsCheckBox() const { return m_lungsCheckBox; }
    [[nodiscard]] QCheckBox* spreadCheckBox() const { return m_spreadCheckBox; }
    [[nodiscard]] QDoubleSpinBox* airSupplyField() const { return m_airSupply; }
    [[nodiscard]] QPushButton* breathButton() const { return m_breathButton; }
    [[nodiscard]] QLabel* breathSum() const { return m_breathSum; }
    ~InstrumentEditor() override;

    // --- the instrument creator (stage 10b) -----------------------------------
    /// "Edit instrument...": open the creator with the instrument of this base
    /// (it is created the first time). If it saves, the base names its file
    /// afterwards. false = the instrument cannot be found.
    /// `showWindow` false only fills it (for tests without a window).
    bool openCreator(bool showWindow = true);
    /// The window of the creator; nullptr as long as it has never been opened.
    [[nodiscard]] InstrumentCreator* creator() const;
    /// Names the audio engine through which the creator records a sample
    /// ("Record...", stage 11b) — the editor passes it on to the creator.
    void setEngineProvider(std::function<IAudioEngine*()> provider);

    // --- the "Instruments" window (stage 14c) --------------------------------
    /// "Browse...": open the window (it is created the first time) and select the
    /// instrument of this base in it. **Use** there sets the
    /// instrument in the pattern. `showWindow` false only fills it (for tests).
    void openPalette(bool showWindow = true);
    /// The window; nullptr as long as it has never been opened.
    [[nodiscard]] InstrumentPalette* palette() const;
    /// After an import (S125): read the Instruments window again.
    void rereadOwn();
    /// How the instrument of a base is shown in the row: the title; for an
    /// own one "Title (My files)", for a file "Title (file.lvinst)",
    /// otherwise "name (not found)".
    [[nodiscard]] static QString instrumentDisplay(const QString& soundRef);

    // --- the *Chords* window (stage 26e-2, S-T2 a, S-T8 a) --------------------
    /// D: "Chords..." — open the window (it is created the first time), for the
    /// tuning of this pattern. **Use** there puts the chord diagram at the
    /// insertion marker. `showWindow` false only fills it (for tests).
    void openChords(bool showWindow = true);
    /// The window; nullptr as long as it has never been opened.
    [[nodiscard]] ChordWindow* chordWindow() const;

Q_SIGNALS:
    /// The creator wants to hear a tone: the instrument by the path of its
    /// preview file.
    void instrumentToneRequested(const QString& soundRef, int height);
    /// The creator auditions (since stage 24d with the notes according to *Play as*):
    /// `soundingMs` > 0 from "Repeat note" — it may sound that long.
    void instrumentPreviewRequested(const QString& soundRef, const Pattern& notes, int soundingMs);
    /// The *Chords* window auditions a chord diagram (S-T9 a): these notes with the
    /// instrument `soundRef`, at their steps (Down-up strikes twice).
    void chordPreviewRequested(const QString& soundRef, const Pattern& notes);
    /// The creator has written an instrument file: whoever plays computes anew.
    void instrumentSaved();
    /// The creator needs the data of a recording (sample layer, stage
    /// 11a): decode and remember them (`rememberSampleData`), still during the signal.
    void sampleRequested(const QString& soundRef);
    /// The "Instruments" window asks for Undo (false) or Redo (true) — it
    /// is a window of its own, the main window's shortcut does not apply there.
    void undoRequested(bool repeat);
    /// A change is done: the new version of the loop and a word for Undo.
    void edited(const lumi::loop::Loop& fresh, const QString& what);
    /// "Play pattern" / "Stop": play this pattern alone, or stop.
    void playRequested(bool play);
    /// A click into the row of bars (B4 b): if the pattern is playing alone, it jumps there.
    void playheadSelected(int step);
    /// A key of the keyboard: audition this tone of the instrument.
    void toneRequested(int height);

public:
    // --- Effects during playback (decision Patrik E1 a, S124) ------------------
    // Play pattern plays with the effects of the reference clip: the one marked in the
    // loop if it plays this pattern, otherwise the first of the base. The
    // **FX** button in the header switches its chain on or off — the same switch
    // as in the loop (the "fx" mark is then dimmed).
    /// Which clip is marked in the loop (told by the panel); empty = none.
    void setMarkedClip(std::optional<ClipPlace> place);
    /// The clip whose effects apply; empty = the base has no clip.
    [[nodiscard]] std::optional<ClipPlace> referenceClip() const;
    /// The FX button: set the switch of the reference clip (one step for Undo).
    /// false = no reference clip, or it was already set that way.
    bool setEffectsOn(bool on);

    // --- Size and placement (S125, Offene_Punkte §6 Loop) ---------------------
    /// The window remembers size and placement when it is hidden and restores them when
    /// it is built. The test exe switches this off (otherwise the outcome
    /// of the tests would depend on what was last set in the program).
    static void setGeometryRemembered(bool on);
    /// Remember size and placement now (called when hiding; for tests).
    void rememberGeometry() const;

protected:
    /// When first shown: the excerpt lies on the notes (without notes around C4).
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void setupUI();
    void showExcerpt();
    void showAll();
    void fitScrollBars();
    [[nodiscard]] const Pattern* basis() const { return m_loop.findPattern(m_pattern); }

    Loop m_loop;
    QString m_pattern;
    bool m_playing = false;
    bool m_shown = false;  ///< the excerpt has already been set once

    QLabel* m_basisName = nullptr;
    QLabel* m_users = nullptr;
    QSpinBox* m_bars = nullptr;
    QPushButton* m_play = nullptr;
    QLabel* m_peak = nullptr;
    QLabel* m_instrument = nullptr;  ///< the name of the instrument (until S113 a drop-down list)
    QPushButton* m_instrumentBrowse = nullptr;  ///< „Browse..."
    QPushButton* m_instrumentEdit = nullptr;
    QPushButton* m_instrumentLoad = nullptr;
    QPushButton* m_chords = nullptr;  ///< D (stage 26e-2): "Chords...", only with strings
    QPointer<ChordWindow> m_chordWindow;
    QPointer<InstrumentCreator> m_creator;
    std::function<IAudioEngine*()> m_engineProvider;
    QPointer<InstrumentPalette> m_palette;
    QSlider* m_loudness = nullptr;
    QSlider* m_pan = nullptr;
    QToolButton* m_muted = nullptr;
    QLabel* m_hint = nullptr;
    QLabel* m_gestureHint = nullptr;  ///< SPT-2: the gesture under the mouse in the lanes
    QLabel* m_selectionLine = nullptr;  ///< how to mark — or what is marked and what the keys do
    QCheckBox* m_rightClickDeletes = nullptr;  ///< „Right-click deletes"
    QCheckBox* m_repeat = nullptr;    ///< „Repeat when lengthening" (B2 a)
    std::optional<ClipPlace> m_marked;  ///< E1 a: the clip marked in the loop
    QPushButton* m_fx = nullptr;         ///< E1 a: the FX button
    void showFx();
    void showSelection();
    NoteGrid* m_grid = nullptr;
    QScrollBar* m_rollX = nullptr;
    QScrollBar* m_rollY = nullptr;
    // --- Stage 23f (S-U2 a): String choice and the hint line on the strings
    QLabel* m_stringChoiceName = nullptr;
    QComboBox* m_stringChoice = nullptr;
    QLabel* m_stringHint = nullptr;
    QLabel* m_slurHint = nullptr;  ///< 34m-10h-4: what the signs at blown notes mean
    QLabel* m_bowHint = nullptr;   ///< 36-8f: … at bowed notes
    QCheckBox* m_bowCheckBox = nullptr;  ///< 36-8f: the Bow lane, first in the Lanes row
    StrumRow* m_strumRow = nullptr;  ///< H (stage 24e, S-W5 a)
    GridRow* m_gridRow = nullptr;  ///< Grid of the loop and Swing offset (stage 15a)
    QCheckBox* m_tabCheckBox = nullptr;     ///< F (stage 26c, S-T5 a): show the tab lines; the editor remembers the state
    // --- Stage 28d (sketch §1a, SK1 a): the Lanes row
    QWidget* m_laneRow = nullptr;
    QLabel* m_laneTitle = nullptr;
    std::vector<QCheckBox*> m_laneCheckBoxes;  ///< one per lane offered, in their order
    /// Align the check boxes of the Lanes row with the grid (names, dot for values, state).
    void showLaneRow();
    // --- 31g (sketch S304): the Voices row
    QCheckBox* m_voicesCheckBox = nullptr;
    VoiceRow* m_voiceRow = nullptr;
    QLabel* m_voiceHint = nullptr;
    QLabel* m_manualHint = nullptr;   ///< S304: the note under the mouse, otherwise what U and dashed mean
    QWidget* m_registerSeparator = nullptr;  ///< S304: in the Lanes row before the registers
    void showVoiceRow();
    // --- 34m-10f-6a (sketch AZ1-S a): the Breath row
    QWidget* m_breathRow = nullptr;
    QCheckBox* m_lungsCheckBox = nullptr;
    QCheckBox* m_spreadCheckBox = nullptr;
    QDoubleSpinBox* m_airSupply = nullptr;
    QPushButton* m_breathButton = nullptr;   ///< „Breathe from notes…"
    QLabel* m_breathSum = nullptr;        ///< "Lungs 4.0 l · used … · … empty" or "off – sounds as before"
    QLabel* m_breathMessage = nullptr;      ///< what *Breathe from notes…* set most recently
    struct BreathJob;                   ///< *Breathe from notes…* on a thread of its own
    std::unique_ptr<BreathJob> m_breathJob;
    struct SumJob;                 ///< the summary on a thread of its own (~120 ms in the Kühreihen)
    std::unique_ptr<SumJob> m_sumJob;
    bool m_sumStale = false;         ///< changed during the computation: once more afterwards
    void startSum();
    QTimer* m_breathDoneTimer = nullptr;       ///< checks whether the thread is done
    void checkBreath();
    /// Align the Breath row with the pattern; only visible if the instrument breathes.
    void showBreathRow(const Pattern& pattern, const InstrumentInfo* info);
};

}  // namespace lumi::loop
