/**
 * @file Modal.cpp
 * @brief InstrumentCore: the modal core and the impulse (calculation as in `HammerTone.cpp` of the app; from IC
 *        `rechnung/gemeinsam/Modal.cpp` `bb7e6d6`, only the namespace changed)
 */
#include "InstrumentCore/Modal.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

Mode modeFrom(double hz, double t60S, double massKg, double phiIn, double phiContact, double weightOut, Output output)
{
    const double omega = 2.0 * std::numbers::pi * hz;
    Mode m;
    m.lambda = Complex(-sigmaFromT60(t60S), omega);
    m.input = Complex(phiIn / (massKg * omega), 0.0);
    m.pickupPoint = phiContact;
    m.out = Complex(weightOut, 0.0);
    if (output == Output::Velocity) m.out *= m.lambda;
    if (output == Output::Acceleration) m.out *= m.lambda * m.lambda;
    return m;
}

ModalBank::ModalBank(std::vector<Mode> modes, double rate) : m_modes(std::move(modes)), m_rate(rate)
{
    setUpPoles();
}

void ModalBank::setUpPoles()
{
    m_pol.resize(m_modes.size());
    for (std::size_t i = 0; i < m_modes.size(); ++i) m_pol[i] = std::exp(m_modes[i].lambda / m_rate);
    m_poleDamper = m_pol;
    m_divisionFine = 0;
}

double ModalBank::displacement() const
{
    double y = 0.0;
    for (const Mode& m : m_modes) y += m.pickupPoint * m.state.imag();
    return y;
}

double ModalBank::output() const
{
    double y = 0.0;
    for (const Mode& m : m_modes) y += (m.out * m.state).imag();
    return y;
}

void ModalBank::step(double force, int division)
{
    const double dt = 1.0 / (m_rate * division);
    if (division == 1)
    {
        for (std::size_t i = 0; i < m_modes.size(); ++i)
            m_modes[i].state = m_poleDamper[i] * (m_modes[i].state + m_modes[i].input * (force * dt));
        return;
    }
    if (m_divisionFine != division)
    {
        m_poleFine.resize(m_modes.size());
        for (std::size_t i = 0; i < m_modes.size(); ++i) m_poleFine[i] = std::exp(m_modes[i].lambda * dt);
        m_divisionFine = division;
    }
    for (std::size_t i = 0; i < m_modes.size(); ++i)
        m_modes[i].state = m_poleFine[i] * (m_modes[i].state + m_modes[i].input * (force * dt));
}

void ModalBank::stepFree()
{
    for (std::size_t i = 0; i < m_modes.size(); ++i) m_modes[i].state *= m_poleDamper[i];
}

void ModalBank::damp(double sigma)
{
    for (std::size_t i = 0; i < m_modes.size(); ++i)
    {
        const Complex l = m_modes[i].lambda;
        m_poleDamper[i] = sigma > 0.0 ? std::exp(Complex(std::min(l.real(), -sigma), l.imag()) / m_rate) : m_pol[i];
    }
}

void ModalBank::ringOut(std::vector<double>& sum, std::int64_t from, std::int64_t frames, std::int64_t damperStart,
                          double sigmaDamper) const
{
    if (sum.size() < static_cast<std::size_t>(std::max<std::int64_t>(0, frames))) sum.resize(static_cast<std::size_t>(frames), 0.0);
    double largest = 0.0;
    for (const Mode& m : m_modes) largest += std::abs(m.out * m.state);
    const double threshold = 1e-7 * largest;
    for (const Mode& m : m_modes)
    {
        Complex z = m.state;
        const Complex pol = std::exp(m.lambda / m_rate);
        const Complex polD = sigmaDamper > 0.0 ? std::exp(Complex(std::min(m.lambda.real(), -sigmaDamper), m.lambda.imag()) / m_rate) : pol;
        for (std::int64_t i = from; i < frames; ++i)
        {
            const bool damper = damperStart >= 0 && i >= damperStart;
            sum[static_cast<std::size_t>(i)] += (m.out * z).imag();
            z *= damper ? polD : pol;
            if ((i & 63) == 0 && std::abs(m.out * z) < threshold) break;
        }
    }
}

std::vector<double> impulseResponse(const std::vector<Mode>& modes, double rate, std::int64_t frames)
{
    std::vector<double> h(static_cast<std::size_t>(std::max<std::int64_t>(0, frames)), 0.0);
    for (const Mode& m : modes)
    {
        const Complex pol = std::exp(m.lambda / rate);
        Complex z = pol * m.input;  // an impulse of 1 N·s at sample 0, visible from sample 1 on
        for (std::int64_t i = 1; i < frames; ++i)
        {
            h[static_cast<std::size_t>(i)] += (m.out * z).imag();
            z *= pol;
        }
    }
    return h;
}

std::int64_t tailFrames(const std::vector<Mode>& modes, double rate, double db, std::int64_t maxFrames)
{
    double sigma = 0.0;
    bool first = true;
    for (const Mode& m : modes)
    {
        const double s = -m.lambda.real();
        if (s > 0.0 && (first || s < sigma)) sigma = s;
        first = first && !(s > 0.0);
    }
    if (!(sigma > 0.0)) return std::max<std::int64_t>(1, maxFrames);
    const double t = db / 20.0 * std::log(10.0) / sigma;
    return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::ceil(t * rate)), 1, std::max<std::int64_t>(1, maxFrames));
}

std::array<Complex, 4> pairStep(Complex ls, Complex lp, double kappa, double dt)
{
    const Complex center = 0.5 * (ls + lp);
    const Complex half = 0.5 * (ls - lp);
    const Complex d = std::sqrt(half * half - kappa * kappa);
    const Complex e = std::exp(center * dt);
    const Complex ch = std::cosh(d * dt);
    const Complex sh = std::abs(d) * dt > 1e-8 ? std::sinh(d * dt) / d : Complex(dt, 0.0);
    const Complex ik(0.0, -kappa);
    return {e * (ch + sh * half), e * sh * ik, e * sh * ik, e * (ch - sh * half)};
}

std::array<Complex, 4> pairStepWith(Complex ls, Complex lp, Complex c, double dt)
{
    const Complex center = 0.5 * (ls + lp);
    const Complex half = 0.5 * (ls - lp);
    const Complex d = std::sqrt(half * half + c * c);
    const Complex e = std::exp(center * dt);
    const Complex ch = std::cosh(d * dt);
    const Complex sh = std::abs(d) * dt > 1e-8 ? std::sinh(d * dt) / d : Complex(dt, 0.0);
    return {e * (ch + sh * half), e * sh * c, e * sh * c, e * (ch - sh * half)};
}

ImpulseMeasurement applyImpulse(ModalBank& bank, const ImpulseExciter& a, double tempo, std::vector<double>& sum, int oversampling,
                    double maxS, double freeS)
{
    ImpulseMeasurement measurement;
    const double fs = bank.rate();
    const double dtFine = 1.0 / (fs * oversampling);
    const auto contactMax = std::max<std::int64_t>(1, std::llround(maxS * fs));
    const auto freeRequired = std::max<std::int64_t>(1, std::llround(freeS * fs * oversampling));
    if (sum.size() < static_cast<std::size_t>(contactMax)) sum.resize(static_cast<std::size_t>(contactMax), 0.0);
    double headY = 0.0;
    double headV = tempo;
    double previousIndentation = 0.0;
    const double eps = std::clamp(a.eps, 0.0, 0.999);
    const double f0 = a.q0 / (1.0 - eps);
    const double decay = a.tauS > 0.0 ? std::exp(-dtFine / a.tauS) : 0.0;
    double memory = 0.0;
    std::int64_t stepFree = 0;
    bool touched = false;
    bool inContact = false;
    double firstContactS = 0.0;
    std::int64_t n = 0;
    for (; n < contactMax; ++n)
    {
        sum[static_cast<std::size_t>(n)] += bank.output();
        for (int u = 0; u < oversampling; ++u)
        {
            const double indentation = (headY - bank.displacement()) * 1000.0;  // mm
            double force = 0.0;
            if (a.huntCrossley)
            {
                const double tempoMm = (indentation - previousIndentation) / dtFine;
                force = indentation > 0.0 ? std::max(0.0, a.q0 * std::pow(indentation, a.p) * (1.0 + a.lambdaHc * tempoMm)) : 0.0;
            }
            else
            {
                const double phi = indentation > 0.0 ? std::pow(indentation, a.p) : 0.0;
                memory = memory * decay + phi * a.tauS * (1.0 - decay);
                force = std::max(0.0, f0 * (phi - (a.tauS > 0.0 ? eps * memory / a.tauS : 0.0)));
            }
            previousIndentation = indentation;
            bank.step(force, oversampling);
            headV -= force / a.massKg * dtFine;
            headY += headV * dtFine;
            if (force > 0.0)
            {
                const double t = (static_cast<double>(n) * oversampling + u) * dtFine;
                if (!touched) firstContactS = t;
                if (!inContact) ++measurement.contacts;
                inContact = true;
                measurement.contactS = t - firstContactS;
                measurement.forcePeakN = std::max(measurement.forcePeakN, force);
                touched = true;
                stepFree = 0;
            }
            else
            {
                inContact = false;
                if (touched && headV < 0.0) ++stepFree;
            }
        }
        if (touched && stepFree >= freeRequired)
        {
            ++n;
            break;
        }
    }
    measurement.frames = n;
    return measurement;
}

}  // namespace lumi::core_models
