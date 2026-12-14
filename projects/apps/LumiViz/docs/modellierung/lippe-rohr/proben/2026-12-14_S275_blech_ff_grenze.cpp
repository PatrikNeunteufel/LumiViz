/**
 * Probe (S275, Befund K1): bis zu welchem Blasdruck bleibt jede Taste periodisch, und was kostet eine Grenze dort an Pegel,
 * Dynamik und Helligkeit? Je Instrument (Trompete, Posaune, Alphorn aus `werte/blech_ic.txt`) und spielbarer Taste: pp
 * (Expression 0) als Bezug, dann ff (Expression 1) mit `ffFaktor` 1,8 / 2,0 / 2,2 / 2,5 / 2,75 / 3,0 / 3,4 (die ff-Lippe wie
 * gestimmt; `blowingEnd` deckelt wie im Kern). Gemessen wie `2026-12-14_S275_blech_periodisch.cpp` an der letzten Sekunde
 * von 3 s: Cent, Energie neben den Teiltoenen (dB), Pegel (dBFS), Schwerpunkt des Spektrums in Vielfachen von f0.
 * Ausgabe je Taste: pp-Pegel und -Schwerpunkt; der groesste Faktor, bei dem der Ton periodisch (≤ −40 dB) und ±10 Cent
 * ist und alle kleineren es auch sind („Grenze“); ff − pp heute (3,4) und an der Grenze; Schwerpunkt heute und an der
 * Grenze. Zum Schluss je Instrument die Mediane.
 * Aufruf: blech_ff_grenze <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentCore/Fft.hpp"

#include <complex>

using namespace probe;

namespace
{

struct Ergebnis
{
    double cent = 0.0, neben = 0.0, dbfs = -300.0, schwer = 0.0;
    bool ton = false;
};

Ergebnis miss(const BlechSpiel& s, int note, double expression)
{
    constexpr int rate = 48000;
    constexpr double dauer = 3.0;
    const double ziel = zieltonHz(s, note);
    BlechAnschlag a;
    a.kette = {{0.0, note, ziel}};
    a.expression = expression;
    a.haltenS = dauer + 1.0;
    a.rate = rate;
    std::vector<float> t;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(dauer * rate));
    std::vector<double> stueck(t.end() - rate, t.end());
    Ergebnis r;
    double e = 0.0;
    for (const double x : stueck) e += x * x;
    r.dbfs = 10.0 * std::log10(e / static_cast<double>(stueck.size()) + 1e-30);
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, rate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size() || r.dbfs < -90.0) return r;
    std::sort(hz.begin(), hz.end());
    const double f0 = hz[hz.size() / 2];
    r.cent = cent(f0, ziel);
    r.ton = true;
    const std::size_t n = stueck.size();
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = stueck[i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().vorwaerts(x, X);
    const double breite = std::max(0.02 * f0, 4.0);
    double eT = 0.0, eN = 0.0, fe = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * rate / static_cast<double>(n);
        const double p = std::norm(X[k]);
        const double h = std::round(f / f0);
        (h >= 1.0 && std::abs(f - h * f0) <= breite ? eT : eN) += p;
        fe += f * p;
    }
    r.neben = 10.0 * std::log10(eN / std::max(eT, 1e-300) + 1e-30);
    r.schwer = fe / std::max(eT + eN, 1e-300) / f0;
    return r;
}

double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const std::vector<double> faktoren = {1.8, 2.0, 2.2, 2.5, 2.75, 3.0, 3.4};
    const std::size_t m = faktoren.size() + 1;  // 0 = pp, dann je Faktor ff
    for (const char* name : {"trumpet", "trombone", "alphorn"})
    {
        const Werte w = gestimmteWerte(argv[1], name);
        const BlechSpiel s0 = spielAus(w);
        std::vector<int> noten;
        for (int n = s0.noteMin; n <= s0.noteMax; ++n)
            if (spielbar(s0, n)) noten.push_back(n);
        std::vector<Ergebnis> e(noten.size() * m);
        parallelJe(e.size(), [&](std::size_t i) {
            BlechSpiel s = s0;
            const std::size_t j = i % m;
            if (j == 0)
                e[i] = miss(s, noten[i / m], 0.0);
            else
            {
                s.ffFaktor = faktoren[j - 1];
                e[i] = miss(s, noten[i / m], 1.0);
            }
        });
        std::printf("\n## %s — Taste | pp dBFS, Schwerpunkt | Grenze (Faktor) | ff−pp heute / an der Grenze (dB) | Schwerpunkt "
                    "ff heute / an der Grenze (· f0) | neben heute (dB)\n",
                    name);
        std::vector<double> gr, dyH, dyG, swH, swG;
        int ohne = 0;
        for (std::size_t j = 0; j < noten.size(); ++j)
        {
            const Ergebnis& pp = e[j * m];
            const Ergebnis& heute = e[j * m + m - 1];
            std::ptrdiff_t g = -1;
            for (std::size_t k = 0; k < faktoren.size(); ++k)
            {
                const Ergebnis& r = e[j * m + 1 + k];
                if (r.ton && r.neben <= -40.0 && std::abs(r.cent) <= 10.0)
                    g = static_cast<std::ptrdiff_t>(k);
                else
                    break;
            }
            std::printf("%3d | %6.1f %5.2f | ", noten[j], pp.dbfs, pp.schwer);
            if (g < 0)
            {
                ++ohne;
                std::printf(" keine | %5.1f /   —   | %5.2f /  —   | %6.1f\n", heute.dbfs - pp.dbfs, heute.schwer, heute.neben);
                continue;
            }
            const Ergebnis& b = e[j * m + 1 + static_cast<std::size_t>(g)];
            std::printf("  %4.2f | %5.1f / %5.1f | %5.2f / %5.2f | %6.1f\n", faktoren[static_cast<std::size_t>(g)], heute.dbfs - pp.dbfs,
                        b.dbfs - pp.dbfs, heute.schwer, b.schwer, heute.neben);
            gr.push_back(faktoren[static_cast<std::size_t>(g)]);
            dyH.push_back(heute.dbfs - pp.dbfs);
            dyG.push_back(b.dbfs - pp.dbfs);
            swH.push_back(heute.schwer);
            swG.push_back(b.schwer);
        }
        std::printf("Median: Grenze %.2f, ff−pp heute %.1f / an der Grenze %.1f dB, Schwerpunkt %.2f / %.2f; ohne periodische Stelle ab "
                    "1,8: %d von %zu\n",
                    median(gr), median(dyH), median(dyG), median(swH), median(swG), ohne, noten.size());
    }
    return 0;
}
