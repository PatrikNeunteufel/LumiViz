/**
 ****************************************************************************************
 * @file   GrandPianoMeasurement.hpp
 * @brief  Stage 31d-3: measuring a grand piano tone and condensing it per key — the same way for *Salamander*
 *         and for the computed tones (docs/audio/Spielweisen_Konzept.md §4.1;
 *         decisions Patrik S151/S152: UF1 a, UF3 a, UF4 a, UF6 a, D1 a, V1 a, IK1)
 *
 * @details
 * Pure C++ without Qt (IK1). A tone is measured per channel with `PartialMeasurement.hpp` and condensed to
 * what 31d needs (`ChannelMeasurement`, without the envelopes); `condense` turns this into the rows
 * of table A per key (`KeyValues`). `writeValues` / `readValues`
 * keep them in `werte/salamander_c5.txt` (UF3 a: numbers only, with source and licence).
 * In addition, for setting on the curves (31d-7 B, 7.5.2): `measureTone` with `ToneCurves` stores for each partial 1–3 the
 * Schroeder curve and the autocovariance (channels averaged in energy, `channelMean`);
 * `writeCurves` / `readCurves` keep them per key and layer v6–v16 in `werte/salamander_kurven.txt`.
 * 7.5.7 (ZF4 a): `toleranceFrom` measures for each quantity the spread of the recording itself — neighboring layers at the
 * channel mean and the two channels of the same layer (`measureTone` with `perChannel`), the larger one is the tolerance;
 * `targets` combines target (median over the layers) and tolerance per quantity, `writeTargets` / `readTargets` keep
 * them in `werte/salamander_ziel.txt`. The quantities at the structure of the target (7.5.8) come from
 * `StructureMeasurement.hpp` (`measureTone` with `envelopes`).
 *
 * The keys of *Salamander*: 30 in minor thirds from A0 to C8, 16 layers `v1`–`v16` each
 * (finding S152). `undampedFrom` is not here — it comes from the SFZ (D1 a).
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/PartialMeasurement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <compare>
#include <fstream>
#include <iomanip>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace lumi::measure
{

inline constexpr int kLayers = 16;

struct SalamanderKey
{
    int midi = 0;
    std::string name;  ///< as in the file name, e.g. `D#1`
};

/// The 30 keys of *Salamander*: A0, C1, D#1, F#1, A1, … C8.
std::vector<SalamanderKey> salamanderKeys();

/// The WAV file of a key and layer; `folder` is the folder with the WAVs or the one above it
/// (`…\SalamanderGrandPianoV3_48khz24bit`, with `48khz24bit` inside).
std::filesystem::path salamanderFile(const std::filesystem::path& folder, const SalamanderKey& key, int layer);

/// The pitch of a key in equal temperament, A4 = 440 Hz.
double keyFrequency(int midi);

/// One partial, condensed.
struct PartialBrief
{
    int k = 0;
    double frequency = 0.0;
    double startDb = 0.0;
    Decay decay;
    Beating beating;
    /// HU2 a: first stage from the forward envelope, depth of the kink — from `measureTone` the channel mean in
    /// energy (the same in both channels), from `measureChannel` only the one channel.
    Forward forward;
};

/// One channel of a tone, condensed: what 31d needs per tone.
struct ChannelMeasurement
{
    bool detected = false;
    double onsetS = 0.0;
    double endS = 0.0;    ///< measured up to here (before a fade at the end, `measureTone`)
    double lengthS = 0.0;  ///< the length of the whole tone
    double f0 = 0.0;
    double b = 0.0;
    double bError = 0.0;
    bool highDetected = false;
    double sigmaB1 = 0.0;
    double sigmaB3 = 0.0;
    double highDecay = 0.0;
    std::vector<PartialBrief> partials;
    double levelDb = -300.0;
    double directDb = 0.0;
    std::vector<double> thirdOctaveDb;
    std::vector<Phantom> phantoms;
    /// The whole tone from its peak down to −20, −30, −40 dB, in s (HU2 a, `envelopeTimes`); 0 = it does not fall that far.
    /// From `measureTone` the channel mean in energy (the same in both channels), from `measureChannel` only the one
    /// channel.
    std::array<double, 3> envelopeS{};

    [[nodiscard]] const PartialBrief* partial(int k) const
    {
        for (const PartialBrief& t : partials)
            if (t.k == k) return &t;
        return nullptr;
    }
};

/// The partials whose curves are set (SM4 a: partials 1–3).
inline constexpr int kCurvePartials = 3;

/// The whole tone from its peak (HU2 a, S159): the envelope as energy averaged over 50 ms, in dB; returns the
/// time from the peak to −20, −30 and −40 dB below it, in s — 0 where the tone does not fall that far. The check quantity
/// from HU1 a: it shows what is heard as length, no matter how the stages are distributed over the partials.
std::array<double, 3> envelopeTimes(std::span<const double> tone, int rate);

/// Measure one channel. `withPhantoms` only where they are needed (bass, loud — it costs a
/// long spectrum). `envelopes` (if given) receives partials 1 to `kCurvePartials` with envelope and floor.
ChannelMeasurement measureChannel(std::span<const double> tone, int rate, double nominalFrequency, const lumi::core_models::Fft& fft,
                               bool withPhantoms, std::vector<Partial>* envelopes = nullptr);

/// A stereo tone (left and right interleaved) as two channels.
std::pair<std::vector<double>, std::vector<double>> separate(std::span<const float> stereo);

/// Phantom partials are measured up to this key (measurement plan table A: in the bass).
inline constexpr int kPhantomTo = 45;

/// The curves of a partial for setting (SM4 a, 7.5.2): both channels averaged in energy (K1 a).
struct PartialCurves
{
    bool detected = false;
    std::size_t rangeFrom = 0;  ///< in frames from the onset on (`Settings::stepS`)
    std::size_t rangeTo = 0;
    DecayCurve curve;          ///< Schroeder curve up to `rangeTo` (K5 a, K6 a)
    Autocovariance covariance;     ///< of the residual (K3 a)
};

/// The curves of a tone, partials 1 to `kCurvePartials` (index k − 1).
using ToneCurves = std::array<PartialCurves, kCurvePartials>;

/// Two channels of a partial into one: envelope and floor averaged in energy per frame (K1 a), the range
/// from the later start to the later end. The frames of both channels each count from their own onset — in
/// *Salamander* the onsets of the channels lie within a few milliseconds.
Partial channelMean(const Partial& a, const Partial& b);

/// The curves from the envelopes of both channels (`measureChannel`): averaged per partial, the Schroeder curve up to the
/// end of the range and the autocovariance over it.
ToneCurves curvesFrom(const std::vector<Partial>& left, const std::vector<Partial>& right, double stepS);

/// A stereo tone: the fade at the end is determined once on the sum of both channels and cut off the same way
/// on both (`endBeforeFade`), then each channel is measured. `curves` (if given) receives the
/// curves for setting (7.5.2) — from the same measurement, the values do not change.
/// The envelopes of a tone for the measurement at the structure (7.5.8, ZF3 a): for each partial 1–3 the channel mean
/// (K1 a) and each channel on its own, with `levelDb`, `floorDb` and range (`Partial`).
struct ToneEnvelopes
{
    std::vector<Partial> mean;
    std::vector<Partial> left;
    std::vector<Partial> right;
};

/// Partial k of a list, `nullptr` if it is missing.
const Partial* partialK(const std::vector<Partial>& v, int k);

std::array<ChannelMeasurement, 2> measureTone(std::span<const float> stereo, int rate, double nominalFrequency,
                                            const lumi::core_models::Fft& fft, bool withPhantoms, ToneCurves* curves = nullptr,
                                            std::array<ChannelMeasurement, 2>* perChannel = nullptr, ToneEnvelopes* envelopes = nullptr);

// ---------------------------------------------------------------------------------------
// Condensing per key
// ---------------------------------------------------------------------------------------

/// The rows of table A for one key (both channels together unless stated otherwise).
/// Every value carries the number of measurements it comes from (0 = not measured).
struct Value
{
    double value = 0.0;
    int count = 0;
};

struct KeyValues
{
    int midi = 0;
    Value b;                ///< median over layers and channels with at least five partials
    Value t60Early;         ///< partial 1, first stage; median over v6–v16
    Value t60Late;         ///< partial 1, second stage, only where two stages were detected
    Value kinkS;
    Value twoStageShare; ///< share of the measurements of partial 1 with two stages
    /// partials 2 and 3 like partial 1 (SM3 a): first stage, second stage (only where two were detected), share with
    /// two stages
    std::array<Value, 2> t60EarlyK;
    std::array<Value, 2> t60LateK;
    std::array<Value, 2> twoStageShareK;
    Value t60LeastSquares;     ///< T60 at f1 from σ = b1 + b3·ω² (also where partial 1 is weak)
    Value highDecay;
    Value beatingCent;    ///< partials 1–3, 1200·log2(1 + f_beating / f_k)
    Value depthDb;          ///< depth of the dips, partials 1–3 with beating, median over v6–v16 (P4 a, TB1 a)
    Value depthSoft;       ///< the same over v6–v10 (US2 a: the target of `impulseSoft`)
    Value depthLoud;        ///< the same over v12–v16 (US2 a: the target of `impulseLoud`)
    // HU2 a (S159): the forward envelope as a quantity for measuring and setting, median over v6–v16 and both channels
    Value forwardT60;                   ///< partial 1: T60 from the straight line of the first 0.5 s after the peak
    std::array<Value, 2> forwardT60K;   ///< partials 2 and 3
    Value kinkDepth;                     ///< partial 1: level at the kink below the peak, dB (only where there are two
                                         ///< stages)
    std::array<Value, 2> kinkDepthK;     ///< partials 2 and 3
    std::array<Value, 3> envelope;          ///< the whole tone from its peak to −20 / −30 / −40 dB, s
    std::vector<Value> brightness;  ///< partial n = 2 … 8: slope of dB brightness per dB level (V1 a)
    Value levelRange;      ///< level of the tone at the start (0.3 s), v16 against v1
    Value levelL;           ///< level at the start against the mean of the keyboard, per channel (UF6 a)
    Value levelR;
    Value direct;           ///< direct sound, v16
    std::vector<double> thirdOctaveL;  ///< third-octave levels v12, per channel
    std::vector<double> thirdOctaveR;
    std::vector<std::pair<int, double>> phantoms;  ///< n, distance in dB (v16, mean of the channels)
};

namespace detail
{

Value medianValue(std::vector<double> values);

}  // namespace detail

/// Per key: `measurements[e][k]` is layer e + 1 (v1 … v16), channel k (0 left, 1 right). The levels
/// against the mean of the keyboard are set afterwards by `setRelativeLevels` over all keys.
KeyValues condense(int midi, const std::vector<std::array<ChannelMeasurement, 2>>& measurements);

/// The levels at the start per key and channel against the mean of the keyboard (UF6 a): per layer the
/// distance to the mean over the keys, then the median over the layers.
void setRelativeLevels(std::vector<KeyValues>& values,
                               const std::vector<std::vector<std::array<ChannelMeasurement, 2>>>& measurements);

// ---------------------------------------------------------------------------------------
// The file werte/salamander_c5.txt
// ---------------------------------------------------------------------------------------

/// Header of the file: origin and licence (UF3 a, CC BY 3.0 requires the attribution).
inline const char* const kSalamanderHeader =
    "# Measured on Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0\n"
    "# (http://creativecommons.org/licenses/by/3.0/), version 48 kHz/24 bit from archive.org, SHA-256 of the archive\n"
    "# 04a4442f2432d846f7a6aaf7156e83e06a84342f4d7475e6e070587b3b28ef21. Numbers only; written by\n"
    "# test_LoopSalamander.cpp (LUMIVIZ_SALAMANDER=<folder>), measurement PartialMeasurement.hpp / GrandPianoMeasurement.hpp.\n"
    "# Line: key <Tab> quantity <Tab> value <Tab> number of measurements (for lists: the values)\n"
    "# Since S159 (HU2 a): vorwaerts_t60[_k] = T60 from the straight line of the first 0.5 s after the peak of the partial,\n"
    "# knick_tiefe_db[_k] = level at the kink below the peak, huelle_20/30/40_s = the whole tone from its peak on.\n";

void writeLine(std::ostream& out, int midi, const char* size, const Value& w);

/// Header for the same measurement on the model (31d-3 part 2): the velocity levels −30 … 0 dB in steps of 2 take
/// the place of the layers v1 … v16 (V1 a).
inline const char* const kModelHeader =
    "# Measured on the computed Steinway D: hammer string with soundboard (lib:steinway_d, listening points left/right), as in the\n"
    "# program (renderTone, 48 kHz); velocity levels -30 ... 0 dB in steps of 2 in place of the layers\n"
    "# v1 ... v16 (V1 a). Written by test_LoopSalamander.cpp (LUMIVIZ_31D3_MODELL=<folder>).\n"
    "# Line: key <Tab> quantity <Tab> value <Tab> number of measurements (for lists: the values)\n";

bool writeValues(const std::filesystem::path& filePath, const std::vector<KeyValues>& values, const char* header = kSalamanderHeader);

/// As read: per key and quantity the numbers of the row (for single values, value and count).
using SalamanderValues = std::map<int, std::map<std::string, std::vector<std::string>>>;

std::optional<SalamanderValues> readValues(const std::filesystem::path& filePath);

/// The file as read, back into `KeyValues` (for the comparison with the model and for 31d-4).
std::vector<KeyValues> keyValuesFrom(const SalamanderValues& loaded);

// ---------------------------------------------------------------------------------------
// The curves per key and layer (7.5.2; K1 a, K2 a, K5 a)
// ---------------------------------------------------------------------------------------

/// The layers whose curves are included (K2 a): v6–v16.
inline constexpr int kCurvesFromLayer = 6;

/// The key of a curve: piano key, layer (1 … 16), partial (1 … `kCurvePartials`).
struct CurveKey
{
    int midi = 0;
    int layer = 0;
    int k = 0;

    [[nodiscard]] auto operator<=>(const CurveKey&) const = default;
};

using CurveReference = std::map<CurveKey, PartialCurves>;

inline const char* const kCurvesHeader =
    "# Curves of Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0\n"
    "# (http://creativecommons.org/licenses/by/3.0/), version 48 kHz/24 bit from archive.org, SHA-256 of the archive\n"
    "# 04a4442f2432d846f7a6aaf7156e83e06a84342f4d7475e6e070587b3b28ef21. Numbers only; written by\n"
    "# test_LoopSalamander.cpp (LUMIVIZ_SALAMANDER=<folder>), measurement PartialMeasurement.hpp / GrandPianoMeasurement.hpp.\n"
    "# Per key, layer v6-v16, partial 1-3 (both channels averaged in energy; Spielweisen_Konzept 7.5, K1 a-K6 a):\n"
    "# key <Tab> layer <Tab> partial <Tab> schroeder <Tab> range from <Tab> to (frames of 10 ms from the onset)\n"
    "#   <Tab> first point <Tab> valid <Tab> L in dB per 0.05 s from first point * 0.05 s\n"
    "# key <Tab> layer <Tab> partial <Tab> kovarianz <Tab> C in dB^2 per 0.02 s from 0\n";

bool writeCurves(const std::filesystem::path& filePath, const CurveReference& reference);

/// Read as written; grid after K5 a (0.05 s and 0.02 s).
std::optional<CurveReference> readCurves(const std::filesystem::path& filePath);

// ---------------------------------------------------------------------------------------
// The tolerances per key and quantity (7.5.7; ZF1 a, ZF2 a, ZF4 a, ZF5 a)
// ---------------------------------------------------------------------------------------

/// The scale in which a quantity is compared — deviation and tolerance in the same one (ZF5 a): times as a factor
/// (absolute value of the natural logarithm of the ratio, like the times among the parameters in SP2 a), levels and
/// depths in dB, the beating in cents.
enum class Scale
{
    Factor,
    Decibel,
    Cent
};

const char* scaleName(Scale s);

std::optional<Scale> scaleFrom(const std::string& name);

/// The distance between two values in the scale of the quantity (factor: both values must be positive).
double distanceIn(Scale s, double a, double b);

/// The mean of two values in the scale of the quantity (factor: geometric — the mean of the logarithms).
double meanIn(Scale s, double a, double b);

/// The tolerance of a quantity at one key (ZF4 a): the larger of two spreads measured on *Salamander* —
/// the median of the distance between neighboring layers (v6–v16, at the channel mean) and the median of the distance
/// between the two channels of the same layer. Both in the scale of the quantity.
struct Tolerance
{
    Scale scale = Scale::Decibel;
    double layers = 0.0;
    double channels = 0.0;
    int layerPairs = 0;
    int channelPairs = 0;

    [[nodiscard]] double value() const { return std::max(layers, channels); }
    [[nodiscard]] bool isMeasured() const { return layerPairs + channelPairs > 0; }
};

/// Per key the tolerance of each quantity. The names as in `salamander_c5.txt` (`vorwaerts_t60[_k]`, `knick_tiefe_db[_k]`,
/// `t60_spaet[_k]`, `huelle_20/30/40_s`); beating and depth per partial (ZF2 a) are called `schwebung_cent_k` and
/// `tiefe_db_k` with k = 1 … 3 — the rows `schwebung_cent` and `tiefe_db` of the value file combine the partials.
using KeyTolerances = std::map<std::string, Tolerance>;
using Tolerances = std::map<int, KeyTolerances>;

/// A quantity that is set (ZF2 a with HU2 a): name, scale, and how it is obtained from a channel measurement
/// (`std::nullopt` where it was not detected there).
struct FitQuantity
{
    std::string name;
    Scale scale = Scale::Decibel;
    std::optional<double> (*value)(const ChannelMeasurement&, int k) = nullptr;
    int k = 0;  ///< partial (0: the whole tone — `k` then counts the limit −20/−30/−40 dB as 0 … 2)
};

namespace detail
{

std::optional<double> forwardT60Of(const ChannelMeasurement& m, int k);
std::optional<double> kinkDepthOf(const ChannelMeasurement& m, int k);
std::optional<double> t60LateOf(const ChannelMeasurement& m, int k);
std::optional<double> beatingCentOf(const ChannelMeasurement& m, int k);
std::optional<double> depthOf(const ChannelMeasurement& m, int k);
std::optional<double> envelopeOf(const ChannelMeasurement& m, int g);

}  // namespace detail

/// The quantities that are set (ZF2 a with HU2 a): for each partial 1–3 the first stage forward, the depth of the kink,
/// the late stage, the beating and the depth of the dips; plus the whole tone down to −20/−30/−40 dB.
std::vector<FitQuantity> fitQuantities();

/// The values of a quantity at one layer: at the channel mean and per channel (`std::nullopt` where it was not measured).
struct LayerValues
{
    std::optional<double> mean;
    std::array<std::optional<double>, 2> channels;
};

/// A quantity with its values per layer (from `kCurvesFromLayer` on, in the order of the layers).
struct QuantityPerLayer
{
    std::string name;
    Scale scale = Scale::Decibel;
    std::vector<LayerValues> layers;
};

/// The tolerance from the values per layer (ZF4 a): the median of the distance between neighboring layers at the
/// channel mean (where both were measured) and the median of the distance between the two channels of the same layer
/// (where both were measured).
Tolerance toleranceFrom(Scale scale, const std::vector<LayerValues>& layers);

/// The target of a quantity: the median of the values at the channel mean over the layers (ZF3 a: measured once, as the
/// target).
Value targetFrom(const std::vector<LayerValues>& layers);

/// The quantities from the detection per layer (ZF2 a with HU2 a, `fitQuantities`): `measurements[e]` is layer e + 1 as in
/// `condense` (from `measureTone`: forward envelope and whole tone as the channel mean), `perChannel[e]` the same layer
/// with each channel on its own (`measureTone` with `perChannel`; may be empty — then without a channel distance for
/// the quantities of the channel mean). The channel mean of a per-channel quantity: if both were detected, their mean
/// in the scale; if one, that one.
std::vector<QuantityPerLayer> detectionQuantities(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                                      const std::vector<std::array<ChannelMeasurement, 2>>& perChannel = {});

/// The tolerances of a key from the quantities per layer (ZF4 a); only quantities with at least one pair.
KeyTolerances tolerances(const std::vector<QuantityPerLayer>& quantities);

/// Like `tolerances(detectionQuantities(measurements, perChannel))`.
KeyTolerances tolerances(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                   const std::vector<std::array<ChannelMeasurement, 2>>& perChannel = {});

/// Target and tolerance of a quantity at one key (read by 7.5.9; UG1 a: the lower limit is applied on division, not here).
struct TargetQuantity
{
    Scale scale = Scale::Decibel;
    Value target;
    Tolerance tolerance;
};
using KeyTargets = std::map<std::string, TargetQuantity>;
using Targets = std::map<int, KeyTargets>;

/// Target and tolerance per quantity from the quantities per layer; only quantities with a target and at least one pair.
KeyTargets targets(const std::vector<QuantityPerLayer>& quantities);

inline const char* const kTargetHeader =
    "# Target and tolerance of Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0\n"
    "# (http://creativecommons.org/licenses/by/3.0/), version 48 kHz/24 bit from archive.org, SHA-256 of the archive\n"
    "# 04a4442f2432d846f7a6aaf7156e83e06a84342f4d7475e6e070587b3b28ef21. Numbers only; written by\n"
    "# test_LoopSalamander.cpp (LUMIVIZ_SALAMANDER=<folder>), measurement PartialMeasurement.hpp / GrandPianoMeasurement.hpp /\n"
    "# StructureMeasurement.hpp. 7.5.7 and 7.5.8 (Spielweisen_Konzept ZF1 a-ZF4 a): per key and quantity, measured on the\n"
    "# structure of the target (salamander_struktur.txt), in the scale of the quantity — faktor = |ln(a/b)| (times), db, cent.\n"
    "# target = median over the layers v6-v16 at the channel mean (count of layers); layers = median of the distance of neighboring\n"
    "# layers at the channel mean; channels = median of the distance left/right of the same layer; tolerance = the larger one (ZF4 a).\n"
    "# Line: key <Tab> quantity <Tab> scale <Tab> target <Tab> count <Tab> tolerance <Tab> layers <Tab> channels <Tab> layer pairs\n"
    "#   <Tab> channel pairs\n";

bool writeTargets(const std::filesystem::path& filePath, const Targets& targets);

std::optional<Targets> readTargets(const std::filesystem::path& filePath);

// ---------------------------------------------------------------------------------------
// The soundboard in comparison (UF6 a)
// ---------------------------------------------------------------------------------------

/// The ratio of two tones per key in third-octave bands (a against b, in dB), the mean over the
/// keyboard per band (room, microphone, difference between the grand pianos — only reported) and per key the
/// deviation from this mean as RMS over the bands. Bands count from 0.8·f
/// of the key on if in both tones they lie at most `rangeDb` below the loudest band — a band
/// with almost no sound gives a random ratio (finding S152: the high bands of the model).
struct FloorComparison
{
    std::vector<double> meanDb;      ///< per band; −300 = no contribution
    std::vector<double> deviationDb;  ///< per key, RMS over the bands
};

FloorComparison compareFloor(const std::vector<int>& keys, const std::vector<std::vector<double>>& a,
                                      const std::vector<std::vector<double>>& b, double rangeDb = 60.0);

}  // namespace lumi::measure
