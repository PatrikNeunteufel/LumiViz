/**
 * @file BuildingBlocks.cpp
 * @brief Measurement chain: the building blocks B1–B8 (derivation in the header of `BuildingBlocks.hpp`)
 */
#include "InstrumentMeasure/BuildingBlocks.hpp"

#include "InstrumentCore/EigenDecomposition.hpp"
#include "InstrumentMeasure/PartialMeasurement.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::measure
{

// the building blocks from IC compute against the same names as there, now in lumi::core (34c, ME2 a)
using core_models::EigenDecomposition;
using core_models::Fft;
using core_models::SmallMatrix;
using core_models::SymmetricDecomposition;
using core_models::decomposeSmall;
using core_models::decomposeSymmetric;
using core_models::powerOfTwoFrom;

namespace
{

constexpr double kPi = std::numbers::pi;

/// Solves A·x = b (n × n, row-major) with pivoting; false if singular.
bool solve(std::vector<double> a, std::vector<double>& b, int n)
{
    for (int k = 0; k < n; ++k)
    {
        int p = k;
        for (int i = k + 1; i < n; ++i)
            if (std::abs(a[static_cast<std::size_t>(i * n + k)]) > std::abs(a[static_cast<std::size_t>(p * n + k)])) p = i;
        if (std::abs(a[static_cast<std::size_t>(p * n + k)]) < 1e-300) return false;
        if (p != k)
        {
            for (int j = 0; j < n; ++j) std::swap(a[static_cast<std::size_t>(k * n + j)], a[static_cast<std::size_t>(p * n + j)]);
            std::swap(b[static_cast<std::size_t>(k)], b[static_cast<std::size_t>(p)]);
        }
        for (int i = k + 1; i < n; ++i)
        {
            const double f = a[static_cast<std::size_t>(i * n + k)] / a[static_cast<std::size_t>(k * n + k)];
            for (int j = k; j < n; ++j) a[static_cast<std::size_t>(i * n + j)] -= f * a[static_cast<std::size_t>(k * n + j)];
            b[static_cast<std::size_t>(i)] -= f * b[static_cast<std::size_t>(k)];
        }
    }
    for (int i = n - 1; i >= 0; --i)
    {
        double s = b[static_cast<std::size_t>(i)];
        for (int j = i + 1; j < n; ++j) s -= a[static_cast<std::size_t>(i * n + j)] * b[static_cast<std::size_t>(j)];
        b[static_cast<std::size_t>(i)] = s / a[static_cast<std::size_t>(i * n + i)];
    }
    return true;
}

std::vector<double> hann(std::size_t n)
{
    std::vector<double> w(n);
    for (std::size_t i = 0; i < n; ++i) w[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / n);
    return w;
}

/// The peaks of a frame: frequency and amplitude (linear), parabolic on dB.
struct Peak
{
    double hz;
    double amp;
};

std::vector<Peak> peaks(std::span<const double> x, std::size_t from, std::size_t n, std::size_t nfft, const std::vector<double>& w,
                            double wSum, int rate, const Fft& fft, double thresholdDb)
{
    std::vector<double> z(nfft, 0.0);
    for (std::size_t i = 0; i < n && from + i < x.size(); ++i) z[i] = x[from + i] * w[i];
    std::vector<std::complex<double>> s(nfft / 2 + 1);
    fft.forward(z, s);
    std::vector<double> db(s.size());
    double largest = -300.0;
    for (std::size_t k = 0; k < s.size(); ++k)
    {
        db[k] = 20.0 * std::log10(std::max(1e-300, 2.0 * std::abs(s[k]) / wSum));
        largest = std::max(largest, db[k]);
    }
    std::vector<Peak> p;
    for (std::size_t k = 2; k + 2 < db.size(); ++k)
    {
        if (!(db[k] > db[k - 1] && db[k] >= db[k + 1]) || db[k] < largest + thresholdDb) continue;
        const double a = db[k - 1], b = db[k], c = db[k + 1];
        const double d = 0.5 * (a - c) / (a - 2.0 * b + c);
        p.push_back({(k + d) * rate / static_cast<double>(nfft), std::pow(10.0, (b - 0.25 * (a - c) * d) / 20.0)});
    }
    return p;
}

}  // namespace

std::vector<ModalfitMode> modalfit(std::span<const double> signal, int rate, std::size_t from, std::size_t length, int order, int rows)
{
    std::vector<ModalfitMode> modes;
    const int p = 2 * std::clamp(order, 1, 16);
    if (from + length > signal.size()) length = signal.size() > from ? signal.size() - from : 0;
    const int m = std::clamp(rows, p + 2, static_cast<int>(length / 2));
    if (static_cast<int>(length) < 2 * m || rate <= 0) return modes;
    std::vector<double> x(signal.begin() + static_cast<std::ptrdiff_t>(from), signal.begin() + static_cast<std::ptrdiff_t>(from + length));
    double large = 0.0;
    for (const double v : x) large = std::max(large, std::abs(v));
    if (large <= 0.0) return modes;
    for (double& v : x) v /= large;
    const std::size_t l = length - static_cast<std::size_t>(m) + 1;
    // the covariance of the Hankel matrix
    std::vector<double> r(static_cast<std::size_t>(m) * m, 0.0);
    for (int i = 0; i < m; ++i)
        for (int j = i; j < m; ++j)
        {
            double s = 0.0;
            for (std::size_t t = 0; t < l; ++t) s += x[t + static_cast<std::size_t>(i)] * x[t + static_cast<std::size_t>(j)];
            r[static_cast<std::size_t>(i * m + j)] = r[static_cast<std::size_t>(j * m + i)] = s;
        }
    const SymmetricDecomposition z = decomposeSymmetric(m, r);
    // the signal space: the p largest (sorted ascending → the last ones)
    std::vector<double> u(static_cast<std::size_t>(m) * p);
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < p; ++j) u[static_cast<std::size_t>(i * p + j)] = z.vectors[static_cast<std::size_t>(i * m + (m - p + j))];
    // Φ = (U1ᵀU1)⁻¹·U1ᵀU2
    std::vector<double> a(static_cast<std::size_t>(p) * p, 0.0), c(static_cast<std::size_t>(p) * p, 0.0);
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < p; ++j)
        {
            double s1 = 0.0, s2 = 0.0;
            for (int t = 0; t + 1 < m; ++t)
            {
                s1 += u[static_cast<std::size_t>(t * p + i)] * u[static_cast<std::size_t>(t * p + j)];
                s2 += u[static_cast<std::size_t>(t * p + i)] * u[static_cast<std::size_t>((t + 1) * p + j)];
            }
            a[static_cast<std::size_t>(i * p + j)] = s1;
            c[static_cast<std::size_t>(i * p + j)] = s2;
        }
    SmallMatrix phi(p);
    for (int j = 0; j < p; ++j)
    {
        std::vector<double> column(static_cast<std::size_t>(p));
        for (int i = 0; i < p; ++i) column[static_cast<std::size_t>(i)] = c[static_cast<std::size_t>(i * p + j)];
        if (!solve(a, column, p)) return modes;
        for (int i = 0; i < p; ++i) phi(i, j) = column[static_cast<std::size_t>(i)];
    }
    const EigenDecomposition e = decomposeSmall(phi);
    std::vector<std::complex<double>> pole;
    for (const std::complex<double>& w : e.values)
        if (w.imag() > 1e-9 && std::abs(w) > 0.0) pole.push_back(w);
    const int k = static_cast<int>(pole.size());
    if (k == 0) return modes;
    // the amplitudes: x[n] = Σ 2·Re(c_j·z_j^n), least squares in Re c, Im c
    const int n2 = 2 * k;
    std::vector<double> nn(static_cast<std::size_t>(n2) * n2, 0.0), right(static_cast<std::size_t>(n2), 0.0);
    std::vector<std::complex<double>> zn(static_cast<std::size_t>(k), 1.0);
    std::vector<double> basis(static_cast<std::size_t>(n2));
    for (std::size_t t = 0; t < length; ++t)
    {
        for (int j = 0; j < k; ++j)
        {
            basis[static_cast<std::size_t>(2 * j)] = 2.0 * zn[static_cast<std::size_t>(j)].real();
            basis[static_cast<std::size_t>(2 * j + 1)] = -2.0 * zn[static_cast<std::size_t>(j)].imag();
            zn[static_cast<std::size_t>(j)] *= pole[static_cast<std::size_t>(j)];
        }
        for (int i = 0; i < n2; ++i)
        {
            right[static_cast<std::size_t>(i)] += basis[static_cast<std::size_t>(i)] * x[t];
            for (int j = 0; j < n2; ++j) nn[static_cast<std::size_t>(i * n2 + j)] += basis[static_cast<std::size_t>(i)] * basis[static_cast<std::size_t>(j)];
        }
    }
    if (!solve(nn, right, n2)) return modes;
    for (int j = 0; j < k; ++j)
    {
        const std::complex<double> lam = std::log(pole[static_cast<std::size_t>(j)]) * static_cast<double>(rate);
        const std::complex<double> cj(right[static_cast<std::size_t>(2 * j)], right[static_cast<std::size_t>(2 * j + 1)]);
        ModalfitMode mm;
        mm.hz = lam.imag() / (2.0 * kPi);
        mm.sigma = -lam.real();
        mm.amplitude = 2.0 * std::abs(cj) * large;
        mm.phase = std::arg(cj);
        if (mm.sigma >= 0.0) modes.push_back(mm);
    }
    std::sort(modes.begin(), modes.end(), [](const ModalfitMode& p1, const ModalfitMode& p2) { return p1.hz < p2.hz; });
    return modes;
}

Tracking trackPartials(std::span<const double> signal, int rate, const Fft& fft, double windowS, double stepS, double thresholdDb,
                             double jumpCent, std::size_t minimumFrames)
{
    Tracking v;
    v.stepS = stepS;
    v.windowS = windowS;
    const auto n = static_cast<std::size_t>(std::llround(windowS * rate));
    const auto step = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(stepS * rate)));
    const std::size_t nfft = 4 * powerOfTwoFrom(n);
    const std::vector<double> w = hann(n);
    double wSum = 0.0;
    for (const double x : w) wSum += x;
    std::vector<Track> all;
    std::vector<std::size_t> active;
    std::size_t frameCount = 0;
    for (std::size_t from = 0; from + n <= signal.size(); from += step, ++frameCount)
    {
        std::vector<Peak> p = peaks(signal, from, n, nfft, w, wSum, rate, fft, thresholdDb);
        std::vector<bool> taken(p.size(), false);
        std::vector<std::size_t> advance;
        // the strongest tracks first
        std::stable_sort(active.begin(), active.end(), [&](std::size_t x, std::size_t y) { return all[x].levelDb.back() > all[y].levelDb.back(); });
        for (const std::size_t s : active)
        {
            const double f = all[s].hz.back();
            int best = -1;
            double distance = jumpCent;
            for (std::size_t i = 0; i < p.size(); ++i)
            {
                if (taken[i]) continue;
                const double c = std::abs(1200.0 * std::log2(p[i].hz / f));
                if (c < distance)
                {
                    distance = c;
                    best = static_cast<int>(i);
                }
            }
            if (best < 0) continue;  // Tod
            taken[static_cast<std::size_t>(best)] = true;
            all[s].hz.push_back(p[static_cast<std::size_t>(best)].hz);
            all[s].levelDb.push_back(20.0 * std::log10(p[static_cast<std::size_t>(best)].amp));
            advance.push_back(s);
        }
        for (std::size_t i = 0; i < p.size(); ++i)
            if (!taken[i])
            {
                Track fresh;
                fresh.start = frameCount;
                fresh.hz.push_back(p[i].hz);
                fresh.levelDb.push_back(20.0 * std::log10(p[i].amp));
                all.push_back(std::move(fresh));
                advance.push_back(all.size() - 1);
            }
        active = std::move(advance);
    }
    for (Track& s : all)
        if (s.hz.size() >= minimumFrames) v.lanes.push_back(std::move(s));
    return v;
}

Pitch pitch(std::span<const double> signal, int rate, double minHz, double maxHz, double windowS, double stepS, double threshold)
{
    Pitch t;
    t.stepS = stepS;
    const auto w = static_cast<std::size_t>(std::llround(windowS * rate));
    const auto tauMax = static_cast<std::size_t>(std::ceil(rate / minHz));
    const auto tauMin = static_cast<std::size_t>(std::floor(rate / maxHz));
    const auto step = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(stepS * rate)));
    std::vector<double> d(tauMax + 2);
    for (std::size_t from = 0; from + w + tauMax + 1 < signal.size(); from += step)
    {
        // difference function and cumulative mean normalized difference (YIN, steps 2 and 3)
        double sum = 0.0;
        d[0] = 1.0;
        for (std::size_t tau = 1; tau <= tauMax + 1; ++tau)
        {
            double s = 0.0;
            for (std::size_t i = 0; i < w; ++i)
            {
                const double x = signal[from + i] - signal[from + i + tau];
                s += x * x;
            }
            sum += s;
            d[tau] = sum > 0.0 ? s * tau / sum : 1.0;
        }
        // step 4: the first dip below the threshold, otherwise the global minimum
        std::size_t best = 0;
        for (std::size_t tau = std::max<std::size_t>(2, tauMin); tau <= tauMax; ++tau)
            if (d[tau] < threshold)
            {
                while (tau + 1 <= tauMax && d[tau + 1] < d[tau]) ++tau;
                best = tau;
                break;
            }
        double qFactor = 1.0;
        if (best == 0)
        {
            for (std::size_t tau = std::max<std::size_t>(2, tauMin); tau <= tauMax; ++tau)
                if (best == 0 || d[tau] < d[best]) best = tau;
            qFactor = d[best];
            t.hz.push_back(0.0);
            t.qFactor.push_back(qFactor);
            continue;
        }
        qFactor = d[best];
        // step 5: parabolic
        const double a = d[best - 1], b = d[best], c = d[best + 1];
        const double den = a - 2.0 * b + c;
        const double tauExact = best + (std::abs(den) > 0.0 ? 0.5 * (a - c) / den : 0.0);
        t.hz.push_back(rate / tauExact);
        t.qFactor.push_back(qFactor);
    }
    return t;
}

Vibrato vibrato(const std::vector<double>& f0Hz, const std::vector<double>& envelopeDb, double stepS, double fromHz, double toHz,
                double windowS)
{
    Vibrato v;
    std::vector<double> cent;
    double mean = 0.0;
    int n = 0;
    for (const double f : f0Hz)
        if (f > 0.0)
        {
            mean += std::log2(f);
            ++n;
        }
    if (n < 16) return v;
    mean /= n;
    for (const double f : f0Hz) cent.push_back(f > 0.0 ? 1200.0 * (std::log2(f) - mean) : 0.0);
    double hm = 0.0;
    for (const double h : envelopeDb) hm += h;
    if (!envelopeDb.empty()) hm /= static_cast<double>(envelopeDb.size());
    const auto amp = [&](const std::vector<double>& x, double center, double f) {
        std::complex<double> s(0.0, 0.0);
        double wsum = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * (i + 0.5) / x.size());
            s += w * (x[i] - center) * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * i * stepS));
            wsum += w;
        }
        return 2.0 * s / wsum;
    };
    double bestF = 0.0, bestA = 0.0;
    for (double f = fromHz; f <= toHz; f += 0.01)
    {
        const double a = std::abs(amp(cent, 0.0, f));
        if (a > bestA)
        {
            bestA = a;
            bestF = f;
        }
    }
    const double x = kPi * bestF * windowS;
    const double window = x > 1e-9 ? std::sin(x) / x : 1.0;
    v.detected = bestA > 0.0;
    v.rateHz = bestF;
    v.depthCent = bestA / window;
    if (!envelopeDb.empty())
    {
        const std::complex<double> at = amp(envelopeDb, hm, bestF);
        const std::complex<double> fm = amp(cent, 0.0, bestF);
        v.atDepthDb = std::abs(at) / window;
        v.atPhaseDegrees = std::arg(at / fm) * 180.0 / kPi;
    }
    return v;
}

Rest rest(std::span<const double> signal, int rate, const Tracking& v, const Fft& /*fft*/)
{
    Rest r;
    // per frame the sines of the active tracks as least squares (a·cos + b·sin) in the Hann window: energy of the
    // fit and of the remainder, summed over the frames
    const auto n = static_cast<std::size_t>(std::llround(v.windowS * rate));
    const auto step = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(v.stepS * rate)));
    const std::vector<double> w = hann(n);
    double ePer = 0.0, eRest = 0.0;
    std::size_t frameCount = 0;
    for (std::size_t from = 0; from + n <= signal.size(); from += step, ++frameCount)
    {
        std::vector<double> f;
        for (const Track& s : v.lanes)
            if (frameCount >= s.start && frameCount < s.start + s.hz.size()) f.push_back(s.hz[frameCount - s.start]);
        const int m = 2 * static_cast<int>(f.size());
        std::vector<double> a(static_cast<std::size_t>(m) * m, 0.0), b(static_cast<std::size_t>(m), 0.0);
        std::vector<double> basis(static_cast<std::size_t>(m));
        const auto bas = [&](std::size_t i) {
            const double t = (static_cast<double>(i) - 0.5 * n) / rate;
            for (std::size_t j = 0; j < f.size(); ++j)
            {
                basis[2 * j] = std::cos(2.0 * kPi * f[j] * t);
                basis[2 * j + 1] = std::sin(2.0 * kPi * f[j] * t);
            }
        };
        for (std::size_t i = 0; i < n; ++i)
        {
            bas(i);
            const double x = signal[from + i];
            for (int p = 0; p < m; ++p)
            {
                b[static_cast<std::size_t>(p)] += w[i] * basis[static_cast<std::size_t>(p)] * x;
                for (int q = 0; q < m; ++q) a[static_cast<std::size_t>(p * m + q)] += w[i] * basis[static_cast<std::size_t>(p)] * basis[static_cast<std::size_t>(q)];
            }
        }
        const bool good = m > 0 && solve(a, b, m);
        for (std::size_t i = 0; i < n; ++i)
        {
            double fit = 0.0;
            if (good)
            {
                bas(i);
                for (int p = 0; p < m; ++p) fit += b[static_cast<std::size_t>(p)] * basis[static_cast<std::size_t>(p)];
            }
            const double x = signal[from + i];
            ePer += w[i] * fit * fit;
            eRest += w[i] * (x - fit) * (x - fit);
        }
    }
    r.periodicDb = 10.0 * std::log10(std::max(1e-300, ePer));
    r.restDb = 10.0 * std::log10(std::max(1e-300, eRest));
    r.distanceDb = r.periodicDb - r.restDb;
    return r;
}

double attackTransient(std::span<const double> signal, int rate)
{
    double sp = 0.0;
    for (const double x : signal) sp = std::max(sp, std::abs(x));
    if (sp <= 0.0) return 0.0;
    std::size_t onset = 0;
    while (onset < signal.size() && std::abs(signal[onset]) <= 0.01 * sp) ++onset;
    const auto n = static_cast<std::size_t>(0.01 * rate);
    std::vector<double> level;
    for (std::size_t from = onset; from + n <= signal.size(); from += n)
    {
        double s = 0.0;
        for (std::size_t i = 0; i < n; ++i) s += signal[from + i] * signal[from + i];
        level.push_back(10.0 * std::log10(std::max(1e-300, s / n)));
    }
    if (level.size() < 4) return 0.0;
    std::vector<double> second(level.begin() + static_cast<std::ptrdiff_t>(level.size() / 2), level.end());
    std::nth_element(second.begin(), second.begin() + static_cast<std::ptrdiff_t>(second.size() / 2), second.end());
    const double held = second[second.size() / 2];
    for (std::size_t i = 0; i < level.size(); ++i)
        if (level[i] >= held - 3.0) return (static_cast<double>(i) + 0.5) * 0.01;
    return static_cast<double>(level.size()) * 0.01;
}

Bands bandsOverTime(std::span<const double> signal, int rate, const Fft& fft, double windowS, double stepS)
{
    Bands b;
    b.stepS = stepS;
    b.centers = thirdOctaveCenters();
    const auto n = static_cast<std::size_t>(std::llround(windowS * rate));
    const std::size_t nfft = powerOfTwoFrom(n);
    const auto step = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(stepS * rate)));
    const std::vector<double> w = hann(n);
    std::vector<double> z(nfft);
    std::vector<std::complex<double>> s(nfft / 2 + 1);
    for (std::size_t from = 0; from + n <= signal.size(); from += step)
    {
        std::fill(z.begin(), z.end(), 0.0);
        for (std::size_t i = 0; i < n; ++i) z[i] = signal[from + i] * w[i];
        fft.forward(z, s);
        std::vector<double> level(b.centers.size(), 0.0);
        double a = 0.0, e = 0.0;
        for (std::size_t k = 1; k < s.size(); ++k)
        {
            const double f = k * static_cast<double>(rate) / nfft;
            const double p = std::norm(s[k]);
            a += f * p;
            e += p;
            for (std::size_t j = 0; j < b.centers.size(); ++j)
                if (f >= b.centers[j] * std::pow(2.0, -1.0 / 6.0) && f < b.centers[j] * std::pow(2.0, 1.0 / 6.0)) level[j] += p;
        }
        for (double& p : level) p = 10.0 * std::log10(std::max(1e-300, p));
        b.levelDb.push_back(level);
        b.centroidHz.push_back(e > 0.0 ? a / e : 0.0);
    }
    return b;
}

std::vector<double> glide(const Tracking& v, double toS)
{
    // the track with the largest peak that starts within the first three frames
    const Track* best = nullptr;
    double peak = -1e300;
    for (const Track& s : v.lanes)
    {
        if (s.start > 2) continue;
        const double m = *std::max_element(s.levelDb.begin(), s.levelDb.end());
        if (m > peak)
        {
            peak = m;
            best = &s;
        }
    }
    std::vector<double> f;
    if (best == nullptr) return f;
    const auto to = static_cast<std::size_t>(toS / v.stepS);
    for (std::size_t i = 0; i < best->hz.size() && best->start + i <= to; ++i) f.push_back(best->hz[i]);
    return f;
}

std::vector<double> amplitudesAt(std::span<const double> signal, int rate, double hz, const std::vector<double>& timesS, double windowS)
{
    std::vector<double> db;
    const auto n = static_cast<std::size_t>(std::llround(windowS * rate));
    const std::vector<double> w = hann(n);
    double wSum = 0.0;
    for (const double x : w) wSum += x;
    for (const double t : timesS)
    {
        const auto center = static_cast<std::ptrdiff_t>(std::llround(t * rate));
        const std::ptrdiff_t from = center - static_cast<std::ptrdiff_t>(n / 2);
        std::complex<double> s(0.0, 0.0);
        for (std::size_t i = 0; i < n; ++i)
        {
            const std::ptrdiff_t j = from + static_cast<std::ptrdiff_t>(i);
            if (j < 0 || j >= static_cast<std::ptrdiff_t>(signal.size())) continue;
            s += w[i] * signal[static_cast<std::size_t>(j)] * std::exp(std::complex<double>(0.0, -2.0 * kPi * hz * static_cast<double>(j) / rate));
        }
        db.push_back(20.0 * std::log10(std::max(1e-300, 2.0 * std::abs(s) / wSum)));
    }
    return db;
}

}  // namespace lumi::measure
