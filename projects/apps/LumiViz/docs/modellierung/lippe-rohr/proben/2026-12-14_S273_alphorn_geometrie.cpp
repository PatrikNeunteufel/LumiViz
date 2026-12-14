/**
 * Probe (Seitensitzung S273, LR11-1 a): wo die Verlaengerung auf Fis sitzt. Marcinnò Tab. 3 (Horn 3) ergibt mit Becher
 * Abb. 3b und Schneiders Mundstueck 3,275 m und eine Reihe +128 Cent ueber Fis; heute (LR3 a, LR19 a) werden alle Kegel und
 * der Becher gleich gestreckt. Je Ort der Verlaengerung wird ihre Laenge so gesucht, dass der Median f_n/n der Spitzen 3–12
 * derselbe ist wie heute (45,882 Hz) — die Reihe bleibt, wo der Stimmer sie heute hat. Mass wie `alphorn_spitze2`.
 * Ausgabe zusaetzlich als Bohrung (Abschnitte) fuer `alphorn_stimmen`.
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

using namespace probe;

namespace
{
constexpr double kFis1 = 46.249302838954;
constexpr double kBecher[][2] = {{0, 51.5},   {100, 51.5}, {200, 51.7}, {276, 51.6}, {303, 52.1}, {330, 53.8}, {358, 56.5},
                                 {389, 59.2}, {424, 62.0}, {465, 66.7}, {508, 74.0}, {560, 85.2}, {590, 89.5}};
constexpr double kKegel[4][3] = {{0.53992, 0.0065, 0.016}, {0.84491, 0.016, 0.0285}, {0.75484, 0.0285, 0.044}, {0.44494, 0.044, 0.0515}};

struct Geo
{
    std::string name;
    int mund = 0;                     // 0 Schneider-Kegel (heute), 1 Schneider-Napf
    double k[4] = {1, 1, 1, 1};       // Faktor je Kegel
    double becher = 1.0;              // Faktor des Bechers
    double mundrohrM = 0.0;           // Zylinder r 6,5 mm vor Kegel 1
    int frei = 0;                     // was die Suche verlaengert: 0 alle gleich, 1 Kegel 1, 2 Kegel 1–2, 3 Mundrohr, 4 Kegel 4 + Becher
};

Bohrung bohrung(const Geo& g)
{
    Bohrung b;
    if (g.mund == 0)
        b.abschnitte = {{0.023, 0.009, 0.0024}, {0.015, 0.0024, 0.0024}, {0.062, 0.0024, 0.005}};
    else
    {
        for (int i = 0; i < 23; ++i)
        {
            const auto r = [](double x) { return 0.0024 + 0.0066 * std::sqrt(std::max(0.0, 1.0 - x / 0.023)); };
            b.abschnitte.push_back({0.001, r(0.001 * i), r(0.001 * (i + 1))});
        }
        b.abschnitte.push_back({0.015, 0.0024, 0.0024});
        b.abschnitte.push_back({0.062, 0.0024, 0.005});
    }
    if (g.mundrohrM > 0.0) b.abschnitte.push_back({g.mundrohrM, 0.0065, 0.0065});
    for (int i = 0; i < 4; ++i) b.abschnitte.push_back({kKegel[i][0] * g.k[i], kKegel[i][1], kKegel[i][2]});
    for (std::size_t i = 0; i + 1 < std::size(kBecher); ++i)
        b.abschnitte.push_back({(kBecher[i + 1][0] - kBecher[i][0]) * 1e-3 * g.becher, kBecher[i][1] * 1e-3, kBecher[i + 1][1] * 1e-3});
    b.ende = Abschluss::Unbeflanscht;
    b.verluste = true;
    return b;
}

std::vector<double> spitzen(const Bohrung& b, int anzahl)
{
    const Luft l;
    std::vector<double> f;
    const double d = 0.1;
    double y0 = std::abs(eingangsImpedanz(b, 20.0, l)), y1 = std::abs(eingangsImpedanz(b, 20.0 + d, l));
    for (double x = 20.0 + 2 * d; x < 1100.0 && static_cast<int>(f.size()) < anzahl; x += d)
    {
        const double y2 = std::abs(eingangsImpedanz(b, x, l));
        if (y1 > y0 && y1 >= y2) f.push_back(x - d + 0.5 * d * (y0 - y2) / (y0 - 2 * y1 + y2));
        y0 = y1, y1 = y2;
    }
    return f;
}

double median(std::vector<double> x)
{
    std::sort(x.begin(), x.end());
    const std::size_t n = x.size();
    return n % 2 ? x[n / 2] : 0.5 * (x[n / 2 - 1] + x[n / 2]);
}

double reihe(const std::vector<double>& f)
{
    std::vector<double> q;
    for (int n = 3; n <= 12; ++n) q.push_back(f[n - 1] / n);
    return median(q);
}

Geo mitParameter(Geo g, double p)
{
    switch (g.frei)
    {
    case 0:
        for (double& x : g.k) x *= p;
        g.becher *= p;
        break;
    case 1: g.k[0] *= p; break;
    case 2: g.k[0] *= p, g.k[1] *= p; break;
    case 3: g.mundrohrM = p; break;
    case 4: g.k[3] *= p, g.becher *= p; break;
    }
    return g;
}

}  // namespace

int main()
{
    const double ziel = 45.882;  // heute (alphorn_spitze2)
    std::vector<Geo> faelle = {
        {"gleichmaessig (heute, LR3 a / LR19 a)", 0, {1, 1, 1, 1}, 1, 0, 0},
        {"nur Kegel 1 verlaengert (am Mundrohr)", 0, {1, 1, 1, 1}, 1, 0, 1},
        {"Kegel 1 und 2 gleich verlaengert", 0, {1, 1, 1, 1}, 1, 0, 2},
        {"Zylinder am Mundrohr (LR3 b)", 0, {1, 1, 1, 1}, 1, 0, 3},
        {"Kegel 4 und Becher verlaengert (am Becher)", 0, {1, 1, 1, 1}, 1, 0, 4},
        {"Kessel als Napf, gleichmaessig", 1, {1, 1, 1, 1}, 1, 0, 0},
        {"Kessel als Napf, nur Kegel 1", 1, {1, 1, 1, 1}, 1, 0, 1},
        {"Schablone Abb. 3a (L2 940, L3 825), Rest gleichmaessig", 0, {1, 940.0 / 844.91, 825.0 / 754.84, 1}, 1, 0, 0},
        {"Schablone Abb. 3a, Rest am Becher", 0, {1, 940.0 / 844.91, 825.0 / 754.84, 1}, 1, 0, 4},
        {"Kessel als Napf, Rest am Becher", 1, {1, 1, 1, 1}, 1, 0, 4},
    };
    std::printf("| Ort der Verlaengerung | Parameter | Laenge ohne Mundstueck m | S2 Cent | S3 Cent | Spanne 3–16 | Spitzen 3–16 gegen Reihe (Cent) |\n|---|---|---|---|---|---|---|\n");
    for (const Geo& g0 : faelle)
    {
        // Sekante auf den Parameter (die Reihe faellt mit der Laenge)
        double a = g0.frei == 3 ? 0.0 : 1.0, b = g0.frei == 3 ? 0.4 : (g0.frei == 0 ? 1.15 : (g0.frei == 4 ? 2.0 : 1.6));
        double fa = reihe(spitzen(bohrung(mitParameter(g0, a)), 13)) - ziel, fb = reihe(spitzen(bohrung(mitParameter(g0, b)), 13)) - ziel;
        for (int i = 0; i < 30 && std::abs(b - a) > 1e-6; ++i)
        {
            const double c = b - fb * (b - a) / (fb - fa);
            const double fc = reihe(spitzen(bohrung(mitParameter(g0, c)), 13)) - ziel;
            a = b, fa = fb, b = c, fb = fc;
            if (std::abs(fc) < 1e-4) break;
        }
        const Geo g = mitParameter(g0, b);
        const Bohrung bo = bohrung(g);
        const std::vector<double> f = spitzen(bo, 17);
        const double r = reihe(f);
        double lo = 1e9, hi = -1e9;
        std::string je;
        for (int n = 3; n <= 16; ++n)
        {
            const double c = cent(f[n - 1], n * r);
            lo = std::min(lo, c), hi = std::max(hi, c);
            char t[16];
            std::snprintf(t, sizeof t, " %+.0f", c);
            je += t;
        }
        const double mund = g.mund == 0 ? 0.1 : 0.1;
        std::printf("| %s | %.4f | %.3f | %+.1f | %+.1f | %.1f |%s |\n", g.name.c_str(), b, laenge(bo) - mund, cent(f[1], 2 * r), cent(f[2], 3 * r), hi - lo,
                    je.c_str());
        // die Bohrung fuer den Stimmer
        std::printf("BOHRUNG %s:", g.name.c_str());
        for (const Abschnitt& x : bo.abschnitte) std::printf(" %.6f,%.6f,%.6f", x.laengeM, x.radiusEinM, x.radiusAusM);
        std::printf("\n");
        std::fflush(stdout);
    }
    return 0;
}
