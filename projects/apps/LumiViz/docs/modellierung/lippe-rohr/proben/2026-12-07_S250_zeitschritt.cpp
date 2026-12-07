// S250, 34m-6 Punkt (2): die Schleife mit Eingangsglied im Zeitschritt, Lippe und Eingang im selben Takt geloest — spricht
// sie dort an, wo die lineare Stabilitaetsanalyse an der genauen Impedanz es sagt (C gegen A), und bleibt sie bei hohem
// Blasdruck endlich? Bau: 2026-12-06_S245_bau.bat. Herleitung des Glieds: 2026-12-07_S250_eingangsglied.cpp.
//
// Je Takt n (p- ist die aus dem Zylinder zurueckkommende Welle am Ende des Eingangsglieds, bekannt aus der Vergangenheit):
//   vorher = sum_{k>=1} h_zz[k] u[n-k] + sum_k h_zr[k] p-[n-k]         (h_zr = 2 h_tu / Z_c)
//   Lippe:  u = w h sqrt(2 |dp| / rho) sgn dp,  dp = (P - vorher) - h_zz[0] u   -> quadratisch in u, geschlossen geloest
//   p+[n]  = sum_k h_tu[k] u[n-k] + sum_k h_rr[k] p-[n-k]
//   q[n]   = sum_k R[k] p+[n-k],   p-[n] = q(n - 2 L fs / c)   (linear gelesen; ohne Schmettern)
// Die Lippe: v += dt (dp / mu - w_L / Q v - w_L^2 y), y += dt v (wie im Kern), Spalt h = max(0, H + y).
// Lippe M: Matteoli u. a. 2021 Tab. 1 (HP5 a). Schwelle im Zeitschritt wie InstrumentMeasure/Anblasschwelle (S248):
// Druck in 0,1 s angehoben, Wachstum zwischen den Fenstern 0,30-0,60 s und 1,20-1,50 s oder Spitze-Spitze ueber 10 % des
// Blasdrucks; Raster von 13 Punkten in ln P, dann zehnmal gehalbiert; Ton aus den Nulldurchgaengen im zweiten Fenster.
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <string>
#include <vector>

using namespace ic;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
constexpr std::size_t kN = 1 << 14;

struct Lippe
{
    double mu = 1.0 / 0.11, q = 7.0, breite = 0.012, k = 7.4e-2;  // H = k / f_L
};

std::vector<Abschnitt> besselHorn(double laengeM, double r0, double r1, double eps, int stuecke = 40)
{
    const double d1 = laengeM / (std::pow(r1 / r0, 1.0 / eps) - 1.0);
    const auto r = [&](double x) { return r1 * std::pow((d1 + laengeM - x) / d1, -eps); };
    std::vector<Abschnitt> a;
    for (int i = 0; i < stuecke; ++i)
    {
        const double x0 = laengeM * i / stuecke, x1 = laengeM * (i + 1) / stuecke;
        a.push_back({x1 - x0, r(x0), r(x1)});
    }
    return a;
}

const double kBradenProfil[][2] = {
    {0.000, 1.2868},  {0.897, 1.2288},  {1.408, 1.1124},  {1.708, 1.0071},  {1.878, 0.9090},  {2.049, 0.8252},  {2.175, 0.7454},
    {2.261, 0.6763},  {2.390, 0.6108},  {2.516, 0.5527},  {2.602, 0.5019},  {2.731, 0.4546},  {2.857, 0.4108},  {3.157, 0.3710},
    {4.523, 0.4108},  {5.761, 0.4546},  {6.957, 0.5019},  {7.809, 0.5527},  {7.897, 0.5562},  {7.897, 0.6290},  {9.945, 0.6000},
    {11.056, 0.6000}, {11.823, 0.6072}, {13.275, 0.6145}, {14.215, 0.6218}, {15.026, 0.6290}, {17.075, 0.6325}, {18.823, 0.6398},
    {20.105, 0.6470}, {21.985, 0.6543}, {24.204, 0.6580}, {26.126, 0.6653}};

struct Instrument
{
    std::string name;
    Bohrung eingang;
    double zylR = 0.0, zylL = 0.0;
    Bohrung rest;
};

Instrument posaune(double zug)
{
    Instrument p;
    p.name = "Posaune (Conn 88H nach Braden), Zug +" + std::to_string(zug).substr(0, 4) + " m";
    for (std::size_t i = 0; i + 1 < std::size(kBradenProfil); ++i)
    {
        const double l = (kBradenProfil[i + 1][0] - kBradenProfil[i][0]) * 0.01;
        if (l > 1e-9) p.eingang.abschnitte.push_back({l, kBradenProfil[i][1] * 0.01, kBradenProfil[i + 1][1] * 0.01});
    }
    p.zylR = 0.00695;
    p.zylL = 1.39439 + zug;
    p.rest.abschnitte = {{0.26910, 0.00725, 0.00725}, {0.21990, 0.00755, 0.00990}, {0.06732, 0.00990, 0.00990}, {0.05336, 0.01053, 0.01105}};
    const double b[4][4] = {{0.15042, 0.01105, 0.01507, 1.260}, {0.15042, 0.01507, 0.02228, 0.894}, {0.09685, 0.02228, 0.04118, 0.494},
                            {0.05593, 0.04118, 0.10860, 1.110}};
    for (const auto& s : b)
        for (const Abschnitt& x : besselHorn(s[0], s[1], s[2], s[3])) p.rest.abschnitte.push_back(x);
    return p;
}

Instrument trompete()
{
    Instrument t;
    t.name = "Trompete (Soares Abb. 4), offen";
    t.eingang.abschnitte = {{0.010, 0.008, 0.008}, {0.005, 0.008, 0.002}, {0.070, 0.002, 0.005}};
    t.zylR = 0.005;
    t.zylL = 0.840;
    t.rest.abschnitte = {{0.350, 0.005, 0.015}, {0.040, 0.015, 0.020}, {0.040, 0.020, 0.060}};
    return t;
}

std::vector<double> fir(const std::vector<Komplex>& x, std::size_t m)
{
    std::vector<double> h(m);
    for (std::size_t j = 0; j < m; ++j)
    {
        double s = x[0].real() + ((j % 2) ? -1.0 : 1.0) * x[kN / 2].real();
        for (std::size_t k = 1; k < kN / 2; ++k)
        {
            const double w = 2.0 * kPi * static_cast<double>(k * j % kN) / kN;
            s += 2.0 * (x[k].real() * std::cos(w) - x[k].imag() * std::sin(w));
        }
        h[j] = s / kN;
    }
    const std::size_t blende = std::max<std::size_t>(1, m / 5);
    for (std::size_t i = 0; i < blende; ++i) h[m - 1 - i] *= 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / blende);
    return h;
}

/// Die Filter der Schleife: Eingangsglied (zz, tu, rr) und Reflexion des Rests mit den Verlusten des Zylinders.
struct Filter
{
    std::vector<double> zz, tu, rr, refl;
    double zc = 0.0;
};

Filter filterFuer(const Instrument& in, std::size_t gliedTakte, std::size_t reflTakte)
{
    const Luft luft;
    Filter f;
    f.zc = luft.dichte * luft.schall / (kPi * in.zylR * in.zylR);
    std::vector<Komplex> xzz(kN / 2 + 1), xtu(kN / 2 + 1), xrr(kN / 2 + 1), xr(kN / 2 + 1);
    for (std::size_t k = 0; k <= kN / 2; ++k)
    {
        const double hz = std::max(1e-3, static_cast<double>(k) * kRate / kN);
        const Kettenmatrix m = kettenmatrix(in.eingang, hz, luft);
        const Komplex nenner = f.zc * m.c + m.d;
        xzz[k] = (f.zc * m.a + m.b) / nenner;
        xtu[k] = f.zc / nenner;
        xrr[k] = (m.d - f.zc * m.c) / nenner;
        const Kettenmatrix km = kettenmatrix(in.rest, hz, luft);
        const Komplex zl = abschlussImpedanz(in.rest, hz, luft);
        const Komplex z = (km.a * zl + km.b) / (km.c * zl + km.d);
        const Komplex g = wellenzahl(in.zylR, hz, luft, true) - Komplex(0.0, 2.0 * kPi * hz / luft.schall);
        xr[k] = (z - f.zc) / (z + f.zc) * std::exp(-2.0 * g * in.zylL);
    }
    for (auto* x : {&xzz, &xtu, &xrr, &xr})
    {
        (*x)[0] = (*x)[0].real();
        (*x)[kN / 2] = (*x)[kN / 2].real();
    }
    f.zz = fir(xzz, gliedTakte);
    f.tu = fir(xtu, gliedTakte);
    f.rr = fir(xrr, gliedTakte);
    f.refl = fir(xr, reflTakte);
    return f;
}

/// Ein Lauf bei festem Blasdruck und fester Lippe; der Druck an der Lippe (im Kessel) je Takt. Falsch: nicht endlich.
bool lauf(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, double druckPa, double anstiegS, double dauerS,
          std::vector<double>& kessel, double* groessterFluss = nullptr)
{
    const Luft luft;
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    kessel.assign(frames, 0.0);
    const std::size_t m = f.zz.size(), mr = f.refl.size();
    // Geschichten rueckwaerts und doppelt geschrieben (zusammenhaengend lesbar)
    std::vector<double> hu(2 * m, 0.0), hp(2 * m, 0.0), hplus(2 * mr, 0.0);
    std::size_t ku = 0, kp = 0, kplus = 0;
    constexpr std::size_t kRing = 1 << 14;
    std::vector<double> q(kRing, 0.0);
    std::size_t pos = 0;
    const double verz = 2.0 * in.zylL / luft.schall * kRate;
    const double wl = 2.0 * kPi * lippeHz;
    const double ruhe = l.k / lippeHz;
    double y = 0.0, v = 0.0, umax = 0.0;
    const auto skalar = [](const double* a, const double* b, std::size_t n) {
        double s = 0.0;
        for (std::size_t j = 0; j < n; ++j) s += a[j] * b[j];
        return s;
    };
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        const double druck = druckPa * std::min(1.0, t / std::max(1e-4, anstiegS));
        // p- jetzt
        const double lesen = static_cast<double>(pos) - verz + kRing;
        const auto i0 = static_cast<std::size_t>(std::floor(lesen));
        const double frac = lesen - std::floor(lesen);
        const double pMinus = (1.0 - frac) * q[i0 % kRing] + frac * q[(i0 + 1) % kRing];
        kp = kp == 0 ? m - 1 : kp - 1;
        hp[kp] = hp[kp + m] = pMinus;
        // vorher: die Geschichte des Flusses (ohne den laufenden Takt) und p-
        const double ausP = skalar(f.tu.data(), hp.data() + kp, m);  // sum h_tu p-
        const double vorher = skalar(f.zz.data() + 1, hu.data() + ku, m - 1) + 2.0 / f.zc * ausP;
        const double h = std::max(0.0, ruhe + y);
        const double ka = l.breite * h * std::sqrt(2.0 / luft.dichte);
        const double x = druck - vorher;
        const double d = f.zz[0];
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
        kplus = kplus == 0 ? mr - 1 : kplus - 1;
        hplus[kplus] = hplus[kplus + mr] = pPlus;
        q[pos] = skalar(f.refl.data(), hplus.data() + kplus, mr);
        pos = (pos + 1) % kRing;
        kessel[n] = vorher + d * u;
        umax = std::max(umax, std::abs(u));
        if (!std::isfinite(kessel[n])) return false;
    }
    if (groessterFluss) *groessterFluss = umax;
    return true;
}

struct Fenster
{
    double rms = 0.0, spitzeSpitze = 0.0, hz = 0.0, mittel = 0.0;
};

Fenster miss(const std::vector<double>& k, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kRate), b = std::min(k.size(), static_cast<std::size_t>(bis * kRate));
    // um die Ausgleichsgerade
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    const double n = static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i)
    {
        const double x = static_cast<double>(i - a);
        sx += x;
        sy += k[i];
        sxx += x * x;
        sxy += x * k[i];
    }
    const double steig = (n * sxy - sx * sy) / (n * sxx - sx * sx), achse = (sy - steig * sx) / n;
    Fenster f;
    f.mittel = sy / n;
    double lo = 1e300, hi = -1e300, vor = 0.0, erste = -1.0, letzte = -1.0;
    int durch = 0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = k[i] - (achse + steig * static_cast<double>(i - a));
        f.rms += w * w;
        lo = std::min(lo, w);
        hi = std::max(hi, w);
        if (i > a && vor < 0.0 && w >= 0.0)
        {
            const double tz = static_cast<double>(i) - w / (w - vor);
            if (erste < 0.0) erste = tz;
            letzte = tz;
            ++durch;
        }
        vor = w;
    }
    f.rms = std::sqrt(f.rms / n);
    f.spitzeSpitze = hi - lo;
    if (durch >= 2) f.hz = (durch - 1) * kRate / (letzte - erste);
    return f;
}

struct KernLauf
{
    bool ueber = false, endlich = true;
    double hz = 0.0;
};

KernLauf kernLauf(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, double druck)
{
    std::vector<double> k;
    KernLauf r;
    r.endlich = lauf(in, f, l, lippeHz, druck, 0.1, 1.5, k);
    if (!r.endlich) return r;
    const Fenster a = miss(k, 0.30, 0.60), b = miss(k, 1.20, 1.50);
    const double boden = 1e-9 * std::max(1.0, druck);
    const double wachstum = b.rms <= boden ? -1e3 : std::log(b.rms / std::max(a.rms, boden)) / 0.9;
    r.ueber = wachstum > 0.0 || b.spitzeSpitze / std::max(1.0, druck) > 0.1;
    r.hz = b.hz;
    return r;
}

struct Schwelle
{
    double pm = 0.0, hz = 0.0, fl = 0.0;
};

Schwelle kernSchwelle(const Instrument& in, const Filter& f, const Lippe& l, double lippeHz, double von, double bis)
{
    Schwelle s;
    s.fl = lippeHz;
    const double lv = std::log(von), lb = std::log(bis);
    int erster = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && erster < 0; ++i)
    {
        const KernLauf k = kernLauf(in, f, l, lippeHz, std::exp(lv + (lb - lv) * i / 12.0));
        if (k.ueber)
        {
            erster = i;
            hz = k.hz;
        }
    }
    if (erster < 0) return s;
    if (erster == 0)
    {
        s.pm = von;
        s.hz = hz;
        return s;
    }
    double lo = lv + (lb - lv) * (erster - 1) / 12.0, hi = lv + (lb - lv) * erster / 12.0;
    for (int i = 0; i < 10; ++i)
    {
        const double m = 0.5 * (lo + hi);
        const KernLauf k = kernLauf(in, f, l, lippeHz, std::exp(m));
        if (k.ueber)
        {
            hi = m;
            hz = k.hz;
        }
        else
            lo = m;
    }
    s.pm = std::exp(0.5 * (lo + hi));
    s.hz = hz;
    return s;
}

// --- die Analyse an der genauen Impedanz (wie 2026-12-06_S246_schwelle_linear.cpp) ---
constexpr double kSchritt = 0.1, kVon = 15.0, kBis = 1400.0;

struct Raster
{
    std::vector<Komplex> y;
    std::vector<double> spitzen;
};

Raster rasterVon(const Instrument& in)
{
    Bohrung ganz;
    ganz.abschnitte = in.eingang.abschnitte;
    ganz.abschnitte.push_back({in.zylL, in.zylR, in.zylR});
    for (const Abschnitt& a : in.rest.abschnitte) ganz.abschnitte.push_back(a);
    Raster r;
    for (double f = kVon; f <= kBis; f += kSchritt) r.y.push_back(1.0 / eingangsImpedanz(ganz, f));
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), b = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (b > a && b >= d) r.spitzen.push_back(kVon + (static_cast<double>(i) + 0.5 * (a - d) / (a - 2.0 * b + d)) * kSchritt);
    }
    return r;
}

Schwelle analyse(const Raster& r, const Lippe& l, double fl)
{
    const Luft luft;
    const double wl = 2.0 * kPi * fl;
    const double hRuhe = l.k / fl;
    Schwelle beste;
    bool hatVor = false;
    double fVor = 0.0, pmVor = 0.0, hzVor = 0.0;
    const auto i0 = static_cast<std::size_t>(std::max(0.0, std::ceil((fl - kVon) / kSchritt)));
    for (std::size_t i = i0; i < r.y.size(); ++i)
    {
        const double hz = kVon + static_cast<double>(i) * kSchritt;
        if (hz > 2.5 * fl) break;
        const Komplex y = r.y[i];
        const double om = 2.0 * kPi * hz;
        const double d = (wl * wl - om * om) * (wl * wl - om * om) + (om * wl / l.q) * (om * wl / l.q);
        const double imG = -(om * wl / l.q) / d / l.mu, reG = (wl * wl - om * om) / d / l.mu;
        if (y.imag() <= 0.0)
        {
            hatVor = false;
            continue;
        }
        const double a = -y.imag() / imG;
        const double pm = 0.5 * luft.dichte * (a / l.breite) * (a / l.breite);
        const double h0 = hRuhe + pm / (l.mu * wl * wl);
        const double b = l.breite * h0 / std::sqrt(2.0 * luft.dichte * pm);
        const double f = y.real() + a * reG + b;
        if (hatVor && (f > 0.0) != (fVor > 0.0))
        {
            const double t = fVor / (fVor - f);
            const double p = pmVor + t * (pm - pmVor);
            if (beste.pm == 0.0 || p < beste.pm) beste = {p, hzVor + t * (hz - hzVor), fl};
        }
        hatVor = true;
        fVor = f;
        pmVor = pm;
        hzVor = hz;
    }
    return beste;
}

void pruefe(const Instrument& in, std::size_t gliedTakte, std::size_t reflTakte, int vonSpitze, int bisSpitze)
{
    const Lippe l;
    const Raster r = rasterVon(in);
    const Filter f = filterFuer(in, gliedTakte, reflTakte);
    std::printf("\n== %s; Glied %zu Takte, Reflexion %zu Takte, Durchgriff %.3f MOhm\n", in.name.c_str(), gliedTakte, reflTakte, f.zz[0] / 1e6);
    // je Spitze das Tal der Analyse ueber f_L
    std::vector<Schwelle> tal(r.spitzen.size());
    for (double fl = 30.0; fl < 1100.0; fl *= 1.005)
    {
        const Schwelle s = analyse(r, l, fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (tal[n].pm == 0.0 || s.pm < tal[n].pm) tal[n] = s;
    }
    std::printf("    n  Spitze Hz   f_L Hz   A: P Pa   Ton Hz    C: P Pa   Ton Hz    C / A   C - A Cent   bei 14 kPa: endlich, Kessel min / max kPa, Fluss l/s\n");
    for (int n = vonSpitze; n <= bisSpitze && n <= static_cast<int>(tal.size()); ++n)
    {
        const Schwelle a = tal[static_cast<std::size_t>(n - 1)];
        if (a.pm <= 0.0) continue;
        const Schwelle c = kernSchwelle(in, f, l, a.fl, 0.25 * a.pm, 4.0 * a.pm);
        std::vector<double> k;
        double umax = 0.0;
        const bool endlich = lauf(in, f, l, a.fl, 14000.0, 0.005, 0.6, k, &umax);
        double lo = 1e300, hi = -1e300;
        for (std::size_t i = k.size() / 2; i < k.size(); ++i)
        {
            lo = std::min(lo, k[i]);
            hi = std::max(hi, k[i]);
        }
        std::printf("   %2d  %8.1f  %7.1f  %8.0f  %7.1f   %8.0f  %7.1f   %6.3f     %+6.1f        %s  %6.1f / %5.1f   %5.2f\n", n,
                    r.spitzen[static_cast<std::size_t>(n - 1)], a.fl, a.pm, a.hz, c.pm, c.hz, c.pm > 0.0 ? c.pm / a.pm : 0.0,
                    c.pm > 0.0 ? 1200.0 * std::log2(c.hz / a.hz) : 0.0, endlich ? "ja  " : "NEIN", lo / 1e3, hi / 1e3, umax * 1e3);
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    if (teil == 0 || teil == 1) pruefe(posaune(0.0), 512, 2048, 1, 10);
    if (teil == 0 || teil == 2) pruefe(trompete(), 512, 2048, 1, 8);
    if (teil == 0 || teil == 3) pruefe(posaune(1.06), 512, 2048, 2, 10);
    if (teil == 4) pruefe(posaune(0.0), 256, 1024, 2, 8);
    return 0;
}
