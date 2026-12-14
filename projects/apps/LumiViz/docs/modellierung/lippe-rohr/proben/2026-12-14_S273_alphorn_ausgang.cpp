/**
 * Probe (Seitensitzung S273, RT1 a): der Ausgang des modalen Resonators (Bank bis 6 kHz + FIR 1024, LR27 a) je Rate gegen
 * das Ziel `AbstrahlungJeFluss`, bis zur Nyquist-Grenze. Anpassung bis 20 kHz (wie der Kern) und bis 0,47 · Rate.
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

int main()
{
    const BlechSpiel s = baueVorgabeAlphorn();
    const Luft luft;
    const Bohrung b = ganzeBohrung(s, 0.0);
    const std::vector<UebertragungsPol> pole = poleAusUebertragung(b, 6000.0, 0.25, luft);
    std::vector<UebertragungsPol> bank;
    for (const UebertragungsPol& p : pole)
        if (p.hz < 6000.0) bank.push_back(p);
    const double fs[] = {100, 500, 1000, 2000, 4000, 8000, 12000, 16000, 19000, 20000, 21000, 22000, 23500, 26000, 30000, 35000,
                         40000, 44000, 47000, 60000, 80000, 95000};
    struct Fall
    {
        int rate;
        double bis;
        std::size_t fir;
    };
    for (const Fall f : {Fall{48000, 20000, 1024}, Fall{96000, 20000, 1024}, Fall{96000, 45000, 1024}, Fall{96000, 20000, 2048},
                         Fall{96000, 45000, 2048}, Fall{192000, 20000, 4096}})
    {
        const AbstrahlungJeFluss ziel(b, f.rate, luft);
        const Ausgangsfilter a = passeAusgang(bank, std::cref(ziel), f.fir, f.rate, f.bis);
        double maxIn = 0.0, rmsIn = 0.0;
        int n = 0;
        for (double x = 30; x <= std::min(f.bis, 20000.0); x += 5)
        {
            const double d = 20 * std::log10(std::abs(a.bei(x)) / std::abs(ziel(x)));
            maxIn = std::max(maxIn, std::abs(d));
            rmsIn += d * d;
            ++n;
        }
        // Energie des Ziels und des Filters ueber 20 kHz gegen 0–20 kHz (je Hertz gleich)
        double eZielU = 0, eFilU = 0, eZielO = 0, eFilO = 0;
        for (double x = 30; x < 0.5 * f.rate; x += 5)
        {
            const double z = std::norm(ziel(x)), y = std::norm(a.bei(x));
            (x < 20000 ? eZielU : eZielO) += z;
            (x < 20000 ? eFilU : eFilO) += y;
        }
        std::printf("## Rate %d, angepasst bis %.0f Hz, FIR %zu: Fehler 30 Hz–20 kHz hoechstens %.2f dB (rms %.3f dB); Energie ueber 20 kHz / "
                    "darunter: Ziel %+.1f dB, Filter %+.1f dB\n",
                    f.rate, f.bis, f.fir, maxIn, std::sqrt(rmsIn / n), 10 * std::log10(eZielO / eZielU + 1e-30), 10 * std::log10(eFilO / eFilU + 1e-30));
        std::printf("| f | |Ziel| dB | Filter gegen Ziel dB |\n");
        for (double x : fs)
            if (x < 0.5 * f.rate) std::printf("| %.0f | %.1f | %+.2f |\n", x, 20 * std::log10(std::abs(ziel(x))), 20 * std::log10(std::abs(a.bei(x)) / std::abs(ziel(x))));
        std::fflush(stdout);
    }
    return 0;
}
