/**
 ****************************************************************************************
 * @file   NodePresetStore.hpp
 * @brief  Named presets per node type (node parameter concept, stage 1)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 0.1.0
 *
 * @details
 * A preset is **the `params` of a node under a name** — nothing
 * more. So it also carries the EEL formulas (they lie as `initCode`/`frameCode`/
 * `beatCode`/`pointCode` in these very `params`), but neither `children` nor
 * `displayName` (decision Patrik S53, concept §8.2).
 *
 * The whole mechanism is **generic**: it works through `effectTypeKey()` and
 * `nodeToJson`/`nodeFromJson` from the ChainSerializer and thus applies to all
 * node types — also to every future one, without a line here.
 *
 * Store (one file per preset, UTF-8 JSON):
 * | Place | Purpose |
 * |---|---|
 * | `asset/nodepresets/<typkey>/<name>.json` | bundled, in the repo |
 * | `<AppDataLocation>/nodepresets/<typkey>/<name>.json` | saved by the user |
 *
 * If names are the same, the user folder wins; only user files can be
 * overwritten and deleted.
 *
 * GL-free and panel-free (Qt JSON + QFile), so that the round trip runs in the unit test.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <vector>

namespace lumi::multieffect::nodepresets {

/** A preset that was found. */
struct Entry
{
    QString name;        ///< Display name (= file name without .json)
    QString path;        ///< absoluter Pfad
    bool builtin{false}; ///< true = bundled (asset/), cannot be overwritten
};

/**
 * Presets of a type, sorted by name. If the user folder carries
 * the same name as the asset, only the user entry appears.
 */
[[nodiscard]] std::vector<Entry> list(const QString& typeKey);

/**
 * Loads a preset **over** the existing parameters.
 *
 * The file overwrites exactly the fields that it contains — everything else
 * stays as it is (merge, not replacement). That is the difference between a
 * *complete* preset (all fields in the file) and a *partial* preset:
 * a SuperScope **figure** carries only the four EEL slots and `pointCount`, so
 * color, line width and blend of the node are kept — exactly the
 * behavior of the old figure dropdown.
 *
 * @param path      path from `list()`
 * @param expectKey expected type key — a file of another type is
 *                  REJECTED (otherwise a node changes its kind on loading)
 * @param inOut     base (the current parameters of the node) AND target;
 *                  changed only if true is returned
 * @param report    optional messages of the deserializer
 */
[[nodiscard]] bool load(const QString& path, const QString& expectKey,
                        EffectParams& inOut, QStringList* report);

/**
 * The node frame: keys from `nodeToJson` that NEVER belong in a
 * preset (`type`, `name`, `description`, `enabled`,
 * `children`, since S83 `scriptsActive`, since S85 `mods`/`modulationActive`).
 * SSOT for store and panel.
 */
[[nodiscard]] const QStringList& nodeFrameKeys();

/**
 * The parameter field names of a node type as they are in a file —
 * without the node frame (`type`/`name`/`description`/`enabled`/`children`).
 * Obtained generically from `nodeToJson`, so available for every type; basis
 * of the field selection on saving.
 */
[[nodiscard]] QStringList fieldNames(const EffectParams& params);

/**
 * Saves `params` as a user preset. The type key is derived from
 * `params`, the directory is created if needed; a user file of the same name
 * is overwritten.
 *
 * @param name    display name; cleaned up for the file name (see sanitize)
 * @param params  the parameters to save
 * @param fields  which fields go into the file (empty = all). Omitted
 *                fields stay untouched on loading — this creates a
 *                **partial** preset, for example "only the formulas, not the color".
 * @param outPath optional: the path written
 */
[[nodiscard]] bool save(const QString& name, const EffectParams& params,
                        const QStringList& fields, QString* outPath);

// --- JSON level (S83) --------------------------------------------------------
//
// The same files, but without the detour through `EffectParams`: so the
// Milkdrop elements (custom wave/shape/sprite) carry presets too, although they
// are not nodes. Their type keys are below; the frame of an
// element (`index`, `enabled`) does not belong in the file — like `name`/`enabled`
// for a node.

inline constexpr const char* kMilkWave = "milkWave";      ///< Custom Wave
inline constexpr const char* kMilkShape = "milkShape";    ///< Custom Shape
inline constexpr const char* kMilkSprite = "milkSprite";  ///< Sprite (MD3)
/// Milkdrop section "Code": per_frame_init / per_frame / per_pixel (S83)
inline constexpr const char* kMilkCode = "milkCode";
/// Milkdrop section "Parameter": base values, layout, "as before" switches,
/// ruleset (S83) — all scalar fields of the PresetState
inline constexpr const char* kMilkParams = "milkParams";

/**
 * Like `load`, but on JSON: the fields of the file are laid OVER `inOut`
 * (partial presets leave the rest as it is). `type` is checked and not copied to
 * `inOut`. false = unreadable or wrong type; `inOut` then stays as it is.
 */
[[nodiscard]] bool loadJson(const QString& path, const QString& expectKey,
                            QJsonObject& inOut, QStringList* report);

/**
 * Like `save`, but on JSON: `fields` is the finished set of fields (without frame),
 * `selection` the keys to save (empty = all). The store sets `type`.
 */
[[nodiscard]] bool saveJson(const QString& name, const QString& typeKey,
                            const QJsonObject& fields, const QStringList& selection,
                            QString* outPath);

/** Deletes a user preset. Asset files are NOT deleted. */
[[nodiscard]] bool remove(const Entry& entry);

/** Directory of the user presets of a type (is not created). */
[[nodiscard]] QString userDir(const QString& typeKey);

/**
 * Directory of the bundled presets of a type — empty if
 * `asset/nodepresets` was not found (upward search from the program folder,
 * as for the format icons).
 */
[[nodiscard]] QString assetDir(const QString& typeKey);

/**
 * Cleaning up file names: everything except `[A-Za-z0-9 _-]` becomes `_`, spaces at the edges
 * are dropped. An empty or completely cleaned-out name gives "" (= invalid).
 */
[[nodiscard]] QString sanitize(const QString& name);

/**
 * Test hook: sets the root of BOTH directories to `root` (subfolders
 * `user/` and `asset/`) and so bypasses AppDataLocation and the upward search.
 * An empty string restores the normal behavior.
 */
void setRootForTesting(const QString& root);

} // namespace lumi::multieffect::nodepresets
