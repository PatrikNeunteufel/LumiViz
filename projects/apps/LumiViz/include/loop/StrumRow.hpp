/**
 * @file StrumZeile.hpp
 * @brief Loop: die Zeile **Strum** — Spread, das Raster der Hand und ihr Muster
 *        je Stelle eines Takts (docs/audio/Saiten_Konzept.md §4b und §3 S-W5 a;
 *        Skizzen gebilligt, Patrik S134: N im Creator, H im Instrument-Editor)
 *
 * Von links: **Strum**, **Spread** (ms von Saite zu Saite, S-W12 a), **Hand**
 * (*Beat*, *1/2 beat*, *Step*), je Stelle eines Takts ein Feld ↓ oder ↑ — ein
 * Klick dreht es um, ein Feld, das vom Wechsel abweicht, ist hinterlegt —,
 * **Alternate** (alle zurueck auf ↓ ↑ ↓ ↑) und ein Hinweis. Dasselbe Element
 * steht im Creator (die Vorgabe des Instruments, `Saitensatz::strum`) und im
 * Instrument-Editor (Strum des Musters, `Muster::strum`).
 *
 * Die Zeile haelt eine Kopie; jede Aenderung meldet sie mit `geaendert`. Kein
 * Ton, keine Datei.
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
    /// `kennung`: der Vorsatz der Objektnamen (`creatorStrum`, `editorStrum`) —
    /// die Teile heissen `<kennung>Spread`, `<kennung>Hand`, `<kennung>Cell1` …,
    /// `<kennung>Alternate`, `<kennung>Hint`.
    explicit StrumRow(const QString& id, QWidget* parent = nullptr);

    /// Diesen Strum zeigen — ohne `geaendert`.
    void showState(const Strum& strum);
    [[nodiscard]] const Strum& strum() const { return m_strum; }
    /// Das Raster des Loops: so viele Stellen hat ein Takt im Raster der Hand
    /// (`handStellen`). Ohne Loop (im Creator) gilt 4/4 mit 4 Schritten je Schlag.
    void setGrid(int beatsPerBar, int stepsPerBeat);
    /// Der Text hinter Alternate (im Creator: „default for new patterns").
    void setHint(const QString& text);

    /// So viele Felder stehen da.
    [[nodiscard]] int positions() const;
    /// Das Feld einer Stelle (fuer Tests); nullptr = keine.
    [[nodiscard]] QToolButton* field(int position) const;
    /// Weicht die Stelle vom Wechsel ab (das Feld ist hinterlegt)?
    [[nodiscard]] bool deviates(int position) const;

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    void setSpread(double ms);
    void setHandGrid(HandGrid grid);
    /// Ein Klick auf ein Feld: die Richtung an dieser Stelle umdrehen.
    void flipPosition(int position);
    /// **Alternate:** alle Stellen zurueck auf den Wechsel.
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
