/**
 * @file Info.hpp
 * @brief Loop: what the planning learns about an instrument — the info by
 *        name (Patrik's decisions S132: S-A1 a; S146: HT5 a)
 *
 * The planning (`plane`, `Loop::soundNames`, Freeze, Export, Composer) knows no
 * instruments; it is handed an info. Since stage 31b (HT5 a) the info carries
 * everything that determines the names of the tones: the strings of a string instrument and
 * whether the tones carry the velocity level (since 34d from the info of the core, HK2 a).
 * Whoever knows instruments supplies it (`instrumentInfo`, Instrument.hpp).
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/StringSets.hpp"

#include <QString>

#include "loop/Keyboard.hpp"  // KeyNoises (S303)

#include "InstrumentCore/ToneCore.hpp"  // core::FlowLaw (34m-10f-3)

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// A switch read by the core of an instrument (GS-5-1, GS12 a): a switch lane of the pattern with this name
/// sets it at the start of every note. The range comes from the spec of the same name in the table of the core (the pedals
/// of the harp −1 … 1, integer), otherwise 0 … 1.
struct CoreSwitch
{
    QString name;
    double from = 0.0;
    double to = 1.0;
    bool integer = false;
    /// Since 34m-8 (BW5 a): the value without a lane — that of the instrument (`Layer::coreValues`), otherwise the
    /// default of the table; it applies before the first point of a lane in every pass
    double defaultValue = 0.0;
    /// Since 34m-8 (sketch S271): the names of the steps 0, 1, … of an integer lane (`core::CoreType::stepNames`, for
    /// example `mute`: open, straight, cup, harmon); empty = without names. If there are names, the lane reaches to the
    /// last step.
    std::vector<QString> steps;

    [[nodiscard]] bool operator==(const CoreSwitch&) const = default;
};

/// Since 34m-10e (AT3-1 a): a line read by the core of an instrument (`core::CoreLine`) — a line lane of the
/// pattern with this name gives it its values over the tone, clamped to `from` … `to`; without points `defaultValue`
/// applies.
struct CoreLineSpec
{
    QString name;
    double from = 0.0;
    double to = 1.0;
    double defaultValue = 0.0;
    QString unit;  ///< for example `cent`; empty = without
    QString meaning{};  ///< since 38-8: what its ends are (`core::CoreLine::meaning`, not translated)

    [[nodiscard]] bool operator==(const CoreLineSpec&) const = default;
};

/// Since GS-5-4 / GS-5-5 (GS13 a, GS14 a): a harp with pedal mechanism — the diagram of the table (C D E F G A B, −1 … 1)
/// and the range of its strings. With it the planning finds the string of a note under the diagram
/// (`playedNaturalNote`, like the core), the flageolet (partial 2) and the end of *Let ring*.
struct HarpInfo
{
    std::array<int, 7> table{};
    int noteMin = 0;
    int noteMax = 127;

    [[nodiscard]] bool operator==(const HarpInfo&) const = default;
};

struct ToneSpec;  // loop/Loop.hpp

/// Since 36-8e (BO26 a to BO28 a): a bowed instrument — its strings, without frets. With it the planning finds string,
/// stroke, double stops and broken chords (`loop/BowPlan.hpp`). Equal means: the same strings.
struct BowInfo
{
    std::vector<core_models::BowedStringRange> strings;  ///< in the order of `Note::stringIndex`, the lowest first
    /// Since 36-9d (BO40 a): how many players; from two on they share the notes of a chord, nothing is broken.
    int players = 1;
    /// Since 36-8f: where the bow turns within a tone, ms from its start; empty = the core does not say.
    std::function<std::vector<int>(const ToneSpec& tone)> turns;

    [[nodiscard]] bool operator==(const BowInfo& o) const { return strings == o.strings && players == o.players; }
};

/// Since 34m-10f-3 (AZ1 a, LV1 a): how an instrument breathes — its flow law (`core::CoreType::flowLawFrom` from the
/// values of the first enabled core layer with a law) and the line that forms the factor together with the expression.
/// Equal means: the same law (the same pointer) and the same line.
struct FlowInfo
{
    std::shared_ptr<const core_models::FlowLaw> law;
    QString breathLine;  ///< empty = none (the factor is then the expression alone)
    /// Since 37-8e: how *Subtone* and *Staccato* breathe (`core::CoreType::reedAirLawsFrom`); empty = like any note.
    std::shared_ptr<const core_models::ReedAirLaws> reed{};

    [[nodiscard]] bool operator==(const FlowInfo& o) const { return law == o.law && breathLine == o.breathLine && reed == o.reed; }
};

/// Since 34m-10f-5 (ST1 a, ST1-1 a): how the intonation of an instrument spreads — per key the standard deviation in cents
/// (`core::CoreType::spreadLawFrom` from the values of the first enabled core layer with a law) and the line of the core
/// to which the offset per occurrence goes. Equal means: the same law (the same pointer) and the same line.
struct SpreadInfo
{
    std::shared_ptr<const core_models::SpreadLaw> law;
    QString line;

    [[nodiscard]] bool operator==(const SpreadInfo& o) const { return law == o.law && line == o.line; }
};

/// Since S306 (HP7-3 a, HP7-4 a): the damper of an instrument with a hammer string — the lane *Sustain* sets it to 16
/// steps. Equal means: the same law (the same pointer), the same lane, the same layers.
struct DamperInfo
{
    /// How long (s to −60 dB) a played pitch sounds at a step — the longest of the layers with a damper, their
    /// offset included; 0 = no damper at this key.
    std::shared_ptr<const core_models::DamperLaw> law;
    QString lane;  ///< the lane of the core (`core::CoreInfo::damperLane`)
    /// Do layers without a damper sound alongside? The pedal holds those as before from `kPedalThreshold` (SK6 a).
    bool otherLayers = false;

    [[nodiscard]] bool operator==(const DamperInfo& o) const
    {
        return law == o.law && lane == o.lane && otherLayers == o.otherLayers;
    }
};

}  // namespace lumi::loop

namespace lumi::core_models::hammer
{
class SympatheticResonance;
}

namespace lumi::loop
{

/// Since 31e-2 (UF8 a, MS1 a): what the planning needs for the sympathetic resonance of an instrument
/// (`loop/SympatheticResonance.hpp`) — the model of the core, the core of the layer (it says how long the force of a
/// tone acts), offset and onset of the layer. Equal means: the same model and the same core (the same pointers), the
/// same layer.
struct SympatheticInfo
{
    std::shared_ptr<const core_models::hammer::SympatheticResonance> model;
    std::shared_ptr<const core_models::ToneCore> toneCore;
    int offset = 0;         ///< semitones of the layer
    double onsetMs = 0.0;  ///< its onset

    [[nodiscard]] bool operator==(const SympatheticInfo&) const = default;
};

/// Since S303 (GR2 a): the noises of the mechanism (`loop/Noises.hpp`) — which set and the `level` of the instrument.
struct NoiseInfo
{
    KeyNoises set = KeyNoises::GrandPiano;
    double loudness = 1.0;

    [[nodiscard]] bool operator==(const NoiseInfo&) const = default;
};

/// What the planning must know about an instrument.
struct InstrumentInfo
{
    /// The strings; empty = not a string instrument.
    StringSet strings;
    /// Do the tones carry the velocity level in their name (`:a<velocityLevel>`, HK2 a)? Yes, if an enabled core layer
    /// has a core whose info says so (`core::CoreInfo::velocityLevelInName`, 34d; until then `hammer`).
    bool velocityLevelInName = false;
    /// Since GS-5-1 (GS12 a): the switches of the enabled core layers — the lanes of the core without expression,
    /// pitch, vibrato and bend (`core::CoreInfo::lanes`), ordered by name. Empty = none (every switch lane
    /// stays without effect).
    std::vector<CoreSwitch> switches;
    /// Since 34m-10e (AT3-1 a): the lines of the enabled core layers (`core::CoreInfo::lines`), ordered by
    /// name; they are not listed under `switches`. Empty = none (every line lane stays without effect).
    std::vector<CoreLineSpec> lines;
    /// Since 34m-8 (BW5 a): an enabled core layer excites continuously (`core::CoreInfo::continuousExcitation`) — then
    /// its tones get the switch lanes over the whole duration (`ToneSpec::switchContour`), otherwise the value at the
    /// onset.
    bool switchesOverTime = false;
    /// Since 34m-8 (BW1 a, BW2 a), 37-8e (RO24 a, RO25 a), per instrument since 38-8 (FL34 a): which bits of `kBlown` and `kReedArticulations`
    /// the enabled core layers read (`core::blownWays`) — the tones carry no others (`ToneSpec::articulations`).
    int blownWays = 0;
    /// … and whether they read the trill of a note (`ToneSpec::trill`).
    bool trills = false;
    /// Since 38-8 (FL38 a): why a blown instrument reads none of them (`core::BlownWays::none`, not translated).
    QString unshaped;
    /// Since 38-8 (FL38 a): while this switch lane is on, the tones carry where they start (`core::CoreInfo::sharedLane`, `ToneSpec::startMs`).
    QString sharedLane;
    /// Since 34m-10h-3 (BH1 a): an enabled core layer plays slurred blown notes as one tone (`slursBlown`:
    /// computation path chain, continuous excitation, blown articulation) — *Legato*, *Slide* and *Soft tongue* then
    /// slur without a string set (`slursInPattern`).
    bool slurs = false;
    /// Since 34m-10h-3: layers that do not follow the chain sound alongside it (*Own note*) — they play their own tone
    /// per note.
    bool ownLayers = false;
    /// Since 34m-10h-3: the sounding keys of such an instrument, ascending; empty = all. A silent key does not slur.
    std::vector<int> soundingKeys;
    /// Since GS-5-4 (GS13 a, GS14 a): the harp (`harpOf`); empty for any other instrument. Its core plays *Harmonic*
    /// without a string set as a flageolet with partial 2 on the string an octave lower, and *Let ring* holds until the
    /// next pluck of the same string or the change of its pedal (`toneInClip`).
    std::optional<HarpInfo> harp;
    /// Since 36-9d (BO38 a): how long before the beat its tones begin at most, s — the lead of a section.
    double leadS = 0.0;
    /// Since 36-8e: the bow (`bowOf`); empty for any other instrument. `strings` is then empty, `slurs` is set.
    std::optional<BowInfo> bow;
    /// Since 34m-10d-1 (SA1 a): an enabled core layer computes randomness with its values
    /// (`core::CoreType::randomPerOccurrenceFrom`) — then the app plans the tones per occurrence, each with its own seed
    /// (`ToneSpec::seed`).
    bool randomPerOccurrence = false;
    /// Since 34m-10f-3: the instrument breathes (`FlowInfo`); empty = it does not — a pattern with *Lungs* then stays
    /// without effect.
    std::optional<FlowInfo> flow;
    /// Since 34m-10f-5: the intonation spreads (`SpreadInfo`); empty = it does not — a pattern with *Spread* then stays
    /// without effect.
    std::optional<SpreadInfo> spread;
    /// Since S306: the damper follows the lane *Sustain* continuously (`DamperInfo`); empty = the pedal only switches.
    std::optional<DamperInfo> damper;
    /// Since 31e-2: the strings resonate sympathetically through the body (`loop/SympatheticResonance.hpp`); empty =
    /// they do not — no window.
    std::optional<SympatheticInfo> sympatheticResonance;
    /// Since S303 (GR2 a): release and pedal noises; empty = none.
    std::optional<NoiseInfo> noises;

    InstrumentInfo() = default;
    /// An info that only knows strings — without a level in the name.
    InstrumentInfo(StringSet instrumentStrings, bool withVelocityLevel = false)  // NOLINT(google-explicit-constructor)
        : strings(std::move(instrumentStrings)), velocityLevelInName(withVelocityLevel)
    {
    }

    [[nodiscard]] bool operator==(const InstrumentInfo&) const = default;
};

/// The info by the name a pattern refers to. Empty (no function) = every instrument
/// counts as one without strings and without a hammer — everything as up to stage 22.
using InstrumentLookup = std::function<InstrumentInfo(const QString& instrument)>;

}  // namespace lumi::loop
