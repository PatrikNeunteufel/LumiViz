/**
 * @file SamplePrompt.hpp
 * @brief Loop: the prompt for a chosen audio file — copy it or leave it
 *        in place (docs/audio/Loop_Konzept.md §4h, decision S2 a)
 *
 * Asked in the Instrument Creator ("File...") and in the drum editor ("Sample
 * file..."). The remembered choice is in `Sample.hpp` (`sampleCopyChoice`).
 */
#pragma once

#include "loop/Sample.hpp"

#include <QString>

class QWidget;

namespace lumi::loop
{

/// What happens to the audio file `filePath`: `Copy` or `InPlace` — or
/// `Ask` if the dialog was cancelled. The user is asked only as long as
/// no choice is remembered; a file that is already among the user samples
/// counts as copied without asking. `withoutCopy` is the sentence before the path
/// ("Without a copy the instrument names the file at"), `targetObjectName` the name
/// of the dialog.
[[nodiscard]] SampleCopy selectSampleCopy(QWidget* parent, const QString& filePath, const QString& withoutCopy,
                                            const QString& targetObjectName);

}  // namespace lumi::loop
