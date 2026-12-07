// S252, 34m-6 Haltepunkt Umfang: das Alphorn mit der Lippe D (LR15 a) an der kuerzeren Bohrung (Kegel mal 0,9933 gegen die
// Streckung an der Schwelle, 3,457 m ohne Mundstueck) — die offenen Pruefungen aus Herleitung §9.4:
//  1. Haltepunkt LR2: Modensumme gegen die genaue Impedanz an den Spitzen 1-22; Schwelle B (Modensumme) / A (genau) am Ort.
//  2. Naturtoene 5 und 6 im pp (1,25 und 1,5 S) und 14 im ff (3,4 S): feines Raster der Lippenfrequenz (0,1 %).
//  3. Ende der Kennlinie je Naturton 3-21: 4 / 5 / 6 S (hoechstens 32 kPa), 17 Lippenfrequenzen -12 … +4 % um den Ort.
//  4. Naturton 1: Hub, Fluss, Spalt, Pegel bei 1,25 … 10 S; Uebertragung bei 46 Hz gegen 185 / 370 Hz.
// laufA / miss2 wie 2026-12-07_S252_umfang_alphorn.cpp. Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [skala = 0.9933]
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

#include <cstdarg>

namespace
{

constexpr double kDauerS = 12.0, kFensterS = 0.6;

s252::Lauf laufA(const std::vector<ImpedanzMode>& moden, const Lippe& l, double lippeHz, double druckPa)
{
    const Luft luft;
    RohrKern kern(moden, kRate);
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(kDauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.ruhe(lippeHz);
    double y = 0.0, v = 0.0;
    const auto spaet = frames - static_cast<std::size_t>(kFensterS * kRate);
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double druck = druckPa * std::min(1.0, t / 0.02);
        const double vorher = kern.vorher(), d = kern.durchgriff();
        const double h = std::max(0.0, ruhe + y);
        const double ka = l.breite * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorher;
        double u = 0.0;
        if (ka > 0.0)
        {
            const double a2 = ka * ka;
            u = x >= 0.0 ? 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x)) : -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        v += dt * (dp / l.mu - wl / l.q * v - wl * wl * y);
        y += dt * v;
        kern.nachher(u);
        e.kessel[n] = vorher + d * u;
        e.fluss[n] = u;
        if (n >= spaet) e.spaltMax = std::max(e.spaltMax, h);
        if (!std::isfinite(e.kessel[n]))
        {
            e.endlich = false;
            return e;
        }
    }
    e.aussen = e.fluss;
    return e;
}

struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    bool zuerst = false;
};

struct Mess
{
    int wer = 0;
    double cent = 0.0, la = -200.0, lz = -200.0, halb = -1.0, stetig = 0.0, kmin = 0.0, hubRel = 0.0, flussLs = 0.0, spaltMm = 0.0;
    [[nodiscard]] bool steht(int n) const { return wer == n && std::abs(stetig - 1.0) < 0.03; }
};

Mess miss2(const s252::Lauf& e, double druck, const std::function<Komplex(double)>& ueb)
{
    Mess m;
    double lo = 0.0, hi = 0.0;
    const double endHub = e.endlich ? s252::hub(e.kessel, kDauerS - kFensterS, kDauerS, &lo, &hi) : 0.0;
    const double hz = e.endlich && endHub > 0.02 * druck ? s252::grundton(e.fluss) : 0.0;
    m.hubRel = endHub / druck;
    if (hz <= 0.0) return m;
    m.wer = std::max(1, static_cast<int>(std::lround(hz / kFis)));
    m.cent = 1200.0 * std::log2(hz / (m.wer * kFis));
    const s252::Schall s = s252::schall(e.aussen, hz, kDauerS - kFensterS, kDauerS, ueb);
    m.la = s.la;
    m.lz = s.lz;
    m.halb = s252::halbZeit(e.kessel, hz, endHub);
    m.stetig = endHub / std::max(1e-9, s252::hub(e.kessel, kDauerS - 3.0 * kFensterS, kDauerS - 2.0 * kFensterS));
    m.kmin = lo / 1e3;
    double u = 0.0;
    const auto a = static_cast<std::size_t>((kDauerS - kFensterS) * kRate);
    for (std::size_t i = a; i < e.fluss.size(); ++i) u += e.fluss[i];
    m.flussLs = 1e3 * u / static_cast<double>(e.fluss.size() - a);
    m.spaltMm = 1e3 * e.spaltMax;
    return m;
}

std::string f(const char* fmt, ...)
{
    char b[400];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    return b;
}

void rechne(double skala)
{
    const Lippe& l = kD;
    double lo = 1.0, hi = 1.25;
    for (int i = 0; i < 14; ++i)
    {
        const double m = 0.5 * (lo + hi);
        const Bohrung b = alphorn(m);
        const Raster r = rasterAus([&](double x) { return eingangsImpedanz(b, x); }, 700.0);
        if (medianTon(r, l) > 0.0)
            lo = m;
        else
            hi = m;
    }
    const double s0 = 0.5 * (lo + hi);
    const Bohrung b = alphorn(s0 * skala);
    const Raster genau = rasterAus([&](double x) { return eingangsImpedanz(b, x); });
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    std::vector<ImpedanzMode> basis = roh, fit = passeAn(roh, b, roh.back().hz + 30.0);
    for (int it = 0; it < 3; ++it)
    {
        const Raster rr = rasterAus([&](double x) { return modal(fit, x); });
        for (std::size_t n = 0; n < basis.size() && n < genau.spitzen.size(); ++n)
        {
            std::size_t naechste = 0;
            for (std::size_t i = 0; i < rr.spitzen.size(); ++i)
                if (std::abs(rr.spitzen[i] - genau.spitzen[n]) < std::abs(rr.spitzen[naechste] - genau.spitzen[n])) naechste = i;
            basis[n].hz *= genau.spitzen[n] / rr.spitzen[naechste];
        }
        fit = passeAn(basis, b, roh.back().hz + 30.0);
    }
    const Raster rFit = rasterAus([&](double x) { return modal(fit, x); });
    std::printf("Lippe %s\nStreckung an der Schwelle %.4f, mal %.4f = %.4f; Laenge ohne Mundstueck %.3f m; %zu Moden bis %.0f Hz; Durchgriff %.3f MOhm\n",
                l.name, s0, skala, s0 * skala, laenge(b) - 0.100, fit.size(), roh.back().hz, durchgriffAus(fit, kRate) / 1e6);

    // --- 1. Haltepunkt LR2
    std::printf("\n== 1. Haltepunkt LR2: Modensumme gegen die genaue Impedanz, Spitzen 1-22 (Grenze 5 Cent, 10 %%)\n    n  Spitze Hz   Cent   Hoehe %%\n");
    double maxCent = 0.0, maxHoehe = 0.0;
    for (std::size_t n = 0; n < 22 && n < genau.spitzen.size(); ++n)
    {
        std::size_t k = 0;
        for (std::size_t i = 0; i < rFit.spitzen.size(); ++i)
            if (std::abs(rFit.spitzen[i] - genau.spitzen[n]) < std::abs(rFit.spitzen[k] - genau.spitzen[n])) k = i;
        const double cent = 1200.0 * std::log2(rFit.spitzen[k] / genau.spitzen[n]), hoehe = 100.0 * (rFit.hoehe[k] / genau.hoehe[n] - 1.0);
        std::printf("   %2zu  %8.2f  %+5.2f   %+5.1f\n", n + 1, genau.spitzen[n], cent, hoehe);
        maxCent = std::max(maxCent, std::abs(cent));
        maxHoehe = std::max(maxHoehe, std::abs(hoehe));
    }
    std::printf("   groesste Abweichung %.2f Cent, %.1f %%\n", maxCent, maxHoehe);

    // die Orte an der Modensumme (B) wie in der Umfang-Probe
    constexpr std::size_t zahl = 22;
    std::vector<std::vector<Ort>> je(zahl);
    std::vector<Schwelle> alle;
    for (double fl = 25.0; fl < 1080.0; fl *= 1.001)
    {
        alle.clear();
        const Schwelle beste = schwelle(rFit, l, fl, &alle);
        std::vector<Ort> hier(zahl);
        for (const Schwelle& x : alle)
        {
            std::size_t n = 0;
            while (n + 1 < rFit.spitzen.size() && rFit.spitzen[n + 1] < x.hz) ++n;
            if (rFit.spitzen[n] > x.hz || n >= zahl) continue;
            if (hier[n].pm == 0.0 || x.pm < hier[n].pm) hier[n] = {fl, x.pm, x.hz, x.pm <= beste.pm * (1.0 + 1e-12)};
        }
        for (std::size_t n = 0; n < zahl; ++n)
            if (hier[n].pm > 0.0) je[n].push_back(hier[n]);
    }
    std::vector<Ort> orte(zahl);
    std::vector<bool> amZiel(zahl, false);
    std::printf("\n   Schwelle am Ort: B (Modensumme) gegen A (genaue Impedanz) bei derselben Lippenfrequenz (Grenze Faktor 1,5, 10 Cent)\n");
    std::printf("    n  Ort   f_L Hz   B: P Pa  Ton Cent gg. n*Fis |  A: P Pa   B / A   B - A Cent\n");
    double maxVerh = 0.0, minVerh = 1e9, maxDc = 0.0;
    for (std::size_t n = 0; n < zahl; ++n)
    {
        const double ziel = (n + 1.0) * kFis;
        Ort tal, aufZiel;
        for (const Ort& p : je[n])
            if (p.zuerst && (tal.pm == 0.0 || p.pm < tal.pm)) tal = p;
        for (std::size_t i = 0; i + 1 < je[n].size(); ++i)
        {
            const Ort &a = je[n][i], &c = je[n][i + 1];
            if (!a.zuerst || !c.zuerst || c.fl > a.fl * 1.0015 || (a.hz - ziel) * (c.hz - ziel) > 0.0) continue;
            const double t = (ziel - a.hz) / (c.hz - a.hz);
            const double pm = a.pm + t * (c.pm - a.pm);
            if (aufZiel.pm == 0.0 || pm < aufZiel.pm) aufZiel = {a.fl + t * (c.fl - a.fl), pm, ziel, true};
        }
        if (tal.pm <= 0.0)
        {
            std::printf("   %2zu  spricht in B bei keiner Lippenfrequenz zuerst an\n", n + 1);
            continue;
        }
        amZiel[n] = aufZiel.pm > 0.0;
        orte[n] = amZiel[n] ? aufZiel : tal;
        // A bei derselben Lippenfrequenz: die Schwelle, deren Ton zur Spitze n der genauen Impedanz gehoert
        alle.clear();
        (void)schwelle(genau, l, orte[n].fl, &alle);
        Schwelle a;
        for (const Schwelle& x : alle)
        {
            std::size_t k = 0;
            while (k + 1 < genau.spitzen.size() && genau.spitzen[k + 1] < x.hz) ++k;
            if (k == n && genau.spitzen[k] <= x.hz && (a.pm == 0.0 || x.pm < a.pm)) a = x;
        }
        // B genau an dieser Lippenfrequenz
        alle.clear();
        (void)schwelle(rFit, l, orte[n].fl, &alle);
        Schwelle bb;
        for (const Schwelle& x : alle)
        {
            std::size_t k = 0;
            while (k + 1 < rFit.spitzen.size() && rFit.spitzen[k + 1] < x.hz) ++k;
            if (k == n && rFit.spitzen[k] <= x.hz && (bb.pm == 0.0 || x.pm < bb.pm)) bb = x;
        }
        std::printf("   %2zu  %s  %7.2f  %7.0f     %+6.1f        |", n + 1, amZiel[n] ? "Ziel" : "Tal ", orte[n].fl, bb.pm, 1200.0 * std::log2(bb.hz / ziel));
        if (a.pm > 0.0 && bb.pm > 0.0)
        {
            const double v = bb.pm / a.pm, dc = 1200.0 * std::log2(bb.hz / a.hz);
            std::printf("  %7.0f   %5.3f    %+5.1f\n", a.pm, v, dc);
            if (n >= 1 && n < 21)
            {
                maxVerh = std::max(maxVerh, v);
                minVerh = std::min(minVerh, v);
                maxDc = std::max(maxDc, std::abs(dc));
            }
        }
        else
            std::printf("  A hat dort keine Schwelle fuer diesen Naturton\n");
    }
    std::printf("   Naturtoene 2-21: B / A %.3f … %.3f, groesster Abstand des Tons %.1f Cent\n", minVerh, maxVerh, maxDc);
    std::fflush(stdout);

    const Luft luft;
    const std::function<Komplex(double)> ueb = [b, luft](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        const Komplex zl = abschlussImpedanz(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * zl + km.d);
    };

    std::vector<std::function<std::string()>> auftraege;
    // --- 2. feines Raster
    auftraege.emplace_back([] { return std::string("\n== 2. Feines Raster der Lippenfrequenz (0,1 %, -12 … +4 % um den Ort)\n    n  mal   P Pa | klingt als n (steht): f_L % von … bis, Zahl | "
                                                    "Ton Cent von … bis | in +-10 Cent: f_L % von … bis, Breite % | beste Stelle: Cent  dB(A)  halb s\n"); });
    const std::pair<int, double> faelle[] = {{5, 1.25}, {5, 1.5}, {6, 1.25}, {6, 1.5}, {14, 3.4}, {14, 2.06}};
    for (const auto& [nn, mal] : faelle)
    {
        const Ort ort = orte[static_cast<std::size_t>(nn - 1)];
        if (ort.pm <= 0.0) continue;
        auftraege.emplace_back([=, &fit, &l, &ueb] {
            const double druck = mal * ort.pm;
            double von = 1e9, bis = -1e9, cv = 1e9, cb = -1e9, gv = 1e9, gb = -1e9;
            int zahlGut = 0, zahlIn = 0;
            Mess beste;
            beste.cent = 1e9;
            for (int i = -120; i <= 40; ++i)
            {
                const Mess m = miss2(laufA(fit, l, ort.fl * std::exp(0.001 * i), druck), druck, ueb);
                if (!m.steht(nn)) continue;
                ++zahlGut;
                von = std::min(von, 0.1 * i);
                bis = std::max(bis, 0.1 * i);
                cv = std::min(cv, m.cent);
                cb = std::max(cb, m.cent);
                if (std::abs(m.cent) <= 10.0)
                {
                    ++zahlIn;
                    gv = std::min(gv, 0.1 * i);
                    gb = std::max(gb, 0.1 * i);
                }
                if (std::abs(m.cent) < std::abs(beste.cent)) beste = m;
            }
            if (zahlGut == 0) return f("   %2d  %4.2f %6.0f | nirgends\n", nn, mal, druck);
            std::string s = f("   %2d  %4.2f %6.0f |   %+5.1f … %+5.1f, %3d von 161            |  %+6.1f … %+6.1f  |", nn, mal, druck, von, bis, zahlGut, cv, cb);
            s += zahlIn > 0 ? f("   %+5.1f … %+5.1f, %4.1f (%d Stellen)      |", gv, gb, 0.1 * zahlIn, zahlIn) : std::string("   nirgends                            |");
            return s + f("   %+6.1f  %6.1f  %5.2f\n", beste.cent, beste.la, beste.halb);
        });
    }
    // --- 3. Ende der Kennlinie
    auftraege.emplace_back([] { return std::string("\n== 3. Ueber 3,4 S: 17 Lippenfrequenzen (-12 … +4 % um den Ort, 1 %); beste Stelle, an der der Naturton steht\n    n   S Pa | je 3,4 / 4 / 5 / 6 S: "
                                                    "P kPa, Stellen, Cent, dB(A), Kessel min kPa  (- = ueber 32 kPa; 'n=k' = was sonst am haeufigsten klingt)\n"); });
    for (std::size_t n = 2; n < 21; ++n)
    {
        const Ort ort = orte[n];
        if (ort.pm <= 0.0) continue;
        auftraege.emplace_back([=, &fit, &l, &ueb] {
            const int nn = static_cast<int>(n + 1);
            std::string s = f("   %2d %6.0f |", nn, ort.pm);
            for (const double mal : {3.4, 4.0, 5.0, 6.0})
            {
                const double druck = mal * ort.pm;
                if (druck > 32000.0)
                {
                    s += "        -                         |";
                    continue;
                }
                int gut = 0, anders[40] = {};
                Mess beste;
                beste.cent = 1e9;
                for (int i = -12; i <= 4; ++i)
                {
                    const Mess m = miss2(laufA(fit, l, ort.fl * std::exp(0.01 * i), druck), druck, ueb);
                    if (m.steht(nn))
                    {
                        ++gut;
                        if (std::abs(m.cent) < std::abs(beste.cent)) beste = m;
                    }
                    else if (m.wer > 0 && m.wer < 40)
                        ++anders[m.wer];
                }
                int haeufig = 0;
                for (int k = 1; k < 40; ++k)
                    if (anders[k] > anders[haeufig]) haeufig = k;
                if (gut > 0)
                    s += f(" %5.1f %2d %+6.1f %6.1f %6.1f  n=%-2d |", druck / 1e3, gut, beste.cent, beste.la, beste.kmin, haeufig);
                else
                    s += f(" %5.1f  0 steht nicht           n=%-2d |", druck / 1e3, haeufig);
            }
            return s + "\n";
        });
    }
    // --- 4. Naturton 1
    auftraege.emplace_back([=, &ueb] {
        std::string s = "\n== 4. Naturton 1\n   Uebertragung |p(1 m) / U| in Pa s/m3:";
        for (const double hz : {46.25, 92.5, 185.0, 370.0, 740.0}) s += f("  %.0f Hz: %.3g", hz, std::abs(ueb(hz)));
        return s + "\n   mal    P Pa | Stellen (von 17) | beste Stelle: f_L Hz  Cent  dB(A)  dB(Z)  Hub / P  Kessel min kPa  Fluss l/s  Spalt mm  halb s | sonst klingt n=\n";
    });
    if (orte[0].pm > 0.0)
        for (const double mal : {1.25, 2.06, 3.4, 5.0, 10.0, 20.0})
        {
            const Ort ort = orte[0];
            auftraege.emplace_back([=, &fit, &l, &ueb] {
                const double druck = mal * ort.pm;
                int gut = 0, anders[40] = {};
                Mess beste;
                beste.cent = 1e9;
                double besteFl = 0.0;
                for (int i = -12; i <= 4; ++i)
                {
                    const double fl = ort.fl * std::exp(0.01 * i);
                    const Mess m = miss2(laufA(fit, l, fl, druck), druck, ueb);
                    if (m.steht(1))
                    {
                        ++gut;
                        if (std::abs(m.cent) < std::abs(beste.cent))
                        {
                            beste = m;
                            besteFl = fl;
                        }
                    }
                    else if (m.wer > 0 && m.wer < 40)
                        ++anders[m.wer];
                }
                int haeufig = 0;
                for (int k = 1; k < 40; ++k)
                    if (anders[k] > anders[haeufig]) haeufig = k;
                if (gut == 0) return f("  %5.2f %6.0f |   0              | steht nirgends | %d\n", mal, druck, haeufig);
                return f("  %5.2f %6.0f |  %2d              |   %6.2f  %+6.1f  %5.1f  %5.1f   %5.2f      %6.2f        %6.3f    %5.2f   %5.2f | %d\n", mal, druck, gut,
                         besteFl, beste.cent, beste.la, beste.lz, beste.hubRel, beste.kmin, beste.flussLs, beste.spaltMm, beste.halb, haeufig);
            });
        }
    s252::parallel(auftraege, stdout, 2);
}

}  // namespace

int main(int argc, char** argv)
{
    rechne(argc > 1 ? std::atof(argv[1]) : 0.9933);
    return 0;
}
