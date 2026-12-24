/**
 ****************************************************************************************
 * @file   test_LoopKoerperLuftraum.cpp
 * @brief  Stufe 34k-5: der Luftraum hinter der Platte des Instrumentkoerpers
 *         (docs/audio/Instrumente_IC_Konzept.md §6: F-K1 a, Entscheid Patrik S196: KQ8 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung.
 *
 * - `eigenRangEins` (Diagonale plus Rang 1) gegen den dichten Loeser von Eigen: Eigenwerte, Rest,
 *   Orthonormalitaet — auch mit einem Eintrag ohne Kopplung und mit zwei gleichen Diagonalwerten.
 * - Die geschlossenen Loesungen: Helmholtz (starre Wand), Kasten (kein Loch: ω² = ω_p² + α a²), zwei
 *   gekoppelte Schwinger (eine Mode der Platte und die Luft im Loch), die Phase von Platte und Luft
 *   an der unteren und der oberen Mode.
 * - Der Hohlraum aus dem Bauplan: Laenge und Masse der Luft im Loch, zwei Loecher parallel, die Datei
 *   (`cavity`, immer geschrieben; Fassung 3 ohne den Block: aus), die Pruefung.
 * - An einer gerechneten Platte mit Loch: `Auswertung::volumen`; ein riesiger Hohlraum laesst die
 *   Moden der Platte, wie sie sind; ein kleiner hebt die Moden mit Volumen und laesst die ohne; die
 *   Summe der Eigenwerte stimmt (Spur).
 * - Die mitgelieferte Oud (KQ10 a, neu gesucht nach KQ42 a–KQ45 a; vom Arbeitsordner aus): der Bauplan mit
 *   drei Loechern samt Rosetten, Steg, Hohlraum und sechs Stegpunkten; der Koerper mit den ersten fuenf Moden
 *   des Instruments ohne den Aufnehmer der Messung (mit ihm treffen sie die Spitzen von Abdallah u. a. 2026,
 *   Abb. 6: 139 / 203 / 280 / 362 / 385 Hz innerhalb von 3 %), Luft- und Deckenmode bewegen den Steg, die
 *   Hauptspitze der Abstrahlung liegt beim 1,5- bis 2,0-Fachen der Luftmode (KQ41 a).
 * - Die mitgelieferte Laute (KQ11 a, KQ12 a; seit S232 LK1 a, LK5 a, LK6 a): die Form der Rauwolf-Laute im
 *   Massstab 625/677,4, acht Stegpunkte, der Rand als Drehfeder; die Stegadmittanz zwischen Chor 1 und 2 mit der
 *   Last der gedaempften Saiten gegen die ganze gemessene Kurve (Woodhouse 2021, Abb. 1; liest die Kurve aus
 *   `docs/modellierung/gezupfte-saite/proben/`): Terzbaender 100–1000 Hz (3 dB), die Spitzen 132 / 277 / 341 /
 *   476 Hz in Lage (5 %) und Hoehe (6 dB), ihre Breiten (30 %), mit den bekannten Abweichungen aus LK6 a.
 * - Das mitgelieferte Cembalo (KQ13 a, KQ15 a, KQ16 a): der Boden des Dulcken 1755 (Bader u. a. 2025) mit
 *   der gemessenen Dicke als Raster, 61 Stegpunkte (die neun Tasten ausserhalb des Dulcken am Rand),
 *   Helmholtz bei starrer Wand 37 Hz, die Daempfung aus der gemessenen Abklingzeit; die gekoppelte Mode
 *   der Luft als bekannte Abweichung festgehalten.
 * - Die mitgelieferte Harfe (KQ19 a–KQ22 a, KQ46 a, KQ48 a, KQ50 a–KQ54 a; seit S215 die Luft als Rohr, KQ57 a,
 *   KQ59 a–KQ64 a): der Bauplan mit Drehfeder an den Bassseiten und den Saiten als Federn an den Oesen; die Lagen der
 *   besaiteten Harfe gegen Bell besaitet (KQ57 a; seit KQ74 a, S219, als Schwelle ab S(1,2), das Paar S(1,1) nur
 *   als Bericht, der Gipfel bei 217 Hz am Messort 17 als bekannte Abweichung); die Verschiebung beim Besaiten gegen
 *   den Koerper ohne Saiten. Der
 *   Fall rechnet die Platte bis 1,5 kHz selbst (die Laengsmoden des Rohrs bis 5 kHz): ohne Saiten die Bodenmode bei
 *   verschlossenen Oeffnungen gegen die Helmholtz-Mode (KQ60 a, 3 %), Lage und Hoehe der Baeuche gegen Bell 1988
 *   (KQ31-2 a) und das Profil von S(1,1)- (KQ60 a) mit den bekannten Abweichungen; die Abstrahlung an den Saiten
 *   33–22 an der besaiteten Platte mit 16 Hoerorten nach KQ36 a, die Saiten als Daempfer, bezogen auf den Median
 *   (KQ54 a, KQ60 a). Zusammen rund 45 s.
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

std::vector<kp::Point2> vieleck(kp::Point2 mitte, double radius, int ecken)
{
    std::vector<kp::Point2> p;
    for (int i = 0; i < ecken; ++i)
    {
        const double w = 2.0 * kPi * i / ecken;
        p.push_back({mitte.x + radius * std::cos(w), mitte.y + radius * std::sin(w)});
    }
    return p;
}

kp::Material fichte()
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

/// Eine Decke mit einem Loch: Rechteck 0,4 m × 0,3 m, 3 mm Fichte, Loch Ø 8 cm neben der Mitte.
kp::BuildPlan decke()
{
    kp::BuildPlan plan;
    plan.title = "Decke mit Loch";
    plan.materials = {fichte()};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {0.4, 0.0}, {0.4, 0.3}, {0.0, 0.3}};
    plan.plate.thickness = 0.003;
    plan.plate.holes = {vieleck({0.27, 0.15}, 0.04, 24)};
    plan.bridgePoints = {{60, {0.12, 0.15}, "Test"}};
    plan.listeningPoints = {{"front", {0.2, 0.15}, 0.5, "Test"}};
    return plan;
}

struct Gerechnet
{
    kp::PlateSystem system;
    std::vector<kp::Mode> moden;  ///< M-orthonormal, aufsteigend
};

/// Die ersten Moden einer Platte (dicht mit Eigen; nur fuer kleine Systeme).
Gerechnet rechne(const kp::BuildPlan& plan, const kp::PlateElement& element, double kante, int wieviele)
{
    Gerechnet g;
    kp::MeshJob a = kp::meshJob(plan, 1000.0);
    a.edge = kante;
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(a);
    REQUIRE_MESSAGE(netz.errorText.empty(), netz.errorText);
    g.system = kp::buildSystem(netz, element, plan);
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
    const Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> loeser(k, m);
    for (int i = 0; i < std::min(wieviele, n); ++i)
    {
        kp::Mode mode;
        mode.frequencyHz = std::sqrt(std::max(0.0, loeser.eigenvalues()(i))) / (2.0 * kPi);
        mode.form.assign(loeser.eigenvectors().col(i).data(), loeser.eigenvectors().col(i).data() + n);
        g.moden.push_back(std::move(mode));
    }
    return g;
}

}  // namespace

TEST_CASE("Loop Koerper 34k-5 Luftraum Rang eins gegen Eigen")
{
    // feste Zufallsfolge (LCG), damit beide Compiler dasselbe rechnen
    std::uint64_t zustand = 12345;
    const auto zufall = [&] {
        zustand = zustand * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<double>(zustand >> 11) / 9007199254740992.0;
    };
    const int n = 40;
    std::vector<double> d(n), z(n);
    for (int i = 0; i < n; ++i)
    {
        d[i] = 1.0e4 + 4.0e6 * zufall();
        z[i] = 2.0 * zufall() - 1.0;
    }
    d[0] = 0.0;      // die Luft im Loch
    z[7] = 0.0;      // eine Mode ohne Volumen
    d[20] = d[11];   // zwei gleiche Diagonalwerte, beide gekoppelt
    const double alpha = 3.0e5;

    const kp::RankOne e = kp::eigenRankOne(d, z, alpha);
    REQUIRE(e.values.size() == static_cast<std::size_t>(n));

    Eigen::MatrixXd a = Eigen::MatrixXd::Zero(n, n);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) a(i, j) = (i == j ? d[i] : 0.0) + alpha * z[i] * z[j];
    const Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> dicht(a);
    const double skala = dicht.eigenvalues()(n - 1);
    double groessterRest = 0.0;
    for (int m = 0; m < n; ++m)
    {
        CAPTURE(m);
        CHECK(std::abs(e.values[m] - dicht.eigenvalues()(m)) <= 1e-11 * skala);
        const Eigen::Map<const Eigen::VectorXd> v(e.vectors[m].data(), n);
        CHECK(v.norm() == doctest::Approx(1.0).epsilon(1e-12));
        groessterRest = std::max(groessterRest, (a * v - e.values[m] * v).norm() / skala);
        for (int l = 0; l < m; ++l)
        {
            const Eigen::Map<const Eigen::VectorXd> u(e.vectors[l].data(), n);
            CHECK(std::abs(u.dot(v)) < 1e-8);
        }
    }
    MESSAGE("groesster Rest ", groessterRest);
    CHECK(groessterRest < 1e-10);
    // die Mode ohne Volumen bleibt, wie sie ist
    bool gefunden = false;
    for (int m = 0; m < n; ++m)
        if (e.values[m] == d[7] && std::abs(std::abs(e.vectors[m][7]) - 1.0) < 1e-15) gefunden = true;
    CHECK(gefunden);
    // die Spur: Σλ = Σd + α Σz²
    double spur = 0.0, soll = 0.0;
    for (int i = 0; i < n; ++i)
    {
        spur += e.values[i];
        soll += d[i] + alpha * z[i] * z[i];
    }
    CHECK(spur == doctest::Approx(soll).epsilon(1e-12));

    // leer und falsche Laengen
    CHECK(kp::eigenRankOne({}, {}, 1.0).values.empty());
    CHECK(kp::eigenRankOne({1.0, 2.0}, {1.0}, 1.0).values.empty());
}

TEST_CASE("Loop Koerper 34k-5 Luftraum geschlossene Loesungen")
{
    kp::AirCavityQuantities g;
    const double rho = 1.2, c = 343.0, volumen = 0.012;
    g.alpha = rho * c * c / volumen;
    const double flaeche = 5.0e-3, laenge = 0.07;
    g.acousticMass = rho * laenge / flaeche;
    g.holes = {{{0.0, 0.0}, flaeche, laenge, 1.0}};
    const double fh = c / (2.0 * kPi) * std::sqrt(flaeche / (volumen * laenge));
    CHECK(g.helmholtzHz() == doctest::Approx(fh).epsilon(1e-12));

    // starre Wand (kein Volumen der Mode): die Luft schwingt bei Helmholtz, die Platte bleibt
    {
        const auto m = kp::coupleAirCavity({200.0}, {0.0}, g);
        REQUIRE(m.size() == 2);
        CHECK(m[0].frequencyHz == doctest::Approx(fh).epsilon(1e-10));
        CHECK(m[0].airShare == doctest::Approx(1.0));
        CHECK(m[1].frequencyHz == doctest::Approx(200.0).epsilon(1e-12));
        CHECK(m[1].airShare == doctest::Approx(0.0));
        CHECK(std::abs(m[1].plate[0]) == doctest::Approx(1.0));
    }
    // Kasten ohne Loch: die Luft ist eine Feder mehr, ω² = ω_p² + α a²
    {
        kp::AirCavityQuantities zu = g;
        zu.acousticMass = 0.0;
        zu.holes.clear();
        const double a = 0.02;  // m²/√kg
        const auto m = kp::coupleAirCavity({150.0, 300.0}, {a, 0.0}, zu);
        REQUIRE(m.size() == 2);
        const double soll = std::sqrt(std::pow(2.0 * kPi * 150.0, 2) + zu.alpha * a * a) / (2.0 * kPi);
        CHECK(m[0].frequencyHz == doctest::Approx(soll).epsilon(1e-10));
        CHECK(m[0].opening == 0.0);
        CHECK(m[1].frequencyHz == doctest::Approx(300.0).epsilon(1e-12));
    }
    // zwei gekoppelte Schwinger: eine Mode der Platte und die Luft im Loch
    {
        const double fp = 180.0, a = 0.03;
        const double kp2 = std::pow(2.0 * kPi * fp, 2) + g.alpha * a * a, kh2 = g.alpha / g.acousticMass;
        const double wurzel = std::sqrt(std::pow(kp2 - kh2, 2) + 4.0 * g.alpha * g.alpha * a * a / g.acousticMass);
        const double unten = std::sqrt((kp2 + kh2 - wurzel) / 2.0) / (2.0 * kPi), oben = std::sqrt((kp2 + kh2 + wurzel) / 2.0) / (2.0 * kPi);
        const auto m = kp::coupleAirCavity({fp}, {a}, g);
        REQUIRE(m.size() == 2);
        CHECK(m[0].frequencyHz == doctest::Approx(unten).epsilon(1e-10));
        CHECK(m[1].frequencyHz == doctest::Approx(oben).epsilon(1e-10));
        MESSAGE("Platte ", fp, " Hz, Helmholtz ", fh, " Hz -> gekoppelt ", m[0].frequencyHz, " und ", m[1].frequencyHz, " Hz");
        // die untere liegt unter beiden, die obere ueber beiden
        CHECK(m[0].frequencyHz < std::min(fp, fh));
        CHECK(m[1].frequencyHz > std::max(fp, fh));
        // an der unteren Mode gehen Platte und Luft gegeneinander (tritt die Platte heraus, stroemt Luft hinein),
        // an der oberen miteinander
        CHECK(m[0].opening * (a * m[0].plate[0]) < 0.0);
        CHECK(m[1].opening * (a * m[1].plate[0]) > 0.0);
        CHECK(m[0].airShare + m[1].airShare == doctest::Approx(1.0).epsilon(1e-12));
    }
    // ohne Hohlraum keine Kopplung
    CHECK(kp::coupleAirCavity({100.0}, {0.01}, kp::AirCavityQuantities{}).empty());
}

TEST_CASE("Loop Koerper 34k-5 Luftraum Bauplan und Datei")
{
    kp::BuildPlan plan = decke();
    CHECK_FALSE(plan.cavity.an());
    CHECK(kp::airCavityQuantities(plan, 1.2, 343.0).alpha == 0.0);
    plan.cavity = {0.012, 1.7, 25.0, "Test"};
    REQUIRE(kp::check(plan).empty());

    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, 1.2, 343.0);
    REQUIRE(g.holes.size() == 1);
    const double flaeche = kp::area(plan.plate.holes[0]);
    const double radius = std::sqrt(flaeche / kPi);
    CHECK(g.holes[0].center.x == doctest::Approx(0.27).epsilon(1e-9));
    CHECK(g.holes[0].center.y == doctest::Approx(0.15).epsilon(1e-9));
    CHECK(g.holes[0].length == doctest::Approx(0.003 + 1.7 * radius).epsilon(1e-12));
    CHECK(g.holes[0].share == doctest::Approx(1.0));
    CHECK(g.helmholtzHz() == doctest::Approx(343.0 / (2.0 * kPi) * std::sqrt(flaeche / (0.012 * (0.003 + 1.7 * radius)))).epsilon(1e-12));

    // zwei gleiche Loecher liegen parallel: die halbe Masse, Helmholtz um √2 hoeher, der Fluss je zur Haelfte
    kp::BuildPlan zwei = plan;
    zwei.plate.holes.push_back(vieleck({0.10, 0.08}, 0.04, 24));
    REQUIRE(kp::check(zwei).empty());
    const kp::AirCavityQuantities g2 = kp::airCavityQuantities(zwei, 1.2, 343.0);
    CHECK(g2.acousticMass == doctest::Approx(g.acousticMass / 2.0).epsilon(1e-9));
    CHECK(g2.helmholtzHz() == doctest::Approx(g.helmholtzHz() * std::sqrt(2.0)).epsilon(1e-9));
    CHECK(g2.holes[0].share == doctest::Approx(0.5).epsilon(1e-9));

    // ein Hohlraum ohne Loch ist zu
    kp::BuildPlan zu = plan;
    zu.plate.holes.clear();
    CHECK(kp::airCavityQuantities(zu, 1.2, 343.0).acousticMass == 0.0);
    CHECK(kp::airCavityQuantities(zu, 1.2, 343.0).alpha > 0.0);

    // die Datei: `cavity` immer geschrieben, Hin- und Rueckweg, Fassung 3 ohne den Block
    const QJsonObject json = alsJson(plan);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    for (const char* feld : {"volume", "endCorrection", "q", "source"}) CHECK_MESSAGE(c.contains(QLatin1String(feld)), feld);
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == plan);
    CHECK(alsJson(kp::BuildPlan{}).contains(QStringLiteral("cavity")));
    QJsonObject drei = json;
    drei.remove(QStringLiteral("cavity"));
    drei[QStringLiteral("version")] = 3;
    kp::BuildPlan alt;
    REQUIRE(fromJson(drei, alt));
    CHECK_FALSE(alt.cavity.an());
    CHECK(alt.cavity == kp::Cavity{});

    // die Pruefung
    const auto befundMit = [](const kp::BuildPlan& p, const char* stueck) {
        for (const std::string& b : kp::check(p))
            if (b.find(stueck) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan falsch = plan;
    falsch.cavity.volumeM3 = -1.0;
    CHECK(befundMit(falsch, "cavity: volume"));
    falsch = plan;
    falsch.cavity.qFactor = 0.0;
    CHECK(befundMit(falsch, "cavity: quality"));
    falsch = plan;
    falsch.cavity.mouthOpening = -0.1;
    CHECK(befundMit(falsch, "cavity: end correction"));
}

TEST_CASE("Loop Koerper 34k-5 Luftraum Oeffnungen ausserhalb der Platte (KQ17 a)")
{
    // eine Decke ohne Loch: der Hohlraum ist zu, bis er eine Oeffnung in der Schale bekommt
    kp::BuildPlan plan = decke();
    plan.plate.holes.clear();
    plan.cavity = {0.027, 1.7, 25.0, "Test"};
    REQUIRE(kp::check(plan).empty());
    CHECK(kp::airCavityQuantities(plan, 1.2, 343.0).acousticMass == 0.0);

    const double flaeche = 0.0091, lippe = 0.016;
    plan.cavity.openings.push_back({{0.1, 0.2}, -0.15, flaeche, lippe, "Test"});
    REQUIRE(kp::check(plan).empty());
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, 1.2, 343.0);
    REQUIRE(g.holes.size() == 1);
    const double radius = std::sqrt(flaeche / kPi);
    // Helmholtz mit einer Oeffnung: f = c/2π · √(A / (V (Lippe + Muendung · Radius)))
    CHECK(g.holes[0].length == doctest::Approx(lippe + 1.7 * radius).epsilon(1e-12));
    CHECK(g.holes[0].free);
    CHECK(g.holes[0].height == doctest::Approx(-0.15));
    CHECK(g.holes[0].share == doctest::Approx(1.0));
    CHECK(g.helmholtzHz() == doctest::Approx(343.0 / (2.0 * kPi) * std::sqrt(flaeche / (0.027 * (lippe + 1.7 * radius)))).epsilon(1e-12));

    // zwei gleiche Oeffnungen parallel: halbe Masse; ein Loch der Platte und eine Oeffnung gleicher Flaeche
    // und Laenge teilen sich den Fluss zur Haelfte
    kp::BuildPlan zwei = plan;
    zwei.cavity.openings.push_back({{0.3, 0.2}, -0.15, flaeche, lippe, "Test"});
    const kp::AirCavityQuantities g2 = kp::airCavityQuantities(zwei, 1.2, 343.0);
    CHECK(g2.acousticMass == doctest::Approx(g.acousticMass / 2.0).epsilon(1e-12));
    CHECK(g2.helmholtzHz() == doctest::Approx(g.helmholtzHz() * std::sqrt(2.0)).epsilon(1e-12));
    kp::BuildPlan gemischt = decke();
    gemischt.cavity = {0.012, 1.7, 25.0, "Test"};
    const double lochFlaeche = kp::area(gemischt.plate.holes[0]);
    gemischt.cavity.openings.push_back({{0.4, 0.1}, -0.1, lochFlaeche, 0.003, "Test"});  // Lippe = Dicke der Platte
    const kp::AirCavityQuantities g3 = kp::airCavityQuantities(gemischt, 1.2, 343.0);
    REQUIRE(g3.holes.size() == 2);
    CHECK_FALSE(g3.holes[0].free);
    CHECK(g3.holes[1].free);
    CHECK(g3.holes[0].share == doctest::Approx(0.5).epsilon(1e-9));
    CHECK(g3.holes[1].share == doctest::Approx(0.5).epsilon(1e-9));

    // die Abstrahlung: ein Loch der Platte strahlt in den Halbraum (ρ/2π), eine Oeffnung frei (ρ/4π) von
    // ihrem Ort aus — an einem Hoerort gleich weit von beiden die Haelfte
    std::vector<kp::ListeningPoint> orte{{"vorn", {0.27, 0.15}, 0.5, "Test"}};
    kp::AirCavityQuantities nurLoch, nurOeffnung;
    nurLoch.holes.push_back({{0.27, 0.15}, 0.01, 0.05, 1.0, 0.0, false});
    nurOeffnung.holes.push_back({{0.27, 0.15}, 0.01, 0.05, 1.0, 0.0, true});
    const auto a = kp::holeRadiation(nurLoch, orte, kp::Air{}, 200.0, 1.0);
    const auto b = kp::holeRadiation(nurOeffnung, orte, kp::Air{}, 200.0, 1.0);
    CHECK(std::abs(a[0]) == doctest::Approx(kp::Air{}.density / (2.0 * kPi) / 0.5).epsilon(1e-12));
    CHECK(std::abs(b[0]) == doctest::Approx(std::abs(a[0]) / 2.0).epsilon(1e-12));
    // die Oeffnung 0,15 m hinter der Platte ist vom Hoerort 0,5 m davor 0,65 m entfernt
    nurOeffnung.holes[0].height = -0.15;
    const auto hinten = kp::holeRadiation(nurOeffnung, orte, kp::Air{}, 200.0, 1.0);
    CHECK(std::abs(hinten[0]) == doctest::Approx(kp::Air{}.density / (4.0 * kPi) / 0.65).epsilon(1e-12));

    // die Datei: `openings` immer geschrieben (seit Fassung 5), Hin- und Rueckweg; Fassung 4 ohne die Liste lesbar
    const QJsonObject json = alsJson(zwei);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject c = json.value(QStringLiteral("cavity")).toObject();
    REQUIRE(c.value(QStringLiteral("openings")).toArray().size() == 2);
    const QJsonObject eins = c.value(QStringLiteral("openings")).toArray()[0].toObject();
    for (const char* feld : {"x", "y", "z", "area", "lipLength", "source"}) CHECK_MESSAGE(eins.contains(QLatin1String(feld)), feld);
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == zwei);
    CHECK(alsJson(kp::BuildPlan{}).value(QStringLiteral("cavity")).toObject().contains(QStringLiteral("openings")));
    QJsonObject vier = json;
    QJsonObject cVier = c;
    cVier.remove(QStringLiteral("openings"));
    vier[QStringLiteral("cavity")] = cVier;
    vier[QStringLiteral("version")] = 4;
    kp::BuildPlan alt;
    REQUIRE(fromJson(vier, alt));
    CHECK(alt.cavity.openings.empty());
    CHECK(alt.cavity.volumeM3 == doctest::Approx(0.027));
    // ein Bauplan mit Oeffnung hat einen anderen Abdruck als ohne
    CHECK(buildPlanFingerprint(zwei) != buildPlanFingerprint(plan));

    // die Pruefung
    const auto befundMit = [](const kp::BuildPlan& p, const char* stueck) {
        for (const std::string& b : kp::check(p))
            if (b.find(stueck) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan falsch = plan;
    falsch.cavity.openings[0].area = 0.0;
    CHECK(befundMit(falsch, "cavity: the area"));
    falsch = plan;
    falsch.cavity.openings[0].lip = -0.01;
    CHECK(befundMit(falsch, "cavity: the lip length"));
    falsch = plan;
    falsch.cavity.volumeM3 = 0.0;
    CHECK(befundMit(falsch, "cavity: openings need a volume"));
}

TEST_CASE("Loop Koerper 34k-5 Luftraum an der gerechneten Platte")
{
    kp::BuildPlan plan = decke();
    const kp::LagrangeTriangle element(3);
    const Gerechnet r = rechne(plan, element, 0.05, 8);
    REQUIRE(r.moden.size() == 8);
    const kp::Air luft;
    const kp::Evaluation auswertung(r.system, element, plan.bridgePoints, plan.listeningPoints, luft, plan.damping);

    // das Volumen einer Form: w = 1 an jedem freien Knoten gibt (fast) die Flaeche der Platte — am eingespannten
    // Rand faellt die Form auf 0, also etwas weniger; und es ist linear
    std::vector<double> eins(static_cast<std::size_t>(r.system.k.n), 0.0);
    for (std::size_t q = 0; q < r.system.nodes.size(); ++q)
        if (const int g = r.system.free[3 * q]; g >= 0) eins[static_cast<std::size_t>(g)] = 1.0;
    const double flaeche = kp::area(plan.plate);
    CHECK(auswertung.volumeM3(eins) < flaeche);
    CHECK(auswertung.volumeM3(eins) > 0.7 * flaeche);
    std::vector<double> summe = r.moden[0].form;
    for (std::size_t i = 0; i < summe.size(); ++i) summe[i] += 2.0 * r.moden[2].form[i];
    CHECK(auswertung.volumeM3(summe) ==
          doctest::Approx(auswertung.volumeM3(r.moden[0].form) + 2.0 * auswertung.volumeM3(r.moden[2].form)).epsilon(1e-10));
    // die erste Mode der eingespannten Platte hat einen Bauch: sie verdraengt Volumen
    CHECK(std::abs(auswertung.volumeM3(r.moden[0].form)) > 1e-3);

    // ein riesiger Hohlraum: eine Mode der Luft nahe 0 Hz, die Moden der Platte bleiben
    plan.cavity = {1.0e9, 1.7, 30.0, "Test"};
    {
        const kp::WithAirCavity ml = kp::withAirCavity(auswertung, plan, luft, r.moden);
        REQUIRE(ml.modes.size() == 9);
        CHECK(ml.modes[0].frequencyHz < 0.1);
        CHECK(ml.airShare[0] == doctest::Approx(1.0).epsilon(1e-6));
        CHECK(ml.modes[0].lossFactor == doctest::Approx(1.0 / 30.0).epsilon(1e-6));
        for (std::size_t k = 0; k < r.moden.size(); ++k)
        {
            CAPTURE(k);
            const kp::ModeInBody allein = auswertung.values(r.moden[k]);
            const kp::ModeInBody& mit = ml.modes[k + 1];
            CHECK(mit.frequencyHz == doctest::Approx(allein.frequencyHz).epsilon(1e-6));
            CHECK(std::abs(mit.atBridgePoint[0]) == doctest::Approx(std::abs(allein.atBridgePoint[0])).epsilon(1e-4));
            CHECK(std::abs(mit.radiation[0]) == doctest::Approx(std::abs(allein.radiation[0])).epsilon(1e-3));
            CHECK(mit.lossFactor == doctest::Approx(allein.lossFactor).epsilon(1e-4));
        }
    }

    // ein Hohlraum von 12 Litern
    plan.cavity = {0.012, 1.7, 30.0, "Test"};
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, luft.density, luft.speedOfSound);
    const kp::WithAirCavity ml = kp::withAirCavity(auswertung, plan, luft, r.moden);
    REQUIRE(ml.modes.size() == 9);
    MESSAGE("Helmholtz starr ", g.helmholtzHz(), " Hz; Platte allein ", r.moden[0].frequencyHz, " / ", r.moden[1].frequencyHz, " / ",
            r.moden[2].frequencyHz, " Hz; gekoppelt ", ml.modes[0].frequencyHz, " / ", ml.modes[1].frequencyHz, " / ", ml.modes[2].frequencyHz,
            " / ", ml.modes[3].frequencyHz, " Hz");
    // die unterste liegt unter Helmholtz und unter der ersten Mode der Platte, aufsteigend
    CHECK(ml.modes[0].frequencyHz < g.helmholtzHz());
    CHECK(ml.modes[0].frequencyHz < r.moden[0].frequencyHz);
    for (std::size_t k = 1; k < ml.modes.size(); ++k) CHECK(ml.modes[k].frequencyHz >= ml.modes[k - 1].frequencyHz);
    // Verschachtelung: zwischen zwei Moden der Platte liegt hoechstens eine gekoppelte mehr; keine faellt
    for (std::size_t k = 0; k < r.moden.size(); ++k) CHECK(ml.modes[k + 1].frequencyHz >= r.moden[k].frequencyHz * (1.0 - 1e-12));
    // die Spur: Σω² gekoppelt = Σω² Platte + α (Σa² + 1/M_a)
    double spur = 0.0, soll = g.alpha / g.acousticMass;
    for (const kp::ModeInBody& m : ml.modes) spur += std::pow(2.0 * kPi * m.frequencyHz, 2);
    for (const kp::Mode& m : r.moden)
        soll += std::pow(2.0 * kPi * m.frequencyHz, 2) + g.alpha * std::pow(auswertung.volumeM3(m.form), 2);
    CHECK(spur == doctest::Approx(soll).epsilon(1e-9));
    // der Anteil der Luft summiert sich ueber alle Moden zu 1
    double luftSumme = 0.0;
    for (const double a : ml.airShare) luftSumme += a;
    CHECK(luftSumme == doctest::Approx(1.0).epsilon(1e-9));
    // jede gekoppelte Form ist wieder M-normiert bis auf den Anteil der Luft: Σ platte² = 1 − luftAnteil —
    // geprueft ueber die Mode mit dem groessten Anteil der Luft: sie strahlt auch ueber das Loch
    const std::size_t luftMode = static_cast<std::size_t>(std::max_element(ml.airShare.begin(), ml.airShare.end()) - ml.airShare.begin());
    CHECK(luftMode == 0);
    const kp::ModeInBody nurPlatte = auswertung.values(ml.shapes[0]);
    CHECK(std::abs(ml.modes[0].radiation[0] - nurPlatte.radiation[0]) > 1e-6);
    CHECK(ml.modes[0].lossFactor > 0.0);
    // jede Mode traegt ihren Anteil der Luft (Koerper Fassung 3)
    for (std::size_t k = 0; k < ml.modes.size(); ++k) CHECK(ml.modes[k].airShare == ml.airShare[k]);
}

TEST_CASE("Loop Koerper 34k-5 Luftraum die mitgelieferte Oud (KQ10 a, KQ42 a bis KQ45 a)")
{
    const QString stamm = QStringLiteral("asset/loop/instrument_bodies/oud");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(stamm + QLatin1String(kBuildPlanExtension), plan), "die Test-Exe aus dem Projekt-Root starten");
    const std::vector<std::string> befunde = kp::check(plan);
    for (const std::string& b : befunde) MESSAGE(b);
    CHECK(befunde.empty());

    // Abdallah u. a. 2026: Holz Tab. 1, sieben Balken Tab. 2, drei Loecher R 5,3 / 2,0 / 2,0 cm (Abb. 3)
    const kp::Material* holz = kp::findMaterial(plan, "sitka");
    REQUIRE(holz);
    CHECK(holz->density == doctest::Approx(460.0));
    CHECK(holz->ex == doctest::Approx(10.34e9));
    CHECK(plan.plate.grainAngleDegrees == doctest::Approx(90.0));
    // sieben Balken (Tab. 2) und drei Ringe, die die Masse der Rosetten tragen (KQ44 a)
    REQUIRE(plan.ribs.size() == 10);
    CHECK(plan.plate.thickness == doctest::Approx(0.00223));
    REQUIRE(plan.plate.holes.size() == 3);
    const double soll[3] = {kPi * 0.053 * 0.053, kPi * 0.02 * 0.02, kPi * 0.02 * 0.02};
    for (std::size_t j = 0; j < 3; ++j) CHECK(std::abs(kp::area(plan.plate.holes[j])) == doctest::Approx(soll[j]).epsilon(1e-4));
    // KQ42 a: die Balken reichen bis 2 mm vor den Rand (Abb. 3 zeichnet 10–16,5 mm; so gebaut liegt der Bauch der
    // strahlenden Mode im Lochfeld statt am Steg), keiner beruehrt den Umriss
    const auto zumUmriss = [&plan](const kp::Point2& p) {
        double naechster = 1.0;
        const std::size_t n = plan.plate.outline.size();
        for (std::size_t j = 0; j < n; ++j)
        {
            const kp::Point2& a = plan.plate.outline[j];
            const kp::Point2& b = plan.plate.outline[(j + 1) % n];
            const double dx = b.x - a.x, dy = b.y - a.y;
            const double l2 = dx * dx + dy * dy;
            const double t = l2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0) : 0.0;
            naechster = std::min(naechster, std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy));
        }
        return naechster;
    };
    for (std::size_t j = 0; j < 7; ++j)
    {
        const kp::Rib& r = plan.ribs[j];
        CAPTURE(r.name);
        CHECK(r.material == "sitka");
        for (const kp::Point2& ende : {r.line.front(), r.line.back()})
        {
            if (std::abs(ende.x) < 0.08) continue;  // die inneren Enden der Balken 4 und 5 am grossen Loch
            CHECK(zumUmriss(ende) > 0.0005);
            CHECK(zumUmriss(ende) < 0.0021);
        }
    }
    // KQ44 a: die Rosetten als Masse am Lochrand — je Loch ein weicher Ring mit eigenem Werkstoff, 11,4 / 1 / 1 g,
    // fast ohne Steife (E 10 MPa gegen 10 GPa des Holzes)
    const double rosetteGramm[3] = {11.4, 1.0, 1.0};
    for (std::size_t j = 0; j < 3; ++j)
    {
        const kp::Rib& r = plan.ribs[7 + j];
        CAPTURE(r.name);
        const kp::Material* werkstoff = kp::findMaterial(plan, r.material);
        REQUIRE(werkstoff);
        CHECK(werkstoff->ex == doctest::Approx(1.0e7));
        CHECK_FALSE(werkstoff->source.empty());
        double laenge = 0.0;
        for (std::size_t q = 0; q + 1 < r.line.size(); ++q) laenge += std::hypot(r.line[q + 1].x - r.line[q].x, r.line[q + 1].y - r.line[q].y);
        CHECK(1000.0 * werkstoff->density * laenge * r.width.front() * r.height.front() == doctest::Approx(rosetteGramm[j]).epsilon(0.01));
    }
    // der Steg: 17 cm lang (Abb. 3), Querschnitt und Holz angenommen und angepasst, 24,5 g
    REQUIRE(plan.bridges.size() == 1);
    {
        const kp::Rib& steg = plan.bridges[0];
        const kp::Material* werkstoff = kp::findMaterial(plan, steg.material);
        REQUIRE(werkstoff);
        const double laenge = steg.line.back().x - steg.line.front().x;
        CHECK(laenge == doctest::Approx(0.17));
        CHECK(steg.line.front().y == doctest::Approx(0.09));
        CHECK(1000.0 * werkstoff->density * laenge * steg.width.front() * steg.height.front() == doctest::Approx(24.5).epsilon(0.01));
    }
    // der Hohlraum: die Schale 21 cm tief, 20,6 l
    REQUIRE(plan.cavity.an());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.0206).epsilon(0.005));
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
    CHECK(plan.cavity.mouthOpening == doctest::Approx(1.52));
    CHECK(g.helmholtzHz() == doctest::Approx(161.4).epsilon(0.01));
    // sechs Choere, arabische Stimmung C2 F2 A2 D3 G3 C4, am Steg 9 cm vom unteren Ende
    REQUIRE(plan.bridgePoints.size() == 6);
    const int tasten[6] = {36, 41, 45, 50, 55, 60};
    for (std::size_t s = 0; s < 6; ++s)
    {
        CHECK(plan.bridgePoints[s].key == tasten[s]);
        CHECK(plan.bridgePoints[s].place.y == doctest::Approx(0.09));
        CHECK_FALSE(plan.bridgePoints[s].source.empty());
    }
    CHECK(plan.bridgePoints[5].place.x - plan.bridgePoints[0].place.x == doctest::Approx(0.055));
    CHECK_FALSE(plan.damping.source.empty());

    // der Koerper: die ersten fuenf Moden des Instruments. Der Bauplan beschreibt die Oud OHNE den Aufnehmer der
    // Messung (KQ43 a); mit ihm (5,8 g am Antwortpunkt 3, als Massenaenderung im Modenraum gerechnet:
    // `…/proben/2026-11-19_S209_oud_suche/oud_kopie_pruefen.py`) liegen sie bei 139,4 / 203,4 / 274,7 / 351,2 / 389,1 Hz —
    // gegen die Spitzen der gemessenen Kurve (Abdallah u. a. 2026 Abb. 6) 139 / 203 / 280 / 362 / 385 Hz sind das
    // +0,3 / +0,2 / −1,9 / −3,0 / +1,1 %. Die Spitze bei 101 Hz hat kein Gegenstueck (KQ42 a). Hier festgehalten
    // sind die Lagen des Instruments, je auf 1 %.
    kp::Body k;
    REQUIRE(loadBody(stamm + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    const double lagen[5] = {141.1, 214.1, 274.7, 372.5, 389.2};
    for (std::size_t j = 0; j < 5; ++j)
    {
        CAPTURE(j);
        CHECK(k.modes[j].frequencyHz == doctest::Approx(lagen[j]).epsilon(0.01));
    }
    // KQ42 a: die unterste ist die Mode der Luft (139 Hz gemessen), die zweite die erste Deckenmode (203 Hz); beide
    // bewegen den Steg, alle sechs Stegpunkte gleichsinnig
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
    // die gegengleiche Mode (373 Hz) hat keine Luft und bewegt die beiden Enden des Stegs gegeneinander
    CHECK(k.modes[3].airShare < 0.01);
    CHECK(k.modes[3].atBridgePoint[0] * k.modes[3].atBridgePoint[5] < 0.0);

    // KQ41 a (Ziel 3 von KQ38 a): die Hauptspitze der Abstrahlung liegt beim 1,5- bis 2,0-Fachen der Luftmode
    // (Degirmenli 2017: 1,7; Degirmenli 2023: 1,5–1,6; vor S209: 2,7). Schalldruck am Hoerort je Kraft am Steg,
    // quadratisches Mittel ueber die Stegpunkte der Choere 6, 3 und 1.
    REQUIRE(k.bridgeKeys.size() == 6);
    REQUIRE_FALSE(k.listeningPoints.empty());
    auto druckDb = [&k](double hz) {
        const double om = 2.0 * kPi * hz;
        double summe = 0.0;
        for (const std::size_t s : {std::size_t{0}, std::size_t{3}, std::size_t{5}})
        {
            std::complex<double> p = 0.0;
            for (const kp::ModeInBody& m : k.modes)
            {
                const double omn = 2.0 * kPi * m.frequencyHz;
                p += -om * om * m.atBridgePoint[s] * m.radiation[0] / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            summe += std::norm(p);
        }
        return 10.0 * std::log10(summe / 3.0);
    };
    double luftHz = 0.0, luftDb = -1e9, hauptHz = 0.0, hauptDb = -1e9;
    for (double hz = 120.0; hz <= 160.0; hz += 0.5)
        if (const double d = druckDb(hz); d > luftDb) luftDb = d, luftHz = hz;
    for (double hz = 170.0; hz <= 400.0; hz += 0.5)
        if (const double d = druckDb(hz); d > hauptDb) hauptDb = d, hauptHz = hz;
    CAPTURE(luftHz);
    CAPTURE(hauptHz);
    CHECK(hauptHz / luftHz > 1.5);
    CHECK(hauptHz / luftHz < 2.0);
    CHECK(hauptDb > luftDb);
    // Bekannte Abweichungen, die die Koerperdatei nicht traegt und die deshalb im Bericht stehen
    // (`…/2026-11-19_S207_spruenge_je_taste.md` §12, KQ45 a): Ziel 2 von KQ38 a (am Antwortpunkt 3 gewinnt die
    // gegengleiche Mode um 4,4 dB) und die Schwellen von KQ36 a (Spanne 19,9 LU, groesster Sprung 14,3 LU).
}

TEST_CASE("Loop Koerper 34k-5 Luftraum die mitgelieferte Laute (KQ11 a, KQ12 a, LK1 a, LK6 a)")
{
    const QString stamm = QStringLiteral("asset/loop/instrument_bodies/lute");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(stamm + QLatin1String(kBuildPlanExtension), plan), "die Test-Exe aus dem Projekt-Root starten");
    const std::vector<std::string> befunde = kp::check(plan);
    for (const std::string& b : befunde) MESSAGE(b);
    CHECK(befunde.empty());

    // KQ12 a: die Form der Rauwolf-Laute (475 x 326,5 mm, Rose 110 mm, Steg 139 mm), mal 625/677,4
    const double massstab = 625.0 / 677.4;
    double laenge = 0.0, breite = 0.0;
    for (const kp::Point2& u : plan.plate.outline)
    {
        laenge = std::max(laenge, u.y);
        breite = std::max(breite, 2.0 * std::abs(u.x));
    }
    CHECK(laenge == doctest::Approx(0.4748 * massstab).epsilon(0.002));
    CHECK(breite == doctest::Approx(0.3265 * massstab).epsilon(0.005));
    REQUIRE(plan.plate.holes.size() == 1);
    // die Rose zu 84 % offen (LK5 a, aus der Suche S231)
    CHECK(std::abs(kp::area(plan.plate.holes[0])) == doctest::Approx(0.839032 * kPi * std::pow(0.055 * massstab, 2)).epsilon(1e-3));
    REQUIRE(plan.bridges.size() == 1);
    CHECK(plan.bridges[0].line.back().x - plan.bridges[0].line.front().x == doctest::Approx(0.139 * massstab).epsilon(1e-3));
    // sieben Querbalken, der durch die Rose geteilt; jeder reicht bis an die Muschel
    CHECK(plan.ribs.size() == 8);
    // der Hohlraum: 14,0 l der Zeichnung mal Massstab hoch drei
    REQUIRE(plan.cavity.an());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.014 * massstab * massstab * massstab).epsilon(1e-3));
    // acht Choere in G (Woodhouse & Lynch-Aird 2019 Tab. II): D2 F2 G2 C3 F3 A3 D4 G4
    REQUIRE(plan.bridgePoints.size() == 8);
    const int tasten[8] = {38, 41, 43, 48, 53, 57, 62, 67};
    for (std::size_t s = 0; s < 8; ++s)
    {
        CHECK(plan.bridgePoints[s].key == tasten[s]);
        CHECK_FALSE(plan.bridgePoints[s].source.empty());
    }
    CHECK_FALSE(plan.damping.source.empty());
    // LK5 a: der Rand als eine Drehfeder (aus der Suche S231)
    CHECK(plan.rim.isElastic());
    CHECK(plan.rim.torsionSpring == doctest::Approx(2.58e4).epsilon(0.01));

    kp::Body k;
    REQUIRE(loadBody(stamm + QLatin1String(kBodyExtension), k));
    // die Decke von LK5 a ist steifer als die vorige (2,86 statt 1,8 mm): 87 Moden bis 5 kHz
    REQUIRE(k.modes.size() > 80);
    // die unterste ist die Mode der Luft
    CHECK(k.modes[0].airShare > 0.85);
    CHECK(k.modes[0].frequencyHz == doctest::Approx(132.0).epsilon(0.02));

    // LK1 a (erweitert KQ11 a): die Stegadmittanz zwischen Chor 1 und 2 (Mittel der beiden Stegpunkte), mit der Last
    // der gedaempften Saiten (2,47 N s/m), gegen die gemessene Kurve (Woodhouse 2021 Abb. 1, aus dem Bild gelesen):
    // (1) je Terzband 100-1000 Hz das Mittel Modell minus Messung <= 3 dB, (2) die vier Spitzen in Lage 5 % und Hoehe
    // 6 dB, (3) die Breite bei -3 dB der Spitzen 132 / 341 / 476 Hz auf 30 %. Messkette wie im Suchgeruest
    // `…/gezupfte-saite/proben/2026-12-02_S231_laute_suche.py` (`ziele`). Bekannte Abweichungen mit Wert (LK6 a): rot,
    // wenn eine waechst oder verschwindet.
    const double saiten = 2.47;
    auto admittanzDb = [&](double hz) {
        const double om = 2.0 * kPi * hz;
        std::complex<double> y = 0.0;
        for (const kp::ModeInBody& m : k.modes)
        {
            const double phi = 0.5 * (m.atBridgePoint[6] + m.atBridgePoint[7]);
            const double omn = 2.0 * kPi * m.frequencyHz;
            y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
        }
        y /= 1.0 + saiten * y;
        return 20.0 * std::log10(std::abs(y));
    };
    // eine Groesse gegen ihre Schranke; eine bekannte Abweichung (wert != 0) liegt ausserhalb und waechst nicht
    auto pruefe = [](const char* was, double gemessen, double schranke, double bekannt, double spiel) {
        CAPTURE(was);
        CAPTURE(gemessen);
        if (bekannt == 0.0)
        {
            CHECK(std::abs(gemessen) <= schranke);
            return;
        }
        CAPTURE(bekannt);
        CHECK(std::abs(gemessen) > schranke);
        CHECK(std::abs(gemessen) < std::abs(bekannt) + spiel);
        CHECK(gemessen * bekannt > 0.0);
    };

    // (1) Terzbaender: die Messung aus der Datei der Probe S197 (Hz, dB Linienmitte, dB Oberkante)
    {
        std::ifstream kurve("projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-11-13_S197_laute_abb1_kurve.txt");
        REQUIRE_MESSAGE(kurve.good(), "die Test-Exe aus dem Projekt-Root starten");
        constexpr int kBaender = 10;
        double summe[kBaender] = {}, zahl[kBaender] = {};
        std::string zeile;
        while (std::getline(kurve, zeile))
        {
            if (zeile.empty() || zeile[0] == '#') continue;
            std::istringstream in(zeile);
            double hz = 0.0, db = 0.0;
            in >> hz >> db;
            if (hz < 100.0 || hz > 1000.0) continue;
            const int band = static_cast<int>(std::floor(std::log2(hz / 100.0) * 3.0));
            REQUIRE(band >= 0);
            REQUIRE(band < kBaender);
            summe[band] += admittanzDb(hz) - db;
            zahl[band] += 1.0;
        }
        // LK6 a, am Koerper: +1,9 -1,4 +3,7 +1,3 -4,3 -3,8 +2,5 +3,8 +3,6 +2,6 dB
        const double bekannt[kBaender] = {0.0, 0.0, 3.71, 0.0, -4.28, -3.77, 0.0, 3.78, 3.56, 0.0};
        for (int b = 0; b < kBaender; ++b)
        {
            CAPTURE(b);
            REQUIRE(zahl[b] > 30.0);
            pruefe("Terzband", summe[b] / zahl[b], 3.0, bekannt[b], 0.3);
        }
    }

    // (2) und (3) Spitzen und Breiten am feinen Raster 110-560 Hz
    std::vector<double> rasterHz, rasterDb;
    for (int i = 0; i < 4500; ++i)
    {
        rasterHz.push_back(110.0 + 0.1 * i);
        rasterDb.push_back(admittanzDb(rasterHz.back()));
    }
    struct Spitze
    {
        double hz, db;
        double breiteHz;     // gemessen bei -3 dB, 0 = nicht geprueft (277 Hz ist eine Doppelspitze)
        double bekannteBreite;  // in %, 0 = haelt
    };
    // LK6 a, am Koerper: Breiten +12 / -57 / +56 %
    const Spitze spitzen[4] = {{132.2, -28.0, 5.8, 0.0}, {277.1, -17.4, 0.0, 0.0}, {340.6, -19.6, 20.9, -56.5}, {475.6, -11.8, 14.0, 55.7}};
    for (const Spitze& z : spitzen)
    {
        CAPTURE(z.hz);
        // die hoechste Stelle innerhalb von 10 % um das Ziel muss eine Spitze sein, kein Rand des Fensters
        std::size_t von = rasterHz.size(), bis = 0, spitze = 0;
        for (std::size_t i = 0; i < rasterHz.size(); ++i)
        {
            if (std::abs(rasterHz[i] / z.hz - 1.0) > 0.10) continue;
            von = std::min(von, i);
            bis = i;
            if (rasterDb[i] > rasterDb[spitze] || spitze < von) spitze = i;
        }
        REQUIRE(bis > von);
        CHECK(spitze > von);
        CHECK(spitze < bis);
        pruefe("Lage der Spitze in %", 100.0 * (rasterHz[spitze] / z.hz - 1.0), 5.0, 0.0, 0.0);
        pruefe("Hoehe der Spitze in dB", rasterDb[spitze] - z.db, 6.0, 0.0, 0.0);
        if (z.breiteHz == 0.0) continue;
        std::size_t l = spitze, r = spitze;
        while (l > 0 && rasterDb[l] > rasterDb[spitze] - 3.0) --l;
        while (r + 1 < rasterHz.size() && rasterDb[r] > rasterDb[spitze] - 3.0) ++r;
        pruefe("Breite in %", 100.0 * ((rasterHz[r] - rasterHz[l]) / z.breiteHz - 1.0), 30.0, z.bekannteBreite, 3.0);
    }
}

TEST_CASE("Loop Koerper 34k-5 Luftraum das mitgelieferte Cembalo (KQ13 a, KQ15 a, KQ16 a)")
{
    const QString stamm = QStringLiteral("asset/loop/instrument_bodies/harpsichord");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(stamm + QLatin1String(kBuildPlanExtension), plan), "die Test-Exe aus dem Projekt-Root starten");
    const std::vector<std::string> befunde = kp::check(plan);
    for (const std::string& b : befunde) MESSAGE(b);
    CHECK(befunde.empty());

    // KQ13 a: der Boden des Dulcken 1755 nach Bader u. a. 2025 — 166,4 x 79,7 cm (Abb. 2, 14 px je cm), Faser laengs
    double laenge = 0.0, breite = 0.0;
    for (const kp::Point2& u : plan.plate.outline)
    {
        laenge = std::max(laenge, u.x);
        breite = std::max(breite, u.y);
    }
    CHECK(laenge == doctest::Approx(1.664).epsilon(0.002));
    CHECK(breite == doctest::Approx(0.797).epsilon(0.005));
    CHECK(std::abs(kp::area(plan.plate.outline)) == doctest::Approx(0.691).epsilon(0.01));
    CHECK(plan.plate.grainAngleDegrees == doctest::Approx(0.0));
    // KQ14 a: die gemessene Dicke als Raster (Abb. 1, Stufen von 0,5 mm): Bass um 5,7 mm, hinter der
    // Querleiste 4,3 mm, der Diskant duenner
    REQUIRE_FALSE(plan.plate.thicknessGrid.isEmpty());
    CHECK(plan.plate.thicknessGrid.step == doctest::Approx(0.02));
    CHECK(plan.plate.thicknessAt({0.25, 0.08}) == doctest::Approx(0.0057).epsilon(0.1));
    CHECK(plan.plate.thicknessAt({1.40, 0.10}) == doctest::Approx(0.0043).epsilon(0.07));
    CHECK(plan.plate.thicknessAt({1.58, 0.70}) < 0.004);
    // zwei Stege, Anhangleiste des 4', Querleiste, vier Rippen; die Rose als Loch
    CHECK(plan.bridges.size() == 2);
    CHECK(plan.ribs.size() == 6);
    REQUIRE(plan.plate.holes.size() == 1);
    CHECK(std::abs(kp::area(plan.plate.holes[0])) == doctest::Approx(kPi * 0.0385 * 0.0385).epsilon(1e-3));
    // KQ15 a: die Tiefe 20,7 cm — Helmholtz bei starrer Wand wie die Rechnung der Quelle (37 Hz), innerhalb von 3 %
    REQUIRE(plan.cavity.an());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.6908 * 0.207).epsilon(1e-3));
    const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
    CHECK(std::abs(g.helmholtzHz() / 37.0 - 1.0) < 0.03);
    // die Daempfung aus der gemessenen Abklingzeit des Bodens: alpha = 6 ln 10 / 0,235 s
    CHECK(plan.damping.a == 0.0);
    CHECK(plan.damping.b == 0.0);
    CHECK(plan.damping.c == doctest::Approx(6.0 * std::log(10.0) / 0.235).epsilon(1e-3));
    // KQ16 a: 61 Tasten (F1 bis f''', der Umfang des Taskin); die 52 des Dulcken (35 bis 86) je mit eigenem
    // Punkt, die neun ausserhalb am Punkt der naechsten Randtaste
    // GZ12 a, RG1 a (S304): dahinter dieselben Tasten auf dem 4'-Steg, quer gleich, laengs naeher am Spieler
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
        // quer gleichmaessig (13,0 mm), laengs zum Diskant hin weiter vom Schwanz weg
        CHECK(plan.bridgePoints[s].place.y - plan.bridgePoints[s - 1].place.y == doctest::Approx(0.01304).epsilon(0.01));
        if (s > 12) CHECK(plan.bridgePoints[s].place.x > plan.bridgePoints[s - 1].place.x);
    }

    kp::Body k;
    REQUIRE(loadBody(stamm + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    // die unterste ist die Mode der Luft; mit dem nachgiebigen Boden liegt sie unter den gemessenen 37 Hz —
    // die bekannte Abweichung nach KQ15 a (−14 %), hier festgehalten, damit sie nicht unbemerkt wandert
    CHECK(k.modes[0].airShare > 0.9);
    CHECK(k.modes[0].frequencyHz == doctest::Approx(31.7).epsilon(0.02));
    CHECK(k.modes[0].frequencyHz < 37.0);
    // die erste Mode des Bodens traegt den Rest der Luft
    CHECK(k.modes[1].airShare > 0.02);
    CHECK(k.modes[1].frequencyHz == doctest::Approx(96.0).epsilon(0.03));
    // jede Taste des Dulcken sieht am Steg Moden: die Summe der Quadrate ihrer Werte ist nicht null, und
    // Nachbarn unterscheiden sich
    for (std::size_t s = 6; s <= 57; ++s)
    {
        double summe = 0.0, anders = 0.0;
        for (const kp::ModeInBody& m : k.modes)
        {
            summe += m.atBridgePoint[s] * m.atBridgePoint[s];
            if (s > 6) anders += std::abs(m.atBridgePoint[s] - m.atBridgePoint[s - 1]);
        }
        CHECK(summe > 0.0);
        if (s > 6) CHECK(anders > 0.0);
    }
}

TEST_CASE("Loop Koerper 34k-5 Luftraum die mitgelieferte Harfe (KQ19 a, KQ21 a, KQ46 a, KQ48 a, KQ50 a bis KQ54 a)")
{
    const QString stamm = QStringLiteral("asset/loop/instrument_bodies/concert_harp");
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(stamm + QLatin1String(kBuildPlanExtension), plan), "die Test-Exe aus dem Projekt-Root starten");
    const std::vector<std::string> befunde = kp::check(plan);
    for (const std::string& b : befunde) MESSAGE(b);
    CHECK(befunde.empty());

    // der Boden der Salvi „Orchestra“ nach Bell 1988: 131 cm, 41 -> 10 cm; der Umriss mit einer Ecke je Seite bei
    // y = 0,6 m, wo die Drehfeder der Bassseiten endet (KQ50 a, KQ51 a)
    REQUIRE(plan.plate.outline.size() == 6);
    CHECK(plan.plate.outline[1].x - plan.plate.outline[0].x == doctest::Approx(0.41));
    CHECK(plan.plate.outline[3].y == doctest::Approx(1.31));
    CHECK(plan.plate.outline[3].x - plan.plate.outline[4].x == doctest::Approx(0.10));
    CHECK(plan.plate.outline[2].y == doctest::Approx(0.6));
    CHECK(plan.plate.outline[5].y == doctest::Approx(0.6));
    CHECK(plan.plate.outline[2].x == doctest::Approx(-plan.plate.outline[5].x));
    // der Hohlraum mit sechs Oeffnungen in der Rueckseite der Schale (KQ17 a), als Rohr laengs (KQ59 a, KQ61 a); die
    // Oeffnungen aus ihrer Geometrie als Kolben in der Wand mit dem inneren Verlust aus Bell (KQ71 a; Waechter in
    // test_LoopKoerperRohr)
    REQUIRE(plan.cavity.an());
    REQUIRE(plan.cavity.asTube());
    CHECK(plan.cavity.volumeM3 == doctest::Approx(0.027));
    CHECK(plan.cavity.openings.size() == 6);
    CHECK(plan.cavity.fromGeometry());
    CHECK(plan.cavity.environment == kp::OpeningEnvironment::Wall);
    CHECK(plan.plate.holes.empty());
    // der Rand gestuetzt (KQ18 a, Feder 0); die Diskantkante mit Wegfeder (KQ20 a, KQ21 a); die beiden Bassseiten
    // gehalten mit Drehfeder 7 000 N (KQ50 a, KQ51 a)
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
    // 46 Saiten, je eine Oese auf der Mittellinie; mit dem Pedal in der Mitte die weissen Tasten D1 ... G7.
    // KQ22 a: je chromatischer Taste 25 ... 104 ein Stegpunkt, 80 Punkte an 46 Orten — die schwarze Taste an der
    // Oese der Saite darunter (Pedal unten), die Taste 25 an der tiefsten Saite (Pedal oben)
    REQUIRE(plan.bridgePoints.size() == 80);
    const auto weiss = [](int taste) {
        const int klasse = taste % 12;
        return klasse == 0 || klasse == 2 || klasse == 4 || klasse == 5 || klasse == 7 || klasse == 9 || klasse == 11;
    };
    std::size_t saiten = 0;
    for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
    {
        const kp::BridgePoint& p = plan.bridgePoints[s];
        CAPTURE(p.key);
        CHECK(p.key == 25 + static_cast<int>(s));
        CHECK(p.place.x == 0.0);
        CHECK_FALSE(p.source.empty());
        if (weiss(p.key))
        {
            ++saiten;
            // jede Saite an ihrem eigenen Ort, zum Diskant hin
            if (s >= 2) CHECK(p.place.y > plan.bridgePoints[s - 1].place.y);
        }
        else if (p.key == 25)
            CHECK(p.place == plan.bridgePoints[s + 1].place);
        else
            CHECK(p.place == plan.bridgePoints[s - 1].place);
    }
    CHECK(saiten == 46);
    CHECK_FALSE(plan.damping.source.empty());
    // KQ46 a, KQ52 a: der Koerper ist die besaitete Harfe — je Saite eine Feder an ihrer Oese, 0,3 E A / L
    // (Summe 1,80 · 10^6 N/m fuer E A / L), ohne eigenen Verlust (KQ49 a)
    REQUIRE(plan.pointSprings.size() == 46);
    double summeFedern = 0.0;
    for (const kp::PointSpring& f : plan.pointSprings)
    {
        CAPTURE(f.place.y);
        CHECK(f.place.x == 0.0);
        CHECK(std::any_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [&f](const kp::BridgePoint& p) { return p.place == f.place; }));
        CHECK(f.stiffness > 0.0);
        CHECK(f.lossFactor == 0.0);
        CHECK_FALSE(f.source.empty());
        summeFedern += f.stiffness;
    }
    CHECK(summeFedern == doctest::Approx(5.394e5).epsilon(1e-3));

    kp::Body k;
    REQUIRE(loadBody(stamm + QLatin1String(kBodyExtension), k));
    REQUIRE(k.modes.size() > 100);
    // KQ31-1 a: Deck- und Zugleiste liegen beidseits des Bodens auf derselben Linie, ihre Hoehen zaehlen zusammen
    CHECK(plan.ribStacking == kp::RibStacking::Add);

    // Die Platte eines Bauplans am Netz des Koerpers (5 kHz), bis 1,5 kHz gerechnet wie `InstrumentBodyTool` — S211:
    // dieselben Moden und Profile wie bis 5 kHz, auf 0,1 dB; mit Federn an Punkten auch deren Anteil (KQ49 a)
    const auto geber = kp::meshProviders();
    const auto loeser = kp::eigenSolvers();
    const kp::Mesh netz = geber.front()->createMesh(kp::meshJob(plan, 5000.0));
    REQUIRE_MESSAGE(netz.errorText.empty(), netz.errorText);
    const kp::LagrangeTriangle element(3);
    const auto rechneBis1500 = [&](const kp::BuildPlan& p) {
        const kp::PlateSystem system = kp::buildSystem(netz, element, p);
        REQUIRE_MESSAGE(system.errorText.empty(), system.errorText);
        std::vector<double> werkstoffVerlust;
        for (const kp::Material& m : p.materials) werkstoffVerlust.push_back(m.lossFactor);
        const kp::DeformationEnergy energie(system, element, [&](kp::Point2 q) { return kp::stiffnessAt(p, q); },
                                             static_cast<int>(p.materials.size()));
        kp::Evaluation auswertung(system, element, p.bridgePoints, p.listeningPoints, {}, p.damping, &energie, werkstoffVerlust, p.plate.outline,
                                  p.backSide);
        if (!p.pointSprings.empty()) auswertung.setPointSprings(system, element, p.pointSprings);
        std::vector<kp::Mode> plattenModen;
        kp::EigenJob auftrag;
        auftrag.k = &system.k;
        auftrag.m = &system.m;
        auftrag.toHz = 1500.0;
        auftrag.jeMode = [&](const kp::Mode& mode) { plattenModen.push_back(mode); };
        const kp::EigenResult erg = loeser.front()->solve(auftrag);
        REQUIRE_MESSAGE(erg.errorText.empty(), erg.errorText);
        std::sort(plattenModen.begin(), plattenModen.end(), [](const kp::Mode& a, const kp::Mode& b) { return a.frequencyHz < b.frequencyHz; });
        // die Laengsmoden des Rohrs wie im Werkzeug bis 5 kHz (KQ62 a); mit nur bis 1,5 kHz laege das Paar 0,4 % hoeher
        return kp::withAirCavity(auswertung, p, kp::Air{}, plattenModen, 5000.0).modes;
    };
    // KQ31-2 a, KQ40 a: die Ziele gelten ohne Saiten — die Platte ohne die Federn
    kp::BuildPlan ohneSaiten = plan;
    ohneSaiten.pointSprings.clear();
    const std::vector<kp::ModeInBody> ohne = rechneBis1500(ohneSaiten);
    REQUIRE(ohne.size() > 15);

    const auto naechste = [](const std::vector<kp::ModeInBody>& moden, double hz) {
        return *std::min_element(moden.begin(), moden.end(), [hz](const kp::ModeInBody& a, const kp::ModeInBody& b) {
            return std::abs(a.frequencyHz - hz) < std::abs(b.frequencyHz - hz);
        });
    };
    // KQ60 a: das Paar 170 / 216 Hz von Kasten G in der Harfe ohne Saiten (Bell Abb. 7.8, 7.9) ist Bericht, keine
    // Schwelle; ausgegeben wird, wo die zwei Moden mit Luft ohne Saiten liegen
    {
        std::string zeile;
        for (const kp::ModeInBody& m : ohne)
            if (m.frequencyHz > 140.0 && m.frequencyHz < 760.0)
                zeile += " " + std::to_string(std::lround(10.0 * m.frequencyHz) / 10.0).substr(0, 5) + " (Luft " +
                         std::to_string(std::lround(100.0 * m.airShare)) + " %, Q " + std::to_string(std::lround(1.0 / m.lossFactor)) + ")";
        MESSAGE("ohne Saiten:", zeile);
        std::string mit;
        for (const kp::ModeInBody& m : k.modes)
            if (m.frequencyHz > 140.0 && m.frequencyHz < 760.0)
                mit += " " + std::to_string(std::lround(10.0 * m.frequencyHz) / 10.0).substr(0, 5) + " (Luft " +
                       std::to_string(std::lround(100.0 * m.airShare)) + " %, Q " + std::to_string(std::lround(1.0 / m.lossFactor)) + ")";
        MESSAGE("besaitet (Koerper):", mit);
    }
    // KQ60 a (1): ohne Saiten liegen die Bodenmode bei verschlossenen Oeffnungen und die Helmholtz-Mode (starre Waende,
    // alle Oeffnungen offen) auf 3 % beieinander — Bell S. 115: 191 gegen 187-190 Hz (Kasten A), 196 gegen 194 Hz (F)
    {
        kp::BuildPlan zu = ohneSaiten;
        zu.cavity.openings.clear();
        const std::vector<kp::ModeInBody> moden = rechneBis1500(zu);
        const kp::ModeInBody* boden = nullptr;
        for (const kp::ModeInBody& m : moden)
            if (m.frequencyHz > 150.0 && m.airShare < 0.5)
            {
                boden = &m;
                break;
            }
        REQUIRE(boden != nullptr);
        const kp::AirCavityQuantities g = kp::airCavityQuantities(plan, kp::Air{}.density, kp::Air{}.speedOfSound);
        const kp::TubeModes r = kp::tubeModes(plan.cavity.tube, plan.cavity.volumeM3, kp::Air{}.speedOfSound, 1500.0);
        const std::vector<kp::AirCavityMode> luft = kp::coupleTube({}, {}, g, r, kp::Air{}.density);
        REQUIRE_FALSE(luft.empty());
        const double helmholtz = luft.front().frequencyHz;
        MESSAGE("ohne Saiten, Oeffnungen zu: Bodenmode ", boden->frequencyHz, " Hz (Luft ", boden->airShare, "); Helmholtz ", helmholtz, " Hz");
        CHECK(std::abs(boden->frequencyHz / helmholtz - 1.0) <= 0.03);
    }
    // KQ57 a: die Lagen der besaiteten Harfe gegen Bell besaitet (Abb. 7.10-7.14: S(1,2) 257, S(1,3) 334, S(1,4) 430,
    // S(1,5) 555, S(1,6) 697 Hz) auf 7 % (KQ40 a); das Paar S(1,1) nach KQ74 a weiter unten. Die Mode im Koerper ist mit ihrer Frequenz
    // festgehalten (±1 %): mit dem Rohr liegen Laengsmoden mit Luft dazwischen. Bekannte Abweichungen mit Wert.
    // KQ70 a (S218): dazu die Lagen ohne Saiten gegen Kasten G in der Harfe ohne Saiten (Abb. 7.8-7.13: 170 / 216 / 249 /
    // 316 / 432 / 545 Hz) — die Moden aus der Rechnung ohne Federn oben
    struct Lage
    {
        const char* name;
        double modell, bell;
        double bekannt = 0.0;  // in %; 0 = in der Schwelle
    };
    for (const Lage& l : {Lage{"ohne S(1,1)-", 165.2, 170.0}, Lage{"ohne S(1,1)+", 210.7, 216.0}, Lage{"ohne S(1,2)", 232.9, 249.0},
                          Lage{"ohne S(1,3)", 319.7, 316.0}, Lage{"ohne S(1,4)", 434.0, 432.0}, Lage{"ohne S(1,5)", 542.7, 545.0}})
    {
        const kp::ModeInBody m = naechste(ohne, l.modell);
        const double abw = 100.0 * (m.frequencyHz / l.bell - 1.0);
        CAPTURE(l.name);
        CAPTURE(abw);
        CHECK(m.frequencyHz == doctest::Approx(l.modell).epsilon(0.01));
        CHECK(std::abs(abw) <= 7.0);
    }
    // KQ74 a (S219): das Paar S(1,1)- / S(1,1)+ ist besaitet keine Schwelle mehr. Bell liest 187 / 207 Hz an Kurven
    // ohne trennbare Gipfel (Abb. 7.8 / 7.9: flache Profile, Guete "indeterminate"; Abb. 7.6: am Messort 17 zwischen
    // 120 und 250 Hz kein Gipfel; Harfenbericht Par. 27.1). Die Moden des Koerpers bleiben mit ihrer Frequenz
    // festgehalten (±1 %), die Abweichung ist Bericht mit Wert (S218: −6,8 / +5,0 %)
    for (const Lage& l : {Lage{"S(1,1)-", 174.2, 187.0}, Lage{"S(1,1)+", 217.4, 207.0}})
    {
        const kp::ModeInBody m = naechste(k.modes, l.modell);
        CAPTURE(l.name);
        CHECK(m.frequencyHz == doctest::Approx(l.modell).epsilon(0.01));
        MESSAGE(std::string(l.name), " besaitet ", m.frequencyHz, " Hz, gegen Bells Ablesung ", l.bell, " Hz ",
                100.0 * (m.frequencyHz / l.bell - 1.0), " % (Bericht, bei Bell ohne trennbare Gipfel)");
    }
    for (const Lage& l : {Lage{"S(1,2)", 249.3, 257.0},
                          Lage{"S(1,3)", 328.1, 334.0}, Lage{"S(1,4)", 438.2, 430.0}, Lage{"S(1,5)", 607.1, 555.0, 9.4},
                          Lage{"S(1,6)", 731.0, 697.0}})
    {
        const kp::ModeInBody m = naechste(k.modes, l.modell);
        const double abw = 100.0 * (m.frequencyHz / l.bell - 1.0);
        CAPTURE(l.name);
        CAPTURE(abw);
        CHECK(m.frequencyHz == doctest::Approx(l.modell).epsilon(0.01));
        if (l.bekannt == 0.0)
            CHECK(std::abs(abw) <= 7.0);
        else
        {
            CHECK(std::abs(abw) > 7.0);
            CHECK(std::abs(abw - l.bekannt) < 1.0);
        }
    }
    // KQ52 a: mit den Saiten verschieben sich die Moden wie beim Besaiten — Bell 1988 (Abb. 7.8-7.14): S(1,1)- +10,
    // S(1,2) +3, S(1,3) +5,7, S(1,4) -0,5, S(1,5) +1,8 %. Mit dem Rohr und den Oeffnungen aus ihrer Geometrie (S218) je
    // Paar ohne -> mit Saiten festgehalten (±0,3 Prozentpunkte)
    struct Verschiebung
    {
        double ohne, mit;
    };
    for (const Verschiebung& v : {Verschiebung{165.2, 174.2}, Verschiebung{232.9, 249.3}, Verschiebung{319.7, 328.1}, Verschiebung{434.0, 438.2},
                                  Verschiebung{604.0, 607.1}})
    {
        const double vorher = naechste(ohne, v.ohne).frequencyHz;
        const double nachher = naechste(k.modes, v.mit).frequencyHz;
        CAPTURE(vorher);
        CAPTURE(nachher);
        CHECK(vorher == doctest::Approx(v.ohne).epsilon(0.01));
        CHECK(std::abs(100.0 * (nachher / vorher - 1.0) - 100.0 * (v.mit / v.ohne - 1.0)) < 0.3);
    }

    // KQ48 a, KQ54 a: die Abstrahlung der besaiteten Harfe an den Saiten 33 ... 22 gegen Bell 1988 Abb. 7.23 (am
    // Seitenbild gelesen, S208): |p/F| an der Oese bei der Frequenz der leeren Saite, Kraft senkrecht zum Boden,
    // Leistungsmittel ueber 16 Hoerorte in 2,06 m wie KQ36 a (nur hier im Test, der Bauplan traegt sie nicht), gegen
    // Saite 26 bezogen; eine Saite haelt, wenn sie innerhalb von 6 dB liegt. Wie proben/2026-11-19_S209_harfe_suche.
    // Bekannte Abweichung: 6 von 12 halten (S211), rot, wenn es weniger werden.
    {
        kp::BuildPlan mitOrten = plan;
        const double z0 = std::sin(10.0 * kPi / 180.0);
        for (int i = 0; i < 16; ++i)
        {
            const double z = z0 + (1.0 - z0) * (i + 0.5) / 16.0;
            const double a = i * kPi * (3.0 - std::sqrt(5.0));
            const double r = std::sqrt(1.0 - z * z);
            mitOrten.listeningPoints.push_back({"k" + std::to_string(i + 1), {2.06 * r * std::cos(a), 0.655 + 2.06 * r * std::sin(a)}, 2.06 * z,
                                         "KQ36 a"});
        }
        std::vector<kp::ModeInBody> besaitet = rechneBis1500(mitOrten);
        REQUIRE(besaitet.size() > 15);
        // KQ60 a (2): Bell misst mit stark gedaempften Saiten (S. 147, 163) — je Saite ein Daempfer mit ihrem
        // Wellenwiderstand √(T m′) an der Oese, quer zur Saite (Anteil cos² 35°): Zuwachs des Verlustfaktors je Mode
        // 0,67 Σ Z0 φ² / ω (proben/2026-11-23_S214_harfe_saitendaempfung.py; Saiten vom Bass zum Diskant, kg/s)
        {
            const double z0[] = {5.314,  5.181,  4.773,  4.624,  4.45,   4.417,  3.978,  3.61,   3.482,  3.148,  2.998,  1.314,
                                 1.226,  1.124,  1.089,  1.043,  0.9417, 0.8947, 0.8468, 0.7965, 0.6993, 0.6455, 0.594,  0.5261,
                                 0.4966, 0.4613, 0.4291, 0.3763, 0.3274, 0.3084, 0.2678, 0.2494, 0.2291, 0.2143, 0.1932, 0.1848,
                                 0.1533, 0.1552, 0.1563, 0.1451, 0.1361, 0.1298, 0.1111, 0.1154, 0.09827, 0.09551};
            std::vector<std::size_t> oese;  // je Saite vom Bass (kleines y) zum Diskant der erste Stegpunkt an ihrer Oese
            for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
                if (std::none_of(oese.begin(), oese.end(), [&](std::size_t o) { return plan.bridgePoints[o].place == plan.bridgePoints[s].place; }))
                    oese.push_back(s);
            std::sort(oese.begin(), oese.end(), [&](std::size_t a, std::size_t b) { return plan.bridgePoints[a].place.y < plan.bridgePoints[b].place.y; });
            REQUIRE(oese.size() == std::size(z0));
            const double anteil = std::cos(35.0 * kPi / 180.0) * std::cos(35.0 * kPi / 180.0);
            for (kp::ModeInBody& m : besaitet)
            {
                double summe = 0.0;
                for (std::size_t s = 0; s < oese.size(); ++s) summe += z0[s] * m.atBridgePoint[oese[s]] * m.atBridgePoint[oese[s]];
                m.lossFactor += anteil * summe / (2.0 * kPi * m.frequencyHz);
            }
        }
        CHECK(std::any_of(besaitet.begin(), besaitet.end(), [](const kp::ModeInBody& m) { return m.springShare > 0.1; }));
        const auto pfDb = [&](int taste, double hz) {
            const std::size_t punkt = static_cast<std::size_t>(taste - plan.bridgePoints.front().key);
            REQUIRE(plan.bridgePoints[punkt].key == taste);
            const double om = 2.0 * kPi * hz;
            double leistung = 0.0;
            for (std::size_t h = 1; h < mitOrten.listeningPoints.size(); ++h)
            {
                std::complex<double> p = 0.0;
                for (const kp::ModeInBody& m : besaitet)
                {
                    const double omn = 2.0 * kPi * m.frequencyHz;
                    p += m.atBridgePoint[punkt] * (-om * om) / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om) * m.radiation[h];
                }
                leistung += std::norm(p) / 16.0;
            }
            return 10.0 * std::log10(leistung);
        };
        struct SaiteBell
        {
            int saite;
            double hz, db;
        };
        const SaiteBell bell[] = {{33, 104, -26}, {32, 116, -24}, {31, 123, -31}, {30, 139, -32},   {29, 155, -34}, {28, 165, -28.5},
                                  {27, 185, -10}, {26, 207, -8},  {25, 233, -16}, {24, 247, -12}, {23, 277, -5.5}, {22, 311, -8}};
        const auto tasteVon = [](double hz) { return static_cast<int>(std::lround(69.0 + 12.0 * std::log2(hz / 440.0))) + 1; };
        // KQ60 a (2): bezogen auf den Ausgleich ueber alle zwoelf Saiten — der Median der Abweichungen Modell − Bell
        std::vector<double> abw;
        for (const SaiteBell& s : bell) abw.push_back(pfDb(tasteVon(s.hz), s.hz) - s.db);
        std::vector<double> sortiert = abw;
        std::sort(sortiert.begin(), sortiert.end());
        const double median = 0.5 * (sortiert[5] + sortiert[6]);
        int halten = 0;
        double groesste = 0.0;
        std::string zeile;
        for (std::size_t i = 0; i < abw.size(); ++i)
        {
            const double a = abw[i] - median;
            halten += std::abs(a) <= 6.0 ? 1 : 0;
            groesste = std::max(groesste, std::abs(a));
            zeile += " " + std::to_string(bell[i].saite) + ":" + std::to_string(std::lround(10.0 * a) / 10.0).substr(0, 5);
        }
        MESSAGE("Abstrahlung Saite 33 ... 22 mit den Saiten als Daempfer, Modell - Bell - Median in dB:", zeile, "; halten ", halten,
                " / 12, groesste ", groesste);
        // bekannte Abweichung (S218, Oeffnungen aus ihrer Geometrie in der Wand, KQ71 a): 6 / 12 halten, groesste 14,9 dB
        // an Saite 29 (S215 mit Muendung und Gueten: 4 / 12, 11,4 dB) — rot, wenn es weniger werden oder sie waechst
        CHECK(halten >= 6);
        CHECK(groesste < 15.5);
    }

    // KQ31-2 a: die Harfe ohne Saiten an den Moden S(1,2) ... S(1,6), gegen Bell 1988 Abb. 7.10-7.14 Feld 2 (Kasten G
    // in der Harfe; in S206 am Seitenbild von Auge gelesen, ±1 Ort, ±2 dB; 116 dB = 1 s/kg). Je Mode die Frequenz
    // der hoechsten Spitze der Punktadmittanz ueber die Oesen (±12 %), dort das Profil laengs der Deckleiste und
    // darin die Baeuche (Maxima, die ihre Umgebung um 3 dB ueberragen). Messorte nach Abb. 6.3:
    // y = 0,035 (40 - Ort) - 0,057 m. Wie die Probe proben/2026-11-18_S206_harfe_kq31_2.py.
    std::vector<std::size_t> oesen;  // je Oese (eigener Ort) der erste Stegpunkt
    for (std::size_t s = 0; s < plan.bridgePoints.size(); ++s)
        if (oesen.empty() || plan.bridgePoints[s].place.y > plan.bridgePoints[oesen.back()].place.y) oesen.push_back(s);
    REQUIRE(oesen.size() == 46);
    std::reverse(oesen.begin(), oesen.end());  // vom Diskant zum Bass: der Messort steigt
    std::vector<double> ort;
    for (const std::size_t s : oesen) ort.push_back(40.0 - (plan.bridgePoints[s].place.y + 0.057) / 0.035);
    const auto profil = [&](double hz) {
        const double om = 2.0 * kPi * hz;
        std::vector<double> v;
        for (const std::size_t punkt : oesen)
        {
            std::complex<double> y = 0.0;
            for (const kp::ModeInBody& m : ohne)
            {
                const double phi = m.atBridgePoint[punkt];
                const double omn = 2.0 * kPi * m.frequencyHz;
                y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            v.push_back(20.0 * std::log10(std::abs(y)) + 116.0);
        }
        return v;
    };
    const auto spitzeUm = [&](double mitte, double breite) {
        double beste = 0.0, hoehe = -1e9;
        for (double hz = mitte * (1.0 - breite); hz < mitte * (1.0 + breite); hz += 0.25)
        {
            const std::vector<double> v = profil(hz);
            if (const double d = *std::max_element(v.begin(), v.end()); d > hoehe)
            {
                beste = hz;
                hoehe = d;
            }
        }
        return std::pair<double, double>{beste, hoehe};
    };
    struct Bauch
    {
        double ort, db;
    };
    const auto baeucheIn = [&](const std::vector<double>& v) {
        std::vector<Bauch> aus;
        const int n = static_cast<int>(v.size());
        for (int i = 0; i < n; ++i)
        {
            if ((i > 0 && v[i - 1] > v[i]) || (i + 1 < n && v[i + 1] > v[i])) continue;
            // je Seite der tiefste Wert, bevor es hoeher geht; laeuft die Seite bis ans Ende der Oesen, begrenzt
            // sie den Bauch nicht
            bool begrenzt = false;
            double tal = -1e9;
            for (const int schritt : {-1, 1})
            {
                double t = v[i];
                int j = i + schritt;
                while (j >= 0 && j < n && v[j] <= v[i])
                {
                    t = std::min(t, v[j]);
                    j += schritt;
                }
                if (j >= 0 && j < n)
                {
                    begrenzt = true;
                    tal = std::max(tal, t);
                }
            }
            if (begrenzt && v[i] - tal < 3.0) continue;
            Bauch b{ort[i], v[i]};
            if (i > 0 && i + 1 < n)
            {
                // Scheitel der Parabel durch die drei Oesen (sie liegen ungleich weit)
                const double x0 = ort[i - 1], x1 = ort[i], x2 = ort[i + 1];
                const double d1 = (v[i] - v[i - 1]) / (x1 - x0), d2 = (v[i + 1] - v[i]) / (x2 - x1);
                const double a = (d2 - d1) / (x2 - x0);
                if (a < 0.0)
                {
                    b.ort = 0.5 * (x0 + x1) - d1 / (2.0 * a);
                    b.db = v[i - 1] + d1 * (b.ort - x0) + a * (b.ort - x0) * (b.ort - x1);
                }
            }
            aus.push_back(b);
        }
        return aus;
    };
    // KQ31-3 a: die Schwellen bleiben; was am Koerper darueber liegt, steht hier als bekannte Abweichung mit ihrem
    // Wert — der Fall wird rot, wenn sie waechst oder wenn sie verschwindet (dann gehoert die Stelle in die Schwelle).
    // Mit der Fassung F4 (KQ51 a) liegen alle Baeuche in der Lage innerhalb von 2 Messorten; ausserhalb bleiben die
    // Hoehe des staerksten Bauchs je Mode und sechs Hoehen an S(1,5) / S(1,6) (Harfenbericht Par. 16, Par. 20).
    struct BauchZiel
    {
        double ort, db;          // Bell
        double ortBekannt = 0.0; // bekannte Abweichung der Lage in Messorten (0: in der Schwelle 2)
        double dbBekannt = 0.0;  // bekannte Abweichung der Hoehe gegen den staerksten Bauch in dB (0: in der Schwelle 6)
    };
    struct ModeZiel
    {
        const char* name;
        double hz;
        double starkBekannt;  // Hoehe des staerksten Bauchs gegen Bell — bekannte Abweichung, ±1,5 dB festgehalten
        std::vector<BauchZiel> baeuche;  // vom Diskant zum Bass, der erste ist der staerkste
        double lageBekannt = 0.0;        // bekannte Abweichung der Spitze in % (0: in der Schwelle 7 %)
        std::size_t baeucheBekannt = 0;  // bekannte Zahl der Baeuche (0: wie Bell); dann nur der staerkste geprueft
    };
    // S215 (Rohr, KQ59 a, KQ63 a): ohne Saiten tragen S(1,2)-S(1,5) 21-60 % Luft, zum groessten Teil in den
    // Oeffnungen, ihre Guete faellt auf 11-21 (Bell 31-45) — die Baeuche liegen 11-23 dB unter Bell, an S(1,4) und S(1,5)
    // fehlen Baeuche zum Bass hin (Harfenbericht §23.5). S218 (KQ71 a): S(1,3) hat drei Baeuche wie Bell, die Hoehen
    // der staerksten 11-24 dB unter Bell (Harfenbericht §26)
    const std::vector<ModeZiel> ziele = {
        {"S(1,2)", 249.0, -13.2, {{13.0, 96.0}, {30.0, 78.0, 0.0, 12.0}}},
        {"S(1,3)", 316.0, -18.0, {{7.5, 104.0}, {18.5, 89.0}, {31.5, 84.0}}},
        {"S(1,4)", 432.0, -23.5, {{6.0, 105.5}, {14.5, 91.0}, {22.5, 85.5}, {32.0, 84.0}}, 0.0, 3},
        {"S(1,5)", 545.0, -15.4, {{4.0, 101.5}, {10.5, 93.0}, {16.5, 82.0}, {25.0, 86.0}, {33.5, 86.5}}, 0.0, 3},
        {"S(1,6)", 709.0, -10.6,
         {{3.5, 101.0}, {8.5, 95.5, 0.0, -6.0}, {14.0, 90.0, 0.0, -8.2}, {20.0, 86.5, 0.0, -10.9}, {27.5, 89.5, 0.0, -18.5}, {34.0, 88.5, 0.0, -20.6}}},
    };
    for (const ModeZiel& z : ziele)
    {
        const double hz = spitzeUm(z.hz, 0.12).first;
        const std::vector<Bauch> ist = baeucheIn(profil(hz));
        CAPTURE(z.name);
        CAPTURE(hz);
        {
            std::string zeile;
            for (const Bauch& b : ist)
                zeile += " Ort " + std::to_string(std::lround(10.0 * b.ort) / 10.0).substr(0, 4) + " " +
                         std::to_string(std::lround(10.0 * b.db) / 10.0).substr(0, 5) + " dB;";
            MESSAGE(z.name, " ohne Saiten bei ", hz, " Hz:", zeile);
        }
        // eine Spitze, nicht der Rand des Fensters; Lage innerhalb 7 % (oder die bekannte Abweichung)
        const double lageProzent = 100.0 * (hz / z.hz - 1.0);
        if (z.lageBekannt == 0.0)
            CHECK(std::abs(lageProzent) <= 7.0);
        else
        {
            CHECK(std::abs(lageProzent) > 7.0);
            CHECK(std::abs(lageProzent - z.lageBekannt) < 1.0);
        }
        REQUIRE_FALSE(ist.empty());
        // der staerkste Bauch liegt am Diskantende wie bei Bell; seine Hoehe ist bekannte Abweichung
        for (const Bauch& b : ist) CHECK(b.db <= ist.front().db);
        CHECK(std::abs(ist.front().db - z.baeuche.front().db - z.starkBekannt) < 1.5);
        // die Zahl der Baeuche (oder die bekannte Abweichung — dann nur der staerkste)
        if (z.baeucheBekannt != 0)
        {
            CHECK(ist.size() == z.baeucheBekannt);
            CHECK(ist.size() != z.baeuche.size());
            continue;
        }
        CHECK(ist.size() == z.baeuche.size());
        if (ist.size() != z.baeuche.size()) continue;
        for (std::size_t b = 0; b < ist.size(); ++b)
        {
            const BauchZiel& soll = z.baeuche[b];
            const double lage = ist[b].ort - soll.ort;
            const double hoehe = (ist[b].db - ist.front().db) - (soll.db - z.baeuche.front().db);
            CAPTURE(b);
            CAPTURE(lage);
            CAPTURE(hoehe);
            if (soll.ortBekannt == 0.0)
                CHECK(std::abs(lage) <= 2.0);
            else
            {
                CHECK(std::abs(lage) > 2.0);
                CHECK(std::abs(lage - soll.ortBekannt) < 0.3);
            }
            if (soll.dbBekannt == 0.0)
                CHECK(std::abs(hoehe) <= 6.0);
            else
            {
                CHECK(std::abs(hoehe) > 6.0);
                CHECK(std::abs(hoehe - soll.dbBekannt) < 1.5);
            }
        }
    }
    // KQ60 a (3): das Profil von S(1,1)- ohne Saiten (Bell Abb. 7.8, 2; Harfenbericht §22.6): ein Bauch um y = 0,45 m
    // (Ort 25,5) auf zwei Messorte, ein Knoten (tiefstes Minimum) an Ort 14-16. Das Modell hat einen langen Bauch weiter
    // zum Diskant und keinen Knoten — beides bekannte Abweichung mit Wert; die Suche nach der Form steht aus (KQ59 a)
    {
        const double hz = spitzeUm(164.4, 0.05).first;
        const std::vector<double> v = profil(hz);
        const std::size_t oben = static_cast<std::size_t>(std::max_element(v.begin(), v.end()) - v.begin());
        double tiefst = 1e9, tiefstOrt = 0.0;
        for (std::size_t i = 1; i + 1 < v.size(); ++i)
            if (v[i] < v[i - 1] && v[i] < v[i + 1] && v[i] < tiefst)
            {
                tiefst = v[i];
                tiefstOrt = ort[i];
            }
        MESSAGE("S(1,1)- ohne Saiten bei ", hz, " Hz: Bauch an Ort ", ort[oben], " (Bell 25,5), tiefstes Minimum ",
                (tiefst < 1e9 ? std::to_string(tiefstOrt) : std::string("keines")), " (Bell Ort 14-16), ",
                (tiefst < 1e9 ? v[oben] - tiefst : 0.0), " dB unter dem Bauch");
        // der Bauch haelt mit dem Rohr (Ort 23,9); der Knoten fehlt — bekannte Abweichung, rot, wenn er erscheint
        CHECK(std::abs(ort[oben] - 25.5) <= 2.0);
        CHECK_FALSE((tiefst < 1e9 && tiefstOrt >= 14.0 && tiefstOrt <= 16.0 && v[oben] - tiefst > 6.0));
    }
    // KQ74 a (S219): bekannte Abweichung — besaitet zeigt das Modell am Messort 17 einen Gipfel der Punktadmittanz bei
    // S(1,1)+ (217 Hz), der seine Taeler bei 175-245 Hz um rund 10 dB ueberragt; Bells Kurve dort (Abb. 7.6, dritte
    // Kurve) hat zwischen 120 und 250 Hz keinen Gipfel. Rot, wenn der Gipfel wandert oder verschwindet
    // (Probe proben/2026-11-24_S219_harfe_gipfel.py; Harfenbericht Par. 27.2)
    {
        std::size_t i17 = 0;
        for (std::size_t i = 0; i < ort.size(); ++i)
            if (std::abs(ort[i] - 17.0) < std::abs(ort[i17] - 17.0)) i17 = i;
        const auto besaitetDb = [&](double hz) {
            const double om = 2.0 * kPi * hz;
            std::complex<double> y = 0.0;
            for (const kp::ModeInBody& m : k.modes)
            {
                const double phi = m.atBridgePoint[oesen[i17]];
                const double omn = 2.0 * kPi * m.frequencyHz;
                y += std::complex<double>(0.0, om) * phi * phi / (omn * omn * std::complex<double>(1.0, m.lossFactor) - om * om);
            }
            return 20.0 * std::log10(std::abs(y)) + 116.0;
        };
        double gipfelHz = 0.0, gipfel = -1e9;
        for (double hz = 205.0; hz <= 230.0; hz += 0.25)
            if (const double d = besaitetDb(hz); d > gipfel)
            {
                gipfel = d;
                gipfelHz = hz;
            }
        double talLinks = 1e9, talRechts = 1e9;
        for (double hz = 175.0; hz < gipfelHz; hz += 0.25) talLinks = std::min(talLinks, besaitetDb(hz));
        for (double hz = gipfelHz; hz <= 245.0; hz += 0.25) talRechts = std::min(talRechts, besaitetDb(hz));
        const double ueber = gipfel - std::max(talLinks, talRechts);
        MESSAGE("besaitet am Messort ", ort[i17], ": Gipfel bei ", gipfelHz, " Hz mit ", gipfel, " dB, ", ueber,
                " dB ueber dem hoeheren Tal (Bell Abb. 7.6: kein Gipfel)");
        CHECK(gipfelHz == doctest::Approx(217.4).epsilon(0.015));
        CHECK(ueber > 6.0);
        CHECK(ueber < 14.0);
    }
    // bekannte Abweichung: S(1,8) (905 Hz, 102 dB an Ort 4) liegt ohne Saiten 17 dB zu tief — das Diskantende ist
    // auch mit der Feder an der Kante zu steif (Bericht Par. 12)
    const std::pair<double, double> acht = spitzeUm(905.0, 0.08);
    CAPTURE(acht.first);
    CAPTURE(acht.second);
    CHECK(acht.second - 102.0 < -6.0);
    CHECK(acht.second - 102.0 > -20.0);
}
