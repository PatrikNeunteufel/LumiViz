/**
 * 37-4 (S325): which mode holds? Clarinet and tenor, every fingering, over blowing pressure, lip and onset.
 *
 * Usage: 2026-12-30_S325_regime.exe <part> [clarinet|tenor]
 *   ode        waveform with three modes, for the check against scipy (`2026-12-30_S325_gegenrechnung.py`)
 *   mass       the tone with the mass as a state against the plain reflection of 8192 samples (tenor)
 *   raster     share of the fingerings in the right register, and per fingering the regime over the pressure
 *   levers     what moves the second register: one quantity of the reed at a time
 *   colinot    order of the regimes at the low B of the alto (needs the poles of `2026-12-30_S325_modenfit.py`)
 * Regimes: 1, 2, 3 = tone within 150 cents of that peak of the impedance as loaded by the reed, ~ = not periodic,
 *          . = silent, ? = elsewhere, d = below the first peak
 * Build: 2026-12-30_S325_zeitschritt_bau.bat 2026-12-30_S325_regime.cpp <target.exe>
 */
#include "2026-12-30_S325_zeitschritt.hpp"

#include <cstdio>
#include <fstream>

using namespace bench;

namespace
{

struct Lip
{
    const char* name;
    double stiffness, gap, damping;
};

/// A firmer lip closes the reed a little, stiffens and damps it (direction as in Muñoz Arancón 2017; sizes assumed).
const std::vector<Lip> kLips = {{"loose", 0.8, 1.15, 0.8}, {"middle", 1.0, 1.0, 1.0}, {"firm", 1.3, 0.8, 1.3}, {"very firm", 1.7, 0.6, 1.7}};

Reed under(const Reed& r, const Lip& l)
{
    Reed o = r;
    o.stiffness *= l.stiffness;
    o.gap *= l.gap;
    o.contactGap = std::min(r.contactGap, 0.9 * o.gap);
    o.resistance *= l.damping;
    return o;
}

struct Start
{
    const char* name;
    Onset onset;
    double riseS;
};
const std::vector<Start> kStarts = {{"breath 4 ms", Onset::Breath, 0.004}, {"breath 50 ms", Onset::Breath, 0.05}, {"tongue 2 ms", Onset::Tongue, 0.002},
                                    {"guided", Onset::Guided, 0.02}};

char letter(const Verdict& v, const std::vector<ImpedanceMode>& m, double pressure)
{
    if (v.peak < 0.05 * pressure) return '.';
    if (v.periodicity < 0.97 || v.hz <= 0.0) return '~';
    std::size_t best = 0;
    for (std::size_t i = 1; i < m.size(); ++i)
        if (std::abs(cents(v.hz, m[i].hz)) < std::abs(cents(v.hz, m[best].hz))) best = i;
    if (std::abs(cents(v.hz, m[best].hz)) < 150.0) return static_cast<char>('1' + best);
    return v.hz < m[0].hz ? 'd' : '?';
}

struct Prepared
{
    Case c;
    TubeFilters f;
    std::vector<ImpedanceMode> m;
};

std::vector<Prepared> prepare(bool tenor, const Air& air)
{
    std::vector<Prepared> all;
    for (const Case& c : cases(air))
        if (c.tenor == tenor) all.push_back({c, {}, {}});
    parallel(all.size(), [&](std::size_t i) {
        Prepared& p = all[i];
        p.f = tubeFilters(p.c.bore, 48000, air, 2048, 0, kN, referenceOf(tenor, p.c.bore, air));
        p.m = modesFromMagnitude([&](double hz) { return std::abs(loaded(inputImpedance(p.c.bore, hz, air), p.c, hz, air)); }, 60, 2500, 2.0, 6);
    });
    return all;
}

std::vector<double> pressures(bool tenor)
{
    std::vector<double> p;
    for (double x = tenor ? 1500.0 : 2500.0; x <= (tenor ? 6000.0 : 7000.0); x += 500.0) p.push_back(x);
    return p;
}

struct Result
{
    char regime = '.';
    double cents = 0.0;  ///< against the key
};

/// [fingering][lip][start][pressure]
using Table = std::vector<std::vector<std::vector<std::vector<Result>>>>;

Table compute(const std::vector<Prepared>& all, const std::vector<double>& pressure, const Air& air)
{
    Table t(all.size(), std::vector(kLips.size(), std::vector(kStarts.size(), std::vector<Result>(pressure.size()))));
    parallel(all.size() * kLips.size(), [&](std::size_t j) {
        const std::size_t i = j / kLips.size(), l = j % kLips.size();
        const Prepared& a = all[i];
        const Reed r = under(a.c.reed, kLips[l]);
        for (std::size_t s = 0; s < kStarts.size(); ++s)
            for (std::size_t q = 0; q < pressure.size(); ++q)
            {
                Play p;
                p.pressure = pressure[q];
                p.onset = kStarts[s].onset;
                p.riseS = kStarts[s].riseS;
                p.volumeM3 = a.c.volume;
                p.guideHz = a.m[static_cast<std::size_t>(a.c.resonance - 1)].hz;
                const Verdict v = judge(simulate(ReflectionTube(a.f), r, p, 48000, air), r, 48000, 60.0, 0.12, 0.98);
                t[i][l][s][q] = {letter(v, a.m, pressure[q]), v.hz > 0.0 ? cents(v.hz, keyHz(a.c.key)) : 0.0};
            }
    });
    return t;
}

void raster(bool tenor)
{
    const Air air = airAt(26.85);
    const std::vector<Prepared> all = prepare(tenor, air);
    const std::vector<double> pressure = pressures(tenor);
    const Table t = compute(all, pressure, air);
    for (const int register_ : {1, 2})
    {
        std::size_t n = 0;
        for (const Prepared& p : all) n += p.c.resonance == register_;
        std::printf("%s, register %d: fingerings of %zu in the right register\n  %-10s %-13s", tenor ? "tenor" : "clarinet", register_, n, "lip", "onset");
        for (const double p : pressure) std::printf(" %4.1f", p / 1000.0);
        std::printf(" kPa   median pitch against the key\n");
        for (std::size_t l = 0; l < kLips.size(); ++l)
            for (std::size_t s = 0; s < kStarts.size(); ++s)
            {
                std::printf("  %-10s %-13s", kLips[l].name, kStarts[s].name);
                std::vector<double> c;
                for (std::size_t q = 0; q < pressure.size(); ++q)
                {
                    int k = 0;
                    for (std::size_t i = 0; i < all.size(); ++i)
                        if (all[i].c.resonance == register_ && t[i][l][s][q].regime == static_cast<char>('0' + register_)) ++k, c.push_back(t[i][l][s][q].cents);
                    std::printf(" %4d", k);
                }
                std::sort(c.begin(), c.end());
                if (!c.empty()) std::printf("       %+.0f", c[c.size() / 2]);
                std::printf("\n");
            }
    }
    std::printf("per fingering: settings of lip and pressure in the right register (of %zu), without the guided start | guided\n", kLips.size() * pressure.size());
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        int k[4] = {0, 0, 0, 0};
        for (std::size_t l = 0; l < kLips.size(); ++l)
            for (std::size_t s = 0; s < 4; ++s)
                for (std::size_t q = 0; q < pressure.size(); ++q) k[s] += t[i][l][s][q].regime == static_cast<char>('0' + all[i].c.resonance);
        std::printf("  %-4s register %d:  %3d %3d %3d | %3d     middle lip, tongue: ", noteName(all[i].c.key).c_str(), all[i].c.resonance, k[0], k[1], k[2], k[3]);
        for (const Result& r : t[i][1][2]) std::printf("%c", r.regime);
        std::printf("  guided: ");
        for (const Result& r : t[i][1][3]) std::printf("%c", r.regime);
        std::printf("   peaks");
        for (std::size_t m = 0; m < 3; ++m) std::printf(" %.1f", all[i].m[m].peak / all[i].m[0].peak);
        std::printf("  ratio %.3f\n", all[i].m[1].hz / all[i].m[0].hz);
    }
}

/// Colinot et al. 2020 Fig. 7: low B of the alto, dimensionless reed (4224 1/s, q 1, zeta 0.6, no contact, no reed flow). The poles
/// are those of our alto, the first four damped so that the peaks have the heights read from their Fig. 6.
void colinot(const std::string& folder)
{
    const Air air = airAt(20.0);
    const wood::Woodwind alto = wood::altoSaxophone();
    Bore b = wood::fingeredBore(alto, *wood::fingeringFor(alto, 50));
    b.inputVolumeM3 = 2.3e-6;
    std::ifstream in(folder + "/poles_6000.txt");
    std::vector<TransferPole> pole;
    std::string id;
    double re = 0.0, im = 0.0;
    while (in >> id >> re >> im)
        if (id == "al50" && im < 2.0 * kPi * 2500.0)
        {
            TransferPole p;
            p.s = Complex(re, im);
            p.hz = std::abs(p.s) / (2.0 * kPi);
            p.q = -std::abs(p.s) / (2.0 * re);
            pole.push_back(p);
        }
    constexpr int rate = 96000;
    Bore bare = b;
    bare.inputVolumeM3 = 0.0;
    const double zc = waveImpedance(bare, air);
    ModeSum m = fitResiduals(pole, [&](double hz) { return inputImpedance(bare, hz, air); }, 60.0, 2500.0, rate, 1.0);
    const double height[4] = {6.6, 8.6, 10.3, 9.2};
    for (const bool theirs : {false, true})
    {
        ModeSum s = m;
        // real residues, so that the sum is passive; the heights of the peaks set through the damping
        for (std::size_t i = 0; i < s.pol.size(); ++i)
        {
            const double g = std::abs(s.weight[i]);
            s.weight[i] = g;
            const double alpha = theirs && i < 4 ? g / (height[i] * zc) : -pole[i].s.real();
            s.pol[i] = std::polar(std::exp(-alpha / rate), pole[i].s.imag() / rate);
        }
        std::printf("%s: peaks", theirs ? "heights of Colinot et al." : "our alto");
        std::vector<ImpedanceMode> peaks = modesFromMagnitude([&](double hz) { return std::abs(s.at(hz)); }, 60, 1000, 1.0, 4);
        for (const ImpedanceMode& p : peaks) std::printf("  %.1f Hz %.1f", p.hz, p.peak / zc);
        std::printf("\n");
        const double pM = 4000.0, wr = 4224.0;
        Reed r;
        r.gap = 0.5e-3;
        r.stiffness = pM / r.gap;
        r.mass = r.stiffness / (wr * wr);
        r.resistance = r.stiffness / wr;
        r.contact = 0.0;
        r.contactGap = 0.0;
        r.area = 0.0;
        r.width = 0.6 * pM / (r.gap * zc) / std::sqrt(2.0 * pM / air.density);
        TubeFilters f;
        f.zc = zc;
        const auto sweep = [&](const char* name, Onset onset, double guide, double from, double to) {
            Play p;
            p.pressure = from * pM;
            p.sweepTo = to * pM;
            p.seconds = 12.5;
            p.onset = onset;
            p.riseS = 0.02;
            p.guideHz = guide;
            const Signals all = simulate(ModalTube(s, f), r, p, rate, air);
            std::string line;
            char last = 0;
            for (double t = 0.75; t <= 12.5; t += 0.06)
            {
                const auto end = static_cast<std::size_t>(t * rate), start = end - static_cast<std::size_t>(0.25 * rate);
                Signals w;
                w.p.assign(all.p.begin() + static_cast<std::ptrdiff_t>(start), all.p.begin() + static_cast<std::ptrdiff_t>(end));
                w.gap.assign(all.gap.begin() + static_cast<std::ptrdiff_t>(start), all.gap.begin() + static_cast<std::ptrdiff_t>(end));
                const Verdict v = judge(w, r, rate, 60.0, 0.12, 0.98);
                // closures per period of the first peak
                int closures = 0;
                const auto window = static_cast<std::size_t>(0.1 * rate);
                for (std::size_t i = w.gap.size() - window; i < w.gap.size(); ++i) closures += w.gap[i] <= 0.0 && w.gap[i - 1] > 0.0;
                const double perPeriod = v.hz > 0.0 ? closures / (0.1 * v.hz) : 0.0;
                char c = '.';
                if (v.peak > 0.03 * pM)
                {
                    if (v.periodicity < 0.95 || v.hz <= 0.0) c = '~';
                    else if (std::abs(cents(v.hz, peaks[1].hz)) < 200.0) c = '2';
                    else if (std::abs(cents(v.hz, peaks[0].hz)) < 200.0) c = perPeriod > 1.5 ? (v.closed < 0.5 ? 'D' : 'J') : (v.closed < 0.5 ? 'S' : 'I');
                    else c = '?';
                }
                if (c != last)
                {
                    char text[40];
                    std::snprintf(text, sizeof text, "  %c from %.2f", c, from + (to - from) * std::max(0.0, t - 0.06 - 0.5) / 12.0);
                    line += text;
                    last = c;
                }
            }
            std::printf("  %-26s%s\n", name, line.c_str());
        };
        sweep("up, breath", Onset::Breath, 0.0, 0.30, 1.6);
        sweep("up, guided on peak 1", Onset::Guided, peaks[0].hz, 0.36, 1.6);
        sweep("up from 0.8, guided on 1", Onset::Guided, peaks[0].hz, 0.8, 1.6);
        sweep("down, guided on peak 1", Onset::Guided, peaks[0].hz, 1.3, 0.25);
        sweep("down, guided on peak 2", Onset::Guided, peaks[1].hz, 1.0, 0.25);
    }
    std::printf("S standard, D double, I inverted, J inverted double two-step, 2 second register, ~ not periodic, . silent\n");
}

/// What moves the second register: one quantity at a time, tongue and guided start, middle lip.
void levers(bool tenor)
{
    const Air air = airAt(26.85);
    const std::vector<Prepared> all = prepare(tenor, air);
    const std::vector<double> pressure = pressures(tenor);
    struct Lever
    {
        const char* name;
        std::function<void(Reed&)> set;
    };
    const std::vector<Lever> set = {{"as given", [](Reed&) {}},
                                    {"width 0.5", [](Reed& r) { r.width *= 0.5; }},
                                    {"width 0.7", [](Reed& r) { r.width *= 0.7; }},
                                    {"width 1.4", [](Reed& r) { r.width *= 1.4; }},
                                    {"damping 0.4", [](Reed& r) { r.resistance *= 0.4; }},
                                    {"damping 2.5", [](Reed& r) { r.resistance *= 2.5; }},
                                    {"damping 6", [](Reed& r) { r.resistance *= 6.0; }},
                                    {"mass 0.4", [](Reed& r) { r.mass *= 0.4; }},
                                    {"mass 2.5", [](Reed& r) { r.mass *= 2.5; }},
                                    {"mass 6", [](Reed& r) { r.mass *= 6.0; }},
                                    {"lay 0.3", [](Reed& r) { r.contact *= 0.3; }},
                                    {"lay 3", [](Reed& r) { r.contact *= 3.0; }},
                                    {"no reed flow", [](Reed& r) { r.area = 0.0; }}};
    struct Count
    {
        int n[2][2] = {};
        double best[2] = {};
    };
    std::vector<std::vector<Count>> per(set.size(), std::vector<Count>(all.size()));
    parallel(set.size() * all.size(), [&](std::size_t j) {
        const std::size_t l = j / all.size(), i = j % all.size();
        Reed r = all[i].c.reed;
        set[l].set(r);
        for (int s = 0; s < 2; ++s)
            for (const double q : pressure)
            {
                Play p;
                p.pressure = q;
                p.onset = s == 0 ? Onset::Tongue : Onset::Guided;
                p.riseS = s == 0 ? 0.002 : 0.02;
                p.volumeM3 = all[i].c.volume;
                p.guideHz = all[i].m[static_cast<std::size_t>(all[i].c.resonance - 1)].hz;
                const Verdict v = judge(simulate(ReflectionTube(all[i].f), r, p, 48000, air), r, 48000, 60.0, 0.12, 0.98);
                per[l][i].n[all[i].c.resonance - 1][s] += letter(v, all[i].m, q) == static_cast<char>('0' + all[i].c.resonance);
            }
    });
    std::printf("%s, middle lip, %zu pressures: fingerings that speak in the right register at one pressure at least, and settings\n", tenor ? "tenor" : "clarinet", pressure.size());
    std::printf("  %-14s register 1: tongue       guided       register 2: tongue       guided\n", "");
    for (std::size_t l = 0; l < set.size(); ++l)
    {
        std::printf("  %-14s", set[l].name);
        for (int g = 0; g < 2; ++g)
            for (int s = 0; s < 2; ++s)
            {
                int f = 0, n = 0;
                for (const Count& c : per[l]) f += c.n[g][s] > 0, n += c.n[g][s];
                std::printf("   %2d (%3d)   ", f, n);
            }
        std::printf("\n");
    }
}

void ode()
{
    // three modes in units of Zc, a reed with flow, contact and damping; printed for `gegenrechnung.py`
    const Air air = airAt(20.0);
    const double zc = air.density * air.speedOfSound / (kPi * 0.0075 * 0.0075);
    for (const int rate : {48000, 192000, 768000})
    {
        ModeSum m;
        m.rate = rate;
        const double hz[3] = {200.0, 604.0, 1015.0}, alpha[3] = {25.0, 40.0, 55.0};
        for (int i = 0; i < 3; ++i)
        {
            const Complex s(-alpha[i], 2.0 * kPi * hz[i]);
            m.pol.push_back(std::exp(s / static_cast<double>(rate)));
            m.weight.push_back(zc * 831.0);
        }
        TubeFilters f;
        f.zc = zc;
        const Reed r = clarinetReed();
        Play p;
        p.pressure = 4500.0;
        p.seconds = 0.6;
        const Signals s = simulate(ModalTube(m, f), r, p, rate, air);
        const Verdict v = judge(s, r, rate);
        std::printf("%d %.4f %.2f", rate, v.hz, v.peak);
        for (int k = 1; k <= 5; ++k)
        {
            Complex c(0.0, 0.0);
            const auto n = static_cast<std::size_t>(std::lround(20.0 / v.hz * rate));
            for (std::size_t i = 0; i < n; ++i) c += s.p[s.p.size() - n + i] * std::polar(1.0, -2.0 * kPi * v.hz * k * static_cast<double>(i) / rate);
            std::printf(" %.2f", 2.0 * std::abs(c) / static_cast<double>(n));
        }
        std::printf("\n");
    }
    std::printf("zc %.8g rho %.8g\n", zc, air.density);
}

void mass()
{
    const Air air = airAt(26.85);
    std::vector<Case> part;
    for (const Case& c : cases(air))
        if (c.tenor && c.key % 5 == 0) part.push_back(c);
    std::vector<std::string> rows(part.size());
    parallel(part.size(), [&](std::size_t i) {
        const Case& c = part[i];
        const Reed r = under(c.reed, kLips[2]);
        Play p;
        p.pressure = 3000.0;
        p.volumeM3 = c.volume;
        const TubeFilters plain = tubeFilters(c.bore, 48000, air, 8192, 0, 2 * kN), with = tubeFilters(c.bore, 48000, air, 2048, 0, kN, referenceOf(true, c.bore, air));
        const Verdict a = judge(simulate(ReflectionTube(plain), r, p, 48000, air), r, 48000), b = judge(simulate(ReflectionTube(with), r, p, 48000, air), r, 48000);
        char text[200];
        std::snprintf(text, sizeof text, "  %-4s plain 8192: %.2f Hz %5.0f Pa   mass + 2048: %.2f Hz %5.0f Pa   %+.2f cents %+.2f dB", noteName(c.key).c_str(), a.hz, a.peak, b.hz, b.peak,
                      a.hz > 0 && b.hz > 0 ? cents(b.hz, a.hz) : 0.0, 20.0 * std::log10(b.peak / a.peak));
        rows[i] = text;
    });
    for (const std::string& s : rows) std::printf("%s\n", s.c_str());
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "", which = argc > 2 ? argv[2] : "clarinet";
    if (part == "ode") ode();
    else if (part == "mass") mass();
    else if (part == "raster") raster(which == "tenor");
    else if (part == "levers") levers(which == "tenor");
    else if (part == "colinot") colinot(which);
    else
    {
        std::printf("part missing: ode | mass | raster [clarinet|tenor] | levers [clarinet|tenor] | colinot <folder>\n");
        return 2;
    }
    return 0;
}
