// S327 (38-3): the air jet on a real bore in the time domain — the Hungarian folk flute of Rucz & Kegl-Tourneix 2026 with its 17 fingerings.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S327_strahl_volksfloete.cpp <out.exe>
//   <out.exe> bore                      resonances of the bore in the time step against the finite elements of the authors
//   <out.exe> gain                      linear gain of the loop per resonance (A4)
//   <out.exe> map [key=value ...]       every fingering at 20 pressures, each from silence
//   <out.exe> ramp [key=value ...]      A4 to A5: pressure up and down in steps, without silence between them
//   <out.exe> played <file> [key=value ...]   another flute from a table: every note at the pressure it was played with (see `played`)
//   <out.exe> time                      time for one second of sound
// keys: jet=template|velocity|displacement  spread=<widening of b per length of the jet, S328>  path=<0|1>  wide=<b relative to 2h/5>  drive=<factor on the source>  y0=<mm>  rate=<Hz>  taps=<at 48 kHz>
//       cp=<velocity of the wave relative to the jet, 0 = Fletcher & Thwaites>  speed=<factor on theirs>  growth=<factor on the growth rate, at most 1>  h=<mm>  note=<name>  divide=<0|1>  holeloss=<K_h>
//
// Jet (all as one linear filter from the velocity v in the mouth to the displacement eta at the labium, followed by the tanh of the Bickley profile):
//   template      h/U * exp(350 W) * exp(-i w tau), tau = W/(0.4 U), first order low pass at 0.1 U/W (harvest, class 9)
//   velocity      the same without the low pass, alpha = 0.4/h (Terrien et al. 2014)
//   displacement  (1 - exp(G - i w W/u))/(i w): the air in the mouth carries the jet along, the wave starts at the slit against it (Fletcher &
//                 Thwaites 1979 eqs. 14 to 16 and 37, Price et al. 2015 eqs. 7, 8); growth and velocity of the wave follow the frequency
// Source: K * dtanh/dt, K = rho*delta_d*b*V/W, delta_d = 4/pi*sqrt(2hW); loss at the labium rho/2 (v/0.6)^2 (Verge; Terrien et al. 2014 eq. 10)
// Mouth: mass of 21 mm of bore (finite elements of the authors) parallel to the resistance that makes it radiate like a small source.
// Bore: reflection as an FIR. Solved in one sample: a square root, no iteration.
#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/common/DotProduct.hpp"
#include "InstrumentModels/common/StreamFir.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/TubeLoop.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;
using lumi::core_models::Complex;

namespace
{
constexpr double kPi = std::numbers::pi;

struct Note
{
    const char* name;
    int key;
    const char* grip;
    double element, played;  // cents: finite elements against 440 Hz, played against 443.9 Hz
    int reg;                 // register as the authors count it
};
constexpr Note kNotes[] = {{"A4", 69, "XXXXXX", -20.7, -25, 1},   {"B4", 71, "XXXXXO", -1.8, 8.5, 1},   {"C#5", 73, "XXXXOO", 0, 4.5, 1},
                           {"D5", 74, "XXXOOO", -2, 7.5, 1},      {"E5", 76, "XXOOOO", 8.8, 23.5, 1},   {"F#5", 78, "XOOOOO", -9, 18.7, 1},
                           {"G#5", 80, "OOOOOO", -1.3, 30.7, 1},  {"A5", 81, "OXXXXX", -2, 5, 2},       {"B5", 83, "XXXXXO", -2.3, -1.8, 2},
                           {"C#6", 85, "XXXXOO", -0.3, -2.3, 2},  {"D6", 86, "XXXOOO", -2.3, -1.4, 2},  {"E6", 88, "XXOOOO", 3.2, 1.5, 2},
                           {"F#6", 90, "XOOOOO", -14.2, -14.5, 2}, {"G#6", 92, "OOOOOO", -15.3, -10.2, 2}, {"A6", 93, "OXXOOO", 8, 5.2, 3},
                           {"B6", 95, "XXOOOO", -29.7, -6.8, 3},  {"C#7", 97, "XOOOOO", -36.3, -44.7, 3}};

enum class Jet { Template, Velocity, Displacement };

struct Setup
{
    Jet jet = Jet::Displacement;
    double wide = 1.0, drive = 1.0, cp = 0.0, speed = 1.0, limit = 1e9, y0 = 0.1e-3, noise = 1e-4, holeLoss = woodwind::kJetLoss;
    bool divide = true;  // `played`: notes of the second register with the tube divided at the thumb hole
    int rate = 96000;
    std::size_t taps = 2048;
    double h = 1.8e-3, w = 6.4e-3, width = 6.4e-3, mouthM = 21e-3;
    std::string note;
    double spread = 0.0;  // S328: > 0: the half width grows along the jet, b(x) = 2h/5 + spread * x, instead of `wide`
    double vena = 0.36;   // square of the contraction 0.6 in the loss at the labium (S328: made movable)
    double rise = 0.01;   // S328: [s] in which the pressure comes up
    bool path = false;    // S328: growth summed along the widening jet instead of taken at the labium
    double local = 0.0;   // S330: > 0 (with `spread`): the wave runs at this share of the velocity the jet still has there, growth after the width there
                          // (turbulent jet, Thwaites & Fletcher 1982: 0.5, spread 0.11); 0: one velocity `cp` all the way
    double inside = 1.0;  // S329: factor on the displacement of the jet before it saturates (`drive` stands on the saturated source)
    // S329, all off by default:
    double shape = 0.0;    // 0: tanh (Bickley); p > 0: y / (1 + |y|^p)^(1/p), soft for small p, a hard stop for large p
    double lowpass = 0.0;  // [Hz] first order low pass on the jet, 0 = none
    int strips = 1;        // > 1: the jet in strips across its width, each with its own way to a curved edge
    double lipWide = 0.0, edgeR = 6e-3, edgeA = 0.0;  // width of the lip opening; the edge as part of an ellipse: half axis along the width, depth
};

Air kAir = airAt(27.0);

Bore boreOf(const char* grip)
{
    constexpr double kX[] = {168.75, 198.80, 224.00, 257.80, 276.70, 309.10}, kD[] = {6.80, 7.90, 7.90, 6.85, 8.85, 6.85};
    Bore b;
    b.end = Termination::Unflanged;
    b.sections = {{0.3682, 7.35e-3, 6.325e-3}};
    for (int i = 0; i < 6; ++i)
    {
        ToneHole t;
        t.positionM = kX[i] * 1e-3;
        t.radiusM = 0.5e-3 * kD[i];
        const double wall = 3.25e-3 - kX[i] / 368.2 * 0.85e-3;
        t.open = grip[i] == 'O';
        t.chimneyM = t.open ? wall : 1.5e-3;
        t.outerRadiusM = 7.35e-3 - kX[i] / 368.2 * 1.025e-3 + wall;
        b.holes.push_back(t);
    }
    return b;
}

double hzOf(const Note& n) { return 440.0 * std::exp2((n.key - 69) / 12.0); }

struct Mouth
{
    double area, mass, resistance;
};
Mouth mouthOf(const Setup& s)
{
    const double perDensity = s.mouthM / (kPi * 7.35e-3 * 7.35e-3);
    return {s.w * s.width, kAir.density * perDensity, perDensity * perDensity * kAir.density * 4.0 * kPi * kAir.speedOfSound};
}

/// Linear impedance that the source sees.
Complex total(const Bore& b, const Mouth& m, double hz)
{
    const Complex x(0.0, 2.0 * kPi * hz * m.mass);
    return tubeResponse(b, hz, kAir).impedance + x * m.resistance / (x + m.resistance);
}

struct JetValues
{
    double b, v, k;  // half width and velocity at the labium, strength of the source
};
JetValues jetValues(const Setup& s, double pressure)
{
    const double u = std::sqrt(2.0 * pressure / kAir.density), b0 = 0.4 * s.h;
    JetValues j;
    const double wide = s.spread > 0 ? 1.0 + s.spread * s.w / b0 : s.wide;
    j.b = b0 * wide;
    j.v = u / std::sqrt(wide);  // the momentum stays
    j.k = s.drive * kAir.density * 4.0 / kPi * std::sqrt(2.0 * s.h * s.w) * j.b * j.v / s.w;
    return j;
}

Complex jetFilterPlain(const Setup& s, double pressure, double hz);
/// eta per velocity in the mouth.
Complex jetFilter(const Setup& s, double pressure, double hz)
{
    const Complex j = jetFilterPlain(s, pressure, hz);
    return s.lowpass > 0 ? j / Complex(1.0, hz / s.lowpass) : j;
}
Complex jetFilterPlain(const Setup& s, double pressure, double hz)
{
    const double u = std::sqrt(2.0 * pressure / kAir.density), w = 2.0 * kPi * hz;
    if (s.jet != Jet::Displacement)
    {
        const double alpha = s.jet == Jet::Template ? 350.0 : 0.4 / s.h, tau = s.w / (0.4 * u);
        Complex g = std::polar(s.h / u * std::exp(alpha * s.w), -w * tau);
        if (s.jet == Jet::Template) g /= Complex(1.0, hz / (0.1 * u / s.w));
        return g;
    }
    const JetValues j = jetValues(s, pressure);
    if (s.local > 0 && s.spread > 0)
    {
        constexpr int kSteps = 48;
        const double b0 = 0.4 * s.h;
        double sum = 0.0, phase = 0.0;
        for (int i = 0; i < kSteps; ++i)
        {
            const double x = s.w * (i + 0.5) / kSteps, b = b0 + s.spread * x, c = s.local * u * std::sqrt(b0 / b), k = w * b / c;
            sum += (0.74 * (1.0 - std::exp(-3.0 * k)) - 0.37 * k) / b * s.w / kSteps;
            phase += w / c * s.w / kSteps;
        }
        return (1.0 - std::polar(std::exp(sum), -phase)) / Complex(0.0, w);
    }
    const double momentum = 4.0 / 3.0 * j.v * j.v * j.b;
    const double c = s.cp > 0 ? s.cp * u : s.speed * std::min(0.65 * std::cbrt(momentum * w), 0.95 * std::sqrt(j.b * j.v * w)), kb = w * j.b / c;
    const double mu = std::min(1.0, s.limit) * (0.74 * (1.0 - std::exp(-3.0 * kb)) - 0.37 * kb) / j.b;
    if (s.path && s.spread > 0)
    {
        constexpr int kSteps = 24;
        double sum = 0.0;
        for (int i = 0; i < kSteps; ++i)
        {
            const double b = 0.4 * s.h + s.spread * s.w * (i + 0.5) / kSteps, k = w * b / c;
            sum += (0.74 * (1.0 - std::exp(-3.0 * k)) - 0.37 * k) / b * s.w / kSteps;
        }
        return (1.0 - std::polar(std::exp(sum), -w * s.w / c)) / Complex(0.0, w);
    }
    return (1.0 - std::polar(std::exp(mu * s.w), -w * s.w / c)) / Complex(0.0, w);
}

/// The impulse response of the jet, per sample.
std::vector<double> jetFir(const Setup& s, double pressure, std::size_t length)
{
    const std::size_t n = std::size_t{1} << 15;
    std::vector<Complex> x(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double r = static_cast<double>(k) / static_cast<double>(n / 2);
        x[k] = jetFilter(s, pressure, std::max(0.5, static_cast<double>(k) * s.rate / static_cast<double>(n))) * (r > 0.8 ? 0.5 + 0.5 * std::cos(kPi * (r - 0.8) / 0.2) : 1.0);
    }
    x.front() = x.front().real();
    x.back() = x.back().real();
    return fixedFir(x, n, length);
}

struct BoreFilter
{
    double zc;
    std::vector<double> reflection;
    StreamFilter stream;
    std::shared_ptr<const woodwind::PipeFilter> divided;  // the tube of class 8, divided at the first open hole, with the loss of its jet
};
BoreFilter boreFilter(const Bore& b, const Setup& s, bool divide = false)
{
    if (divide)
    {
        woodwind::Woodwind w;
        w.bore = b;
        woodwind::Fingering g;
        g.resonance = 2;
        for (std::size_t i = 0; i < b.holes.size(); ++i)
            if (b.holes[i].open) g.open.push_back(static_cast<int>(i));
        BoreFilter f{0.0, {0.0}, {}, std::make_shared<const woodwind::PipeFilter>(woodwind::pipeFilter(w, g, kAir, s.rate))};
        f.stream = StreamFilter({&f.reflection});
        return f;
    }
    const std::size_t times = static_cast<std::size_t>(std::max(1, s.rate / 48000)), n = (std::size_t{1} << 13) * times;
    BoreFilter f;
    f.zc = waveImpedance(b, kAir);
    std::vector<Complex> r(n / 2 + 1);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const Complex z = tubeResponse(b, std::max(0.5, static_cast<double>(k) * s.rate / static_cast<double>(n)), kAir).impedance;
        const double x = static_cast<double>(k) / static_cast<double>(n / 2);
        r[k] = (z - f.zc) / (z + f.zc) * (x > 0.9 ? 0.5 + 0.5 * std::cos(kPi * (x - 0.9) / 0.1) : 1.0);
    }
    r.front() = r.front().real();
    r.back() = r.back().real();
    f.reflection = fixedFir(r, n, s.taps * times);
    f.stream = StreamFilter({&f.reflection});
    return f;
}

/// Mouth, bore and jet; `seconds` per pressure of the schedule, one after the other. Returns the flow in the mouth.
std::vector<double> play(const Setup& s, const BoreFilter& bore, const std::vector<double>& pressures, double seconds)
{
    const Mouth m = mouthOf(s);
    const double dt = 1.0 / s.rate;
    const std::size_t length = static_cast<std::size_t>(0.0107 * s.rate) / 16 * 16, per = static_cast<std::size_t>(seconds * s.rate);
    StreamFir past(bore.stream);
    std::optional<woodwind::Pipe> pipe;
    if (bore.divided) pipe.emplace(bore.divided, s.holeLoss);
    History v(length);
    const double r0 = bore.reflection.front(), pass = pipe ? pipe->passThrough() : bore.zc * (1.0 + r0) / (1.0 - r0);
    const double lead = dt / (2.0 * m.mass) + 1.0 / m.resistance, loss = 0.5 * kAir.density / (s.vena * m.area * m.area);
    std::vector<double> out;
    out.reserve(per * pressures.size());
    double phi = 0.0, eOld = 0.0, qOld = 0.0;
    struct Strip { std::vector<double> fir; double b, k; };
    std::vector<Strip> now, before;
    std::uint64_t z = 0x9E3779B97F4A7C15ull;
    const auto stripsOf = [&](double pressure) {
        const JetValues c = jetValues(s, pressure);
        std::vector<Strip> o;
        if (s.strips <= 1 || s.edgeA <= 0)
        {
            o.push_back({jetFir(s, pressure, length), c.b, c.k});
            return o;
        }
        const double half = std::min(0.5 * s.lipWide, 0.98 * s.edgeR);
        for (int n = 0; n < s.strips; ++n)
        {
            const double x = ((n + 0.5) / s.strips * 2 - 1) * half;
            Setup t = s;
            t.w = std::max(0.3 * s.w, s.w - s.edgeA * (1 - std::sqrt(1 - x * x / (s.edgeR * s.edgeR))));
            const JetValues j = jetValues(t, pressure);
            o.push_back({jetFir(t, pressure, length), j.b, c.k * j.b * j.v / (c.b * c.v) / s.strips});
        }
        return o;
    };
    const auto bend = [&](double y) { return s.shape > 0 ? y / std::pow(1 + std::pow(std::abs(y), s.shape), 1 / s.shape) : std::tanh(y); };
    for (const double pressure : pressures)
    {
        before = std::move(now);
        now = stripsOf(pressure);
        for (std::size_t i = 0; i < per; ++i)
        {
            const double t = std::min(1.0, static_cast<double>(i) * dt / s.rise), mix = t * t * (3 - 2 * t);
            double q = 0, noise = 0;
            for (std::size_t n = 0; n < now.size(); ++n)
            {
                double eta = dotProduct(now[n].fir.data(), v.data(), length), b = now[n].b, k = now[n].k;
                if (mix < 1.0)
                {
                    const double old = before.empty() ? 0.0 : dotProduct(before[n].fir.data(), v.data(), length);
                    eta = old + mix * (eta - old);
                    b = before.empty() ? b : before[n].b + mix * (b - before[n].b);
                    k = (before.empty() ? 0.0 : before[n].k) + mix * (k - (before.empty() ? 0.0 : before[n].k));
                }
                if (n == 0)
                {
                    z ^= z >> 12; z ^= z << 25; z ^= z >> 27;
                    noise = s.noise * b * (static_cast<double>((z * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0 - 0.5);
                }
                q += k * bend((s.inside * eta + noise - s.y0) / b);
            }
            // u = (q + phi)/mass + (e + dq/dt)/resistance, phi = integral of e, e = -(pressure at the bore) - loss
            const double before = pipe ? pipe->previous() : 2.0 * past.next() / (1.0 - r0);
            const double a = (q + phi + 0.5 * dt * eOld) / m.mass + (q - qOld) * s.rate / m.resistance - lead * before, c = 1.0 + lead * pass;
            const double u = std::copysign(2.0 * std::abs(a) / (c + std::sqrt(c * c + 4.0 * lead * loss * std::abs(a))), a);
            const double p = before + pass * u, e = -p - loss * u * std::abs(u);
            phi += 0.5 * dt * (e + eOld);
            eOld = e;
            qOld = q;
            if (pipe) pipe->after(u);
            else past.push({0.5 * (p + bore.zc * u)});
            v.push(u / m.area);
            out.push_back(u);
        }
    }
    return out;
}

struct Sound
{
    double hz = 0.0, level = -200.0;  // dB of the flow re 1 cm3/s
    double h[6] = {};                 // partials in dB re the strongest
    double aside = 0.0;               // share of the energy beside the partials in dB
};
Sound listen(const std::vector<double>& x, std::size_t end, int rate, double from = 150.0, double window = 0.16)
{
    std::size_t n = 1;
    while (n < static_cast<std::size_t>(window * rate)) n *= 2;
    n = std::min(n, std::size_t{1} << 16);
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i) w[i] = x[end - n + i] * (0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<Complex> f(n / 2 + 1);
    fft().forward(w, f);
    std::vector<double> a(f.size());
    for (std::size_t k = 0; k < a.size(); ++k) a[k] = std::abs(f[k]) * 4.0 / static_cast<double>(n);
    const double bin = static_cast<double>(rate) / static_cast<double>(n);
    const auto lo = static_cast<std::size_t>(from / bin), hi = static_cast<std::size_t>(12000 / bin);
    const auto top = static_cast<std::size_t>(std::max_element(a.begin() + static_cast<std::ptrdiff_t>(lo), a.begin() + static_cast<std::ptrdiff_t>(hi)) - a.begin());
    Sound s;
    s.level = 20 * std::log10(a[top] * 1e6 + 1e-12);
    const auto fineAt = [&](std::size_t k) {
        const double l = std::log(a[k - 1] + 1e-30), c = std::log(a[k] + 1e-30), r = std::log(a[k + 1] + 1e-30);
        return (static_cast<double>(k) + 0.5 * (l - r) / (l - 2 * c + r)) * bin;
    };
    const double strongest = fineAt(top);
    const auto near = [&](double hz) {
        const auto k = static_cast<std::size_t>(hz / bin + 0.5);
        double best = 0;
        for (std::size_t i = k > 2 ? k - 2 : 1; i <= k + 2 && i < a.size(); ++i) best = std::max(best, a[i]);
        return best;
    };
    int divisor = 1;
    for (int d = 2; d <= 4; ++d)
        if (strongest / d > 1.2 * from && near(strongest / d) > a[top] * 0.01 && near(strongest * (d + 1) / d) > a[top] * 0.003) divisor = d;
    s.hz = strongest / divisor;
    double all = 0, in = 0;
    for (std::size_t k = lo; k < hi; ++k)
    {
        all += a[k] * a[k];
        const double d = static_cast<double>(k) * bin / s.hz;
        if (std::abs(d - std::round(d)) * s.hz < 4 * bin) in += a[k] * a[k];
    }
    s.aside = 10 * std::log10((all - in) / all + 1e-12);
    for (int i = 0; i < 6; ++i) s.h[i] = 20 * std::log10(near(s.hz * (i + 1)) / a[top] + 1e-10);
    return s;
}

template <class F>
void parallel(std::size_t n, F f)
{
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < std::min(10u, std::thread::hardware_concurrency()); ++t)
        pool.emplace_back([&] { for (std::size_t i; (i = next++) < n;) f(i); });
    for (std::thread& t : pool) t.join();
}

/// Minima of the impedance.
std::vector<double> minima(const Bore& b, const Mouth& m, double to)
{
    std::vector<double> o;
    double a = 1e99, c = 1e99;
    for (double f = 200; f < to; f += 2)
    {
        const double e = std::abs(total(b, m, f));
        if (a < 1e98 && c < a && c <= e) { const double l = a - c, r = e - c; o.push_back(f - 2 + (l - r) / (l + r)); }
        a = c;
        c = e;
    }
    return o;
}

double cents(double a, double b) { return 1200 * std::log2(a / b); }

void mapAll(const Setup& s)
{
    constexpr int kSteps = 20;
    const std::size_t count = std::size(kNotes);
    std::vector<BoreFilter> bores(count);
    std::vector<std::vector<double>> low(count);
    parallel(count, [&](std::size_t i) {
        const Bore b = boreOf(kNotes[i].grip);
        bores[i] = boreFilter(b, s);
        low[i] = minima(b, mouthOf(s), 7000);
    });
    std::vector<Sound> r(count * kSteps);
    const auto at = [](int k) { return 50.0 * std::exp2(k * 7.0 / (kSteps - 1)); };
    parallel(r.size(), [&](std::size_t i) {
        const std::vector<double> x = play(s, bores[i / kSteps], {at(static_cast<int>(i % kSteps))}, 0.5);
        r[i] = listen(x, x.size(), s.rate);
    });
    std::printf("cents against the resonance of the note; rN = on resonance N instead; --- = silent; * = energy beside the partials over -20 dB\nPa         ");
    for (int k = 0; k < kSteps; ++k) std::printf("%5.0f", at(k));
    std::printf("   window, theta, pitch in the middle (played - finite elements)\n");
    int good = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const double goal = hzOf(kNotes[i]) * std::exp2(kNotes[i].element / 1200);
        std::size_t own = 0;
        for (std::size_t m = 0; m < low[i].size(); ++m)
            if (std::abs(cents(low[i][m], goal)) < std::abs(cents(low[i][own], goal))) own = m;
        std::printf("%-4s R%d r%zu ", kNotes[i].name, kNotes[i].reg, own + 1);
        int from = -1, to = -1, run = 0, best = 0;
        for (int k = 0; k < kSteps; ++k)
        {
            const Sound& q = r[i * kSteps + static_cast<std::size_t>(k)];
            const double c = cents(q.hz, low[i][own]);
            bool ok = false;
            if (q.level < 0) std::printf("  ---");
            else if (std::abs(c) < 90)
            {
                ok = q.aside < -20;
                std::printf("%+4.0f%c", c, ok ? ' ' : '*');
            }
            else
            {
                std::size_t m = 0;
                for (std::size_t g = 0; g < low[i].size(); ++g)
                    if (std::abs(cents(low[i][g], q.hz)) < std::abs(cents(low[i][m], q.hz))) m = g;
                std::printf(" r%-2zu%c", m + 1, q.aside < -20 ? ' ' : '*');
            }
            run = ok ? run + 1 : 0;
            if (run > best) { best = run; to = k; from = k - run + 1; }
        }
        if (best > 0)
        {
            const double a = at(from), b = at(to), mid = std::sqrt(a * b);
            const Sound& q = r[i * kSteps + static_cast<std::size_t>((from + to) / 2)];
            const auto theta = [&](double p) { return std::sqrt(2 * p / kAir.density) / (goal * s.w); };
            std::printf("  %4.0f-%4.0f th %4.1f-%4.1f  %+4.0f (%+3.0f)  H %3.0f %3.0f %3.0f %3.0f %3.0f", a, b, theta(a), theta(b), cents(q.hz, low[i][own]), kNotes[i].played - kNotes[i].element, q.h[0], q.h[1], q.h[2], q.h[3], q.h[4]);
            (void)mid;
            ++good;
        }
        std::printf("\n");
    }
    std::printf("fingerings with a window: %d of %zu\n", good, count);
}

void ramp(const Setup& s)
{
    const Note* n = &kNotes[0];
    for (const Note& k : kNotes)
        if (s.note == k.name) n = &k;
    const Bore b = boreOf(n->grip);
    const BoreFilter f = boreFilter(b, s);
    const std::vector<double> low = minima(b, mouthOf(s), 7000);
    std::vector<double> p;
    for (int i = 0; i <= 42; ++i) p.push_back(60 * std::exp2(i / 6.0));
    for (int i = 41; i >= 0; --i) p.push_back(60 * std::exp2(i / 6.0));
    const double seconds = 0.35;
    const std::vector<double> x = play(s, f, p, seconds);
    std::printf("%s, resonances", n->name);
    for (const double v : low) std::printf(" %.0f", v);
    std::printf(" Hz\nPa  theta of resonance 1: Hz, level, partials\n");
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        const Sound q = listen(x, static_cast<std::size_t>(seconds * s.rate) * (i + 1), s.rate);
        std::printf("%c %5.0f  %5.1f  %7.1f  %5.1f dB  H %4.0f %4.0f %4.0f %4.0f %4.0f  beside %4.0f\n", i <= 42 ? '+' : '-', p[i], std::sqrt(2 * p[i] / kAir.density) / (low[0] * s.w), q.hz, q.level, q.h[0], q.h[1], q.h[2], q.h[3], q.h[4], q.aside);
    }
}

/// The flute comes as a text: lines `air <C>`, `mouth <mass per density 1/m> <W> <width> <h>`, `tube <length> <radius> <radius>`,
/// `note <name> <register> <Pa> <Hz>` followed by its `hole <x> <radius> <chimney> <outer radius> <open>`, all in SI units.
void played(Setup s, const std::string& file)
{
    struct Row { std::string name; int reg; double pa, hz; Bore b; };
    std::vector<Row> rows;
    std::vector<Section> tube;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream l(line);
        std::string k;
        l >> k;
        if (k == "air") { double c; l >> c; kAir = airAt(c); }
        else if (k == "mouth")
        {
            double m;
            l >> m >> s.w >> s.width >> s.h;
            s.mouthM = m * kPi * 7.35e-3 * 7.35e-3;
        }
        else if (k == "tube") { Section c; l >> c.lengthM >> c.radiusInM >> c.radiusOutM; tube.push_back(c); }
        else if (k == "note")
        {
            Row n;
            l >> n.name >> n.reg >> n.pa >> n.hz;
            n.b.end = Termination::Unflanged;
            n.b.sections = tube;
            rows.push_back(n);
        }
        else if (k == "hole")
        {
            ToneHole h;
            int open;
            l >> h.positionM >> h.radiusM >> h.chimneyM >> h.outerRadiusM >> open;
            h.open = open != 0;
            rows.back().b.holes.push_back(h);
        }
    }
    constexpr double kFactor[] = {0.5, 0.7, 1.0, 1.4, 2.0};
    constexpr std::size_t kN = std::size(kFactor);
    std::vector<Sound> out(rows.size() * kN);
    std::vector<BoreFilter> bores(rows.size());
    parallel(rows.size(), [&](std::size_t i) { bores[i] = boreFilter(rows[i].b, s, s.divide && rows[i].reg == 2); });
    parallel(out.size(), [&](std::size_t i) {
        const std::vector<double> x = play(s, bores[i / kN], {rows[i / kN].pa * kFactor[i % kN]}, 0.4);
        out[i] = listen(x, x.size(), s.rate);
    });
    int right[kN] = {}, close = 0, lowNotes = 0, highNotes = 0;
    double sum[3] = {}, square[3] = {}, count[3] = {};
    std::printf("note   Pa  theta | cents against the played frequency at 0.5 0.7 1 1.4 2 times the pressure it was played with (--- silent, x = another register)\n");
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        std::printf("%-6s R%d %5.0f %5.1f |", rows[i].name.c_str(), rows[i].reg, rows[i].pa, std::sqrt(2 * rows[i].pa / kAir.density) / (rows[i].hz * s.w));
        bool any = false;
        for (std::size_t k = 0; k < kN; ++k)
        {
            const Sound& q = out[i * kN + k];
            const double c = cents(q.hz, rows[i].hz);
            any = any || (k > 0 && k < 4 && q.level >= 0 && std::abs(c) <= 250);
            if (q.level < 0) std::printf("   ---");
            else if (std::abs(c) > 250) std::printf("  x%-3.2f", q.hz / rows[i].hz);
            else
            {
                std::printf("  %+4.0f%s", c, q.aside < -20 ? "" : "*");
                ++right[k];
                if (k == 2) { sum[rows[i].reg] += c; square[rows[i].reg] += c * c; count[rows[i].reg] += 1; }
            }
        }
        close += any;
        (rows[i].reg == 1 ? lowNotes : highNotes) += any;
        std::printf("   H %3.0f %3.0f %3.0f %3.0f\n", out[i * kN + 2].h[0], out[i * kN + 2].h[1], out[i * kN + 2].h[2], out[i * kN + 2].h[3]);
    }
    std::printf("of %zu notes in the played register:", rows.size());
    for (const int n : right) std::printf(" %d", n);
    std::printf("; at 0.7 to 1.4 times the pressure %d (register 1: %d, 2: %d)", close, lowNotes, highNotes);
    for (int g = 1; g <= 2; ++g) std::printf("   register %d %+.0f +- %.0f cents", g, sum[g] / count[g], std::sqrt(std::max(0.0, square[g] / count[g] - sum[g] * sum[g] / count[g] / count[g])));
    std::printf("\n");
}

void gain(const Setup& base)
{
    const Bore b = boreOf("XXXXXX");
    const Mouth m = mouthOf(base);
    const std::vector<double> low = minima(b, m, 7000);
    std::printf("A4: gain of the loop, |L| where its phase is zero, near each resonance (within 6 %%); > 1 swings up from silence\nresonance  ");
    for (const double f : low) std::printf("%6.0f", f);
    std::printf("\n");
    struct V { const char* name; Jet jet; double wide; };
    for (const V& v : {V{"template", Jet::Template, 1}, V{"velocity", Jet::Velocity, 1}, V{"displacement", Jet::Displacement, 1}, V{"displ. b x1.5", Jet::Displacement, 1.5}, V{"displ. b x2", Jet::Displacement, 2}})
        for (const double p : {100.0, 200.0, 400.0, 800.0, 1600.0})
        {
            Setup s = base;
            s.jet = v.jet;
            s.wide = v.wide;
            const JetValues j = jetValues(s, p);
            std::printf("%-13s %5.0f Pa ", v.name, p);
            for (const double f0 : low)
            {
                double best = 0;
                Complex old = 0;
                for (double f = f0 * 0.94; f < f0 * 1.06; f += 0.5)
                {
                    const Complex l = Complex(0, 2 * kPi * f) * j.k / j.b / std::pow(std::cosh(s.y0 / j.b), 2) * jetFilter(s, p, f) / (total(b, m, f) * m.area);
                    if (old != 0.0 && l.real() > 0 && (l.imag() > 0) != (old.imag() > 0)) best = std::max(best, l.real());
                    old = l;
                }
                best > 0 ? std::printf("%6.1f", best) : std::printf("     -");
            }
            std::printf("\n");
        }
}

void bore(const Setup& s)
{
    std::printf("resonance of the note against finite elements [cents], and of the filters in the time step against the bore, largest over the minima up to 5 kHz\n");
    for (const Note& n : kNotes)
    {
        const Bore b = boreOf(n.grip);
        const Mouth m = mouthOf(s);
        const BoreFilter f = boreFilter(b, s);
        const double goal = hzOf(n) * std::exp2(n.element / 1200);
        double own = 1e9, worst = 0, where = 0;
        for (const double v : minima(b, m, 5000))
        {
            if (std::abs(cents(v, goal)) < std::abs(own)) own = cents(v, goal);
            double best = 1e99, at = 0;
            for (double x = v * 0.97; x < v * 1.03; x += 0.05)
            {
                const Complex r = firResponse(f.reflection, x, s.rate), i(0.0, 2 * s.rate * std::tan(kPi * x / s.rate) * m.mass);
                const double e = std::abs(f.zc * (1.0 + r) / (1.0 - r) + i * m.resistance / (i + m.resistance));
                if (e < best) { best = e; at = x; }
            }
            if (std::abs(cents(at, v)) > worst) { worst = std::abs(cents(at, v)); where = v; }
        }
        std::printf("%-4s %+6.1f  %5.1f at %.0f Hz\n", n.name, own, worst, where);
    }
}
}  // namespace

int main(int argc, char** argv)
{
    Setup s;
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i], k = a.substr(0, a.find('=')), v = a.substr(a.find('=') + 1);
        if (k == "jet") s.jet = v == "template" ? Jet::Template : v == "velocity" ? Jet::Velocity : Jet::Displacement;
        else if (k == "wide") s.wide = std::stod(v);
        else if (k == "spread") s.spread = std::stod(v);
        else if (k == "path") s.path = v == "1";
        else if (k == "cp") s.cp = std::stod(v);
        else if (k == "local") s.local = std::stod(v);
        else if (k == "divide") s.divide = v == "1";
        else if (k == "holeloss") s.holeLoss = std::stod(v);
        else if (k == "speed") s.speed = std::stod(v);
        else if (k == "growth") s.limit = std::stod(v);
        else if (k == "drive") s.drive = std::stod(v);
        else if (k == "inside") s.inside = std::stod(v);
        else if (k == "y0") s.y0 = std::stod(v) * 1e-3;
        else if (k == "noise") s.noise = std::stod(v);
        else if (k == "rate") s.rate = std::stoi(v);
        else if (k == "taps") s.taps = static_cast<std::size_t>(std::stoi(v));
        else if (k == "h") s.h = std::stod(v) * 1e-3;
        else if (k == "note") s.note = v;
    }
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "bore") bore(s);
    else if (what == "gain") gain(s);
    else if (what == "map") mapAll(s);
    else if (what == "ramp") ramp(s);
    else if (what == "played" && argc > 2) played(s, argv[2]);
    else if (what == "time")
    {
        const BoreFilter f = boreFilter(boreOf("XXXXXX"), s);
        double best = 1e9;
        for (int i = 0; i < 5; ++i)
        {
            const auto t = std::chrono::steady_clock::now();
            const std::vector<double> x = play(s, f, {400.0}, 2.0);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / 2.0);
            if (x.back() == 12345.0) return 1;
        }
        std::printf("rate %d, taps %zu: %.2f %% of real time\n", s.rate, s.taps, 100 * best);
    }
    else return 2;
    return 0;
}
