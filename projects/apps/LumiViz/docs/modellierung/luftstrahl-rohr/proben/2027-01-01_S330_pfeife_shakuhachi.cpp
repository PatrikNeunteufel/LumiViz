// S330 (38-5): organ pipe and shakuhachi on the test bench of the jet, with the values no source gives set as replacements.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S330_pfeife_shakuhachi.cpp <out.exe>
//   <out.exe> jet [key=value ...]          the jet over W/h: delay and growth of the two laws, no tone
//   <out.exe> checked [key=value ...]      pipe no 2 of Castellengo 1999 (Table I) over the pressure; there: 255 and 441 Pa speak, 657 Pa nearly overblows
//   <out.exe> pipes [key=value ...]        one pipe per key, C2 to C7, tuned at its pressure in the foot, wind * 2^(foot * octaves above C4); then at 0.6 to 1.7 times it
//   <out.exe> window [key=value ...]     every `step`-th pipe at 29 pressures from 20 to 2560 Pa: where it speaks in its register from silence
//   <out.exe> path <out.lst> [key=value]   shakuhachi: path of strength, pressure, lip opening, length, aim, mass at the mouth per key
//   <out.exe> tones <list> [key=value]     the tones of such a list
//   <out.exe> half <list> [key=value]     mf of the fingerings with a half hole, 46 mm at the mouth, over the radius that the hole has left
// keys: cp spread local drive inside vena (jet) | h=<flue, mm> aim=<of b> wind=<Pa> tune=<rounds> foot=<see pipes> place=<in the window, 0 bottom to 1 top> rise=<pressure comes up in, periods, at least 10 ms> grow=<the flue widens by 2^grow per octave down>  narrower= mouth= cutup= (pipe scale)
//       area=<open mouth, mm2> edge=<width of the blowing edge, mm> ratio=<width by height of the lip opening> base= slope= dynamic= [LU] tries= rounds=
#define PATH_MAIN pathMain
#include "2027-01-01_S328_weg_der_staerke.cpp"
#undef PATH_MAIN

namespace
{
std::map<std::string, double> gSet{{"cp", 0.35}, {"spread", 0.08}, {"local", 0}, {"drive", 1}, {"inside", 0.145}, {"vena", 0.36}, {"h", 0.4}, {"aim", 0.3}, {"wind", 700}, {"tune", 3},
                                   {"narrower", 4}, {"mouth", 0.24}, {"cutup", 0.32}, {"area", 78}, {"edge", 14}, {"ratio", 10}, {"base", -35}, {"slope", 4}, {"dynamic", 12}, {"tries", 300},
                                   {"rounds", 30}, {"rate", 96000}, {"rise", 0}, {"grow", 0}, {"step", 4}, {"place", 0.5}, {"foot", 0}};

Setup jetSetup()
{
    Setup s;
    s.cp = gSet["cp"], s.spread = gSet["spread"], s.local = gSet["local"], s.drive = gSet["drive"], s.inside = gSet["inside"], s.vena = gSet["vena"];
    s.rate = static_cast<int>(gSet["rate"]);
    return s;
}
void massOf(Setup& s, double perDensity) { s.mouthM = perDensity * kPi * 7.35e-3 * 7.35e-3; }

/// The key of an instrument with a window; the whole mass of the mouth stands in the time step.
Key windowKey(const woodwind::Flute& f, const woodwind::Fingering& g, const Setup& s)
{
    Key k;
    k.own = g.resonance;
    k.bore = woodwind::fingeredBore(f, g);
    k.mouth = f.mouth;
    k.filter = boreFilter(k.bore, s);
    for (double hz = kRadiationStep; hz <= 16000; hz += kRadiationStep)
    {
        const TubeResponse r = woodwind::mouthResponse(k.mouth, k.bore, hz, kAir);
        const double wave = 2 * kPi * hz / kAir.speedOfSound;
        double sum = 0;
        for (const OpeningFlow& a : r.flows)
            for (const OpeningFlow& b : r.flows)
            {
                const double x = wave * std::abs(a.placeM - b.placeM);
                sum += (a.flow * std::conj(b.flow)).real() * (x < 1e-6 ? 1.0 : std::sin(x) / x);
            }
        k.radiation.push_back(0.5 * kAir.density * hz * std::sqrt(std::max(sum, 0.0)) / std::abs(r.flows.front().flow));
    }
    return k;
}
std::vector<double> minimaOf(const woodwind::Mouth& m, const Bore& b, double from, double to)
{
    std::vector<double> v;
    for (const ImpedanceMode& x : woodwind::mouthModes(m, b, from, to, kAir, std::min(3.0, from / 40))) v.push_back(x.hz);
    return v;
}

struct Pipe
{
    woodwind::Flute flute;
    Setup setup;
    Key key;
    std::vector<double> low;
    double hz = 0;
};
Pipe pipeOf(const woodwind::Flute& f, double radius, double width, double cutUp, int key)
{
    (void)radius;
    Pipe p;
    p.flute = f;
    p.hz = keyHz(key);
    p.setup = jetSetup();
    p.setup.h = gSet["h"] * 1e-3 * std::exp2(gSet["grow"] * (60 - key) / 12);
    p.setup.rise = std::max(0.01, gSet["rise"] / p.hz);
    p.setup.w = cutUp;
    p.setup.width = width;
    massOf(p.setup, f.mouth.massPerDensity);
    p.setup.y0 = gSet["aim"] * jetValues(p.setup, gSet["wind"]).b;
    p.key = windowKey(f, f.fingerings.front(), p.setup);
    p.low = minimaOf(f.mouth, f.bore, 0.6 * p.hz, 9 * p.hz);
    return p;
}
woodwind::PipeScale scaleOf()
{
    woodwind::PipeScale s;
    s.narrowerByKeys = gSet["narrower"], s.mouthShare = gSet["mouth"], s.cutUpShare = gSet["cutup"];
    return s;
}
Pipe rankPipe(int key, double stretch = 1.0)
{
    const woodwind::PipeScale scale = scaleOf();
    woodwind::Flute f = woodwind::organPipe(key, scale);
    f.bore.sections.front().lengthM *= stretch;
    const double r = f.bore.sections.front().radiusInM, width = scale.mouthShare * 2 * kPi * r;
    return pipeOf(f, r, width, scale.cutUpShare * width, key);
}
Result blow(const Pipe& p, int key, double pressure)
{
    const double seconds = std::clamp(90 / p.hz, 0.6, 1.5) + p.setup.rise;
    return soundOf(p.key, p.setup, pressure, seconds, p.low, key, 0.6 * p.hz, p.hz < 200 ? 0.3 : 0.16);
}
/// Cremer & Ising: about 2 speaks best, from about 3 on it overblows (Fletcher & Rossing; from memory, see the report).
double ising(const Setup& s, double pressure, double hz) { return std::sqrt(2 * pressure * s.h / (kAir.density * s.w * s.w * s.w)) / hz; }

void mark(const Result& r)
{
    if (!r.v.sounds) std::printf("    ---");
    else if (r.v.right) std::printf("  %+4.0f ", r.v.cents);
    else std::printf("   r%zu%c ", r.v.resonance, r.aside < -20 ? ' ' : '*');
}

void checkedPipe()
{
    kAir = airAt(20);
    woodwind::Flute f;
    f.name = "castellengo_2";
    f.bore.end = Termination::Unflanged;
    f.bore.sections = {{0.2255, 13e-3, 13e-3}};
    f.mouth.massPerDensity = woodwind::pipeMouthMass(13e-3, 20e-3, 4e-3);
    f.fingerings = {{76, 1, {}, -1}};
    const double first = minimaOf(f.mouth, f.bore, 300, 1200).front();
    const int key = static_cast<int>(std::lround(69 + 12 * std::log2(first / 440)));
    const Pipe p = pipeOf(f, 13e-3, 20e-3, 4e-3, key);
    std::printf("resonance 1 at %.0f Hz; cut-up 4 mm, flue %.2f mm\n  Pa  Ising  register  cents to resonance 1   loud  attack  H1..H6\n", first, gSet["h"]);
    constexpr std::size_t kN = 22;
    std::vector<Result> r(kN);
    const auto at = [](std::size_t i) { return 60 * std::exp2(static_cast<double>(i) / 3.5); };
    parallel(kN, [&](std::size_t i) { r[i] = blow(p, key, at(i)); });
    for (std::size_t i = 0; i < kN; ++i)
    {
        std::printf("%5.0f  %4.1f  ", at(i), ising(p.setup, at(i), first));
        if (!r[i].v.sounds) { std::printf("---\n"); continue; }
        std::printf("r%zu%c  %+6.0f  %6.1f  %4.0f  %4.0f %4.0f %4.0f %4.0f %4.0f %4.0f\n", r[i].v.resonance, r[i].aside < -20 ? ' ' : '*', r[i].v.cents + cents(keyHz(key), first), r[i].loud, r[i].attackMs, r[i].h[0],
                    r[i].h[1], r[i].h[2], r[i].h[3], r[i].h[4], r[i].h[5]);
    }
}

void pipes()
{
    kAir = airAt(20);
    constexpr int kFrom = 36, kKeys = 61;
    constexpr double kPa[] = {0.6, 0.7, 0.85, 1.0, 1.2, 1.4, 1.7};
    constexpr std::size_t kN = std::size(kPa);
    const auto windOf = [](std::size_t i) { return gSet["wind"] * std::exp2(gSet["foot"] * (static_cast<double>(i) - 24) / 12); };
    std::vector<Pipe> p(kKeys);
    std::vector<double> stretch(kKeys, 1.0);
    std::vector<Result> at(kKeys), grid(kKeys * kN);
    parallel(kKeys, [&](std::size_t i) {
        const int key = kFrom + static_cast<int>(i);
        const double wind = windOf(i);
        p[i] = rankPipe(key);
        at[i] = blow(p[i], key, wind);
        for (int round = 0; round < static_cast<int>(gSet["tune"]) && at[i].v.right && std::abs(at[i].v.cents) > 1; ++round)
        {
            stretch[i] *= std::exp2(at[i].v.cents / 1200);
            p[i] = rankPipe(key, stretch[i]);
            at[i] = blow(p[i], key, wind);
        }
    });
    parallel(grid.size(), [&](std::size_t i) { grid[i] = blow(p[i / kN], kFrom + static_cast<int>(i / kN), windOf(i / kN) * kPa[i % kN]); });
    std::printf("key   Pa Ising | at 0.6 0.7 0.85 1 1.2 1.4 1.7 times the pressure | at it: cents stretch  loud attack  H1..H8\n");
    int right = 0, per[kN] = {}, fast = 0;
    double n = 0, x = 0, y = 0, xx = 0, xy = 0;
    for (std::size_t i = 0; i < kKeys; ++i)
    {
        std::printf("%3d %4.0f  %4.1f |", kFrom + static_cast<int>(i), windOf(i), ising(p[i].setup, windOf(i), p[i].hz));
        for (std::size_t k = 0; k < kN; ++k) { mark(grid[i * kN + k]); per[k] += grid[i * kN + k].v.right; }
        const Result& r = at[i];
        std::printf(" | %+5.0f %6.4f %6.1f %4.0f ", r.v.right ? r.v.cents : 999.0, stretch[i], r.loud, r.attackMs);
        for (int h = 0; h < 8; ++h) std::printf(" %4.0f", r.h[h]);
        std::printf("\n");
        if (!r.v.right) continue;
        ++right;
        fast += r.attackMs <= 150;
        const double o = static_cast<double>(i) / 12;
        n += 1, x += o, y += r.loud, xx += o * o, xy += o * r.loud;
    }
    const double slope = (n * xy - x * y) / (n * xx - x * x), zero = (y - slope * x) / n;
    double lo = 1e9, hi = -1e9, jump = 0, jumps = 0, count = 0, old = 0;
    bool had = false;
    for (std::size_t i = 0; i < kKeys; ++i)
    {
        if (!at[i].v.right) { had = false; continue; }
        const double e = at[i].loud - zero - slope * static_cast<double>(i) / 12;
        lo = std::min(lo, e), hi = std::max(hi, e);
        if (had) jump = std::max(jump, std::abs(e - old)), jumps += std::abs(e - old), ++count;
        old = e, had = true;
    }
    std::printf("in register at the wind %d of %d; over the pressure", right, kKeys);
    for (const int v : per) std::printf(" %d", v);
    std::printf("; slope %+.1f LU/octave, span %.1f, jump %.1f / %.1f LU; attack within 150 ms %d of %d\n", slope, hi - lo, jump, count > 0 ? jumps / count : 0.0, fast, right);
}

void windows()
{
    kAir = airAt(20);
    const auto step = static_cast<std::size_t>(gSet["step"]);
    const std::size_t count = 60 / step + 1;
    constexpr std::size_t kN = 29;
    const auto at = [](std::size_t i) { return 20 * std::exp2(static_cast<double>(i) / 4); };
    std::vector<Pipe> p(count);
    std::vector<Result> r(count * kN);
    parallel(count, [&](std::size_t i) { p[i] = rankPipe(36 + static_cast<int>(i * step)); });
    parallel(r.size(), [&](std::size_t i) { r[i] = blow(p[i / kN], 36 + static_cast<int>(i / kN * step), at(i % kN)); });
    std::printf("key  flue  W/h | registers from 20 Pa on, four per doubling | window Pa  Ising | at its `place`: cents loud attack H1..H6\n");
    std::size_t speak = 0;
    double sum[4] = {}, slowest = 0, narrowest = 1e9;
    for (std::size_t i = 0; i < count; ++i)
    {
        std::printf("%3zu  %4.2f %5.1f | ", 36 + i * step, 1e3 * p[i].setup.h, p[i].setup.w / p[i].setup.h);
        std::size_t run = 0, best = 0, to = 0;
        for (std::size_t k = 0; k < kN; ++k)
        {
            const Result& q = r[i * kN + k];
            std::printf("%c", !q.v.sounds ? '.' : q.v.right ? '1' : q.aside >= -20 ? '*' : static_cast<char>('0' + std::min<std::size_t>(9, q.v.resonance)));
            run = q.v.right ? run + 1 : 0;
            if (run > best) best = run, to = k;
        }
        if (best == 0) { std::printf(" | none\n"); continue; }
        ++speak;
        const double lo = at(to + 1 - best), hi = at(to);
        const std::size_t chosen = to + 1 - best + static_cast<std::size_t>(std::lround(gSet["place"] * static_cast<double>(best - 1)));
        const Result& q = r[i * kN + chosen];
        const double octave = static_cast<double>(i * step) / 12;
        sum[0] += octave, sum[1] += q.loud, sum[2] += octave * octave, sum[3] += octave * q.loud;
        slowest = std::max(slowest, q.attackMs), narrowest = std::min(narrowest, hi / lo);
        std::printf(" | %4.0f-%4.0f  %3.1f-%3.1f | %4.0f Pa %+4.0f %6.1f %4.0f ", lo, hi, ising(p[i].setup, lo, p[i].hz), ising(p[i].setup, hi, p[i].hz), at(chosen), q.v.cents, q.loud, q.attackMs);
        for (int h = 0; h < 6; ++h) std::printf(" %4.0f", q.h[h]);
        std::printf("\n");
    }
    const double n = static_cast<double>(speak), slope = (n * sum[3] - sum[0] * sum[1]) / std::max(1e-9, n * sum[2] - sum[0] * sum[0]);
    std::printf("with a window: %zu of %zu, narrowest hi/lo %.1f; loudness %+.1f LU/octave; slowest attack %.0f ms\n", speak, count, narrowest, slope, slowest);
}

/// Shakuhachi: pp and ff of pressure, opening and aim, length of the jet and mass at the mouth.
struct Blow
{
    double pressure = 300, widthMm = 8, length = 1, aim = 0.3, massMm = 46;
};
Setup shakuSetting(int key, const Blow& b)
{
    Setup s = jetSetup();
    s.w = (1.8 + 100.0 / std::sqrt(keyHz(key))) * 1e-3 * b.length;  // Fletcher 1975 eq. 2, as at the flute: replacement
    s.h = b.widthMm * 1e-3 / gSet["ratio"];
    s.width = gSet["area"] * 1e-6 / s.w;
    s.drive *= std::min(1.0, b.widthMm / gSet["edge"]);
    massOf(s, b.massMm * 1e-3 / (kPi * 10.15e-3 * 10.15e-3));
    s.y0 = b.aim * jetValues(s, b.pressure).b;
    return s;
}
struct ShakuKey
{
    int key = 62;
    Key k;
    std::vector<double> low;
};
std::vector<ShakuKey> shakuKeys()
{
    kAir = airAt(26.85);
    const woodwind::Flute f = woodwind::shakuhachi();
    std::vector<ShakuKey> v(f.fingerings.size());
    parallel(v.size(), [&](std::size_t i) {
        v[i].key = f.fingerings[i].key;
        v[i].k = windowKey(f, f.fingerings[i], jetSetup());
        v[i].low = minimaOf(f.mouth, v[i].k.bore, 150, 5000);
    });
    return v;
}
std::string shakuLine(const ShakuKey& k, const Blow& b, const Result& r)
{
    char a[400];
    int n = std::snprintf(a, sizeof a, "%d %.1f %.2f %.3f %.3f %.2f | %d r%zu/%d %+.1f %.2f %.3f %.0f %.0f |", k.key, b.pressure, b.widthMm, b.length, b.aim, b.massMm, r.v.right ? 1 : 0, r.v.resonance, k.k.own,
                          r.v.cents, r.loud, r.centroid, r.attackMs, r.aside);
    for (int h = 0; h < 8; ++h) n += std::snprintf(a + n, sizeof a - static_cast<std::size_t>(n), " %.1f", r.h[h]);
    return a;
}
using Vector = std::array<double, 8>;  // ln P pp, ff; ln width pp, ff; ln length; aim pp, ff; mass mm
Blow blowOf(const Vector& v, double strength)
{
    const auto at = [&](std::size_t i) { return v[i] + strength * (v[i + 1] - v[i]); };
    return {std::exp(at(0)), std::exp(at(2)), std::exp(v[4]), at(5), v[7]};
}

void shakuPath(const std::string& file)
{
    const std::vector<ShakuKey> keys = shakuKeys();
    const std::size_t n = keys.size();
    const double base = gSet["base"], slope = gSet["slope"], dynamic = gSet["dynamic"];
    const auto clampWay = [&](Vector v, int key) {
        const double lo = std::log(0.7 * pressureBound(key, 0, false)), hi = std::log(pressureBound(key, 0, true));
        v[0] = std::clamp(v[0], lo, hi), v[1] = std::clamp(v[1], v[0], hi);
        v[2] = std::clamp(v[2], std::log(3.0), std::log(14.0)), v[3] = std::clamp(v[3], v[2], std::log(14.0));
        v[4] = std::clamp(v[4], std::log(0.8), std::log(1.3));
        v[5] = std::clamp(v[5], -0.2, 1.6), v[6] = std::clamp(v[6], -0.2, 1.6), v[7] = std::clamp(v[7], 25.0, 80.0);
        return v;
    };
    const auto cost = [&](std::size_t i, const Vector& v, int s) {
        const Blow b = blowOf(v, 0.25 * s);
        const Result r = soundOf(keys[i].k, shakuSetting(keys[i].key, b), b.pressure, 0.5, keys[i].low, keys[i].key);
        if (!r.v.right || r.aside > -25) return 80.0;
        const double target = base + slope * (keys[i].key - 74) / 12 - dynamic * std::array<double, 5>{1, 0.65, 0.35, 0.15, 0}[static_cast<std::size_t>(s)];
        return std::min(79.0, std::pow(r.v.cents / 12, 2) + std::pow((r.loud - target) / 2, 2) + std::pow(std::max(0.0, r.attackMs - (s == 0 ? 220 : 110)) / 35, 2));
    };
    constexpr Vector kStepOf{0.15, 0.15, 0.15, 0.15, 0.06, 0.15, 0.15, 3.0}, kSmoothOf{0.25, 0.25, 0.3, 0.3, 0.1, 0.35, 0.35, 15.0};
    std::vector<Vector> best(n);
    std::vector<double> own(n, 1e9);
    std::uint64_t z = 0x1234567887654321ull;
    const auto chance = [&] {
        z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
        return static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
    };
    const auto smooth = [&](std::size_t i, const Vector& v) {
        double c = 0;
        for (const std::size_t j : {i - 1, i + 1})
            if (j < n)
                for (std::size_t x = 0; x < 8; ++x) c += std::pow((v[x] - best[j][x]) / kSmoothOf[x], 2);
        return c;
    };
    const auto round = [&](const std::vector<Vector>& tries, std::size_t per, bool free) {
        std::vector<double> parts(5 * tries.size());
        parallel(parts.size(), [&](std::size_t i) { parts[i] = cost(i / 5 / per, tries[i / 5], static_cast<int>(i % 5)); });
        for (std::size_t i = 0; i < tries.size(); ++i)
        {
            const std::size_t k = i / per;
            double c = 0;
            for (std::size_t s = 0; s < 5; ++s) c += parts[5 * i + s];
            if (own[k] > 1e8 || c + (free ? 0 : smooth(k, tries[i])) < own[k] + (free ? 0 : smooth(k, best[k]))) own[k] = c, best[k] = tries[i];
        }
    };
    const auto per = static_cast<std::size_t>(gSet["tries"]);
    std::vector<Vector> tries(n * per);
    for (std::size_t i = 0; i < tries.size(); ++i)
    {
        const int key = keys[i / per].key;
        const double lo = std::log(0.7 * pressureBound(key, 0, false)), hi = std::log(pressureBound(key, 0, true));
        Vector v;
        v[0] = lo + chance() * (hi - lo), v[1] = v[0] + chance() * (hi - v[0]);
        v[2] = std::log(3.0) + chance() * std::log(14.0 / 3.0), v[3] = v[2] + chance() * (std::log(14.0) - v[2]);
        v[4] = std::log(0.8) + chance() * std::log(1.3 / 0.8), v[5] = 1.4 * chance(), v[6] = 1.4 * chance(), v[7] = 30 + 40 * chance();
        tries[i] = clampWay(v, key);
    }
    round(tries, per, true);
    const int rounds = static_cast<int>(gSet["rounds"]);
    constexpr std::size_t kTries = 10;
    tries.resize(n * kTries);
    for (int g = 0; g < rounds; ++g)
    {
        const double size = 1.2 * std::pow(0.15, static_cast<double>(g) / rounds);
        for (std::size_t i = 0; i < tries.size(); ++i)
        {
            const std::size_t k = i / kTries;
            Vector v = best[k];
            if (i % kTries == 0 && k > 0 && k + 1 < n)
                for (std::size_t x = 0; x < 7; ++x) v[x] = 0.5 * (best[k - 1][x] + best[k + 1][x]);
            else
                for (std::size_t x = 0; x < 8; ++x)
                    if (chance() < 0.5) v[x] += size * kStepOf[x] * std::sqrt(-2 * std::log(chance() + 1e-12)) * std::cos(2 * kPi * chance());
            tries[i] = clampWay(v, keys[k].key);
        }
        round(tries, kTries, false);
    }
    double all = 0;
    std::ofstream out(file);
    for (std::size_t i = 0; i < n; ++i)
    {
        all += own[i];
        for (int s = 0; s < 5; ++s)
        {
            const Blow b = blowOf(best[i], 0.25 * s);
            out << keys[i].key << ' ' << b.pressure << ' ' << b.widthMm << ' ' << b.length << ' ' << b.aim << ' ' << b.massMm << '\n';
        }
    }
    std::fprintf(stderr, "cost %.0f\n", all);
}

void shakuTones(const std::string& file)
{
    const std::vector<ShakuKey> keys = shakuKeys();
    std::vector<std::pair<std::size_t, Blow>> tones;
    std::ifstream in(file);
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream s(l);
        int key = 0;
        Blow b;
        if (s >> key >> b.pressure >> b.widthMm >> b.length >> b.aim >> b.massMm) tones.emplace_back(static_cast<std::size_t>(key - 62), b);
    }
    std::vector<Result> r(tones.size());
    parallel(tones.size(), [&](std::size_t i) {
        const ShakuKey& k = keys[tones[i].first];
        r[i] = soundOf(k.k, shakuSetting(k.key, tones[i].second), tones[i].second.pressure, 1.0, k.low, k.key);
    });
    std::printf("key P width length aim mass | right res/own cents loud centroid attack aside | h1..h8\n");
    for (std::size_t i = 0; i < tones.size(); ++i) std::puts(shakuLine(keys[tones[i].first], tones[i].second, r[i]).c_str());
}

void shakuHalf(const std::string& file)
{
    kAir = airAt(26.85);
    const woodwind::Flute f = woodwind::shakuhachi();
    constexpr double kRadius[] = {0.8, 1.2, 1.6, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5};
    constexpr std::size_t kN = std::size(kRadius);
    std::vector<std::pair<int, Blow>> tones;
    std::ifstream in(file);
    std::size_t row = 0;
    for (std::string l; std::getline(in, l); ++row)
    {
        std::istringstream s(l);
        int key = 0;
        Blow b;
        if (!(s >> key >> b.pressure >> b.widthMm >> b.length >> b.aim) || row % 5 != 2) continue;
        b.massMm = 46;
        if (woodwind::fingeringFor(f, key)->half >= 0) tones.emplace_back(key, b);
    }
    std::vector<Result> r(tones.size() * kN);
    parallel(r.size(), [&](std::size_t i) {
        const auto& [key, b] = tones[i / kN];
        woodwind::Flute g = f;
        g.halfRadiusM = kRadius[i % kN] * 1e-3;
        const Key k = windowKey(g, *woodwind::fingeringFor(g, key), jetSetup());
        r[i] = soundOf(k, shakuSetting(key, b), b.pressure, 0.6, minimaOf(g.mouth, k.bore, 150, 5000), key);
    });
    std::printf("key | cents at a radius of");
    for (const double x : kRadius) std::printf(" %.1f", x);
    std::printf(" mm (open hole 5.0)\n");
    for (std::size_t i = 0; i < tones.size(); ++i)
    {
        std::printf("%d |", tones[i].first);
        for (std::size_t k = 0; k < kN; ++k) mark(r[i * kN + k]);
        std::printf("\n");
    }
}

void jetTable()
{
    kAir = airAt(20);
    std::printf("the jet at the wind, as multiples of W/U, and its growth at the first resonance of the pipe\nkey  W/h  delay  |gain| of H1  of H3\n");
    for (int key = 36; key <= 96; key += 12)
    {
        const Pipe p = rankPipe(key);
        const double u = std::sqrt(2 * gSet["wind"] / kAir.density);
        const auto at = [&](double f) { return jetFilter(p.setup, gSet["wind"], f) * Complex(0, 2 * kPi * f); };
        const double d = -std::arg((1.0 - at(1.0)) / (1.0 - at(0.5))) / (2 * kPi * 0.5);
        std::printf("%3d %5.1f  %5.2f   %7.1f %7.1f\n", key, p.setup.w / p.setup.h, d * u / p.setup.w, std::abs(at(p.hz)), std::abs(at(3 * p.hz)));
    }
}
}  // namespace

#ifndef PIPE_MAIN  // the probe of the breath (S331) includes this one
#define PIPE_MAIN main
#endif
int PIPE_MAIN(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    const bool named = what == "path" || what == "tones" || what == "half";
    for (int i = named ? 3 : 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        const std::size_t e = a.find('=');
        if (e == std::string::npos || !gSet.contains(a.substr(0, e))) return 2;
        gSet[a.substr(0, e)] = std::stod(a.substr(e + 1));
    }
    if (what == "checked") checkedPipe();
    else if (what == "pipes") pipes();
    else if (what == "jet") jetTable();
    else if (what == "window") windows();
    else if (what == "path" && argc > 2) shakuPath(argv[2]);
    else if (what == "half" && argc > 2) shakuHalf(argv[2]);
    else if (what == "tones" && argc > 2) shakuTones(argv[2]);
    else return 2;
    return 0;
}
