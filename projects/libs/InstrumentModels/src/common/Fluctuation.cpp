/**
 * @file Schwankung.cpp
 * @brief InstrumentModels, geteilter Baustein (34m-10d-1): Zufallsfolge, Schwankung, Strahlrauschen (Herleitung im Kopf von
 *        `Schwankung.hpp`)
 */
#include "InstrumentModels/common/Fluctuation.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;
/// die Strahlgeschwindigkeit wird ueber so viel geglaettet (wie die Probe S279)
constexpr double kSmoothS = 0.01;
/// die Mitte des Bandpasses wird alle so viele Takte neu gesetzt (die Geschwindigkeit ist ueber 10 ms geglaettet)
constexpr int kCenterEvery = 16;

std::uint64_t splitmix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

}  // namespace

RandomSequence::RandomSequence(std::uint64_t seed) : m_state(splitmix(seed))
{
    if (m_state == 0) m_state = 0x9E3779B97F4A7C15ull;  // xorshift darf nicht bei 0 stehen
}

double RandomSequence::uniform()
{
    m_state ^= m_state >> 12;
    m_state ^= m_state << 25;
    m_state ^= m_state >> 27;
    const std::uint64_t r = m_state * 0x2545F4914F6CDD1Dull;
    // 53 Bit nach (0, 1): nie 0 (der Logarithmus in `normal`)
    return (static_cast<double>(r >> 11) + 0.5) / 9007199254740992.0;
}

double RandomSequence::normal()
{
    if (m_hasSecond)
    {
        m_hasSecond = false;
        return m_second;
    }
    // RZ8 a: das polare Verfahren nach Marsaglia (ohne sin / cos; im Mittel 1,27 Paare gleichverteilter Werte je Paar)
    double u = 0.0, v = 0.0, s = 0.0;
    do
    {
        u = 2.0 * uniform() - 1.0;
        v = 2.0 * uniform() - 1.0;
        s = u * u + v * v;
    } while (s >= 1.0 || s == 0.0);
    const double f = std::sqrt(-2.0 * std::log(s) / s);
    m_second = v * f;
    m_hasSecond = true;
    return u * f;
}

Fluctuation::Fluctuation(RandomSequence& sequence)
{
    m_x1 = m_target1 = sequence.normal();
    m_x2 = m_target2 = sequence.normal();
}

void Fluctuation::step(RandomSequence& sequence, double dt, double cornerHz)
{
    // RZ8 a: alle `kSchwankungAlle` Takte ein exakter Schritt des Prozesses ueber die ganze Spanne, dazwischen linear —
    // die Ecke liegt unter 20 Hz, die Spanne bei 48 kHz ist 1/3 ms
    if (m_counter == 0)
    {
        const double tau = 1.0 / (2.0 * kPi * std::max(1e-3, cornerHz));
        const double e = std::exp(-kFluctuationInterval * dt / tau), b = std::sqrt(std::max(0.0, 1.0 - e * e));
        m_from1 = m_target1;
        m_from2 = m_target2;
        m_target1 = m_target1 * e + b * sequence.normal();
        m_target2 = m_target2 * e + b * sequence.normal();
    }
    m_counter = (m_counter + 1) % kFluctuationInterval;
    const double share = (m_counter == 0 ? kFluctuationInterval : m_counter) / static_cast<double>(kFluctuationInterval);
    m_x1 = m_from1 + (m_target1 - m_from1) * share;
    m_x2 = m_from2 + (m_target2 - m_from2) * share;
}

JetNoise::JetNoise(double rate, double q, double jeU)
    : m_rate(rate), m_q(std::max(0.05, q)), m_jeU(jeU), m_smooth(1.0 - std::exp(-1.0 / (kSmoothS * rate)))
{
    setCenter(0.0);
}

void JetNoise::setVelocity(double u) { m_u += m_smooth * (u - m_u); }

void JetNoise::setCenter(double hz)
{
    const double f = std::clamp(hz, 20.0, 0.45 * m_rate);
    const double w = 2.0 * kPi * f / m_rate, al = std::sin(w) / (2.0 * m_q), a0 = 1.0 + al;
    m_b0 = al / a0;
    m_b2 = -al / a0;
    m_a1 = -2.0 * std::cos(w) / a0;
    m_a2 = (1.0 - al) / a0;
    // aequivalente Rauschbreite eines Resonators zweiter Ordnung: π/2 · f/Q
    m_norm = std::sqrt(m_rate / (2.0 * 0.5 * kPi * f / m_q));
}

double JetNoise::step(RandomSequence& sequence)
{
    // die Mitte folgt der Geschwindigkeit; der Zaehler laeuft im Zustand der Filter mit (x1 ist der letzte Eingang)
    if (++m_counter >= kCenterEvery)
    {
        m_counter = 0;
        setCenter(m_jeU * m_u);
    }
    const double x = sequence.normal();
    const double y = m_b0 * x + m_b2 * m_x2 - m_a1 * m_y1 - m_a2 * m_y2;
    m_x2 = m_x1;
    m_x1 = x;
    m_y2 = m_y1;
    m_y1 = y;
    return y * m_norm;
}

}  // namespace lumi::kern
