/**
 ****************************************************************************************
 * @file   ShaderTemplates.hpp
 * @brief  Templates for the shader fields of the effect chain (S83, decision Patrik E4a)
 *
 * @details
 * Every shader field expects a fixed entry point (`mainImage`, `warp`,
 * `color`, `force`, ISF `main`, MilkDrop `shader_body`). Whoever fills a field
 * from scratch gets a starting point here: **"Empty"** (only the function body —
 * comes from the code and is therefore never missing) and simple templates as files.
 *
 * Key = contract, extended by the stage for fields with two stages:
 * `shadertoy`, `meshwarp`, `pixelfilter`, `gpuparticles`, `isffilter`,
 * `isffilter/vs`, `milkdrop/warp`, `milkdrop/comp`. The key is
 * also the subfolder:
 *
 *     asset/shadertemplates/<key>/<name>.<extension>   (bundled)
 *     <AppData>/shadertemplates/<key>/<name>.<extension> (own)
 *
 * If names are the same, the own file wins (like `NodePresetStore`).
 * Selection happens only in the large editor (decision Patrik S83), not in the panel.
 * No GL, no GUI — fully unit-testable.
 ****************************************************************************************
 */

#pragma once

#include <QString>
#include <QStringList>

#include <vector>

namespace lumi::multieffect::shadertemplates {

struct Entry
{
    QString name;        ///< Display name (= file name without extension; "Empty" for the body)
    QString text;        ///< Shader-Text
    QString filePath;        ///< File (empty for the body from the code)
    bool builtin{true};  ///< false = own template in the user folder
};

/// All known keys (SSOT for tests and panel).
[[nodiscard]] const QStringList& keys();

/// Only the function body of the contract — empty for an unknown key.
[[nodiscard]] QString emptyBody(const QString& key);

/// File extension of the templates of a key (`glsl`, `hlsl`, `fs`, `vs`).
[[nodiscard]] QString extension(const QString& key);

/**
 * Templates of a key: first "Empty" (from the code), then the files
 * sorted by name. Unknown key → empty list.
 */
[[nodiscard]] std::vector<Entry> list(const QString& key);

/**
 * Saves `text` as an own template (the name is cleaned up). Overwrites an
 * own file of the same name. false = write error or unknown key.
 */
[[nodiscard]] bool save(const QString& key, const QString& name, const QString& text,
                             QString* outPath = nullptr);

/// Directory of the bundled templates of a key (empty = not found).
[[nodiscard]] QString assetDir(const QString& key);

/// Directory of the own templates of a key (is not created).
[[nodiscard]] QString userDir(const QString& key);

/// For tests only: root with `asset/` and `user/` below it (empty = normal).
void setRootForTesting(const QString& root);

}  // namespace lumi::multieffect::shadertemplates
