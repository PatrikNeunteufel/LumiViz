/**
 * Probe (S274, Wächter LP3 a): wie schnell spricht jede Taste des Alphorns (Kern heute) über den Weg der App an
 * (`rechneBlechTon` aus den gestimmten Kurven, Tonbeginn nach LR16 a)? Je Naturton bei Expression 0 / 0,5 / 1: der Pegel
 * des Ausgangs je 100 ms über 6 s (dB gegen den Mittelwert der letzten Sekunde) und die Zeit bis −6 dB / −1 dB davon.
 * Anlass: LP3 a misst mit 500 ms langen Tönen eine Spanne von 35 LU (Taste 42 −46 LUFS, 54 −34, 66 −13, 72 −21, 81 −11).
 * Aufruf: alphorn_ansprache <blech_ic heute>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const BlechSpiel s = spielAus(gestimmteWerte(argv[1]));
    std::vector<int> tasten;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
        if (spielbar(s, n)) tasten.push_back(n);
    const std::vector<double> ex = {0.0, 0.5, 1.0};
    struct Ergebnis
    {
        std::vector<double> db;
        double t6 = -1.0, t1 = -1.0;
    };
    std::vector<Ergebnis> e(tasten.size() * ex.size());
    parallelJe(e.size(), [&](std::size_t i) {
        const int note = tasten[i / ex.size()];
        BlechAnschlag a;
        a.kette = {{0.0, note, zieltonHz(s, note)}};
        a.expression = ex[i % ex.size()];
        a.haltenS = 7.0;
        a.rate = 48000;
        std::vector<float> t;
        rechneBlechTon(s, a, t, 6 * 48000);
        const std::size_t block = 4800;
        std::vector<double> p;
        for (std::size_t b = 0; (b + 1) * block <= t.size(); ++b)
        {
            double q = 0.0;
            for (std::size_t k = b * block; k < (b + 1) * block; ++k) q += static_cast<double>(t[k]) * t[k];
            p.push_back(q / block + 1e-30);
        }
        double end = 0.0;
        for (std::size_t b = p.size() - 10; b < p.size(); ++b) end += p[b];
        end /= 10.0;
        for (std::size_t b = 0; b < p.size(); ++b)
        {
            const double d = 10.0 * std::log10(p[b] / end);
            e[i].db.push_back(d);
            if (e[i].t6 < 0.0 && d > -6.0) e[i].t6 = 0.1 * (b + 1);
            if (e[i].t1 < 0.0 && d > -1.0) e[i].t1 = 0.1 * (b + 1);
        }
    });
    std::printf("| Taste | n | Expression | bis −6 dB s | bis −1 dB s | dB nach 0,1 / 0,2 / 0,3 / 0,5 / 1 / 2 s |\n|---|---|---|---|---|---|\n");
    for (std::size_t i = 0; i < e.size(); ++i)
    {
        const int note = tasten[i / ex.size()];
        const int n = static_cast<int>(std::lround(zieltonHz(s, note) / 46.249302838954));
        const auto& d = e[i].db;
        std::printf("| %d | %d | %.1f | %.1f | %.1f | %.0f / %.0f / %.0f / %.0f / %.0f / %.0f |\n", note, n, ex[i % ex.size()], e[i].t6, e[i].t1, d[0], d[1],
                    d[2], d[4], d[9], d[19]);
    }
    return 0;
}
