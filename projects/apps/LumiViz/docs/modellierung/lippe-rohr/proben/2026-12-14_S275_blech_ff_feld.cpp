/**
 * Probe (S275, Befund K1): gibt es im ff eine periodische Stelle? Je Taste (Trompete 60, 68, 74, 80; Posaune 41, 62, 72)
 * die ff-Lippe (`lipRatioFf`) von 0,90 bis 1,10 der gestimmten in Schritten von 0,01 und der Blasdruck bei e = 1
 * (`ffFaktor`, Vielfache der Schwelle; heute 3,4 nach LR14 a) 3,4 / 3,0 / 2,6 / 2,2 / 1,8. Je Punkt der Ton ueber den Weg
 * der App (3 s, Expression 1), gemessen wie `2026-12-14_S275_blech_periodisch.cpp`: Cent gegen den Zielton und Energie
 * neben den Teiltoenen (dB). Ausgabe je Taste eine Tafel: Zeilen Druck, Spalten Lippe; „.“ = periodisch (≤ −40 dB) und
 * ±10 Cent, „o“ = periodisch, aber neben dem Ton, „x“ = nicht periodisch, „-“ = stumm; dazu je Druck die beste Stelle.
 * Aufruf: blech_ff_feld <blech_ic.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include "InstrumentCore/Fft.hpp"

#include <complex>

using namespace probe;

namespace
{

struct Ergebnis
{
    double cent = 0.0, neben = 0.0, dbfs = -300.0;
    bool ton = false;
};

Ergebnis miss(const BlechSpiel& s, int note)
{
    constexpr int rate = 48000;
    constexpr double dauer = 3.0;
    const double ziel = zieltonHz(s, note);
    BlechAnschlag a;
    a.kette = {{0.0, note, ziel}};
    a.expression = 1.0;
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
    double eT = 0.0, eN = 0.0;
    for (std::size_t k = 30; k < n / 2; ++k)
    {
        const double f = static_cast<double>(k) * rate / static_cast<double>(n);
        const double h = std::round(f / f0);
        (h >= 1.0 && std::abs(f - h * f0) <= breite ? eT : eN) += std::norm(X[k]);
    }
    r.neben = 10.0 * std::log10(eN / std::max(eT, 1e-300) + 1e-30);
    return r;
}

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const std::vector<std::pair<std::string, std::vector<int>>> faelle = {{"trumpet", {60, 68, 74, 80}}, {"trombone", {41, 62, 72}}};
    const std::vector<double> drucke = {3.4, 3.0, 2.6, 2.2, 1.8};
    std::vector<double> faktoren;
    for (int k = -10; k <= 10; ++k) faktoren.push_back(1.0 + 0.01 * k);
    for (const auto& [name, noten] : faelle)
    {
        const Werte w0 = gestimmteWerte(argv[1], name);
        const Kurve laut = std::get<Kurve>(*w0.finde(std::string(kLippeLaut)));
        for (const int note : noten)
        {
            std::vector<Ergebnis> e(drucke.size() * faktoren.size());
            parallelJe(e.size(), [&](std::size_t i) {
                Werte w = w0;
                Kurve k = laut;
                bool gefunden = false;
                for (NotenWert& p : k.punkte)
                    if (p.note == note)
                    {
                        p.wert *= faktoren[i % faktoren.size()];
                        gefunden = true;
                    }
                if (!gefunden) return;
                w.setze(std::string(kLippeLaut), k);
                (void)richteWerte(kernTyp().tafel, w);
                BlechSpiel s = spielAus(w);
                s.ffFaktor = drucke[i / faktoren.size()];
                e[i] = miss(s, note);
            });
            std::printf("\n## %s Taste %d — Zeilen ffFaktor, Spalten Lippe 0,90 … 1,10 der gestimmten\n", name.c_str(), note);
            for (std::size_t d = 0; d < drucke.size(); ++d)
            {
                std::printf("%.1f  ", drucke[d]);
                std::ptrdiff_t best = -1;
                for (std::size_t f = 0; f < faktoren.size(); ++f)
                {
                    const Ergebnis& r = e[d * faktoren.size() + f];
                    const bool per = r.ton && r.neben <= -40.0;
                    std::printf("%c", !r.ton ? '-' : (per ? (std::abs(r.cent) <= 10.0 ? '.' : 'o') : 'x'));
                    if (per && std::abs(r.cent) <= 10.0)
                    {
                        const auto i = static_cast<std::ptrdiff_t>(d * faktoren.size() + f);
                        if (best < 0 || std::abs(faktoren[f] - 1.0) < std::abs(faktoren[static_cast<std::size_t>(best) % faktoren.size()] - 1.0))
                            best = i;
                    }
                }
                const Ergebnis& g = e[d * faktoren.size() + 10];
                std::printf("   gestimmt: %+5.1f Cent %6.1f dB %6.1f dBFS", g.cent, g.neben, g.dbfs);
                if (best >= 0)
                {
                    const Ergebnis& b = e[static_cast<std::size_t>(best)];
                    std::printf(" | naechste periodische: Lippe %.2f %+5.1f Cent %6.1f dB %6.1f dBFS",
                                faktoren[static_cast<std::size_t>(best) % faktoren.size()], b.cent, b.neben, b.dbfs);
                }
                std::printf("\n");
            }
        }
    }
    return 0;
}
