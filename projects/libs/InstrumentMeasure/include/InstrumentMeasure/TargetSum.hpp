/**
 ****************************************************************************************
 * @file   TargetSum.hpp
 * @brief  7.5.9 (SM4 b): the model against target and tolerance of *Salamander* — per key and quantity the ratio
 *         of the deviation to the tolerance, the sum of squares as the target of the search
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S161: ZF1 a, ZF2 a, ZF4 a, ZF5 a, ZF7 a, SG1
 *         a, UG1 a)
 *
 * @details
 * Pure C++ without Qt. Per key and quantity from `werte/salamander_ziel.txt` (`readTargets`): target z, tolerance τ, scale.
 * The model value m is the median over the layers of the model at the channel mean (`targetFrom`, like the target
 * itself). The
 * deviation d in the scale of the quantity (`distanceIn`: factor |ln m/z|, dB and cents |m − z|) divided by the
 * tolerance, which is never smaller than the measuring accuracy (UG1 a, `lowerLimit`): r = d / max(τ, τ_min). Matched
 * for r ≤ 1 (ZF1 a); the target of the search is Σ r² over all quantities of all keys (ZF5 a). A quantity with a target
 * that the model does not yield (e.g. a partial that dies away before the range of the structure) counts with r = 10
 * (`kMissingRatio`, Claude's reading S161 as in RV1 a); quantities without a target do not count (ZF7 a).
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace lumi::measure
{

/// The lower limit of the tolerance (UG1 a): the measuring accuracy on synthetic signals (Spielweisen_Konzept 31d-1:
/// decay times to 3 %, levels to 0.5 dB, beating to 2 %).
inline const double kLowerLimitFactor = std::log(1.03);
inline constexpr double kLowerLimitDb = 0.5;
inline constexpr double kLowerLimitCentShare = 0.02;

/// The ratio of a quantity with a target that the model does not yield (Claude's reading S161).
inline constexpr double kMissingRatio = 10.0;

/// The smallest tolerance in the scale of a quantity (UG1 a); for cents a share of the target.
double lowerLimit(Scale scale, double target);

/// A quantity at one key: model value, target, effective tolerance (with lower limit) and their ratio.
struct Deviation
{
    std::string size;
    Scale scale = Scale::Decibel;
    double model = 0.0;
    double target = 0.0;
    double tolerance = 0.0;
    double ratio = 0.0;
    /// The ratio with its sign (7.5.10): (m − z) / τ, for a factor ln(m/z) / τ — the residual of the search; |residual|
    /// = ratio. If the model value is missing, `kMissingRatio`.
    double residual = 0.0;
    bool hit = false;
    bool missing = false;
};

/// One key: its quantities (in the order of the target), Σ r², how many are matched and how many are missing.
struct KeySum
{
    int midi = 0;
    std::vector<Deviation> quantities;
    double sum = 0.0;
    int hit = 0;
    int missingCount = 0;
    bool done = false;
};

/// Compares the quantities of the model at one key (`model`: per quantity the values per layer) with their target.
KeySum compare(int midi, const KeyTargets& target, const std::vector<QuantityPerLayer>& model);

/// The quantities of the model at one key (ZF2 a with HU2 a): at the structure of the target for each partial 1–3
/// (`structureQuantities`), and the whole tone down to −20/−30/−40 dB. `layers[e]` and `measurements[e]` are the same layer
/// of the model (from `measureTone` with `envelopes`); the whole tone is the same in both channels there (channel mean).
/// Unlike in `envelopeQuantities`, every layer passed in counts — the model only computes the layers of the search (SG1 a).
std::vector<QuantityPerLayer> modelQuantities(const std::vector<ToneEnvelopes>& layers,
                                                  const std::vector<std::array<ChannelMeasurement, 2>>& measurements, const ToneStructure& structure);

/// The residuals of all keys one after the other, per key in the order of its quantities (that of the target) — the vector
/// whose sum of squares Levenberg–Marquardt lowers (7.5.10). The rows of one key lie together.
std::vector<double> residuals(const std::vector<KeySum>& keys);

/// Over all keys: Σ r², matched and all quantities, missing ones, finished keys and the outliers (a key above
/// three times the mean of the key sums, SP2 a).
struct Total
{
    double sum = 0.0;
    int quantities = 0;
    int hit = 0;
    int missingCount = 0;
    int keys = 0;
    int done = 0;
    std::vector<int> outliers;
};

Total total(const std::vector<KeySum>& keys);

/// The report: one line per key (Σ r², matched / all, missing, the three largest r with their quantity), then the
/// total line; with `itemized` also every quantity per key (model, target, tolerance, r).
std::string formatReport(const std::vector<KeySum>& keys, bool itemized = false);

}  // namespace lumi::measure
