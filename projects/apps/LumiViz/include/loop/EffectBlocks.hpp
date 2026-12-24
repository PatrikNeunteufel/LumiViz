/**
 * @file EffectBlocks.hpp
 * @brief Loop: what the chains of effect blocks on layer and clip have in
 *        common (docs/audio/Loop_Konzept.md §4j, stage 16; Patrik's decisions
 *        S117: K1 a one chain, K4 a at most eight)
 *
 * The path of the tone is a **chain** in both places: on the layer of an
 * instrument (Filter, Drive, Envelope — `LayerEffectBlock`, Instrument.hpp),
 * on the clip (Filter, Distortion, Echo, Reverb — `ClipEffectBlock`, Loop.hpp).
 * Only what both share is here. No Qt widget, no audio engine.
 */
#pragma once

#include <QLatin1String>
#include <QString>

namespace lumi::loop
{

/// The maximum number of effect blocks in a chain, the same for layer and clip
/// (K4 a); Envelope counts, disabled ones too. A file with more is cut off after
/// the eighth.
inline constexpr int kEffectBlocksMax = 8;

/// The kind of a filter (stage 11e; sketch approved, Patrik S116). The low-pass
/// lets through what lies below the cutoff, the high-pass what lies above it, the
/// band-pass what lies around it.
enum class FilterKind : int
{
    LowPass = 0,
    HighPass,
    Bandpass,
};

/// How the kind appears in a file: `lowpass`, `highpass`, `bandpass`.
[[nodiscard]] inline QLatin1String filterKindName(FilterKind kind)
{
    return QLatin1String(kind == FilterKind::HighPass ? "highpass" : kind == FilterKind::Bandpass ? "bandpass" : "lowpass");
}
/// If the kind is missing or unknown, the low-pass applies.
[[nodiscard]] inline FilterKind filterKindFrom(const QString& name)
{
    return name == QLatin1String("highpass")   ? FilterKind::HighPass
           : name == QLatin1String("bandpass") ? FilterKind::Bandpass
                                               : FilterKind::LowPass;
}

}  // namespace lumi::loop
