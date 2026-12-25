/**
 * @file RoundTripTable.hpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the table of the round-trip filter as a list of the
 *        parameter table (Instrumente_IC_Konzept.md ZK1 a — a tuned value; UL3 a, UL3-1 a; partial plan 34k-7d-3)
 *
 * The tuner (`InstrumentMeasure/PluckTuning`) designs the table from the strings, `InstrumentTuneTool` writes it to
 * the `.lvinst`, the core reads it. One list, one entry per position of the design:
 *
 * - **per key** (harp, harpsichord; `key` ≥ 0): the chain as biquads (r, θ), the loss (one position, b and a) and the
 *   order of the Thiran term (5, 3 or 1 — the first one that met UL2 a).
 * - **per string and pedal** (harp, PD4 a; additionally `stringKey` ≥ 0): the string of a white key in a position that
 *   is not the string of the key — C♭ is `key` 59, `stringKey` 60 (the pedal is `key` − `stringKey`). An entry without
 *   `stringKey` is the string of the key (KQ22 a: the white key in ♮, the black one the string below it in ♯).
 * - **per string** (guitar, lute, oud; `course` ≥ 0, `string` within the course): per biquad the Legendre series of
 *   logit(r / 0.99) and logit(θ / π), the loss at the frets and halfway between them (placement and b, a). Thiran 5.
 *
 * Each entry carries the rate it was designed for (`rate`, SU1 a: `RoundTripFilter::rate` or `StringTable::rate`;
 * always written, without the field 48 000 — that is how the tables up to S225 were made); the core only takes entries
 * of its own rate (`kLoopRate`).
 *
 * N and D of the term are not included: the core tunes them to the fundamental at runtime (`roundTrip::tuneAtFundamental`,
 * bit for bit like the design). Frets and scale length come from the string set, not from the table. Number sequences are
 * stored as lists of entries with the field `value`.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentModels/common/RoundTrip.hpp"

#include <string_view>
#include <vector>

namespace lumi::core_models::pluck
{

/// The name of the tuned value in the table of the core.
inline constexpr std::string_view kRoundTripTable = "loopFilterTable";

/// The same table for the strings of the 4' on the harpsichord (S304), per key; empty on instruments without registers.
/// A tuned value of its own: it depends only on the curves of the 4', the table of the other strings stays valid.
inline constexpr std::string_view kFourFootTable = "fourFootFilterTable";

/// An entry of the table.
struct RoundTripEntry
{
    int key = -1;  ///< per key: the key; otherwise −1
    int stringKey = -1;  ///< harp: the white key of the string if it is not the string of the key (PD4 a); otherwise −1
    int course = -1;   ///< per string: the course (string of the set, as the app counts it); otherwise −1
    int string = 0;   ///< per string: the string within the course (lute: 1 is the octave string)
    /// per key: rate, chain, loss and order of the term; N and D stay 0 / 4.5 (the core tunes them)
    roundtrip::RoundTripFilter filter;
    /// per string: rate, degree, series and loss; frets and scale length stay 0 (the core sets them from the string set)

    /// The rate of the entry (per key that of the filter, per string that of the table).
    [[nodiscard]] double rate() const { return key >= 0 ? filter.rate : table.rate; }
    roundtrip::StringTable table;

    [[nodiscard]] bool operator==(const RoundTripEntry&) const = default;
};

/// The spec of the list (without `tuned`, which the table of the core sets).
[[nodiscard]] ParameterSpec roundTripTableSpec();

/// The entries as a list of the parameter table and back (lossless). The list is always ordered by key, string key,
/// course, string (S244) — the core searches per entry, the order makes the written table unique.
[[nodiscard]] List roundTripTableList(const std::vector<RoundTripEntry>& entries);
[[nodiscard]] std::vector<RoundTripEntry> roundTripTableEntries(const List& list);

}  // namespace lumi::core_models::pluck
