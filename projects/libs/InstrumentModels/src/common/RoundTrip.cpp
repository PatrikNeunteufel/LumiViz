/**
 * @file Umlauf.cpp
 * @brief InstrumentModels, gemeinsam: der Umlauf der Saite und sein Filter (UL3 a, UL3-1 a; 34k-7c)
 */
#include "InstrumentModels/common/RoundTrip.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <mutex>
#include <cmath>
#include <numbers>

namespace lumi::core_models::roundtrip
{

namespace
{
constexpr double kPi = std::numbers::pi;

double binom(int n, int k)
{
    double c = 1.0;
    for (int i = 1; i <= k; ++i) c = c * (n - k + i) / i;
    return c;
}
}  // namespace

std::complex<double> wavenumberLossless(double T, double m, double EI, std::complex<double> w)
{
    return EI > 0.0 ? std::sqrt((-T + std::sqrt(T * T + 4.0 * EI * m * w * w)) / (2.0 * EI)) : w * std::sqrt(m / T);
}

double CausalLoss::at(double omega) const
{
    if (dk.empty()) return 0.0;
    const double x = std::abs(omega) / (2.0 * kPi) / step;
    const auto i = static_cast<std::size_t>(std::floor(x));
    if (i + 1 >= dk.size()) return dk.back();
    const double t = x - static_cast<double>(i);
    return dk[i] + t * (dk[i + 1] - dk[i]);
}

namespace
{
/// Im k ohne Dispersion auf der reellen Achse (ω mindestens 2π · 1 Hz), sein reelles Cepstrum gefaltet (kausal).
std::vector<double> foldedCepstrum(const StringValues& s)
{
    const std::size_t N = kLossFine;
    const double df = kLossRate / static_cast<double>(N);
    std::vector<std::complex<double>> spectrum(N / 2 + 1);
    for (std::size_t j = 0; j < spectrum.size(); ++j)
        spectrum[j] = wavenumberWithoutDispersion(s, 2.0 * kPi * std::max(static_cast<double>(j) * df, 1.0)).imag();
    std::vector<double> c(N);
    core_models::fft().backward(spectrum, c);
    for (std::size_t q = 1; q < N / 2; ++q) c[q] *= 2.0;
    for (std::size_t q = N / 2 + 1; q < N; ++q) c[q] = 0.0;
    return c;
}

/// Rechnet den kausalen Verlust (siehe Kopf; `kausal_verlust` des Bezugs Schritt fuer Schritt).
CausalLoss computeCausal(const StringValues& s)
{
    const std::size_t N = kLossFine;
    const double df = kLossRate / static_cast<double>(N);
    std::vector<std::complex<double>> spectrum(N / 2 + 1);
    core_models::fft().forward(foldedCepstrum(s), spectrum);
    CausalLoss v;
    v.step = df * static_cast<double>(kLossStoreStride);
    v.dk.resize(spectrum.size() / kLossStoreStride + 1);
    for (std::size_t i = 0; i < v.dk.size(); ++i) v.dk[i] = -spectrum[std::min(i * kLossStoreStride, spectrum.size() - 1)].imag();

    return v;
}

/// Der kausale Verlust auf der Geraden ω − i s₀ (siehe Kopf; `kausal_verlust_auf` des Bezugs Schritt fuer Schritt).
CausalLossOnStraightLine computeOnLine(const StringValues& s, double s0)
{
    const std::size_t N = kLossFine;
    const double df = kLossRate / static_cast<double>(N);
    std::vector<double> c = foldedCepstrum(s);
    for (std::size_t q = 0; q < N; ++q) c[q] *= std::exp(-s0 * static_cast<double>(q) / kLossRate);
    std::vector<std::complex<double>> G(N / 2 + 1);
    core_models::fft().forward(c, G);
    CausalLossOnStraightLine v;
    v.s0 = s0;
    v.step = df * static_cast<double>(kLossStoreStride);
    v.value.resize(G.size() / kLossStoreStride + 1);
    for (std::size_t i = 0; i < v.value.size(); ++i) v.value[i] = std::complex<double>(0.0, 1.0) * G[std::min(i * kLossStoreStride, G.size() - 1)];
    return v;
}

struct Key
{
    std::array<double, 9> x;
    bool operator<(const Key& o) const { return x < o.x; }
};

Key keyOf(const StringValues& s, double length)
{
    return {{s.tension, s.mass, s.bendingStiffness, s.lossBending, s.lossInner, s.lossAir, s.diameter, s.density, length}};
}

/// Die Teiltoene ω_n des neuen Modells (2 L (Re k′ + Δk) = 2π n) mit 60 Halbierungen in [0,9 ; 1,1] ω_alt.
void renewPartials(const StringValues& s, double L, const CausalLoss& v, double pT, double pE, const std::vector<double>& old,
                  std::vector<double>& out)
{
    out.resize(old.size());
    for (std::size_t n = 0; n < old.size(); ++n)
    {
        const double targetPhase = kPi * static_cast<double>(n + 1);
        double lo = 0.9 * old[n], hi = 1.1 * old[n];
        for (int i = 0; i < 60; ++i)
        {
            const double m = 0.5 * (lo + hi);
            const double g = L * (wavenumberLossless(s.tension * pT, s.mass, s.bendingStiffness * pE, m).real() + v.at(m)) - targetPhase;
            (g < 0.0 ? lo : hi) = m;
        }
        out[n] = 0.5 * (lo + hi);
    }
}

/// Zug und Biegesteife je Saite und Laenge (siehe Kopf; `kausal_angepasst` des Bezugs Schritt fuer Schritt).
CausallyFitted computeFitted(const StringValues& s, double L)
{
    const std::shared_ptr<const CausalLoss> v = causalLoss(s);
    std::vector<double> old;
    for (int n = 1; n <= 30; ++n)
    {
        const double q = n * kPi / L;
        const double w = std::sqrt((s.tension * q * q + s.bendingStiffness * q * q * q * q) / s.mass);
        if (w > 2.0 * kPi * 20000.0) break;
        old.push_back(w);
    }
    CausallyFitted a;
    if (old.empty()) return a;
    const bool stiff = s.bendingStiffness > 0.0;
    std::vector<double> wn;
    const auto rest = [&](double pT, double pE, std::vector<double>& r) {
        renewPartials(s, L, *v, pT, pE, old, wn);
        r.resize(old.size());
        for (std::size_t n = 0; n < old.size(); ++n) r[n] = 1200.0 * std::log2(wn[n] / old[n]);
    };
    double p[2] = {1.0, 1.0};
    std::vector<double> r0, r1, r2;
    for (int it = 0; it < 30; ++it)
    {
        rest(p[0], p[1], r0);
        constexpr double h = 1e-7;
        rest(p[0] + h, p[1], r1);
        if (stiff) rest(p[0], p[1] + h, r2);
        double a11 = 0.0, a12 = 0.0, a22 = 0.0, b1 = 0.0, b2 = 0.0;
        for (std::size_t j = 0; j < r0.size(); ++j)
        {
            const double j1 = (r1[j] - r0[j]) / h, j2 = stiff ? (r2[j] - r0[j]) / h : 0.0;
            a11 += j1 * j1;
            a12 += j1 * j2;
            a22 += j2 * j2;
            b1 += j1 * r0[j];
            b2 += j2 * r0[j];
        }
        double d1 = 0.0, d2 = 0.0;
        const double det = a11 * a22 - a12 * a12;
        if (stiff && r0.size() > 1 && det > 0.0)
        {
            d1 = (a22 * b1 - a12 * b2) / det;
            d2 = (a11 * b2 - a12 * b1) / det;
        }
        else
            d1 = b1 / a11;
        p[0] -= d1;
        p[1] -= d2;
        if (std::abs(d1) < 1e-13 && std::abs(d2) < 1e-13) break;
    }
    a.tensionFactor = p[0];
    a.stiffnessFactor = p[1];
    rest(p[0], p[1], r0);
    for (double x : r0) a.restCent = std::max(a.restCent, std::abs(x));
    return a;
}
}  // namespace

std::shared_ptr<const CausalLoss> causalLoss(const StringValues& s)
{
    static std::mutex lock;
    static std::map<Key, std::shared_ptr<const CausalLoss>> remembered;
    const Key k = keyOf(s, 0.0);
    {
        const std::lock_guard<std::mutex> l(lock);
        if (const auto it = remembered.find(k); it != remembered.end()) return it->second;
    }
    auto v = std::make_shared<const CausalLoss>(computeCausal(s));
    const std::lock_guard<std::mutex> l(lock);
    return remembered.emplace(k, std::move(v)).first->second;
}

std::complex<double> CausalLossOnStraightLine::at(double omega) const
{
    if (value.empty()) return 0.0;
    const double x = std::abs(omega) / (2.0 * kPi) / step;
    const auto i = static_cast<std::size_t>(std::floor(x));
    if (i + 1 >= value.size()) return value.back();
    const double t = x - static_cast<double>(i);
    return value[i] + t * (value[i + 1] - value[i]);
}

std::shared_ptr<const CausalLossOnStraightLine> causalLossOn(const StringValues& s, double s0)
{
    static std::mutex lock;
    static std::map<Key, std::shared_ptr<const CausalLossOnStraightLine>> remembered;
    const Key k = keyOf(s, s0);
    {
        const std::lock_guard<std::mutex> l(lock);
        if (const auto it = remembered.find(k); it != remembered.end()) return it->second;
    }
    auto v = std::make_shared<const CausalLossOnStraightLine>(computeOnLine(s, s0));
    const std::lock_guard<std::mutex> l(lock);
    return remembered.emplace(k, std::move(v)).first->second;
}

CausallyFitted causallyFitted(const StringValues& s, double length)
{
    static std::mutex lock;
    static std::map<Key, CausallyFitted> remembered;
    const Key k = keyOf(s, length);
    {
        const std::lock_guard<std::mutex> l(lock);
        if (const auto it = remembered.find(k); it != remembered.end()) return it->second;
    }
    const CausallyFitted a = computeFitted(s, length);
    const std::lock_guard<std::mutex> l(lock);
    return remembered.emplace(k, a).first->second;
}

std::complex<double> wavenumber(const StringValues& s, double length, double omega)
{
    const std::shared_ptr<const CausalLoss> v = causalLoss(s);
    const CausallyFitted a = causallyFitted(s, length);
    const std::complex<double> old = wavenumberWithoutDispersion(s, omega);
    const double fresh = wavenumberLossless(s.tension * a.tensionFactor, s.mass, s.bendingStiffness * a.stiffnessFactor, omega).real() + v->at(omega);
    return {fresh, old.imag()};
}

std::complex<double> wavenumberWithoutDispersion(const StringValues& s, double omega)
{
    const double T = s.tension, m = s.mass, EI = s.bendingStiffness;
    const double k2 = EI > 0.0 ? (-T + std::sqrt(T * T + 4.0 * EI * m * omega * omega)) / (2.0 * EI) : omega * omega * m / T;
    const double bend = EI * s.lossBending * k2 / (T + EI * k2);
    double eta = 0.0;
    if (s.diameter > 0.0)
    {
        // Woodhouse & Lynch-Aird 2019 Gl. 11, 12, 14, 15; der Zuschlag (d + 0,2 mm) auf die Luft (Pruefstand S199)
        const double f = std::max(std::abs(omega) / (2.0 * kPi), 20.0);
        const double M = s.diameter / 4.0 * std::sqrt(2.0 * kPi * f / 1.5e-5);
        eta = (s.diameter * 1000.0 + 0.2) * 1.2 / s.density * (2.0 * std::sqrt(2.0) * M + 1.0) / (M * M) + bend;
    }
    else
        eta = T * (s.lossInner + s.lossAir / omega) / (T + EI * k2) + bend;
    return std::sqrt(k2) * std::complex<double>(1.0, -0.5 * eta);
}

RoundTripValue roundTripOfString(const StringValues& string, double length, double hz)
{
    const std::complex<double> k = wavenumber(string, length, 2.0 * kPi * hz);
    return {std::exp(2.0 * k.imag() * length), 2.0 * k.real() * length};
}

double chainDelay(const std::vector<Biquad>& chain, double w)
{
    double s = 0.0;
    for (const Biquad& q : chain)
    {
        const double r = q.radius, th = q.angle;
        s += 2.0 * w + 2.0 * std::atan2(r * std::sin(w - th), 1.0 - r * std::cos(w - th)) +
             2.0 * std::atan2(r * std::sin(w + th), 1.0 - r * std::cos(w + th));
    }
    return s;
}

std::complex<double> response(const std::vector<double>& b, const std::vector<double>& a, double w)
{
    std::complex<double> zb = 0.0, za = 0.0;
    for (std::size_t k = 0; k < b.size(); ++k) zb += b[k] * std::polar(1.0, -static_cast<double>(k) * w);
    for (std::size_t k = 0; k < a.size(); ++k) za += a[k] * std::polar(1.0, -static_cast<double>(k) * w);
    return zb / za;
}

std::complex<double> Loss::response(double w) const
{
    const std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2.0 * w);
    std::complex<double> h = gain;
    for (const LossSection& s : sections) h *= (1.0 + s.b1 * z1 + s.b2 * z2) / (1.0 + s.a1 * z1 + s.a2 * z2);
    return h;
}

std::vector<double> thiranDenominator(double D, int N)
{
    std::vector<double> a(static_cast<std::size_t>(N) + 1);
    a[0] = 1.0;  // das Produkt kuerzt sich zu 1 (bei D = N stuende 0/0 da)
    for (int k = 1; k <= N; ++k)
    {
        double p = 1.0;
        for (int n = 0; n <= N; ++n) p *= (D - N + n) / (D - N + k + n);
        a[static_cast<std::size_t>(k)] = ((k % 2) ? -1.0 : 1.0) * binom(N, k) * p;
    }
    return a;
}

double delayThiran(double D, int N, double w)
{
    // H = z^(−N) Ā / A mit A(e^{iω}) = Σ a_k e^{−ikω}: arg H = −N ω − 2 arg A, also Verzug N ω + 2 arg A — stetig, weil
    // der Verzug des Glieds nahe D ω liegt und arg A ≈ (D − N) ω / 2 klein bleibt. (S220: die Abwicklung in einem
    // Schritt von 10⁻⁶ bis ω lag ueber rund 4,8 kHz um 2π daneben; die Vorlage wickelt ueber alle Teiltoene ab.)
    const std::vector<double> a = thiranDenominator(D, N);
    std::complex<double> s = 0.0;
    for (std::size_t k = 0; k < a.size(); ++k) s += a[k] * std::polar(1.0, -static_cast<double>(k) * w);
    return N * w + 2.0 * std::arg(s);
}

std::complex<double> RoundTripFilter::response(double w) const
{
    std::complex<double> h = loss.response(w);
    const std::complex<double> e = std::polar(1.0, -w);
    for (const Biquad& q : chain)
    {
        const double c = q.radius * std::cos(q.angle), r2 = q.radius * q.radius;
        h *= (r2 - 2.0 * c * e + e * e) / (1.0 - 2.0 * c * e + r2 * e * e);
    }
    const std::vector<double> an = thiranDenominator(termDelay, termOrder);
    const std::vector<double> bn(an.rbegin(), an.rend());
    return h * roundtrip::response(bn, an, w);
}

bool tuneTerm(RoundTripFilter& f, double w1, double target)
{
    const double lo = delayLowerLimit(f.termOrder);
    if (target / w1 < lo + 1.0) return false;
    const int N = static_cast<int>(std::floor(target / w1 - lo));
    const double targetPhase = target - w1 * N;
    double D = target / w1 - N;
    for (int i = 0; i < 8; ++i)
    {
        const double g0 = delayThiran(D, f.termOrder, w1) - targetPhase;
        const double ab = (delayThiran(D + 1e-6, f.termOrder, w1) - delayThiran(D - 1e-6, f.termOrder, w1)) / 2e-6;
        D -= g0 / ab;
    }
    f.delayWhole = N;
    f.termDelay = D;
    return true;
}

// ---------------------------------------------------------------- zur Laufzeit (34k-7d-3)
// Rechnet Schritt fuer Schritt wie der Entwurf (`InstrumentMeasure/UmlaufEntwurf.cpp`: `teiltoeneVon`, `setzeVerlust`,
// `werteAn`), nur an den Stellen des Rasters, die er braucht — dieselben Zahlen Bit fuer Bit.

std::vector<double> delayOf(const std::vector<std::complex<double>>& h)
{
    std::vector<double> p(h.size());
    double off = 0.0;
    double before = 0.0;
    for (std::size_t i = 0; i < h.size(); ++i)
    {
        const double a = std::arg(h[i]);
        if (i > 0)
        {
            const double d = a - before;
            if (d > kPi) off -= 2.0 * kPi * std::floor((d + kPi) / (2.0 * kPi));
            else if (d < -kPi) off += 2.0 * kPi * std::floor((-d + kPi) / (2.0 * kPi));
        }
        before = a;
        p[i] = -(a + off);
    }
    return p;
}

double fundamentalOfString(const StringValues& string, double length)
{
    // np.interp(2π, verzug, F): der Verzug waechst laengs des Rasters; ausserhalb der Randwert. Die erste Stelle mit Verzug > 2π
    // halbiert gesucht (S238: der Reihe nach kostete es an 261 Hz rund 520 Auswertungen, `Lagelauf::umlaufBei` ruft es je
    // 0,25 ms) — bei wachsendem Verzug dieselbe Stelle wie der Reihe nach
    const double x = 2.0 * kPi;
    const auto delay = [&](std::size_t i) { return roundTripOfString(string, length, gridHz(i)).delay; };
    const double first = delay(0);
    if (x <= first) return gridHz(0);
    const double last = delay(kGrid - 1);
    if (!(last > x)) return last >= x ? gridHz(kGrid - 1) : 0.0;  // genau am Rand, sonst kein Grundton bis 20 kHz
    std::size_t bottom = 0, top = kGrid - 1;  // Verzug(unten) ≤ x < Verzug(oben)
    double before = first, v = last;
    while (top - bottom > 1)
    {
        const std::size_t center = bottom + (top - bottom) / 2;
        const double vm = delay(center);
        if (vm > x)
        {
            top = center;
            v = vm;
        }
        else
        {
            bottom = center;
            before = vm;
        }
    }
    const double d = v - before;
    return d == 0.0 ? gridHz(top) : gridHz(bottom) + (x - before) * (gridHz(top) - gridHz(bottom)) / d;
}

bool tuneAtFundamental(RoundTripFilter& filter, const StringValues& string, double length)
{
    const std::optional<TermTarget> z = termTargetAtFundamental(filter, string, length);
    return z.has_value() && tuneTerm(filter, z->omega, z->target);
}

std::optional<TermTarget> termTargetAtFundamental(const RoundTripFilter& filter, const StringValues& string, double length)
{
    const double f1 = fundamentalOfString(string, length);
    if (!(f1 > 0.0)) return std::nullopt;
    // interpF(f1, ·) auf dem Raster: die Stellen j, j + 1 und der Bruchteil u (am Rand der Randwert)
    const double t = (f1 - 1.0) / 0.5;
    std::size_t j = 0, k = 0;
    double u = 0.0;
    if (t <= 0.0)
        j = k = 0;
    else if (t >= static_cast<double>(kGrid - 1))
        j = k = kGrid - 1;
    else
    {
        j = static_cast<std::size_t>(t);
        k = j + 1;
        u = t - static_cast<double>(j);
    }
    // der Verzug des Verlusts, abgewickelt vom Anfang des Rasters bis k
    std::vector<std::complex<double>> hl(k + 1);
    for (std::size_t i = 0; i <= k; ++i) hl[i] = filter.loss.response(omegaOf(gridHz(i), filter.rate));
    const std::vector<double> vv = delayOf(hl);
    const auto rest = [&](std::size_t i) { return roundTripOfString(string, length, gridHz(i)).delay - vv[i]; };
    const auto chain = [&](std::size_t i) { return chainDelay(filter.chain, omegaOf(gridHz(i), filter.rate)); };
    const double r = j == k ? rest(j) : rest(j) + u * (rest(k) - rest(j));
    const double kv = j == k ? chain(j) : chain(j) + u * (chain(k) - chain(j));
    return TermTarget{omegaOf(f1, filter.rate), r - kv};
}

double sigmoid(double x) { return 1.0 / (1.0 + std::exp(-std::clamp(x, -kLogitLimit, kLogitLimit))); }

std::vector<double> legendre(double t, int degree)
{
    std::vector<double> v(static_cast<std::size_t>(degree) + 1);
    v[0] = 1.0;
    if (degree >= 1) v[1] = t;
    for (int j = 2; j <= degree; ++j)
        v[static_cast<std::size_t>(j)] = ((2.0 * j - 1.0) * t * v[static_cast<std::size_t>(j - 1)] - (j - 1.0) * v[static_cast<std::size_t>(j - 2)]) / j;
    return v;
}

std::vector<Biquad> StringTable::chainAt(double placement) const
{
    const std::vector<double> v = legendre(2.0 * (placement / frets) - 1.0, degree);
    std::vector<Biquad> k(radiusSeries.size());
    for (std::size_t m = 0; m < radiusSeries.size(); ++m)
    {
        double sa = 0.0, sb = 0.0;
        for (int j = 0; j <= degree; ++j)
        {
            sa += radiusSeries[m][static_cast<std::size_t>(j)] * v[static_cast<std::size_t>(j)];
            sb += angleSeries[m][static_cast<std::size_t>(j)] * v[static_cast<std::size_t>(j)];
        }
        k[m] = {kRadiusMax * sigmoid(sa), kPi * sigmoid(sb)};
    }
    return k;
}

Loss StringTable::lossAt(double placement) const
{
    const std::vector<double> v = legendre(2.0 * (placement / frets) - 1.0, degree);
    const auto series = [&](const std::vector<double>& r) {
        double s = 0.0;
        for (std::size_t j = 0; j < v.size() && j < r.size(); ++j) s += r[j] * v[j];
        return s;
    };
    Loss w;
    w.gain = std::exp(series(lossLevel));
    for (const LossSeries& r : loss)
    {
        const auto [b1, b2] = sectionFrom(series(r.numeratorP), series(r.numeratorQ));
        const auto [a1, a2] = sectionFrom(series(r.denominatorP), series(r.denominatorQ));
        w.sections.push_back({b1, b2, a1, a2});
    }
    return w;
}

std::optional<RoundTripFilter> filterAn(const StringTable& table, const StringValues& string, double placement)
{
    if (table.loss.empty() || table.frets <= 0) return std::nullopt;
    RoundTripFilter f;
    f.rate = table.rate;
    f.chain = table.chainAt(placement);
    f.loss = table.lossAt(placement);
    if (!tuneAtFundamental(f, string, table.scaleLength * std::exp2(-placement / 12.0))) return std::nullopt;
    return f;
}

Iir::Iir(std::vector<double> b, std::vector<double> a) : m_b(std::move(b)), m_a(std::move(a))
{
    const std::size_t n = std::max(m_b.size(), m_a.size());
    m_b.resize(n, 0.0);
    m_a.resize(n, 0.0);
    const double a0 = m_a[0];
    for (double& v : m_b) v /= a0;
    for (double& v : m_a) v /= a0;
    m_z.assign(n, 0.0);
}

double Iir::step(double x)
{
    const std::size_t n = m_b.size();
    if (n == 0) return x;
    const double y = m_b[0] * x + m_z[0];
    for (std::size_t k = 1; k < n; ++k) m_z[k - 1] = m_b[k] * x - m_a[k] * y + (k < n - 1 ? m_z[k] : 0.0);
    return y;
}

void Iir::clear() { std::fill(m_z.begin(), m_z.end(), 0.0); }

void Iir::setCoefficients(std::vector<double> b, std::vector<double> a)
{
    std::vector<double> z = std::move(m_z);
    *this = Iir(std::move(b), std::move(a));
    if (z.size() == m_z.size()) m_z = std::move(z);
}

void Iir::setSecondOrder(double b0, double b1, double b2, double a1, double a2)
{
    if (m_b.size() != 3)
    {
        setCoefficients({b0, b1, b2}, {1.0, a1, a2});
        return;
    }
    m_b[0] = b0, m_b[1] = b1, m_b[2] = b2;
    m_a[0] = 1.0, m_a[1] = a1, m_a[2] = a2;
}

IirSignal::IirSignal(std::vector<double> b, std::vector<double> a) : m_b(std::move(b)), m_a(std::move(a))
{
    const std::size_t n = std::max(m_b.size(), m_a.size());
    m_b.resize(n, 0.0);
    m_a.resize(n, 0.0);
    const double a0 = m_a[0];
    for (double& v : m_b) v /= a0;
    for (double& v : m_a) v /= a0;
    m_x.assign(n > 0 ? n - 1 : 0, 0.0);
    m_y.assign(n > 0 ? n - 1 : 0, 0.0);
}

double IirSignal::step(double x)
{
    const std::size_t n = m_b.size();
    if (n == 0) return x;
    double y = m_b[0] * x;
    for (std::size_t k = 1; k < n; ++k) y += m_b[k] * m_x[k - 1] - m_a[k] * m_y[k - 1];
    for (std::size_t k = n - 1; k > 1; --k) m_x[k - 1] = m_x[k - 2], m_y[k - 1] = m_y[k - 2];
    if (n > 1) m_x[0] = x, m_y[0] = y;
    return y;
}

double IirSignal::stepAtRing(const std::vector<double>& ring, std::size_t readIndex)
{
    const std::size_t n = m_b.size();
    if (n == 0) return ring[readIndex];
    const std::size_t r = ring.size();
    std::size_t i = readIndex;
    double y = m_b[0] * ring[i];
    for (std::size_t k = 1; k < n; ++k)
    {
        i = i == 0 ? r - 1 : i - 1;
        y += m_b[k] * ring[i] - m_a[k] * m_y[k - 1];
    }
    for (std::size_t k = n - 1; k > 1; --k) m_y[k - 1] = m_y[k - 2];
    if (n > 1) m_y[0] = y;
    return y;
}

void IirSignal::clear()
{
    std::fill(m_x.begin(), m_x.end(), 0.0);
    std::fill(m_y.begin(), m_y.end(), 0.0);
}

void IirSignal::setCoefficients(std::vector<double> b, std::vector<double> a)
{
    std::vector<double> x = std::move(m_x), y = std::move(m_y);
    *this = IirSignal(std::move(b), std::move(a));
    if (x.size() == m_x.size()) m_x = std::move(x), m_y = std::move(y);
}

void IirSignal::setSecondOrder(double b0, double b1, double b2, double a1, double a2)
{
    if (m_b.size() != 3)
    {
        setCoefficients({b0, b1, b2}, {1.0, a1, a2});
        return;
    }
    m_b[0] = b0, m_b[1] = b1, m_b[2] = b2;
    m_a[0] = 1.0, m_a[1] = a1, m_a[2] = a2;
}

RoundTripRunner::RoundTripRunner(const RoundTripFilter& f, bool amRing) : m_gain(f.loss.gain), m_amRing(amRing)
{
    if (!amRing)
    {
        *this = RoundTripRunner(f);
        return;
    }
    for (const LossSection& s : f.loss.sections)
        m_lossS.emplace_back(std::vector<double>{1.0, s.b1, s.b2}, std::vector<double>{1.0, s.a1, s.a2});
    for (const Biquad& q : f.chain)
    {
        const double c = q.radius * std::cos(q.angle), r2 = q.radius * q.radius;
        m_chainS.emplace_back(std::vector<double>{r2, -2.0 * c, 1.0}, std::vector<double>{1.0, -2.0 * c, r2});
    }
    const std::vector<double> a = thiranDenominator(f.termDelay, f.termOrder);
    m_termS = IirSignal(std::vector<double>(a.rbegin(), a.rend()), a);
}

double RoundTripRunner::stepAtRing(const std::vector<double>& ring, std::size_t readIndex)
{
    // GW5 a: das Glied vorn am Ring, dann Verlust und Kette — jedes an seinen eigenen Signalen
    double y = m_gain * m_termS.stepAtRing(ring, readIndex);
    for (IirSignal& q : m_lossS) y = q.step(y);
    for (IirSignal& q : m_chainS) y = q.step(y);
    return y;
}

RoundTripRunner::RoundTripRunner(const RoundTripFilter& f) : m_gain(f.loss.gain)
{
    for (const LossSection& s : f.loss.sections)
        m_loss.emplace_back(std::vector<double>{1.0, s.b1, s.b2}, std::vector<double>{1.0, s.a1, s.a2});
    for (const Biquad& q : f.chain)
    {
        const double c = q.radius * std::cos(q.angle), r2 = q.radius * q.radius;
        m_chain.emplace_back(std::vector<double>{r2, -2.0 * c, 1.0}, std::vector<double>{1.0, -2.0 * c, r2});
    }
    const std::vector<double> a = thiranDenominator(f.termDelay, f.termOrder);
    m_term = Iir(std::vector<double>(a.rbegin(), a.rend()), a);
}

void RoundTripRunner::set(const RoundTripFilter& f)
{
    m_gain = f.loss.gain;
    if (m_amRing)
    {
        if (m_lossS.size() != f.loss.sections.size() || m_chainS.size() != f.chain.size())
        {
            *this = RoundTripRunner(f, true);  // andere Gestalt: neu, leer
            return;
        }
        for (std::size_t i = 0; i < m_lossS.size(); ++i)
        {
            const LossSection& s = f.loss.sections[i];
            m_lossS[i].setSecondOrder(1.0, s.b1, s.b2, s.a1, s.a2);
        }
        for (std::size_t i = 0; i < m_chainS.size(); ++i)
        {
            const Biquad& q = f.chain[i];
            const double c = q.radius * std::cos(q.angle), r2 = q.radius * q.radius;
            m_chainS[i].setSecondOrder(r2, -2.0 * c, 1.0, -2.0 * c, r2);
        }
        const std::vector<double> a = thiranDenominator(f.termDelay, f.termOrder);
        m_termS.setCoefficients(std::vector<double>(a.rbegin(), a.rend()), a);
        return;
    }
    if (m_loss.size() != f.loss.sections.size() || m_chain.size() != f.chain.size())
    {
        *this = RoundTripRunner(f);  // andere Gestalt: neu, leer
        return;
    }
    for (std::size_t i = 0; i < m_loss.size(); ++i)
    {
        const LossSection& s = f.loss.sections[i];
        m_loss[i].setSecondOrder(1.0, s.b1, s.b2, s.a1, s.a2);
    }
    for (std::size_t i = 0; i < m_chain.size(); ++i)
    {
        const Biquad& q = f.chain[i];
        const double c = q.radius * std::cos(q.angle), r2 = q.radius * q.radius;
        m_chain[i].setSecondOrder(r2, -2.0 * c, 1.0, -2.0 * c, r2);
    }
    const std::vector<double> a = thiranDenominator(f.termDelay, f.termOrder);
    m_term.setCoefficients(std::vector<double>(a.rbegin(), a.rend()), a);
}

double RoundTripRunner::step(double x)
{
    double y = m_gain * x;
    for (Iir& q : m_loss) y = q.step(y);
    for (Iir& q : m_chain) y = q.step(y);
    return m_term.step(y);
}

void RoundTripRunner::clear()
{
    for (Iir& q : m_loss) q.clear();
    for (Iir& q : m_chain) q.clear();
    m_term.clear();
    for (IirSignal& q : m_lossS) q.clear();
    for (IirSignal& q : m_chainS) q.clear();
    m_termS.clear();
}

}  // namespace lumi::kern::umlauf
