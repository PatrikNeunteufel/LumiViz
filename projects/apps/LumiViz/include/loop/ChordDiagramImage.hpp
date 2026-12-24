/**
 * @file ChordDiagramImage.hpp
 * @brief Loop: draw a chord diagram — small in the gallery, large in the bar
 *        of the *Chords* window and in the *Edit chord* dialog (docs/audio/Saiten_Konzept.md
 *        S-T8 a D, E; S-T11 a; stage 26e, S138)
 *
 * The usual form: the strings vertical, the lowest on the left, at the top the nut (thick)
 * or on the left the number of the first fret shown ("fr n" in the gallery); above the
 * nut × for not played, ○ for open; the dots on the frets, large ones with
 * the finger, a barre as a beam.
 *
 * The same code draws the small and the large image; it computes the placement of the dots
 * (`ChordDiagramPlacement`) without a Qt application — the dialog uses it to resolve its
 * clicks.
 */
#pragma once

#include "loop/Chord.hpp"

#include <QPointF>
#include <QRectF>
#include <QWidget>

#include <optional>
#include <utility>
#include <vector>

class QPainter;
class QPalette;

namespace lumi::loop
{

/// Which frets a chord diagram shows (set by Claude): at least four, otherwise
/// as many as the grip needs; from the nut as long as the highest fretted
/// fret fits in, otherwise from the lowest fretted one.
struct ChordDiagramWindow
{
    int first = 1;  ///< the first fret shown; 1 = at the nut
    int count = 4;

    [[nodiscard]] bool atNut() const { return first == 1; }
    [[nodiscard]] bool operator==(const ChordDiagramWindow&) const = default;
};
[[nodiscard]] ChordDiagramWindow chordDiagramWindow(const Chord& chord);

/// The placement of the parts of a chord diagram in a field.
class ChordDiagramPlacement
{
public:
    ChordDiagramPlacement(const QRectF& field, int strings, ChordDiagramWindow fretWindow);

    /// The string vertically (x), the lowest is 0.
    [[nodiscard]] double xOfString(int stringIndex) const;
    /// The line below the fret `fret` (y); the nut lies at `first − 1`.
    [[nodiscard]] double yOfLine(int fret) const;
    /// The dot of a fretted fret: in the middle between two lines.
    [[nodiscard]] QPointF point(int stringIndex, int fret) const;
    /// The center of the sign above the nut (× or ○).
    [[nodiscard]] QPointF top(int stringIndex) const;
    /// What lies under `place`? String and fret (0 = above the nut); nothing outside.
    struct Match
    {
        int stringIndex = -1;
        int fret = -1;

        [[nodiscard]] bool operator==(const Match&) const = default;
    };
    [[nodiscard]] std::optional<Match> hits(QPointF place) const;
    /// The radius of a dot.
    [[nodiscard]] double radius() const;
    [[nodiscard]] const QRectF& fretboard() const { return m_fretboard; }
    [[nodiscard]] const ChordDiagramWindow& fretWindow() const { return m_window; }

private:
    QRectF m_fretboard;  ///< from the lowest to the highest string, from the nut to the last line
    int m_strings = 6;
    ChordDiagramWindow m_window;
    double m_topHeight = 0.0;
};

/// How large it is drawn.
enum class ChordDiagramSize : int
{
    Small = 0,  ///< in the gallery: without fingers, the fret number small
    Large = 1,  ///< in the bar and in the dialog: with fingers
};

/// The field in which the chord diagram lies in `outer` (with a margin for × / ○ and the
/// fret number).
[[nodiscard]] ChordDiagramPlacement chordDiagramPlacementIn(const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                                            std::optional<ChordDiagramWindow> fretWindow = std::nullopt);

/// Draw the chord diagram in `outer`; colors from the palette (Text for lines,
/// Highlight for the dots). A voicing draws nothing.
void drawChordDiagram(QPainter& p, const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                      const QPalette& palette, std::optional<ChordDiagramWindow> fretWindow = std::nullopt);

// --- Voicings: a keyboard (stage 26f, S-T14 a D, E, H) --------------------

/// The placement of the keys of a keyboard from `from` to `to` (both tones, `from` a C)
/// in a field: white keys of equal width, black ones above them.
class KeyboardPlacement
{
public:
    KeyboardPlacement(const QRectF& field, int from, int to);
    [[nodiscard]] static bool black(int tone);
    /// The rectangle of a key; empty outside.
    [[nodiscard]] QRectF key(int tone) const;
    /// Where the dot of a tone sits: at the bottom of its key.
    [[nodiscard]] QPointF point(int tone) const;
    /// The tone under the point (the black key first); nothing outside.
    [[nodiscard]] std::optional<int> toneAt(QPointF place) const;
    [[nodiscard]] int from() const { return m_from; }
    [[nodiscard]] int to() const { return m_to; }

private:
    QRectF m_field;
    int m_from = 48;
    int m_to = 71;
    double m_whiteWidth = 1.0;  ///< width of a white key
};
/// Which tones a keyboard shows for these tones: from the C below the lowest one
/// at least `octaves` octaves, up to the B above the highest.
[[nodiscard]] std::pair<int, int> keyboardRange(const std::vector<int>& tones, int octaves, int withoutTones = 48);
/// Draw a keyboard with dots on `tones`.
void drawKeyboard(QPainter& p, const QRectF& field, int from, int to, const std::vector<int>& tones,
                      ChordDiagramSize size, const QPalette& palette);
/// A chord as an image: a chord diagram (already shifted) or a voicing as a
/// keyboard with the lowest tone at `lowest` (small two, large three octaves).
void drawChordImage(QPainter& p, const QRectF& outer, const Chord& chord, int lowest, ChordDiagramSize size,
                       const QPalette& palette);

/// A large chord diagram, as a widget — in the bar of the *Chords* window (S-T8 a E)
/// and in the *Edit chord* dialog (S-T11 a); a voicing as a keyboard (S-T14 a E).
class ChordDiagramField : public QWidget
{
    Q_OBJECT

public:
    explicit ChordDiagramField(QWidget* parent = nullptr);
    /// `lowest`: for a voicing the lowest tone (otherwise without meaning).
    void setChord(const Chord& chord, int lowest = 48);
    [[nodiscard]] const Chord& chord() const { return m_chord; }
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// For a voicing: the tones as they sound.
    [[nodiscard]] std::vector<int> tones() const;
    /// For a voicing: which tones the keyboard shows; nothing = as the tones need it.
    void setKeyboard(std::optional<std::pair<int, int>> range);
    [[nodiscard]] KeyboardPlacement keyboardPlacement() const;
    /// Which frets it shows; nothing = as the grip needs it (`chordDiagramWindow`).
    void setDiagramWindow(std::optional<ChordDiagramWindow> fretWindow);
    [[nodiscard]] const std::optional<ChordDiagramWindow>& fretWindow() const { return m_window; }
    /// The placement of the parts as they are currently drawn.
    [[nodiscard]] ChordDiagramPlacement placement() const;
    [[nodiscard]] QSize sizeHint() const override { return {150, 176}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return {110, 130}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Chord m_chord;
    int m_lowest = 48;
    std::optional<ChordDiagramWindow> m_window;
    std::optional<std::pair<int, int>> m_keyboard;
};

}  // namespace lumi::loop
