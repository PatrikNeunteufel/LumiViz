/**
 * @file Bohrungen.cpp
 * @brief Klasse 7: die vermessenen Bohrungen (Quellen im Kopf von `Bohrungen.hpp`; die Zahlen wie in den Proben
 *        `…_S250_eingangsglied.cpp`, `…_S252_trompete_sw2.cpp`, `…_S250_alphorn.cpp`)
 */
#include "InstrumentModels/blech/Bohrungen.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace lumi::core_models::blech
{

namespace
{

/// Ein Bessel-Horn r(x) = b·(−x)^(−γ) aus Laenge, Anfangs- und Endradius (Braden 2006 Gl. 5.4), in `stuecke` Kegeln.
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

// Braden 2006 Abb. 5.3: Glied 1 (Mundstueck und Mundrohr), x und r in cm (Herleitung §1.1)
constexpr double kBradenGlied1[][2] = {
    {0.000, 1.2868},  {0.897, 1.2288},  {1.408, 1.1124},  {1.708, 1.0071},  {1.878, 0.9090},  {2.049, 0.8252},  {2.175, 0.7454},
    {2.261, 0.6763},  {2.390, 0.6108},  {2.516, 0.5527},  {2.602, 0.5019},  {2.731, 0.4546},  {2.857, 0.4108},  {3.157, 0.3710},
    {4.523, 0.4108},  {5.761, 0.4546},  {6.957, 0.5019},  {7.809, 0.5527},  {7.897, 0.5562},  {7.897, 0.6290},  {9.945, 0.6000},
    {11.056, 0.6000}, {11.823, 0.6072}, {13.275, 0.6145}, {14.215, 0.6218}, {15.026, 0.6290}, {17.075, 0.6325}, {18.823, 0.6398},
    {20.105, 0.6470}, {21.985, 0.6543}, {24.204, 0.6580}, {26.126, 0.6653}};

// Harrison-Harsley 2018 Abb. 4.15: x in m, Radius in mm (Herleitung §10.1)
constexpr double kSmithWatkins[][2] = {
    {0.00000, 8.669}, {0.00100, 8.150}, {0.00199, 7.640}, {0.00299, 6.899}, {0.00399, 6.149}, {0.00500, 4.794}, {0.00600, 3.691}, {0.00700, 2.766},
    {0.00800, 2.476}, {0.00899, 2.230}, {0.00999, 2.081}, {0.01200, 2.040}, {0.01599, 2.040}, {0.05230, 2.900}, {0.05730, 3.101}, {0.06230, 3.249},
    {0.06729, 3.401}, {0.07230, 3.549}, {0.07730, 3.751}, {0.08230, 3.899}, {0.08729, 4.050}, {0.08739, 4.850}, {0.08829, 4.800}, {0.08840, 4.349},
    {0.09130, 4.349}, {0.09630, 4.400}, {0.09830, 4.349}, {0.16029, 5.049}, {0.21030, 5.399}, {0.26029, 5.701}, {0.28530, 5.850}, {0.31830, 5.876},
    {0.72630, 5.876}, {0.74130, 5.900}, {0.84130, 5.900}, {0.94130, 6.451}, {0.98130, 6.899}, {1.03130, 7.451}, {1.04130, 7.649}, {1.08130, 8.251},
    {1.13130, 9.149}, {1.14131, 9.401}, {1.18131, 10.249}, {1.24231, 12.250}, {1.28831, 15.002}, {1.30380, 16.549}, {1.31730, 18.301},
    {1.32731, 20.202}, {1.33531, 22.351}, {1.34330, 24.699}, {1.34831, 27.299}, {1.35431, 30.152}, {1.35881, 33.350}, {1.36381, 36.902},
    {1.36780, 40.700}, {1.37130, 45.002}, {1.37580, 49.751}, {1.37830, 54.901}, {1.38131, 63.502}};
constexpr std::size_t kSwZylVon = 31, kSwZylBis = 34;  // der Zylinder 0,31830–0,84130 m (r 5,876–5,900 mm)
constexpr double kSwZylRadiusM = 0.005888;

// Marcinnò u. a. 2026 Abb. 3b (S249 §4): Bogenlaenge mm, Radius mm
constexpr double kAlphornBecher[][2] = {{0, 51.5},   {100, 51.5}, {200, 51.7}, {276, 51.6}, {303, 52.1}, {330, 53.8}, {358, 56.5},
                                        {389, 59.2}, {424, 62.0}, {465, 66.7}, {508, 74.0}, {560, 85.2}, {590, 89.5}};

}  // namespace

GeteilteBohrung posauneConn88H()
{
    GeteilteBohrung p;
    p.herkunft = "Conn 88H nach Braden 2006 Tab. 5.1 und Abb. 5.3 (LR7 a)";
    for (std::size_t i = 0; i + 1 < std::size(kBradenGlied1); ++i)
    {
        const double l = (kBradenGlied1[i + 1][0] - kBradenGlied1[i][0]) * 0.01;
        if (l > 1e-9) p.eingang.abschnitte.push_back({l, kBradenGlied1[i][1] * 0.01, kBradenGlied1[i + 1][1] * 0.01});
    }
    p.eingang.verluste = true;
    p.zylinderRadiusM = 0.00695;
    p.zylinderLaengeM = 1.39439;
    p.rest.abschnitte = {{0.26910, 0.00725, 0.00725}, {0.21990, 0.00755, 0.00990}, {0.06732, 0.00990, 0.00990}, {0.05336, 0.01053, 0.01105}};
    constexpr double bessel[4][4] = {{0.15042, 0.01105, 0.01507, 1.260}, {0.15042, 0.01507, 0.02228, 0.894},
                                     {0.09685, 0.02228, 0.04118, 0.494}, {0.05593, 0.04118, 0.10860, 1.110}};
    for (const auto& s : bessel)
        for (const Abschnitt& x : besselHorn(s[0], s[1], s[2], s[3])) p.rest.abschnitte.push_back(x);
    p.rest.ende = Abschluss::Unbeflanscht;
    p.rest.verluste = true;
    return p;
}

GeteilteBohrung trompeteSmithWatkins(double stimmzugM)
{
    GeteilteBohrung t;
    t.herkunft = "Smith-Watkins nach Harrison-Harsley 2018 Abb. 4.15, Stimmzug 21 mm (LR22 a, LF2 a)";
    if (stimmzugM != kTrompeteStimmzugM) t.herkunft = "Smith-Watkins nach Harrison-Harsley 2018 Abb. 4.15, Stimmzug als Probe";
    const auto fuege = [](Bohrung& b, std::size_t von, std::size_t bis) {
        for (std::size_t i = von; i < bis; ++i)
        {
            const double l = kSmithWatkins[i + 1][0] - kSmithWatkins[i][0];
            if (l > 1e-9) b.abschnitte.push_back({l, kSmithWatkins[i][1] * 1e-3, kSmithWatkins[i + 1][1] * 1e-3});
        }
    };
    fuege(t.eingang, 0, kSwZylVon);
    t.zylinderRadiusM = kSwZylRadiusM;
    t.zylinderLaengeM = kSmithWatkins[kSwZylBis][0] - kSmithWatkins[kSwZylVon][0] + stimmzugM;
    fuege(t.rest, kSwZylBis, std::size(kSmithWatkins) - 1);
    t.rest.ende = Abschluss::Unbeflanscht;
    return t;
}

Bohrung alphorn() { return alphorn(kAlphornKegel1M); }

Bohrung alphorn(double kegel1M)
{
    Bohrung b;
    b.herkunft = "Alphorn: Mundstueck Schneider 1995 mit Kessel als Napf, Kegel Marcinno u. a. 2026 Tab. 3 Horn 3, Becher Abb. 3b, "
                 "Verlaengerung auf Fis in Kegel 1 (LR11-2 a, 3,400 m nach LF2 a)";
    // Kessel als Napf (LR11-2 a): Paraboloid r = 2,4 mm + 6,6 mm · √(1 − x / 23 mm), in Scheiben zu 1 mm
    const auto napf = [](double x) { return 0.0024 + 0.0066 * std::sqrt(std::max(0.0, 1.0 - x / 0.023)); };
    for (int i = 0; i < 23; ++i) b.abschnitte.push_back({0.001, napf(0.001 * i), napf(0.001 * (i + 1))});
    b.abschnitte.push_back({0.015, 0.0024, 0.0024});
    b.abschnitte.push_back({0.062, 0.0024, 0.005});
    b.abschnitte.push_back({kegel1M, 0.0065, 0.016});
    b.abschnitte.push_back({0.84491, 0.016, 0.0285});
    b.abschnitte.push_back({0.75484, 0.0285, 0.044});
    b.abschnitte.push_back({0.44494, 0.044, 0.0515});
    for (std::size_t i = 0; i + 1 < std::size(kAlphornBecher); ++i)
        b.abschnitte.push_back({(kAlphornBecher[i + 1][0] - kAlphornBecher[i][0]) * 1e-3, kAlphornBecher[i][1] * 1e-3, kAlphornBecher[i + 1][1] * 1e-3});
    b.ende = Abschluss::Unbeflanscht;
    b.verluste = true;
    return b;
}

}  // namespace lumi::kern::blech
