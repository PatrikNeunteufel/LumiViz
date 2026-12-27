// Wie viel ganze Laufzeit N neben Verlust, Kette und Glied bleibt - der Platz fuer die Strecke Bogen-Steg.
#include "tafel.hpp"

#include <cmath>
#include <cstdio>

int main(int, char** v)
{
    std::printf("%-9s %5s | %6s %4s %6s | je Lage: N / Umlauf in Takten, beta_max = N / Umlauf\n", "Saite", "c m/s", "T/mm", "Nmin", "x_max");
    for (const Saite& x : liesTafel(v[1]))
    {
        const double c = std::sqrt(x.s.tension / x.s.mass);
        const double jeMm = 2e-3 / c * rt::kRate;
        int nMin = 1 << 20;
        std::string zeile;
        for (int l = 0; l <= x.t.frets; ++l)
        {
            const auto f = rt::filterAt(x.t, x.s, l);
            if (!f) { zeile += " passt nicht"; continue; }
            nMin = std::min(nMin, f->delayWhole);
            if (l % 6 == 0 || l == x.t.frets)
            {
                const double u = rt::kRate / rt::fundamentalOfString(x.s, x.t.scaleLength * std::exp2(-l / 12.0));
                char b[64];
                std::snprintf(b, sizeof b, "  %d: %d/%.0f=%.2f", l, f->delayWhole, u, f->delayWhole / u);
                zeile += b;
            }
        }
        std::printf("%-9s %5.0f | %6.3f %4d %4.0fmm |%s\n", x.name.c_str(), c, jeMm, nMin, (nMin - 1) / jeMm, zeile.c_str());
    }
}
