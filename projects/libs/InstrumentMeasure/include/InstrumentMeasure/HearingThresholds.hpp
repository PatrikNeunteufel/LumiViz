/**
 ****************************************************************************************
 * @file   HearingThresholds.hpp
 * @brief  7.5.13 B2 / 7.5.12: the hearing thresholds per measured quantity of the search — reading and applying
 *         (docs/audio/Spielweisen_Konzept.md §4.1, "7.5.13 B1"; decisions Patrik S164: HW1 a, HW2 a)
 *
 * @details
 * Pure C++ without Qt. The numbers are entered by hand in `werte/hoerschwellen.txt` (format in the file header there): per
 * line a quantity pattern (prefix, the longest match applies), the scale and the limits below (model shorter or softer) and
 * above (longer or louder). `factor`: equal for −below ≤ ln(model/target) ≤ above; `db`: equal for −below ≤ model −
 * target ≤ above; `ewert` (depth of beating and dips, peak-to-peak in dB, after Ewert 2002): m = tanh(pp·ln10/40),
 * equal if the larger value is at most pp(m_small·10^(D/20)), D = 1.2 dB for 20 lg m_small ≥ −18 dB, linear
 * up to 4.1 dB at −28 dB, 4.1 dB below that; two values both under 0.87 dB are equal. By HW2 a a quantity is audibly
 * matched if |d| ≤ τ (the tolerance with the lower limit UG1 a, i.e. r ≤ 1) or if it is audibly equal.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/TargetSum.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace lumi::measure
{

enum class HearingScale
{
    Factor,
    Decibel,
    Ewert
};

struct HearingThreshold
{
    std::string pattern;
    HearingScale scale = HearingScale::Factor;
    double bottom = 0.0;
    double top = 0.0;
    std::string source;
};

struct HearingThresholds
{
    std::vector<HearingThreshold> rows;

    /// The line with the longest matching prefix, `nullptr` if there is none.
    [[nodiscard]] const HearingThreshold* findFor(const std::string& size) const
    {
        const HearingThreshold* best = nullptr;
        for (const HearingThreshold& h : rows)
            if (size.rfind(h.pattern, 0) == 0 && (best == nullptr || h.pattern.size() > best->pattern.size())) best = &h;
        return best;
    }
};

/// The data read, or the error (file missing, line broken).
struct LoadedHearingThresholds
{
    std::optional<HearingThresholds> values;
    std::string errorText;
};

LoadedHearingThresholds readHearingThresholds(const std::filesystem::path& filePath);

/// The modulation depth m for a peak-to-peak depth in dB, and back (Ewert 2002).
double ewertM(double ppDb);

double ewertPp(double m);

/// The discrimination threshold D in dB (in 20 lg m) at the smaller depth.
double ewertD(double m);

/// Two depths (peak-to-peak in dB) audibly equal after Ewert (see file header).
bool exponentEqual(double a, double b);

/// Model and target of a quantity audibly equal by HW1 a; false if the quantity has no hearing threshold.
bool audiblySame(const HearingThresholds& thresholds, const std::string& size, double model, double target);

/// Audibly matched by HW2 a: |d| ≤ τ (r ≤ 1, ZF1 a) or audibly equal; a missing quantity never is.
bool audiblyHit(const HearingThresholds& thresholds, const Deviation& a);

}  // namespace lumi::measure
