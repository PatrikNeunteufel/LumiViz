// S328 (38-4): what the player can move on flute and alto flute — pressure, lip opening, length and aim of the jet — and what the tone does.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S328_weg_der_staerke.cpp <out.exe>
//   <out.exe> table <flute|alto> [lip=<mm>] [lips=<output of tune>] [ratio=<w/h>] [part=<i>/<n>]     every key on a grid of the four; one line per tone to stdout
//   <out.exe> reach <flute|alto> [tones per key]              seven keys, everything by chance: what the model can reach; second half: also cp, spread, drive
//   <out.exe> polish <list> <goals> <a|t|b> [rounds=40] [base=-35] [attack=1] [loud=1] [drive=0.145] [spread=0.08] [vena=0.36]   goes on from a list in the time step; t: the aim moves with the strength, b: one pressure
//   <out.exe> recorder <table of the recorder> [drive] [inside]  the window of pressure of every note of a recorder: register, pitch, loudness
//   <out.exe> tones <file> [rise=<s>]                                     the tones of a list, same line; `tune` instead: the lip puts each on its pitch
// Line of a list: instrument key pressure[Pa] width[mm] length[factor on 1.8 + 100/sqrt(f) mm] aim[of b] lip[mm] ratio
//   and, as far as the line goes (S329): drive spread vena inside strips edge[mm] shape lowpass[Hz]; `polish` takes each as key=value,
//   `table` takes drive= and inside=, `reach` takes them as fourth and fifth argument
// Jet after FL16 a and FL18 a: wave 0.35 U, b = 2h/5 + 0.08 W, source times 0.145. The alto flute takes every dimension of the mouth times 4/3,
// the length of the jet follows the sounding frequency (Fletcher 1975 p. 233: player C held the same relation on the alto flute for the pressure).
// Level: sources out of mouth, open holes and end, mean over all directions at 1 m; loudness with the K weighting of ITU-R BS.1770, one channel.
#include <array>
#include <map>
#define FLUTE_MAIN fluteCheckMain
#include "2027-01-01_S328_strahl_querfloete.cpp"
#undef FLUTE_MAIN

namespace
{
constexpr double kFixedLip = 2e-3;  // of the pipe that stands for the lips, in the filter; the rest is a mass and can move in the time step

struct Tone
{
    bool alto = false;
    int key = 60;
    double pressure = 300, widthMm = 10, length = 1, aim = 0.2, lipMm = 6, ratio = 15;
    double rise = 0.01, vena = 0.36;
    double cp = 0.35, spread = 0.08, drive = 0.145;  // FL16 a, FL18 a; moved by `reach` only
    double inside = 1.0;                              // S329: factor on the displacement of the jet, see the bench
    double strips = 1, edge = 0, shape = 0, lowpass = 0;  // S329: strips across the jet, depth of the curved edge [mm], form of the saturation, low pass [Hz]

    /// The values after the eight of a line, as far as the line goes: drive spread vena inside strips edge shape lowpass.
    void more(std::istream& s)
    {
        double a = 0, b = 0;
        if (s >> a >> b) { drive = a; spread = b; }
        for (double* x : {&vena, &inside, &strips, &edge, &shape, &lowpass})
            if (s >> a) *x = a;
    }
    void take(std::map<std::string, double>& set)
    {
        drive = set["drive"], spread = set["spread"], vena = set["vena"], inside = set["inside"];
        strips = set["strips"], edge = set["edge"], shape = set["shape"], lowpass = set["lowpass"];
    }
    [[nodiscard]] std::string tail() const
    {
        char a[120];
        std::snprintf(a, sizeof a, "%.4f %.4f %.3f %.4f %.0f %.2f %.2f %.0f", drive, spread, vena, inside, strips, edge, shape, lowpass);
        return a;
    }
};
struct Result
{
    Verdict v;
    double loud = -200, centroid = 0, attackMs = -1, startMs = -1, aside = 0, h[10] = {};
};

Setup setting(const Tone& t)
{
    const double scale = t.alto ? 4.0 / 3.0 : 1.0, f = keyHz(t.key);
    const int written = t.key + (t.alto ? 5 : 0);
    const double open = (6.0 - 2.5 * std::clamp((written - 60) / 31.0, 0.0, 1.0)) * 1e-3 * scale, hole = 2 * 5.7e-3 * scale, lipRadius = 3.9e-3 * scale;
    Setup s;
    s.cp = t.cp;
    s.rise = t.rise;
    s.vena = t.vena;
    s.spread = t.spread;
    s.inside = t.inside;
    s.strips = static_cast<int>(t.strips);
    s.edgeA = t.edge * 1e-3 * scale;
    s.edgeR = 6e-3 * scale;
    s.lipWide = t.widthMm * 1e-3;
    s.shape = t.shape;
    s.lowpass = t.lowpass;
    s.w = (1.8 + 100.0 / std::sqrt(f)) * 1e-3 * t.length;
    s.h = t.widthMm * 1e-3 / t.ratio;
    s.width = segment(0.5 * hole, open) / s.w;
    s.drive = t.drive * std::min(1.0, t.widthMm * 1e-3 / hole);
    s.mouthM = (t.lipMm * 1e-3 - kFixedLip * scale) / (lipRadius * lipRadius) * (7.35e-3 * 7.35e-3);
    s.y0 = t.aim * jetValues(s, t.pressure).b;
    return s;
}

/// A fingering with its filter, its minima for some lengths of the lips and its radiation.
struct Key
{
    BoreFilter filter;
    Bore bore;
    woodwind::Mouth mouth;
    int own = 1;
    std::vector<double> radiation;  // |pressure at 1 m| per flow in the mouth, every 20 Hz
    double knownLip = -1;           // the minima for this length are kept: looking for them costs more than the tone
    std::vector<double> known;

    std::vector<double> minimaWith(double lipMm) const
    {
        if (lipMm == knownLip) return known;
        woodwind::Mouth m = mouth;
        m.lipLengthM = lipMm * 1e-3;
        std::vector<double> v;
        for (const ImpedanceMode& x : woodwind::mouthModes(m, bore, 120, 5000, kAir, 3.0)) v.push_back(x.hz);
        return v;
    }
};
constexpr double kRadiationStep = 20.0;

Key prepare(bool alto, int key, double lipMm = -1)
{
    const woodwind::Flute fl = alto ? woodwind::altoFlute() : woodwind::flute();
    const woodwind::Fingering& g = *woodwind::fingeringFor(fl, key);
    Key k;
    k.own = g.resonance;
    k.bore = woodwind::fingeredBore(fl, g);
    k.mouth = fl.mouth;
    Options o;
    o.lip = kFixedLip * (alto ? 4.0 / 3.0 : 1.0) + kLumpedLip;  // `fluteFilter` takes the lumped part off again
    k.filter = fluteFilter(fl, g, Setup{}, o);
    for (double f = kRadiationStep; f <= 16000; f += kRadiationStep)
    {
        const TubeResponse r = woodwind::mouthResponse(k.mouth, k.bore, f, kAir);
        const double wave = 2 * kPi * f / kAir.speedOfSound;
        double sum = 0;
        for (const OpeningFlow& a : r.flows)
            for (const OpeningFlow& b : r.flows)
            {
                const double x = wave * std::abs(a.placeM - b.placeM);
                sum += (a.flow * std::conj(b.flow)).real() * (x < 1e-6 ? 1.0 : std::sin(x) / x);
            }
        k.radiation.push_back(0.5 * kAir.density * f * std::sqrt(std::max(sum, 0.0)) / std::abs(r.flows.front().flow));
    }
    if (lipMm > 0)
    {
        k.known = k.minimaWith(lipMm);
        k.knownLip = lipMm;
    }
    return k;
}

/// K weighting, power.
double weight(double hz)
{
    const auto biquad = [&](double b0, double b1, double b2, double a1, double a2) {
        const Complex z = std::polar(1.0, -2 * kPi * hz / 48000.0);
        return std::norm((b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z));
    };
    return biquad(1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585) * biquad(1, -2, 1, -1.99004745483398, 0.99007225036621);
}

/// A tone with any setting; `low`: the minima that the register is judged with, `from`: nothing below is looked for.
Result soundOf(const Key& k, const Setup& s, double pressure, double seconds, const std::vector<double>& low, int key, double from = 150.0, double listenS = 0.16)
{
    Result r;
    const std::vector<double> x = play(s, k.filter, {pressure}, seconds);
    const Sound q = listen(x, x.size(), s.rate, from, listenS);
    r.v = judge(q, low, key, k.own);
    r.aside = q.aside;
    if (!r.v.sounds) return r;
    // partials by the energy around them
    const std::size_t n = 16384;
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i) w[i] = x[x.size() - n + i] * (0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<Complex> f(n / 2 + 1);
    fft().forward(w, f);
    const double bin = static_cast<double>(s.rate) / static_cast<double>(n);
    double all = 0, loud = 0, moment = 0, power[10] = {};
    for (int i = 1; i <= 30 && i * q.hz < 15000; ++i)
    {
        const double hz = i * q.hz;
        const auto c = static_cast<std::size_t>(hz / bin + 0.5);
        double e = 0;
        for (std::size_t j = c - 3; j <= c + 3; ++j) e += std::norm(f[j]);
        e *= 16.0 / (1.5 * static_cast<double>(n) * static_cast<double>(n));
        const double at = hz / kRadiationStep - 1;
        const auto lo = static_cast<std::size_t>(std::max(0.0, at));
        const double gain = k.radiation[lo] + (at - static_cast<double>(lo)) * (k.radiation[lo + 1] - k.radiation[lo]), p = 0.5 * e * gain * gain;
        all += p;
        moment += i * p;
        loud += p * weight(hz);
        if (i <= 10) power[i - 1] = p;
    }
    r.loud = -0.691 + 10 * std::log10(loud + 1e-30);
    r.centroid = moment / all;
    for (int i = 0; i < 10; ++i) r.h[i] = 10 * std::log10(power[i] / all + 1e-12);
    // from 30 dB below the level to 3 dB below it
    const std::size_t hop = static_cast<std::size_t>(s.rate) / 400, window = 4 * hop;
    std::vector<double> level;
    for (std::size_t i = 0; i + window <= x.size(); i += hop)
    {
        double e = 0;
        for (std::size_t j = i; j < i + window; ++j) e += x[j] * x[j];
        level.push_back(e);
    }
    double last = 0;
    for (std::size_t i = level.size() - 40; i < level.size(); ++i) last += level[i] / 40;
    std::size_t end = 0;
    while (end < level.size() && level[end] < 0.5 * last) ++end;
    std::size_t start = end;
    while (start > 0 && level[start] > 1e-3 * last) --start;
    r.attackMs = static_cast<double>(end - start) * 2.5;
    r.startMs = static_cast<double>(end) * 2.5 + 5;
    return r;
}

/// `near`: the register is judged with the minima kept in the key — they move far less with the lips than the registers lie apart.
Result sound(const Key& k, const Tone& t, double seconds = 0.6, bool near = false)
{
    return soundOf(k, setting(t), t.pressure, seconds, near ? k.known : k.minimaWith(t.lipMm), t.key);
}

void head() { std::printf("inst key P width length aim lip ratio own right res cent loud centroid attack start aside h1 h2 h3 h4 h5 h6 h7 h8 h9 h10\n"); }
std::string line(const Tone& t, const Key& k, const Result& r)
{
    char a[400];
    int n = std::snprintf(a, sizeof a, "%s %d %.1f %.2f %.3f %.3f %.2f %.1f %d %d %zu %.1f %.2f %.3f %.0f %.0f %.0f", t.alto ? "alto" : "flute", t.key, t.pressure, t.widthMm, t.length, t.aim, t.lipMm,
                          t.ratio, k.own, r.v.right ? 1 : 0, r.v.resonance, r.v.cents, r.loud, r.centroid, r.attackMs, r.startMs, r.aside);
    for (const double h : r.h) n += std::snprintf(a + n, sizeof a - static_cast<std::size_t>(n), " %.1f", h);
    return a;
}

/// Lowest (player, pp) and highest (player, ff) pressure, between the seven notes straight in the logarithms.
double pressureBound(int writtenKey, double soundingShift, bool high)
{
    const auto at = [&](int i) {
        double v = high ? 0 : 1e9;
        for (const auto& p : kPressure[i])
            for (const double x : p) v = high ? std::max(v, x) : std::min(v, x);
        return v;
    };
    const double key = writtenKey + soundingShift;
    int i = 0;
    while (i < 5 && key > kFletcherKeys[i + 1]) ++i;
    return at(i) * std::pow(at(i + 1) / at(i), (key - kFletcherKeys[i]) / (kFletcherKeys[i + 1] - kFletcherKeys[i]));
}

/// Median length of the lips per key from an output of `tune`.
std::map<int, double> lipsOf(const std::string& file)
{
    std::map<int, std::vector<double>> all;
    std::ifstream in(file);
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream s(l);
        std::string name;
        double key = 0, p = 0, w = 0, len = 0, aim = 0, lip = 0;
        if (s >> name >> key >> p >> w >> len >> aim >> lip) all[static_cast<int>(key)].push_back(lip);
    }
    std::map<int, double> m;
    for (auto& [k, v] : all)
    {
        std::sort(v.begin(), v.end());
        m[k] = v[v.size() / 2];
    }
    return m;
}

void table(bool alto, double lipMm, int part, int parts, const std::map<int, double>& lips, double ratio, double drive = 0.145, double inside = 1.0)
{
    const auto lipAt = [&](int key) { return lips.contains(key) ? lips.at(key) : lipMm * (alto ? 4.0 / 3.0 : 1.0); };
    constexpr double kWidth[] = {3.5, 5, 7, 10}, kLength[] = {0.95, 1.1}, kAim[] = {0.1, 0.4, 0.7, 1.0, 1.3};
    constexpr int kPressures = 8;
    std::vector<Tone> tones;
    const int from = alto ? 55 : 60;
    for (int key = from; key <= from + 36; ++key)
        if ((key - from) % parts == part)
            for (int p = 0; p < kPressures; ++p)
                for (const double w : kWidth)
                    for (const double l : kLength)
                        for (const double a : kAim)
                        {
                            const double lo = pressureBound(key, 0, false), hi = pressureBound(key, 0, true);
                            tones.push_back({alto, key, lo * std::pow(hi / lo, p / (kPressures - 1.0)), w * (alto ? 4.0 / 3.0 : 1.0), l, a, lipAt(key), ratio});
                            tones.back().drive = drive;
                            tones.back().inside = inside;
                        }
    std::vector<Key> keys(37);
    parallel(37, [&](std::size_t i) { if (static_cast<int>(i) % parts == part) keys[i] = prepare(alto, from + static_cast<int>(i), lipAt(from + static_cast<int>(i))); });
    std::vector<std::string> out(tones.size());
    parallel(tones.size(), [&](std::size_t i) {
        const Key& k = keys[static_cast<std::size_t>(tones[i].key - from)];
        out[i] = line(tones[i], k, sound(k, tones[i], 0.5));
    });
    head();
    for (const std::string& o : out) std::puts(o.c_str());
}

/// Every note of a recorder (table as for `played` of the folk flute) at 41 pressures from a fifth to four times the played one, each from
/// silence. The jet is fixed by the windway, so the pressure is all the player has.
void recorder(const std::string& file, double drive = 0.145, double inside = 1.0)
{
    struct Row { std::string name; int reg; double pa, hz; Bore b; };
    std::vector<Row> rows;
    std::vector<Section> tube;
    Setup s;
    s.cp = 0.35;
    s.spread = 0.08;
    s.drive = drive;
    s.inside = inside;
    std::ifstream in(file);
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream i(l);
        std::string k;
        i >> k;
        if (k == "air") { double c; i >> c; kAir = airAt(c); }
        else if (k == "mouth")
        {
            double m;
            i >> m >> s.w >> s.width >> s.h;
            s.mouthM = m * kPi * 7.35e-3 * 7.35e-3;
        }
        else if (k == "tube") { Section c; i >> c.lengthM >> c.radiusInM >> c.radiusOutM; tube.push_back(c); }
        else if (k == "note")
        {
            Row n;
            i >> n.name >> n.reg >> n.pa >> n.hz;
            n.b.end = Termination::Unflanged;
            n.b.sections = tube;
            rows.push_back(n);
        }
        else if (k == "hole")
        {
            ToneHole h;
            int open;
            i >> h.positionM >> h.radiusM >> h.chimneyM >> h.outerRadiusM >> open;
            h.open = open != 0;
            rows.back().b.holes.push_back(h);
        }
    }
    constexpr std::size_t kN = 41;
    std::vector<BoreFilter> bores(rows.size());
    parallel(rows.size(), [&](std::size_t i) { bores[i] = boreFilter(rows[i].b, s, s.divide && rows[i].reg == 2); });
    struct Point { bool right; double cent, loud, h2, h3; };
    std::vector<Point> out(rows.size() * kN);
    parallel(out.size(), [&](std::size_t i) {
        const Row& r = rows[i / kN];
        const std::vector<double> x = play(s, bores[i / kN], {0.2 * r.pa * std::pow(20.0, static_cast<double>(i % kN) / (kN - 1))}, 0.4);
        const Sound q = listen(x, x.size(), s.rate);
        const double c = cents(q.hz, r.hz);
        Point& p = out[i];
        p = {q.level >= 0 && std::abs(c) < 250 && q.aside < -20, c, -200, q.h[1], q.h[2]};
        if (!p.right) return;
        double sum = 0;
        for (int n = 1; n <= 6; ++n)
        {
            const double f = n * q.hz, wave = 2 * kPi * f / kAir.speedOfSound;
            const TubeResponse t = tubeResponse(r.b, f, kAir);
            std::vector<OpeningFlow> flows = t.flows;
            OpeningFlow mouth;
            mouth.flow = -1.0 / t.impedance;
            flows.push_back(mouth);
            double e = 0;
            for (const OpeningFlow& a : flows)
                for (const OpeningFlow& b : flows)
                {
                    const double y = wave * std::abs(a.placeM - b.placeM);
                    e += (a.flow * std::conj(b.flow)).real() * (y < 1e-6 ? 1.0 : std::sin(y) / y);
                }
            const double gain = 0.5 * kAir.density * f * std::sqrt(std::max(e, 0.0)) / std::abs(mouth.flow), u = std::pow(10.0, (q.level + q.h[n - 1]) / 20) * 1e-6;
            sum += 0.5 * u * u * gain * gain * weight(f);
        }
        p.loud = -0.691 + 10 * std::log10(sum + 1e-30);
    });
    std::printf("note reg played | window lo hi  hi/lo | cents lo..hi | loudness lo hi  difference | H2 H3 at the top\n");
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        std::size_t lo = 0, hi = 0, best = 0;  // the longest run without a gap
        for (std::size_t a = 0; a < kN; ++a)
        {
            std::size_t b = a;
            while (b < kN && out[i * kN + b].right) ++b;
            if (b - a > best) { best = b - a; lo = a; hi = b - 1; }
        }
        const auto pa = [&](std::size_t k) { return 0.2 * rows[i].pa * std::pow(20.0, static_cast<double>(k) / (kN - 1)); };
        const Point &p = out[i * kN + lo], &q = out[i * kN + hi];
        std::printf("%-5s %d %4.0f | %4.0f %4.0f %5.2f | %+4.0f %+4.0f | %6.1f %6.1f %5.1f | %4.0f %4.0f\n", rows[i].name.c_str(), rows[i].reg, rows[i].pa, pa(lo), pa(hi), pa(hi) / pa(lo), p.cent, q.cent, p.loud, q.loud,
                    q.loud - p.loud, q.h2, q.h3);
    }
}

/// What the model can reach at seven keys.
void reach(bool alto, int count, double drive = 0.145, double inside = 1.0)
{
    const double scale = alto ? 4.0 / 3.0 : 1.0;
    constexpr double kLips[] = {4, 6, 9};
    const int from = alto ? 55 : 60;
    std::vector<Key> keys(21);
    parallel(21, [&](std::size_t i) { keys[i] = prepare(alto, from + 5 * static_cast<int>(i / 3), kLips[i % 3] * scale); });
    std::vector<std::string> out(static_cast<std::size_t>(7 * count));
    parallel(out.size(), [&](std::size_t i) {
        std::uint64_t z = (i + 1) * 0x9E3779B97F4A7C15ull;
        const auto chance = [&](double lo, double hi) {
            z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
            return lo + (hi - lo) * static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
        };
        const auto ratio = [&](double lo, double hi) { return lo * std::pow(hi / lo, chance(0, 1)); };
        for (int k = 0; k < 8; ++k) chance(0, 1);
        const std::size_t j = i % 7, lip = static_cast<std::size_t>(chance(0, 2.999));
        Tone t;
        t.alto = alto;
        t.key = from + 5 * static_cast<int>(j);
        t.pressure = ratio(0.6 * pressureBound(t.key, 0, false), 1.2 * pressureBound(t.key, 0, true));
        t.widthMm = ratio(3, 12) * scale;
        t.length = ratio(0.8, 1.5);
        t.aim = chance(-0.2, 2);
        t.lipMm = kLips[lip] * scale;
        t.ratio = ratio(6, 20);
        t.drive = drive;
        t.inside = inside;
        if (i >= out.size() / 2)
        {
            t.cp = ratio(0.25, 0.5);
            t.spread = ratio(0.04, 0.2);
            (inside < 1 ? t.inside : t.drive) = ratio(0.05, 0.4);  // the factor of Price, wherever it stands (S329)
        }
        const Key& k = keys[3 * j + lip];
        char more[80];
        std::snprintf(more, sizeof more, " %.3f %.3f %.3f", t.cp, t.spread, inside < 1 ? t.inside : t.drive);
        out[i] = line(t, k, sound(k, t, 0.5)) + more;
    });
    std::printf("inst key P width length aim lip ratio own right res cent loud centroid attack start aside h1 h2 h3 h4 h5 h6 h7 h8 h9 h10 cp spread drive\n");
    for (const std::string& o : out) std::puts(o.c_str());
}

void toneList(const std::string& file, bool tune, double rise)
{
    std::vector<Tone> tones;
    std::ifstream in(file);
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream s(l);
        std::string name;
        Tone t;
        if (s >> name >> t.key >> t.pressure >> t.widthMm >> t.length >> t.aim >> t.lipMm >> t.ratio)
        {
            t.more(s);
            t.alto = name == "alto";
            t.rise = rise;
            tones.push_back(t);
        }
    }
    std::vector<Key> keys(2 * 128);
    std::vector<std::size_t> need;
    for (const Tone& t : tones)
    {
        const std::size_t i = static_cast<std::size_t>(t.key) + (t.alto ? 128u : 0u);
        if (std::find(need.begin(), need.end(), i) == need.end()) need.push_back(i);
    }
    parallel(need.size(), [&](std::size_t i) { keys[need[i]] = prepare(need[i] >= 128, static_cast<int>(need[i] % 128)); });
    std::vector<std::string> out(tones.size());
    parallel(tones.size(), [&](std::size_t i) {
        Tone t = tones[i];
        const Key& k = keys[static_cast<std::size_t>(t.key) + (t.alto ? 128u : 0u)];
        Result r = sound(k, t, 1.0);
        for (int round = 0; tune && round < 7 && r.v.right && std::abs(r.v.cents) > 0.5; ++round)
        {
            Tone other = t;
            other.lipMm += r.v.cents > 0 ? 0.5 : -0.5;
            const double slope = (sound(k, other, 1.0).v.cents - r.v.cents) / (other.lipMm - t.lipMm);
            if (!(slope < -0.5 && slope > -200)) break;
            Tone next = t;
            next.lipMm = std::clamp(t.lipMm - r.v.cents / slope, (t.alto ? 4.0 / 3.0 : 1.0) * 2.3, t.alto ? 26.0 : 20.0);
            const Result q = sound(k, next, 1.0);
            if (!q.v.right || std::abs(q.v.cents) >= std::abs(r.v.cents)) break;
            t = next;
            r = q;
        }
        out[i] = line(t, k, r);
    });
    head();
    for (const std::string& o : out) std::puts(o.c_str());
}
/// One key of a path: pp and ff of pressure, opening, aim; length of the jet and of the lips. Logarithms except for the aim and the lips.
struct Way
{
    double v[8] = {};  // ln P pp, ln P ff, ln w pp, ln w ff, ln length, aim pp, aim ff, lip mm
};
constexpr double kStep[8] = {0.15, 0.15, 0.15, 0.15, 0.06, 0.15, 0.15, 0.5}, kSmooth[8] = {0.25, 0.25, 0.3, 0.3, 0.1, 0.35, 0.35, 3.0};
Tone toneOf(const Way& w, const Tone& like, double strength)
{
    const auto at = [&](int i) { return w.v[i] + strength * (w.v[i + 1] - w.v[i]); };
    Tone t = like;
    t.pressure = std::exp(at(0));
    t.widthMm = std::exp(at(2));
    t.length = std::exp(w.v[4]);
    t.aim = at(5);
    t.lipMm = w.v[7];
    return t;
}

void polish(const std::string& list, const std::string& goalFile, char way, std::map<std::string, double> set)
{
    const int rounds = static_cast<int>(set["rounds"]);
    const double base = set["base"], attackShare = set["attack"], loudShare = set["loud"];
    std::ifstream in(list), goals(goalFile);
    std::vector<Tone> start;
    for (std::string l; std::getline(in, l);)
    {
        std::istringstream s(l);
        std::string name;
        Tone t;
        if (!(s >> name >> t.key >> t.pressure >> t.widthMm >> t.length >> t.aim >> t.lipMm >> t.ratio)) continue;
        t.alto = name == "alto";
        t.take(set);
        start.push_back(t);
    }
    const std::size_t n = start.size() / 5;
    const bool alto = start.front().alto;
    std::map<std::pair<int, int>, std::array<double, 9>> goal;  // register, strength 0/2/4
    for (std::string name; goals >> name;)
    {
        int r = 0, s = 0;
        std::array<double, 9> g{};
        goals >> r >> s;
        for (double& x : g) goals >> x;
        if ((name == "alto") == alto) goal[{r, s}] = g;
    }
    const double tight4 = alto ? 6 : 3, tight8 = alto ? 10 : 5, tightC = std::log(alto ? 1.5 : 1.22), scale = alto ? 4.0 / 3.0 : 1.0;
    std::vector<Key> keys(n);
    parallel(n, [&](std::size_t i) { keys[i] = prepare(alto, start[5 * i].key, start[5 * i].lipMm); });
    std::vector<Way> best(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const Tone &a = start[5 * i], &b = start[5 * i + 4];
        best[i] = {{std::log(a.pressure), std::log(b.pressure), std::log(a.widthMm), std::log(b.widthMm), std::log(a.length), a.aim, b.aim, a.lipMm}};
    }
    const auto part = [&](std::size_t i, const Way& w, int s) {
        const Tone t = toneOf(w, start[5 * i], 0.25 * s);
        const Result r = sound(keys[i], t, 0.5, true);
        if (!r.v.right || r.aside > -25) return 80.0;
        double c = std::pow(r.v.cents / 12, 2);
        const double target = base + 6.5 * (t.key - 72) / 12 - 12.0 * std::array<double, 5>{1, 0.65, 0.35, 0.15, 0}[static_cast<std::size_t>(s)];
        c += loudShare * std::pow((r.loud - target) / 2.0, 2);
        c += attackShare * std::pow(std::max(0.0, r.attackMs - (s == 0 ? 220 : 110)) / 35, 2);
        const int written = t.key + (alto ? 5 : 0), reg = 1 + (written >= 74) + (written >= 86);
        const auto g = goal.find({reg, s});
        if (g != goal.end())
        {
            constexpr double kShare[8] = {1, 1, 1, 1, 0.7, 0.7, 0.5, 0.5};
            for (int h = 0; h < 8; ++h)
            {
                const double e = std::abs(std::max(r.h[h], -60.0) - std::max(g->second[static_cast<std::size_t>(h)], -60.0)) / (h < 4 ? tight4 : tight8);
                c += kShare[h] * std::pow(std::min(e, 4.0), 2);
            }
            c += 2 * std::pow(std::min(std::abs(std::log(r.centroid / g->second[8])) / tightC, 4.0), 2);
        }
        return std::min(c, 79.0);
    };
    const auto smooth = [&](std::size_t i, const Way& w) {
        double c = 0;
        for (int d = -1; d <= 1; d += 2)
        {
            const auto j = static_cast<std::ptrdiff_t>(i) + d;
            if (j < 0 || j >= static_cast<std::ptrdiff_t>(n)) continue;
            for (int x = 0; x < 8; ++x) c += std::pow((w.v[x] - best[static_cast<std::size_t>(j)].v[x]) / kSmooth[x], 2);
        }
        return c;
    };
    constexpr std::size_t kTries = 8;
    std::vector<double> own(n, 1e9);
    std::vector<Way> tries(n * kTries);
    std::vector<double> parts(5 * n * kTries);
    std::uint64_t z = 0x1234567887654321ull;
    const auto chance = [&] {
        z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
        return static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0;
    };
    for (int round = 0; round < rounds; ++round)
    {
        const double size = 1.2 * std::pow(0.15, static_cast<double>(round) / rounds);
        for (std::size_t i = 0; i < n * kTries; ++i)
        {
            const std::size_t key = i / kTries;
            Way w = best[key];
            if (round > 0)
                for (int x = 0; x < 8; ++x)
                    if (chance() < 0.5) w.v[x] += size * kStep[x] * std::sqrt(-2 * std::log(chance() + 1e-12)) * std::cos(2 * kPi * chance());
            if (i % kTries == 0 && round > 0 && key > 0 && key + 1 < n)
                for (int x = 0; x < 7; ++x) w.v[x] = 0.5 * (best[key - 1].v[x] + best[key + 1].v[x]);
            if (way == 'b') w.v[1] = w.v[0];
            if (way != 't') w.v[6] = w.v[5];
            const double lo = std::log(0.7 * pressureBound(start[5 * key].key, 0, false)), hi = std::log(pressureBound(start[5 * key].key, 0, true));
            w.v[0] = std::clamp(w.v[0], lo, hi);
            w.v[1] = std::clamp(w.v[1], w.v[0], hi);
            w.v[2] = std::clamp(w.v[2], std::log(3.0 * scale), std::log(12.0 * scale));
            w.v[3] = std::clamp(w.v[3], w.v[2], std::log(12.0 * scale));
            w.v[4] = std::clamp(w.v[4], std::log(0.8), std::log(1.2));
            w.v[5] = std::clamp(w.v[5], -0.2, 1.6);
            w.v[6] = std::clamp(w.v[6], -0.2, 1.6);
            w.v[7] = std::clamp(w.v[7], 2.3 * scale, 20.0 * scale);
            tries[i] = w;
        }
        parallel(parts.size(), [&](std::size_t i) { parts[i] = part(i / 5 / kTries, tries[i / 5], static_cast<int>(i % 5)); });
        for (std::size_t i = 0; i < n * kTries; ++i)
        {
            const std::size_t key = i / kTries;
            double c = 0;
            for (std::size_t s = 0; s < 5; ++s) c += parts[5 * i + s];
            if (round == 0 ? own[key] > 1e8 : c + smooth(key, tries[i]) < own[key] + smooth(key, best[key]))
            {
                own[key] = c;
                best[key] = tries[i];
            }
        }
        if (round == 0 || round == rounds - 1)
        {
            double all = 0, edge = 0;
            for (std::size_t i = 0; i < n; ++i) { all += own[i]; edge += 0.5 * smooth(i, best[i]); }
            std::fprintf(stderr, "%c round %d: %.0f + smooth %.0f\n", way, round, all, edge);
        }
    }
    for (std::size_t i = 0; i < n; ++i)
        for (int s = 0; s < 5; ++s)
        {
            const Tone t = toneOf(best[i], start[5 * i], 0.25 * s);
            std::printf("%s %d %.2f %.3f %.4f %.4f %.3f %.1f %s\n", alto ? "alto" : "flute", t.key, t.pressure, t.widthMm, t.length, t.aim, t.lipMm, t.ratio, t.tail().c_str());
        }
}
}  // namespace

#ifndef PATH_MAIN  // the probe of the cause of the timbre (S329) includes this one
#define PATH_MAIN main
#endif
int PATH_MAIN(int argc, char** argv)
{
    kAir = airAt(26.85);
    const std::string what = argc > 1 ? argv[1] : "";
    if (argc < 3) return 2;
    if (what == "tones" || what == "tune") toneList(argv[2], what == "tune", argc > 3 ? std::stod(std::string(argv[3]).substr(5)) : 0.01);
    else if (what == "recorder") recorder(argv[2], argc > 3 ? std::stod(argv[3]) : 0.145, argc > 4 ? std::stod(argv[4]) : 1.0);
    else if (what == "polish" && argc > 4) 
    {
        std::map<std::string, double> set{{"rounds", 40}, {"base", -35}, {"attack", 1}, {"loud", 1}, {"drive", 0.145}, {"spread", 0.08}, {"vena", 0.36}, {"inside", 1.0},
                                           {"strips", 1}, {"edge", 0}, {"shape", 0}, {"lowpass", 0}};
        for (int i = 5; i < argc; ++i)
        {
            const std::string a = argv[i];
            const std::size_t e = a.find('=');
            if (e == std::string::npos || !set.contains(a.substr(0, e))) return 2;
            set[a.substr(0, e)] = std::stod(a.substr(e + 1));
        }
        polish(argv[2], argv[3], argv[4][0], set);
    }
    else if (what == "reach") reach(std::string(argv[2]) == "alto", argc > 3 ? std::stoi(argv[3]) : 3000, argc > 4 ? std::stod(argv[4]) : 0.145, argc > 5 ? std::stod(argv[5]) : 1.0);
    else if (what == "table")
    {
        double lip = 6, ratio = 15, drive = 0.145, inside = 1.0;
        std::map<int, double> lips;
        int part = 0, parts = 1;
        for (int i = 3; i < argc; ++i)
        {
            const std::string a = argv[i];
            if (a.rfind("lip=", 0) == 0) lip = std::stod(a.substr(4));
            else if (a.rfind("ratio=", 0) == 0) ratio = std::stod(a.substr(6));
            else if (a.rfind("drive=", 0) == 0) drive = std::stod(a.substr(6));
            else if (a.rfind("inside=", 0) == 0) inside = std::stod(a.substr(7));
            else if (a.rfind("lips=", 0) == 0) lips = lipsOf(a.substr(5));
            else if (a.rfind("part=", 0) == 0) { part = std::stoi(a.substr(5)); parts = std::stoi(a.substr(a.find('/') + 1)); }
            else return 2;
        }
        table(std::string(argv[2]) == "alto", lip, part, parts, lips, ratio, drive, inside);
    }
    else return 2;
    return 0;
}
