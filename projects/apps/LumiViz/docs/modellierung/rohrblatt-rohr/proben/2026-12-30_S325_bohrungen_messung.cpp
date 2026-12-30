/**
 * 37-2 (S325): the bores of clarinet, oboe and bassoon in `InstrumentModels/woodwind` against published measurements.
 *
 * Usage: 2026-12-30_S325_bohrungen_messung.exe <part>
 *   tuning    first three resonances per fingering, played air (26.85 °C)
 *   debut     clarinet: f2/f1 per fingering against Debut et al. 2005 Figs. 13 and 14 (18.5 °C)
 *   curves    oboe B♭3 against Mamou-Mani et al. Fig. 10, bassoon B♭1 and F3 against Grothe 2014 Fig. 2.13
 *   lattice   cutoff frequency per fingering, the two empirical definitions of Petersen et al. 2021 (eqs. 2 and 4)
 *   radiation flow per opening and radiating flow at the first harmonics
 * Build: 2026-12-30_S325_bohrungen_bau.bat
 */
#include "InstrumentModels/woodwind/Bores.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
double keyHz(int key) { return 440.0 * std::pow(2.0, (key - 69) / 12.0); }

std::string noteName(int key)
{
    static const char* const n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return n[key % 12] + std::to_string(key / 12 - 1);
}

void parallel(std::size_t n, const std::function<void(std::size_t)>& f)
{
    std::vector<std::jthread> pool;
    const std::size_t threads = 8;
    for (std::size_t t = 0; t < threads; ++t)
        pool.emplace_back([&, t] {
            for (std::size_t i = t; i < n; i += threads) f(i);
        });
}

std::vector<ImpedanceMode> modes(const Bore& b, double from, double to, std::size_t count, const Air& air)
{
    return modesFromMagnitude([&](double f) { return std::abs(inputImpedance(b, f, air)); }, from, to, 1.0, count);
}

void summary(const char* what, const std::vector<double>& v)
{
    double m = 0.0, s = 0.0;
    for (const double x : v) m += x / static_cast<double>(v.size());
    for (const double x : v) s += (x - m) * (x - m) / static_cast<double>(v.size() - 1);
    std::printf("  %s: mean %+.1f, sigma %.1f, %+.1f to %+.1f\n", what, m, std::sqrt(s), *std::min_element(v.begin(), v.end()),
                *std::max_element(v.begin(), v.end()));
}

void tuningOf(const wood::Woodwind& w, double from)
{
    const Air air = airAt(26.85);
    std::vector<std::vector<ImpedanceMode>> all(w.fingerings.size());
    parallel(all.size(), [&](std::size_t i) { all[i] = modes(fingeredBore(w, w.fingerings[i]), from, 3000.0, 3, air); });
    std::printf("\n%s (volume %.2f cm3)\n", w.name.c_str(), w.bore.inputVolumeM3 * 1e6);
    std::vector<double> c[3];
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const wood::Fingering& f = w.fingerings[i];
        const auto& m = all[i];
        const auto r = static_cast<std::size_t>(f.resonance - 1);
        const double off = cents(m[r].hz, keyHz(f.key));
        c[r].push_back(off);
        std::printf("  %-4s res %d %+6.0f cents  f %.1f %.1f %.1f  f2/f1 %.3f f3/f1 %.3f  |Z| %.1f %.1f %.1f MPa s/m3  Q %.1f %.1f\n",
                    noteName(f.key).c_str(), f.resonance, off, m[0].hz, m[1].hz, m[2].hz, m[1].hz / m[0].hz, m[2].hz / m[0].hz,
                    m[0].peak / 1e6, m[1].peak / 1e6, m[2].peak / 1e6, m[0].q, m[1].q);
    }
    if (!c[0].empty()) summary("first resonance", c[0]);
    if (c[1].size() > 1) summary("second resonance", c[1]);
}

void tuning()
{
    tuningOf(wood::clarinet(), 60.0);
    for (const double v : {0.253e-6, 0.30e-6, 0.35e-6, 0.40e-6, 0.45e-6})
    {
        wood::Woodwind o = wood::oboe();
        o.bore.inputVolumeM3 = v;
        tuningOf(o, 100.0);
    }
    for (const double v : {0.0, wood::kBassoonReedVolumeM3})
    {
        wood::Woodwind b = wood::bassoon();
        b.bore.inputVolumeM3 = v;
        tuningOf(b, 30.0);
    }
}

void debut()
{
    // read from the page image (130 dpi): written e … a'#, cents
    const double fig13[] = {-31, -19.5, -14, -12, -10, -10, -4, -4.5, -5.3, -7.8, -10.6, -4.4, -6.5, -8, -15, 1, -0.6, 2.8, -63.6};
    const double theory13[] = {-25.5, -12.7, -10.6, -10.6, -9.5, -13, -11, -16, -11.4, -22.8, -20.5, -14.4, -12.6, -20.9, -20.3, -3.8, -17.8, -14, -67};
    const double fig14[] = {-20, -5, -6, -9, -10, -11, -2, -4, -1.5, -1, 1, 14, 17, 21.5, 20, 43, 45, 47, -63};
    const char* const written[] = {"e", "f", "f#", "g", "g#", "a", "a#", "b", "c'", "c'#", "d'", "d'#", "e'", "f'", "f'#", "g'", "g'#", "a'", "a'#"};
    const Air air = airAt(18.5);
    const wood::Woodwind real = wood::clarinet();
    // stepwise: the holes 1 … n open without gaps (the scheme of the text, S. 24)
    const auto stepwise = [&](std::size_t i) {
        static const int count[] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 15, 16, 18, 19, 20, 21, 22};
        wood::Fingering f;
        for (int h = 0; h < 24; ++h)
            if (std::stoi(real.holeNames[static_cast<std::size_t>(h)]) <= count[i]) f.open.push_back(h);
        return f;
    };
    struct Row
    {
        double inter[3] = {}, reg[3] = {};
    };
    std::vector<Row> rows(19);
    parallel(19, [&](std::size_t i) {
        for (int variant = 0; variant < 3; ++variant)
        {
            wood::Woodwind w = real;
            if (variant == 1)
                for (ToneHole& h : w.bore.holes) h.outerRadiusM = 0.0;
            wood::Fingering f = variant == 2 ? stepwise(i) : w.fingerings[i];
            const auto m = modes(fingeredBore(w, f), 60.0, 3000.0, 2, air);
            rows[i].inter[variant] = (m[1].hz / (3.0 * m[0].hz) - 1.0) / 5.78e-4;
            for (std::size_t h = 0; h < w.holeNames.size(); ++h)
                if (w.holeNames[h] == "24" && std::find(f.open.begin(), f.open.end(), static_cast<int>(h)) == f.open.end())
                    f.open.push_back(static_cast<int>(h));
            const auto r = modes(fingeredBore(w, f), 60.0, 3000.0, 2, air);
            rows[i].reg[variant] = (r[1].hz / (3.0 * m[0].hz) - 1.0) / 5.78e-4;
        }
    });
    std::printf("written | Fig. 13 measured, Debut's theory | here, infinite flange, stepwise || Fig. 14 measured | here, infinite flange, stepwise\n");
    double s13[4] = {}, s14[3] = {}, m13[4] = {}, m14[3] = {};
    for (std::size_t i = 0; i < 19; ++i)
    {
        const Row& r = rows[i];
        std::printf("  %-4s %+6.1f %+6.1f | %+6.1f %+6.1f %+6.1f || %+6.1f | %+6.1f %+6.1f %+6.1f\n", written[i], fig13[i], theory13[i], r.inter[0],
                    r.inter[1], r.inter[2], fig14[i], r.reg[0], r.reg[1], r.reg[2]);
        if (i == 18) continue;  // a'#: the register hole is open or not, reported on its own
        for (int v = 0; v < 4; ++v)
        {
            const double d = (v == 3 ? theory13[i] : r.inter[v]) - fig13[i];
            m13[v] += d / 18;
            s13[v] += d * d / 18;
            if (v < 3) m14[v] += (r.reg[v] - fig14[i]) / 18, s14[v] += (r.reg[v] - fig14[i]) * (r.reg[v] - fig14[i]) / 18;
        }
    }
    std::printf("e … a' against Fig. 13 (mean / rms): here %+.1f / %.1f, infinite flange %+.1f / %.1f, stepwise %+.1f / %.1f, Debut %+.1f / %.1f\n",
                m13[0], std::sqrt(s13[0]), m13[1], std::sqrt(s13[1]), m13[2], std::sqrt(s13[2]), m13[3], std::sqrt(s13[3]));
    std::printf("e … a' against Fig. 14 (mean / rms): here %+.1f / %.1f, infinite flange %+.1f / %.1f, stepwise %+.1f / %.1f\n", m14[0],
                std::sqrt(s14[0]), m14[1], std::sqrt(s14[1]), m14[2], std::sqrt(s14[2]));
}

void curve(const char* what, const Bore& b, const std::vector<std::pair<double, double>>& measured, double from, const Air& air)
{
    const auto m = modes(b, from, 2600.0, 0, air);
    std::printf("\n%s: %zu resonances up to 2600 Hz here, %zu measured\n", what, m.size(), measured.size());
    for (const auto& [f, z] : measured)
    {
        const auto it = std::min_element(m.begin(), m.end(), [f = f](const auto& x, const auto& y) { return std::abs(x.hz - f) < std::abs(y.hz - f); });
        std::printf("  %7.1f Hz %6.1f MPa s/m3 | %7.1f Hz %6.1f | %+5.0f cents %+5.1f dB\n", f, z, it->hz, it->peak / 1e6, cents(it->hz, f),
                    20.0 * std::log10(it->peak / 1e6 / z));
    }
}

void curves()
{
    const Air air = airAt(20.0);
    // Mamou-Mani et al. Fig. 10, read at 250 dpi (0 Hz at 148, 2500 Hz at 1169 px; 0 at 819, 350 MOhm at 71 px)
    const std::vector<std::pair<double, double>> oboeB3 = {{231, 212}, {462, 318}, {706, 334}, {940, 239}, {1180, 196},
                                                           {1413, 204}, {1648, 167}, {1888, 160}, {2140, 135}, {2387, 93}};
    wood::Woodwind o = wood::oboe();
    o.bore.inputVolumeM3 = 0.253e-6;  // the coupler of the measurement
    curve("oboe B3 flat, all closed", fingeredBore(o, o.fingerings.front()), oboeB3, 100.0, air);
    #include "2026-12-30_S325_grothe_abb2_13.inc"
    wood::Woodwind b = wood::bassoon();
    b.bore.inputVolumeM3 = 0.0;
    curve("bassoon B1 flat, all closed", fingeredBore(b, b.fingerings.front()), bassoonB1, 30.0, air);
    curve("bassoon F3, the eleven holes open", fingeredBore(b, b.fingerings.back()), bassoonF3, 30.0, air);
}

void lattice()
{
    const Air air = airAt(20.0);
    for (const auto& [w, first, last] : {std::tuple{wood::clarinet(), 3, 15}, std::tuple{wood::oboe(), 3, 14}, std::tuple{wood::bassoon(), 2, 11}})
    {
        std::printf("\n%s: |R| below half of its maximum (from 200 Hz; two from the first resonance times 1.5) | length off by itself\n", w.name.c_str());
        std::vector<double> r1(w.fingerings.size()), r2(w.fingerings.size());
        parallel(static_cast<std::size_t>(last - first + 1), [&, &w = w, first = first](std::size_t n) {
            const std::size_t i = n + static_cast<std::size_t>(first);
            Bore b = fingeredBore(w, w.fingerings[i]);
            b.inputVolumeM3 = 0.0;
            // the cone at the input: characteristic admittance S/(rho c)·(1 + 1/(i k x)), x = distance to the apex
            double slope = 0.0;
            // the cones are cut behind the staple and behind the crook: from there on they are nearly straight
            if (w.name != "clarinet")
            {
                const double cut = w.name == "oboe" ? 0.0405 : 0.328;
                slope = w.name == "oboe" ? 0.0134 : 0.0079;
                double start = 0.0;
                std::vector<Section> rest;
                for (const Section& s : b.sections)
                {
                    if (start > cut - 1e-6) rest.push_back(s);
                    start += s.lengthM;
                }
                b.sections = rest;
                std::erase_if(b.holes, [&](const ToneHole& h) { return h.positionM < cut; });
                for (ToneHole& h : b.holes) h.positionM -= cut;
            }
            const double r = b.sections.front().radiusInM;
            const double yc = std::numbers::pi * r * r / (air.density * air.speedOfSound);
            std::vector<double> f, mag, phase;
            for (double hz = 40.0; hz <= 3000.0; hz += 2.0)
            {
                const double k = 2.0 * std::numbers::pi * hz / air.speedOfSound;
                const Complex y = 1.0 / inputImpedance(b, hz, air);
                Complex plus = yc, minus = yc;
                if (slope > 0.0)
                {
                    const double x = r / slope;
                    plus = yc * (1.0 + 1.0 / Complex(0.0, k * x));
                    minus = yc * (1.0 - 1.0 / Complex(0.0, k * x));
                }
                const Complex refl = (plus - y) / (minus + y);
                f.push_back(hz);
                mag.push_back(std::abs(refl));
                double p = std::arg(refl);
                if (!phase.empty())
                    while (p > phase.back() + std::numbers::pi) p -= 2.0 * std::numbers::pi;
                if (!phase.empty())
                    while (p < phase.back() - std::numbers::pi) p += 2.0 * std::numbers::pi;
                phase.push_back(p);
            }
            const double top = *std::max_element(mag.begin(), mag.end());
            const double low = std::max(200.0, 1.5 * keyHz(w.fingerings[i].key));
            for (std::size_t j = 0; j < f.size() && r1[i] == 0.0; ++j)
                if (f[j] >= low && mag[j] <= 0.5 * top) r1[i] = f[j];
            const auto lengthAt = [&](std::size_t j) {
                return -(phase[j + 5] - phase[j - 5]) / (2.0 * std::numbers::pi * (f[j + 5] - f[j - 5])) * air.speedOfSound / 2.0;
            };
            double ref = 0.0;
            int n2 = 0;
            for (std::size_t j = 5; j + 5 < f.size(); ++j)
                if (f[j] >= 100.0 && f[j] <= 200.0) ref += lengthAt(j), ++n2;
            ref /= n2;
            for (std::size_t j = 5; j + 5 < f.size() && r2[i] == 0.0; ++j)
                if (f[j] >= low && std::abs(lengthAt(j) - ref) >= ref) r2[i] = f[j];
        });
        for (int i = first; i <= last; ++i)
            std::printf("  %-4s %5.0f %5.0f Hz\n", noteName(w.fingerings[static_cast<std::size_t>(i)].key).c_str(), r1[static_cast<std::size_t>(i)],
                        r2[static_cast<std::size_t>(i)]);
    }
}

void radiation()
{
    const Air air = airAt(26.85);
    for (const wood::Woodwind& w : {wood::clarinet(), wood::oboe(), wood::bassoon()})
    {
        std::printf("\n%s: per harmonic the share of each opening |U_i|/|U| (openings from the input, last = bell), |U| in mm3/s per Pa\n", w.name.c_str());
        for (const std::size_t i : {std::size_t{0}, std::size_t{5}, w.fingerings.size() > 12 ? std::size_t{10} : std::size_t{9}})
        {
            const wood::Fingering& f = w.fingerings[i];
            const Bore b = fingeredBore(w, f);
            for (const int n : {1, 2, 4, 8})
            {
                const double hz = n * keyHz(f.key);
                const auto flows = openingFlows(b, hz, air);
                const double u = radiatingFlow(flows, hz, air);
                std::printf("  %-4s H%d %6.0f Hz |U| %9.3f :", noteName(f.key).c_str(), n, hz, u * 1e9);
                for (const OpeningFlow& o : flows)
                    std::printf(" %s %.2f", o.hole < 0 ? "bell" : w.holeNames[static_cast<std::size_t>(o.hole)].c_str(), std::abs(o.flow) / u);
                std::printf("\n");
            }
        }
    }
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "tuning") tuning();
    else if (part == "debut") debut();
    else if (part == "curves") curves();
    else if (part == "lattice") lattice();
    else if (part == "radiation") radiation();
    else return std::printf("tuning | debut | curves | lattice | radiation\n"), 2;
    return 0;
}
