/**
 ****************************************************************************************
 * @file   test_LoopSalamanderStructure.cpp
 * @brief  Loop, 7.5.8 (SM4 b): the measurement on the structure of the target
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S161: ZF2 a, ZF3 a, ZF4 a, ZF7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application (`StructureMeasurement.hpp`, pure C++).
 *
 * - The structure from one layer on a partial by hand (two stages with a kink, beating) and the condensing
 *   over layers (kink and beating only where at least half of them detect it).
 * - The measurement on a foreign structure is continuous: a partial with a kink at 2 s, measured on structures with a
 *   kink at 1.5 … 2.5 s, changes the late stage and the depth of the kink smoothly; a beating of 1 Hz, measured at
 *   0.8 … 1.2 Hz, has its largest share at 1 Hz and falls off smoothly; without a kink in the structure a straight line,
 *   without beating no share.
 * - The files there and back (`salamander_struktur.txt`, `salamander_ziel.txt`), in a throwaway folder.
 * - The bundled files: 30 keys, per quantity the report (target, tolerance, how often the channels determine the
 *   tolerance, how often the tolerance reaches the value) — reads from the working directory.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/StructureMeasurement.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kStructureFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kTargetFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";

/// A partial by hand: two stages (T60 `t1` until `kinkS`, then `t2`) in dB, on top a beating `fHz` with
/// `depthDb` peak to peak, `durationS` long in steps of 10 ms; the floor far below, the range the whole tone.
Partial synthetic(double t1, double t2, double kinkS, double depthDb, double fHz, double durationS, double stepS = 0.01)
{
    Partial t;
    t.k = 1;
    t.frequency = 220.0;
    const auto n = static_cast<std::size_t>(std::lround(durationS / stepS));
    for (std::size_t i = 0; i < n; ++i)
    {
        const double time = static_cast<double>(i) * stepS;
        double l = time < kinkS ? -60.0 / t1 * time : -60.0 / t1 * kinkS - 60.0 / t2 * (time - kinkS);
        l += 0.5 * depthDb * std::sin(2.0 * std::numbers::pi * fHz * time);
        t.levelDb.push_back(l);
        t.floorDb.push_back(-150.0);
    }
    t.startDb = 0.0;
    t.rangeFrom = 0;
    t.rangeTo = n;
    return t;
}

PartialStructure structure(std::size_t from, std::size_t to, double kinkS, double hz)
{
    PartialStructure s;
    s.present = true;
    s.from = from;
    s.to = to;
    s.kink = kinkS > 0.0;
    s.kinkS = kinkS;
    s.isBeating = hz > 0.0;
    s.beatingHz = hz;
    s.layers = 1;
    return s;
}

}  // namespace

TEST_CASE("Loop Salamander 7.5.8 structure from layers (ZF3 a)")
{
    // two stages 2 s / 10 s with a kink at 1.5 s, beating 1 Hz with 6 dB, 8 s long
    const Partial t = synthetic(2.0, 10.0, 1.5, 6.0, 1.0, 8.0);
    const PartialStructure s = structureFrom(t, 220.0);
    REQUIRE(s.present);
    CHECK(s.from == 0);
    CHECK(s.to == 800);
    CHECK(s.kink);
    CHECK(s.kinkS == doctest::Approx(1.5).epsilon(0.25));
    CHECK(s.isBeating);
    CHECK(s.beatingHz == doctest::Approx(1.0).epsilon(0.03));

    // a straight line without beating: no kink, no beating
    const PartialStructure g = structureFrom(synthetic(3.0, 3.0, 0.0, 0.0, 1.0, 8.0), 220.0);
    REQUIRE(g.present);
    CHECK_FALSE(g.kink);
    CHECK_FALSE(g.isBeating);

    // too short or without a range: not there
    Partial brief = synthetic(2.0, 10.0, 1.5, 6.0, 1.0, 0.2);
    CHECK_FALSE(structureFrom(brief, 220.0).present);
    brief.rangeFrom = brief.rangeTo = 0;
    CHECK_FALSE(structureFrom(brief, 220.0).present);

    // the condensing: kink and beating where at least half of the layers detect them
    std::vector<PartialStructure> layers;
    for (int e = 0; e < 5; ++e) layers.push_back(structure(10 + static_cast<std::size_t>(e), 700 + 20 * static_cast<std::size_t>(e), e < 3 ? 1.4 + 0.1 * e : 0.0, e < 2 ? 1.0 + 0.1 * e : 0.0));
    layers.push_back(PartialStructure{});  // a layer without a range does not count
    const PartialStructure v = condenseStructure(layers);
    REQUIRE(v.present);
    CHECK(v.layers == 5);
    CHECK(v.from == 12);
    CHECK(v.to == 740);
    CHECK(v.kink);  // 3 of 5
    CHECK(v.kinkS == doctest::Approx(1.5));
    CHECK(v.withKink == 3);
    CHECK_FALSE(v.isBeating);  // 2 of 5
    CHECK(v.withBeating == 2);
    CHECK_FALSE(condenseStructure({PartialStructure{}, PartialStructure{}}).present);

    // the highest beating searched for as in `miss`: 8 Hz, in the bass half the window rate
    CHECK(beatingToHz(440.0) == doctest::Approx(8.0));
    CHECK(beatingToHz(27.5) == doctest::Approx(0.5 / std::clamp(8.0 / 27.5, 0.02, 0.5)));
}

TEST_CASE("Loop Salamander 7.5.8 measurement on a foreign structure is continuous (ZF3 a)")
{
    // the "model": kink at 2.0 s, stages 2 s / 10 s, beating 1 Hz with 6 dB, 10 s long
    const Partial model = synthetic(2.0, 10.0, 2.0, 6.0, 1.0, 10.0);

    // on its own structure: the quantities hit the given values
    const StructureValues own = measureAtStructure(model, structure(0, 1000, 2.0, 1.0));
    REQUIRE(own.measured);
    CHECK(own.forward.detected);
    CHECK(own.forward.kinkDetected);
    // the first stage over 0.5 s from the peak: the given value — the beating of 6 dB at 1 Hz (3 dB amplitude against
    // 15 dB falloff in half the period) does not shift the peak and cancels out over half the period
    CHECK(own.forward.t60 == doctest::Approx(2.0).epsilon(0.1));
    const StructureValues withoutBeating = measureAtStructure(synthetic(2.0, 10.0, 2.0, 0.0, 1.0, 10.0), structure(0, 1000, 2.0, 0.0));
    CHECK(withoutBeating.forward.t60 == doctest::Approx(2.0).epsilon(0.05));
    CHECK(own.late);
    CHECK(own.t60Late == doctest::Approx(10.0).epsilon(0.15));
    CHECK(own.beating);
    CHECK(own.beatingDb == doctest::Approx(6.0).epsilon(0.2));
    CHECK(own.dipDb == doctest::Approx(6.0).epsilon(0.2));

    // the kink of the structure moves 1.5 … 2.5 s: late stage and depth of the kink change smoothly
    std::vector<double> late, depth;
    for (double kink = 1.5; kink <= 2.51; kink += 0.1)
    {
        const StructureValues w = measureAtStructure(model, structure(0, 1000, kink, 1.0));
        REQUIRE(w.late);
        REQUIRE(w.forward.kinkDetected);
        late.push_back(w.t60Late);
        depth.push_back(w.forward.kinkDepthDb);
    }
    std::ostringstream report;
    report << std::fixed << std::setprecision(2) << "Knick 1,5 … 2,5 s: spaete Stufe";
    for (const double s : late) report << ' ' << s;
    report << " s; Tiefe des Knicks";
    for (const double d : depth) report << ' ' << d;
    report << " dB";
    MESSAGE(report.str());
    for (std::size_t i = 0; i + 1 < late.size(); ++i)
    {
        CHECK(std::abs(late[i + 1] - late[i]) < 1.0);   // no jump: at most 1 s per 0.1 s of kink
        CHECK(std::abs(depth[i + 1] - depth[i]) < 3.5);   // and at most 3.5 dB (the early stage falls 3 dB per 0.1 s)
        CHECK(depth[i + 1] < depth[i]);                   // a later kink leaves less energy behind it
    }
    for (const double s : late) CHECK(s == doctest::Approx(10.0).epsilon(0.35));

    // the frequency of the structure moves 0.8 … 1.2 Hz in steps of 0.02 Hz: the share is largest at 1 Hz and
    // falls smoothly (the window function over 10 s has zeros at 0.9 and 1.1 Hz — the quantity stays continuous)
    std::vector<double> share;
    for (double f = 0.8; f <= 1.2001; f += 0.02)
    {
        const StructureValues w = measureAtStructure(model, structure(0, 1000, 2.0, f));
        REQUIRE(w.beating);
        share.push_back(w.beatingDb);
    }
    std::ostringstream b2;
    b2 << std::fixed << std::setprecision(2) << "Schwebung 0,8 … 1,2 Hz: Anteil";
    for (const double a : share) b2 << ' ' << a;
    b2 << " dB";
    MESSAGE(b2.str());
    REQUIRE(share.size() == 21);
    const std::size_t center = 10;  // 1,0 Hz
    CHECK(share[center] == *std::max_element(share.begin(), share.end()));
    // at most 2 dB per 0.02 Hz (the main lobe of the window function rises by about 6 dB from 0.9 to 1.0 Hz)
    for (std::size_t i = 0; i + 1 < share.size(); ++i) CHECK(std::abs(share[i + 1] - share[i]) < 2.0);
    CHECK(share.front() < 0.5 * share[center]);
    CHECK(share.back() < 0.5 * share[center]);

    // without a kink in the structure: a straight line over the range, no depth of the kink
    const StructureValues one = measureAtStructure(synthetic(3.0, 3.0, 0.0, 0.0, 1.0, 8.0), structure(0, 800, 0.0, 0.0));
    REQUIRE(one.measured);
    CHECK(one.late);
    CHECK(one.t60Late == doctest::Approx(3.0).epsilon(0.1));
    CHECK_FALSE(one.forward.kinkDetected);
    CHECK_FALSE(one.beating);

    // without beating in the tone, structure with 1 Hz: a small share
    const StructureValues silent = measureAtStructure(synthetic(2.0, 10.0, 2.0, 0.0, 1.0, 10.0), structure(0, 1000, 2.0, 1.0));
    REQUIRE(silent.beating);
    CHECK(silent.beatingDb < 0.5);

    // the structure reaches farther than the tone: shortened to the tone; without a structure or too short: not measured
    const StructureValues brief = measureAtStructure(synthetic(2.0, 10.0, 2.0, 6.0, 1.0, 5.0), structure(0, 1000, 2.0, 1.0));
    CHECK(brief.measured);
    CHECK(brief.late);
    CHECK_FALSE(measureAtStructure(model, PartialStructure{}).measured);
    CHECK_FALSE(measureAtStructure(model, structure(995, 1000, 0.0, 0.0)).measured);
}

TEST_CASE("Loop Salamander 7.5.8 quantities on the structure per layer and the files")
{
    // three layers: the channel mean like the left channel, the right one with a longer late stage and deeper beating
    std::vector<ToneEnvelopes> envelopes;
    for (int e = 0; e < 3; ++e)
    {
        ToneEnvelopes h;
        const double t2 = 10.0 + e;
        h.mean.push_back(synthetic(2.0, t2, 2.0, 6.0, 1.0, 10.0));
        h.left.push_back(synthetic(2.0, t2, 2.0, 6.0, 1.0, 10.0));
        h.right.push_back(synthetic(2.0, 1.5 * t2, 2.0, 9.0, 1.0, 10.0));
        envelopes.push_back(std::move(h));
    }
    ToneStructure str;
    str[0] = structure(0, 1000, 2.0, 1.0);
    const std::vector<QuantityPerLayer> sizes = structureQuantities(envelopes, str);
    REQUIRE(sizes.size() == 15);
    const auto find = [&sizes](const std::string& name) -> const QuantityPerLayer& {
        for (const QuantityPerLayer& g : sizes)
            if (g.name == name) return g;
        static const QuantityPerLayer empty;
        return empty;
    };
    const QuantityPerLayer& late = find("t60_spaet");
    REQUIRE(late.layers.size() == 3);
    CHECK(late.scale == Scale::Factor);
    REQUIRE(late.layers[0].mean.has_value());
    REQUIRE(late.layers[0].channels[1].has_value());
    CHECK(*late.layers[0].mean == doctest::Approx(10.0).epsilon(0.15));
    CHECK(*late.layers[0].channels[1] / *late.layers[0].channels[0] == doctest::Approx(1.5).epsilon(0.1));
    const QuantityPerLayer& beatingQuantity = find("schwebung_db_1");
    CHECK(beatingQuantity.scale == Scale::Decibel);
    REQUIRE(beatingQuantity.layers[1].channels[1].has_value());
    CHECK(*beatingQuantity.layers[1].channels[1] - *beatingQuantity.layers[1].channels[0] == doctest::Approx(3.0).epsilon(0.1));
    CHECK_FALSE(find("vorwaerts_t60_2").layers[0].mean.has_value());  // Partial 2 without a structure
    // Target and tolerance from it: the channels determine the tolerance of the late stage (factor 1.5 against 1.1 per
    // layer)
    const KeyTargets z = targets(sizes);
    REQUIRE(z.count("t60_spaet") == 1);
    CHECK(z.at("t60_spaet").target.count == 3);
    CHECK(z.at("t60_spaet").tolerance.channels == doctest::Approx(std::log(1.5)).epsilon(0.1));
    CHECK(z.at("t60_spaet").tolerance.channels > z.at("t60_spaet").tolerance.layers);
    CHECK(z.count("vorwaerts_t60_2") == 0);

    // the files there and back
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / ("lumiviz_struktur_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directories(folder));
    Structures structures;
    structures[60] = str;
    structures[60][2] = structure(12, 640, 0.0, 0.0);
    structures[60][2].layers = 11;
    structures[60][2].withKink = 4;
    structures[60][2].withBeating = 2;
    structures[66][0] = structure(5, 900, 1.25, 0.0);
    REQUIRE(writeStructure(folder / "struktur.txt", structures));
    const std::optional<Structures> loaded = readStructure(folder / "struktur.txt");
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->size() == 2);
    CHECK(loaded->at(60)[0].kink);
    CHECK(loaded->at(60)[0].kinkS == doctest::Approx(2.0));
    CHECK(loaded->at(60)[0].beatingHz == doctest::Approx(1.0));
    CHECK_FALSE(loaded->at(60)[1].present);
    CHECK(loaded->at(60)[2].present);
    CHECK_FALSE(loaded->at(60)[2].kink);
    CHECK_FALSE(loaded->at(60)[2].isBeating);
    CHECK(loaded->at(60)[2].to == 640);
    CHECK(loaded->at(60)[2].layers == 11);
    CHECK(loaded->at(60)[2].withKink == 4);
    CHECK(loaded->at(66)[0].kinkS == doctest::Approx(1.25));
    CHECK_FALSE(loaded->at(66)[0].isBeating);

    Targets all;
    all[60] = z;
    all[66]["tiefe_db_2"] = TargetQuantity{Scale::Decibel, {7.5, 11}, Tolerance{Scale::Decibel, 1.25, 0.5, 10, 11}};
    all[66]["leer"] = TargetQuantity{};  // without a target: not written
    REQUIRE(writeTargets(folder / "ziel.txt", all));
    const std::optional<Targets> zg = readTargets(folder / "ziel.txt");
    REQUIRE(zg.has_value());
    REQUIRE(zg->size() == 2);
    CHECK(zg->at(60).size() == z.size());
    CHECK(zg->at(60).at("t60_spaet").scale == Scale::Factor);
    CHECK(zg->at(60).at("t60_spaet").target.value == doctest::Approx(z.at("t60_spaet").target.value));
    CHECK(zg->at(60).at("t60_spaet").tolerance.channels == doctest::Approx(z.at("t60_spaet").tolerance.channels));
    REQUIRE(zg->at(66).size() == 1);
    CHECK(zg->at(66).at("tiefe_db_2").target.value == doctest::Approx(7.5));
    CHECK(zg->at(66).at("tiefe_db_2").target.count == 11);
    CHECK(zg->at(66).at("tiefe_db_2").tolerance.value() == doctest::Approx(1.25));
    CHECK(zg->at(66).at("tiefe_db_2").tolerance.channelPairs == 11);
    std::filesystem::remove_all(folder);
}

TEST_CASE("Loop Salamander 7.5.8 bundled structure; target and tolerance (ZF1 a; ZF3 a; ZF4 a)")
{
    const std::optional<Structures> structures = readStructure(kStructureFile);
    REQUIRE_MESSAGE(structures.has_value(), "werte/salamander_struktur.txt not found — start the test exe from the project root");
    const std::optional<Targets> targets = readTargets(kTargetFile);
    REQUIRE_MESSAGE(targets.has_value(), "werte/salamander_ziel.txt not found — start the test exe from the project root");
    REQUIRE(structures->size() == salamanderKeys().size());
    REQUIRE(targets->size() == salamanderKeys().size());

    // the structure: per key at least one partial with a range; kink and beating are carried by the majority
    int partials = 0, withKink = 0, withBeating = 0;
    for (const auto& [midi, tone] : *structures)
    {
        CAPTURE(midi);
        int present = 0;
        for (const PartialStructure& s : tone)
        {
            if (!s.present) continue;
            ++present;
            CHECK(s.to > s.from);
            CHECK(s.layers >= 1);
            CHECK(s.layers <= kLayers - kCurvesFromLayer + 1);
            if (s.kink)
            {
                ++withKink;
                CHECK(2 * s.withKink >= s.layers);
                CHECK(s.kinkS > 0.01 * static_cast<double>(s.from));
                CHECK(s.kinkS < 0.01 * static_cast<double>(s.to));
            }
            if (s.isBeating)
            {
                ++withBeating;
                CHECK(2 * s.withBeating >= s.layers);
                CHECK(s.beatingHz > 0.0);
                CHECK(s.beatingHz <= 8.0);
            }
        }
        CHECK(present >= 1);
        partials += present;
    }
    MESSAGE("Structure: " << partials << " partials with a range, " << withKink << " with a kink, " << withBeating << " with beating");

    // Target and tolerance per quantity: scale like `structureQuantities`, finite; the report
    std::vector<std::string> names;
    for (const auto& [midi, per] : *targets)
        for (const auto& [name, z] : per)
            if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    std::ostringstream report;
    report << std::fixed << std::setprecision(3)
            << "Ziel und Toleranz (ZF4 a): Groesse | Skala | Tasten | Median Ziel | Median Toleranz | kleinste | groesste | "
               "Kanaele groesser an | Toleranz >= Wert bzw. Faktor 2 an\n";
    for (const std::string& name : names)
    {
        std::vector<double> target, tol;
        int channelsMore = 0, farEnd = 0;
        const char* scale = "";
        for (const auto& [midi, per] : *targets)
        {
            const auto it = per.find(name);
            if (it == per.end()) continue;
            const TargetQuantity& z = it->second;
            CAPTURE(midi);
            CAPTURE(name);
            scale = scaleName(z.scale);
            CHECK(z.scale == z.tolerance.scale);
            CHECK(z.target.count >= 1);
            CHECK(z.target.count <= kLayers - kCurvesFromLayer + 1);
            CHECK(std::isfinite(z.target.value));
            CHECK(std::isfinite(z.tolerance.value()));
            CHECK(z.tolerance.value() >= 0.0);
            if (z.scale == Scale::Factor) CHECK(z.target.value > 0.0);
            target.push_back(z.target.value);
            tol.push_back(z.tolerance.value());
            channelsMore += z.tolerance.channels > z.tolerance.layers ? 1 : 0;
            const double marker = z.scale == Scale::Factor ? std::log(2.0) : std::abs(z.target.value);
            farEnd += marker > 0.0 && z.tolerance.value() >= marker ? 1 : 0;
        }
        std::sort(tol.begin(), tol.end());
        report << name << " | " << scale << " | " << tol.size() << " | " << detail::medianValue(target).value << " | " << tol[tol.size() / 2] << " | "
                << tol.front() << " | " << tol.back() << " | " << channelsMore << " | " << farEnd << '\n';
    }
    MESSAGE(report.str());
    for (const auto& [midi, per] : *targets)
    {
        CAPTURE(midi);
        // the whole tone down to -20 dB and the first stage of partial 1 or 2 carry a target at every key
        CHECK(per.count("huelle_20_s") > 0);
        CHECK((per.count("vorwaerts_t60") > 0 || per.count("vorwaerts_t60_2") > 0));
    }
}
