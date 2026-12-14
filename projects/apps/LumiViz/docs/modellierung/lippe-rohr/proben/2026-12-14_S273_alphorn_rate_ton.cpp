/**
 * Probe (Seitensitzung S273, RT1 a): das gestimmte Alphorn je Rate und Variante des modalen Resonators, jede spielbare
 * Taste bei pp / mf / ff, Dauerton wie der Messfall `LUMIVIZ_34M9_RATE`.
 * Aufruf: alphorn_rate_ton <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include <array>
#include <chrono>

using namespace probe;

struct Variante
{
    const char* name;
    int rate;
    double hf;        // < 0: wie der Kern
    double ausgangBis;
};

int main(int argc, char** argv)
{
    const std::string datei = argc > 1 ? argv[1] : "blech_ic.txt";
    const Werte w = gestimmteWerte(datei);
    const bool kessel = argc > 2 && std::string(argv[2]) == "kessel";
    std::printf("# Alphorn je Rate und Variante — gemessen %s\n\n", kessel ? "am Druck im Kessel (die Schwingung selbst)" : "am Ausgang");
    const std::vector<Variante> varianten = {
        {"48 kHz wie der Kern", 48000, -1, 20000},
        {"96 kHz wie der Kern", 96000, -1, 20000},
        {"96 kHz, Ausgang bis 45 kHz angepasst", 96000, -1, 45000},
        {"96 kHz, Realteil ueber dem Band 0,509 MOhm (wie 48 kHz)", 96000, 0.509e6, 20000},
        {"96 kHz, beides", 96000, 0.509e6, 45000},
        {"44,1 kHz wie der Kern", 44100, -1, 20000},
        {"44,1 kHz, Realteil 0,509 MOhm", 44100, 0.509e6, 20000},
        {"192 kHz, Realteil 0,509 MOhm, Ausgang bis 90 kHz", 192000, 0.509e6, 90000},
        {"192 kHz wie der Kern", 192000, -1, 20000},
    };
    const BlechSpiel s0 = spielAus(w);
    std::vector<int> tasten;
    for (int n = s0.noteMin; n <= s0.noteMax; ++n)
        if (spielbar(s0, n)) tasten.push_back(n);
    const Luft luft;
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(ganzeBohrung(s0, 0.0), 6000.0, 0.25, luft);
    std::vector<std::vector<Ton>> je(varianten.size(), std::vector<Ton>(tasten.size() * 3));
    for (std::size_t v = 0; v < varianten.size(); ++v)
    {
        const Variante& x = varianten[v];
        BlechSpiel s = spielAus(w);
        double k = 0.0;
        if (!(x.hf < 0 && x.ausgangBis == 20000) || x.rate == 48000)
        {
            if (x.hf >= 0 || x.ausgangBis != 20000)
            {
                std::shared_ptr<BlechVorbereitet> vb = satz(s, x.rate, x.hf, x.ausgangBis, &pole, &k);
                if (x.rate == 48000)
                    s.vorbereitet = vb;
                else
                    setzeSatz(s, x.rate, vb);
            }
        }
        (void)vorbereitetBei(s, x.rate);
        const auto t0 = std::chrono::steady_clock::now();
        parallelJe(tasten.size() * 3, [&](std::size_t i) { je[v][i] = dauerton(s, tasten[i / 3], 0.5 * (i % 3), x.rate, 12.0, kessel); });
        const double sek = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(s, x.rate);
        int steht = 0, treffen = 0;
        double maxGegen = 0.0, dbMin = 1e9, dbMax = -1e9, d20Min = 1e9, d20Max = -1e9;
        for (std::size_t i = 0; i < je[v].size(); ++i)
        {
            const Ton& t = je[v][i];
            if (!t.steht) continue;
            ++steht;
            if (std::abs(cent(t.hz, zieltonHz(s, tasten[i / 3]))) <= 10.0) ++treffen;
            const Ton& b = je[0][i];
            if (b.steht)
            {
                maxGegen = std::max(maxGegen, std::abs(cent(t.hz, b.hz)));
                dbMin = std::min(dbMin, t.db - b.db);
                dbMax = std::max(dbMax, t.db - b.db);
                d20Min = std::min(d20Min, t.dbUnter20k - b.dbUnter20k);
                d20Max = std::max(d20Max, t.dbUnter20k - b.dbUnter20k);
            }
        }
        std::printf("## %s (K = %.4f MOhm, D = %.4f MOhm, %.1f s)\n", x.name, k / 1e6, vb->impedanz.durchgriff() / 1e6, sek);
        std::printf("steht %d / %zu, ±10 Cent %d, groesste Abweichung von 48 kHz %.1f Cent, Pegel %+.2f … %+.2f dB, bis 20 kHz %+.2f … %+.2f dB\n", steht,
                    je[v].size(), treffen, maxGegen, dbMin, dbMax, d20Min, d20Max);
        for (std::size_t i = 0; i < je[v].size(); ++i)
        {
            const Ton& t = je[v][i];
            const Ton& b = je[0][i];
            const bool anders = t.steht != b.steht || (t.steht && b.steht && std::abs(cent(t.hz, b.hz)) > 5.0) ||
                                (t.steht && b.steht && std::abs(t.db - b.db) > 1.0);
            if (!anders || v == 0) continue;
            std::printf("- Taste %d, Staerke %zu: %s %+.1f Cent / %.1f dB / bis 20 kHz %.1f dB (48 kHz: %s %+.1f Cent / %.1f dB / %.1f dB)\n", tasten[i / 3],
                        i % 3, t.steht ? "steht" : "steht nicht", t.hz > 0 ? cent(t.hz, zieltonHz(s, tasten[i / 3])) : 0.0, t.db, t.dbUnter20k,
                        b.steht ? "steht" : "steht nicht", b.hz > 0 ? cent(b.hz, zieltonHz(s, tasten[i / 3])) : 0.0, b.db, b.dbUnter20k);
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
