/**
 * Probe (S274, RT3 d im Bau): die Eingangsimpedanz des Alphorns nach LR11-2 a (`blech::alphorn()`) als Modensumme mit
 * N Polen, ohne und mit dem reellen Rest K ueber dem Band (`passeResiduenMitRest`): kleinster Realteil 10 Hz – 24 kHz
 * (Passivitaet), Spitzen 1–22 gegen die genaue Impedanz (Lage in Cent, Hoehe in %), Mittel von Re Z_d ueber dem Band.
 * Anlass: im Wachter 34m-7a mit 113 Polen und K Re Z_d = −0,65 MOhm bei 5608 Hz, Spitzen −7 … −12 %.
 * Aufruf: alphorn_rt3_passiv
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

namespace
{

struct Spitze
{
    double hz = 0.0, betrag = 0.0;
};

std::vector<Spitze> spitzenVon(const std::function<double(double)>& f, double von, double bis, std::size_t anzahl)
{
    std::vector<Spitze> s;
    const double d = 0.05;
    double y0 = f(von), y1 = f(von + d);
    for (double x = von + 2 * d; x < bis && s.size() < anzahl; x += d)
    {
        const double y2 = f(x);
        if (y1 > y0 && y1 >= y2)
        {
            const double o = 0.5 * d * (y0 - y2) / (y0 - 2 * y1 + y2);
            s.push_back({x - d + o, y1});
        }
        y0 = y1, y1 = y2;
    }
    return s;
}

/// Lesart e: statt eines festen Rests ein Hochpass K·s/(s + ω_c) = K − K·ω_c/(s + ω_c) (Realteil K·ω²/(ω² + ω_c²) ≥ 0):
/// in der abgetasteten Form K als Pol 0 und ein reeller Pol e^{−ω_c·Δt} mit Gewicht −K·ω_c/2 (impulsinvariant). Die
/// Residuen werden an Z − H angepasst; K so, dass Re Z_d ueber dem Band im Mittel `rest` ist (drei Durchgaenge).
Modensumme mitHochpass(const std::vector<UebertragungsPol>& unten, const std::function<Komplex(double)>& z, int rate, double rest, double fcHz,
                       double* kOut)
{
    const double wc = 2.0 * std::numbers::pi * fcHz;
    const auto glied = [&](double k) {
        Modensumme h;
        h.rate = rate;
        h.pol = {Komplex(0.0, 0.0), Komplex(std::exp(-wc / rate), 0.0)};
        h.gewicht = {Komplex(0.5 * k * rate, 0.0), Komplex(-0.5 * k * wc, 0.0)};
        return h;
    };
    double k = rest;
    Modensumme m;
    for (int i = 0; i < 4; ++i)
    {
        const Modensumme h = glied(k);
        m = passeResiduen(unten, [&](double f) { return z(f) - h.bei(f); }, 30.0, unten.back().hz, rate);
        for (std::size_t j = 0; j < h.pol.size(); ++j) m.pol.push_back(h.pol[j]), m.gewicht.push_back(h.gewicht[j]);
        const double ueber = mittlererRealteil([&](double f) { return m.bei(f); }, unten.back().hz + 200.0, 20000.0);
        if (i < 3)
        {
            k += rest - ueber;
            m.pol.resize(m.pol.size() - 2), m.gewicht.resize(m.gewicht.size() - 2);
        }
    }
    if (kOut) *kOut = k;
    return m;
}

}  // namespace

int main()
{
    const Luft luft;
    const Bohrung b = blech::alphorn();
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0, 0.25, luft);
    std::vector<UebertragungsPol> bank;
    for (const UebertragungsPol& p : pole)
        if (p.hz < 6000.0) bank.push_back(p);
    std::printf("Pole unter 6 kHz: %zu; Pole 110–%zu:", bank.size(), bank.size());
    for (std::size_t i = 109; i < bank.size(); ++i) std::printf(" %.1f Hz (Q %.1f)", bank[i].hz, bank[i].q);
    std::printf("\n\n");
    const auto zGenau = [&](double f) { return eingangsImpedanz(b, f, luft); };
    const std::vector<Spitze> genau = spitzenVon([&](double f) { return std::abs(zGenau(f)); }, 30.0, 1060.0, 22);
    std::printf("| Pole | bis Hz | Rest K | kleinster Re Z_d (MOhm) bei Hz | Spitzen 1–22: Cent groesster | Hoehe % kleinste / groesste | Re Z_d ueber dem Band (MOhm) |\n|---|---|---|---|---|---|---|\n");
    std::vector<std::size_t> zahlen = {32, 64, 113, bank.size()};
    for (const std::size_t n : zahlen)
        for (const bool mitRest : {false, true})
        {
            const std::vector<UebertragungsPol> unten(bank.begin(), bank.begin() + static_cast<std::ptrdiff_t>(std::min(n, bank.size())));
            Modensumme z;
            double rest = 0.0;
            if (mitRest)
            {
                rest = mittlererRealteil(zGenau, unten.back().hz, 20000.0);
                z = passeResiduenMitRest(unten, zGenau, 30.0, unten.back().hz, 48000, rest);
            }
            else
                z = passeResiduen(unten, zGenau, 30.0, unten.back().hz, 48000);
            double wo = 0.0;
            const double klein = kleinsterRealteil(z, 10.0, 24000.0, 2.0, &wo);
            const std::vector<Spitze> modal = spitzenVon([&](double f) { return std::abs(z.bei(f)); }, 30.0, 1060.0, 22);
            double cent = 0.0, hMin = 1e9, hMax = -1e9;
            for (std::size_t i = 0; i < std::min(genau.size(), modal.size()); ++i)
            {
                cent = std::max(cent, std::abs(probe::cent(modal[i].hz, genau[i].hz)));
                const double h = 100.0 * (modal[i].betrag / genau[i].betrag - 1.0);
                hMin = std::min(hMin, h), hMax = std::max(hMax, h);
            }
            const double ueber = mittlererRealteil([&](double f) { return z.bei(f); }, unten.back().hz + 200.0, 20000.0);
            std::printf("| %zu | %.0f | %s | %+.3f bei %.0f | %.2f | %+.1f / %+.1f | %.3f |\n", unten.size(), unten.back().hz,
                        mitRest ? (std::to_string(rest / 1e6).substr(0, 5) + " MOhm").c_str() : "–", klein / 1e6, wo, cent, hMin, hMax, ueber / 1e6);
            std::fflush(stdout);
        }
    // Lesart e: Hochpass mit Ecke bei der Haelfte, beim und beim Doppelten des letzten Pols
    std::printf("\n| Pole | Hochpass f_c | K (MOhm) | kleinster Re Z_d (MOhm) bei Hz | Spitzen 1–22: Cent | Hoehe %% | Re Z_d ueber dem Band | Re Z_d 30–1000 Hz Mittel, genau |\n|---|---|---|---|---|---|---|---|\n");
    for (const std::size_t n : {std::size_t{32}, std::size_t{113}, bank.size()})
        for (const double faktor : {0.5, 1.0, 2.0})
        {
            const std::vector<UebertragungsPol> unten(bank.begin(), bank.begin() + static_cast<std::ptrdiff_t>(std::min(n, bank.size())));
            const double rest = mittlererRealteil(zGenau, unten.back().hz, 20000.0);
            double k = 0.0;
            const double fc = faktor * unten.back().hz;
            const Modensumme z = mitHochpass(unten, zGenau, 48000, rest, fc, &k);
            double wo = 0.0;
            const double klein = kleinsterRealteil(z, 10.0, 24000.0, 2.0, &wo);
            const std::vector<Spitze> modal = spitzenVon([&](double f) { return std::abs(z.bei(f)); }, 30.0, 1060.0, 22);
            double cent = 0.0, hMin = 1e9, hMax = -1e9;
            for (std::size_t i = 0; i < std::min(genau.size(), modal.size()); ++i)
            {
                cent = std::max(cent, std::abs(probe::cent(modal[i].hz, genau[i].hz)));
                const double h = 100.0 * (modal[i].betrag / genau[i].betrag - 1.0);
                hMin = std::min(hMin, h), hMax = std::max(hMax, h);
            }
            const double ueber = mittlererRealteil([&](double f) { return z.bei(f); }, unten.back().hz + 200.0, 20000.0);
            const double tief = mittlererRealteil([&](double f) { return z.bei(f); }, 30.0, 1000.0, 1.0);
            const double tiefGenau = mittlererRealteil(zGenau, 30.0, 1000.0, 1.0);
            std::printf("| %zu | %.0f Hz | %.3f | %+.3f bei %.0f | %.2f | %+.1f / %+.1f | %.3f | %.3f, %.3f |\n", unten.size(), fc, k / 1e6, klein / 1e6, wo, cent,
                        hMin, hMax, ueber / 1e6, tief / 1e6, tiefGenau / 1e6);
            std::fflush(stdout);
        }
    return 0;
}
