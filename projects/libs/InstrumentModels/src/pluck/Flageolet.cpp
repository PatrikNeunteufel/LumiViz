/**
 * @file Flageolet.cpp
 * @brief The remainder of a flageolet at the bridge point (34k-8d-2, ZG5 a) — see header
 */
#include "InstrumentModels/pluck/Flageolet.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>

namespace lumi::core_models::pluck
{

namespace
{
using cplx = std::complex<double>;
constexpr double kPi = std::numbers::pi;
constexpr cplx kI{0.0, 1.0};

/// The chain from the bridge to the end (see header): (E, g) for points (place, impedance) and forces (place, force).
std::pair<cplx, cplx> chain(cplx k, cplx z, double L, const std::vector<std::pair<double, cplx>>& points,
                            const std::vector<std::pair<double, cplx>>& forces)
{
    struct Position
    {
        double x;
        bool point;
        cplx q;
    };
    std::vector<Position> positions;
    for (const auto& [x, q] : points) positions.push_back({x, true, q});
    for (const auto& [x, q] : forces) positions.push_back({x, false, q});
    std::stable_sort(positions.begin(), positions.end(), [](const Position& a, const Position& b) { return a.x < b.x; });
    cplx a00 = 1.0, a01 = 1.0, a10 = z, a11 = -z, b0 = 0.0, b1 = 0.0;
    const auto piece = [&](double l) {
        const cplx c = std::cos(k * l), s = std::sin(k * l);
        const cplx n00 = c * a00 - kI * s / z * a10, n10 = -kI * z * s * a00 + c * a10;
        const cplx n01 = c * a01 - kI * s / z * a11, n11 = -kI * z * s * a01 + c * a11;
        const cplx m0 = c * b0 - kI * s / z * b1, m1 = -kI * z * s * b0 + c * b1;
        a00 = n00, a10 = n10, a01 = n01, a11 = n11, b0 = m0, b1 = m1;
    };
    double place = 0.0;
    for (const Position& s : positions)
    {
        piece(s.x - place);
        place = s.x;
        if (s.point)
        {
            a10 -= s.q * a00;
            a11 -= s.q * a01;
            b1 -= s.q * b0;
        }
        else
            b1 += s.q;
    }
    piece(L - place);
    return {a00 / a01, -b0 / a01};
}
}  // namespace

std::vector<double> flageoletResidual(const roundtrip::StringValues& stringIndex, double length, const PluckSpec& pluck, double touch, const Bridge* bridge,
                                   const Bridge::Point* point, double preRoll)
{
    if (pluck.partial < 2) return {};
    const std::size_t n = kResidualLength;
    const double rate = kCoreRate;
    const double s0 = 8.0 * rate / static_cast<double>(n);
    const double wc = 2.0 * kPi * kResidualHighPassHz;
    const double T = stringIndex.tension, m = stringIndex.mass, L = length, xp = pluck.place, d = pluck.displacement;
    const double zLongWave = std::sqrt(T * m);
    const double xFinger = L - L / pluck.partial;
    const std::vector<std::pair<double, double>> images = flageoletImages(xp, L, pluck.partial);

    // the source filter (tilt per velocity level and band limit, causal) on this line: its response is available at the
    // rate of the loop, the same duration with kOversampling times as many values gives the same grid
    std::vector<cplx> filter(n / 2 + 1);
    {
        const std::shared_ptr<const std::vector<double>> h = causalSourceFilter(pluck.tilt * pluck.tiltPerLevel);
        const std::size_t nh = n * kOversampling;
        std::vector<double> damped(nh);
        for (std::size_t t = 0; t < nh; ++t) damped[t] = (*h)[t] * std::exp(-s0 * static_cast<double>(t) / kLoopRate);
        std::vector<cplx> fine(nh / 2 + 1);
        fft().forward(damped, fine);
        std::copy(fine.begin(), fine.begin() + static_cast<std::ptrdiff_t>(filter.size()), filter.begin());
    }
    // the modes at the point per direction and the damper (only vertical, with sp = pp = 0), as arrays: Y = i ω Σ e e /
    // D with D = ω_n² − ω² + i η ω_n ω — the numerator is common to all, per mode 1 / D remains, computed in real numbers
    std::vector<double> wn2, etaWn, ss, sp, pp;
    const auto mode = [&](double hz, double eta, double s, double p, double q) {
        const double w = 2.0 * kPi * hz;
        wn2.push_back(w * w);
        etaWn.push_back(eta * w);
        ss.push_back(s);
        sp.push_back(p);
        pp.push_back(q);
    };
    if (bridge != nullptr && point != nullptr)
    {
        for (std::size_t i = 0; i < bridge->modes.size() && i < point->shape.size(); ++i)
        {
            const Bridge::Mode& mo = bridge->modes[i];
            const double a = mo.angleDegrees * kPi / 180.0, es = point->shape[i] * std::cos(a), ep = point->shape[i] * std::sin(a);
            mode(mo.hz, mo.loss, es * es, es * ep, ep * ep);
        }
        const Damper damper = damperAt(bridge->density, point->spread);
        for (std::size_t j = 0; j < kDamperCenters.size(); ++j)
            if (damper.weights[j] > 0.0) mode(kDamperCenters[j], kDamperLoss, damper.weights[j], 0.0, 0.0);
    }
    const std::size_t M = wn2.size();
    std::vector<std::pair<double, cplx>> forces(images.size() + 1);

    const std::shared_ptr<const roundtrip::CausalLossOnStraightLine> loss = roundtrip::causalLossOn(stringIndex, s0);
    const roundtrip::CausallyFitted fitted = roundtrip::causallyFitted(stringIndex, L);
    const double angle = pluck.angleDegrees * kPi / 180.0;
    std::vector<cplx> spectrum(n / 2 + 1, cplx{0.0});
    for (std::size_t q = 0; q < spectrum.size(); ++q)  // also q = 0: on the line ω = −i s₀, not zero
    {
        const cplx w(2.0 * kPi * static_cast<double>(q) * rate / static_cast<double>(n), -s0);
        const Wave wl = waveAt(stringIndex, w, *loss, fitted);
        const cplx x = wl.stiffness;
        const cplx zChain = wl.z0 * (1.0 + x);
        const cplx zr = wl.z0 * (1.0 + x) * (1.0 + x) / (1.0 + 2.0 * x);                       // ZI1 a, `stegimpedanz`
        const cplx zs = zr + kI * wl.z0 * std::pow(x, 1.5) * std::sqrt(1.0 + x) / (1.0 + 2.0 * x);
        // the pluck force at the pluck point like the source (force step, finger width, source filter), minus its images
        const cplx arg = w * pluck.width / std::sqrt(T / m);
        const cplx f = -(T * d * L / (xp * (L - xp))) / (kI * w) * std::exp(-(arg * arg)) * filter[q];
        forces[0] = {xp, f};
        for (std::size_t b = 0; b < images.size(); ++b) forces[b + 1] = {images[b].first, -images[b].second * f};
        const auto [E, g] = chain(wl.k, zChain, L, {{xFinger, touch * zLongWave}}, forces);
        // Y at the point (2 × 2: vertical, parallel); with ω = a − i s₀: −ω² = s₀² − a² + 2 i a s₀, i η ω_n ω = η ω_n
        // s₀ + i η ω_n a
        const double wa = w.real(), ws = -w.imag();
        double sr = 0.0, si = 0.0, pr = 0.0, pi = 0.0, qr = 0.0, qi = 0.0;
        for (std::size_t j = 0; j < M; ++j)
        {
            const double dr = wn2[j] + ws * ws - wa * wa + etaWn[j] * ws, di = 2.0 * wa * ws + etaWn[j] * wa;
            const double h = 1.0 / (dr * dr + di * di), cr = dr * h, ci = -di * h;  // 1 / D
            sr += ss[j] * cr, si += ss[j] * ci;
            pr += sp[j] * cr, pi += sp[j] * ci;
            qr += pp[j] * cr, qi += pp[j] * ci;
        }
        const cplx iw = kI * w;
        const cplx yss = iw * cplx(sr, si), ysp = iw * cplx(pr, pi), ypp = iw * cplx(qr, qi);
        // M = (I + Y Z)⁻¹ 2 Y Z_r
        const cplx a00 = 1.0 + yss * zs, a01 = ysp * zs, a10 = ysp * zs, a11 = 1.0 + ypp * zs;
        const cplx det = a00 * a11 - a01 * a10;
        const cplx r00 = 2.0 * zr * yss, r01 = 2.0 * zr * ysp, r10 = 2.0 * zr * ysp, r11 = 2.0 * zr * ypp;
        const cplx m00 = (a11 * r00 - a01 * r10) / det, m01 = (a11 * r01 - a01 * r11) / det;
        const cplx m10 = (a00 * r10 - a10 * r00) / det, m11 = (a00 * r11 - a10 * r01) / det;
        // v⁺ = (I + E (M − I))⁻¹ g (cos, sin)
        const cplx s00 = 1.0 + E * (m00 - 1.0), s01 = E * m01, s10 = E * m10, s11 = 1.0 + E * (m11 - 1.0);
        const cplx ds = s00 * s11 - s01 * s10;
        const cplx g0 = g * std::cos(angle), g1 = g * std::sin(angle);
        const cplx v0 = (s11 * g0 - s01 * g1) / ds, v1 = (s00 * g1 - s10 * g0) / ds;
        const cplx F = 2.0 * zr * v0 - zs * (m00 * v0 + m01 * v1);  // vertical
        const cplx hp = (kI * w) * (kI * w) / ((kI * w + wc) * (kI * w + wc));
        spectrum[q] = F * hp * std::exp(-kI * w * preRoll);
    }
    std::vector<double> time(n);
    fft().backward(spectrum, time);
    const auto frames = std::min(n, static_cast<std::size_t>(std::llround(kResidualDuration * kCoreRate)));
    std::vector<double> rest(frames, 0.0);
    for (std::size_t t = 0; t < frames; ++t) rest[t] = time[t] * rate * std::exp(s0 * static_cast<double>(t) / rate);
    // the end without a jump: the last `kResidualFadeOut` seconds with a half cosine (the remainder there is ≤ −54 dB,
    // S235)
    const auto fade = std::min(frames, static_cast<std::size_t>(std::llround(kResidualFadeOut * kCoreRate)));
    for (std::size_t i = 0; i < fade; ++i)
        rest[frames - fade + i] *= 0.5 * (1.0 + std::cos(kPi * static_cast<double>(i + 1) / static_cast<double>(fade)));
    return rest;
}

}  // namespace lumi::core_models::pluck
