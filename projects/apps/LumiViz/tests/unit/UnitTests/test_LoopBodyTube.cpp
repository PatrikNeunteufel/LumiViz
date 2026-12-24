/**
 ****************************************************************************************
 * @file   test_LoopKoerperRohr.cpp
 * @brief  Stufe 34k-5: die Luft des Hohlraums als Rohr laengs y (Entscheide Patrik S214 / S215: KQ59 a, KQ61 a bis
 *         KQ65 a; Harfenbericht §22–§23)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung (der Bauplan wird vom Arbeitsordner aus gelesen).
 *
 * - Die Rohrmoden eines Rohrs gleichen Querschnitts gegen n c / (2 L), die Normierung Σ S ψ² Δy = V.
 * - Das Rohr ohne Laengsmoden ist der eine Druck: dieselben Moden wie `koppleLuftraum`; zwei Oeffnungen geben eine
 *   Mode der Frequenz 0 (Durchfluss ohne Druck), die wegfaellt.
 * - Der Bauplan: `cavity.kind` und `cavity.tube` immer geschrieben, Hin- und Rueckweg, Fassung 9 liest sich als ein
 *   Druck, eine unbekannte Art macht die Datei unlesbar; die Pruefung (Querschnitte, Volumen, Oeffnungen im Rohr).
 * - KQ71 a (S218): die Oeffnungen aus ihrer Geometrie — die Flaechenintegrale, die Massenmatrix (Wand, frei), die
 *   Guete eines Helmholtz-Resonators aus der Abstrahlung (ω M / R), der innere Verlust aus einer gemessenen Guete;
 *   Bauplan-Fassung 11 (`openingModel`, `surroundings`, `innerLoss`, je Oeffnung `length`) im Hin- und Rueckweg.
 * - KQ71 a (loest KQ64 a ab): die Luft der mitgelieferten Harfe bei starren Waenden gegen Bell 1988 Kap. 4 (Kasten A im
 *   Sand; Abb. 4.8, 4.11–4.15, am Seitenbild gelesen S215 / S216): alle 36 Lagen (sechs Zustaende) auf 3 %, rms unter
 *   6,5 %; die zwoelf Gueten auf den Faktor 1,5; die Helmholtz-Mode mit allen Oeffnungen bei 190 ± 3 Hz ohne angepassten
 *   Wert und ihr Abfall zum Diskant (Bell rund 18 dB von 10 bis 120 cm, auf 3 dB). Was darueber liegt, steht als
 *   bekannte Abweichung mit Wert — rot, wenn sie waechst oder verschwindet (Ursache offen, Harfenbericht §24.2).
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

/// Ein Loch fuer `LuftraumGroessen` von Hand: Flaeche, wirksame Laenge, Ort laengs.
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

/// Ein gerades Rohr: Querschnitt 0,01 m², Laenge 1 m, Volumen 0,01 m³.
kp::Tube even()
{
    kp::Tube r;
    r.crossSections = {{0.0, 0.01}, {1.0, 0.01}};
    r.qFactor = 30.0;
    return r;
}

/// Der Druck laengs der Mode an der Stelle y.
double pressureAt(const kp::AirCavityMode& m, const kp::TubeModes& r, double y)
{
    const auto z = static_cast<std::size_t>(r.sectionAt(y));
    double p = 0.0;
    for (std::size_t j = 0; j < m.pressure.size(); ++j) p += m.pressure[j] * r.psi[j][z];
    return p;
}

/// Die Guete einer Luftmode bei starren Waenden (KQ63 a; KQ71 a: Abstrahlung und innerer Verlust).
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
    // bis 2 kHz: 170, 340, ..., 1870 Hz — elf Moden ueber der nullten
    REQUIRE(r.omega.size() == 12);
    for (std::size_t j = 1; j < r.omega.size(); ++j)
    {
        CAPTURE(j);
        // finite Volumen mit 20 Abschnitten je Wellenlaenge an der Grenze: dort rund 0,4 % zu tief
        CHECK(r.hz(j) == doctest::Approx(170.0 * static_cast<double>(j)).epsilon(0.005));
        CHECK(r.hz(j) <= 170.0 * static_cast<double>(j));
        double norm = 0.0;
        for (int z = 0; z < r.sections; ++z)
            norm += r.area[static_cast<std::size_t>(z)] * r.step * r.psi[j][static_cast<std::size_t>(z)] * r.psi[j][static_cast<std::size_t>(z)];
        CHECK(norm == doctest::Approx(0.01).epsilon(1e-9));
        CHECK(r.psi[j][0] > 0.0);
        // cos(j π y / L): j Nullstellen laengs
        int changes = 0;
        for (int z = 1; z < r.sections; ++z)
            changes += (r.psi[j][static_cast<std::size_t>(z)] > 0.0) != (r.psi[j][static_cast<std::size_t>(z - 1)] > 0.0) ? 1 : 0;
        CHECK(changes == static_cast<int>(j));
    }
    for (const double v : r.psi[0]) CHECK(v == 1.0);
}

TEST_CASE("Loop body KQ59 Tube without longitudinal modes like one pressure")
{
    // ein Loch, zwei Plattenmoden mit Volumen: das Rohr nur mit j = 0 ist der eine Druck aus `koppleLuftraum`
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
    longitudinal[0][3] = 0.004;   // das Volumen irgendwo laengs — mit ψ_0 = 1 zaehlt nur die Summe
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

    // zwei Oeffnungen am einen Druck: Luft, die durch die eine hinein und die andere hinaus stroemt, aendert den
    // Druck nicht (Frequenz 0) — sie faellt weg; die uebrigen wie mit beiden zusammengelegt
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
    plan.cavity.art = kp::CavityKind::Tube;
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
    wrongButton.cavity.tube.crossSections[1].area = 0.012;  // 11 % mehr Volumen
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

    // die Datei: `kind` und `tube` immer geschrieben, Hin- und Rueckweg
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    CHECK(c.value(QStringLiteral("kind")).toString() == QStringLiteral("tube"));
    CHECK(c.value(QStringLiteral("tube")).toObject().contains(QStringLiteral("sections")));
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    const QJsonObject without = alsJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject();
    CHECK(without.value(QStringLiteral("kind")).toString() == QStringLiteral("singlePressure"));
    CHECK(without.contains(QStringLiteral("tube")));
    // Fassung 9 ohne die Felder: ein Druck
    QJsonObject nine = json;
    QJsonObject c9 = c;
    c9.remove(QStringLiteral("kind"));
    c9.remove(QStringLiteral("tube"));
    nine[QStringLiteral("cavity")] = c9;
    nine[QStringLiteral("version")] = 9;
    kp::BuildPlan old;
    REQUIRE(fromJson(nine, old));
    CHECK(old.cavity.art == kp::CavityKind::SinglePressure);
    CHECK(old.cavity.tube == kp::Tube{});
    // eine unbekannte Art: nicht raten
    QJsonObject foreign = json;
    QJsonObject cf = c;
    cf[QStringLiteral("kind")] = QStringLiteral("horn");
    foreign[QStringLiteral("cavity")] = cf;
    kp::BuildPlan nothing;
    CHECK_FALSE(fromJson(foreign, nothing));
}

TEST_CASE("Loop body KQ71 The openings from their geometry: integrals; masses; radiation")
{
    // die Zelle mit sich selbst: ∬∬ dS dS′ / r ueber das Einheitsquadrat, geschlossen
    CHECK(kp::kSelfSquare == doctest::Approx(2.9732095).epsilon(1e-7));
    const auto opening = [](double y, double length, double width, double lip) {
        kp::Opening o;
        o.place = {0.0, y};
        o.area = length * width;
        o.length = length;
        o.lip = lip;
        return o;
    };
    // ein Quadrat 10 cm: das Integral ueber die Zellen gegen 2,9732 a³ (die Zellen naehern die Nachbarn)
    {
        const std::vector<double> g = kp::openingIntegrals({opening(0.5, 0.10, 0.10, 0.0)});
        CHECK(g[0] == doctest::Approx(kp::kSelfSquare * 1e-3).epsilon(0.005));
    }
    // zwei kleine Quadrate weit auseinander: G_12 → A1 A2 / d
    {
        const std::vector<double> g = kp::openingIntegrals({opening(0.0, 0.01, 0.01, 0.0), opening(1.0, 0.02, 0.01, 0.0)});
        CHECK(g[1] == doctest::Approx(1e-4 * 2e-4 / 1.0).epsilon(1e-4));
        CHECK(g[1] == g[2]);
    }
    // die Massen: eigene Korrektur innen und aussen, Nachbarn in der Wand ganz, frei halb und aussen 0,72
    {
        const double rho = 1.2;
        const std::vector<kp::Opening> oe = {opening(0.2, 0.16, 0.05, 0.015), opening(0.42, 0.18, 0.05, 0.012)};
        const std::vector<double> g = kp::openingIntegrals(oe);
        const std::vector<double> wall = kp::openingMasses(oe, kp::OpeningEnvironment::Wall, rho);
        const std::vector<double> free = kp::openingMasses(oe, kp::OpeningEnvironment::Free, rho);
        for (std::size_t i = 0; i < 2; ++i)
        {
            const double own = rho * g[i * 2 + i] / (2.0 * kPi * oe[i].area * oe[i].area);
            CHECK(wall[i * 2 + i] == doctest::Approx(rho * oe[i].lip / oe[i].area + 2.0 * own));
            CHECK(free[i * 2 + i] == doctest::Approx(rho * oe[i].lip / oe[i].area + 1.72 * own));
            // die eigene Korrektur aussen eines Rechtecks 16 x 5 cm in Radien des flaechengleichen Kreises: unter
            // 0,85 (Kreis), der Harfenbericht §24.2 nennt 0,71–0,80 fuer die Oeffnungen der Harfe
            const double r = std::sqrt(oe[i].area / kPi);
            CHECK(own * oe[i].area / rho / r > 0.6);
            CHECK(own * oe[i].area / rho / r < 0.85);
        }
        CHECK(wall[1] == doctest::Approx(rho * g[1] / (2.0 * kPi * oe[0].area * oe[1].area)));
        CHECK(free[1] == doctest::Approx(0.5 * wall[1]));
        CHECK(wall[1] == wall[2]);
    }

    // ein Helmholtz-Resonator mit einer Oeffnung (nur j = 0): die Guete aus der Abstrahlung ist ω M / R mit
    // R = ρ c k² / 2π (Wand), frei das Doppelte; ohne inneren Verlust
    {
        const kp::Air air;
        kp::BuildPlan plan;
        plan.plate.outline = {{-0.1, 0.0}, {0.1, 0.0}, {0.1, 1.0}, {-0.1, 1.0}};
        plan.cavity.volumeM3 = 0.01;
        plan.cavity.art = kp::CavityKind::Tube;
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
            // der innere Verlust: die gemessene Guete 50 bei 100 Hz minus die Abstrahlung an der Mode
            const kp::AirCavityQuantities withInner = kp::tubeQuantities(plan, air, r);
            REQUIRE(withInner.innerHz.size() == 1);
            CHECK(withInner.innerReciprocal[0] == doctest::Approx(std::max(0.0, 1.0 / 50.0 - modes[0].airLoss)));
            CHECK(withInner.innerAt(30.0) == withInner.innerReciprocal[0]);
            CHECK(withInner.innerAt(3000.0) == withInner.innerReciprocal[0]);
            const auto withLoss = kp::coupleTube({}, {}, withInner, r, air.density);
            CHECK(withLoss[0].airLoss == doctest::Approx(modes[0].airLoss + withInner.innerReciprocal[0]));
        }
    }
    // die Tafel des inneren Verlusts: linear ueber f, an den Enden gehalten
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
    plan.cavity.art = kp::CavityKind::Tube;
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
    wrongButton.cavity.art = kp::CavityKind::SinglePressure;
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

    // die Datei: alles immer geschrieben, Hin- und Rueckweg
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    CHECK(c.value(QStringLiteral("openingModel")).toString() == QStringLiteral("geometry"));
    CHECK(c.value(QStringLiteral("surroundings")).toString() == QStringLiteral("free"));
    CHECK(c.value(QStringLiteral("innerLoss")).toObject().value(QStringLiteral("points")).toArray().size() == 2);
    CHECK(c.value(QStringLiteral("openings")).toArray().at(0).toObject().value(QStringLiteral("length")).toDouble() == 0.08);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    const QJsonObject without = alsJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject();
    CHECK(without.value(QStringLiteral("openingModel")).toString() == QStringLiteral("endCorrection"));
    CHECK(without.value(QStringLiteral("surroundings")).toString() == QStringLiteral("wall"));
    CHECK(without.contains(QStringLiteral("innerLoss")));
    // Fassung 10 ohne die Felder: Muendungskorrektur und Gueten, Laenge 0
    QJsonObject ten = json;
    QJsonObject c10 = c;
    c10.remove(QStringLiteral("openingModel"));
    c10.remove(QStringLiteral("surroundings"));
    c10.remove(QStringLiteral("innerLoss"));
    QJsonArray oe10;
    for (const QJsonValue& v : c.value(QStringLiteral("openings")).toArray())
    {
        QJsonObject o = v.toObject();
        o.remove(QStringLiteral("length"));
        oe10.append(o);
    }
    c10[QStringLiteral("openings")] = oe10;
    ten[QStringLiteral("cavity")] = c10;
    ten[QStringLiteral("version")] = 10;
    kp::BuildPlan old;
    REQUIRE(fromJson(ten, old));
    CHECK(old.cavity.model == kp::OpeningModel::MouthOpening);
    CHECK(old.cavity.environment == kp::OpeningEnvironment::Wall);
    CHECK(old.cavity.inner == kp::InnerLoss{});
    CHECK(old.cavity.openings[0].length == 0.0);
    // unbekannte Werte: nicht raten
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
    // KQ61 a: Querschnitt ~ Breite² (Bell Abb. 2.7), auf Bells 27 l gestellt; KQ71 a: die Oeffnungen aus ihrer Geometrie
    // als Kolben in der Wand, der innere Verlust aus Bells Gueten mit nur Oeffnung 6 offen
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
        // der innere Verlust: Bells Gueten mit nur Oeffnung 6 offen ohne deren Abstrahlung (Probe S218: Q 11,0 / 10,8 /
        // 12,7 / 24,8 / 32,1 / 38,0)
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

    // starre Waende: keine Plattenmoden; je Zustand die offenen Oeffnungen mit der Tafel des inneren Verlusts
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
        double knownPlacementDeviation = 0.0;   // bekannte Abweichung der Lage in % (0: in der Schwelle 3 %)
        double knownQFactorDeviation = 0.0;  // bekannte Abweichung der Guete als Verhaeltnis (0: in der Schwelle 1,5)
    };
    // Bell Abb. 4.8, 4.11-4.15 (am Seitenbild gelesen S216, Harfenbericht §24.1): die Oeffnungen vom Diskant her eine
    // nach der anderen geoeffnet, je Zustand Helmholtz und A1-A5; Gueten nur fuer „6“ und „alle“ (q 0: keine)
    // bekannte Abweichungen (Probe S218, Wand): Lagen ausserhalb 3 % mit ihrem Wert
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
            // die Zuordnung ueber die Zahl der Vorzeichenwechsel des Drucks laengs (Helmholtz 0, A1 1, ...)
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
    // die 36 Lagen zusammen (Probe S218, Wand: rms 6,1 %; gebaut S215 mit Muendung 1,83: 7,2 %)
    const double rms = std::sqrt(sum / 36.0);
    MESSAGE("36 placements against Bell: rms ", rms, " %");
    CHECK(rms < 6.5);
    // mit nur Oeffnung 6 offen traegt jede Mode Bells Guete (der innere Verlust ist an ihnen gestellt; die Tafel liegt
    // an Bells Frequenzen, die Moden auf wenigen Prozent daneben)
    for (std::size_t i = 0; i < 6; ++i)
    {
        CAPTURE(i);
        CHECK(qFactorOf(six[i]) == doctest::Approx(states[0].second[i].q).epsilon(0.1));
    }

    // KQ60 a: die Helmholtz-Mode mit allen Oeffnungen bei 190 ± 3 Hz (Bell S. 85, Abb. 4.8 vi), ohne angepassten Wert
    CHECK(std::abs(all[0].frequencyHz - 190.0) <= 3.0);
    // ihr Druck faellt zum Diskant (Bell Abb. 4.8 vi: rund 18 dB von 10 bis 120 cm); mit Oeffnung 6 allein steigt er
    const double falloff = 20.0 * std::log10(std::abs(pressureAt(all[0], r, 0.1) / pressureAt(all[0], r, 1.2)));
    const double rise = 20.0 * std::log10(std::abs(pressureAt(six[0], r, 1.2) / pressureAt(six[0], r, 0.1)));
    MESSAGE("Helmholtz all open: falloff 10 -> 120 cm ", falloff, " dB (Bell about 18); opening 6 alone: rise ", rise, " dB");
    CHECK(std::abs(falloff - 18.0) <= 3.0);
    CHECK(rise > 0.0);
}
