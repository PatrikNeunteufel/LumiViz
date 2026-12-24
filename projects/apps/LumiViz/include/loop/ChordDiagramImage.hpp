/**
 * @file GriffbildBild.hpp
 * @brief Loop: ein Griffbild zeichnen — klein in der Galerie, gross in der Leiste
 *        des Fensters *Chords* und im Dialog *Edit chord* (docs/audio/Saiten_Konzept.md
 *        S-T8 a D, E; S-T11 a; Stufe 26e, S138)
 *
 * Die uebliche Form: die Saiten senkrecht, die tiefste links, oben der Sattel (dick)
 * oder links die Zahl des ersten gezeigten Bunds („fr n" in der Galerie); ueber dem
 * Sattel × fuer nicht gespielt, ○ fuer leer; die Punkte auf den Buenden, gross mit
 * dem Finger, ein Barre als Balken.
 *
 * Kleines und grosses Bild zeichnet derselbe Code; die Lage der Punkte
 * (`GriffbildLage`) rechnet er ohne Qt-Anwendung — der Dialog trifft damit seine
 * Klicks.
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

/// Welche Buende ein Griffbild zeigt (von Claude gesetzt): mindestens vier, sonst
/// so viele wie der Griff braucht; ab dem Sattel, solange der hoechste gegriffene
/// Bund hineinpasst, sonst ab dem tiefsten gegriffenen.
struct ChordDiagramWindow
{
    int first = 1;  ///< der erste gezeigte Bund; 1 = am Sattel
    int count = 4;

    [[nodiscard]] bool atNut() const { return first == 1; }
    [[nodiscard]] bool operator==(const ChordDiagramWindow&) const = default;
};
[[nodiscard]] ChordDiagramWindow chordDiagramWindow(const Chord& chord);

/// Die Lage der Teile eines Griffbilds in einem Feld.
class ChordDiagramPlacement
{
public:
    ChordDiagramPlacement(const QRectF& field, int strings, ChordDiagramWindow fretWindow);

    /// Die Saite senkrecht (x), die tiefste ist 0.
    [[nodiscard]] double xOfString(int stringIndex) const;
    /// Die Linie unter dem Bund `bund` (y); der Sattel liegt bei `erster − 1`.
    [[nodiscard]] double yOfLine(int fret) const;
    /// Der Punkt eines gegriffenen Bunds: in der Mitte zwischen zwei Linien.
    [[nodiscard]] QPointF point(int stringIndex, int fret) const;
    /// Die Mitte des Zeichens ueber dem Sattel (× oder ○).
    [[nodiscard]] QPointF top(int stringIndex) const;
    /// Was liegt unter `ort`? Saite und Bund (0 = ueber dem Sattel); nichts ausserhalb.
    struct Match
    {
        int stringIndex = -1;
        int fret = -1;

        [[nodiscard]] bool operator==(const Match&) const = default;
    };
    [[nodiscard]] std::optional<Match> hits(QPointF place) const;
    /// Der Halbmesser eines Punkts.
    [[nodiscard]] double radius() const;
    [[nodiscard]] const QRectF& fretboard() const { return m_brett; }
    [[nodiscard]] const ChordDiagramWindow& fretWindow() const { return m_window; }

private:
    QRectF m_brett;  ///< von der tiefsten zur hoechsten Saite, vom Sattel bis zur letzten Linie
    int m_strings = 6;
    ChordDiagramWindow m_window;
    double m_topHeight = 0.0;
};

/// Wie gross gezeichnet wird.
enum class ChordDiagramSize : int
{
    Small = 0,  ///< in der Galerie: ohne Finger, die Bundzahl klein
    Large = 1,  ///< in der Leiste und im Dialog: mit Fingern
};

/// Das Feld, in dem das Griffbild in `aussen` liegt (mit Rand fuer × / ○ und die
/// Bundzahl).
[[nodiscard]] ChordDiagramPlacement chordDiagramPlacementIn(const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                                            std::optional<ChordDiagramWindow> fretWindow = std::nullopt);

/// Das Griffbild in `aussen` zeichnen; Farben aus der Palette (Text fuer Linien,
/// Highlight fuer die Punkte). Ein Voicing zeichnet nichts.
void drawChordDiagram(QPainter& p, const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                      const QPalette& palette, std::optional<ChordDiagramWindow> fretWindow = std::nullopt);

// --- Voicings: eine Klaviatur (Stufe 26f, S-T14 a D, E, H) --------------------

/// Die Lage der Tasten einer Klaviatur von `von` bis `bis` (beide Toene, `von` ein C)
/// in einem Feld: weisse Tasten gleich breit, schwarze daruber.
class KeyboardPlacement
{
public:
    KeyboardPlacement(const QRectF& field, int from, int to);
    [[nodiscard]] static bool black(int tone);
    /// Das Rechteck einer Taste; leer ausserhalb.
    [[nodiscard]] QRectF key(int tone) const;
    /// Wo der Punkt eines Tons sitzt: unten in seiner Taste.
    [[nodiscard]] QPointF point(int tone) const;
    /// Der Ton unter dem Punkt (die schwarze Taste zuerst); nichts ausserhalb.
    [[nodiscard]] std::optional<int> toneAt(QPointF place) const;
    [[nodiscard]] int from() const { return m_from; }
    [[nodiscard]] int to() const { return m_to; }

private:
    QRectF m_field;
    int m_from = 48;
    int m_to = 71;
    double m_whiteWidth = 1.0;  ///< Breite einer weissen Taste
};
/// Welche Toene eine Klaviatur fuer diese Toene zeigt: ab dem C unter dem tiefsten
/// mindestens `oktaven` Oktaven, bis zum B ueber dem hoechsten.
[[nodiscard]] std::pair<int, int> keyboardRange(const std::vector<int>& tones, int octaves, int withoutTones = 48);
/// Eine Klaviatur mit Punkten auf `toene` zeichnen.
void drawKeyboard(QPainter& p, const QRectF& field, int from, int to, const std::vector<int>& tones,
                      ChordDiagramSize size, const QPalette& palette);
/// Ein Akkord als Bild: ein Griffbild (schon verschoben) oder ein Voicing als
/// Klaviatur mit dem tiefsten Ton auf `tiefster` (klein zwei, gross drei Oktaven).
void drawChordImage(QPainter& p, const QRectF& outer, const Chord& chord, int lowest, ChordDiagramSize size,
                       const QPalette& palette);

/// Ein Griffbild gross, als Widget — in der Leiste des Fensters *Chords* (S-T8 a E)
/// und im Dialog *Edit chord* (S-T11 a); ein Voicing als Klaviatur (S-T14 a E).
class ChordDiagramField : public QWidget
{
    Q_OBJECT

public:
    explicit ChordDiagramField(QWidget* parent = nullptr);
    /// `tiefster`: bei einem Voicing der tiefste Ton (sonst ohne Bedeutung).
    void setChord(const Chord& chord, int lowest = 48);
    [[nodiscard]] const Chord& chord() const { return m_chord; }
    [[nodiscard]] int lowest() const { return m_lowest; }
    /// Bei einem Voicing: die Toene, wie sie klingen.
    [[nodiscard]] std::vector<int> tones() const;
    /// Bei einem Voicing: welche Toene die Klaviatur zeigt; nichts = wie die Toene es brauchen.
    void setKeyboard(std::optional<std::pair<int, int>> range);
    [[nodiscard]] KeyboardPlacement keyboardPlacement() const;
    /// Welche Buende es zeigt; nichts = wie der Griff es braucht (`griffbildFenster`).
    void setDiagramWindow(std::optional<ChordDiagramWindow> fretWindow);
    [[nodiscard]] const std::optional<ChordDiagramWindow>& fretWindow() const { return m_window; }
    /// Die Lage der Teile, wie sie gerade gezeichnet sind.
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
