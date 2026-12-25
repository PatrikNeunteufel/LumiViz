/**
 ****************************************************************************************
 * @file   TrailPresetStore.hpp
 * @brief  Trail presets of the karaoke layer: the trail list including children as a file
 *
 * @details
 * Session 92 (request by Patrik): the chain that shapes the trail of the karaoke layer
 * can be kept as a preset by itself — without the Lyrics node of the layer
 * (font, colors, placement stay when only the trail is swapped).
 *
 * A trail preset is **an Effect List with its children**, including the Lyrics Trail
 * at the end (hold, offset, blend mode and strength belong to the
 * look). The file carries the ordinary chain format (`saveChainToFile`,
 * root = the list) under the extension `.lvtrail` — so the same
 * list can also be inserted into an effect chain or taken out of one
 * (`forChain` / `forLayer`).
 *
 * The node presets (`NodePresetStore`) do not fit for this: they
 * carry only the parameters of ONE node, no children.
 *
 * Store as there: bundled under `asset/karaoke/trails/` (upward search
 * from the program folder, anchor `README.md`), own ones in the user folder
 * `<AppData>/karaoke/trails/`. If names are the same, the user folder wins;
 * bundled files cannot be overwritten or deleted in the app.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QString>
#include <QStringList>

#include <vector>

namespace lumi::multieffect::trailpresets {

using Entry = nodepresets::Entry;

/// Extension of the trail presets, with the dot.
inline constexpr const char* kExtension = ".lvtrail";

/// All trail presets: first the bundled ones, then the own ones, each sorted by
/// name. An own one with the name of a bundled one displaces it.
[[nodiscard]] std::vector<Entry> list();

/// Entry with this name (case-insensitive); empty path = does not exist.
[[nodiscard]] Entry find(const QString& name);

/**
 * Read a trail preset. The list is returned as the layer needs it
 * (`forLayer`). false = unreadable or not an Effect List.
 */
[[nodiscard]] bool load(const QString& path, ChainNode& outList, QStringList* report);

/// Save `list` as an own trail preset (the name is cleaned up, an own file
/// of the same name overwritten). false = invalid name,
/// not an Effect List or write error.
[[nodiscard]] bool save(const QString& name, const ChainNode& list, QString* outPath);

/// Delete an own trail preset. Bundled ones are NOT deleted.
[[nodiscard]] bool remove(const Entry& entry);

/**
 * The list as the karaoke layer keeps it: does not mix into the buffer
 * (In / Out: Ignore — it is composited at present), is called "Karaoke Trail",
 * carries exactly ONE Lyrics Trail, and that one is at the end (if it is missing, one
 * with the defaults is added). IDs are cleared, and the list is on — "Trail
 * on" does not belong to the preset (`setKaraokeTrailList` keeps the switch).
 */
[[nodiscard]] ChainNode forLayer(ChainNode list);

/**
 * The same list for an effect chain: Out = Additive (nobody composites
 * it there — it must mix into the image itself), name = `name`. IDs cleared.
 * In the chain it needs a Lyrics node for the trail to follow.
 */
[[nodiscard]] ChainNode forChain(ChainNode list, const QString& name);

/// Is the node a trail list — an Effect List that (directly) contains a
/// Lyrics Trail? By this the chain tree recognizes it and gives it the
/// icon of the trail presets.
[[nodiscard]] bool isTrailList(const ChainNode& node);

/// Are two trail lists the same preset? What is compared is what `forLayer`
/// makes of them — IDs, name and mix of the list do not count.
[[nodiscard]] bool same(const ChainNode& a, const ChainNode& b);

[[nodiscard]] QString userDir();   ///< is not created
[[nodiscard]] QString assetDir();  ///< empty if `asset/karaoke/trails` was not found

/// Test hook like `nodepresets::setRootForTesting`: subfolders `user/` and
/// `asset/` under `root`; empty = normal behavior.
void setRootForTesting(const QString& root);

}  // namespace lumi::multieffect::trailpresets
