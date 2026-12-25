/**
 * @file BuildingBlocks.hpp
 * @note Taken over from IC `rechnung/messung/BuildingBlocks.hpp` (bb7e6d6, IC session 5; Instrumente_IC_Konzept.md
 *       34e-3, journal J21): only the namespace (lumi::measurement), the Fft type (lumi::core::Fft) and the includes
 *       changed.
 * @brief Measurement chain: the new building blocks for the families other than the grand piano
 *        (`gemeinsam/messkette.md` §3, B1–B8) — pure C++ against `InstrumentCore/Fft`, checked on synthetic signals
 *        with known values (AUFTRAG_BAU §5; accuracy as in 31d-1: times 3 %, levels 0.5 dB, beating 2 % —
 *        shown in the test for each building block)
 *
 * | Block | measures | Method (as built here) |
 * |---|---|---|
 * | B1 `trackPartials` | frequency and amplitude per partial per frame | peaks of the short-time FFT (Hann, parabolic on dB), tracking after McAulay & Quatieri (continuation to the nearest peak in the window, otherwise death) |
 * | B2 `pitch` | f0(t), voiced yes/no | YIN (de Cheveigné & Kawahara 2002: cumulative mean normalized difference, absolute threshold, parabolic) |
 * | B3 `vibrato` | rate (Hz), depth (cents), AM per partial and its phase relative to the FM | spectrum of the deviation of f0(t) or of the envelope in the search range 3–10 Hz (Essentia: 4–8 Hz) |
 * | B4 `rest` | level of the residual against the periodic part, in bands | residual = signal minus resynthesis from B1 (SMS, Serra & Smith 1990) |
 * | B5 `attackTransient` | duration until the tone is regular | time from the onset until the RMS per frame reaches 3 dB below the held part and f0 is voiced |
 * | B6 `modalfit` | frequency, damping, amplitude and phase per mode without a series | ESPRIT (real, covariance of the Hankel matrix, Jacobi) after Ege, Boutillon & David 2009 — without the split into bands and without ESTER (order fixed; open) |
 * | B7 `bandsOverTime` | energy per third-octave band per frame, centroid | short-time FFT, sum per band |
 * | B8 `glide` | frequency of the strongest mode over the first 100–300 ms | B1 on the strongest track |
 *
 * **Detection only on the reference** (L4, `gemeinsam/messkette.md` §3a): `amplitudesAt` measures a signal at given
 * frequencies and times (of the reference's structure) without detection of its own — this is how the model is measured.
 *
 * Evidence level of the methods: the sources are listed in `gemeinsam/messkette.md` as "report only"; they were built from
 * the description there and from the textbook, and are checked on synthetic signals.
 */
#pragma once

#include "InstrumentCore/Fft.hpp"

#include <complex>
#include <span>
#include <vector>

namespace lumi::measure
{

// --- B6 modal fit without a series -------------------------------------------------------------------------

struct ModalfitMode
{
    double hz = 0.0;
    double sigma = 0.0;      ///< 1/s (T60 = ln1000/σ)
    double amplitude = 0.0;  ///< at the time `ab` (the start of the excerpt)
    double phase = 0.0;
};

/// The modes of a decaying signal in the excerpt [from, from + length): `order` real modes (2·order complex
/// poles, at most 16), Hankel rows `rows`. Sorted by frequency; modes with σ < 0 (growing) are dropped.
[[nodiscard]] std::vector<ModalfitMode> modalfit(std::span<const double> signal, int rate, std::size_t from, std::size_t length,
                                                 int order, int rows = 96);

// --- B1 partial tracking -----------------------------------------------------------------------------------

struct Track
{
    std::size_t start = 0;            ///< first frame
    std::vector<double> hz;           ///< per frame from `start` on
    std::vector<double> levelDb;
};

struct Tracking
{
    double stepS = 0.0;
    double windowS = 0.0;
    std::vector<Track> lanes;
};

/// Peaks above `thresholdDb` (against the largest of the frame), per frame; a track continues if a peak lies
/// within `jumpCent`, otherwise it ends; new peaks start a track. Tracks shorter than `minimumFrames` are
/// dropped.
[[nodiscard]] Tracking trackPartials(std::span<const double> signal, int rate, const lumi::core_models::Fft& fft, double windowS = 0.046,
                                           double stepS = 0.01, double thresholdDb = -60.0, double jumpCent = 50.0,
                                           std::size_t minimumFrames = 5);

// --- B2 pitch (YIN) ----------------------------------------------------------------------------------------

struct Pitch
{
    double stepS = 0.0;
    std::vector<double> hz;       ///< 0 = unvoiced
    std::vector<double> qFactor;    ///< the minimum of the normalized difference (0 = periodic)
};

[[nodiscard]] Pitch pitch(std::span<const double> signal, int rate, double minHz, double maxHz, double windowS = 0.04,
                                double stepS = 0.005, double threshold = 0.15);

// --- B3 Vibrato --------------------------------------------------------------------------------------------

struct Vibrato
{
    bool detected = false;
    double rateHz = 0.0;
    double depthCent = 0.0;       ///< half the peak-to-peak deviation
    double atDepthDb = 0.0;       ///< half the peak-to-peak fluctuation of the envelope
    double atPhaseDegrees = 0.0;     ///< phase of the AM relative to the FM (0 = in phase)
};

/// From f0(t) (B2) and the envelope in dB per frame (same step): the strongest periodicity in [fromHz, toHz].
/// `windowS`: the window over which f0 and envelope are averaged — the depth is corrected for its attenuation
/// sinc(π·rate·window) (a window of 40 ms takes 8 % of the depth from a vibrato of 5.5 Hz).
[[nodiscard]] Vibrato vibrato(const std::vector<double>& f0Hz, const std::vector<double>& envelopeDb, double stepS, double fromHz = 3.0,
                              double toHz = 10.0, double windowS = 0.0);

// --- B4 Rest -----------------------------------------------------------------------------------------------

struct Rest
{
    double periodicDb = 0.0;  ///< RMS of the resynthesis
    double restDb = 0.0;        ///< RMS of the residual
    double distanceDb = 0.0;     ///< periodic − residual (like HNR)
    std::vector<double> restSignal;
};

/// The residual after subtracting the resynthesis from the tracking (phases by integrating the frequency, amplitudes linear
/// between the frames; the phase of each track chosen so that it matches the signal in the first frame).
[[nodiscard]] Rest rest(std::span<const double> signal, int rate, const Tracking& v, const lumi::core_models::Fft& fft);

// --- B5 attack transient -----------------------------------------------------------------------------------

/// The time from the onset (1 % of the peak) until the RMS per 10 ms comes within 3 dB of the median of the second half
/// — for held tones. In s.
[[nodiscard]] double attackTransient(std::span<const double> signal, int rate);

// --- B7 bands over time ------------------------------------------------------------------------------------

struct Bands
{
    double stepS = 0.0;
    std::vector<double> centers;               ///< third-octave centers (Hz)
    std::vector<std::vector<double>> levelDb; ///< per frame per band
    std::vector<double> centroidHz;        ///< per frame
};

[[nodiscard]] Bands bandsOverTime(std::span<const double> signal, int rate, const lumi::core_models::Fft& fft, double windowS = 0.02,
                                       double stepS = 0.01);

// --- B8 glide ----------------------------------------------------------------------------------------------

/// The frequency of the strongest track over the first `toS` seconds (per frame of B1).
[[nodiscard]] std::vector<double> glide(const Tracking& v, double toS = 0.3);

// --- Measurement on the structure of the reference (L4) -----------------------------------------------------

/// The amplitude (dB) of the signal at `hz` in windows of length `windowS` around the times `timesS` (Hann, DFT at
/// exactly this frequency) — without detection of its own; continuous in the parameters of the model.
[[nodiscard]] std::vector<double> amplitudesAt(std::span<const double> signal, int rate, double hz, const std::vector<double>& timesS,
                                                double windowS);

}  // namespace lumi::measure
