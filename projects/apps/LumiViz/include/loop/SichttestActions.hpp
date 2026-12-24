/**
 * @file SichttestActions.hpp
 * @brief Loop: the actions that the tester `Sichttest.exe` triggers in the Loop
 *        panel (docs/Sichttest_Steuerung.md §3; docs/audio/Loop_Konzept.md §4c)
 *
 * The sections of the Sichttest list for the loop start with "Vorbereiten" (prepare): load a
 * loop, open the drum editor of a base. These steps are available
 * here as actions — each a function that can also be called without the
 * tester (this is how `test_LoopLoopPlayer.cpp` checks them).
 *
 * Threads: GUI thread. No action opens a dialog.
 */
#pragma once

#include "sichttest/Connection.hpp"

#include <QJsonObject>
#include <QString>

namespace lumi::loop
{

class LoopPanel;

namespace sichttestaction
{

/// `loop_laden file=<filePath>` — load an `.lvloop` into the Loop panel without a
/// dialog; a relative file counts from `root`. Afterwards the loop is **stopped**: a
/// playing one is halted, every section starts in the same state.
/// Unsaved work is lost without a prompt (the tester asks beforehand,
/// switch `AsksFirst`). Remarks from loading (a missing sample) do not
/// go into the response — they are in the report of the panel.
[[nodiscard]] lumi::sichttest::Result loadLoop(LoopPanel& panel, const QString& root,
                                                  const QJsonObject& arguments);
/// `loop_wiedergabe start|stop` — Play and Stop of the Loop panel. `start`
/// plays the whole loop from the beginning; if the composer has the audio, it fails
/// and says why (decision L7 a).
[[nodiscard]] lumi::sichttest::Result playback(LoopPanel& panel, const QJsonObject& arguments);
/// `loop_editor basis=<Name>` — open the editor of this base, like **Edit
/// base** on the clip: the drum editor or, for an instrument pattern, the
/// instrument editor. If the base does not exist, the response names those that
/// do. `showWindow` false only fills the editor (for tests without a window).
[[nodiscard]] lumi::sichttest::Result editor(LoopPanel& panel, const QJsonObject& arguments,
                                               bool showWindow = true);

/// The Loop panel of the program — in a dock or undocked. nullptr = there
/// is none.
[[nodiscard]] LoopPanel* panel();

}  // namespace sichttestaction

/// Register the actions of the loop with the Sichttest control. Call before
/// `Connector::connect()`.
void registerSichttestActions(lumi::sichttest::Connector& connector);

}  // namespace lumi::loop
