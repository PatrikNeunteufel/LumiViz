/**
 * @file test_InstrumentMeasureSetzen.cpp
 * @note Uebernommen aus IC `rechnung/setzen/test_setzen.cpp` (bb7e6d6, IC Session 5; Instrumente_IC_Konzept.md 34e-4,
 *       Journal J24): die Faelle wortgleich, mit denselben Grenzen; geaendert nur Namensraum, der Name der Faelle
 *       (Vorsatz „InstrumentMeasure 34e“) und der Pfad zu `werte/hoerschwellen.txt` (vom Arbeitsordner aus — die
 *       Test-Exe aus dem Projekt-Root starten).
 * @brief Das Setz-Werkzeug an synthetischen Aufgaben (AUFTRAG_BAU §6): ein Modell erzeugt Ziele aus bekannten Werten,
 *        die Suche findet sie wieder — mit einem wirkungslosen (L9), einem verrauschten (L11) und einem welligen
 *        Parameter (L12); Gruppen unabhaengig (L8); Protokoll und Wiederaufnahme (L7); hoerbar getroffen nach HW2 a
 *        (L13, IC-A2); der Schnitt (L14); zwei Traeger derselben Wahrnehmung nicht allein gestaffelt, Glaette des Ziels
 *        (L16); mehrere Startpunkte, der beste je Gruppe, eindeutig, Glaette nach ZF8 a (2) und die Probe HW3 a (IC-A3)
 */
#include <doctest.h>

#include "InstrumentMeasure/Fitting.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>

using namespace lumi;
using namespace lumi::measure::fitting;

namespace
{

// die synthetische „Note“: f0, T60, Pegel, Inharmonizitaet B, Verstimmung δ (wellig), ein Parameter ohne Wirkung und
// einer, dessen Wirkung verrauscht ist
std::vector<double> model(std::size_t, const std::vector<double>& w)
{
    const double f0 = w[0], t60 = w[1], level = w[2], b = w[3], d = w[4], noise = w[6];
    // ein deterministisches Rauschen aus dem Wert (Hash) — die Spalte wird mit h und h/2 verschieden
    std::uint64_t h = static_cast<std::uint64_t>(noise * 1e12) * 0x9E3779B97F4A7C15ull;
    h ^= h >> 29;
    const double r = static_cast<double>(h % 1000003) / 1000003.0 - 0.5;
    return {f0, std::log(t60), level, 2.0 * std::sqrt((1.0 + 4.0 * b) / (1.0 + b)),
            // wellig in δ: eine Schwebung als Anteil mit Nebenminima (wie L12: 2–4 Minima)
            std::cos(2.0 * 3.141592653589793 * 1.5 * d) * std::exp(-0.3 * d) + 0.4 * d,
            noise + 1e-3 * r};
}

Group task(const std::string& name, double f0, double t60, double level, double b, double d, bool markedRippled)
{
    Group g;
    g.name = name;
    g.parameter = {{"f0", 0.0, 50.0, 2000.0, Scale::Log},  {"t60", 0.0, 0.1, 10.0, Scale::Log}, {"pegel", 0.0, -40.0, 0.0, Scale::Linear},
                   {"B", 0.0, 1e-6, 1e-2, Scale::Log},     {"delta", 0.0, 0.0, 2.0, Scale::Linear, markedRippled},
                   {"ohne", 0.5, 0.0, 1.0, Scale::Linear}, {"rausch", 0.5, 0.0, 1.0, Scale::Linear}};
    const std::vector<double> trueValues = {f0, t60, level, b, d, 0.5, 0.37};
    const std::vector<double> m = model(0, trueValues);
    const char* names[] = {"f0", "lnT60", "pegel", "f2/f1", "schwebung", "rausch"};
    const double tol[] = {0.5, 0.01, 0.1, 1e-5, 0.002, 1e-3};
    for (std::size_t i = 0; i < m.size(); ++i) g.targets.push_back({names[i], m[i], tol[i]});
    // der Start daneben
    g.parameter[0].value = f0 * 1.3;
    g.parameter[1].value = t60 * 0.5;
    g.parameter[2].value = level + 8.0;
    g.parameter[3].value = b * 4.0;
    g.parameter[4].value = 0.05;  // weit weg vom wahren δ, hinter einem Nebenminimum
    g.parameter[6].value = 0.5;
    return g;
}

}  // namespace

TEST_CASE("InstrumentMeasure 34e Fitting: finds the values again; without effect (L9) fixed and reported; noisy (L11) reported; wavy (L12) one-dimensional")
{
    std::vector<Group> g = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true), task("C2", 65.4, 6.0, -6.0, 5e-5, 0.9, true)};
    Settings e;
    const Report b = set(g, model, e);
    std::printf("%s", b.text().c_str());
    const double trueValues[2][5] = {{440.0, 2.0, -12.0, 2e-4, 1.3}, {65.4, 6.0, -6.0, 5e-5, 0.9}};
    for (std::size_t k = 0; k < 2; ++k)
    {
        CAPTURE(k);
        const GroupReport& r = b.groups[k];
        for (std::size_t j = 0; j < 5; ++j) CHECK(r.values[j] == doctest::Approx(trueValues[k][j]).epsilon(0.01));
        REQUIRE(r.ineffective.size() == 1);
        CHECK(r.ineffective.front() == "ohne");
        CHECK(r.values[5] == 0.5);  // nicht bewegt
        CHECK(std::find(r.noisy.begin(), r.noisy.end(), "rausch") != r.noisy.end());
        CHECK(r.hitCount >= 5);
        CHECK(r.rest < r.residualStart);
        CHECK(r.audiblyHit == r.hitCount);  // ohne Hoerschwellen zaehlt nach HW2 a nur τ
    }
}

TEST_CASE("InstrumentMeasure 34e Fitting: without L12 the wavy quantity gets stuck in the side minimum")
{
    std::vector<Group> with = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true)};
    std::vector<Group> without = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, false)};
    const Report bm = set(with, model);
    const Report bo = set(without, model);
    std::printf("δ with L12 %.4f (residual %.3g), without %.4f (residual %.3g); true 1.3\n", bm.groups[0].values[4], bm.groups[0].rest, bo.groups[0].values[4],
                bo.groups[0].rest);
    CHECK(bm.groups[0].values[4] == doctest::Approx(1.3).epsilon(0.01));
    CHECK(std::abs(bo.groups[0].values[4] - 1.3) > 0.03);
    CHECK(bo.groups[0].rest > 2.0 * bm.groups[0].rest);  // der Rest enthaelt das Rauschen der Spalte „rausch“
}

TEST_CASE("InstrumentMeasure 34e Fitting: groups are independent (L8) — alone the same as together")
{
    std::vector<Group> alone = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true)};
    std::vector<Group> together = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true), task("C2", 65.4, 6.0, -6.0, 5e-5, 0.9, true)};
    const Report a = set(alone, model);
    const Report z = set(together, model);
    CHECK(a.groups[0].values == z.groups[0].values);
    CHECK(a.groups[0].iterations == z.groups[0].iterations);
}

TEST_CASE("InstrumentMeasure 34e Fitting: one file per iteration and the resume continues and ends the same (L7)")
{
    const std::string folder = (std::filesystem::temp_directory_path() / "lumiviz_34e_setzen_test").string();
    std::filesystem::remove_all(folder);
    std::vector<Group> whole = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true)};
    const Report b0 = set(whole, model);
    std::vector<Group> part = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true)};
    Settings e;
    e.logFolder = folder;
    e.maxIterations = 2;
    set(part, model, e);
    CHECK(std::filesystem::exists(std::filesystem::path(folder) / "iteration_002.tsv"));
    std::vector<Group> advance = {task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true)};
    e.maxIterations = 40;
    const Report b1 = set(advance, model, e);
    CHECK(b1.firstIteration == 2);
    for (std::size_t j = 0; j < 5; ++j) CHECK(b1.groups[0].values[j] == doctest::Approx(b0.groups[0].values[j]).epsilon(1e-6));
    std::filesystem::remove_all(folder);
}

TEST_CASE("InstrumentMeasure 34e Fitting: the cut per parameter (L14)")
{
    const Group g = task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true);
    const auto s = cut(g, 0, 0, model, 15);
    REQUIRE(s.size() == 15);
    CHECK(s.front().first == doctest::Approx(50.0));
    CHECK(s.back().first == doctest::Approx(2000.0));
    CHECK(s[7].second[0] == doctest::Approx(s[7].first));
}

TEST_CASE("InstrumentMeasure 34e Fitting: two carriers of the same perception are not staggered alone (L16); the smoothness of the target")
{
    // die Schwebung aus zwei Mechanismen: δ (Index 4) und „ohne“ (Index 5, hier als zweiter Traeger markiert)
    Group g = task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true);
    g.parameter[4].carries = "schwebung";
    g.parameter[5].carries = "schwebung";
    std::vector<Group> gg = {g};
    const Report b = set(gg, model);
    // „ohne“ ist wirkungslos (L9) und damit fest: δ teilt mit keinem freien Parameter und wird gestaffelt
    CHECK(b.groups[0].notStaggered.empty());
    CHECK(b.groups[0].values[4] == doctest::Approx(1.3).epsilon(0.01));
    // mit einem freien zweiten Traeger (t60, nur zur Probe markiert) bleibt δ ungestaffelt
    Group h = task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true);
    h.parameter[4].carries = "schwebung";
    h.parameter[1].carries = "schwebung";
    std::vector<Group> hh = {h};
    const Report c = set(hh, model);
    REQUIRE(c.groups[0].notStaggered.size() == 1);
    CHECK(c.groups[0].notStaggered.front() == "delta");
    CHECK(c.text().find("nicht gestaffelt (L16): delta") != std::string::npos);
    CHECK(c.text().rfind("Vorschlag (L18)", 0) == 0);
    // die Glaette des Ziels: „schwebung“ (Index 4) ist in δ wellig, in f0 glatt
    const Group w = task("A4", 440.0, 2.0, -12.0, 2e-4, 1.3, true);
    CHECK(waviness(w, 0, 4, model)[4] >= 2);
    CHECK(waviness(w, 0, 0, model)[0] <= 1);
}

namespace
{

// IC-A3: eine Gruppe mit einem Parameter x ∈ [0, 4]. „einfach“: zwei lineare Groessen, Σ r² eine Parabel (mit x² stiege
// sie zum Rand wie x⁴, und der letzte Schritt laege ueber dem Dreifachen des mittleren — nach ZF8 a (2) nicht glatt).
// „zweifach“: (x − 1)(x − 3) eng, dazu x weit — zwei Becken, das bei 1 ist das tiefere.
std::vector<double> simple(std::size_t, const std::vector<double>& w)
{
    return {w[0], 0.5 * w[0] + 1.0};
}

std::vector<double> twofold(std::size_t, const std::vector<double>& w)
{
    return {(w[0] - 1.0) * (w[0] - 3.0), w[0]};
}

Group one(const std::string& name, const Model& m, double trueValues, std::vector<double> tol, double start)
{
    Group g;
    g.name = name;
    g.parameter = {{"x", start, 0.0, 4.0, Scale::Linear}};
    const std::vector<double> z = m(0, {trueValues});
    g.targets = {{"a", z[0], tol[0]}, {"b", z[1], tol[1]}};
    return g;
}

}  // namespace

TEST_CASE("InstrumentMeasure 34e Fitting: several starting points and the best one per group (A5); unique by HW2 a")
{
    const measure::HearingThresholds empty;
    // ein Becken: beide Starts enden am selben Ort, alles eindeutig
    {
        const std::vector<Group> g = {one("ein", simple, 1.7, {0.01, 0.01}, 0.5)};
        const MultiStart m = fitMultiStart(g, {{{0.5}}, {{3.5}}}, simple);
        REQUIRE(m.runs.size() == 2);
        CHECK(m.runs[0].groups[0].values[0] == doctest::Approx(1.7).epsilon(1e-3));
        CHECK(m.runs[1].groups[0].values[0] == doctest::Approx(1.7).epsilon(1e-3));
        CHECK(unique(m, 0, empty) == std::vector<bool>{true, true});
    }
    // zwei Becken: Start 1 endet bei 3 — der beste ist Start 0, „b“ (= x) ist ueber die Starts nicht eindeutig
    {
        const std::vector<Group> g = {one("zwei", twofold, 1.0, {0.01, 0.5}, 0.2)};
        const MultiStart m = fitMultiStart(g, {{{0.2}}, {{3.8}}}, twofold);
        std::printf("two basins: start 0 at %.4f (residual %.3g), start 1 at %.4f (residual %.3g)\n", m.runs[0].groups[0].values[0],
                    m.runs[0].groups[0].rest, m.runs[1].groups[0].values[0], m.runs[1].groups[0].rest);
        CHECK(m.runs[0].groups[0].values[0] == doctest::Approx(1.0).epsilon(1e-2));
        CHECK(m.runs[1].groups[0].values[0] > 2.5);
        CHECK(m.origin == std::vector<std::size_t>{0});
        CHECK(m.best[0].parameter[0].value == doctest::Approx(1.0).epsilon(1e-2));
        CHECK(m.bestReport.groups[0].rest == m.runs[0].groups[0].rest);
        CHECK_FALSE(unique(m, 0, empty)[1]);
    }
}

TEST_CASE("InstrumentMeasure 34e Fitting: smoothness by ZF8 a (2) — one basin is smooth and two basins are not")
{
    const Group a = one("ein", simple, 1.7, {0.01, 0.01}, 1.7);
    const Smoothness ga = smoothness(a, 0, 0, simple);
    CHECK(ga.minima == 1);
    CHECK(ga.smooth());
    const Group b = one("zwei", twofold, 1.0, {0.01, 0.5}, 1.0);
    const Smoothness gb = smoothness(b, 0, 0, twofold);
    CHECK(gb.minima == 2);
    CHECK_FALSE(gb.smooth());
}

TEST_CASE("InstrumentMeasure 34e Fitting: the probe by HW3 a — passes with one basin; fails at (2) with two; unreachable does not count")
{
    const measure::HearingThresholds empty;
    {
        const std::vector<Group> g = {one("ein", simple, 1.7, {0.01, 0.01}, 0.5)};
        const MultiStart m = fitMultiStart(g, {{{0.5}}, {{3.5}}}, simple);
        const Probe p = probe(g, m, simple, empty);
        std::printf("%s", p.text().c_str());
        CHECK(p.smooth == 1);
        CHECK(p.unique == 2);
        CHECK(p.measurable == 2);
        CHECK(p.audibleDefault == 0);
        CHECK(p.audibleBest == 2);
        CHECK(p.passed());
    }
    {
        const std::vector<Group> g = {one("zwei", twofold, 1.0, {0.01, 0.5}, 0.2)};
        const MultiStart m = fitMultiStart(g, {{{0.2}}, {{3.8}}}, twofold);
        const Probe p = probe(g, m, twofold, empty);
        CHECK_FALSE(p.smoothnessHolds());
        CHECK(p.notSmooth == std::vector<std::string>{"zwei"});
        CHECK_FALSE(p.passed());
    }
    {
        // das Ziel liegt jenseits der belegten Grenze 4: die Gruppe endet am Rand und zaehlt bei (3) nicht
        std::vector<Group> g = {one("rand", simple, 4.5, {0.01, 0.01}, 1.0)};
        g[0].parameter[0].limitSourced = true;
        const MultiStart m = fitMultiStart(g, {{{1.0}}, {{2.0}}}, simple);
        const Probe p = probe(g, m, simple, empty);
        CHECK(p.notReachable == std::vector<std::string>{"rand"});
        CHECK(p.measurable == 0);
        CHECK_FALSE(p.uniqueEnough());
    }
}

TEST_CASE("InstrumentMeasure 34e Fitting: audibly hit with the table (HW1 a; HW2 a) — 1.3 times as long is not within τ but below 1.4309")
{
    const measure::LoadedHearingThresholds t = measure::readHearingThresholds("projects/apps/LumiViz/tests/common/TestSupport/werte/hoerschwellen.txt");
    REQUIRE(t.values.has_value());
    const Model longLength = [](std::size_t, const std::vector<double>& w) { return std::vector<double>{w[0]}; };
    std::vector<Group> g(1);
    g[0].name = "t";
    g[0].parameter = {{"t60", 2.6, 0.1, 10.0, Scale::Log}};
    g[0].parameter[0].fixed = true;
    g[0].targets = {{"t60_spaet_1", 2.0, measure::kLowerLimitFactor, measure::Scale::Factor}};
    Settings e;
    const Report without = set(g, longLength, e);
    CHECK(without.groups[0].hitCount == 0);
    CHECK(without.groups[0].audiblyHit == 0);
    CHECK(without.groups[0].quantities[0].residual == doctest::Approx(std::log(1.3) / measure::kLowerLimitFactor));
    e.hearingThresholds = &*t.values;
    const Report with = set(g, longLength, e);
    CHECK(with.groups[0].hitCount == 0);
    CHECK(with.groups[0].audiblyHit == 1);
    CHECK(asKeys(with).front().quantities.size() == 1);
}
