/**
 * @file Brass.cpp
 * @brief InstrumentModels, family 7: the tone of a brass instrument, algorithm version 2 (derivation in the header of
 *        `Brass.hpp`)
 */
#include "InstrumentModels/brass/Brass.hpp"

#include "InstrumentModels/common/Fluctuation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::brass
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kFadeOutS = 0.005;
constexpr int kPreparedRate = 48000;
/// LR27 a: the output of the modal resonator from the poles up to 6 kHz and an FIR; RT2 a (Patrik S273): the FIR has
/// a fixed duration, 1024 ticks at 48 kHz (21.3 ms), and bank and FIR are fitted up to 0.47 · rate.
constexpr double kOutputPolesToHz = 6000.0;
constexpr double kOutputFirTapsAt48k = 1024.0;
constexpr double kOutputToRateShare = 0.47;
/// RT3 e (Patrik S274): above the last pole of the input impedance a high-pass with its corner at half of the last
/// pole, whose real part above the band corresponds on average to the exact Re Z up to 20 kHz.
constexpr double kImpedanceResidualToHz = 20000.0;
constexpr double kImpedanceCornerShare = 0.5;
/// §2.2: input term 512, reflection 2048, radiation 512 ticks.
constexpr std::size_t kTermTaps = 512, kReflectionTaps = 2048, kRadiationTaps = 512;

double lin(const Curve& k, int n) { return valueAtNote(k, n, Scale::Linear); }

/// ∫ 1/D dx over sections from the position `abM` on (cone closed, cylinder as a special case).
double integralOneOverD(const std::vector<Section>& sections, double fromM)
{
    double x = 0.0, sum = 0.0;
    for (const Section& a : sections)
    {
        const double from = std::max(x, fromM), to = x + a.lengthM;
        if (to > from)
        {
            const auto r = [&](double t) { return a.radiusInM + (a.radiusOutM - a.radiusInM) * (t - x) / a.lengthM; };
            const double r0 = r(from), r1 = r(to), l = to - from;
            sum += std::abs(r1 - r0) < 1e-15 ? l / (2.0 * r0) : l * std::log(r1 / r0) / (2.0 * (r1 - r0));
        }
        x += a.lengthM;
    }
    return sum;
}

/// The brassiness potential of the fixed parts of the bore (before and behind the cylinder) — over all sections,
/// therefore computed once per tone: with a running extra length only the cylinder changes (34m-10h-2, previously per
/// tick).
struct FixedPotential
{
    double input = 0.0, rest = 0.0;
};
FixedPotential fixedPotential(const BrassPerformance& s)
{
    return {integralOneOverD(s.bore.input.sections, s.mouthpieceM), integralOneOverD(s.bore.rest.sections, 0.0)};
}
double betaWith(const BrassPerformance& s, const FixedPotential& fixed, double extraM)
{
    if (s.resonator == Resonator::Modal || s.beta <= 0.0) return 0.0;
    const double cylinder = (s.bore.cylinderLengthM + extraM) / (2.0 * s.bore.cylinderRadiusM);
    if (cylinder <= 0.0) return s.beta;
    const double whole = fixed.input + cylinder + fixed.rest;
    return s.beta * whole / cylinder;
}

Bore remainderWithMute(const BrassPerformance& s, int index, bool handClosed)
{
    Bore rest = s.bore.rest;
    if (index > 0)
    {
        const Mute& d = s.dampers[static_cast<std::size_t>(index - 1)];
        rest.muteHz = d.hz;
        rest.muteQ = d.q;
        rest.muteRemainder = handClosed ? d.restClosed : d.remainingArea;
    }
    return rest;
}

double extraWhole(const BrassPerformance& s)
{
    if (s.slideMaxM > 0.0) return s.slideMaxM;
    double sum = 0.0;
    for (const double v : s.valveM) sum += v;
    return sum;
}

/// The vocal tract in series (two resonances, Fletcher et al. 2006 II) as modes of the impedance.
std::vector<ImpedanceMode> vowelModes(const BrassPerformance& s, double vowel)
{
    (void)vowel;  // the mapping of the "Vowel" lane is open (default: unchanged)
    return {{s.vowelHz1, s.vowelQ, s.vowelPeakPa * s.vowelWeight}, {s.vowelHz2, s.vowelQ, s.vowelPeakPa * s.vowelWeight}};
}

std::shared_ptr<const BrassPrepared> preparedOf(const BrassPerformance& s)
{
    if (s.prepared) return s.prepared;
    BrassPerformance t = s;
    prepare(t);
    return t.prepared;
}

/// Linear in the expression between the values at pp, mf, ff (e to 0 … 1).
double betweenStrengths(double soft, double center, double loud, double expression)
{
    const double e = std::clamp(expression, 0.0, 1.0);
    return e < 0.5 ? soft + (center - soft) * e / 0.5 : center + (loud - center) * (e - 0.5) / 0.5;
}

/// The lip per note at the strength `expression` from the three tuned curves (linear in e between pp, mf, ff).
double lipAt(const BrassPerformance& s, int note, double expression)
{
    return betweenStrengths(lin(s.lipPerNoteSoft, note), lin(s.lipPerNote, note), lin(s.lipPerNoteLoud, note), expression);
}

/// The blowing pressure after LR14 a from the threshold and the end of the key (already read): threshold · pp ·
/// (ff/pp)^e, at most the end. 34m-8 (S272): `valueAtNote` reads the curves with slopes over all points — too expensive
/// per frame, so the running expression reads them once per note and computes only this per frame (bit for bit like
/// `blowingPressure`).
double pressureFromThreshold(const BrassPerformance& s, double threshold, bool withEnd, double end, double expression)
{
    const double e = std::clamp(expression, 0.0, 1.0);
    double p = threshold * s.ppFactor * std::pow(s.ffFactor / s.ppFactor, e);
    if (withEnd) p = std::min(p, end);
    return p;
}

double thresholdAt(const BrassPerformance& s, int n)
{
    return s.thresholdPerNote.points.empty() ? s.thresholdWithoutTuningPa : valueAtNote(s.thresholdPerNote, n, Scale::Logarithmic);
}

/// Half cosine from 0 (until `from`) to 1 (from `to` on); `to` ≤ `from`: jump.
double transition(double t, double from, double to)
{
    if (t >= to) return 1.0;
    if (t <= from) return 0.0;
    return 0.5 - 0.5 * std::cos(kPi * (t - from) / (to - from));
}

/// From `a` to `b` with the weight w, logarithmic (linear if a value is ≤ 0).
double mixLog(double a, double b, double w)
{
    if (w <= 0.0) return a;
    if (w >= 1.0) return b;
    return a > 0.0 && b > 0.0 ? a * std::pow(b / a, w) : a + (b - a) * w;
}

/// 34m-10h-1: what a chain of more than one link carries over time — strength, blowing pressure and remainder per link,
/// slide and valves across the changes (header of `Brass.hpp`). Calls with increasing time (`advanceTo`).
class ChainRun
{
public:
    ChainRun(const BrassPerformance& s, const BrassStroke& a, const BrassController& st) : m_performance(s)
    {
        const bool fixedPressure = st.pressurePa > 0.0;
        const bool per = a.perLink.size() == a.chain.size();
        const bool modal = s.resonator == Resonator::Modal;
        const bool withChange = st.changes.size() == a.chain.size();
        m_withEnd = !s.endPerNote.points.empty();
        for (std::size_t k = 0; k < a.chain.size(); ++k)
        {
            const int n = std::clamp(a.chain[k].note, s.noteMin, s.noteMax);
            Piece g;
            g.expression = per ? a.perLink[k].expression : a.expression;
            g.level = per ? a.perLink[k].level : a.level;
            g.contour = per ? &a.perLink[k].expressionContour : &a.expressionContour;
            g.levelContour = per ? &a.perLink[k].levelContour : &a.levelContour;
            g.running = !fixedPressure && !g.contour->points.empty();
            g.pressurePa = fixedPressure ? st.pressurePa : blowingPressure(s, n, g.expression);
            g.lip = st.lipPerNote[k];
            if (g.running)
            {
                g.threshold = thresholdAt(s, n);
                g.end = m_withEnd ? valueAtNote(s.endPerNote, n, Scale::Logarithmic) : 0.0;
                const int nl = withChange ? std::clamp(st.changes[k].lipNote, s.noteMin, s.noteMax) : n;
                g.lipThree = {lin(s.lipPerNoteSoft, nl), lin(s.lipPerNote, nl), lin(s.lipPerNoteLoud, nl)};
            }
            g.extra = st.extra[k];
            g.hz = a.chain[k].hz;
            if (k > 0)
            {
                const double from = a.chain[k].fromS;
                g.pressureFrom = from - 0.5 * kPressureTransitionS;
                g.pressureTo = from + 0.5 * kPressureTransitionS;
                if (!modal && s.slideMaxM > 0.0)
                {
                    const double duration = handTimeS(s, g.extra - m_pieces.back().extra);
                    g.slideFrom = std::max(a.chain[k - 1].fromS, from - 0.5 * duration);
                    g.slideTo = g.slideFrom + duration;
                }
                else
                {
                    g.slideFrom = from;
                    g.slideTo = from + (modal ? 0.0 : s.valveTimeS);
                }
                g.from = from;
                if (withChange && st.changes[k].glideS > 0.0)
                {
                    // 34m-10h-2 (BH3 a): everything glides together and arrives at the start of the link; the valves in
                    // the middle — at the end the tone breaks off going upward (58 → 62 pp), at the start the dip gets
                    // deeper going downward (log S295)
                    g.glide = st.changes[k].glideS;
                    g.pressureFrom = from - g.glide;
                    g.pressureTo = from;
                    const bool tension = s.slideMaxM > 0.0;
                    const double valveCenter = from - 0.5 * g.glide;
                    g.slideFrom = tension ? g.pressureFrom : valveCenter - 0.5 * s.valveTimeS;
                    g.slideTo = tension ? from : valveCenter + 0.5 * s.valveTimeS;
                }
                g.start = std::min(g.pressureFrom, g.slideFrom);
                g.done = std::max({g.pressureTo, g.slideTo, m_pieces.back().done});
                if (withChange && st.changes[k].tonguing > 0.0)
                {
                    g.tonguing = std::min(1.0, st.changes[k].tonguing);
                    g.start = std::min(g.start, from - 0.5 * s.tonguingWidthS);
                    g.done = std::max(g.done, from + 0.5 * s.tonguingWidthS);
                }
            }
            m_pieces.push_back(g);
        }
        for (std::size_t k = m_pieces.size() - 1; k > 1; --k) m_pieces[k - 1].start = std::min(m_pieces[k - 1].start, m_pieces[k].start);
    }

    /// Advance to the time t (s from the start of the chain).
    void advanceTo(double t)
    {
        while (m_base + 1 < m_pieces.size() && m_pieces[m_base + 1].done <= t) ++m_base;
    }
    [[nodiscard]] double expression(std::size_t k, std::int64_t n) const
    {
        const Piece& g = m_pieces[k];
        return g.running ? std::clamp(laneValue(*g.contour, n, g.expression), 0.0, 1.0) : g.expression;
    }
    [[nodiscard]] double lip(std::size_t k, double e) const
    {
        const Piece& g = m_pieces[k];
        return g.running ? betweenStrengths(g.lipThree[0], g.lipThree[1], g.lipThree[2], e) : g.lip;
    }
    [[nodiscard]] double pressure(double t, std::int64_t n) const
    {
        double p = acrossChange(t, [&](std::size_t k) {
            const Piece& g = m_pieces[k];
            return g.running ? pressureFromThreshold(m_performance, g.threshold, m_withEnd, g.end, expression(k, n)) : g.pressurePa;
        });
        // 34m-10h-2 (BH1 a): the impulse of the tongue, a dip in the blowing pressure centered on the change
        for (std::size_t k = m_base + 1; k < m_pieces.size() && m_pieces[k].start <= t; ++k)
            if (const Piece& g = m_pieces[k]; g.tonguing > 0.0)
                if (const double x = (t - g.from) / std::max(1e-4, m_performance.tonguingWidthS) + 0.5; x > 0.0 && x < 1.0)
                    p *= 1.0 - g.tonguing * (0.5 - 0.5 * std::cos(2.0 * kPi * x));
        return p;
    }
    /// 34m-10h-2 (BH3 a): the lip frequency — that of the link `k` (`hz`), in a glissando geometrically towards that of
    /// the next one
    [[nodiscard]] double lipHzAt(std::size_t k, double t, std::int64_t n, double hz) const
    {
        if (k + 1 >= m_pieces.size()) return hz;
        const Piece& g = m_pieces[k + 1];
        if (g.glide <= 0.0 || t <= g.from - g.glide) return hz;
        return mixLog(hz, g.hz * lip(k + 1, expression(k + 1, n)), transition(t, g.from - g.glide, g.from));
    }
    [[nodiscard]] double level(double t, std::int64_t n) const
    {
        return acrossChange(t, [&](std::size_t k) {
            const Piece& g = m_pieces[k];
            return g.levelContour->points.empty() ? g.level : laneValue(*g.levelContour, n, g.level);
        });
    }
    [[nodiscard]] double extra(double t) const
    {
        double z = m_pieces[m_base].extra;
        for (std::size_t k = m_base + 1; k < m_pieces.size() && m_pieces[k].start <= t; ++k)
        {
            const double w = transition(t, m_pieces[k].slideFrom, m_pieces[k].slideTo);
            z = w >= 1.0 ? m_pieces[k].extra : z + (m_pieces[k].extra - z) * w;
        }
        return z;
    }

private:
    struct Piece
    {
        double expression = 0.5, level = 1.0;
        const Lane* contour = nullptr;
        const Lane* levelContour = nullptr;
        bool running = false;
        double pressurePa = 0.0, threshold = 0.0, end = 0.0, lip = 1.0, extra = 0.0;
        std::array<double, 3> lipThree{};
        /// the change to this link (from the second one on)
        double pressureFrom = 0.0, pressureTo = 0.0, slideFrom = 0.0, slideTo = 0.0;
        double from = 0.0, hz = 0.0, glide = 0.0, tonguing = 0.0;
        double start = 0.0;                                       ///< earliest effect of this change or a later one
        double done = -std::numeric_limits<double>::infinity();  ///< from here on this one and all earlier ones are over
    };

    template <typename F>
    double acrossChange(double t, const F& value) const
    {
        double x = value(m_base);
        for (std::size_t k = m_base + 1; k < m_pieces.size() && m_pieces[k].start <= t; ++k)
            if (const double w = transition(t, m_pieces[k].pressureFrom, m_pieces[k].pressureTo); w > 0.0) x = mixLog(x, value(k), w);
        return x;
    }

    const BrassPerformance& m_performance;
    bool m_withEnd = false;
    std::vector<Piece> m_pieces;
    std::size_t m_base = 0;
};

/// The tone with a given control.
void simulate(const BrassPerformance& s, const BrassStroke& a, const BrassController& st, std::vector<float>& mono, std::int64_t frames,
               BrassInner* inner)
{
    mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
    if (frames <= 0 || a.rate <= 0 || a.chain.empty() || !playable(s, a.chain.front().note)) return;
    const double fs = a.rate;
    const double dt = 1.0 / fs;
    const Air air = s.air();  // LF1 a: the air of the instrument
    const std::shared_ptr<const BrassPrepared> vb = preparedAt(s, a.rate);  // S273: the filters for the rate of the tone
    const bool modal = s.resonator == Resonator::Modal;
    const double whole = vb->extraWholeM;
    // --- the tube
    const int index = !modal && a.dampers >= 0 && a.dampers < static_cast<int>(s.dampers.size()) ? a.dampers + 1 : 0;
    const auto i = static_cast<std::size_t>(index);
    std::unique_ptr<WaveLoop> loop;
    std::unique_ptr<ModalCore> core;
    std::unique_ptr<TubeOutput> output;
    double extraNow = st.extra.front();
    const FixedPotential potential = fixedPotential(s);
    const auto setExtra = [&](double z) {
        loop->setCylinderLength(s.bore.cylinderLengthM + z);
        if (whole > 0.0) loop->setMix(std::clamp(z / whole, 0.0, 1.0));
        loop->setNonlinear(betaWith(s, potential, z), s.brassinessCornerHz);
    };
    const bool withWah = !modal && index > 0 && !a.wah.empty() && s.dampers[i - 1].restClosed > 0.0 && i < vb->handClosed.size() &&
                        !vb->handClosed[i].reflection.empty();
    if (modal)
    {
        core = std::make_unique<ModalCore>(vb->impedance);
        output = std::make_unique<TubeOutput>(vb->output);
    }
    else
    {
        loop = std::make_unique<WaveLoop>(vb->term, vb->closed[i], s.bore.cylinderLengthM + extraNow, a.rate, air);
        if (whole > 0.0) loop->setSecondSet(vb->whole[i]);
        if (withWah) loop->setHandSets(vb->handClosed[i], whole > 0.0 ? vb->handWhole[i] : vb->handClosed[i]);
        setExtra(extraNow);
    }
    const auto opening = [&](double t) {
        if (t <= a.wah.front().first) return a.wah.front().second;
        for (std::size_t k = 1; k < a.wah.size(); ++k)
            if (t <= a.wah[k].first)
            {
                const auto& [t0, o0] = a.wah[k - 1];
                const auto& [t1, o1] = a.wah[k];
                return t1 > t0 ? o0 + (o1 - o0) * (t - t0) / (t1 - t0) : o1;
            }
        return a.wah.back().second;
    };
    // vocal tract (T5 a): p_mouth = P − Z_V·U, normally zero
    const bool withVowel = s.vowelWeight > 0.0;
    TubeCore vowel(vowelModes(s, a.vowel), fs);
    // growl: mouth cavity between vocal folds and lip
    const double mouthC = s.mouthM3 / (air.density * air.speedOfSound * air.speedOfSound);
    double pMouth = 0.0;
    // LR16 a (new): when the tongue releases, the lip is at its largest opening of the steady state, velocity zero
    // 34m-10e (AT3 a): without a *Lip* line no step differs from before
    const bool withLip = a.lipCent != 0.0 || !a.lipContour.points.empty();
    const double lipStartFactor =
        withLip ? std::exp2((a.lipContour.points.empty() ? a.lipCent : laneValue(a.lipContour, 0, a.lipCent)) / 1200.0) : 1.0;
    double y = st.lipStart > 0.0 ? st.lipStart * restGap(s, a.chain.front().hz * st.lipPerNote.front() * lipStartFactor) : 0.0;
    double v = 0.0;
    // 34m-10g (LB1-1 a): the second oscillation of the lip (inward); without strength no step differs from before
    const bool withTransverse = s.lipTransverseStrength > 0.0;
    double y2 = 0.0, v2 = 0.0;
    // 34m-10g-2b: the mass as a law over the lip frequency; without a law no step differs from before
    const bool withMassLaw = s.lipMassAtHz > 0.0 && s.lipMassExponent != 0.0;
    double lpMax = -1e300;
    double phaseVib = 0.0, phaseGrowl = 0.0;
    const auto hold = static_cast<std::int64_t>(std::llround(a.holdS * fs));
    const double pressureMax = st.pressurePa > 0.0 ? st.pressurePa : blowingPressure(s, a.chain.front().note, a.expression);
    std::vector<double> sum(static_cast<std::size_t>(frames), 0.0);
    std::size_t active = 0;
    const std::int64_t fluctuationFrom = std::min(frames, hold) * 4 / 5;
    double pkMin = 1e300, pkMax = -1e300;
    const bool rememberCup = inner != nullptr && inner->rememberCup;
    if (rememberCup)
    {
        inner->cup.assign(static_cast<std::size_t>(frames), 0.0);
        inner->flow.assign(static_cast<std::size_t>(frames), 0.0);
        inner->gap.assign(static_cast<std::size_t>(frames), 0.0);
    }
    const double wholeLength = length(s.bore.input) + s.bore.cylinderLengthM + length(s.bore.rest);
    // 34m-8: with a fixed blowing pressure (tuner, measurement) nothing follows the expression
    // 34m-10h-1: a chain carries strength, pressure, slide and valves per link; a single link computes as before
    std::optional<ChainRun> chainRun;
    if (a.chain.size() > 1) chainRun.emplace(s, a, st);
    std::vector<double> chainLevel(chainRun ? static_cast<std::size_t>(frames) : 0, 1.0);
    const bool expressionRunning = !chainRun && !a.expressionContour.points.empty() && st.pressurePa <= 0.0;
    // the curves read once per note (see `pressureFromThreshold`)
    const int pressureNote = std::clamp(a.chain.front().note, s.noteMin, s.noteMax);
    const double fixedThreshold = expressionRunning ? thresholdAt(s, pressureNote) : 0.0;
    const bool withEnd = !s.endPerNote.points.empty();
    const double fixedEnd = expressionRunning && withEnd ? valueAtNote(s.endPerNote, pressureNote, Scale::Logarithmic) : 0.0;
    std::array<double, 3> lipThree{};
    if (expressionRunning)
        lipThree = {lin(s.lipPerNoteSoft, pressureNote), lin(s.lipPerNote, pressureNote), lin(s.lipPerNoteLoud, pressureNote)};
    const bool growlAnywhere = std::any_of(a.chain.begin(), a.chain.end(), [](const ChainLink& g) { return g.growl; });
    // 34m-10d-1 (SA1 a): fluctuation and jet noise only with a seed — without one no step differs from before
    const bool random = a.seed != 0 && withRandom(s);
    std::optional<RandomSequence> sequence;
    std::optional<Fluctuation> fluctuation;
    std::optional<JetNoise> jet;
    if (random)
    {
        sequence.emplace(a.seed);
        fluctuation.emplace(*sequence);
        if (s.jetNoisePp > 0.0 || s.jetNoiseMf > 0.0 || s.jetNoiseFf > 0.0)
            jet.emplace(fs, s.jetNoiseQ, s.jetNoisePerU);
    }
    for (std::int64_t n = 0; n < frames; ++n)
    {
        const double t = static_cast<double>(n) * dt;
        while (active + 1 < a.chain.size() && t >= a.chain[active + 1].fromS) ++active;
        const ChainLink& kn = a.chain[active];
        // the pressure: rise, hold, release
        double env = std::min(1.0, t / std::max(1e-4, s.anblasS));
        if (n >= hold) env *= std::max(0.0, 1.0 - (t - a.holdS) / std::max(1e-4, s.detachS));
        // 34m-8: if the expression runs, blowing pressure (LR14 a) and lip (pp / mf / ff) follow it per frame
        double lip = st.lipPerNote[active];
        double pressureNow = pressureMax;
        double eNow = a.expression;
        if (chainRun)
        {
            chainRun->advanceTo(t);
            eNow = chainRun->expression(active, n);
            pressureNow = chainRun->pressure(t, n);
            lip = chainRun->lip(active, eNow);
            chainLevel[static_cast<std::size_t>(n)] = chainRun->level(t, n);
        }
        else if (expressionRunning)
        {
            const double e = std::clamp(laneValue(a.expressionContour, n, a.expression), 0.0, 1.0);
            eNow = e;
            pressureNow = pressureFromThreshold(s, fixedThreshold, withEnd, fixedEnd, e);
            lip = betweenStrengths(lipThree[0], lipThree[1], lipThree[2], e);
        }
        double pressure = pressureNow * env;
        // 34m-10d-1 (AT1-1 a): the fluctuation of blowing pressure and lip, strength and corner over the expression
        // like the lip
        double lipFluctuation = 1.0;
        if (random)
        {
            fluctuation->step(*sequence, dt, betweenStrengths(s.spreadCornerPp, s.spreadCornerMf, s.spreadCornerFf, eNow));
            pressure *= 1.0 + betweenStrengths(s.pressureSpreadPp, s.pressureSpreadMf, s.pressureSpreadFf, eNow) * fluctuation->first();
            lipFluctuation = 1.0 + betweenStrengths(s.lipSpreadPp, s.lipSpreadMf, s.lipSpreadFf, eNow) * fluctuation->second();
        }
        // the lip: note, bend, vibrato, fall/doit
        const double pitchNow = a.pitchContour.points.empty() ? a.pitchCent : laneValue(a.pitchContour, n, a.pitchCent);
        const double vibratoNow = a.vibratoContour.points.empty() ? a.vibratoCent : laneValue(a.vibratoContour, n, a.vibratoCent);
        double cent = pitchNow;
        phaseVib += 2.0 * kPi * a.vibratoHz * dt;
        cent += vibratoNow * std::sin(phaseVib);
        const double rest0 = a.holdS - s.endLengthS;
        if (a.end != EndKind::Normal && t > rest0)
        {
            const double share = std::min(1.0, (t - rest0) / std::max(1e-3, s.endLengthS));
            cent += (a.end == EndKind::Fall ? -1.0 : 1.0) * 100.0 * s.endDepth * share * share;
        }
        // 34m-10e (AT3 a): the *Lip* line sets only the lip, not the slide (above)
        if (withLip) cent += a.lipContour.points.empty() ? a.lipCent : laneValue(a.lipContour, n, a.lipCent);
        double fL = (chainRun ? chainRun->lipHzAt(active, t, n, kn.hz * lip) : kn.hz * lip) * std::exp2(cent / 1200.0);
        if (random) fL *= lipFluctuation;
        const double wL = 2.0 * kPi * fL;
        // the slide: at the length of the note (in a chain with the time of the hand), with the bend (a slide motion,
        // at most with `slideMotionS`); valves in a chain with `valveTimeS`
        if (!modal)
        {
            const double extraNote = chainRun ? chainRun->extra(t) : st.extra[active];
            if (s.slideMaxM > 0.0)
            {
                const double l = wholeLength + extraNote;
                const double target = extraNote + l * (std::exp2(-pitchNow / 1200.0) - 1.0);
                const double step = s.slideMaxM / std::max(1e-3, s.slideMotionS) * dt;
                const double previous = extraNow;
                extraNow = std::clamp(extraNow + std::clamp(target - extraNow, -step, step), 0.0, s.slideMaxM);
                if (extraNow != previous) setExtra(extraNow);
            }
            else if (extraNote != extraNow)
            {
                extraNow = extraNote;
                setExtra(extraNow);
            }
            if (withWah) loop->setHand(1.0 - std::clamp(opening(t), 0.0, 1.0));
        }
        const double beforeTube = modal ? core->previous() : loop->previous();
        const double throughTube = modal ? core->passThrough() : loop->passThrough();
        // the mouth: without growl the pressure of the lungs, with growl the cavity behind the second valve
        double source = pressure;
        if (kn.growl)
        {
            phaseGrowl += 2.0 * kPi * kn.hz * std::exp2(s.growlInterval / 12.0) * dt;
            const double open = s.growlAreaM2 * 0.5 * (1.0 + std::sin(phaseGrowl));
            const double dpg = pressure - pMouth;
            const double ug = open * std::sqrt(2.0 * std::abs(dpg) / air.density) * (dpg >= 0.0 ? 1.0 : -1.0);
            source = pMouth;
            pMouth += dt * ug / mouthC;
        }
        else if (growlAnywhere)
            pMouth = pressure;  // BW2 a: if the growl sets in at a later note, the mouth cavity starts at the blowing
                                // pressure
        // Lip open, flow after Bernoulli, solved in the same tick together with the tube (and the vocal tract):
        // U = k·sgn(X − D·U)·√|X − D·U|
        const double h = std::max(0.0, withTransverse ? restGap(s, fL) + y + y2 : restGap(s, fL) + y);
        double kA = s.lipWidthM * h * std::sqrt(2.0 / air.density);
        // AT2-3 a: the turbulence of the jet in the cup as a pressure jump ε · ½ρU² · ξ (U smoothed over 10 ms: the
        // vortices keep running after the closing), as a flow Δp / d beside the flow at the gap into the bore
        // (measurement report S279 §3f)
        double uNoise = 0.0;
        if (jet && throughTube > 0.0)
        {
            const double ug = jet->smoothed();
            const double eps = betweenStrengths(s.jetNoisePp, s.jetNoiseMf, s.jetNoiseFf, eNow);
            uNoise = eps * 0.5 * air.density * ug * ug * jet->step(*sequence) / throughTube;
        }
        double x = source - beforeTube;
        double d = throughTube;
        if (withVowel)
        {
            x -= vowel.previous();
            d += vowel.passThrough();
        }
        double u = 0.0;
        if (kA > 0.0)
        {
            const double a2 = kA * kA;
            if (x >= 0.0)
                u = 0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d + 4.0 * a2 * x));
            else
                u = -0.5 * (-a2 * d + std::sqrt(a2 * a2 * d * d - 4.0 * a2 * x));
        }
        if (jet && h > 1e-7 && u > 0.0) jet->setVelocity(u / (s.lipWidthM * h));  // the jet velocity
        const double dp = x - d * u;  // pressure across the lip
        const double pLip = beforeTube + throughTube * u;
        if (withVowel) vowel.after(u);
        if (kn.growl) pMouth -= dt * u / mouthC;
        // the outward-striking lip
        const double mu = withMassLaw ? lipMass(s, fL) : s.lipMassPerArea;
        v += dt * (dp / mu - wL / s.lipQFactor * v - wL * wL * y);
        y += dt * v;
        if (withTransverse)
        {
            const double w2 = wL * s.lipTransverseRatio;
            // 34m-10g-2e (LQ1 a): a2 as a law over the lip frequency; without a law no step differs
            const double a2 = s.lipTransverseAtHz > 0.0 ? transverseStrength(s, fL) : s.lipTransverseStrength;
            v2 += dt * (-a2 * dp / mu - w2 / s.lipTransverseQFactor * v2 - w2 * w2 * y2);
            y2 += dt * v2;
        }
        double radiated = 0.0;
        if (modal)
        {
            core->after(u + uNoise);
            radiated = output->step(u + uNoise);
        }
        else
            radiated = loop->after(u + uNoise);
        if (rememberCup)
        {
            inner->cup[static_cast<std::size_t>(n)] = pLip;
            inner->flow[static_cast<std::size_t>(n)] = u;
            inner->gap[static_cast<std::size_t>(n)] = h;
        }
        if (n >= fluctuationFrom && n < hold)
        {
            pkMin = std::min(pkMin, pLip);
            pkMax = std::max(pkMax, pLip);
            lpMax = std::max(lpMax, withTransverse ? y + y2 : y);
        }
        sum[static_cast<std::size_t>(n)] = a.outputCup ? pLip : radiated;
    }
    if (inner != nullptr)
    {
        inner->sum = sum;
        inner->cupMin = pkMin;
        inner->cupMax = pkMax;
        inner->lipMax = lpMax;
        inner->pressureMax = pressureMax;
    }
    const auto fade = std::min<std::int64_t>(frames, std::max<std::int64_t>(1, std::llround(kFadeOutS * fs)));
    for (std::int64_t k = 0; k < frames; ++k)
    {
        // BD3 a: 1 except below the dynamics; SB1-1 a: over time, if a running thrust changes the remainder
        // 34m-10h-1: per link in a chain, across the change like the blowing pressure
        const double level = chainRun                           ? chainLevel[static_cast<std::size_t>(k)]
                             : a.levelContour.points.empty() ? a.level
                                                             : laneValue(a.levelContour, k, a.level);
        double value = sum[static_cast<std::size_t>(k)] / s.outputReference * level;
        const std::int64_t rest1 = frames - 1 - k;
        if (rest1 < fade) value *= static_cast<double>(rest1) / static_cast<double>(fade);
        mono[static_cast<std::size_t>(k)] = static_cast<float>(value);
    }
}

}  // namespace

double openingAt(const BrassPerformance& s, int note, double expression)
{
    // LR16 a (new): like `lipAt` between pp, mf, ff; 0 (lip at rest) as long as the three curves are not tuned
    if (s.openingPerNote.points.empty() || s.openingPerNoteSoft.points.empty() || s.openingPerNoteLoud.points.empty()) return 0.0;
    const double soft = lin(s.openingPerNoteSoft, note), center = lin(s.openingPerNote, note), loud = lin(s.openingPerNoteLoud, note);
    const double e = std::clamp(expression, 0.0, 1.0);
    return std::max(0.0, e < 0.5 ? soft + (center - soft) * e / 0.5 : center + (loud - center) * (e - 0.5) / 0.5);
}

bool withRandom(const BrassPerformance& s)
{
    return s.lipSpreadPp > 0.0 || s.lipSpreadMf > 0.0 || s.lipSpreadFf > 0.0 || s.pressureSpreadPp > 0.0 || s.pressureSpreadMf > 0.0 ||
           s.pressureSpreadFf > 0.0 || s.jetNoisePp > 0.0 || s.jetNoiseMf > 0.0 || s.jetNoiseFf > 0.0;
}

namespace
{

/// 34m-10f-1: ln Q at ln f from the points of one strength (see `flowAtHz`); NaN without a point.
double lnFlowPerStrength(const std::vector<FlowPoint>& points, double FlowPoint::* q, double lnF)
{
    std::vector<std::pair<double, double>> p;  // (ln f, ln Q), ascending
    for (const FlowPoint& x : points)
        if (x.hz > 0.0 && x.*q > 0.0) p.emplace_back(std::log(x.hz), std::log(x.*q));
    if (p.empty()) return std::numeric_limits<double>::quiet_NaN();
    std::sort(p.begin(), p.end());
    if (p.size() == 1) return p.front().second;
    if (lnF >= p.front().first && lnF <= p.back().first)
    {
        for (std::size_t i = 1; i < p.size(); ++i)
            if (lnF <= p[i].first)
            {
                const double dx = p[i].first - p[i - 1].first;
                if (dx <= 0.0) return p[i].second;
                return p[i - 1].second + (p[i].second - p[i - 1].second) * (lnF - p[i - 1].first) / dx;
            }
        return p.back().second;
    }
    // outside: from the nearest point on with the slope of the least-squares line over all points
    double mx = 0.0, my = 0.0;
    for (const auto& [x, y] : p) mx += x, my += y;
    mx /= static_cast<double>(p.size());
    my /= static_cast<double>(p.size());
    double sxy = 0.0, sxx = 0.0;
    for (const auto& [x, y] : p) sxy += (x - mx) * (y - my), sxx += (x - mx) * (x - mx);
    const double tilt = sxx > 0.0 ? sxy / sxx : 0.0;
    const auto& rim = lnF < p.front().first ? p.front() : p.back();
    return rim.second + tilt * (lnF - rim.first);
}

}  // namespace

bool withFlow(const BrassPerformance& s)
{
    const auto has = [&](double FlowPoint::* q) {
        return std::any_of(s.flow.begin(), s.flow.end(), [&](const FlowPoint& x) { return x.hz > 0.0 && x.*q > 0.0; });
    };
    return has(&FlowPoint::pp) && has(&FlowPoint::mf) && has(&FlowPoint::ff);
}

double flowAtHz(const BrassPerformance& s, double hz, double strength)
{
    if (!withFlow(s) || hz <= 0.0) return 0.0;
    const double lnF = std::log(hz);
    const double pp = lnFlowPerStrength(s.flow, &FlowPoint::pp, lnF);
    const double mf = lnFlowPerStrength(s.flow, &FlowPoint::mf, lnF);
    const double ff = lnFlowPerStrength(s.flow, &FlowPoint::ff, lnF);
    return std::exp(betweenStrengths(pp, mf, ff, strength));
}

double flowLs(const BrassPerformance& s, int note, double strength)
{
    if (!playable(s, note)) return 0.0;
    return flowAtHz(s, targetToneHz(s, note), strength);
}

namespace
{
/// SB1-1 a (S284), XB1 a (S296): the velocity level with the factor of the lanes — level + 40 · lg factor, at most 0 dB
/// (ff)
double thrustLevel(double velocityLevelDb, double factor)
{
    return std::min(0.0, velocityLevelDb + 40.0 * std::log10(std::clamp(factor, 1e-4, kBreathFactorMax)));
}
}  // namespace

double levelDbAt(const BrassPerformance& s, int note, double velocityLevelDb, double factor)
{
    const int n = std::clamp(note, s.noteMin, s.noteMax);
    const double f = std::clamp(factor, 0.0, 1.0);
    const bool tuned = static_cast<int>(s.strengthPerLevel.size()) == dynamics::kLevels &&
                          std::none_of(s.strengthPerLevel.begin(), s.strengthPerLevel.end(), [](const Curve& k) { return k.points.empty(); });
    // SB1-1 a (S284), XB1 a (S296): the factor acts on the velocity level
    if (factor > 1.0 || (tuned && f != 1.0)) return levelDbAt(s, n, thrustLevel(velocityLevelDb, factor), 1.0);
    if (!tuned) return velocityLevelDb + 40.0 * std::log10(std::max(f, 1e-6));
    const dynamics::AtLevel on = levelAt(s, n, velocityLevelDb);
    const double e = on.strength * f;
    // the sample points (strength, dB) like `dynamics::atLevel`: (1, 0), each velocity level above the dynamics,
    // finally (0, −dynamics)
    const bool withDynamics = !s.dynamicsDb.points.empty();
    const double dyn = withDynamics ? std::max(0.0, valueAtNote(s.dynamicsDb, n, Scale::Linear)) : 0.0;
    std::vector<std::pair<double, double>> points{{1.0, 0.0}};
    for (int k = 0; k < dynamics::kLevels; ++k)
    {
        const double db = dynamics::velocityLevelDb(k);
        if (withDynamics && db <= -dyn) break;
        points.emplace_back(std::clamp(valueAtNote(s.strengthPerLevel[static_cast<std::size_t>(k)], n, Scale::Linear), 0.0, 1.0), db);
    }
    if (withDynamics && -dyn < points.back().second) points.emplace_back(0.0, -dyn);
    double db = points.back().second;
    for (std::size_t i = 1; i < points.size(); ++i)
        if (e >= points[i].first)
        {
            const auto& [eA, dbA] = points[i - 1];
            const auto& [eB, dbB] = points[i];
            db = eA > eB ? dbB + (e - eB) / (eA - eB) * (dbA - dbB) : dbB;
            break;
        }
    // below the dynamics the remainder as a level (BD3 a)
    return db + 20.0 * std::log10(std::max(on.level, 1e-12));
}

double flowStrengthAtLevel(const BrassPerformance& s, int note, double levelDb)
{
    if (s.dynamicsTable.empty()) return -1.0;
    // the table at the key: linear between two keys, outside the nearest one
    std::vector<DynamicsPoint> t = s.dynamicsTable;
    std::sort(t.begin(), t.end(), [](const DynamicsPoint& a, const DynamicsPoint& b) { return a.note < b.note; });
    DynamicsPoint d = t.front();
    if (note >= t.back().note)
        d = t.back();
    else if (note > t.front().note)
        for (std::size_t i = 1; i < t.size(); ++i)
            if (note <= t[i].note)
            {
                const double w = static_cast<double>(note - t[i - 1].note) / (t[i].note - t[i - 1].note);
                d = DynamicsPoint{note, t[i - 1].pp + w * (t[i].pp - t[i - 1].pp), t[i - 1].mf + w * (t[i].mf - t[i - 1].mf),
                                 t[i - 1].ff + w * (t[i].ff - t[i - 1].ff)};
                break;
            }
    if (levelDb <= d.pp) return 0.0;
    if (levelDb <= d.mf) return d.mf > d.pp ? 0.5 * (levelDb - d.pp) / (d.mf - d.pp) : 0.5;
    if (levelDb >= d.ff) return 1.0;
    return d.ff > d.mf ? 0.5 + 0.5 * (levelDb - d.mf) / (d.ff - d.mf) : 1.0;
}

int partialAt(const BrassPerformance& s, int note)
{
    if (!playable(s, note)) return 0;
    for (const Key& t : s.keys)
        if (t.note == note && t.naturalTone > 0) return t.naturalTone;
    if (s.tubeFundamentalHz <= 0.0) return 0;
    const double extra = s.slidePerNote.points.empty() ? 0.0 : std::max(0.0, lin(s.slidePerNote, note));
    const double f = 1.0 / (1.0 / s.tubeFundamentalHz + 2.0 * extra / s.air().speedOfSound);
    return std::max(1, static_cast<int>(std::lround(targetToneHz(s, note) / f)));
}

double spreadCent(const BrassPerformance& s, int note)
{
    if (s.spread.empty()) return 0.0;
    const int n = partialAt(s, note);
    if (n <= 0) return 0.0;
    std::vector<SpreadPoint> t = s.spread;
    std::sort(t.begin(), t.end(), [](const SpreadPoint& a, const SpreadPoint& b) { return a.partial < b.partial; });
    if (n <= t.front().partial) return t.front().cent;
    if (n >= t.back().partial) return t.back().cent;
    for (std::size_t i = 1; i < t.size(); ++i)
        if (n <= t[i].partial)
        {
            if (t[i].partial == t[i - 1].partial) return t[i].cent;
            const double w = static_cast<double>(n - t[i - 1].partial) / (t[i].partial - t[i - 1].partial);
            return t[i - 1].cent + w * (t[i].cent - t[i - 1].cent);
        }
    return t.back().cent;
}

double spreadOnLip(const BrassPerformance& s, int note)
{
    const double sd = spreadCent(s, note);
    if (sd <= 0.0) return 0.0;
    const double share = s.lipSharePerNote.points.empty() ? 1.0 : std::abs(lin(s.lipSharePerNote, note));
    return share * kSpreadLipMaxCent > sd ? sd / share : kSpreadLipMaxCent;
}

bool playable(const BrassPerformance& s, int note)
{
    if (s.keys.empty()) return note >= s.noteMin && note <= s.noteMax;
    return std::any_of(s.keys.begin(), s.keys.end(), [&](const Key& t) { return t.note == note; });
}

double targetToneHz(const BrassPerformance& s, int note)
{
    for (const Key& t : s.keys)
        if (t.note == note && t.naturalTone > 0) return t.naturalTone * s.naturalFundamentalHz;
    return 440.0 * std::exp2((note - 69) / 12.0);
}

double restGap(const BrassPerformance& s, double lipHz)
{
    if (s.lipGapAtHz <= 0.0 || lipHz <= 0.0) return s.lipGapM;
    if (s.lipGapExponent == -1.0) return s.lipGapM * s.lipGapAtHz / lipHz;
    return s.lipGapM * std::pow(lipHz / s.lipGapAtHz, s.lipGapExponent);
}

double lipMass(const BrassPerformance& s, double lipHz)
{
    if (s.lipMassAtHz <= 0.0 || s.lipMassExponent == 0.0 || lipHz <= 0.0) return s.lipMassPerArea;
    return s.lipMassPerArea * std::pow(lipHz / s.lipMassAtHz, s.lipMassExponent);
}

double transverseLaw(double strength, double atHz, double exponent, double maximum, double rounding, double lipHz)
{
    const double x = strength * std::pow(lipHz / atHz, exponent);
    if (rounding <= 0.0) return std::min(maximum, x);
    if (x <= 0.0 || maximum <= 0.0) return 0.0;
    return maximum * std::pow(1.0 + std::pow(maximum / x, rounding), -1.0 / rounding);
}

double transverseStrength(const BrassPerformance& s, double lipHz)
{
    if (s.lipTransverseAtHz <= 0.0 || lipHz <= 0.0) return s.lipTransverseStrength;
    return transverseLaw(s.lipTransverseStrength, s.lipTransverseAtHz, s.lipTransverseExponent, s.lipTransverseMax, s.lipTransverseRounding, lipHz);
}

double effectiveBeta(const BrassPerformance& s, double extraM)
{
    return betaWith(s, fixedPotential(s), extraM);
}

double blowingPressure(const BrassPerformance& s, int note, double expression)
{
    const int n = std::clamp(note, s.noteMin, s.noteMax);
    const bool withEnd = !s.endPerNote.points.empty();
    return pressureFromThreshold(s, thresholdAt(s, n), withEnd, withEnd ? valueAtNote(s.endPerNote, n, Scale::Logarithmic) : 0.0, expression);
}

dynamics::AtLevel levelAt(const BrassPerformance& s, int note, double velocityLevelDb)
{
    return dynamics::atLevel(s.strengthPerLevel, s.dynamicsDb, std::clamp(note, s.noteMin, s.noteMax), velocityLevelDb);
}

dynamics::AtLevel levelWithFactor(const BrassPerformance& s, int note, double velocityLevelDb, double factor)
{
    // XB1 a (S296): below 1 too on the velocity level in dB (until S295 the strength times the factor there, AT3-2 a)
    return dynamics::atLevelWithFactor(s.strengthPerLevel, s.dynamicsDb, std::clamp(note, s.noteMin, s.noteMax), velocityLevelDb,
                                     std::clamp(factor, 0.0, kBreathFactorMax));
}

Bore wholeBore(const BrassPerformance& s, double extraM) { return core_models::wholeBore(s.bore, extraM); }

double handTimeS(const BrassPerformance& s, double changeM)
{
    return 2.0 * std::sqrt(0.5 * std::abs(changeM) / std::max(1e-3, s.handAcceleration));
}

namespace
{

/// 34m-10h-2: impulse and glissando per link from the slur; a *Slide* on the slide sets placement and lip of the link
/// (header of `Brass.hpp`).
void slurMembers(const BrassPerformance& s, const BrassStroke& a, BrassController& st)
{
    const bool tension = s.resonator == Resonator::Loop && s.slideMaxM > 0.0;
    const double wholeLength = length(s.bore.input) + s.bore.cylinderLengthM + length(s.bore.rest);
    const bool per = a.perLink.size() == a.chain.size();
    st.changes.assign(a.chain.size(), LinkChange{});
    st.changes.front().lipNote = a.chain.front().note;
    int partial = partialAt(s, a.chain.front().note);  // on which the running link sounds
    for (std::size_t k = 1; k < a.chain.size(); ++k)
    {
        const ChainLink &g = a.chain[k], &before = a.chain[k - 1];
        LinkChange& w = st.changes[k];
        w.lipNote = g.note;
        const int tuned = partialAt(s, g.note);
        const double semitones = std::abs(12.0 * std::log2(g.hz / before.hz));
        bool glides = g.slur == Slur::Slide && semitones > 0.0;
        bool alternatePosition = false;
        if (glides && tension && tuned != partial)
        {
            const double z = st.extra[k - 1] + (wholeLength + st.extra[k - 1]) * (before.hz / g.hz - 1.0);
            alternatePosition = glides = z >= 0.0 && z <= s.slideMaxM;
            if (alternatePosition)
            {
                st.extra[k] = z;
                w.lipNote = st.changes[k - 1].lipNote;
                st.lipPerNote[k] = lipAt(s, std::clamp(w.lipNote, s.noteMin, s.noteMax), per ? a.perLink[k].expression : a.expression);
            }
        }
        if (!alternatePosition) partial = tuned;
        const double displacement = st.extra[k] - st.extra[k - 1];
        if (glides)
            w.glideS = std::min(g.fromS - before.fromS, std::max(s.glissandoS * semitones, tension ? handTimeS(s, displacement) : 0.0));
        else
        {
            const bool running = tension && std::abs(1200.0 * std::log2((wholeLength + st.extra[k]) / (wholeLength + st.extra[k - 1]))) > kSlideRunningCent;
            w.tonguing = std::max(g.slur == Slur::Soft ? s.tonguingDepth : 0.0, running ? s.legatoTonguingDepth : 0.0);
        }
    }
}

}  // namespace

BrassController controllerFrom(const BrassPerformance& s, const BrassStroke& a)
{
    BrassController st;
    const bool per = a.perLink.size() == a.chain.size();  // 34m-10h-1: each link with its strength
    for (std::size_t i = 0; i < a.chain.size(); ++i)
    {
        const int n = std::clamp(a.chain[i].note, s.noteMin, s.noteMax);
        st.lipPerNote.push_back(lipAt(s, n, per ? a.perLink[i].expression : a.expression));
        st.extra.push_back(std::clamp(lin(s.slidePerNote, n), 0.0, std::max(s.slideMaxM, 10.0)));
    }
    if (a.chain.size() > 1) slurMembers(s, a, st);
    if (!a.chain.empty()) st.lipStart = openingAt(s, std::clamp(a.chain.front().note, s.noteMin, s.noteMax), a.expression);
    return st;
}

void computeBrassTone(const BrassPerformance& s, const BrassStroke& a, std::vector<float>& mono, std::int64_t frames, BrassInner* inner)
{
    simulate(s, a, controllerFrom(s, a), mono, frames, inner);
}

void computeBrassToneControlled(const BrassPerformance& s, const BrassStroke& a, const BrassController& st, std::vector<float>& mono,
                             std::int64_t frames, BrassInner* inner)
{
    if (st.lipPerNote.size() < a.chain.size() || st.extra.size() < a.chain.size())
    {
        mono.assign(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0f);
        return;
    }
    simulate(s, a, st, mono, frames, inner);
}

std::vector<double> registerPeaks(const BrassPerformance& s, double extraM, double toHz)
{
    const Air air = s.air();
    const Bore b = wholeBore(s, extraM);
    const auto magnitude = [&](double hz) { return std::abs(inputImpedance(b, hz, air)); };
    std::vector<double> peaks;
    const double step = 0.5;
    double y0 = magnitude(step), y1 = magnitude(2 * step);
    for (double f = 3 * step; f <= toHz; f += step)
    {
        const double y2 = magnitude(f);
        if (y1 > y0 && y1 >= y2)
        {
            const double d = 0.5 * (y0 - y2) / (y0 - 2.0 * y1 + y2);
            peaks.push_back(f - step + d * step);
        }
        y0 = y1;
        y1 = y2;
    }
    return peaks;
}

Complex impedanceInCore(const BrassPerformance& s, double extraM, double hz, int damper)
{
    const std::shared_ptr<const BrassPrepared> vb = preparedOf(s);
    if (s.resonator == Resonator::Modal) return vb->impedance.at(hz);
    const auto i = static_cast<std::size_t>(damper >= 0 && damper < static_cast<int>(s.dampers.size()) ? damper + 1 : 0);
    const double w = vb->extraWholeM > 0.0 ? std::clamp(extraM / vb->extraWholeM, 0.0, 1.0) : 0.0;
    return loopImpedance(vb->term, vb->closed[i], vb->extraWholeM > 0.0 ? vb->whole[i] : LoopFilter{}, w,
                             s.bore.cylinderLengthM + extraM, hz, kPreparedRate, s.air());
}

namespace
{

std::shared_ptr<BrassPrepared> prepareAt(const BrassPerformance& s, int rate)
{
    auto vb = std::make_shared<BrassPrepared>();
    vb->rate = rate;
    const Air air = s.air();
    if (s.resonator == Resonator::Modal)
    {
        const Bore b = wholeBore(s, 0.0);
        const std::vector<TransferPole> pole = polesFromTransfer(b, kOutputPolesToHz, 0.25, air);
        std::vector<TransferPole> bottom(pole.begin(), pole.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(pole.size(), std::max(1, s.modalPole))));
        std::vector<TransferPole> bank;
        for (const TransferPole& p : pole)
            if (p.hz < kOutputPolesToHz) bank.push_back(p);
        if (!bottom.empty())
        {
            const auto z = [&](double f) { return inputImpedance(b, f, air); };
            const double rest = meanRealPart(z, bottom.back().hz, kImpedanceResidualToHz);
            vb->impedance = fitResidualsWithHighPass(bottom, z, 30.0, bottom.back().hz, rate, rest, kImpedanceCornerShare * bottom.back().hz);
        }
        const RadiationPerFlow target(b, rate, air);
        const auto firTaps = static_cast<std::size_t>(std::lround(kOutputFirTapsAt48k * rate / 48000.0));
        vb->output = fitOutput(bank, std::cref(target), firTaps, rate, kOutputToRateShare * rate);
    }
    else
    {
        vb->term = inputTerm(s.bore.input, s.bore.cylinderRadiusM, rate, kTermTaps, air);
        vb->extraWholeM = extraWhole(s);
        std::vector<double> lengths{s.bore.cylinderLengthM};
        if (vb->extraWholeM > 0.0) lengths.push_back(s.bore.cylinderLengthM + vb->extraWholeM);
        for (int i = 0; i <= static_cast<int>(s.dampers.size()); ++i)
        {
            std::vector<LoopFilter> f = fixedLoopFiltersPerLength(remainderWithMute(s, i, false), s.bore.cylinderRadiusM, lengths,
                                                                   rate, kReflectionTaps, kRadiationTaps, air);
            vb->closed.push_back(f.front());
            vb->whole.push_back(f.size() > 1 ? f[1] : LoopFilter{});
            if (i > 0 && s.dampers[static_cast<std::size_t>(i - 1)].restClosed > 0.0)
            {
                std::vector<LoopFilter> h = fixedLoopFiltersPerLength(remainderWithMute(s, i, true), s.bore.cylinderRadiusM, lengths,
                                                                       rate, kReflectionTaps, kRadiationTaps, air);
                vb->handClosed.push_back(h.front());
                vb->handWhole.push_back(h.size() > 1 ? h[1] : LoopFilter{});
            }
            else
            {
                vb->handClosed.emplace_back();
                vb->handWhole.emplace_back();
            }
        }
    }
    return vb;
}

}  // namespace

void prepare(BrassPerformance& s)
{
    s.prepared = prepareAt(s, kPreparedRate);
}

std::shared_ptr<const BrassPrepared> preparedAt(const BrassPerformance& s, int rate)
{
    const std::shared_ptr<const BrassPrepared> base = preparedOf(s);
    if (rate == base->rate) return base;
    const std::lock_guard<std::mutex> lock(base->perRateLock);
    std::shared_ptr<const BrassPrepared>& preparedSet = base->perRate[rate];
    if (!preparedSet) preparedSet = prepareAt(s, rate);
    return preparedSet;
}

void sanitizeBrassPerformance(BrassPerformance& s)
{
    s.lipMassPerArea = std::clamp(s.lipMassPerArea, 0.05, 50.0);
    s.lipQFactor = std::clamp(s.lipQFactor, 0.3, 100.0);
    s.lipMassAtHz = std::clamp(s.lipMassAtHz, 0.0, 5000.0);
    s.lipMassExponent = std::clamp(s.lipMassExponent, -3.0, 3.0);
    s.lipWidthM = std::clamp(s.lipWidthM, 1e-3, 0.05);
    s.lipGapM = std::clamp(s.lipGapM, 0.0, 1e-2);
    s.lipGapAtHz = std::clamp(s.lipGapAtHz, 0.0, 5000.0);
    s.lipGapExponent = std::clamp(s.lipGapExponent, -3.0, 3.0);
    s.lipTransverseStrength = std::clamp(s.lipTransverseStrength, 0.0, 5.0);
    s.lipTransverseRatio = std::clamp(s.lipTransverseRatio, 1.01, 3.0);
    s.lipTransverseQFactor = std::clamp(s.lipTransverseQFactor, 0.3, 100.0);
    s.lipTransverseRounding = std::clamp(s.lipTransverseRounding, 0.0, 20.0);
    s.pressureMaxPa = std::clamp(s.pressureMaxPa, 0.0, 1e5);
    s.slideExtra = std::clamp(s.slideExtra, 0.0, 1.0);
    s.slidePositionCent = std::clamp(s.slidePositionCent, 0.0, 200.0);
    s.ppFactor = std::clamp(s.ppFactor, 1.0, 20.0);
    s.ffFactor = std::clamp(s.ffFactor, s.ppFactor, 50.0);
    s.beta = std::clamp(s.beta, 0.0, 2.0);
    s.vowelWeight = std::clamp(s.vowelWeight, 0.0, 1.0);
    s.slideMaxM = std::clamp(s.slideMaxM, 0.0, 2.0);
    s.valveTimeS = std::clamp(s.valveTimeS, 0.0, 0.5);
    s.handAcceleration = std::clamp(s.handAcceleration, 0.5, 1000.0);
    s.tonguingDepth = std::clamp(s.tonguingDepth, 0.0, 1.0);
    s.tonguingWidthS = std::clamp(s.tonguingWidthS, 0.005, 0.3);
    s.legatoTonguingDepth = std::clamp(s.legatoTonguingDepth, 0.0, 1.0);
    s.glissandoS = std::clamp(s.glissandoS, 0.025, 1.0);
    s.modalPole = std::clamp(s.modalPole, 1, 256);
}

}  // namespace lumi::core_models::brass
