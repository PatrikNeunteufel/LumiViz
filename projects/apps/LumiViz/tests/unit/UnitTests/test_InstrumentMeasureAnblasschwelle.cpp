/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureAnblasschwelle.cpp
 * @brief  InstrumentMeasure, Stufe 34m-4: Pruefstand Anblasschwelle am Kern `lipReed` (Klasse 7)
 *         (docs/audio/Instrumente_IC_Konzept.md 34m-4)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Die Analyse (`InstrumentMeasure/Anblasschwelle`) trifft die Probe S246
 *   (`docs/modellierung/lippe-rohr/proben/2026-12-06_S246_schwelle_linear.txt`): Spitzen, Schwelle, Ton ueber der Spitze,
 *   an Posaune, Trompete und Alphorn der Vorlage mit Lippe V und an der Posaune mit Lippe M.
 * - Der Kern im Zeitbereich gegen die Analyse an Posaune (1. Lage) und Trompete (offen), Spitzen 2–8, mit der Lippe der
 *   Vorlage an der Lippenfrequenz der kleinsten Schwelle: Schwelle im Faktor 1,5, Ton ±10 Cent (fertig wenn von 34m-4) —
 *   wie gebaut (Trompete Spitze 8 als bekannte Abweichung, AS1 a) und ohne Schmettern.
 * - Messfall `LUMIVIZ_34M4_SPUR=<ordner>`: der Druck im Kessel am Alphorn als CSV (Spitzen 2–9, 1,5 und 3 x A, Filter mit
 *   2048 und 8192 Takten) fuer Bilder.
 * - Messfall `LUMIVIZ_34M4_MESSUNG=<datei.md>`: je Instrument und Spitze die Schwelle an derselben Lippe nach der Analyse
 *   an der genauen Impedanz (A), an der Impedanz der Schleife ohne und mit dem Takt der Kopplung (B0, B), im Kern (C) und
 *   nach dem Mass des Stimmers (D) — die Zerlegung der offenen Frage am Alphorn (Spitzen 6–9) in Filter, Kopplung und
 *   Schwellenmass (rund 1 min).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Anblasschwelle.hpp"
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::blech;
using namespace lumi::messung;

namespace
{

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

/// Eine Zeile der Probe S246: Spitze Hz, Schwelle Pa (0 = keine), Ton ueber der Spitze in Cent.
struct ProbeZeile
{
    double spitzeHz, druckPa, cent;
};

void pruefeGegenProbe(const BlechSpiel& s, const LippeLinear& l, const std::vector<ProbeZeile>& probe, const char* name)
{
    const AdmittanzRaster r = rasterDerBohrung(s, 0.0);
    const std::vector<SchwelleDerSpitze> je = schwelleJeSpitze(r, l);
    REQUIRE(je.size() >= probe.size());
    const std::string fall = name;
    for (std::size_t n = 0; n < probe.size(); ++n)
    {
        CAPTURE(fall);
        CAPTURE(n + 1);
        const SchwelleDerSpitze& j = je[n];
        CHECK(std::abs(j.spitze.hz - probe[n].spitzeHz) <= 0.06);
        if (probe[n].druckPa == 0.0)
        {
            CHECK(j.schwelle.druckPa == 0.0);
            continue;
        }
        // die Probe druckt ganze Pascal und ganze Cent; das Raster der Probe summierte die Schritte auf
        CHECK(std::abs(j.schwelle.druckPa - probe[n].druckPa) <= 1.0 + 0.005 * probe[n].druckPa);
        CHECK(std::abs(cent(j.schwelle.hz, j.spitze.hz) - probe[n].cent) <= 1.0);
    }
}

/// Die Instrumente des Pruefstands: Spiel, Zusatzlaenge, Name, Spitzen.
struct Fall
{
    BlechSpiel spiel;
    const char* name;
    std::size_t spitzen;
};

std::vector<Fall> faelle()
{
    return {{baueVorgabePosaune(), "Posaune 1. Lage", 10}, {baueVorgabeTrompete(), "Trompete offen", 9},
            {baueVorgabeAlphorn(), "Alphorn der Vorlage", 16}};
}

/// Der Kern gegen die Analyse an einer Spitze: an der Lippenfrequenz der kleinsten Schwelle.
struct Vergleich
{
    SchwelleDerSpitze a;
    KernSchwelle kern;
};

std::vector<Vergleich> kernGegenAnalyse(const BlechSpiel& s, std::size_t von, std::size_t bis)
{
    const std::vector<SchwelleDerSpitze> je = schwelleJeSpitze(rasterDerBohrung(s, 0.0), lippeAus(s));
    std::vector<Vergleich> v(std::min(bis, je.size()) - von);
    parallelJe(v.size(), [&](std::size_t i) {
        v[i].a = je[von + i];
        const double p = v[i].a.schwelle.druckPa;
        if (p > 0.0) v[i].kern = kernSchwelle(s, v[i].a.schwelle.lippeHz, 0.0, p / 8.0, std::min(8.0 * p, 1e5));
    });
    return v;
}

}  // namespace

TEST_CASE("InstrumentMeasure 34m-4 Anblasschwelle: die Analyse trifft die Probe S246")
{
    const LippeLinear v = lippeAus(baueVorgabePosaune());
    pruefeGegenProbe(baueVorgabePosaune(), v,
                     {{38.1, 16, 804}, {113.3, 72, 214}, {179.0, 177, 96}, {238.4, 334, 66}, {304.9, 615, 48}, {373.4, 1176, 34},
                      {434.1, 2253, 25}, {493.8, 3401, 23}, {562.2, 6001, 20}, {628.9, 13262, 18}, {690.4, 23555, 16},
                      {755.4, 40641, 16}},
                     "Posaune V");
    pruefeGegenProbe(baueVorgabeTrompete(), lippeAus(baueVorgabeTrompete()),
                     {{80.5, 69, 792}, {236.5, 300, 195}, {346.6, 639, 78}, {459.3, 1153, 71}, {607.9, 2521, 44}, {738.6, 5824, 27},
                      {859.3, 10294, 23}, {1002.3, 22997, 19}, {1139.2, 68417, 16}, {1265.3, 0, 0}},
                     "Trompete V");
    pruefeGegenProbe(baueVorgabeAlphorn(), lippeAus(baueVorgabeAlphorn()),
                     {{50.1, 22, 54}, {102.5, 98, 44}, {163.8, 338, 34}, {217.0, 1240, 35}, {266.0, 1627, 39}, {315.4, 1077, 45},
                      {366.5, 1470, 44}, {418.0, 1809, 45}, {470.4, 2320, 45}, {521.7, 2744, 45}, {571.2, 2815, 45},
                      {622.4, 2806, 44}, {675.6, 3185, 39}, {729.0, 3730, 35}, {781.5, 4078, 32}, {834.8, 4648, 28}},
                     "Alphorn V");
    // Lippe M (Matteoli u. a. 2021 Tab. 1): 1/µ 0,11 m²/kg, Q 7, w 12 mm, H = 0,074 m·Hz / f_L
    LippeLinear m;
    m.masseJeFlaeche = 1.0 / 0.11;
    m.guete = 7.0;
    m.breiteM = 0.012;
    m.spaltMalHz = 7.4e-2;
    pruefeGegenProbe(baueVorgabePosaune(), m,
                     {{38.1, 343, 881}, {113.3, 725, 194}, {179.0, 1346, 74}, {238.4, 2291, 45}, {304.9, 4218, 31}, {373.4, 9354, 23}},
                     "Posaune M");
}

TEST_CASE("InstrumentMeasure 34m-4 Anblasschwelle: der Kern gegen die Analyse an Posaune und Trompete, Spitzen 2-8")
{
    // Der Kern wie gebaut und derselbe ohne Schmettern (beta 0). Bekannte Abweichung (AS1 a, S248): die Trompete an
    // Spitze 8 trifft mit Schmettern den Ton nur auf +11,3 Cent (ohne: −4 Cent) — das Schmettern verschiebt den Ton schon
    // an der Schwelle, wo die Schwingung verschwindend klein ist (Vermutung: ueber den Gleichanteil der Welle im
    // Zylinder; gemessen und behoben in 34m-6 (7)). Rot, wenn die Abweichung waechst oder verschwindet.
    for (const Fall& f : faelle())
    {
        if (f.spiel.name == "Alphorn") continue;
        BlechSpiel linear = f.spiel;
        linear.beta = 0.0;
        const std::string name = f.name;
        for (const bool mitSchmettern : {true, false})
        {
            const std::vector<Vergleich> je = kernGegenAnalyse(mitSchmettern ? f.spiel : linear, 1, 8);
            for (std::size_t i = 0; i < je.size(); ++i)
            {
                const Vergleich& v = je[i];
                const std::size_t spitze = i + 2;
                CAPTURE(name);
                CAPTURE(mitSchmettern);
                CAPTURE(spitze);
                CAPTURE(v.a.schwelle.druckPa);
                CAPTURE(v.kern.druckPa);
                CAPTURE(v.a.schwelle.hz);
                CAPTURE(v.kern.hz);
                REQUIRE(v.a.schwelle.druckPa > 0.0);
                REQUIRE(v.kern.druckPa > 0.0);
                CHECK_FALSE(v.kern.unterVon);
                const double faktor = v.kern.druckPa / v.a.schwelle.druckPa;
                CHECK(faktor <= 1.5);
                CHECK(faktor >= 1.0 / 1.5);
                const double c = cent(v.kern.hz, v.a.schwelle.hz);
                if (mitSchmettern && f.spiel.name == "Trompete" && spitze == 8)
                {
                    CHECK(c > 10.0);
                    CHECK(c <= 12.5);
                }
                else
                    CHECK(std::abs(c) <= 10.0);
            }
        }
    }
}

TEST_CASE("InstrumentMeasure 34m-4 Anblasschwelle: Messfall Zerlegung A, B0, B, C, D (LUMIVIZ_34M4_MESSUNG)")
{
    const char* datei = std::getenv("LUMIVIZ_34M4_MESSUNG");
    if (datei == nullptr || *datei == '\0')
    {
        MESSAGE("LUMIVIZ_34M4_MESSUNG nicht gesetzt - Messfall uebersprungen");
        return;
    }
    std::ostringstream md;
    md << "# 34m-4 Pruefstand Anblasschwelle: Zerlegung je Spitze\n\n"
       << "Je Spitze an derselben Lippe (der Vorlage, f_L der kleinsten Schwelle nach A): **A** Analyse an der genauen "
          "Eingangsimpedanz mit Kessel; **B0** Analyse an der Impedanz der Schleife des Kerns ohne den Takt der Kopplung; "
          "**B** dasselbe mit dem Takt (was die Lippe im Kern sieht); **C** der Kern im Zeitbereich (Wachstum); **D** der Kern "
          "nach dem Mass des Stimmers (Schwankung >= 0,3 nach 0,4 s). Ton in Cent ueber der Spitze. Dazu der Kern bei 2 x A: "
          "Wachstum sigma (1/s), Spitze-Spitze ueber P, Ton, Mittel des Kessels.\n";
    for (const Fall& f : faelle())
    {
        const BlechSpiel& s = f.spiel;
        const AdmittanzRaster ra = rasterDerBohrung(s, 0.0);
        const std::vector<SchwelleDerSpitze> je = schwelleJeSpitze(ra, lippeAus(s));
        const SchleifenImpedanz zs = schleifenImpedanz(s, 0.0);
        const AdmittanzRaster rb0 = rasterAus([&](double hz) { return zs.bei(hz, true); }, 15.0, 1400.0, 0.1, zs.gleichZ);
        const AdmittanzRaster rb = rasterAus([&](double hz) { return zs.bei(hz, false); }, 15.0, 1400.0, 0.1, zs.gleichZ);
        const std::size_t n = std::min(f.spitzen, je.size());
        struct Zeile
        {
            Schwelle b0, b;
            KernSchwelle c, d;
            KernLauf doppelt;
            double zb = 0.0, zbCent = 0.0;
        };
        std::vector<Zeile> z(n);
        parallelJe(n, [&](std::size_t i) {
            const Schwelle& a = je[i].schwelle;
            // die Spitze der Schleife bei dieser Spitze (groesstes |Z| im Halbtonfenster)
            double best = 0.0, bestHz = je[i].spitze.hz;
            for (double hz = je[i].spitze.hz * 0.97; hz <= je[i].spitze.hz * 1.03; hz += 0.05)
                if (std::abs(zs.bei(hz)) > best)
                {
                    best = std::abs(zs.bei(hz));
                    bestHz = hz;
                }
            z[i].zb = best;
            z[i].zbCent = cent(bestHz, je[i].spitze.hz);
            if (a.druckPa <= 0.0) return;
            z[i].b0 = schwelleBei(rb0, lippeAus(s), a.lippeHz);
            z[i].b = schwelleBei(rb, lippeAus(s), a.lippeHz);
            const double lo = a.druckPa / 8.0, hi = std::min(8.0 * a.druckPa, 1e5);
            z[i].c = kernSchwelle(s, a.lippeHz, 0.0, lo, hi);
            z[i].d = stimmerSchwelle(s, a.lippeHz, 0.0, lo, hi);
            z[i].doppelt = kernLauf(s, a.lippeHz, 0.0, 2.0 * a.druckPa);
        });
        char buf[512];
        md << "\n## " << f.name << "\n\n";
        std::snprintf(buf, sizeof buf, "Schleife: Z(0) = %.3g Pa s/m3, Antwort %s.\n\n", zs.gleichZ, zs.abgeklungen ? "klingt ab" : "**klingt nicht ab**");
        md << buf;
        const auto pc = [&](const Schwelle& x, double sp) {
            if (x.druckPa <= 0.0) return std::string("keine");
            std::snprintf(buf, sizeof buf, "%.0f / %+.0f", x.druckPa, cent(x.hz, sp));
            return std::string(buf);
        };
        const auto kc = [&](const KernSchwelle& x, double sp, bool mitTon) {
            if (x.druckPa <= 0.0) return std::string("keine bis 8 x A");
            if (x.unterVon) return std::string("unter A / 8");
            if (!mitTon) return std::to_string(static_cast<long long>(std::llround(x.druckPa)));
            std::snprintf(buf, sizeof buf, "%.0f / %+.0f", x.druckPa, x.hz > 0.0 ? cent(x.hz, sp) : 0.0);
            return std::string(buf);
        };
        // Gegenproben: das Filter der Schleife mit 8192 Takten (B8k, C8k) und der Kern ohne Schmettern (C beta 0)
        BlechSpiel lang = s;
        lang.filter = std::make_shared<std::vector<SchleifenFilter>>(std::vector<SchleifenFilter>{
            schleifenFilter(s.rest, s.zylinderRadiusM, s.zylinderGrundM + 0.5 * s.zugMaxM, 48000, Luft{}, 8192)});
        BlechSpiel linear = s, langLinear = lang;
        linear.beta = 0.0;
        langLinear.beta = 0.0;
        const SchleifenImpedanz zl = schleifenImpedanz(lang, 0.0);
        const AdmittanzRaster rl = rasterAus([&](double hz) { return zl.bei(hz, false); }, 15.0, 1400.0, 0.1, zl.gleichZ);
        const Bohrung bohrung = ganzeBohrung(s, 0.0);
        const double kesselC = s.kesselM3 / (Luft{}.dichte * Luft{}.schall * Luft{}.schall);
        struct Variante
        {
            Schwelle b8;
            KernSchwelle c8, c0, c80;
        };
        std::vector<Variante> w(n);
        parallelJe(n, [&](std::size_t i) {
            const Schwelle& a = je[i].schwelle;
            if (a.druckPa <= 0.0) return;
            const double lo = a.druckPa / 8.0, hi = std::min(8.0 * a.druckPa, 1e5);
            w[i].b8 = schwelleBei(rl, lippeAus(s), a.lippeHz);
            w[i].c8 = kernSchwelle(lang, a.lippeHz, 0.0, lo, hi);
            w[i].c0 = kernSchwelle(linear, a.lippeHz, 0.0, lo, hi);
            w[i].c80 = kernSchwelle(langLinear, a.lippeHz, 0.0, lo, hi);
        });
        std::snprintf(buf, sizeof buf, "Schleife mit 8192 Takten (%zu Takte Reflexion; Kern: %zu): Z(0) = %.3g Pa s/m3, Antwort %s.\n\n",
                      lang.filter->front().reflexion.size(), s.filter->front().reflexion.size(), zl.gleichZ,
                      zl.abgeklungen ? "klingt ab" : "**klingt nicht ab**");
        md << buf;
        md << "| n | f_L / Spitze | A Pa / Cent | B 8192 Pa / Cent | C 8192 Pa / Cent | C beta 0 Pa / Cent | C 8192 beta 0 Pa / Cent "
              "| am Ton von A: genau Z MOhm / Phase | Schleife Z / Phase | Schleife 8192 Z / Phase |\n|---|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            const SchwelleDerSpitze& j = je[i];
            if (j.schwelle.druckPa <= 0.0) continue;
            const double sp = j.spitze.hz, ton = j.schwelle.hz;
            const Komplex zg = 1.0 / (Komplex(0.0, 2.0 * std::numbers::pi * ton * kesselC) + 1.0 / eingangsImpedanz(bohrung, ton));
            const Komplex zk = zs.bei(ton), z8 = zl.bei(ton);
            const auto grad = [](Komplex x) { return std::arg(x) * 180.0 / std::numbers::pi; };
            std::snprintf(buf, sizeof buf, "| %zu | %.3f | %s | %s | %s | %s | %s | %.2f / %+.0f | %.2f / %+.0f | %.2f / %+.0f |\n", i + 1,
                          j.schwelle.lippeHz / sp, pc(j.schwelle, sp).c_str(), pc(w[i].b8, sp).c_str(), kc(w[i].c8, sp, true).c_str(),
                          kc(w[i].c0, sp, true).c_str(), kc(w[i].c80, sp, true).c_str(), std::abs(zg) / 1e6, grad(zg), std::abs(zk) / 1e6, grad(zk), std::abs(z8) / 1e6, grad(z8));
            md << buf;
        }
        md << "\n";
        md << "| n | Spitze Hz | Z MOhm | Schleife Z / Lage | f_L / Spitze | A Pa / Cent | B0 Pa / Cent | B Pa / Cent | C Pa / Cent | D Pa "
              "| 2 x A: sigma / SS / Cent / Mittel Pa |\n|---|---|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            const SchwelleDerSpitze& j = je[i];
            const double sp = j.spitze.hz;
            md << "| " << i + 1;
            std::snprintf(buf, sizeof buf, " | %.1f | %.2f | %.2f / %+.0f | ", sp, j.spitze.betrag / 1e6, z[i].zb / 1e6, z[i].zbCent);
            md << buf;
            if (j.schwelle.druckPa > 0.0)
            {
                std::snprintf(buf, sizeof buf, "%.3f", j.schwelle.lippeHz / sp);
                md << buf;
            }
            md << " | " << pc(j.schwelle, sp) << " | " << pc(z[i].b0, sp) << " | " << pc(z[i].b, sp) << " | " << kc(z[i].c, sp, true) << " | "
               << kc(z[i].d, sp, false) << " | ";
            if (j.schwelle.druckPa > 0.0)
            {
                const KernLauf& l = z[i].doppelt;
                if (!l.endlich)
                    md << "nicht endlich";
                else
                {
                    std::snprintf(buf, sizeof buf, "%.1f / %.2f / %+.0f / %.0f", l.wachstum, l.schwankung, l.hz > 0.0 ? cent(l.hz, sp) : 0.0,
                                  l.kesselMittel);
                    md << buf;
                }
            }
            md << " |\n";
        }
    }
    std::ofstream(datei, std::ios::binary) << md.str();
    MESSAGE("geschrieben: " << std::string(datei));
}

TEST_CASE("InstrumentMeasure 34m-4 Anblasschwelle: Messfall Spuren des Kessels am Alphorn (LUMIVIZ_34M4_SPUR)")
{
    const char* ordner = std::getenv("LUMIVIZ_34M4_SPUR");
    if (ordner == nullptr || *ordner == '\0')
    {
        MESSAGE("LUMIVIZ_34M4_SPUR nicht gesetzt - Messfall uebersprungen");
        return;
    }
    // je Spitze 2-9 bei 1,5 x A und 3 x A, das Filter des Kerns (2048) und 8192 Takte; 1,5 s, jeder achte Frame
    const BlechSpiel s = baueVorgabeAlphorn();
    BlechSpiel lang = s;
    lang.filter = std::make_shared<std::vector<SchleifenFilter>>(std::vector<SchleifenFilter>{
        schleifenFilter(s.rest, s.zylinderRadiusM, s.zylinderGrundM + 0.5 * s.zugMaxM, 48000, Luft{}, 8192)});
    const std::vector<SchwelleDerSpitze> je = schwelleJeSpitze(rasterDerBohrung(s, 0.0), lippeAus(s));
    struct Auftrag
    {
        std::size_t n;
        double mal;
        bool langesFilter;
    };
    std::vector<Auftrag> auftraege;
    for (std::size_t n = 1; n < 9 && n < je.size(); ++n)
        for (const double mal : {1.5, 3.0})
            for (const bool l : {false, true}) auftraege.push_back({n, mal, l});
    parallelJe(auftraege.size(), [&](std::size_t i) {
        const Auftrag& a = auftraege[i];
        const Schwelle& sw = je[a.n].schwelle;
        const std::vector<double> k = kesselVerlauf(a.langesFilter ? lang : s, sw.lippeHz, 0.0, a.mal * sw.druckPa, 1.5);
        char name[160];
        std::snprintf(name, sizeof name, "%s/alphorn_n%zu_%sA_%s.csv", ordner, a.n + 1, a.mal < 2.0 ? "1.5" : "3", a.langesFilter ? "8192" : "2048");
        std::ofstream out(name, std::ios::binary);
        out << "t,kessel_pa\n";
        for (std::size_t j = 0; j < k.size(); j += 8) out << static_cast<double>(j) / 48000.0 << ',' << k[j] << '\n';
    });
    MESSAGE("geschrieben nach " << std::string(ordner));
}
