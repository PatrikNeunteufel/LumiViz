/**
 * @file BrassMeasurement.cpp
 * @brief The measurement chain at the `lipReed` core (derivation in the header of `BrassMeasurement.hpp`)
 */
#include "InstrumentMeasure/BrassMeasurement.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace lumi::measure
{

using core_models::Complex;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr int kRate = 48000;

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

/// The complex amplitude of x at hz in the window [from, to] s (Hann, not corrected for the mean).
Complex amp(const std::vector<double>& x, double hz, double from, double to)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, from) * kRate), b = std::min(x.size(), static_cast<std::size_t>(to * kRate));
    if (b <= a + 1) return {0.0, 0.0};
    Complex s(0.0, 0.0);
    double g = 0.0;
    const double dph = 2.0 * kPi * hz / kRate;
    const Complex rotate(std::cos(dph), -std::sin(dph));
    Complex z(std::cos(dph * static_cast<double>(a)), -std::sin(dph * static_cast<double>(a)));
    const double dw = 2.0 * kPi / static_cast<double>(b - a);
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(dw * static_cast<double>(i - a));
        s += w * x[i] * z;
        g += w;
        z *= rotate;
    }
    return 2.0 * s / g;
}

/// A-weighting in dB.
double aDb(double f)
{
    const double f2 = f * f;
    const double ra = 12194.0 * 12194.0 * f2 * f2 / ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return 20.0 * std::log10(std::max(1e-30, ra)) + 2.0;
}

/// K-weighting (ITU-R BS.1770, coefficients for 48 kHz) in dB.
double kDb(double f)
{
    const Complex z = std::exp(Complex(0.0, -2.0 * kPi * f / 48000.0));
    const Complex h1 = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1.0 - 1.69065929318241 * z + 0.73248077421585 * z * z);
    const Complex h2 = (1.0 - 2.0 * z + z * z) / (1.0 - 1.99004745483398 * z + 0.99007225036621 * z * z);
    return 20.0 * std::log10(std::max(1e-30, std::abs(h1 * h2)));
}

}  // namespace

double pitchNear(const std::vector<double>& x, double target, double durationS)
{
    const auto n = std::min<std::size_t>(x.size(), static_cast<std::size_t>(std::max(0.0, durationS) * kRate));
    if (n < 16 || target <= 0.0) return 0.0;
    const std::size_t from = x.size() - n;
    std::vector<double> h(n);
    for (std::size_t i = 0; i < n; ++i)
        h[i] = x[from + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n - 1)));
    const auto magnitude = [&](double f) {
        const Complex step = std::exp(Complex(0.0, -2.0 * kPi * f / kRate));
        Complex z(1.0, 0.0), s(0.0, 0.0);
        for (std::size_t i = 0; i < n; ++i)
        {
            s += h[i] * z;
            z *= step;
            if ((i & 1023u) == 1023u) z /= std::abs(z);  // the rotation stays on the unit circle
        }
        return std::abs(s);
    };
    double bestC = 0.0, bestB = -1.0;
    for (double c = -150.0; c <= 150.0; c += 2.0)
        if (const double b = magnitude(target * std::exp2(c / 1200.0)); b > bestB) bestB = b, bestC = c;
    if (bestB <= 0.0) return 0.0;
    std::vector<double> bs;
    for (int k = 0; k <= 80; ++k) bs.push_back(magnitude(target * std::exp2((bestC - 2.0 + 0.05 * k) / 1200.0)));
    const auto k = static_cast<std::size_t>(std::max_element(bs.begin(), bs.end()) - bs.begin());
    double fine = bestC - 2.0 + 0.05 * static_cast<double>(k);
    if (k > 0 && k + 1 < bs.size())
    {
        const double a = bs[k - 1], b = bs[k], c = bs[k + 1];
        const double d = a - 2.0 * b + c;
        if (d < 0.0) fine += 0.05 * 0.5 * (a - c) / d;
    }
    return target * std::exp2(fine / 1200.0);
}

double fundamentalAtEnd(const std::vector<double>& x)
{
    constexpr std::size_t n = std::size_t{1} << 14;
    if (x.size() < n + 16) return 0.0;
    const double end = static_cast<double>(x.size()) / kRate;
    std::vector<double> f(n);
    double mean = 0.0;
    for (std::size_t i = 0; i < n; ++i) mean += x[x.size() - n + i];
    mean /= static_cast<double>(n);
    for (std::size_t i = 0; i < n; ++i)
        f[i] = (x[x.size() - n + i] - mean) * (0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<Complex> a(n / 2 + 1);
    core_models::fft().forward(f, a);
    std::size_t best = 0;
    double high = 0.0;
    for (auto k = static_cast<std::size_t>(25.0 * n / kRate); k < static_cast<std::size_t>(2000.0 * n / kRate); ++k)
        if (std::abs(a[k]) > high)
        {
            high = std::abs(a[k]);
            best = k;
        }
    if (best == 0 || high <= 0.0) return 0.0;
    const double l = std::abs(a[best - 1]), m = std::abs(a[best]), r = std::abs(a[best + 1]);
    const double denominator = l - 2.0 * m + r;
    double hz = (static_cast<double>(best) + (denominator != 0.0 ? 0.5 * (l - r) / denominator : 0.0)) * kRate / static_cast<double>(n);
    const auto sharpness = [&](double g) {
        for (int i = 0; i < 4; ++i)
        {
            const Complex back = amp(x, g, end - 0.15, end), front = amp(x, g, end - 0.30, end - 0.15);
            if (std::abs(back) == 0.0 || std::abs(front) == 0.0) break;
            g += std::arg(back / front) / (2.0 * kPi * 0.15);
        }
        return g;
    };
    hz = sharpness(hz);
    const double strong = std::abs(amp(x, hz, end - 0.3, end));
    for (const int divisor : {3, 2})
    {
        const double g = hz / divisor;
        if (g < 25.0) continue;
        if (std::abs(amp(x, g, end - 0.3, end)) > 0.15 * strong) return sharpness(g);
    }
    return hz;
}

BrassSoundPressure brassSoundPressure(const std::vector<double>& p, double hz, double fromS, double toS)
{
    BrassSoundPressure s;
    if (hz <= 0.0) return s;
    double z = 0.0, a = 0.0, k = 0.0, top = 0.0, bottom = 0.0;
    for (int n = 1; n * hz < 12000.0; ++n)
    {
        const double f = n * hz;
        const double b = std::abs(amp(p, f, fromS, toS));
        const double q = 0.5 * b * b;
        z += q;
        a += q * std::pow(10.0, 0.1 * aDb(f));
        k += q * std::pow(10.0, 0.1 * kDb(f));
        top += f * b;
        bottom += b;
    }
    const auto db = [](double q) { return 10.0 * std::log10(std::max(1e-30, q) / 4e-10); };
    s.lz = db(z);
    s.la = db(a);
    s.lk = db(k);
    s.centroidHz = bottom > 0.0 ? top / bottom : 0.0;
    return s;
}

namespace
{

/// Peak-to-peak of x in [from, to] s.
double stroke(const std::vector<double>& x, double from, double to, double* lo = nullptr)
{
    const auto a = static_cast<std::size_t>(std::max(0.0, from) * kRate), b = std::min(x.size(), static_cast<std::size_t>(to * kRate));
    double l = 1e300, h = -1e300;
    for (std::size_t i = a; i < b; ++i)
    {
        l = std::min(l, x[i]);
        h = std::max(h, x[i]);
    }
    if (lo) *lo = l;
    return b > a ? h - l : 0.0;
}

/// Time from which the swing (window of at least two periods) stays permanently above half the final value.
double halfTime(const std::vector<double>& x, double hz, double endStroke)
{
    const double end = static_cast<double>(x.size()) / kRate;
    const double window = std::max(0.025, 2.0 / std::max(20.0, hz));
    double from = -1.0;
    bool isAbove = false;
    for (double t = 0.0; t + window <= end; t += 0.5 * window)
    {
        const bool now = stroke(x, t, t + window) >= 0.5 * endStroke;
        if (now && !isAbove) from = t + 0.5 * window;
        isAbove = now;
    }
    return isAbove ? from : -1.0;
}

}  // namespace

BrassRun measureRun(const core_models::brass::BrassInner& inner, double durationS, double pressurePa)
{
    constexpr double windowS = 0.6;
    BrassRun m;
    const std::vector<double>& k = inner.cup;
    m.isFinite = !k.empty() && std::all_of(k.begin(), k.end(), [](double x) { return std::isfinite(x); });
    if (!m.isFinite) return m;
    const double endStroke = stroke(k, durationS - windowS, durationS, &m.cupMinPa);
    m.strokeRel = endStroke / pressurePa;
    if (m.strokeRel < 0.02) return m;
    m.hz = fundamentalAtEnd(inner.flow);
    if (m.hz <= 0.0) return m;
    const double steadiness = endStroke / std::max(1e-9, stroke(k, durationS - 3.0 * windowS, durationS - 2.0 * windowS));
    m.isSteady = std::abs(steadiness - 1.0) <= 0.03 && m.strokeRel > 0.5;
    m.sound = brassSoundPressure(inner.sum, m.hz, durationS - windowS, durationS);
    m.attackTransientS = halfTime(k, m.hz, endStroke);
    return m;
}

CoreThreshold thresholdAtTone(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double targetHz, double fromPa, double toPa,
                           double durationS)
{
    int note = s.noteMin;
    while (note < s.noteMax && !core_models::brass::playable(s, note)) ++note;
    const auto isAbove = [&](double pressure, double& hz) {
        core_models::brass::BrassStroke a;
        a.chain = {{0.0, note, lipHz}};
        a.expression = 0.5;
        a.holdS = durationS + 1.0;
        a.rate = kRate;
        const core_models::brass::BrassController st{{1.0}, {extraM}, pressure};
        core_models::brass::BrassInner inner;
        inner.rememberCup = true;
        std::vector<float> t;
        core_models::brass::computeBrassToneControlled(s, a, st, t, static_cast<std::int64_t>(std::llround(durationS * kRate)), &inner);
        const std::vector<double>& k = inner.cup;
        if (k.size() < static_cast<std::size_t>(durationS * kRate) - 1) return false;
        for (const double w : k)
            if (!std::isfinite(w)) return false;
        // without the window's mean and with a Hann window: the static pressure at the lip settles slowly and would
        // otherwise suggest a growth at the tone (S269)
        const auto amplitude = [&](double from, double to) {
            const auto i0 = static_cast<std::size_t>(from * kRate), i1 = static_cast<std::size_t>(to * kRate);
            double mean = 0.0;
            for (std::size_t i = i0; i < i1; ++i) mean += k[i];
            mean /= static_cast<double>(i1 - i0);
            Complex g(0.0, 0.0);
            for (std::size_t i = i0; i < i1; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i - i0) / static_cast<double>(i1 - i0));
                g += w * (k[i] - mean) * std::exp(Complex(0.0, -2.0 * kPi * targetHz * static_cast<double>(i) / kRate));
            }
            return g * (4.0 / static_cast<double>(i1 - i0));
        };
        const double a1 = std::abs(amplitude(0.2 * durationS, 0.4 * durationS)), a2 = std::abs(amplitude(0.8 * durationS, durationS));
        hz = targetHz + std::arg(amplitude(0.9 * durationS, durationS) / amplitude(0.8 * durationS, 0.9 * durationS)) / (2.0 * kPi * 0.1 * durationS);
        // the fundamental from the rising zero crossings around the mean in the last window: on the expected tone
        // (otherwise another natural tone is oscillating whose partial lies here)
        const auto j0 = static_cast<std::size_t>(0.8 * durationS * kRate), j1 = static_cast<std::size_t>(durationS * kRate);
        double m = 0.0;
        for (std::size_t i = j0; i < j1; ++i) m += k[i];
        m /= static_cast<double>(j1 - j0);
        double first = -1.0, last = -1.0;
        int through = 0;
        for (std::size_t i = j0 + 1; i < j1; ++i)
            if (k[i - 1] < m && k[i] >= m)
            {
                const double t0 = static_cast<double>(i - 1) + (m - k[i - 1]) / (k[i] - k[i - 1]);
                if (first < 0.0) first = t0;
                last = t0;
                ++through;
            }
        const double fundamental = through >= 3 ? (through - 1) * kRate / (last - first) : 0.0;
        const bool onTarget = fundamental > 0.0 && std::abs(cent(fundamental, targetHz)) < 50.0;
        return onTarget && a2 > 1e-9 * std::max(1.0, pressure) && (a2 > a1 || 2.0 * a2 > 0.05 * pressure);
    };
    CoreThreshold r;
    const double lv = std::log(fromPa), lb = std::log(toPa);
    int first = -1;
    double hz = 0.0;
    for (int i = 0; i < 13 && first < 0; ++i)
        if (isAbove(std::exp(lv + (lb - lv) * i / 12.0), hz)) first = i;
    if (first <= 0)
    {
        r.belowFrom = first == 0;
        if (first == 0) r.pressurePa = fromPa;
        return r;
    }
    double lo = lv + (lb - lv) * (first - 1) / 12.0, hi = lv + (lb - lv) * first / 12.0;
    for (int i = 0; i < 10; ++i)
    {
        const double center = 0.5 * (lo + hi);
        double h = 0.0;
        if (isAbove(std::exp(center), h))
        {
            hi = center;
            hz = h;
        }
        else
            lo = center;
    }
    r.pressurePa = std::exp(0.5 * (lo + hi));
    r.hz = hz;
    return r;
}

}  // namespace lumi::measure
