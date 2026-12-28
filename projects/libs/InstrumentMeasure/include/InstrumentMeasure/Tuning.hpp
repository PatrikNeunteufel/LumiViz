/**
 * @file Tuning.hpp
 * @brief Tuned values and the output reference as a tool (Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a;
 *        stage 34f-3, S177)
 *
 * **Tuned values** are curves or lists that a tool computes from other values — e.g. f0 and the pressure
 * windows per note of a reed (IC `ic_stimme_zunge`), the table of the plucked string's round-trip filter (ZK1 a, a list).
 * They are data in the `.lvinst` with evidence level *calculation* and the fingerprint of the
 * inputs from which they were tuned (`core::inputsFingerprint`). Tuning happens here, in the measurement, because
 * tuning measures on the computed tone (YIN, B2); a core supplies its `Tuner` for this. The built-in ones (`tuners()`)
 * come with their families (34g: family 4, 34j: family 10, 34k: family 2).
 *
 * **The reference** (`ParameterTable::referenceValue`) is a number of the table that `core::normalizeByTable`
 * recomputes: at the middle note at velocity level 0 the tone has the peak 0.5. It is set after tuning (it depends on the
 * tuned values) and therefore does not count towards their fingerprint.
 *
 * **Stopping** (stage 31g): with a signal, `tuneAndNormalize` stops at the next step (`Cancellation.hpp`: per tone of a
 * measurement, per step of the optimizer) and leaves the values as they were.
 *
 * Without Qt; the caller reads and writes the file (`InstrumentTuneTool`, since 31g the button *Retune* in the Creator,
 * IK2-13).
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneCore.hpp"

#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lumi::measure
{

/// The tuned values a tuner computes: per name the new value — a curve or (since 0.6.0, ZK1 a) a list.
using TunedValues = std::vector<std::pair<std::string, core_models::Value>>;

/// How a core computes its tuned values: from the values (sanitized by the table) the tuned values with the
/// names `names`, in the order of the table (KS2 a) — an earlier tuned value that is not in `names` applies as
/// it is in `values`; one in `names` is retuned first, and the later ones use it.
struct Tuner
{
    std::string core;
    std::function<TunedValues(const core_models::Factory& factory, const core_models::Values& values, const std::vector<std::string>& names)> tune;
    /// Since 0.36.0 (36-7): instead of `tune` for a core whose tuned values depend on the body at the bridge (the bowed
    /// string); nullptr = a rigid bridge.
    std::function<TunedValues(const core_models::Factory& factory, const core_models::Values& values, const std::vector<std::string>& names,
                              const core_models::Bridge* bridge)>
        tuneAtBridge = nullptr;
};

/// The built-in tuners (IK2-11 a: family 4 `bar` since 34g, `ToneBarTuning.hpp`; family 10 in 34j, family 2 in 34k).
[[nodiscard]] const std::vector<Tuner>& tuners();

/// The tuner of a core in `list`, or `nullptr`.
[[nodiscard]] const Tuner* tunerFor(const std::vector<Tuner>& list, std::string_view core);

/// What `tuneAndNormalize` has done.
struct TuningReport
{
    std::vector<std::string> tuned;  ///< the retuned values
    bool withReference = false;              ///< the core carries a reference
    double referenceBefore = 0.0, reference = 0.0;
    std::vector<std::string> errorText;
    bool cancelled = false;  ///< the signal was set: `values` are unchanged, the other fields empty
    [[nodiscard]] bool changed() const { return !tuned.empty() || (withReference && reference != referenceBefore); }
};

/// Tunes the tuned values of `values` (the stale ones and the later ones that depend on one of them — KS2 a;
/// with `all`, every one), remembers their fingerprints and
/// then — with `reference` — recomputes the reference. If a core with tuned values lacks its tuner, `errorText` says so.
/// If `*cancel` is set meanwhile (nullptr = none), the calculation stops at the next step: `cancelled`, `values`
/// as before. The signal must live until the return; without it everything computes the same, bit for bit. `bridge`: the body
/// of the instrument for a tuner that needs it (`Tuner::tuneAtBridge`).
[[nodiscard]] TuningReport tuneAndNormalize(const core_models::Factory& factory, const std::vector<Tuner>& list, std::string_view core,
                                             core_models::Values& values, bool all, bool reference,
                                             const std::atomic<bool>* cancel = nullptr, const core_models::Bridge* bridge = nullptr);

/// What is stale in `values`, without computing: the tuned values with a foreign fingerprint (IK2-11 a). The reference is
/// checked by `referenceStale` (it has to compute a tone).
[[nodiscard]] std::vector<std::string> staleValues(const core_models::Factory& factory, std::string_view core, const core_models::Values& values);

/// The reference in `values` against the recomputed one: true if it deviates (relatively by more than `tolerance`). A core
/// without a reference is never stale; `fresh` (if given) receives the computed one.
[[nodiscard]] bool referenceStale(const core_models::Factory& factory, std::string_view core, const core_models::Values& values, double tolerance = 1e-12,
                                 double* fresh = nullptr);

}  // namespace lumi::measure
