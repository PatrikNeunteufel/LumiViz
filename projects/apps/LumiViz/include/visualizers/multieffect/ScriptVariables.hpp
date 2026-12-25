/**
 ****************************************************************************************
 * @file   ScriptVariables.hpp
 * @brief  SSOT of the script variables per effect node — what the slots of a node
 *         may read and write
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Up to S78 this knowledge was in three places: in the binding lists of the
 * runtime (`MultiEffectVisualizer::run*`), in the struct comment
 * (`EffectChain.hpp`) and in a handwritten reference of the panel. The
 * three drifted apart — eight nodes promised variables that were never
 * bound, and around forty nodes showed no reference at all in the panel.
 *
 * This table is now the source for the reference in the panel. Against the
 * runtime it is secured by the test `test_ScriptVariablesGl.cpp`: it runs every
 * node with a script for one frame and checks that every name given here
 * is actually set or read by the runtime.
 *
 * Whoever gives a node a new script variable enters it HERE (plus the
 * binding in `run*`); the test reports if only one of the two sides follows.
 ****************************************************************************************
 */
#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <string>
#include <vector>

namespace lumi::multieffect {

/// One row of the variable reference.
struct ScriptVar
{
    /// One name or several, separated by " / " (e.g. "red / green / blue").
    const char* names;
    /// "in", "out", "in/out" — or "own": the name belongs to the script, the
    /// runtime does not touch it (not checked by the test).
    const char* dir;
    const char* range;
    const char* meaning;
    /// false = not checkable individually (range names like `reg00..reg99`,
    /// functions like `gmegabuf(i)`) — documentation only.
    bool probe = true;
    /// Block F (F5, S84): row generated from the field table — JSON name of the
    /// field, so that the reference can add the field tooltip. nullptr =
    /// row maintained by hand.
    const char* field = nullptr;
};

/// Which shared rows the reference appends below the node-specific ones.
enum class ScriptVarBase
{
    None,         ///< only its own rows
    Audio,        ///< + audio set (bass/mid/treb/vol/beat/time)
    ParamScript,  ///< + `b`, `w`, `h` + audio set (parameter script, strand D)
};

struct ScriptVarTable
{
    ScriptVarBase base = ScriptVarBase::None;
    std::vector<ScriptVar> vars;
};

/// The table of the node type, or nullptr if the type has no script slots.
[[nodiscard]] const ScriptVarTable* scriptVariables(const EffectParams& params);

/// The shared rows of a base (empty for `None`).
[[nodiscard]] const std::vector<ScriptVar>& scriptVarBaseRows(ScriptVarBase base);

/**
 * Does the node type have a song slot (S82)? Exactly when it has a Frame
 * slot (`frameCode`) — the song slot runs in the same engine, once per
 * song change BEFORE the Frame slot. Not included: Movement (pixel script only),
 * Milkdrop (script pipeline of its own). Effect List: only with "list code".
 */
[[nodiscard]] bool hasSongSlot(const EffectParams& params);

/**
 * Does the node type carry the switch "Script active" (S83)? Exactly when it
 * has EEL slots (`initCode`/`frameCode`/`beatCode`/`pointCode`/`pixelCode`/
 * `levelCode`, Movement: `code`). Not included: the Effect List (its own
 * `useCode`) and Milkdrop (scripts in the preset). GLSL/HLSL fields are shaders,
 * not scripts — the switch does not affect them.
 */
[[nodiscard]] bool hasScriptSwitch(const EffectParams& params);

/// Clears all EEL slots that the switch "Script active" switches off (S83).
void clearScriptSlots(EffectParams& params);

/// Splits `ScriptVar::names` into single identifiers ("a / b" -> {"a","b"}).
[[nodiscard]] std::vector<std::string> splitScriptVarNames(const char* names);

}  // namespace lumi::multieffect
