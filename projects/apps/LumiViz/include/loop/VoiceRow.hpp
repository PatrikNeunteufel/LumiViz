/**
 * @file StimmenZeile.hpp
 * @brief Loop: die Zeile **Voices** des Instrument-Editors (31g; Skizze gebilligt, Patrik S304)
 *
 * Von links: **Voices**, je Stimme ein Feld mit Farbe, Nummer, Name und Auge, **+ Voice**. Ein
 * Klick auf ein Feld waehlt die Stimme fuer neue Noten (heller Rahmen), noch ein Klick waehlt sie
 * ab. Das Auge blendet ihre Noten aus und ein. Rechtsklick: *Select its notes*, *Show only this
 * voice*, *Show all voices*, *Rename...*, *Remove voice*. Ab sieben Feldern steht nur die Nummer
 * da, der Name im Tooltip. Gibt es Noten ohne Stimme, steht am Ende ein graues Feld fuer sie.
 *
 * Die Zeile zeigt nur und meldet; was gilt, haelt das Raster (`NotenRaster`).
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
    /// Was das Menue einer Stimme anbietet.
    enum class Action
    {
        Mark,
        OnlyThis,
        ShowAll,
        Rename,
        Remove,
    };
    Q_ENUM(Action)

    /// Ab so vielen Feldern steht nur noch die Nummer da.
    static constexpr int kShortFrom = 7;

    explicit VoiceRow(QWidget* parent = nullptr);

    /// Zeigen: die Stimmen des Musters, je Nummer (0 = ohne Stimme) sichtbar oder nicht, und die fuer neue Noten.
    void showState(const Pattern& pattern, const std::array<bool, kVoicesMax + 1>& visible, int active);
    /// Die Nummern der gezeigten Felder, in ihrer Reihenfolge (fuer Tests).
    [[nodiscard]] std::vector<int> numbers() const;
    /// Der Knopf mit dem Namen und das Auge einer Stimme (fuer Tests); nullptr = sie steht nicht da.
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
