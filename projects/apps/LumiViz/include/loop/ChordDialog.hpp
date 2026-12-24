/**
 * @file ChordDialog.hpp
 * @brief Loop: the dialog *Edit chord* — draw a chord diagram of your own or edit an
 *        existing one (docs/audio/Saiten_Konzept.md S-T11 a I–P; stage 26e-3, S138)
 *
 * **I** the tuning is fixed (for *New* that of the instrument, for *Edit* that of the chord
 * diagram); **J** *First fret* ‹ ›; **K** *Title*, *Root*, *Type*, *Description*;
 * **L** the tones and a suggestion *sounds like: …* with **Use name**; **M** the four
 * symbols for the audition (S-T9 a, the same playing style as in the window); **N** a click on
 * a fret sets or removes the dot, a click above the nut ○ / ×, a right-click on a dot
 * selects the finger, dragging a dot across strings sets a barre (the rules in
 * `Chord.hpp`, `togglePoint` …); **O** Ctrl+Z / Ctrl+Y in the dialog; **P** *Cancel*,
 * *Save* — a user chord replaces itself, otherwise a new `user:<name>` is created.
 *
 * Shown through `lumi::ui::executeDialog` (tests intercept it).
 */
#pragma once

#include "loop/Chord.hpp"
#include "loop/ChordDiagramImage.hpp"

#include <QDialog>

#include <optional>
#include <vector>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace lumi::loop
{

/// The fretboard for placing dots (N): reports clicks, right-clicks and dragged barres.
class ChordDiagramInput : public ChordDiagramField
{
    Q_OBJECT

public:
    explicit ChordDiagramInput(QWidget* parent = nullptr);
    [[nodiscard]] QSize sizeHint() const override { return {220, 260}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {180, 210}; }
    /// The field under the mouse (dashed); nothing = none.
    [[nodiscard]] const std::optional<ChordDiagramPlacement::Match>& cursorHit() const { return m_cursor; }

Q_SIGNALS:
    void fretClicked(int stringIndex, int fret);
    void topClicked(int stringIndex);
    void fingerRequested(int stringIndex, QPoint global);
    void barreDragged(int from, int to, int fret);
    /// A voicing (S-T14 a H): a key of the keyboard.
    void toneClicked(int pitch);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    std::optional<ChordDiagramPlacement::Match> m_cursor;
    std::optional<ChordDiagramPlacement::Match> m_press;  ///< where the left button was pressed
    std::optional<int> m_cursorTone;  ///< Voicing: the key under the mouse
    std::optional<int> m_pressTone;
};

class ChordDialog : public QDialog
{
    Q_OBJECT

public:
    /// `chordTemplate`: what is edited — a user chord (`user:<name>`) replaces itself on
    /// saving, everything else becomes a new user chord. `strings`, `strum`,
    /// `stepsPerBeat` and `playingStyle` for the audition (M).
    /// A voicing (S-T14 a H) shows a keyboard; `lowest` is its lowest tone
    /// (for an empty one the octave in which the keyboard starts).
    ChordDialog(const Chord& chordTemplate, const StringSet& strings, const Strum& strum, int stepsPerBeat,
                 ChordPlayingStyle playingStyle, QWidget* parent = nullptr, int lowest = 48);

    // --- What the controls trigger (also for tests) ---------------------------
    [[nodiscard]] const Chord& chord() const { return m_chord; }
    void clickFret(int stringIndex, int fret);
    void clickTop(int stringIndex);
    void selectFinger(int stringIndex, int finger);
    void dragBarre(int from, int to, int fret);
    /// H for a voicing: set or remove a tone.
    void clickTone(int pitch);
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// For a voicing: the tone (a C) from which the keyboard shows three octaves.
    void setKeyboardFrom(int tone);
    [[nodiscard]] int keyboardFrom() const { return m_keyboardFrom; }
    [[nodiscard]] bool isVoicing() const { return !m_chord.isChordDiagram(); }
    /// J: the first fret shown (1 … `kFretsMax`).
    void setFirstFret(int fret);
    [[nodiscard]] int firstFret() const { return m_first; }
    /// O: one step back or forward again. false = there is none.
    bool undo();
    bool redo();
    void setTitle(const QString& title);
    void setRootNote(int rootNote);
    void setKind(const QString& kind);
    void setDescription(const QString& text);
    /// L: what the placed tones sound like; nothing = no suggestion.
    [[nodiscard]] std::optional<ChordName> suggestion() const;
    /// **Use name**: root note, type and title from the suggestion. false = none.
    bool applySuggestion();
    bool audition();
    void setPlayingStyle(ChordPlayingStyle kind, bool withAudition = false);
    /// P: save — false (with a hint in the dialog) if no string plays or the file
    /// cannot be written; otherwise the dialog closes as accepted.
    bool save();
    /// What was saved: `user:<name>`; empty = nothing.
    [[nodiscard]] const QString& saved() const { return m_saved; }
    [[nodiscard]] QString hint() const;
    [[nodiscard]] ChordDiagramInput* input() const { return m_input; }
    /// The number of frets the fretboard shows (set by Claude).
    static constexpr int kFretsInDialog = 5;

Q_SIGNALS:
    void previewRequested(const lumi::loop::Pattern& notes);
    /// The playing style was changed in the dialog — the window remembers it (S-T10 a).
    void playingStyleSelected(lumi::loop::ChordPlayingStyle kind);

private:
    /// A change to the chord diagram: remember the previous state for Ctrl+Z.
    void change(const Chord& fresh, int lowest);
    void showState();
    void askFinger(int stringIndex, QPoint global);

    Chord m_chord;
    QString m_ownName;  ///< a user chord that replaces itself; empty = a new one
    StringSet m_strings;
    Strum m_strum;
    int m_perBeat = 4;
    ChordPlayingStyle m_playingStyle = ChordPlayingStyle::Down;
    int m_first = 1;
    int m_lowest = 48;     ///< Voicing
    int m_keyboardFrom = 36;  ///< Voicing: the first tone of the keyboard
    std::vector<std::pair<Chord, int>> m_undoStack;  ///< per step the chord diagram and the lowest tone
    std::vector<std::pair<Chord, int>> m_before;
    QString m_saved;

    ChordDiagramInput* m_input = nullptr;
    QLabel* m_tuning = nullptr;
    QLabel* m_firstText = nullptr;
    QLabel* m_firstName = nullptr;
    QPushButton* m_play = nullptr;
    QLineEdit* m_title = nullptr;
    QComboBox* m_rootNote = nullptr;
    QComboBox* m_kind = nullptr;
    QLineEdit* m_description = nullptr;
    QLabel* m_tones = nullptr;
    QLabel* m_suggestion = nullptr;
    QPushButton* m_takeName = nullptr;
    QButtonGroup* m_playingStyles = nullptr;
    QLabel* m_hint = nullptr;
};

}  // namespace lumi::loop
