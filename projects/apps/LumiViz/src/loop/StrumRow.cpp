/**
 * @file StrumRow.cpp
 * @brief The Strum row (stage 24d, 24e)
 */
#include "loop/StrumRow.hpp"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>

#include <algorithm>

namespace lumi::loop
{

StrumRow::StrumRow(const QString& id, QWidget* parent) : QWidget(parent), m_id(id)
{
    setObjectName(id + QStringLiteral("Row"));
    auto* series = new QHBoxLayout(this);
    series->setContentsMargins(0, 0, 0, 0);

    series->addWidget(new QLabel(tr("Strum"), this));
    series->addWidget(new QLabel(tr("Spread"), this));
    m_spread = new QDoubleSpinBox(this);
    m_spread->setObjectName(id + QStringLiteral("Spread"));
    m_spread->setRange(0.0, kSpreadMaxMs);
    m_spread->setDecimals(1);
    m_spread->setSingleStep(1.0);
    m_spread->setSuffix(tr(" ms"));
    m_spread->setToolTip(tr("How long the hand takes from one string to the next. 0 = all strings at once.\n"
                            "A chord over six strings takes five times this long"));
    series->addWidget(m_spread);
    connect(m_spread, &QDoubleSpinBox::valueChanged, this, &StrumRow::setSpread);

    series->addWidget(new QLabel(tr("Hand"), this));
    m_grid = new QComboBox(this);
    m_grid->setObjectName(id + QStringLiteral("Hand"));
    m_grid->addItem(tr("Beat"), static_cast<int>(HandGrid::Strike));
    m_grid->addItem(tr("1/2 beat"), static_cast<int>(HandGrid::HalfBeat));
    m_grid->addItem(tr("Step"), static_cast<int>(HandGrid::Step));
    m_grid->setToolTip(tr("How often the hand moves down and up within a bar. A chord takes the direction of the\n"
                            "place it starts on; between two places it takes the earlier one"));
    series->addWidget(m_grid);
    connect(m_grid, &QComboBox::activated, this,
            [this](int slot) { setHandGrid(static_cast<HandGrid>(m_grid->itemData(slot).toInt())); });

    m_fieldRow = new QHBoxLayout;
    m_fieldRow->setSpacing(2);
    series->addLayout(m_fieldRow);

    m_alternating = new QPushButton(tr("Alternate"), this);
    m_alternating->setObjectName(id + QStringLiteral("Alternate"));
    m_alternating->setToolTip(tr("All places back to down, up, down, up"));
    series->addWidget(m_alternating);
    connect(m_alternating, &QPushButton::clicked, this, &StrumRow::setAlternating);

    m_hint = new QLabel(this);
    m_hint->setObjectName(id + QStringLiteral("Hint"));
    m_hint->setEnabled(false);
    m_hint->setVisible(false);
    series->addWidget(m_hint);
    series->addStretch(1);
    showFields();
}

void StrumRow::showState(const Strum& strum)
{
    m_strum = strum;
    sanitizeStrum(m_strum, positions());
    showFields();
}

void StrumRow::setGrid(int beatsPerBar, int stepsPerBeat)
{
    m_beats = std::max(1, beatsPerBar);
    m_steps = std::max(1, stepsPerBeat);
    showFields();
}

void StrumRow::setHint(const QString& text)
{
    m_hint->setText(text);
    m_hint->setVisible(!text.isEmpty());
}

int StrumRow::positions() const
{
    return std::min(kHandPositionsMax, handPositions(m_strum.grid, m_beats, m_steps));
}

QToolButton* StrumRow::field(int position) const
{
    return position >= 0 && position < static_cast<int>(m_fields.size()) && position < positions()
               ? m_fields[static_cast<std::size_t>(position)]
               : nullptr;
}

bool StrumRow::deviates(int position) const
{
    const Direction setAlternating = position % 2 == 0 ? Direction::Down : Direction::Up;
    return directionAtPosition(m_strum, position) != setAlternating;
}

void StrumRow::setSpread(double ms)
{
    if (ms == m_strum.spreadMs) return;
    m_strum.spreadMs = ms;
    notify();
}

void StrumRow::setHandGrid(HandGrid grid)
{
    if (grid == m_strum.grid) return;
    m_strum.grid = grid;
    notify();
}

void StrumRow::flipPosition(int position)
{
    if (position < 0 || position >= positions()) return;
    // write out up to the position what applies anyway, then flip it
    while (static_cast<int>(m_strum.hand.size()) <= position)
    {
        const auto slot = static_cast<int>(m_strum.hand.size());
        m_strum.hand.push_back(slot % 2 == 0 ? Direction::Down : Direction::Up);
    }
    Direction& direction = m_strum.hand[static_cast<std::size_t>(position)];
    direction = direction == Direction::Down ? Direction::Up : Direction::Down;
    notify();
}

void StrumRow::setAlternating()
{
    if (m_strum.hand.empty()) return;
    m_strum.hand.clear();
    notify();
}

void StrumRow::notify()
{
    sanitizeStrum(m_strum, positions());
    showFields();
    Q_EMIT changed(m_strum);
}

void StrumRow::showFields()
{
    {
        const QSignalBlocker rest(m_spread);
        m_spread->setValue(m_strum.spreadMs);
    }
    m_grid->setCurrentIndex(m_grid->findData(static_cast<int>(m_strum.grid)));
    const int count = positions();
    while (static_cast<int>(m_fields.size()) < count)
    {
        const int position = static_cast<int>(m_fields.size());
        auto* field = new QToolButton(this);
        field->setObjectName(m_id + QStringLiteral("Cell%1").arg(position + 1));
        field->setCheckable(true);
        field->setFixedWidth(24);
        field->setCursor(Qt::PointingHandCursor);
        m_fieldRow->addWidget(field);
        connect(field, &QToolButton::clicked, this, [this, position] { flipPosition(position); });
        m_fields.push_back(field);
    }
    for (std::size_t i = 0; i < m_fields.size(); ++i)
    {
        QToolButton* field = m_fields[i];
        const int position = static_cast<int>(i);
        field->setVisible(position < count);
        if (position >= count) continue;
        const bool from = directionAtPosition(m_strum, position) == Direction::Down;
        field->setText(from ? QStringLiteral("↓") : QStringLiteral("↑"));
        const QSignalBlocker rest(field);
        field->setChecked(deviates(position));
        field->setToolTip(tr("Place %1 of the bar: %2 — click to turn it%3")
                             .arg(position + 1)
                             .arg(from ? tr("down") : tr("up"))
                             .arg(deviates(position) ? tr(" (set by you)") : QString()));
    }
    m_alternating->setEnabled(!m_strum.hand.empty());
}

}  // namespace lumi::loop
