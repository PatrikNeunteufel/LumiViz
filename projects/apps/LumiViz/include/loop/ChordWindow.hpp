/**
 * @file ChordWindow.hpp
 * @brief Loop: the window *Chords* — search and audition chord diagrams and place them in the
 *        pattern (docs/audio/Saiten_Konzept.md S-T2 a, S-T8 a to S-T10 a, S-T12 b;
 *        stage 26e-2, S138)
 *
 * Not modal, like the window *Instruments*. **A** *For:* at the top — instrument, pattern,
 * tuning and capo; what fits according to `fitsWith` is shown. **B** *Search* and
 * *Type*. **C** on the left the tree of folders: ★ *Favorites*, *Recently used*, the twelve
 * root notes with their types, *Your chords*. **D** on the right the gallery: a small
 * chord diagram per position under headers by type; a click selects and auditions, a
 * double-click places at the insertion marker, dragging an image onto the tab lines or the
 * piano roll places it there. **E** at the bottom the selected one enlarged, with position, tones,
 * *computed* (S-T4 a) and *unusual* (S-T12 b); **F** *Move −1 / +1 fret*; **G** four symbols
 * for the audition (S-T9 a — the selected playing style stays and is remembered, S-T10 a),
 * ★ and **Use**.
 *
 * The window itself places nothing: **Use** reports `useRequested`, the audition
 * `previewRequested` — the instrument editor carries out both.
 * The app remembers favorites, *Recently used*, the playing style and the placement of the window
 * (`chordWindow/…`); not the playing style in the test exe (`setRememberPlayingStyle`).
 */
#pragma once

#include "loop/Chord.hpp"

#include <QStringList>
#include <QWidget>

#include <optional>
#include <vector>

class QButtonGroup;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class QTreeWidget;

namespace lumi::loop
{

class ChordDiagramField;

/// G (S-T9 a) and M (S-T11 a): the four symbols for the audition ↓ ↑ ↓↑ = in `series`,
/// one button each with the playing style as id of the group; names `chordPlayDown`, `chordPlayUp`,
/// `chordPlayDownUp`, `chordPlayTogether`.
QButtonGroup* buildPlayingStyleButtons(QWidget* parent, QHBoxLayout* series);

/// The gallery (D): small chord diagrams in rows, under headers.
class ChordGallery : public QWidget
{
    Q_OBJECT

public:
    struct Group
    {
        QString title;
        std::vector<Chord> chords;
    };
    explicit ChordGallery(QWidget* parent = nullptr);
    void setGroups(std::vector<Group> groups);
    [[nodiscard]] const std::vector<Group>& groups() const { return m_groups; }
    void setSelected(const QString& ref);
    [[nodiscard]] const QString& selected() const { return m_selected; }
    /// Voicings (S-T14 a D): the octave from which their lowest tone is drawn.
    void setOctaveStart(int tone) { m_octave = tone; update(); }
    /// The cell of a chord (for tests and scrolling); empty = not visible.
    [[nodiscard]] QRect cell(const QString& ref) const;
    /// The chord under the point; empty = none.
    [[nodiscard]] QString refAt(QPoint place) const;

    static constexpr int kImageWidth = 62;
    static constexpr int kImageHeight = 72;
    static constexpr int kCellWidth = 78;
    static constexpr int kCellHeight = kImageHeight + 32;  ///< with two lines of text
    static constexpr int kHeaderHeight = 24;
    static constexpr int kBorder = 6;

Q_SIGNALS:
    void clicked(const QString& ref);
    void activated(const QString& ref);
    /// The mouse drags an image (D: onto the tab lines or the piano roll).
    void dragRequested(const QString& ref);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    struct Slot
    {
        QRect rectangle;
        int group = -1;
        int chord = -1;  ///< −1 = the header
    };
    void arrange();
    [[nodiscard]] const Chord* chordOf(const QString& ref) const;

    std::vector<Group> m_groups;
    std::vector<Slot> m_slots;
    QString m_selected;
    int m_octave = 48;
    QPoint m_press;
    QString m_pressRef;
};

class ChordWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ChordWindow(QWidget* parent = nullptr);

    /// The pattern the window selects for: name, title of the instrument, its strings
    /// (the tuning decides what fits), strum of the pattern (spread in the audition)
    /// and the steps per beat (Down-up). Without a pattern **Use** is off.
    /// Without strings it shows the voicings (S-T14 a); `octaveStart` is then the octave
    /// of their lowest tone (48 = C3, a bass 36).
    void setTarget(const QString& pattern, const QString& instrumentTitle, const StringSet& strings, const Strum& strum,
                   int stepsPerBeat, int octaveStart = 48);
    /// Does the window show voicings (the instrument has no strings)?
    [[nodiscard]] bool showsVoicings() const { return !m_strings.isStringInstrument(); }
    /// Read the chords again (user chords change), plus favorites and recently used.
    void reread();
    void showInFront();

    // --- What the controls trigger (also for tests) ---------------------------
    void setSearch(const QString& text);
    /// Empty = *All types*.
    void setKind(const QString& kind);
    /// Select a folder of the tree: `favorites`, `recent`, `own`, `root:<0…11>`,
    /// `root:<0…11>:<art>`. false = it does not exist at the moment.
    bool selectFolder(const QString& folder);
    [[nodiscard]] QString folder() const;
    /// Select a chord without auditioning it; the shift starts at 0.
    bool select(const QString& ref);
    [[nodiscard]] QString selected() const;
    /// F: move the selected position by `frets`. false = it goes no further.
    bool shiftFrets(int frets);
    [[nodiscard]] int shift() const { return m_shift; }
    /// F for voicings (S-T14 a): by `octaves` octaves. false = it goes no further.
    bool shiftOctave(int octaves);
    /// The lowest tone of the selected voicing.
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// What goes along with the position to the notes (`chordNotes`): a chord diagram is already
    /// shifted (0), a voicing carries its lowest tone.
    [[nodiscard]] int reference() const { return showsVoicings() ? m_lowest : 0; }
    /// The selected position with its shift; nothing = none selected.
    [[nodiscard]] std::optional<Chord> placement() const;
    /// G: the playing style; `withAudition` plays right away (like a click on the symbol).
    void setPlayingStyle(ChordPlayingStyle kind, bool withAudition = false);
    [[nodiscard]] ChordPlayingStyle playingStyle() const { return m_playingStyle; }
    bool audition();
    bool useSelected();
    void setFavorite(bool on);
    [[nodiscard]] bool isFavorite(const QString& ref) const;
    [[nodiscard]] QStringList favorites() const { return m_favorites; }
    [[nodiscard]] QStringList mostRecent() const { return m_mostRecent; }
    /// After a drag into the grid: remember under *Recently used*.
    void rememberUsed(const QString& ref);
    void undo();
    void redo();

    // --- H (stage 26e-3, S-T8 a H, S-T11 a): the user's own chord diagrams -------
    /// *New...*: the dialog *Edit chord* with an empty chord diagram of this tuning.
    /// true = saved (it is then selected under *Your chords*).
    bool fresh();
    /// *Edit...*: the selected position (with shift) in the dialog — a user chord
    /// replaces itself, a preset becomes a copy of the user's own.
    bool edit();
    /// *Duplicate*: the selected position as a copy of the user's own, without a dialog (`_2` like *Keep both*).
    bool duplicate();
    /// *Delete*: delete the selected user chord after confirmation (`chordDeleteQuestion`,
    /// through `executeDialog`). false = not a user chord or declined.
    bool deleteSelected();

    /// What the gallery shows, from top to bottom: the headers as `[C major]`,
    /// the refs in between.
    [[nodiscard]] QStringList galleryRows() const;
    /// The folders of the tree as they appear: per line `Text` (indented with two spaces).
    [[nodiscard]] QStringList treeRows() const;
    /// What the bar says about the selected position (E).
    [[nodiscard]] QString detailText() const;
    [[nodiscard]] QString unusualText() const;
    [[nodiscard]] ChordGallery* gallery() const { return m_gallery; }
    [[nodiscard]] ChordDiagramField* field() const { return m_field; }

    /// Remember the playing style across a restart (S-T10 a); the test exe turns this off.
    static void setRememberPlayingStyle(bool on);
    static constexpr int kMostRecentMax = 12;
    /// What a dragged image carries: `<ref>\n<reference>` (chord diagram: the shift;
    /// voicing: the lowest tone, in case it does not land on a row).
    static constexpr const char* kMimeType = "application/x-lumiviz-chord";

Q_SIGNALS:
    /// Place this position (a chord diagram already shifted) at the insertion marker; `reference`
    /// as in `chordNotes` (for a voicing the lowest tone).
    void useRequested(const lumi::loop::Chord& placement, int reference);
    /// Audition these notes with the instrument of the pattern.
    void previewRequested(const lumi::loop::Pattern& notes);
    void undoRequested(bool redo);

protected:
    void hideEvent(QHideEvent* event) override;

private:
    void buildTree();
    void showGallery();
    void showDetail();
    void remember() const;
    void startDrag(const QString& ref);
    /// Show the dialog *Edit chord* for `chordTemplate`; true = saved and selected.
    bool openDialog(const Chord& chordTemplate);
    /// After saving or deleting: read again, select the user chord.
    void showOwn(const QString& ref);
    [[nodiscard]] const Chord* findChord(const QString& ref) const;
    [[nodiscard]] bool fits(const Chord& chord) const;
    /// The chords of a folder as groups of the gallery.
    [[nodiscard]] std::vector<ChordGallery::Group> groupsOf(const QString& folder) const;

    QString m_pattern;
    StringSet m_strings;
    Strum m_strum;
    int m_perBeat = 4;
    std::vector<Chord> m_all;  ///< what fits the tuning: bundled ones, then the user's own
    QStringList m_favorites;
    QStringList m_mostRecent;
    int m_shift = 0;
    int m_lowest = 48;     ///< Voicing: the lowest tone
    int m_octaveStart = 48;  ///< Voicing: where it is placed at first
    ChordPlayingStyle m_playingStyle = ChordPlayingStyle::Down;

    QLabel* m_targetRow = nullptr;
    QLineEdit* m_search = nullptr;
    QComboBox* m_kind = nullptr;
    QTreeWidget* m_tree = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    ChordGallery* m_gallery = nullptr;
    ChordDiagramField* m_field = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_tones = nullptr;
    QLabel* m_computed = nullptr;
    QLabel* m_unusual = nullptr;
    QPushButton* m_lower = nullptr;
    QPushButton* m_higher = nullptr;
    QLabel* m_shiftText = nullptr;
    QPushButton* m_octaveLower = nullptr;  ///< Voicing: −8va
    QPushButton* m_octaveHigher = nullptr;  ///< Voicing: +8va
    QPushButton* m_play = nullptr;       ///< Voicing: one button instead of the playing styles
    QButtonGroup* m_playingStyles = nullptr;
    QToolButton* m_favorite = nullptr;
    QPushButton* m_use = nullptr;
    QPushButton* m_new = nullptr;
    QPushButton* m_edit = nullptr;
    QPushButton* m_duplicate = nullptr;
    QPushButton* m_delete = nullptr;
};

}  // namespace lumi::loop
