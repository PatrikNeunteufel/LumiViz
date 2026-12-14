/**
 * Probe K1-1 a (S275), Teil 5: zwei Groessen des Modells gegen Messungen (Weg C, 3 s, letzte Sekunde).
 * (a) Stossabstand x_s = ρc³/(β · max dp⁺/dt) aus der hinlaufenden Welle am Eingang des Zylinders, Posaune B♭2, F3, B♭3,
 *     D4 bei pp / mf / ff — gegen Thompson & Strong 2001 Tab. I (aus dem gemessenen Mundstueckdruck; lauteste Stufe
 *     0,90 / 1,5 / 1,5 / 1,6 m, Laenge der Posaune 2,72 m). β = 1,2 wie dort.
 * (b) Mittlerer Fluss der Lippe (Luftverbrauch) und Blasdruck, Trompete B♭3 (58) und B♭5 (82) bei pp / mf / ff — gegen
 *     Fréour, Caussé & Cossette 2010 (B♭3 135 / 460 / 626 ml/s bei 1,27 / 2,63 / 2,67 kPa; B♭5 28 / 124 / 214 ml/s bei
 *     5,22 / 7,75 / 9,07 kPa); dazu alle Tasten: Fluss je Staerke (fuer die Spur Atem).
 * Aufruf: k1_gegen_messung <blech_ic.txt> [threads]
 */
#include "2026-12-14_S275_k1_schleife.hpp"

using namespace k1;

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    setzePoolHoechstens(argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 6);
    constexpr int rate = 48000;
    const double staerken[3] = {0.0, 0.5, 1.0};
    for (const std::string name : {"trombone", "trumpet"})
    {
        const BlechSpiel s = spielAus(gestimmteWerte(argv[1], name));
        const Satz satz = satzBei(s, rate);
        std::vector<int> noten;
        for (const Taste& t : s.tasten) noten.push_back(t.note);
        std::vector<Lauf2> l(noten.size() * 3);
        std::vector<Stelle> st(noten.size() * 3);
        parallelJe(l.size(), [&](std::size_t i) {
            st[i] = stelle(s, noten[i / 3], staerken[i % 3]);
            l[i] = rechne2(s, satz, noten[i / 3], st[i].lippe, st[i].zusatz, st[i].druck, st[i].anfang, 3.0, Stoss::HuelleBlampSteil);
            l[i].aus.clear();
            l[i].y.clear();
            l[i].kessel.clear();
        });
        std::printf("\n# %s — Taste | je pp, mf, ff: Blasdruck kPa, Fluss ml/s, max dp+/dt 1e6 Pa/s, Stossabstand m (beta 1,2), Stoesse je s\n", name.c_str());
        for (std::size_t t = 0; t < noten.size(); ++t)
        {
            std::printf("%3d (%6.1f Hz)", noten[t], zieltonHz(s, noten[t]));
            for (int e = 0; e < 3; ++e)
            {
                const Lauf2& x = l[t * 3 + static_cast<std::size_t>(e)];
                const double xs = 1.2041 * 343.2 * 343.2 * 343.2 / (1.2 * std::max(1.0, x.steilMax));
                std::printf(" | %5.2f %6.0f %6.1f %6.2f %5.0f", 1e-3 * st[t * 3 + static_cast<std::size_t>(e)].druck, 1e6 * x.flussMittel, 1e-6 * x.steilMax, xs,
                            static_cast<double>(x.stoesse) / 3.0);
            }
            std::printf("\n");
        }
    }
    return 0;
}
