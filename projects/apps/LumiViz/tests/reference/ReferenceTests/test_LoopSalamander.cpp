/**
 ****************************************************************************************
 * @file   test_LoopSalamander.cpp
 * @brief  Loop, stage 31d-3: measure Salamander and condense per key
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S151/S152: UF1 a,
 *         UF3 a, UF4 a, UF6 a, D1 a, V1 a, WL1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application; the measurement itself without Qt
 * (`GrandPianoMeasurement.hpp`, IK1).
 *
 * - The 30 keys of *Salamander* and their file names.
 * - Condensing per key on measurements by hand: medians, share of two stages, the slope of the
 *   brightness (V1 a), level range, level against the mean of the keyboard.
 * - The file there and back, in a throwaway folder.
 * - `werte/salamander_c5.txt` (committed): 30 keys, each with B and decay time — reads from the
 *   working directory (start the test exe from the project root).
 * - 31d-7 B (7.5.2): `werte/salamander_kurven.txt` — per key, layer v6–v16, partial 1–3 the curve after
 *   Schroeder and the autocovariance (K1 a, K2 a, K5 a); the channel mean and the file on numbers by hand.
 * - `LUMIVIZ_SALAMANDER=<Ordner>` measures all 480 tones of both channels and writes the file anew (since 7.5.2
 *   also `salamander_kurven.txt`);
 *   the folder is `…\Salamander\SalamanderGrandPianoV3_48khz24bit` (README there). Without the
 *   variable the case reports that and checks nothing.
 * - 7.5.7 (ZF1 a, ZF2 a, ZF4 a): the tolerance per quantity — the spread of the recording between adjacent layers
 *   v6–v16 and between the two channels, the larger one — on numbers by hand (`tolerances`).
 * - 7.5.8 (ZF3 a): `LUMIVIZ_SALAMANDER` also writes `werte/salamander_struktur.txt` (range, kink, beating per
 *   key and partial) and `werte/salamander_ziel.txt` (target and tolerance per quantity, measured on this structure,
 *   `StructureMeasurement.hpp`); the cases for it in `test_LoopSalamanderStructure.cpp`.
 * - Part 2: the soundboard in comparison (UF6 a) on numbers by hand; `LUMIVIZ_31D3_MODEL=<Ordner>` measures the
 *   computed Steinway D as in the program (velocity levels −30 … 0 dB in place of the layers, V1 a) and the
 *   glass soundboard, compares with `werte/salamander_c5.txt` and stores `modell_steinway.txt` and
 *   `vergleich.txt` in the folder.
 * - 31d-7 (P8 a 7): `LUMIVIZ_31D7_IMAGE=<Ordner>` with `LUMIVIZ_SALAMANDER` stores per key an image of the
 *   envelopes of partials 1–3 — *Salamander* v12 against the model at velocity level −8 with γ and δ by hand.
 * - 31d-7 (SZ1 a): `LUMIVIZ_31D7_DEPTH=<Ordner>` with `LUMIVIZ_SALAMANDER` changes one quantity each at MIDI 60, 66, 81
 *   (second plane, detune, impulse of the hammer per string) and stores the depth of the dips
 *   (`tiefe.txt`) and images.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/CurveDistance.hpp"
#include "ModelMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"

#include "InstrumentBody/Mobility.hpp"
#include "audio/WavFile.hpp"
#include "AudioCore/WavFormat.hpp"
#include "loop/Soundboard.hpp"
#include "InstrumentCore/Fft.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"

#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <thread>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kValuesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt";
const std::filesystem::path kCurvesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_kurven.txt";
const std::filesystem::path kStructureFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kTargetFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";

/// A measurement by hand: partial 1 at `level`, partial 2 at `level − 6 + slope·(level + 40)`.
ChannelMeasurement channel(double level, double slope, double b, double t60, bool two)
{
    ChannelMeasurement m;
    m.detected = true;
    m.f0 = 110.0;
    m.b = b;
    m.levelDb = level;
    PartialBrief t1{1, 110.0, level, {}, {}, {}};
    t1.decay.detected = true;
    t1.decay.twoStage = two;
    t1.decay.t60Early = t60;
    t1.decay.t60Late = two ? 3.0 * t60 : t60;
    t1.decay.kinkS = two ? 2.0 : 0.0;
    m.partials.push_back(t1);
    m.partials.push_back({2, 220.0, level - 6.0 + slope * (level + 40.0), {}, {}, {}});
    for (int k = 3; k <= 5; ++k) m.partials.push_back({k, 110.0 * k, level - 10.0 * k, {}, {}, {}});
    return m;
}

}  // namespace

TEST_CASE("Loop Salamander 31d-3 keys and files")
{
    const std::vector<SalamanderKey> keys = salamanderKeys();
    REQUIRE(keys.size() == 30);
    CHECK(keys.front().midi == 21);
    CHECK(keys.front().name == "A0");
    CHECK(keys[1].name == "C1");
    CHECK(keys[2].name == "D#1");
    CHECK(keys[3].name == "F#1");
    CHECK(keys[13].name == "C4");
    CHECK(keys[13].midi == 60);
    CHECK(keys.back().midi == 108);
    CHECK(keys.back().name == "C8");
    CHECK(salamanderFile("gibt_es_nicht", keys[2], 16).filename().string() == "D#1v16.wav");
    CHECK(keyFrequency(69) == doctest::Approx(440.0));
    CHECK(keyFrequency(21) == doctest::Approx(27.5));
}

TEST_CASE("Loop Salamander 31d-3 condense per key")
{
    // 16 layers, partial 1 from −40 to −10 dB; brightness of partial 2 grows left by 0.5 dB per dB,
    // right by 0.3; B left 2e-4, right 4e-4; two stages only from v11
    std::vector<std::array<ChannelMeasurement, 2>> measurements;
    for (int e = 1; e <= kLayers; ++e)
    {
        const double level = -40.0 + 2.0 * (e - 1);
        measurements.push_back({channel(level, 0.5, 2e-4, 4.0 + 0.1 * e, e >= 11), channel(level + 1.0, 0.3, 4e-4, 4.0 + 0.1 * e, e >= 11)});
    }
    measurements[0][1].detected = false;  // a channel without a measurement does not count
    // Depth of the dips (TB1 a): partial 1 with beating, 10 + index dB; partial 2 only in v3 (does not count,
    // before v6) and v16 (counts); partial 3 without detected beating
    for (std::size_t e = 0; e < measurements.size(); ++e)
        for (ChannelMeasurement& m : measurements[e])
        {
            m.partials[0].beating = {true, 0.5, 8.0, 10.0 + static_cast<double>(e)};
            if (e == 2) m.partials[1].beating = {true, 1.0, 8.0, 200.0};
            if (e == 15) m.partials[1].beating = {true, 1.0, 8.0, 100.0};
            m.partials[2].beating = {false, 1.5, 0.5, 300.0};
            // Partial 2 (SM3 a): 3 s, from v11 two stages with 9 s
            m.partials[1].decay.detected = true;
            m.partials[1].decay.twoStage = e >= 10;
            m.partials[1].decay.t60Early = 3.0;
            m.partials[1].decay.t60Late = e >= 10 ? 9.0 : 3.0;
        }
    const KeyValues w = condense(45, measurements);
    CHECK(w.midi == 45);
    CHECK(w.b.count == 31);
    CHECK(w.b.value == doctest::Approx(2e-4).scale(0.0));  // 16 times 2e-4 against 15 times 4e-4 (one is missing)
    // t60 only from v6: 11 layers, both channels
    CHECK(w.t60Early.count == 22);
    CHECK(w.t60Early.value == doctest::Approx(4.0 + 0.1 * 11));
    CHECK(w.twoStageShare.value == doctest::Approx(12.0 / 22.0));
    CHECK(w.t60Late.count == 12);
    CHECK(w.kinkS.value == doctest::Approx(2.0));
    CHECK(w.depthDb.count == 24);  // Partial 1 in v6–v16 per channel (22), partial 2 in v16 (2)
    CHECK(w.depthDb.value == doctest::Approx(21.0));
    CHECK(w.depthSoft.count == 10);  // v6–v10: partial 1, 15 … 19 dB per channel
    CHECK(w.depthSoft.value == doctest::Approx(17.0));
    CHECK(w.depthLoud.count == 12);   // v12–v16: partial 1, 21 … 25 dB, plus partial 2 in v16
    CHECK(w.depthLoud.value == doctest::Approx(24.0));
    CHECK(w.t60EarlyK[0].count == 22);  // Partial 2, v6–v16 per channel
    CHECK(w.t60EarlyK[0].value == doctest::Approx(3.0));
    CHECK(w.t60LateK[0].count == 12);  // two stages only from v11
    CHECK(w.t60LateK[0].value == doctest::Approx(9.0));
    CHECK(w.twoStageShareK[0].value == doctest::Approx(12.0 / 22.0));
    CHECK(w.t60EarlyK[1].count == 0);   // Partial 3 without decay
    REQUIRE(w.brightness.size() == 7);
    CHECK(w.brightness[0].count == 2);
    CHECK(w.brightness[0].value == doctest::Approx(0.5).epsilon(1e-9));  // Median of two: the upper one
    CHECK(w.levelRange.value == doctest::Approx(30.0));
    CHECK(w.levelRange.count == 1);  // v1 is missing on the right

    // Level against the mean of the keyboard: two keys, the second 6 dB louder
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> two(2);
    for (int e = 1; e <= kLayers; ++e)
    {
        two[0].push_back({channel(-30.0, 0.0, 1e-4, 4.0, false), channel(-30.0, 0.0, 1e-4, 4.0, false)});
        two[1].push_back({channel(-24.0, 0.0, 1e-4, 4.0, false), channel(-24.0, 0.0, 1e-4, 4.0, false)});
    }
    std::vector<KeyValues> values{condense(21, two[0]), condense(24, two[1])};
    setRelativeLevels(values, two);
    CHECK(values[0].levelL.value == doctest::Approx(-3.0));
    CHECK(values[1].levelR.value == doctest::Approx(3.0));
    CHECK(values[1].levelR.count == kLayers);
}

TEST_CASE("Loop Salamander 31d-3 file there and back")
{
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / ("lumiviz_salamander_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directories(folder));
    KeyValues w;
    w.midi = 60;
    w.b = {3.5e-4, 31};
    w.t60Early = {6.25, 22};
    w.depthDb = {18.5, 24};
    w.depthSoft = {16.0, 10};
    w.depthLoud = {21.5, 12};
    w.t60EarlyK = {Value{5.5, 22}, Value{4.4, 20}};
    w.t60LateK = {Value{12.0, 10}, Value{}};
    w.brightness = {{0.4, 2}, {0.6, 2}};
    w.thirdOctaveL = {-10.0, -20.5};
    w.thirdOctaveR = {-11.0, -21.5};
    w.phantoms = {{6, -32.5}, {8, -28.0}};
    const std::filesystem::path filePath = folder / "werte.txt";
    REQUIRE(writeValues(filePath, {w}));
    const std::optional<SalamanderValues> loaded = readValues(filePath);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->count(60) == 1);
    const auto& t = loaded->at(60);
    CHECK(std::stod(t.at("B").at(0)) == doctest::Approx(3.5e-4).scale(0.0));
    CHECK(t.at("B").at(1) == "31");
    CHECK(std::stod(t.at("t60_frueh").at(0)) == doctest::Approx(6.25));
    CHECK(std::stod(t.at("helligkeit_3").at(0)) == doctest::Approx(0.6));
    CHECK(t.at("terz_rechts") == std::vector<std::string>{"-11", "-21.5"});
    CHECK(t.at("phantome") == std::vector<std::string>{"6:-32.5", "8:-28"});
    CHECK(t.at("t60_spaet").at(1) == "0");  // not measured: count 0

    const std::vector<KeyValues> back = keyValuesFrom(*loaded);
    REQUIRE(back.size() == 1);
    CHECK(back[0].midi == 60);
    CHECK(back[0].b.count == 31);
    CHECK(back[0].t60Early.value == doctest::Approx(6.25));
    CHECK(back[0].depthDb.value == doctest::Approx(18.5));
    CHECK(back[0].depthDb.count == 24);
    CHECK(back[0].depthSoft.value == doctest::Approx(16.0));
    CHECK(back[0].depthLoud.count == 12);
    CHECK(back[0].t60EarlyK[1].value == doctest::Approx(4.4));
    CHECK(back[0].t60LateK[0].count == 10);
    CHECK(back[0].t60LateK[1].count == 0);
    REQUIRE(back[0].brightness.size() == 7);
    CHECK(back[0].brightness[1].value == doctest::Approx(0.6));
    CHECK(back[0].brightness[2].count == 0);
    CHECK(back[0].thirdOctaveR == std::vector<double>{-11.0, -21.5});
    CHECK(back[0].phantoms == std::vector<std::pair<int, double>>{{6, -32.5}, {8, -28.0}});
    std::filesystem::remove_all(folder);
}

TEST_CASE("Loop Salamander 31d-7 B curves: channel mean and file there and back (7.5.2)")
{
    // two channels equally loud: the mean is the same level; one 10 dB softer: 10·lg((1 + 0.1)/2) = −2.6 dB
    Partial a;
    a.k = 1;
    a.levelDb = {0.0, -10.0, -20.0, -30.0};
    a.floorDb = {-80.0, -80.0, -80.0, -80.0};
    a.rangeFrom = 1;
    a.rangeTo = 3;
    Partial b = a;
    b.levelDb = {-10.0, -20.0, -30.0};
    b.rangeFrom = 0;
    b.rangeTo = 3;
    const Partial m = channelMean(a, b);
    REQUIRE(m.levelDb.size() == 3);
    CHECK(m.levelDb[0] == doctest::Approx(10.0 * std::log10(0.55)));
    CHECK(m.floorDb[0] == doctest::Approx(-80.0));
    CHECK(m.rangeFrom == 1);
    CHECK(m.rangeTo == 3);
    CHECK(channelMean(a, Partial{}).levelDb == a.levelDb);

    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / ("lumiviz_kurven_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directories(folder));
    CurveReference reference;
    PartialCurves z;
    z.detected = true;
    z.rangeFrom = 12;
    z.rangeTo = 840;
    z.curve.gridS = 0.05;
    z.curve.firstPoint = 3;
    z.curve.db = {0.0, -1.25, -2.5, -3.75};
    z.curve.validCount = 3;
    z.covariance.gridS = 0.02;
    z.covariance.db2 = {9.25, -7.5, 0.0125};
    reference[{60, 12, 2}] = z;
    reference[{60, 12, 3}] = PartialCurves{};  // not detected: not written
    const std::filesystem::path filePath = folder / "kurven.txt";
    REQUIRE(writeCurves(filePath, reference));
    const std::optional<CurveReference> loaded = readCurves(filePath);
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->size() == 1);
    const PartialCurves& g = loaded->at({60, 12, 2});
    CHECK(g.detected);
    CHECK(g.rangeFrom == 12);
    CHECK(g.rangeTo == 840);
    CHECK(g.curve.firstPoint == 3);
    CHECK(g.curve.validCount == 3);
    CHECK(g.curve.db == std::vector<double>{0.0, -1.25, -2.5, -3.75});
    REQUIRE(g.covariance.db2.size() == 3);
    CHECK(g.covariance.db2[0] == doctest::Approx(9.25));
    CHECK(g.covariance.db2[2] == doctest::Approx(0.0125));
    std::filesystem::remove_all(folder);
}

TEST_CASE("Loop Salamander 31d-7 B bundled curves (7.5.2)")
{
    // K1 a, K2 a, K5 a: per key the layers v6–v16, partials 1–3; the curve falls, the autocovariance reaches to 2 s
    const std::optional<CurveReference> reference = readCurves(kCurvesFile);
    REQUIRE_MESSAGE(reference.has_value(), "werte/salamander_kurven.txt not found — start the test exe from the project root");
    std::map<int, int> perKey;
    for (const auto& [s, z] : *reference)
    {
        CAPTURE(s.midi);
        CAPTURE(s.layer);
        CAPTURE(s.k);
        CHECK(s.layer >= kCurvesFromLayer);
        CHECK(s.layer <= kLayers);
        CHECK(s.k >= 1);
        CHECK(s.k <= kCurvePartials);
        REQUIRE(z.detected);
        REQUIRE_FALSE(z.curve.db.empty());
        CHECK(z.curve.db.front() == 0.0);
        CHECK(z.curve.validCount <= z.curve.db.size());
        CHECK(std::is_sorted(z.curve.db.rbegin(), z.curve.db.rend()));  // not rising
        CHECK(z.rangeTo > z.rangeFrom);
        CHECK(z.covariance.db2.size() <= 101);
        ++perKey[s.midi];
    }
    CHECK(perKey.size() == 30);
    for (const auto& [midi, number] : perKey)
    {
        CAPTURE(midi);
        CHECK(number >= 11);  // at least partial 1 (or one) per layer
    }
    MESSAGE(reference->size() << " curves, " << std::filesystem::file_size(kCurvesFile) / 1024 << " KiB");

    // 7.5.3: the distance of adjacent layers of the same key — the order of magnitude in which *Salamander* itself
    // scatters (only reported; the thresholds of the probe are in SW1 a)
    std::vector<double> decay;
    std::vector<double> beating;
    for (const auto& [s, z] : *reference)
        if (const auto neighbor = reference->find({s.midi, s.layer + 1, s.k}); neighbor != reference->end())
            if (const CurveDistance a = curveDistance(neighbor->second, z); a.valid)
            {
                decay.push_back(a.decayDb);
                beating.push_back(a.beatingDb);
            }
    REQUIRE_FALSE(decay.empty());
    const auto quantile = [](std::vector<double> v, double p) {
        std::sort(v.begin(), v.end());
        return v[static_cast<std::size_t>(p * static_cast<double>(v.size() - 1))];
    };
    MESSAGE("Neighboring layers (" << decay.size() << " pairs): decay median " << quantile(decay, 0.5) << " dB, 90 % "
                                    << quantile(decay, 0.9) << " dB; beating median " << quantile(beating, 0.5) << " dB, 90 % "
                                    << quantile(beating, 0.9) << " dB");
}

TEST_CASE("Loop Salamander 7.5.7 tolerances from layers and channels (ZF4 a)")
{
    // 16 layers by hand, from v6 they count (kCurvesFromLayer): partial 1 forward 2 s · 1.1^e the same in both channels
    // (channel mean as from `measureTone`), individually longer on the left by the factor 1.2; the depth left 10 +
    // 0.5·e dB, right 3 dB more; the whole tone down to −20 dB 5 s · 1.05^e without a channel difference; no kink, no
    // late stage.
    std::vector<std::array<ChannelMeasurement, 2>> measurements, single;
    for (int e = 1; e <= kLayers; ++e)
    {
        const double t60 = 2.0 * std::pow(1.1, e);
        const auto channel = [&](double forward, double depth) {
            ChannelMeasurement m;
            m.detected = true;
            m.f0 = 110.0;
            PartialBrief t1{1, 110.0, 0.0, {}, {}, {}};
            t1.forward.detected = true;
            t1.forward.t60 = forward;
            t1.beating.detected = true;
            t1.beating.frequency = 0.5;
            t1.beating.dipDb = depth;
            m.partials.push_back(t1);
            m.envelopeS = {5.0 * std::pow(1.05, e), 0.0, 0.0};
            return m;
        };
        const double depthL = 10.0 + 0.5 * e;
        measurements.push_back({channel(t60, depthL), channel(t60, depthL + 3.0)});
        single.push_back({channel(1.2 * t60, depthL), channel(t60, depthL + 3.0)});
    }
    const KeyTolerances t = tolerances(measurements, single);
    REQUIRE(t.count("vorwaerts_t60") == 1);
    REQUIRE(t.count("tiefe_db_1") == 1);
    REQUIRE(t.count("schwebung_cent_1") == 1);
    REQUIRE(t.count("huelle_20_s") == 1);
    CHECK(t.count("knick_tiefe_db") == 0);  // not detected: no tolerance
    CHECK(t.count("t60_spaet") == 0);
    CHECK(t.count("vorwaerts_t60_2") == 0);
    CHECK(t.count("huelle_30_s") == 0);
    const Tolerance& v = t.at("vorwaerts_t60");
    CHECK(v.scale == Scale::Factor);
    CHECK(v.layerPairs == kLayers - kCurvesFromLayer);      // v6 … v16: ten pairs
    CHECK(v.channelPairs == kLayers - kCurvesFromLayer + 1);  // eleven layers
    CHECK(v.layers == doctest::Approx(std::log(1.1)));
    CHECK(v.channels == doctest::Approx(std::log(1.2)));
    CHECK(v.value() == doctest::Approx(std::log(1.2)));  // ZF4 a: the larger one
    const Tolerance& depth = t.at("tiefe_db_1");
    CHECK(depth.scale == Scale::Decibel);
    CHECK(depth.layers == doctest::Approx(0.5));  // at the channel mean: 0.5 dB per layer
    CHECK(depth.channels == doctest::Approx(3.0));
    CHECK(depth.value() == doctest::Approx(3.0));
    const Tolerance& beating = t.at("schwebung_cent_1");
    CHECK(beating.scale == Scale::Cent);
    // an exact zero: `Approx(0).scale(0)` compares strictly less and would not let it through
    const doctest::Approx null = doctest::Approx(0.0).epsilon(1e-12);
    CHECK(beating.layers == null);  // 0.5 Hz everywhere at 110 Hz
    CHECK(beating.channels == null);
    const Tolerance& envelope = t.at("huelle_20_s");
    CHECK(envelope.layers == doctest::Approx(std::log(1.05)));
    CHECK(envelope.channels == null);
    CHECK(envelope.value() == doctest::Approx(std::log(1.05)));
    // without `single` the channel distance of the channel mean is missing, the quantities per channel keep it
    const KeyTolerances without = tolerances(measurements);
    CHECK(without.at("vorwaerts_t60").channels == null);
    CHECK(without.at("tiefe_db_1").channels == doctest::Approx(3.0));

    // the target for it (ZF3 a): the median at the channel mean over the eleven layers — forward 2·1.1^11 (the middle
    // layer v11)
    const KeyTargets z = targets(detectionQuantities(measurements, single));
    REQUIRE(z.count("vorwaerts_t60") == 1);
    CHECK(z.at("vorwaerts_t60").target.count == kLayers - kCurvesFromLayer + 1);
    CHECK(z.at("vorwaerts_t60").target.value == doctest::Approx(2.0 * std::pow(1.1, 11)));
    CHECK(z.at("vorwaerts_t60").tolerance.value() == doctest::Approx(std::log(1.2)));
    CHECK(z.at("tiefe_db_1").target.value == doctest::Approx(10.0 + 0.5 * 11 + 1.5));  // Channel mean: left + 1.5 dB
    CHECK(z.count("knick_tiefe_db") == 0);
}

TEST_CASE("Loop Salamander 31d-3 soundboard in comparison (UF6 a)")
{
    // three keys; a = b + a common curve (room, microphone) + at key 2 a bump of 3 dB in one band
    const std::vector<int> keys{21, 60, 96};
    const std::size_t bands = thirdOctaveCenters().size();
    std::vector<std::vector<double>> a(3, std::vector<double>(bands));
    std::vector<std::vector<double>> b(3, std::vector<double>(bands));
    for (std::size_t t = 0; t < 3; ++t)
        for (std::size_t band = 0; band < bands; ++band)
        {
            b[t][band] = -20.0 - static_cast<double>(band) - 5.0 * static_cast<double>(t);
            a[t][band] = b[t][band] + 0.5 * static_cast<double>(band);
        }
    a[1][20] += 3.0;
    const FloorComparison v = compareFloor(keys, a, b);
    REQUIRE(v.deviationDb.size() == 3);
    // Band 0 (31 Hz) counts only for A0 (27.5 Hz); band 20 (3.2 kHz) for all three
    CHECK(v.meanDb[0] == doctest::Approx(0.0));
    CHECK(v.meanDb[20] == doctest::Approx(10.0 + 1.0));
    CHECK(v.meanDb[5] == doctest::Approx(2.5));
    CHECK(v.deviationDb[0] > 0.0);
    CHECK(v.deviationDb[1] > v.deviationDb[0]);  // the bump lies at key 2, the mean takes a third of it
}

TEST_CASE("Loop Salamander 31d-3 bundled values")
{
    const std::optional<SalamanderValues> values = readValues(kValuesFile);
    REQUIRE_MESSAGE(values.has_value(), "werte/salamander_c5.txt not found — start the test exe from the project root");
    REQUIRE(values->size() == 30);
    for (const SalamanderKey& key : salamanderKeys())
    {
        CAPTURE(key.midi);
        REQUIRE(values->count(key.midi) == 1);
        const auto& t = values->at(key.midi);
        REQUIRE(t.count("B") == 1);
        if (key.midi <= 90) CHECK(std::stoi(t.at("B").at(1)) > 0);
        if (std::stoi(t.at("B").at(1)) > 0)
        {
            const double b = std::stod(t.at("B").at(0));
            CHECK(b > 1e-6);
            CHECK(b < 0.05);
        }
        REQUIRE(t.count("t60_ausgleich") == 1);
        REQUIRE(t.count("t60_frueh") == 1);
        CHECK((std::stoi(t.at("t60_frueh").at(1)) > 0 || std::stoi(t.at("t60_ausgleich").at(1)) > 0));
        REQUIRE(t.count("terz_links") == 1);
        CHECK(t.at("terz_links").size() == thirdOctaveCenters().size());
        // HU2 a (S159): the envelope forward is in the file
        for (const char* name : {"vorwaerts_t60", "vorwaerts_t60_2", "vorwaerts_t60_3", "knick_tiefe_db", "huelle_20_s", "huelle_30_s", "huelle_40_s"})
        {
            CAPTURE(name);
            REQUIRE(t.count(name) == 1);
        }
        if (key.midi == 60)
        {
            // Finding HU1 a: at C4 the fundamental falls forward with T60 2.5–2.8 s (not 5.4 like `t60_frueh`), the kink
            // lies around −15 dB, the whole tone reaches −40 dB after about 11 s
            CHECK(std::stoi(t.at("vorwaerts_t60").at(1)) >= 20);
            CHECK(std::stod(t.at("vorwaerts_t60").at(0)) > 2.0);
            CHECK(std::stod(t.at("vorwaerts_t60").at(0)) < 3.5);
            CHECK(std::stod(t.at("knick_tiefe_db").at(0)) < -10.0);
            CHECK(std::stod(t.at("knick_tiefe_db").at(0)) > -22.0);
            CHECK(std::stod(t.at("huelle_40_s").at(0)) > 6.0);
        }
    }
}

TEST_CASE("Loop Salamander 31d-3 measurement (LUMIVIZ_SALAMANDER)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_SALAMANDER=<folder> measures Salamander and writes werte/salamander_c5.txt anew");
        return;
    }
    const std::filesystem::path folder = variable.toStdU16String();
    const std::vector<SalamanderKey> keys = salamanderKeys();
    for (const SalamanderKey& key : keys)
        for (int e = 1; e <= kLayers; ++e)
            REQUIRE_MESSAGE(std::filesystem::exists(salamanderFile(folder, key, e)), salamanderFile(folder, key, e).string());

    const auto start = std::chrono::steady_clock::now();
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> measurements(keys.size());
    std::vector<std::vector<ToneCurves>> curves(keys.size());  // 7.5.2: per key the layers from `kCurvesFromLayer`
    std::vector<std::vector<std::array<ChannelMeasurement, 2>>> single(keys.size());  // 7.5.7: each channel on its own
    std::vector<std::vector<ToneEnvelopes>> envelopes(keys.size());                   // 7.5.8: the envelopes from `kCurvesFromLayer`
    std::vector<std::string> errorText(keys.size());
    std::atomic<std::size_t> next{0};
    const unsigned number = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> workers;
    for (unsigned a = 0; a < number; ++a)
        workers.emplace_back([&] {
            for (std::size_t i = next++; i < keys.size(); i = next++)
            {
                const SalamanderKey& key = keys[i];
                for (int e = 1; e <= kLayers; ++e)
                {
                    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, key, e));
                    if (!wav || wav->rate != 48000)
                    {
                        errorText[i] = salamanderFile(folder, key, e).string() + " nicht zu lesen";
                        break;
                    }
                    const bool phantoms = key.midi <= kPhantomTo && e == kLayers;
                    ToneCurves k;
                    std::array<ChannelMeasurement, 2> perChannel;
                    ToneEnvelopes h;
                    measurements[i].push_back(measureTone(wav->stereo, wav->rate, keyFrequency(key.midi), fft, phantoms,
                                                    e >= kCurvesFromLayer ? &k : nullptr, &perChannel, e >= kCurvesFromLayer ? &h : nullptr));
                    single[i].push_back(perChannel);
                    if (e >= kCurvesFromLayer)
                    {
                        curves[i].push_back(k);
                        envelopes[i].push_back(std::move(h));
                    }
                }
            }
        });
    for (std::thread& t : workers) t.join();
    for (const std::string& f : errorText) REQUIRE_MESSAGE(f.empty(), f);

    std::vector<KeyValues> values;
    for (std::size_t i = 0; i < keys.size(); ++i) values.push_back(condense(keys[i].midi, measurements[i]));
    setRelativeLevels(values, measurements);
    const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE(writeValues(kValuesFile, values));
    CurveReference reference;
    for (std::size_t i = 0; i < keys.size(); ++i)
        for (std::size_t j = 0; j < curves[i].size(); ++j)
            for (int k = 1; k <= kCurvePartials; ++k)
                reference[{keys[i].midi, kCurvesFromLayer + static_cast<int>(j), k}] = curves[i][j][static_cast<std::size_t>(k - 1)];
    REQUIRE(writeCurves(kCurvesFile, reference));
    MESSAGE("Curves: " << reference.size() << " written to " << kCurvesFile.string() << ", "
                       << std::filesystem::file_size(kCurvesFile) / 1024 << " KiB");

    // 7.5.8 (ZF3 a): the structure of the target per key and partial from the layers from `kCurvesFromLayer`, measured
    // on it target and tolerance per quantity (7.5.7, ZF4 a) — the whole tone for it from the channel measurements
    Structures structures;
    Targets targetsAll;
    std::vector<std::string> quantityNames;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        ToneStructure str;
        for (int k = 1; k <= kCurvePartials; ++k)
        {
            std::vector<PartialStructure> perLayer;
            for (const ToneEnvelopes& h : envelopes[i])
                if (const Partial* t = partialK(h.mean, k); t != nullptr) perLayer.push_back(structureFrom(*t, keyFrequency(keys[i].midi)));
            str[static_cast<std::size_t>(k - 1)] = condenseStructure(perLayer);
        }
        structures[keys[i].midi] = str;
        std::vector<QuantityPerLayer> sizes = structureQuantities(envelopes[i], str);
        for (QuantityPerLayer& g : envelopeQuantities(measurements[i], single[i])) sizes.push_back(std::move(g));
        if (quantityNames.empty())
            for (const QuantityPerLayer& g : sizes) quantityNames.push_back(g.name);
        targetsAll[keys[i].midi] = targets(sizes);
    }
    REQUIRE(writeStructure(kStructureFile, structures));
    REQUIRE(writeTargets(kTargetFile, targetsAll));
    {
        std::ostringstream tb;
        tb << std::fixed << std::setprecision(3) << "Struktur geschrieben nach " << kStructureFile.string() << ", Ziel und Toleranz nach "
           << kTargetFile.string() << "\nStruktur: Taste | je Teilton 1-3: Bereich s, Knick s (Ebenen mit Knick / Ebenen), Schwebung Hz (mit / Ebenen)\n";
        for (const auto& [midi, tone] : structures)
        {
            tb << midi;
            for (const PartialStructure& s : tone)
            {
                if (!s.present)
                {
                    tb << " | -";
                    continue;
                }
                tb << " | " << 0.01 * static_cast<double>(s.from) << "-" << 0.01 * static_cast<double>(s.to) << ", " << (s.kink ? s.kinkS : 0.0) << " ("
                   << s.withKink << "/" << s.layers << "), " << (s.isBeating ? s.beatingHz : 0.0) << " (" << s.withBeating << "/" << s.layers << ")";
            }
            tb << '\n';
        }
        tb << "Ziel und Toleranz: Groesse | Skala | Tasten | Median Ziel | Median Toleranz | Median Ebenen | Median Kanaele | Kanaele groesser an\n";
        for (const std::string& name : quantityNames)
        {
            std::vector<double> target, tol, eb, ka;
            int channelsMore = 0;
            const char* scale = "";
            for (const auto& [midi, per] : targetsAll)
                if (const auto it = per.find(name); it != per.end())
                {
                    scale = scaleName(it->second.scale);
                    target.push_back(it->second.target.value);
                    tol.push_back(it->second.tolerance.value());
                    eb.push_back(it->second.tolerance.layers);
                    ka.push_back(it->second.tolerance.channels);
                    channelsMore += it->second.tolerance.channels > it->second.tolerance.layers ? 1 : 0;
                }
            tb << name << " | " << scale << " | " << tol.size() << " | " << detail::medianValue(target).value << " | " << detail::medianValue(tol).value
               << " | " << detail::medianValue(eb).value << " | " << detail::medianValue(ka).value << " | " << channelsMore << '\n';
        }
        MESSAGE(tb.str());
    }

    std::ostringstream report;
    report << std::fixed << std::setprecision(2) << "Salamander gemessen in " << duration << " s, geschrieben nach "
            << kValuesFile.string() << "\n"
            << "Taste | B (1e-4) | T60 frueh / spaet s (zwei Stufen) | T60 Ausgleich | highDecay | Schwebung Cent | "
               "Hell. 2 / 4 dB/dB | Umfang dB | Pegel L / R dB | Direkt dB | Phantome\n";
    for (const KeyValues& w : values)
    {
        report << w.midi << " | " << 1e4 * w.b.value << " (" << w.b.count << ") | " << w.t60Early.value << " / " << w.t60Late.value
                << " (" << std::setprecision(0) << 100.0 * w.twoStageShare.value << " %)" << std::setprecision(2) << " | "
                << w.t60LeastSquares.value << " | " << w.highDecay.value << " | " << w.beatingCent.value << " ("
                << w.beatingCent.count << ") | " << w.brightness[0].value << " / " << w.brightness[2].value << " | "
                << w.levelRange.value << " | " << w.levelL.value << " / " << w.levelR.value << " | " << w.direct.value << " |";
        for (const auto& [n, db] : w.phantoms) report << ' ' << n << ':' << db;
        report << '\n';
    }
    // the fade at the end: how much of each file was measured
    std::vector<double> shares;
    for (const auto& key : measurements)
        for (const auto& tone : key) shares.push_back(tone[0].endS / tone[0].lengthS);
    std::sort(shares.begin(), shares.end());
    report << "Gemessen bis vor die Blende: Anteil der Datei kleinster " << shares.front() << ", Median "
            << shares[shares.size() / 2] << ", groesster " << shares.back() << '\n';

    // the dips (TB1 a, finding S154): how many of the counted beatings have a weak
    // fundamental oscillation (below 2 dB) — without two stages the suspicion of a missed stage (C4 v12 left);
    // a dip above three times the fundamental oscillation is not an error (sharp real dips, MIDI 81)
    report << "Einbrueche, Teiltoene 1-3, v6-v16: Taste | gezaehlt | Grundschw. < 2 dB | davon mit zwei Stufen | "
               "Einbruch > 3 x Grundschw. | tiefe_db alle | ohne Grundschw. < 2 dB (Anzahl)\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        std::vector<double> all, clean;
        int weak = 0, suspicious = 0, suspiciousTwo = 0;
        for (std::size_t e = 5; e < measurements[i].size(); ++e)
            for (const ChannelMeasurement& m : measurements[i][e])
                for (int k = 1; k <= 3; ++k)
                    if (const PartialBrief* t = m.partial(k); t != nullptr && t->beating.detected)
                    {
                        all.push_back(t->beating.dipDb);
                        const bool tiny = t->beating.depthDb < 2.0;
                        const bool farEnd = t->beating.dipDb > 3.0 * t->beating.depthDb;
                        weak += tiny ? 1 : 0;
                        suspicious += farEnd ? 1 : 0;
                        suspiciousTwo += tiny && t->decay.twoStage ? 1 : 0;
                        if (!tiny) clean.push_back(t->beating.dipDb);
                    }
        report << keys[i].midi << " | " << all.size() << " | " << weak << " | " << suspiciousTwo << " | " << suspicious << " | "
                << detail::medianValue(all).value << " | " << detail::medianValue(clean).value << " (" << clean.size() << ")\n";
    }

    // the depth per velocity level (US2, Bank 2000 p. 29: the ratio of the strings changes with the strength) — per key
    // the median over partials 1–3 and both channels, in groups of four layers
    report << "Tiefe je Stufe: Taste | v1-v4 | v5-v8 | v9-v12 | v13-v16 (dB, Anzahl)\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        report << keys[i].midi;
        for (std::size_t group = 0; group < 4; ++group)
        {
            std::vector<double> t;
            for (std::size_t e = 4 * group; e < 4 * group + 4 && e < measurements[i].size(); ++e)
                for (const ChannelMeasurement& m : measurements[i][e])
                    for (int k = 1; k <= 3; ++k)
                        if (const PartialBrief* part = m.partial(k); part != nullptr && part->beating.detected) t.push_back(part->beating.dipDb);
            const Value w = detail::medianValue(t);
            report << " | " << w.value << " (" << w.count << ')';
        }
        report << '\n';
    }
    MESSAGE(report.str());
    for (const KeyValues& w : values)
    {
        CAPTURE(w.midi);
        // B from at least five partials below 0.45·fs: up to F#6 (above that B stays with Rigaud, UF5 a)
        if (w.midi <= 90) CHECK(w.b.count > 0);
        // one decay time per key: from partial 1 or from the least-squares fit (C8 has too few partials for it)
        CHECK((w.t60Early.count > 0 || w.t60LeastSquares.count > 0));
    }
}

TEST_CASE("Loop Salamander 31d-3 model (LUMIVIZ_31D3_MODEL)")
{
    // Part 2: the same measurement on the computed tones (UF3 a) — the Steinway D as in the program
    // (`renderTone`, soundboard lib:steinway_d), the velocity levels −30 … 0 dB in place of the layers (V1 a); plus
    // the glass soundboard of equal thickness at velocity level −8 for the tipping point of UF4 a (do soundboards differ
    // in relation to Salamander?). Writes `modell_steinway.txt` and `vergleich.txt` into the folder.
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D3_MODEL");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D3_MODEL=<folder> measures the model and compares it with werte/salamander_c5.txt");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE_MESSAGE(loaded.has_value(), "werte/salamander_c5.txt not found — start the test exe from the project root");
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);
    REQUIRE(salamander.size() == 30);

    lumi::loop::toneCache().clear();
    const lumi::loop::Instrument wood = modeltest::grandPiano(QStringLiteral("lib:steinway_d"));
    const lumi::loop::Instrument glass = modeltest::grandPiano(QStringLiteral("lib:steinway_d_glass"));
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    REQUIRE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d_glass")));

    const int rate = modeltest::kRate;
    const std::vector<SalamanderKey> keys = salamanderKeys();
    std::vector<int> midis;
    for (const SalamanderKey& t : keys) midis.push_back(t.midi);
    constexpr int kComparisonLayer = 12;  // v12 or velocity level −8: the soundboard (UF6 a)
    const auto start = std::chrono::steady_clock::now();
    const std::vector<std::vector<std::array<ChannelMeasurement, 2>>> measurements = modeltest::measureKeys(wood, midis);
    std::vector<std::array<ChannelMeasurement, 2>> glassMeasurement;
    for (const int midi : midis) glassMeasurement.push_back(modeltest::measure(glass, midi, modeltest::velocityLevelOfLayer(kComparisonLayer)));
    const std::vector<KeyValues> model = modeltest::condenseAll(midis, measurements);
    const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE(writeValues(target / "modell_steinway.txt", model, kModelHeader));

    // the soundboard (UF6 a): per channel Salamander against wood, Salamander against glass, wood against glass
    std::array<FloorComparison, 2> againstWood;
    std::array<FloorComparison, 2> againstGlass;
    std::array<FloorComparison, 2> woodGlass;
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        std::vector<std::vector<double>> sal, h, g;
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            sal.push_back(channel == 0 ? salamander[i].thirdOctaveL : salamander[i].thirdOctaveR);
            h.push_back(measurements[i][kComparisonLayer - 1][channel].thirdOctaveDb);
            g.push_back(glassMeasurement[i][channel].thirdOctaveDb);
        }
        againstWood[channel] = compareFloor(midis, sal, h);
        againstGlass[channel] = compareFloor(midis, sal, g);
        woodGlass[channel] = compareFloor(midis, h, g);
    }

    std::ostringstream b;
    b << std::fixed << std::setprecision(2) << "Modell gemessen in " << duration << " s (30 Tasten, je 16 Stufen und ein Glaston)\n"
      << "Je Taste Salamander / Modell. T60 in s, B in 1e-4, Helligkeit in dB je dB, Pegel und Direktschall in dB.\n"
      << "Taste | B | T60 frueh | T60 spaet (Anteil zweistufig) | T60 Ausgleich | highDecay | Schwebung Cent | Hell. 2 | "
         "Hell. 4 | Umfang | Pegel L | Pegel R | Direkt | Boden L/R: Sal.-Holz, Sal.-Glas, Holz-Glas\n";
    const auto pair = [&b](const Value& x, const Value& y, double factor = 1.0) {
        b << ' ' << (x.count > 0 ? factor * x.value : 0.0) << " / " << (y.count > 0 ? factor * y.value : 0.0) << " |";
    };
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        const KeyValues& sa = salamander[i];
        const KeyValues& mo = model[i];
        b << sa.midi << " |";
        pair(sa.b, mo.b, 1e4);
        pair(sa.t60Early, mo.t60Early);
        b << ' ' << sa.t60Late.value << " (" << std::setprecision(0) << 100.0 * sa.twoStageShare.value << " %) / " << std::setprecision(2)
          << mo.t60Late.value << " (" << std::setprecision(0) << 100.0 * mo.twoStageShare.value << " %) |" << std::setprecision(2);
        pair(sa.t60LeastSquares, mo.t60LeastSquares);
        pair(sa.highDecay, mo.highDecay);
        pair(sa.beatingCent, mo.beatingCent);
        pair(sa.brightness[0], mo.brightness[0]);
        pair(sa.brightness[2], mo.brightness[2]);
        pair(sa.levelRange, mo.levelRange);
        pair(sa.levelL, mo.levelL);
        pair(sa.levelR, mo.levelR);
        pair(sa.direct, mo.direct);
        b << ' ' << againstWood[0].deviationDb[i] << '/' << againstWood[1].deviationDb[i] << ", " << againstGlass[0].deviationDb[i] << '/'
          << againstGlass[1].deviationDb[i] << ", " << woodGlass[0].deviationDb[i] << '/' << woodGlass[1].deviationDb[i] << '\n';
    }
    const auto mean = [](const std::vector<double>& v) {
        double s = 0.0;
        for (const double x : v) s += x;
        return v.empty() ? 0.0 : s / static_cast<double>(v.size());
    };
    b << "Boden, Abweichung vom Mittel der Tastatur, gemittelt ueber die Tasten (L/R): Salamander gegen Holz "
      << mean(againstWood[0].deviationDb) << '/' << mean(againstWood[1].deviationDb) << " dB, gegen Glas "
      << mean(againstGlass[0].deviationDb) << '/' << mean(againstGlass[1].deviationDb) << " dB, Holz gegen Glas "
      << mean(woodGlass[0].deviationDb) << '/' << mean(woodGlass[1].deviationDb) << " dB\n"
      << "Mittel der Tastatur Salamander gegen Holz je Terzband (L, Raum + Mikrofon + Fluegel):";
    const std::vector<double> centers = thirdOctaveCenters();
    for (std::size_t band = 0; band < centers.size(); ++band)
        b << ' ' << std::setprecision(0) << centers[band] << ':' << std::setprecision(1) << againstWood[0].meanDb[band];
    b << std::setprecision(2) << "\nPhantome im Bass (v16 / Stufe 0), n: Salamander / Modell in dB gegen den Querteilton\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        if (keys[i].midi > kPhantomTo) continue;
        b << keys[i].midi << ':';
        for (const auto& [n, db] : salamander[i].phantoms)
        {
            b << ' ' << n << ' ' << db << " / ";
            const auto it = std::find_if(model[i].phantoms.begin(), model[i].phantoms.end(), [n = n](const auto& p) { return p.first == n; });
            if (it != model[i].phantoms.end())
                b << it->second;
            else
                b << '-';
            b << ';';
        }
        b << '\n';
    }
    std::ofstream(target / "vergleich.txt", std::ios::binary) << b.str();
    MESSAGE(b.str());

    // some tones of the model for viewing and listening (32-bit float, as computed)
    for (const int midi : {36, 39, 60, 84, 108})
        for (const int velocityLevel : {-30, -8, 0})
        {
            const lumi::loop::Sound k = modeltest::tone(wood, midi, velocityLevel);
            const std::filesystem::path wav = target / ("modell_" + std::to_string(midi) + "_" + std::to_string(velocityLevel) + ".wav");
            CHECK(lumi::audio::writeWav(QString::fromStdU16String(wav.u16string()), k.data, rate, lumi::audio::WavDepth::Float32)
                      .written);
        }
    for (const KeyValues& w : model)
    {
        CAPTURE(w.midi);
        CHECK((w.t60Early.count > 0 || w.t60LeastSquares.count > 0));
    }
}

namespace
{

/// The left channel of a stereo tone, up to before the fade at the end, measured with the envelopes.
Result leftMeasured(std::span<const float> stereo, int rate, int midi)
{
    auto [left, right] = separate(stereo);
    std::vector<double> sum(left.size());
    for (std::size_t i = 0; i < sum.size(); ++i) sum[i] = left[i] + right[i];
    left.resize(endBeforeFade(sum, rate));
    return measureTone(left, rate, keyFrequency(midi), lumi::core_models::fft());
}

struct ImageCurve
{
    QString name;
    QColor color;
    Result measurement;
};

/// One image per key: three rows (partials 1–3), each curve relative to its peak at the beginning.
QImage envelopeImage(int midi, const std::vector<ImageCurve>& curves, double toS, double kBottom = -90.0)
{
    constexpr int kWidth = 1600;
    constexpr int kRow = 330;
    constexpr int kMarginL = 60;
    constexpr int kMarginR = 560;
    constexpr int kMarginT = 30;
    QImage image(kWidth, 3 * kRow + 10, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const double width = kWidth - kMarginL - kMarginR;
    const double height = kRow - kMarginT - 30;
    for (int n = 1; n <= 3; ++n)
    {
        const double top = (n - 1) * kRow + kMarginT;
        const auto x = [&](double s) { return kMarginL + width * s / toS; };
        const auto y = [&](double db) { return top + height * std::clamp(db, kBottom, 0.0) / kBottom; };
        p.setPen(QColor(225, 225, 225));
        for (int s = 0; s <= static_cast<int>(toS); ++s) p.drawLine(QPointF(x(s), y(0.0)), QPointF(x(s), y(kBottom)));
        for (int db = 0; db >= static_cast<int>(kBottom); db -= 10) p.drawLine(QPointF(x(0.0), y(db)), QPointF(x(toS), y(db)));
        p.setPen(Qt::black);
        p.drawText(QPointF(kMarginL, top - 8),
                   QStringLiteral("MIDI %1, Teilton %2 — Pegel in dB gegen die Spitze zu Beginn, Raster 1 s / 10 dB").arg(midi).arg(n));
        for (int db = 0; db >= static_cast<int>(kBottom); db -= 20) p.drawText(QPointF(8, y(db) + 4), QString::number(db));
        double legend = top + 16;
        for (const ImageCurve& k : curves)
        {
            const Partial* t = k.measurement.partial(n);
            if (t == nullptr || t->levelDb.empty()) continue;
            double peak = -300.0;
            const auto start = static_cast<std::size_t>(0.1 / k.measurement.stepS);
            for (std::size_t i = 0; i < std::min(start + 1, t->levelDb.size()); ++i) peak = std::max(peak, t->levelDb[i]);
            QPainterPath filePath;
            for (std::size_t i = 0; i < t->levelDb.size(); ++i)
            {
                const double s = static_cast<double>(i) * k.measurement.stepS;
                if (s > toS) break;
                const QPointF point(x(s), y(t->levelDb[i] - peak));
                if (i == 0)
                    filePath.moveTo(point);
                else
                    filePath.lineTo(point);
            }
            p.setPen(QPen(k.color, 1.4));
            p.drawPath(filePath);
            QString text = k.name;
            if (t->decay.detected)
                text += QStringLiteral(": T60 %1").arg(t->decay.t60Early, 0, 'f', 1) +
                        (t->decay.twoStage ? QStringLiteral(" / %1 s, Knick %2 s").arg(t->decay.t60Late, 0, 'f', 1).arg(t->decay.kinkS, 0, 'f', 1)
                                                 : QStringLiteral(" s, eine Stufe")) +
                        QStringLiteral(", gemessen %1–%2 s").arg(t->decay.fromS, 0, 'f', 1).arg(t->decay.toS, 0, 'f', 1);
            else
                text += QStringLiteral(": kein Abklingen");
            QString second = t->beating.detected ? QStringLiteral("    Schwebung %1 Hz, Einbruch %2 dB (Grundschwingung %3 dB)")
                                                        .arg(t->beating.frequency, 0, 'f', 2)
                                                        .arg(t->beating.dipDb, 0, 'f', 1)
                                                        .arg(t->beating.depthDb, 0, 'f', 1)
                                                  : QStringLiteral("    keine Schwebung erkannt");
            p.setPen(k.color);
            p.drawText(QPointF(kWidth - kMarginR + 10, legend), text);
            p.drawText(QPointF(kWidth - kMarginR + 10, legend + 16), second);
            legend += 40;
        }
    }
    return image;
}

}  // namespace

TEST_CASE("Loop Salamander 31d-7 images of the envelopes (LUMIVIZ_31D7_IMAGE)")
{
    // P8 a 7: before fitting, look whether the measurement hits the dips of both sides and how γ and δ
    // shape them — Salamander v12 against the model at velocity level −8 (V1 a), left channel; the model with the
    // default (γ = δ = 0) and two settings by hand
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_IMAGE");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_IMAGE=<folder> with LUMIVIZ_SALAMANDER=<folder> stores an image of the envelopes per key");
        return;
    }
    std::unique_ptr<QGuiApplication> application;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) application = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::filesystem::path folder = salamanderFolder.toStdU16String();
    lumi::loop::toneCache().clear();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");

    struct Settings
    {
        QString name;
        QColor color;
        double gammaDegrees;
        double deltaCent;
    };
    const std::vector<Settings> settings{{QStringLiteral("Modell γ = 0"), QColor(150, 150, 150), 0.0, 0.0},
                                                 {QStringLiteral("Modell γ = 20°, δ = 2 Cent"), QColor(30, 90, 220), 20.0, 2.0},
                                                 {QStringLiteral("Modell γ = 45°, δ = 2 Cent"), QColor(220, 50, 40), 45.0, 2.0}};
    constexpr int kLayer = 12;
    const std::vector<int> keys{24, 33, 42, 60, 81};
    for (const int midi : keys)
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> all = salamanderKeys();
        const SalamanderKey& st = *std::find_if(all.begin(), all.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, st, kLayer));
        REQUIRE(wav.has_value());
        std::vector<ImageCurve> curves{{QStringLiteral("Salamander v%1").arg(kLayer), Qt::black, leftMeasured(wav->stereo, wav->rate, midi)}};
        for (const Settings& e : settings)
        {
            lumi::core_models::hammer::HammerString stringIndex = lumi::core_models::hammer::defaultHammerString();
            stringIndex.polarizationAngleDegrees = {{{lumi::core_models::hammer::kKeyMin, e.gammaDegrees}, {lumi::core_models::hammer::kKeyMax, e.gammaDegrees}}, {}};
            stringIndex.polarizationCent = {{{lumi::core_models::hammer::kKeyMin, e.deltaCent}, {lumi::core_models::hammer::kKeyMax, e.deltaCent}}, {}};
            const lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            const lumi::loop::Sound sound = modeltest::tone(instrument, midi, modeltest::velocityLevelOfLayer(kLayer));
            curves.push_back({e.name, e.color, leftMeasured(sound.data, modeltest::kRate, midi)});
        }
        for (const ImageCurve& k : curves) CHECK(k.measurement.detected);
        const QImage image = envelopeImage(midi, curves, midi <= 72 ? 11.0 : 7.0);
        const std::filesystem::path filePath = target / ("huellkurven_" + std::to_string(midi) + ".png");
        CHECK(image.save(QString::fromStdU16String(filePath.u16string())));
    }
    MESSAGE("Images under " << target.string());
}

TEST_CASE("Loop Salamander KQ32 two stages per layer (LUMIVIZ_KQ32_KEY)")
{
    // S203, KQ32 a: at one key per layer partial 1 — the two stages of the measurement and the envelope as text
    // (time, level) to LUMIVIZ_KQ32_OUTPUT, to check the fit against an image
    const QString keyText = qEnvironmentVariable("LUMIVIZ_KQ32_KEY");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    const QString out = qEnvironmentVariable("LUMIVIZ_KQ32_OUTPUT");
    if (keyText.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_KQ32_KEY=<midi> with LUMIVIZ_SALAMANDER=<folder> (and LUMIVIZ_KQ32_OUTPUT=<folder>) measures per layer");
        return;
    }
    const int midi = keyText.toInt();
    const std::vector<SalamanderKey> all = salamanderKeys();
    const auto st = std::find_if(all.begin(), all.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
    REQUIRE(st != all.end());
    const std::filesystem::path folder = salamanderFolder.toStdU16String();
    for (const int layer : {6, 12, 16})
    {
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, *st, layer));
        REQUIRE(wav.has_value());
        const Result e = leftMeasured(wav->stereo, wav->rate, midi);
        REQUIRE(e.detected);
        const Partial* t = e.partial(1);
        REQUIRE(t != nullptr);
        const Decay& a = t->decay;
        MESSAGE("v" << layer << ": two stages " << a.twoStage << ", early " << a.t60Early << " s, late " << a.t60Late
                    << " s, kink " << a.kinkS << " s, range " << a.fromS << " … " << a.toS << " s, step " << e.stepS);
        if (!out.isEmpty())
        {
            std::filesystem::create_directories(out.toStdU16String());
            std::ofstream f(std::filesystem::path(out.toStdU16String()) / ("kq32_" + std::to_string(midi) + "_v" + std::to_string(layer) + ".txt"));
            for (std::size_t i = 0; i < t->levelDb.size(); ++i) f << i * e.stepS << '\t' << t->levelDb[i] << '\n';
        }
    }
}

TEST_CASE("Loop Salamander 31d-7 what determines the depth in the course (LUMIVIZ_31D7_DEPTH)")
{
    // SZ1 a: at keys with three strings, with a fixed default, one quantity changed at a time — the second plane, the
    // detune of the strings, an unequal impulse of the hammer (since 7.2 via `impulseSoft`/`impulseLoud`);
    // per case the depth of the dips (partials 1–3, left channel, velocity level −8) and images against Salamander v12
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_DEPTH");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_DEPTH=<folder> with LUMIVIZ_SALAMANDER=<folder> examines the depth of the dips in the course");
        return;
    }
    std::unique_ptr<QGuiApplication> application;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) application = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::filesystem::path folder = salamanderFolder.toStdU16String();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);

    struct Case
    {
        QString name;
        QColor color;
        int image;  ///< 0: second plane and detune, 1: impulse of the hammer
        double gammaDegrees = 0.0;
        double deltaCent = 0.0;
        double detuneFactor = 1.0;
        double impulse = 0.0;  ///< u (US2 a): 1 + u : 1 : 1 − u
        double lateFactor = 1.0;  ///< `lateDecay` of the default times this much (US7: the second stage at 81)
    };
    const std::vector<Case> cases{
        {QStringLiteral("Vorgabe"), QColor(150, 150, 150), 2},
        {QStringLiteral("γ = 20°, δ = 2 Cent"), QColor(30, 90, 220), 0, 20.0, 2.0},
        {QStringLiteral("γ = 20°, δ = 0"), QColor(0, 160, 160), 0, 20.0, 0.0},
        {QStringLiteral("Verstimmung 0"), QColor(220, 50, 40), 0, 0.0, 0.0, 0.0},
        {QStringLiteral("Verstimmung × 0,5"), QColor(230, 140, 20), 0, 0.0, 0.0, 0.5},
        {QStringLiteral("Verstimmung × 2"), QColor(140, 60, 170), 0, 0.0, 0.0, 2.0},
        // u = 0.25 is the impulse 1 : 0.8 : 0.6 of the first investigation (relative to the mean)
        {QStringLiteral("Stoss u = 0,25"), QColor(30, 90, 220), 1, 0.0, 0.0, 1.0, 0.25},
        {QStringLiteral("Stoss u = 0,6"), QColor(220, 50, 40), 1, 0.0, 0.0, 1.0, 0.6},
        {QStringLiteral("Stoss u = 0,25, γ = 20°, δ = 2 Cent"), QColor(0, 160, 160), 1, 20.0, 2.0, 1.0, 0.25},
        {QStringLiteral("Stoss u = 0,25, lateDecay × 3"), QColor(230, 140, 20), 1, 0.0, 0.0, 1.0, 0.25, 3.0},
    };
    const auto depths = [](const Result& e) {
        std::vector<double> t;
        for (int k = 1; k <= 3; ++k)
            if (const Partial* part = e.partial(k); part != nullptr && part->beating.detected) t.push_back(part->beating.dipDb);
        return t;
    };
    const auto text = [](const std::vector<double>& t) {
        std::ostringstream s;
        s << std::fixed << std::setprecision(1);
        for (const double x : t) s << x << ' ';
        if (t.empty()) s << "- ";
        return s.str();
    };

    constexpr int kLayer = 12;
    std::ostringstream report;
    report << "Tiefe der Einbrueche, Teilton 1-3 mit erkannter Schwebung, linker Kanal, v12 / Stufe -8 (dB)\n";
    for (const int midi : {60, 66, 81})
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> all = salamanderKeys();
        const SalamanderKey& st = *std::find_if(all.begin(), all.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, st, kLayer));
        REQUIRE(wav.has_value());
        const ImageCurve sal{QStringLiteral("Salamander v%1").arg(kLayer), Qt::black, leftMeasured(wav->stereo, wav->rate, midi)};
        const auto it = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        report << "MIDI " << midi << ": Salamander v12 " << text(depths(sal.measurement)) << "| tiefe_db v6-v16 " << std::fixed
                << std::setprecision(1) << (it != salamander.end() ? it->depthDb.value : 0.0) << '\n';
        std::array<std::vector<ImageCurve>, 2> images{std::vector<ImageCurve>{sal}, std::vector<ImageCurve>{sal}};
        for (const Case& f : cases)
        {
            lumi::core_models::hammer::HammerString stringIndex = lumi::core_models::hammer::defaultHammerString();
            const auto everywhere = [](double value) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, value}, {lumi::core_models::hammer::kKeyMax, value}}, {}};
            };
            stringIndex.polarizationAngleDegrees = everywhere(f.gammaDegrees);
            stringIndex.polarizationCent = everywhere(f.deltaCent);
            for (lumi::core_models::NoteValue& p : stringIndex.detuneCent.points) p.value *= f.detuneFactor;
            for (lumi::core_models::NoteValue& p : stringIndex.decayLateS.points) p.value *= f.lateFactor;
            stringIndex.impulseSoft = everywhere(f.impulse);
            stringIndex.impulseLoud = everywhere(f.impulse);
            const lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            const lumi::loop::Sound sound = modeltest::tone(instrument, midi, modeltest::velocityLevelOfLayer(kLayer));
            const ImageCurve curve{f.name, f.color, leftMeasured(sound.data, modeltest::kRate, midi)};
            CHECK(curve.measurement.detected);
            report << "  " << f.name.toStdString() << ": " << text(depths(curve.measurement)) << '\n';
            if (f.image == 2)
            {
                images[0].push_back(curve);
                images[1].push_back(curve);
            }
            else
                images[static_cast<std::size_t>(f.image)].push_back(curve);
        }
        for (std::size_t b = 0; b < 2; ++b)
        {
            // down to −160 dB: also what lies below the noise of Salamander (US6 a, the apparent value at 81)
            const QImage image = envelopeImage(midi, images[b], midi <= 72 ? 11.0 : 7.0, -160.0);
            const std::filesystem::path filePath = target / ("tiefe_" + std::to_string(midi) + (b == 0 ? "_ebene_verstimmung" : "_stoss") + ".png");
            CHECK(image.save(QString::fromStdU16String(filePath.u16string())));
        }
    }
    std::ofstream(target / "tiefe.txt", std::ios::binary) << report.str();
    MESSAGE(report.str());
}

TEST_CASE("Loop Salamander 31d-7 grid of impulse and γ (LUMIVIZ_31D7_RASTER)")
{
    // SZ2 a, tipping point: can the impulse per string be fitted separately from γ? Per key a grid, measured over
    // all 16 velocity levels as when fitting; if kink and depth react differently to both, they are separable
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_RASTER");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_RASTER=<folder> computes a grid of impulse per string and γ at MIDI 60 and 66");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);
    const std::vector<int> keys{60, 66};

    std::ostringstream report;
    report << std::fixed << std::setprecision(2)
            << "Raster: Stoss 1+u : 1 : 1-u, γ mit δ = 2 Cent; je Taste verdichtet ueber 16 Stufen (wie beim Setzen)\n"
            << "Taste | u | γ | Knick s (Anteil zwei Stufen) | T60 frueh / spaet s | Tiefe dB (Anzahl) | Schwebung Cent\n";
    for (const int midi : keys)
    {
        const auto it = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(it != salamander.end());
        report << midi << " | Salamander | | " << it->kinkS.value << " (" << it->twoStageShare.value << ") | " << it->t60Early.value << " / "
                << it->t60Late.value << " | " << it->depthDb.value << " (" << it->depthDb.count << ") | " << it->beatingCent.value << '\n';
    }
    for (const double u : {0.0, 0.2, 0.4, 0.6})
        for (const double gammaDegrees : {0.0, 10.0, 20.0})
        {
            lumi::core_models::hammer::HammerString stringIndex = lumi::core_models::hammer::defaultHammerString();
            const auto everywhere = [](double value) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, value}, {lumi::core_models::hammer::kKeyMax, value}}, {}};
            };
            stringIndex.polarizationAngleDegrees = everywhere(gammaDegrees);
            stringIndex.polarizationCent = everywhere(gammaDegrees > 0.0 ? 2.0 : 0.0);
            stringIndex.impulseSoft = everywhere(u);
            stringIndex.impulseLoud = everywhere(u);
            const std::vector<KeyValues> m =
                modeltest::condenseAll(keys, modeltest::measureKeys(modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex), keys));
            lumi::loop::toneCache().clear();
            for (const KeyValues& w : m)
                report << w.midi << " | " << u << " | " << gammaDegrees << " | " << w.kinkS.value << " (" << w.twoStageShare.value << ") | "
                        << w.t60Early.value << " / " << w.t60Late.value << " | " << w.depthDb.value << " (" << w.depthDb.count << ") | "
                        << w.beatingCent.value << '\n';
        }
    std::ofstream(target / "raster.txt", std::ios::binary) << report.str();
    MESSAGE(report.str());
}

TEST_CASE("Loop Salamander 31d-7 B the second stage in the treble (LUMIVIZ_31D7_TREBLE)")
{
    // 7.4 (US7 a): at 75, 81, 84 the model lacks the second stage (finding S154). Per key from the default one
    // step more each time toward the values of Salamander — impulse, Late decay, Decay, stronger impulse, more detune —
    // against Salamander v12 at velocity level −8; images down to −120 dB and a report per partial
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_TREBLE");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_TREBLE=<folder> with LUMIVIZ_SALAMANDER=<folder> examines the second stage at 75, 81, 84");
        return;
    }
    std::unique_ptr<QGuiApplication> application;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) application = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::filesystem::path folder = salamanderFolder.toStdU16String();
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);

    struct Case
    {
        QString name;
        QColor color;
        double impulse = 0.0;
        bool lateLikeSalamander = false;
        bool earlyLikeSalamander = false;
        double detuneFactor = 1.0;
        bool detuneLikeBeating = false;  ///< the detune = the beating of Salamander in cents (RB1-1, S154)
    };
    const std::vector<Case> cases{
        {QStringLiteral("Vorgabe"), QColor(150, 150, 150)},
        {QStringLiteral("u = 0,25, Decay, Late decay wie Salamander, Verstimmung = Schwebung Salamander"), QColor(0, 130, 0), 0.25,
         true, true, 1.0, true},
        {QStringLiteral("u = 0,25"), QColor(30, 90, 220), 0.25},
        {QStringLiteral("u = 0,25, Late decay wie Salamander"), QColor(0, 160, 160), 0.25, true},
        {QStringLiteral("u = 0,25, Decay und Late decay wie Salamander"), QColor(220, 50, 40), 0.25, true, true},
        {QStringLiteral("u = 0,6, Decay und Late decay wie Salamander"), QColor(230, 140, 20), 0.6, true, true},
        {QStringLiteral("u = 0,25, Decay, Late decay wie Salamander, Verstimmung × 3"), QColor(140, 60, 170), 0.25, true, true, 3.0},
    };
    constexpr int kLayer = 12;
    std::ostringstream report;
    report << std::fixed << std::setprecision(2)
            << "Zweite Stufe im Diskant, linker Kanal, v12 / Stufe -8: je Teilton T60 frueh / spaet (zwei Stufen?), Knick, Einbruch\n";
    const auto row = [&report](const QString& name, const Result& e) {
        report << "  " << name.toStdString() << ':';
        for (int n = 1; n <= 3; ++n)
        {
            const Partial* t = e.partial(n);
            report << " | T" << n << ' ';
            if (t == nullptr || !t->decay.detected)
            {
                report << '-';
                continue;
            }
            report << t->decay.t60Early << " / " << t->decay.t60Late << (t->decay.twoStage ? " (2)" : " (1)") << " Knick "
                    << t->decay.kinkS << " Einbruch " << (t->beating.detected ? t->beating.dipDb : 0.0);
        }
        report << '\n';
    };
    for (const int midi : {75, 81, 84})
    {
        CAPTURE(midi);
        const std::vector<SalamanderKey> all = salamanderKeys();
        const SalamanderKey& st = *std::find_if(all.begin(), all.end(), [midi](const SalamanderKey& t) { return t.midi == midi; });
        const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, st, kLayer));
        REQUIRE(wav.has_value());
        const auto sw = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(sw != salamander.end());
        report << "MIDI " << midi << " (Salamander v6-v16: T60 frueh " << sw->t60Early.value << ", spaet " << sw->t60Late.value << ", Knick "
                << sw->kinkS.value << ")\n";
        std::vector<ImageCurve> curves{{QStringLiteral("Salamander v%1").arg(kLayer), Qt::black, leftMeasured(wav->stereo, wav->rate, midi)}};
        row(curves.front().name, curves.front().measurement);
        for (const Case& f : cases)
        {
            lumi::core_models::hammer::HammerString stringIndex = lumi::core_models::hammer::defaultHammerString();
            const auto everywhere = [](double value) {
                return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, value}, {lumi::core_models::hammer::kKeyMax, value}}, {}};
            };
            stringIndex.impulseSoft = everywhere(f.impulse);
            stringIndex.impulseLoud = everywhere(f.impulse);
            if (f.lateLikeSalamander) stringIndex.decayLateS.deviations = {{midi, sw->t60Late.value}};
            if (f.earlyLikeSalamander) stringIndex.decayS.deviations = {{midi, sw->t60Early.value}};
            const double cent = lumi::core_models::valueAtNote(stringIndex.detuneCent, midi, lumi::core_models::Scale::Linear);
            stringIndex.detuneCent.deviations = {{midi, f.detuneLikeBeating ? sw->beatingCent.value : cent * f.detuneFactor}};
            report << "    (" << f.name.toStdString() << ": Verstimmung " << stringIndex.detuneCent.deviations.front().value << " Cent)\n";
            const lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            const lumi::loop::Sound sound = modeltest::tone(instrument, midi, modeltest::velocityLevelOfLayer(kLayer));
            curves.push_back({f.name, f.color, leftMeasured(sound.data, modeltest::kRate, midi)});
            CHECK(curves.back().measurement.detected);
            row(f.name, curves.back().measurement);
        }
        const QImage image = envelopeImage(midi, curves, 7.0, -120.0);
        CHECK(image.save(QString::fromStdU16String((target / ("diskant_" + std::to_string(midi) + ".png")).u16string())));
    }
    std::ofstream(target / "diskant.txt", std::ios::binary) << report.str();
    MESSAGE(report.str());
}

TEST_CASE("Loop Salamander 31d-7 B reactive part at the bridge from the body (LUMIVIZ_31D7_BLIND)")
{
    // RB1 a: the finding on the body before the key-range questions — per key with a bridge point and per partial 1–6
    // of the default the mobility Y at the bridge point (MAESSTRO Eq. 10, all modes of the bundled Steinway D) and the
    // ratio Im Y / Re Y; plus the median over ±2 keys. Image and table; beside the keys of Salamander its share of
    // two-stage measurements
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_BLIND");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_BLIND=<folder> computes Im Y / Re Y at the bridge point per key and partial");
        return;
    }
    std::unique_ptr<QGuiApplication> application;
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    if (QCoreApplication::instance() == nullptr) application = std::make_unique<QGuiApplication>(argc, argv);

    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(noiseFloor, "steinway_d not found — start from the project root");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);
    const lumi::core_models::hammer::HammerString& defaultValue = lumi::core_models::hammer::defaultHammerString();

    constexpr int kPartials = 6;
    std::map<int, std::array<std::complex<double>, kPartials>> y;      // per key
    std::map<int, std::array<std::complex<double>, kPartials>> third;   // Mean of Y over the third-octave band around
                                                                        // the partial
    double highestMode = 0.0;
    for (const lumi::body::ModeInBody& m : noiseFloor->modes) highestMode = std::max(highestMode, m.frequencyHz);
    for (int midi = lumi::core_models::hammer::kKeyMin; midi <= lumi::core_models::hammer::kKeyMax; ++midi)
    {
        const int bridgePoint = lumi::loop::bridgePointOf(noiseFloor->body, midi);
        if (bridgePoint < 0) continue;
        const double b = lumi::core_models::valueAtNote(defaultValue.inharmonicity, midi, lumi::core_models::Scale::Logarithmic);
        const double f0 = keyFrequency(midi) / std::sqrt(1.0 + b);
        std::array<std::complex<double>, kPartials> values{};
        std::array<std::complex<double>, kPartials> band{};
        for (int k = 1; k <= kPartials; ++k)
        {
            const double fk = k * f0 * std::sqrt(1.0 + b * k * k);
            values[static_cast<std::size_t>(k - 1)] = lumi::body::mobility(noiseFloor->modes, static_cast<std::size_t>(bridgePoint), fk);
            // complex mean over the third-octave band (limits fk · 10^(±1/20)), 200 points even in the logarithm
            std::complex<double> sum{0.0, 0.0};
            for (int i = 0; i < 200; ++i)
                sum += lumi::body::mobility(noiseFloor->modes, static_cast<std::size_t>(bridgePoint),
                                                   fk * std::pow(10.0, (-0.05 + 0.1 * (i + 0.5) / 200.0)));
            band[static_cast<std::size_t>(k - 1)] = sum / 200.0;
        }
        y[midi] = values;
        third[midi] = band;
    }
    REQUIRE(!y.empty());
    const auto ratio = [](std::complex<double> v) { return v.imag() / v.real(); };
    const auto smoothed = [&](int midi, std::size_t k) {
        std::vector<double> nearest;
        for (int m = midi - 2; m <= midi + 2; ++m)
            if (const auto it = y.find(m); it != y.end()) nearest.push_back(ratio(it->second[k]));
        std::nth_element(nearest.begin(), nearest.begin() + static_cast<std::ptrdiff_t>(nearest.size() / 2), nearest.end());
        return nearest[nearest.size() / 2];
    };

    std::ostringstream report;
    report << std::fixed << std::setprecision(2)
            << "Im Y / Re Y am Stegpunkt (steinway_d), Teilton 1-6 der Vorgabe; [Median ueber +-2 Tasten]; {aus dem Terzband};"
               " Re Y in 1e-4 s/kg; Salamander: Anteil zweistufig; hoechste Mode des Koerpers "
            << highestMode << " Hz\n";
    int aboveOne = 0;
    int number = 0;
    for (const auto& [midi, values] : y)
    {
        report << midi << " |";
        for (std::size_t k = 0; k < values.size(); ++k)
        {
            const double v = ratio(values[k]);
            report << ' ' << v << " [" << smoothed(midi, k) << "] {" << ratio(third.at(midi)[k]) << '}';
            aboveOne += std::abs(v) > 1.0 ? 1 : 0;
            ++number;
        }
        report << " | Re Y T1 " << 1e4 * values[0].real();
        if (const auto s = std::find_if(salamander.begin(), salamander.end(), [m = midi](const KeyValues& w) { return w.midi == m; });
            s != salamander.end())
            report << " | Salamander " << s->twoStageShare.value;
        report << '\n';
    }
    report << "|Im/Re| > 1 bei " << aboveOne << " von " << number << " Teiltoenen\n";
    std::ofstream(target / "blindanteil.txt", std::ios::binary) << report.str();
    MESSAGE(report.str());

    // Image: Im/Re (clamped to ±5) over the key, partials 1–3 as points, the median as a line
    constexpr int kWidth = 1400;
    constexpr int kHeight = 600;
    QImage image(kWidth, kHeight, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const auto x = [](double midi) { return 60.0 + (kWidth - 280.0) * (midi - 21.0) / 87.0; };
    const auto yy = [](double v) { return 30.0 + (kHeight - 70.0) * (5.0 - std::clamp(v, -5.0, 5.0)) / 10.0; };
    p.setPen(QColor(225, 225, 225));
    for (int v = -5; v <= 5; ++v) p.drawLine(QPointF(x(21), yy(v)), QPointF(x(108), yy(v)));
    for (int m = 24; m <= 108; m += 12) p.drawLine(QPointF(x(m), yy(5)), QPointF(x(m), yy(-5)));
    p.setPen(Qt::black);
    for (int v = -5; v <= 5; v += 1) p.drawText(QPointF(20, yy(v) + 4), QString::number(v));
    for (int m = 24; m <= 108; m += 12) p.drawText(QPointF(x(m) - 8, kHeight - 20), QString::number(m));
    p.drawText(QPointF(60, 18), QStringLiteral("Im Y / Re Y am Stegpunkt (steinway_d) je Taste (MIDI), auf ±5 begrenzt — Punkte: am Teilton, Linie: aus dem komplexen Mittel ueber das Terzband"));
    const std::array<QColor, 3> colors{QColor(30, 90, 220), QColor(220, 50, 40), QColor(0, 150, 60)};
    for (std::size_t k = 0; k < 3; ++k)
    {
        QPainterPath line;
        bool first = true;
        for (const auto& [midi, values] : y)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(colors[k]);
            p.drawEllipse(QPointF(x(midi), yy(ratio(values[k]))), 3.0, 3.0);
            const QPointF point(x(midi), yy(ratio(third.at(midi)[k])));
            if (first)
                line.moveTo(point);
            else
                line.lineTo(point);
            first = false;
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(colors[k], 1.5));
        p.drawPath(line);
        p.drawText(QPointF(kWidth - 200, 60 + 20 * static_cast<double>(k)), QStringLiteral("Teilton %1").arg(k + 1));
    }
    CHECK(image.save(QString::fromStdU16String((target / "blindanteil.png").u16string())));
}

TEST_CASE("Loop Salamander 31d-7 B modes against tone (LUMIVIZ_31D7_MODES)")
{
    // SZ3 a, the probe before the key-range questions: does the partial measurement on the sum of the modes
    // (`hammerPartialModes`, per partial Σ Im(g·e^(λt)), weighted to 1/k) measure the same as on the computed tone
    // (hammer contact, longitudinal force, soundboard, left channel, velocity level −8)? At six keys, with the default
    // and with values close to Salamander (u = 0.25; Decay, Late decay and detune like Salamander)
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D7_MODES");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D7_MODES=<folder> compares the measurement on the sum of the modes with the one on the computed tone");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);
    constexpr int kStep = -8;

    const auto row = [](std::ostringstream& b, const char* name, const Result& e) {
        b << "  " << name << ':';
        for (int n = 1; n <= 3; ++n)
        {
            const Partial* t = e.partial(n);
            b << " | T" << n << ' ';
            if (t == nullptr || !t->decay.detected)
            {
                b << '-';
                continue;
            }
            b << t->decay.t60Early << " / " << t->decay.t60Late << (t->decay.twoStage ? " (2)" : " (1)") << " Knick "
              << t->decay.kinkS << " Schwebung " << (t->beating.detected ? t->beating.frequency : 0.0) << " Hz Einbruch "
              << (t->beating.detected ? t->beating.dipDb : 0.0);
        }
        b << '\n';
    };

    std::ostringstream report;
    report << std::fixed << std::setprecision(2)
            << "Moden gegen Ton, Stufe -8: je Teilton T60 frueh / spaet (Stufen), Knick s, Schwebung Hz, Einbruch dB\n";
    for (const int midi : {33, 48, 60, 66, 81, 84})
    {
        CAPTURE(midi);
        const auto sw = std::find_if(salamander.begin(), salamander.end(), [midi](const KeyValues& w) { return w.midi == midi; });
        REQUIRE(sw != salamander.end());
        for (const bool isNear : {false, true})
        {
            lumi::core_models::hammer::HammerString stringIndex = lumi::core_models::hammer::defaultHammerString();
            if (isNear)
            {
                const auto everywhere = [](double value) {
                    return lumi::core_models::Curve{{{lumi::core_models::hammer::kKeyMin, value}, {lumi::core_models::hammer::kKeyMax, value}}, {}};
                };
                stringIndex.impulseSoft = everywhere(0.25);
                stringIndex.impulseLoud = everywhere(0.25);
                if (sw->t60Early.count > 0) stringIndex.decayS.deviations = {{midi, sw->t60Early.value}};
                if (sw->t60Late.count > 0) stringIndex.decayLateS.deviations = {{midi, sw->t60Late.value}};
                if (sw->beatingCent.count > 0) stringIndex.detuneCent.deviations = {{midi, sw->beatingCent.value}};
            }
            const double durationS = midi <= 72 ? 12.0 : 8.0;
            const std::vector<double> sum = modeltest::modeTone(stringIndex, midi, kStep, durationS, 12);
            const Result fromModes = measureTone(sum, modeltest::kRate, keyFrequency(midi), lumi::core_models::fft());
            const lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            const lumi::loop::Sound sound = modeltest::tone(instrument, midi, kStep);
            const Result fromTone = leftMeasured(sound.data, modeltest::kRate, midi);
            CHECK(fromModes.detected);
            CHECK(fromTone.detected);
            report << "MIDI " << midi << (isNear ? " nahe Salamander" : " Vorgabe") << '\n';
            row(report, "Moden", fromModes);
            row(report, "Ton  ", fromTone);
        }
    }
    std::ofstream(target / "moden_gegen_ton.txt", std::ios::binary) << report.str();
    MESSAGE(report.str());
}

TEST_CASE("Loop Salamander HS-2 extent at the partials (LUMIVIZ_HS2_SAL_RANGE)")
{
    // HS-2 a (S187): `levelRange` measures the whole signal of the first 0.3 s (v16 against v1) — at v1 in the high treble
    // strike noise, room and noise count along. Here per key and layer, per channel: the level of the whole signal (like
    // `levelRange`), the sum of the partials 1 … 8 at the beginning (`startDb`, only the string), partial 1 alone, the
    // number of partials found and the noise before the onset. Writes the table to `LUMIVIZ_HS2_SAL_RANGE=<datei.md>`
    // and the ranges per key to `<datei>.txt` (key, whole, partials, partial 1 — mean of the channels).
    const QString variable = qEnvironmentVariable("LUMIVIZ_HS2_SAL_RANGE");
    const QString folderText = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || folderText.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS2_SAL_RANGE=<datei.md> with LUMIVIZ_SALAMANDER=<folder> measures the extent of the tone at the partials");
        return;
    }
    const std::filesystem::path folder = folderText.toStdU16String();
    const std::vector<SalamanderKey> keys = salamanderKeys();
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    struct Layer
    {
        double whole[2]{-300, -300}, parts[2]{-300, -300}, t1[2]{-300, -300}, whiteNoise[2]{-300, -300};
        int number[2]{0, 0};
    };
    std::vector<std::vector<Layer>> all(keys.size(), std::vector<Layer>(kLayers));
    std::vector<std::string> errorText(keys.size());
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> workers;
    for (unsigned a = 0; a < 8; ++a)
        workers.emplace_back([&] {
            for (std::size_t i = next++; i < keys.size(); i = next++)
                for (int e = 1; e <= kLayers; ++e)
                {
                    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, keys[i], e));
                    if (!wav || wav->rate != 48000)
                    {
                        errorText[i] = salamanderFile(folder, keys[i], e).string() + " nicht zu lesen";
                        return;
                    }
                    const auto [l, r] = separate(wav->stereo);
                    Layer& z = all[i][static_cast<std::size_t>(e - 1)];
                    for (int k = 0; k < 2; ++k)
                    {
                        const std::vector<double>& tone = k == 0 ? l : r;
                        const ChannelMeasurement m = measureChannel(tone, wav->rate, keyFrequency(keys[i].midi), fft, false);
                        if (!m.detected) continue;
                        z.whole[k] = m.levelDb;
                        double sum = 0.0;
                        for (const PartialBrief& t : m.partials)
                            if (t.k <= 8)
                            {
                                sum += std::pow(10.0, t.startDb / 10.0);
                                ++z.number[k];
                            }
                        if (sum > 0.0) z.parts[k] = 10.0 * std::log10(sum);
                        if (const PartialBrief* t1 = m.partial(1)) z.t1[k] = t1->startDb;
                        // like `levelAtStart`: 10·log10(2·mean of the squares), up to 5 ms before the onset
                        const auto before = static_cast<std::size_t>(std::max(0.0, m.onsetS - 0.005) * wav->rate);
                        if (before >= 240)
                        {
                            double s = 0.0;
                            for (std::size_t j = 0; j < before; ++j) s += tone[j] * tone[j];
                            z.whiteNoise[k] = 10.0 * std::log10(std::max(2.0 * s / static_cast<double>(before), 1e-30));
                        }
                    }
                }
        });
    for (std::thread& t : workers) t.join();
    for (const std::string& f : errorText) REQUIRE_MESSAGE(f.empty(), f);

    const auto mean2 = [](double a, double b) {
        if (a <= -299.0) return b;
        if (b <= -299.0) return a;
        return 0.5 * (a + b);
    };
    std::ostringstream o, txt;
    o << std::fixed << std::setprecision(1);
    o << "# HS-2 a: Umfang des Tons an *Salamander* — ganzes Signal gegen Teiltoene (S187)\n\n";
    o << "Mittel der Kanaele, dB (willkuerlicher Bezug). v1 und v16: ganz / Summe Teiltoene 1 … 8 (Zahl links + rechts) / "
         "Teilton 1 / Rauschen vor dem Einsatz.\n\n";
    o << "| Taste | Umfang ganz | Umfang Teiltoene | Umfang Teilton 1 | v1 | v16 |\n|---|---|---|---|---|---|\n";
    txt << "# Taste\tganz\tteiltoene\tteilton1 (dB, v16 gegen v1, Mittel der Kanaele)\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        const Layer& a = all[i].front();
        const Layer& b = all[i].back();
        const double uWhole = mean2(b.whole[0] - a.whole[0], b.whole[1] - a.whole[1]);
        const double uParts = mean2(b.parts[0] - a.parts[0], b.parts[1] - a.parts[1]);
        const double uT1 = mean2(b.t1[0] - a.t1[0], b.t1[1] - a.t1[1]);
        o << "| " << keys[i].midi << " | " << uWhole << " | " << uParts << " | " << uT1 << " | " << mean2(a.whole[0], a.whole[1]) << " / "
          << mean2(a.parts[0], a.parts[1]) << " (" << a.number[0] + a.number[1] << ") / " << mean2(a.t1[0], a.t1[1]) << " / "
          << mean2(a.whiteNoise[0], a.whiteNoise[1]) << " | " << mean2(b.whole[0], b.whole[1]) << " / " << mean2(b.parts[0], b.parts[1])
          << " (" << b.number[0] + b.number[1] << ") / " << mean2(b.t1[0], b.t1[1]) << " / " << mean2(b.whiteNoise[0], b.whiteNoise[1])
          << " |\n";
        txt << keys[i].midi << '\t' << uWhole << '\t' << uParts << '\t' << uT1 << '\n';
    }
    o << "\n## Summe der Teiltoene je Ebene v1 … v16 gegen v16, ab Taste 72\n\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        if (keys[i].midi < 72) continue;
        const double top = mean2(all[i].back().parts[0], all[i].back().parts[1]);
        o << keys[i].midi << ":";
        for (const Layer& z : all[i]) o << ' ' << mean2(z.parts[0], z.parts[1]) - top;
        o << "\n\n";
    }
    std::ofstream(variable.toStdString(), std::ios::binary) << o.str();
    std::ofstream((variable + QStringLiteral(".txt")).toStdString(), std::ios::binary) << txt.str();
    MESSAGE("Extent to " << variable.toStdString());
}

namespace
{

/// Slope of the least-squares line y(x); NaN below six points (like `condense`).
double hs4Slope(const std::vector<double>& x, const std::vector<double>& y)
{
    if (x.size() < 6) return std::nan("");
    const auto n = static_cast<double>(x.size());
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        sx += x[i];
        sy += y[i];
        sxx += x[i] * x[i];
        sxy += x[i] * y[i];
    }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}

}  // namespace

TEST_CASE("Loop Salamander HS4-1 brightness rechecked (LUMIVIZ_HS4_SAL_BRIGHT)")
{
    // HS4-1 a (S187): the target quantity `helligkeit_n` (V1 a: per channel the slope of partial n − 1 per dB of
    // partial 1 over the layers in which both are found, median of the channels) in four versions: (A) like V1 a, (B)
    // per dB of the sum of the partials 1 … 8, (C) like A, only partials in all 16 layers of both channels, (D) like A
    // only over v6 … v16. In addition per layer the levels of the partials against partial 1 (mean of the channels) and
    // the number of those found. Writes `<datei.md>` and `<datei>.txt` (key, version, slopes n = 2 … 8).
    const QString variable = qEnvironmentVariable("LUMIVIZ_HS4_SAL_BRIGHT");
    const QString folderText = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (variable.isEmpty() || folderText.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS4_SAL_BRIGHT=<datei.md> with LUMIVIZ_SALAMANDER=<folder> rechecks the brightness per strength on Salamander");
        return;
    }
    const std::filesystem::path folder = folderText.toStdU16String();
    std::vector<SalamanderKey> keys;
    for (const SalamanderKey& t : salamanderKeys())
        if (t.midi == 60 || t.midi == 72 || t.midi == 84 || t.midi == 96 || t.midi == 105) keys.push_back(t);
    REQUIRE(keys.size() == 5);
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    // per key, layer, channel: partial 1 … 8 (NaN = not found) and the sum
    struct Channel
    {
        std::array<double, 8> t;
        double sum = std::nan("");
    };
    std::vector<std::vector<std::array<Channel, 2>>> all(keys.size(), std::vector<std::array<Channel, 2>>(kLayers));
    std::vector<std::thread> workers;
    for (std::size_t i = 0; i < keys.size(); ++i)
        workers.emplace_back([&, i] {
            for (int e = 1; e <= kLayers; ++e)
            {
                const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, keys[i], e));
                if (!wav) continue;
                const auto [l, r] = separate(wav->stereo);
                for (int k = 0; k < 2; ++k)
                {
                    Channel& z = all[i][static_cast<std::size_t>(e - 1)][static_cast<std::size_t>(k)];
                    z.t.fill(std::nan(""));
                    const ChannelMeasurement m = measureChannel(k == 0 ? l : r, wav->rate, keyFrequency(keys[i].midi), fft, false);
                    if (!m.detected) continue;
                    double s = 0.0;
                    for (const PartialBrief& t : m.partials)
                        if (t.k >= 1 && t.k <= 8)
                        {
                            z.t[static_cast<std::size_t>(t.k - 1)] = t.startDb;
                            s += std::pow(10.0, t.startDb / 10.0);
                        }
                    if (s > 0.0) z.sum = 10.0 * std::log10(s);
                }
            }
        });
    for (std::thread& t : workers) t.join();

    std::ostringstream o, txt;
    o << std::fixed << std::setprecision(2) << "# HS4-1 a: Helligkeit je Staerke an *Salamander*, nachgeprueft (S187)\n\n";
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        const auto& layers = all[i];
        // C: partials found in all layers of both channels
        std::array<bool, 8> everywhere{};
        for (int n = 1; n <= 8; ++n)
        {
            bool ja = true;
            for (const auto& e : layers)
                for (const Channel& k : e) ja = ja && std::isfinite(k.t[static_cast<std::size_t>(n - 1)]);
            everywhere[static_cast<std::size_t>(n - 1)] = ja;
        }
        o << "## Taste " << keys[i].midi << "\n\n| Fassung | n = 2 … 8 |\n|---|---|\n";
        const char* names[] = {"A wie V1 a (je dB Teilton 1)", "B je dB Summe der Teiltoene", "C wie A, nur Teiltoene in allen Ebenen",
                               "D wie A, nur v6 … v16"};
        for (int version = 0; version < 4; ++version)
        {
            o << "| " << names[version] << " |";
            txt << keys[i].midi << '\t' << static_cast<char>('A' + version);
            for (int n = 2; n <= 8; ++n)
            {
                std::vector<double> per;
                for (int k = 0; k < 2; ++k)
                {
                    std::vector<double> x, y;
                    for (std::size_t e = 0; e < layers.size(); ++e)
                    {
                        if (version == 3 && e < 5) continue;
                        const Channel& z = layers[e][static_cast<std::size_t>(k)];
                        const double t1 = z.t[0], tn = z.t[static_cast<std::size_t>(n - 1)];
                        if (!std::isfinite(t1) || !std::isfinite(tn)) continue;
                        x.push_back(version == 1 ? z.sum : t1);
                        y.push_back(tn - t1);
                    }
                    if (version == 2 && !everywhere[static_cast<std::size_t>(n - 1)]) x.clear();
                    const double s = hs4Slope(x, y);
                    if (std::isfinite(s)) per.push_back(s);
                }
                double w = std::nan("");
                if (per.size() == 2) w = 0.5 * (per[0] + per[1]);
                if (per.size() == 1) w = per[0];
                o << ' ' << w;
                txt << '\t' << w;
            }
            o << " |\n";
            txt << '\n';
        }
        o << "\nJe Ebene (Mittel der Kanaele): Teilton 1, Summe, Teiltoene 2 … 8 gegen 1 (– = nicht gefunden), Zahl gefunden\n\n";
        for (std::size_t e = 0; e < layers.size(); ++e)
        {
            const auto mean = [&](auto field) {
                double s = 0;
                int n = 0;
                for (const Channel& k : layers[e])
                    if (const double v = field(k); std::isfinite(v))
                    {
                        s += v;
                        ++n;
                    }
                return n > 0 ? s / n : std::nan("");
            };
            int found = 0;
            for (const Channel& k : layers[e])
                for (const double v : k.t) found += std::isfinite(v) ? 1 : 0;
            o << "v" << e + 1 << ": " << std::setprecision(1) << mean([](const Channel& k) { return k.t[0]; }) << " / "
              << mean([](const Channel& k) { return k.sum; }) << " |";
            for (int n = 2; n <= 8; ++n)
            {
                const double v = mean([n](const Channel& k) { return k.t[static_cast<std::size_t>(n - 1)] - k.t[0]; });
                if (std::isfinite(v))
                    o << ' ' << v;
                else
                    o << " –";
            }
            o << " | " << found << "\n\n";
        }
        o << std::setprecision(2);
    }
    std::ofstream(variable.toStdString(), std::ios::binary) << o.str();
    std::ofstream((variable + QStringLiteral(".txt")).toStdString(), std::ios::binary) << txt.str();
    MESSAGE("Brightness to " << variable.toStdString());
}
