/**
 * @file GridRow.hpp
 * @brief Loop: the row with the grid of the loop and the **swing offset** of a
 *        pattern — the same in the drum and instrument editor (docs/audio/Loop_Konzept.md
 *        §4p, stage 15a; decisions Patrik RS1 a, RS1-1 a, sketch SK15a-1 a, S168)
 *
 * On the left in gray the grid of the whole loop — *Beats per bar*, *Steps per beat* and
 * *Swing* are set in the header of the Loop panel (RS1 a), here they are only shown.
 * On the right **Swing offset** in percentage points and after it the swing the
 * pattern plays with (`swingOf`).
 *
 * The row stores nothing; it reports every change with `offsetChanged`.
 * No audio, no file.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QWidget>

class QDoubleSpinBox;
class QLabel;

namespace lumi::loop
{

class GridRow : public QWidget
{
    Q_OBJECT

public:
    /// `id`: the prefix of the object names (`drum`, `instrument`) — the parts are called `<id>Grid`,
    /// `<id>SwingOffset`, `<id>SwingPlays`. Without `withOffset` (wave editor, stage 15d) only the grid.
    explicit GridRow(const QString& id, QWidget* parent = nullptr, bool withOffset = true);

    /// Show grid and swing of `loop`, the offset of `pattern` — without `offsetChanged`.
    void showState(const Loop& loop, const Pattern& pattern);

    /// The texts as they are displayed (for tests).
    [[nodiscard]] QString gridText() const;
    [[nodiscard]] QString playsText() const;

Q_SIGNALS:
    /// The offset in the field, as a fraction like `Pattern::swingOffset` (−1 … 1).
    void offsetChanged(double offset);

private:
    QLabel* m_grid = nullptr;
    QDoubleSpinBox* m_offset = nullptr;
    QLabel* m_playing = nullptr;
};

/// How a swing is written in the program: "20 %".
[[nodiscard]] QString swingText(double swing);

}  // namespace lumi::loop
