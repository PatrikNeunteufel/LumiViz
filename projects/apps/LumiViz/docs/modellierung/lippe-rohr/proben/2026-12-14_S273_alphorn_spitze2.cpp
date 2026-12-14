/**
 * Probe (Seitensitzung S273, LR11-1 a): wo liegt die zweite Spitze der Eingangsimpedanz des Alphorns gegen die Reihe der
 * uebrigen, und woran haengt das? Gerechnet mit `gemeinsam/Rohr` (Kettenmatrix des Kerns) an Varianten der Bohrung.
 *
 * Mass (wie Watts 2009 und Bericht 42): R = Median von f_n / n ueber die Spitzen 3–12; S2 = Cent(f_2, 2R),
 * S3 = Cent(f_3, 3R); dazu f_n gegen n · Fis1 (die Reihe des Instruments) und die Spanne der Spitzen 3–16.
 */
#include "2026-12-14_S273_alphorn_gemein.hpp"

#include <functional>

using namespace probe;

namespace
{
constexpr double kFis1 = 46.249302838954;

// Marcinnò Tab. 3 Horn 3 (m) und Becher Abb. 3b (Bogenlaenge mm, Radius mm) wie `Bohrungen.cpp`
constexpr double kBecher[][2] = {{0, 51.5},   {100, 51.5}, {200, 51.7}, {276, 51.6}, {303, 52.1}, {330, 53.8}, {358, 56.5},
                                 {389, 59.2}, {424, 62.0}, {465, 66.7}, {508, 74.0}, {560, 85.2}, {590, 89.5}};

enum class Mund
{
    Schneider,        // heute: Kessel als Kegel r 9 → 2,4 mm ueber 23 mm, Engnis 15 mm, Rueckbohrung 62 mm auf r 5 mm
    SchneiderNapf,    // Kessel nach Schneider als Napf: Paraboloid r 9 → 2,4 mm ueber 23 mm (Volumen eines Napfs)
    SchneiderZylinder,// Kessel als Zylinder r 9 mm, 23 mm tief, dann Engnis (groesstes Volumen bei Schneiders Massen)
    WerkbankA,        // S202 a: Kegel r 9,5 → 2,75 ueber 25 mm, Seele 5 mm, Rueckbohrung 40 mm auf R1
    WerkbankB,        // S202 b: Kegel r 9,5 → 6,0 ueber 25 mm, 6,0 → 2,75 ueber 6 mm, Seele 5 mm, Rueckbohrung 40 mm
    Ohne,             // ohne Mundstueck (Impedanz an R1)
    AnDerSeele,       // Messort hinter dem Kessel: Engnis und Rueckbohrung, ohne Kessel
};

struct Var
{
    std::string name;
    Mund mund = Mund::Schneider;
    double streckung = kAlphornStreckung;
    bool verluste = true;
    double c = 343.2, rho = 1.2041;
    int ende = 0;  // 0 Silva ungeflanscht (der Kern), 1 geflanscht (kleine ka), 2 ungeflanscht kleine ka
    double mundrohrM = 0.0;  // Zylinder r 6,5 mm zwischen Mundstueck und Kegel 1 (LR3 b)
    bool becherStrecken = true;
};

std::vector<Abschnitt> mundstueck(Mund m)
{
    std::vector<Abschnitt> a;
    const double r1 = 0.0065;
    switch (m)
    {
    case Mund::Schneider:
        a = {{0.023, 0.009, 0.0024}, {0.015, 0.0024, 0.0024}, {0.062, 0.0024, 0.005}};
        break;
    case Mund::SchneiderNapf:
        // r(x) = 2,4 + 6,6 · √(1 − x/23) mm, in 23 Kegeln (Paraboloid: Flaeche linear in der Tiefe)
        for (int i = 0; i < 23; ++i)
        {
            const auto r = [](double x) { return 0.0024 + 0.0066 * std::sqrt(std::max(0.0, 1.0 - x / 0.023)); };
            a.push_back({0.001, r(0.001 * i), r(0.001 * (i + 1))});
        }
        a.push_back({0.015, 0.0024, 0.0024});
        a.push_back({0.062, 0.0024, 0.005});
        break;
    case Mund::SchneiderZylinder:
        a = {{0.020, 0.009, 0.009}, {0.003, 0.009, 0.0024}, {0.015, 0.0024, 0.0024}, {0.062, 0.0024, 0.005}};
        break;
    case Mund::WerkbankA:
        a = {{0.025, 0.0095, 0.00275}, {0.005, 0.00275, 0.00275}, {0.040, 0.00275, r1}};
        break;
    case Mund::WerkbankB:
        a = {{0.025, 0.0095, 0.006}, {0.006, 0.006, 0.00275}, {0.005, 0.00275, 0.00275}, {0.040, 0.00275, r1}};
        break;
    case Mund::Ohne:
        break;
    case Mund::AnDerSeele:
        a = {{0.015, 0.0024, 0.0024}, {0.062, 0.0024, 0.005}};
        break;
    }
    return a;
}

Bohrung bohrung(const Var& v)
{
    Bohrung b;
    b.abschnitte = mundstueck(v.mund);
    const double s = v.streckung;
    if (v.mundrohrM > 0.0) b.abschnitte.push_back({v.mundrohrM, 0.0065, 0.0065});
    b.abschnitte.push_back({0.53992 * s, 0.0065, 0.016});
    b.abschnitte.push_back({0.84491 * s, 0.016, 0.0285});
    b.abschnitte.push_back({0.75484 * s, 0.0285, 0.044});
    b.abschnitte.push_back({0.44494 * s, 0.044, 0.0515});
    const double sb = v.becherStrecken ? s : 1.0;
    for (std::size_t i = 0; i + 1 < std::size(kBecher); ++i)
        b.abschnitte.push_back({(kBecher[i + 1][0] - kBecher[i][0]) * 1e-3 * sb, kBecher[i][1] * 1e-3, kBecher[i + 1][1] * 1e-3});
    b.ende = Abschluss::Unbeflanscht;
    b.verluste = v.verluste;
    return b;
}

Komplex impedanz(const Var& v, const Bohrung& b, const Luft& l, double f)
{
    if (v.ende == 0) return eingangsImpedanz(b, f, l);
    const Kettenmatrix km = kettenmatrix(b, f, l);
    const double a = b.abschnitte.back().radiusAusM;
    const double zc = l.dichte * l.schall / (std::numbers::pi * a * a);
    const double ka = 2.0 * std::numbers::pi * f / l.schall * a;
    const Komplex zl = v.ende == 1 ? zc * Komplex(0.5 * ka * ka, 0.8216 * ka) : zc * Komplex(0.25 * ka * ka, 0.6133 * ka);
    return (km.a * zl + km.b) / (km.c * zl + km.d);
}

std::vector<double> spitzen(const Var& v, int anzahl)
{
    Luft l;
    l.schall = v.c;
    l.dichte = v.rho;
    const Bohrung b = bohrung(v);
    std::vector<double> f;
    const double d = 0.1;
    double y0 = std::abs(impedanz(v, b, l, 20.0)), y1 = std::abs(impedanz(v, b, l, 20.0 + d));
    for (double x = 20.0 + 2 * d; x < 1400.0 && static_cast<int>(f.size()) < anzahl; x += d)
    {
        const double y2 = std::abs(impedanz(v, b, l, x));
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

}  // namespace

int main()
{
    const double fem[] = {0, 0, 94.11, 146.83, 196.97, 246.98, 296.51, 343.50, 388.71, 436.02, 487.77, 537.15};
    {
        std::vector<double> q;
        for (int n = 3; n <= 11; ++n) q.push_back(fem[n] / n);
        const double r = median(q);
        std::printf("Marcinno FEM Tab. 2 (verlustfrei, c 340, Schallwand): R(3–11) = %.3f Hz, S2 = %+.1f Cent, S3 = %+.1f Cent\n\n", r,
                    cent(fem[2], 2 * r), cent(fem[3], 3 * r));
    }
    std::vector<Var> v;
    v.push_back({"heute (Schneider-Kegel, gestreckt, Verluste, Silva)"});
    { Var x{"ohne Verluste"}; x.verluste = false; v.push_back(x); }
    { Var x{"ungestreckt (3,24 m wie Marcinno Tab. 3)"}; x.streckung = 1.0; v.push_back(x); }
    { Var x{"ungestreckt, ohne Verluste, c 340, rho 1,225 (wie Marcinnos FEM)"}; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; v.push_back(x); }
    { Var x{"dasselbe, geflanscht (kleine ka)"}; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; x.ende = 1; v.push_back(x); }
    { Var x{"dasselbe, ungeflanscht kleine ka"}; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; x.ende = 2; v.push_back(x); }
    { Var x{"FEM-Fall mit Mundstueck Werkbank b, geflanscht"}; x.mund = Mund::WerkbankB; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; x.ende = 1; v.push_back(x); }
    { Var x{"FEM-Fall mit Schneider-Napf, geflanscht"}; x.mund = Mund::SchneiderNapf; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; x.ende = 1; v.push_back(x); }
    { Var x{"FEM-Fall mit Schneider-Napf, Silva"}; x.mund = Mund::SchneiderNapf; x.streckung = 1.0; x.verluste = false; x.c = 340; x.rho = 1.225; v.push_back(x); }
    { Var x{"Kessel als Napf (Paraboloid, Schneiders Masse)"}; x.mund = Mund::SchneiderNapf; v.push_back(x); }
    { Var x{"Kessel als Zylinder r 9 mm (groesstes Volumen)"}; x.mund = Mund::SchneiderZylinder; v.push_back(x); }
    { Var x{"Mundstueck Werkbank a"}; x.mund = Mund::WerkbankA; v.push_back(x); }
    { Var x{"Mundstueck Werkbank b"}; x.mund = Mund::WerkbankB; v.push_back(x); }
    { Var x{"ohne Mundstueck (Messort R1)"}; x.mund = Mund::Ohne; v.push_back(x); }
    { Var x{"Messort an der Seele (ohne Kessel)"}; x.mund = Mund::AnDerSeele; v.push_back(x); }
    { Var x{"Becher nicht gestreckt (nur Kegel)"}; x.becherStrecken = false; v.push_back(x); }
    { Var x{"geflanscht (kleine ka) statt Silva"}; x.ende = 1; v.push_back(x); }
    { Var x{"Mundrohr 100 mm Zylinder (LR3 b), Kegel gestreckt wie heute"}; x.mundrohrM = 0.1; v.push_back(x); }
    { Var x{"Mundrohr 226 mm Zylinder (LR3 b, S202 O2), ungestreckt"}; x.mundrohrM = 0.226; x.streckung = 1.0; v.push_back(x); }

    std::printf("| Variante | Laenge m | f2 Hz | R Hz | S2 Cent | S3 Cent | f2 gg. 2·Fis1 | Median 3–12 gg. Fis-Reihe | Spanne 3–16 |\n|---|---|---|---|---|---|---|---|---|\n");
    for (const Var& x : v)
    {
        const std::vector<double> f = spitzen(x, 17);
        if (f.size() < 16)
        {
            std::printf("| %s | zu wenige Spitzen |\n", x.name.c_str());
            continue;
        }
        std::vector<double> q;
        for (int n = 3; n <= 12; ++n) q.push_back(f[n - 1] / n);
        const double r = median(q);
        double lo = 1e9, hi = -1e9;
        for (int n = 3; n <= 16; ++n)
        {
            const double c = cent(f[n - 1], n * r);
            lo = std::min(lo, c), hi = std::max(hi, c);
        }
        std::printf("| %s | %.3f | %.2f | %.3f | %+.1f | %+.1f | %+.1f | %+.1f | %.1f |\n", x.name.c_str(), laenge(bohrung(x)), f[1], r, cent(f[1], 2 * r),
                    cent(f[2], 3 * r), cent(f[1], 2 * kFis1), cent(r, kFis1), hi - lo);
        if (x.c == 340 && !x.verluste)
        {
            std::printf("|   gegen FEM je Spitze 2–11 (Cent) |");
            for (int n = 2; n <= 11; ++n) std::printf(" %+.0f", cent(f[n - 1], fem[n]));
            std::printf(" |\n");
        }
    }
    return 0;
}
