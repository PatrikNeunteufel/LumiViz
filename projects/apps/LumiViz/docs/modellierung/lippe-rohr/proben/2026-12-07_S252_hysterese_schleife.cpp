// S252, 34m-6 (Luecke aus LR14 a): klingt der Ton unter der Anblasschwelle weiter? Posaune (1. Lage, Spitzen 2, 4, 8) und
// Trompete (Spitzen 2, 4, 6) am Zeitschritt wie 2026-12-07_S252_kennlinie_schleife.cpp (Schmettern nach LR12 a / LR13 a),
// hier mit zeitlich veraenderlichem Blasdruck. Ablauf und Masse: 2026-12-07_S252_hysterese.hpp.
// Bau: 2026-12-06_S245_bau.bat. Aufruf: <exe> [1 = Posaune | 2 = Trompete]
#define main s250_main
#include "2026-12-07_S250_zeitschritt.cpp"
#undef main

#include "2026-12-07_S252_kennlinie.hpp"

#include "2026-12-07_S252_hysterese.hpp"

#include <deque>

namespace
{

struct Strecke
{
    std::deque<std::pair<double, double>> unterwegs;
    double letzte = -1e300;
    void sende(double jetzt, double takte, double wert)
    {
        double an = jetzt + takte;
        if (an < letzte) an = letzte;
        letzte = an;
        unterwegs.emplace_back(an, wert);
    }
    double lies(double jetzt)
    {
        while (unterwegs.size() >= 2 && unterwegs[1].first <= jetzt) unterwegs.pop_front();
        if (unterwegs.empty() || unterwegs.front().first > jetzt) return 0.0;
        if (unterwegs.size() < 2) return unterwegs.front().second;
        const auto& [t0, w0] = unterwegs[0];
        const auto& [t1, w1] = unterwegs[1];
        return t1 > t0 ? w0 + (w1 - w0) * (jetzt - t0) / (t1 - t0) : w1;
    }
};

constexpr double kEckHz = 2.0;

s252::Lauf laufZeit(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, const s252h::Druck& druckVon, double dauerS, double beta)
{
    const Luft luft;
    s252::Lauf e;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    e.kessel.assign(frames, 0.0);
    e.fluss.assign(frames, 0.0);
    e.aussen.assign(frames, 0.0);
    const std::size_t m = f.zz.size(), mr = f.refl.size();
    std::vector<double> hu(2 * m, 0.0), hp(2 * m, 0.0), hplus(2 * mr, 0.0);
    std::size_t ku = 0, kp = 0, kplus = 0;
    Strecke hin, zurueck;
    const double weg = in.zylL * kRate, rc = luft.dichte * luft.schall;
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.k / lippeHz;
    const double tief = 1.0 - std::exp(-2.0 * kPi * kEckHz / kRate);
    double y = 0.0, v = 0.0, gleich = 0.0;
    const auto skalar = [](const double* a, const double* b, std::size_t n) {
        double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
        std::size_t j = 0;
        for (; j + 4 <= n; j += 4)
        {
            s0 += a[j] * b[j];
            s1 += a[j + 1] * b[j + 1];
            s2 += a[j + 2] * b[j + 2];
            s3 += a[j + 3] * b[j + 3];
        }
        for (; j < n; ++j) s0 += a[j] * b[j];
        return (s0 + s1) + (s2 + s3);
    };
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double jetzt = static_cast<double>(n);
        const double druck = druckVon(jetzt * dt);
        const double pMinus = zurueck.lies(jetzt);
        kp = kp == 0 ? m - 1 : kp - 1;
        hp[kp] = hp[kp + m] = pMinus;
        const double ausP = skalar(f.tu.data(), hp.data() + kp, m);
        const double vorher = skalar(f.zz.data() + 1, hu.data() + ku, m - 1) + 2.0 / f.zc * ausP;
        const double h = std::max(0.0, ruhe + y);
        const double ka = l.breite * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorher, d = f.zz[0];
        double u = 0.0;
        if (ka > 0.0)
        {
            const double a2 = ka * ka;
            u = x >= 0.0 ? 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x)) : -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        const double dp = x - d * u;
        v += dt * (dp / l.mu - wl / l.q * v - wl * wl * y);
        y += dt * v;
        ku = ku == 0 ? m - 1 : ku - 1;
        hu[ku] = hu[ku + m] = u;
        const double pPlus = skalar(f.tu.data(), hu.data() + ku, m) + skalar(f.rr.data(), hp.data() + kp, m);
        gleich += tief * (pPlus - gleich);
        hin.sende(jetzt, weg / std::max(0.5 * luft.schall, luft.schall + beta * (pPlus - gleich) / rc), pPlus);
        const double ende = hin.lies(jetzt);
        kplus = kplus == 0 ? mr - 1 : kplus - 1;
        hplus[kplus] = hplus[kplus + mr] = ende;
        zurueck.sende(jetzt, weg / luft.schall, skalar(f.refl.data(), hplus.data() + kplus, mr));
        e.kessel[n] = vorher + d * u;
        e.fluss[n] = u;
        e.aussen[n] = ende;
        if (!std::isfinite(e.kessel[n]))
        {
            e.endlich = false;
            return e;
        }
    }
    return e;
}

Komplex uebertragung(const Instrument& in, double zc, double hz)
{
    const Luft luft;
    const Komplex g = wellenzahl(in.zylR, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
    const Kettenmatrix km = kettenmatrix(in.rest, hz, luft);
    const Komplex zl = abschlussImpedanz(in.rest, hz, luft);
    const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
    const Komplex r = (z - zc) / (z + zc);
    const Komplex uEnde = std::exp(-g * in.zylL) * (1.0 - r) / zc / (km.c * zl + km.d);
    return Komplex(0.0, 2.0 * kPi * hz) * luft.dichte / (4.0 * kPi) * uEnde;
}

void rechne(const std::string& name, const Instrument& in, const std::function<Lippe(double)>& lippe, double beta, std::initializer_list<int> spitzen)
{
    const Raster r = rasterVon(in);
    const Filter f = filterFuer(in, 512, 2048);
    std::vector<Schwelle> tal(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.002)
    {
        const Schwelle s = analyse(r, lippe(fl), fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (tal[n].pm == 0.0 || s.pm < tal[n].pm) tal[n] = s;
    }
    for (const int n : spitzen)
    {
        const Schwelle a = tal[static_cast<std::size_t>(n - 1)];
        if (a.pm <= 0.0) continue;
        const s252h::LaufFn lauf = [&](double fl, const s252h::Druck& d, double dauer) { return laufZeit(in, f, lippe(fl), fl, d, dauer, beta); };
        const auto ueb = [&](double hz) { return uebertragung(in, f.zc, hz); };
        s252h::untersuche(name, n, a.hz, a.pm, a.fl, lauf, ueb, 2.0, 8.0, 3.0, 0.3);
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    if (teil == 0 || teil == 1) rechne("posaune1", posaune(0.0), [](double) { return Lippe{1.0 / 0.11, 12.0, 0.012, 0.141}; }, 1.96, {2, 4, 8});
    if (teil == 0 || teil == 2)
        rechne("trompete", trompete(), [](double fl) { return Lippe{9.0, 20.0, 0.012, 0.592e-3 * std::pow(fl / 246.4, -0.66) * fl}; }, 1.50, {2, 4, 6});
    return 0;
}
