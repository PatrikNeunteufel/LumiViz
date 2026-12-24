/**
 * @file RasterZeile.cpp
 * @brief Die Zeile mit dem Raster des Loops und dem Swing offset (Stufe 15a)
 */
#include "loop/GridRow.hpp"

#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>

#include <cmath>

namespace lumi::loop
{

QString swingText(double swing)
{
    return QStringLiteral("%1 %").arg(std::lround(swing * 100.0));
}

GridRow::GridRow(const QString& id, QWidget* parent, bool withOffset) : QWidget(parent)
{
    setObjectName(id + QStringLiteral("GridRow"));
    auto* series = new QHBoxLayout(this);
    series->setContentsMargins(0, 0, 0, 0);

    m_grid = new QLabel(this);
    m_grid->setObjectName(id + QStringLiteral("Grid"));
    m_grid->setEnabled(false);  // grau: eine Auskunft
    m_grid->setToolTip(tr("The grid of the whole loop. Set in the Loop panel, next to BPM"));
    series->addWidget(m_grid);
    if (!withOffset)
    {
        // ein Wave-Muster swingt nicht (Stufe 15d, RS1-1 a): nur das Raster
        series->addStretch(1);
        return;
    }
    series->addSpacing(18);

    series->addWidget(new QLabel(tr("Swing offset"), this));
    m_offset = new QDoubleSpinBox(this);
    m_offset->setObjectName(id + QStringLiteral("SwingOffset"));
    m_offset->setRange(-kSwingOffsetMax * 100.0, kSwingOffsetMax * 100.0);
    m_offset->setDecimals(0);
    m_offset->setKeyboardTracking(false);  // erst die fertige Zahl gilt — nicht jede Ziffer ein Schritt fuer Undo
    m_offset->setToolTip(tr("How much more (+) or less (−) this pattern swings than the loop, in percentage points.\n"
                            "0 = the swing of the loop. A soloist often swings a little less than the drums"));
    series->addWidget(m_offset);
    connect(m_offset, &QDoubleSpinBox::valueChanged, this,
            [this](double points) { Q_EMIT offsetChanged(points / 100.0); });

    m_playing = new QLabel(this);
    m_playing->setObjectName(id + QStringLiteral("SwingPlays"));
    m_playing->setEnabled(false);
    m_playing->setToolTip(tr("The swing this pattern plays with: the swing of the loop and the offset, 0 to 100 %"));
    series->addWidget(m_playing);
    series->addStretch(1);
}

void GridRow::showState(const Loop& loop, const Pattern& pattern)
{
    m_grid->setText(tr("Grid of the loop: %1 beats per bar · %2 steps per beat · swing %3")
                          .arg(loop.beatsPerBar)
                          .arg(loop.stepsPerBeat)
                          .arg(swingText(loop.swing)));
    if (m_offset == nullptr) return;
    {
        const QSignalBlocker rest(m_offset);
        m_offset->setValue(pattern.swingOffset * 100.0);
    }
    m_playing->setText(tr("plays %1").arg(swingText(swingOf(loop, pattern))));
}

QString GridRow::gridText() const
{
    return m_grid->text();
}

QString GridRow::playsText() const
{
    return m_playing != nullptr ? m_playing->text() : QString();
}

}  // namespace lumi::loop
