// S246: zwei Gegenproben am Befund S245 (IC-Vorlage Klasse 7). Bau: 2026-12-06_S245_bau.bat.
//
// P1 Ist die Bohrung nicht passiv, oder nur das gekuerzte Filter? Die Reflexion am Ende des Zylinders genau aus der
//    Uebertragungsmatrix (kein FIR) auf einem Raster von 0,25 Hz bis 5 kHz: groesstes |R|, kleinstes Re Z / Z_c.
//    Daneben das FIR der Vorlage (2048) und das volle (16384, davon die erste Haelfte).
// P2 Spricht das Alphorn an seinen eigenen Naturtoenen an? Je Spitze n der Eingangsimpedanz (mit Kessel) ein Raster
//    Lippe f_L / f_n mal Blasdruck, fester Druck (keine Schwellenkurve). Je Zelle: NaN, stumm, oder Ton mit Cent gegen
//    die Spitze. Mit der Lippe der Vorlage (mu 1,3 kg/m2) und mit mu = 1,3 * 233 Hz / f_L (Masse ~ 1 / f).
// P3 dasselbe Raster fuer Posaune (1. Lage) und Trompete (offen), nur die kleinste Schwelle je Spitze.
#include "gemeinsam/Rohr.hpp"
#include "gemeinsam/Rohrschleife.hpp"
#include "gemeinsam/Werkzeug.hpp"
#include "klassen/07_lippe_rohr/Blech.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <vector>

using namespace ic;
using namespace ic::blech;

namespace
{

constexpr int kRate = 48000;

void passiv(const BlechSpiel& s)
{
    const Luft luft;
    const double zc = luft.dichte * luft.schall / (std::numbers::pi * s.zylinderRadiusM * s.zylinderRadiusM);
    double rMax = 0.0, rWo = 0.0, reMin = 1e300, reWo = 0.0;
    for (double f = 0.25; f <= 5000.0; f += 0.25)
    {
        const Komplex z = eingangsImpedanz(s.rest, f, luft);
        const double r = std::abs((z - zc) / (z + zc));
        if (r > rMax) rMax = r, rWo = f;
        if (z.real() / zc < reMin) reMin = z.real() / zc, reWo = f;
    }
    std::printf("P1 %s genau: max|R| %.6f bei %.2f Hz, min Re Z/Zc %.3e bei %.2f Hz\n", s.name.c_str(), rMax, rWo, reMin, reWo);
    for (const std::size_t l : {std::size_t{2048}, std::size_t{16384}})
    {
        const SchleifenFilter f = schleifenFilter(s.rest, s.zylinderRadiusM, 0.0, kRate, luft, l);
        double best = 0.0, wo = 0.0;
        for (double hz = 0.0; hz <= 2000.0; hz += 0.5)
        {
            std::complex<double> sum = 0.0;
            const double w = -2.0 * std::numbers::pi * hz / kRate;
            for (std::size_t i = 0; i < f.reflexion.size(); ++i) sum += f.reflexion[i] * std::polar(1.0, w * static_cast<double>(i));
            if (std::abs(sum) > best) best = std::abs(sum), wo = hz;
        }
        // wie viel der Antwort liegt hinter dem Fenster: Energie der letzten 10 % gegen die ganze
        double e = 0.0, eEnde = 0.0;
        for (std::size_t i = 0; i < f.reflexion.size(); ++i)
        {
            e += f.reflexion[i] * f.reflexion[i];
            if (i >= f.reflexion.size() * 9 / 10) eEnde += f.reflexion[i] * f.reflexion[i];
        }
        std::printf("P1 %s FIR hoechstens %zu: %zu Takte, max|R| %.4f bei %.1f Hz, Energie im letzten Zehntel %.2e\n", s.name.c_str(), l,
                    f.reflexion.size(), best, wo, eEnde / e);
    }
}

struct Zelle
{
    bool nan = false;
    bool ton = false;
    double cent = 0.0;
    double kessel = 0.0;
};

Zelle spiele(BlechSpiel s, double hz, double lippe, double druck, double zusatz)
{
    s.schwelleJeNote = Kurve{};
    s.druckMinPa = s.druckMaxPa = druck;
    const int note = (s.noteMin + s.noteMax) / 2;
    s.lippeJeNote = s.lippeJeNoteLeise = s.lippeJeNoteLaut = kurveAusPunkten({{note, lippe}});
    s.zugJeNote = kurveAusPunkten({{note, zusatz}});
    BlechAnschlag a;
    a.kette = {{0.0, note, hz}};
    a.expression = 0.5;
    a.haltenS = 0.8;
    std::vector<float> t;
    BlechMessung m;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(0.8 * kRate), &m);
    Zelle z;
    for (const float x : t)
        if (!std::isfinite(x)) z.nan = true;
    z.kessel = m.kesselSchwankung;
    z.ton = !z.nan && m.schwingt && m.kesselSchwankung >= 0.3;
    if (z.ton) z.cent = 1200.0 * std::log2(m.spielHz / hz);
    return z;
}

/// P4: die Eingangsimpedanz mit Kessel an den Spitzen — genau (Uebertragungsmatrix) gegen das, was die Schleife mit ihrem
/// FIR darstellt: Z_b = Z_c (1 + R') / (1 - R'), R' = FIR(f) * e^(-2ikL) (Zylinder verlustfrei, seine Verluste im FIR).
void spitzenhoehe(const BlechSpiel& s, std::size_t laengeMax)
{
    const Luft luft;
    const double c = s.kesselM3 / (luft.dichte * luft.schall * luft.schall);
    const SchleifenFilter f = schleifenFilter(s.rest, s.zylinderRadiusM, s.zylinderGrundM + 0.5 * s.zugMaxM, kRate, luft, laengeMax);
    const Bohrung b = ganzeBohrung(s, 0.0);
    const auto genau = [&](double hz) { return std::abs(1.0 / (Komplex(0.0, 2.0 * std::numbers::pi * hz * c) + 1.0 / eingangsImpedanz(b, hz, luft))); };
    const auto schleife = [&](double hz) {
        std::complex<double> r = 0.0;
        const double w = -2.0 * std::numbers::pi * hz / kRate;
        for (std::size_t i = 0; i < f.reflexion.size(); ++i) r += f.reflexion[i] * std::polar(1.0, w * static_cast<double>(i));
        r *= std::polar(1.0, -2.0 * 2.0 * std::numbers::pi * hz / luft.schall * s.zylinderGrundM);
        const Komplex zb = f.zylinderZc * (1.0 + r) / (1.0 - r);
        return std::abs(1.0 / (Komplex(0.0, 2.0 * std::numbers::pi * hz * c) + 1.0 / zb));
    };
    const std::vector<double> sp = registerSpitzen(s, 0.0, 1500.0);
    std::printf("P4 %s, FIR %zu Takte (Z_c %.3g): Spitze Hz | genau MOhm | Schleife: groesster Wert in +-6 %% MOhm bei Hz\n", s.name.c_str(),
                f.reflexion.size(), f.zylinderZc);
    for (std::size_t n = 0; n < sp.size() && n < 12; ++n)
    {
        double best = 0.0, wo = 0.0;
        for (double hz = 0.94 * sp[n]; hz <= 1.06 * sp[n]; hz += 0.1)
            if (const double z = schleife(hz); z > best) best = z, wo = hz;
        std::printf("  %2zu %7.1f | %7.2f | %7.2f bei %7.1f (%+.0f Cent)\n", n + 1, sp[n], genau(sp[n]) / 1e6, best / 1e6, wo, 1200.0 * std::log2(wo / sp[n]));
    }
}

const std::vector<double> kLippe ={0.70, 0.75, 0.80, 0.85, 0.90, 0.95, 1.00, 1.05};
const std::vector<double> kDruck = {150, 250, 400, 600, 900, 1300, 2000, 3000, 4500, 7000, 10000, 14000};

void raster(const BlechSpiel& s0, double zusatz, int vonSpitze, int bisSpitze, bool masseMitF, bool ganz)
{
    const std::vector<double> sp = registerSpitzen(s0, zusatz, 1500.0);
    std::printf("%s (%s): Spitzen", s0.name.c_str(), masseMitF ? "mu = 1,3 * 233 / f_L" : "mu = 1,3");
    for (std::size_t i = 0; i < sp.size() && i < 14; ++i) std::printf(" %.1f", sp[i]);
    std::printf(" Hz\n");
    for (int n = vonSpitze; n <= bisSpitze && n <= static_cast<int>(sp.size()); ++n)
    {
        const double f = sp[static_cast<std::size_t>(n - 1)];
        double besteP = 0.0, besteL = 0.0, besteC = 0.0;
        int nanZellen = 0, tonZellen = 0;
        if (ganz) std::printf("  Spitze %d (%.1f Hz), Zeilen Lippe, Spalten Druck:\n", n, f);
        for (const double l : kLippe)
        {
            BlechSpiel s = s0;
            if (masseMitF) s.lippeMasseJeFlaeche = 1.3 * 233.0 / (l * f);
            if (ganz) std::printf("    %.2f:", l);
            for (const double p : kDruck)
            {
                const Zelle z = spiele(s, f, l, p, zusatz);
                if (z.nan) ++nanZellen;
                if (z.ton)
                {
                    ++tonZellen;
                    // die kleinste Schwelle unter den Toenen, die an dieser Spitze sitzen (±150 Cent)
                    if (std::abs(z.cent) < 150.0 && (besteP == 0.0 || p < besteP)) besteP = p, besteL = l, besteC = z.cent;
                }
                if (ganz)
                {
                    if (z.nan)
                        std::printf("    NaN");
                    else if (!z.ton)
                        std::printf("      .");
                    else
                        std::printf(" %+6.0f", z.cent);
                }
            }
            if (ganz) std::printf("\n");
        }
        std::printf("  Spitze %d %.1f Hz: kleinste Schwelle %.0f Pa bei Lippe %.2f (%+.0f Cent); Zellen mit Ton %d, NaN %d von %zu\n", n, f, besteP,
                    besteL, besteC, tonZellen, nanZellen, kLippe.size() * kDruck.size());
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    const BlechSpiel po = baueVorgabePosaune(), al = baueVorgabeAlphorn(), tr = baueVorgabeTrompete();
    if (teil == 0 || teil == 1)
        for (const BlechSpiel* s : {&po, &al, &tr}) passiv(*s);
    if (teil == 0 || teil == 4)
    {
        spitzenhoehe(po, 2048);
        spitzenhoehe(al, 2048);
        spitzenhoehe(al, 16384);
        spitzenhoehe(tr, 2048);
    }
    if (teil == 0 || teil == 2)
    {
        raster(al, 0.0, 2, 12, false, true);
        raster(al, 0.0, 2, 12, true, true);
    }
    if (teil == 0 || teil == 3)
    {
        for (const bool m : {false, true})
        {
            raster(po, 0.0, 2, 10, m, false);
            raster(tr, 0.0, 2, 8, m, false);
        }
    }
    return 0;
}
