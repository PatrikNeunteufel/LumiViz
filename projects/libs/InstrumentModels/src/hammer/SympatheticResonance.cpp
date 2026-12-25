/**
 * @file SympatheticResonance.cpp
 * @brief InstrumentModels, core `hammerString`: the sympathetic resonance of the undamped strings (31e-2, MS1 a, MS2 a)
 *
 * The calculation follows `Model::compute` of the prototype (`proben/2026-12-21_S302_mitschwingen_probe.cpp`); unlike there
 * the dampers change exactly on the tick (the prototype: on a grid of 128 ticks), the body of a key computes for
 * `bodyS` after its last force instead of a fixed 1 s, and a string at rest becomes zero — so the result depends only
 * on the stretches, not on the placement of the blocks, and windows add up to the whole.
 */
#include "InstrumentModels/hammer/SympatheticResonance.hpp"

#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/hammer/BackReaction.hpp"
#include "InstrumentCore/Curve.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace lumi::core_models::hammer
{

namespace
{

constexpr int kKeyCount = kKeyMax - kKeyMin + 1;  // 88
constexpr int kBlock = 128;
constexpr double kLn1000 = 6.907755278982137;
/// The share of a course mode from which it counts for the losses of a partial (like the prototype).
constexpr double kShareCounts = 0.02;

/// −120 dB as a factor of the time until −60 dB.
constexpr double kThresholdPer60 = kSympatheticThresholdDb / 60.0;

/// The step of the string's damper at time `t` (0 = closed, `kDamperSteps` = free); `slot` runs along (the stretches are
/// ordered, `t` increases).
int levelAt(const std::vector<OpenStretch>& stretches, std::size_t& slot, std::int64_t t)
{
    while (slot < stretches.size() && stretches[slot].to <= t) ++slot;
    return slot < stretches.size() && stretches[slot].from <= t ? std::clamp(stretches[slot].velocityLevel, 0, kDamperSteps) : 0;
}

}  // namespace

SympatheticResonance::SympatheticResonance(const HammerString& stringIndex, int undampedFrom, const SympatheticBody& body, int rate,
                           double limitHz, bool limited, const Bridge* bridge)
    : m_rate(rate), m_undampedFrom(undampedFrom)
{
    const double pi = std::numbers::pi;
    const double dt = 1.0 / rate;
    // the bridge point per key
    std::vector<int> point(kKeyCount, -1);
    for (std::size_t p = 0; p < body.bridgeKeys.size(); ++p)
    {
        const int j = body.bridgeKeys[p] - kKeyMin;
        if (j >= 0 && j < kKeyCount && point[static_cast<std::size_t>(j)] < 0) point[static_cast<std::size_t>(j)] = static_cast<int>(p);
    }
    const auto shapeAt = [&](const SympatheticBody::Mode& mode, int j) {
        const int p = point[static_cast<std::size_t>(j)];
        return p >= 0 && static_cast<std::size_t>(p) < mode.shape.size() ? mode.shape[static_cast<std::size_t>(p)] : 0.0;
    };
    double slowest = std::numeric_limits<double>::infinity();
    for (const SympatheticBody::Mode& k : body.modes)
    {
        if (k.hz > limitHz || k.hz <= 0.0) continue;
        const double w = 2.0 * pi * k.hz;
        const double sigma = 0.5 * k.loss * w;
        slowest = std::min(slowest, sigma);
        const std::complex<double> p = std::exp(std::complex<double>(-sigma, w) * dt);
        for (int j = 0; j < kKeyCount; ++j) m_phi.push_back(static_cast<float>(shapeAt(k, j)));
        m_pr.push_back(static_cast<float>(p.real()));
        m_pi.push_back(static_cast<float>(p.imag()));
        m_in.push_back(static_cast<float>(dt / w));
        m_w2.push_back(static_cast<float>(w * w));
        for (std::size_t c = 0; c < 2; ++c)
        {
            m_gr[c].push_back(static_cast<float>(k.radiation[c].real()));
            m_gi[c].push_back(static_cast<float>(k.radiation[c].imag()));
        }
        ++m_m;
    }
    m_bodyS = std::isfinite(slowest) && slowest > 0.0 ? kThresholdPer60 * kLn1000 / slowest : 0.0;
    m_bodyTicks = static_cast<std::int64_t>(std::ceil(m_bodyS * rate));

    m_from.push_back(0);
    for (int j = 0; j < kKeyCount; ++j)
    {
        HammerStrike a;
        a.key = kKeyMin + j;
        a.hz = 440.0 * std::exp2((a.key - 69) / 12.0);
        a.rate = 48000;  // the partials as in the tone at 48 kHz, here only up to the limit
        if (bridge != nullptr) a.braking = backReaction(stringIndex, a.key, *bridge);  // 31i-8: the same modes as in the tone
        const double b = valueAtNote(stringIndex.inharmonicity, a.key, Scale::Logarithmic);
        const double length = valueAtNote(stringIndex.stringLengthM, a.key, Scale::Logarithmic);
        const double mu = valueAtNote(stringIndex.stringMassGm, a.key, Scale::Logarithmic) * 1e-3;
        const double f0 = a.hz / std::sqrt(1.0 + b);
        const double t0 = 4.0 * length * length * f0 * f0 * mu;  // tension from length, mass and fundamental
        const double dampS = valueAtNote(stringIndex.damperS, a.key, Scale::Logarithmic);
        const double sigmaD = kLn1000 / dampS;
        m_damperS.push_back(dampS);
        m_restTicks.push_back(static_cast<std::int64_t>(std::ceil(kThresholdPer60 * dampS * rate)));
        const int course = courseAt(stringIndex, a.key);
        const double angle = valueAtNote(stringIndex.bridgeAngleDegrees, a.key, Scale::Linear) * pi / 180.0;
        double silent = 0.0;
        double slow = std::numeric_limits<double>::infinity();
        for (const PartialModes& t : hammerPartialModes(stringIndex, a))
        {
            if (t.hz > limitHz) break;
            const double w = 2.0 * pi * t.hz;
            const double atBridge = t0 * t.partial * pi / length * std::cos(angle);
            double c = course * atBridge * atBridge * 2.0 / (length * mu) / w;  // N per (m·s): sine response of the force
            double early = 0.0;
            for (const PlaneMode& e : t.modes)
                if (std::abs(e.share) > kShareCounts)
                {
                    early = std::max(early, -e.lambda.real());
                    slow = std::min(slow, -e.lambda.real());
                }
            // the loss at the bridge from the compliance of the body (all modes of the file), MS2 a
            std::complex<double> h{0.0, 0.0};
            for (const SympatheticBody::Mode& k : body.modes)
            {
                const double wn = 2.0 * pi * k.hz;
                const double phi = shapeAt(k, j);
                h += phi * phi / std::complex<double>(wn * wn - w * w, k.loss * wn * w);
            }
            const double im = -0.5 * c * h.imag();
            SympatheticCoupling kp{a.key, t.partial, t.hz, im, early, 1.0};
            if (limited && im > early && im > 0.0) kp.factor = early / im;
            c *= kp.factor;
            m_coupling.push_back(kp);
            for (const PlaneMode& e : t.modes)
            {
                const std::complex<double> p = std::exp(e.lambda * dt);
                const std::complex<double> q = std::exp(std::complex<double>(std::min(e.lambda.real(), -sigmaD), e.lambda.imag()) * dt);
                const std::complex<double> g = e.share * c * dt;
                silent += (p * g / (1.0 - p)).imag();
                m_lambda.push_back(e.lambda);
                m_input.push_back(g);
                m_sr.push_back(static_cast<float>(p.real()));
                m_si.push_back(static_cast<float>(p.imag()));
                m_dr.push_back(static_cast<float>(q.real()));
                m_di.push_back(static_cast<float>(q.imag()));
                m_cr.push_back(static_cast<float>(g.real()));
                m_ci.push_back(static_cast<float>(g.imag()));
            }
        }
        m_from.push_back(static_cast<int>(m_sr.size()));
        m_static.push_back(static_cast<float>(silent));
        m_ringS.push_back(std::isfinite(slow) && slow > 0.0 ? kLn1000 / slow : 0.0);
    }
}

SympatheticResonance::StepPoles SympatheticResonance::polesAt(int velocityLevel) const
{
    const double dt = 1.0 / m_rate;
    const double share = damperShare(velocityLevel, false);
    StepPoles pole;
    pole.re.resize(m_lambda.size());
    pole.im.resize(m_lambda.size());
    pole.staticPart.resize(kKeyCount);
    for (std::size_t j = 0; j < static_cast<std::size_t>(kKeyCount); ++j)
    {
        const double sigmaD = kLn1000 / m_damperS[j];
        double silent = 0.0;
        for (auto k = static_cast<std::size_t>(m_from[j]); k < static_cast<std::size_t>(m_from[j + 1]); ++k)
        {
            const double sigma = -m_lambda[k].real();
            const std::complex<double> p =
                std::exp(std::complex<double>(-(sigma + (std::max(sigma, sigmaD) - sigma) * share), m_lambda[k].imag()) * dt);
            silent += (p * m_input[k] / (1.0 - p)).imag();
            pole.re[k] = static_cast<float>(p.real());
            pole.im[k] = static_cast<float>(p.imag());
        }
        pole.staticPart[j] = static_cast<float>(silent);
    }
    return pole;
}

double SympatheticResonance::damperS(int key) const
{
    const int j = key - kKeyMin;
    return j >= 0 && j < kKeyCount ? m_damperS[static_cast<std::size_t>(j)] : 0.0;
}

double SympatheticResonance::ringS(int key) const
{
    const int j = key - kKeyMin;
    return j >= 0 && j < kKeyCount ? m_ringS[static_cast<std::size_t>(j)] : 0.0;
}

SympatheticReach SympatheticResonance::reach(const OpenStrings& open, std::int64_t forceEnd, double belowDb) const
{
    SympatheticReach r;
    const std::int64_t excitationEnd = forceEnd + m_bodyTicks;
    std::int64_t silent = forceEnd;
    for (int j = 0; j < kKeyCount; ++j)
    {
        const auto J = static_cast<std::size_t>(j);
        if (m_from[J + 1] == m_from[J]) continue;  // no partial up to the limit: it does not resonate
        const double ringSamples = m_ringS[J] * m_rate;
        if (kKeyMin + j >= m_undampedFrom)
        {
            silent = std::max(silent, excitationEnd + static_cast<std::int64_t>(std::ceil(belowDb / 60.0 * ringSamples)));
            continue;
        }
        static const std::vector<OpenStretch> kNone;
        const std::vector<OpenStretch>& s = J < open.size() ? open[J] : kNone;
        // open while the body carries force?
        const bool excited = std::any_of(s.begin(), s.end(), [&](const OpenStretch& x) { return x.from < excitationEnd && x.to > 0; });
        if (!excited) continue;
        r.keys.push_back(kKeyMin + j);
        // from the end of the excitation on: open, the level falls with its own time, closed, with the faster one
        const double openPerSample = 60.0 / std::max(ringSamples, 1.0);
        const double closedPer = std::max(openPerSample, 60.0 / std::max(m_damperS[J] * m_rate, 1.0));
        double level = 0.0;
        std::int64_t t = excitationEnd;
        std::size_t i = 0;
        while (level > -belowDb)
        {
            while (i < s.size() && s[i].to <= t) ++i;
            const bool isOpen = i < s.size() && s[i].from <= t;
            const std::int64_t next = isOpen ? s[i].to : i < s.size() ? s[i].from : std::numeric_limits<std::int64_t>::max();
            // on a step in between the share of the damper (S306); free exactly `openPerSample`
            const double per = isOpen ? openPerSample + (closedPer - openPerSample) * damperShare(s[i].velocityLevel, false) : closedPer;
            const double untilSilent = (level + belowDb) / per;
            if (static_cast<double>(next - t) >= untilSilent)
            {
                t += static_cast<std::int64_t>(std::ceil(untilSilent));
                break;
            }
            level -= per * static_cast<double>(next - t);
            t = next;
        }
        r.to.push_back(t);
        silent = std::max(silent, t);
    }
    r.end = silent + m_bodyTicks;
    return r;
}

std::vector<float> SympatheticResonance::compute(const std::vector<SympatheticSource>& sources, const OpenStrings& open,
                                        std::int64_t maximum, double silenceDb) const
{
#if defined(__clang__)
#pragma clang fp reassociate(on)
#endif
    using Real = float;
    const auto M = static_cast<std::size_t>(m_m);
    if (maximum <= 0 || sources.empty()) return {};
    std::vector<Real> out(static_cast<std::size_t>(2 * maximum), 0.0f);

    // the changes of the dampers: a new section starts there
    std::vector<std::int64_t> changes;
    for (std::size_t j = 0; j < open.size() && j < static_cast<std::size_t>(kKeyCount); ++j)
        for (const OpenStretch& s : open[j])
        {
            changes.push_back(s.from);
            changes.push_back(s.to);
        }
    std::sort(changes.begin(), changes.end());
    changes.erase(std::unique(changes.begin(), changes.end()), changes.end());

    // the forces per key; until when does their body compute?
    std::vector<std::vector<const SympatheticSource*>> perKey(kKeyCount);
    std::vector<std::int64_t> bodyEnd(kKeyCount, -1);
    std::int64_t forceEnd = 0;
    for (const SympatheticSource& q : sources)
    {
        const int j = q.key - kKeyMin;
        if (j < 0 || j >= kKeyCount || q.force.empty()) continue;
        const auto J = static_cast<std::size_t>(j);
        perKey[J].push_back(&q);
        const std::int64_t e = q.start + static_cast<std::int64_t>(q.force.size());
        bodyEnd[J] = std::max(bodyEnd[J], e + m_bodyTicks);
        forceEnd = std::max(forceEnd, e);
    }

    std::vector<std::vector<Real>> br(kKeyCount), bi(kKeyCount);  // the body per key with force
    std::vector<Real> zr(m_sr.size(), 0.0f), zi(m_sr.size(), 0.0f);
    std::vector<Real> or_(M, 0.0f), oi(M, 0.0f);
    std::vector<std::int64_t> restsFrom(kKeyCount, -1);
    std::vector<std::size_t> slot(kKeyCount, 0);
    std::vector<int> states(kKeyCount, 0);  // 0 at rest, 1 closed and ringing out, 2 open (also half, `velocityLevel`)
    std::vector<int> velocityLevel(kKeyCount, 0);  // the step of the damper while it is open
    std::array<StepPoles, kDamperSteps> half;  // the poles of the steps in between, computed on first use
    std::vector<char> excited(kKeyCount, 0);  // has been open while the body carried force (since it was last at rest)
    std::vector<Real> u(static_cast<std::size_t>(kBlock) * kKeyCount), f(static_cast<std::size_t>(kBlock) * kKeyCount);
    std::vector<Real> q(static_cast<std::size_t>(kBlock) * M), force(kBlock);
    std::vector<int> openList, soundingList;
    openList.reserve(kKeyCount);
    soundingList.reserve(kKeyCount);
    std::size_t nextChange = 0;
    Real peak = 0.0f;
    const auto threshold = static_cast<Real>(std::pow(10.0, -silenceDb / 20.0));
    std::int64_t lastLoud = 0;  // the last tick above the threshold
    const auto halfSecond = static_cast<std::int64_t>(m_rate / 2);
    std::int64_t t0 = 0;
    for (; t0 < maximum;)
    {
        while (nextChange < changes.size() && changes[nextChange] <= t0) ++nextChange;
        std::int64_t t1 = std::min<std::int64_t>(t0 + kBlock, maximum);
        if (nextChange < changes.size()) t1 = std::min(t1, changes[nextChange]);
        const int n = static_cast<int>(t1 - t0);

        // does the body carry force from the sources in this section?
        const bool body = std::any_of(bodyEnd.begin(), bodyEnd.end(), [t0](std::int64_t b) { return b > t0; });
        // the state of the strings in this section; a string is computed only if it was excited — one that was never open
        // while the body carried force stays exactly zero
        openList.clear();
        soundingList.clear();
        for (int j = 0; j < kKeyCount; ++j)
        {
            const auto J = static_cast<std::size_t>(j);
            velocityLevel[J] = kKeyMin + j >= m_undampedFrom ? kDamperSteps : J < open.size() ? levelAt(open[J], slot[J], t0) : 0;
            if (velocityLevel[J] > 0)
            {
                if (StepPoles& pole = half[static_cast<std::size_t>(velocityLevel[J] % kDamperSteps)]; velocityLevel[J] < kDamperSteps && pole.re.empty())
                    pole = polesAt(velocityLevel[J]);
                states[J] = 2;
                restsFrom[J] = t1 + m_restTicks[J];
                if (body) excited[J] = 1;
            }
            else if (restsFrom[J] > t0)
                states[J] = 1;
            else if (states[J] != 0)
            {
                // it is at rest: its state becomes zero (based on the stretches, not on the signal)
                states[J] = 0;
                excited[J] = 0;
                std::fill(zr.begin() + m_from[J], zr.begin() + m_from[J + 1], 0.0f);
                std::fill(zi.begin() + m_from[J], zi.begin() + m_from[J + 1], 0.0f);
            }
            if (states[J] == 2 && body) openList.push_back(j);
            if (states[J] > 0 && excited[J] != 0 && m_from[J + 1] > m_from[J]) soundingList.push_back(j);
        }

        // 1. the forces per key into their own set of modes; the own string gets its share subtracted
        std::fill(q.begin(), q.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(n) * M), 0.0f);
        std::fill(u.begin(), u.begin() + static_cast<std::ptrdiff_t>(n) * kKeyCount, 0.0f);
        for (int j = 0; j < kKeyCount; ++j)
        {
            const auto J = static_cast<std::size_t>(j);
            if (bodyEnd[J] <= t0) continue;
            std::fill(force.begin(), force.begin() + n, 0.0f);
            for (const SympatheticSource* s : perKey[J])
            {
                const std::int64_t e = s->start + static_cast<std::int64_t>(s->force.size());
                for (std::int64_t i = std::max(t0, s->start); i < std::min(t1, e); ++i)
                    force[static_cast<std::size_t>(i - t0)] += s->force[static_cast<std::size_t>(i - s->start)];
            }
            if (br[J].empty())
            {
                br[J].assign(M, 0.0f);
                bi[J].assign(M, 0.0f);
            }
            Real* zR = br[J].data();
            Real* zI = bi[J].data();
            for (int i = 0; i < n; ++i)
            {
                Real own = 0.0f;
                Real* qz = &q[static_cast<std::size_t>(i) * M];
                const Real F = force[static_cast<std::size_t>(i)];
                for (std::size_t k = 0; k < M; ++k)
                {
                    const Real ph = m_phi[k * kKeyCount + J];
                    const Real a = zR[k] + m_in[k] * ph * F;
                    const Real b = zI[k];
                    own += ph * b;
                    qz[k] += b;
                    zR[k] = m_pr[k] * a - m_pi[k] * b;
                    zI[k] = m_pr[k] * b + m_pi[k] * a;
                }
                u[static_cast<std::size_t>(i) * kKeyCount + J] -= own;
            }
            if (bodyEnd[J] <= t1)
            {
                // after −120 dB: the body of this key is silent
                std::fill(br[J].begin(), br[J].end(), 0.0f);
                std::fill(bi[J].begin(), bi[J].end(), 0.0f);
            }
        }

        // 2. the displacement at the open bridge points, 3. the strings
        std::fill(f.begin(), f.begin() + static_cast<std::ptrdiff_t>(n) * kKeyCount, 0.0f);
        if (!soundingList.empty())
        {
            if (body && !openList.empty())
            {
                const bool all = 2 * openList.size() > static_cast<std::size_t>(kKeyCount);
                for (int i = 0; i < n; ++i)
                {
                    Real* uz = &u[static_cast<std::size_t>(i) * kKeyCount];
                    const Real* qz = &q[static_cast<std::size_t>(i) * M];
                    for (std::size_t k = 0; k < M; ++k)
                    {
                        const Real* ph = &m_phi[k * kKeyCount];
                        const Real x = qz[k];
                        if (all)
                            for (int j = 0; j < kKeyCount; ++j) uz[j] += ph[j] * x;
                        else
                            for (const int j : openList) uz[j] += ph[j] * x;
                    }
                }
            }
            for (const int j : soundingList)
            {
                const auto J = static_cast<std::size_t>(j);
                const bool free = states[J] == 2;
                const StepPoles* between = free && velocityLevel[J] < kDamperSteps ? &half[static_cast<std::size_t>(velocityLevel[J])] : nullptr;
                const auto a0 = static_cast<std::size_t>(m_from[J]), a1 = static_cast<std::size_t>(m_from[J + 1]);
                const Real* PR = between != nullptr ? between->re.data() : free ? m_sr.data() : m_dr.data();
                const Real* PI = between != nullptr ? between->im.data() : free ? m_si.data() : m_di.data();
                const Real staticPart = between != nullptr ? between->staticPart[J] : m_static[J];
                const bool driven = free && body;
                for (int i = 0; i < n; ++i)
                {
                    const Real x = driven ? u[static_cast<std::size_t>(i) * kKeyCount + J] : 0.0f;
                    Real s = -staticPart * x;
                    for (std::size_t k = a0; k < a1; ++k)
                    {
                        s += zi[k];
                        const Real a = zr[k] + m_cr[k] * x, b = zi[k] + m_ci[k] * x;
                        zr[k] = PR[k] * a - PI[k] * b;
                        zi[k] = PR[k] * b + PI[k] * a;
                    }
                    f[static_cast<std::size_t>(i) * kKeyCount + J] = s;
                }
            }
        }

        // 4. their bridge forces through the body to the ear
        const bool allSounding = 2 * soundingList.size() > static_cast<std::size_t>(kKeyCount);
        for (int i = 0; i < n; ++i)
        {
            const Real* fz = &f[static_cast<std::size_t>(i) * kKeyCount];
            Real left = 0.0f, right = 0.0f;
            for (std::size_t k = 0; k < M; ++k)
            {
                Real F = 0.0f;
                const Real* ph = &m_phi[k * kKeyCount];
                if (allSounding)
                    for (int j = 0; j < kKeyCount; ++j) F += ph[j] * fz[j];
                else
                    for (const int j : soundingList) F += ph[j] * fz[j];
                const Real b = oi[k], a0 = or_[k];
                left += m_gr[0][k] * F - m_w2[k] * (m_gr[0][k] * b + m_gi[0][k] * a0);
                right += m_gr[1][k] * F - m_w2[k] * (m_gr[1][k] * b + m_gi[1][k] * a0);
                const Real a = a0 + m_in[k] * F;
                or_[k] = m_pr[k] * a - m_pi[k] * b;
                oi[k] = m_pr[k] * b + m_pi[k] * a;
            }
            const auto t = static_cast<std::size_t>(t0 + i);
            out[2 * t] = left;
            out[2 * t + 1] = right;
            const Real magnitude = std::max(std::abs(left), std::abs(right));
            peak = std::max(peak, magnitude);
            if (magnitude > peak * threshold) lastLoud = t0 + i;
        }
        t0 = t1;
        // silent: the forces over, the body of the keys silent, the pressure below −120 dB for half a second
        if (t0 >= forceEnd && !body && t0 - lastLoud > halfSecond) break;
    }
    out.resize(static_cast<std::size_t>(2 * std::min(t0, maximum)));
    return out;
}

std::vector<float> SympatheticResonance::throughBody(const std::vector<SympatheticSource>& sources, std::int64_t frames) const
{
    const auto M = static_cast<std::size_t>(m_m);
    std::vector<float> out(static_cast<std::size_t>(2 * std::max<std::int64_t>(frames, 0)), 0.0f);
    std::vector<float> force(static_cast<std::size_t>(std::max<std::int64_t>(frames, 0)) * kKeyCount, 0.0f);
    for (const SympatheticSource& s : sources)
    {
        const int j = s.key - kKeyMin;
        if (j < 0 || j >= kKeyCount) continue;
        for (std::size_t i = 0; i < s.force.size(); ++i)
        {
            const std::int64_t t = s.start + static_cast<std::int64_t>(i);
            if (t >= 0 && t < frames) force[static_cast<std::size_t>(t) * kKeyCount + static_cast<std::size_t>(j)] += s.force[i];
        }
    }
    std::vector<float> or_(M, 0.0f), oi(M, 0.0f);
    for (std::int64_t t = 0; t < frames; ++t)
    {
        const float* fz = &force[static_cast<std::size_t>(t) * kKeyCount];
        float left = 0.0f, right = 0.0f;
        for (std::size_t k = 0; k < M; ++k)
        {
            float F = 0.0f;
            for (int j = 0; j < kKeyCount; ++j) F += m_phi[k * kKeyCount + static_cast<std::size_t>(j)] * fz[j];
            const float b = oi[k], a0 = or_[k];
            left += m_gr[0][k] * F - m_w2[k] * (m_gr[0][k] * b + m_gi[0][k] * a0);
            right += m_gr[1][k] * F - m_w2[k] * (m_gr[1][k] * b + m_gi[1][k] * a0);
            const float a = a0 + m_in[k] * F;
            or_[k] = m_pr[k] * a - m_pi[k] * b;
            oi[k] = m_pr[k] * b + m_pi[k] * a;
        }
        out[static_cast<std::size_t>(2 * t)] = left;
        out[static_cast<std::size_t>(2 * t + 1)] = right;
    }
    return out;
}

}  // namespace lumi::core_models::hammer
