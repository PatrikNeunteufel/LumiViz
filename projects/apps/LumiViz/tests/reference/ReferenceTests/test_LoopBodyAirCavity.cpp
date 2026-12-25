/**
 ****************************************************************************************
 * @file   test_LoopBodyAirCavity.cpp
 * @brief  Stage 34k-5: the air cavity behind the plate of the instrument body
 *         (docs/audio/Instrumente_IC_Konzept.md §6: F-K1 a, decision Patrik S196: KQ8 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application.
 *
 * - `eigenRankOne` (diagonal plus rank 1) against the dense solver of Eigen: eigenvalues, remainder,
 *   orthonormality — also with an entry without coupling and with two equal diagonal values.
 * - The closed-form solutions: Helmholtz (rigid wall), box (no hole: ω² = ω_p² + α a²), two
 *   coupled oscillators (one mode of the plate and the air in the hole), the phase of plate and air
 *   at the lower and the upper mode.
 * - The cavity from the build plan: length and mass of the air in the hole, two holes in parallel, the file
 *   (`cavity`, always written; version 3 without the block: off), the check.
 * - On a computed plate with a hole: `Evaluation::volumeM3`; a huge cavity leaves the
 *   modes of the plate as they are; a small one raises the modes with volume and leaves those without; the
 *   sum of the eigenvalues is right (trace).
 * - The bundled oud (KQ10 a, searched anew after KQ42 a–KQ45 a; from the working directory): the build plan with
 *   three holes including rosettes, bridge, cavity and six bridge points; the body with the first five modes
 *   of the instrument without the transducer of the measurement (with it they hit the peaks of Abdallah et al. 2026,
 *   Fig. 6: 139 / 203 / 280 / 362 / 385 Hz within 3 %), air and top-plate mode move the bridge, the
 *   main peak of the radiation lies at 1.5 to 2.0 times the air mode (KQ41 a).
 * - The bundled lute (KQ11 a, KQ12 a; since S232 LK1 a, LK5 a, LK6 a): the shape of the Rauwolf lute at the
 *   scale 625/677.4, eight bridge points, the rim as a torsion spring; the bridge admittance between courses 1 and 2
 *   with the load of the damped strings against the whole measured curve (Woodhouse 2021, Fig. 1; reads the curve from
 *   `docs/modellierung/gezupfte-saite/proben/`): third-octave bands 100–1000 Hz (3 dB), the peaks 132 / 277 / 341 /
 *   476 Hz in position (5 %) and height (6 dB), their widths (30 %), with the known deviations from LK6 a.
 * - The bundled harpsichord (KQ13 a, KQ15 a, KQ16 a): the soundboard of the Dulcken 1755 (Bader et al. 2025) with
 *   the measured thickness as a grid, 61 bridge points (the nine keys outside the Dulcken at the edge),
 *   Helmholtz with rigid wall 37 Hz, the damping from the measured decay time; the coupled mode
 *   of the air pinned down as a known deviation.
 * - The bundled harp (KQ19 a–KQ22 a, KQ46 a, KQ48 a, KQ50 a–KQ54 a; since S215 the air as a tube, KQ57 a,
 *   KQ59 a–KQ64 a): the build plan with a torsion spring on the bass sides and the strings as springs at the eyelets;
 *   the positions of the strung harp against Bell strung (KQ57 a; since KQ74 a, S219, as a threshold from S(1,2) on,
 *   the pair S(1,1) only as a report, the peak at 217 Hz at measuring point 17 as a known deviation); the shift when
 *   stringing against the body without strings. The
 *   case computes the plate up to 1.5 kHz itself (the longitudinal modes of the tube up to 5 kHz): without strings the
 *   soundboard mode with sealed openings against the Helmholtz mode (KQ60 a, 3 %), position and height of the antinodes
 *   against Bell 1988 (KQ31-2 a) and the profile of S(1,1)- (KQ60 a) with the known deviations; the radiation at strings
 *   33–22 on the strung plate with 16 listening points after KQ36 a, the strings as dampers, relative to the median
 *   (KQ54 a, KQ60 a). About 45 s in total.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/AirCavity.hpp"
#include "InstrumentBody/MeshCdt.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <Eigen/Dense>

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <fstream>
#include <numbers>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

constexpr double kPi = std::numbers::pi;

std::vector<kp::Point2> polygon(kp::Point2 center, double radius, int corners)
{
    std::vector<kp::Point2> p;
    for (int i = 0; i < corners; ++i)
    {
        const double w = 2.0 * kPi * i / corners;
        p.push_back({center.x + radius * std::cos(w), center.y + radius * std::sin(w)});
    }
    return p;
}

kp::Material spruce()
{
    kp::Material m;
    m.name = "spruce";
    m.density = 400.0;
    m.ex = 11.0e9;
    m.ey = 0.65e9;
    m.gxy = 0.66e9;
    m.gxz = 1.2e9;
    m.gyz = 0.042e9;
    m.nuxy = 0.26;
    return m;
}

/// A top plate with a hole: rectangle 0.4 m × 0.3 m, 3 mm spruce, hole Ø 8 cm beside the middle.
kp::BuildPlan topPlate()
{
    kp::BuildPlan plan;
    plan.title = "Decke mit Loch";
    plan.materials = {spruce()};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {0.4, 0.0}, {0.4, 0.3}, {0.0, 0.3}};
    plan.plate.thickness = 0.003;
    plan.plate.holes = {polygon({0.27, 0.15}, 0.04, 24)};
    plan.bridgePoints = {{60, {0.12, 0.15}, "Test"}};
    plan.listeningPoints = {{"front", {0.2, 0.15}, 0.5, "Test"}};
    return plan;
}

struct Computed
{
    kp::PlateSystem system;
    std::vector<kp::Mode> modes;  ///< M-orthonormal, ascending
};

/// The first modes of a plate (dense with Eigen; only for small systems).
Computed compute(const kp::BuildPlan& plan, const kp::PlateElement& element, double edge, int howMany)
{
    Computed g;
    kp::MeshJob a = kp::meshJob(plan, 1000.0);
    a.edge = edge;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(a);
    REQUIRE_MESSAGE(mesh.errorText.empty(), mesh.errorText);
    g.system = kp::buildSystem(mesh, element, plan);
    REQUIRE_MESSAGE(g.system.errorText.empty(), g.system.errorText);
    const int n = g.system.k.n;
    Eigen::MatrixXd k = Eigen::MatrixXd::Zero(n, n), m = Eigen::MatrixXd::Zero(n, n);
    for (int i = 0; i < n; ++i)
    {
        for (std::int64_t e = g.system.k.start[i]; e < g.system.k.start[i + 1]; ++e)
        {
            const int j = g.system.k.columns[static_cast<std::size_t>(e)];
            k(i, j) = k(j, i) = g.system.k.values[static_cast<std::size_t>(e)];
            m(i, j) = m(j, i) = g.system.m.values[static_cast<std::size_t>(e)];
        }
    }
    const Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(k, m);
    for (int i = 0; i < std::min(howMany, n); ++i)
    {
        kp::Mode mode;
        mode.frequencyHz = std::sqrt(std::max(0.0, solver.eigenvalues()(i))) / (2.0 * kPi);
        mode.shape.assign(solver.eigenvectors().col(i).data(), solver.eigenvectors().col(i).data() + n);
        g.modes.push_back(std::move(mode));
    }
    return g;
}

}  // namespace

TEST_CASE("Loop body 34k-5 air cavity rank one against Eigen")
{
    // fixed random sequence (LCG), so that both compilers compute the same
    std::uint64_t state = 12345;
    const auto random = [&] {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<double>(state >> 11) / 9007199254740992.0;
    };
    const int n = 40;
    std::vector<double> d(n), z(n);
    for (int i = 0; i < n; ++i)
    {
        d[i] = 1.0e4 + 4.0e6 * random();
        z[i] = 2.0 * random() - 1.0;
    }
    d[0] = 0.0;      // the air in the hole
    z[7] = 0.0;      // a mode without volume
    d[20] = d[11];   // two equal diagonal values, both coupled
    const double alpha = 3.0e5;

    const kp::RankOne e = kp::eigenRankOne(d, z, alpha);
    REQUIRE(e.values.size() == static_cast<std::size_t>(n));

    Eigen::MatrixXd a = Eigen::MatrixXd::Zero(n, n);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) a(i, j) = (i == j ? d[i] : 0.0) + alpha * z[i] * z[j];
    const Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> dense(a);
    const double scale = dense.eigenvalues()(n - 1);
    double largestResidual = 0.0;
    for (int m = 0; m < n; ++m)
    {
        CAPTURE(m);
        CHECK(std::abs(e.values[m] - dense.eigenvalues()(m)) <= 1e-11 * scale);
        const Eigen::Map<const Eigen::VectorXd> v(e.vectors[m].data(), n);
        CHECK(v.norm() == doctest::Approx(1.0).epsilon(1e-12));
        largestResidual = std::max(largestResidual, (a * v - e.values[m] * v).norm() / scale);
        for (int l = 0; l < m; ++l)
        {
            const Eigen::Map<const Eigen::VectorXd> u(e.vectors[l].data(), n);
            CHECK(std::abs(u.dot(v)) < 1e-8);
        }
    }
    MESSAGE("largest rest ", largestResidual);
    CHECK(largestResidual < 1e-10);
    // the mode without volume stays as it is
    bool found = false;
    for (int m = 0; m < n; ++m)
        if (e.values[m] == d[7] && std::abs(std::abs(e.vectors[m][7]) - 1.0) < 1e-15) found = true;
    CHECK(found);
    // the trace: Σλ = Σd + α Σz²
    double lane = 0.0, target = 0.0;
    for (int i = 0; i < n; ++i)
    {
        lane += e.values[i];
        target += d[i] + alpha * z[i] * z[i];
    }
    CHECK(lane == doctest::Approx(target).epsilon(1e-12));

    // empty and wrong lengths
    CHECK(kp::eigenRankOne({}, {}, 1.0).values.empty());
    CHECK(kp::eigenRankOne({1.0, 2.0}, {1.0}, 1.0).values.empty());
}

TEST_CASE("Loop body 34k-5 air cavity closed-form solutions")
{
    kp::AirCavityQuantities g;
    const double rho = 1.2, c = 343.0, volumeM3 = 0.012;
    g.alpha = rho * c * c / volumeM3;
    const double area = 5.0e-3, length = 0.07;
    g.acousticMass = rho * length / area;
    g.holes = {{{0.0, 0.0}, area, length, 1.0}};
    const double fh = c / (2.0 * kPi) * std::sqrt(area / (volumeM3 * length));
    CHECK(g.helmholtzHz() == doctest::Approx(fh).epsilon(1e-12));

    // rigid wall (no volume of the mode): the air oscillates at Helmholtz, the plate stays
    {
        const auto m = kp::coupleAirCavity({200.0}, {0.0}, g);
        REQUIRE(m.size() == 2);
        CHECK(m[0].frequencyHz == doctest::Approx(fh).epsilon(1e-10));
        CHECK(m[0].airShare == doctest::Approx(1.0));
        CHECK(m[1].frequencyHz == doctest::Approx(200.0).epsilon(1e-12));
        CHECK(m[1].airShare == doctest::Approx(0.0));
        CHECK(std::abs(m[1].plate[0]) == doctest::Approx(1.0));
    }
    // box without a hole: the air is one more spring, ω² = ω_p² + α a²
    {
        kp::AirCavityQuantities closed = g;
        closed.acousticMass = 0.0;
        closed.holes.clear();
        const double a = 0.02;  // m²/√kg
        const auto m = kp::coupleAirCavity({150.0, 300.0}, {a, 0.0}, closed);
        REQUIRE(m.size() == 2);
        const double target = std::sqrt(std::pow(2.0 * kPi * 150.0, 2) + closed.alpha * a * a) / (2.0 * kPi);
        CHECK(m[0].frequencyHz == doctest::Approx(target).epsilon(1e-10));
        CHECK(m[0].opening == 0.0);
        CHECK(m[1].frequencyHz == doctest::Approx(300.0).epsilon(1e-12));
    }
    // two coupled oscillators: one mode of the plate and the air in the hole
    {
        const double fp = 180.0, a = 0.03;
        const double kp2 = std::pow(2.0 * kPi * fp, 2) + g.alpha * a * a, kh2 = g.alpha / g.acousticMass;
        const double root = std::sqrt(std::pow(kp2 - kh2, 2) + 4.0 * g.alpha * g.alpha * a * a / g.acousticMass);
        const double bottom = std::sqrt((kp2 + kh2 - root) / 2.0) / (2.0 * kPi), top = std::sqrt((kp2 + kh2 + root) / 2.0) / (2.0 * kPi);
        const auto m = kp::coupleAirCavity({fp}, {a}, g);
        REQUIRE(m.size() == 2);
        CHECK(m[0].frequencyHz == doctest::Approx(bottom).epsilon(1e-10));
        CHECK(m[1].frequencyHz == doctest::Approx(top).epsilon(1e-10));
        MESSAGE("Plate ", fp, " Hz, Helmholtz ", fh, " Hz -> coupled ", m[0].frequencyHz, " and ", m[1].frequencyHz, " Hz");
        // the lower lies below both, the upper above both
        CHECK(m[0].frequencyHz < std::min(fp, fh));
        CHECK(m[1].frequencyHz > std::max(fp, fh));
        // at the lower mode plate and air move against each other (if the plate comes out, air flows in),
        // at the upper one together
        CHECK(m[0].opening * (a * m[0].plate[0]) < 0.0);
        CHECK(m[1].opening * (a * m[1].plate[0]) > 0.0);
        CHECK(m[0].airShare + m[1].airShare == doctest::Approx(1.0).epsilon(1e-12));
    }
    // no coupling without a cavity
    CHECK(kp::coupleAirCavity({100.0}, {0.01}, kp::AirCavityQuantities{}).empty());
}

TEST_CASE("Loop body 34k-5 air cavity build plan and file")
{
    kp::BuildPlan plan = topPlate();
    CHECK_FALSE(plan.cavity.on());
    CHECK(kp::airCavityQuantities(plan, 1.2, 343.0).alpha == 0.0);
    plan.cavity = {0.012, 1.7, 25.0, "Test"};
    REQUIRE(kp::check(plan).empty());

    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, 1.2, 343.0);
    REQUIRE(g.holes.size() == 1);
    const double area = kp::area(plan.plate.holes[0]);
    const double radius = std::sqrt(area / kPi);
    CHECK(g.holes[0].center.x == doctest::Approx(0.27).epsilon(1e-9));
    CHECK(g.holes[0].center.y == doctest::Approx(0.15).epsilon(1e-9));
    CHECK(g.holes[0].length == doctest::Approx(0.003 + 1.7 * radius).epsilon(1e-12));
    CHECK(g.holes[0].share == doctest::Approx(1.0));
    CHECK(g.helmholtzHz() == doctest::Approx(343.0 / (2.0 * kPi) * std::sqrt(area / (0.012 * (0.003 + 1.7 * radius)))).epsilon(1e-12));

    // two equal holes lie in parallel: half the mass, Helmholtz higher by √2, half the flow each
    kp::BuildPlan two = plan;
    two.plate.holes.push_back(polygon({0.10, 0.08}, 0.04, 24));
    REQUIRE(kp::check(two).empty());
    const kp::AirCavityQuantities g2 = kp::airCavityQuantities(two, 1.2, 343.0);
    CHECK(g2.acousticMass == doctest::Approx(g.acousticMass / 2.0).epsilon(1e-9));
    CHECK(g2.helmholtzHz() == doctest::Approx(g.helmholtzHz() * std::sqrt(2.0)).epsilon(1e-9));
    CHECK(g2.holes[0].share == doctest::Approx(0.5).epsilon(1e-9));

    // a cavity without a hole is closed
    kp::BuildPlan closed = plan;
    closed.plate.holes.clear();
    CHECK(kp::airCavityQuantities(closed, 1.2, 343.0).acousticMass == 0.0);
    CHECK(kp::airCavityQuantities(closed, 1.2, 343.0).alpha > 0.0);

    // the file: `cavity` always written, round trip, version 3 without the block
    const QJsonObject json = asJson(plan);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    for (const char* field : {"volume", "endCorrection", "q", "source"}) CHECK_MESSAGE(c.contains(QLatin1String(field)), field);
    kp::BuildPlan restored;
    REQUIRE(fromJson(json, restored));
    CHECK(restored == plan);
    CHECK(asJson(kp::BuildPlan{}).contains(QStringLiteral("cavity")));
    QJsonObject three = json;
    three.remove(QStringLiteral("cavity"));
    three[QStringLiteral("version")] = 3;
    kp::BuildPlan old;
    REQUIRE(fromJson(three, old));
    CHECK_FALSE(old.cavity.on());
    CHECK(old.cavity == kp::Cavity{});

    // the check
    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& b : kp::check(p))
            if (b.find(piece) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan wrongButton = plan;
    wrongButton.cavity.volumeM3 = -1.0;
    CHECK(findingWith(wrongButton, "cavity: volume"));
    wrongButton = plan;
    wrongButton.cavity.qFactor = 0.0;
    CHECK(findingWith(wrongButton, "cavity: quality"));
    wrongButton = plan;
    wrongButton.cavity.mouthOpening = -0.1;
    CHECK(findingWith(wrongButton, "cavity: end correction"));
}

TEST_CASE("Loop body 34k-5 air cavity openings outside the plate (KQ17 a)")
{
    // a top plate without a hole: the cavity is closed until it gets an opening in the shell
    kp::BuildPlan plan = topPlate();
    plan.plate.holes.clear();
    plan.cavity = {0.027, 1.7, 25.0, "Test"};
    REQUIRE(kp::check(plan).empty());
    CHECK(kp::airCavityQuantities(plan, 1.2, 343.0).acousticMass == 0.0);

    const double area = 0.0091, lip = 0.016;
    plan.cavity.openings.push_back({{0.1, 0.2}, -0.15, area, lip, "Test"});
    REQUIRE(kp::check(plan).empty());
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, 1.2, 343.0);
    REQUIRE(g.holes.size() == 1);
    const double radius = std::sqrt(area / kPi);
    // Helmholtz with one opening: f = c/2π · √(A / (V (lip + mouth opening · radius)))
    CHECK(g.holes[0].length == doctest::Approx(lip + 1.7 * radius).epsilon(1e-12));
    CHECK(g.holes[0].free);
    CHECK(g.holes[0].height == doctest::Approx(-0.15));
    CHECK(g.holes[0].share == doctest::Approx(1.0));
    CHECK(g.helmholtzHz() == doctest::Approx(343.0 / (2.0 * kPi) * std::sqrt(area / (0.027 * (lip + 1.7 * radius)))).epsilon(1e-12));

    // two equal openings in parallel: half the mass; a hole of the plate and an opening of equal area
    // and length share the flow half and half
    kp::BuildPlan two = plan;
    two.cavity.openings.push_back({{0.3, 0.2}, -0.15, area, lip, "Test"});
    const kp::AirCavityQuantities g2 = kp::airCavityQuantities(two, 1.2, 343.0);
    CHECK(g2.acousticMass == doctest::Approx(g.acousticMass / 2.0).epsilon(1e-12));
    CHECK(g2.helmholtzHz() == doctest::Approx(g.helmholtzHz() * std::sqrt(2.0)).epsilon(1e-12));
    kp::BuildPlan mixed = topPlate();
    mixed.cavity = {0.012, 1.7, 25.0, "Test"};
    const double holeArea = kp::area(mixed.plate.holes[0]);
    mixed.cavity.openings.push_back({{0.4, 0.1}, -0.1, holeArea, 0.003, "Test"});  // lip = thickness of the plate
    const kp::AirCavityQuantities g3 = kp::airCavityQuantities(mixed, 1.2, 343.0);
    REQUIRE(g3.holes.size() == 2);
    CHECK_FALSE(g3.holes[0].free);
    CHECK(g3.holes[1].free);
    CHECK(g3.holes[0].share == doctest::Approx(0.5).epsilon(1e-9));
    CHECK(g3.holes[1].share == doctest::Approx(0.5).epsilon(1e-9));

    // the radiation: a hole of the plate radiates into the half space (ρ/2π), an opening freely (ρ/4π) from
    // its place — at a listening point equally far from both, half
    std::vector<kp::ListeningPoint> places{{"vorn", {0.27, 0.15}, 0.5, "Test"}};
    kp::AirCavityQuantities holeOnly, openingOnly;
    holeOnly.holes.push_back({{0.27, 0.15}, 0.01, 0.05, 1.0, 0.0, false});
    openingOnly.holes.push_back({{0.27, 0.15}, 0.01, 0.05, 1.0, 0.0, true});
    const auto a = kp::holeRadiation(holeOnly, places, kp::Air{}, 200.0, 1.0);
    const auto b = kp::holeRadiation(openingOnly, places, kp::Air{}, 200.0, 1.0);
    CHECK(std::abs(a[0]) == doctest::Approx(kp::Air{}.density / (2.0 * kPi) / 0.5).epsilon(1e-12));
    CHECK(std::abs(b[0]) == doctest::Approx(std::abs(a[0]) / 2.0).epsilon(1e-12));
    // the opening 0.15 m behind the plate is 0.65 m away from the listening point 0.5 m in front of it
    openingOnly.holes[0].height = -0.15;
    const auto back = kp::holeRadiation(openingOnly, places, kp::Air{}, 200.0, 1.0);
    CHECK(std::abs(back[0]) == doctest::Approx(kp::Air{}.density / (4.0 * kPi) / 0.65).epsilon(1e-12));

    // the file: `openings` always written (since version 5), round trip; version 4 readable without the list
    const QJsonObject json = asJson(two);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    REQUIRE(c.value(QStringLiteral("openings")).toArray().size() == 2);
    const QJsonObject one = c.value(QStringLiteral("openings")).toArray()[0].toObject();
    for (const char* field : {"x", "y", "z", "area", "lipLength", "source"}) CHECK_MESSAGE(one.contains(QLatin1String(field)), field);
    kp::BuildPlan restored;
    REQUIRE(fromJson(json, restored));
    CHECK(restored == two);
    CHECK(asJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject().contains(QStringLiteral("openings")));
    QJsonObject four = json;
    QJsonObject cFour = c;
    cFour.remove(QStringLiteral("openings"));
    four[QStringLiteral("cavity")] = cFour;
    four[QStringLiteral("version")] = 4;
    kp::BuildPlan old;
    REQUIRE(fromJson(four, old));
    CHECK(old.cavity.openings.empty());
    CHECK(old.cavity.volumeM3 == doctest::Approx(0.027));
    // a build plan with an opening has another fingerprint than without
    CHECK(buildPlanFingerprint(two) != buildPlanFingerprint(plan));

    // the check
    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& b : kp::check(p))
            if (b.find(piece) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan wrongButton = plan;
    wrongButton.cavity.openings[0].area = 0.0;
    CHECK(findingWith(wrongButton, "cavity: the area"));
    wrongButton = plan;
    wrongButton.cavity.openings[0].lip = -0.01;
    CHECK(findingWith(wrongButton, "cavity: the lip length"));
    wrongButton = plan;
    wrongButton.cavity.volumeM3 = 0.0;
    CHECK(findingWith(wrongButton, "cavity: openings need a volume"));
}

TEST_CASE("Loop body 34k-5 air cavity on the computed plate")
{
    kp::BuildPlan plan = topPlate();
    const kp::LagrangeTriangle element(3);
    const Computed r = compute(plan, element, 0.05, 8);
    REQUIRE(r.modes.size() == 8);
    const kp::Air air;
    const kp::Evaluation evaluation(r.system, element, plan.bridgePoints, plan.listeningPoints, air, plan.damping);

    // the volume of a shape: w = 1 at every free node gives (almost) the area of the plate — at the clamped
    // rim the shape falls to 0, so a little less; and it is linear
    std::vector<double> one(static_cast<std::size_t>(r.system.k.n), 0.0);
    for (std::size_t q = 0; q < r.system.nodes.size(); ++q)
        if (const int g = r.system.free[3 * q]; g >= 0) one[static_cast<std::size_t>(g)] = 1.0;
    const double area = kp::area(plan.plate);
    CHECK(evaluation.volumeM3(one) < area);
    CHECK(evaluation.volumeM3(one) > 0.7 * area);
    std::vector<double> sum = r.modes[0].shape;
    for (std::size_t i = 0; i < sum.size(); ++i) sum[i] += 2.0 * r.modes[2].shape[i];
    CHECK(evaluation.volumeM3(sum) ==
          doctest::Approx(evaluation.volumeM3(r.modes[0].shape) + 2.0 * evaluation.volumeM3(r.modes[2].shape)).epsilon(1e-10));
    // the first mode of the clamped plate has one antinode: it displaces volume
    CHECK(std::abs(evaluation.volumeM3(r.modes[0].shape)) > 1e-3);

    // a huge cavity: one mode of the air near 0 Hz, the modes of the plate stay
    plan.cavity = {1.0e9, 1.7, 30.0, "Test"};
    {
        const kp::WithAirCavity ml = kp::withAirCavity(evaluation, plan, air, r.modes);
        REQUIRE(ml.modes.size() == 9);
        CHECK(ml.modes[0].frequencyHz < 0.1);
        CHECK(ml.airShare[0] == doctest::Approx(1.0).epsilon(1e-6));
        CHECK(ml.modes[0].lossFactor == doctest::Approx(1.0 / 30.0).epsilon(1e-6));
        for (std::size_t k = 0; k < r.modes.size(); ++k)
        {
            CAPTURE(k);
            const kp::ModeInBody alone = evaluation.values(r.modes[k]);
            const kp::ModeInBody& with = ml.modes[k + 1];
            CHECK(with.frequencyHz == doctest::Approx(alone.frequencyHz).epsilon(1e-6));
            CHECK(std::abs(with.atBridgePoint[0]) == doctest::Approx(std::abs(alone.atBridgePoint[0])).epsilon(1e-4));
            CHECK(std::abs(with.radiation[0]) == doctest::Approx(std::abs(alone.radiation[0])).epsilon(1e-3));
            CHECK(with.lossFactor == doctest::Approx(alone.lossFactor).epsilon(1e-4));
        }
    }

    // a cavity of 12 liters
    plan.cavity = {0.012, 1.7, 30.0, "Test"};
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, air.density, air.speedOfSound);
    const kp::WithAirCavity ml = kp::withAirCavity(evaluation, plan, air, r.modes);
    REQUIRE(ml.modes.size() == 9);
    MESSAGE("Helmholtz starr ", g.helmholtzHz(), " Hz; plate alone ", r.modes[0].frequencyHz, " / ", r.modes[1].frequencyHz, " / ",
            r.modes[2].frequencyHz, " Hz; coupled ", ml.modes[0].frequencyHz, " / ", ml.modes[1].frequencyHz, " / ", ml.modes[2].frequencyHz,
            " / ", ml.modes[3].frequencyHz, " Hz");
    // the lowest lies below Helmholtz and below the first mode of the plate, ascending
    CHECK(ml.modes[0].frequencyHz < g.helmholtzHz());
    CHECK(ml.modes[0].frequencyHz < r.modes[0].frequencyHz);
    for (std::size_t k = 1; k < ml.modes.size(); ++k) CHECK(ml.modes[k].frequencyHz >= ml.modes[k - 1].frequencyHz);
    // interlacing: between two modes of the plate lies at most one more coupled one; none falls
    for (std::size_t k = 0; k < r.modes.size(); ++k) CHECK(ml.modes[k + 1].frequencyHz >= r.modes[k].frequencyHz * (1.0 - 1e-12));
    // the trace: Σω² coupled = Σω² plate + α (Σa² + 1/M_a)
    double lane = 0.0, target = g.alpha / g.acousticMass;
    for (const kp::ModeInBody& m : ml.modes) lane += std::pow(2.0 * kPi * m.frequencyHz, 2);
    for (const kp::Mode& m : r.modes)
        target += std::pow(2.0 * kPi * m.frequencyHz, 2) + g.alpha * std::pow(evaluation.volumeM3(m.shape), 2);
    CHECK(lane == doctest::Approx(target).epsilon(1e-9));
    // the share of the air sums to 1 over all modes
    double airSum = 0.0;
    for (const double a : ml.airShare) airSum += a;
    CHECK(airSum == doctest::Approx(1.0).epsilon(1e-9));
    // every coupled shape is again M-normalized up to the share of the air: Σ plate² = 1 − airShare —
    // checked via the mode with the largest share of the air: it also radiates through the hole
    const std::size_t airMode = static_cast<std::size_t>(std::max_element(ml.airShare.begin(), ml.airShare.end()) - ml.airShare.begin());
    CHECK(airMode == 0);
    const kp::ModeInBody plateOnly = evaluation.values(ml.shapes[0]);
    CHECK(std::abs(ml.modes[0].radiation[0] - plateOnly.radiation[0]) > 1e-6);
    CHECK(ml.modes[0].lossFactor > 0.0);
    // every mode carries its share of the air (body version 3)
    for (std::size_t k = 0; k < ml.modes.size(); ++k) CHECK(ml.modes[k].airShare == ml.airShare[k]);
}

TEST_CASE("Loop body 34k-5 air cavity the bundled oud (KQ10 a; KQ42 a to KQ45 a)")
{
    const QString naturalNote = QStringLiteral("asset/loop/instrument_bodies/oud");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(naturalNote + QLatin1String(kBuildPlanExtension), plan), "start the test exe from the project root");
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // Abdallah et al. 2026: wood Tab. 1, seven beams Tab. 2, three holes R 5.3 / 2.0 / 2.0 cm (Fig. 3)
    const kp::Material* wood = kp::findMaterial(plan, "sitka");
    REQUIRE(wood);
    CHECK(wood->density == doctest::Approx(460.0));
    CHECK(wood->ex == doctest::Approx(10.34e9));
    CHECK(plan.plate.grainAngleDegrees == doctest::Approx(90.0));
    // seven beams (Tab. 2) and three rings that carry the mass of the rosettes (KQ44 a)
    REQUIRE(plan.ribs.size() == 10);
    CHECK(plan.plate.thickness == doctest::Approx(0.00223));
    REQUIRE(plan.plate.holes.size() == 3);
    const double target[3] = {kPi * 0.053 * 0.053, kPi * 0.02 * 0.02, kPi * 0.02 * 0.02};
    for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(kp::area(plan.plate.holes[j])) == doctest::Approx(target[j]).epsilon(1e-4));
    // KQ42 a: the beams reach to 2 mm before the rim (Fig. 3 draws 10–16.5 mm; built that way the antinode of the
    // radiating mode lies in the hole field instead of at the bridge), none touches the outline
    const auto toOutline = [&plan](const kp::Point2& p) {
        double next = 1.0;
        const std::size_t n = plan.plate.outline.size();
        for (std::size_t j = 0; j < n; ++j)
        {
            const kp::Point2& a = plan.plate.outline[j];
            const kp::Point2& b = plan.plate.outline[(j + 1) % n];
            const double dx = b.x - a.x, dy = b.y - a.y;
            const double l2 = dx * dx + dy * dy;
            const double t = l2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0) : 0.0;
            next = std::min(next, std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy));
        }
        return next;
    };
    for (std::size_t j = 0; j < 7; ++j)
    {
        const kp::Rib& r = plan.ribs[j];
        CAPTURE(r.name);
        CHECK(r.material == "sitka");
        for (const kp::Point2& end : {r.line.front(), r.line.back()})
        {
            if (std::abs(end.x) < 0.08) continue;  // the inner ends of beams 4 and 5 at the large hole
            CHECK(toOutline(end) > 0.0005);
            CHECK(toOutline(end) < 0.0021);
        }
    }
    // KQ44 a: the rosettes as mass at the rim of the hole — per hole a soft ring with its own material, 11.4 / 1 / 1 g,
    // almost without stiffness (E 10 MPa against 10 GPa of the wood)
    const double rosetteGrams[3] = {11.4, 1.0, 1.0};
    for (std::size_t j = 0; j < 3; ++j)
    {
        const kp::Rib& r = plan.ribs[7 + j];
        CAPTURE(r.name);
        const kp::Material* material = kp::findMaterial(plan, r.material);
        REQUIRE(material);
        CHECK(material->ex == doctest::Approx(1.0e7));
        CHECK_FALSE(material->source.empty());
        double length = 0.0;
        for (std::size_t q = 0; q + 1 < r.line.size(); ++q) length += std::hypot(r.line[q + 1].x - r.line[q].x, r.line[q + 1].y - r.line[q].y);
        CHECK(1000.0 * material->density * length * r.width.front() * r.height.front() == doctest::Approx(rosetteGrams[j]).epsilon(0.01));
    }
    // the bridge: 17 cm long (Fig. 3), cross-section and wood assumed and fitted, 24.5 g
    REQUIRE(plan.bridges.size() == 1);
    {
        const kp::Rib& bridge = plan.bridges[0];
        const kp::Material* material = kp::findMaterial(plan, bridge.material);
        REQUIRE(material);
        const double length = bridge.line.back().x - bridge.line.front().x;
        CHECK(length == doctest::Approx(0.17));
        CHECK(bridge.line.front().y == doctest::Approx(0.09));
        CHECK(1000.0 * material->density * length * bridge.width.front() * bridge.height.front() == doctest::Approx(24.5).epsilon(0.01));
    }
    // the cavity: the shell 21 cm deep, 20.6 l
    REQUIRE(plan.cavity.on());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.0206).epsilon(0.005));
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
    CHECK(plan.cavity.mouthOpening == doctest::Approx(1.52));
    CHECK(g.helmholtzHz() == doctest::Approx(161.4).epsilon(0.01));
    // six courses, Arabic tuning C2 F2 A2 D3 G3 C4, at the bridge 9 cm from the lower end
    REQUIRE(plan.bridgePoints.size() == 6);
    const int keys[6] = {36, 41, 45, 50, 55, 60};
    for (std::size_t s = 0; s < 6; ++s)
    {
        CHECK(plan.bridgePoints[s].key == keys[s]);
        CHECK(plan.bridgePoints[s].place.y == doctest::Approx(0.09));
        CHECK_FALSE(plan.bridgePoints[s].source.empty());
    }
    CHECK(plan.bridgePoints[5].place.x - plan.bridgePoints[0].place.x == doctest::Approx(0.055));
    CHECK_FALSE(plan.damping.source.empty());

    // the body: the first five modes of the instrument. The build plan describes the oud WITHOUT the transducer of the
    // measurement (KQ43 a); with it (5.8 g at response point 3, computed as a change of mass in modal space:
    // `…/proben/2026-11-19_S209_oud_suche/oud_kopie_pruefen.py`) they lie at 139.4 / 203.4 / 274.7 / 351.2 / 389.1 Hz —
    // against the peaks of the measured curve (Abdallah et al. 2026 Fig. 6) 139 / 203 / 280 / 362 / 385 Hz that is
    // +0.3 / +0.2 / −1.9 / −3.0 / +1.1 %. The peak at 101 Hz has no counterpart (KQ42 a). Pinned down here
    // are the positions of the instrument, each to 1 %.
    kp::Body k;
    REQUIRE(loadBody(naturalNote + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    const double placements[5] = {141.1, 214.1, 274.7, 372.5, 389.2};
    for (std::size_t j = 0; j < 5; ++j)
    {
        CAPTURE(j);
        CHECK(k.modes[j].frequencyHz == doctest::Approx(placements[j]).epsilon(0.01));
    }
    // KQ42 a: the lowest is the mode of the air (139 Hz measured), the second the first top-plate mode (203 Hz); both
    // move the bridge, all six bridge points in the same direction
    CHECK(k.modes[0].airShare > 0.7);
    CHECK(k.modes[0].airShare < 0.9);
    CHECK(k.modes[1].airShare > 0.1);
    CHECK(k.modes[1].airShare < 0.25);
    for (std::size_t j = 0; j < 2; ++j)
    {
        CAPTURE(j);
        CHECK(k.modes[j].atBridgePoint[0] * k.modes[j].atBridgePoint[5] > 0.0);
        CHECK(std::abs(k.modes[j].atBridgePoint[2]) > 1.0);
    }
    CHECK(std::abs(k.modes[1].atBridgePoint[2]) > std::abs(k.modes[0].atBridgePoint[2]));
    // the antisymmetric mode (373 Hz) has no air and moves the two ends of the bridge against each other
    CHECK(k.modes[3].airShare < 0.01);
    CHECK(k.modes[3].atBridgePoint[0] * k.modes[3].atBridgePoint[5] < 0.0);

    // KQ41 a (target 3 of KQ38 a): the main peak of the radiation lies at 1.5 to 2.0 times the air mode
    // (Degirmenli 2017: 1.7; Degirmenli 2023: 1.5–1.6; before S209: 2.7). Sound pressure at the listening point per
    // force at the bridge, root mean square over the bridge points of courses 6, 3 and 1.
    REQUIRE(k.bridgeKeys.size() == 6);
    REQUIRE_FALSE(k.listeningPoints.empty());
    auto pressureDb = [&k](double hz) {
        const double om = 2.0 * kPi * hz;
        double sum = 0.0;
        for (const std::size_t s : {std::size_t{0}, std::size_t{3}, std::size_t{5}})
        {
            std::complex<double> p = 0.0;
            for (const kp::ModeInBody& m : k.modes)
            {
                const double omn = 2.0 * kPi * m.frequencyHz;
                p += -om * om * m.atBridgePoint[s] * m.radiation[0] / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            sum += std::norm(p);
        }
        return 10.0 * std::log10(sum / 3.0);
    };
    double airHz = 0.0, airDb = -1e9, mainHz = 0.0, mainDb = -1e9;
    for (double hz = 120.0; hz <= 160.0; hz += 0.5)
        if (const double d = pressureDb(hz); d > airDb) airDb = d, airHz = hz;
    for (double hz = 170.0; hz <= 400.0; hz += 0.5)
        if (const double d = pressureDb(hz); d > mainDb) mainDb = d, mainHz = hz;
    CAPTURE(airHz);
    CAPTURE(mainHz);
    CHECK(mainHz / airHz > 1.5);
    CHECK(mainHz / airHz < 2.0);
    CHECK(mainDb > airDb);
    // Known deviations that the body file does not carry and that are therefore in the report
    // (`…/2026-11-19_S207_spruenge_je_taste.md` §12, KQ45 a): target 2 of KQ38 a (at response point 3 the
    // antisymmetric mode wins by 4.4 dB) and the thresholds of KQ36 a (span 19.9 LU, largest jump 14.3 LU).
}

TEST_CASE("Loop body 34k-5 air cavity the bundled lute (KQ11 a; KQ12 a; LK1 a; LK6 a)")
{
    const QString naturalNote = QStringLiteral("asset/loop/instrument_bodies/lute");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(naturalNote + QLatin1String(kBuildPlanExtension), plan), "start the test exe from the project root");
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // KQ12 a: the shape of the Rauwolf lute (475 x 326.5 mm, rose 110 mm, bridge 139 mm), times 625/677.4
    const double scaleFactor = 625.0 / 677.4;
    double length = 0.0, width = 0.0;
    for (const kp::Point2& u : plan.plate.outline)
    {
        length = std::max(length, u.y);
        width = std::max(width, 2.0 * std::abs(u.x));
    }
    CHECK(length == doctest::Approx(0.4748 * scaleFactor).epsilon(0.002));
    CHECK(width == doctest::Approx(0.3265 * scaleFactor).epsilon(0.005));
    REQUIRE(plan.plate.holes.size() == 1);
    // the rose 84 % open (LK5 a, from the search S231)
    CHECK(std::abs(kp::area(plan.plate.holes[0])) == doctest::Approx(0.839032 * kPi * std::pow(0.055 * scaleFactor, 2)).epsilon(1e-3));
    REQUIRE(plan.bridges.size() == 1);
    CHECK(plan.bridges[0].line.back().x - plan.bridges[0].line.front().x == doctest::Approx(0.139 * scaleFactor).epsilon(1e-3));
    // seven transverse beams, the one through the rose divided; each reaches to the bowl
    CHECK(plan.ribs.size() == 8);
    // the cavity: 14.0 l of the drawing times the scale cubed
    REQUIRE(plan.cavity.on());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.014 * scaleFactor * scaleFactor * scaleFactor).epsilon(1e-3));
    // eight courses in G (Woodhouse & Lynch-Aird 2019 Tab. II): D2 F2 G2 C3 F3 A3 D4 G4
    REQUIRE(plan.bridgePoints.size() == 8);
    const int keys[8] = {38, 41, 43, 48, 53, 57, 62, 67};
    for (std::size_t s = 0; s < 8; ++s)
    {
        CHECK(plan.bridgePoints[s].key == keys[s]);
        CHECK_FALSE(plan.bridgePoints[s].source.empty());
    }
    CHECK_FALSE(plan.damping.source.empty());
    // LK5 a: the rim as one torsion spring (from the search S231)
    CHECK(plan.rim.isElastic());
    CHECK(plan.rim.torsionSpring == doctest::Approx(2.58e4).epsilon(0.01));

    kp::Body k;
    REQUIRE(loadBody(naturalNote + QLatin1String(kBodyExtension), k));
    // the top plate of LK5 a is stiffer than the previous one (2.86 instead of 1.8 mm): 87 modes up to 5 kHz
    REQUIRE(k.modes.size() > 80);
    // the lowest is the mode of the air
    CHECK(k.modes[0].airShare > 0.85);
    CHECK(k.modes[0].frequencyHz == doctest::Approx(132.0).epsilon(0.02));

    // LK1 a (extends KQ11 a): the bridge admittance between courses 1 and 2 (mean of the two bridge points), with the load
    // of the damped strings (2.47 N s/m), against the measured curve (Woodhouse 2021 Fig. 1, read from the image):
    // (1) per third-octave band 100-1000 Hz the mean model minus measurement <= 3 dB, (2) the four peaks in position 5
    // % and height 6 dB, (3) the width at -3 dB of the peaks 132 / 341 / 476 Hz to 30 %. Measurement chain as in the
    // search framework `…/gezupfte-saite/proben/2026-12-02_S231_laute_suche.py` (`targets`). Known deviations with
    // value (LK6 a): red if one grows or disappears.
    const double strings = 2.47;
    auto admittanceDb = [&](double hz) {
        const double om = 2.0 * kPi * hz;
        std::complex<double> y = 0.0;
        for (const kp::ModeInBody& m : k.modes)
        {
            const double phi = 0.5 * (m.atBridgePoint[6] + m.atBridgePoint[7]);
            const double omn = 2.0 * kPi * m.frequencyHz;
            y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
        }
        y /= 1.0 + strings * y;
        return 20.0 * std::log10(std::abs(y));
    };
    // a quantity against its bound; a known deviation (value != 0) lies outside and does not grow
    auto check = [](const char* what, double measured, double bound, double known, double performance) {
        CAPTURE(what);
        CAPTURE(measured);
        if (known == 0.0)
        {
            CHECK(std::abs(measured) <= bound);
            return;
        }
        CAPTURE(known);
        CHECK(std::abs(measured) > bound);
        CHECK(std::abs(measured) < std::abs(known) + performance);
        CHECK(measured * known > 0.0);
    };

    // (1) third-octave bands: the measurement from the file of the probe S197 (Hz, dB line center, dB upper edge)
    {
        std::ifstream curve("projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-13_S197_laute_abb1_kurve.txt");
        REQUIRE_MESSAGE(curve.good(), "start the test exe from the project root");
        constexpr int kBands = 10;
        double sum[kBands] = {}, count[kBands] = {};
        std::string row;
        while (std::getline(curve, row))
        {
            if (row.empty() || row[0] == '#') continue;
            std::istringstream in(row);
            double hz = 0.0, db = 0.0;
            in >> hz >> db;
            if (hz < 100.0 || hz > 1000.0) continue;
            const int band = static_cast<int>(std::floor(std::log2(hz / 100.0) * 3.0));
            REQUIRE(band >= 0);
            REQUIRE(band < kBands);
            sum[band] += admittanceDb(hz) - db;
            count[band] += 1.0;
        }
        // LK6 a, on the body: +1.9 -1.4 +3.7 +1.3 -4.3 -3.8 +2.5 +3.8 +3.6 +2.6 dB
        const double known[kBands] = {0.0, 0.0, 3.71, 0.0, -4.28, -3.77, 0.0, 3.78, 3.56, 0.0};
        for (int b = 0; b < kBands; ++b)
        {
            CAPTURE(b);
            REQUIRE(count[b] > 30.0);
            check("Terzband", sum[b] / count[b], 3.0, known[b], 0.3);
        }
    }

    // (2) and (3) peaks and widths on the fine grid 110-560 Hz
    std::vector<double> gridHz, gridDb;
    for (int i = 0; i < 4500; ++i)
    {
        gridHz.push_back(110.0 + 0.1 * i);
        gridDb.push_back(admittanceDb(gridHz.back()));
    }
    struct Peak
    {
        double hz, db;
        double widthHz;     // measured at -3 dB, 0 = not checked (277 Hz is a double peak)
        double knownWidth;  // in %, 0 = holds
    };
    // LK6 a, on the body: widths +12 / -57 / +56 %
    const Peak peaks[4] = {{132.2, -28.0, 5.8, 0.0}, {277.1, -17.4, 0.0, 0.0}, {340.6, -19.6, 20.9, -56.5}, {475.6, -11.8, 14.0, 55.7}};
    for (const Peak& z : peaks)
    {
        CAPTURE(z.hz);
        // the highest point within 10 % around the target must be a peak, not an edge of the window
        std::size_t from = gridHz.size(), to = 0, peak = 0;
        for (std::size_t i = 0; i < gridHz.size(); ++i)
        {
            if (std::abs(gridHz[i] / z.hz - 1.0) > 0.10) continue;
            from = std::min(from, i);
            to = i;
            if (gridDb[i] > gridDb[peak] || peak < from) peak = i;
        }
        REQUIRE(to > from);
        CHECK(peak > from);
        CHECK(peak < to);
        check("Lage der Spitze in %", 100.0 * (gridHz[peak] / z.hz - 1.0), 5.0, 0.0, 0.0);
        check("Hoehe der Spitze in dB", gridDb[peak] - z.db, 6.0, 0.0, 0.0);
        if (z.widthHz == 0.0) continue;
        std::size_t l = peak, r = peak;
        while (l > 0 && gridDb[l] > gridDb[peak] - 3.0) --l;
        while (r + 1 < gridHz.size() && gridDb[r] > gridDb[peak] - 3.0) ++r;
        check("Breite in %", 100.0 * ((gridHz[r] - gridHz[l]) / z.widthHz - 1.0), 30.0, z.knownWidth, 3.0);
    }
}

TEST_CASE("Loop body 34k-5 air cavity the bundled harpsichord (KQ13 a; KQ15 a; KQ16 a)")
{
    const QString naturalNote = QStringLiteral("asset/loop/instrument_bodies/harpsichord");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(naturalNote + QLatin1String(kBuildPlanExtension), plan), "start the test exe from the project root");
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // KQ13 a: the soundboard of the Dulcken 1755 after Bader et al. 2025 — 166.4 x 79.7 cm (Fig. 2, 14 px per cm),
    // grain lengthwise
    double length = 0.0, width = 0.0;
    for (const kp::Point2& u : plan.plate.outline)
    {
        length = std::max(length, u.x);
        width = std::max(width, u.y);
    }
    CHECK(length == doctest::Approx(1.664).epsilon(0.002));
    CHECK(width == doctest::Approx(0.797).epsilon(0.005));
    CHECK(std::abs(kp::area(plan.plate.outline)) == doctest::Approx(0.691).epsilon(0.01));
    CHECK(plan.plate.grainAngleDegrees == doctest::Approx(0.0));
    // KQ14 a: the measured thickness as a grid (Fig. 1, steps of 0.5 mm): bass around 5.7 mm, behind the
    // crossbar 4.3 mm, the treble thinner
    REQUIRE_FALSE(plan.plate.thicknessGrid.isEmpty());
    CHECK(plan.plate.thicknessGrid.step == doctest::Approx(0.02));
    CHECK(plan.plate.thicknessAt({0.25, 0.08}) == doctest::Approx(0.0057).epsilon(0.1));
    CHECK(plan.plate.thicknessAt({1.40, 0.10}) == doctest::Approx(0.0043).epsilon(0.07));
    CHECK(plan.plate.thicknessAt({1.58, 0.70}) < 0.004);
    // two bridges, hitchpin rail of the 4', crossbar, four ribs; the rose as a hole
    CHECK(plan.bridges.size() == 2);
    CHECK(plan.ribs.size() == 6);
    REQUIRE(plan.plate.holes.size() == 1);
    CHECK(std::abs(kp::area(plan.plate.holes[0])) == doctest::Approx(kPi * 0.0385 * 0.0385).epsilon(1e-3));
    // KQ15 a: the depth 20.7 cm — Helmholtz with rigid wall like the calculation of the source (37 Hz), within 3 %
    REQUIRE(plan.cavity.on());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.6908 * 0.207).epsilon(1e-3));
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
    CHECK(std::abs(g.helmholtzHz() / 37.0 - 1.0) < 0.03);
    // the damping from the measured decay time of the soundboard: alpha = 6 ln 10 / 0.235 s
    CHECK(plan.damping.a == 0.0);
    CHECK(plan.damping.b == 0.0);
    CHECK(plan.damping.c == doctest::Approx(6.0 * std::log(10.0) / 0.235).epsilon(1e-3));
    // KQ16 a: 61 keys (F1 to f''', the key range of the Taskin); the 52 of the Dulcken (35 to 86) each with its own
    // point, the nine outside at the point of the nearest edge key
    // GZ12 a, RG1 a (S304): after them the same keys on the 4' bridge, transversely the same, longitudinally closer to
    // the player
    REQUIRE(plan.bridgePoints.size() == 122);
    for (std::size_t s = 0; s < 122; ++s)
    {
        CHECK(plan.bridgePoints[s].key == 29 + static_cast<int>(s % 61));
        CHECK(plan.bridgePoints[s].bridge == (s < 61 ? 0 : 1));
        CHECK_FALSE(plan.bridgePoints[s].source.empty());
    }
    for (std::size_t s = 0; s < 61; ++s)
    {
        CHECK(plan.bridgePoints[s + 61].place.y == doctest::Approx(plan.bridgePoints[s].place.y));
        CHECK(plan.bridgePoints[s + 61].place.x > plan.bridgePoints[s].place.x + 0.03);
    }
    for (std::size_t s = 0; s < 6; ++s) CHECK(plan.bridgePoints[s].place == plan.bridgePoints[6].place);
    for (std::size_t s = 58; s < 61; ++s) CHECK(plan.bridgePoints[s].place == plan.bridgePoints[57].place);
    for (std::size_t s = 7; s <= 57; ++s)
    {
        // transversely even (13.0 mm), longitudinally farther from the tail toward the treble
        CHECK(plan.bridgePoints[s].place.y - plan.bridgePoints[s - 1].place.y == doctest::Approx(0.01304).epsilon(0.01));
        if (s > 12) CHECK(plan.bridgePoints[s].place.x > plan.bridgePoints[s - 1].place.x);
    }

    kp::Body k;
    REQUIRE(loadBody(naturalNote + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    // the lowest is the mode of the air; with the compliant soundboard it lies below the measured 37 Hz —
    // the known deviation after KQ15 a (−14 %), pinned down here so that it does not wander unnoticed
    CHECK(k.modes[0].airShare > 0.9);
    CHECK(k.modes[0].frequencyHz == doctest::Approx(31.7).epsilon(0.02));
    CHECK(k.modes[0].frequencyHz < 37.0);
    // the first mode of the soundboard carries the rest of the air
    CHECK(k.modes[1].airShare > 0.02);
    CHECK(k.modes[1].frequencyHz == doctest::Approx(96.0).epsilon(0.03));
    // every key of the Dulcken sees modes at the bridge: the sum of the squares of its values is not zero, and
    // neighbors differ
    for (std::size_t s = 6; s <= 57; ++s)
    {
        double sum = 0.0, different = 0.0;
        for (const kp::ModeInBody& m : k.modes)
        {
            sum += m.atBridgePoint[s] * m.atBridgePoint[s];
            if (s > 6) different += std::abs(m.atBridgePoint[s] - m.atBridgePoint[s - 1]);
        }
        CHECK(sum > 0.0);
        if (s > 6) CHECK(different > 0.0);
    }
}

TEST_CASE("Loop body 34k-5 air cavity the bundled harp (KQ19 a; KQ21 a; KQ46 a; KQ48 a; KQ50 a to KQ54 a)")
{
    const QString naturalNote = QStringLiteral("asset/loop/instrument_bodies/concert_harp");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(naturalNote + QLatin1String(kBuildPlanExtension), plan), "start the test exe from the project root");
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // the soundboard of the Salvi "Orchestra" after Bell 1988: 131 cm, 41 -> 10 cm; the outline with one corner per side at
    // y = 0.6 m, where the torsion spring of the bass sides ends (KQ50 a, KQ51 a)
    REQUIRE(plan.plate.outline.size() == 6);
    CHECK(plan.plate.outline[1].x - plan.plate.outline[0].x == doctest::Approx(0.41));
    CHECK(plan.plate.outline[3].y == doctest::Approx(1.31));
    CHECK(plan.plate.outline[3].x - plan.plate.outline[4].x == doctest::Approx(0.10));
    CHECK(plan.plate.outline[2].y == doctest::Approx(0.6));
    CHECK(plan.plate.outline[5].y == doctest::Approx(0.6));
    CHECK(plan.plate.outline[2].x == doctest::Approx(-plan.plate.outline[5].x));
    // the cavity with six openings in the back of the shell (KQ17 a), lengthwise as a tube (KQ59 a, KQ61 a); the
    // openings from their geometry as pistons in the wall with the inner loss from Bell (KQ71 a; guard in
    // test_LoopBodyTube)
    REQUIRE(plan.cavity.on());
    REQUIRE(plan.cavity.asTube());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.027));
    CHECK(plan.cavity.openings.size() == 6);
    CHECK(plan.cavity.fromGeometry());
    CHECK(plan.cavity.environment == kp::OpeningEnvironment::Wall);
    CHECK(plan.plate.holes.empty());
    // the rim supported (KQ18 a, spring 0); the treble edge with a translation spring (KQ20 a, KQ21 a); the two bass sides
    // held with a torsion spring 7 000 N (KQ50 a, KQ51 a)
    CHECK(plan.rim.isElastic());
    CHECK(plan.rim.torsionSpring == 0.0);
    REQUIRE(plan.rim.sections.size() == 3);
    CHECK(plan.rim.sections[0].edgeFrom == 3);
    CHECK(plan.rim.sections[0].edgeTo == 3);
    CHECK(plan.rim.sections[0].translationSpring == doctest::Approx(3.0e6));
    CHECK(plan.rim.sections[0].torsionSpring == 0.0);
    for (std::size_t a = 1; a < 3; ++a)
    {
        const kp::RimSection& r = plan.rim.sections[a];
        CAPTURE(r.name);
        CHECK(r.edgeFrom == (a == 1 ? 1 : 5));
        CHECK(r.edgeTo == r.edgeFrom);
        CHECK(r.translationSpring >= 1.0e12);
        CHECK(r.torsionSpring == doctest::Approx(7000.0));
    }
    for (const kp::RimSection& r : plan.rim.sections) CHECK_FALSE(r.source.empty());
    // 46 strings, each with an eyelet on the center line; with the pedal in the middle the white keys D1 ... G7.
    // KQ22 a: one bridge point per chromatic key 25 ... 104, 80 points at 46 places — the black key at the
    // eyelet of the string below it (pedal down), key 25 at the lowest string (pedal up)
    REQUIRE(plan.bridgePoints.size() == 80);
    const auto white = [](int key) {
        const int classIndex = key % 12;
        return classIndex == 0 || classIndex == 2 || classIndex == 4 || classIndex == 5 || classIndex == 7 || classIndex == 9 || classIndex == 11;
    };
    std::size_t strings = 0;
    for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
    {
        const kp::BridgePoint& p = plan.bridgePoints[s];
        CAPTURE(p.key);
        CHECK(p.key == 25 + static_cast<int>(s));
        CHECK(p.place.x == 0.0);
        CHECK_FALSE(p.source.empty());
        if (white(p.key))
        {
            ++strings;
            // every string at its own place, toward the treble
            if (s >= 2) CHECK(p.place.y > plan.bridgePoints[s - 1].place.y);
        }
        else if (p.key == 25)
            CHECK(p.place == plan.bridgePoints[s + 1].place);
        else
            CHECK(p.place == plan.bridgePoints[s - 1].place);
    }
    CHECK(strings == 46);
    CHECK_FALSE(plan.damping.source.empty());
    // KQ46 a, KQ52 a: the body is the strung harp — per string a spring at its eyelet, 0.3 E A / L
    // (sum 1.80 · 10^6 N/m for E A / L), without a loss of its own (KQ49 a)
    REQUIRE(plan.pointSprings.size() == 46);
    double sumOfSprings = 0.0;
    for (const kp::PointSpring& f : plan.pointSprings)
    {
        CAPTURE(f.place.y);
        CHECK(f.place.x == 0.0);
        CHECK(std::any_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [&f](const kp::BridgePoint& p) { return p.place == f.place; }));
        CHECK(f.stiffness > 0.0);
        CHECK(f.lossFactor == 0.0);
        CHECK_FALSE(f.source.empty());
        sumOfSprings += f.stiffness;
    }
    CHECK(sumOfSprings == doctest::Approx(5.394e5).epsilon(1e-3));

    kp::Body k;
    REQUIRE(loadBody(naturalNote + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    // KQ31-1 a: cover strip and string rib lie on both sides of the soundboard on the same line, their heights add up
    CHECK(plan.ribStacking == kp::RibStacking::Add);

    // The plate of a build plan on the mesh of the body (5 kHz), computed up to 1.5 kHz like `InstrumentBodyTool` — S211:
    // the same modes and profiles as up to 5 kHz, to 0.1 dB; with springs at points also their share (KQ49 a)
    const auto provider = kp::meshProviders();
    const auto solver = kp::eigenSolvers();
    const kp::Mesh mesh = provider.front()->createMesh(kp::meshJob(plan, 5000.0));
    REQUIRE_MESSAGE(mesh.errorText.empty(), mesh.errorText);
    const kp::LagrangeTriangle element(3);
    const auto computeTo1500 = [&](const kp::BuildPlan& p) {
        const kp::PlateSystem system = kp::buildSystem(mesh, element, p);
        REQUIRE_MESSAGE(system.errorText.empty(), system.errorText);
        std::vector<double> materialLoss;
        for (const kp::Material& m : p.materials) materialLoss.push_back(m.lossFactor);
        const kp::DeformationEnergy energy(system, element, [&](kp::Point2 q) { return kp::stiffnessAt(p, q); },
                                             static_cast<int>(p.materials.size()));
        kp::Evaluation evaluation(system, element, p.bridgePoints, p.listeningPoints, {}, p.damping, &energy, materialLoss, p.plate.outline,
                                  p.backSide);
        if (!p.pointSprings.empty()) evaluation.setPointSprings(system, element, p.pointSprings);
        std::vector<kp::Mode> plateModes;
        kp::EigenJob job;
        job.k = &system.k;
        job.m = &system.m;
        job.toHz = 1500.0;
        job.perMode = [&](const kp::Mode& mode) { plateModes.push_back(mode); };
        const kp::EigenResult result = solver.front()->solve(job);
        REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
        std::sort(plateModes.begin(), plateModes.end(), [](const kp::Mode& a, const kp::Mode& b) { return a.frequencyHz < b.frequencyHz; });
        // the longitudinal modes of the tube as in the tool up to 5 kHz (KQ62 a); with only up to 1.5 kHz the pair
        // would lie 0.4 % higher
        return kp::withAirCavity(evaluation, p, kp::Air{}, plateModes, 5000.0).modes;
    };
    // KQ31-2 a, KQ40 a: the targets apply without strings — the plate without the springs
    kp::BuildPlan withoutStrings = plan;
    withoutStrings.pointSprings.clear();
    const std::vector<kp::ModeInBody> without = computeTo1500(withoutStrings);
    REQUIRE(without.size() > 15);

    const auto next = [](const std::vector<kp::ModeInBody>& modes, double hz) {
        return *std::min_element(modes.begin(), modes.end(), [hz](const kp::ModeInBody& a, const kp::ModeInBody& b) {
            return std::abs(a.frequencyHz - hz) < std::abs(b.frequencyHz - hz);
        });
    };
    // KQ60 a: the pair 170 / 216 Hz of box G in the harp without strings (Bell Fig. 7.8, 7.9) is a report, not a
    // threshold; printed is where the two modes with air lie without strings
    {
        std::string row;
        for (const kp::ModeInBody& m : without)
            if (m.frequencyHz > 140.0 && m.frequencyHz < 760.0)
                row += " " + std::to_string(std::lround(10.0 * m.frequencyHz) / 10.0).substr(0, 5) + " (Luft " +
                         std::to_string(std::lround(100.0 * m.airShare)) + " %, Q " + std::to_string(std::lround(1.0 / m.lossFactor)) + ")";
        MESSAGE("without strings:", row);
        std::string with;
        for (const kp::ModeInBody& m : k.modes)
            if (m.frequencyHz > 140.0 && m.frequencyHz < 760.0)
                with += " " + std::to_string(std::lround(10.0 * m.frequencyHz) / 10.0).substr(0, 5) + " (Luft " +
                       std::to_string(std::lround(100.0 * m.airShare)) + " %, Q " + std::to_string(std::lround(1.0 / m.lossFactor)) + ")";
        MESSAGE("strung (body):", with);
    }
    // KQ60 a (1): without strings the soundboard mode with sealed openings and the Helmholtz mode (rigid walls,
    // all openings open) lie within 3 % of each other — Bell p. 115: 191 against 187-190 Hz (box A), 196 against 194 Hz (F)
    {
        kp::BuildPlan closed = withoutStrings;
        closed.cavity.openings.clear();
        const std::vector<kp::ModeInBody> modes = computeTo1500(closed);
        const kp::ModeInBody* noiseFloor = nullptr;
        for (const kp::ModeInBody& m : modes)
            if (m.frequencyHz > 150.0 && m.airShare < 0.5)
            {
                noiseFloor = &m;
                break;
            }
        REQUIRE(noiseFloor != nullptr);
        const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
        const kp::TubeModes r = kp::tubeModes(plan.cavity.tube, plan.cavity.volumeM3, kp::Air{}.speedOfSound, 1500.0);
        const std::vector<kp::AirCavityMode> air = kp::coupleTube({}, {}, g, r, kp::Air{}.density);
        REQUIRE_FALSE(air.empty());
        const double helmholtz = air.front().frequencyHz;
        MESSAGE("without strings, openings closed: soundboard mode ", noiseFloor->frequencyHz, " Hz (air ", noiseFloor->airShare, "); Helmholtz ", helmholtz, " Hz");
        CHECK(std::abs(noiseFloor->frequencyHz / helmholtz - 1.0) <= 0.03);
    }
    // KQ57 a: the positions of the strung harp against Bell strung (Fig. 7.10-7.14: S(1,2) 257, S(1,3) 334, S(1,4) 430,
    // S(1,5) 555, S(1,6) 697 Hz) to 7 % (KQ40 a); the pair S(1,1) after KQ74 a further below. The mode in the body is
    // pinned down with its frequency (±1 %): with the tube, longitudinal modes with air lie in between. Known
    // deviations with value. KQ70 a (S218): in addition the positions without strings against box G in the harp without
    // strings (Fig. 7.8-7.13: 170 / 216 / 249 / 316 / 432 / 545 Hz) — the modes from the calculation without springs above
    struct Placement
    {
        const char* name;
        double model, bell;
        double known = 0.0;  // in %; 0 = within the threshold
    };
    for (const Placement& l : {Placement{"ohne S(1,1)-", 165.2, 170.0}, Placement{"ohne S(1,1)+", 210.7, 216.0}, Placement{"ohne S(1,2)", 232.9, 249.0},
                          Placement{"ohne S(1,3)", 319.7, 316.0}, Placement{"ohne S(1,4)", 434.0, 432.0}, Placement{"ohne S(1,5)", 542.7, 545.0}})
    {
        const kp::ModeInBody m = next(without, l.model);
        const double deviation = 100.0 * (m.frequencyHz / l.bell - 1.0);
        CAPTURE(l.name);
        CAPTURE(deviation);
        CHECK(m.frequencyHz == doctest::Approx(l.model).epsilon(0.01));
        CHECK(std::abs(deviation) <= 7.0);
    }
    // KQ74 a (S219): the pair S(1,1)- / S(1,1)+ is no longer a threshold when strung. Bell reads 187 / 207 Hz on curves
    // without separable peaks (Fig. 7.8 / 7.9: flat profiles, Q factor "indeterminate"; Fig. 7.6: at measuring point 17
    // no peak between 120 and 250 Hz; harp report para. 27.1). The modes of the body stay pinned down with their
    // frequency (±1 %), the deviation is a report with value (S218: −6.8 / +5.0 %)
    for (const Placement& l : {Placement{"S(1,1)-", 174.2, 187.0}, Placement{"S(1,1)+", 217.4, 207.0}})
    {
        const kp::ModeInBody m = next(k.modes, l.model);
        CAPTURE(l.name);
        CHECK(m.frequencyHz == doctest::Approx(l.model).epsilon(0.01));
        MESSAGE(std::string(l.name), " strung ", m.frequencyHz, " Hz, against Bell's reading ", l.bell, " Hz ",
                100.0 * (m.frequencyHz / l.bell - 1.0), " % (report, in Bell without separable peaks)");
    }
    for (const Placement& l : {Placement{"S(1,2)", 249.3, 257.0},
                          Placement{"S(1,3)", 328.1, 334.0}, Placement{"S(1,4)", 438.2, 430.0}, Placement{"S(1,5)", 607.1, 555.0, 9.4},
                          Placement{"S(1,6)", 731.0, 697.0}})
    {
        const kp::ModeInBody m = next(k.modes, l.model);
        const double deviation = 100.0 * (m.frequencyHz / l.bell - 1.0);
        CAPTURE(l.name);
        CAPTURE(deviation);
        CHECK(m.frequencyHz == doctest::Approx(l.model).epsilon(0.01));
        if (l.known == 0.0)
            CHECK(std::abs(deviation) <= 7.0);
        else
        {
            CHECK(std::abs(deviation) > 7.0);
            CHECK(std::abs(deviation - l.known) < 1.0);
        }
    }
    // KQ52 a: with the strings the modes shift as when stringing — Bell 1988 (Fig. 7.8-7.14): S(1,1)- +10,
    // S(1,2) +3, S(1,3) +5.7, S(1,4) -0.5, S(1,5) +1.8 %. With the tube and the openings from their geometry (S218)
    // pinned down per pair without -> with strings (±0.3 percentage points)
    struct Shift
    {
        double without, with;
    };
    for (const Shift& v : {Shift{165.2, 174.2}, Shift{232.9, 249.3}, Shift{319.7, 328.1}, Shift{434.0, 438.2},
                                  Shift{604.0, 607.1}})
    {
        const double previous = next(without, v.without).frequencyHz;
        const double after = next(k.modes, v.with).frequencyHz;
        CAPTURE(previous);
        CAPTURE(after);
        CHECK(previous == doctest::Approx(v.without).epsilon(0.01));
        CHECK(std::abs(100.0 * (after / previous - 1.0) - 100.0 * (v.with / v.without - 1.0)) < 0.3);
    }

    // KQ48 a, KQ54 a: the radiation of the strung harp at strings 33 ... 22 against Bell 1988 Fig. 7.23 (read from the
    // page image, S208): |p/F| at the eyelet at the frequency of the open string, force perpendicular to the soundboard,
    // power mean over 16 listening points at 2.06 m like KQ36 a (only here in the test, the build plan does not carry
    // them), relative to string 26; a string holds if it lies within 6 dB. Like proben/2026-11-19_S209_harfe_suche.
    // Known deviation: 6 of 12 hold (S211), red if they become fewer.
    {
        kp::BuildPlan withPlaces = plan;
        const double z0 = std::sin(10.0 * kPi / 180.0);
        for (int i = 0; i < 16; ++i)
        {
            const double z = z0 + (1.0 - z0) * (i + 0.5) / 16.0;
            const double a = i * kPi * (3.0 - std::sqrt(5.0));
            const double r = std::sqrt(1.0 - z * z);
            withPlaces.listeningPoints.push_back({"k" + std::to_string(i + 1), {2.06 * r * std::cos(a), 0.655 + 2.06 * r * std::sin(a)}, 2.06 * z,
                                         "KQ36 a"});
        }
        std::vector<kp::ModeInBody> strung = computeTo1500(withPlaces);
        REQUIRE(strung.size() > 15);
        // KQ60 a (2): Bell measures with strongly damped strings (pp. 147, 163) — per string a damper with its
        // wave impedance √(T m′) at the eyelet, transverse to the string (share cos² 35°): increase of the loss factor
        // per mode 0.67 Σ Z0 φ² / ω (proben/2026-11-23_S214_harfe_saitendaempfung.py; strings from bass to treble, kg/s)
        {
            const double z0[] = {5.314,  5.181,  4.773,  4.624,  4.45,   4.417,  3.978,  3.61,   3.482,  3.148,  2.998,  1.314,
                                 1.226,  1.124,  1.089,  1.043,  0.9417, 0.8947, 0.8468, 0.7965, 0.6993, 0.6455, 0.594,  0.5261,
                                 0.4966, 0.4613, 0.4291, 0.3763, 0.3274, 0.3084, 0.2678, 0.2494, 0.2291, 0.2143, 0.1932, 0.1848,
                                 0.1533, 0.1552, 0.1563, 0.1451, 0.1361, 0.1298, 0.1111, 0.1154, 0.09827, 0.09551};
            std::vector<std::size_t> eyelet;  // per string from the bass (small y) to the treble the first bridge point
                                              // at its eyelet
            for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
                if (std::none_of(eyelet.begin(), eyelet.end(), [&](std::size_t o) { return plan.bridgePoints[o].place == plan.bridgePoints[s].place; }))
                    eyelet.push_back(s);
            std::sort(eyelet.begin(), eyelet.end(), [&](std::size_t a, std::size_t b) { return plan.bridgePoints[a].place.y < plan.bridgePoints[b].place.y; });
            REQUIRE(eyelet.size() == std::size(z0));
            const double share = std::cos(35.0 * kPi / 180.0) * std::cos(35.0 * kPi / 180.0);
            for (kp::ModeInBody& m : strung)
            {
                double sum = 0.0;
                for (std::size_t s = 0; s < eyelet.size(); ++s) sum += z0[s] * m.atBridgePoint[eyelet[s]] * m.atBridgePoint[eyelet[s]];
                m.lossFactor += share * sum / (2.0 * kPi * m.frequencyHz);
            }
        }
        CHECK(std::any_of(strung.begin(), strung.end(), [](const kp::ModeInBody& m) { return m.springShare > 0.1; }));
        const auto pfDb = [&](int key, double hz) {
            const std::size_t point = static_cast<std::size_t>(key - plan.bridgePoints.front().key);
            REQUIRE(plan.bridgePoints[point].key == key);
            const double om = 2.0 * kPi * hz;
            double power = 0.0;
            for (std::size_t h = 1; h < withPlaces.listeningPoints.size(); ++h)
            {
                std::complex<double> p = 0.0;
                for (const kp::ModeInBody& m : strung)
                {
                    const double omn = 2.0 * kPi * m.frequencyHz;
                    p += m.atBridgePoint[point] * (-om * om) / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om) * m.radiation[h];
                }
                power += std::norm(p) / 16.0;
            }
            return 10.0 * std::log10(power);
        };
        struct StringBell
        {
            int stringIndex;
            double hz, db;
        };
        const StringBell bell[] = {{33, 104, -26}, {32, 116, -24}, {31, 123, -31}, {30, 139, -32},   {29, 155, -34}, {28, 165, -28.5},
                                  {27, 185, -10}, {26, 207, -8},  {25, 233, -16}, {24, 247, -12}, {23, 277, -5.5}, {22, 311, -8}};
        const auto keyOf = [](double hz) { return static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hz / 440.0))) + 1; };
        // KQ60 a (2): relative to the balance over all twelve strings — the median of the deviations model − Bell
        std::vector<double> deviation;
        for (const StringBell& s : bell) deviation.push_back(pfDb(keyOf(s.hz), s.hz) - s.db);
        std::vector<double> sorted = deviation;
        std::sort(sorted.begin(), sorted.end());
        const double median = 0.5 * (sorted[5] + sorted[6]);
        int hold = 0;
        double largest = 0.0;
        std::string row;
        for (std::size_t i = 0; i < deviation.size(); ++i)
        {
            const double a = deviation[i] - median;
            hold += std::abs(a) <= 6.0 ? 1 : 0;
            largest = std::max(largest, std::abs(a));
            row += " " + std::to_string(bell[i].stringIndex) + ":" + std::to_string(std::lround(10.0 * a) / 10.0).substr(0, 5);
        }
        MESSAGE("Radiation string 33 ... 22 with the strings as dampers, model - Bell - median in dB:", row, "; hold ", hold,
                " / 12, largest ", largest);
        // known deviation (S218, openings from their geometry in the wall, KQ71 a): 6 / 12 hold, largest 14.9 dB
        // at string 29 (S215 with mouth opening and Q factors: 4 / 12, 11.4 dB) — red if they become fewer or it grows
        CHECK(hold >= 6);
        CHECK(largest < 15.5);
    }

    // KQ31-2 a: the harp without strings at the modes S(1,2) ... S(1,6), against Bell 1988 Fig. 7.10-7.14 panel 2 (box G
    // in the harp; read by eye from the page image in S206, ±1 point, ±2 dB; 116 dB = 1 s/kg). Per mode the frequency
    // of the highest peak of the point admittance over the eyelets (±12 %), there the profile along the cover strip and
    // in it the antinodes (maxima that rise 3 dB above their surroundings). Measuring points after Fig. 6.3:
    // y = 0.035 (40 - point) - 0.057 m. Like the probe proben/2026-11-18_S206_harfe_kq31_2.py.
    std::vector<std::size_t> eyelets;  // per eyelet (own place) the first bridge point
    for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
        if (eyelets.empty() || plan.bridgePoints[s].place.y > plan.bridgePoints[eyelets.back()].place.y) eyelets.push_back(s);
    REQUIRE(eyelets.size() == 46);
    std::reverse(eyelets.begin(), eyelets.end());  // from treble to bass: the measuring point rises
    std::vector<double> place;
    for (const std::size_t s : eyelets) place.push_back(40.0 - (plan.bridgePoints[s].place.y + 0.057) / 0.035);
    const auto profile = [&](double hz) {
        const double om = 2.0 * kPi * hz;
        std::vector<double> v;
        for (const std::size_t point : eyelets)
        {
            std::complex<double> y = 0.0;
            for (const kp::ModeInBody& m : without)
            {
                const double phi = m.atBridgePoint[point];
                const double omn = 2.0 * kPi * m.frequencyHz;
                y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            v.push_back(20.0 * std::log10(std::abs(y)) + 116.0);
        }
        return v;
    };
    const auto peakAround = [&](double center, double width) {
        double best = 0.0, height = -1e9;
        for (double hz = center * (1.0 - width); hz < center * (1.0 + width); hz += 0.25)
        {
            const std::vector<double> v = profile(hz);
            if (const double d = *std::max_element(v.begin(), v.end()); d > height)
            {
                best = hz;
                height = d;
            }
        }
        return std::pair<double, double>{best, height};
    };
    struct Antinode
    {
        double place, db;
    };
    const auto antinodesIn = [&](const std::vector<double>& v) {
        std::vector<Antinode> out;
        const int n = static_cast<int>(v.size());
        for (int i = 0; i < n; ++i)
        {
            if ((i > 0 && v[i - 1] > v[i]) || (i + 1 < n && v[i + 1] > v[i])) continue;
            // per side the lowest value before it goes higher; if the side runs to the end of the eyelets, it does not
            // bound the antinode
            bool limited = false;
            double valley = -1e9;
            for (const int step : {-1, 1})
            {
                double t = v[i];
                int j = i + step;
                while (j >= 0 && j < n && v[j] <= v[i])
                {
                    t = std::min(t, v[j]);
                    j += step;
                }
                if (j >= 0 && j < n)
                {
                    limited = true;
                    valley = std::max(valley, t);
                }
            }
            if (limited && v[i] - valley < 3.0) continue;
            Antinode b{place[i], v[i]};
            if (i > 0 && i + 1 < n)
            {
                // vertex of the parabola through the three eyelets (they are unequally far apart)
                const double x0 = place[i - 1], x1 = place[i], x2 = place[i + 1];
                const double d1 = (v[i] - v[i - 1]) / (x1 - x0), d2 = (v[i + 1] - v[i]) / (x2 - x1);
                const double a = (d2 - d1) / (x2 - x0);
                if (a < 0.0)
                {
                    b.place = 0.5 * (x0 + x1) - d1 / (2.0 * a);
                    b.db = v[i - 1] + d1 * (b.place - x0) + a * (b.place - x0) * (b.place - x1);
                }
            }
            out.push_back(b);
        }
        return out;
    };
    // KQ31-3 a: the thresholds stay; what lies above them on the body is listed here as a known deviation with its
    // value — the case turns red if it grows or if it disappears (then the position belongs in the threshold).
    // With version F4 (KQ51 a) all antinodes lie within 2 measuring points in position; outside remain the
    // height of the strongest antinode per mode and six heights at S(1,5) / S(1,6) (harp report para. 16, para. 20).
    struct AntinodeTarget
    {
        double place, db;          // Bell
        double placeKnown = 0.0; // known deviation of the position in measuring points (0: within the threshold 2)
        double dbKnown = 0.0;  // known deviation of the height against the strongest antinode in dB (0: within the
                               // threshold 6)
    };
    struct ModeTarget
    {
        const char* name;
        double hz;
        double strongKnown;  // height of the strongest antinode against Bell — known deviation, pinned down to ±1.5 dB
        std::vector<AntinodeTarget> antinodes;  // from treble to bass, the first is the strongest
        double knownPlacementDeviation = 0.0;        // known deviation of the peak in % (0: within the threshold 7 %)
        std::size_t antinodesKnown = 0;  // known number of antinodes (0: like Bell); then only the strongest is checked
    };
    // S215 (tube, KQ59 a, KQ63 a): without strings S(1,2)-S(1,5) carry 21-60 % air, mostly in the
    // openings, their Q factor falls to 11-21 (Bell 31-45) — the antinodes lie 11-23 dB below Bell, at S(1,4) and S(1,5)
    // antinodes toward the bass are missing (harp report §23.5). S218 (KQ71 a): S(1,3) has three antinodes like Bell,
    // the heights of the strongest 11-24 dB below Bell (harp report §26)
    const std::vector<ModeTarget> targets = {
        {"S(1,2)", 249.0, -13.2, {{13.0, 96.0}, {30.0, 78.0, 0.0, 12.0}}},
        {"S(1,3)", 316.0, -18.0, {{7.5, 104.0}, {18.5, 89.0}, {31.5, 84.0}}},
        {"S(1,4)", 432.0, -23.5, {{6.0, 105.5}, {14.5, 91.0}, {22.5, 85.5}, {32.0, 84.0}}, 0.0, 3},
        {"S(1,5)", 545.0, -15.4, {{4.0, 101.5}, {10.5, 93.0}, {16.5, 82.0}, {25.0, 86.0}, {33.5, 86.5}}, 0.0, 3},
        {"S(1,6)", 709.0, -10.6,
         {{3.5, 101.0}, {8.5, 95.5, 0.0, -6.0}, {14.0, 90.0, 0.0, -8.2}, {20.0, 86.5, 0.0, -10.9}, {27.5, 89.5, 0.0, -18.5}, {34.0, 88.5, 0.0, -20.6}}},
    };
    for (const ModeTarget& z : targets)
    {
        const double hz = peakAround(z.hz, 0.12).first;
        const std::vector<Antinode> actual = antinodesIn(profile(hz));
        CAPTURE(z.name);
        CAPTURE(hz);
        {
            std::string row;
            for (const Antinode& b : actual)
                row += " Ort " + std::to_string(std::lround(10.0 * b.place) / 10.0).substr(0, 4) + " " +
                         std::to_string(std::lround(10.0 * b.db) / 10.0).substr(0, 5) + " dB;";
            MESSAGE(z.name, " without strings at ", hz, " Hz:", row);
        }
        // a peak, not the edge of the window; position within 7 % (or the known deviation)
        const double positionPercent = 100.0 * (hz / z.hz - 1.0);
        if (z.knownPlacementDeviation == 0.0)
            CHECK(std::abs(positionPercent) <= 7.0);
        else
        {
            CHECK(std::abs(positionPercent) > 7.0);
            CHECK(std::abs(positionPercent - z.knownPlacementDeviation) < 1.0);
        }
        REQUIRE_FALSE(actual.empty());
        // the strongest antinode lies at the treble end as with Bell; its height is a known deviation
        for (const Antinode& b : actual) CHECK(b.db <= actual.front().db);
        CHECK(std::abs(actual.front().db - z.antinodes.front().db - z.strongKnown) < 1.5);
        // the number of antinodes (or the known deviation — then only the strongest)
        if (z.antinodesKnown != 0)
        {
            CHECK(actual.size() == z.antinodesKnown);
            CHECK(actual.size() != z.antinodes.size());
            continue;
        }
        CHECK(actual.size() == z.antinodes.size());
        if (actual.size() != z.antinodes.size()) continue;
        for (std::size_t b = 0; b < actual.size(); ++b)
        {
            const AntinodeTarget& target = z.antinodes[b];
            const double placement = actual[b].place - target.place;
            const double height = (actual[b].db - actual.front().db) - (target.db - z.antinodes.front().db);
            CAPTURE(b);
            CAPTURE(placement);
            CAPTURE(height);
            if (target.placeKnown == 0.0)
                CHECK(std::abs(placement) <= 2.0);
            else
            {
                CHECK(std::abs(placement) > 2.0);
                CHECK(std::abs(placement - target.placeKnown) < 0.3);
            }
            if (target.dbKnown == 0.0)
                CHECK(std::abs(height) <= 6.0);
            else
            {
                CHECK(std::abs(height) > 6.0);
                CHECK(std::abs(height - target.dbKnown) < 1.5);
            }
        }
    }
    // KQ60 a (3): the profile of S(1,1)- without strings (Bell Fig. 7.8, 2; harp report §22.6): one antinode around y =
    // 0.45 m (point 25.5) to two measuring points, one node (deepest minimum) at point 14-16. The model has a long
    // antinode farther toward the treble and no node — both known deviations with value; the search for the shape is
    // pending (KQ59 a)
    {
        const double hz = peakAround(164.4, 0.05).first;
        const std::vector<double> v = profile(hz);
        const std::size_t top = static_cast<std::size_t>(std::max_element(v.begin(), v.end()) - v.begin());
        double lowest = 1e9, lowestPlace = 0.0;
        for (std::size_t i = 1; i + 1 < v.size(); ++i)
            if (v[i] < v[i - 1] && v[i] < v[i + 1] && v[i] < lowest)
            {
                lowest = v[i];
                lowestPlace = place[i];
            }
        MESSAGE("S(1,1)- without strings at ", hz, " Hz: antinode at place ", place[top], " (Bell 25.5), deepest minimum ",
                (lowest < 1e9 ? std::to_string(lowestPlace) : std::string("none")), " (Bell place 14-16), ",
                (lowest < 1e9 ? v[top] - lowest : 0.0), " dB below the antinode");
        // the antinode holds with the tube (point 23.9); the node is missing — known deviation, red if it appears
        CHECK(std::abs(place[top] - 25.5) <= 2.0);
        CHECK_FALSE((lowest < 1e9 && lowestPlace >= 14.0 && lowestPlace <= 16.0 && v[top] - lowest > 6.0));
    }
    // KQ74 a (S219): known deviation — strung, the model shows at measuring point 17 a peak of the point admittance at
    // S(1,1)+ (217 Hz) that rises about 10 dB above its valleys at 175-245 Hz; Bell's curve there (Fig. 7.6, third
    // curve) has no peak between 120 and 250 Hz. Red if the peak wanders or disappears
    // (probe proben/2026-11-24_S219_harfe_gipfel.py; harp report para. 27.2)
    {
        std::size_t i17 = 0;
        for (std::size_t i = 0; i < place.size(); ++i)
            if (std::abs(place[i] - 17.0) < std::abs(place[i17] - 17.0)) i17 = i;
        const auto strungDb = [&](double hz) {
            const double om = 2.0 * kPi * hz;
            std::complex<double> y = 0.0;
            for (const kp::ModeInBody& m : k.modes)
            {
                const double phi = m.atBridgePoint[eyelets[i17]];
                const double omn = 2.0 * kPi * m.frequencyHz;
                y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            return 20.0 * std::log10(std::abs(y)) + 116.0;
        };
        double summitHz = 0.0, isPeak = -1e9;
        for (double hz = 205.0; hz <= 230.0; hz += 0.25)
            if (const double d = strungDb(hz); d > isPeak)
            {
                isPeak = d;
                summitHz = hz;
            }
        double valleyLeft = 1e9, valleyRight = 1e9;
        for (double hz = 175.0; hz < summitHz; hz += 0.25) valleyLeft = std::min(valleyLeft, strungDb(hz));
        for (double hz = summitHz; hz <= 245.0; hz += 0.25) valleyRight = std::min(valleyRight, strungDb(hz));
        const double oversampling = isPeak - std::max(valleyLeft, valleyRight);
        MESSAGE("strung at the measuring point ", place[i17], ": peak at ", summitHz, " Hz with ", isPeak, " dB, ", oversampling,
                " dB above the higher valley (Bell Fig. 7.6: no peak)");
        CHECK(summitHz == doctest::Approx(217.4).epsilon(0.015));
        CHECK(oversampling > 6.0);
        CHECK(oversampling < 14.0);
    }
    // known deviation: S(1,8) (905 Hz, 102 dB at point 4) lies 17 dB too low without strings — the treble end is
    // too stiff even with the spring at the edge (report para. 12)
    const std::pair<double, double> eighth = peakAround(905.0, 0.08);
    CAPTURE(eighth.first);
    CAPTURE(eighth.second);
    CHECK(eighth.second - 102.0 < -6.0);
    CHECK(eighth.second - 102.0 > -20.0);
}
