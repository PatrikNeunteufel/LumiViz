/**
 * @file SoundSelection.cpp
 * @brief Loop: the "Sound" selection — in the drum editor and in the Kits window
 */

#include "loop/SoundSelection.hpp"

#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"  // instrumentDisplay
#include "loop/Sample.hpp"

#include <QAbstractItemView>
#include <QDir>
#include <QFileInfo>
#include <QStandardItemModel>
#include <QStyleOptionComboBox>
#include <QStylePainter>

#include <algorithm>

namespace lumi::loop
{

SoundSelection::SoundSelection(QWidget* parent) : QComboBox(parent) {}

void SoundSelection::fill(const Track& lane, const QStringList& kitSounds, const QStringList& own,
                          const QStringList& library, bool withRecording)
{
    const QSignalBlocker rest(this);
    clear();
    m_instrument = lane.instrument;
    const auto header = [this](const QString& text) {
        addItem(text, kSoundSelectionHeader);
        // a heading: gray, not selectable
        if (auto* itemModel = qobject_cast<QStandardItemModel*>(model()))
            if (QStandardItem* entry = itemModel->item(count() - 1)) entry->setFlags(Qt::NoItemFlags);
    };
    const QString& sound = lane.sound;
    const bool instrument = !lane.instrument.isEmpty();
    // at the very top what the track plays if it is not a sound of the lists below
    if (instrument)
        addItem(InstrumentEditor::instrumentDisplay(lane.instrument), kSoundSelectionCurrent);
    else if (sound.isEmpty())
        addItem(tr("(none)"), QString());
    header(tr("Kit"));
    for (const QString& kit : kitSounds) addItem(kit.mid(4), kit);  // without the prefix "kit:"
    if (isKitSound(sound) && !kitSounds.contains(sound)) addItem(sound.mid(4), sound);
    // the bundled samples (`lib:`, decision 1 a, S123)
    const bool bundledMissing = isLibrarySound(sound) && !library.contains(sound);
    if (!library.isEmpty() || bundledMissing)
    {
        header(tr("Samples"));
        for (const QString& soundRef : library) addItem(sampleTitle(soundRef), soundRef);
        if (bundledMissing) addItem(tr("%1 (not found)").arg(sampleTitle(sound)), sound);
    }
    const bool ownMissing = isOwnSound(sound) && !own.contains(sound);
    if (!own.isEmpty() || ownMissing)
    {
        header(tr("My samples"));
        for (const QString& soundRef : own) addItem(sampleTitle(soundRef), soundRef);
        if (ownMissing) addItem(tr("%1 (not found)").arg(sampleTitle(sound)), sound);
    }
    if (!sound.isEmpty() && !isBundledSound(sound) && !isOwnSound(sound))
    {
        // an audio file in a free place
        header(tr("File"));
        addItem(QFileInfo(sound).fileName(), sound);
    }
    insertSeparator(count());
    addItem(tr("Instrument..."), kSoundSelectionInstrument);
    addItem(tr("Sample file..."), kSoundSelectionFile);
    if (withRecording) addItem(tr("Record sample..."), kSoundSelectionRecording);
    setCurrentIndex(instrument ? 0 : findData(sound));
    // the full name is in the tooltip — in the field it may be shortened
    if (instrument)
        setToolTip(tr("Plays the instrument %1 — note %2, held %3 ms")
                       .arg(InstrumentEditor::instrumentDisplay(lane.instrument), toneName(lane.height))
                       .arg(lane.durationMs));
    else if (sound.isEmpty())
        setToolTip(QString());
    else
        setToolTip(QStringLiteral("%1\n%2").arg(currentText(), isBundledSound(sound) || isOwnSound(sound)
                                                                    ? sound
                                                                    : QDir::toNativeSeparators(sound)));
}

QStringList SoundSelection::rows() const
{
    QStringList list;
    for (int i = 0; i < count(); ++i)
    {
        if (itemData(i, Qt::AccessibleDescriptionRole).toString() == QLatin1String("separator")) continue;
        const QString value = itemData(i).toString();
        if (value == kSoundSelectionHeader)
            list << QStringLiteral("[%1]").arg(itemText(i));
        else if (value == kSoundSelectionCurrent)
            list << QStringLiteral("instrument:") + m_instrument;
        else if (value == kSoundSelectionInstrument || value == kSoundSelectionFile || value == kSoundSelectionRecording || value.isEmpty())
            list << itemText(i);
        else
            list << value;
    }
    return list;
}

QString SoundSelection::visibleText() const
{
    QStyleOptionComboBox option;
    initStyleOption(&option);
    const QRect field = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
    return fontMetrics().elidedText(currentText(), Qt::ElideRight, std::max(0, field.width() - 4));
}

void SoundSelection::paintEvent(QPaintEvent*)
{
    // like QComboBox, except that a name that is too long ends with "…" instead of being cut off
    QStylePainter painter(this);
    painter.setPen(palette().color(QPalette::Text));
    QStyleOptionComboBox option;
    initStyleOption(&option);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    option.currentText = visibleText();
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
}

void SoundSelection::showPopup()
{
    // the list as wide as its longest entry, at least as wide as the field
    int totalWidth = width();
    for (int i = 0; i < count(); ++i) totalWidth = std::max(totalWidth, fontMetrics().horizontalAdvance(itemText(i)) + 48);
    view()->setMinimumWidth(totalWidth);
    QComboBox::showPopup();
}

}  // namespace lumi::loop
