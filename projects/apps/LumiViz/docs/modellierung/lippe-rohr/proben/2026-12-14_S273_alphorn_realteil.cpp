/**
 * Probe (Seitensitzung S273, RT1 a): welcher Realteil ueber dem Band (ueber dem letzten der 32 Pole, 1,49 kHz) waere nach
 * der genauen Impedanz richtig, und was aendert er am Ton bei 48 kHz ohne neu zu stimmen (Kessel und Ausgang).
 * Aufruf: alphorn_realteil <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

int main(int argc, char** argv)
{
    const Werte w = gestimmteWerte(argc > 1 ? argv[1] : "blech_ic.txt");
    const BlechSpiel s0 = spielAus(w);
    const Luft luft;
    const Bohrung b = ganzeBohrung(s0, 0.0);
    // Mittel von Re Z und |Z| in Baendern (je Hertz gleich)
    for (auto [von, bis] : {std::pair{1500.0, 6000.0}, std::pair{1500.0, 20000.0}, std::pair{6000.0, 20000.0}, std::pair{20000.0, 48000.0}})
    {
        double re = 0, betrag = 0;
        int n = 0;
        for (double f = von; f < bis; f += 2.0, ++n)
        {
            const Komplex z = eingangsImpedanz(b, f, luft);
            re += z.real();
            betrag += std::abs(z);
        }
        std::printf("Band %.0f–%.0f Hz: Mittel Re Z %.3f MOhm, Mittel |Z| %.3f MOhm\n", von, bis, re / n / 1e6, betrag / n / 1e6);
    }
    const double rho = luft.dichte, c = luft.schall;
    std::printf("Wellenwiderstand am Rand des Kessels (r 9 mm) %.3f MOhm, an der Seele (r 2,4 mm) %.3f MOhm\n", rho * c / (std::numbers::pi * 0.009 * 0.009) / 1e6,
                rho * c / (std::numbers::pi * 0.0024 * 0.0024) / 1e6);
    std::vector<int> tasten;
    for (int n = s0.noteMin; n <= s0.noteMax; ++n)
        if (spielbar(s0, n)) tasten.push_back(n);
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0, 0.25, luft);
    for (const double hf : {0.509e6, 1.0e6, 1.5e6})
    {
        BlechSpiel s = spielAus(w);
        double k = 0;
        s.vorbereitet = satz(s, 48000, hf, 0.47 * 48000, &pole, &k, 1024);
        BlechSpiel h = spielAus(w);
        h.vorbereitet = satz(h, 48000, -1.0, 0.47 * 48000, &pole, nullptr, 1024);
        std::vector<Ton> a(tasten.size() * 3), r(tasten.size() * 3);
        parallelJe(tasten.size() * 3, [&](std::size_t i) {
            a[i] = dauerton(s, tasten[i / 3], 0.5 * (i % 3), 48000);
            r[i] = dauerton(h, tasten[i / 3], 0.5 * (i % 3), 48000);
        });
        int steht = 0, treffen = 0;
        double maxC = 0, dbMin = 1e9, dbMax = -1e9;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            if (!a[i].steht) continue;
            ++steht;
            const double ci = cent(a[i].hz, zieltonHz(s, tasten[i / 3]));
            if (std::abs(ci) <= 10) ++treffen;
            if (r[i].steht)
            {
                maxC = std::max(maxC, std::abs(cent(a[i].hz, r[i].hz)));
                dbMin = std::min(dbMin, a[i].db - r[i].db);
                dbMax = std::max(dbMax, a[i].db - r[i].db);
            }
        }
        std::printf("\n## 48 kHz, Realteil ueber dem Band %.3f MOhm (K = %.3f MOhm), nicht neu gestimmt: steht %d / %zu, ±10 Cent %d, gegen heute %.1f Cent, "
                    "Pegel %+.2f … %+.2f dB\n",
                    hf / 1e6, k / 1e6, steht, a.size(), treffen, maxC, dbMin, dbMax);
        for (std::size_t i = 0; i < a.size(); ++i)
            if (a[i].steht != r[i].steht || (a[i].steht && std::abs(cent(a[i].hz, zieltonHz(s, tasten[i / 3]))) > 10))
                std::printf("- Taste %d Staerke %zu: %s %+.1f Cent (heute %s %+.1f)\n", tasten[i / 3], i % 3, a[i].steht ? "steht" : "steht nicht",
                            a[i].hz > 0 ? cent(a[i].hz, zieltonHz(s, tasten[i / 3])) : 0.0, r[i].steht ? "steht" : "steht nicht",
                            r[i].hz > 0 ? cent(r[i].hz, zieltonHz(s, tasten[i / 3])) : 0.0);
        std::fflush(stdout);
    }
    return 0;
}
