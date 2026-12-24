/**
 * @file Schwankung.cpp
 * @brief InstrumentModels, geteilter Baustein (34m-10d-1): Zufallsfolge, Schwankung, Strahlrauschen (Herleitung im Kopf von
 *        `Schwankung.hpp`)
 */
#include "InstrumentModels/gemeinsam/Schwankung.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::core_models
{

namespace
{

constexpr double kPi = std::numbers::pi;
/// die Strahlgeschwindigkeit wird ueber so viel geglaettet (wie die Probe S279)
constexpr double kGlattS = 0.01;
/// die Mitte des Bandpasses wird alle so viele Takte neu gesetzt (die Geschwindigkeit ist ueber 10 ms geglaettet)
constexpr int kMitteAlle = 16;

std::uint64_t splitmix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

}  // namespace

Zufallsfolge::Zufallsfolge(std::uint64_t saat) : m_zustand(splitmix(saat))
{
    if (m_zustand == 0) m_zustand = 0x9E3779B97F4A7C15ull;  // xorshift darf nicht bei 0 stehen
}

double Zufallsfolge::gleich()
{
    m_zustand ^= m_zustand >> 12;
    m_zustand ^= m_zustand << 25;
    m_zustand ^= m_zustand >> 27;
    const std::uint64_t r = m_zustand * 0x2545F4914F6CDD1Dull;
    // 53 Bit nach (0, 1): nie 0 (der Logarithmus in `normal`)
    return (static_cast<double>(r >> 11) + 0.5) / 9007199254740992.0;
}

double Zufallsfolge::normal()
{
    if (m_hatZweiten)
    {
        m_hatZweiten = false;
        return m_zweiter;
    }
    // RZ8 a: das polare Verfahren nach Marsaglia (ohne sin / cos; im Mittel 1,27 Paare gleichverteilter Werte je Paar)
    double u = 0.0, v = 0.0, s = 0.0;
    do
    {
        u = 2.0 * gleich() - 1.0;
        v = 2.0 * gleich() - 1.0;
        s = u * u + v * v;
    } while (s >= 1.0 || s == 0.0);
    const double f = std::sqrt(-2.0 * std::log(s) / s);
    m_zweiter = v * f;
    m_hatZweiten = true;
    return u * f;
}

Schwankung::Schwankung(Zufallsfolge& folge)
{
    m_x1 = m_ziel1 = folge.normal();
    m_x2 = m_ziel2 = folge.normal();
}

void Schwankung::schritt(Zufallsfolge& folge, double dt, double eckHz)
{
    // RZ8 a: alle `kSchwankungAlle` Takte ein exakter Schritt des Prozesses ueber die ganze Spanne, dazwischen linear —
    // die Ecke liegt unter 20 Hz, die Spanne bei 48 kHz ist 1/3 ms
    if (m_zaehler == 0)
    {
        const double tau = 1.0 / (2.0 * kPi * std::max(1e-3, eckHz));
        const double e = std::exp(-kSchwankungAlle * dt / tau), b = std::sqrt(std::max(0.0, 1.0 - e * e));
        m_von1 = m_ziel1;
        m_von2 = m_ziel2;
        m_ziel1 = m_ziel1 * e + b * folge.normal();
        m_ziel2 = m_ziel2 * e + b * folge.normal();
    }
    m_zaehler = (m_zaehler + 1) % kSchwankungAlle;
    const double anteil = (m_zaehler == 0 ? kSchwankungAlle : m_zaehler) / static_cast<double>(kSchwankungAlle);
    m_x1 = m_von1 + (m_ziel1 - m_von1) * anteil;
    m_x2 = m_von2 + (m_ziel2 - m_von2) * anteil;
}

Strahlrauschen::Strahlrauschen(double rate, double q, double jeU)
    : m_rate(rate), m_q(std::max(0.05, q)), m_jeU(jeU), m_glatt(1.0 - std::exp(-1.0 / (kGlattS * rate)))
{
    setzeMitte(0.0);
}

void Strahlrauschen::geschwindigkeit(double u) { m_u += m_glatt * (u - m_u); }

void Strahlrauschen::setzeMitte(double hz)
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

double Strahlrauschen::schritt(Zufallsfolge& folge)
{
    // die Mitte folgt der Geschwindigkeit; der Zaehler laeuft im Zustand der Filter mit (x1 ist der letzte Eingang)
    if (++m_zaehler >= kMitteAlle)
    {
        m_zaehler = 0;
        setzeMitte(m_jeU * m_u);
    }
    const double x = folge.normal();
    const double y = m_b0 * x + m_b2 * m_x2 - m_a1 * m_y1 - m_a2 * m_y2;
    m_x2 = m_x1;
    m_x1 = x;
    m_y2 = m_y1;
    m_y1 = y;
    return y * m_norm;
}

}  // namespace lumi::kern
