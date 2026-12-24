/**
 * @file BrassCore.hpp
 * @brief InstrumentModels, core `lipReed` (class 7, lip and tube): table, values ↔ performance, adapter, the presets of the
 *        instruments (Instrumente_IC_Konzept.md 34m-2, IK2-3 a, IK2-4 a, IK2-8 a, IK2-10 a, IK2-11 a)
 *
 * **Algorithm version 2** (34m-7b, LR28 a): replaces the port from IC (algorithm version 1, evidenced by S247).
 *
 * **One core, three instruments** (KS1 a): the table carries the possible key range MIDI 21–108, each instrument its
 * own in `noteMin`/`noteMax` and the playable keys as the list `keys` with the natural tone (group *Keys*). The
 * groups follow the sections of `BrassPerformance`: *Bore* (kind of tube `loop` / `modal`, cylinder, slide, valves as a
 * list, the sections behind the cylinder as a list, wall losses, poles of the modal tube, brassiness), *Mouthpiece*
 * (mouthpiece and leadpipe as a list — on the modal tube the whole bore — and the length of the mouthpiece), *Lip* (with
 * the law of the rest gap, LR25 a), *Blowing* (factors for pp and ff, blowing onset, release, slide motion,
 * vocal tract, growl), *Mutes* (list), *Tunable*, *Output*. The termination is always the unflanged one after Silva et al.
 * (LR20 a). **Tuned** (IK2-11 a) are the lip per note at pp, mf, ff (`lipRatioPp`, `lipRatio`, `lipRatioFf`:
 * f_L/target tone), the extra length of the cylinder per note (`slideExtension`: slide position or fingering), the
 * threshold per note (`blowingThreshold`) and the end of the characteristic curve (`blowingEnd`) — the tuner
 * `InstrumentMeasure/BlechStimmen` (new in 34m-7d). The reference `outputReference` is set by `core::normalizeByTable`
 * with the probe of LumiViz (middle of the key range, 1 s).
 *
 * **Adapter** (in 34m-2 as in IC: fixed values at the start of the first note): the notes of the job are the chain (T2 a: a
 * chain of connected notes is one tone; chain path — the app combines slurred notes into one job), each note from
 * its start, the target tone from the key (equal-tempered or natural tone, LR10 a), not from `hz`; a key outside
 * the list does not sound; since 34m-10h-1 strength and rest per note of the chain at its key and its velocity level
 * (`ChainNote::velocityLevel`, if not given that of the job; `BrassStroke::perLink`); held until the end of the last
 * note, after which the pressure drops off within `releaseTime`. The expression (lane `expression` at the start, 1
 * without a lane — SK4 a) selects the pressure according to LR14 a (1.25 … 3.4 times the threshold, at most the end of
 * the characteristic curve), `pitch` (cents) detunes lip and slide, `vibrato` (cents) modulates the lip at 5 Hz. The
 * velocity level has no effect until 34m-8; mutes, wah-wah, fall, doit and growl are reached only by the direct call —
 * the path of the app comes with 34m-8 (running excitation, articulations).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::brass
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, IK2-8 a: after the method).
inline constexpr std::string_view kCoreName = "lipReed";

/// The names of the tuned values, in the order of the table.
inline constexpr std::string_view kLip = "lipRatio";
inline constexpr std::string_view kLipSoft = "lipRatioPp";
inline constexpr std::string_view kLipLoud = "lipRatioFf";
inline constexpr std::string_view kSlide = "slideExtension";
inline constexpr std::string_view kThreshold = "blowingThreshold";
inline constexpr std::string_view kEnd = "blowingEnd";
/// LR16 a (new, S271): the largest opening of the lip in the steady state above the rest gap at mf, pp, ff.
inline constexpr std::string_view kOpening = "lipOpening";
inline constexpr std::string_view kOpeningSoft = "lipOpeningPp";
inline constexpr std::string_view kOpeningLoud = "lipOpeningFf";
/// BW4 a (S271): the release tail after the end of the hold, measured at pp down to −60 dB (like `releaseTime` of the
/// reed, ZV11 a).
inline constexpr std::string_view kTail = "releaseTime";
/// ST1-2 a (S282): the share of a lip offset in the played tone per key at mf (played cents per cent on *lip*) —
/// the spread per occurrence divides its standard deviation by it (`spreadOnLip`); does not enter the tone.
inline constexpr std::string_view kLipShare = "lipPitchShare";
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";
/// The internal quantity: the pressure at the lip (in the mouthpiece) per frame, Pa.
inline constexpr std::string_view kInnerCup = "mouthpiecePressure";
/// 34m-8 (BW3 a): the switch lanes of the core — the mute (integer, 0 = open; at the start of each chain) and the hand
/// on the mute (1 = open … 0 = closed, over time). Same names in the table: the values without a lane and the range of
/// the lane.
inline constexpr std::string_view kLaneMute = "mute";
inline constexpr std::string_view kLaneWah = "wah";
/// 34m-10e (AT3 a, AT3-1 a): the line *Breath*, 0 … 1, default 1 — multiplied by velocity level and expression it
/// selects blowing pressure and tuned lip (AT3-2 a)
inline constexpr std::string_view kLaneBreath = "breath";
/// SB1 a, SB1-1 a (S284): the line *Breath* goes up to 2 — above 1 a boost on the velocity level in dB (level + 40 · lg
/// (expression × breath), at most ff; `levelWithFactor`); since XB1 a (S296) also below 1.
inline constexpr double kBreathMax = kBreathFactorMax;
/// 34m-10e (AT3 a): the line *Lip*, the deviation of the lip frequency from the tuned one in cents, default 0; the
/// slide does not follow it
inline constexpr std::string_view kLaneLip = "lip";
/// The limit of the line *Lip* in cents (set by Claude, S280: one octave per direction — beyond that the lip jumps to
/// another natural tone anyway)
inline constexpr double kLipCentMax = 1200.0;
/// 34m-8 (sketch S271): the kinds of a mute (field `kind` of the list `mutes`).
inline constexpr std::array<std::string_view, 6> kMuteKinds = {"straight", "cup", "harmon", "plunger", "bucket", "practice"};

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const BrassPerformance& performance);
/// The performance from sanitized values, prepared (`prepare`); if a value is missing, the default of
/// `BrassPerformance` stays.
[[nodiscard]] BrassPerformance performanceFrom(const Values& values);

/// The stroke for the notes of a job (see header); the target tone per note from the performance (`targetToneHz`).
[[nodiscard]] BrassStroke strokeFrom(const ToneJob& job, const BrassPerformance& performance);

/// A preset: an instrument of the core — name of the file, title, the values without tuned values and reference (those
/// are set by `InstrumentTuneTool`). The files come with 34m-9 (IK2-8 a), as far as 34m-6 supports them.
struct Preset
{
    std::string name;
    std::string title;
    BrassPerformance performance;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`); the table carries
    /// those of the first preset. Empty in 34m-2: the sources of the class enter the register with 34m-5 and 34m-7
    SourcesPerValue sources;
};
/// The three presets in the order of the IC defaults (trombone, alphorn, trumpet).
[[nodiscard]] const std::vector<Preset>& presets();
/// The values of a preset with their sources (QM1 a): `valuesFrom(performance)`, plus for each value without a curve
/// the sources of the preset, otherwise `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& preset);

/// A brass instrument behind `ToneCore`.
class BrassCore final : public ToneCore
{
public:
    explicit BrassCore(BrassPerformance performance);

    /// BW4 a: the tuned release tail of the last note (`releaseTime`, at pp down to −60 dB, including the pressure
    /// release); 1 s without tuning.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// The chain (chain path) with `job.frames` values; silent without a note. Internal quantity `mouthpiecePressure`.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const BrassPerformance& performance() const { return m_performance; }

private:
    BrassPerformance m_performance;
};

}  // namespace lumi::core_models::brass
