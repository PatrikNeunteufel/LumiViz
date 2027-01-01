// S327 (38-3): a published computation repeated — Terrien, Vergez, de la Cuadra, Fabre 2014, "Is the jet-drive flute model able to
// produce modulated sounds like Flautas de Chinos?" (arXiv 1402.3143), eqs. (4), (5), (10), (11), tables 1 and 2.
//   2027-01-01_S327_strahl_bau.bat 2027-01-01_S327_terrien_nachstellung.cpp <out.exe>, then <out.exe>
//
// State per mode m: v_m (velocity) and X_m = integral of v_m. The source K*d/dt tanh(...) is taken out of the derivative with
// w_m = v_m - a_m*K*T(t), T = tanh((eta - y0)/b); what remains is an ordinary delay equation:
//   w_m' = a_m*loss - w_m-th damping*v_m - omega_m^2*X_m,   X_m' = v_m.
// Runge-Kutta of fourth order as in the paper; the delayed velocity is read with a cubic.
// (With eq. (11) the modal equation is v'' + (omega/Q) v' + omega^2 v = a*dp/dt.)
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr double kPi = std::numbers::pi;
constexpr std::array<double, 5> kA = {11.39, 7.05, 9.55, 8.12, 12.93}, kW = {1156.7, 2342.8, 4796.4, 5943.4, 8418.9}, kQ = {26.0, 34.4, 50.7, 52.9, 58.0};
constexpr double kH = 1e-3, kAlpha = 400.0, kB = 4e-4, kY0 = 2e-4, kWin = 1e-2, kRho = 1.2, kVc = 0.6;

struct Run
{
    std::vector<double> v;  // acoustic velocity
    double rate;
};

Run run(double from, double to, double seconds, double hold, double rate, double kick)
{
    const double dt = 1.0 / rate, deltaD = 4.0 / kPi * std::sqrt(2.0 * kH * kWin);
    const auto n = static_cast<std::size_t>((hold + seconds) * rate);
    Run r{std::vector<double>(n + 1, 0.0), rate};
    std::array<double, 5> w{}, x{};
    const auto uAt = [&](double t) { return t < hold ? from : from + (to - from) * (t - hold) / std::max(seconds, 1e-9); };
    const auto past = [&](double t) {  // velocity at time t, cubic
        const double s = t * rate;
        const auto i = static_cast<std::ptrdiff_t>(std::floor(s));
        if (i < 1) return 0.0;
        const double f = s - static_cast<double>(i);
        const double* p = r.v.data() + i;
        return p[0] + 0.5 * f * (p[1] - p[-1] + f * (2 * p[-1] - 5 * p[0] + 4 * p[1] - p[2] + f * (3 * (p[0] - p[1]) + p[2] - p[-1])));
    };
    const auto source = [&](double t) {  // K*tanh
        const double u = uAt(t), tau = kWin / (0.4 * u);
        const double eta = kH / u * past(t - tau) * std::exp(kAlpha * kWin);
        return kRho * deltaD * kB * u / kWin * std::tanh((eta - kY0) / kB);
    };
    const double first = source(0.0);
    for (std::size_t m = 0; m < 5; ++m) w[m] = -kA[m] * first;
    x[0] = -kick / kW[0];  // the first mode swings already, without a step in the velocity
    double v0 = 0.0;
    for (std::size_t m = 0; m < 5; ++m) v0 += w[m] + kA[m] * first;
    r.v[0] = v0;
    const auto rhs = [&](const std::array<double, 5>& ws, const std::array<double, 5>& xs, double s, std::array<double, 5>& dw, std::array<double, 5>& dx) {
        double v = 0.0;
        for (std::size_t m = 0; m < 5; ++m)
        {
            dx[m] = ws[m] + kA[m] * s;
            v += dx[m];
        }
        const double loss = -0.5 * kRho / (kVc * kVc) * v * std::abs(v);
        for (std::size_t m = 0; m < 5; ++m) dw[m] = kA[m] * loss - kW[m] / kQ[m] * dx[m] - kW[m] * kW[m] * xs[m];
    };
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) * dt;
        const double s0 = source(t), s1 = source(t + 0.5 * dt), s2 = source(t + dt);
        std::array<double, 5> w1, w2, w3, w4, x1, x2, x3, x4, a, b;
        rhs(w, x, s0, w1, x1);
        for (std::size_t m = 0; m < 5; ++m) { a[m] = w[m] + 0.5 * dt * w1[m]; b[m] = x[m] + 0.5 * dt * x1[m]; }
        rhs(a, b, s1, w2, x2);
        for (std::size_t m = 0; m < 5; ++m) { a[m] = w[m] + 0.5 * dt * w2[m]; b[m] = x[m] + 0.5 * dt * x2[m]; }
        rhs(a, b, s1, w3, x3);
        for (std::size_t m = 0; m < 5; ++m) { a[m] = w[m] + dt * w3[m]; b[m] = x[m] + dt * x3[m]; }
        rhs(a, b, s2, w4, x4);
        double v = 0.0;
        for (std::size_t m = 0; m < 5; ++m)
        {
            w[m] += dt / 6.0 * (w1[m] + 2 * w2[m] + 2 * w3[m] + w4[m]);
            x[m] += dt / 6.0 * (x1[m] + 2 * x2[m] + 2 * x3[m] + x4[m]);
            v += w[m] + kA[m] * s2;
        }
        r.v[i + 1] = v;
    }
    return r;
}

/// Largest value per window of `win` seconds from `a` to `b`.
std::vector<double> envelope(const Run& r, double a, double b, double win)
{
    std::vector<double> e;
    const auto w = static_cast<std::size_t>(win * r.rate);
    for (auto i = static_cast<std::size_t>(a * r.rate); i + w <= static_cast<std::size_t>(b * r.rate) && i + w < r.v.size(); i += w)
        e.push_back(*std::max_element(r.v.begin() + static_cast<std::ptrdiff_t>(i), r.v.begin() + static_cast<std::ptrdiff_t>(i + w)));
    return e;
}

/// Amplitude of a sinusoid at hz with a Hann window.
double lineAt(const std::vector<double>& x, std::size_t a, std::size_t b, double hz, double rate)
{
    double re = 0, im = 0, sum = 0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i - a) / static_cast<double>(b - a)), p = 2 * kPi * hz * static_cast<double>(i - a) / rate;
        re += w * x[i] * std::cos(p);
        im += w * x[i] * std::sin(p);
        sum += w;
    }
    return 2 * std::hypot(re, im) / sum;
}

double strongest(const std::vector<double>& x, std::size_t a, std::size_t b, double from, double to, double step, double rate)
{
    double best = 0, at = 0;
    for (double f = from; f <= to; f += step)
        if (const double v = lineAt(x, a, b, f, rate); v > best) { best = v; at = f; }
    for (double f = at - step; f <= at + step; f += step / 20)
        if (const double v = lineAt(x, a, b, f, rate); v > best) { best = v; at = f; }
    return at;
}

std::vector<double> thin(const Run& r, int every)
{
    std::vector<double> o;
    for (std::size_t i = 0; i < r.v.size(); i += static_cast<std::size_t>(every)) o.push_back(r.v[i]);
    return o;
}

/// Frequency and depth of the modulation of the envelope.
void modulation(const Run& r, double a, double b, double& hz, double& depth, double& peak)
{
    const double win = 1.0 / 188.0;
    std::vector<double> e = envelope(r, a, b, win);
    double mean = 0;
    for (const double v : e) mean += v;
    mean /= static_cast<double>(e.size());
    peak = *std::max_element(e.begin(), e.end());
    for (double& v : e) v -= mean;
    hz = strongest(e, 0, e.size(), 3.0, 60.0, 0.5, 1.0 / win);
    depth = lineAt(e, 0, e.size(), hz, 1.0 / win) / mean;
}
}  // namespace

std::string line(double label, const Run& r, double a, double b)
{
    double hz, depth, peak;
    modulation(r, a, b, hz, depth, peak);
    const std::vector<double> t = thin(r, 40);
    const double rate = r.rate / 40;
    // coarse in the last 0.1 s, then fine over the whole stretch
    const auto e = static_cast<std::size_t>(b * rate) - 1;
    const double near = strongest(t, e - static_cast<std::size_t>(0.1 * rate), e, 100, 8000, 5.0, rate);
    const double f = strongest(t, static_cast<std::size_t>(a * rate), e, near - 6, near + 6, 0.5, rate);
    char s[120];
    std::snprintf(s, sizeof s, "%5.2f  %7.1f  %6.2f   %6.1f   %6.3f", label, f, peak, hz, depth);
    return s;
}

/// One run per value, side by side.
template <class F>
void each(const char* title, const std::vector<double>& values, F f)
{
    std::vector<std::string> out(values.size());
    std::vector<std::thread> pool;
    for (std::size_t i = 0; i < values.size(); ++i) pool.emplace_back([&, i] { out[i] = f(values[i]); });
    for (std::thread& p : pool) p.join();
    std::puts(title);
    for (const std::string& s : out) std::puts(s.c_str());
}

int main()
{
    const double rate = 22 * 44100.0;
    std::puts("       line Hz  peak m/s  modulation Hz  depth");
    each("39 m/s, by the amplitude in m/s the first mode starts with", {0.01, 0.1, 0.5, 1.0, 2.0, 3.0}, [&](double k) { return line(k, run(39, 39, 0.0, 2.0, rate, k), 1.0, 1.9); });
    each("start with 2 m/s, by the velocity of the jet", {33.0, 34.0, 35.0, 35.2, 35.4, 35.6, 35.8, 36.0, 37.0, 38.0, 39.0, 40.0}, [&](double u) { return line(u, run(u, u, 0.0, 2.0, rate, 2.0), 1.0, 1.9); });
    const Run r = run(39.0, 32.0, 7.0, 1.0, rate, 2.0);
    std::vector<double> at;
    for (double s = 1.0; s < 7.3; s += 0.6) at.push_back(s);
    each("ramp 39 -> 32 m/s in 7 s, by the velocity in the middle of 0.6 s", at, [&](double s) { return line(39.0 - (s + 0.3 - 1.0), r, s, s + 0.6); });
}
