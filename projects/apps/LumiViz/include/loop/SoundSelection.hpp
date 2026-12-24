/**
 * @file SoundSelection.hpp
 * @brief Loop: the "Sound" selection of a drum track or of a role in the kit —
 *        the same in the drum editor and in the Kits window (stage 11c, step 2;
 *        stage 21c, remark by Patrik on K8 a)
 *
 * From the top: what the track plays if it is not a sound of the lists (its
 * instrument, otherwise "(none)"); the groups **Kit**, **Samples**, **My samples**
 * and **File**; below them the paths **Instrument...**, **Sample file...** and —
 * where there is a recording — **Record sample...**.
 *
 * If the field is narrower than the name, it ends with "…" and is in full in the
 * tooltip; the opened list is as wide as its longest entry.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QComboBox>
#include <QString>
#include <QStringList>

namespace lumi::loop
{

// The entries that are not a sound (their value in `itemData`):
inline const QString kSoundSelectionFile = QStringLiteral("?file");              ///< "Sample file...": asks for an audio file
inline const QString kSoundSelectionInstrument = QStringLiteral("?instrument");   ///< "Instrument...": the Instruments window
inline const QString kSoundSelectionRecording = QStringLiteral("?record");         ///< "Record sample...": the Record sample window
inline const QString kSoundSelectionCurrent = QStringLiteral("?current");           ///< the instrument that is playing right now
inline const QString kSoundSelectionHeader = QStringLiteral("?head");               ///< a heading, not selectable

class SoundSelection : public QComboBox
{
    Q_OBJECT

public:
    explicit SoundSelection(QWidget* parent = nullptr);

    /// Fill the selection for this track; selected is what it plays.
    /// `kitSounds` as `kit:<Name>`, `own` and `library` like
    /// `ownSamples` and `librarySounds` — read once, for all
    /// selections of a window. `withRecording` = offer "Record sample...".
    void fill(const Track& lane, const QStringList& kitSounds, const QStringList& own, const QStringList& library,
                bool withRecording);
    /// What the selection offers, from top to bottom: per sound its reference,
    /// the headings as `[Kit]`, `[My samples]`, the paths by their text,
    /// an instrument as `instrument:<Ref>`. Separators are left out.
    [[nodiscard]] QStringList rows() const;
    /// The text in the closed field as displayed (shortened with "…").
    [[nodiscard]] QString visibleText() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void showPopup() override;

private:
    QString m_instrument;  ///< the instrument of the filled track; empty = none
};

}  // namespace lumi::loop
