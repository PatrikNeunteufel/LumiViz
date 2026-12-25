/**
 ****************************************************************************************
 * @file   StructureMeasurement.hpp
 * @brief  7.5.8 (SM4 b): measuring a partial at the structure of the target — two straight lines with the kink of
 *         *Salamander*, the beating as a share at the frequency of *Salamander*, without detection of its own
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S161: ZF2 a, ZF3 a, ZF4 a, SG1 a)
 *
 * @details
 * Pure C++ without Qt. The structure of a partial (`PartialStructure`: range, kink, beating frequency) comes
 * once from the detection on *Salamander* (`structureFrom` per layer at the channel mean, `condenseStructure` over the
 * layers v6–v16: kink and beating where at least half of the layers detect them). At this structure
 * *both* sides are then measured (`measureAtStructure`): the first stage forward from its own peak (HU2 a), the
 * depth of the kink and the late stage (straight line on the Schroeder curve from the structure's kink on) and the
 * beating as a share of the residual at the structure's frequency (peak to peak), with the depth of the dips per
 * period of this frequency. All quantities depend smoothly on the envelope — no threshold, no choice of the
 * best candidate (ZF3 a). `structureQuantities` arranges them per layer for target and tolerance
 * (`GrandPianoMeasurement.hpp`: `targets`, `toleranceFrom`); `writeStructure` / `readStructure` keep the structure in
 * `werte/salamander_struktur.txt`.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace lumi::measure
{

/// The structure of a partial of the target (ZF3 a): the measured range in frames from the onset, the kink (where two
/// stages were detected) and the beating frequency (where one was detected). `layers`, `withKink`, `withBeating`: the
/// number of layers that contributed to the condensing.
struct PartialStructure
{
    bool present = false;
    std::size_t from = 0;
    std::size_t to = 0;
    bool kink = false;
    double kinkS = 0.0;
    bool isBeating = false;
    double beatingHz = 0.0;
    int layers = 0;
    int withKink = 0;
    int withBeating = 0;
};

/// The structure of a tone, partials 1 to `kCurvePartials` (index k − 1).
using ToneStructure = std::array<PartialStructure, kCurvePartials>;

/// Up to which frequency `miss` searches for the beating on a tone of this nominal frequency (half the window rate).
double beatingToHz(double nominalFrequency, const Settings& settings = {});

/// The structure of a partial at one layer from the channel mean, with the detection of `miss` (two stages after
/// Schroeder, beating in the residual around the stages) — only for the target (ZF3 a).
PartialStructure structureFrom(const Partial& m, double nominalFrequency, const Settings& settings = {});

/// The structure over the layers: range as median; kink and beating where at least half of the layers with a
/// range detect them (median over those); otherwise one straight line or no beating (ZF3 a, ZF7 a).
PartialStructure condenseStructure(const std::vector<PartialStructure>& layers);

/// The quantities of a partial at a foreign structure (ZF3 a).
struct StructureValues
{
    bool measured = false;
    /// The first stage from its own peak (HU2 a); `kinkDepthDb` at the structure's kink.
    Forward forward;
    /// The late stage: straight line on the Schroeder curve from the structure's kink on (without a kink: over the range).
    bool late = false;
    double t60Late = 0.0;
    /// The beating at the structure's frequency: share of the residual around the straight lines, peak to peak in dB,
    /// and the depth of the dips per period of this frequency (median), like `findBeating` — without searching for the
    /// frequency.
    bool beating = false;
    double beatingDb = 0.0;
    double dipDb = 0.0;
};

/// Measures the partial `t` at the structure `s`: within the structure's range (truncated to the envelope of `t`), two
/// straight lines with the structure's kink (where it has one), the beating at its frequency. `marginS` as in K6-1 a: the
/// straight line of the late stage ends this far before the end where enough frames remain.
StructureValues measureAtStructure(const Partial& t, const PartialStructure& s, const Settings& settings = {}, double marginS = 1.0);

/// The quantities at the structure per layer (ZF2 a with HU2 a): for each partial 1–3 `vorwaerts_t60[_k]` (factor),
/// `knick_tiefe_db[_k]` (dB), `t60_spaet[_k]` (factor), `schwebung_db_k` (dB, peak to peak at the structure's
/// frequency), `tiefe_db_k` (dB). `envelopes[e]` are the envelopes of layer e (from `kCurvesFromLayer` on, from
/// `measureTone` with `envelopes`), `structure` that of the target. The whole tone (`huelle_*_s`) does not come from
/// here (`detectionQuantities`).
std::vector<QuantityPerLayer> structureQuantities(const std::vector<ToneEnvelopes>& envelopes, const ToneStructure& structure,
                                                    const Settings& settings = {});

/// The whole tone down to −20/−30/−40 dB per layer (`huelle_20/30/40_s`, factor) from the channel measurements, like
/// `detectionQuantities`.
std::vector<QuantityPerLayer> envelopeQuantities(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                                   const std::vector<std::array<ChannelMeasurement, 2>>& single = {});

// ---------------------------------------------------------------------------------------
// The file werte/salamander_struktur.txt
// ---------------------------------------------------------------------------------------

inline const char* const kStructureHeader =
    "# Structure of the target from Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0\n"
    "# (http://creativecommons.org/licenses/by/3.0/), version 48 kHz/24 bit from archive.org, SHA-256 of the archive\n"
    "# 04a4442f2432d846f7a6aaf7156e83e06a84342f4d7475e6e070587b3b28ef21. Numbers only; written by\n"
    "# test_LoopSalamander.cpp (LUMIVIZ_SALAMANDER=<folder>), measurement PartialMeasurement.hpp / StructureMeasurement.hpp.\n"
    "# 7.5.8 (Spielweisen_Konzept ZF3 a): per key and partial 1-3 the range in frames of 10 ms from the onset\n"
    "# (median over the layers v6-v16 at the channel mean), the kink in s (0 = one straight line) and the beating in Hz\n"
    "# (0 = none) - kink and beating only where at least half of the layers detect them.\n"
    "# Line: key <Tab> partial <Tab> from <Tab> to <Tab> kink s <Tab> beating Hz <Tab> layers <Tab> with kink\n"
    "#   <Tab> with beating\n";

using Structures = std::map<int, ToneStructure>;

bool writeStructure(const std::filesystem::path& filePath, const Structures& structures);

std::optional<Structures> readStructure(const std::filesystem::path& filePath);

}  // namespace lumi::measure
