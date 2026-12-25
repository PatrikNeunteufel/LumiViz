/**
 * @file HammerTone.cpp
 * @brief InstrumentModels, core `hammerString`: a tone of the hammer string (stage 31b; derivation of the course in
 *        docs/audio/Spielweisen_Konzept.md §4.1 after HT3 a)
 *
 * Until S175 `src/loop/HammerTone.cpp` of the app; since 34d here, with the two extensions of the IC port
 * (`klassen/01_hammer_saite/HammerTone.cpp`, `bb7e6d6`): `tempoFactor` (Soft) and the moderator in series (Practice).
 * With the defaults (1, 0) the tone computes bit for bit as before (adoption journal J12).
 */
#include "InstrumentModels/hammer/HammerTone.hpp"

#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace lumi::core_models::hammer
{

namespace
{

using Complex = std::complex<double>;

/// −60 dB: e^(−σ·T60) = 1/1000.
constexpr double kLn1000 = 6.907755278982137;
/// The contact runs at most this long (a bass hammer stays in contact for about 4 ms).
constexpr double kContactMaxS = 0.03;
/// The hammer must be free for this long before the contact counts as over.
constexpr double kFreeS = 0.001;
/// At its end the tone fades out for this long.
constexpr double kFadeOutS = 0.005;
/// The longitudinal modes decay ten times faster than the transverse modes: "the decay time of the
/// longitudinal modes are an order of a magnitude lower than that of the transverse modes"
/// (Bank, dissertation 2006, p. 80).
constexpr double kLongitudinalSpeedRatio = 10.0;
/// The longitudinal force is computed until its tension share lies 100 dB below its peak
/// (it is quadratic in the displacement and decays twice as fast) — at most this long.
constexpr double kLongitudinalMaxS = 10.0;
/// The high-pass on the longitudinal force: the tension carries a DC component that otherwise only the
/// soundboard (31c) would remove (set by Claude).
constexpr double kLongitudinalHighPassHz = 20.0;

/// The values of the curves at a key, in SI.
struct Values
{
    double f0 = 0.0;           ///< fundamental frequency of the string without stiffness (the first partial lies at
                               ///< f0·√(1+B))
    double b = 0.0;
    double sigmaEarly1 = 0.0;  ///< first stage at the first partial, 1/s
    double lateToEarly = 1.0; ///< σ_late/σ_early, constant over the partials
    double highDamping = 0.0;         ///< σ_k = σ_1·(1 + high·((f_k/f_1)² − 1))
    int course = 1;
    double cent = 0.0;
    double hammerKg = 0.01;
    double q0 = 1.0;           ///< N/mm^p, the static stiffness
    double p = 2.5;
    double eps = 0.0;          ///< hysteresis ε (HU3-1 c): F0 = q0/(1 − ε)
    double tauS = 0.0;         ///< Relaxation τ, s
    double position = 0.12;
    double sigmaDamper = 0.0;
    double length = 1.0;       ///< m
    double mu = 0.005;         ///< kg/m
    double t0 = 700.0;         ///< N
    double es = 0.0;           ///< N — from f_l0 = (1/2L)·√(ES/µ)
    double longitudinalF0 = 0.0;     ///< Hz, the fundamental frequency of the longitudinal oscillation
    double angle = 0.0;       ///< rad, the angle of the string at the bridge (HT4 a)
    double gamma = 0.0;        ///< rad, the first principal direction against the vertical (P2 a)
    double deltaCent = 0.0;    ///< the second principal direction lies this much higher
    double ratioH = 0.0; ///< the bridge takes this much horizontally relative to vertically (P3-1 a)
    double impulse = 0.0;        ///< u, the unequal impulse per string at this velocity level (US2 a)
};

Values valuesAt(const HammerString& s, const HammerStrike& a)
{
    const int t = std::clamp(a.key, kKeyMin, kKeyMax);
    const auto log = [t](const Curve& k) { return valueAtNote(k, t, Scale::Logarithmic); };
    const auto lin = [t](const Curve& k) { return valueAtNote(k, t, Scale::Linear); };
    Values w;
    w.b = log(s.inharmonicity);
    w.f0 = a.hz / std::sqrt(1.0 + w.b);  // the first partial lies at the pitch
    const double early = log(s.decayS);
    const double late = std::max(early, log(s.decayLateS));
    w.sigmaEarly1 = kLn1000 / early;
    w.lateToEarly = early / late;
    w.highDamping = (1.0 / log(s.decayHigh) - 1.0) / 99.0;
    w.course = courseAt(s, t);
    w.cent = lin(s.detuneCent);
    w.hammerKg = lin(s.hammerMassG) * 1e-3;
    w.q0 = log(s.hammerStiffness);
    w.p = lin(s.hammerExponent);
    w.eps = std::clamp(lin(s.hammerHysteresis), 0.0, 0.999);
    w.tauS = log(s.hammerRelaxationUs) * 1e-6;
    w.position = lin(s.strikePosition);
    w.sigmaDamper = kLn1000 / log(s.damperS);
    w.length = log(s.stringLengthM);
    w.mu = log(s.stringMassGm) * 1e-3;
    w.t0 = 4.0 * w.length * w.length * w.f0 * w.f0 * w.mu;  // f0 = (1/2L)·√(T0/µ)
    w.longitudinalF0 = lin(s.longitudinalRatio) * w.f0;
    w.es = w.mu * std::pow(2.0 * w.length * w.longitudinalF0, 2.0);
    w.angle = lin(s.bridgeAngleDegrees) * std::numbers::pi / 180.0;
    w.gamma = lin(s.polarizationAngleDegrees) * std::numbers::pi / 180.0;
    w.deltaCent = lin(s.polarizationCent);
    w.ratioH = std::clamp(lin(s.horizontalRatio), 0.0, 1.0);
    // the impulse: soft and loud at their velocity levels, linear in between, held at the limits (US2 a)
    const double interpolated = std::clamp(static_cast<double>(a.velocityLevel - kImpulseLevelSoft) / (kImpulseLevelLoud - kImpulseLevelSoft), 0.0, 1.0);
    const double soft = std::clamp(lin(s.impulseSoft), 0.0, 1.0);
    w.impulse = soft + interpolated * (std::clamp(lin(s.impulseLoud), 0.0, 1.0) - soft);
    return w;
}

/// The detune of the strings in the course in cents: with two ±c/2, with three −c/2, 0, +c/2.
std::vector<double> courseCent(int n, double c)
{
    if (n <= 1) return {0.0};
    if (n == 2) return {-c / 2.0, c / 2.0};
    return {-c / 2.0, 0.0, c / 2.0};
}

/// A mode during the calculation: its state is complex, the displacement is its imaginary part.
struct Mode
{
    Complex state;
    Complex input;   ///< (b0/ω)·g·sin(kπx_H): what a force of 1 N·s contributes
    Complex pol;       ///< e^(λΔt)
    Complex poleFine;   ///< e^(λΔt/U), during the contact
    Complex poleDamper;
    Complex lambda;    ///< the eigenvalue, for the intermediate positions of the damper (S306)
    double pickupPoint = 0.0;  ///< sin(kπx_H)/N: the displacement at the hammer
    Complex pickupUna;    ///< *Una corda* (UF11 a): sin(kπx_H) · `struckDisplacement`
    double bridge = 0.0;     ///< kπT0/L: the force at the bridge
    int partial = 1;
    double hz = 0.0;       ///< the frequency of the partial
    /// Per position 2j + a (string j, principal direction a) the displacement per unit of the state — only the
    /// nonzero ones (`PlaneMode::form`; for the longitudinal oscillation, P5 a).
    std::vector<std::pair<int, Complex>> shape;
};

/// A longitudinal mode (Bank 2010, eqs. 20, 27, 28): only its dynamic response counts — the full one
/// minus the static one, a second-order high-pass.
struct LongitudinalMode
{
    Complex state;
    Complex pol;
    double input = 0.0;   ///< 2/(Lµω): the full response per N·s
    double staticPart = 0.0;  ///< 2/(Lµω²): the response below the resonance
    double bridge = 0.0;      ///< N·ES·kπ/L: the force at the bridge from all strings
    bool even = false;    ///< even modes take the force of mode 4, odd ones that of mode 3
    double previous = 0.0;    ///< the force of the previous step (the full response comes one tick later)
};

/// The longitudinal force at the bridge (Bank 2010, section V): the uniform tension (eq. 26) and
/// the dynamic response of the longitudinal modes (eqs. 27, 28), excited by pairs of the transverse modes
/// (eq. 22b) — one force for the odd ones (like mode 3), one for the even ones (like mode 4).
/// Per string from its two planes (Bank 2006, eqs. 2.9–2.10: (∂y/∂x)² + (∂z/∂x)²; P5 a), the
/// displacements from the eigenvectors of the modes; the longitudinal modes of all strings are equal, their
/// response at the bridge is the one to the sum of the forces.
class Longitudinal
{
public:
    Longitudinal(const Values& w, const std::vector<Mode>& modes, double fs)
    {
        if (w.es <= 0.0 || w.longitudinalF0 <= 0.0) return;
        const double pi = std::numbers::pi;
        const double l2 = w.length * w.length;
        m_slots = 2 * w.course;
        m_tension = w.es * pi * pi / (4.0 * l2);                   // eq. 26, per string
        m_excitation = -2.0 * w.es * std::pow(pi, 3.0) / (8.0 * l2);  // Gl. 22b
        // transverse modes enter the products only up to fs/4 (Bank 2010, p. 8: no aliasing)
        for (const Mode& m : modes)
            if (m.hz < 0.25 * fs) m_partials = std::max(m_partials, m.partial);
        m_x.assign((static_cast<std::size_t>(m_partials) + 5) * static_cast<std::size_t>(m_slots), 0.0);
        // only the positions that a mode carries (with γ = 0 the vertical ones)
        std::vector<bool> carried(static_cast<std::size_t>(m_slots), false);
        for (const Mode& m : modes)
            for (const auto& [position, f] : m.shape) carried[static_cast<std::size_t>(position)] = true;
        for (int i = 0; i < m_slots; ++i)
            if (carried[static_cast<std::size_t>(i)]) m_carried.push_back(static_cast<std::size_t>(i));
        // the contributions of the modes to the displacements flat, in the order of the modes (S156: otherwise the shapes
        // are scattered in memory per mode; the calculation is the same)
        const auto positions = static_cast<std::size_t>(m_slots);
        for (std::size_t j = 0; j < modes.size(); ++j)
        {
            const Mode& m = modes[j];
            if (m.partial > m_partials) continue;
            const std::size_t from = static_cast<std::size_t>(m.partial) * positions;
            for (const auto& [position, f] : m.shape) m_contributions.push_back({j, from + static_cast<std::size_t>(position), f.real(), f.imag()});
        }
        const double sigma = w.sigmaEarly1 * kLongitudinalSpeedRatio;
        for (int k = 1;; ++k)
        {
            const double fk = k * w.longitudinalF0;
            if (fk >= kHammerPartialLimit * fs) break;
            const double omega = 2.0 * pi * fk;
            LongitudinalMode lm;
            lm.pol = std::exp(Complex(-sigma, omega) / fs);
            lm.input = 2.0 / (w.length * w.mu * omega);
            lm.staticPart = 2.0 / (w.length * w.mu * omega * omega);
            lm.bridge = w.es * k * pi / w.length;  // per string; excited by the sum over the strings
            lm.even = k % 2 == 0;
            m_modes.push_back(lm);
        }
        m_weight = std::sin(w.angle);  // at the bridge it acts with sin α (HT4 a)
        m_on = m_partials > 0 && m_weight > 0.0;
        const double rc = 1.0 / (2.0 * pi * kLongitudinalHighPassHz);
        m_highPass = rc / (rc + 1.0 / fs);
    }

    [[nodiscard]] bool on() const { return m_on; }

    /// One step: the longitudinal force at the bridge from the states of the transverse modes.
    double step(const std::vector<Mode>& modes, double dt)
    {
        std::fill(m_x.begin(), m_x.end(), 0.0);
        const auto positions = static_cast<std::size_t>(m_slots);
        for (const Contribution& b : m_contributions)
        {
            // Im(f·z), written out
            const Complex& z = modes[b.mode].state;
            m_x[b.position] += b.re * z.imag() + b.im * z.real();
        }
        // per string and plane; the sums do not change under the rotation γ (both partials of a key)
        double squares = 0.0;
        double odd = 0.0;
        double even = 0.0;
        for (int n = 1; n <= m_partials; ++n)
            for (const std::size_t i : m_carried)
            {
                const double xn = m_x[static_cast<std::size_t>(n) * positions + i];
                squares += static_cast<double>(n) * n * xn * xn;
                if (n + 3 <= m_partials) odd += n * (n + 3.0) * xn * m_x[static_cast<std::size_t>(n + 3) * positions + i];
                if (n + 4 <= m_partials) even += n * (n + 4.0) * xn * m_x[static_cast<std::size_t>(n + 4) * positions + i];
            }
        const double tension = m_tension * squares;
        const double forceOdd = m_excitation * 3.0 * odd;
        const double forceEven = m_excitation * 4.0 * even;
        double dynamicPart = 0.0;
        for (LongitudinalMode& lm : m_modes)
        {
            const double force = lm.even ? forceEven : forceOdd;
            dynamicPart += lm.bridge * (lm.state.imag() - lm.staticPart * lm.previous);
            lm.state = lm.pol * (lm.state + Complex(0.0, lm.input * force * dt));
            lm.previous = force;
        }
        m_peak = std::max(m_peak, tension);
        m_last = tension;
        // the DC component of the tension does not radiate: a first-order high-pass
        const double input = tension + dynamicPart;
        m_out = m_highPass * (m_out + input - m_previousInput);
        m_previousInput = input;
        return m_out * m_weight;
    }

    /// Is the tension so far below its peak that the longitudinal force no longer counts?
    [[nodiscard]] bool hasDecayed() const { return m_peak > 0.0 && m_last < 1e-5 * m_peak; }

private:
    /// A contribution of a mode to a displacement: f at the position `position` of `m_x`.
    struct Contribution
    {
        std::size_t mode = 0;
        std::size_t position = 0;
        double re = 0.0;
        double im = 0.0;
    };

    bool m_on = false;
    std::vector<Contribution> m_contributions;
    int m_slots = 2;  ///< 2N: string j, principal direction a at 2j + a
    int m_partials = 0;
    double m_tension = 0.0;
    double m_excitation = 0.0;
    std::vector<double> m_x;  ///< per partial n and position the displacement, at n·2N + position
    std::vector<std::size_t> m_carried;  ///< the positions that a mode carries
    std::vector<LongitudinalMode> m_modes;
    double m_peak = 0.0;
    double m_last = 0.0;
    double m_highPass = 0.0;
    double m_out = 0.0;
    double m_previousInput = 0.0;
    double m_weight = 0.0;
};

}  // namespace

std::vector<CourseMode> courseModes(const std::vector<double>& omega, double sigmaString, double sigmaBridge)
{
    const auto n = static_cast<int>(omega.size());
    if (n == 0) return {};
    double center = 0.0;
    for (const double o : omega) center += o;
    center /= n;
    const auto [smallest, large] = std::minmax_element(omega.begin(), omega.end());
    if (n == 1 || *large - *smallest <= 1e-12 * std::max(1.0, center))
    {
        // without detune only the in-phase mode remains: the opposed modes get nothing
        return {CourseMode{Complex(-sigmaString - n * sigmaBridge, center), Complex(1.0, 0.0)}};
    }
    // A = D − σ_b·J: the eigenvalues are the zeros of R(z) = Q(z) + σ_b·Q'(z),
    // Q(z) = Π (z − d_j), d_j = i(ω_j − ω̄) − σ_s (a rank-one perturbation)
    std::vector<Complex> d(n);
    for (int j = 0; j < n; ++j) d[j] = Complex(-sigmaString, omega[j] - center);
    const auto r = [&](Complex z) {
        Complex q(1.0, 0.0);
        Complex dq(0.0, 0.0);
        for (const Complex& dj : d)
        {
            dq = dq * (z - dj) + q;
            q *= z - dj;
        }
        return q + sigmaBridge * dq;
    };
    // Durand–Kerner, started at the diagonal values (slightly offset so that they are distinct)
    std::vector<Complex> z(n);
    for (int j = 0; j < n; ++j) z[j] = d[j] - sigmaBridge + Complex(0.0, 1e-3 * (j + 1) * (*large - *smallest));
    for (int round = 0; round < 200; ++round)
    {
        double step = 0.0;
        for (int j = 0; j < n; ++j)
        {
            Complex denominator(1.0, 0.0);
            for (int l = 0; l < n; ++l)
                if (l != j) denominator *= z[j] - z[l];
            const Complex delta = r(z[j]) / denominator;
            z[j] -= delta;
            step = std::max(step, std::abs(delta));
        }
        if (step < 1e-13 * std::max(1.0, sigmaBridge + (*large - *smallest))) break;
    }
    std::vector<CourseMode> modes;
    modes.reserve(n);
    for (const Complex& value : z)
    {
        // Eigenvector v = (D − λ)⁻¹·1; A is complex symmetric, the left one is vᵀ:
        // g = (1ᵀv)² / (N·vᵀv)
        Complex sum(0.0, 0.0);
        Complex squares(0.0, 0.0);
        for (const Complex& dj : d)
        {
            const Complex v = 1.0 / (dj - value);
            sum += v;
            squares += v * v;
        }
        modes.push_back(CourseMode{value + Complex(0.0, center), sum * sum / (static_cast<double>(n) * squares)});
    }
    return modes;
}

std::vector<double> impulsePerString(int course, double u)
{
    if (u <= 0.0 || course <= 1) return {};
    if (course == 2) return {1.0 + u, 1.0 - u};
    return {1.0 + u, 1.0, 1.0 - u};
}

std::vector<double> impulseUnaCorda(int course, double u)
{
    if (course <= 1) return {};
    std::vector<double> impulse = impulsePerString(course, u);
    if (impulse.empty()) impulse.assign(static_cast<std::size_t>(course), 1.0);
    impulse.front() = 0.0;
    if (course == 2) impulse.back() = 1.0;  // the one that is struck gets everything (also with u = 1)
    return impulse;
}

std::complex<double> struckDisplacement(const PlaneMode& mode, int course, double gamma)
{
    Complex sum(0.0, 0.0);
    for (int j = 1; j < course; ++j)  // the first string stays free
    {
        const auto i = static_cast<std::size_t>(2 * j);
        if (i + 1 >= mode.shape.size()) break;
        sum += std::cos(gamma) * mode.shape[i] - std::sin(gamma) * mode.shape[i + 1];
    }
    return course > 1 ? sum / static_cast<double>(course - 1) : sum;
}

std::vector<PlaneMode> planeModes(const std::vector<double>& omega, double deltaCent, double gamma, double sigmaString,
                                    double sigmaV, double sigmaH, const std::vector<double>& excitation)
{
    const auto n = static_cast<int>(omega.size());
    if (n == 0) return {};
    // the impulse per string, relative to the mean 1
    std::vector<double> impulse(static_cast<std::size_t>(n), 1.0);
    if (excitation.size() == static_cast<std::size_t>(n))
    {
        double sum = 0.0;
        for (const double g : excitation) sum += g;
        if (sum > 0.0)
            for (int j = 0; j < n; ++j) impulse[static_cast<std::size_t>(j)] = excitation[static_cast<std::size_t>(j)] * n / sum;
    }
    double center = 0.0;
    for (const double o : omega) center += o;
    center /= n;
    const double higher = std::exp2(deltaCent / 1200.0);
    // position 2j + a: string j, principal direction a; shifted about the center (like `courseModes`)
    SmallMatrix a(2 * n);
    std::vector<double> vertical(static_cast<std::size_t>(2 * n));
    std::vector<double> horizontal(static_cast<std::size_t>(2 * n));
    for (int j = 0; j < n; ++j)
    {
        const double o = omega[static_cast<std::size_t>(j)];
        a(2 * j, 2 * j) = Complex(-sigmaString, o - center);
        a(2 * j + 1, 2 * j + 1) = Complex(-sigmaString, o * higher - center);
        vertical[static_cast<std::size_t>(2 * j)] = std::cos(gamma);
        vertical[static_cast<std::size_t>(2 * j + 1)] = -std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j)] = std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j + 1)] = std::cos(gamma);
    }
    // the bridge takes from the sum: vertical σ_V, horizontal σ_H (P2 a, without a cross term)
    for (int z = 0; z < 2 * n; ++z)
        for (int s = 0; s < 2 * n; ++s)
            a(z, s) -= sigmaV * vertical[static_cast<std::size_t>(z)] * vertical[static_cast<std::size_t>(s)] +
                       sigmaH * horizontal[static_cast<std::size_t>(z)] * horizontal[static_cast<std::size_t>(s)];
    const EigenDecomposition decomposition = decomposeSmall(a);
    // the hammer pushes vertically with F/N, at the bridge the sum of the vertical shares counts
    std::vector<PlaneMode> modes;
    double largest = 0.0;
    for (int m = 0; m < 2 * n; ++m)
    {
        Complex out(0.0, 0.0);
        Complex in(0.0, 0.0);
        for (int i = 0; i < 2 * n; ++i)
        {
            out += vertical[static_cast<std::size_t>(i)] * decomposition.right(i, m);
            in += decomposition.left(m, i) * vertical[static_cast<std::size_t>(i)] * impulse[static_cast<std::size_t>(i / 2)];
        }
        PlaneMode mode;
        mode.lambda = decomposition.values[static_cast<std::size_t>(m)] + Complex(0.0, center);
        mode.share = out * in / static_cast<double>(n);
        if (std::abs(out) > 0.0)
            for (int i = 0; i < 2 * n; ++i) mode.shape.push_back(decomposition.right(i, m) / out);
        largest = std::max(largest, std::abs(mode.share));
        modes.push_back(std::move(mode));
    }
    std::erase_if(modes, [&](const PlaneMode& m) { return std::abs(m.share) < kPlaneShareMin * largest; });
    return modes;
}

double damperShare(int velocityLevel, bool touch)
{
    if (velocityLevel <= 0) return 1.0;
    if (velocityLevel >= kDamperSteps) return 0.0;
    const double closed = 1.0 - static_cast<double>(velocityLevel) / kDamperSteps;
    return touch ? closed : std::pow(closed, kDamperExponent);
}

std::vector<DamperPiece> damperPieces(const HammerStrike& strike)
{
    std::vector<DamperPiece> pieces{{0, 0.0}};
    if (!strike.damped) return pieces;
    const auto set = [&](std::int64_t from, double share) {
        while (!pieces.empty() && pieces.back().fromFrame >= from) pieces.pop_back();
        if (pieces.empty() || pieces.back().share != share) pieces.push_back({from, share});
    };
    const std::int64_t release = std::max<std::int64_t>(0, strike.hold);
    // the steps from the release on: the last one before it (if there is none before it, the first one), then the
    // changes after it
    int velocityLevel = strike.dampers.empty() ? 0 : strike.dampers.front().velocityLevel;
    std::vector<DamperPoint> changes;
    for (const DamperPoint& p : strike.dampers)
        if (p.fromFrame <= release)
            velocityLevel = p.velocityLevel;
        else
            changes.push_back(p);
    changes.insert(changes.begin(), DamperPoint{release, velocityLevel});
    const auto duration = std::max<std::int64_t>(1, std::llround(kTouchS * strike.rate));
    bool free = true;                  // until the release the key holds the damper off
    std::int64_t touchedUntil = 0;
    for (std::size_t i = 0; i < changes.size(); ++i)
    {
        const std::int64_t from = changes[i].fromFrame;
        const int s = std::clamp(changes[i].velocityLevel, 0, kDamperSteps);
        const std::int64_t to = i + 1 < changes.size() ? changes[i + 1].fromFrame : std::numeric_limits<std::int64_t>::max();
        if (to <= from) continue;  // two points at one position: the last one applies
        if (s >= kDamperSteps)
        {
            free = true;
            set(from, 0.0);
            continue;
        }
        if (free) touchedUntil = from + duration;
        free = false;
        if (from < touchedUntil)
        {
            set(from, damperShare(s, true));
            if (touchedUntil < to) set(touchedUntil, damperShare(s, false));
        }
        else
            set(from, damperShare(s, false));
    }
    return pieces;
}

namespace
{

/// The rate of the loss with the share g of the damper; at the ends exactly the free and the damped one.
double sigmaWithDamper(double sigma, double sigmaDamper, double share)
{
    if (share <= 0.0) return sigma;
    const double closed = std::max(sigmaDamper, sigma);
    return share >= 1.0 ? closed : sigma + (closed - sigma) * share;
}

/// The pole of a mode in one piece; at the ends exactly `pol` and `poleDamper`.
Complex poleWithDamper(const Mode& m, double sigmaDamper, double share, double dt)
{
    if (share <= 0.0) return m.pol;
    if (share >= 1.0) return m.poleDamper;
    return std::exp(Complex(-sigmaWithDamper(-m.lambda.real(), sigmaDamper, share), m.lambda.imag()) * dt);
}

}  // namespace

double damperReleaseTailS(const HammerString& stringIndex, int key, int velocityLevel)
{
    HammerStrike strike;
    strike.key = key;
    const Values w = valuesAt(stringIndex, strike);
    return kLn1000 / sigmaWithDamper(w.sigmaEarly1 * w.lateToEarly, w.sigmaDamper, damperShare(velocityLevel, false));
}

std::int64_t hammerTail(const HammerString& stringIndex, const HammerStrike& strike, std::int64_t maxFrames)
{
    const Values w = valuesAt(stringIndex, strike);
    // the 60 dB fall over the pieces after the release; without a contour it is one piece
    const std::vector<DamperPiece> pieces = damperPieces(strike);
    const std::int64_t release = std::max<std::int64_t>(0, strike.hold);
    double rest = kLn1000;
    double frames = 0.0;
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const bool isLast = i + 1 == pieces.size();
        if (!isLast && pieces[i + 1].fromFrame <= release) continue;
        const double sigma = sigmaWithDamper(w.sigmaEarly1 * w.lateToEarly, w.sigmaDamper, pieces[i].share);
        const double needed = rest / sigma * strike.rate;
        const double length = isLast ? needed : static_cast<double>(pieces[i + 1].fromFrame - std::max(pieces[i].fromFrame, release));
        if (isLast || length >= needed)
        {
            frames += needed;
            break;
        }
        frames += length;
        rest -= sigma * length / strike.rate;
    }
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::ceil(frames)), 1, std::max<std::int64_t>(1, maxFrames));
}

std::vector<PartialModes> hammerPartialModes(const HammerString& stringIndex, const HammerStrike& strike)
{
    std::vector<PartialModes> partials;
    if (strike.rate <= 0) return partials;
    const Values w = valuesAt(stringIndex, strike);
    const double fs = strike.rate;
    const double pi = std::numbers::pi;
    const double f1 = w.f0 * std::sqrt(1.0 + w.b);
    const bool una = strike.unaCorda && w.course > 1;
    const std::vector<double> cents = courseCent(w.course, una ? std::max(w.cent, kUnaCordaCentMin) : w.cent);
    const std::vector<double> impulse = una ? impulseUnaCorda(w.course, w.impulse) : impulsePerString(w.course, w.impulse);
    for (int k = 1; k <= kHammerPartialsMax; ++k)
    {
        const double fk = k * w.f0 * std::sqrt(1.0 + w.b * k * k);
        if (fk >= kHammerPartialLimit * fs) break;
        const double omegaK = 2.0 * pi * fk;
        const double ratio = fk / f1;
        const double sigmaEarly = w.sigmaEarly1 * std::max(1.0, 1.0 + w.highDamping * (ratio * ratio - 1.0));
        const double sigmaLate = sigmaEarly * w.lateToEarly;
        // P3-1 a: the second stage is the internal loss, the first one adds the vertical loss at the bridge; horizontally
        // the bridge takes in the ratio h
        const double sigmaString = sigmaLate;
        double atBridge = sigmaEarly - sigmaString;
        // 31i-8 (LT2 a): the soundboard brakes this partial more or less than usual
        if (static_cast<std::size_t>(k) <= strike.braking.size())
            atBridge = std::max(0.0, atBridge + strike.braking[static_cast<std::size_t>(k - 1)]);
        const double sigmaV = atBridge / w.course;
        const double sigmaH = w.ratioH * sigmaV;
        std::vector<double> omega;
        for (const double c : cents) omega.push_back(omegaK * std::exp2(c / 1200.0));
        partials.push_back({k, fk, std::sin(k * pi * w.position), planeModes(omega, w.deltaCent, w.gamma, sigmaString, sigmaV, sigmaH, impulse)});
    }
    return partials;
}

void computeHammerTone(const HammerString& stringIndex, const HammerStrike& strike, std::vector<float>& mono, std::int64_t frames,
                     HammerMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || strike.rate <= 0) return;
    const Values w = valuesAt(stringIndex, strike);
    const double fs = strike.rate;
    const double dt = 1.0 / fs;
    const int oversampling = std::max(1, strike.oversampling);
    const double dtFine = dt / oversampling;
    const double pi = std::numbers::pi;

    // *Una corda* (31f, UF11 a): only a course has a string that can stay free
    const bool una = strike.unaCorda && w.course > 1;

    // --- the modes: per partial the course (HT3 a) ---
    std::vector<Mode> modes;
    const double b0 = 2.0 / (w.length * w.mu);  // Bank 2010, Gl. 4c
    for (const PartialModes& t : hammerPartialModes(stringIndex, strike))
    {
        const int k = t.partial;
        const double fk = t.hz;
        const double omegaK = 2.0 * pi * fk;
        const double sine = t.sine;
        for (const PlaneMode& m : t.modes)
        {
            Mode mode;
            mode.input = (b0 / omegaK) * m.share * sine;
            mode.lambda = m.lambda;
            mode.pol = std::exp(m.lambda * dt);
            mode.poleFine = std::exp(m.lambda * dtFine);
            // the damper shortens the decay time (Bank 2010, p. 12), it never lengthens it
            const Complex damped(std::min(m.lambda.real(), -w.sigmaDamper), m.lambda.imag());
            mode.poleDamper = std::exp(damped * dt);
            mode.pickupPoint = sine / w.course;
            if (una) mode.pickupUna = sine * struckDisplacement(m, w.course, w.gamma);
            // eq. 16; at the bridge the transverse force acts with cos α (HT4 a)
            mode.bridge = k * pi * w.t0 / w.length * std::cos(w.angle);
            mode.partial = k;
            mode.hz = fk;
            // only what counts: with γ = 0 the horizontal side of a vertical mode differs from zero after the decomposition
            // only in the noise (around 10⁻¹⁷)
            double largest = 0.0;
            for (const Complex& f : m.shape) largest = std::max(largest, std::abs(f));
            for (std::size_t i = 0; i < m.shape.size(); ++i)
                if (m.shape[i] != Complex(0.0, 0.0) && std::abs(m.shape[i]) >= 1e-12 * largest)
                    mode.shape.emplace_back(static_cast<int>(i), m.shape[i]);
            modes.push_back(std::move(mode));
        }
    }
    std::vector<double> sum(mono.size(), 0.0);
    Longitudinal longitudinal(w, modes, fs);

    // --- the contact: hammer and string, eight times finer ---
    const double tempo = hammerTempo(strike.velocityLevel) * strike.tempoFactor;
    double hammerY = 0.0;  // m, positive towards the string
    double hammerV = tempo;
    const auto contactMax = std::min<std::int64_t>(frames, std::llround(kContactMaxS * fs));
    const auto freeRequired = std::max<std::int64_t>(1, std::llround(kFreeS * fs * oversampling));
    std::int64_t free = 0;
    bool touched = false;
    double first = 0.0;
    std::int64_t n = 0;
    const bool forceCourse = measurement != nullptr && measurement->withForceContour;
    if (measurement != nullptr)
    {
        *measurement = HammerMeasurement{};
        measurement->withForceContour = forceCourse;
    }
    // the largest displacement of a string at nine positions (only with `measurement`)
    const auto displacement = [&]() {
        if (measurement == nullptr) return;
        for (int position = 1; position <= 9; ++position)
        {
            double y = 0.0;
            for (const Mode& m : modes) y += std::sin(m.partial * pi * position / 10.0) * m.state.imag();
            measurement->displacementPeakM = std::max(measurement->displacementPeakM, std::abs(y) / w.course);
        }
    };
    const auto measureEnd = std::llround(0.03 * fs);
    // Stulov eq. 2 (HU3-1 c): F = F0·[φ − (ε/τ)·∫φ(ξ)·e^(−(t−ξ)/τ)dξ], φ = (Δy)₊^p, F0 = Q0/(1 − ε) — the
    // memory of the felt as a recursion over the fine step (φ constant per step):
    // I ← I·e^(−Δt/τ) + φ·τ·(1 − e^(−Δt/τ)); with φ standing still I = φ·τ and F = Q0·φ. With ε = 0 the
    // hammer computes as before HU3-1 (F = Q0·φ). Below zero the felt does not pull.
    const double f0Hammer = w.q0 / (1.0 - w.eps);
    const double core = w.tauS > 0.0 ? std::exp(-dtFine / w.tauS) : 0.0;
    double memory = 0.0;
    for (; n < contactMax; ++n)
    {
        double out = 0.0;
        for (const Mode& m : modes) out += m.bridge * m.state.imag();
        if (longitudinal.on()) out += longitudinal.step(modes, dt);
        sum[static_cast<std::size_t>(n)] = out;
        if (n < measureEnd) displacement();
        for (int u = 0; u < oversampling; ++u)
        {
            double stringY = 0.0;
            if (una)
                for (const Mode& m : modes) stringY += (m.pickupUna * m.state).imag();
            else
                for (const Mode& m : modes) stringY += m.pickupPoint * m.state.imag();
            double pressure = (hammerY - stringY) * 1000.0;  // mm
            if (strike.moderatorStiffness > 0.0 && pressure > 0.0)
            {
                // the moderator in series (from IC, family 1 rest, session 4): the compression divides so that
                // both felts carry the same force — Q_m·(δ − δ_H)^p_m = F_H(δ_H), F_H with the memory of the
                // previous step; by bisection
                double bottom = 0.0, top = pressure;
                for (int i = 0; i < 60; ++i)
                {
                    const double center = 0.5 * (bottom + top);
                    const double fh = f0Hammer * (std::pow(center, w.p) - (w.tauS > 0.0 ? w.eps * memory * core / w.tauS : 0.0));
                    const double fm = strike.moderatorStiffness * std::pow(pressure - center, strike.moderatorExponent);
                    if (fh < fm)
                        bottom = center;
                    else
                        top = center;
                }
                pressure = 0.5 * (bottom + top);
            }
            const double phi = pressure > 0.0 ? std::pow(pressure, w.p) : 0.0;
            memory = memory * core + phi * w.tauS * (1.0 - core);
            const double force = std::max(0.0, f0Hammer * (phi - (w.tauS > 0.0 ? w.eps * memory / w.tauS : 0.0)));
            if (forceCourse) measurement->forceN.push_back(force);
            // the modes see the force only in the next step (impulse invariance, eq. 10)
            for (Mode& m : modes) m.state = m.poleFine * (m.state + m.input * (force * dtFine));
            hammerV -= force / w.hammerKg * dtFine;
            hammerY += hammerV * dtFine;
            if (force > 0.0)
            {
                if (measurement != nullptr)
                {
                    const double t = (static_cast<double>(n) * oversampling + u) * dtFine;
                    if (!touched) first = t;
                    measurement->contactS = t - first;
                    measurement->forcePeakN = std::max(measurement->forcePeakN, force);
                }
                touched = true;
                free = 0;
            }
            else if (touched && hammerV < 0.0)
            {
                ++free;
            }
        }
        if (touched && free >= freeRequired)
        {
            ++n;
            break;
        }
    }

    // --- the damper: pieces with a fixed share (half pedal, S306); it does not act during the contact ---
    const std::vector<DamperPiece> pieces = damperPieces(strike);
    const auto segmentAt = [&](std::int64_t frame) {
        std::size_t s = 0;
        while (s + 1 < pieces.size() && pieces[s + 1].fromFrame <= frame) ++s;
        return s;
    };
    const auto segmentEnd = [&](std::size_t s) { return s + 1 < pieces.size() ? std::min(pieces[s + 1].fromFrame, frames) : frames; };

    // --- free with longitudinal force: tick by tick over all modes until the tension has died away ---
    if (longitudinal.on())
    {
        std::vector<Complex> pole(modes.size());
        std::size_t piece = 0;
        std::int64_t changes = n;  // there the poles have to be fetched anew
        const auto longitudinalEnd = std::min<std::int64_t>(frames, std::llround(kLongitudinalMaxS * fs));
        for (; n < longitudinalEnd && !longitudinal.hasDecayed(); ++n)
        {
            if (n >= changes)
            {
                piece = segmentAt(n);
                changes = segmentEnd(piece);
                for (std::size_t i = 0; i < modes.size(); ++i)
                    pole[i] = poleWithDamper(modes[i], w.sigmaDamper, pieces[piece].share, dt);
            }
            if (n < measureEnd) displacement();
            double out = longitudinal.step(modes, dt);
            for (std::size_t i = 0; i < modes.size(); ++i)
            {
                Mode& m = modes[i];
                out += m.bridge * m.state.imag();
                m.state *= pole[i];
            }
            sum[static_cast<std::size_t>(n)] = out;
        }
    }

    // --- free: per mode a decaying phasor, per piece of the damper with its pole ---
    double largest = 0.0;
    for (const Mode& m : modes) largest += std::abs(m.bridge * m.state);
    const double threshold = 1e-7 * largest;
    const std::size_t firstSegment = segmentAt(n);
    for (const Mode& m : modes)
    {
        Complex z = m.state;
        bool silent = false;
        std::int64_t i = n;
        for (std::size_t s = firstSegment; s < pieces.size() && i < frames && !silent; ++s)
        {
            const Complex pol = poleWithDamper(m, w.sigmaDamper, pieces[s].share, dt);
            const std::int64_t end = segmentEnd(s);
            for (; i < end; ++i)
            {
                sum[static_cast<std::size_t>(i)] += m.bridge * z.imag();
                z *= pol;
                if ((i & 63) == 0 && std::abs(m.bridge * z) < threshold)
                {
                    silent = true;
                    break;
                }
            }
        }
    }

    // in units of kHammerForceReference; faded out at the end so that the sound ends at zero
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kFadeOutS * fs)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double value = sum[static_cast<std::size_t>(i)] / kHammerForceReference;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) value *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(value);
    }
}

}  // namespace lumi::core_models::hammer
