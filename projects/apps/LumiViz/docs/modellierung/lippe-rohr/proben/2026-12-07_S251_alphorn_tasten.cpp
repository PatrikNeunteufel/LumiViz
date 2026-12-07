// S251, 34m-6 Punkt (6): die Naturtoene des Alphorns auf ihren Tasten (LR4 a).
//  1. Tafel: Naturton n -> naechste Taste, Abstand der Naturstimmung (n * Fis1) von der Taste, Zusammenstoesse.
//  2. Je Naturton an der Bohrung nach §4.1 der Herleitung S250 (Lippe T nach LR9 a): das Tal (kleinste Schwelle), der
//     Bereich des Tons, in dem der Naturton bei seiner Lippenfrequenz zuerst anspricht, und die Schwelle, wenn die Lippe
//     den Ton an der Schwelle auf n * Fis1 stellt.
//  3. Gegen aussen: die gemessenen Spieltoene aus Marcinno u. a. 2026 Tab. 1, Horn 3, Naturtoene 4-10.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [T|P|D|M]
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

namespace
{

const char* kNamen[12] = {"C", "Cis", "D", "Dis", "E", "F", "Fis", "G", "Gis", "A", "B", "H"};

struct Punkt
{
    double fl, pm, hz;
    bool zuerst;
};

void tasten(const Lippe& l)
{
    std::printf("######## Lippe %s\n", l.name);
    std::printf("\n== 1. Tafel: Naturton -> Taste (Fis1 = Taste 30 = %.3f Hz)\n", kFis);
    std::printf("    n   n*Fis Hz   Taste (genau)  Taste  Name   Naturstimmung gg. Taste Cent\n");
    int vorige = -1;
    for (int n = 1; n <= 24; ++n)
    {
        const double genau = 30.0 + 12.0 * std::log2(static_cast<double>(n));
        const int taste = static_cast<int>(std::lround(genau));
        std::printf("   %2d   %7.2f     %6.2f       %3d   %-3s%d    %+5.0f%s\n", n, n * kFis, genau, taste, kNamen[taste % 12], taste / 12 - 1,
                    100.0 * (genau - taste), taste == vorige ? "   <- dieselbe Taste wie der Naturton davor" : "");
        vorige = taste;
    }

    // Bohrung wie in S250 gestreckt (Median des Tons im Tal an 3-12 auf n * Fis1)
    double lo = 1.0, hi = 1.25;
    for (int i = 0; i < 14; ++i)
    {
        const double m = 0.5 * (lo + hi);
        const Bohrung b = alphorn(m);
        const Raster r = rasterAus([&](double f) { return eingangsImpedanz(b, f); }, 700.0);
        if (medianTon(r, l) > 0.0)
            lo = m;
        else
            hi = m;
    }
    const double s = 0.5 * (lo + hi);
    const Bohrung b = alphorn(s);
    const Raster genau = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
    std::printf("\n== 2. Bohrung gestreckt um %.4f, %.3f m ohne Mundstueck; Analyse an der genauen Impedanz\n", s, laenge(b) - 0.100);

    // je Naturton alle Punkte (f_L, Schwelle, Ton), feines Raster der Lippenfrequenz
    const std::size_t zahl = std::min<std::size_t>(20, genau.spitzen.size());
    std::vector<std::vector<Punkt>> je(zahl);
    std::vector<Schwelle> alle;
    for (double fl = 25.0; fl < 1000.0; fl *= 1.001)
    {
        alle.clear();
        const Schwelle beste = schwelle(genau, l, fl, &alle);
        std::vector<Punkt> hier(zahl, Punkt{0, 0, 0, false});
        for (const Schwelle& x : alle)
        {
            std::size_t n = 0;
            while (n + 1 < genau.spitzen.size() && genau.spitzen[n + 1] < x.hz) ++n;
            if (genau.spitzen[n] > x.hz || n >= zahl) continue;
            if (hier[n].pm == 0.0 || x.pm < hier[n].pm) hier[n] = {fl, x.pm, x.hz, x.pm <= beste.pm * (1.0 + 1e-12)};
        }
        for (std::size_t n = 0; n < zahl; ++n)
            if (hier[n].pm > 0.0) je[n].push_back(hier[n]);
    }

    std::printf("    n  Taste | Tal: P Pa  f_L Hz  Ton Cent | zuerst im Bereich des Tons Cent | Ton auf n*Fis: P Pa  f_L Hz  P / Tal  zuerst | "
                "Ton auf der Taste: P Pa  P / Tal  zuerst\n");
    std::printf("   (Ton Cent gegen n * Fis1)\n");
    for (std::size_t n = 0; n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        const double genauTaste = 30.0 + 12.0 * std::log2(n + 1.0);
        const int taste = static_cast<int>(std::lround(genauTaste));
        const double tasteHz = 440.0 * std::exp2((taste - 69) / 12.0);
        const auto cent = [&](double hz) { return 1200.0 * std::log2(hz / ziel); };
        // Tal unter den Punkten, an denen der Naturton zuerst anspricht
        const Punkt* tal = nullptr;
        double von = 1e9, bis = -1e9;
        for (const Punkt& p : je[n])
        {
            if (!p.zuerst) continue;
            if (!tal || p.pm < tal->pm) tal = &p;
            von = std::min(von, cent(p.hz));
            bis = std::max(bis, cent(p.hz));
        }
        std::printf("   %2zu   %3d  |", n + 1, taste);
        if (!tal)
        {
            std::printf(" spricht bei keiner Lippenfrequenz zuerst an\n");
            continue;
        }
        std::printf(" %7.0f  %6.1f   %+5.0f   |        %+5.0f … %+5.0f          |", tal->pm, tal->fl, cent(tal->hz), von, bis);
        // die kleinste Schwelle unter allen Stellen, an denen der Ton an der Schwelle `hz` trifft (nur zwischen
        // Nachbarn im Raster der Lippenfrequenz auf demselben Ast: der Ton springt dort nicht)
        const auto beiTon = [&](double hz) {
            double pmBest = 0.0, flBest = 0.0;
            bool zuerst = false;
            for (std::size_t i = 0; i + 1 < je[n].size(); ++i)
            {
                const Punkt &a = je[n][i], &c = je[n][i + 1];
                if (c.fl > a.fl * 1.0015) continue;                         // Luecke im Raster
                if (std::abs(1200.0 * std::log2(c.hz / a.hz)) > 3.0) continue;  // Sprung auf einen anderen Ast
                if ((a.hz - hz) * (c.hz - hz) > 0.0) continue;
                const double t = (hz - a.hz) / (c.hz - a.hz);
                const double pm = a.pm + t * (c.pm - a.pm);
                if (pmBest == 0.0 || pm < pmBest)
                {
                    pmBest = pm;
                    flBest = a.fl + t * (c.fl - a.fl);
                    zuerst = a.zuerst && c.zuerst;
                }
            }
            if (pmBest > 0.0)
                std::printf("       %7.0f  %6.1f   %5.2f    %s   |", pmBest, flBest, pmBest / tal->pm, zuerst ? "ja  " : "nein");
            else
                std::printf("       nicht erreichbar                |");
        };
        beiTon(ziel);
        beiTon(tasteHz);
        std::printf("\n");
    }

    std::printf("\n== 3. Gegen die gemessenen Spieltoene, Marcinno u. a. 2026 Tab. 1 (S. 10), Horn 3\n");
    const double gemessen[] = {185.00, 234.00, 278.00, 330.50, 371.00, 417.00, 454.00};
    std::printf("    n  gemessen Hz  gg. n*Fis Cent | Tal des Modells gg. n*Fis Cent | Modell - Messung Cent | Messung im Bereich 'zuerst'\n");
    for (int n = 4; n <= 10; ++n)
    {
        const double ziel = n * kFis, m = gemessen[n - 4];
        const Punkt* tal = nullptr;
        double von = 1e9, bis = -1e9;
        for (const Punkt& p : je[n - 1])
        {
            if (!p.zuerst) continue;
            if (!tal || p.pm < tal->pm) tal = &p;
            von = std::min(von, p.hz);
            bis = std::max(bis, p.hz);
        }
        const double cm = 1200.0 * std::log2(m / ziel), ct = tal ? 1200.0 * std::log2(tal->hz / ziel) : 0.0;
        std::printf("   %2d    %6.2f       %+5.0f      |           %+5.0f              |        %+5.0f          | %s\n", n, m, cm, ct, ct - cm,
                    m >= von && m <= bis ? "ja" : "nein");
    }

    // 4. Zeitschritt am modalen Resonator (Gewichte nicht negativ, Frequenzen nachgefuehrt wie S250 §4.2): der Ton ueber
    //    der Schwelle. Lippenfrequenz am Tal und am oberen Rand des Bereichs 'zuerst', Blasdruck 1,2 / 2 / 4 mal Schwelle.
    std::printf("\n== 4. Zeitschritt am modalen Resonator: Ton ueber der Schwelle (Cent gegen n * Fis1; Kessel Spitze-Spitze / Blasdruck)\n");
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::vector<ImpedanzMode> basis = roh, fit = passeAn(roh, b, roh.back().hz + 30.0);
    for (int it = 0; it < 3; ++it)
    {
        const Raster rr = rasterAus([&](double f) { return modal(fit, f); });
        for (std::size_t n = 0; n < basis.size() && n < genau.spitzen.size(); ++n)
        {
            std::size_t naechste = 0;
            for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                if (std::abs(rr.spitzen[i] - genau.spitzen[n]) < std::abs(rr.spitzen[naechste] - genau.spitzen[n])) naechste = i;
            basis[n].hz *= genau.spitzen[n] / rr.spitzen[naechste];
        }
        fit = passeAn(basis, b, roh.back().hz + 30.0);
    }
    const double dauer = 12.0;
    const auto tonAus = [&](const std::vector<double>& k, double hz) {
        const double e = dauer;
        for (int i = 0; i < 3; ++i) hz += std::arg(amplitude(k, hz, e - 0.5, e - 0.3) / amplitude(k, hz, e - 0.6, e - 0.4)) / (2.0 * kPi * 0.1);
        for (int i = 0; i < 2; ++i) hz += std::arg(amplitude(k, hz, e - 0.3, e) / amplitude(k, hz, e - 0.6, e - 0.3)) / (2.0 * kPi * 0.3);
        return hz;
    };
    std::printf("   Lauf %.0f s, gemessen in den letzten 0,6 s; je Blasdruck: klingender Naturton, Ton Cent gegen dessen Reihe, Hub, "
                "Zeit bis zum halben Hub\n", dauer);
    std::printf("   Ort der Lippenfrequenz: Tal = kleinste Schwelle; Ziel = der Ton an der Schwelle liegt auf n * Fis1\n");
    std::printf("    n   f_L Hz (Ort)        Schwelle Pa |  1,2 x                  |  1,5 x                  |  2 x                    |  3 x     "
                "               |  4 x\n");
    for (std::size_t n = 0; n < 16 && n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        const Punkt* tal = nullptr;
        for (const Punkt& p : je[n])
            if (p.zuerst && (!tal || p.pm < tal->pm)) tal = &p;
        if (!tal) continue;
        // die Stelle 'Ton auf n * Fis1' unter den Punkten, an denen der Naturton zuerst anspricht (kleinste Schwelle)
        Punkt aufZiel{0, 0, 0, false};
        for (std::size_t i = 0; i + 1 < je[n].size(); ++i)
        {
            const Punkt &a = je[n][i], &c = je[n][i + 1];
            if (!a.zuerst || !c.zuerst || c.fl > a.fl * 1.0015 || (a.hz - ziel) * (c.hz - ziel) > 0.0) continue;
            const double t = (ziel - a.hz) / (c.hz - a.hz);
            const double pm = a.pm + t * (c.pm - a.pm);
            if (aufZiel.pm == 0.0 || pm < aufZiel.pm) aufZiel = {a.fl + t * (c.fl - a.fl), pm, ziel, true};
        }
        for (const Punkt* ort : {tal, static_cast<const Punkt*>(&aufZiel)})
        {
            if (ort->pm <= 0.0) continue;
            std::printf("   %2zu   %6.1f (%s, %+4.0f)  %7.0f   |", n + 1, ort->fl, ort == tal ? "Tal " : "Ziel", 1200.0 * std::log2(ort->hz / ziel), ort->pm);
            for (const double mal : {1.2, 1.5, 2.0, 3.0, 4.0})
            {
                std::vector<double> k;
                if (!lauf(fit, l, ort->fl, mal * ort->pm, 0.1, dauer, k))
                {
                    std::printf("  nicht endlich          |");
                    continue;
                }
                const Fenster f = miss(k, dauer - 0.6, dauer);
                const double hub = f.spitzeSpitze / (mal * ort->pm);
                if (hub < 0.02)
                {
                    std::printf("  kein Ton  (Hub %6.4f)  |", hub);
                    continue;
                }
                // der klingende Naturton: die staerkste Linie 30-1000 Hz, zugeordnet der Spitze darunter (wie in der Analyse)
                double staerkste = 0.0, hzWer = 0.0;
                for (double hz = 30.0; hz <= 1000.0; hz += 1.0)
                {
                    const double a = std::abs(amplitude(k, hz, dauer - 0.6, dauer));
                    if (a > staerkste)
                    {
                        staerkste = a;
                        hzWer = hz;
                    }
                }
                const double hz = tonAus(k, hzWer);
                std::size_t wer = 0;
                while (wer + 1 < genau.spitzen.size() && genau.spitzen[wer + 1] < hz) ++wer;
                // Zeit bis zum halben Hub (Spitze-Spitze in Fenstern von 50 ms)
                double halb = -1.0;
                for (double t = 0.1; t + 0.05 <= dauer && halb < 0.0; t += 0.05)
                    if (miss(k, t, t + 0.05).spitzeSpitze >= 0.5 * f.spitzeSpitze) halb = t;
                std::printf("  %2zu %+4.0f  %4.2f  %5.2f s  |", wer + 1, 1200.0 * std::log2(hz / ((wer + 1.0) * kFis)), hub, halb);
            }
            std::printf("\n");
        }
    }

    // 5. Naturtoene 6-10: fuenf Lippenfrequenzen quer durch den Bereich 'zuerst' (nach dem Ton an der Schwelle), Blasdruck
    //    1,5 / 2 / 3 / 4 / 6 mal die Schwelle dieser Lippenfrequenz
    std::printf("\n== 5. Naturtoene 6-10 quer durch den Bereich 'zuerst': klingender Naturton, Ton Cent, Hub, Zeit bis zum halben Hub\n");
    std::printf("    n   f_L Hz (Ton an der Schwelle)  Schwelle Pa |  1,5 x                  |  2 x                    |  3 x                    |  4 x     "
                "               |  6 x\n");
    for (std::size_t n = 5; n < 10 && n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        std::vector<Punkt> erst;
        for (const Punkt& p : je[n])
            if (p.zuerst) erst.push_back(p);
        if (erst.empty()) continue;
        std::sort(erst.begin(), erst.end(), [](const Punkt& a, const Punkt& c) { return a.hz < c.hz; });
        for (int q = 0; q < 5; ++q)
        {
            const Punkt& ort = erst[static_cast<std::size_t>((0.05 + 0.225 * q) * static_cast<double>(erst.size() - 1))];
            std::printf("   %2zu   %6.1f (%+4.0f)               %7.0f   |", n + 1, ort.fl, 1200.0 * std::log2(ort.hz / ziel), ort.pm);
            for (const double mal : {1.5, 2.0, 3.0, 4.0, 6.0})
            {
                std::vector<double> k;
                if (!lauf(fit, l, ort.fl, mal * ort.pm, 0.1, dauer, k))
                {
                    std::printf("  nicht endlich          |");
                    continue;
                }
                const Fenster f = miss(k, dauer - 0.6, dauer);
                const double hub = f.spitzeSpitze / (mal * ort.pm);
                if (hub < 0.02)
                {
                    std::printf("  kein Ton  (Hub %6.4f)  |", hub);
                    continue;
                }
                double staerkste = 0.0, hzWer = 0.0;
                for (double hz = 30.0; hz <= 1000.0; hz += 1.0)
                {
                    const double a = std::abs(amplitude(k, hz, dauer - 0.6, dauer));
                    if (a > staerkste)
                    {
                        staerkste = a;
                        hzWer = hz;
                    }
                }
                const double hz = tonAus(k, hzWer);
                std::size_t wer = 0;
                while (wer + 1 < genau.spitzen.size() && genau.spitzen[wer + 1] < hz) ++wer;
                double halb = -1.0;
                for (double t = 0.1; t + 0.05 <= dauer && halb < 0.0; t += 0.05)
                    if (miss(k, t, t + 0.05).spitzeSpitze >= 0.5 * f.spitzeSpitze) halb = t;
                std::printf("  %2zu %+4.0f  %4.2f  %5.2f s  |", wer + 1, 1200.0 * std::log2(hz / ((wer + 1.0) * kFis)), hub, halb);
            }
            std::printf("\n");
        }
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const char w = argc > 1 ? argv[1][0] : 'T';
    tasten(w == 'P' ? kP : w == 'D' ? kD : w == 'M' ? kM : kT);
    return 0;
}
