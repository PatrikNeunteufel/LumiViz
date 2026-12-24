/**
 ****************************************************************************************
 * @file   test_LoopBodyTube.cpp
 * @brief  Stage 34k-5: the air of the cavity as a tube along y (decisions by Patrik S214 / S215: KQ59 a, KQ61 a to
 *         KQ65 a; harp report §22–§23)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without audio, without engine, without a Qt application (the build plan is read from the working folder).
 *
 * - The tube modes of a tube of constant cross section against n c / (2 L), the normalization Σ S ψ² Δy = V.
 * - The tube without longitudinal modes is the single pressure: the same modes as `coupleAirCavity`; two openings give a
 *   mode of frequency 0 (flow without pressure), which is dropped.
 * - The build plan: `cavity.kind` and `cavity.tube` always written, round trip, version 9 reads as a single
 *   pressure, an unknown kind makes the file unreadable; the check (cross sections, volume, openings inside the tube).
 * - KQ71 a (S218): the openings from their geometry — the area integrals, the mass matrix (wall, free), the
 *   Q factor of a Helmholtz resonator from the radiation (ω M / R), the inner loss from a measured Q factor;
 *   build plan version 11 (`openingModel`, `surroundings`, `innerLoss`, per opening `length`) in the round trip.
 * - KQ71 a (replaces KQ64 a): the air of the bundled harp with rigid walls against Bell 1988 ch. 4 (box A in
 *   sand; Fig. 4.8, 4.11–4.15, read from the page image S215 / S216): all 36 frequencies (six states) to 3 %, rms below
 *   6.5 %; the twelve Q factors to a factor of 1.5; the Helmholtz mode with all openings at 190 ± 3 Hz without a fitted
 *   value, and its falloff towards the treble (Bell about 18 dB from 10 to 120 cm, to 3 dB). What lies above that is
 *   listed as a known deviation with its value — red if it grows or disappears (cause open, harp report §24.2).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/AirCavity.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

constexpr double kPi = std::numbers::pi;

/// A hole for `AirCavityQuantities` by hand: area, effective length, place lengthwise.
kp::HoleAir hole(double y, double area, double length)
{
    kp::HoleAir l;
    l.center = {0.0, y};
    l.area = area;
    l.length = length;
    l.share = 1.0;
    l.free = true;
    return l;
}

/// A straight tube: cross section 0.01 m², length 1 m, volume 0.01 m³.
kp::Tube even()
{
    kp::Tube r;
    r.crossSections = {{0.0, 0.01}, {1.0, 0.01}};
    r.qFactor = 30.0;
    return r;
}

/// The pressure along the mode at position y.
double pressureAt(const kp::AirCavityMode& m, const kp::TubeModes& r, double y)
{
    const auto z = static_cast<std::size_t>(r.sectionAt(y));
    double p = 0.0;
    for (std::size_t j = 0; j < m.pressure.size(); ++j) p += m.pressure[j] * r.psi[j][z];
    return p;
}

/// The Q factor of an air mode with rigid walls (KQ63 a; KQ71 a: radiation and inner loss).
double qFactorOf(const kp::AirCavityMode& m)
{
    return 1.0 / m.airLoss;
}

}  // namespace

TEST_CASE("Loop body KQ59 Tube of equal cross-section against n c / 2 L")
{
    const kp::TubeModes r = kp::tubeModes(even(), 0.01, 340.0, 2000.0);
    REQUIRE(r.complete);
    REQUIRE(r.sections >= kp::kTubeSectionsMin);
    CHECK(r.omega[0] == 0.0);
    // up to 2 kHz: 170, 340, ..., 1870 Hz — eleven modes above the zeroth
    REQUIRE(r.omega.size() == 12);
    for (std::size_t j = 1; j < r.omega.size(); ++j)
    {
        CAPTURE(j);
        // finite volumes with 20 sections per wavelength at the limit: about 0.4 % too low there
        CHECK(r.hz(j) == doctest::Approx(170.0 * static_cast<double>(j)).epsilon(0.005));
        CHECK(r.hz(j) <= 170.0 * static_cast<double>(j));
        double norm = 0.0;
        for (int z = 0; z < r.sections; ++z)
            norm += r.area[static_cast<std::size_t>(z)] * r.step * r.psi[j][static_cast<std::size_t>(z)] * r.psi[j][static_cast<std::size_t>(z)];
        CHECK(norm == doctest::Approx(0.01).epsilon(1e-9));
        CHECK(r.psi[j][0] > 0.0);
        // cos(j π y / L): j zeros lengthwise
        int changes = 0;
        for (int z = 1; z < r.sections; ++z)
            changes += (r.psi[j][static_cast<std::size_t>(z)] > 0.0) != (r.psi[j][static_cast<std::size_t>(z - 1)] > 0.0) ? 1 : 0;
        CHECK(changes == static_cast<int>(j));
    }
    for (const double v : r.psi[0]) CHECK(v == 1.0);
}

TEST_CASE("Loop body KQ59 Tube without longitudinal modes like one pressure")
{
    // one hole, two plate modes with volume: the tube with j = 0 only is the single pressure from `coupleAirCavity`
    const double density = 1.2, speedOfSound = 343.0, volumeM3 = 0.01;
    kp::AirCavityQuantities g;
    g.alpha = density * speedOfSound * speedOfSound / volumeM3;
    g.holes = {hole(0.4, 0.005, 0.03)};
    g.acousticMass = density * 0.03 / 0.005;
    kp::TubeModes r = kp::tubeModes(even(), volumeM3, speedOfSound, 2000.0);
    r.omega.resize(1);
    r.psi.resize(1);
    const std::vector<double> hz = {150.0, 320.0};
    std::vector<std::vector<double>> longitudinal(2, std::vector<double>(static_cast<std::size_t>(r.sections), 0.0));
    longitudinal[0][3] = 0.004;   // the volume anywhere lengthwise — with ψ_0 = 1 only the sum counts
    longitudinal[0][40] = 0.002;
    longitudinal[1][10] = -0.003;
    const auto tube = kp::coupleTube(hz, longitudinal, g, r, density);
    const auto one = kp::coupleAirCavity(hz, {0.006, -0.003}, g);
    REQUIRE(tube.size() == one.size());
    for (std::size_t m = 0; m < tube.size(); ++m)
    {
        CAPTURE(m);
        CHECK(tube[m].frequencyHz == doctest::Approx(one[m].frequencyHz).epsilon(1e-9));
        CHECK(tube[m].airShare == doctest::Approx(one[m].airShare).epsilon(1e-9));
        CHECK(tube[m].tubeShare == 0.0);
        CHECK(std::abs(tube[m].opening) == doctest::Approx(std::abs(one[m].opening)).epsilon(1e-9));
    }

    // two openings on the single pressure: air that flows in through one and out through the other does not change
    // the pressure (frequency 0) — it is dropped; the others as with both merged
    kp::AirCavityQuantities two = g;
    two.holes = {hole(0.2, 0.005, 0.03), hole(0.8, 0.005, 0.03)};
    two.acousticMass = g.acousticMass / 2.0;
    const auto tube2 = kp::coupleTube(hz, longitudinal, two, r, density);
    const auto one2 = kp::coupleAirCavity(hz, {0.006, -0.003}, two);
    REQUIRE(tube2.size() == one2.size());
    for (std::size_t m = 0; m < tube2.size(); ++m) CHECK(tube2[m].frequencyHz == doctest::Approx(one2[m].frequencyHz).epsilon(1e-9));
}

TEST_CASE("Loop body KQ59 Tube in the build plan and in the file")
{
    kp::BuildPlan plan;
    plan.title = "Kasten";
    plan.plate.outline = {{-0.1, 0.0}, {0.1, 0.0}, {0.1, 1.0}, {-0.1, 1.0}};
    plan.cavity.volumeM3 = 0.01;
    plan.cavity.openings = {{{0.0, 0.5}, -0.05, 0.004, 0.01, "Test"}};
    plan.cavity.kind = kp::CavityKind::Tube;
    plan.cavity.tube = even();
    plan.cavity.tube.source = "Test";
    CHECK(plan.cavity.asTube());
    CHECK(plan.cavity.tube.volumeM3() == doctest::Approx(0.01));
    CHECK(plan.cavity.tube.areaAt(0.5) == doctest::Approx(0.01));

    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& b : kp::check(p))
            if (b.find(piece) != std::string::npos) return true;
        return false;
    };
    CHECK_FALSE(findingWith(plan, "cavity"));
    kp::BuildPlan wrongButton = plan;
    wrongButton.cavity.tube.crossSections[1].area = 0.012;  // 11 % more volume
    CHECK(findingWith(wrongButton, "cavity tube: the sections must hold the volume"));
    wrongButton = plan;
    wrongButton.cavity.tube.crossSections = {{0.0, 0.01}};
    CHECK(findingWith(wrongButton, "cavity tube: needs two sections"));
    wrongButton = plan;
    wrongButton.cavity.tube.crossSections[1].y = 0.0;
    CHECK(findingWith(wrongButton, "cavity tube: sections need ascending y"));
    wrongButton = plan;
    wrongButton.cavity.tube.qFactor = 0.0;
    CHECK(findingWith(wrongButton, "cavity tube: quality"));
    wrongButton = plan;
    wrongButton.cavity.openings[0].place.y = 1.2;
    CHECK(findingWith(wrongButton, "cavity tube: an opening lies outside"));

    // the file: `kind` and `tube` always written, round trip
    const QJsonObject json = asJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    CHECK(c.value(QStringLiteral("kind")).toString() == QStringLiteral("tube"));
    CHECK(c.value(QStringLiteral("tube")).toObject().contains(QStringLiteral("sections")));
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    const QJsonObject without = asJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject();
    CHECK(without.value(QStringLiteral("kind")).toString() == QStringLiteral("singlePressure"));
    CHECK(without.contains(QStringLiteral("tube")));
    // Version 9 without the fields: a single pressure
    QJsonObject nine = json;
    QJsonObject c9 = c;
    c9.remove(QStringLiteral("kind"));
    c9.remove(QStringLiteral("tube"));
    nine[QStringLiteral("cavity")] = c9;
    nine[QStringLiteral("version")] = 9;
    kp::BuildPlan old;
    REQUIRE(fromJson(nine, old));
    CHECK(old.cavity.kind == kp::CavityKind::SinglePressure);
    CHECK(old.cavity.tube == kp::Tube{});
    // an unknown kind: do not guess
    QJsonObject foreign = json;
    QJsonObject cf = c;
    cf[QStringLiteral("kind")] = QStringLiteral("horn");
    foreign[QStringLiteral("cavity")] = cf;
    kp::BuildPlan nothing;
    CHECK_FALSE(fromJson(foreign, nothing));
}

TEST_CASE("Loop body KQ71 The openings from their geometry: integrals; masses; radiation")
{
    // the cell with itself: ∬∬ dS dS′ / r over the unit square, closed form
    CHECK(kp::kSelfSquare == doctest::Approx(2.9732095).epsilon(1e-7));
    const auto opening = [](double y, double length, double width, double lip) {
        kp::Opening o;
        o.place = {0.0, y};
        o.area = length * width;
        o.length = length;
        o.lip = lip;
        return o;
    };
    // a square of 10 cm: the integral over the cells against 2.9732 a³ (the cells approximate the neighbors)
    {
        const std::vector<double> g = kp::openingIntegrals({opening(0.5, 0.10, 0.10, 0.0)});
        CHECK(g[0] == doctest::Approx(kp::kSelfSquare * 1e-3).epsilon(0.005));
    }
    // two small squares far apart: G_12 → A1 A2 / d
    {
        const std::vector<double> g = kp::openingIntegrals({opening(0.0, 0.01, 0.01, 0.0), opening(1.0, 0.02, 0.01, 0.0)});
        CHECK(g[1] == doctest::Approx(1e-4 * 2e-4 / 1.0).epsilon(1e-4));
        CHECK(g[1] == g[2]);
    }
    // the masses: own correction inside and outside, neighbors in the wall in full, free half and outside 0.72
    {
        const double rho = 1.2;
        const std::vector<kp::Opening> openings = {opening(0.2, 0.16, 0.05, 0.015), opening(0.42, 0.18, 0.05, 0.012)};
        const std::vector<double> g = kp::openingIntegrals(openings);
        const std::vector<double> wall = kp::openingMasses(openings, kp::OpeningEnvironment::Wall, rho);
        const std::vector<double> free = kp::openingMasses(openings, kp::OpeningEnvironment::Free, rho);
        for (std::size_t i = 0; i < 2; ++i)
        {
            const double own = rho * g[i * 2 + i] / (2.0 * kPi * openings[i].area * openings[i].area);
            CHECK(wall[i * 2 + i] == doctest::Approx(rho * openings[i].lip / openings[i].area + 2.0 * own));
            CHECK(free[i * 2 + i] == doctest::Approx(rho * openings[i].lip / openings[i].area + 1.72 * own));
            // the own outer correction of a rectangle of 16 x 5 cm in radii of the circle of equal area: below
            // 0.85 (circle), the harp report §24.2 gives 0.71–0.80 for the openings of the harp
            const double r = std::sqrt(openings[i].area / kPi);
            CHECK(own * openings[i].area / rho / r > 0.6);
            CHECK(own * openings[i].area / rho / r < 0.85);
        }
        CHECK(wall[1] == doctest::Approx(rho * g[1] / (2.0 * kPi * openings[0].area * openings[1].area)));
        CHECK(free[1] == doctest::Approx(0.5 * wall[1]));
        CHECK(wall[1] == wall[2]);
    }

    // a Helmholtz resonator with one opening (only j = 0): the Q factor from the radiation is ω M / R with
    // R = ρ c k² / 2π (wall), free twice that; without inner loss
    {
        const kp::Air air;
        kp::BuildPlan plan;
        plan.plate.outline = {{-0.1, 0.0}, {0.1, 0.0}, {0.1, 1.0}, {-0.1, 1.0}};
        plan.cavity.volumeM3 = 0.01;
        plan.cavity.kind = kp::CavityKind::Tube;
        plan.cavity.tube = even();
        plan.cavity.openings = {opening(0.5, 0.08, 0.05, 0.01)};
        plan.cavity.model = kp::OpeningModel::Geometry;
        plan.cavity.inner = {{0}, {{100.0, 50.0}}, "Test"};
        kp::TubeModes r = kp::tubeModes(plan.cavity.tube, plan.cavity.volumeM3, air.speedOfSound, 2000.0);
        r.omega.resize(1);
        r.psi.resize(1);
        for (const kp::OpeningEnvironment u : {kp::OpeningEnvironment::Wall, kp::OpeningEnvironment::Free})
        {
            plan.cavity.environment = u;
            kp::AirCavityQuantities g = kp::airCavityQuantities(plan, air.density, air.speedOfSound);
            REQUIRE(g.geometry);
            REQUIRE(g.masses.size() == 1);
            CHECK(g.holes[0].field == doctest::Approx(u == kp::OpeningEnvironment::Wall ? std::sqrt(2.0) : 1.0));
            const auto modes = kp::coupleTube({}, {}, g, r, air.density);
            REQUIRE(modes.size() == 1);
            const double f = modes[0].frequencyHz;
            CHECK(f == doctest::Approx(std::sqrt(g.alpha / g.masses[0]) / (2.0 * kPi)).epsilon(1e-9));
            const double k = 2.0 * kPi * f / air.speedOfSound;
            const double resistance = (u == kp::OpeningEnvironment::Wall ? 1.0 : 0.5) * air.density * air.speedOfSound * k * k / (2.0 * kPi);
            CHECK(modes[0].airShare == doctest::Approx(1.0));
            CHECK(1.0 / modes[0].airLoss == doctest::Approx(2.0 * kPi * f * g.masses[0] / resistance).epsilon(1e-9));
            // the inner loss: the measured Q factor 50 at 100 Hz minus the radiation at the mode
            const kp::AirCavityQuantities withInner = kp::tubeQuantities(plan, air, r);
            REQUIRE(withInner.innerHz.size() == 1);
            CHECK(withInner.innerReciprocal[0] == doctest::Approx(std::max(0.0, 1.0 / 50.0 - modes[0].airLoss)));
            CHECK(withInner.innerAt(30.0) == withInner.innerReciprocal[0]);
            CHECK(withInner.innerAt(3000.0) == withInner.innerReciprocal[0]);
            const auto withLoss = kp::coupleTube({}, {}, withInner, r, air.density);
            CHECK(withLoss[0].airLoss == doctest::Approx(modes[0].airLoss + withInner.innerReciprocal[0]));
        }
    }
    // the table of the inner loss: linear over f, held at the ends
    {
        kp::AirCavityQuantities g;
        g.innerHz = {100.0, 300.0};
        g.innerReciprocal = {0.1, 0.02};
        CHECK(g.innerAt(50.0) == 0.1);
        CHECK(g.innerAt(200.0) == doctest::Approx(0.06));
        CHECK(g.innerAt(400.0) == 0.02);
        CHECK(kp::AirCavityQuantities{}.innerAt(200.0) == 0.0);
    }
}

TEST_CASE("Loop body KQ71 The openings from their geometry in the build plan and in the file")
{
    kp::BuildPlan plan;
    plan.title = "Kasten";
    plan.plate.outline = {{-0.1, 0.0}, {0.1, 0.0}, {0.1, 1.0}, {-0.1, 1.0}};
    plan.cavity.volumeM3 = 0.01;
    plan.cavity.openings = {{{0.0, 0.3}, -0.05, 0.004, 0.01, "Test", 0.08}, {{0.0, 0.7}, -0.05, 0.003, 0.01, "Test", 0.06}};
    plan.cavity.kind = kp::CavityKind::Tube;
    plan.cavity.tube = even();
    plan.cavity.model = kp::OpeningModel::Geometry;
    plan.cavity.environment = kp::OpeningEnvironment::Free;
    plan.cavity.inner = {{1}, {{80.0, 10.0}, {300.0, 20.0}}, "Test"};
    CHECK(plan.cavity.fromGeometry());

    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& b : kp::check(p))
            if (b.find(piece) != std::string::npos) return true;
        return false;
    };
    CHECK_FALSE(findingWith(plan, "cavity"));
    kp::BuildPlan wrongButton = plan;
    wrongButton.cavity.kind = kp::CavityKind::SinglePressure;
    CHECK(findingWith(wrongButton, "the opening model 'geometry' needs a tube"));
    wrongButton = plan;
    wrongButton.plate.holes = {{{-0.02, 0.4}, {0.02, 0.4}, {0.02, 0.44}, {-0.02, 0.44}}};
    CHECK(findingWith(wrongButton, "takes no holes in the plate"));
    wrongButton = plan;
    wrongButton.cavity.openings[1].length = 0.0;
    CHECK(findingWith(wrongButton, "needs the length of each opening"));
    wrongButton = plan;
    wrongButton.cavity.openings[1].length = -0.1;
    CHECK(findingWith(wrongButton, "the length of an opening must not be negative"));
    wrongButton = plan;
    wrongButton.cavity.inner.open = {2};
    CHECK(findingWith(wrongButton, "an open opening does not exist"));
    wrongButton = plan;
    wrongButton.cavity.inner.points = {};
    CHECK(findingWith(wrongButton, "needs open openings and measured points"));
    wrongButton = plan;
    wrongButton.cavity.inner.points[1].hz = 50.0;
    CHECK(findingWith(wrongButton, "points need ascending frequency"));

    // the file: everything always written, round trip
    const QJsonObject json = asJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    CHECK(c.value(QStringLiteral("openingModel")).toString() == QStringLiteral("geometry"));
    CHECK(c.value(QStringLiteral("surroundings")).toString() == QStringLiteral("free"));
    CHECK(c.value(QStringLiteral("innerLoss")).toObject().value(QStringLiteral("points")).toArray().size() == 2);
    CHECK(c.value(QStringLiteral("openings")).toArray().at(0).toObject().value(QStringLiteral("length")).toDouble() == 0.08);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    const QJsonObject without = asJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject();
    CHECK(without.value(QStringLiteral("openingModel")).toString() == QStringLiteral("endCorrection"));
    CHECK(without.value(QStringLiteral("surroundings")).toString() == QStringLiteral("wall"));
    CHECK(without.contains(QStringLiteral("innerLoss")));
    // Version 10 without the fields: mouth correction and Q factors, length 0
    QJsonObject ten = json;
    QJsonObject c10 = c;
    c10.remove(QStringLiteral("openingModel"));
    c10.remove(QStringLiteral("surroundings"));
    c10.remove(QStringLiteral("innerLoss"));
    QJsonArray openings10;
    for (const QJsonValue& v : c.value(QStringLiteral("openings")).toArray())
    {
        QJsonObject o = v.toObject();
        o.remove(QStringLiteral("length"));
        openings10.append(o);
    }
    c10[QStringLiteral("openings")] = openings10;
    ten[QStringLiteral("cavity")] = c10;
    ten[QStringLiteral("version")] = 10;
    kp::BuildPlan old;
    REQUIRE(fromJson(ten, old));
    CHECK(old.cavity.model == kp::OpeningModel::MouthOpening);
    CHECK(old.cavity.environment == kp::OpeningEnvironment::Wall);
    CHECK(old.cavity.inner == kp::InnerLoss{});
    CHECK(old.cavity.openings[0].length == 0.0);
    // unknown values: do not guess
    for (const char* field : {"openingModel", "surroundings"})
    {
        QJsonObject foreign = json;
        QJsonObject cf = c;
        cf[QLatin1String(field)] = QStringLiteral("baffle");
        foreign[QStringLiteral("cavity")] = cf;
        kp::BuildPlan nothing;
        CHECK_FALSE(fromJson(foreign, nothing));
    }
}

TEST_CASE("Loop body KQ71 The air of the bundled harp against Bell 1988 chap. 4")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/concert_harp") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    REQUIRE(kp::check(plan).empty());
    REQUIRE(plan.cavity.asTube());
    REQUIRE(plan.cavity.openings.size() == 6);
    // KQ61 a: cross section ~ width² (Bell Fig. 2.7), set to Bell's 27 l; KQ71 a: the openings from their geometry
    // as pistons in the wall, the inner loss from Bell's Q factors with only opening 6 open
    CHECK(plan.cavity.tube.volumeM3() == doctest::Approx(0.027).epsilon(1e-6));
    CHECK(plan.cavity.fromGeometry());
    CHECK(plan.cavity.environment == kp::OpeningEnvironment::Wall);
    CHECK(plan.cavity.inner.open == std::vector<int>{5});
    CHECK(plan.cavity.inner.points.size() == 6);
    for (const kp::Opening& o : plan.cavity.openings) CHECK(o.length > 0.1);
    CHECK_FALSE(plan.cavity.tube.source.empty());
    CHECK_FALSE(plan.cavity.inner.source.empty());

    const kp::Air air;
    const kp::TubeModes r = kp::tubeModes(plan.cavity.tube, plan.cavity.volumeM3, air.speedOfSound, 5000.0);
    REQUIRE(r.complete);
    MESSAGE("tube: ", r.sections, " sections, ", r.omega.size() - 1, " longitudinal modes up to 5 kHz");
    CHECK(r.omega.size() - 1 >= 30);
    const kp::AirCavityQuantities gAll = kp::tubeQuantities(plan, air, r);
    REQUIRE(gAll.geometry);
    REQUIRE(gAll.innerHz.size() == 6);
    {
        // the inner loss: Bell's Q factors with only opening 6 open, without its radiation (probe S218: Q 11.0 / 10.8 /
        // 12.7 / 24.8 / 32.1 / 38.0)
        std::string row;
        for (std::size_t i = 0; i < gAll.innerHz.size(); ++i)
        {
            CHECK(gAll.innerReciprocal[i] > 0.0);
            CHECK(1.0 / gAll.innerReciprocal[i] > plan.cavity.inner.points[i].q);
            CHECK(1.0 / gAll.innerReciprocal[i] < 1.15 * plan.cavity.inner.points[i].q);
            row += " " + std::to_string(std::lround(10.0 / gAll.innerReciprocal[i]) / 10.0).substr(0, 4);
        }
        MESSAGE("inner loss, Q:", row);
    }

    // rigid walls: no plate modes; per state the open openings with the table of the inner loss
    const auto airModes = [&](const std::vector<int>& open) {
        kp::BuildPlan p = plan;
        p.cavity.openings.clear();
        for (const int i : open) p.cavity.openings.push_back(plan.cavity.openings[static_cast<std::size_t>(i)]);
        p.cavity.inner.open = {0};
        kp::AirCavityQuantities g = kp::airCavityQuantities(p, air.density, air.speedOfSound);
        g.innerHz = gAll.innerHz;
        g.innerReciprocal = gAll.innerReciprocal;
        std::vector<kp::AirCavityMode> m = kp::coupleTube({}, {}, g, r, air.density);
        m.erase(std::remove_if(m.begin(), m.end(), [](const kp::AirCavityMode& x) { return x.frequencyHz < 20.0; }), m.end());
        return m;
    };

    struct Target
    {
        const char* name;
        double hz, q;
        double knownPlacementDeviation = 0.0;   // known deviation of the frequency in % (0: within the threshold of 3 %)
        double knownQFactorDeviation = 0.0;  // known deviation of the Q factor as a ratio (0: within the threshold of 1.5)
    };
    // Bell Fig. 4.8, 4.11-4.15 (read from the page image S216, harp report §24.1): the openings opened one after
    // the other from the treble, per state Helmholtz and A1-A5; Q factors only for "6" and "all" (q 0: none)
    // known deviations (probe S218, wall): frequencies outside 3 % with their value
    const std::vector<std::pair<std::vector<int>, std::vector<Target>>> states = {
        {{5},
         {{"6: H", 75.0, 10.0, -4.4}, {"6: A1", 168.0, 10.0}, {"6: A2", 283.0, 12.0}, {"6: A3", 414.0, 23.0}, {"6: A4", 545.0, 30.0},
          {"6: A5", 680.0, 36.0, -3.2}}},
        {{4, 5},
         {{"5-6: H", 92.5, 0.0, 3.8}, {"5-6: A1", 220.0, 0.0}, {"5-6: A2", 364.0, 0.0}, {"5-6: A3", 474.0, 0.0, -3.3},
          {"5-6: A4", 593.0, 0.0, -9.9}, {"5-6: A5", 691.0, 0.0, -4.4}}},
        {{3, 4, 5},
         {{"4-6: H", 100.0, 0.0, 11.5}, {"4-6: A1", 250.0, 0.0, 6.2}, {"4-6: A2", 400.0, 0.0}, {"4-6: A3", 490.0, 0.0, -6.0},
          {"4-6: A4", 600.0, 0.0, -7.2}, {"4-6: A5", 690.0, 0.0, -4.3}}},
        {{2, 3, 4, 5},
         {{"3-6: H", 123.0, 0.0, 6.7}, {"3-6: A1", 290.0, 0.0, 4.7}, {"3-6: A2", 403.0, 0.0}, {"3-6: A3", 507.0, 0.0, -6.8},
          {"3-6: A4", 617.0, 0.0, -8.5}, {"3-6: A5", 707.0, 0.0, -6.0}}},
        {{1, 2, 3, 4, 5},
         {{"2-6: H", 164.0, 0.0}, {"2-6: A1", 277.0, 0.0, 13.3}, {"2-6: A2", 422.0, 0.0, -3.7}, {"2-6: A3", 520.0, 0.0, -8.1},
          {"2-6: A4", 610.0, 0.0, -7.5}, {"2-6: A5", 717.0, 0.0, -6.5}}},
        {{0, 1, 2, 3, 4, 5},
         {{"alle: H", 190.0, 6.0}, {"alle: A1", 292.0, 6.0, 8.2}, {"alle: A2", 423.0, 7.0, -3.8}, {"alle: A3", 530.0, 10.0, -9.5},
          {"alle: A4", 620.0, 15.0, -8.1}, {"alle: A5", 720.0, 30.0, -6.1}}},
    };
    std::vector<kp::AirCavityMode> six, all;
    double sum = 0.0;
    for (const auto& [open, targets] : states)
    {
        const std::vector<kp::AirCavityMode> modes = airModes(open);
        REQUIRE(modes.size() >= 6);
        if (open.size() == 1) six = modes;
        if (open.size() == 6) all = modes;
        std::string row;
        for (std::size_t i = 0; i < 6; ++i)
        {
            const kp::AirCavityMode& m = modes[i];
            const Target& z = targets[i];
            const double placement = 100.0 * (m.frequencyHz / z.hz - 1.0);
            sum += placement * placement;
            const double qFactor = qFactorOf(m);
            const double ratio = z.q > 0.0 ? std::max(qFactor / z.q, z.q / qFactor) : 1.0;
            // the assignment by the number of sign changes of the pressure lengthwise (Helmholtz 0, A1 1, ...)
            int changes = 0;
            double previous = pressureAt(m, r, 0.0);
            for (double y = 0.01; y <= 1.31; y += 0.01)
            {
                const double p = pressureAt(m, r, y);
                changes += (p > 0.0) != (previous > 0.0) ? 1 : 0;
                previous = p;
            }
            CAPTURE(z.name);
            CAPTURE(m.frequencyHz);
            CAPTURE(qFactor);
            CHECK(changes == static_cast<int>(i));
            if (z.knownPlacementDeviation == 0.0)
                CHECK(std::abs(placement) <= 3.0);
            else
            {
                CHECK(std::abs(placement) > 3.0);
                CHECK(std::abs(placement - z.knownPlacementDeviation) < 1.0);
            }
            if (z.knownQFactorDeviation == 0.0)
                CHECK(ratio <= 1.5);
            else
            {
                CHECK(ratio > 1.5);
                CHECK(std::abs(qFactor / z.q - z.knownQFactorDeviation) < 0.15);
            }
            row += std::string(" ") + z.name + " " + std::to_string(std::lround(10.0 * m.frequencyHz) / 10.0).substr(0, 5) + " Hz (" +
                     std::to_string(std::lround(10.0 * placement) / 10.0).substr(0, 5) + " %)" +
                     (z.q > 0.0 ? " Q " + std::to_string(std::lround(10.0 * qFactor) / 10.0).substr(0, 4) : std::string()) + ";";
        }
        MESSAGE(row);
    }
    // the 36 frequencies together (probe S218, wall: rms 6.1 %; as built in S215 with mouth 1.83: 7.2 %)
    const double rms = std::sqrt(sum / 36.0);
    MESSAGE("36 placements against Bell: rms ", rms, " %");
    CHECK(rms < 6.5);
    // with only opening 6 open every mode carries Bell's Q factor (the inner loss is set on them; the table lies
    // at Bell's frequencies, the modes a few percent beside them)
    for (std::size_t i = 0; i < 6; ++i)
    {
        CAPTURE(i);
        CHECK(qFactorOf(six[i]) == doctest::Approx(states[0].second[i].q).epsilon(0.1));
    }

    // KQ60 a: the Helmholtz mode with all openings at 190 ± 3 Hz (Bell p. 85, Fig. 4.8 vi), without a fitted value
    CHECK(std::abs(all[0].frequencyHz - 190.0) <= 3.0);
    // its pressure falls towards the treble (Bell Fig. 4.8 vi: about 18 dB from 10 to 120 cm); with opening 6 alone it
    // rises
    const double falloff = 20.0 * std::log10(std::abs(pressureAt(all[0], r, 0.1) / pressureAt(all[0], r, 1.2)));
    const double rise = 20.0 * std::log10(std::abs(pressureAt(six[0], r, 1.2) / pressureAt(six[0], r, 0.1)));
    MESSAGE("Helmholtz all open: falloff 10 -> 120 cm ", falloff, " dB (Bell about 18); opening 6 alone: rise ", rise, " dB");
    CHECK(std::abs(falloff - 18.0) <= 3.0);
    CHECK(rise > 0.0);
}
