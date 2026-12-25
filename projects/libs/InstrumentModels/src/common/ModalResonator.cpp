/**
 * @file ModalResonator.cpp
 * @brief Common: the modal resonator (derivation in the header of `ModalResonator.hpp`)
 */
#include "InstrumentModels/common/ModalResonator.hpp"

#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;

/// n × n complex, Gauss with column pivoting (row by row).
///
/// Not inlined under MSVC (S270): inlined into `polesFromTransfer` the matrix carries entries with a constant
/// imaginary part 0 (column (1, 0)); the optimizer then sees the branch "divisor zero" in `<complex>` as reachable and
/// warns C4723. At runtime the pivot is never zero (it is the number of points, at least 7). The path computes the same.
#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noinline)
#endif
std::vector<Complex> solveComplex(std::vector<Complex> a, std::vector<Complex> r, std::size_t n)
{
    for (std::size_t s = 0; s < n; ++s)
    {
        std::size_t p = s;
        for (std::size_t i = s + 1; i < n; ++i)
            if (std::abs(a[i * n + s]) > std::abs(a[p * n + s])) p = i;
        if (p != s)
        {
            for (std::size_t j = 0; j < n; ++j) std::swap(a[s * n + j], a[p * n + j]);
            std::swap(r[s], r[p]);
        }
        for (std::size_t i = s + 1; i < n; ++i)
        {
            const Complex f = a[i * n + s] / a[s * n + s];
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            r[i] -= f * r[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        Complex x = r[s];
        for (std::size_t j = s + 1; j < n; ++j) x -= a[s * n + j] * r[j];
        r[s] = x / a[s * n + s];
    }
    return r;
}

/// n × n real, Gauss with column pivoting (row by row).
std::vector<double> solveReal(std::vector<double> a, std::vector<double> r, std::size_t n)
{
    for (std::size_t s = 0; s < n; ++s)
    {
        std::size_t p = s;
        for (std::size_t i = s + 1; i < n; ++i)
            if (std::abs(a[i * n + s]) > std::abs(a[p * n + s])) p = i;
        if (p != s)
        {
            for (std::size_t j = 0; j < n; ++j) std::swap(a[s * n + j], a[p * n + j]);
            std::swap(r[s], r[p]);
        }
        for (std::size_t i = s + 1; i < n; ++i)
        {
            const double f = a[i * n + s] / a[s * n + s];
            if (f == 0.0) continue;
            for (std::size_t j = s; j < n; ++j) a[i * n + j] -= f * a[s * n + j];
            r[i] -= f * r[s];
        }
    }
    for (std::size_t s = n; s-- > 0;)
    {
        double x = r[s];
        for (std::size_t j = s + 1; j < n; ++j) x -= a[s * n + j] * r[j];
        r[s] = x / a[s * n + s];
    }
    return r;
}

/// f(x_k) for all k, on threads (each position computes on its own; the result does not depend on the number of threads).
std::vector<Complex> valuesOn(const std::function<Complex(double)>& f, const std::vector<double>& x)
{
    std::vector<Complex> y(x.size());
    constexpr std::size_t piece = 128;
    parallelPer((x.size() + piece - 1) / piece, [&](std::size_t b) {
        for (std::size_t k = b * piece; k < std::min(x.size(), (b + 1) * piece); ++k) y[k] = f(x[k]);
    });
    return y;
}

/// The normal equations M·x = r (only the upper triangle of M) over `points` rows of the least-squares calculation;
/// `row(q, z)` fills the weighted row of point q and returns the weighted right-hand side. On threads per block of
/// rows of M: each element is summed by one thread over the points in the same order — bit for bit as when run
/// sequentially, for any number of threads.
void normalEquations(std::size_t points, std::size_t u, const std::function<Complex(std::size_t, std::vector<Complex>&)>& row,
                       std::vector<double>& m, std::vector<double>& r)
{
    m.assign(u * u, 0.0);
    r.assign(u, 0.0);
    // Blocks of equal work in the upper triangle (row i has u − i elements)
    constexpr std::size_t blocks = 24;
    std::vector<std::size_t> limit{0};
    const double total = 0.5 * static_cast<double>(u) * static_cast<double>(u + 1);
    double sum = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        sum += static_cast<double>(u - i);
        if (sum >= total * static_cast<double>(limit.size()) / blocks && limit.size() < blocks) limit.push_back(i + 1);
    }
    if (limit.back() != u) limit.push_back(u);
    parallelPer(limit.size() - 1, [&](std::size_t b) {
        const std::size_t i0 = limit[b], i1 = limit[b + 1];
        std::vector<Complex> z(u);
        for (std::size_t q = 0; q < points; ++q)
        {
            const Complex right = row(q, z);
            for (std::size_t i = i0; i < i1; ++i)
            {
                r[i] += z[i].real() * right.real() + z[i].imag() * right.imag();
                const double ar = z[i].real(), ai = z[i].imag();
                double* zm = m.data() + i * u;
                for (std::size_t j = i; j < u; ++j) zm[j] += ar * z[j].real() + ai * z[j].imag();
            }
        }
    });
}

}  // namespace

Complex transferToEnd(const Bore& b, double hz, const Air& air)
{
    const ChainMatrix km = chainMatrix(b, hz, air);
    return 1.0 / (km.c * terminationImpedance(b, hz, air) + km.d);
}

std::vector<TransferPole> polesFromTransfer(const Bore& b, double toHz, double gridHz, const Air& air)
{
    constexpr double from = 15.0;
    std::vector<double> grid;
    for (double f = from; f <= toHz + 40.0; f += gridHz) grid.push_back(f);
    const std::vector<Complex> h = valuesOn([&](double f) { return transferToEnd(b, f, air); }, grid);
    std::vector<std::size_t> peaks;
    for (std::size_t i = 1; i + 1 < h.size(); ++i)
        if (std::abs(h[i]) > std::abs(h[i - 1]) && std::abs(h[i]) >= std::abs(h[i + 1])) peaks.push_back(i);
    std::vector<TransferPole> pole;
    for (std::size_t k = 0; k < peaks.size(); ++k)
    {
        const std::size_t i = peaks[k];
        const double f0 = from + static_cast<double>(i) * gridHz;
        if (f0 > toHz) break;
        double neighbor = 1e9;
        if (k > 0) neighbor = std::min(neighbor, static_cast<double>(i - peaks[k - 1]) * gridHz);
        if (k + 1 < peaks.size()) neighbor = std::min(neighbor, static_cast<double>(peaks[k + 1] - i) * gridHz);
        const double half = std::min(12.0, 0.35 * neighbor);
        const auto w = static_cast<std::size_t>(std::max(3.0, half / gridHz));
        const std::size_t a = i > w ? i - w : 0, e = std::min(h.size() - 1, i + w);
        // H·s = p·H + q + c·s  (s relative to the angular frequency of the peak)
        const double w0 = 2.0 * kPi * f0;
        std::vector<Complex> m(9, Complex(0.0, 0.0)), r(3, Complex(0.0, 0.0));
        for (std::size_t j = a; j <= e; ++j)
        {
            const Complex s(0.0, (from + static_cast<double>(j) * gridHz) / f0);
            const Complex row[3] = {h[j], Complex(1.0, 0.0), s};
            const Complex right = h[j] * s;
            for (int x = 0; x < 3; ++x)
            {
                r[static_cast<std::size_t>(x)] += std::conj(row[x]) * right;
                for (int y = 0; y < 3; ++y) m[static_cast<std::size_t>(x * 3 + y)] += std::conj(row[x]) * row[y];
            }
        }
        const std::vector<Complex> x = solveComplex(m, r, 3);
        TransferPole p;
        p.s = x[0] * w0;
        p.hz = std::abs(p.s) / (2.0 * kPi);
        p.q = -std::abs(p.s) / (2.0 * p.s.real());
        if (p.s.real() < 0.0 && p.hz > 0.5 * f0 && p.hz < 1.5 * f0) pole.push_back(p);
    }
    return pole;
}

Complex ModeSum::at(double hz) const
{
    const Complex z = std::exp(Complex(0.0, -2.0 * kPi * hz / rate));
    Complex s(0.0, 0.0);
    for (std::size_t n = 0; n < pol.size(); ++n) s += weight[n] / (1.0 - pol[n] * z) + std::conj(weight[n]) / (1.0 - std::conj(pol[n]) * z);
    return s / static_cast<double>(rate);
}

double ModeSum::passThrough() const
{
    double d = 0.0;
    for (const Complex& g : weight) d += 2.0 * g.real();
    return d / rate;
}

ModeSum fitResiduals(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target, double fromHz, double toHz,
                         int rate, double stepHz)
{
    const std::size_t n = pole.size(), u = 2 * n;
    ModeSum ms;
    ms.rate = rate;
    for (const TransferPole& p : pole) ms.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    std::vector<double> positions;
    for (double f = fromHz; f <= toHz; f += stepHz) positions.push_back(f);
    const std::vector<Complex> t = valuesOn(target, positions);
    std::vector<double> m, r;
    normalEquations(positions.size(), u,
                      [&](std::size_t q, std::vector<Complex>& row) {
                          const double w = 1.0 / std::abs(t[q]);
                          const Complex z = std::exp(Complex(0.0, -2.0 * kPi * positions[q] / rate));
                          for (std::size_t i = 0; i < n; ++i)
                          {
                              const Complex x = 1.0 / (1.0 - ms.pol[i] * z) / static_cast<double>(rate);
                              const Complex y = 1.0 / (1.0 - std::conj(ms.pol[i]) * z) / static_cast<double>(rate);
                              row[2 * i] = (x + y) * w;                          // Real part of the weight
                              row[2 * i + 1] = Complex(0.0, 1.0) * (x - y) * w;  // Imaginary part
                          }
                          return t[q] * w;
                      },
                      m, r);
    double lane = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        lane += m[i * u + i];
        for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
    }
    for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * lane / static_cast<double>(u);
    const std::vector<double> x = solveReal(m, r, u);
    for (std::size_t i = 0; i < n; ++i) ms.weight.emplace_back(x[2 * i], x[2 * i + 1]);
    return ms;
}

double meanRealPart(const std::function<Complex(double)>& target, double fromHz, double toHz, double stepHz)
{
    double sum = 0.0;
    int n = 0;
    for (double f = fromHz; f <= toHz; f += stepHz, ++n) sum += target(f).real();
    return n > 0 ? sum / n : 0.0;
}

ModeSum highPassAboveBand(double k, double fcHz, int rate)
{
    const double wc = 2.0 * kPi * fcHz;
    ModeSum h;
    h.rate = rate;
    // K − K·ω_c/(s + ω_c): K without memory (pole 0, Δt·2·Re g = K) and one real pole, impulse-invariant
    h.pol = {Complex(0.0, 0.0), Complex(std::exp(-wc / rate), 0.0)};
    h.weight = {Complex(0.5 * k * rate, 0.0), Complex(-0.5 * k * wc, 0.0)};
    return h;
}

ModeSum fitResidualsWithHighPass(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target, double fromHz,
                                    double toHz, int rate, double remainderOhm, double fcHz, double* kOut)
{
    double k = remainderOhm;
    ModeSum m;
    for (int i = 0; i < 4; ++i)
    {
        const ModeSum h = highPassAboveBand(k, fcHz, rate);
        m = fitResiduals(pole, [&](double f) { return target(f) - h.at(f); }, fromHz, toHz, rate);
        m.pol.insert(m.pol.end(), h.pol.begin(), h.pol.end());
        m.weight.insert(m.weight.end(), h.weight.begin(), h.weight.end());
        if (i == 3) break;
        // adjust K so that Re Z_d above the band (200 Hz above the last pole up to 20 kHz) is `remainderOhm` on average
        k += remainderOhm - meanRealPart([&](double f) { return m.at(f); }, toHz + 200.0, 20000.0);
    }
    if (kOut) *kOut = k;
    return m;
}

double smallestRealPart(const ModeSum& m, double fromHz, double toHz, double stepHz, double* where)
{
    double smallest = 1e300;
    for (double f = fromHz; f <= toHz; f += stepHz)
    {
        const double r = m.at(f).real();
        if (r < smallest)
        {
            smallest = r;
            if (where) *where = f;
        }
    }
    return smallest;
}

namespace
{

/// The weight of the bank in the resonator: residue times pole (the pressure from the past is Σ 2·Re(g·p·z)).
std::vector<Complex> weightTimesPole(const ModeSum& m)
{
    std::vector<Complex> g(m.pol.size());
    for (std::size_t n = 0; n < g.size(); ++n) g[n] = m.weight[n] * m.pol[n];
    return g;
}

}  // namespace

ModalCore::ModalCore(const ModeSum& m) : m_bank(m.pol, weightTimesPole(m)), m_dt(1.0 / m.rate), m_passThrough(m.passThrough())
{
}

void ModalCore::after(double flow)
{
    m_before = m_bank.step(flow * m_dt);
}

RadiationPerFlow::RadiationPerFlow(const Bore& b, int rate, const Air& air)
    : m_bore(b), m_air(air), m_rate(rate), m_factor(radiationFactor(b, rate, kFixedFft, air))
{
}

Complex RadiationPerFlow::operator()(double hz) const
{
    const double x = std::clamp(hz * static_cast<double>(kFixedFft) / m_rate, 0.0, static_cast<double>(kFixedFft / 2) - 1e-9);
    const auto k = static_cast<std::size_t>(x);
    const Complex factor = m_factor[k] + (x - static_cast<double>(k)) * (m_factor[k + 1] - m_factor[k]);
    return Complex(0.0, 2.0 * kPi * hz) * m_air.density / (4.0 * kPi) * transferToEnd(m_bore, hz, m_air) * factor;
}

Complex OutputFilter::at(double hz) const
{
    Complex s = bank.pol.empty() ? Complex(0.0, 0.0) : bank.at(hz);
    const double w = 2.0 * kPi * hz / bank.rate;
    for (std::size_t j = 0; j < fir.size(); ++j) s += fir[j] * Complex(std::cos(w * static_cast<double>(j)), -std::sin(w * static_cast<double>(j)));
    return s;
}

OutputFilter fitOutput(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target, std::size_t firTaps, int rate,
                            double toHz)
{
    const std::size_t np = pole.size(), u = 2 * np + firTaps;
    OutputFilter a;
    a.bank.rate = rate;
    for (const TransferPole& p : pole) a.bank.pol.push_back(std::exp(p.s / static_cast<double>(rate)));
    // Normal equations (only the upper triangle)
    std::vector<double> positions, weights;
    for (double f = 30.0; f < std::min(2000.0, toHz); f += 1.0)
    {
        positions.push_back(f);
        weights.push_back(1.0);
    }
    for (double f = 2000.0; f <= toHz; f += 5.0)
    {
        positions.push_back(f);
        weights.push_back(std::sqrt(5.0));
    }
    const std::vector<Complex> t = valuesOn(target, positions);
    std::vector<double> m, r;
    normalEquations(positions.size(), u,
                      [&](std::size_t q, std::vector<Complex>& row) {
                          const double w = weights[q] / std::abs(t[q]);
                          const Complex z = std::exp(Complex(0.0, -2.0 * kPi * positions[q] / rate));
                          for (std::size_t i = 0; i < np; ++i)
                          {
                              const Complex x = 1.0 / (1.0 - a.bank.pol[i] * z) / static_cast<double>(rate);
                              const Complex y = 1.0 / (1.0 - std::conj(a.bank.pol[i]) * z) / static_cast<double>(rate);
                              row[2 * i] = (x + y) * w;
                              row[2 * i + 1] = Complex(0.0, 1.0) * (x - y) * w;
                          }
                          Complex zk(1.0, 0.0);
                          for (std::size_t j = 0; j < firTaps; ++j)
                          {
                              row[2 * np + j] = zk * w;
                              zk *= z;
                          }
                          return t[q] * w;
                      },
                      m, r);
    double lane = 0.0;
    for (std::size_t i = 0; i < u; ++i)
    {
        lane += m[i * u + i];
        for (std::size_t j = 0; j < i; ++j) m[i * u + j] = m[j * u + i];
    }
    for (std::size_t i = 0; i < u; ++i) m[i * u + i] += 1e-12 * lane / static_cast<double>(u);
    // Cholesky (symmetric positive), lower triangle, left-looking: L[i][j] = (M[i][j] − Σ_{k<j} L[i][k]·L[j][k]) / L[j][j].
    // Per block of columns first its rows one after another, then the rows below on threads — each element with
    // the same formula and order, bit for bit as when run sequentially.
    const auto element = [&](std::size_t i, std::size_t j) {
        double s = m[i * u + j];
        const double* li = m.data() + i * u;
        const double* lj = m.data() + j * u;
        for (std::size_t k = 0; k < j; ++k) s -= li[k] * lj[k];
        return s;
    };
    constexpr std::size_t block = 64;
    for (std::size_t j0 = 0; j0 < u; j0 += block)
    {
        const std::size_t j1 = std::min(u, j0 + block);
        for (std::size_t j = j0; j < j1; ++j)
        {
            const double d = std::sqrt(std::max(element(j, j), 1e-300));
            m[j * u + j] = d;
            for (std::size_t i = j + 1; i < j1; ++i) m[i * u + j] = element(i, j) / d;
        }
        if (j1 < u)
        {
            constexpr std::size_t piece = 16;
            parallelPer((u - j1 + piece - 1) / piece, [&](std::size_t b) {
                for (std::size_t i = j1 + b * piece; i < std::min(u, j1 + (b + 1) * piece); ++i)
                    for (std::size_t j = j0; j < j1; ++j) m[i * u + j] = element(i, j) / m[j * u + j];
            });
        }
    }
    std::vector<double> x(r);
    for (std::size_t i = 0; i < u; ++i)
    {
        for (std::size_t k = 0; k < i; ++k) x[i] -= m[i * u + k] * x[k];
        x[i] /= m[i * u + i];
    }
    for (std::size_t i = u; i-- > 0;)
    {
        for (std::size_t k = i + 1; k < u; ++k) x[i] -= m[k * u + i] * x[k];
        x[i] /= m[i * u + i];
    }
    for (std::size_t i = 0; i < np; ++i) a.bank.weight.emplace_back(x[2 * i], x[2 * i + 1]);
    a.fir.assign(x.begin() + static_cast<std::ptrdiff_t>(2 * np), x.end());
    return a;
}

TubeOutput::TubeOutput(const OutputFilter& f)
    : m_bank(f.bank.pol, f.bank.weight),
      m_fir(f.fir),
      m_flow(f.fir.size()),
      m_dt(1.0 / f.bank.rate)
{
}

double TubeOutput::step(double flow)
{
    const double s = m_bank.step(flow * m_dt);
    m_flow.push(flow);
    return s + dotProduct(m_fir.data(), m_flow.data(), m_fir.size());
}

}  // namespace lumi::core_models
