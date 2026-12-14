/**
 * Probe (S275, Befund K1): schwingt die Lippe im Dauerton periodisch? Patrik hoerte an der hohen Trompete im ff „drei Toene
 * gleichzeitig“; an der Hoerliste `blech_34m` lagen bei `trumpet_80_a0` 8,4 dB der Energie neben den Teiltoenen (Nebentoene
 * ±66 Hz). Der Stimmer prueft „steht“ nur am Hub des Kessels (`messeLauf`), nicht die Periodizitaet.
 *
 * Je Instrument (Posaune, Trompete, Alphorn aus `werte/blech_ic.txt`), je spielbarer Taste und Staerke pp / mf / ff
 * (Expression 0 / 0,5 / 1) der Ton ueber den Weg der App (`rechneBlechTon`, Tonbeginn nach LR16 a), 3 s; gemessen an der
 * letzten Sekunde: Tonhoehe gegen den Zielton (Cent) und der Anteil der Energie neben den Teiltoenen (dB; Hann, Teiltoene
 * ±max(2 % f0, 4 Hz) um k · f0 mit dem gemessenen f0, ab 30 Hz).
 * Aufruf: blech_periodisch <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentCore/Fft.hpp"

using namespace probe;

namespace
{

struct Ergebnis
{
    double cent = 0.0, neben = 0.0, hz = 0.0;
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
    const lumi::messung::Tonhoehe th = lumi::messung::tonhoehe(stueck, rate, 0.5 * ziel, 2.0 * ziel);
    std::vector<double> hz;
    for (const double f : th.hz)
        if (f > 0.0) hz.push_back(f);
    if (hz.size() * 2 < th.hz.size()) return r;
    std::sort(hz.begin(), hz.end());
    r.hz = hz[hz.size() / 2];
    r.cent = cent(r.hz, ziel);
    r.ton = true;
    // Spektrum der letzten Sekunde (Hann), 1 Hz je Kanal
    const std::size_t n = stueck.size();
    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = stueck[i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> X(n / 2 + 1);
    fft().vorwaerts(x, X);
    const double breite = std::max(0.02 * r.hz, 4.0);
    double eT = 0.0, eN = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * rate / static_cast<double>(n);
        const double e = std::norm(X[k]);
        const double h = std::round(f / r.hz);
        (h >= 1.0 && std::abs(f - h * r.hz) <= breite ? eT : eN) += e;
    }
    r.neben = 10.0 * std::log10(eN / std::max(eT, 1e-300) + 1e-30);
    return r;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    for (const char* name : {"trumpet", "trombone", "alphorn"})
    {
        const Werte w = gestimmteWerte(argv[1], name);
        const BlechSpiel s = spielAus(w);
        std::vector<int> noten;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
            if (spielbar(s, n)) noten.push_back(n);
        const double ex[3] = {0.0, 0.5, 1.0};
        std::vector<Ergebnis> e(noten.size() * 3);
        parallelJe(e.size(), [&](std::size_t i) { e[i] = miss(s, noten[i / 3], ex[i % 3]); });
        std::printf("\n## %s — Taste: Cent / neben den Teiltoenen (dB) je pp, mf, ff\n", name);
        int schlecht[3] = {0, 0, 0};
        for (std::size_t j = 0; j < noten.size(); ++j)
        {
            std::printf("%3d", noten[j]);
            for (int k = 0; k < 3; ++k)
            {
                const Ergebnis& r = e[j * 3 + static_cast<std::size_t>(k)];
                if (!r.ton)
                    std::printf("  |   stumm      ");
                else
                    std::printf("  | %+6.1f %6.1f%s", r.cent, r.neben, r.neben > -30.0 ? " *" : "  ");
                if (!r.ton || r.neben > -30.0) ++schlecht[k];
            }
            std::printf("\n");
        }
        std::printf("Tasten mit mehr als -30 dB neben den Teiltoenen oder stumm: pp %d, mf %d, ff %d von %zu\n", schlecht[0],
                    schlecht[1], schlecht[2], noten.size());
    }
    return 0;
}
