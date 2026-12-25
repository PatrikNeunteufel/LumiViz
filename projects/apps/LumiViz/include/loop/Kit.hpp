/**
 * @file Kit.hpp
 * @brief Loop: find and load the sounds of a track
 *        (docs/audio/Loop_Konzept.md, decision L5 a, stage 5)
 *
 * A sound is a name from the bundled kit (`kit:kick` — the file
 * `asset/loop/kit/kick.wav`) or the path of a sample file. Loading goes
 * through the audio engine: decoded completely, stereo, at the sample rate at which
 * the compute core works.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QString>
#include <QStringList>

#include <vector>

namespace lumi::loop
{

/// The folder of the bundled kit: `asset/loop/kit`, searched for upwards from the
/// program folder (the anchor is `asset/loop/README.md`, as for the other
/// asset folders). Empty = not found.
[[nodiscard]] QString kitFolder();

/// The folder of the bundled samples: `asset/loop/samples` (decision 1 a,
/// Patrik S123), next to the kit. Empty = the loop folder was not found.
[[nodiscard]] QString libraryFolder();

/// The file for a sound: for `kit:<Name>` the WAV file in the kit, for
/// `lib:<Name>` the one among the bundled samples, for `user:<Name>` the
/// own sample, for `noise:<Name>` (S303) the one under `samples/noises`, otherwise the sound itself as a path. Empty =
/// no sound, a name with characters not allowed (allowed: a–z, 0–9, `_`), or the folder is not there.
[[nodiscard]] QString soundFile(const QString& sound);

/// The sounds of the bundled kit as `kit:<Name>`, sorted by name —
/// whatever is in the kit's folder as WAV. Empty = the kit is not there.
[[nodiscard]] QStringList kitSounds();

/// The bundled samples as `lib:<Name>`, sorted by name — whatever is in the
/// folder `samples` as WAV. Empty = there are none.
[[nodiscard]] QStringList librarySounds();

/// The maximum length of a sample; whatever is longer is cut off.
inline constexpr double kSoundMaxSeconds = 30.0;

/// Load the sounds for the names (`Loop::soundNames`, `Procedure::soundNames`),
/// at `rate` — one per name, in the same order. Since stage 29b from the
/// tone cache (`loop/ToneCache.hpp`): only what is not there yet is computed or
/// decoded. A sound that cannot be loaded stays
/// `nullptr` (its tracks are silent) and gets a line in `report`.
[[nodiscard]] Sounds loadSounds(const QStringList& names, IAudioEngine& engine, int rate,
                                  QStringList* report = nullptr);

}  // namespace lumi::loop
