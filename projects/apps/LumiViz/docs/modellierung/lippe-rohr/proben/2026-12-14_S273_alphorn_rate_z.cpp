/**
 * Probe (Seitensitzung S273, RT1 a): die Modensumme der Eingangsimpedanz des Alphorns je Rate gegen die genaue Impedanz,
 * bis zur Nyquist-Grenze der Rate. Wie `bereiteBei`: 32 Pole aus der Uebertragung, Residuen von 30 Hz bis zum letzten Pol.
 */
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/blech/Bohrungen.hpp"
#include "InstrumentModels/gemeinsam/Modalresonator.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace lumi::kern;
using namespace lumi::kern::blech;

int main()
{
    const BlechSpiel s = baueVorgabeAlphorn();
    const Luft luft;
    const Bohrung b = ganzeBohrung(s, 0.0);
    std::printf("Laenge der Bohrung %.4f m, Pole bis 6 kHz:\n", laenge(b));
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0, 0.25, luft);
    std::vector<UebertragungsPol> unten(pole.begin(), pole.begin() + 32);
    std::printf("%zu Pole, unten 32 bis %.1f Hz\n", pole.size(), unten.back().hz);
    const auto Z = [&](double f) { return eingangsImpedanz(b, f, luft); };
    const double fs[] = {50, 92, 140, 300, 700, 1000, 1400, 1500, 1700, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000, 12000, 16000,
                         20000, 22000, 24000, 30000, 36000, 40000, 44000, 47900};
    std::printf("\n## genaue Impedanz (MOhm)\n| f | Re Z | Im Z | |Z| |\n");
    for (double f : fs)
    {
        const Komplex z = Z(f) / 1e6;
        std::printf("| %.0f | %.3f | %.3f | %.3f |\n", f, z.real(), z.imag(), std::abs(z));
    }
    for (int rate : {44100, 48000, 96000, 192000})
    {
        const Modensumme m = passeResiduen(unten, Z, 30.0, unten.back().hz, rate);
        double wo = 0.0;
        const double klein = kleinsterRealteil(m, 10.0, 0.5 * rate - 10.0, 2.0, &wo);
        double sumRe = 0.0;
        for (const Komplex& g : m.gewicht) sumRe += 2.0 * g.real();
        std::printf("\n## Rate %d: Durchgriff D = %.4f MOhm (Sigma 2 Re g = %.4e), kleinster Realteil bis Nyquist %.4f MOhm bei %.0f Hz\n", rate,
                    m.durchgriff() / 1e6, sumRe, klein / 1e6, wo);
        std::printf("| f | Re Zd | Im Zd | |Zd| | |Zd|/|Z| dB |\n");
        for (double f : fs)
        {
            if (f >= 0.5 * rate) continue;
            const Komplex z = m.bei(f) / 1e6;
            std::printf("| %.0f | %.3f | %.3f | %.3f | %+.2f |\n", f, z.real(), z.imag(), std::abs(z), 20.0 * std::log10(std::abs(m.bei(f)) / std::abs(Z(f))));
        }
        // Spitzen 1–22 der Modensumme gegen die genauen
        std::printf("Spitzen: n | genau Hz | Summe Hz | Cent | Hoehe %%\n");
        int n = 0;
        double y0 = std::abs(m.bei(20.0)), y1 = std::abs(m.bei(20.5));
        double e0 = std::abs(Z(20.0)), e1 = std::abs(Z(20.5));
        std::vector<std::pair<double, double>> sm, ex;
        for (double f = 21.0; f < 1100.0; f += 0.5)
        {
            const double y2 = std::abs(m.bei(f)), e2 = std::abs(Z(f));
            if (y1 > y0 && y1 >= y2) sm.push_back({f - 0.5, y1});
            if (e1 > e0 && e1 >= e2) ex.push_back({f - 0.5, e1});
            y0 = y1, y1 = y2, e0 = e1, e1 = e2;
        }
        for (std::size_t k = 0; k < std::min(sm.size(), ex.size()) && k < 22; ++k)
        {
            ++n;
            std::printf("%d | %.1f | %.1f | %+.2f | %+.1f\n", n, ex[k].first, sm[k].first, 1200 * std::log2(sm[k].first / ex[k].first),
                        100 * (sm[k].second / ex[k].second - 1));
        }
    }
    return 0;
}
