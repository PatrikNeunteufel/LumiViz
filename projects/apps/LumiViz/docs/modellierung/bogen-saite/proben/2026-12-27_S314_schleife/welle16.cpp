// Rechenzeit des Umlauf-Filters je Saite und die Grenze der reinen Laufzeit: Gruppenlaufzeit des Umlaufs bei 20 kHz.
// Der Bogen im Abstand x braucht 2 x / c reine Laufzeit neben dem Filter.
#include "tafel.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <numbers>

int main(int, char** v)
{
    std::printf("Saite     Lage | ganze Laufzeit N, reicht fuer mm | hoechstens (Gruppenlaufzeit 20 kHz) Takte, mm | Umlauf-Filter %% Echtzeit | Daempfung Umlauf / Mode am letzten zaehlenden Teilton\n");
    for (const Saite& x : liesTafel(v[1]))
        for (const int lage : {0, 12, x.t.frets - 1})
        {
            const double L = x.t.scaleLength * std::exp2(-lage / 12.0), c = std::sqrt(x.s.tension / x.s.mass);
            const auto f = rt::filterAt(x.t, x.s, lage);
            const auto a = rt::roundTripOfString(x.s, L, 19990.0), b = rt::roundTripOfString(x.s, L, 20010.0);
            const double grenze = (b.delay - a.delay) / (2.0 * std::numbers::pi * 20.0) * rt::kRate, jeMm = 2e-3 / c * rt::kRate;
            rt::RoundTripRunner r(*f);
            double best = 1e9, y = 1.0;
            for (int l = 0; l < 3; ++l)
            {
                const auto t0 = std::chrono::steady_clock::now();
                for (int i = 0; i < 96000; ++i) y = r.step(0.999 * y + 1e-3 * (i & 1));
                best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            volatile double senke = y;
            (void)senke;
            double faktor = 1.0;
            for (int n = 1;; ++n)
            {
                const double k = n * std::numbers::pi / L, T = x.s.tension, EI = x.s.bendingStiffness;
                const double om = std::sqrt((T * k * k + EI * k * k * k * k) / x.s.mass);
                const double sg = (T * (x.s.lossInner * om + x.s.lossAir) + EI * x.s.lossBending * k * k * om) / (2.0 * (T + EI * k * k));
                const double q = (T + 2.0 * EI * k * k) / (T + EI * k * k);
                if (sg * q > 100.0 || om > 2.0 * std::numbers::pi * 20000.0) break;
                faktor = q;
            }
            std::printf("%-9s %4d | %4d %5.0f mm | %5.0f %5.0f mm | %5.2f | %.2f\n", x.name.c_str(), lage, f->delayWhole, (f->delayWhole - 1) / jeMm, grenze,
                        grenze / jeMm, 100.0 * best, faktor);
        }
}
