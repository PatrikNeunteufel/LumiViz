/**
 ****************************************************************************************
 * @file   test_LoopKoerperBauplan.cpp
 * @brief  Loop, Stufe 31c-1: der Bauplan eines Instrumentkoerpers und seine Datei
 *         `.lvinstbodyplan` (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik
 *         S147: BM1 a, BM3 a, BM3-2 a, BM5 a, GB1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Dateien aus dem Repo, ohne Qt-Anwendung.
 *
 * - Die Geometrie der Bibliothek `InstrumentBody`: Flaeche, innen, Abstand zur Linie,
 *   das Dickenraster, die Masse von Platte und Leisten an Faellen, die sich von Hand
 *   rechnen lassen.
 * - Isotrope Werkstoffe (Glas, GB1 a): G = E / (2 (1 + ν)).
 * - `pruefe` findet, was an einem Bauplan nicht stimmt.
 * - Die Datei: Hin- und Rueckweg gleich, jedes Feld geschrieben, NaN im Raster als null,
 *   falsches Format und zu neue Fassung abgewiesen; Fassung 1 (ohne Hoerorte) lesbar.
 * - Hoerorte (S148, BM6 a, BM6-1 a): in `pruefe`, in der Datei, beim Steinway D das Stereopaar
 *   12 cm ueber den Saiten an den Stegpunkten von MIDI 43 und 86.
 * - Der mitgelieferte Steinway D (BM2 a, `make_steinway_d.py`), vom Arbeitsordner aus gelesen
 *   (die Test-Exe aus dem Projekt-Root starten): in sich stimmig, 88 Tasten, jeder Stegpunkt
 *   auf dem Steg, Dicken in den Spannen von RT-0425 §2.1, Masse plausibel.
 * - Der MAESSTRO-Prueffall (S150, PF1 a, PF2 a; Testdaten unter `koerper/`, aus
 *   `make_steinway_d.py --maesstro`): Umriss, Rippenlinien und Stegpunkte wie im Steinway D,
 *   Platte, Stege, Rippen und Werkstoffe nach MAESSTRO Tab. 1–2, der Steg geteilt bei 40/41.
 * - Die drei Varianten (S151, Stufe 31c-8, VA1 a; aus demselben Lauf): MP1 Platte 16 mm, MP2 jede
 *   zweite Rippe (9 von 17, Abb. 4 b), MP3 ohne Rippen — sonst gleich wie RP.
 * - Die Icons der beiden Endungen (IC1 a) liegen, wo `dateiArtIcon` sie sucht
 *   (`lumiviz_<endung>.ico`), ebenfalls vom Arbeitsordner aus.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/BuildPlan.hpp"
#include "InstrumentBody/Plate.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>

#include <cmath>
#include <limits>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

/// Ein Bauplan, an dem sich alles von Hand nachrechnen laesst: eine Platte 1 m × 0,5 m,
/// 8 mm Fichte (400 kg/m³), eine Rippe 1 m lang, 20 × 10 mm, ein Steg aus Glas.
kp::BuildPlan simplePlan()
{
    kp::BuildPlan plan;
    plan.title = "Pruefplatte";
    plan.description = "Rechteck fuer die Tests";
    plan.source = "von Hand";
    kp::Material spruce;
    spruce.name = "spruce";
    spruce.density = 400.0;
    spruce.ex = 11.0e9;
    spruce.ey = 0.65e9;
    spruce.gxy = 0.66e9;
    spruce.gxz = 1.2e9;
    spruce.gyz = 0.042e9;
    spruce.nuxy = 0.26;
    spruce.lossFactor = 0.02;
    spruce.source = "MAESSTRO Tab. 2 (Dichte gerundet)";
    kp::Material glass;
    glass.name = "glass";
    glass.art = kp::MaterialArt::Isotropic;
    glass.density = 2500.0;
    glass.ex = 70.0e9;
    glass.nuxy = 0.22;
    plan.materials = {spruce, glass};
    plan.plate.material = "spruce";
    plan.plate.grainAngleDegrees = 135.0;
    plan.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}, {0.0, 0.5}};
    plan.plate.thickness = 0.008;
    plan.ribs.push_back({"rib 1", "spruce", {{0.0, 0.25}, {1.0, 0.25}}, {0.02, 0.02}, {0.01, 0.01}});
    plan.bridges.push_back({"bridge", "glass", {{0.5, 0.0}, {0.5, 0.5}}, {0.03, 0.03}, {0.03, 0.03}});
    plan.bridgePoints = {{60, {0.5, 0.1}, "von Hand"}, {72, {0.5, 0.3}, "von Hand"}};
    plan.listeningPoints = {{"left", {0.3, 0.2}, 0.15, "von Hand"}, {"right", {0.7, 0.2}, 0.15, "von Hand"}};
    return plan;
}

}  // namespace

TEST_CASE("Loop body 31c-1 Geometry")
{
    const std::vector<kp::Point2> rectangle = {{0.0, 0.0}, {2.0, 0.0}, {2.0, 1.0}, {0.0, 1.0}};
    CHECK(kp::area(rectangle) == doctest::Approx(2.0));
    // gegen den Uhrzeiger und mit ihm dieselbe Flaeche
    CHECK(kp::area({{0.0, 0.0}, {0.0, 1.0}, {2.0, 1.0}, {2.0, 0.0}}) == doctest::Approx(2.0));
    CHECK(kp::area({{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}}) == doctest::Approx(0.5));

    CHECK(kp::inner(rectangle, {1.0, 0.5}));
    CHECK_FALSE(kp::inner(rectangle, {2.5, 0.5}));
    CHECK_FALSE(kp::inner(rectangle, {1.0, -0.1}));

    const std::vector<kp::Point2> kink = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}};
    CHECK(kp::distanceToLine({0.5, 0.2}, kink) == doctest::Approx(0.2));
    CHECK(kp::distanceToLine({1.3, 0.5}, kink) == doctest::Approx(0.3));
    CHECK(kp::distanceToLine({-0.3, -0.4}, kink) == doctest::Approx(0.5));  // am Anfang vorbei
    CHECK(kp::length(kink) == doctest::Approx(2.0));
}

TEST_CASE("Loop body 31c-1 Thickness grid")
{
    kp::Grid r;
    r.originPoint = {0.0, 0.0};
    r.step = 1.0;
    r.nx = 2;
    r.ny = 2;
    r.values = {1.0, 3.0, 5.0, 7.0};
    CHECK(r.valueAt({0.0, 0.0}) == doctest::Approx(1.0));
    CHECK(r.valueAt({1.0, 1.0}) == doctest::Approx(7.0));
    CHECK(r.valueAt({0.5, 0.5}) == doctest::Approx(4.0));
    CHECK(r.valueAt({0.5, 0.0}) == doctest::Approx(2.0));
    // ein fehlender Nachbar zaehlt nicht
    r.values[3] = std::numeric_limits<double>::quiet_NaN();
    CHECK(r.valueAt({0.5, 0.5}) == doctest::Approx(3.0));
    // weit draussen: kein Wert, die Platte nimmt ihre feste Dicke
    CHECK(std::isnan(r.valueAt({5.0, 5.0})));
    kp::Plate p;
    p.thickness = 0.006;
    p.thicknessGrid = r;
    CHECK(p.thicknessAt({5.0, 5.0}) == doctest::Approx(0.006));
    CHECK(p.thicknessAt({0.0, 0.0}) == doctest::Approx(1.0));
}

TEST_CASE("Loop body 31c-1 Mass and materials")
{
    const kp::BuildPlan plan = simplePlan();
    // Platte 1 × 0,5 × 0,008 m³ · 400 = 1,6 kg (das Raster der Summe trifft das Rechteck genau)
    CHECK(kp::plateMass(plan) == doctest::Approx(1.6).epsilon(1e-6));
    // Rippe 1 m · 0,02 · 0,01 · 400 = 0,08 kg; Steg 0,5 m · 0,03 · 0,03 · 2500 = 1,125 kg
    CHECK(kp::mass(plan.ribs[0], 400.0) == doctest::Approx(0.08));
    CHECK(kp::mass(plan) == doctest::Approx(1.6 + 0.08 + 1.125).epsilon(1e-6));
    // eine Leiste, die sich verjuengt: Querschnitt im Mittel
    const kp::Rib pointed{"taper", "spruce", {{0.0, 0.0}, {1.0, 0.0}}, {0.02, 0.0}, {0.01, 0.01}};
    CHECK(kp::mass(pointed, 400.0) == doctest::Approx(0.04));

    // Glas (GB1 a): isotrop, die Schubmoduln aus E und ν
    const kp::Material glass = kp::completed(*kp::findMaterial(plan, "glass"));
    CHECK(glass.ey == doctest::Approx(70.0e9));
    CHECK(glass.gxy == doctest::Approx(70.0e9 / (2.0 * 1.22)));
    CHECK(glass.gxz == doctest::Approx(glass.gxy));
    CHECK(glass.gyz == doctest::Approx(glass.gxy));
    // Holz bleibt, wie es ist
    const kp::Material spruce = kp::completed(*kp::findMaterial(plan, "spruce"));
    CHECK(spruce.ey == doctest::Approx(0.65e9));
    CHECK(kp::findMaterial(plan, "maple") == nullptr);
}

TEST_CASE("Loop body 31c-1 check")
{
    CHECK(kp::check(simplePlan()).empty());

    const auto findingsWith = [](auto modify) {
        kp::BuildPlan plan = simplePlan();
        modify(plan);
        return kp::check(plan);
    };
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.plate.material = "maple"; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.plate.outline.resize(2); }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.plate.thickness = 0.0; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.materials.push_back(p.materials[0]); }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.materials[0].density = 0.0; }).empty());
    // isotrop: ν ab 0,5 geht nicht; orthotrop: 1 − ν_xy·ν_yx muss positiv bleiben
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.materials[1].nuxy = 0.5; }).empty());
    CHECK(findingsWith([](kp::BuildPlan& p) { p.materials[0].nuxy = 0.9; }).empty());  // 0,81 · 0,65/11 < 1
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.materials[0].nuxy = 5.0; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.ribs[0].height.pop_back(); }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.bridges[0].width[0] = 0.0; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.bridges[0].material = "oak"; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.bridgePoints[1].key = 60; }).empty());
    // Hoerorte (BM6 a): Name eindeutig, ueber der Platte
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.listeningPoints[1].name = "left"; }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.listeningPoints[0].name.clear(); }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) { p.listeningPoints[0].height = 0.0; }).empty());
    CHECK(findingsWith([](kp::BuildPlan& p) { p.listeningPoints.clear(); }).empty());
    CHECK_FALSE(findingsWith([](kp::BuildPlan& p) {
                    p.plate.thicknessGrid.nx = 2;
                    p.plate.thicknessGrid.ny = 2;
                    p.plate.thicknessGrid.step = 0.1;
                    p.plate.thicknessGrid.values = {0.008};
                }).empty());
}

TEST_CASE("Loop body 31c-1 File")
{
    kp::BuildPlan plan = simplePlan();
    plan.plate.thicknessGrid.originPoint = {0.05, 0.05};
    plan.plate.thicknessGrid.step = 0.1;
    plan.plate.thicknessGrid.nx = 2;
    plan.plate.thicknessGrid.ny = 1;
    plan.plate.thicknessGrid.values = {0.009, std::numeric_limits<double>::quiet_NaN()};
    plan.backSide = {0.4, 68.0, "Test"};        // Fassung 3 (HU4 a)
    plan.damping = {2.0e-5, 0.07, 4.5, "Test"};  // Fassung 3 (HU4-1 a)

    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("format")).toString() == QLatin1String(kBuildPlanFormat));
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    // jedes Feld steht da, auch ein leeres
    for (const char* field : {"title", "description", "source", "units", "materials", "plate", "ribs", "bridges", "bridgePoints",
                             "listeningPoints", "backside", "damping"})
        CHECK_MESSAGE(json.contains(QLatin1String(field)), field);
    for (const char* field : {"rimDepth", "shadowHz", "source"})
        CHECK_MESSAGE(json.value(QStringLiteral("backside")).toObject().contains(QLatin1String(field)), field);
    for (const char* field : {"a", "b", "c", "law", "source"})
        CHECK_MESSAGE(json.value(QStringLiteral("damping")).toObject().contains(QLatin1String(field)), field);
    // Fassung 2 ohne die Bloecke: Rueckseite aus, Daempfung RT-0425 mit c = 0
    {
        QJsonObject two = json;
        two.remove(QStringLiteral("backside"));
        two.remove(QStringLiteral("damping"));
        two[QStringLiteral("version")] = 2;
        kp::BuildPlan old;
        REQUIRE(fromJson(two, old));
        CHECK_FALSE(old.backSide.an());
        CHECK(old.damping == kp::Damping{});
        CHECK(old.damping.c == 0.0);
        CHECK(old.damping.lossFactor(1000.0) == doctest::Approx(0.0143).epsilon(0.01));
    }
    const QJsonObject listeningPoint = json.value(QStringLiteral("listeningPoints")).toArray()[0].toObject();
    for (const char* field : {"name", "x", "y", "z", "source"}) CHECK_MESSAGE(listeningPoint.contains(QLatin1String(field)), field);
    const QJsonObject plate = json.value(QStringLiteral("plate")).toObject();
    for (const char* field : {"material", "grainAngle", "outline", "thickness", "thicknessGrid"})
        CHECK_MESSAGE(plate.contains(QLatin1String(field)), field);
    const QJsonObject glass = json.value(QStringLiteral("materials")).toArray()[1].toObject();
    CHECK(glass.value(QStringLiteral("kind")).toString() == QLatin1String("isotropic"));
    CHECK(glass.contains(QStringLiteral("lossFactor")));
    // NaN steht als null
    const QJsonArray values = plate.value(QStringLiteral("thicknessGrid")).toObject().value(QStringLiteral("values")).toArray();
    REQUIRE(values.size() == 2);
    CHECK(values[1].isNull());

    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);

    // ein leerer Bauplan geht auch hin und zurueck, mit allen Feldern
    const QJsonObject isEmpty = alsJson(kp::BuildPlan{});
    CHECK(isEmpty.value(QStringLiteral("plate")).toObject().contains(QStringLiteral("thicknessGrid")));
    kp::BuildPlan emptyBack;
    REQUIRE(fromJson(isEmpty, emptyBack));
    CHECK(emptyBack == kp::BuildPlan{});

    // falsches Format: abgewiesen, der Bauplan bleibt
    QJsonObject foreign = json;
    foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-instrument");
    bool tooNew = true;
    kp::BuildPlan stays = simplePlan();
    CHECK_FALSE(fromJson(foreign, stays, &tooNew));
    CHECK_FALSE(tooNew);
    CHECK(stays == simplePlan());

    // Fassung 1 (vor S148) kennt keine Hoerorte: lesbar, ohne Hoerorte
    QJsonObject old = json;
    old[QStringLiteral("version")] = 1;
    old.remove(QStringLiteral("listeningPoints"));
    kp::BuildPlan fromOld;
    REQUIRE(fromJson(old, fromOld, &tooNew));
    CHECK_FALSE(tooNew);
    CHECK(fromOld.listeningPoints.empty());
    kp::BuildPlan withoutListeningPoints = plan;
    withoutListeningPoints.listeningPoints.clear();
    CHECK(fromOld == withoutListeningPoints);

    // eine Fassung, die es noch nicht gibt
    QJsonObject newer = json;
    newer[QStringLiteral("version")] = kp::kBuildPlanVersion + 1;
    CHECK_FALSE(fromJson(newer, stays, &tooNew));
    CHECK(tooNew);

    // ein kaputter Punkt im Umriss
    QJsonObject broken = json;
    QJsonObject brokenPlate = plate;
    brokenPlate[QStringLiteral("outline")] = QJsonArray{QJsonArray{0.0}};
    broken[QStringLiteral("plate")] = brokenPlate;
    CHECK_FALSE(fromJson(broken, stays));
}

TEST_CASE("Loop body 31c-1 Steinway D")
{
    kp::BuildPlan plan;
    bool tooNew = false;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan, &tooNew),
                    "start the test exe from the project root");
    CHECK_FALSE(tooNew);
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // Holz nach Chabassier, Joly & Chaigne 2013, Tab. I
    const kp::Material* spruce = kp::findMaterial(plan, "spruce");
    const kp::Material* beech = kp::findMaterial(plan, "beech");
    REQUIRE(spruce);
    REQUIRE(beech);
    CHECK(spruce->density == doctest::Approx(380.0));
    CHECK(spruce->ex == doctest::Approx(11.0e9));
    CHECK(beech->density == doctest::Approx(750.0));
    CHECK(plan.plate.material == "spruce");

    // 88 Tasten, A0 … C8; C1 … B7 aus Anhang A, die vier anderen verlaengert
    REQUIRE(plan.bridgePoints.size() == 88);
    CHECK(plan.bridgePoints.front().key == 21);
    CHECK(plan.bridgePoints.back().key == 108);
    int fromAppendix = 0;
    for (const kp::BridgePoint& s : plan.bridgePoints) fromAppendix += s.source.rfind("RT-0425", 0) == 0 ? 1 : 0;
    CHECK(fromAppendix == 84);
    // Stichproben aus Anhang A (RT-0425, gedruckt S. 11 und 15)
    const auto place = [&](int key) {
        for (const kp::BridgePoint& s : plan.bridgePoints)
            if (s.key == key) return s.place;
        return kp::Point2{};
    };
    CHECK(place(24).x == doctest::Approx(0.40));  // C1
    CHECK(place(24).y == doctest::Approx(1.69));
    CHECK(place(96).x == doctest::Approx(1.24));  // C7
    CHECK(place(96).y == doctest::Approx(0.02));
    CHECK(place(107).y == doctest::Approx(-0.03));  // B7: unter y = 0, der Umriss reicht dorthin

    // jeder Stegpunkt liegt auf dem Steg (halbe Breite) und im Umriss
    REQUIRE(plan.bridges.size() == 1);
    const kp::Rib& bridge = plan.bridges[0];
    double largest = 0.0;
    for (const kp::BridgePoint& s : plan.bridgePoints)
    {
        const double d = kp::distanceToLine(s.place, bridge.line);
        largest = std::max(largest, d);
        CHECK_MESSAGE(d <= bridge.width.front() / 2.0, "key ", s.key, ": ", d, " m beside the bridge");
        CHECK_MESSAGE(kp::inner(plan.plate.outline, s.place), "key ", s.key);
    }
    MESSAGE("largest distance of a bridge point from the bridge line: ", largest * 1e3, " mm");

    // Dicken gesamt in den Spannen von RT-0425 §2.1 (Platte 6–9 mm — das Bild zeigt bis 9,9;
    // Steg 29–69 mm; Rippen 9–35 mm), mit dem Raster der Auswertung (2 cm) als Spiel
    double plMin = 1.0, plMax = 0.0;
    for (const double v : plan.plate.thicknessGrid.values)
    {
        if (std::isnan(v)) continue;
        plMin = std::min(plMin, v);
        plMax = std::max(plMax, v);
    }
    CHECK(plMin >= 0.006 - 1e-4);
    CHECK(plMax <= 0.010);
    const auto total = [&](const kp::Rib& l, double& lo, double& hi) {
        for (std::size_t k = 0; k < l.line.size(); ++k)
        {
            const double g = l.height[k] + plan.plate.thicknessAt(l.line[k]);
            lo = std::min(lo, g);
            hi = std::max(hi, g);
        }
    };
    double stLo = 1.0, stHi = 0.0;
    total(bridge, stLo, stHi);
    CHECK(stLo >= 0.029 - 0.003);
    CHECK(stHi <= 0.069 + 0.003);
    double riLo = 1.0, riHi = 0.0;
    for (const kp::Rib& r : plan.ribs) total(r, riLo, riHi);
    CHECK(riLo >= 0.009 - 0.002);
    CHECK(riHi <= 0.035 + 0.003);
    CHECK(plan.ribs.size() == 16);

    // Flaeche und Masse: rund 2 m²; Plath 2019 Tab. 6.2 misst am fertigen Boden eines
    // Konzertfluegels 13,70 kg — RT-0425 zeichnet die Rippen kuerzer (0,3 … 0,8 m), deshalb weniger
    const double area = kp::area(plan.plate.outline);
    const double mass = kp::mass(plan);
    MESSAGE("area ", area, " m², mass ", mass, " kg (plate ", kp::plateMass(plan), " kg)");
    CHECK(area == doctest::Approx(2.05).epsilon(0.03));
    CHECK(mass > 10.0);
    CHECK(mass < 15.0);

    // Hoerorte (BM6-1 a): ein Stereopaar 12 cm ueber den Saiten, ueber den Stegpunkten von MIDI 43
    // und 86; z ueber der Mittelflaeche = halbe Plattendicke + Hoehe des Stegs dort + 12 cm
    REQUIRE(plan.listeningPoints.size() == 2);
    const std::pair<const char*, int> pair[] = {{"left", 43}, {"right", 86}};
    for (std::size_t i = 0; i < 2; ++i)
    {
        const kp::ListeningPoint& h = plan.listeningPoints[i];
        CAPTURE(h.name);
        CHECK(h.name == pair[i].first);
        CHECK(h.place.x == doctest::Approx(place(pair[i].second).x));
        CHECK(h.place.y == doctest::Approx(place(pair[i].second).y));
        const kp::OnRib onRibHit = kp::onRib(bridge, h.place);
        CHECK(onRibHit.isOnRib);
        // das Skript nimmt die Plattendicke der naechsten Rasterzelle, die Bibliothek bilinear: 1 mm Spiel
        const double target = plan.plate.thicknessAt(h.place) / 2.0 + onRibHit.height + 0.12;
        CHECK_MESSAGE(std::abs(h.height - target) < 0.001, "z ", h.height, " m, expected ", target, " m");
    }
}

TEST_CASE("Loop body 31c-6 MAESSTRO test case")
{
    // PF1 a, PF2 a: der Steinway D mit den Vereinfachungen von MAESSTRO (Elie, Cotte & Boutillon 2022,
    // Tab. 1 und 2), Testdaten aus `make_steinway_d.py --maesstro`
    kp::BuildPlan plan;
    kp::BuildPlan steinway;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/maesstro_rp") +
                                    QLatin1String(kBuildPlanExtension),
                                plan),
                    "start the test exe from the project root");
    REQUIRE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), steinway));
    const std::vector<std::string> findings = kp::check(plan);
    for (const std::string& b : findings) MESSAGE(b);
    CHECK(findings.empty());

    // vom Steinway D unveraendert: Umriss, die 16 Rippenlinien, Stegpunkte; dazu die siebzehnte Rippe
    // in der Diskant-Ecke (PF3 a): parallel zur sechzehnten, rund 105 mm weiter, kreuzt den Diskant-Steg
    CHECK(plan.plate.outline == steinway.plate.outline);
    CHECK(plan.bridgePoints == steinway.bridgePoints);
    REQUIRE(plan.ribs.size() == steinway.ribs.size() + 1);
    for (std::size_t k = 0; k < steinway.ribs.size(); ++k) CHECK(plan.ribs[k].line == steinway.ribs[k].line);
    const kp::Rib& corner = plan.ribs.back();
    const kp::Rib& sixteen = plan.ribs[steinway.ribs.size() - 1];
    const double cornerDistance = kp::distanceToLine(corner.line[corner.line.size() / 2], {sixteen.line.front(), sixteen.line.back()});
    MESSAGE("corner rib ", corner.name, ": ", cornerDistance * 1e3, " mm from the sixteenth");
    CHECK(cornerDistance == doctest::Approx(0.105).epsilon(0.02));
    for (const kp::Point2& p : corner.line) CHECK(kp::inner(plan.plate.outline, p));

    // Tab. 2: Sitka und Buche, je η = 2 %
    const kp::Material* sitka = kp::findMaterial(plan, "sitka");
    const kp::Material* beech = kp::findMaterial(plan, "beech");
    REQUIRE(sitka);
    REQUIRE(beech);
    CHECK(sitka->density == doctest::Approx(380.0));
    CHECK(sitka->ex == doctest::Approx(11.0e9));
    CHECK(sitka->gyz == doctest::Approx(0.042e9));
    CHECK(beech->density == doctest::Approx(750.0));
    CHECK(beech->ey == doctest::Approx(2.24e9));
    CHECK(sitka->lossFactor == doctest::Approx(0.02));
    CHECK(beech->lossFactor == doctest::Approx(0.02));

    // Tab. 1: Platte 8 mm ueberall, Faser 135°
    CHECK(plan.plate.material == "sitka");
    CHECK(plan.plate.grainAngleDegrees == doctest::Approx(135.0));
    CHECK(plan.plate.thicknessGrid.isEmpty());
    CHECK(plan.plate.thicknessAt({0.5, 1.0}) == doctest::Approx(0.008));

    // zwei Stege (PF2 a): der Bass-Steg 60 × 32 mm traegt die Tasten 21–40, der Diskant-Steg
    // 20 × 32 mm die Tasten 41–108; jeder Stegpunkt auf seinem Steg, der Haken entfaellt
    REQUIRE(plan.bridges.size() == 2);
    const kp::Rib& bass = plan.bridges[0];
    const kp::Rib& treble = plan.bridges[1];
    CHECK(bass.name == "bass bridge");
    CHECK(treble.name == "treble bridge");
    for (const double h : bass.height) CHECK(h == doctest::Approx(0.060));
    for (const double h : treble.height) CHECK(h == doctest::Approx(0.020));
    for (const kp::Rib* l : {&bass, &treble})
    {
        CHECK(l->material == "beech");
        for (const double b : l->width) CHECK(b == doctest::Approx(0.032));
    }
    for (const kp::BridgePoint& s : plan.bridgePoints)
    {
        const kp::Rib& own = s.key <= 40 ? bass : treble;
        const double d = kp::distanceToLine(s.place, own.line);
        CHECK_MESSAGE(d <= 0.016, "key ", s.key, ": ", d, " m beside its bridge");
    }
    // jedes der vier Enden einen Tastenabstand hinter der aeussersten Taste (PF2 a): kein Stegende auf einem Stegpunkt
    const auto place = [&](int key) {
        for (const kp::BridgePoint& s : plan.bridgePoints)
            if (s.key == key) return s.place;
        return kp::Point2{};
    };
    const auto path = [](kp::Point2 a, kp::Point2 b) { return std::hypot(a.x - b.x, a.y - b.y); };
    CHECK(path(bass.line.front(), place(40)) > 0.008);  // Taste 40 liegt 12 mm neben der Linie
    CHECK(path(bass.line.back(), place(21)) > 0.015);
    CHECK(path(treble.line.front(), place(41)) > 0.05);
    CHECK(path(treble.line.back(), place(108)) > 0.008);
    double distance = 1.0;
    for (const kp::Point2& p : bass.line) distance = std::min(distance, kp::distanceToLine(p, treble.line));
    MESSAGE("smallest distance of the two bridges: ", distance * 1e3, " mm");
    CHECK(distance > 0.05);

    // Tab. 1: Rippen ohne Verjuengung, von Bass nach Diskant 27 → 17 mm hoch, 25 → 21 mm breit (ueber alle 17)
    REQUIRE(plan.ribs.size() == 17);
    for (std::size_t k = 0; k < plan.ribs.size(); ++k)
    {
        const kp::Rib& r = plan.ribs[k];
        const double t = static_cast<double>(k) / (plan.ribs.size() - 1);
        CAPTURE(r.name);
        CHECK(r.material == "sitka");
        for (const double h : r.height) CHECK(h == doctest::Approx(0.027 - 0.010 * t).epsilon(1e-4));
        for (const double b : r.width) CHECK(b == doctest::Approx(0.025 - 0.004 * t).epsilon(1e-4));
    }

    // Hoerorte an denselben Stellen; z = halbe Platte + Diskant-Steg + 12 cm (beide Tasten im Diskant)
    REQUIRE(plan.listeningPoints.size() == 2);
    for (std::size_t i = 0; i < 2; ++i)
    {
        CHECK(plan.listeningPoints[i].place == steinway.listeningPoints[i].place);
        CHECK(plan.listeningPoints[i].height == doctest::Approx(0.004 + 0.020 + 0.12));
    }
    MESSAGE("mass ", kp::mass(plan), " kg (plate ", kp::plateMass(plan), " kg)");
}

TEST_CASE("Loop body 31c-8 MAESSTRO variants")
{
    // VA1 a: die drei veraenderten Fluegel aus MAESSTRO §3.2, je „similar to the reference piano RP except …“,
    // Testdaten aus `make_steinway_d.py --maesstro` — MP1 Platte 16 mm, MP2 jede zweite Rippe (Abb. 4 b), MP3 ohne Rippen
    const QString folder = QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/");
    kp::BuildPlan rp;
    REQUIRE_MESSAGE(loadBuildPlan(folder + QStringLiteral("maesstro_rp") + QLatin1String(kBuildPlanExtension), rp),
                    "start the test exe from the project root");
    kp::BuildPlan mp[3];
    for (int i = 0; i < 3; ++i)
    {
        REQUIRE(loadBuildPlan(folder + QStringLiteral("maesstro_mp%1").arg(i + 1) + QLatin1String(kBuildPlanExtension), mp[i]));
        CAPTURE(i + 1);
        const std::vector<std::string> findings = kp::check(mp[i]);
        for (const std::string& b : findings) MESSAGE(b);
        CHECK(findings.empty());
        // was keine Variante aendert
        CHECK(mp[i].materials == rp.materials);
        CHECK(mp[i].plate.outline == rp.plate.outline);
        CHECK(mp[i].plate.material == rp.plate.material);
        CHECK(mp[i].plate.grainAngleDegrees == rp.plate.grainAngleDegrees);
        CHECK(mp[i].bridgePoints == rp.bridgePoints);
        REQUIRE(mp[i].bridges.size() == rp.bridges.size());
        for (std::size_t k = 0; k < rp.bridges.size(); ++k)
        {
            CHECK(mp[i].bridges[k].line == rp.bridges[k].line);
            CHECK(mp[i].bridges[k].height == rp.bridges[k].height);
        }
        REQUIRE(mp[i].listeningPoints.size() == rp.listeningPoints.size());
        for (std::size_t k = 0; k < rp.listeningPoints.size(); ++k) CHECK(mp[i].listeningPoints[k].place == rp.listeningPoints[k].place);
    }

    // MP1: „the thickness of the soundboard is twice the one of RP, namely 16 mm“; die Hoerorte 4 mm hoeher
    CHECK(mp[0].plate.thickness == doctest::Approx(0.016));
    CHECK(mp[0].ribs.size() == rp.ribs.size());
    for (std::size_t k = 0; k < rp.listeningPoints.size(); ++k)
        CHECK(mp[0].listeningPoints[k].height == doctest::Approx(rp.listeningPoints[k].height + 0.004));

    // MP2: „inter-rib spacing twice as RP“ — Rippe 1, 3, …, 17 von RP mit ihren eigenen Massen
    CHECK(mp[1].plate.thickness == doctest::Approx(rp.plate.thickness));
    REQUIRE(mp[1].ribs.size() == 9);
    for (std::size_t k = 0; k < mp[1].ribs.size(); ++k)
    {
        const kp::Rib& r = mp[1].ribs[k];
        const kp::Rib& out = rp.ribs[2 * k];
        CHECK(r.name == out.name);
        CHECK(r.line == out.line);
        CHECK(r.height == out.height);
        CHECK(r.width == out.width);
    }

    // MP3: „all ribs have been removed and the bridges are the only superstructures“
    CHECK(mp[2].plate.thickness == doctest::Approx(rp.plate.thickness));
    CHECK(mp[2].ribs.empty());
    for (int i : {1, 2})
        for (std::size_t k = 0; k < rp.listeningPoints.size(); ++k) CHECK(mp[i].listeningPoints[k].height == rp.listeningPoints[k].height);

    // die Masse ordnet sich wie die Steifigkeit: MP3 < MP2 < RP < MP1
    MESSAGE("mass RP ", kp::mass(rp), " kg, MP1 ", kp::mass(mp[0]), " kg, MP2 ", kp::mass(mp[1]), " kg, MP3 ",
            kp::mass(mp[2]), " kg");
    CHECK(kp::mass(mp[2]) < kp::mass(mp[1]));
    CHECK(kp::mass(mp[1]) < kp::mass(rp));
    CHECK(kp::mass(rp) < kp::mass(mp[0]));
}

TEST_CASE("Loop body 31c-8 Glass soundboards")
{
    // GB1 a, GL1 a: der Steinway D mit einer Platte aus Kalk-Natron-Floatglas, einmal mit der Dicke des
    // Holzbodens, einmal mit dem Verlauf mal 380/2500 (gleiche Masse der Platte); Rippen und Steg bleiben
    const QString folder = QStringLiteral("asset/loop/instrument_bodies/");
    kp::BuildPlan steinway;
    REQUIRE_MESSAGE(loadBuildPlan(folder + QStringLiteral("steinway_d") + QLatin1String(kBuildPlanExtension), steinway),
                    "start the test exe from the project root");
    const char* names[2] = {"steinway_d_glass", "steinway_d_glass_same_mass"};
    const double factor[2] = {1.0, 380.0 / 2500.0};
    for (int i = 0; i < 2; ++i)
    {
        const std::string name = names[i];
        CAPTURE(name);
        kp::BuildPlan glass;
        REQUIRE(loadBuildPlan(folder + QLatin1String(names[i]) + QLatin1String(kBuildPlanExtension), glass));
        const std::vector<std::string> findings = kp::check(glass);
        for (const std::string& b : findings) MESSAGE(b);
        CHECK(findings.empty());

        // GL1 a: isotrop, ρ 2500, E 70 GPa, ν 0,2, η 1·10⁻³ fest
        const kp::Material* g = kp::findMaterial(glass, "glass");
        REQUIRE(g);
        CHECK(g->art == kp::MaterialArt::Isotropic);
        CHECK(g->density == doctest::Approx(2500.0));
        CHECK(g->ex == doctest::Approx(70.0e9));
        CHECK(g->nuxy == doctest::Approx(0.2));
        CHECK(g->lossFactor == doctest::Approx(1.0e-3));
        CHECK(*g == kp::completed(*g));  // jedes Feld geschrieben, G = E / (2 (1 + ν))
        CHECK(glass.plate.material == "glass");

        // Rippen, Steg, Holz, Umriss und Stegpunkte wie im Steinway
        CHECK(glass.ribs == steinway.ribs);
        CHECK(glass.bridges == steinway.bridges);
        CHECK(glass.bridgePoints == steinway.bridgePoints);
        CHECK(glass.plate.outline == steinway.plate.outline);
        for (const kp::Material& m : steinway.materials)
        {
            const kp::Material* same = kp::findMaterial(glass, m.name);
            REQUIRE(same);
            CHECK(*same == m);
        }

        // die Dicke an jeder Stelle mal dem Faktor; die Platte wiegt bei gleicher Masse so viel wie Holz
        for (const kp::Point2 p : {kp::Point2{0.5, 1.0}, kp::Point2{0.3, 1.6}, kp::Point2{1.0, 0.3}})
            CHECK(glass.plate.thicknessAt(p) == doctest::Approx(steinway.plate.thicknessAt(p) * factor[i]).epsilon(1e-4));
        MESSAGE("plate ", kp::plateMass(glass), " kg (wood ", kp::plateMass(steinway), " kg), mass ",
                kp::mass(glass), " kg");
        if (i == 1) CHECK(kp::plateMass(glass) == doctest::Approx(kp::plateMass(steinway)).epsilon(1e-3));
        else CHECK(kp::plateMass(glass) == doctest::Approx(kp::plateMass(steinway) * 2500.0 / 380.0).epsilon(1e-3));

        // Hoerorte an derselben Stelle, z = halbe Platte + Steg + 12 cm (das Skript nimmt die naechste Zelle: 1 mm Spiel)
        REQUIRE(glass.listeningPoints.size() == steinway.listeningPoints.size());
        for (std::size_t k = 0; k < glass.listeningPoints.size(); ++k)
        {
            const kp::ListeningPoint& h = glass.listeningPoints[k];
            CHECK(h.place == steinway.listeningPoints[k].place);
            const double target = glass.plate.thicknessAt(h.place) / 2.0 + kp::onRib(glass.bridges[0], h.place).height + 0.12;
            CHECK_MESSAGE(std::abs(h.height - target) < 0.001, "z ", h.height, " m, expected ", target, " m");
        }
    }
}

TEST_CASE("Loop body 31c-1 Icons")
{
    // dateiArtIcon(<endung>) laedt `lumiviz_<endung>.ico` aus dem Ordner der Format-Icons
    for (const char* extension : {kBuildPlanExtension, kBodyExtension})
    {
        const QString file = QStringLiteral("asset/img/logo/icons/lumiviz_") + QLatin1String(extension).mid(1) + QStringLiteral(".ico");
        CHECK_MESSAGE(QFileInfo::exists(file), file.toStdString(), " (start the test exe from the project root)");
    }
}
