/**
 * @file StrumRow.hpp
 * @brief Loop: the **Strum** row — Spread, the grid of the hand and its pattern
 *        for each position of a bar (docs/audio/Saiten_Konzept.md §4b and §3 S-W5 a;
 *        sketches approved, Patrik S134: N in the Creator, H in the instrument editor)
 *
 * From the left: **Strum**, **Spread** (ms from string to string, S-W12 a), **Hand**
 * (*Beat*, *1/2 beat*, *Step*), for each position of a bar a field ↓ or ↑ — a
 * click flips it, a field that deviates from the alternation is highlighted —,
 * **Alternate** (all back to ↓ ↑ ↓ ↑) and a hint. The same element
 * is in the Creator (the default of the instrument, `StringSet::strum`) and in the
 * instrument editor (Strum of the pattern, `Pattern::strum`).
 *
 * The row holds a copy; it reports every change with `changed`. No
 * tone, no file.
 */
#pragma once

#include "loop/Articulation.hpp"

#include <QWidget>

#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QToolButton;

namespace lumi::loop
{

class StrumRow : public QWidget
{
    Q_OBJECT

public:
    /// `id`: the prefix of the object names (`creatorStrum`, `editorStrum`) —
    /// the parts are called `<id>Spread`, `<id>Hand`, `<id>Cell1` …,
    /// `<id>Alternate`, `<id>Hint`.
    explicit StrumRow(const QString& id, QWidget* parent = nullptr);

    /// Show this strum — without `changed`.
    void showState(const Strum& strum);
    [[nodiscard]] const Strum& strum() const { return m_strum; }
    /// The grid of the loop: a bar has this many positions in the grid of the hand
    /// (`handPositions`). Without a loop (in the Creator) 4/4 with 4 steps per beat applies.
    void setGrid(int beatsPerBar, int stepsPerBeat);
    /// The text after Alternate (in the Creator: "default for new patterns").
    void setHint(const QString& text);

    /// The number of fields shown.
    [[nodiscard]] int positions() const;
    /// The field of a position (for tests); nullptr = none.
    [[nodiscard]] QToolButton* field(int position) const;
    /// Does the position deviate from the alternation (the field is highlighted)?
    [[nodiscard]] bool deviates(int position) const;

    // --- what the controls trigger (also for tests) -------------------
    void setSpread(double ms);
    void setHandGrid(HandGrid grid);
    /// A click on a field: flip the direction at this position.
    void flipPosition(int position);
    /// **Alternate:** all positions back to the alternation.
    void setAlternating();

Q_SIGNALS:
    void changed(const Strum& strum);

private:
    void showFields();
    void notify();

    QString m_id;
    Strum m_strum;
    int m_beats = 4;
    int m_steps = 4;
    QDoubleSpinBox* m_spread = nullptr;
    QComboBox* m_grid = nullptr;
    QHBoxLayout* m_fieldRow = nullptr;
    std::vector<QToolButton*> m_fields;
    QPushButton* m_alternating = nullptr;
    QLabel* m_hint = nullptr;
};

}  // namespace lumi::loop
