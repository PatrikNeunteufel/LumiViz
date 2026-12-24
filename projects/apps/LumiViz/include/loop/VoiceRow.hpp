/**
 * @file VoiceRow.hpp
 * @brief Loop: the **Voices** row of the instrument editor (31g; sketch approved, Patrik S304)
 *
 * From the left: **Voices**, per voice a field with color, number, name and eye, **+ Voice**. A
 * click on a field selects the voice for new notes (light frame), another click deselects
 * it. The eye hides and shows its notes. Right click: *Select its notes*, *Show only this
 * voice*, *Show all voices*, *Rename...*, *Remove voice*. From seven fields on only the number
 * is shown, the name in the tooltip. If there are notes without a voice, a gray field for them is at the end.
 *
 * The row only shows and reports; what applies is held by the grid (`NoteGrid`).
 */
#pragma once

#include "loop/Loop.hpp"

#include <QWidget>

#include <array>
#include <vector>

class QFrame;
class QHBoxLayout;
class QPushButton;
class QToolButton;

namespace lumi::loop
{

class VoiceRow : public QWidget
{
    Q_OBJECT

public:
    /// What the menu of a voice offers.
    enum class Action
    {
        Mark,
        OnlyThis,
        ShowAll,
        Rename,
        Remove,
    };
    Q_ENUM(Action)

    /// From this many fields on only the number is shown.
    static constexpr int kShortFrom = 7;

    explicit VoiceRow(QWidget* parent = nullptr);

    /// Show: the voices of the pattern, visible or not per number (0 = without a voice), and the one for new notes.
    void showState(const Pattern& pattern, const std::array<bool, kVoicesMax + 1>& visible, int active);
    /// The numbers of the fields shown, in their order (for tests).
    [[nodiscard]] std::vector<int> numbers() const;
    /// The button with the name and the eye of a voice (for tests); nullptr = it is not shown.
    [[nodiscard]] QToolButton* button(int nr) const;
    [[nodiscard]] QToolButton* eye(int nr) const;
    [[nodiscard]] QPushButton* fresh() const { return m_new; }

Q_SIGNALS:
    void selected(int nr);
    void visibleRequested(int nr, bool visible);
    void newRequested();
    void actionRequested(int nr, lumi::loop::VoiceRow::Action action);

private:
    struct Field
    {
        int nr = -1;
        QFrame* frame = nullptr;
        QToolButton* name = nullptr;
        QToolButton* eye = nullptr;
    };
    void showMenu(int nr, QPoint global);

    std::vector<Field> m_fields;
    QHBoxLayout* m_row = nullptr;
    QPushButton* m_new = nullptr;
};

}  // namespace lumi::loop
