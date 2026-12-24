/**
 * @file StruckString.cpp
 * @brief Family 1 (rest): the string core for clavinet, hammered dulcimer, cimbalom (derivation in the header of
 *        `StruckString.hpp`)
 */
#include "InstrumentModels/struckstring/StruckString.hpp"

#include "InstrumentModels/hammer/HammerTone.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace lumi::core_models::struckstring
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kPartialLimit = 0.45;
constexpr int kPartialsMax = 200;
constexpr double kFadeOutS = 0.005;
/// Two partials of both sections couple at the bridge if they are equal within 0.5 % (threshold, set — L4).
constexpr double kBridgeWindow = 0.005;
/// Steel (textbook): μ = ρ·π·d²/4 from the diameter (CL1 a, S183).
constexpr double kSteelDensity = 7850.0;

double lin(const Curve& k, int n)
{
    return valueAtNote(k, n, Scale::Linear);
}

double logw(const Curve& k, int n)
{
    return valueAtNote(k, n, Scale::Logarithmic);
}

int courseAt(const StringPerformance& s, int n)
{
    return std::clamp(static_cast<int>(std::lround(lin(s.course, n))), 1, 5);
}

std::vector<double> courseCent(int n, double c)
{
    std::vector<double> v;
    for (int j = 0; j < n; ++j) v.push_back(n == 1 ? 0.0 : -c / 2.0 + c * j / (n - 1));
    return v;
}

/// A mode of the string during the calculation.
struct SMode
{
    Mode m;
    int partial = 1;
    double hz = 0.0;
    double sigmaEarly = 0.0;  ///< σ of the first stage of this partial (scale of the coupling at the middle bridge)
    double tangent = 0.0; ///< drive by the moving end: g/ω·(−2/(kπ)) per ḧ
    int partner = -1;      ///< index of the mode of the other section
    double weight = 0.0;  ///< |share| (for selecting the strongest one per partial)
};

struct Values
{
    double f0 = 0.0, b = 0.0, sigma1 = 0.0, lateToEarly = 1.0, highDamping = 0.0, cent = 0.0, gamma = 0.0, delta = 0.0, h = 0.0;
    double length = 1.0, mu = 0.001, t0 = 100.0, position = 0.1;
    double dMm = 1.0;  ///< diameter in mm — the weight of the magnetic pickup is d² (CL1 a)
    int course = 1;
};

Values valuesAt(const StringPerformance& s, const StringStroke& a)
{
    const int n = std::clamp(a.note, s.noteMin, s.noteMax);
    Values w;
    w.b = logw(s.inharmonicity, n);
    const double pressure = std::clamp(a.keyPressureCent, 0.0, std::max(0.0, s.keyPressureLimitCent));
    const double hz = a.hz * std::exp2(pressure / 1200.0);
    w.f0 = hz / std::sqrt(1.0 + w.b);
    const double early = logw(s.t60S, n);
    const double late = std::max(early, logw(s.t60LateS, n));
    w.sigma1 = kLn1000 / early;
    w.lateToEarly = early / late;
    w.highDamping = (1.0 / logw(s.decayHigh, n) - 1.0) / 99.0;
    w.course = courseAt(s, n);
    w.cent = lin(s.detuneCent, n);
    w.gamma = lin(s.polarizationAngleDegrees, n) * kPi / 180.0;
    w.delta = lin(s.polarizationCent, n);
    w.h = std::clamp(lin(s.horizontalRatio, n), 0.0, 1.0);
    w.length = logw(s.lengthM, n);
    w.dMm = logw(s.diameterMm, n);
    w.mu = kSteelDensity * kPi * (w.dMm * 1e-3) * (w.dMm * 1e-3) / 4.0;  // CL1 a (S183): from the diameter
    w.t0 = 4.0 * w.length * w.length * w.f0 * w.f0 * w.mu;
    w.position = std::clamp(lin(s.strikePosition, n), 0.0, 1.0);
    return w;
}

/// The modes of a section with fundamental frequency f0 (length L) — like `hammerPartialModes` in the model it follows.
std::vector<SMode> section(const Values& w, double f0, double length, double position, double fs, const std::vector<double>& pickup,
                             bool magnetic, double sigmaExtra, const std::vector<double>& weights = {})
{
    std::vector<SMode> modes;
    const double f1 = f0 * std::sqrt(1.0 + w.b);
    const double b0 = 2.0 / (length * w.mu);
    const double t0 = 4.0 * length * length * f0 * f0 * w.mu;
    for (int k = 1; k <= kPartialsMax; ++k)
    {
        const double fk = k * f0 * std::sqrt(1.0 + w.b * k * k);
        if (fk >= kPartialLimit * fs) break;
        const double omegaK = 2.0 * kPi * fk;
        const double ratio = fk / f1;
        const double sigmaEarly = w.sigma1 * std::max(1.0, 1.0 + w.highDamping * (ratio * ratio - 1.0)) + sigmaExtra;
        const double sigmaString = sigmaEarly * w.lateToEarly;
        const double sigmaV = (sigmaEarly - sigmaString) / w.course;
        std::vector<double> omega;
        for (const double c : courseCent(w.course, w.cent)) omega.push_back(omegaK * std::exp2(c / 1200.0));
        const double sinus = std::sin(k * kPi * position);
        for (const hammer::PlaneMode& e : hammer::planeModes(omega, w.delta, w.gamma, sigmaString, sigmaV, w.h * sigmaV))
        {
            SMode m;
            m.partial = k;
            m.hz = fk;
            m.sigmaEarly = sigmaEarly;
            m.weight = std::abs(e.share);
            m.m.lambda = e.lambda;
            m.m.input = (b0 / omegaK) * e.share * sinus;
            m.m.pickupPoint = sinus / w.course;
            m.tangent = (std::abs(e.share) > 0.0 ? (e.share / omegaK).real() : 0.0) * (-2.0 / (k * kPi));
            if (magnetic)
            {
                double sum = 0.0;
                for (std::size_t i = 0; i < pickup.size(); ++i)  // x from the bridge
                    sum += (i < weights.size() ? weights[i] : 1.0) * std::sin(k * kPi * (1.0 - pickup[i]));
                // velocity at the pickups, weighted with d² (CL1 a, S183: the pickup sees the volume of the string)
                m.m.out = e.lambda * e.share * sum * (w.dMm * w.dMm);
            }
            else
                m.m.out = Complex(k * kPi * t0 / length, 0.0);  // force at the bridge (Bank 2010 eq. 16)
            modes.push_back(m);
        }
    }
    return modes;
}

}  // namespace

std::int64_t stringTail(const StringPerformance& s, const StringStroke& a, std::int64_t maxFrames)
{
    const int n = std::clamp(a.note, s.noteMin, s.noteMax);
    const Values w = valuesAt(s, a);
    double sigma = w.sigma1 * w.lateToEarly;
    if (s.wholePerSounding > 1.0) sigma = std::max(sigma, kLn1000 / logw(s.yarnT60S, n));
    if (s.damper && a.damped) sigma = std::max(sigma, kLn1000 / logw(s.damperT60S, n));
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::ceil(kLn1000 / sigma * a.rate)), 1, std::max<std::int64_t>(1, maxFrames));
}

void computeStringTone(const StringPerformance& s, const StringStroke& a, std::vector<float>& mono, std::int64_t frames, StringMeasurement* measurement)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0) return;
    const int note = std::clamp(a.note, s.noteMin, s.noteMax);
    const double fs = a.rate;
    const double dt = 1.0 / fs;
    const Values w = valuesAt(s, a);
    const bool magnetic = s.pickupPoint == PickupPoint::Magnetic;
    const double slider = std::clamp(a.slider, 0.0, 1.0) * kLn1000 / logw(s.sliderT60S, note);
    // the struck section
    const double division = s.bridgeDivision > 0.0 ? s.bridgeDivision : 1.0;
    // the pickup selection as weights (bridge = index 0, middle = index 1)
    std::vector<double> weights(s.pickupPositions.size(), 1.0);
    if (weights.size() >= 2)
    {
        if (a.pickupSelection == PickupSelection::Bridge) weights[1] = 0.0;
        if (a.pickupSelection == PickupSelection::Middle) weights[0] = 0.0;
        if (a.pickupSelection == PickupSelection::OutOfPhase) weights[1] = -1.0;
    }
    std::vector<SMode> modes = section(w, w.f0, w.length, w.position, fs, s.pickupPositions, magnetic, slider, weights);
    // the other section behind the middle bridge: L_b = L_a·(1 − t)/t, f_b = f_a·t/(1 − t); it is excited only via the
    // bridge — the strongest modes of two partials at the same pitch are coupled
    std::vector<SMode> partner;
    if (s.bridgeDivision > 0.0 && s.bridgeDivision < 1.0)
    {
        const double lb = w.length * (1.0 - division) / division;
        const double fb = w.f0 * w.length / lb;
        std::vector<SMode> b = section(w, fb, lb, 0.5, fs, s.pickupPositions, magnetic, 0.0, weights);
        for (SMode& sb : b)
        {
            // the strongest mode of the partial of b
            bool strongest = true;
            for (const SMode& x : b)
                if (x.partial == sb.partial && x.weight > sb.weight) strongest = false;
            if (!strongest) continue;
            int best = -1;
            for (std::size_t i = 0; i < modes.size(); ++i)
            {
                if (modes[i].partner >= 0 || std::abs(modes[i].hz - sb.hz) > kBridgeWindow * sb.hz) continue;
                if (best < 0 || modes[i].weight > modes[static_cast<std::size_t>(best)].weight) best = static_cast<int>(i);
            }
            if (best < 0) continue;
            sb.m.input = 0.0;
            modes[static_cast<std::size_t>(best)].partner = static_cast<int>(partner.size());
            partner.push_back(sb);
        }
    }
    // Sympathetic resonance (per clip): the strongest mode of each partial to the nearest mode of another course
    // (within 0.5 %)
    std::vector<SMode> selectedModes;
    std::vector<int> selectedIndex(modes.size(), -1);
    // (with a damper bar and without the pedal the damper lies on all courses: no sympathetic resonance)
    if (a.sympatheticResonance && s.sympatheticResonance && s.excitation == Excitation::Mallet && !(s.damper && a.damped))
    {
        std::vector<SMode> candidates;
        for (int c = s.noteMin; c <= s.noteMax; ++c)
        {
            if (c == note) continue;
            StringStroke ac = a;
            ac.note = c;
            ac.hz = 440.0 * std::exp2((c - 69) / 12.0);
            ac.keyPressureCent = 0.0;
            const Values wc = valuesAt(s, ac);
            const std::vector<SMode> b = section(wc, wc.f0, wc.length, 0.5, fs, s.pickupPositions, magnetic, 0.0, weights);
            for (const SMode& x : b)
            {
                bool strongest = true;
                for (const SMode& y : b)
                    if (y.partial == x.partial && y.weight > x.weight) strongest = false;
                if (!strongest) continue;
                candidates.push_back(x);
                candidates.back().m.input = 0.0;
            }
        }
        std::vector<bool> taken(candidates.size(), false);
        for (std::size_t j = 0; j < modes.size(); ++j)
        {
            bool strongest = true;
            for (const SMode& y : modes)
                if (y.partial == modes[j].partial && y.weight > modes[j].weight) strongest = false;
            if (!strongest) continue;
            int best = -1;
            double distance = kBridgeWindow;
            for (std::size_t k = 0; k < candidates.size(); ++k)
            {
                if (taken[k]) continue;
                const double d = std::abs(candidates[k].hz - modes[j].hz) / modes[j].hz;
                if (d < distance)
                {
                    distance = d;
                    best = static_cast<int>(k);
                }
            }
            if (best < 0) continue;
            taken[static_cast<std::size_t>(best)] = true;
            selectedIndex[j] = static_cast<int>(selectedModes.size());
            selectedModes.push_back(candidates[static_cast<std::size_t>(best)]);
        }
    }
    std::vector<Mode> bm;
    for (const SMode& m : modes) bm.push_back(m.m);
    ModalBank bank(bm, fs);
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    std::int64_t n = 0;
    const double tempo = s.tempoMax * std::pow(10.0, std::clamp(a.velocityLevel, -40, 0) / 20.0);
    double h = 0.0;  // the displacement at the tangent
    if (s.excitation == Excitation::Mallet)
    {
        std::vector<double> impulse;
        const ImpulseMeasurement st = applyImpulse(bank, s.mallet, tempo, impulse, s.oversampling);
        n = std::min<std::int64_t>(frames, st.frames);
        for (std::int64_t i = 0; i < n; ++i) sum[static_cast<std::size_t>(i)] = impulse[static_cast<std::size_t>(i)];
        if (measurement != nullptr)
        {
            measurement->contactS = st.contactS;
            measurement->forcePeakN = st.forcePeakN;
        }
    }
    else
    {
        // the tangent: h(t) = d/2·(1 − cos(πt/τ)), τ = d/v, ḧ = d/2·(π/τ)²·cos(πt/τ); the modes driven with −2/(kπ)·ḧ
        const double d = s.tangentTravelMm * 1e-3;
        const double tau = d / std::max(tempo, 1e-6);
        const int u = std::max(1, s.oversampling);
        const double dtFine = dt / u;
        std::vector<Mode>& m = bank.modes();
        std::vector<Complex> poleFine(m.size());
        for (std::size_t j = 0; j < m.size(); ++j) poleFine[j] = std::exp(m[j].lambda * dtFine);
        const auto steps = static_cast<std::int64_t>(std::ceil(tau / dtFine));
        for (std::int64_t i = 0; i < steps; ++i)
        {
            if (i % u == 0 && n < frames) sum[static_cast<std::size_t>(n++)] = bank.output();
            const double t = (i + 0.5) * dtFine;
            const double acceleration = 0.5 * d * (kPi / tau) * (kPi / tau) * std::cos(kPi * t / tau);
            for (std::size_t j = 0; j < m.size(); ++j) m[j].state = poleFine[j] * (m[j].state + modes[j].tangent * acceleration * dtFine);
        }
        // onto the coarse tick: the fine steps up to the next full tick free
        const std::int64_t rest = (u - steps % u) % u;
        for (std::int64_t i = 0; i < rest; ++i)
            for (std::size_t j = 0; j < m.size(); ++j) m[j].state *= poleFine[j];
        h = d;
        if (measurement != nullptr) measurement->contactS = tau;
    }

    // --- free: tick by tick (pairs at the middle bridge, damper) until the release or the end ---
    std::vector<Mode>& m = bank.modes();
    const double sigmaD = s.damper && a.damped ? kLn1000 / logw(s.damperT60S, note) : 0.0;
    std::vector<Complex> zp(partner.size(), Complex(0.0, 0.0));
    std::vector<std::array<Complex, 4>> pair(m.size()), pairD(m.size());
    std::vector<Complex> pol(m.size()), polD(m.size());
    for (std::size_t j = 0; j < m.size(); ++j)
    {
        pol[j] = std::exp(m[j].lambda * dt);
        const Complex ld(std::min(m[j].lambda.real(), -sigmaD), m[j].lambda.imag());
        polD[j] = std::exp(ld * dt);
        const int p = modes[j].partner;
        if (p < 0) continue;
        const Complex c(-s.centerBridgeCoupling * modes[j].sigmaEarly, 0.0);
        pair[j] = pairStepWith(m[j].lambda, partner[static_cast<std::size_t>(p)].m.lambda, c, dt);
        pairD[j] = pairStepWith(ld, partner[static_cast<std::size_t>(p)].m.lambda, c, dt);
    }
    // the pairs of the sympathetic resonance: without a partner at the middle bridge exact, with one only the coupling
    // (split, see header)
    std::vector<Complex> zm(selectedModes.size(), Complex(0.0, 0.0));
    std::vector<Complex> polM(selectedModes.size());
    for (std::size_t k = 0; k < selectedModes.size(); ++k) polM[k] = std::exp(selectedModes[k].m.lambda * dt);
    std::vector<std::array<Complex, 4>> pairM(m.size()), pairMD(m.size());
    for (std::size_t j = 0; j < m.size(); ++j)
    {
        const int q = selectedIndex[j];
        if (q < 0) continue;
        const Complex c(-s.sympatheticCoupling * modes[j].sigmaEarly, 0.0);
        if (modes[j].partner < 0)
        {
            const Complex ld(std::min(m[j].lambda.real(), -sigmaD), m[j].lambda.imag());
            pairM[j] = pairStepWith(m[j].lambda, selectedModes[static_cast<std::size_t>(q)].m.lambda, c, dt);
            pairMD[j] = pairStepWith(ld, selectedModes[static_cast<std::size_t>(q)].m.lambda, c, dt);
        }
        else
        {
            const Complex ch = std::cosh(c * dt), sh = std::sinh(c * dt);
            pairM[j] = pairMD[j] = {ch, sh, sh, ch};
        }
    }
    const bool clavinet = s.excitation == Excitation::Tangent && s.wholePerSounding > 1.0;
    const std::int64_t end = clavinet ? std::min(frames, std::max(n, a.hold)) : frames;
    // the modes without a partner by phasors (like the model it follows), the pairs tick by tick
    {
        std::vector<Mode> alone;
        std::vector<std::size_t> index;
        for (std::size_t j = 0; j < m.size(); ++j)
            if (modes[j].partner < 0 && selectedIndex[j] < 0)
            {
                alone.push_back(m[j]);
                index.push_back(j);
            }
        const ModalBank free(alone, fs);
        free.ringOut(sum, n, end, sigmaD > 0.0 ? a.hold : -1, sigmaD);
        // the state at the end (for the release of the clavinet): advanced in closed form
        if (clavinet)
            for (std::size_t i = 0; i < index.size(); ++i)
                m[index[i]].state *= std::exp(m[index[i]].lambda * (static_cast<double>(end - n) * dt));
    }
    if (!partner.empty() || !selectedModes.empty())
        for (std::int64_t i = n; i < end; ++i)
        {
            const bool d = sigmaD > 0.0 && i >= a.hold;
            double out = 0.0;
            for (std::size_t j = 0; j < m.size(); ++j)
            {
                const int p = modes[j].partner;
                const int q = selectedIndex[j];
                if (p < 0 && q < 0) continue;
                out += (m[j].out * m[j].state).imag();
                if (p >= 0)
                {
                    Complex& b = zp[static_cast<std::size_t>(p)];
                    out += (partner[static_cast<std::size_t>(p)].m.out * b).imag();
                    const std::array<Complex, 4>& e = d ? pairD[j] : pair[j];
                    const Complex za = m[j].state;
                    m[j].state = e[0] * za + e[1] * b;
                    b = e[2] * za + e[3] * b;
                }
                if (q >= 0)
                {
                    Complex& b = zm[static_cast<std::size_t>(q)];
                    out += (selectedModes[static_cast<std::size_t>(q)].m.out * b).imag();
                    const std::array<Complex, 4>& e = d ? pairMD[j] : pairM[j];
                    if (p >= 0) b *= polM[static_cast<std::size_t>(q)];  // split: first the own motion, then the coupling
                    const Complex za = m[j].state;
                    m[j].state = e[0] * za + e[1] * b;
                    b = e[2] * za + e[3] * b;
                }
            }
            sum[static_cast<std::size_t>(i)] += out;
        }

    // --- clavinet: release — the sounding part and the silent one (a straight line to h) projected onto the whole
    // string ---
    if (clavinet && end < frames)
    {
        const double ls = w.length;
        const double lg = ls * s.wholePerSounding;
        const double ln = lg - ls;
        const double fg = w.f0 * ls / lg;
        const double bg = w.b * (ls / lg) * (ls / lg);  // B ∝ 1/L² (same string, same tension)
        const double sigmaG = kLn1000 / logw(s.yarnT60S, note);
        const int points = 1500;
        std::vector<double> y(points + 1), v(points + 1);
        for (int i = 0; i <= points; ++i)
        {
            const double x = lg * i / points;  // from the winding (x = 0) to the bridge
            if (x <= ln)
            {
                y[static_cast<std::size_t>(i)] = h * x / ln;
                v[static_cast<std::size_t>(i)] = 0.0;
                continue;
            }
            const double xs = x - ln;  // in the sounding part, from the tangent on
            double yy = h * (1.0 - xs / ls), vv = 0.0;
            for (std::size_t j = 0; j < m.size(); ++j)
            {
                const double sn = std::sin(modes[j].partial * kPi * xs / ls);
                yy += m[j].state.imag() * sn;
                vv += (m[j].lambda * m[j].state).imag() * sn;
            }
            y[static_cast<std::size_t>(i)] = yy;
            v[static_cast<std::size_t>(i)] = vv;
        }
        std::vector<Mode> whole;
        for (int k = 1; k <= kPartialsMax; ++k)
        {
            const double fk = k * fg * std::sqrt(1.0 + bg * k * k);
            if (fk >= kPartialLimit * fs) break;
            // trapezoidal rule: a_k = (2/L)∫y·sin(kπx/L)dx
            double ak = 0.0, bk = 0.0;
            for (int i = 0; i <= points; ++i)
            {
                const double weight = (i == 0 || i == points) ? 0.5 : 1.0;
                const double sn = std::sin(k * kPi * i / points);
                ak += weight * y[static_cast<std::size_t>(i)] * sn;
                bk += weight * v[static_cast<std::size_t>(i)] * sn;
            }
            ak *= 2.0 / points;
            bk *= 2.0 / points;
            const double sigma = std::max(sigmaG, w.sigma1) + slider;
            Mode g;
            g.lambda = Complex(-sigma, 2.0 * kPi * fk);
            // Im(z) = a, Im(λz) = b → z = (b − λ_r·a)/λ_i + i·a
            g.state = Complex((bk - g.lambda.real() * ak) / g.lambda.imag(), ak);
            if (magnetic)
            {
                double s2 = 0.0;
                for (std::size_t q = 0; q < s.pickupPositions.size(); ++q)
                    s2 += weights[q] * std::sin(k * kPi * (ln + (1.0 - s.pickupPositions[q]) * ls) / lg);
                g.out = g.lambda * s2;
            }
            else
                g.out = Complex(k * kPi * 4.0 * lg * fg * fg * w.mu, 0.0);
            whole.push_back(g);
        }
        if (measurement != nullptr && !whole.empty()) measurement->hzAfterRelease = whole.front().lambda.imag() / (2.0 * kPi);
        const ModalBank free(whole, fs);
        free.ringOut(sum, end, frames);
    }
    if (s.amplifier)
    {
        // second-order shelf filters (Bristow-Johnson, S = 1): low −3 dB at 130 Hz, high +3 dB at 4 kHz
        const auto shelf = [&](double f0, double db, bool highDamping) {
            const double aa = std::pow(10.0, db / 40.0), w0 = 2.0 * kPi * f0 / fs, cw = std::cos(w0), al = std::sin(w0) / 2.0 * std::sqrt(2.0);
            const double sq = 2.0 * std::sqrt(aa) * al, sg = highDamping ? 1.0 : -1.0;
            const double b0 = aa * ((aa + 1.0) + sg * (aa - 1.0) * cw + sq), b1 = -2.0 * sg * aa * ((aa - 1.0) + sg * (aa + 1.0) * cw),
                         b2 = aa * ((aa + 1.0) + sg * (aa - 1.0) * cw - sq), a0 = (aa + 1.0) - sg * (aa - 1.0) * cw + sq,
                         a1 = 2.0 * sg * ((aa - 1.0) - sg * (aa + 1.0) * cw), a2 = (aa + 1.0) - sg * (aa - 1.0) * cw - sq;
            double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
            for (double& x : sum)
            {
                const double y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
                x2 = x1;
                x1 = x;
                y2 = y1;
                y1 = y;
                x = y;
            }
        };
        shelf(130.0, -3.0, false);
        shelf(4000.0, 3.0, true);
    }
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kFadeOutS * fs)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        double value = sum[static_cast<std::size_t>(i)] / s.outputReference;
        const std::int64_t rest = frames - 1 - i;
        if (rest < fade) value *= static_cast<double>(rest) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(i)] = static_cast<float>(value);
    }
}

void computeStringClip(const StringPerformance& s, const std::vector<StringClipNote>& notes, std::vector<float>& mono, std::int64_t frames)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    std::vector<double> sum(mono.size(), 0.0);
    for (const StringClipNote& cn : notes)
    {
        StringStroke a = cn.stroke;
        a.sympatheticResonance = true;
        const auto from = static_cast<std::int64_t>(std::llround(std::max(0.0, cn.fromS) * a.rate));
        if (from >= frames) continue;
        std::vector<float> tone;
        computeStringTone(s, a, tone, frames - from);
        for (std::size_t i = 0; i < tone.size(); ++i) sum[static_cast<std::size_t>(from) + i] += tone[i];
    }
    for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = static_cast<float>(sum[i]);
}

void sanitizeStringPerformance(StringPerformance& s, const StringPerformance& v)
{
    const auto r = [&](Curve& k, double from, double to, const Curve& e) { sanitizeCurve(k, from, to, e, kStringKeyRangeMin, kStringKeyRangeMax); };  // KL4-1 a: the key range of the table
    r(s.lengthM, 0.02, 8.0, v.lengthM);
    r(s.diameterMm, 0.05, 5.0, v.diameterMm);
    r(s.inharmonicity, 1e-7, 0.1, v.inharmonicity);
    r(s.t60S, 0.01, 120.0, v.t60S);
    r(s.t60LateS, 0.01, 120.0, v.t60LateS);
    r(s.decayHigh, 0.001, 1.0, v.decayHigh);
    r(s.course, 1.0, 5.0, v.course);
    r(s.detuneCent, 0.0, 20.0, v.detuneCent);
    r(s.polarizationAngleDegrees, 0.0, 90.0, v.polarizationAngleDegrees);
    // δ ≥ 0.01 cents if γ > 0: otherwise the planes are degenerate (L11, following S163)
    r(s.polarizationCent, 0.01, 20.0, v.polarizationCent);
    r(s.horizontalRatio, 0.0, 1.0, v.horizontalRatio);
    r(s.strikePosition, 0.0, 1.0, v.strikePosition);
    r(s.damperT60S, 0.01, 10.0, v.damperT60S);
    r(s.yarnT60S, 0.01, 10.0, v.yarnT60S);
    r(s.sliderT60S, 0.01, 10.0, v.sliderT60S);
    s.tempoMax = std::clamp(s.tempoMax, 0.01, 20.0);
    s.tangentTravelMm = std::clamp(s.tangentTravelMm, 0.01, 10.0);
    s.bridgeDivision = std::clamp(s.bridgeDivision, 0.0, 0.95);
    s.wholePerSounding = std::clamp(s.wholePerSounding, 1.0, 4.0);
    s.keyPressureLimitCent = std::clamp(s.keyPressureLimitCent, 0.0, 100.0);
    s.oversampling = std::clamp(s.oversampling, 1, 256);
}

}  // namespace lumi::core_models::struckstring
