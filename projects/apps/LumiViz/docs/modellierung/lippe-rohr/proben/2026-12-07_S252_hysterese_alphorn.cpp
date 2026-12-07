// S252, 34m-6 (Luecke aus LR14 a): klingt der Ton unter der Anblasschwelle weiter? Alphorn mit der Lippe D (LR15 a),
// Naturtoene 4, 8, 12, am modalen Resonator wie 2026-12-07_S252_kennlinie_alphorn.cpp, hier mit zeitlich veraenderlichem
// Blasdruck. Ablauf und Masse: 2026-12-07_S252_hysterese.hpp (Halten 8 s, Rampe 20 s, Laeufe bei festem Druck 12 s).
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe>
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

#include "2026-12-07_S252_hysterese.hpp"

namespace
{

s252::Lauf laufZeit(const std::vector<ImpedanzMode>& moden, const Lippe& l, double lippeHz, const s252h::Druck& druckVon, double dauerS)
{
    const Luft luft;
    RohrKern kern(moden, kRate);
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.ruhe(lippeHz);
    double y = 0.0, v = 0.0;
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double druck = druckVon(static_cast<double>(n) * dt);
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

void rechne(const Lippe& l, std::initializer_list<int> naturtoene)
{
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
    const Bohrung b = alphorn(0.5 * (lo + hi));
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
    std::printf("Alphorn, Lippe %s, Laenge ohne Mundstueck %.3f m\n", l.name, laenge(b) - 0.100);
    const Luft luft;
    const auto ueb = [b, luft](double hz) {
        const Kettenmatrix km = kettenmatrix(b, hz, luft);
        const Komplex zl = abschlussImpedanz(b, hz, luft);
        return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) / (km.c * zl + km.d);
    };
    for (const int nt : naturtoene)
    {
        const std::size_t n = static_cast<std::size_t>(nt - 1);
        const double ziel = nt * kFis;
        std::vector<Ort> je;
        std::vector<Schwelle> alle;
        for (double fl = 0.8 * ziel; fl < 1.05 * ziel; fl *= 1.001)
        {
            alle.clear();
            const Schwelle beste = schwelle(rFit, l, fl, &alle);
            Ort hier;
            for (const Schwelle& x : alle)
            {
                std::size_t k = 0;
                while (k + 1 < rFit.spitzen.size() && rFit.spitzen[k + 1] < x.hz) ++k;
                if (rFit.spitzen[k] > x.hz || k != n) continue;
                if (hier.pm == 0.0 || x.pm < hier.pm) hier = {fl, x.pm, x.hz, x.pm <= beste.pm * (1.0 + 1e-12)};
            }
            if (hier.pm > 0.0) je.push_back(hier);
        }
        Ort ort;
        for (std::size_t i = 0; i + 1 < je.size(); ++i)
        {
            const Ort &a = je[i], &c = je[i + 1];
            if (!a.zuerst || !c.zuerst || c.fl > a.fl * 1.0015 || (a.hz - ziel) * (c.hz - ziel) > 0.0) continue;
            const double t = (ziel - a.hz) / (c.hz - a.hz);
            const double pm = a.pm + t * (c.pm - a.pm);
            if (ort.pm == 0.0 || pm < ort.pm) ort = {a.fl + t * (c.fl - a.fl), pm, ziel, true};
        }
        if (ort.pm <= 0.0)
        {
            std::printf("\nNaturton %d: kein Ort 'Ton an der Schwelle auf n * Fis1'\n", nt);
            continue;
        }
        const s252h::LaufFn lauf = [&](double fl, const s252h::Druck& d, double dauer) { return laufZeit(fit, l, fl, d, dauer); };
        s252h::untersuche("alphornD", nt, ziel, ort.pm, ort.fl, lauf, ueb, 8.0, 20.0, 12.0, 0.6);
    }
}

}  // namespace

int main()
{
    rechne(kD, {4, 8, 12});
    return 0;
}
