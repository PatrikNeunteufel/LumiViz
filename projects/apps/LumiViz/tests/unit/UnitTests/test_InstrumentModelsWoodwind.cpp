/**
 ****************************************************************************************
 * @file   test_InstrumentModelsWoodwind.cpp
 * @brief  Stages 37-2, 37-3: tone holes in the bore (`InstrumentModels/common/Tube`) and the bores of clarinet, oboe, bassoon and
 *         the saxophones (`InstrumentModels/woodwind/Bores`); docs/modellierung/rohrblatt-rohr/2026-12-30_S325_tonloecher_griffe.md,
 *         …/2026-12-30_S325_loecher_saxophon_fagott.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. The input impedance is compared with the same formulas written a second time in
 * Python (`proben/2026-12-30_S325_tonloch_bezug.py`); physics that holds without a reference: reciprocity, a closed hole as a
 * volume, the balance of power without wall losses. The tuning per fingering guards the tables and the fingerings.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/woodwind/Bores.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

constexpr double kPi = std::numbers::pi;

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// The bore with the holes of these names open.
Bore openHoles(const wood::Woodwind& w, const std::vector<std::string>& names)
{
    wood::Fingering f;
    for (std::size_t i = 0; i < w.holeNames.size(); ++i)
        if (std::find(names.begin(), names.end(), w.holeNames[i]) != names.end()) f.open.push_back(static_cast<int>(i));
    REQUIRE(f.open.size() == names.size());
    return fingeredBore(w, f);
}

/// The deviation of every fingering from equal temperament in the played air [cents].
std::vector<double> tuning(const wood::Woodwind& w, double fromHz)
{
    const Air air = airAt(26.85);
    std::vector<double> out;
    for (const wood::Fingering& f : w.fingerings)
    {
        const Bore b = fingeredBore(w, f);
        const auto m = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, fromHz, 2000.0, 2.0,
                                          static_cast<std::size_t>(f.resonance));
        REQUIRE(m.size() >= static_cast<std::size_t>(f.resonance));
        out.push_back(cents(m[static_cast<std::size_t>(f.resonance - 1)].hz, keyHz(f.key)));
    }
    return out;
}

}  // namespace

TEST_CASE("InstrumentModels 37-2 tone hole: the matrix is reciprocal, a small closed hole is a volume")
{
    const Air air = airAt(26.85);
    ToneHole h;
    h.radiusM = 0.004;
    h.chimneyM = 0.007;
    h.outerRadiusM = 0.0144;
    for (const bool open : {false, true})
        for (const double hz : {100.0, 700.0, 3000.0})
        {
            h.open = open;
            const ChainMatrix m = toneHoleMatrix(h, 0.0074, hz, air);
            const Complex det = m.a * m.d - m.b * m.c;
            CAPTURE(open);
            CAPTURE(hz);
            CHECK(std::abs(det - 1.0) < 1e-12);
            CHECK(std::abs(m.a - m.d) < 1e-12);
        }
    // closed at low frequencies: the shunt admittance iωV/(ρc²), V with the matching volume h_m of Debut eq. 13
    h.open = false;
    const double d = h.radiusM / 0.0074;
    const double hm = h.radiusM * d / 8.0 * (1.0 + 0.207 * d * d * d);
    const double volume = kPi * h.radiusM * h.radiusM * (h.chimneyM + hm);
    const ChainMatrix m = toneHoleMatrix(h, 0.0074, 50.0, air, false);
    CHECK(m.c.imag() == doctest::Approx(2.0 * kPi * 50.0 * volume / (air.density * air.speedOfSound * air.speedOfSound)).epsilon(1e-3));
}

TEST_CASE("InstrumentModels 37-2 tone hole: the flange of the mouth and a pad above it lower the resonance")
{
    const Air air;
    Bore b;
    b.sections = {{0.5, 0.0074, 0.0074}};
    ToneHole h;
    h.positionM = 0.3;
    h.radiusM = 0.004;
    h.chimneyM = 0.007;
    h.open = true;
    const auto first = [&] {
        Bore x = b;
        x.holes = {h};
        return impedanceModes(x, 600.0, false, 1.0, air).front().hz;
    };
    h.outerRadiusM = 0.0144;
    const double cylinder = first();
    h.outerRadiusM = 0.0;
    const double plane = first();
    h.mouthExtraM = 0.003;
    const double pad = first();
    CHECK(cylinder > plane);
    CHECK(plane > pad);
    // the hole shortens the tube, but less than cutting it there
    CHECK(pad > cylinderPeakHz(0.5, 1, true, air));
    CHECK(cylinder < cylinderPeakHz(0.3, 1, true, air));
}

TEST_CASE("InstrumentModels 37-2 bore: a cut without a hole, a hole at a joint and the volume at the input")
{
    const Air air = airAt(26.85);
    Bore b;
    b.sections = {{0.2, 0.0074, 0.0074}, {0.3, 0.0074, 0.0074}};
    ToneHole none;
    none.positionM = 0.1;
    none.radiusM = 0.0;
    Bore cut = b;
    cut.holes = {none};
    ToneHole h;
    h.positionM = 0.2;
    h.open = true;
    Bore joint = b;
    joint.holes = {h};
    Bore whole = joint;
    whole.sections = {{0.5, 0.0074, 0.0074}};
    Bore volume = b;
    volume.inputVolumeM3 = 1e-6;
    for (const double hz : {120.0, 900.0, 2700.0})
    {
        CAPTURE(hz);
        const Complex z = inputImpedance(b, hz, air);
        CHECK(std::abs(inputImpedance(cut, hz, air) / z - 1.0) < 1e-9);
        CHECK(std::abs(inputImpedance(joint, hz, air) / inputImpedance(whole, hz, air) - 1.0) < 1e-9);
        const Complex y = 1.0 / inputImpedance(volume, hz, air) - 1.0 / z;
        CHECK(std::abs(y.real()) < 1e-9 * std::abs(y));
        CHECK(y.imag() == doctest::Approx(2.0 * kPi * hz * 1e-6 / (air.density * air.speedOfSound * air.speedOfSound)).epsilon(1e-6));
    }
    CHECK(radiusAt(wood::clarinet().bore, 0.0) == doctest::Approx(0.0074));
}

TEST_CASE("InstrumentModels 37-2 input impedance against the independent calculation in Python")
{
    struct Row
    {
        const char* name;
        const char* label;
        double hz, re, im;
    };
    // printed by proben/2026-12-30_S325_tonloch_bezug.py
    const Row rows[] = {
        {"clarinet", "all closed", 150.0, 1.409408e+07, -2.966048e+07}, {"clarinet", "all closed", 440.0, 6.546940e+06, -1.561592e+07},
        {"clarinet", "all closed", 1000.0, 2.762063e+06, -6.331297e+06}, {"clarinet", "all closed", 2500.0, 8.791173e+05, -8.617599e+05},
        {"clarinet", "written B3", 150.0, 2.085191e+05, 4.357877e+06}, {"clarinet", "written B3", 440.0, 8.678982e+04, 3.137343e+04},
        {"clarinet", "written B3", 1000.0, 3.966152e+05, 3.256456e+06}, {"clarinet", "written B3", 2500.0, 5.536548e+05, 4.731141e+05},
        {"clarinet", "written D5", 150.0, 2.486312e+05, 3.441185e+06}, {"clarinet", "written D5", 440.0, 2.362104e+05, 2.223649e+06},
        {"clarinet", "written D5", 1000.0, 2.123656e+05, -1.229056e+06}, {"clarinet", "written D5", 2500.0, 6.653177e+05, 9.828875e+05},
        {"oboe", "all closed", 150.0, 1.417805e+06, 2.017624e+07}, {"oboe", "all closed", 440.0, 1.982620e+07, 9.323434e+07},
        {"oboe", "all closed", 1000.0, 1.775681e+07, -6.827846e+07}, {"oboe", "all closed", 2500.0, 1.523699e+07, -2.910983e+07},
        {"oboe", "G4", 150.0, 9.542310e+05, 1.499696e+07}, {"oboe", "G4", 440.0, 2.063475e+07, -7.852955e+07},
        {"oboe", "G4", 1000.0, 3.753280e+06, -2.999834e+07}, {"oboe", "G4", 2500.0, 8.429746e+06, -1.944676e+07}};
    const Air air = airAt(26.85);
    const wood::Woodwind clarinet = wood::clarinet(), oboe = wood::oboe();
    for (const Row& r : rows)
    {
        const std::string label = r.label;
        const wood::Woodwind& w = std::string(r.name) == "clarinet" ? clarinet : oboe;
        const std::vector<std::string> names = label == "written B3"   ? std::vector<std::string>{"1", "2", "3", "5", "8"}
                                               : label == "written D5" ? std::vector<std::string>{"1", "2", "3", "24"}
                                               : label == "G4" ? std::vector<std::string>{"22", "21", "19", "16", "14", "13", "12"}
                                                               : std::vector<std::string>{};
        const Complex z = inputImpedance(openHoles(w, names), r.hz, air);
        const Complex ref(r.re, r.im);
        CAPTURE(label);
        CAPTURE(r.hz);
        CHECK(std::abs(z - ref) < 5e-3 * std::abs(ref));
    }
}

TEST_CASE("InstrumentModels 37-2 flows: without wall losses the power at the input leaves through the openings")
{
    const Air air = airAt(26.85);
    for (const wood::Woodwind& w : {wood::clarinet(), wood::oboe(), wood::bassoon(), wood::altoSaxophone()})
        for (const std::size_t i : {std::size_t{0}, std::size_t{4}, w.fingerings.size() - 1})
            for (const double hz : {130.0, 620.0, 1900.0})
            {
                Bore b = fingeredBore(w, w.fingerings[i]);
                b.losses = false;
                const std::string name = w.name;
                CAPTURE(name);
                CAPTURE(i);
                CAPTURE(hz);
                double out = 0.0;
                const auto flows = openingFlows(b, hz, air);
                CHECK(flows.size() == w.fingerings[i].open.size() + 1);
                for (const OpeningFlow& f : flows)
                {
                    if (f.hole < 0)
                    {
                        out += std::norm(f.flow) * terminationImpedance(b, hz, air).real();
                        continue;
                    }
                    const ToneHole& h = b.holes[static_cast<std::size_t>(f.hole)];
                    out += std::norm(f.flow) * (1.0 / toneHoleMatrix(h, radiusAt(b, h.positionM), hz, air, false).c).real();
                }
                // per Pa at the input: P = Re(1/Z) = Σ |U_i|²·R_i
                CHECK(out == doctest::Approx((1.0 / inputImpedance(b, hz, air)).real()).epsilon(1e-6));
            }
}

TEST_CASE("InstrumentModels 37-7c openings that load each other: what leaves is what goes in")
{
    const Air air = airAt(26.85);
    for (const auto& [w, key] : {std::pair{wood::altoSaxophone(), 56}, std::pair{wood::sopranoSaxophone(), 64}, std::pair{wood::clarinet(), 60}})
    {
        const std::string name = w.name;
        CAPTURE(name);
        Bore b = wood::playedBore(w, *wood::fingeringFor(w, key));
        REQUIRE(b.openingsCoupled);
        b.losses = false;
        Bore alone = b;
        alone.openingsCoupled = false;
        double worst = 0.0, worstAlone = 0.0;
        for (double hz = 150.0; hz < 1500.0; hz += 50.0)
        {
            const auto ratio = [&](const Bore& x) {
                const TubeResponse r = tubeResponse(x, hz, air);
                const double out = 0.5 * air.density * hz * radiatingFlow(r.flows, hz, air);  // at 1 m
                return 4.0 * kPi * out * out / (air.density * air.speedOfSound) / (1.0 / r.impedance).real();
            };
            worst = std::max(worst, std::abs(ratio(b) - 1.0));
            worstAlone = std::max(worstAlone, std::abs(ratio(alone) - 1.0));
        }
        CHECK(worst < 0.10);
        CHECK(worstAlone > 1.0);
    }
}

TEST_CASE("InstrumentModels 37-7c openings that load each other: impedance and flows agree, a single opening does not change")
{
    const Air air = airAt(26.85);
    const wood::Woodwind w = wood::oboe();
    Bore b = wood::playedBore(w, *wood::fingeringFor(w, 65));
    b.inputVolumeM3 = 1e-7;
    for (const double hz : {200.0, 900.0, 2500.0})
    {
        CAPTURE(hz);
        CHECK(std::abs(tubeResponse(b, hz, air).impedance / inputImpedance(b, hz, air) - 1.0) < 1e-12);
        CHECK(openingFlows(b, hz, air).size() == wood::fingeringFor(w, 65)->open.size() + 1);
        CHECK(openingFlows(b, hz, air).back().hole == -1);
    }
    for (ToneHole& h : b.holes) h.open = false;
    Bore alone = b;
    alone.openingsCoupled = false;
    CHECK(std::abs(inputImpedance(b, 600.0, air) / inputImpedance(alone, 600.0, air) - 1.0) < 1e-9);
}

TEST_CASE("InstrumentModels 37-2 radiating flow: near sources add in amplitude, distant ones in power")
{
    const Air air;
    const double hz = 100.0;
    const double wavelength = air.speedOfSound / hz;
    const Complex one(1e-3, 0.0);
    CHECK(radiatingFlow({{0, 0.0, one}, {-1, 0.0, one}}, hz, air) == doctest::Approx(2e-3).epsilon(1e-9));
    CHECK(radiatingFlow({{0, 0.0, one}, {-1, 0.0, -one}}, hz, air) < 1e-9);
    CHECK(radiatingFlow({{0, 0.0, one}, {-1, 0.5 * wavelength, one}}, hz, air) == doctest::Approx(std::sqrt(2.0) * 1e-3).epsilon(1e-6));
}

TEST_CASE("InstrumentModels 37-2 bores: holes and fingerings are complete and in order")
{
    struct Expected
    {
        wood::Woodwind w;
        std::size_t holes, fingerings;
        int from, to;
    };
    for (const Expected& e : {Expected{wood::clarinet(), 24, 33, 50, 82}, Expected{wood::oboe(), 22, 27, 58, 84},
                              Expected{wood::bassoon(), 20, 32, 34, 65}, Expected{wood::sopranoSaxophone(), 22, 32, 56, 87},
                              Expected{wood::altoSaxophone(), 22, 32, 49, 80}, Expected{wood::tenorSaxophone(), 22, 32, 44, 75}})
    {
        const std::string name = e.w.name;
        CAPTURE(name);
        CHECK(e.w.bore.holes.size() == e.holes);
        CHECK(e.w.holeNames.size() == e.holes);
        CHECK(e.w.holeKinds.size() == e.holes);
        REQUIRE(e.w.fingerings.size() == e.fingerings);
        CHECK(e.w.fingerings.front().key == e.from);
        CHECK(e.w.fingerings.back().key == e.to);
        for (std::size_t i = 0; i < e.holes; ++i)
        {
            const ToneHole& h = e.w.bore.holes[i];
            CHECK(!h.open);
            CHECK(h.positionM > 0.0);
            CHECK(h.positionM < length(e.w.bore));
            CHECK(h.radiusM < radiusAt(e.w.bore, h.positionM));
            if (i > 0) CHECK(h.positionM >= e.w.bore.holes[i - 1].positionM);
        }
        for (std::size_t i = 0; i < e.fingerings; ++i)
        {
            const wood::Fingering& f = e.w.fingerings[i];
            if (i > 0) CHECK(f.key > e.w.fingerings[i - 1].key);
            for (const int hole : f.open)
            {
                CHECK(hole >= 0);
                CHECK(hole < static_cast<int>(e.holes));
            }
            CHECK(std::adjacent_find(f.open.begin(), f.open.end()) == f.open.end());
            CHECK((f.half < 0 || std::find(f.open.begin(), f.open.end(), f.half) != f.open.end()));
            const wood::Fingering* found = wood::fingeringFor(e.w, f.key);
            REQUIRE(found != nullptr);
            CHECK(found->open == f.open);
        }
        CHECK(wood::fingeringFor(e.w, e.to + 1) == nullptr);
    }
}

TEST_CASE("InstrumentModels 37-2 bores: the tuning of every fingering")
{
    // the largest deviations of the report; a wrong hole moves a note by 50 to 200 cents
    const auto check = [](const wood::Woodwind& w, double fromHz, double low, double high) {
        const std::vector<double> t = tuning(w, fromHz);
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const std::string name = w.name;
            const int key = w.fingerings[i].key;
            CAPTURE(name);
            CAPTURE(key);
            CHECK(t[i] > low);
            CHECK(t[i] < high);
        }
    };
    check(wood::clarinet(), 60.0, -36.0, 23.0);
    // known deviation: the second register of the oboe rises to +103 cents at C6 (the reed as a volume, 37-6)
    check(wood::oboe(), 100.0, -23.0, 106.0);
    // known deviation: F4 of the bassoon lies 81 cents too high, 6 of them from the hole in the crook (RO16 a); the lip settles it
    check(wood::bassoon(), 30.0, -38.0, 82.0);
    // known deviation: written C♯6 of the saxophones lies 25 to 53 cents too high, the embouchure settles it (37-5)
    check(wood::sopranoSaxophone(), 100.0, -9.0, 40.0);
    check(wood::altoSaxophone(), 70.0, -4.0, 55.0);
    check(wood::tenorSaxophone(), 50.0, -7.0, 30.0);
}

TEST_CASE("InstrumentModels 37-3 pads: a closed pad takes power, an open hole and a tube without losses do not change")
{
    const Air air = airAt(26.85);
    ToneHole rigid;
    rigid.radiusM = 0.012;
    rigid.chimneyM = 0.004;
    ToneHole pad = rigid;
    pad.padAbsorption = 0.018;
    const auto same = [&](const ToneHole& a, const ToneHole& b, bool losses) {
        const ChainMatrix x = toneHoleMatrix(a, 0.02, 400.0, air, losses), y = toneHoleMatrix(b, 0.02, 400.0, air, losses);
        return x.a == y.a && x.b == y.b && x.c == y.c && x.d == y.d;
    };
    CHECK(!same(rigid, pad, true));
    CHECK(same(rigid, pad, false));
    // the added conductance at low impedance of the chimney: absorption·S/(ρc), below 250 Hz proportional to the frequency
    const double free = kPi * rigid.radiusM * rigid.radiusM / (air.density * air.speedOfSound);
    const auto added = [&](double hz) { return (toneHoleMatrix(pad, 0.02, hz, air).c - toneHoleMatrix(rigid, 0.02, hz, air).c).real(); };
    CHECK(added(300.0) == doctest::Approx(0.018 * free).epsilon(0.02));
    CHECK(added(125.0) == doctest::Approx(0.009 * free).epsilon(0.02));
    rigid.open = pad.open = true;
    CHECK(same(rigid, pad, true));
}

TEST_CASE("InstrumentModels 37-3 saxophones: the first two resonances of the tenor stay in tune with each other, the pads set the Q")
{
    const Air air = airAt(26.85);
    const wood::Woodwind w = wood::tenorSaxophone();
    for (std::size_t i = 0; i < 16; ++i)
    {
        const int key = w.fingerings[i].key;
        CAPTURE(key);
        const Bore b = fingeredBore(w, w.fingerings[i]);
        const auto m = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 50.0, 1500.0, 2.0, 2);
        REQUIRE(m.size() == 2);
        CHECK(m[1].hz / m[0].hz > 1.97);
        CHECK(m[1].hz / m[0].hz < 2.05);
    }
    // written B3 of the alto: Q 25 measured (Colinot 2020), 60 with rigid pads
    const wood::Woodwind alto = wood::altoSaxophone();
    Bore b = fingeredBore(alto, alto.fingerings[1]);
    const auto q = [&] { return modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(b, hz, air)); }, 70.0, 400.0, 2.0, 1).front().q; };
    CHECK(q() == doctest::Approx(31.0).epsilon(0.08));
    for (ToneHole& h : b.holes) h.padAbsorption = 0.0;
    CHECK(q() > 50.0);
}
