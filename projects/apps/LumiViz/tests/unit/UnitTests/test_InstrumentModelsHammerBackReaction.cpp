/**
 * @file test_InstrumentModelsHammerRueckwirkung.cpp
 * @brief Der bespannte Boden und die Bremsung der Saite durch ihn (31i-8, LT2 a): `koerper::bespanne`, `hammer::saitenlast`,
 *        `hammer::rueckwirkung` und der Kern mit und ohne Koerper im Auftrag. Reine Rechnung, ohne Dateien.
 */
#include <doctest.h>

#include "InstrumentBody/StringLoad.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/hammer/BackReaction.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

namespace kh = lumi::core_models::hammer;

namespace
{

/// Ein Steg mit einer Mode nahe `hz` und einer weit oben (sie setzt die Grenze); alle Tasten 21 … 108 bewegen sie gleich.
std::shared_ptr<const lumi::core_models::Bridge> bridgeWithMode(double hz, double loss = 0.015, double form = 0.3)
{
    auto bridge = std::make_shared<lumi::core_models::Bridge>();
    bridge->modes = {{hz, loss, 0.0}, {5000.0, 0.02, 0.0}};
    for (int t = 21; t <= 108; ++t)
    {
        lumi::core_models::Bridge::Point p;
        p.key = t;
        p.form = {form, 0.0};
        bridge->points.push_back(p);
    }
    return bridge;
}

double energy(const std::vector<float>& tone, std::size_t to)
{
    double e = 0.0;
    for (std::size_t i = 0; i < std::min(to, tone.size()); ++i) e += static_cast<double>(tone[i]) * tone[i];
    return e;
}

}  // namespace

TEST_CASE("InstrumentModels 31i-8 Load of the strings: every mode loses sum Z phi^2 over omega in addition")
{
    lumi::body::Body k;
    k.bridgeKeys = {40, 60};
    lumi::body::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.015;
    m.atBridgePoint = {0.2, 0.4};
    k.modes = {m};

    lumi::body::Body without = k;
    lumi::body::stringUp(without, {});
    CHECK(without.modes[0].lossFactor == 0.015);
    lumi::body::stringUp(without, {{50, 10.0}});  // eine Taste ohne Stegpunkt zaehlt nicht
    CHECK(without.modes[0].lossFactor == 0.015);

    lumi::body::stringUp(k, {{40, 6.0}, {60, 8.0}});
    const double target = 0.015 + (6.0 * 0.04 + 8.0 * 0.16) / (2.0 * std::numbers::pi * 100.0);
    CHECK(k.modes[0].lossFactor == doctest::Approx(target).epsilon(1e-12));
    CHECK(k.modes[0].frequencyHz == 100.0);
}

TEST_CASE("InstrumentModels 31i-8 Load of the strings: the grand piano names it; 589 kg/s over all keys")
{
    const kh::HammerString& stringIndex = kh::defaultHammerString();
    const lumi::core_models::CoreType* type = lumi::core_models::cores().type(kh::kCoreName);
    REQUIRE(type != nullptr);
    REQUIRE(static_cast<bool>(type->stringLoadFrom));
    const std::vector<lumi::core_models::StringLoad> last = type->stringLoadFrom(kh::valuesFrom(stringIndex));
    REQUIRE(last.size() == 88);
    CHECK(last.front().key == 21);
    CHECK(last.back().key == 108);
    double sum = 0.0;
    for (const lumi::core_models::StringLoad& s : last) sum += s.impedance;
    CHECK(sum == doctest::Approx(589.4).epsilon(0.001));
    // E2: zwei Saiten, 14,3 g/m, 1,378 m
    CHECK(kh::stringImpedance(stringIndex, 40) == doctest::Approx(2 * 2.0 * 0.0143 * 1.378 * 82.407).epsilon(1e-4));
    // der Umfang des Instruments begrenzt sie
    CHECK(type->stringLoadFrom(kh::valuesFrom(stringIndex, {}, {28, 100})).size() == 73);
}

TEST_CASE("InstrumentModels 31i-8 Back reaction: the partial on the mode loses more and the others hardly differ")
{
    const kh::HammerString& stringIndex = kh::defaultHammerString();
    const auto bridge = bridgeWithMode(164.9);
    // die Mobilitaet auf der Mode: phi^2 / (eta omega)
    CHECK(kh::mobilityRe(*bridge, bridge->points.front(), 164.9) ==
          doctest::Approx(0.09 / (0.015 * 2.0 * std::numbers::pi * 164.9)).epsilon(1e-9));

    const std::vector<double> b = kh::backReaction(stringIndex, 40, *bridge);  // E2: der zweite Teilton liegt bei 164,9 Hz
    REQUIRE(b.size() > 10);
    CHECK(b[1] > 5.0);
    CHECK(std::max_element(b.begin(), b.end()) - b.begin() == 1);
    for (std::size_t k = 0; k < b.size(); ++k)
        if (k != 1) CHECK(std::abs(b[k]) < 0.1 * b[1]);

    lumi::core_models::Bridge empty = *bridge;
    empty.points.clear();
    CHECK(kh::backReaction(stringIndex, 40, empty).empty());
}

TEST_CASE("InstrumentModels 31i-8 Core: without a body as before; with it the partial that is hit decays faster")
{
    const kh::HammerCore core(kh::defaultHammerString(), kh::PedalValues{});
    lumi::core_models::ToneJob job = lumi::core_models::singleNote(40, 82.407, -12, 48000, 48000, 48000.0);
    std::vector<float> without, direct, with, again;
    core.compute(job, without);
    kh::computeHammerTone(core.stringIndex(), kh::strokeFrom(job, core.pedals()), direct, job.frames);
    CHECK(without == direct);
    job.bridge = bridgeWithMode(164.9);
    core.compute(job, with);
    core.compute(job, again);  // aus dem Gemerkten
    CHECK(with == again);
    REQUIRE(with.size() == without.size());
    CHECK(energy(with, 48000) < energy(without, 48000));
    for (const float x : with) REQUIRE(std::isfinite(x));
}

TEST_CASE("InstrumentModels 31i-8 Modes: the braking never goes below the inner loss of the string")
{
    kh::HammerStrike a;
    a.key = 40;
    a.hz = 82.407;
    const kh::HammerString& stringIndex = kh::defaultHammerString();
    const auto fastest = [&](const kh::HammerStrike& x) {
        double s = 0.0;
        const std::vector<kh::PartialModes> all = kh::hammerPartialModes(stringIndex, x);
        for (const kh::PlaneMode& m : all.front().modes) s = std::max(s, -m.lambda.real());
        return s;
    };
    const double early = fastest(a);
    a.braking = {3.0};
    CHECK(fastest(a) == doctest::Approx(early + 3.0).epsilon(0.05));
    a.braking = {-1000.0};  // weniger als ueblich: es bleibt die zweite Stufe
    const double inner = fastest(a);
    CHECK(inner > 0.0);
    CHECK(inner < early);
}
