/**
 * Probe (Seitensitzung S273, RT1 a): der Weg fuer jede Rate am ganzen Ton (am Ausgang wie der Messfall
 * `LUMIVIZ_34M9_RATE`), gegen 48 kHz wie der Kern heute; dazu die Rechenzeit eines Tons auf einem Thread.
 *   heute: FIR 1024 Takte, Ausgang bis 20 kHz angepasst, Residuen an Z
 *   a:     FIR mit fester Dauer (1024 · Rate / 48 kHz), Ausgang bis 0,47 · Rate
 *   a+K:   dazu der Realteil ueber dem Band fest 0,509 MOhm (wie heute bei 48 kHz)
 * Aufruf: alphorn_rate_weg <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include <chrono>

using namespace probe;

struct Variante
{
    const char* name;
    int rate;
    int weg;  // 0 heute, 1 a, 2 a+K
};

int main(int argc, char** argv)
{
    const std::string datei = argc > 1 ? argv[1] : "blech_ic.txt";
    const Werte w = gestimmteWerte(datei);
    const BlechSpiel s0 = spielAus(w);
    std::vector<int> tasten;
    for (int n = s0.noteMin; n <= s0.noteMax; ++n)
        if (spielbar(s0, n)) tasten.push_back(n);
    const Luft luft;
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(ganzeBohrung(s0, 0.0), 6000.0, 0.25, luft);
    const std::vector<Variante> varianten = {
        {"48 kHz heute", 48000, 0}, {"44,1 kHz a", 44100, 1},   {"48 kHz a", 48000, 1},      {"96 kHz a", 96000, 1},
        {"192 kHz a", 192000, 1},   {"44,1 kHz a+K", 44100, 2}, {"48 kHz a+K", 48000, 2},    {"96 kHz a+K", 96000, 2},
        {"192 kHz a+K", 192000, 2},
    };
    std::printf("# Weg fuer jede Rate am Ausgang (Alphorn, gestimmt bei 48 kHz, nicht neu gestimmt)\n\n");
    std::vector<std::vector<Ton>> je(varianten.size(), std::vector<Ton>(tasten.size() * 3));
    for (std::size_t v = 0; v < varianten.size(); ++v)
    {
        const Variante& x = varianten[v];
        BlechSpiel s = spielAus(w);
        double k = 0.0;
        if (x.weg > 0)
        {
            const auto fir = static_cast<std::size_t>(std::lround(1024.0 * x.rate / 48000.0));
            std::shared_ptr<BlechVorbereitet> vb = satz(s, x.rate, x.weg == 2 ? 0.509e6 : -1.0, 0.47 * x.rate, &pole, &k, fir);
            if (x.rate == 48000)
                s.vorbereitet = vb;
            else
                setzeSatz(s, x.rate, vb);
        }
        const std::shared_ptr<const BlechVorbereitet> vb = vorbereitetBei(s, x.rate);
        // Rechenzeit: Taste 66 mf, 12 s, auf einem Thread, das Kleinere aus drei Laeufen
        double best = 1e9;
        for (int r = 0; r < 3; ++r)
        {
            const auto t0 = std::chrono::steady_clock::now();
            (void)dauerton(s, 66, 0.5, x.rate, 12.0);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        parallelJe(tasten.size() * 3, [&](std::size_t i) { je[v][i] = dauerton(s, tasten[i / 3], 0.5 * (i % 3), x.rate); });
        int steht = 0, treffen = 0;
        double maxGegen = 0.0, dbMin = 1e9, dbMax = -1e9;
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
            }
        }
        std::printf("## %s (FIR %zu, K = %.4f MOhm, D = %.4f MOhm; Rechenzeit Taste 66 mf auf einem Thread %.2f %% der Echtzeit)\n", x.name,
                    vb->ausgang.fir.size(), k / 1e6, vb->impedanz.durchgriff() / 1e6, 100.0 * best / 12.0);
        std::printf("steht %d / %zu, ±10 Cent %d, groesste Abweichung von 48 kHz heute %.1f Cent, Pegel %+.2f … %+.2f dB\n", steht, je[v].size(), treffen,
                    maxGegen, dbMin, dbMax);
        for (std::size_t i = 0; i < je[v].size(); ++i)
        {
            const Ton& t = je[v][i];
            const Ton& b = je[0][i];
            const bool anders = t.steht != b.steht || (t.steht && b.steht && (std::abs(cent(t.hz, b.hz)) > 5.0 || std::abs(t.db - b.db) > 1.0));
            if (!anders || v == 0) continue;
            std::printf("- Taste %d, Staerke %zu: %s %+.1f Cent / %.1f dB (48 kHz heute: %s %+.1f Cent / %.1f dB)\n", tasten[i / 3], i % 3,
                        t.steht ? "steht" : "steht nicht", t.hz > 0 ? cent(t.hz, zieltonHz(s, tasten[i / 3])) : 0.0, t.db, b.steht ? "steht" : "steht nicht",
                        b.hz > 0 ? cent(b.hz, zieltonHz(s, tasten[i / 3])) : 0.0, b.db);
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
