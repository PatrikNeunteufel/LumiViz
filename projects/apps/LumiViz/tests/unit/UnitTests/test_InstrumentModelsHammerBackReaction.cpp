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
std::shared_ptr<const lumi::core_models::Bridge> stegMitMode(double hz, double verlust = 0.015, double form = 0.3)
{
    auto steg = std::make_shared<lumi::core_models::Bridge>();
    steg->modes = {{hz, verlust, 0.0}, {5000.0, 0.02, 0.0}};
    for (int t = 21; t <= 108; ++t)
    {
        lumi::core_models::Bridge::Point p;
        p.key = t;
        p.form = {form, 0.0};
        steg->points.push_back(p);
    }
    return steg;
}

double energie(const std::vector<float>& ton, std::size_t bis)
{
    double e = 0.0;
    for (std::size_t i = 0; i < std::min(bis, ton.size()); ++i) e += static_cast<double>(ton[i]) * ton[i];
    return e;
}

}  // namespace

TEST_CASE("InstrumentModels 31i-8 Last der Saiten: jede Mode verliert Summe Z phi^2 durch omega dazu")
{
    lumi::body::Body k;
    k.bridgeKeys = {40, 60};
    lumi::body::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.015;
    m.atBridgePoint = {0.2, 0.4};
    k.modes = {m};

    lumi::body::Body ohne = k;
    lumi::body::stringUp(ohne, {});
    CHECK(ohne.modes[0].lossFactor == 0.015);
    lumi::body::stringUp(ohne, {{50, 10.0}});  // eine Taste ohne Stegpunkt zaehlt nicht
    CHECK(ohne.modes[0].lossFactor == 0.015);

    lumi::body::stringUp(k, {{40, 6.0}, {60, 8.0}});
    const double soll = 0.015 + (6.0 * 0.04 + 8.0 * 0.16) / (2.0 * std::numbers::pi * 100.0);
    CHECK(k.modes[0].lossFactor == doctest::Approx(soll).epsilon(1e-12));
    CHECK(k.modes[0].frequencyHz == 100.0);
}

TEST_CASE("InstrumentModels 31i-8 Last der Saiten: der Fluegel nennt sie, 589 kg/s ueber alle Tasten")
{
    const kh::HammerString& saite = kh::defaultHammerString();
    const lumi::core_models::CoreType* typ = lumi::core_models::cores().type(kh::kCoreName);
    REQUIRE(typ != nullptr);
    REQUIRE(static_cast<bool>(typ->stringLoadFrom));
    const std::vector<lumi::core_models::StringLoad> last = typ->stringLoadFrom(kh::valuesFrom(saite));
    REQUIRE(last.size() == 88);
    CHECK(last.front().key == 21);
    CHECK(last.back().key == 108);
    double summe = 0.0;
    for (const lumi::core_models::StringLoad& s : last) summe += s.impedance;
    CHECK(summe == doctest::Approx(589.4).epsilon(0.001));
    // E2: zwei Saiten, 14,3 g/m, 1,378 m
    CHECK(kh::stringImpedance(saite, 40) == doctest::Approx(2 * 2.0 * 0.0143 * 1.378 * 82.407).epsilon(1e-4));
    // der Umfang des Instruments begrenzt sie
    CHECK(typ->stringLoadFrom(kh::valuesFrom(saite, {}, {28, 100})).size() == 73);
}

TEST_CASE("InstrumentModels 31i-8 Rueckwirkung: der Teilton auf der Mode verliert mehr, die uebrigen kaum anders")
{
    const kh::HammerString& saite = kh::defaultHammerString();
    const auto steg = stegMitMode(164.9);
    // die Mobilitaet auf der Mode: phi^2 / (eta omega)
    CHECK(kh::mobilityRe(*steg, steg->points.front(), 164.9) ==
          doctest::Approx(0.09 / (0.015 * 2.0 * std::numbers::pi * 164.9)).epsilon(1e-9));

    const std::vector<double> b = kh::backReaction(saite, 40, *steg);  // E2: der zweite Teilton liegt bei 164,9 Hz
    REQUIRE(b.size() > 10);
    CHECK(b[1] > 5.0);
    CHECK(std::max_element(b.begin(), b.end()) - b.begin() == 1);
    for (std::size_t k = 0; k < b.size(); ++k)
        if (k != 1) CHECK(std::abs(b[k]) < 0.1 * b[1]);

    lumi::core_models::Bridge leer = *steg;
    leer.points.clear();
    CHECK(kh::backReaction(saite, 40, leer).empty());
}

TEST_CASE("InstrumentModels 31i-8 Kern: ohne Koerper wie bisher, mit ihm klingt der getroffene Teilton schneller aus")
{
    const kh::HammerCore kern(kh::defaultHammerString(), kh::PedalValues{});
    lumi::core_models::ToneJob auftrag = lumi::core_models::singleNote(40, 82.407, -12, 48000, 48000, 48000.0);
    std::vector<float> ohne, direkt, mit, nochmal;
    kern.compute(auftrag, ohne);
    kh::computeHammerTone(kern.stringIndex(), kh::strokeFrom(auftrag, kern.pedals()), direkt, auftrag.frames);
    CHECK(ohne == direkt);
    auftrag.bridge = stegMitMode(164.9);
    kern.compute(auftrag, mit);
    kern.compute(auftrag, nochmal);  // aus dem Gemerkten
    CHECK(mit == nochmal);
    REQUIRE(mit.size() == ohne.size());
    CHECK(energie(mit, 48000) < energie(ohne, 48000));
    for (const float x : mit) REQUIRE(std::isfinite(x));
}

TEST_CASE("InstrumentModels 31i-8 Moden: die Bremsung geht nie unter den inneren Verlust der Saite")
{
    kh::HammerStrike a;
    a.key = 40;
    a.hz = 82.407;
    const kh::HammerString& saite = kh::defaultHammerString();
    const auto schnellste = [&](const kh::HammerStrike& x) {
        double s = 0.0;
        const std::vector<kh::PartialModes> alle = kh::hammerPartialModes(saite, x);
        for (const kh::PlaneMode& m : alle.front().modes) s = std::max(s, -m.lambda.real());
        return s;
    };
    const double frueh = schnellste(a);
    a.braking = {3.0};
    CHECK(schnellste(a) == doctest::Approx(frueh + 3.0).epsilon(0.05));
    a.braking = {-1000.0};  // weniger als ueblich: es bleibt die zweite Stufe
    const double innen = schnellste(a);
    CHECK(innen > 0.0);
    CHECK(innen < frueh);
}
