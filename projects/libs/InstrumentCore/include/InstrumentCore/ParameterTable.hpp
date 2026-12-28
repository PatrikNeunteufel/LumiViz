/**
 * @file ParameterTable.hpp
 * @brief InstrumentCore: the parameter table of a core and its values — pure data, without Qt
 *        (Instrumente_IC_Konzept.md IK2-4 a, IK2-9, IK2-11 a, §6a CK1 a)
 *
 * Every core reports a **table** through the factory: per value name, title, **group**, order (that of the table),
 * **kind** (number, integer, choice from names, switch, curve per note, list of entries), **display** (slider,
 * selection, check box, curve, dialog), unit, limits, default, scale of the curve, evidence level and origin of the
 * default; per core the key range, version of the calculation and the tuned values with their dependencies. The app
 * reads and writes the values generically by the table (`coreParams` in the `.lvinst`, version 21, 34d) — no code per
 * class.
 *
 * **Values** are an ordered list of name and `Value`. `sanitizeValues` brings them into the limits of the table and reports
 * everything that is missing or does not fit — a missing value is an error, not a silent replacement (IK2-11 a: "If a
 * tuned value is missing, loading reports an error"; all values are always written, IK2-4 a).
 *
 * **Tuned values** (IK2-11 a) are curves with evidence level *Computed*; for each one the values remember the
 * fingerprint of the inputs from which it was tuned (`tunedFrom`). `staleTunedValues` compares it with today's without
 * computing. A tuned value may depend on tuned values that come before it in the table (KS2 a, 34g-2:
 * the windows of the bow depend on the tuned level of the resonator); tuning follows the order of the table.
 *
 * **Key range** (KS1 a, 34g-2): one core can serve many instruments; if the table names `keyRangeFrom`/`keyRangeTo`,
 * every instrument carries its range as two integer values (`keyRangeOf`).
 *
 * **Unmeasured** (IK2-9, consequence S173): an instrument is unmeasured as long as a sound-determining value carries no
 * evidence level *Measured* (`isUnmeasured`) — not set by hand.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace lumi::core_models
{

struct Values;

/// A list of entries (courses, membranes, bridge modes …), each with the fields of its spec.
struct List
{
    std::vector<Values> entries;

    [[nodiscard]] bool operator==(const List& o) const;
};

/// A value: number, integer, switch, choice (name), curve per note, list.
using Value = std::variant<double, std::int64_t, bool, std::string, Curve, List>;

/// Per name of a value the keys of its sources in the register (`asset/loop/instrument_quellen.json`, QM1 a).
using SourcesPerValue = std::vector<std::pair<std::string, std::vector<std::string>>>;

/// The values of an instrument (or of an entry of a list), in the order in which they were set.
struct Values
{
    std::vector<std::pair<std::string, Value>> fields;
    /// per tuned value the fingerprint of the inputs from which it was tuned (IK2-11 a)
    std::vector<std::pair<std::string, std::string>> tunedFrom;
    /// QM1 a (34h, S180): the sources per value that is not a curve (number, integer, switch, choice, list as a whole) —
    /// a curve carries its own (`Curve::sources`). Only on the values of an instrument, not on the entries
    /// of a list. Does not count towards the comparison nor the fingerprint (like the origin of a curve).
    SourcesPerValue sources;

    [[nodiscard]] const Value* find(std::string_view name) const;
    [[nodiscard]] Value* find(std::string_view name);
    /// sets or replaces
    void set(std::string name, Value value);

    /// Read by kind; if the name is missing or has another kind: `std::out_of_range`.
    [[nodiscard]] double number(std::string_view name) const;
    [[nodiscard]] std::int64_t integer(std::string_view name) const;
    [[nodiscard]] bool switchValue(std::string_view name) const;
    [[nodiscard]] const std::string& choice(std::string_view name) const;
    [[nodiscard]] const Curve& curve(std::string_view name) const;
    [[nodiscard]] const List& list(std::string_view name) const;

    /// the remembered fingerprint of a tuned value, empty = none
    [[nodiscard]] std::string fingerprintOf(std::string_view tuned) const;
    void rememberFingerprint(std::string tuned, std::string fingerprint);

    /// the sources of a value, `nullptr` = none named
    [[nodiscard]] const std::vector<std::string>* sourcesOf(std::string_view name) const;
    /// sets or replaces
    void setSources(std::string name, std::vector<std::string> sourceKeys);

    /// equal means: the same names with the same values in the same order and the same fingerprints (the
    /// sources do not count, like the origin of a curve, `Curve::operator==`)
    [[nodiscard]] bool operator==(const Values& o) const;
};

/// What kind of value.
enum class ValueKind : int
{
    Number = 0,
    Integer = 1,
    Switch = 2,
    Choice = 3,
    Curve = 4,
    List = 5,
};

/// How the Creator shows a value (§6a, CK1 a).
enum class Rendering : int
{
    Control = 0,   ///< number, integer
    Selection = 1,  ///< choice; also an integer with few steps
    CheckBox = 2,    ///< switch (equipment)
    Curve = 3,    ///< curve per note: row with a small shape and a marker for the evidence level
    Dialog = 4,   ///< list: row with a short form and *Edit...*
};

/// The display that belongs to a kind if the table names no other.
[[nodiscard]] Rendering renderingFor(ValueKind kind);

/// A value of the table.
struct ParameterSpec
{
    std::string name;    ///< key in `coreParams` (camelCase like the `.lvinst`)
    std::string title;   ///< label in the Creator (English like the user interface)
    std::string group;  ///< one of the `ParameterTable::groups`
    ValueKind kind = ValueKind::Number;
    Rendering rendering = Rendering::Control;
    std::string unit;
    /// limits: for number and integer the value, for a curve the values of the points
    double from = 0.0;
    double to = 1.0;
    /// scale of a curve between the points (also the scale of a slider)
    Scale scale = Scale::Linear;
    /// the options of a choice
    std::vector<std::string> choices;
    /// the fields per entry of a list and their number
    std::vector<ParameterSpec> fields;
    std::size_t entriesMin = 0;
    std::size_t entriesMax = 64;
    Value defaultValue = 0.0;
    /// evidence for the default (a curve carries its own; here that for number, choice, switch, list)
    EvidenceLevel evidenceLevel = EvidenceLevel::Open;
    std::string origin;
    /// the keys of the sources of the default in the register (WZ1 a; a curve carries its own)
    std::vector<std::string> sources;
    /// counts for "unmeasured" (equipment or a reference like `outputReference` does not)
    bool definesSound = true;
    /// tuned (IK2-11 a): a curve or (since 0.8.0, ZK1 a) a list that a tool computes from other values;
    /// the default may be empty, an empty value is an error when sanitizing; nothing is tuned in the fields of a list
    bool tuned = false;
    /// what a tuned value is tuned from (names of the table); empty = from all untuned ones and the tuned ones
    /// that come before it in the table (KS2 a: tuning follows the order of the table)
    std::vector<std::string> dependsOn;
    /// Since 0.17.0 (34m-10d-1): enters the fingerprint of tuned values (`inputsFingerprint`). false for values the
    /// core does not tune with — the values of randomness, which act only with a seed (`ToneJob::seed`); changing them
    /// makes nothing tuned stale
    bool inFingerprint = true;
    /// Since 0.24.0 (34m-10h-4, XB2 a): the Creator lets this number be adjusted (slider from `from` to `to` on
    /// `scale`) in a group at the top with *Defaults*. If a tuned value depends on it, the Creator offers *Retune*
    /// (36-8g; up to 0.30.0 only values without `inFingerprint`)
    bool adjustable = false;
};

/// The table of a core.
struct ParameterTable
{
    std::string core;    ///< name in the factory, `"core"` in the `.lvinst`
    std::string title;   ///< name in the Creator ("Core · <title>")
    /// the version of the core's calculation: enters the fingerprint of tuned values
    int algorithmVersion = 1;
    /// the key range (MIDI)
    int noteMin = kNoteMin;
    int noteMax = kNoteMax;
    /// the groups in their order (collapsible in the Creator, following the sections of the IC headers)
    std::vector<std::string> groups;
    /// the values in their order
    std::vector<ParameterSpec> values;
    /// the reference of the output (IK2-10 a, 34f-3): the name of the value (number) that `normalize` sets — empty if
    /// the core carries none (the grand piano computes in `kHammerForceReference`). It does not count towards the
    /// fingerprint of tuned values: it is set after tuning and depends on them
    std::string referenceValue;
    /// this many times `normalize` computes (two if parts of the sound depend on the reference, like the noise shares
    /// of the membrane)
    int referenceRounds = 1;
    /// the key range per instrument (KS1 a, 34g-2): the names of two integer values of the table that carry the range
    /// of the instrument (one core, many instruments: marimba 36–96, glockenspiel 79–108). Empty if the range of the
    /// table applies; otherwise `noteMin`/`noteMax` are the possible range, and the playing, the probe of the reference
    /// and the view in the Creator follow that of the instrument (`keyRangeOf`). The curves are sanitized only against
    /// that of the table (KL4-1 a): a smaller range changes no sound within it.
    std::string keyRangeFrom;
    std::string keyRangeTo;
    /// Since 0.31.0 (36-8g, BO26 a): only the `adjustable` values can be edited in the Creator; the others are shown
    bool onlyAdjustable = false;
};

/// The key range of an instrument (KS1 a): from the values `keyRangeFrom`/`keyRangeTo`, clamped to the range of the
/// table; that of the table if it names none, a value is missing or the range is reversed.
[[nodiscard]] std::pair<int, int> keyRangeOf(const ParameterTable& table, const Values& values);

/// The spec with this name, or `nullptr`.
[[nodiscard]] const ParameterSpec* findSpec(const ParameterTable& table, std::string_view name);

/// What is wrong with a table (empty = good): name empty or duplicate, group not listed, default of another
/// kind, limits reversed, default outside, choice not among the options, display does not fit the kind, a
/// tuned value is not a curve, a dependency is missing or is a tuned value that does not come before it
/// (KS2 a), key range reversed, the names of the range per instrument are not integers of the table or their defaults
/// lie outside (KS1 a).
[[nodiscard]] std::vector<std::string> checkTable(const ParameterTable& table);

/// The values of the defaults (every spec in the order of the table), with the sources of the specs (QM1 a).
[[nodiscard]] Values defaults(const ParameterTable& table);

/// Sanitize the values against the table: into the order of the table, numbers and integers to the limits, curves with
/// `sanitizeCurve` to the limits and the key range of the table (KL4-1 a: the range of the instrument moves no
/// nodes; an empty one gets the default — except a tuned one; a reversed range is an error), lists per
/// entry by the fields. The sources (QM1 a) into the order of the table, per value that is not a curve; if they are
/// missing for a value, those of the spec (`ParameterSpec::sources`); sources for curves, for unknown names and on
/// entries of a list are dropped. What comes back is what is wrong: a value is missing, unknown or of another kind,
/// a choice is unknown, a list has too few or too many entries, a tuned value is empty. Empty =
/// good. A missing value is not replaced.
[[nodiscard]] std::vector<std::string> sanitizeValues(const ParameterTable& table, Values& values);

/// A value as text, unique bit for bit (numbers as hex of their 64 bits) — for fingerprints.
[[nodiscard]] std::string valueAsText(const Value& value);

/// The fingerprint of the inputs of a tuned value (IK2-11 a): SHA-256 over the core, the version of the calculation and
/// the values from which it is tuned (`dependsOn`, otherwise all untuned ones except the reference `referenceValue` and
/// the tuned ones before it, KS2 a — if an upstream tuned value changes, it goes stale too). Empty if `tuned` is not a
/// tuned value of the table.
[[nodiscard]] std::string inputsFingerprint(const ParameterTable& table, const Values& values, std::string_view tuned);

/// The tuned values whose remembered fingerprint does not match today's (or is missing), in the order of the table.
[[nodiscard]] std::vector<std::string> staleTunedValues(const ParameterTable& table, const Values& values);

/// Unmeasured (IK2-9): a sound-determining value carries no evidence level *Measured* — a curve its own, every
/// other the evidence level of its spec.
[[nodiscard]] bool isUnmeasured(const ParameterTable& table, const Values& values);

/// The name of an evidence level as it is written in the file (`measured`, `source`, `computed`, `open`), and back.
[[nodiscard]] std::string_view evidenceLevelName(EvidenceLevel evidenceLevel);
[[nodiscard]] bool evidenceLevelFromName(std::string_view name, EvidenceLevel& evidenceLevel);

}  // namespace lumi::core_models
