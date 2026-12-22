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

class StimmenZeile : public QWidget
{
    Q_OBJECT

public:
    /// Was das Menue einer Stimme anbietet.
    enum class Aktion
    {
        Markieren,
        NurDiese,
        AlleZeigen,
        Umbenennen,
        Entfernen,
    };
    Q_ENUM(Aktion)

    /// Ab so vielen Feldern steht nur noch die Nummer da.
    static constexpr int kKurzAb = 7;

    explicit StimmenZeile(QWidget* parent = nullptr);

    /// Zeigen: die Stimmen des Musters, je Nummer (0 = ohne Stimme) sichtbar oder nicht, und die fuer neue Noten.
    void zeige(const Muster& muster, const std::array<bool, kStimmenMax + 1>& sichtbar, int aktiv);
    /// Die Nummern der gezeigten Felder, in ihrer Reihenfolge (fuer Tests).
    [[nodiscard]] std::vector<int> nummern() const;
    /// Der Knopf mit dem Namen und das Auge einer Stimme (fuer Tests); nullptr = sie steht nicht da.
    [[nodiscard]] QToolButton* knopf(int nr) const;
    [[nodiscard]] QToolButton* auge(int nr) const;
    [[nodiscard]] QPushButton* neu() const { return m_neu; }

Q_SIGNALS:
    void gewaehlt(int nr);
    void sichtbarVerlangt(int nr, bool sichtbar);
    void neueVerlangt();
    void aktionVerlangt(int nr, lumi::loop::StimmenZeile::Aktion aktion);

private:
    struct Feld
    {
        int nr = -1;
        QFrame* rahmen = nullptr;
        QToolButton* name = nullptr;
        QToolButton* auge = nullptr;
    };
    void zeigeMenue(int nr, QPoint global);

    std::vector<Feld> m_felder;
    QHBoxLayout* m_reihe = nullptr;
    QPushButton* m_neu = nullptr;
};

}  // namespace lumi::loop
