// S331 (38-6): breath of the flutes — noise of the jet, slow fluctuation of the player, the pressure coming up — on the test bench of the jet.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S331_atem_floeten.cpp <out.exe>
//   <out.exe> same <flute|alto> <list>             this time step against `play` of the bench, everything of S331 off: largest difference
//   <out.exe> render <folder> <job> [<job> ...]    tones as WAV (48 or 96 kHz, float, pressure at 1 m) and <folder>/list.tsv for the programs that measure the
//                                                  recordings (2026-12-30_S326_atem.exe, 2027-01-01_S331_ansatz.exe)
//   <out.exe> register <job> [<job> ...]           every tone of the job: does it keep its register, how long does it take
// job, one word with bars between its parts: name | flute, alto, recorder, organ or shakuhachi | list or table (- for the organ) | strength 0, 0.5, 1 | key=value,...
//   keys=<n>     n keys, evenly over the range (0: all)          seconds= hold     seeds=<n>     rate=
//   eps= k= q=   noise: pressure jump eps * rho/2 U^2 * xi over the mouth, xi through a band pass at k U/h with the quality q (Verge & Hirschberg 1995: a
//                dipole that grows with U^2, strongest at f h/U = 0.03 to 0.08); U = velocity of the jet at the slit
//   force=<c>   eps = c * (area of the slit or of the lips) / (area of the mouth) instead of a number: the force at the labium is c * rho/2 U^2 * area of the jet
//   far=1       band centre k U/W (way of the jet to the labium) instead of k U/h
//   strength= cent= corner=   fluctuation: strength (the way from pp to ff; recorder and organ: logarithm of the pressure) and pitch, two slow processes
//                of `common/Fluctuation` behind a low pass at 10 Hz, as at the reeds (S326)
//   rise=<s>     the pressure comes up; ramp=1: the jet runs at the velocity of the moment (mouth tones), ramp=0: the finished jet is faded in, as until S330
//   periods=<n>  the rise takes at most n periods of the tone
//   gain=<dB>    a slow fluctuation of the level alone, apart from the pressure (recorder: the pressure hardly moves its level)
//   shape=       of the rise: 0 smooth step in the pressure, 1 smooth step in the velocity
//   puff=        the pressure starts higher by this share and falls back within 30 ms (tongue)
// The list of a flute holds five tones per key (pp to ff); the way between them is taken from the first and the last one, as in `polish`.
#define PIPE_MAIN pipeMain
#include "2027-01-01_S330_pfeife_shakuhachi.cpp"
#undef PIPE_MAIN

#include "InstrumentModels/common/Fluctuation.hpp"

#include <functional>

namespace
{
struct Breath
{
    double eps = 0, force = 0, far = 0, k = 0.05, q = 1, strength = 0, cent = 0, corner = 0.5, rise = 0.01, ramp = 1, shape = 0, puff = 0, seconds = 3, periods = 0, gain = 0;
    std::uint32_t seed = 1;
};

/// What the player holds at a strength: the setting of the bench and its pressure.
struct Hold
{
    Setup setup;
    double pressure = 0, wide = 0;  // wide: width of the opening of the lips where the bench does not hold it
};
using Player = std::function<Hold(double)>;

/// One jet of the grid, ready for the time step.
struct Jetted
{
    std::vector<double> fir;
    double b = 0, k = 0, y0 = 0, u = 0, h = 0, share = 0;
};
/// Area of the jet where it leaves the lips or the slit, against the mouth.
double shareOf(const Hold& h)
{
    const Setup& s = h.setup;
    const double wide = h.wide > 0 ? h.wide : s.lipWide > 0 ? s.lipWide : s.width;
    return wide * s.h / mouthOf(s).area;
}
Jetted jetted(const Hold& h, std::size_t length)
{
    const JetValues j = jetValues(h.setup, h.pressure);
    return {jetFir(h.setup, h.pressure, length), j.b, j.k, h.setup.y0, std::sqrt(2 * h.pressure / kAir.density), h.setup.h, shareOf(h)};
}

/// The slow process of the reeds (`woodwind/ReedPipe.cpp`, Drift), one step per millisecond.
struct Drift
{
    Drift(std::uint32_t seed, double corner) : random(seed), raw(random), cornerHz(corner)
    {
        const double c = 10.0 / (10.0 + corner), rest = std::sqrt(c - c * c);
        y1 = c * raw.first() + rest * random.normal();
        y2 = c * raw.second() + rest * random.normal();
        scale = 1 / std::sqrt(c);
    }
    void step()
    {
        for (int i = 0; i < kFluctuationInterval; ++i) raw.step(random, 1e-3 / kFluctuationInterval, cornerHz);
        const double part = 1 - std::exp(-2 * kPi * 10.0 * 1e-3);
        y1 += part * (raw.first() - y1);
        y2 += part * (raw.second() - y2);
    }
    RandomSequence random;
    Fluctuation raw;
    double cornerHz, y1, y2, scale;
};

/// The flow in the mouth. `massPerCent`: share of the mass of the mouth that lowers the tone by one cent.
std::vector<double> breathe(const Player& player, const BoreFilter& bore, double strength, const Breath& a, double massPerCent)
{
    const Hold middle = player(strength);
    const Setup& s = middle.setup;
    const Mouth m = mouthOf(s);
    const double dt = 1.0 / s.rate;
    const std::size_t length = static_cast<std::size_t>(0.0107 * s.rate) / 16 * 16, count = static_cast<std::size_t>(a.seconds * s.rate), perMs = static_cast<std::size_t>(s.rate / 1000);
    std::optional<Drift> drift;
    if (a.strength > 0 || a.cent > 0 || a.gain > 0) drift.emplace(a.seed, a.corner);
    const auto strengthNow = [&] { return strength + (drift ? a.strength * drift->scale * drift->y2 : 0.0); };
    const auto centNow = [&] { return drift ? a.cent * drift->scale * drift->y1 : 0.0; };
    // the jets: over the strength for the held tone, over the velocity for the rise
    constexpr int kGrid = 16, kRamp = 32;
    const double reach = a.strength > 0 ? 4.0 * a.strength : 0.0;
    std::vector<Jetted> grid;
    for (int i = 0; i <= (reach > 0 ? kGrid : 0); ++i) grid.push_back(jetted(player(strength - reach + 2 * reach * i / kGrid), length));
    const double s0 = strengthNow(), top = std::sqrt(1 + a.puff);
    std::vector<Jetted> ramp;
    if (a.ramp > 0)
        for (int i = 1; i <= kRamp; ++i)
        {
            Hold h = player(s0);
            h.pressure *= std::pow(top * i / kRamp, 2);
            ramp.push_back(jetted(h, length));
        }
    RandomSequence random(std::uint64_t{a.seed} | std::uint64_t{1} << 32);
    JetNoise turbulence(s.rate, a.q, a.k / (a.far > 0 ? s.w : s.h));
    StreamFir past(bore.stream);
    std::optional<woodwind::Pipe> pipe;
    if (bore.divided) pipe.emplace(bore.divided, s.holeLoss);
    History v(length);
    const double r0 = bore.reflection.front(), pass = pipe ? pipe->passThrough() : bore.zc * (1.0 + r0) / (1.0 - r0), loss = 0.5 * kAir.density / (s.vena * m.area * m.area);
    std::vector<double> out;
    out.reserve(count);
    double phi = 0.0, eOld = 0.0, qOld = 0.0, now = s0, next = s0, mass = m.mass * (1 - massPerCent * centNow()), nextMass = mass, massStep = 0, strengthStep = 0;
    std::uint64_t z = 0x9E3779B97F4A7C15ull;
    const auto smooth = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
    for (std::size_t i = 0; i < count; ++i)
    {
        const double time = static_cast<double>(i) * dt;
        if (drift && i % perMs == 0)
        {
            now = next, mass = nextMass;
            drift->step();
            next = strengthNow(), nextMass = m.mass * (1 - massPerCent * centNow());
            strengthStep = (next - now) / static_cast<double>(perMs), massStep = (nextMass - mass) / static_cast<double>(perMs);
        }
        now += strengthStep, mass += massStep;
        double q = 0, u0 = 0, share = 0;
        const double mix = smooth(time / a.rise);
        const auto take = [&](const std::vector<Jetted>& g, double at, double fade) {
            at = std::clamp(at, 0.0, static_cast<double>(g.size() - 1));
            const auto n = std::min(static_cast<std::size_t>(at), g.size() - 1);
            const double x = at - static_cast<double>(n);
            const Jetted &lo = g[n], &hi = g[std::min(n + 1, g.size() - 1)];
            double eta = dotProduct(lo.fir.data(), v.data(), length);
            if (x > 0) eta += x * (dotProduct(hi.fir.data(), v.data(), length) - eta);
            const double b = lo.b + x * (hi.b - lo.b), k = lo.k + x * (hi.k - lo.k), y0 = lo.y0 + x * (hi.y0 - lo.y0);
            z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
            const double noise = s.noise * b * (static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0 - 0.5);
            u0 = (lo.u + x * (hi.u - lo.u)) * fade;
            share = lo.share + x * (hi.share - lo.share);
            return k * fade * std::tanh((s.inside * eta * fade + noise - y0) / b);
        };
        const double held = a.puff > 0 ? a.rise + 0.03 : a.rise;
        if (a.ramp > 0 && time < held)
        {
            double velocity = a.shape > 0 ? mix : std::sqrt(mix);
            if (a.puff > 0) velocity *= std::sqrt(1 + a.puff * (1 - smooth((time - a.rise) / 0.03)));
            const double at = velocity / top * kRamp - 1;
            q = at >= 0 ? take(ramp, at, 1.0) : take(ramp, 0.0, std::max(0.0, at + 1));
        }
        else q = take(grid, grid.size() > 1 ? (now - strength + reach) / (2 * reach) * kGrid : 0.0, mix);
        double jump = 0;
        if (a.eps > 0 || a.force > 0)
        {
            turbulence.setVelocity(u0);
            jump = (a.eps + a.force * share) * 0.5 * kAir.density * u0 * u0 * turbulence.step(random);
        }
        const double lead = dt / (2.0 * mass) + 1.0 / m.resistance;
        const double before = pipe ? pipe->previous() : 2.0 * past.next() / (1.0 - r0);
        const double d = (q + phi + 0.5 * dt * eOld) / mass + (q - qOld) * s.rate / m.resistance - lead * (before - jump), c = 1.0 + lead * pass;
        const double u = std::copysign(2.0 * std::abs(d) / (c + std::sqrt(c * c + 4.0 * lead * loss * std::abs(d))), d);
        const double p = before + pass * u, e = jump - p - loss * u * std::abs(u);
        phi += 0.5 * dt * (e + eOld);
        eOld = e;
        qOld = q;
        if (pipe) pipe->after(u);
        else past.push({0.5 * (p + bore.zc * u)});
        v.push(u / m.area);
        out.push_back(u);
    }
    if (a.gain > 0)
    {
        Drift level(a.seed + 1, a.corner);
        double from = level.scale * level.y1, to = from;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (i % perMs == 0) from = to, level.step(), to = level.scale * level.y1;
            out[i] *= std::pow(10.0, a.gain / 20 * (from + (to - from) * static_cast<double>(i % perMs) / static_cast<double>(perMs)));
        }
    }
    return out;
}

/// |pressure at 1 m| per flow in the mouth (every 20 Hz) as a minimum phase filter.
std::vector<double> radiated(const std::vector<double>& x, const std::vector<double>& radiation, int rate)
{
    const std::size_t n = std::size_t{1} << 14;
    std::vector<Complex> s(n / 2 + 1);
    std::vector<double> c(n);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double hz = std::max(1.0, static_cast<double>(k) * rate / static_cast<double>(n)), at = hz / kRadiationStep - 1;
        double g = 0;
        if (at <= 0) g = radiation.front() * hz / kRadiationStep;
        else
        {
            const auto lo = std::min(static_cast<std::size_t>(at), radiation.size() - 2);
            g = radiation[lo] + std::min(1.0, at - static_cast<double>(lo)) * (radiation[lo + 1] - radiation[lo]);
            if (hz > 16000) g *= std::pow(16000 / hz, 4);
        }
        s[k] = std::log(g + 1e-9);
    }
    fft().backward(s, c);
    for (std::size_t i = 1; i < n / 2; ++i) c[i] *= 2, c[n - i] = 0;
    fft().forward(c, s);
    for (Complex& v : s) v = std::exp(v);
    fft().backward(s, c);
    c.resize(n / 2);
    std::vector<double> y = convolve(fft(), x, c);
    y.resize(x.size());
    return y;
}

struct Voice
{
    std::string inst;  // as in the list of the recordings
    int key = 0;
    double hz = 0;
    Player player;
    BoreFilter bore;
    std::vector<double> radiation, low;
    int own = 1;
};

struct Job
{
    std::string name, inst, list;
    double strength = 0.5;
    Breath breath;
    std::size_t keys = 12;
    std::uint32_t seeds = 1;
    int rate = 96000;
};
Job jobOf(const std::string& text)
{
    std::vector<std::string> w;
    std::stringstream s(text);
    for (std::string q; std::getline(s, q, '|');) w.push_back(q);
    Job j;
    j.name = w.at(0), j.inst = w.at(1), j.list = w.at(2), j.strength = std::stod(w.at(3));
    if (w.size() > 4)
    {
        std::stringstream more(w[4]);
        for (std::string q; std::getline(more, q, ',');)
        {
            const std::string k = q.substr(0, q.find('='));
            const double x = std::stod(q.substr(q.find('=') + 1));
            const std::map<std::string, double*> at{{"eps", &j.breath.eps}, {"force", &j.breath.force}, {"far", &j.breath.far}, {"k", &j.breath.k}, {"q", &j.breath.q}, {"strength", &j.breath.strength}, {"cent", &j.breath.cent}, {"corner", &j.breath.corner},
                                                    {"rise", &j.breath.rise}, {"ramp", &j.breath.ramp}, {"shape", &j.breath.shape}, {"puff", &j.breath.puff}, {"seconds", &j.breath.seconds}, {"periods", &j.breath.periods}, {"gain", &j.breath.gain}};
            if (at.contains(k)) *at.at(k) = x;
            else if (k == "keys") j.keys = static_cast<std::size_t>(x);
            else if (k == "seeds") j.seeds = static_cast<std::uint32_t>(x);
            else if (k == "rate") j.rate = static_cast<int>(x);
            else std::fprintf(stderr, "unknown: %s\n", k.c_str()), std::exit(2);
        }
    }
    return j;
}

std::vector<double> numbers(const std::string& line)
{
    std::istringstream s(line);
    std::vector<double> v;
    for (double x; s >> x;) v.push_back(x);
    return v;
}

template <class T>
std::vector<T> spread(const std::vector<T>& all, std::size_t n)
{
    if (n == 0 || n >= all.size()) return all;
    std::vector<T> v;
    for (std::size_t i = 0; i < n; ++i) v.push_back(all[(2 * i + 1) * all.size() / (2 * n)]);
    return v;
}

/// The voices of a job. The air is global in the bench: flute, alto and shakuhachi 26.85 C, recorder and organ 20 C — one climate per run.
std::vector<Voice> voices(const Job& j)
{
    std::vector<Voice> v;
    std::ifstream in(j.list);
    if (j.inst == "flute" || j.inst == "alto")
    {
        kAir = airAt(26.85);
        std::vector<std::array<Tone, 2>> ways;
        std::size_t row = 0;
        for (std::string l; std::getline(in, l);)
        {
            std::istringstream s(l);
            Tone t;
            std::string name;
            if (!(s >> name >> t.key >> t.pressure >> t.widthMm >> t.length >> t.aim >> t.lipMm >> t.ratio)) continue;
            t.more(s);
            t.alto = name == "alto";
            if (row % 5 == 0) ways.push_back({t, t});
            if (row % 5 == 4) ways.back()[1] = t;
            ++row;
        }
        ways = spread(ways, j.keys);
        v.resize(ways.size());
        parallel(v.size(), [&](std::size_t i) {
            const auto [a, b] = ways[i];
            const Key k = prepare(a.alto, a.key, a.lipMm);
            const Way w{{std::log(a.pressure), std::log(b.pressure), std::log(a.widthMm), std::log(b.widthMm), std::log(a.length), a.aim, b.aim, a.lipMm}};
            v[i] = {a.alto ? "altoflute" : "flute", a.key, keyHz(a.key), [a, w](double s) { const Tone t = toneOf(w, a, s); return Hold{setting(t), t.pressure}; }, k.filter, k.radiation, k.known, k.own};
        });
    }
    else if (j.inst == "shakuhachi")
    {
        const std::vector<ShakuKey> keys = shakuKeys();
        std::vector<std::array<std::vector<double>, 2>> ways;
        std::size_t row = 0;
        for (std::string l; std::getline(in, l); ++row)
        {
            if (row % 5 == 0) ways.push_back({numbers(l), {}});
            if (row % 5 == 4) ways.back()[1] = numbers(l);
        }
        ways = spread(ways, j.keys);
        for (const auto& w : ways)
        {
            const ShakuKey& k = keys[static_cast<std::size_t>(w[0][0] - 62)];
            const Vector x{std::log(w[0][1]), std::log(w[1][1]), std::log(w[0][2]), std::log(w[1][2]), std::log(w[0][3]), w[0][4], w[1][4], w[0][5]};
            const int key = k.key;
            v.push_back({"shakuhachi", key, keyHz(key), [x, key](double s) { const Blow b = blowOf(x, s); return Hold{shakuSetting(key, b), b.pressure, b.widthMm * 1e-3}; }, k.k.filter, k.k.radiation, k.low, k.k.own});
        }
    }
    else if (j.inst == "organ")
    {
        kAir = airAt(20);
        gSet["h"] = 0.7, gSet["grow"] = 0.5, gSet["wind"] = 180, gSet["foot"] = 0.55;
        std::vector<int> keys;
        for (int k = 36; k <= 96; ++k) keys.push_back(k);
        keys = spread(keys, j.keys);
        v.resize(keys.size());
        parallel(v.size(), [&](std::size_t i) {
            const int key = keys[i];
            const double wind = 180 * std::exp2(0.55 * (key - 60) / 12.0);
            double stretch = 1;
            Pipe p = rankPipe(key);
            for (int round = 0; round < 3; ++round)
            {
                const Result r = blow(p, key, wind);
                if (!r.v.right || std::abs(r.v.cents) < 1) break;
                stretch *= std::exp2(r.v.cents / 1200);
                p = rankPipe(key, stretch);
            }
            const Setup s = p.setup;
            v[i] = {"organ8", key, p.hz, [s, wind](double x) { return Hold{s, wind * std::exp(x)}; }, p.key.filter, p.key.radiation, p.low, 1};
        });
    }
    else if (j.inst == "recorder")
    {
        struct Row { int key, reg; double pa, hz; Bore b; };
        std::vector<Row> rows;
        std::vector<Section> tube;
        Setup s = jetSetup();
        for (std::string l; std::getline(in, l);)
        {
            std::istringstream i(l);
            std::string k, name;
            i >> k;
            if (k == "air") { double c; i >> c; kAir = airAt(c); }
            else if (k == "mouth") { double d; i >> d >> s.w >> s.width >> s.h; massOf(s, d); }
            else if (k == "tube") { Section c; i >> c.lengthM >> c.radiusInM >> c.radiusOutM; tube.push_back(c); }
            else if (k == "note")
            {
                Row n;
                i >> name >> n.reg >> n.pa >> n.hz;
                n.key = static_cast<int>(std::lround(69 + 12 * std::log2(n.hz / 440)));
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
        rows = spread(rows, j.keys);
        v.resize(rows.size());
        parallel(v.size(), [&](std::size_t i) {
            const Row& r = rows[i];
            std::vector<double> radiation;
            for (double hz = kRadiationStep; hz <= 16000; hz += kRadiationStep)
            {
                const TubeResponse t = tubeResponse(r.b, hz, kAir);
                std::vector<OpeningFlow> flows = t.flows;
                OpeningFlow mouth;
                mouth.flow = -1.0 / t.impedance;
                flows.push_back(mouth);
                double e = 0;
                for (const OpeningFlow& a : flows)
                    for (const OpeningFlow& b : flows)
                    {
                        const double y = 2 * kPi * hz / kAir.speedOfSound * std::abs(a.placeM - b.placeM);
                        e += (a.flow * std::conj(b.flow)).real() * (y < 1e-6 ? 1.0 : std::sin(y) / y);
                    }
                radiation.push_back(0.5 * kAir.density * hz * std::sqrt(std::max(e, 0.0)) / std::abs(mouth.flow));
            }
            const double pa = r.pa;
            v[i] = {"recorder", r.key, r.hz, [s, pa](double x) { return Hold{s, pa * std::exp(x)}; }, boreFilter(r.b, s, s.divide && r.reg == 2), radiation, {}, r.reg};
        });
    }
    else std::fprintf(stderr, "unknown instrument %s\n", j.inst.c_str()), std::exit(2);
    return v;
}

double pitchOf(const std::vector<double>& x, int rate, double near) { return listen(x, x.size(), rate, 0.6 * near, 0.3).hz; }

/// Share of the mass that is one cent: a tone with 4 % less mass against one without.
double massPerCent(const Voice& v, double strength)
{
    Breath b;
    b.seconds = 0.8;
    const auto x = breathe(v.player, v.bore, strength, b, 0);
    const Player less = [&](double s) { Hold h = v.player(s); h.setup.mouthM *= 0.96; return h; };
    const auto y = breathe(less, v.bore, strength, b, 0);
    const double c = cents(pitchOf(y, v.player(strength).setup.rate, v.hz), pitchOf(x, v.player(strength).setup.rate, v.hz));
    return c > 0.5 && c < 100 ? 0.04 / c : 0.0;
}

void writeWav(const std::string& file, const std::vector<double>& x, int rate)
{
    // 0.4 s of a floor 90 dB below the tone before and behind it, as a recording has one
    double top = 0;
    for (const double v : x) top = std::max(top, std::abs(v));
    const std::size_t lead = static_cast<std::size_t>(0.4 * rate);
    std::vector<float> y(x.size() + 2 * lead);
    RandomSequence r(7);
    for (float& v : y) v = static_cast<float>(1.5e-5 * r.normal());
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const std::size_t left = x.size() - i, fade = static_cast<std::size_t>(0.05 * rate);
        y[lead + i] += static_cast<float>(0.5 * x[i] / top * (left < fade ? static_cast<double>(left) / static_cast<double>(fade) : 1.0));
    }
    std::ofstream o(file, std::ios::binary);
    const auto u32 = [&](std::uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); };
    const auto u16 = [&](std::uint16_t v) { o.write(reinterpret_cast<const char*>(&v), 2); };
    const auto bytes = static_cast<std::uint32_t>(y.size() * 4), hz = static_cast<std::uint32_t>(rate);
    o.write("RIFF", 4); u32(36 + bytes); o.write("WAVEfmt ", 8); u32(16); u16(3); u16(1); u32(hz); u32(hz * 4); u16(4); u16(32);
    o.write("data", 4); u32(bytes);
    o.write(reinterpret_cast<const char*>(y.data()), bytes);
}

const char* dynamicOf(const Job& j) { return j.inst == "organ" || j.inst == "recorder" ? "x" : j.strength < 0.25 ? "pp" : j.strength > 0.75 ? "ff" : "mf"; }

struct Cast
{
    Job job;
    std::shared_ptr<std::vector<Voice>> voices;
    std::shared_ptr<std::vector<double>> perCent;
};
std::vector<Cast> castOf(int n, char** a)
{
    std::map<std::string, std::shared_ptr<std::vector<Voice>>> known;
    std::map<std::string, std::shared_ptr<std::vector<double>>> slopes;
    std::vector<Cast> c;
    const auto cool = [](const Job& j) { return j.inst == "recorder" || j.inst == "organ"; };
    for (int i = 0; i < n; ++i)
    {
        const Job j = jobOf(a[i]);
        if (cool(j) != cool(jobOf(a[0]))) std::fprintf(stderr, "recorder and organ (20 C) need a run of their own\n"), std::exit(2);
        gSet["rate"] = j.rate;
        const std::string id = j.inst + j.list + std::to_string(j.keys), at = id + std::to_string(j.strength);
        if (!known.contains(id)) known[id] = std::make_shared<std::vector<Voice>>(voices(j));
        if (!slopes.contains(at))
        {
            slopes[at] = std::make_shared<std::vector<double>>(known[id]->size());
            if (j.breath.cent > 0) parallel(known[id]->size(), [&](std::size_t k) { (*slopes[at])[k] = massPerCent((*known[id])[k], j.strength); });
        }
        c.push_back({j, known[id], slopes[at]});
    }
    return c;
}

struct Play { const Cast* cast; std::size_t voice; std::uint32_t seed; };
std::vector<Play> playsOf(const std::vector<Cast>& c)
{
    std::vector<Play> p;
    for (const Cast& x : c)
        for (std::size_t k = 0; k < x.voices->size(); ++k)
            for (std::uint32_t s = 0; s < x.job.seeds; ++s) p.push_back({&x, k, 1 + 7919 * s + 104729 * static_cast<std::uint32_t>((*x.voices)[k].key)});
    return p;
}
std::vector<double> playOne(const Play& p)
{
    const Voice& v = (*p.cast->voices)[p.voice];
    Breath b = p.cast->job.breath;
    b.seed = p.seed;
    if (b.periods > 0) b.rise = std::min(b.rise, b.periods / v.hz);
    return breathe(v.player, v.bore, p.cast->job.strength, b, (*p.cast->perCent)[p.voice]);
}

void render(const std::string& folder, const std::vector<Cast>& c)
{
    const std::vector<Play> plays = playsOf(c);
    std::vector<std::string> lines(plays.size());
    parallel(plays.size(), [&](std::size_t i) {
        const Voice& v = (*plays[i].cast->voices)[plays[i].voice];
        const int rate = v.player(0.5).setup.rate;
        const std::string file = folder + "/" + std::to_string(i) + ".wav";
        writeWav(file, radiated(playOne(plays[i]), v.radiation, rate), rate);
        lines[i] = plays[i].cast->job.name + "\t" + v.inst + "\tarco\t" + dynamicOf(plays[i].cast->job) + "\tn\t" + file + "\t" + std::to_string(v.key) + "\t" + std::to_string(v.key) + "\n";
    });
    std::ofstream o(folder + "/list.tsv", std::ios::binary);
    for (const std::string& l : lines) o << l;
}

/// Every tone: right register, loudness apart; time until 3 dB below the level.
void registers(const std::vector<Cast>& c)
{
    const std::vector<Play> plays = playsOf(c);
    struct R { bool right; double attack; std::string text; };
    std::vector<R> r(plays.size());
    parallel(plays.size(), [&](std::size_t i) {
        const Voice& v = (*plays[i].cast->voices)[plays[i].voice];
        const int rate = v.player(0.5).setup.rate;
        const std::vector<double> x = playOne(plays[i]);
        const Sound q = listen(x, x.size(), rate, 0.55 * v.hz, v.hz < 200 ? 0.3 : 0.16);
        const double cent = cents(q.hz, v.hz);
        // the register is right when the tone lies at the key; `aside` must leave room for the noise
        r[i].right = q.level > 0 && std::abs(cent) < 90 && q.aside < -15;
        const std::size_t hop = static_cast<std::size_t>(rate) / 400, window = 4 * hop;
        std::vector<double> level;
        for (std::size_t k = 0; k + window <= x.size(); k += hop)
        {
            double e = 0;
            for (std::size_t n = k; n < k + window; ++n) e += x[n] * x[n];
            level.push_back(e);
        }
        double last = 0;
        for (std::size_t k = level.size() - 40; k < level.size(); ++k) last += level[k] / 40;
        std::size_t end = 0;
        while (end < level.size() && level[end] < 0.5 * last) ++end;
        std::size_t start = end;
        while (start > 0 && level[start] > 1e-3 * last) --start;
        r[i].attack = static_cast<double>(end - start) * 2.5;
        if (!r[i].right) r[i].text = " " + std::to_string(v.key) + "(" + std::to_string(static_cast<int>(std::lround(std::clamp(cent, -9999.0, 9999.0)))) + "c)";
    });
    std::size_t i = 0;
    for (const Cast& x : c)
    {
        const std::size_t n = x.voices->size() * x.job.seeds;
        int right = 0, fast = 0;
        std::vector<double> t;
        std::string text;
        for (std::size_t k = 0; k < n; ++k, ++i) right += r[i].right, fast += r[i].right && r[i].attack <= 150, t.push_back(r[i].attack), text += r[i].text;
        std::sort(t.begin(), t.end());
        std::printf("%-14s %-10s %.1f  right %d of %zu, within 150 ms %.0f %%, median %.0f ms, 90 %% below %.0f ms; wrong:%s\n", x.job.name.c_str(), x.job.inst.c_str(), x.job.strength, right, n, 100.0 * fast / n, t[t.size() / 2],
                    t[t.size() * 9 / 10], text.substr(0, 160).c_str());
    }
}
}  // namespace

#ifndef BREATH_MAIN
#define BREATH_MAIN main
#endif
int BREATH_MAIN(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "same" && argc > 3)
    {
        Job j = jobOf(std::string("same|") + argv[2] + "|x|0.5|keys=12");
        j.list = argv[3];
        double worst = 0;
        for (const Voice& v : voices(j))
        {
            Breath b;
            b.ramp = 0, b.seconds = 0.5;
            const Hold h = v.player(0.5);
            const std::vector<double> x = play(h.setup, v.bore, {h.pressure}, 0.5), y = breathe(v.player, v.bore, 0.5, b, 0);
            double top = 0, d = 0;
            for (std::size_t i = 0; i < x.size(); ++i) top = std::max(top, std::abs(x[i])), d = std::max(d, std::abs(x[i] - y[i]));
            std::printf("%d: %.2g\n", v.key, d / top);
            worst = std::max(worst, d / top);
        }
        std::printf("largest difference against the tone %.2g\n", worst);
        return 0;
    }
    if (what == "render" && argc > 3) { render(argv[2], castOf(argc - 3, argv + 3)); return 0; }
    if (what == "register" && argc > 2) { registers(castOf(argc - 2, argv + 2)); return 0; }
    return 2;
}
