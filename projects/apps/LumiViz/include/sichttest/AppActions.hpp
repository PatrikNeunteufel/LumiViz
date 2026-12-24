/**
 * @file AppActions.hpp
 * @brief Sichttest control: the actions that do not belong to the Composer —
 *        panels, karaoke layer, playlist and player
 *        (docs/ui/Composer_Konzept.md §12.2 seam N20)
 *
 * Every action is a function that can also be called without a tester.
 * None opens a dialog.
 *
 * Threads: GUI thread.
 *
 * Removal (concept §12): part of `include/sichttest` / `src/sichttest`.
 */
#pragma once

#include "sichttest/Connection.hpp"

#include <QJsonObject>
#include <QString>

class VisualizerWidget;

namespace lumi::sichttest
{

namespace appaction
{

/// `panel_zeigen name=<Kennung orDash Titel>` — open a panel and bring it to the
/// front (`composer`, `karaoke`, `player`, `playlist` … or the title as it appears
/// in the program, for example "Effect Chain"). Case does not matter.
[[nodiscard]] Result showPanel(const QJsonObject& arguments);
/// `preset_laden file=<filePath>` — load a preset (`.avs`, `.milk`, `.lvfx`,
/// `.lvfx2`) into the effect chain, via the loading path of its extension and
/// without asking about the unsaved chain (switch `AsksFirst`; seam N24).
/// The action hands over the job: if the loading itself fails, LumiViz
/// reports that in its own dialog as always — the answer to the tester does not say so.
[[nodiscard]] Result loadPreset(VisualizerWidget& window, const QString& root,
                                   const QJsonObject& arguments);
/// `karaoke an|aus` — the switch Karaoke on (the same as in the panel Karaoke,
/// in View → Karaoke and on Ctrl+K).
[[nodiscard]] Result karaoke(VisualizerWidget& window, const QJsonObject& arguments);
/// `karaoke_laden file=<filePath>` — load a karaoke preset (`.lvkar`) into
/// the karaoke layer without a dialog and switch it on. Unsaved changes of the layer are
/// lost without asking (switch `AsksFirst`).
[[nodiscard]] Result loadKaraoke(VisualizerWidget& window, const QString& root,
                                    const QJsonObject& arguments);
/// `titel_laden file=<filePath> [play=ja]` — put a title into the playlist
/// (if it is already there, it stays at that one entry) and play it
/// on request.
[[nodiscard]] Result loadTitle(VisualizerWidget& window, const QString& root,
                                  const QJsonObject& arguments);
/// `player start|pause|stop` — the transport of the player. If the
/// Composer leads the sound, the player stays silent as always.
[[nodiscard]] Result player(VisualizerWidget& window, const QJsonObject& arguments);

}  // namespace appaction

/// Register the actions of the app with the Sichttest control. Call before
/// `Connector::connect()`.
void registerAppActions(Connector& connector, VisualizerWidget& window);

}  // namespace lumi::sichttest
