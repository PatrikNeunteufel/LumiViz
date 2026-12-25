/**
 * @file SichttestActions.hpp
 * @brief Composer: the actions the tester `Sichttest.exe` triggers in the
 *        Composer (docs/ui/Composer_Konzept.md §12.2 seam N21)
 *
 * The Sichttest lists begin each section with "Prepare": Load... of a template,
 * Composer on, Edit, Fit. These manual steps exist here as actions — each one a
 * function that can also be called without the tester (this is how
 * `test_ComposerSichttestStart.cpp` checks them).
 *
 * Threads: GUI thread. No action opens a dialog.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`; the call
 * in the main window is seam N21.
 */
#pragma once

#include "sichttest/Connection.hpp"

#include <QJsonObject>
#include <QString>

class VisualizerWidget;

namespace lumi::composer
{

class ComposerPanel;

namespace sichttestaction
{

/// `komposition_laden file=<filePath>` — load a `.lvcomp` without a dialog; a
/// relative file is taken from `root`. Afterwards the Composer is off, the
/// position is at the start, nothing is running (decision Patrik L1: a) — unless
/// the setting `Session::sichttestPlaysAfterLoad` is on: then Composer on and
/// play. Unsaved changes are lost without confirmation (the tester asks
/// beforehand, switch `AsksFirst`). Remarks from loading (a missing preset) come
/// as the text of the reply.
[[nodiscard]] lumi::sichttest::Result loadCompositionAction(VisualizerWidget& window,
                                                         const QString& root,
                                                         const QJsonObject& arguments);
/// `composer an|aus` — the switch Composer on. Without a loaded composition it
/// cannot be switched on.
[[nodiscard]] lumi::sichttest::Result composer(VisualizerWidget& window,
                                                 const QJsonObject& arguments);
/// `edit an|aus` — the Edit switch of the Composer panel.
[[nodiscard]] lumi::sichttest::Result edit(VisualizerWidget& window, const QJsonObject& arguments);
/// `fit` — like the Fit button: the whole length across the width, the rows at normal height.
[[nodiscard]] lumi::sichttest::Result fit(VisualizerWidget& window);

/// `komposition_schliessen` — Composer off and the composition out of the panel,
/// without confirmation (switches `AsksFirst` and `FirstRunOnly`). If nothing is
/// loaded, that is already done.
[[nodiscard]] lumi::sichttest::Result closeCompositionAction(VisualizerWidget& window);
/// `playheadAction time=<m:ss>` — jump to a position (clamped to the length);
/// whether the composition is running stays unchanged.
[[nodiscard]] lumi::sichttest::Result playheadAction(VisualizerWidget& window,
                                                     const QJsonObject& arguments);
/// `playback start|pause|stop` — the transport of the Composer. `start`
/// switches the Composer on if it is off; `stop` stops and jumps to the start.
[[nodiscard]] lumi::sichttest::Result playback(VisualizerWidget& window,
                                                   const QJsonObject& arguments);
/// `loop an|aus` — loop of the Composer (persists across a restart).
[[nodiscard]] lumi::sichttest::Result loop(VisualizerWidget& window,
                                                 const QJsonObject& arguments);
/// `sync_kette an|aus` — Sync on Effect Chain (persists across a restart).
[[nodiscard]] lumi::sichttest::Result syncChain(VisualizerWidget& window,
                                                  const QJsonObject& arguments);

/// The Composer panel for this window — in the same window or floating.
/// nullptr = there is none.
[[nodiscard]] ComposerPanel* panelFor(VisualizerWidget& window);

}  // namespace sichttestaction

/// Register the actions of the Composer with the Sichttest control. Call before
/// `Connector::connect()`.
void registerSichttestActions(lumi::sichttest::Connector& connector, VisualizerWidget& window);

}  // namespace lumi::composer
