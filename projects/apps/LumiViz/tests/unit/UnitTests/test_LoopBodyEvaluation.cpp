/**
 ****************************************************************************************
 * @file   test_LoopKoerperAuswertung.cpp
 * @brief  Loop, Stufe 31c-5b: was der Koerper je Mode traegt — Wert der Form an den
 *         Stegpunkten, Daempfung, Abstrahlgewicht nach Rayleigh je Hoerort
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S146–S148: KB1 a, BM6 a,
 *         PL31c-5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; nur der Steinway liest seinen Bauplan.
 *
 * - Daempfung: α(f) = a f² + b f + c nach RT-0425 Gl. 1, η = α/(2πf) im gemessenen Bereich.
 * - Abtastung: an einem Knoten genau sein Wert; Polynome bis zur Ordnung des Elements werden
 *   an beliebigen Stellen genau wiedergegeben; ein Punkt ausserhalb wird geklemmt.
 * - Rayleigh am Kolben: eine Scheibe, die sich ganz bewegt, auf der Achse gegen die geschlossene
 *   Loesung — auch im Nahfeld.
 * - Die erste Mode der frei aufliegenden Pruefplatte: Wert an zwei Punkten gegen Navier
 *   (sin · sin), Abstrahlung im Fernfeld gegen ρ/(2π) e^{−ikR}/R ∫φ dS.
 * - Der Steinway D: jeder Stegpunkt liegt im Netz; meldet die Zeit der Vorbereitung.
 * - 31c-6, DM1 a: die Mischung der Verlustfaktoren (ohne eigene Werte genau das Gesetz); an der
 *   Pruefplatte mit zwei Werkstoffen 2 Σ U_m = ω², Anteile mit Summe 1, die erste Mode halb und
 *   halb; der statistische Teil mit dem Mittel der Anteile; jeder Punkt des Steinway hat einen
 *   Werkstoff.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "InstrumentBody/StrainEnergy.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QtGlobal>

#include <chrono>
#include <cmath>
#include <complex>
#include <numbers>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

kp::Material fichte()
{
    kp::Material m;
    m.name = "spruce";
    m.density = 380.0;
    m.ex = 11.0e9;
    m.ey = 0.65e9;
    m.gxy = 0.66e9;
    m.gxz = 1.2e9;
    m.gyz = 0.042e9;
    m.nuxy = 0.26;
    return m;
}

kp::PlateSystem platte(const std::vector<kp::Point2>& umriss, double kante, int k, double h, kp::SupportType auflager)
{
    kp::MeshJob auftrag;
    auftrag.outline = umriss;
    auftrag.edge = kante;
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(auftrag);
    REQUIRE(netz.errorText.empty());
    const kp::Material mat = fichte();
    kp::PlateSystem s = kp::buildSystem(netz, kp::LagrangeTriangle(k),
                                         [&](kp::Point2) {
                                             kp::Stiffness st = kp::rotated(mat, 0.0);
                                             st.h = h;
                                             return st;
                                         },
                                         auflager);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    return s;
}

/// Eine Form, die an jedem w den Wert f(Knoten) traegt, sonst 0.
template <typename F>
std::vector<double> formAus(const kp::PlateSystem& s, F f)
{
    std::vector<double> form(static_cast<std::size_t>(s.k.n), 0.0);
    for (std::size_t q = 0; q < s.nodes.size(); ++q)
        if (const int g = s.free[3 * q]; g >= 0) form[static_cast<std::size_t>(g)] = f(s.nodes[q]);
    return form;
}

}  // namespace

TEST_CASE("Loop Koerper 31c-5b Daempfung")
{
    const kp::Damping d;  // RT-0425 Gl. 1: a = 2·10⁻⁵, b = 0,07, c = 0
    CHECK(d.alpha(100.0) == doctest::Approx(0.2 + 7.0));
    CHECK(d.lossFactor(100.0) == doctest::Approx(0.072 / (2.0 * std::numbers::pi)));
    CHECK(d.lossFactor(1000.0) == doctest::Approx(0.09 / (2.0 * std::numbers::pi)));
    // im gemessenen Bereich 1–3 % (Ege, Boutillon & Rebillat 2013) von 50 Hz bis 5 kHz
    for (const double f : {50.0, 200.0, 1000.0, 3000.0, 5000.0})
    {
        CAPTURE(f);
        CHECK(d.lossFactor(f) > 0.01);
        CHECK(d.lossFactor(f) < 0.03);
    }
    CHECK(d.lossFactor(0.0) == 0.0);
}

TEST_CASE("Loop Koerper 31c-5b Abtastung")
{
    const std::vector<kp::Point2> rechteck = {{0.0, 0.0}, {0.3, 0.0}, {0.3, 0.2}, {0.0, 0.2}};
    for (const int k : {1, 2, 3})
    {
        CAPTURE(k);
        const kp::LagrangeTriangle element(k);
        const kp::PlateSystem s = platte(rechteck, 0.05, k, 0.008, kp::SupportType::Free);
        REQUIRE(s.elements.size() > 0);
        // ein Polynom vom Grad k wird genau wiedergegeben
        const auto f = [k](kp::Point2 p) { return 1.0 + 2.0 * p.x - p.y + (k >= 2 ? 3.0 * p.x * p.y : 0.0) + (k >= 3 ? p.y * p.y * p.x : 0.0); };
        const std::vector<double> form = formAus(s, f);
        for (const kp::Point2 p : {kp::Point2{0.123, 0.071}, kp::Point2{0.29, 0.19}, kp::Point2{0.01, 0.15}})
        {
            const kp::Sampling a = kp::sampling(s, element, p);
            CHECK(a.inMesh);
            CHECK(kp::valueAt(a, form) == doctest::Approx(f(p)).epsilon(1e-10));
        }
        // an einem Knoten genau sein Wert
        const std::size_t q = s.nodes.size() / 2;
        const kp::Sampling amKnoten = kp::sampling(s, element, s.nodes[q]);
        CHECK(kp::valueAt(amKnoten, form) == doctest::Approx(form[static_cast<std::size_t>(s.free[3 * q])]).epsilon(1e-10));
        // ausserhalb: geklemmt, mit Abstand
        const kp::Sampling draussen = kp::sampling(s, element, {-0.05, 0.1});
        CHECK_FALSE(draussen.inMesh);
        CHECK(draussen.distance == doctest::Approx(0.05).epsilon(1e-9));
        CHECK(kp::valueAt(draussen, form) == doctest::Approx(f({0.0, 0.1})).epsilon(1e-10));
    }
}

TEST_CASE("Loop Koerper 31c-5b Rayleigh Kolben")
{
    // eine Scheibe, die sich ganz mit w = 1 bewegt: auf der Achse in der Hoehe z ist
    // ∫ e^{−ikR}/R dS = 2π (e^{−ik√(z²+a²)} − e^{−ikz}) / (−ik), genau (auch im Nahfeld)
    std::vector<kp::Point2> kreis;
    const int ecken = 256;
    const double radius = 0.1;
    for (int i = 0; i < ecken; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / ecken;
        kreis.push_back({radius * std::cos(w), radius * std::sin(w)});
    }
    const double a = std::sqrt(kp::area(kreis) / std::numbers::pi);  // flaechengleicher Radius
    const int k = 2;
    const kp::PlateSystem s = platte(kreis, 0.015, k, 0.008, kp::SupportType::Free);
    const kp::Air luft;
    std::vector<kp::ListeningPoint> orte;
    for (const double z : {0.05, 0.2, 1.0}) orte.push_back({"z" + std::to_string(z), {0.0, 0.0}, z, "Achse"});
    const kp::Evaluation auswertung(s, kp::LagrangeTriangle(k), {}, orte, luft);
    kp::Mode mode;
    mode.form = formAus(s, [](kp::Point2) { return 1.0; });
    for (const double f : {200.0, 2000.0, 8000.0})
    {
        mode.frequencyHz = f;
        const kp::ModeInBody m = auswertung.values(mode);
        REQUIRE(m.radiation.size() == orte.size());
        const double wellenzahl = 2.0 * std::numbers::pi * f / luft.speedOfSound;
        const std::complex<double> i(0.0, 1.0);
        for (std::size_t h = 0; h < orte.size(); ++h)
        {
            const double z = orte[h].height;
            const std::complex<double> integral =
                2.0 * std::numbers::pi * (std::exp(-i * wellenzahl * std::sqrt(z * z + a * a)) - std::exp(-i * wellenzahl * z)) / (-i * wellenzahl);
            const std::complex<double> soll = luft.density / (2.0 * std::numbers::pi) * integral;
            CAPTURE(f);
            CAPTURE(z);
            CHECK(std::abs(m.radiation[h] - soll) < 2e-3 * std::abs(soll));
        }
    }
}

TEST_CASE("Loop Koerper HU4 Rueckseite: Kolben ohne Schallwand")
{
    // dieselbe Scheibe (w = 1), auf der Achse in der Hoehe z. Ohne Rueckseite Bit fuer Bit wie bisher;
    // mit Rueckseite kommt je Punkt im Abstand r ein Weg R' = (a − r) + 2h + √(a² + z²) dazu, mit umgekehrtem
    // Vorzeichen: bei tiefer Frequenz (k R' ≪ 1) ist ∫ dS/R' = 2π (C ln(C/c) − a) mit c = 2h + √(a² + z²),
    // C = a + c; ein Schatten weit unter der Frequenz nimmt die Rueckseite wieder heraus.
    std::vector<kp::Point2> kreis;
    const int ecken = 256;
    const double radius = 0.1;
    for (int i = 0; i < ecken; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / ecken;
        kreis.push_back({radius * std::cos(w), radius * std::sin(w)});
    }
    const double a = std::sqrt(kp::area(kreis) / std::numbers::pi);
    const int k = 2;
    const kp::PlateSystem s = platte(kreis, 0.015, k, 0.008, kp::SupportType::Free);
    const kp::Air luft;
    const std::vector<kp::ListeningPoint> orte = {{"z0.05", {0.0, 0.0}, 0.05, "Achse"}, {"z0.2", {0.0, 0.0}, 0.2, "Achse"}};
    kp::Mode mode;
    mode.form = formAus(s, [](kp::Point2) { return 1.0; });
    mode.frequencyHz = 1.0;  // k R' hoechstens 0,02: die Phasen fallen weg

    const kp::Evaluation schallwand(s, kp::LagrangeTriangle(k), {}, orte, luft);
    const kp::ModeInBody vorn = schallwand.values(mode);

    SUBCASE("Rueckseite aus: wie die Schallwand, Bit fuer Bit")
    {
        const kp::Evaluation aus(s, kp::LagrangeTriangle(k), {}, orte, luft, {}, nullptr, {}, kreis, kp::BackSide{});
        const kp::ModeInBody m = aus.values(mode);
        for (std::size_t h = 0; h < orte.size(); ++h) CHECK(m.radiation[h] == vorn.radiation[h]);
    }
    SUBCASE("Rueckseite an: der Kurzschluss bei tiefer Frequenz")
    {
        const double hTief = 0.05;
        const kp::BackSide rueck{hTief, 0.0, "Test"};
        const kp::Evaluation an(s, kp::LagrangeTriangle(k), {}, orte, luft, {}, nullptr, {}, kreis, rueck);
        const kp::ModeInBody m = an.values(mode);
        for (std::size_t h = 0; h < orte.size(); ++h)
        {
            const double z = orte[h].height;
            const double c = 2.0 * hTief + std::sqrt(a * a + z * z);
            const double gross = a + c;
            const double vornSoll = 2.0 * std::numbers::pi * (std::sqrt(z * z + a * a) - z);
            const double hintenSoll = 2.0 * std::numbers::pi * (gross * std::log(gross / c) - a);
            const double soll = luft.density / (2.0 * std::numbers::pi) * (vornSoll - hintenSoll);
            CAPTURE(z);
            CHECK(hintenSoll > 0.0);
            CHECK(std::abs(m.radiation[h]) < std::abs(vorn.radiation[h]));  // der Kurzschluss nimmt
            CHECK(std::abs(m.radiation[h].real() - soll) < 1e-2 * std::abs(soll));
            CHECK(std::abs(m.radiation[h].imag()) < 1e-2 * std::abs(soll));
        }
    }
    SUBCASE("Schatten weit unter der Frequenz: die Rueckseite faellt heraus")
    {
        const kp::BackSide rueck{0.05, 1e-9, "Test"};
        const kp::Evaluation an(s, kp::LagrangeTriangle(k), {}, orte, luft, {}, nullptr, {}, kreis, rueck);
        const kp::ModeInBody m = an.values(mode);
        for (std::size_t h = 0; h < orte.size(); ++h)
            CHECK(std::abs(m.radiation[h] - vorn.radiation[h]) < 1e-6 * std::abs(vorn.radiation[h]));
    }
    SUBCASE("der naechste Randpunkt")
    {
        const kp::RimPoint r = kp::nearestRimPoint(kreis, {0.03, 0.0});
        CHECK(std::abs(r.distance - (radius - 0.03)) < 1e-4);
        CHECK(std::abs(r.point.x - radius) < 1e-4);
        CHECK(std::abs(r.point.y) < 1e-3);
        const kp::RimPoint aussen = kp::nearestRimPoint({{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}}, {0.5, 1.5});
        CHECK(aussen.distance == doctest::Approx(0.5));
        CHECK(aussen.point.x == doctest::Approx(0.5));
        CHECK(aussen.point.y == doctest::Approx(1.0));
    }
}

TEST_CASE("Loop Koerper 31c-5b erste Mode der Pruefplatte")
{
    // frei aufliegend 0,3 × 0,2 m, 8 mm Fichte, k = 3: die erste Mode ist sin(πx/a) sin(πy/b),
    // bezueglich M normiert mit der Amplitude √(4/(ρhab)) (die Drehtraegheit aendert das um Promille)
    const double la = 0.3, lb = 0.2, h = 0.008, rho = 380.0;
    const kp::PlateSystem s = platte({{0.0, 0.0}, {la, 0.0}, {la, lb}, {0.0, lb}}, 0.04, 3, h, kp::SupportType::HingedAxisParallel);
    const std::vector<kp::BridgePoint> punkte = {{60, {la / 2, lb / 2}, "Mitte"}, {61, {la / 4, lb / 4}, "Viertel"}};
    const kp::ListeningPoint fern{"far", {la / 2, lb / 2}, 20.0, "Fernfeld"};
    const kp::Evaluation auswertung(s, kp::LagrangeTriangle(3), punkte, {fern});

    for (const auto& loeser : kp::eigenSolvers())
    {
        CAPTURE(loeser->name());
        kp::EigenJob auftrag;
        auftrag.k = &s.k;
        auftrag.m = &s.m;
        auftrag.toHz = 400.0;  // Navier: f11 rund 300 Hz, f21 rund 500 Hz
        std::vector<kp::ModeInBody> moden;
        auftrag.jeMode = [&](const kp::Mode& mode) { moden.push_back(auswertung.values(mode)); };
        const kp::EigenResult erg = loeser->solve(auftrag);
        REQUIRE_MESSAGE(erg.errorText.empty(), erg.errorText);
        REQUIRE(moden.size() == 1);
        const kp::ModeInBody& m = moden.front();
        REQUIRE(m.atBridgePoint.size() == 2);
        CHECK(auswertung.bridgePoints()[0].inMesh);

        const double amplitude = std::sqrt(4.0 / (rho * h * la * lb));
        CHECK(std::abs(m.atBridgePoint[0]) == doctest::Approx(amplitude).epsilon(0.01));
        CHECK(m.atBridgePoint[1] / m.atBridgePoint[0] == doctest::Approx(0.5).epsilon(1e-3));  // sin²(π/4)
        CHECK(m.lossFactor == doctest::Approx(kp::Damping{}.lossFactor(m.frequencyHz)));

        // Fernfeld: G ≈ ρ/(2π) e^{−ikR}/R ∫φ dS, ∫ sin·sin = 4ab/π² (Vorzeichen wie die Mitte)
        const kp::Air luft;
        const double integral = std::copysign(amplitude * 4.0 * la * lb / (std::numbers::pi * std::numbers::pi), m.atBridgePoint[0]);
        const double wellenzahl = 2.0 * std::numbers::pi * m.frequencyHz / luft.speedOfSound;
        const std::complex<double> soll =
            luft.density / (2.0 * std::numbers::pi) * std::exp(std::complex<double>(0.0, -wellenzahl * fern.height)) / fern.height * integral;
        REQUIRE(m.radiation.size() == 1);
        CHECK(std::abs(m.radiation[0] - soll) < 0.01 * std::abs(soll));
        MESSAGE(loeser->name(), ": f1 ", m.frequencyHz, " Hz, phi(Mitte) ", m.atBridgePoint[0], " (Navier ", amplitude, "), |G| ",
                std::abs(m.radiation[0]), " (", std::abs(soll), ")");
    }
}

TEST_CASE("Loop Koerper 31c-5b Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "die Test-Exe aus dem Projekt-Root starten");
    REQUIRE(plan.listeningPoints.size() == 2);
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, 1000.0));
    REQUIRE(netz.errorText.empty());
    const kp::LagrangeTriangle element(2);
    const kp::PlateSystem s =
        kp::buildSystem(netz, element, plan);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const auto beginn = std::chrono::steady_clock::now();
    const kp::Evaluation auswertung(s, element, plan.bridgePoints, plan.listeningPoints);
    const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
    int imNetz = 0;
    double groessterAbstand = 0.0;
    for (const kp::Sampling& a : auswertung.bridgePoints())
    {
        imNetz += a.inMesh ? 1 : 0;
        groessterAbstand = std::max(groessterAbstand, a.distance);
    }
    MESSAGE("Steinway D (Netz bis 1 kHz, k = 2): ", imNetz, " von ", plan.bridgePoints.size(), " Stegpunkten im Netz, groesster Abstand ",
            groessterAbstand * 1e3, " mm; Vorbereitung ", sekunden, " s");
    CHECK(imNetz == static_cast<int>(plan.bridgePoints.size()));
}

TEST_CASE("Loop Koerper 31c-6 Daempfung je Werkstoff: die Mischung")
{
    const kp::Damping gesetz;
    const double f = 1234.5;
    // ohne Anteile, ohne eigene Verlustfaktoren: genau das Gesetz, Bit fuer Bit
    CHECK(kp::lossFactorFromShares(gesetz, f, {}, {}) == gesetz.lossFactor(f));
    CHECK(kp::lossFactorFromShares(gesetz, f, {0.3, 0.7}, {0.0, 0.0}) == gesetz.lossFactor(f));
    CHECK(kp::lossFactorFromShares(gesetz, f, {0.3, 0.7}, {}) == gesetz.lossFactor(f));
    // ganz in einem Werkstoff mit eigenem Wert: dieser Wert
    CHECK(kp::lossFactorFromShares(gesetz, f, {0.0, 1.0}, {0.0, 1.0e-3}) == doctest::Approx(1.0e-3).epsilon(1e-12));
    // gemischt: das Mittel, gewichtet mit den Anteilen
    const double soll = 0.3 * gesetz.lossFactor(f) + 0.7 * 1.0e-3;
    CHECK(kp::lossFactorFromShares(gesetz, f, {0.3, 0.7}, {0.0, 1.0e-3}) == doctest::Approx(soll).epsilon(1e-12));
    CHECK(kp::lossFactorFromShares(gesetz, f, {0.3, 0.7}, {0.02, 1.0e-3}) == doctest::Approx(0.3 * 0.02 + 0.7 * 1.0e-3).epsilon(1e-12));
}

TEST_CASE("Loop Koerper 31c-6 Daempfung je Werkstoff: Verformungsenergie an der Pruefplatte")
{
    // frei aufliegend 0,3 × 0,2 m, 8 mm Fichte, k = 3; links von x = 0,15 Werkstoff 0, rechts Werkstoff 1 —
    // beide dieselbe Fichte, nur anders benannt: die Moden bleiben die der Platte
    const double la = 0.3, lb = 0.2, h = 0.008;
    kp::MeshJob netzAuftrag;
    netzAuftrag.outline = {{0.0, 0.0}, {la, 0.0}, {la, lb}, {0.0, lb}};
    netzAuftrag.edge = 0.04;
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(netzAuftrag);
    REQUIRE(netz.errorText.empty());
    const kp::Material mat = fichte();
    const auto steife = [&](kp::Point2 p) {
        kp::Stiffness st = kp::rotated(mat, 0.0);
        st.h = h;
        st.material = p.x < la / 2 ? 0 : 1;
        return st;
    };
    const kp::LagrangeTriangle element(3);
    const kp::PlateSystem s = kp::buildSystem(netz, element, steife, kp::SupportType::HingedAxisParallel);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const kp::DeformationEnergy energie(s, element, steife, 2);
    CHECK(energie.materialCount() == 2);
    const std::vector<double> verlust = {0.0, 1.0e-3};  // rechts „Glas", links das Gesetz
    const kp::Evaluation mit(s, element, {}, {}, {}, {}, &energie, verlust);
    const kp::Evaluation ohne(s, element, {}, {}, {}, {}, &energie, {0.0, 0.0});

    std::vector<kp::Mode> moden;
    kp::EigenJob auftrag;
    auftrag.k = &s.k;
    auftrag.m = &s.m;
    auftrag.toHz = 1500.0;  // die ersten Moden (Navier: f11 rund 300 Hz)
    auftrag.jeMode = [&](const kp::Mode& mode) { moden.push_back(mode); };
    const kp::EigenResult erg = kp::eigenSolvers().front()->solve(auftrag);
    REQUIRE_MESSAGE(erg.errorText.empty(), erg.errorText);
    REQUIRE(moden.size() >= 4);

    for (const kp::Mode& mode : moden)
    {
        CAPTURE(mode.frequencyHz);
        // 2 Σ U_m = φᵀ K φ = ω² (die Form ist bezueglich M normiert) — dieselbe Energie wie K
        const std::vector<double> u = energie.perMaterial(mode.form);
        REQUIRE(u.size() == 2);
        const double omega = 2.0 * std::numbers::pi * mode.frequencyHz;
        CHECK(2.0 * (u[0] + u[1]) == doctest::Approx(omega * omega).epsilon(1e-6));  // bis auf den Rest des Loesers
        CHECK(u[0] > 0.0);
        CHECK(u[1] > 0.0);
        const kp::ModeInBody m = mit.values(mode);
        REQUIRE(m.materialShare.size() == 2);
        CHECK(m.materialShare[0] + m.materialShare[1] == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(m.lossFactor == doctest::Approx(kp::lossFactorFromShares(kp::Damping{}, mode.frequencyHz, m.materialShare, verlust))
                                     .epsilon(1e-12));
        // ohne eigene Verlustfaktoren: genau das Gesetz
        CHECK(ohne.values(mode).lossFactor == kp::Damping{}.lossFactor(mode.frequencyHz));
    }
    // die erste Mode (sin · sin) liegt symmetrisch zur Mitte: halb links, halb rechts
    const kp::ModeInBody erste = mit.values(moden.front());
    CHECK(erste.materialShare[0] == doctest::Approx(0.5).epsilon(0.01));
    const double soll = 0.5 * kp::Damping{}.lossFactor(moden.front().frequencyHz) + 0.5 * 1.0e-3;
    CHECK(erste.lossFactor == doctest::Approx(soll).epsilon(0.01));
    MESSAGE("erste Mode ", moden.front().frequencyHz, " Hz: Anteile ", erste.materialShare[0], " / ", erste.materialShare[1],
            ", eta ", erste.lossFactor, " (Gesetz ", kp::Damping{}.lossFactor(moden.front().frequencyHz), ")");

    // der statistische Teil nimmt das Mittel der Anteile im Band und dieselben Verlustfaktoren
    std::vector<kp::ModeInBody> ausgewertet;
    for (const kp::Mode& mode : moden) ausgewertet.push_back(mit.values(mode));
    while (ausgewertet.size() < 12) ausgewertet.push_back(ausgewertet.back());  // zehn im Band braucht die Schaetzung
    const kp::StatisticalPart st =
        kp::estimate(ausgewertet, 0.0, 2000.0, 2000.0, 4000.0, kp::Damping{}, 7, verlust);
    REQUIRE(st.materialShare.size() == 2);
    CHECK(st.materialShare[0] + st.materialShare[1] == doctest::Approx(1.0).epsilon(1e-12));
    for (const kp::ModeInBody& g : kp::drawModes(st))
    {
        CHECK(g.materialShare == st.materialShare);
        CHECK(g.lossFactor == kp::lossFactorFromShares(st.damping, g.frequencyHz, st.materialShare, verlust));
    }
}

TEST_CASE("Loop Koerper 31c-6 Daempfung je Werkstoff: der Steinway D kennt seine Werkstoffe")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "die Test-Exe aus dem Projekt-Root starten");
    REQUIRE(plan.materials.size() >= 2);
    // jeder Punkt der Platte hat einen Werkstoff des Bauplans
    int ohne = 0, platte = 0;
    for (double x = 0.05; x < 1.4; x += 0.05)
        for (double y = 0.05; y < 1.9; y += 0.05)
        {
            const kp::Stiffness st = kp::stiffnessAt(plan, {x, y});
            ohne += st.material < 0 || st.material >= static_cast<int>(plan.materials.size()) ? 1 : 0;
            platte += plan.materials[static_cast<std::size_t>(std::max(0, st.material))].name == plan.plate.material ? 1 : 0;
        }
    CHECK(ohne == 0);
    CHECK(platte > 0);
}
