// S328 (38-4): the jet of FL16 a on the flute — the independent check: nothing here is fitted, the three values come from 38-3.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S328_strahl_querfloete.cpp <out.exe>
//   <out.exe> bore                        minima of the filters in the time step against `mouthModes`
//   <out.exe> players [key=value ...]     the 7 notes of Fletcher 1975 Fig. 1: 4 players, pp mf ff, each at its measured pressure
//   <out.exe> keys [key=value ...]        all 37 fingerings at 0.5 to 2 times the median mf pressure (between the 7 notes: straight in the logarithms)
// keys as in the test bench of S327 (cp, wide, spread, path, drive, y0, jet, rate), and
//       lip=<mm, length of the pipe that stands for the lips>  ratio=<width by height of the lip opening>  dead=<mm taken off the length of the jet>
//
// Jet of the flute, all from Fletcher 1975 p. 234 (Air from the lips to the edge; f in Hz):
//   length        W = 1.8 + 100/sqrt(f) mm (eq. 2, +-20 %)
//   lip opening   12 mm wide at C4, 5 mm at C7 (straight in log f: assumed), width by height 10 to 20: 15
//   mouth hole    left open by the lip 6 mm (C4) to 3.5 mm (G6, Coltman as quoted there): a segment of the hole, its area carries the velocity
//   source        times the share of the mouth hole that the jet covers
#define main folkFluteMain
#include "2027-01-01_S327_strahl_volksfloete.cpp"
#undef main
#ifndef FLUTE_MAIN  // the probe of the path of strength includes this one
#define FLUTE_MAIN main
#endif

#include "InstrumentModels/woodwind/Flutes.hpp"

namespace
{
constexpr double kLumpedLip = 3e-3;  // of the lip pipe, as a mass in the time step; the rest stays in the filter

struct Options
{
    double lip = 6e-3, ratio = 15.0, dead = 0.0;
};

/// The median pressure, mf, at the seven notes.
constexpr int kFletcherKeys[] = {60, 67, 72, 79, 84, 91, 96};
constexpr double kPressure[7][4][3] = {// ff mf pp of players A to D, Pa
                                       {{400, 300, 200}, {470, 400, 300}, {240, 160, 140}, {200, 140, 107}},
                                       {{550, 450, 260}, {440, 400, 350}, {320, 220, 235}, {350, 200, 106}},
                                       {{700, 510, 350}, {550, 380, 440}, {400, 350, 300}, {410, 220, 120}},
                                       {{1000, 900, 600}, {700, 590, 640}, {580, 560, 630}, {510, 320, 260}},
                                       {{1500, 1000, 800}, {1070, 960, 1020}, {1000, 900, 860}, {900, 475, 430}},
                                       {{1800, 1500, 1370}, {1470, 1080, 1220}, {1310, 1260, 1070}, {1300, 800, 750}},
                                       {{2400, 2300, 2150}, {1760, 1470, 1550}, {1770, 1900, 1660}, {1900, 1400, 1000}}};

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

double medianMf(int key)
{
    const auto at = [](int i) {
        double v[4];
        for (int p = 0; p < 4; ++p) v[p] = kPressure[i][p][1];
        std::sort(v, v + 4);
        return std::sqrt(v[1] * v[2]);
    };
    int i = 0;
    while (i < 5 && key > kFletcherKeys[i + 1]) ++i;
    const double t = static_cast<double>(key - kFletcherKeys[i]) / (kFletcherKeys[i + 1] - kFletcherKeys[i]);
    return at(i) * std::pow(at(i + 1) / at(i), t);
}

/// Area of a circle left open up to `width` from its edge.
double segment(double radius, double width)
{
    const double d = radius - width;
    return radius * radius * std::acos(d / radius) - d * std::sqrt(radius * radius - d * d);
}

/// The jet of the note and the lumped part of the mouth; the filter of the bore takes the rest (`fluteFilter`).
Setup jetOf(Setup s, const Options& o, int key)
{
    const double f = keyHz(key), t = std::clamp((key - 60) / 36.0, 0.0, 1.0), open = (6.0 - 2.5 * std::clamp((key - 60) / 31.0, 0.0, 1.0)) * 1e-3;
    const double wide = (12.0 - 7.0 * t) * 1e-3, hole = 2 * 5.7e-3;
    s.w = (1.8 + 100.0 / std::sqrt(f)) * 1e-3 - o.dead;
    s.h = wide / o.ratio;
    s.width = segment(0.5 * hole, open) / s.w;  // the bench takes w * width as the area of the mouth
    s.drive *= std::min(1.0, wide / hole);
    s.mouthM = kLumpedLip / (3.9e-3 * 3.9e-3) * (7.35e-3 * 7.35e-3);
    return s;
}

BoreFilter fluteFilter(const woodwind::Flute& flute, const woodwind::Fingering& g, const Setup& s, const Options& o)
{
    const Bore b = woodwind::fingeredBore(flute, g);
    woodwind::Mouth m = flute.mouth;
    m.lipLengthM = o.lip - kLumpedLip;
    const std::size_t times = static_cast<std::size_t>(std::max(1, s.rate / 48000)), n = (std::size_t{1} << 13) * times;
    BoreFilter f;
    f.zc = waveImpedance(b, kAir);
    std::vector<Complex> r(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(0.5, static_cast<double>(k) * s.rate / static_cast<double>(n)), w = 2 * kPi * hz;
        const Complex z = woodwind::mouthResponse(m, b, hz, kAir).impedance - w * w * kAir.density / (4 * kPi * kAir.speedOfSound);
        const double x = static_cast<double>(k) / static_cast<double>(n / 2);
        r[k] = (z - f.zc) / (z + f.zc) * (x > 0.9 ? 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1) : 1.0);
    }
    r.front() = r.front().real();
    r.back() = r.back().real();
    f.reflection = fixedFir(r, n, s.taps * times);
    f.stream = StreamFilter({&f.reflection});
    return f;
}

std::vector<double> fluteMinima(const woodwind::Flute& flute, const woodwind::Fingering& g, const Options& o)
{
    woodwind::Mouth m = flute.mouth;
    m.lipLengthM = o.lip;
    std::vector<double> v;
    for (const ImpedanceMode& x : woodwind::mouthModes(m, woodwind::fingeredBore(flute, g), 150, 7000, kAir)) v.push_back(x.hz);
    return v;
}

struct Verdict
{
    bool sounds = false, right = false;
    std::size_t resonance = 0;  // 1 = the lowest
    double cents = 0;           // against the key
};
Verdict judge(const Sound& q, const std::vector<double>& low, int key, int own)
{
    Verdict v;
    v.sounds = q.level > 0;
    if (!v.sounds) return v;
    std::size_t m = 0;
    for (std::size_t i = 0; i < low.size(); ++i)
        if (std::abs(cents(low[i], q.hz)) < std::abs(cents(low[m], q.hz))) m = i;
    v.resonance = m + 1;
    v.cents = cents(q.hz, keyHz(key));
    v.right = static_cast<int>(v.resonance) == own && std::abs(cents(q.hz, low[m])) < 90 && q.aside < -20;
    return v;
}

void print(const Verdict& v, const Sound& q)
{
    if (!v.sounds) std::printf("    --- ");
    else if (v.right) std::printf("  %+4.0f  ", v.cents);
    else std::printf("  r%zu%+3.0f%c", v.resonance, std::min(999.0, v.cents / 100), q.aside < -20 ? ' ' : '*');
}

void players(const Setup& base, const Options& o)
{
    const woodwind::Flute fl = woodwind::flute();
    std::vector<Sound> out(7 * 12);
    std::vector<BoreFilter> bores(7);
    std::vector<std::vector<double>> low(7);
    parallel(7, [&](std::size_t i) {
        const woodwind::Fingering& g = *woodwind::fingeringFor(fl, kFletcherKeys[i]);
        bores[i] = fluteFilter(fl, g, base, o);
        low[i] = fluteMinima(fl, g, o);
    });
    parallel(out.size(), [&](std::size_t n) {
        const std::size_t i = n / 12;
        const std::vector<double> x = play(jetOf(base, o, kFletcherKeys[i]), bores[i], {kPressure[i][n % 12 / 3][n % 3]}, 0.7);
        out[n] = listen(x, x.size(), base.rate);
    });
    std::printf("key  theta mf |  players A B C D, each ff mf pp: cents against the key; rN+s = on resonance N, s semitones off; --- silent; * = not periodic\n");
    int right = 0, perLevel[3] = {};
    for (std::size_t i = 0; i < 7; ++i)
    {
        const Setup s = jetOf(base, o, kFletcherKeys[i]);
        std::printf("%3d  %5.1f r%d |", kFletcherKeys[i], std::sqrt(2 * medianMf(kFletcherKeys[i]) / kAir.density) / (keyHz(kFletcherKeys[i]) * s.w), woodwind::fingeringFor(fl, kFletcherKeys[i])->resonance);
        for (std::size_t k = 0; k < 12; ++k)
        {
            const Verdict v = judge(out[i * 12 + k], low[i], kFletcherKeys[i], woodwind::fingeringFor(fl, kFletcherKeys[i])->resonance);
            print(v, out[i * 12 + k]);
            if (k % 3 == 2) std::printf("|");
            right += v.right;
            perLevel[k % 3] += v.right;
        }
        std::printf("\n");
    }
    std::printf("in the right register at the measured pressure: %d of 84 (ff %d, mf %d, pp %d of 28)\n", right, perLevel[0], perLevel[1], perLevel[2]);
}

void keys(const Setup& base, const Options& o)
{
    constexpr double kFactor[] = {0.5, 0.7, 0.85, 1.0, 1.2, 1.4, 2.0};
    constexpr std::size_t kN = std::size(kFactor);
    const woodwind::Flute fl = woodwind::flute();
    const std::size_t count = fl.fingerings.size();
    std::vector<Sound> out(count * kN);
    std::vector<BoreFilter> bores(count);
    std::vector<std::vector<double>> low(count);
    parallel(count, [&](std::size_t i) {
        bores[i] = fluteFilter(fl, fl.fingerings[i], base, o);
        low[i] = fluteMinima(fl, fl.fingerings[i], o);
    });
    parallel(out.size(), [&](std::size_t n) {
        const int key = fl.fingerings[n / kN].key;
        const std::vector<double> x = play(jetOf(base, o, key), bores[n / kN], {medianMf(key) * kFactor[n % kN]}, 0.7);
        out[n] = listen(x, x.size(), base.rate);
    });
    int right[kN] = {}, close = 0;
    std::printf("key own    Pa theta  res | at 0.5 0.7 0.85 1 1.2 1.4 2 times the pressure; partials at 1\n");
    for (std::size_t i = 0; i < count; ++i)
    {
        const woodwind::Fingering& g = fl.fingerings[i];
        const Setup s = jetOf(base, o, g.key);
        const double p = medianMf(g.key);
        std::printf("%3d r%d %5.0f %5.1f %+4.0f |", g.key, g.resonance, p, std::sqrt(2 * p / kAir.density) / (keyHz(g.key) * s.w), cents(low[i][static_cast<std::size_t>(g.resonance - 1)], keyHz(g.key)));
        bool any = false;
        for (std::size_t k = 0; k < kN; ++k)
        {
            const Verdict v = judge(out[i * kN + k], low[i], g.key, g.resonance);
            print(v, out[i * kN + k]);
            right[k] += v.right;
            any = any || (k > 0 && k + 1 < kN && v.right);
        }
        close += any;
        const Sound& q = out[i * kN + 3];
        std::printf(" H %3.0f %3.0f %3.0f %3.0f\n", q.h[0], q.h[1], q.h[2], q.h[3]);
    }
    std::printf("of %zu keys in the right register:", count);
    for (const int n : right) std::printf(" %d", n);
    std::printf("; somewhere at 0.7 to 1.4 times the pressure: %d\n", close);
}

void fluteBore(const Setup& s, const Options& o)
{
    const woodwind::Flute fl = woodwind::flute();
    std::printf("key: filters of the time step against `mouthModes`, minima up to 5 kHz: largest distance in cents, where\n");
    std::vector<std::pair<double, double>> out(fl.fingerings.size());
    parallel(out.size(), [&](std::size_t n) {
        const woodwind::Fingering& g = fl.fingerings[n];
        const BoreFilter f = fluteFilter(fl, g, s, o);
        const Mouth m = mouthOf(jetOf(s, o, g.key));
        double worst = 0, where = 0;
        for (const double v : fluteMinima(fl, g, o))
        {
            if (v > 5000) break;
            double best = 1e99, at = 0;
            for (double x = v * 0.985; x < v * 1.015; x += v * 1e-4)
            {
                const Complex r = firResponse(f.reflection, x, s.rate), i(0.0, 2 * s.rate * std::tan(kPi * x / s.rate) * m.mass);
                const double e = std::abs(f.zc * (1.0 + r) / (1.0 - r) + i * m.resistance / (i + m.resistance));
                if (e < best) { best = e; at = x; }
            }
            if (std::abs(cents(at, v)) > std::abs(worst)) { worst = cents(at, v); where = v; }
        }
        out[n] = {worst, where};
    });
    for (std::size_t n = 0; n < out.size(); ++n) std::printf("%d %+.1f at %.0f Hz\n", fl.fingerings[n].key, out[n].first, out[n].second);
}
}  // namespace

int FLUTE_MAIN(int argc, char** argv)
{
    Setup s;
    s.cp = 0.35;
    s.wide = 2.0;
    s.drive = 0.145;
    kAir = airAt(26.85);
    Options o;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i], k = a.substr(0, a.find('=')), v = a.substr(a.find('=') + 1);
        if (k == "jet") s.jet = v == "template" ? Jet::Template : v == "velocity" ? Jet::Velocity : Jet::Displacement;
        else if (k == "wide") s.wide = std::stod(v);
        else if (k == "spread") s.spread = std::stod(v);
        else if (k == "path") s.path = v == "1";
        else if (k == "cp") s.cp = std::stod(v);
        else if (k == "drive") s.drive = std::stod(v);
        else if (k == "inside") s.inside = std::stod(v);
        else if (k == "y0") s.y0 = std::stod(v) * 1e-3;
        else if (k == "rate") s.rate = std::stoi(v);
        else if (k == "lip") o.lip = std::stod(v) * 1e-3;
        else if (k == "ratio") o.ratio = std::stod(v);
        else if (k == "dead") o.dead = std::stod(v) * 1e-3;
        else return 2;
    }
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "bore") fluteBore(s, o);
    else if (what == "players") players(s, o);
    else if (what == "keys") keys(s, o);
    else return 2;
    return 0;
}
