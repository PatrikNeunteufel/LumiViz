/**
 * 37-5 (S325): table of lips over all fingerings of the four single reeds: register, loudness, partials, onset.
 *
 * Usage: 2026-12-30_S325_lippentafel.exe <clarinet|soprano|alto|tenor> <lips> <table.tsv>
 *        2026-12-30_S325_lippentafel.exe check            peaks the time step has against the matrices
 *        2026-12-30_S325_lippentafel.exe lips <instrument> <lips.tsv> <table.tsv> [tongue|breath] [K_h] [m/s]   given lips instead of random ones:
 *              key, strength, P [Pa], closing pressure [kPa], opening [mm], resonance [Hz], damping q; K_h of the register
 *              hole (0.5) and a fixed resistance there as if the jet always had this velocity (0)
 *        2026-12-30_S325_lippentafel.exe path <instrument> <pressure|lip|stiff> <targets.tsv> <lips.tsv> [generations] [seed]
 *              search one path from pp to ff per key: closing pressure, opening, resonance, damping in ff, pressure in pp and
 *              ff and, for `lip`, how far the lip closes the opening towards pp (stiffness and mass stay, the closing pressure
 *              falls with the opening) and how much it damps more, for `stiff` also how much stiffer the reed is there; targets from 2026-12-30_S325_ansatz_ziele.py
 *        2026-12-30_S325_lippentafel.exe low <instrument> <lips> [keys]   the lowest keys: how the onset and the width of the
 *              reed decide whether the tone comes in its register
 *        2026-12-30_S325_lippentafel.exe check <instrument>   the same for one instrument over a grid of reference masses
 *        2026-12-30_S325_lippentafel.exe tuning <instrument>  resonance of each fingering with the volume at the input
 * 37-6 (S326): the double reeds `oboe` and `bassoon`. Options at the end, name=value: extra= volume behind the blades beside the
 * channel [cm^3], vent= diameter of the octave holes of the oboe [mm], pip= radius of the hole in the crook [mm], pipat= its place [mm],
 * half= radius that the half hole of the bassoon leaves open [mm], width= effective width of the slit [mm].
 * The radiated partials are those of the mouthpiece pressure times the radiated pressure per Pa from the matrices (mean at
 * 1 m). Loudness: K-weighted sum of the partials [dB re 1 Pa^2]. Width and lay are the same for all keys of an instrument.
 * Build: 2026-12-30_S325_zeitschritt_bau.bat 2026-12-30_S325_lippentafel.cpp <target.exe>
 */
#include "2026-12-30_S325_ansatz.hpp"
#include "2026-12-30_S325_registerloch.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace bench;

namespace
{

struct Instrument
{
    std::string name;
    wood::Woodwind w;
    double reedVolume = 0.0;   ///< equivalent volume of mouthpiece rest and reed [m^3], 0 = clarinet: the tube is shortened
    double area = 1.0e-4, width = 0.012;
    double lo[4], hi[4];       ///< closing pressure [kPa], opening [mm], resonance [Hz], damping
    double tip = 0.3;          ///< length of the reference mass
    double factor = kTenorFactor;
    bool doubleReed = false;
    double lowestHz = 60.0;
    std::vector<std::array<double, 5>> breath = {};  ///< key, then least and most P in pp and in ff [Pa]; linear in between
};

/// Options of 37-6; negative = default of the instrument.
struct Options
{
    double extra = -1.0, vent = 0.3, pip = 0.4, pipAt = 280.0, half = 1.5, width = -1.0;
};
Options g_options;

Instrument instrument(const std::string& name)
{
    if (name == "clarinet") return {name, wood::clarinet(), 0.0, 98.6e-6, 0.0125, {5.0, 0.25, 700.0, 0.1}, {12.0, 0.8, 3000.0, 1.2}, 0.0};
    if (name == "soprano") return {name, wood::sopranoSaxophone(), wood::kSopranoReedVolumeM3, 0.65e-4, 0.010, {3.5, 0.25, 800.0, 0.1}, {10.0, 0.7, 3500.0, 1.3}, 0.3, 1.0};
    if (name == "alto") return {name, wood::altoSaxophone(), wood::kAltoReedVolumeM3, 0.85e-4, 0.0115, {3.0, 0.3, 700.0, 0.1}, {9.0, 0.9, 3000.0, 1.3}, 0.3, 1.0};
    if (name == "oboe")
    {
        // slit: height 0.5 mm, width 6.5 mm at the tip (Almeida et al. 2007 Fig. 14), parabolic: 2/3 of the width; blade area from the bassoon with the
        // square of the width (assumed). Closing pressure without lip 33 kPa (Fig. 11). Breath: Fuks & Sundberg 1996, two players, 10 % beyond
        Instrument i{name, wood::oboe(), 0.25e-6, 5.3e-6, 0.0043, {6.0, 0.12, 1000.0, 0.1}, {33.0, 0.6, 5000.0, 1.3}, 0.12, 1.0, true};
        i.breath = {{58, 3400, 4500, 3600, 5600}, {65, 3400, 4500, 3950, 7500}, {70, 3500, 4700, 4000, 8300}, {77, 3900, 5200, 5400, 11100}, {82, 4000, 5400, 6000, 12000}, {86, 4300, 5500, 7000, 12200}};
        if (g_options.extra >= 0.0) i.reedVolume = g_options.extra * 1e-6;
        if (g_options.width > 0.0) i.width = g_options.width * 1e-3;
        return i;
    }
    if (name == "bassoon")
    {
        // Grothe 2014 Tab. 3.2: slit 9.3 mm^2 at 1 mm, blade 26 mm^2; equivalent volume 1.9 cm^3 (p. 35) less the channel of 0.97 cm^3.
        // Closing pressure 12 kPa without lip, 7.4 +- 1.8 in play (Tab. 4.2, 5.1). Breath: Fuks & Sundberg 1996, two players, 10 % beyond
        Instrument i{name, wood::bassoon(), 0.93e-6, 26.0e-6, 0.0093, {3.0, 0.25, 900.0, 0.1}, {12.3, 1.2, 2600.0, 1.3}, 0.40, 1.4, true, 45.0};
        i.breath = {{34, 1150, 1750, 1500, 2800}, {41, 1300, 1850, 1700, 3350}, {46, 1400, 2250, 2050, 3750}, {53, 1600, 2500, 2200, 4000}, {58, 1950, 3050, 2850, 5700}, {65, 2400, 3550, 3700, 7000}};
        if (g_options.extra >= 0.0) i.reedVolume = g_options.extra * 1e-6;
        if (g_options.width > 0.0) i.width = g_options.width * 1e-3;
        return i;
    }
    return {"tenor", wood::tenorSaxophone(), wood::kTenorReedVolumeM3, 1.0e-4, 0.015, {3.0, 0.3, 500.0, 0.1}, {14.0, 1.4, 2500.0, 1.3}, 0.3};
}

/// The channel of the reed in front of the bore: places [mm] and areas [mm^2] from the tip.
std::vector<std::array<double, 2>> channelOf(const std::string& name)
{
    // Almeida et al. 2007 Fig. 14, read off; the constriction and what follows is the staple, already part of the bore
    if (name == "oboe") return {{0, 2.6}, {5, 3.1}, {10, 4.4}, {15, 4.7}, {20, 5.8}, {26, 6.4}};
    // Grothe 2014 p. 62: parabola to ellipse up to the first wire, then ellipses; 10 mm sit over the crook (assumed)
    return {{0, 15.4}, {13.25, 23.5}, {26.5, 24.9}, {34, 20.2}, {45, 21.2}};
}

/// Puts the channel in front and opens what helps the second register.
void addDoubleReed(const std::string& name, const wood::Woodwind& w, const wood::Fingering& f, Bore& b)
{
    if (name == "bassoon" && f.resonance == 2)
    {
        if (f.key <= 56)  // F sharp 3 to G sharp 3: the first finger leaves its hole half open
        {
            for (std::size_t i = 0; i < b.holes.size(); ++i)
                if (w.holeNames[i] == "f" && g_options.half > 0.0) b.holes[i].open = true, b.holes[i].radiusM = g_options.half * 1e-3;
        }
        else if (g_options.pip > 0.0)  // above: the hole in the crook is open
        {
            ToneHole h;
            h.positionM = g_options.pipAt * 1e-3;
            h.radiusM = g_options.pip * 1e-3;
            h.chimneyM = 0.002;
            h.open = true;
            b.holes.insert(b.holes.begin(), h);
        }
    }
    if (name == "oboe" && f.resonance == 2)
        for (std::size_t i = 0; i < b.holes.size(); ++i)
            if (w.holeNames[i] == "1" || w.holeNames[i] == "2") b.holes[i].radiusM = 0.5e-3 * g_options.vent;
    const auto c = channelOf(name);
    std::vector<Section> front;
    for (std::size_t i = 1; i < c.size(); ++i)
    {
        Section s = b.sections.front();
        s.lengthM = (c[i][0] - c[i - 1][0]) * 1e-3;
        s.radiusInM = std::sqrt(c[i - 1][1] / kPi) * 1e-3;
        s.radiusOutM = std::sqrt(c[i][1] / kPi) * 1e-3;
        front.push_back(s);
    }
    const double shift = c.back()[0] * 1e-3;
    b.sections.insert(b.sections.begin(), front.begin(), front.end());
    for (ToneHole& h : b.holes)
    {
        if (h.placeM < 0.0 && name == "bassoon") h.placeM = 10.0;
        h.positionM += shift;
    }
}

struct Tube
{
    int key = 0, resonance = 1;
    Bore bore;
    std::vector<double> radiated;  ///< per Pa in the mouthpiece, step 10 Hz
    TubeFilters whole;
    HoleFilters split;
};

/// The reed of the clarinet at a typical lip counts as 6 mm of its tube.
constexpr double kClarinetReedLength = 0.006;

std::vector<Tube> tubes(const Instrument& in, const Air& air)
{
    std::vector<Tube> all;
    for (const wood::Fingering& f : in.w.fingerings)
    {
        Tube t;
        t.key = f.key;
        t.resonance = f.resonance;
        t.bore = wood::fingeredBore(in.w, f);
        t.bore.inputVolumeM3 = 0.0;
        if (in.doubleReed) addDoubleReed(in.name, in.w, f, t.bore);
        if (in.reedVolume <= 0.0)
        {
            t.bore.sections.front().lengthM -= kClarinetReedLength;
            for (ToneHole& h : t.bore.holes) h.positionM -= kClarinetReedLength;
        }
        all.push_back(std::move(t));
    }
    parallel(all.size(), [&](std::size_t i) {
        Tube& t = all[i];
        Reference ref;
        if (in.reedVolume > 0.0) ref = {in.factor, in.tip * waveImpedance(t.bore, air) / air.speedOfSound};
        if (t.resonance == 1) t.whole = tubeFilters(t.bore, 48000, air, 2048, 0, kN / 2, ref);
        else
        {
            const std::size_t hole = registerHole(t.bore);
            if (hole >= t.bore.holes.size()) return;
            const double x = t.bore.holes[hole].positionM;
            Reference below;
            if (in.reedVolume > 0.0) below = {in.factor, (in.tip + x) * waveImpedance(part(t.bore, x, 1e9), air) / air.speedOfSound};
            t.split = holeFilters(t.bore, hole, 48000, air, 2048, 512, below);
        }
        for (double hz = 0.0; hz <= 16000.0; hz += 10.0)
        {
            const double f = std::max(5.0, hz);
            t.radiated.push_back(0.5 * air.density * f * radiatingFlow(openingFlows(t.bore, f, air), f, air));
        }
    });
    return all;
}

/// |K-weighting|^2 (BS.1770, the two filters at 48 kHz).
double kWeight(double hz)
{
    const Complex z = std::polar(1.0, -2.0 * kPi * hz / 48000.0);
    const Complex a = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1.0 - 1.69065929318241 * z + 0.73248077421585 * z * z);
    const Complex b = (1.0 - 2.0 * z + z * z) / (1.0 - 1.99004745483398 * z + 0.99007225036621 * z * z);
    return std::norm(a * b);
}

struct Tone
{
    double hz = 0.0, periodicity = 0.0, peak = 0.0, loud = -200.0, centroid = 0.0, onsetMs = -1.0;
    double h[10] = {};
};

Tone measure(const Signals& s, const Reed& reed, const Tube& t, double lowestHz = 60.0)
{
    Tone o;
    const Verdict v = judge(s, reed, 48000, lowestHz, 0.12, 0.98);
    o.hz = v.hz;
    o.periodicity = v.periodicity;
    o.peak = v.peak;
    if (v.hz <= 0.0 || v.periodicity < 0.9) return o;
    const std::size_t w = 7200, from = s.p.size() - w;  // 150 ms, Hann
    double sum = 0.0, weighted = 0.0, moment = 0.0, all[40] = {}, inside[40] = {};
    int n = 0;
    for (int h = 1; h <= 40 && h * v.hz < 15000.0; ++h, ++n)
    {
        Complex c = 0.0, r = 1.0;
        const Complex step = std::polar(1.0, -2.0 * kPi * h * v.hz / 48000.0);
        for (std::size_t i = 0; i < w; ++i, r *= step) c += s.p[from + i] * r * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(w)));
        const double a = 4.0 * std::abs(c) / static_cast<double>(w), at = h * v.hz / 10.0;
        const auto k = static_cast<std::size_t>(at);
        const double g = t.radiated[k] + (at - static_cast<double>(k)) * (t.radiated[k + 1] - t.radiated[k]);
        const double e = 0.5 * a * a * g * g;
        all[h - 1] = e;
        inside[h - 1] = a;
        sum += e;
        weighted += e * kWeight(h * v.hz);
        moment += e * h;
    }
    // a fundamental far below the strongest partial in the mouthpiece is the rest of a decaying one: the tone is in a higher register
    const auto strongest = std::max_element(inside, inside + n) - inside;
    if (inside[0] < 0.2 * inside[strongest]) o.hz = v.hz * static_cast<double>(strongest + 1);
    o.loud = 10.0 * std::log10(weighted + 1e-30);
    o.centroid = moment / sum;
    for (int h = 0; h < 10; ++h) o.h[h] = h < n ? 10.0 * std::log10(all[h] / sum + 1e-12) : -120.0;
    // onset: per period the largest deviation of the mouthpiece pressure from its mean, 30 dB to 3 dB below the held level
    const auto period = static_cast<std::size_t>(std::ceil(48000.0 / v.hz));
    double first = -1.0;
    for (std::size_t a = 0; a + period < s.p.size(); a += std::max<std::size_t>(1, period / 4))
    {
        const auto [lo, hi] = std::minmax_element(s.p.begin() + static_cast<std::ptrdiff_t>(a), s.p.begin() + static_cast<std::ptrdiff_t>(a + period));
        const double level = 0.5 * (*hi - *lo) / v.peak;
        if (first < 0.0 && level > 0.0316 && a > 960) first = static_cast<double>(a) / 48.0;
        if (first >= 0.0 && level > 0.708)
        {
            o.onsetMs = static_cast<double>(a) / 48.0 - first;
            break;
        }
    }
    return o;
}

Reed reedFor(const Instrument& in, const double* v, double& volume, const Air& air)
{
    Reed r = in.reedVolume > 0.0 ? Reed{} : clarinetReed();
    r.area = in.area;
    r.width = in.width;
    r.gap = v[1] * 1e-3;
    r.stiffness = v[0] * 1e3 / r.gap;
    const double w = 2.0 * kPi * v[2];
    r.mass = r.stiffness / (w * w);
    r.resistance = v[3] * std::sqrt(r.stiffness * r.mass);
    if (in.doubleReed)
    {
        // Grothe 2014 p. 85: h = H (1 - dp/p_M)^1.5, independent of the lip. A spring with two thirds of p_M/H and a quadratic contact from
        // 0.6 H on follow it to 0.05 p_M; v[0] is the pressure that closes the slit, spring and contact together
        r.stiffness = v[0] * 1e3 / (1.5 * r.gap);
        r.mass = r.stiffness / (w * w);
        r.resistance = v[3] * std::sqrt(r.stiffness * r.mass);
        r.contactGap = 0.6 * r.gap;
        r.contact = v[0] * 1e3 / 3.0 / (r.contactGap * r.contactGap);
        volume = std::max(0.0, in.reedVolume - r.equivalentVolume(air));
        return r;
    }
    r.contact *= 0.6;
    r.contactGap = std::min(r.contactGap, 0.6 * r.gap);
    volume = in.reedVolume > 0.0 ? std::max(0.0, in.reedVolume - r.equivalentVolume(air)) : 0.0;
    return r;
}

Tone play(const Instrument& in, const Tube& t, const double* v, double pressure, const Air& air, double seconds, bool breath = false, double kh = 0.5)
{
    Play p;
    const Reed r = reedFor(in, v, p.volumeM3, air);
    p.pressure = pressure;
    p.onset = breath ? Onset::Breath : Onset::Tongue;
    p.riseS = breath ? 0.05 : 0.002;
    p.seconds = seconds;
    return measure(t.resonance == 1 ? simulate(ReflectionTube(t.whole), r, p, 48000, air) : simulate(HoleTube(t.split, 48000, air, kh), r, p, 48000, air), r, t, in.lowestHz);
}

std::string row(int key, int resonance, int index, double pressure, const double* v, const Tone& o)
{
    char text[400];
    int n = std::snprintf(text, sizeof text, "%d\t%d\t%d\t%.0f\t%.3f\t%.4f\t%.1f\t%.3f\t%.2f\t%.3f\t%.0f\t%.2f\t%.3f\t%.1f", key, resonance, index, pressure, v[0], v[1], v[2],
                          v[3], o.hz, o.periodicity, o.peak, o.loud, o.centroid, o.onsetMs);
    for (double h : o.h) n += std::snprintf(text + n, sizeof text - static_cast<std::size_t>(n), "\t%.1f", h);
    return std::string(text) + "\n";
}

const char* const kHead = "key\treg\tlip\tP\tpM\tH\tfr\tq\thz\tper\tpeak\tloud\tcentroid\tonset\th1\th2\th3\th4\th5\th6\th7\th8\th9\th10\n";

void table(const std::string& name, int n, const std::string& file)
{
    const Air air = airAt(26.85);
    const Instrument in = instrument(name);
    const std::vector<Tube> t = tubes(in, air);
    std::mt19937_64 g(375);
    std::vector<std::array<double, 4>> lips(static_cast<std::size_t>(n));
    for (auto& x : lips)
        for (int i = 0; i < 4; ++i) x[static_cast<std::size_t>(i)] = in.lo[i] * std::pow(in.hi[i] / in.lo[i], static_cast<double>(g() >> 11) / 9007199254740992.0);
    const std::vector<double> pressures = {1500, 1800, 2200, 2600, 3100, 3750, 4500, 5400, 6500};
    std::vector<std::string> rows(t.size() * lips.size());
    parallel(rows.size(), [&](std::size_t j) {
        const std::size_t i = j / lips.size(), k = j % lips.size();
        for (double p : pressures)
            if (p > 0.25 * lips[k][0] * 1e3 && p < 1.05 * lips[k][0] * 1e3)
                rows[j] += row(t[i].key, t[i].resonance, static_cast<int>(k), p, lips[k].data(), play(in, t[i], lips[k].data(), p, air, 0.45));
    });
    std::ofstream out(file, std::ios::binary);
    out << kHead;
    for (const std::string& r : rows) out << r;
}

void given(const std::string& name, const std::string& from, const std::string& file, bool breath, double kh, double velocity)
{
    const Air air = airAt(26.85);
    const Instrument in = instrument(name);
    std::vector<Tube> t = tubes(in, air);
    for (Tube& x : t)
        if (x.resonance == 2) x.split.resistance += 0.5 * air.density * velocity / x.split.area;
    struct Line
    {
        int key, strength;
        double p, v[4];
    };
    std::vector<Line> lines;
    std::ifstream f(from);
    for (std::string s; std::getline(f, s);)
    {
        std::istringstream x(s);
        Line l{};
        if (x >> l.key >> l.strength >> l.p >> l.v[0] >> l.v[1] >> l.v[2] >> l.v[3]) lines.push_back(l);
    }
    std::vector<std::string> rows(lines.size());
    parallel(lines.size(), [&](std::size_t j) {
        const Line& l = lines[j];
        for (const Tube& x : t)
            if (x.key == l.key) rows[j] = row(l.key, x.resonance, l.strength, l.p, l.v, play(in, x, l.v, l.p, air, 1.0, breath, kh));
    });
    std::ofstream out(file, std::ios::binary);
    out << kHead;
    for (const std::string& r : rows) out << r;
}

/// Targets per register and strength (pp, mf, ff): H1 to H10, centroid; 999 = none.
struct Targets
{
    double h[2][3][10], centroid[2][3];
    double tilt = 1.0, dynamic = 14.0, tight = 1.0;
};

constexpr int kPath = 9;  // closing pressure, opening, resonance, damping in ff; P in pp, P in ff; opening, damping, stiffness in pp relative to ff
using Path = std::array<double, kPath>;
constexpr double kStep[5] = {0.0, 0.25, 0.5, 0.75, 1.0};         // pp p mf f ff on the path
constexpr double kLevel[5] = {-1.0, -0.67, -0.36, -0.18, 0.0};  // of the dynamic range

struct Point
{
    double p, v[4];
};

Point pointOf(const Path& x, double s)
{
    const double a = std::pow(x[6], 1.0 - s), d = std::pow(x[7], 1.0 - s), k = std::pow(x[8], 1.0 - s);
    return {x[4] * std::pow(x[5] / x[4], s), {x[0] * a * k, x[1] * a, x[2] * std::sqrt(k), x[3] * d}};
}

struct Score
{
    double cost = 1e9;
    double loud[5] = {};
    bool speaks[5] = {};
};

Score scoreOf(const Instrument& in, const Tube& t, const Path& x, const Targets& g, double base, const Air& air)
{
    Score o;
    o.cost = 0.0;
    const double shape = base + g.tilt * (t.key - 60) / 12.0;
    for (int s = 0; s < 5; ++s)
    {
        const Point q = pointOf(x, kStep[s]);
        const Tone n = play(in, t, q.v, q.p, air, 0.6);
        const double off = n.hz > 0.0 ? cents(n.hz, keyHz(t.key)) : 1e4;
        o.speaks[s] = std::abs(off) < 120.0 && n.periodicity > 0.97 && n.peak < 5e4;
        o.loud[s] = n.loud;
        if (!o.speaks[s])
        {
            o.cost += 60.0;
            continue;
        }
        const double l = (n.loud - shape - g.dynamic * kLevel[s]) / 2.5;
        o.cost += std::min(l * l, 40.0) + off * off / 2500.0;
        if (s >= 2 && (n.onsetMs < 0.0 || n.onsetMs > 90.0)) o.cost += n.onsetMs < 0.0 ? 8.0 : std::min(8.0, (n.onsetMs - 90.0) / 10.0);
        if (s % 2 != 0) continue;
        const int r = t.resonance - 1, k = s / 2;
        double colour = 0.0;
        for (int h = 0; h < 10; ++h)
            if (g.h[r][k][h] < 900.0)
            {
                // partials far below the tone count less than their threshold says
                const double limit = (h < 4 ? 3.0 : 5.0) * g.tight * (g.h[r][k][h] < -35.0 ? 2.0 : 1.0);
                const double e = (n.h[h] - g.h[r][k][h]) / limit;
                colour += std::min(e * e, 9.0) / 10.0;
            }
        if (g.centroid[r][k] < 900.0) colour += std::min(9.0, std::pow(std::log(n.centroid / g.centroid[r][k]) / (0.2 * g.tight), 2.0)) / 3.0;
        o.cost += 2.0 * colour;
    }
    return o;
}

void path(const std::string& name, const std::string& way, const std::string& targets, const std::string& file, int generations, int seed)
{
    const Air air = airAt(26.85);
    const Instrument in = instrument(name);
    const std::vector<Tube> t = tubes(in, air);
    Targets g;
    std::ifstream f(targets);
    std::string who;
    for (std::string s; std::getline(f, s);)
    {
        std::istringstream x(s);
        int r = 0, k = 0;
        x >> who;
        if (who != name) continue;
        x >> r >> k;
        if (r == 0) x >> g.tilt >> g.dynamic >> g.tight;
        else
        {
            for (double& h : g.h[r - 1][k]) x >> h;
            x >> g.centroid[r - 1][k];
        }
    }
    const bool cl = name == "clarinet", lip = way != "pressure", stiff = way == "stiff";
    Path lo = {in.lo[0], in.lo[1], in.lo[2], in.lo[3], cl ? 2200.0 : 1600.0, cl ? 4200.0 : 3400.0, lip ? (in.doubleReed ? 0.25 : 0.35) : 1.0, 1.0, 1.0};
    Path hi = {in.hi[0], in.hi[1], in.hi[2], in.hi[3], cl ? 3100.0 : 2700.0, cl ? 5800.0 : 5000.0, 1.0, lip ? 4.0 : 1.0, stiff ? 4.0 : 1.0};
    // the breath of the double reeds is measured per key
    std::vector<Path> los(t.size(), lo), his(t.size(), hi);
    for (std::size_t i = 0; i < t.size() && !in.breath.empty(); ++i)
        for (std::size_t q = 0; q < 4; ++q)
        {
            std::size_t b = 1;
            while (b + 1 < in.breath.size() && in.breath[b][0] < t[i].key) ++b;
            const double x = (t[i].key - in.breath[b - 1][0]) / (in.breath[b][0] - in.breath[b - 1][0]);
            const double value = in.breath[b - 1][q + 1] + x * (in.breath[b][q + 1] - in.breath[b - 1][q + 1]);
            (q % 2 == 0 ? los : his)[i][4 + q / 2] = value;
        }
    std::mt19937_64 random(static_cast<unsigned>(seed));
    const auto uniform = [&] { return static_cast<double>(random() >> 11) / 9007199254740992.0; };
    const auto normal = [&] { return std::sqrt(-2.0 * std::log(1.0 - uniform())) * std::cos(2.0 * kPi * uniform()); };
    std::vector<Path> best(t.size());
    std::vector<Score> of(t.size());
    double base = cl ? -4.0 : 4.0;
    for (int gen = 0; gen < generations; ++gen)
    {
        const std::size_t many = gen == 0 ? 100 : 16;
        std::vector<Path> c(t.size() * many);
        for (std::size_t i = 0; i < t.size(); ++i)
            for (std::size_t k = 0; k < many; ++k)
            {
                Path& x = c[i * many + k];
                if (gen == 0)
                    for (std::size_t q = 0; q < kPath; ++q) x[q] = los[i][q] * std::pow(his[i][q] / los[i][q], uniform());
                else
                {
                    // from the key itself or from a neighbour in the same register
                    auto from = static_cast<std::ptrdiff_t>(i) + static_cast<std::ptrdiff_t>(std::floor(uniform() * 5.0)) - 2;
                    if (from < 0 || from >= static_cast<std::ptrdiff_t>(t.size()) || t[static_cast<std::size_t>(from)].resonance != t[i].resonance) from = static_cast<std::ptrdiff_t>(i);
                    const double width = k == 0 ? 0.0 : 0.25 * std::pow(0.9, gen);
                    for (std::size_t q = 0; q < kPath; ++q)
                        x[q] = std::clamp(best[k == 0 ? i : static_cast<std::size_t>(from)][q] * std::pow(hi[q] / lo[q], width * normal()), los[i][q], his[i][q]);
                }
            }
        // distance to the mean of the neighbours: smooth curves over the keys
        const auto rough = [&](std::size_t i, const Path& x) {
            if (gen == 0) return 0.0;
            double sum = 0.0;
            for (std::size_t q = 0; q < kPath; ++q)
            {
                if (hi[q] <= lo[q]) continue;
                double mean = 0.0;
                int n = 0;
                for (std::ptrdiff_t d : {-2, -1, 1, 2})
                {
                    const auto j = static_cast<std::ptrdiff_t>(i) + d;
                    if (j < 0 || j >= static_cast<std::ptrdiff_t>(t.size()) || t[static_cast<std::size_t>(j)].resonance != t[i].resonance) continue;
                    mean += std::log(best[static_cast<std::size_t>(j)][q]);
                    ++n;
                }
                if (n > 0) sum += std::pow((std::log(x[q]) - mean / n) / std::log(hi[q] / lo[q]), 2.0);
            }
            return 25.0 * sum * std::min(1.0, gen / 6.0);
        };
        std::vector<Score> s(c.size());
        parallel(c.size(), [&](std::size_t j) {
            s[j] = scoreOf(in, t[j / many], c[j], g, base, air);
            s[j].cost += rough(j / many, c[j]);
        });
        std::vector<Path> next = best;
        std::vector<double> residual;
        double sum = 0.0;
        int silent = 0;
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            std::size_t k = i * many;
            for (std::size_t j = k; j < (i + 1) * many; ++j)
                if (s[j].cost < s[k].cost) k = j;
            next[i] = c[k];
            of[i] = s[k];
            sum += s[k].cost;
            for (int q = 0; q < 5; ++q)
                if (s[k].speaks[q]) residual.push_back(s[k].loud[q] - g.tilt * (t[i].key - 60) / 12.0 - g.dynamic * kLevel[q]);
                else ++silent;
        }
        best = next;
        std::nth_element(residual.begin(), residual.begin() + static_cast<std::ptrdiff_t>(residual.size() / 2), residual.end());
        base = residual[residual.size() / 2];
        if (gen % 4 == 0 || gen + 1 == generations) std::printf("  %s %s gen %d: mean cost %.1f, level %.1f, not in register %d of %zu\n", name.c_str(), way.c_str(), gen, sum / static_cast<double>(t.size()), base, silent, 5 * t.size());
    }
    std::ofstream out(file, std::ios::binary);
    for (std::size_t i = 0; i < t.size(); ++i)
        for (int s = 0; s < 5; ++s)
        {
            const Point q = pointOf(best[i], kStep[s]);
            char text[200];
            std::snprintf(text, sizeof text, "%d\t%d\t%.1f\t%.4f\t%.5f\t%.2f\t%.4f\n", t[i].key, s, q.p, q.v[0], q.v[1], q.v[2], q.v[3]);
            out << text;
        }
}

void low(const std::string& name, int n, int keys)
{
    const Air air = airAt(26.85);
    Instrument in = instrument(name);
    in.w.fingerings.resize(static_cast<std::size_t>(keys));
    const std::vector<Tube> t = tubes(in, air);
    struct Way
    {
        const char* name;
        Onset onset;
        double rise;
    };
    const Way ways[] = {{"tongue 2 ms", Onset::Tongue, 0.002}, {"tongue 10 ms", Onset::Tongue, 0.010}, {"breath 20 ms", Onset::Breath, 0.02}, {"breath 50 ms", Onset::Breath, 0.05},
                        {"breath 150 ms", Onset::Breath, 0.15}, {"guided", Onset::Guided, 0.02}};
    std::mt19937_64 g(376);
    std::vector<std::array<double, 4>> lips(static_cast<std::size_t>(n));
    for (auto& x : lips)
        for (int i = 0; i < 4; ++i) x[static_cast<std::size_t>(i)] = in.lo[i] * std::pow(in.hi[i] / in.lo[i], static_cast<double>(g() >> 11) / 9007199254740992.0);
    for (double width : {in.width, 1.3 * in.width})
    {
        in.width = width;
        std::vector<std::array<std::array<int, 4>, 6>> ok(t.size() * lips.size());
        parallel(ok.size(), [&](std::size_t j) {
            const Tube& x = t[j / lips.size()];
            const double* v = lips[j % lips.size()].data();
            for (std::size_t w = 0; w < 6; ++w)
                for (std::size_t q = 0; q < 4; ++q)
                {
                    Play p;
                    const Reed r = reedFor(in, v, p.volumeM3, air);
                    p.pressure = (0.4 + 0.12 * static_cast<double>(q)) * v[0] * 1e3;
                    p.onset = ways[w].onset;
                    p.riseS = ways[w].rise;
                    p.guideHz = keyHz(x.key);
                    p.seconds = 0.8;
                    const Tone o = measure(simulate(ReflectionTube(x.whole), r, p, 48000, air), r, x);
                    ok[j][w][q] = o.hz > 0.0 && o.periodicity > 0.97 && o.loud > -15.0 && std::abs(cents(o.hz, keyHz(x.key))) < 150.0;
                }
        });
        std::printf("%s, width %.1f mm: share of %d lips in the register at P/p_M = 0.40 0.52 0.64 0.76\n", name.c_str(), 1e3 * width, n);
        for (std::size_t i = 0; i < t.size(); ++i)
            for (std::size_t w = 0; w < 6; ++w)
            {
                std::printf("  %-4s %-14s", noteName(t[i].key).c_str(), ways[w].name);
                for (std::size_t q = 0; q < 4; ++q)
                {
                    int c = 0;
                    for (std::size_t k = 0; k < lips.size(); ++k) c += ok[i * lips.size() + k][w][q];
                    std::printf(" %3.0f%%", 100.0 * c / n);
                }
                std::printf("\n");
            }
    }
}

void tuning(const std::string& name)
{
    const Air air = airAt(26.85);
    const Instrument in = instrument(name);
    for (const Tube& t : tubes(in, air))
    {
        const auto m = modesFromMagnitude(
            [&](double hz) {
                const Complex y(0.0, 2.0 * kPi * hz * in.reedVolume / (air.density * air.speedOfSound * air.speedOfSound));
                return std::abs(1.0 / (1.0 / inputImpedance(t.bore, hz, air) + y));
            },
            40, 3000, 1.0, 4);
        std::printf("%-4s reg %d", noteName(t.key).c_str(), t.resonance);
        for (std::size_t i = 0; i < m.size() && i < 3; ++i)
            std::printf("  %7.1f Hz %+6.0f cents", m[i].hz, cents(m[i].hz, keyHz(t.key) * (static_cast<double>(i) + 1.0) / t.resonance));
        std::printf("\n");
    }
}

void check(const std::string& only)
{
    const Air air = airAt(26.85);
    const std::vector<std::string> names = only.empty() ? std::vector<std::string>{"soprano", "alto", "tenor"} : std::vector<std::string>{only};
    const std::vector<double> tips = only.empty() ? std::vector<double>{0.0, 0.2, 0.4} : std::vector<double>{0.12, 0.25, 0.4, 0.5, 0.6};
    for (const std::string& name : names)
    for (double tip : tips)
    for (double factor : {1.0, 1.4})
    {
        Instrument in = instrument(name);
        if (tip > 0.0) in.tip = tip, in.factor = factor;
        else if (factor > 1.0) continue;
        std::erase_if(in.w.fingerings, [](const wood::Fingering& f) { return f.resonance != 1; });
        const std::vector<Tube> t = tubes(in, air);
        double worstCents = 0.0, worstDb = 0.0, largest = 0.0;
        for (const Tube& x : t)
        {
            if (x.resonance != 1) continue;
            const auto a = modesFromMagnitude([&](double hz) { return std::abs(inputImpedance(x.bore, hz, air)); }, 45, 3000, 2.0, 3);
            const auto b = modesFromMagnitude([&](double hz) { return std::abs(impedanceOf(x.whole, hz)); }, 45, 3000, 2.0, 3);
            for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i)
            {
                worstCents = std::max(worstCents, std::abs(cents(b[i].hz, a[i].hz)));
                worstDb = std::max(worstDb, std::abs(20.0 * std::log10(std::abs(impedanceOf(x.whole, b[i].hz)) / std::abs(inputImpedance(x.bore, a[i].hz, air)))));
            }
            for (double hz = 10.0; hz < 23000.0; hz += 5.0) largest = std::max(largest, std::abs(firResponse(x.whole.reflection, hz, 48000)));
        }
        std::printf("%s, tip %.3f m, factor %.1f: first three peaks, first register: at most %.2f cents, %.2f dB; |R| at most %.5f\n", name.c_str(), in.tip, in.factor, worstCents, worstDb, largest);
    }
}

}  // namespace

int main(int argc, char** argv)
{
    for (; argc > 1 && std::string(argv[argc - 1]).find('=') != std::string::npos; --argc)
    {
        const std::string a = argv[argc - 1], key = a.substr(0, a.find('='));
        const double value = std::atof(a.substr(a.find('=') + 1).c_str());
        double* to = key == "extra" ? &g_options.extra : key == "vent" ? &g_options.vent : key == "pip" ? &g_options.pip : key == "pipat" ? &g_options.pipAt
                   : key == "half" ? &g_options.half : key == "width" ? &g_options.width : nullptr;
        if (to == nullptr) return std::printf("unknown option %s\n", key.c_str()), 2;
        *to = value;
    }
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "check") check(argc > 2 ? argv[2] : "");
    else if (part == "tuning" && argc > 2) tuning(argv[2]);
    else if (part == "low" && argc > 3) low(argv[2], std::atoi(argv[3]), argc > 4 ? std::atoi(argv[4]) : 6);
    else if (part == "path" && argc > 5) path(argv[2], argv[3], argv[4], argv[5], argc > 6 ? std::atoi(argv[6]) : 16, argc > 7 ? std::atoi(argv[7]) : 1);
    else if (part == "lips" && argc > 4) given(argv[2], argv[3], argv[4], argc > 5 && std::string(argv[5]) == "breath", argc > 6 ? std::atof(argv[6]) : 0.5, argc > 7 ? std::atof(argv[7]) : 0.0);
    else if (argc > 3) table(part, std::atoi(argv[2]), argv[3]);
    else
    {
        std::printf("see the head of the source\n");
        return 2;
    }
    return 0;
}
