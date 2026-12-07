// S252, Herleitung §9.1: wie viel haengt an der Abschlussimpedanz ueber ka = 1? Gemeinsamer Teil der beiden Proben
// (…_abschluss_schleife.cpp, …_abschluss_alphorn.cpp); wird nach der jeweiligen Probe aus S250 eingebunden.
//   a  wie heute (`abschlussImpedanz`): Z_c (ka^2 / 4 + 0,6133 i ka), ohne Grenze
//   b  unbeflanschtes Rohr ueber den ganzen Bereich: R = -|R| exp(-2 i k l) mit den rationalen Naeherungen nach
//      Silva, Guillemain, Kergomard, Mallaroni, Norris 2009 (J. Sound Vib. 322) — **Beiwerte aus dem Gedaechtnis,
//      Quelle nachzulesen**; geprueft an den Grenzfaellen (kleine ka -> a, grosse ka -> Z_c)
//   c  Kolben in unendlicher Schallwand: Z_c (1 - J1(2ka) / ka + i H1(2ka) / ka), Struve H1 nach Aarts & Janssen 2003
//      (Naeherung, ebenfalls aus dem Gedaechtnis)
// Pegel: aus der abgestrahlten Leistung W = 1/2 |U_Ende|^2 Re Z_L, ueber alle Richtungen gemittelt in 1 m
// (p_eff^2 = rho c W / (4 pi)); bei kleinen ka ist das der Monopol aus S252. Dazu "a wie S252": der Monopol aus U_Ende.
#pragma once

namespace abschluss
{

inline Komplex zA(double ka, double zc) { return zc * Komplex(ka * ka / 4.0, 0.6133 * ka); }

inline Komplex zB(double ka, double zc)
{
    const double x = ka * ka;
    const double betrag = (1.0 + 0.800 * x) / (1.0 + (0.5 + 0.800) * x + 0.266 * x * x + 0.0263 * x * x * x);
    const double la = 0.6133 * (1.0 + 0.0599 * x) / (1.0 + 0.238 * x - 0.0153 * x * x + 0.00150 * x * x * x);  // l / a
    const Komplex r = -betrag * std::exp(Komplex(0.0, -2.0 * ka * la));
    return zc * (1.0 + r) / (1.0 - r);
}

inline Komplex zC(double ka, double zc)
{
    const double x = 2.0 * ka;
    if (x < 1e-6) return zc * Komplex(ka * ka / 2.0, 8.0 * ka / (3.0 * kPi));
    const double j1 = std::cyl_bessel_j(1.0, x), j0 = std::cyl_bessel_j(0.0, x);
    const double h1 = 2.0 / kPi - j0 + (16.0 / kPi - 5.0) * std::sin(x) / x + (12.0 - 36.0 / kPi) * (1.0 - std::cos(x)) / (x * x);
    return zc * Komplex(1.0 - j1 / ka, h1 / ka);
}

inline double aDb(double f)
{
    const double f2 = f * f;
    const double ra = 12194.0 * 12194.0 * f2 * f2 /
                      ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
}

struct Art
{
    const char* name;
    Komplex (*z)(double, double);
};
const Art kArten[3] = {{"a", zA}, {"b", zB}, {"c", zC}};

/// p_eff^2 in 1 m je Einheit Fluss am Eingang (Leistung, ueber alle Richtungen gemittelt), dazu die Eingangsimpedanz.
inline double pegel2(const Bohrung& b, double hz, const Art& art, Komplex* zin = nullptr, bool monopol = false)
{
    const Luft luft;
    const double r = b.abschnitte.back().radiusAusM;
    const double zc = luft.dichte * luft.schall / (kPi * r * r), ka = 2.0 * kPi * hz / luft.schall * r;
    const Komplex zl = art.z(ka, zc);
    const Kettenmatrix k = kettenmatrix(b, hz, luft);
    const Komplex nenner = k.c * zl + k.d;
    if (zin) *zin = (k.a * zl + k.b) / nenner;
    const double u2 = std::norm(1.0 / nenner);
    if (monopol)
    {
        const double p = 2.0 * kPi * hz * luft.dichte / (4.0 * kPi);
        return 0.5 * p * p * u2;
    }
    return luft.dichte * luft.schall * 0.5 * u2 * zl.real() / (4.0 * kPi);
}

inline void rechne(const char* name, const Bohrung& b)
{
    const double r = b.abschnitte.back().radiusAusM;
    const Luft luft;
    std::printf("\n######## %s — Radius am Ende %.1f mm, ka = 1 bei %.0f Hz, ka = 2 bei %.0f Hz\n", name, r * 1e3, luft.schall / (2.0 * kPi * r),
                luft.schall / (kPi * r));
    {
        const double zc = 1.0;
        std::printf("  Grenzfaelle Z / Z_c:  ka 0,1: a %.5f%+.5fi  b %.5f%+.5fi  c %.5f%+.5fi | ka 1: a %.3f%+.3fi b %.3f%+.3fi c %.3f%+.3fi | "
                    "ka 3: a %.2f%+.2fi b %.3f%+.3fi c %.3f%+.3fi | ka 10: b %.3f%+.3fi c %.3f%+.3fi\n",
                    zA(0.1, zc).real(), zA(0.1, zc).imag(), zB(0.1, zc).real(), zB(0.1, zc).imag(), zC(0.1, zc).real(), zC(0.1, zc).imag(),
                    zA(1, zc).real(), zA(1, zc).imag(), zB(1, zc).real(), zB(1, zc).imag(), zC(1, zc).real(), zC(1, zc).imag(), zA(3, zc).real(),
                    zA(3, zc).imag(), zB(3, zc).real(), zB(3, zc).imag(), zC(3, zc).real(), zC(3, zc).imag(), zB(10, zc).real(), zB(10, zc).imag(),
                    zC(10, zc).real(), zC(10, zc).imag());
    }
    // Spitzen der Eingangsimpedanz
    std::vector<std::vector<std::pair<double, double>>> spitzen(3);
    for (int a = 0; a < 3; ++a)
    {
        double v1 = 0.0, v2 = 0.0;
        for (double f = 20.0; f <= 1600.0; f += 0.1)
        {
            Komplex z;
            (void)pegel2(b, f, kArten[a], &z);
            const double v = std::abs(z);
            if (f > 20.15 && v2 > v1 && v2 >= v)
            {
                const double d = 0.5 * (v1 - v) / (v1 - 2.0 * v2 + v);
                spitzen[a].push_back({f - 0.1 + d * 0.1, v2 - 0.25 * (v1 - v) * d});
            }
            v1 = v2;
            v2 = v;
        }
    }
    std::printf("  Spitzen der Eingangsimpedanz: n, a: Hz, MOhm | b - a: Cent, Hoehe %% | c - a: Cent, Hoehe %%\n");
    for (std::size_t n = 0; n < 16 && n < spitzen[0].size(); ++n)
    {
        std::printf("   %2zu  %7.1f  %6.2f |", n + 1, spitzen[0][n].first, spitzen[0][n].second / 1e6);
        for (int a = 1; a < 3; ++a)
        {
            if (n >= spitzen[a].size())
            {
                std::printf("     -      -    |");
                continue;
            }
            std::printf("  %+6.1f  %+6.1f  |", 1200.0 * std::log2(spitzen[a][n].first / spitzen[0][n].first),
                        100.0 * (spitzen[a][n].second / spitzen[0][n].second - 1.0));
        }
        std::printf("\n");
    }
    // Uebertragung in Terzen (ueber die Terz gemittelte Leistung je Fluss am Eingang)
    std::printf("  Pegel in 1 m je Fluss am Eingang, Terzmittel, dB gegen 'a wie S252' (Monopol aus dem Fluss am Ende):\n");
    std::printf("   Terz Hz    ka   | a Leistung   b Leistung   c Leistung\n");
    for (int t = -6; t <= 9; ++t)
    {
        const double fm = 1000.0 * std::pow(2.0, t / 3.0);
        double s[4] = {0, 0, 0, 0};
        const int m = 200;
        for (int i = 0; i < m; ++i)
        {
            const double f = fm * std::pow(2.0, (i + 0.5) / m / 3.0 - 1.0 / 6.0);
            s[0] += pegel2(b, f, kArten[0], nullptr, true);
            for (int a = 0; a < 3; ++a) s[a + 1] += pegel2(b, f, kArten[a]);
        }
        std::printf("   %6.0f  %5.2f  |   %+6.2f      %+6.2f       %+6.2f\n", fm, 2.0 * kPi * fm / luft.schall * r, 10.0 * std::log10(s[1] / s[0]),
                    10.0 * std::log10(s[2] / s[0]), 10.0 * std::log10(s[3] / s[0]));
    }
    // Musterspektren: Ton 233 Hz, Fluss am Eingang bis zum Schwerpunkt flach, dann 6 oder 12 dB je Oktave
    std::printf("  A-bewerteter Pegel eines Tons 233,08 Hz (Teiltoene bis 12 kHz), b - a(S252) und c - a(S252) in dB:\n");
    for (const double eck : {700.0, 1500.0, 2500.0})
        for (const double abfall : {6.0, 12.0})
        {
            double s[3] = {0, 0, 0};
            for (int n = 1; n * 233.08 < 12000.0; ++n)
            {
                const double f = n * 233.08;
                const double u2 = f <= eck ? 1.0 : std::pow(10.0, -0.1 * abfall * std::log2(f / eck));
                const double w = u2 * std::pow(10.0, 0.1 * aDb(f));
                s[0] += w * pegel2(b, f, kArten[0], nullptr, true);
                s[1] += w * pegel2(b, f, kArten[1]);
                s[2] += w * pegel2(b, f, kArten[2]);
            }
            std::printf("   flach bis %4.0f Hz, dann %2.0f dB/Okt:  b %+5.2f   c %+5.2f\n", eck, abfall, 10.0 * std::log10(s[1] / s[0]),
                        10.0 * std::log10(s[2] / s[0]));
        }
}

}  // namespace abschluss
