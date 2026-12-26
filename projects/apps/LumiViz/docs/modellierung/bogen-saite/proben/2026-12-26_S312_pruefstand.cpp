// S312 (36-3): Pruefstand der gestrichenen Saite. Eigenstaendiges Programm, kein Code aus projects/.
//
// Saite: Wanderwellen (Schnellewellen) zwischen Bogenpunkt und den Enden. Die Reflexionsfunktionen sind FIR-Filter aus der
// genauen Beziehung der steifen, gedaempften Saite (Frequenzabtastung):
//   omega^2 = (T/m) k^2 + (EI/m) k^4,   Q = (T + EI k^2) / (T (etaF + etaA/omega) + EI etaB k^2),
//   Daempfung je Weg alpha = omega / (2 Q v_g),  v_g = (T k + 2 EI k^3) / (m omega).
// Torsion: eigene Wellen mit fester Guete, am Bogenpunkt gekoppelt: v = v_h + f (1/2Z0 + 1/2ZT).
// Reibung: Reibkurve mit Friedlander-Hysterese (klassisch Gl. 1, rekonstruiert Gl. 2 aus Galluzzo u. a. 2017) oder das
// thermisch-elastoplastische Gesetz nach van Walstijn u. a. 2026 (Gl. 8-32), implizit je Takt.
// Optional: Steg mit Admittanz (Moden) statt starrem Ende.
//
// Aufruf:  pruefstand <modus> schluessel=wert ...
//   modus = zupf | lauf | raster | zeit
// Bau:     2026-12-26_S312_pruefstand_bau.bat <ziel.exe>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <immintrin.h>

namespace {

const double kPi = 3.14159265358979323846;
using cd = std::complex<double>;

// ------------------------------------------------------------------------------------------------------------- Saite

struct Saite {
    std::string name;
    double L = 0.6906;       // m
    double T = 111.0;        // N
    double m = 2.7e-3;       // kg/m
    double EI = 3.0e-4;      // N m^2
    double etaF = 23e-5, etaB = 12.5e-2, etaA = 0.11;
    double fT1 = 758.0;      // Torsions-Grundfrequenz (Hz)
    double ZT = 1.8;         // kg/s
    double QT = 45.0;
    double z0() const { return std::sqrt(T * m); }
    double c() const { return std::sqrt(T / m); }
    double cT() const { return 2.0 * L * fT1; }
    double k(double om) const
    {
        if (EI <= 0.0) return om / c();
        const double k2 = (-T + std::sqrt(T * T + 4.0 * EI * m * om * om)) / (2.0 * EI);
        return std::sqrt(std::max(0.0, k2));
    }
    double omegaVonK(double kk) const { return std::sqrt((T * kk * kk + EI * kk * kk * kk * kk) / m); }
    // Abklingrate sigma (1/s) bei omega
    double sigma(double om) const
    {
        const double kk = k(om);
        const double zaehler = T * (etaF * om + etaA) + EI * etaB * kk * kk * om;
        return zaehler / (2.0 * (T + EI * kk * kk));
    }
    double guete(double om) const { return om / (2.0 * sigma(om)); }
    // wie sigma, aber gerade und glatt bei omega = 0: omega -> omega tanh(omega / omega_c), omega_c = omega_1 / 5.
    // Ab dem Grundton weicht das um weniger als 1e-4 ab; es nimmt dem Verlustfilter die langsam abklingenden Auslaeufer.
    double sigmaGlatt(double om) const
    {
        const double omc = 2.0 * kPi * modeHz(1) / 5.0;
        const double g = om * std::tanh(om / omc);
        const double kk = k(om);
        return (T * (etaF * g + etaA) + EI * etaB * kk * kk * g) / (2.0 * (T + EI * kk * kk));
    }
    double vg(double om) const
    {
        if (om < 1e-9) return c();
        const double kk = k(om);
        return (T * kk + 2.0 * EI * kk * kk * kk) / (m * om);
    }
    double modeHz(int n) const { return omegaVonK(n * kPi / L) / (2.0 * kPi); }
};

Saite saiteVon(const std::string& name)
{
    Saite s;
    s.name = name;
    if (name == "D3") {
        // Galluzzo, Woodhouse, Mansour 2017, Tab. 1 (S. 5), "Galluzzo rig"; 758 ist die Torsions-Grundfrequenz in Hz
        // (Mansour 2016 Diss. S. 70 und Kap. 3.3.1), die Tabelle nennt faelschlich m/s.
        s.T = 111.0; s.m = 2.7e-3; s.EI = 3.0e-4;
        s.L = std::sqrt(s.T / s.m) / (2.0 * 146.8);
        s.etaF = 23e-5; s.etaB = 12.5e-2; s.etaA = 0.11;
        s.fT1 = 758.0; s.ZT = 1.8; s.QT = 45.0;
    } else if (name == "G2") {
        // van Walstijn u. a. 2026, Tab. 1 (S. 12); etaF und etaB getauscht (S311, gegen Abb. 8b nachgerechnet).
        const double r = 0.487e-3, rho = 11503.0;
        s.L = 0.7; s.T = 161.0; s.m = rho * kPi * r * r; s.EI = 6.5e-4;
        s.etaA = 0.02; s.etaF = 7.0e-4; s.etaB = 0.25;
        const double PT = 4.2e-10, KT = 2.9e-4;
        const double cT = std::sqrt(KT / PT);
        s.fT1 = cT / (2.0 * s.L); s.ZT = KT / (r * r * cT); s.QT = 30.0;
    } else {
        std::fprintf(stderr, "unbekannte Saite %s\n", name.c_str());
        std::exit(2);
    }
    return s;
}

// --------------------------------------------------------------------------------------------------------------- FFT

void fft(std::vector<cd>& a, bool invers)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2.0 * kPi / double(len) * (invers ? 1.0 : -1.0);
        const cd wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cd w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j) {
                const cd u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (invers)
        for (auto& x : a) x /= double(n);
}

// --------------------------------------------------------------------------------------------------------------- FIR

struct Fir {
    int n0 = 1;                 // Verzoegerung des ersten Koeffizienten (Takte)
    std::vector<double> h;
    std::vector<double> hr;     // h rueckwaerts (fuer die Faltung vorwaerts im Speicher)
    double verworfen = 0.0;     // Energieanteil, der ausserhalb [nMin, ...] lag
    void schliesse() { hr.assign(h.rbegin(), h.rend()); }
    // Frequenzgang bei f (Hz)
    cd gang(double f, double fs) const
    {
        cd s(0.0, 0.0);
        const double w = 2.0 * kPi * f / fs;
        for (size_t i = 0; i < h.size(); ++i) s += h[i] * std::exp(cd(0.0, -w * double(n0 + int(i))));
        return s;
    }
};

struct Band {
    double f1 = 17000.0, f2 = 21000.0;
    double gewicht(double f) const
    {
        if (f <= f1) return 1.0;
        if (f >= f2) return 0.0;
        const double x = (f - f1) / (f2 - f1);
        const double c = std::cos(0.5 * kPi * x);
        return c * c;
    }
};

Band bandFuer(double fs, double f1 = 17000.0, double f2 = 21000.0)
{
    Band b;
    b.f2 = std::min(f2, 0.97 * 0.5 * fs);
    b.f1 = std::min(f1, b.f2 - 3000.0);
    return b;
}

// Loest T x = y fuer die symmetrische Toeplitz-Matrix T[i][j] = r[|i-j|] (Levinson).
std::vector<double> levinson(const std::vector<double>& r, const std::vector<double>& y)
{
    const int n = int(y.size());
    std::vector<double> x(n, 0.0), a(n, 0.0), tmp(n, 0.0);
    double e = r[0];
    x[0] = y[0] / r[0];
    a[0] = 1.0;
    for (int m = 1; m < n; ++m) {
        double acc = 0.0;
        for (int i = 0; i < m; ++i) acc += a[i] * r[m - i];
        const double k = -acc / e;
        for (int i = 1; i < m; ++i) tmp[i] = a[i] + k * a[m - i];
        for (int i = 1; i < m; ++i) a[i] = tmp[i];
        a[m] = k;
        e *= (1.0 - k * k);
        double acc2 = 0.0;
        for (int i = 0; i < m; ++i) acc2 += x[i] * r[m - i];
        const double q = (y[m] - acc2) / e;
        for (int i = 0; i < m; ++i) x[i] += q * a[m - i];
        x[m] = q;
    }
    return x;
}

template <class F>
Fir entwirf(F&& H, double fs, const Band& band, int nMin, bool kausal, double maxMs = 25.0, int N = 32768,
            double schwelle = 1e-7)
{
    std::vector<cd> X(N), Ziel(N);
    for (int j = 0; j <= N / 2; ++j) {
        const double f = fs * double(j) / double(N);
        cd v = H(f) * band.gewicht(f);
        if (j == N / 2) v = cd(v.real(), 0.0);
        X[j] = v;
        if (j > 0 && j < N / 2) X[N - j] = std::conj(v);
    }
    Ziel = X;
    fft(X, true);
    double gesamt = 0.0, maxAbs = 0.0;
    for (int n = 0; n < N; ++n) {
        gesamt += X[n].real() * X[n].real();
        maxAbs = std::max(maxAbs, std::abs(X[n].real()));
    }
    int lo = N / 2, hi = 0;
    for (int n = 0; n < N / 2; ++n)
        if (std::abs(X[n].real()) > schwelle * maxAbs) {
            lo = std::min(lo, n);
            hi = std::max(hi, n);
        }
    lo = std::max(lo, nMin);
    hi = std::max(hi, lo);
    const int maxLen = std::max(8, int(std::lround(maxMs * 1e-3 * fs)));
    if (hi - lo + 1 > maxLen) {
        // Fenster der Laenge maxLen mit der meisten Energie
        double e = 0.0;
        for (int n = lo; n < lo + maxLen; ++n) e += X[n].real() * X[n].real();
        double best = e;
        int bestLo = lo;
        for (int n = lo + 1; n + maxLen - 1 <= hi; ++n) {
            e += X[n + maxLen - 1].real() * X[n + maxLen - 1].real() - X[n - 1].real() * X[n - 1].real();
            if (e > best) { best = e; bestLo = n; }
        }
        lo = bestLo;
        hi = lo + maxLen - 1;
    }
    Fir r;
    r.n0 = lo;
    r.h.resize(hi - lo + 1);
    double drin = 0.0;
    for (int n = lo; n <= hi; ++n) {
        r.h[n - lo] = X[n].real();
        drin += X[n].real() * X[n].real();
    }
    r.verworfen = gesamt > 0.0 ? 1.0 - drin / gesamt : 0.0;
    if (kausal) {
        // Kleinste Quadrate auf dem Traeger [lo, hi]: sum_j W_j |H_fir(f_j) - Ziel_j|^2 -> min. Die Normalgleichungen sind
        // eine symmetrische Toeplitz-Matrix (Levinson). Gewicht: im Band 1, unter 2 kHz bis 100, im Uebergang 0,01,
        // darueber 1e-4 (Ziel null). So nutzt das Filter das Band ueber der Grenze, um kausal zu bleiben.
        // Passivitaet: Ueberschreitet der Betrag irgendwo 1, werden die Gewichte ueber dem Band angehoben und neu geloest
        // (ein Filter mit Betrag ueber 1 schaukelt die kurze Strecke zwischen Bogen und Steg auf).
        double wUeber = 0.01, wSperr = 1e-4;
        for (int versuch = 0; versuch < 8; ++versuch) {
            std::vector<cd> Wf(N), WH(N);
            for (int j = 0; j <= N / 2; ++j) {
                const double f = fs * double(j) / double(N);
                double w;
                if (f <= band.f1) w = 1.0 + 99.0 * std::exp(-(f / 2000.0) * (f / 2000.0));
                else if (f < band.f2) w = wUeber;
                else w = wSperr;
                Wf[j] = w;
                WH[j] = w * Ziel[j];
                if (j > 0 && j < N / 2) { Wf[N - j] = w; WH[N - j] = std::conj(WH[j]); }
            }
            fft(Wf, true);
            fft(WH, true);
            const int len = hi - lo + 1;
            std::vector<double> rr(len), y(len);
            for (int i = 0; i < len; ++i) { rr[i] = Wf[i].real(); y[i] = WH[lo + i].real(); }
            rr[0] *= 1.0 + 1e-10;
            r.h = levinson(rr, y);
            std::vector<cd> G(N, cd(0.0, 0.0));
            for (int i = 0; i < len; ++i) G[lo + i] = r.h[i];
            fft(G, false);
            double gmax = 0.0;
            for (int j = 0; j <= N / 2; ++j) gmax = std::max(gmax, std::abs(G[j]));
            if (gmax <= 1.0002) break;
            wUeber = std::min(1.0, wUeber * 4.0);
            wSperr = std::min(1.0, wSperr * 10.0);
        }
    }
    r.schliesse();
    return r;
}

// Ring mit doppelter Ablage: die letzten n Werte liegen zusammenhaengend.
struct Ring {
    std::vector<double> d;
    int n = 0, pos = 0;
    void richte(int laenge) { n = laenge; d.assign(2 * laenge, 0.0); pos = 0; }
    void schreibe(double x)
    {
        d[pos] = x;
        d[pos + n] = x;
        pos = (pos + 1) % n;
    }
    // Wert vor "zurueck" Takten (zurueck >= 1: der zuletzt geschriebene ist zurueck = 1)
    double vor(int zurueck) const { return d[pos + n - zurueck]; }
    // Faltung: Summe h[i] * x[jetzt - (n0 + i)], "jetzt" = der Takt, der als naechster geschrieben wird
    double falte(const Fir& f) const
    {
        const int m = int(f.hr.size());
        const double* x = &d[pos + n - f.n0 - (m - 1)];   // aeltester Wert zuerst
        const double* h = f.hr.data();
        __m256d s0 = _mm256_setzero_pd(), s1 = _mm256_setzero_pd();
        int i = 0;
        for (; i + 8 <= m; i += 8) {
            s0 = _mm256_add_pd(s0, _mm256_mul_pd(_mm256_loadu_pd(h + i), _mm256_loadu_pd(x + i)));
            s1 = _mm256_add_pd(s1, _mm256_mul_pd(_mm256_loadu_pd(h + i + 4), _mm256_loadu_pd(x + i + 4)));
        }
        s0 = _mm256_add_pd(s0, s1);
        double t[4];
        _mm256_storeu_pd(t, s0);
        double s = (t[0] + t[1]) + (t[2] + t[3]);
        for (; i < m; ++i) s += h[i] * x[i];
        return s;
    }
};

// ------------------------------------------------------------------------------------------------------------ Koerper

struct Mode {
    double f = 0, q = 50, masse = 1;        // Hz, Guete, kg
    // Zustand: komplexe Amplitude; genaue Fortschreibung fuer stueckweise konstante Kraft
    cd pol, z;                              // z = Zustand
    cd gew;                                 // Schnelle = Re(gew * z): gew = 1 + i sigma/omega_d (genaue Stossantwort der Schnelle)
    double b = 0;                           // Durchgriff
};

struct Koerper {
    std::vector<Mode> moden;
    double durchgriff = 0.0;                // Summe: v_e = v_frei + durchgriff * F
    void richte(double fs)
    {
        durchgriff = 0.0;
        for (auto& mo : moden) {
            const double w0 = 2.0 * kPi * mo.f;
            const double sg = w0 / (2.0 * mo.q);
            const double wd = std::sqrt(std::max(1e-12, w0 * w0 - sg * sg));
            mo.pol = std::exp(cd(-sg, wd) / fs);
            mo.gew = cd(1.0, sg / wd);
            mo.z = 0.0;
            // Schnelle der Mode als Realteil von z; Kraft als Impulsfolge mit halbem Durchgriff (Trapez)
            mo.b = 1.0 / (mo.masse * fs);
            durchgriff += 0.5 * mo.b;
        }
    }
    // ein Takt: Kraft F wirkt als Impuls b*F zur Taktmitte (halb vor, halb nach dem Abgriff)
    void schritt(double F, double fAlt)
    {
        for (auto& mo : moden) mo.z = mo.pol * (mo.z + 0.5 * mo.b * fAlt) + 0.5 * mo.b * F;
    }
};

// ---------------------------------------------------------------------------------------------------------- Reibkurve

struct Reibkurve {
    int n = 2;
    double a[2] = {0.4, 0.45}, b[2] = {0.01, 0.1};
    double mud = 0.35;
    double mus() const { return mud + a[0] + (n > 1 ? a[1] : 0.0); }
    double mu(double x) const
    {
        double s = mud;
        for (int i = 0; i < n; ++i) s += a[i] * std::exp(-x / b[i]);
        return s;
    }
    double dmu(double x) const
    {
        double s = 0.0;
        for (int i = 0; i < n; ++i) s -= a[i] / b[i] * std::exp(-x / b[i]);
        return s;
    }
};

Reibkurve kurveVon(const std::string& name)
{
    Reibkurve k;
    if (name == "klassisch") {            // Galluzzo u. a. 2017 Gl. (1)
        k.n = 2; k.a[0] = 0.4; k.b[0] = 0.01; k.a[1] = 0.45; k.b[1] = 0.1; k.mud = 0.35;
    } else if (name == "rekonstruiert") { // Gl. (2)
        k.n = 1; k.a[0] = 0.4; k.b[0] = 0.7; k.mud = 0.35;
    } else {
        std::fprintf(stderr, "unbekannte Reibkurve %s\n", name.c_str());
        std::exit(2);
    }
    return k;
}

struct Zaehler {
    std::uint64_t takte = 0, gleitTakte = 0, newton = 0, expAufrufe = 0, wechsel = 0, innen = 0;
};

// Reibkurve mit Friedlander-Hysterese. A = G * N (m/s je Reibbeiwert).
struct KurvenLoeser {
    Reibkurve k;
    double A = 0.0, xStern = 0.0, gMin = 0.0;
    bool gleitet = false;
    void richte(const Reibkurve& kurve, double a)
    {
        k = kurve;
        A = a;
        gleitet = false;
        if (1.0 + A * k.dmu(0.0) >= 0.0) {
            xStern = 0.0;
            gMin = A * k.mus();
        } else {
            double lo = 0.0, hi = 1.0;
            while (1.0 + A * k.dmu(hi) < 0.0) hi *= 2.0;
            for (int i = 0; i < 80; ++i) {
                const double mi = 0.5 * (lo + hi);
                if (1.0 + A * k.dmu(mi) < 0.0) lo = mi; else hi = mi;
            }
            xStern = hi;
            gMin = xStern + A * k.mu(xStern);
        }
    }
    // d = v_b - v_h. Liefert den Reibbeiwert mit Vorzeichen (Kraft auf die Saite = N * rueck) und die Relativgeschwindigkeit.
    double loese(double d, double& vRel, Zaehler& z)
    {
        const double ad = std::abs(d);
        const bool haftenMoeglich = ad <= A * k.mus();
        bool gleite;
        if (!haftenMoeglich) gleite = true;
        else gleite = gleitet && xStern > 0.0 && ad >= gMin;
        if (!gleite) {
            if (gleitet) ++z.wechsel;
            gleitet = false;
            vRel = 0.0;
            return d / A;
        }
        // aeusserer Schnittpunkt von g(x) = x + A mu(x) = |d|, x >= xStern; Newton von rechts (g konvex)
        double x = ad;
        for (int i = 0; i < 60; ++i) {
            const double g = x + A * k.mu(x) - ad;
            const double gs = 1.0 + A * k.dmu(x);
            z.expAufrufe += 2 * k.n;
            ++z.newton;
            if (gs <= 1e-9) { x = xStern; break; }
            const double xn = std::max(xStern, x - g / gs);
            if (std::abs(xn - x) < 1e-13 * (1.0 + x)) { x = xn; break; }
            x = xn;
        }
        if (!gleitet) ++z.wechsel;
        gleitet = true;
        ++z.gleitTakte;
        const double vz = d > 0.0 ? 1.0 : -1.0;
        vRel = -vz * x;                     // Saite minus Bogen
        return vz * k.mu(x);
    }
};

// ------------------------------------------------------------------------- thermisch-elastoplastisch (vW 2026)

struct ThermParam {
    double mus = 1.05, mud = 0.3, sigma0 = 1.0e6, taug = 25.0, ya = 0.4, xi = 2.0, chi = 0.5;
    double aT = 1.0e-6, bT = 0.22, cT = 1.0e-4;
    double Wb = 0.01;                        // Bogenbreite (m)
    double Dh = 0.62, Kh = 11.0e6, zh = 1000.0;   // Bogenhaar je Meter
    bool haar = true;
};

struct ThermLoeser {
    ThermParam p;
    double Fb = 0.0;        // Kraft je Meter
    double fb = 0.0;        // Kraft gesamt
    double G = 0.0;         // Saiten-Admittanz am Bogenpunkt (m/s je N)
    double dt = 0.0;
    // Zustand
    double z = 0.0, tau = 0.0, q = 0.0, qp = 0.0, vAlt = 0.0;
    // Tafel mu_str(|v|)
    std::vector<double> tafel;
    double vMax = 8.0;
    int nTafel = 0;

    double s(double tau_) const
    {
        const double x = std::max(0.0, tau_) / p.taug;
        return p.xi == 2.0 ? x * x : std::pow(x, p.xi);
    }
    double y(double tau_) const { const double ss = s(tau_); return (1.0 + p.ya * ss) / (1.0 + ss); }
    double muSs(double tau_) const { const double ss = s(tau_); return (p.mus + p.mud * p.ya * ss) / (1.0 + ss); }
    double muStrVonTau(double tau_) const { const double ss = s(tau_); return (p.mus + p.mud * p.ya * ss) / (1.0 + p.ya * ss); }
    // Gl. (28): stationaere Temperatur bei Gleitgeschwindigkeit v
    double tauSs(double v) const
    {
        if (v <= 0.0) return 0.0;
        const double leit = p.bT * std::sqrt(v / Fb) + p.cT;
        double lo = 0.0, hi = 1.0;
        while (leit * hi < muSs(hi) * v) hi *= 2.0;
        for (int i = 0; i < 100; ++i) {
            const double mi = 0.5 * (lo + hi);
            if (leit * mi < muSs(mi) * v) lo = mi; else hi = mi;
        }
        return 0.5 * (lo + hi);
    }
    void richte(const ThermParam& par, double kraft, double admittanz, double fs)
    {
        p = par;
        fb = kraft;
        Fb = kraft / p.Wb;
        G = admittanz;
        dt = 1.0 / fs;
        z = tau = q = qp = vAlt = 0.0;
        // Tafel in u = sqrt(v), fein nahe null
        nTafel = 4096;
        tafel.resize(nTafel + 1);
        for (int i = 0; i <= nTafel; ++i) {
            const double u = std::sqrt(vMax) * double(i) / double(nTafel);
            tafel[i] = muStrVonTau(tauSs(u * u));
        }
    }
    double muStr(double v) const
    {
        const double u = std::sqrt(std::min(std::abs(v), vMax)) / std::sqrt(vMax) * double(nTafel);
        const int i = std::min(nTafel - 1, int(u));
        const double t = u - double(i);
        return tafel[i] + t * (tafel[i + 1] - tafel[i]);
    }
    // alpha(z, v, tau) nach Gl. (11)-(14); zss mit Vorzeichen von v
    double alpha(double zz, double v, double zssAbs, double zba) const
    {
        if (v * zz <= 0.0) return 0.0;
        const double az = std::abs(zz);
        if (az <= zba) return 0.0;
        if (az >= zssAbs) return 1.0;
        const double th = (az - 0.5 * (zssAbs + zba)) / (zssAbs - zba);
        return 0.5 * (std::sin(kPi * th) + 1.0);
    }
    // Impliziter Schritt fuer z bei gegebenem v und tau: z_neu = z + dt (v - alpha(z_neu) z_neu v / zss)
    double zNeu(double v, double tauJetzt, Zaehler& zl) const
    {
        if (v == 0.0) return z;
        const double yy = y(tauJetzt);
        const double zssAbs = yy * muStr(v) / p.sigma0;
        const double zba = p.chi * yy * p.mud / p.sigma0;
        const double vz = v > 0.0 ? 1.0 : -1.0;
        // Geschlossene Faelle: alpha = 0 (elastisch) und alpha = 1 (voll gleitend); nur dazwischen wird gesucht.
        {
            const double zA = z + dt * v;
            if (v * zA <= 0.0 || std::abs(zA) <= zba) return zA;
            const double zB = zA / (1.0 + dt * std::abs(v) / zssAbs);
            if (v * zB > 0.0 && std::abs(zB) >= zssAbs) return zB;
        }
        // h(zn) = zn - z - dt v (1 - alpha(zn) zn vz / zssAbs) ist steigend in zn (in Richtung vz), eindeutige Nullstelle
        auto h = [&](double zn) {
            const double al = alpha(zn, v, zssAbs, zba);
            return zn - z - dt * v * (1.0 - al * zn * vz / zssAbs);
        };
        double lo = z, hi = z + dt * v;      // ohne alpha: z + dt v
        if (lo > hi) std::swap(lo, hi);
        // h(z) = -dt v (1 - alpha(z) z vz/zss): Vorzeichen unbestimmt, wenn |z| > zss; Klammer erweitern
        double hlo = h(lo), hhi = h(hi);
        int wache = 0;
        while (hlo > 0.0 && wache++ < 60) { lo -= (hi - lo) + 1e-12; hlo = h(lo); }
        while (hhi < 0.0 && wache++ < 120) { hi += (hi - lo) + 1e-12; hhi = h(hi); }
        // Illinois-Verfahren in der Klammer (h stetig und steigend)
        double seite = 0.0;
        double zn = 0.5 * (lo + hi);
        for (int i = 0; i < 60; ++i) {
            zn = (lo * hhi - hi * hlo) / (hhi - hlo);
            const double hm = h(zn);
            ++zl.innen;
            if (std::abs(hm) < 1e-16 || hi - lo < 1e-16) break;
            if (hm > 0.0) {
                hi = zn; hhi = hm;
                if (seite > 0.0) hlo *= 0.5;
                seite = 1.0;
            } else {
                lo = zn; hlo = hm;
                if (seite < 0.0) hhi *= 0.5;
                seite = -1.0;
            }
        }
        return zn;
    }
    struct Versuch { double zn, taun, qpn, rest, f; };
    // Rest der Kopplung bei angenommener Relativgeschwindigkeit v (Bogenhaar minus Saite)
    Versuch versuche(double v, double vb, double vh, Zaehler& zl) const
    {
        Versuch r{};
        // Temperatur: halbimplizit (linear in tau), Quelle mit z, varsigma des neuen Zustands -> zwei Durchgaenge
        double taun = tau;
        double zn = z;
        for (int durchgang = 0; durchgang < 2; ++durchgang) {
            zn = zNeu(v, taun, zl);
            const double vs = v - (zn - z) / dt;                 // varsigma = v - dz/dt
            const double quelle = p.sigma0 * zn * vs;            // Qf / Fb
            const double leit = p.bT * std::sqrt(std::abs(v) / Fb) + p.cT;
            taun = (tau + dt * std::max(0.0, quelle) / p.aT) / (1.0 + dt * leit / p.aT);
        }
        r.zn = zn;
        r.taun = taun;
        r.f = fb * p.sigma0 * zn;                                // Kraft auf die Saite (in Bogenrichtung positiv)
        double qpn = 0.0;
        if (p.haar) {
            // Bogenhaar: m q'' = -k q - r q' - f, implizit (rueckwaerts Euler)
            const double mq = p.Wb * p.Dh, kq = p.Wb * p.Kh, rq = p.Wb * p.zh;
            qpn = (mq * qp - dt * (kq * q + r.f)) / (mq + dt * rq + dt * dt * kq);
        }
        r.qpn = qpn;
        const double vSaite = vh + G * r.f;
        r.rest = v - ((vb + qpn) - vSaite);
        return r;
    }
    // Ein Takt. Liefert die Kraft auf die Saite; vRel = Saite minus Bogenhaar (wie bei der Reibkurve).
    double loese(double vb, double vh, double& vRel, Zaehler& zl)
    {
        // Nullstelle von rest(v); Start bei der alten Geschwindigkeit, Sekante mit Klammer
        auto R = [&](double v) { ++zl.newton; return versuche(v, vb, vh, zl).rest; };
        double v0 = vAlt;
        double r0 = R(v0);
        double v = v0;
        if (std::abs(r0) > 1e-12) {
            // Klammer suchen: rest waechst fuer grosse |v| wie v
            double schritt = std::max(1e-6, std::abs(r0));
            double a = v0, ra = r0, b = v0, rb = r0;
            for (int i = 0; i < 80; ++i) {
                b = (r0 > 0.0) ? a - schritt : a + schritt;
                rb = R(b);
                if (ra * rb <= 0.0) break;
                a = b; ra = rb;
                schritt *= 2.0;
            }
            // Regula falsi (Illinois) in [a, b]
            double fa = ra, fbb = rb;
            int seite = 0;
            for (int i = 0; i < 100; ++i) {
                v = (a * fbb - b * fa) / (fbb - fa);
                if (!(v == v)) { v = 0.5 * (a + b); }
                const double rv = R(v);
                if (std::abs(rv) < 1e-13 || std::abs(b - a) < 1e-14) break;
                if (rv * fbb > 0.0) {
                    b = v; fbb = rv;
                    if (seite == -1) fa *= 0.5;
                    seite = -1;
                } else {
                    a = v; fa = rv;
                    if (seite == 1) fbb *= 0.5;
                    seite = 1;
                }
            }
        }
        const Versuch e = versuche(v, vb, vh, zl);
        z = e.zn;
        tau = e.taun;
        if (p.haar) { qp = e.qpn; q += dt * qp; }
        vAlt = v;
        vRel = -v;
        return e.f;
    }
};

// ------------------------------------------------------------------------------------------------------------ Aufbau

using Args = std::map<std::string, std::string>;

double zahl(const Args& a, const std::string& k, double vorgabe)
{
    auto it = a.find(k);
    return it == a.end() ? vorgabe : std::atof(it->second.c_str());
}
std::string text(const Args& a, const std::string& k, const std::string& vorgabe)
{
    auto it = a.find(k);
    return it == a.end() ? vorgabe : it->second;
}

struct Aufbau {
    Saite s;
    double fs = 48000.0;
    double beta = 0.08;
    bool torsion = true;
    bool steif = true;
    bool mitKoerper = false;
    Koerper koerper;
    Band band;
    // Filter
    Fir h1, h2;         // Hin und zurueck Stegseite / Sattelseite (transversal), mit Vorzeichen der Reflexion
    Fir hb;             // einfacher Weg Bogen -> Steg (fuer Koerper)
    Fir hAus;           // einfacher Weg Bogen -> Steg, mit Faktor der Stegkraft (Ausgang)
    Fir g2;             // Torsion Sattelseite (Hin und zurueck, mit dem Verlust des ganzen Umlaufs)
    int tM = 1;         // Torsion Stegseite: ganze Takte
    double tA = 0.0;    // Thiran-Beiwert
    double G = 0.0;     // Admittanz am Bogenpunkt
};

Aufbau baue(const Saite& saite, double fs, double beta, bool torsion, bool steif, const Koerper* koerper, double f1, double f2)
{
    Aufbau a;
    a.s = saite;
    if (!steif) a.s.EI = 0.0;
    a.fs = fs;
    a.beta = beta;
    a.torsion = torsion;
    a.steif = steif;
    a.band = bandFuer(fs, f1, f2);
    const Saite& s = a.s;
    auto weg = [&](double d, double vorz) {
        return [&s, d, vorz](double f) {
            const double om = 2.0 * kPi * f;
            if (om < 1e-9) return cd(vorz * std::exp(-s.etaA / (2.0 * s.c()) * d), 0.0);
            const double kk = s.k(om);
            const double al = s.sigmaGlatt(om) / s.vg(om);
            return vorz * std::exp(cd(-al * d, -kk * d));
        };
    };
    const double d1 = beta * s.L, d2 = (1.0 - beta) * s.L;
    a.h1 = entwirf(weg(2.0 * d1, -1.0), fs, a.band, 1, true);
    a.hb = entwirf(weg(d1, 1.0), fs, a.band, 1, true);
    {
        // Die lange Strecke gleicht den Fehler der kurzen aus: H2 = Soll des ganzen Umlaufs / (Filter der kurzen Strecke).
        // So stimmen Eigenfrequenz und Guete der Schleife, auch wenn das kurze Filter (wenige Takte) nur genaehert ist.
        const int N = 32768;
        std::vector<cd> K(N, cd(0.0, 0.0));
        if (koerper) {
            for (size_t i = 0; i < a.hb.h.size(); ++i) K[a.hb.n0 + int(i)] = a.hb.h[i];
            fft(K, false);
            for (auto& v : K) v = v * v;
        } else {
            for (size_t i = 0; i < a.h1.h.size(); ++i) K[a.h1.n0 + int(i)] = -a.h1.h[i];
            fft(K, false);
        }
        const double grenze = a.band.f1;
        auto ganz = weg(2.0 * s.L, 1.0);
        auto lang = weg(2.0 * d2, -1.0);
        auto ziel = [&](double f) {
            if (f > grenze) return lang(f);
            const int j = int(std::lround(f * double(N) / fs));
            return -ganz(f) / K[j];
        };
        a.h2 = entwirf(ziel, fs, a.band, 1, false);
    }
    {
        auto w = weg(d1, 1.0);
        auto aus = [&s, w](double f) {
            const double om = 2.0 * kPi * f;
            if (om < 1e-9) return w(f);
            const double kk = s.k(om);
            return w(f) * (kk / om * (s.T + s.EI * kk * kk) / s.z0());
        };
        a.hAus = entwirf(aus, fs, a.band, 1, true);
    }
    if (torsion) {
        const double cT = s.cT();
        auto tors = [&s, cT, d2](double f) {
            const double om = 2.0 * kPi * f;
            return -std::exp(cd(-om * s.L / (s.QT * cT), -om * 2.0 * d2 / cT));
        };
        a.g2 = entwirf(tors, fs, a.band, 1, false);
        const double D = 2.0 * d1 / cT * fs;
        if (D < 1.1) {
            std::fprintf(stderr, "Torsion Stegseite: %.3f Takte, zu kurz (beta %.4f, fs %.0f)\n", D, beta, fs);
            std::exit(3);
        }
        int M = int(std::floor(D));
        double d = D - M;
        if (d < 0.1) { M -= 1; d += 1.0; }
        a.tM = M;
        a.tA = (1.0 - d) / (1.0 + d);
        a.G = 1.0 / (2.0 * s.z0()) + 1.0 / (2.0 * s.ZT);
    } else {
        a.G = 1.0 / (2.0 * s.z0());
    }
    if (koerper) {
        a.mitKoerper = true;
        a.koerper = *koerper;
        a.koerper.richte(fs);
    }
    return a;
}

struct BogenVerlauf {
    double vZiel = 0.05;      // m/s
    double beschl = 0.0;      // m/s^2; 0 = sofort vZiel
    double bei(double t) const
    {
        if (beschl <= 0.0) return vZiel;
        return std::min(vZiel, beschl * t);
    }
};

struct LaufEin {
    std::string gesetz = "klassisch";   // klassisch | rekonstruiert | thermisch | frei
    double kraft = 1.0;                 // N
    BogenVerlauf bogen;
    double dauer = 2.0;                 // s
    bool helmholtzStart = true;
    double fenster = 0.25;              // s, am Ende
    ThermParam therm;
    double stoss = 0.0;                 // modus zupf: Kraftstoss im ersten Takt (N)
    bool stossTorsion = false;
};

struct LaufAus {
    std::vector<float> steg;            // Stegkraft im Fenster
    std::vector<float> vrel;            // Relativgeschwindigkeit im Fenster
    std::vector<float> reib;            // Reibkraft im Fenster
    std::vector<float> temp;            // Temperatur (thermisch)
    std::vector<float> ganz;            // Stegkraft ueber den ganzen Lauf (nur auf Wunsch)
    std::vector<float> punkt;           // Schnelle am Bogenpunkt (zupf)
    Zaehler z;
    double sekunden = 0.0;
    double ersterSchlupf = -1.0;        // Zeit des ersten Gleitens (s)
    double einsatz = -1.0;              // Zeit, ab der bis zum Ende jede Periode genau eine Gleitphase hat (s); -1 = nie
};

LaufAus laufe(Aufbau& a, const LaufEin& ein, bool allesAblegen)
{
    const Saite& s = a.s;
    const double fs = a.fs, dt = 1.0 / fs;
    const double Z0 = s.z0(), ZT = s.ZT;
    const int nGes = int(std::lround(ein.dauer * fs));
    const int nFen = std::min(nGes, int(std::lround(ein.fenster * fs)));
    const int laenge = int(std::max({a.h1.n0 + a.h1.h.size(), a.h2.n0 + a.h2.h.size(), a.hb.n0 + a.hb.h.size(),
                                     a.hAus.n0 + a.hAus.h.size(), a.g2.n0 + a.g2.h.size(), size_t(a.tM + 4)})) + 8;
    Ring o1, o2, p1, p2, rb;            // o: transversal hinaus (1 zum Steg, 2 zum Sattel); p: Torsion; rb: vom Steg zurueck
    o1.richte(laenge); o2.richte(laenge); p1.richte(laenge); p2.richte(laenge); rb.richte(laenge);
    double thX1 = 0.0, thY1 = 0.0;      // Thiran-Zustand

    const double T0 = 1.0 / s.modeHz(1);
    if (ein.helmholtzStart && ein.gesetz != "frei") {
        const double A = ein.bogen.vZiel / a.beta;
        const double tb = a.beta * s.L / s.c();
        auto g = [&](double t) { const double x = t / T0; return A * (x - std::floor(x) - 0.5); };
        for (int n = -laenge; n < 0; ++n) {
            const double t = 0.5 * T0 + double(n) * dt;
            o1.schreibe(g(t + tb));
            o2.schreibe(-g(t - tb));
            p1.schreibe(0.0);
            p2.schreibe(0.0);
            rb.schreibe(-g(t));         // am Steg reflektiert (nur fuer den Koerper-Weg von Belang)
        }
    }

    KurvenLoeser kl;
    ThermLoeser tl;
    const bool kurve = ein.gesetz == "klassisch" || ein.gesetz == "rekonstruiert";
    const bool therm = ein.gesetz == "thermisch";
    if (kurve) kl.richte(kurveVon(ein.gesetz), a.G * ein.kraft);
    if (therm) tl.richte(ein.therm, ein.kraft, a.G, fs);
    if (kurve && ein.helmholtzStart) kl.gleitet = false;

    LaufAus aus;
    aus.steg.reserve(nFen); aus.vrel.reserve(nFen); aus.reib.reserve(nFen);
    if (therm) aus.temp.reserve(nFen);
    if (allesAblegen) { aus.ganz.reserve(nGes); aus.punkt.reserve(nGes); }

    double fAltSteg = 0.0;
    const double glSchwelle = 0.1 * ein.bogen.vZiel / a.beta;
    const double periodeTakte = T0 * fs;
    const int glLuecke = int(0.5 * a.beta * periodeTakte);
    bool glAlt = false;
    int glEnde = -1000000;
    std::vector<int> jePeriode;
    const auto t0 = std::chrono::steady_clock::now();
    for (int n = 0; n < nGes; ++n) {
        const double t = double(n) * dt;
        // ankommende Wellen
        double i1;
        double stegKraft;
        if (a.mitKoerper) {
            i1 = rb.falte(a.hb);                               // vom Steg zurueck
        } else {
            i1 = o1.falte(a.h1);
        }
        const double i2 = o2.falte(a.h2);
        double j1 = 0.0, j2 = 0.0;
        if (a.torsion) {
            // Stegseite: -1 * Thiran(z^-M * (a + z^-1)/(1 + a z^-1)) auf p1
            const double x = p1.vor(a.tM);                     // p1[n - M]
            const double xv = p1.vor(a.tM + 1);
            (void)xv;
            const double yv = a.tA * x + thX1 - a.tA * thY1;   // y[n] = a x[n] + x[n-1] - a y[n-1]
            thX1 = x; thY1 = yv;
            j1 = -yv;
            j2 = p2.falte(a.g2);
        }
        // am Steg ankommende Welle und Ausgang, vor dem Schreiben des neuen Takts (alle Filter haben n0 >= 1)
        const double an = a.mitKoerper ? o1.falte(a.hb) : 0.0;
        const double stegStarr = a.mitKoerper ? 0.0 : 2.0 * Z0 * o1.falte(a.hAus);
        const double vh = i1 + i2 + j1 + j2;
        const double vb = ein.bogen.bei(t);
        double f = 0.0, vRel = 0.0;
        if (kurve) {
            f = ein.kraft * kl.loese(vb - vh, vRel, aus.z);
        } else if (therm) {
            f = tl.loese(vb, vh, vRel, aus.z);
        } else if (n == 0) {
            f = ein.stoss;
        }
        ++aus.z.takte;
        // Gleitphasen je Periode zaehlen (Schwelle 10 % der Soll-Gleitgeschwindigkeit; Phasen, die naeher als die halbe
        // Soll-Gleitdauer aufeinander folgen, zaehlen als eine)
        {
            const bool gl = std::abs(vRel) > glSchwelle;
            if (gl && !glAlt) {
                if (aus.ersterSchlupf < 0.0) aus.ersterSchlupf = t;
                if (n - glEnde > glLuecke) {
                    const size_t per = size_t(double(n) / periodeTakte);
                    if (per >= jePeriode.size()) jePeriode.resize(per + 1, 0);
                    ++jePeriode[per];
                }
            }
            if (!gl && glAlt) glEnde = n;
            glAlt = gl;
        }
        const double ft = (ein.gesetz == "frei" && ein.stossTorsion) ? 0.0 : f;   // Anteil in die Querwellen
        const double fr = (ein.gesetz == "frei" && !ein.stossTorsion) ? 0.0 : f;  // Anteil in die Torsion
        const double a1 = i2 + ft / (2.0 * Z0);
        const double a2 = i1 + ft / (2.0 * Z0);
        o1.schreibe(a1);
        o2.schreibe(a2);
        if (a.torsion) {
            p1.schreibe(j2 + fr / (2.0 * ZT));
            p2.schreibe(j1 + fr / (2.0 * ZT));
        }
        // Steg
        if (a.mitKoerper) {
            // v_e = vFrei' + D F, F = Z0 (2 an - v_e); vFrei' enthaelt den halben Impuls der alten Kraft
            double vfp = 0.0;
            for (const auto& mo : a.koerper.moden) vfp += (mo.gew * mo.pol * (mo.z + 0.5 * mo.b * fAltSteg)).real();
            const double D = a.koerper.durchgriff;
            const double ve = (vfp + 2.0 * D * Z0 * an) / (1.0 + D * Z0);
            const double F = Z0 * (2.0 * an - ve);
            a.koerper.schritt(F, fAltSteg);
            fAltSteg = F;
            rb.schreibe(ve - an);
            stegKraft = F;
        } else {
            stegKraft = stegStarr;
        }
        if (allesAblegen) {
            aus.ganz.push_back(float(stegKraft));
            aus.punkt.push_back(float(vh + f * a.G));
        }
        if (n >= nGes - nFen) {
            aus.steg.push_back(float(stegKraft));
            aus.vrel.push_back(float(vRel));
            aus.reib.push_back(float(f));
            if (therm) aus.temp.push_back(float(tl.tau));
        }
    }
    aus.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    {
        const size_t nPer = size_t(double(nGes) / periodeTakte);
        jePeriode.resize(nPer, 0);
        // letzte Periode, die nicht genau eine Gleitphase hat (die allerletzte, angeschnittene Periode zaehlt nicht)
        long letzte = -1;
        for (size_t i = 0; i + 1 < nPer; ++i)
            if (jePeriode[i] != 1) letzte = long(i);
        if (nPer > 6 && letzte < long(nPer) - 5) aus.einsatz = double(letzte + 1) * T0;
    }
    return aus;
}

// ----------------------------------------------------------------------------------------------------------- Koerper

// Datei: je Zeile  f_Hz  Q  Masse_kg
bool liesKoerper(const std::string& pfad, Koerper& k)
{
    std::ifstream in(pfad);
    if (!in) return false;
    std::string zeile;
    while (std::getline(in, zeile)) {
        if (zeile.empty() || zeile[0] == '#') continue;
        std::istringstream ss(zeile);
        Mode m;
        if (ss >> m.f >> m.q >> m.masse) k.moden.push_back(m);
    }
    return !k.moden.empty();
}

void schreibeF32(const std::string& pfad, const std::vector<float>& d)
{
    std::ofstream out(pfad, std::ios::binary);
    out.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size() * sizeof(float)));
}

std::vector<double> logReihe(double von, double bis, int n)
{
    std::vector<double> r(n);
    for (int i = 0; i < n; ++i) r[i] = n > 1 ? von * std::pow(bis / von, double(i) / double(n - 1)) : von;
    return r;
}

LaufEin laufVon(const Args& ar)
{
    LaufEin e;
    e.gesetz = text(ar, "gesetz", "klassisch");
    e.kraft = zahl(ar, "kraft", 1.0);
    e.bogen.vZiel = zahl(ar, "vb", 0.05);
    e.bogen.beschl = zahl(ar, "beschl", 0.0);
    e.dauer = zahl(ar, "dauer", 2.0);
    e.fenster = zahl(ar, "fenster", 0.25);
    e.helmholtzStart = zahl(ar, "helmholtz", 1.0) != 0.0;
    e.therm.haar = zahl(ar, "haar", 1.0) != 0.0;
    e.therm.mus = zahl(ar, "mus", e.therm.mus);
    e.therm.mud = zahl(ar, "mud", e.therm.mud);
    e.therm.sigma0 = zahl(ar, "sigma0", e.therm.sigma0);
    e.therm.taug = zahl(ar, "taug", e.therm.taug);
    e.therm.ya = zahl(ar, "ya", e.therm.ya);
    e.therm.xi = zahl(ar, "xi", e.therm.xi);
    e.therm.chi = zahl(ar, "chi", e.therm.chi);
    e.therm.aT = zahl(ar, "aT", e.therm.aT);
    e.therm.bT = zahl(ar, "bT", e.therm.bT);
    e.therm.cT = zahl(ar, "cT", e.therm.cT);
    e.therm.Wb = zahl(ar, "Wb", e.therm.Wb);
    return e;
}

Saite saiteAus(const Args& ar)
{
    Saite s = saiteVon(text(ar, "saite", "D3"));
    s.QT = zahl(ar, "QT", s.QT);
    s.fT1 = zahl(ar, "fT1", s.fT1);
    s.ZT = zahl(ar, "ZT", s.ZT);
    s.etaF = zahl(ar, "etaF", s.etaF);
    s.etaB = zahl(ar, "etaB", s.etaB);
    s.etaA = zahl(ar, "etaA", s.etaA);
    return s;
}

int modusZupf(const Args& ar)
{
    const Saite s = saiteAus(ar);
    const double fs = zahl(ar, "fs", 48000.0), beta = zahl(ar, "beta", 0.0899);
    const bool tors = zahl(ar, "torsion", 1.0) != 0.0;
    Aufbau a = baue(s, fs, beta, tors, zahl(ar, "steif", 1.0) != 0.0, nullptr, zahl(ar, "f1", 17000.0), zahl(ar, "f2", 21000.0));
    LaufEin e;
    e.gesetz = "frei";
    e.dauer = zahl(ar, "dauer", 4.0);
    e.fenster = 0.0;
    e.helmholtzStart = false;
    e.stoss = 1.0;
    e.stossTorsion = text(ar, "anregung", "quer") == "torsion";
    LaufAus r = laufe(a, e, true);
    const std::string ziel = text(ar, "aus", "zupf");
    schreibeF32(ziel + "_steg.f32", r.ganz);
    schreibeF32(ziel + "_punkt.f32", r.punkt);
    std::printf("saite %s fs %.0f beta %.4f L %.5f c %.3f Z0 %.4f f1 %.4f B %.3e cT %.2f\n", s.name.c_str(), fs, beta, s.L, s.c(),
                s.z0(), s.modeHz(1), s.EI * kPi * kPi / (s.T * s.L * s.L), s.cT());
    std::printf("FIR h1 n0 %d Laenge %zu verworfen %.2e | h2 n0 %d Laenge %zu verworfen %.2e | hAus n0 %d Laenge %zu | g2 n0 %d Laenge %zu | Thiran M %d a %.4f\n",
                a.h1.n0, a.h1.h.size(), a.h1.verworfen, a.h2.n0, a.h2.h.size(), a.h2.verworfen, a.hAus.n0, a.hAus.h.size(),
                a.g2.n0, a.g2.h.size(), a.tM, a.tA);
    std::printf("Band %.0f-%.0f Hz, %d Takte, %.3f s Rechenzeit\n", a.band.f1, a.band.f2, int(r.ganz.size()), r.sekunden);

    // Schleife als lineares System: Eigenfrequenz und Guete je Teilton aus dem Frequenzgang der Filter, gegen die Formel
    std::ofstream tsv(ziel + "_schleife.tsv");
    tsv << "art\tn\tf_formel\tf_schleife\tcent\tQ_formel\tQ_schleife\tQ_fehler_prozent\n";
    auto schleife = [&](double f, bool torsion) {
        if (!torsion) return a.h1.gang(f, fs) * a.h2.gang(f, fs);
        const double w = 2.0 * kPi * f / fs;
        const cd e1 = std::exp(cd(0.0, -w));
        const cd thiran = -std::exp(cd(0.0, -w * a.tM)) * (a.tA + e1) / (1.0 + a.tA * e1);
        return thiran * a.g2.gang(f, fs);
    };
    auto werte = [&](bool torsion, int n, double fForm, double qForm) {
        // psi(f) = Phase der Schleife (Hauptwert): null an der Eigenfrequenz, Steigung -2 pi mal Umlaufzeit
        auto psi = [&](double f) { return std::arg(schleife(f, torsion)); };
        double f0 = fForm, f1 = fForm * 1.00002;
        double p0 = psi(f0), p1 = psi(f1);
        for (int i = 0; i < 30 && std::abs(p1) > 1e-12 && p1 != p0; ++i) {
            const double f2 = f1 - p1 * (f1 - f0) / (p1 - p0);
            f0 = f1; p0 = p1; f1 = f2; p1 = psi(f1);
        }
        const double df = 0.01;
        const double dpsi = (psi(f1 + df) - psi(f1 - df)) / (2.0 * df);          // rad je Hz
        const double tg = -dpsi / (2.0 * kPi);                                    // Gruppenlaufzeit der Schleife (s)
        const double sg = -std::log(std::abs(schleife(f1, torsion))) / tg;
        const double q = kPi * f1 / sg;
        char z[200];
        std::snprintf(z, sizeof z, "%s\t%d\t%.5f\t%.5f\t%.4f\t%.2f\t%.2f\t%.3f\n", torsion ? "torsion" : "quer", n, fForm, f1,
                      1200.0 * std::log2(f1 / fForm), qForm, q, 100.0 * (q / qForm - 1.0));
        tsv << z;
    };
    {
        // Passivitaet: groesster Betrag der Filter ueber das ganze Band (soll 1 nicht ueberschreiten)
        double m1 = 0, mb = 0, m2 = 0, mg = 0, f1m = 0, fbm = 0;
        for (int j = 0; j <= 4000; ++j) {
            const double f = 0.5 * fs * double(j) / 4000.0;
            const double b1 = std::abs(a.h1.gang(f, fs)), bb = std::abs(a.hb.gang(f, fs));
            if (b1 > m1) { m1 = b1; f1m = f; }
            if (bb > mb) { mb = bb; fbm = f; }
            m2 = std::max(m2, std::abs(a.h2.gang(f, fs)));
            if (tors) mg = std::max(mg, std::abs(a.g2.gang(f, fs)));
        }
        std::printf("groesster Betrag: h1 %.6f (bei %.0f Hz)  hb %.6f (bei %.0f Hz)  h2 %.6f  g2 %.6f\n", m1, f1m, mb, fbm, m2, mg);
    }
    if (zahl(ar, "pruefe", 0.0) != 0.0) {
        // je Filter: Betrag und Laufzeit gegen das Soll an den ersten Teiltoenen
        for (int n : {1, 2, 3, 5, 10}) {
            const double f = s.modeHz(n), om = 2.0 * kPi * f;
            const double al = s.sigma(om) / s.vg(om);
            const double d1 = beta * s.L, d2 = (1.0 - beta) * s.L;
            const cd g1 = a.h1.gang(f, fs), g2 = a.h2.gang(f, fs);
            const double p1 = std::arg(-g1 * std::exp(cd(0.0, s.k(om) * 2.0 * d1)));
            const double p2 = std::arg(-g2 * std::exp(cd(0.0, s.k(om) * 2.0 * d2)));
            std::printf("n %2d  h1: ln|H|/Soll %.5f (Soll %.3e)  Phase %+.3e rad | h2: ln|H|/Soll %.5f (Soll %.3e)  Phase %+.3e rad\n", n,
                        std::log(std::abs(g1)) / (-al * 2.0 * d1), al * 2.0 * d1, p1, std::log(std::abs(g2)) / (-al * 2.0 * d2),
                        al * 2.0 * d2, p2);
        }
    }
    for (int n = 1; s.modeHz(n) < a.band.f1; ++n) werte(false, n, s.modeHz(n), s.guete(2.0 * kPi * s.modeHz(n)));
    if (tors)
        for (int n = 1; n * s.fT1 < a.band.f1; ++n) werte(true, n, n * s.fT1, s.QT);
    return 0;
}

int modusLauf(const Args& ar)
{
    const Saite s = saiteAus(ar);
    const double fs = zahl(ar, "fs", 48000.0), beta = zahl(ar, "beta", 0.0899);
    Koerper k;
    const std::string kp = text(ar, "koerper", "");
    const bool mitK = !kp.empty() && liesKoerper(kp, k);
    Aufbau a = baue(s, fs, beta, zahl(ar, "torsion", 1.0) != 0.0, zahl(ar, "steif", 1.0) != 0.0, mitK ? &k : nullptr,
                    zahl(ar, "f1", 17000.0), zahl(ar, "f2", 21000.0));
    LaufEin e = laufVon(ar);
    LaufAus r = laufe(a, e, true);
    const std::string ziel = text(ar, "aus", "lauf");
    schreibeF32(ziel + "_steg.f32", r.ganz);
    schreibeF32(ziel + "_vrel.f32", r.vrel);
    schreibeF32(ziel + "_reib.f32", r.reib);
    if (!r.temp.empty()) schreibeF32(ziel + "_temp.f32", r.temp);
    std::printf("saite %s fs %.0f beta %.4f kraft %.4f vb %.4f gesetz %s koerper %d\n", s.name.c_str(), fs, beta, e.kraft, e.bogen.vZiel,
                e.gesetz.c_str(), int(mitK));
    std::printf("Takte %llu Gleittakte %llu Wechsel %llu Iterationen %llu innen %llu exp %llu Rechenzeit %.3f s (%.2f %% Echtzeit)\n",
                (unsigned long long)r.z.takte, (unsigned long long)r.z.gleitTakte, (unsigned long long)r.z.wechsel,
                (unsigned long long)r.z.newton, (unsigned long long)r.z.innen, (unsigned long long)r.z.expAufrufe, r.sekunden,
                100.0 * r.sekunden / e.dauer);
    std::printf("FIR h1 %d+%zu (verw. %.1e) h2 %d+%zu (verw. %.1e) G %.4f\n", a.h1.n0, a.h1.h.size(), a.h1.verworfen, a.h2.n0,
                a.h2.h.size(), a.h2.verworfen, a.G);
    return 0;
}

// Raster: beta x kraft. Ablage: <aus>.tsv (je Punkt eine Zeile) und <aus>_steg.f32, <aus>_vrel.f32 (Fenster je Punkt hintereinander)
int modusRaster(const Args& ar)
{
    const Saite s = saiteAus(ar);
    const double fs = zahl(ar, "fs", 48000.0);
    const int nb = int(zahl(ar, "nbeta", 20)), nk = int(zahl(ar, "nkraft", 20));
    const auto betas = logReihe(zahl(ar, "beta0", 0.02), zahl(ar, "beta1", 0.18), nb);
    const auto kraefte = logReihe(zahl(ar, "kraft0", 0.1), zahl(ar, "kraft1", 3.0), nk);
    Koerper k;
    const std::string kp = text(ar, "koerper", "");
    const bool mitK = !kp.empty() && liesKoerper(kp, k);
    const LaufEin grund = laufVon(ar);
    const int threads = std::max(1, std::min(11, int(zahl(ar, "threads", 8))));
    const int nFen = int(std::lround(grund.fenster * fs));
    const std::string ziel = text(ar, "aus", "raster");
    const bool tors = zahl(ar, "torsion", 1.0) != 0.0, steif = zahl(ar, "steif", 1.0) != 0.0;
    const double f1 = zahl(ar, "f1", 17000.0), f2 = zahl(ar, "f2", 21000.0);

    std::vector<float> steg(size_t(nb) * nk * nFen), vrel(size_t(nb) * nk * nFen);
    // ganz=1: die Stegkraft des ganzen Laufs ablegen (fuer den Einsatz), auf "ganzrate" Hz ausgeduennt (Mittel ueber die Takte)
    const bool ganz = zahl(ar, "ganz", 0.0) != 0.0;
    const int duenn = std::max(1, int(std::lround(fs / zahl(ar, "ganzrate", 12000.0))));
    const int nGanz = int(std::lround(grund.dauer * fs)) / duenn;
    std::vector<float> stegGanz(ganz ? size_t(nb) * nk * nGanz : 0);
    std::vector<Zaehler> zz(size_t(nb) * nk);
    std::vector<double> sek(size_t(nb) * nk), ein1(size_t(nb) * nk), ein2(size_t(nb) * nk);
    std::atomic<int> naechste{0};
    auto arbeit = [&]() {
        for (;;) {
            const int ib = naechste.fetch_add(1);
            if (ib >= nb) break;
            Aufbau a = baue(s, fs, betas[ib], tors, steif, mitK ? &k : nullptr, f1, f2);
            for (int ik = 0; ik < nk; ++ik) {
                Aufbau lauf = a;
                if (mitK) lauf.koerper.richte(fs);
                LaufEin e = grund;
                e.kraft = kraefte[ik];
                LaufAus r = laufe(lauf, e, ganz);
                if (ganz) {
                    float* zielG = stegGanz.data() + (size_t(ib) * nk + ik) * nGanz;
                    for (int i = 0; i < nGanz; ++i) {
                        double sm = 0.0;
                        for (int j = 0; j < duenn; ++j) sm += r.ganz[size_t(i) * duenn + j];
                        zielG[i] = float(sm / duenn);
                    }
                }
                const size_t idx = size_t(ib) * nk + ik;
                std::copy(r.steg.begin(), r.steg.end(), steg.begin() + idx * nFen);
                std::copy(r.vrel.begin(), r.vrel.end(), vrel.begin() + idx * nFen);
                zz[idx] = r.z;
                sek[idx] = r.sekunden;
                ein1[idx] = r.ersterSchlupf;
                ein2[idx] = r.einsatz;
            }
        }
    };
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> th;
    for (int i = 0; i < threads; ++i) th.emplace_back(arbeit);
    for (auto& t : th) t.join();
    const double dauer = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    schreibeF32(ziel + "_steg.f32", steg);
    schreibeF32(ziel + "_vrel.f32", vrel);
    if (ganz) schreibeF32(ziel + "_ganz.f32", stegGanz);
    std::ofstream tsv(ziel + ".tsv");
    tsv << "# saite=" << s.name << " fs=" << fs << " gesetz=" << grund.gesetz << " vb=" << grund.bogen.vZiel << " beschl="
        << grund.bogen.beschl << " dauer=" << grund.dauer << " fenster=" << grund.fenster << " nfenster=" << nFen << " koerper="
        << int(mitK) << " torsion=" << int(tors) << " steif=" << int(steif) << " helmholtz=" << int(grund.helmholtzStart)
        << " f0=" << s.modeHz(1) << " Z0=" << s.z0() << " nganz=" << (ganz ? nGanz : 0) << " ganzrate=" << fs / duenn << "\n";
    tsv << "ib\tik\tbeta\tkraft\ttakte\tgleittakte\twechsel\titer\tinnen\texp\tsekunden\terster_schlupf\teinsatz\n";
    for (int ib = 0; ib < nb; ++ib)
        for (int ik = 0; ik < nk; ++ik) {
            const size_t idx = size_t(ib) * nk + ik;
            char z[256];
            std::snprintf(z, sizeof z, "%d\t%d\t%.6f\t%.6f\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%.4f\t%.5f\t%.5f\n", ib, ik, betas[ib], kraefte[ik],
                          (unsigned long long)zz[idx].takte, (unsigned long long)zz[idx].gleitTakte,
                          (unsigned long long)zz[idx].wechsel, (unsigned long long)zz[idx].newton,
                          (unsigned long long)zz[idx].innen, (unsigned long long)zz[idx].expAufrufe, sek[idx], ein1[idx], ein2[idx]);
            tsv << z;
        }
    std::printf("Raster %d x %d, %s, %s, fs %.0f, %d Threads: %.1f s\n", nb, nk, s.name.c_str(), grund.gesetz.c_str(), fs, threads, dauer);
    return 0;
}

// Punktliste: Datei mit je Zeile  beta  kraft  vb  beschl  dauer  (Messpunkte, nicht auf einem Raster).
// Ablage wie beim Raster: <aus>.tsv, <aus>_steg.f32 (Fenster am Ende), mit ganz=1 dazu <aus>_ganz.f32.
int modusPunkte(const Args& ar)
{
    const Saite s = saiteAus(ar);
    const double fs = zahl(ar, "fs", 48000.0);
    struct Punkt { double beta, kraft, vb, beschl, dauer; };
    std::vector<Punkt> pk;
    {
        std::ifstream in(text(ar, "liste", ""));
        std::string zeile;
        while (std::getline(in, zeile)) {
            if (zeile.empty() || zeile[0] == '#') continue;
            std::istringstream ss(zeile);
            Punkt q{};
            if (ss >> q.beta >> q.kraft >> q.vb >> q.beschl >> q.dauer) pk.push_back(q);
        }
    }
    if (pk.empty()) { std::fprintf(stderr, "keine Punkte\n"); return 2; }
    const LaufEin grund = laufVon(ar);
    const int threads = std::max(1, std::min(11, int(zahl(ar, "threads", 8))));
    const int nFen = int(std::lround(grund.fenster * fs));
    const bool ganz = zahl(ar, "ganz", 0.0) != 0.0;
    const int duenn = std::max(1, int(std::lround(fs / zahl(ar, "ganzrate", 12000.0))));
    double dMax = 0.0;
    for (const auto& q : pk) dMax = std::max(dMax, q.dauer);
    const int nGanz = int(std::lround(dMax * fs)) / duenn;
    const std::string ziel = text(ar, "aus", "punkte");
    const bool tors = zahl(ar, "torsion", 1.0) != 0.0, steif = zahl(ar, "steif", 1.0) != 0.0;
    const double f1 = zahl(ar, "f1", 17000.0), f2 = zahl(ar, "f2", 21000.0);
    const size_t n = pk.size();
    std::vector<float> steg(n * nFen), stegGanz(ganz ? n * nGanz : 0);
    std::vector<double> sek(n), ein1(n);
    std::atomic<size_t> naechste{0};
    auto arbeit = [&]() {
        for (;;) {
            const size_t i = naechste.fetch_add(1);
            if (i >= n) break;
            Aufbau a = baue(s, fs, pk[i].beta, tors, steif, nullptr, f1, f2);
            LaufEin e = grund;
            e.kraft = pk[i].kraft;
            e.bogen.vZiel = pk[i].vb;
            e.bogen.beschl = pk[i].beschl;
            e.dauer = pk[i].dauer;
            e.helmholtzStart = false;
            LaufAus r = laufe(a, e, ganz);
            std::copy(r.steg.begin(), r.steg.end(), steg.begin() + i * nFen);
            if (ganz) {
                const int m = std::min(nGanz, int(r.ganz.size()) / duenn);
                for (int j = 0; j < m; ++j) {
                    double sm = 0.0;
                    for (int k = 0; k < duenn; ++k) sm += r.ganz[size_t(j) * duenn + k];
                    stegGanz[i * nGanz + j] = float(sm / duenn);
                }
            }
            sek[i] = r.sekunden;
            ein1[i] = r.ersterSchlupf;
        }
    };
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> th;
    for (int i = 0; i < threads; ++i) th.emplace_back(arbeit);
    for (auto& t : th) t.join();
    schreibeF32(ziel + "_steg.f32", steg);
    if (ganz) schreibeF32(ziel + "_ganz.f32", stegGanz);
    std::ofstream tsv(ziel + ".tsv");
    tsv << "# saite=" << s.name << " fs=" << fs << " gesetz=" << grund.gesetz << " fenster=" << grund.fenster << " nfenster=" << nFen
        << " f0=" << s.modeHz(1) << " Z0=" << s.z0() << " nganz=" << (ganz ? nGanz : 0) << " ganzrate=" << fs / duenn << "\n";
    tsv << "i\tbeta\tkraft\tvb\tbeschl\tdauer\tsekunden\terster_schlupf\n";
    for (size_t i = 0; i < n; ++i) {
        char z[200];
        std::snprintf(z, sizeof z, "%zu\t%.6f\t%.6f\t%.6f\t%.6f\t%.4f\t%.4f\t%.5f\n", i, pk[i].beta, pk[i].kraft, pk[i].vb, pk[i].beschl,
                      pk[i].dauer, sek[i], ein1[i]);
        tsv << z;
    }
    std::printf("Punkte %zu, %s, %s, fs %.0f: %.1f s\n", n, s.name.c_str(), grund.gesetz.c_str(), fs,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return 0;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "Aufruf: pruefstand <zupf|lauf|raster> schluessel=wert ...\n");
        return 2;
    }
    Args ar;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        const auto p = a.find('=');
        if (p == std::string::npos) continue;
        ar[a.substr(0, p)] = a.substr(p + 1);
    }
    const std::string modus = argv[1];
    if (modus == "zupf") return modusZupf(ar);
    if (modus == "lauf") return modusLauf(ar);
    if (modus == "raster") return modusRaster(ar);
    if (modus == "punkte") return modusPunkte(ar);
    std::fprintf(stderr, "unbekannter Modus %s\n", modus.c_str());
    return 2;
}
