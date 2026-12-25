/**
 * @file SustainedTone.hpp
 * @brief Measuring a held tone: fluctuation of pitch and level and the noise between the partials
 *        (34m-10d, AT1 a / AT2 a; taken over from the probe
 *        `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_messung.cpp`, measurement report
 *        `…/2026-12-16_S279_at1_at2_messung.md` §1)
 *
 * The same chain for recordings and model:
 * - **Window:** the held window is the longest stretch with a level (50 ms frames, power over all channels) down to
 *   6 dB below the highest frame, minus 0.15 s at both ends (`heldWindow`).
 * - **Pitch:** B2 `pitch` (YIN, 40 ms, step 5 ms) on the channel, standard deviation in cents against the median, plus the
 *   RMS in the bands 0–2, 2–8, 8–20, 20–100 Hz.
 * - **Level:** standard deviation of the dB in 50 ms frames over all channels and on the channel; bands from an
 *   envelope with frames of three periods (at least 20 ms), step 5 ms.
 * - **Noise:** comb at k · f0 (f0 per frame from B2), frames of 12 periods (at least 46 ms), Blackman-Harris, padded to
 *   double length; noise = mean power of the bins between the partials times the number of bins of the band, against the
 *   whole tone — in the bands 0.1–2, 2–8, 8–16 kHz and in octaves 125 Hz … 16 kHz; optionally against a floor.
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/BuildingBlocks.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::measure
{

/// The bands of the comb 0.1–2, 2–8, 8–16 kHz.
[[nodiscard]] const std::vector<double>& sustainedToneCombBands();
/// The octaves of the comb 125 Hz … 16 kHz.
[[nodiscard]] const std::vector<double>& sustainedToneOctaves();

/// RMS per band [from, to) Hz of a series with step `stepS` (mean subtracted, Parseval, without a window).
[[nodiscard]] std::vector<double> effectivePerBand(const std::vector<double>& series, double stepS, const std::vector<double>& limits);

/// The noise between the partials per band.
struct NoiseInComb
{
    std::vector<double> hnDb;             ///< per band, tone against noise
    std::vector<double> againstToneDb;       ///< per band, noise against the whole tone (all bands)
    std::vector<double> noiseBinMean;  ///< per band, mean power per bin between the partials
    std::size_t length = 0;               ///< frame length (for the floor with the same one)
};

/// The comb over the segment `x` with the pitch per frame `th` from B2 (f0 as a fallback where a frame is unvoiced).
[[nodiscard]] NoiseInComb noiseInComb(const std::vector<double>& x, int rate, const Pitch& th, double f0,
                                              const std::vector<double>& limits);

/// Mean power per bin per band over all frames of the stretch [from, to) with frame length `length` (without partials).
[[nodiscard]] std::vector<double> floorPerBin(const std::vector<double>& x, std::size_t from, std::size_t to, int rate, std::size_t length,
                                             const std::vector<double>& limits);

/// The floor of a file: the softest stretch of 0.25 s (five 50 ms frames), power averaged.
struct SustainedToneFloor
{
    double db = 0.0;
    std::size_t from = 0, to = 0;
};

/// The held window (see header) and the floor from the power per sample (`meanPower`, averaged over the
/// channels); empty if the signal is shorter than ten frames or the window shorter than 0.3 s.
struct HeldWindow
{
    std::size_t from = 0, to = 0;
    SustainedToneFloor noiseFloor;
};
[[nodiscard]] std::optional<HeldWindow> heldWindow(const std::vector<double>& meanPower, int rate);

/// The result of a measurement.
struct SustainedTone
{
    bool valid = false;  ///< at least half of the frames voiced
    double f0 = 0.0, windowS = 0.0, voiced = 0.0;
    double sdCent = 0.0, sdDbMean = 0.0, sdDbChannel = 0.0;
    std::vector<double> centBand, dbBand;  ///< 0–2, 2–8, 8–20, 20–100 Hz
    NoiseInComb comb;                  ///< in `sustainedToneCombBands()`
    NoiseInComb octaves;               ///< in `sustainedToneOctaves()`
    /// only with a floor: noise in the tone against the floor per band and octave (NaN = digital silence), tone against
    /// floor
    std::vector<double> aboveFloorDb, octavesAboveFloorDb;
    double toneAboveFloorDb = 0.0;
};

/// Measures the segment [from, to) (samples): `channel` for pitch and noise, `meanPower` per sample for the
/// level over all channels (mono: `channel²`). `expectedHz` limits the pitch search to one octave below and above.
[[nodiscard]] SustainedTone measureSustainedTone(const std::vector<double>& channel, const std::vector<double>& meanPower, std::size_t from,
                                     std::size_t to, int rate, double expectedHz, const SustainedToneFloor* noiseFloor = nullptr);

}  // namespace lumi::measure
