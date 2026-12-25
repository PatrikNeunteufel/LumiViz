/**
 ****************************************************************************************
 * @file   Probe.hpp
 * @brief  7.5.12: the evaluation of the probe by HW2 a, HW3 a and HW4 a — reading reports, uniqueness over the
 *         starting points, sign test with Holm, outliers (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik
 *         S164)
 *
 * @details
 * Pure C++ without Qt. `readReport` reads the quantities per key from a report of `formatReport(…, true)` (section
 * "## Je Taste und Groesse" of a result file of the search); the sign of the residual comes from model and target.
 * A quantity is unique (HW2 a) if the starting points end at most max(τ, S) apart on it: the largest
 * distance (smallest against largest model value) lies within τ or is audibly equal in both directions (Claude's reading
 * S165: with unequal limits below/above the tighter one thus applies); if the quantity is missing at one starting point, it
 * is not unique (reading S165). A quantity is systematic (HW4 a) if its keys that are not audibly matched deviate in one
 * direction in the sign test (two-sided, exact), Holm over the quantities with at least one such
 * key, α = 0.05; missing model values have no sign and do not count (reading S165). Outlier: not audibly
 * matched and |r| above three times the median of |r| over all keys of the quantity.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/HearingThresholds.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace lumi::measure
{

/// The quantities per key from a report `formatReport(…, true)`: only the section "## Je Taste und Groesse" if the
/// file has it, otherwise the whole file.
std::vector<KeySum> readReport(const std::filesystem::path& filePath);

/// A quantity at one key over the starting points (HW2 a, see file header).
bool uniqueByHw2(const HearingThresholds& thresholds, const std::vector<const Deviation*>& perStart);

/// The exact sign test, two-sided: k of n in one direction, p = min(1, 2·P(X ≤ min(k, n − k))).
double signTestP(int k, int n);

/// Holm: for each p-value whether it is rejected after the stepwise correction (α).
std::vector<bool> holm(const std::vector<double>& p, double alpha = 0.05);

/// Per quantity (HW4 a): the keys not audibly matched, how many of them are too large (model above target), p, whether
/// systematic, the outliers.
struct QuantityFinding
{
    std::string size;
    int keys = 0;
    int notHit = 0;  ///< with a sign (without missing ones)
    int missingCount = 0;
    int tooLarge = 0;
    double p = 1.0;
    bool systematic = false;
    std::vector<int> outliers;
};

std::vector<QuantityFinding> findSystematic(const HearingThresholds& thresholds, const std::vector<KeySum>& keys, double alpha = 0.05);

/// Numbers over all keys: matched by ZF1 a, audibly equal alone (|d| ≤ S) and audibly matched (HW2 a).
struct HearingCounts
{
    int quantities = 0;
    int hit = 0;
    int audiblySame = 0;
    int audiblyHit = 0;
};

HearingCounts hearingCounts(const HearingThresholds& thresholds, const std::vector<KeySum>& keys);

}  // namespace lumi::measure
