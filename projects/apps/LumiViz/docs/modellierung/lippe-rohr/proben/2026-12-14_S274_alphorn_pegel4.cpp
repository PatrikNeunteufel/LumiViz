/**
 * Probe (S274): „Kern gegen die Analyse“ meldet am 4. Naturton des Alphorns den Pegel gegen die Uebertragung 0,68 dB am
 * 9. Teilton (Messung ueber das Fenster 1,0–1,6 s, Grenze 0,6 dB). Hier der Ausgangsfilter selbst an den Teiltoenen 1–20
 * von 185,74 Hz gegen sein Ziel `AbstrahlungJeFluss`, alt (Bohrung nach LR19 a, FIR 1024 bis 20 kHz) gegen den Kern heute.
 * Aufruf: alphorn_pegel4 <blech_ic heute> <alphorn_geometrie.txt>
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    const BlechSpiel e = spielAus(gestimmteWerte(argv[1]));
    BlechSpiel alt = e;
    {
        std::ifstream f(argv[2]);
        std::string zeile;
        alt.bohrung.eingang.abschnitte.clear();
        while (std::getline(f, zeile))
        {
            if (zeile.rfind("BOHRUNG gleichmaessig (heute", 0) != 0) continue;
            std::istringstream z(zeile.substr(zeile.find(':') + 1));
            std::string t;
            while (z >> t)
            {
                Abschnitt a;
                std::sscanf(t.c_str(), "%lf,%lf,%lf", &a.laengeM, &a.radiusEinM, &a.radiusAusM);
                alt.bohrung.eingang.abschnitte.push_back(a);
            }
        }
        alt.modalPole = 32;
        alt.vorbereitet = satz(alt, 48000, -1.0, 20000.0, nullptr, nullptr, 1024);
    }
    const double f0 = 185.740439;
    std::printf("| Teilton | Hz | alt dB | heute dB |\n|---|---|---|---|\n");
    for (int k = 1; k <= 20; ++k)
    {
        const double f = k * f0;
        const AbstrahlungJeFluss za(ganzeBohrung(alt, 0.0), 48000), ze(ganzeBohrung(e, 0.0), 48000);
        const double da = 20.0 * std::log10(std::abs(alt.vorbereitet->ausgang.bei(f)) / std::abs(za(f)));
        const double de = 20.0 * std::log10(std::abs(e.vorbereitet->ausgang.bei(f)) / std::abs(ze(f)));
        std::printf("| %d | %.1f | %+.3f | %+.3f |\n", k, f, da, de);
    }
    return 0;
}
