// S252, 34m-6 Haltepunkt Umfang: das Alphorn mit der Lippe D (LR15 a: Doc Tab. II unveraendert) an den Naturtoenen 1-22.
//  F  Kennfeld Blasdruck x Lippenfrequenz bei 1,25 / 2,06 / 3,4 mal Schwelle S (pp / mf / ff nach LR14 a), 33
//     Lippenfrequenzen in Schritten von 0,5 % um den Ort (Ton an der Schwelle auf n * Fis1 und der Naturton zuerst, sonst
//     das Tal): klingender Naturton, Cent gegen die Reihe, dB(A) und dB(K) in 1 m, Zeit bis zum halben Hub, Kessel min.
//  A  Anstoss (LR16 a) an der besten Stelle bei 1,25 und 2,06 mal S: Anstieg 20 ms | 1 ms | 1 ms + Ueberschwinger 1 (20 ms)
//     | + 3 (20 ms) | + 3 (50 ms): klingender Naturton, Cent, Zeit bis zum halben Hub.
// Bohrung nach Herleitung §4.1, an der Schwelle gestreckt (Median des Tons im Tal an 3-12 auf n * Fis1), mal `skala`.
// Modaler Resonator nach §4.2. Lauf 12 s, gemessen in den letzten 0,6 s. Hoechstens zwei Faeden.
// Ausgabe: Tabelle mit Tabulatoren (stdout), ausgewertet von 2026-12-07_S252_umfang_alphorn.py.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [skala der Streckung, Vorgabe 1]
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

namespace
{

constexpr double kDauerS = 12.0, kFensterS = 0.6;

struct Stoss
{
    double anstiegS = 0.02, ueber = 0.0, tauS = 0.02;
};

s252::Lauf laufA(const std::vector<ImpedanzMode>& moden, const Lippe& l, double lippeHz, double druckPa, const Stoss& st = {})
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
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double druck = druckPa * std::min(1.0, t / st.anstiegS) * (1.0 + st.ueber * std::exp(-t / st.tauS));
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
    double cent = 0.0, la = -200.0, lk = -200.0, halb = -1.0, stetig = 0.0, kmin = 0.0;
};

Mess miss2(const s252::Lauf& e, double druck, const std::function<Komplex(double)>& ueb)
{
    Mess m;
    double lo = 0.0, hi = 0.0;
    const double endHub = e.endlich ? s252::hub(e.kessel, kDauerS - kFensterS, kDauerS, &lo, &hi) : 0.0;
    const double hz = e.endlich && endHub > 0.02 * druck ? s252::grundton(e.fluss) : 0.0;
    if (hz <= 0.0) return m;
    m.wer = std::max(1, static_cast<int>(std::lround(hz / kFis)));
    m.cent = 1200.0 * std::log2(hz / (m.wer * kFis));
    const s252::Schall s = s252::schall(e.aussen, hz, kDauerS - kFensterS, kDauerS, ueb);
    m.la = s.la;
    m.lk = s.lk;
    m.halb = s252::halbZeit(e.kessel, hz, endHub);
    m.stetig = endHub / std::max(1e-9, s252::hub(e.kessel, kDauerS - 3.0 * kFensterS, kDauerS - 2.0 * kFensterS));
    m.kmin = lo / 1e3;
    return m;
}

void rechne(double skala)
{
    const Lippe& l = kD;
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
    const double s0 = 0.5 * (lo + hi);
    const Bohrung b = alphorn(s0 * skala);
    const Raster genau = rasterAus([&](double f) { return eingangsImpedanz(b, f); });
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
    const Raster rFit = rasterAus([&](double f) { return modal(fit, f); });
    std::printf("# Lippe %s\n# Streckung an der Schwelle %.4f, mal skala %.4f = %.4f; Laenge ohne Mundstueck %.3f m; %zu Moden bis %.0f Hz\n", l.name, s0,
                skala, s0 * skala, laenge(b) - 0.100, fit.size(), roh.back().hz);
    std::printf("# F\tn\tschwelle_pa\tort\tmal\tfl_hz\tklingt_n\tcent\tLA_dB\tLK_dB\thalb_s\tstetig\tkessel_min_kpa\n");
    std::printf("# A\tn\tschwelle_pa\tmal\tfl_hz\tstoss\tklingt_n\tcent\thalb_s\tstetig\n");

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
    const Luft luft;
    const std::function<Komplex(double)> ueb = [b, luft](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        const Komplex zl = abschlussImpedanz(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * zl + km.d);
    };
    std::vector<std::function<std::string()>> auftraege;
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
            auftraege.emplace_back([n] { return "# Naturton " + std::to_string(n + 1) + ": spricht bei keiner Lippenfrequenz zuerst an\n"; });
            continue;
        }
        const bool amZiel = aufZiel.pm > 0.0;
        const Ort ort = amZiel ? aufZiel : tal;
        auftraege.emplace_back([=, &fit, &l, &ueb] {
            std::string aus;
            char z[320];
            const int nn = static_cast<int>(n + 1);
            for (const double mal : {1.25, 2.06, 3.4})
            {
                const double druck = mal * ort.pm;
                if (druck > 32000.0) break;
                double besteFl = 0.0, besteCent = 1e9;
                for (int i = -24; i <= 8; ++i)
                {
                    const double fl = ort.fl * std::exp(0.005 * i);
                    const Mess m = miss2(laufA(fit, l, fl, druck), druck, ueb);
                    std::snprintf(z, sizeof z, "F\t%d\t%.0f\t%s\t%.2f\t%.2f\t%d\t%+.1f\t%.1f\t%.1f\t%.3f\t%.3f\t%.1f\n", nn, ort.pm, amZiel ? "Ziel" : "Tal", mal, fl,
                                  m.wer, m.cent, m.la, m.lk, m.halb, m.stetig, m.kmin);
                    aus += z;
                    if (m.wer == nn && std::abs(m.stetig - 1.0) < 0.03 && std::abs(m.cent) < std::abs(besteCent))
                    {
                        besteCent = m.cent;
                        besteFl = fl;
                    }
                }
                if (mal > 3.0 || besteFl <= 0.0) continue;
                const Stoss stoesse[5] = {{0.02, 0.0, 0.02}, {0.001, 0.0, 0.02}, {0.001, 1.0, 0.02}, {0.001, 3.0, 0.02}, {0.001, 3.0, 0.05}};
                for (int k = 0; k < 5; ++k)
                {
                    const Mess m = miss2(laufA(fit, l, besteFl, druck, stoesse[k]), druck, ueb);
                    std::snprintf(z, sizeof z, "A\t%d\t%.0f\t%.2f\t%.2f\t%d\t%d\t%+.1f\t%.3f\t%.3f\n", nn, ort.pm, mal, besteFl, k, m.wer, m.cent, m.halb, m.stetig);
                    aus += z;
                }
            }
            return aus;
        });
    }
    s252::parallel(auftraege, stdout, 2);
}

}  // namespace

int main(int argc, char** argv)
{
    rechne(argc > 1 ? std::atof(argv[1]) : 1.0);
    return 0;
}
