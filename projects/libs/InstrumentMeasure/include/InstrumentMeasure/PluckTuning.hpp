/**
 * @file PluckTuning.hpp
 * @brief Tuning at the `pluckedString` core (family 2), algorithm version 2: the table of the round-trip filter,
 *        designed from the strings (Instrumente_IC_Konzept.md ZK1 a, IK2-11 a; 34k-7c, 34k-7d-3, 34k-7d-4)
 *
 * **Tuner** (34k-7d-4): tunes the tuned value `loopFilterTable` — harp and harpsichord per key
 * (`designRoundTripPerKey`), guitar, lute and oud per string of the set (`designRoundTripPerString`); `InstrumentTuneTool`
 * writes it into the `.lvinst`. The part after IC (the factor on the delays `delayFactor`, IC `tune`, and the
 * measurement of the sum) went with algorithm version 1 (ZB1 a, S224).
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentMeasure/RoundTripDesign.hpp"
#include "InstrumentModels/pluck/Strings.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "InstrumentModels/pluck/Pluck.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace lumi::measure
{

/// The tuner of the `pluckedString` core: the table of the round-trip filter (`loopFilterTable`) from the strings of the
/// values — per string of the set or per key (ZK1 a; all five instruments together around 2 h, can be limited
/// with `LUMIVIZ_POOL_THREADS`).
[[nodiscard]] Tuner pluckTuner();

// ---------------------------------------------------------------- Algorithm version 2 (34k-7d-3, ZK1 a)

/// The table of the round-trip filter of an instrument, designed (`roundTrip::designPerKey` / `designPerString`), with the
/// rating per position by UL2 a.
struct RoundTripTableDesign
{
    std::vector<core_models::pluck::RoundTripEntry> entries;
    /// per position a name (`T60`, `Course 1.2 Buende` …) and its rating; per string four: at the frets, halfway,
    /// at eighths, at foreign positions
    std::vector<std::pair<std::string, roundtrip::Rating>> ratings;
    std::vector<std::string> errorText;  ///< positions for which the design found nothing
    double seconds = 0.0;
};

/// Per key `from` … `to` (harp, harpsichord); keys without a string (`std::nullopt`) are missing from the table.
[[nodiscard]] RoundTripTableDesign designRoundTripPerKey(int from, int to,
                                                     const std::function<std::optional<core_models::pluck::KeyString>(int)>& stringIndex);
/// The strings of the harp in the settings that are not the string of their key (PD4 a; `pedalPositions`), only the white
/// keys `from` … `to`.
[[nodiscard]] RoundTripTableDesign designRoundTripPedals(const core_models::pluck::PluckPerformance& performance, int from, int to);
/// Per string of the set (guitar, lute, oud); a string in unison with the first of its course gets no table of its own
/// (its detuning is a placement on the same one). Only the courses `courseFrom` … `courseTo` (index in the set from the
/// lowest on; −1 = to the last) — this way a long design can be split into pieces.
[[nodiscard]] RoundTripTableDesign designRoundTripPerString(const core_models::pluck::StringSet& set, int courseFrom = 0, int courseTo = -1);

}  // namespace lumi::measure
