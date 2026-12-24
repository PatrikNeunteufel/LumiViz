/**
 * @file Noises.hpp
 * @brief Loop: the mechanical noises of a grand piano — key release and sustain pedal
 *        (docs/audio/Spielweisen_Konzept.md §4.1, UF10 a, GR2 a)
 *
 * An instrument with `Keyboard::noises` plays them as equipment of the keyboard, not as a layer: planning puts
 * a release at the end of each note (the key goes up even if the pedal holds the tone) and a pedal noise at every
 * change of the sustain lane. The sounds are files under `asset/loop/samples/noises` (`make_noises.py`, from
 * *Salamander Grand Piano V3*), their name is `noise:<File>`; `soundFile` resolves it, they are loaded like any sample.
 *
 * The level follows the SFZ of *Salamander* (release −37 dB, 2 dB less per second of hold time, velocity tracking 82 %;
 * pedal down −20 dB, up −19 dB), converted to our grand piano: at `level` 4.7215 its median is 3.85 dB below the recording
 * (12 keys ff against v16, S303; `docs/modellierung/hammer-saite/2026-12-21_S302_befund_geraeusche.md`). They follow the
 * `level` of the instrument.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Info.hpp"
#include "loop/Loop.hpp"  // Frozen

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::loop
{

struct Instrument;

/// Does the name have the prefix `noise:`?
[[nodiscard]] bool isNoiseSound(const QString& sound);
/// The file name without extension for a noise; empty = not a noise or a name with characters that are not allowed.
[[nodiscard]] QString noiseName(const QString& sound);

/// The info for an instrument; empty without a keyboard or without noises.
[[nodiscard]] std::optional<NoiseInfo> noiseInfo(const Instrument& instrument);

/// The factor of the release of a note with the volume `loudness` after `holdS` seconds, without pattern and fader.
[[nodiscard]] double releaseFactor(const NoiseInfo& info, double loudness, double holdS);
/// The factor of the pedal noise, `ab` = pressed.
[[nodiscard]] double pedalFactor(const NoiseInfo& info, bool from);

/// A noise as `plane` needs it.
struct PlannedNoise
{
    QString name;
    double step = 0.0;  ///< its position in the pass, in steps
    double factor = 0.0;   ///< level times volume of the pattern
    std::size_t clip = 0;  ///< its clip in the channel
};

/// The noises of a channel, ordered by position. Frozen clips and muted patterns have none.
[[nodiscard]] std::vector<PlannedNoise> noisesInChannel(const Loop& loop, std::size_t channel, const InstrumentLookup& strings,
                                                                const Frozen& frozen = {});

}  // namespace lumi::loop
