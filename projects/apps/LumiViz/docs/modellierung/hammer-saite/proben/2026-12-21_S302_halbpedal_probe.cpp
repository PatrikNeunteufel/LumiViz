// Probe 31f (S302): Una corda und halbes Pedal am Kern hammerString.
#include "InstrumentModels/hammer/HammerTon.hpp"
#ifndef ALT
#include "InstrumentModels/hammer/HammerKern.hpp"
#endif
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <string>
#include <vector>
using namespace lumi::kern::hammer;

static double hz(int t) { return 440.0 * std::exp2((t - 69) / 12.0); }

static std::uint64_t summe(const std::vector<float>& x)
{
    std::uint64_t h = 1469598103934665603ull;
    for (float f : x)
    {
        std::uint32_t b;
        std::memcpy(&b, &f, 4);
        h = (h ^ b) * 1099511628211ull;
    }
    return h;
}
static double rmsDb(const std::vector<float>& x, double von, double bis)
{
    double s = 0;
    const auto a = static_cast<std::size_t>(von * 48000), b = std::min(x.size(), static_cast<std::size_t>(bis * 48000));
    for (auto i = a; i < b; ++i) s += double(x[i]) * x[i];
    return 10 * std::log10(s / double(b - a) + 1e-30);
}
// Schwerpunkt der Teiltoene (Goertzel an k·f mit B) ueber [von, bis], in Hz
static double teiltonDb(const std::vector<float>& x, double f, double von, double bis)
{
    double re = 0, im = 0, wsum = 0;
    const auto a = static_cast<std::size_t>(von * 48000), b = static_cast<std::size_t>(bis * 48000);
    for (auto i = a; i < b && i < x.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * double(i - a) / double(b - a));
        re += w * x[i] * std::cos(2 * std::numbers::pi * f * double(i) / 48000);
        im += w * x[i] * std::sin(2 * std::numbers::pi * f * double(i) / 48000);
        wsum += w;
    }
    return 10 * std::log10((re * re + im * im) / (wsum * wsum) * 4 + 1e-30);
}
static double schwerpunkt(const std::vector<float>& x, const std::vector<TeiltonModen>& t, double von, double bis)
{
    double z = 0, n = 0;
    for (const auto& m : t)
    {
        const double p = std::pow(10, teiltonDb(x, m.hz, von, bis) / 10);
        z += p * m.hz;
        n += p;
    }
    return z / n;
}

#ifdef DAEMPFER
extern int g_art;
extern double g_wert;
#endif
int main(int argc, char** argv)
{
    const std::string was = argc > 1 ? argv[1] : "summen";
    const HammerSaite& s = hammerSaiteVorgabe();
    if (was == "summen")
    {
        const std::vector<HammerSaite> alle = {s, baueVorgabeUpright(), baueVorgabeHonkytonk(), baueVorgabeCp70()};
        for (std::size_t i = 0; i < alle.size(); ++i)
            for (int t : {21, 33, 45, 60, 76, 96, 108})
                for (int st : {0, -12, -20})
                {
                    HammerAnschlag a;
                    a.taste = t;
                    a.hz = hz(t);
                    a.stufe = st;
                    a.halten = 24000;
                    a.gedaempft = t < 89;
                    std::vector<float> x;
                    rechneHammerTon(alle[i], a, x, 48000);
                    std::printf("%zu %d %d %016llx\n", i, t, st, static_cast<unsigned long long>(summe(x)));
                }
        return 0;
    }
#ifndef ALT
    // Una corda gegen normal
    std::printf("| Taste | N | Stufe | Kontakt ms o/u | Kraft N o/u | Summe g*a (soll 1/(N-1)) | Pegel 0-0,3 s dB u-o | 0,5-1 s | 2-3 s | 4-6 s | Schwerpunkt 0-0,2 s Hz o/u |\n|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int t : std::vector<int>{})
        for (int st : {-20, -4})
        {
            HammerAnschlag a;
            a.taste = t;
            a.hz = hz(t);
            a.stufe = st;
            a.halten = 48000 * 20;
            HammerAnschlag u = a;
            u.unaCorda = true;
            std::vector<float> xo, xu;
            HammerMessung mo, mu;
            rechneHammerTon(s, a, xo, 48000 * 7, &mo);
            rechneHammerTon(s, u, xu, 48000 * 7, &mu);
            const auto to = hammerTeiltonModen(s, a);
            const auto tu = hammerTeiltonModen(s, u);
            const int n = chorAn(s, t);
            double summeG = 0;
            if (n > 1)
                for (const auto& m : tu[0].moden)
                    summeG += (m.anteil * getroffeneAuslenkung(m, n, wertAn(s.polarisationWinkelGrad, t, lumi::kern::Skala::Linear) * std::numbers::pi / 180)).real();
            const auto d = [&](double v, double b) { return rmsDb(xu, v, b) - rmsDb(xo, v, b); };
            std::printf("| %d | %d | %d | %.2f / %.2f | %.2f / %.2f | %.4f | %.2f | %.2f | %.2f | %.2f | %.0f / %.0f |%s\n", t, n, st, mo.kontaktS * 1e3, mu.kontaktS * 1e3,
                        mo.kraftSpitzeN, mu.kraftSpitzeN, summeG, d(0, 0.3), d(0.5, 1), d(2, 3), d(4, 6), schwerpunkt(xo, to, 0, 0.2), schwerpunkt(xu, to, 0, 0.2),
                        summe(xo) == summe(xu) ? " gleich" : "");
        }
#ifdef DAEMPFER
    // halbes Pedal: Taste 55, 1 s gehalten
    
    
    std::printf("\nG3 (55), Stufe -8, losgelassen bei 1 s: Pegel je Fenster gegen 0,8-1,0 s\n| Fassung | 1,05-1,1 | 1,1-1,2 | 1,2-1,3 | 1,4-1,6 | 1,9-2,0 | 2,9-3 | Teilton 8 1,9-2,0 gegen frei |\n|---|---|---|---|---|---|---|---|\n");
    const auto tm = [&] { HammerAnschlag a; a.taste = 55; a.hz = hz(55); return hammerTeiltonModen(s, a); }();
    std::vector<float> frei;
    for (auto [art, wert, name] : {std::tuple{0, 1.0, "frei (Pedal ganz)"}, std::tuple{0, 0.0, "gedaempft (ohne Pedal)"},
                                  std::tuple{1, 0.25, "a log, Pedal 0,25"}, std::tuple{1, 0.5, "a log, Pedal 0,5"}, std::tuple{1, 0.75, "a log, Pedal 0,75"},
                                  std::tuple{2, 0.002, "c Grenze (Kontakt) H 0.002 mm"}, std::tuple{2, 0.005, "c Grenze (Kontakt) H 0.005 mm"}, std::tuple{2, 0.01, "c Grenze (Kontakt) H 0.01 mm"}, std::tuple{2, 0.015, "c Grenze (Kontakt) H 0.015 mm"}, std::tuple{2, 0.02, "c Grenze (Kontakt) H 0.02 mm"}, std::tuple{3, 0.002, "b Grenze (Huellkurve) H 0.002 mm"}, std::tuple{3, 0.005, "b Grenze (Huellkurve) H 0.005 mm"}, std::tuple{3, 0.01, "b Grenze (Huellkurve) H 0.01 mm"}, std::tuple{3, 0.015, "b Grenze (Huellkurve) H 0.015 mm"}, std::tuple{3, 0.02, "b Grenze (Huellkurve) H 0.02 mm"}})
    {
        HammerAnschlag a;
        a.taste = 55;
        a.hz = hz(55);
        a.stufe = -8;
        a.halten = 48000;
        a.gedaempft = wert < 1.0 || art != 0;
        g_art = art;
        g_wert = wert;
        std::vector<float> x;
        rechneHammerTon(s, a, x, 48000 * 4);
        if (frei.empty()) frei = x;
        const double b = rmsDb(x, 0.8, 1.0);
        std::printf("| %s | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f |\n", name, rmsDb(x, 1.05, 1.1) - b, rmsDb(x, 1.1, 1.2) - b, rmsDb(x, 1.2, 1.3) - b,
                    rmsDb(x, 1.4, 1.6) - b, rmsDb(x, 1.9, 2.0) - b, rmsDb(x, 2.9, 3.0) - b,
                    teiltonDb(x, tm[7].hz, 1.8, 2.0) - teiltonDb(frei, tm[7].hz, 1.8, 2.0));
    }
#endif
#endif
    return 0;
}
