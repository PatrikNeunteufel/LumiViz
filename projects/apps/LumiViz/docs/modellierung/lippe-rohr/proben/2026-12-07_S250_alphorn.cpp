// S250, 34m-6 Punkte (4) und (5): das Alphorn — Bohrung nach den Quellen mit dem vermessenen Becher, gestreckt und am
// gespielten Ton auf Fis gestimmt (LR3 a); der modale Resonator (LR2 a) gegen die genaue Impedanz; Haltepunkt LR2:
// Schwelle an der genauen Impedanz (A), an der Modensumme (B), im Zeitschritt mit `RohrKern` (C).
// Bau: 2026-12-06_S245_bau.bat.
//
// Bohrung: Mundstueck nach Schneider 1995 S. 15-16 (Kessel 18,0 mm weit, 23 mm tief, Engnis 4,8 mm auf 15 mm, konisch auf
// 10 mm, 100 mm lang; nicht gestreckt); Marcinno u. a. 2026 Tab. 3 Horn 3 mit R1 6,5 und R5 51,5 mm; Becher nach Abb. 3b,
// vermessen in S249 §4 (Bogenlaenge, Radius). Lippen: M = Matteoli u. a. 2021 Tab. 1 (Guete 7, H = 0,074 m Hz / f_L),
// P = die Lippe der Posaune nach LR8 a (Guete 12, H = 0,141 m Hz / f_L); beide mu 9,1 kg/m2, 12 mm.
#include "gemeinsam/Rohr.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <string>
#include <vector>

using namespace ic;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;
constexpr double kSchritt = 0.1, kVon = 15.0, kBis = 1100.0;
const double kFis = 440.0 * std::exp2((30 - 69) / 12.0);  // Fis1 = 46,249 Hz

struct Lippe
{
    const char* name;
    double mu, q, breite, k, p = 1.0;  // Ruhespalt H = k * f_L^(-p)
    [[nodiscard]] double ruhe(double fl) const { return k * std::pow(fl, -p); }
};
const Lippe kM{"M (Matteoli, Guete 7, H = 0,074 / f)", 1.0 / 0.11, 7.0, 0.012, 0.074};
const Lippe kP{"P (Posaune LR8 a, Guete 12, H = 0,141 / f)", 1.0 / 0.11, 12.0, 0.012, 0.141};
// die Lippe der Trompete nach HP5 a (Doc u. a. 2023 Tab. II: mu 9, Guete 20, 12 mm) mit dem Ruhespalt, der an der Trompete
// von LumiViz die Schwellen von Doc trifft (Herleitung §3.2): H = 0,592 mm * (f / 246,4 Hz)^(-0,66)
const Lippe kT{"T (Trompete HP5 a, Guete 20, H = 0,592 mm (f/246)^-0,66)", 9.0, 20.0, 0.012, 0.592e-3 * std::pow(246.4, 0.66), 0.66};
// dieselbe mit dem Ruhespalt von Doc Tab. II selbst (0,242 mm bei 235 Hz … 0,168 mm bei 703 Hz)
const Lippe kD{"D (Doc Tab. II, Guete 20, H = 0,242 mm (f/235)^-0,333)", 9.0, 20.0, 0.012, 0.242e-3 * std::pow(235.0, 0.333), 0.333};

// Becher nach Marcinno Abb. 3b (S249 §4): Bogenlaenge mm, Radius mm
const double kBecher[][2] = {{0, 51.5},   {100, 51.5}, {200, 51.7}, {276, 51.6}, {303, 52.1}, {330, 53.8}, {358, 56.5},
                             {389, 59.2}, {424, 62.0}, {465, 66.7}, {508, 74.0}, {560, 85.2}, {590, 89.5}};

Bohrung alphorn(double s)
{
    Bohrung b;
    b.abschnitte = {{0.023, 0.009, 0.0024}, {0.015, 0.0024, 0.0024}, {0.062, 0.0024, 0.005}};
    b.abschnitte.push_back({0.53992 * s, 0.0065, 0.016});
    b.abschnitte.push_back({0.84491 * s, 0.016, 0.0285});
    b.abschnitte.push_back({0.75484 * s, 0.0285, 0.044});
    b.abschnitte.push_back({0.44494 * s, 0.044, 0.0515});
    for (std::size_t i = 0; i + 1 < std::size(kBecher); ++i)
        b.abschnitte.push_back({(kBecher[i + 1][0] - kBecher[i][0]) * 1e-3 * s, kBecher[i][1] * 1e-3, kBecher[i + 1][1] * 1e-3});
    b.verluste = true;
    return b;
}

struct Raster
{
    std::vector<Komplex> y;
    std::vector<double> spitzen, hoehe;
};

template <typename Z> Raster rasterAus(Z&& z, double bis = kBis)
{
    Raster r;
    for (double f = kVon; f <= bis; f += kSchritt) r.y.push_back(1.0 / z(f));
    for (std::size_t i = 1; i + 1 < r.y.size(); ++i)
    {
        const double a = 1.0 / std::abs(r.y[i - 1]), c = 1.0 / std::abs(r.y[i]), d = 1.0 / std::abs(r.y[i + 1]);
        if (c > a && c >= d)
        {
            const double v = 0.5 * (a - d) / (a - 2.0 * c + d);
            r.spitzen.push_back(kVon + (static_cast<double>(i) + v) * kSchritt);
            r.hoehe.push_back(c - 0.25 * (a - d) * v);
        }
    }
    return r;
}

struct Schwelle
{
    double pm = 0.0, hz = 0.0, fl = 0.0;
};

/// `alle`: jede Schwelle bei dieser Lippenfrequenz (je Vorzeichenwechsel eine), nicht nur die kleinste.
Schwelle schwelle(const Raster& r, const Lippe& l, double fl, std::vector<Schwelle>* alle = nullptr)
{
    const Luft luft;
    const double wl = 2.0 * kPi * fl;
    const double hRuhe = l.ruhe(fl);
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
            if (alle) alle->push_back({p, hzVor + t * (hz - hzVor), fl});
        }
        hatVor = true;
        fVor = f;
        pmVor = pm;
        hzVor = hz;
    }
    return beste;
}

std::vector<Schwelle> taeler(const Raster& r, const Lippe& l)
{
    std::vector<Schwelle> je(r.spitzen.size());
    for (double fl = 25.0; fl < 1000.0; fl *= 1.005)
    {
        const Schwelle s = schwelle(r, l, fl);
        if (s.pm <= 0.0) continue;
        std::size_t n = 0;
        while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
        if (r.spitzen[n] > s.hz) continue;
        if (je[n].pm == 0.0 || s.pm < je[n].pm) je[n] = s;
    }
    return je;
}

/// Je Spitze das Tal ohne Ruecksicht darauf, ob bei dieser Lippenfrequenz ein anderer Ton frueher anspricht; `erster`
/// bekommt die kleinste Schwelle bei derselben Lippenfrequenz (der Ton, der dort zuerst anspricht).
std::vector<Schwelle> taelerAlle(const Raster& r, const Lippe& l, std::vector<Schwelle>& erster)
{
    std::vector<Schwelle> je(r.spitzen.size());
    erster.assign(r.spitzen.size(), Schwelle{});
    std::vector<Schwelle> alle;
    for (double fl = 25.0; fl < 1000.0; fl *= 1.005)
    {
        alle.clear();
        const Schwelle beste = schwelle(r, l, fl, &alle);
        for (const Schwelle& s : alle)
        {
            std::size_t n = 0;
            while (n + 1 < r.spitzen.size() && r.spitzen[n + 1] < s.hz) ++n;
            if (r.spitzen[n] > s.hz) continue;
            if (je[n].pm == 0.0 || s.pm < je[n].pm)
            {
                je[n] = s;
                erster[n] = beste;
            }
        }
    }
    return je;
}

/// Median der Abweichung des gespielten Tons (Tal der Analyse) an den Naturtoenen 3-12 von n * Fis1, Cent.
double medianTon(const Raster& r, const Lippe& l)
{
    const std::vector<Schwelle> t = taeler(r, l);
    std::vector<double> c;
    for (std::size_t n = 2; n < 12 && n < t.size(); ++n)
        if (t[n].pm > 0.0) c.push_back(1200.0 * std::log2(t[n].hz / ((n + 1.0) * kFis)));
    std::sort(c.begin(), c.end());
    return c.empty() ? 0.0 : c[c.size() / 2];
}

/// Die Modensumme Z(f) = sum C_n i w / (w_n^2 - w^2 + i w w_n / Q_n), C_n = spitze w_n / Q_n.
Komplex modal(const std::vector<ImpedanzMode>& m, double hz)
{
    const double w = 2.0 * kPi * hz;
    Komplex z = 0.0;
    for (const ImpedanzMode& x : m)
    {
        const double wn = 2.0 * kPi * x.hz;
        z += x.spitze * wn / x.q * Komplex(0.0, w) / Komplex(wn * wn - w * w, w * wn / x.q);
    }
    return z;
}

/// Die Gewichte C_n (reell) so, dass die Modensumme die genaue Impedanz auf dem Raster im quadratischen Mittel trifft
/// (Frequenz und Guete je Mode bleiben aus der Spitze).
std::vector<ImpedanzMode> passeAn(std::vector<ImpedanzMode> m, const Bohrung& b, double bis)
{
    const std::size_t n = m.size();
    std::vector<double> a(n * n, 0.0), rhs(n, 0.0);
    std::vector<Komplex> basis(n);
    for (double f = 20.0; f <= bis; f += 0.25)
    {
        const double w = 2.0 * kPi * f;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double wn = 2.0 * kPi * m[i].hz;
            basis[i] = Komplex(0.0, w) / Komplex(wn * wn - w * w, w * wn / m[i].q);
        }
        const Komplex z = eingangsImpedanz(b, f);
        for (std::size_t i = 0; i < n; ++i)
        {
            rhs[i] += (std::conj(basis[i]) * z).real();
            for (std::size_t j = 0; j < n; ++j) a[i * n + j] += (std::conj(basis[i]) * basis[j]).real();
        }
    }
    // nicht negative Gewichte (jede Mode fuer sich passiv, der Durchgriff bleibt positiv): loesen, negative Gewichte auf
    // null setzen und aus dem Satz nehmen, wiederholen
    std::vector<bool> aktiv(n, true);
    std::vector<double> c(n, 0.0);
    for (;;)
    {
        std::vector<std::size_t> idx;
        for (std::size_t i = 0; i < n; ++i)
            if (aktiv[i]) idx.push_back(i);
        const std::size_t k = idx.size();
        std::vector<double> aa(k * k), rr(k);
        for (std::size_t i = 0; i < k; ++i)
        {
            rr[i] = rhs[idx[i]];
            for (std::size_t j = 0; j < k; ++j) aa[i * k + j] = a[idx[i] * n + idx[j]];
        }
        // Gauss mit Spaltenpivot
        for (std::size_t s = 0; s < k; ++s)
        {
            std::size_t p = s;
            for (std::size_t i = s + 1; i < k; ++i)
                if (std::abs(aa[i * k + s]) > std::abs(aa[p * k + s])) p = i;
            if (p != s)
            {
                for (std::size_t j = 0; j < k; ++j) std::swap(aa[s * k + j], aa[p * k + j]);
                std::swap(rr[s], rr[p]);
            }
            for (std::size_t i = s + 1; i < k; ++i)
            {
                const double f = aa[i * k + s] / aa[s * k + s];
                for (std::size_t j = s; j < k; ++j) aa[i * k + j] -= f * aa[s * k + j];
                rr[i] -= f * rr[s];
            }
        }
        for (std::size_t s = k; s-- > 0;)
        {
            double x = rr[s];
            for (std::size_t j = s + 1; j < k; ++j) x -= aa[s * k + j] * rr[j];
            rr[s] = x / aa[s * k + s];
        }
        bool negativ = false;
        for (std::size_t i = 0; i < k; ++i)
        {
            c[idx[i]] = rr[i];
            if (rr[i] < 0.0)
            {
                aktiv[idx[i]] = false;
                c[idx[i]] = 0.0;
                negativ = true;
            }
        }
        if (!negativ) break;
    }
    for (std::size_t i = 0; i < n; ++i) m[i].spitze = c[i] * m[i].q / (2.0 * kPi * m[i].hz);
    return m;
}

void gegenGenau(const char* name, const Raster& genau, const Raster& summe)
{
    double maxCent = 0.0, maxHoehe = 0.0;
    std::printf("   %s: Spitzen 1-16 Cent / Hoehe %%:", name);
    for (std::size_t n = 0; n < 16 && n < genau.spitzen.size(); ++n)
    {
        std::size_t b = 0;
        for (std::size_t i = 0; i < summe.spitzen.size(); ++i)
            if (std::abs(summe.spitzen[i] - genau.spitzen[n]) < std::abs(summe.spitzen[b] - genau.spitzen[n])) b = i;
        const double cent = 1200.0 * std::log2(summe.spitzen[b] / genau.spitzen[n]), hoehe = 100.0 * (summe.hoehe[b] / genau.hoehe[n] - 1.0);
        std::printf(" %+.1f/%+.0f", cent, hoehe);
        maxCent = std::max(maxCent, std::abs(cent));
        maxHoehe = std::max(maxHoehe, std::abs(hoehe));
    }
    std::printf("\n      groesste Abweichung %.1f Cent, %.1f %%\n", maxCent, maxHoehe);
}

// --- Zeitschritt mit RohrKern ---
bool lauf(const std::vector<ImpedanzMode>& moden, const Lippe& l, double lippeHz, double druckPa, double anstiegS, double dauerS,
          std::vector<double>& kessel)
{
    const Luft luft;
    RohrKern kern(moden, kRate);
    const double dt = 1.0 / kRate;
    const auto frames = static_cast<std::size_t>(dauerS * kRate);
    kessel.assign(frames, 0.0);
    const double wl = 2.0 * kPi * lippeHz, ruhe = l.ruhe(lippeHz);
    double y = 0.0, v = 0.0;
    for (std::size_t n = 0; n < frames; ++n)
    {
        const double druck = druckPa * std::min(1.0, static_cast<double>(n) * dt / std::max(1e-4, anstiegS));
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
        kessel[n] = vorher + d * u;
        if (!std::isfinite(kessel[n])) return false;
    }
    return true;
}

struct Fenster
{
    double rms = 0.0, spitzeSpitze = 0.0, hz = 0.0;
};

Fenster miss(const std::vector<double>& k, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kRate), b = std::min(k.size(), static_cast<std::size_t>(bis * kRate));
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

bool ueber(const std::vector<ImpedanzMode>& moden, const Lippe& l, double fl, double druck, double& hz)
{
    std::vector<double> k;
    if (!lauf(moden, l, fl, druck, 0.1, 1.5, k)) return false;
    const Fenster a = miss(k, 0.30, 0.60), b = miss(k, 1.20, 1.50);
    const double boden = 1e-9 * std::max(1.0, druck);
    const double wachstum = b.rms <= boden ? -1e3 : std::log(b.rms / std::max(a.rms, boden)) / 0.9;
    hz = b.hz;
    return wachstum > 0.0 || b.spitzeSpitze / std::max(1.0, druck) > 0.1;
}

Schwelle kernSchwelle(const std::vector<ImpedanzMode>& moden, const Lippe& l, double fl, double von, double bis)
{
    Schwelle s;
    s.fl = fl;
    const double lv = std::log(von), lb = std::log(bis);
    int erster = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && erster < 0; ++i)
        if (ueber(moden, l, fl, std::exp(lv + (lb - lv) * i / 12.0), hz)) erster = i;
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
        double h = 0.0;
        if (ueber(moden, l, fl, std::exp(m), h))
        {
            hi = m;
            hz = h;
        }
        else
            lo = m;
    }
    s.pm = std::exp(0.5 * (lo + hi));
    s.hz = hz;
    return s;
}

/// Die komplexe Amplitude des Kessels bei `hz` im Fenster [von, bis] s (Hann).
Komplex amplitude(const std::vector<double>& k, double hz, double von, double bis)
{
    const auto a = static_cast<std::size_t>(von * kRate), b = std::min(k.size(), static_cast<std::size_t>(bis * kRate));
    Komplex s = 0.0;
    double g = 0.0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - a) / static_cast<double>(b - a));
        const double ph = 2.0 * kPi * hz * static_cast<double>(i) / kRate;
        s += w * k[i] * Komplex(std::cos(ph), -std::sin(ph));
        g += w;
    }
    return 2.0 * s / g;
}

/// Die Schwelle im Zeitschritt am erwarteten Ton `zielHz` gemessen: 3 s, die Amplitude bei `zielHz` waechst zwischen den
/// Fenstern 0,6-1,2 s und 2,4-3,0 s oder steht ueber 5 % des Blasdrucks. Das breitbandige Mass (Wachstum des Effektivwerts
/// in 1,5 s, `kernSchwelle`) uebersieht am Alphorn einen langsam wachsenden Ton unter den abklingenden Einschwingern.
Schwelle kernSchwelleAmTon(const std::vector<ImpedanzMode>& moden, const Lippe& l, double fl, double zielHz, double von, double bis)
{
    Schwelle s;
    s.fl = fl;
    const auto ueberTon = [&](double druck, double& hz) {
        std::vector<double> k;
        if (!lauf(moden, l, fl, druck, 0.1, 3.0, k)) return false;
        const double a1 = std::abs(amplitude(k, zielHz, 0.6, 1.2)), a2 = std::abs(amplitude(k, zielHz, 2.4, 3.0));
        const Komplex h1 = amplitude(k, zielHz, 2.4, 2.7), h2 = amplitude(k, zielHz, 2.7, 3.0);
        hz = zielHz + std::arg(h2 / h1) / (2.0 * kPi * 0.3);
        return a2 > 1e-9 * std::max(1.0, druck) && (a2 > a1 || 2.0 * a2 > 0.05 * druck);
    };
    const double lv = std::log(von), lb = std::log(bis);
    int erster = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && erster < 0; ++i)
        if (ueberTon(std::exp(lv + (lb - lv) * i / 12.0), hz)) erster = i;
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
        double h = 0.0;
        if (ueberTon(std::exp(m), h))
        {
            hi = m;
            hz = h;
        }
        else
            lo = m;
    }
    s.pm = std::exp(0.5 * (lo + hi));
    s.hz = hz;
    return s;
}

void rechne(const Lippe& l)
{
    std::printf("\n######## Lippe %s\n", l.name);
    // (5) strecken, bis der gespielte Ton im Median der Naturtoene 3-12 auf Fis liegt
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
    const std::vector<Schwelle> ta = taeler(genau, l);
    std::printf("Streckung %.4f; Laenge ohne Mundstueck %.3f m (Hersteller 3,40-3,47 m)\n", s, laenge(b) - 0.100);
    // (4) Moden
    const std::vector<ImpedanzMode> roh = impedanzModen(b, 1500.0, false, 0.25);
    const std::vector<ImpedanzMode> fit0 = passeAn(roh, b, roh.back().hz + 30.0);
    const Raster rRoh = rasterAus([&](double f) { return modal(roh, f); }), rFit0 = rasterAus([&](double f) { return modal(fit0, f); });
    gegenGenau("Modensumme, Gewichte angepasst", genau, rFit0);
    // dazu die Frequenz je Mode nachgefuehrt (dreimal: Spitze der Summe gegen die genaue Spitze, dann die Gewichte neu)
    std::vector<ImpedanzMode> basis = roh, fit = fit0;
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
    std::printf("%zu Moden bis %.0f Hz; Durchgriff bei 48 kHz %.3f MOhm (Wellenimpedanz am Kessel %.3f MOhm)\n", roh.size(), roh.back().hz,
                durchgriffAus(fit, kRate) / 1e6, wellenImpedanz(b) / 1e6);
    gegenGenau("Modensumme aus den Spitzen (Hoehe = Spitze)", genau, rRoh);
    gegenGenau("Modensumme, Gewichte und Frequenzen angepasst", genau, rFit);
    const std::vector<Schwelle> tb = taeler(rFit, l);
    std::vector<Schwelle> te;
    const std::vector<Schwelle> tu = taelerAlle(genau, l, te);
    std::printf("   Tal je Naturton ohne Ruecksicht auf den Ton, der bei derselben Lippenfrequenz zuerst anspricht:\n");
    for (std::size_t n = 0; n < 16 && n < tu.size(); ++n)
    {
        if (tu[n].pm <= 0.0) continue;
        std::size_t wer = 0;
        while (wer + 1 < genau.spitzen.size() && genau.spitzen[wer + 1] < te[n].hz) ++wer;
        std::printf("     %2zu: %6.0f Pa bei f_L %6.1f Hz (%.3f der Spitze), Ton %+4.0f Cent gg. n*Fis; dort zuerst Naturton %2zu bei %6.0f Pa\n", n + 1,
                    tu[n].pm, tu[n].fl, tu[n].fl / genau.spitzen[n], 1200.0 * std::log2(tu[n].hz / ((n + 1.0) * kFis)), wer + 1, te[n].pm);
    }
    std::printf("    n  Spitze Hz  gg. n*Fis  |Z| MOhm    A: P Pa  f_L Hz  Ton gg. n*Fis   B / A   B - A Cent   C / B   C - B Cent   B am eigenen Tal / A\n");
    for (std::size_t n = 0; n < 16 && n < genau.spitzen.size(); ++n)
    {
        const Schwelle a = ta[n];
        std::printf("   %2zu  %8.1f   %+6.0f    %7.2f", n + 1, genau.spitzen[n], 1200.0 * std::log2(genau.spitzen[n] / ((n + 1.0) * kFis)),
                    genau.hoehe[n] / 1e6);
        if (a.pm <= 0.0)
        {
            std::printf("     keine Schwelle\n");
            continue;
        }
        const Schwelle bb = schwelle(rFit, l, a.fl);
        const Schwelle c = bb.pm > 0.0 ? kernSchwelle(fit, l, a.fl, 0.25 * bb.pm, 4.0 * bb.pm) : Schwelle{};
        std::printf("   %8.0f  %6.1f     %+5.0f       %5.3f     %+5.1f      %5.3f     %+5.1f       %5.3f\n", a.pm, a.fl,
                    1200.0 * std::log2(a.hz / ((n + 1.0) * kFis)), bb.pm > 0.0 ? bb.pm / a.pm : 0.0, bb.pm > 0.0 ? 1200.0 * std::log2(bb.hz / a.hz) : 0.0,
                    c.pm > 0.0 ? c.pm / bb.pm : 0.0, c.pm > 0.0 ? 1200.0 * std::log2(c.hz / bb.hz) : 0.0,
                    n < tb.size() && tb[n].pm > 0.0 ? tb[n].pm / a.pm : 0.0);
    }
    // der Gleichanteil der abgetasteten Modensumme (die Summe ihrer Impulsantwort): D + sum 2 Re(g pol / (1 - pol))
    {
        double z0 = durchgriffAus(fit, kRate);
        for (const ImpedanzMode& m : fit)
        {
            const double wn = 2.0 * kPi * m.hz, beta = wn / m.q, wd = std::sqrt(wn * wn - 0.25 * beta * beta);
            const Komplex lambda(-0.5 * beta, wd), pol = std::exp(lambda / static_cast<double>(kRate));
            const Komplex g = m.spitze * beta * lambda / Komplex(0.0, 2.0 * wd) / static_cast<double>(kRate);
            z0 += 2.0 * (g * pol / (1.0 - pol)).real();
        }
        std::printf("   Gleichanteil der abgetasteten Modensumme: %.4f MOhm\n", z0 / 1e6);
    }
    // C gegen B dort, wo der Naturton in B bei seiner Lippenfrequenz zuerst anspricht (das Tal von B), und die Schwellen
    // der Nachbarn bei dieser Lippenfrequenz
    std::printf("   C gegen B am Tal von B (der Naturton spricht dort in B zuerst an):\n");
    std::printf("    n   f_L Hz   B: P Pa   C / B   C - B Cent   | alle Schwellen von B bei dieser Lippenfrequenz (Naturton: Pa)\n");
    for (std::size_t n = 1; n < 16 && n < tb.size(); ++n)
    {
        if (tb[n].pm <= 0.0)
        {
            std::printf("   %2zu   spricht in B bei keiner Lippenfrequenz zuerst an\n", n + 1);
            continue;
        }
        const Schwelle c = kernSchwelle(fit, l, tb[n].fl, 0.25 * tb[n].pm, 4.0 * tb[n].pm);
        const Schwelle ct = kernSchwelleAmTon(fit, l, tb[n].fl, tb[n].hz, 0.25 * tb[n].pm, 4.0 * tb[n].pm);
        std::printf("   %2zu  %7.1f  %8.0f   %5.3f     %+6.1f   am Ton: %5.3f  %+5.1f   |", n + 1, tb[n].fl, tb[n].pm, c.pm > 0.0 ? c.pm / tb[n].pm : 0.0,
                    c.pm > 0.0 ? 1200.0 * std::log2(c.hz / tb[n].hz) : 0.0, ct.pm > 0.0 ? ct.pm / tb[n].pm : 0.0,
                    ct.pm > 0.0 ? 1200.0 * std::log2(ct.hz / tb[n].hz) : 0.0);
        std::vector<Schwelle> alle;
        (void)schwelle(rFit, l, tb[n].fl, &alle);
        for (const Schwelle& s : alle)
        {
            std::size_t wer = 0;
            while (wer + 1 < rFit.spitzen.size() && rFit.spitzen[wer + 1] < s.hz) ++wer;
            if (s.pm < 6.0 * tb[n].pm) std::printf(" %zu: %.0f", wer + 1, s.pm);
        }
        std::printf("\n");
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const int teil = argc > 1 ? std::atoi(argv[1]) : 0;
    if (teil == 0 || teil == 1) rechne(kM);
    if (teil == 0 || teil == 2) rechne(kP);
    if (teil == 0 || teil == 3) rechne(kT);
    if (teil == 0 || teil == 4) rechne(kD);
    return 0;
}
