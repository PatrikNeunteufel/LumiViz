/**
 * @file Schwankung.hpp
 * @brief InstrumentModels, geteilter Baustein (34m-10d-1): die natuerliche Schwankung eines Spielers im Dauerton und das
 *        Geraeusch des Strahls — eine Zufallsfolge aus einer Saat, zwei langsame Zufallsprozesse und Rauschen durch einen
 *        Bandpass mit wandernder Mitte
 *
 * Gemessen an Aufnahmen von Trompete und Posaune (TU Berlin, Iowa MIS) mit derselben Messkette wie der Kern
 * (`docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`; AT1 a, AT1-1 a, AT1-2 a, AT2-1 a, SA1 a):
 *
 * - **Schwankung** (`Schwankung`): zwei Ornstein-Uhlenbeck-Prozesse mit Varianz 1 und einer gemeinsamen Ecke f_c
 *   (Lorentz-Spektrum, τ = 1 / (2π f_c)), alle 16 Takte exakt fortgeschrieben, x ← x·e^(−Δ/τ) + √(1 − e^(−2Δ/τ))·N(0, 1),
 *   dazwischen linear (RZ8 a; bis dahin Euler je Takt). Der Kern multipliziert damit
 *   seine Stellgroessen (etwa Blasdruck · (1 + s_P · x_P), Lippenfrequenz · (1 + s_L · x_L)); Staerke und Ecke kommen je
 *   Takt herein, sie folgen der Expression.
 * - **Strahlrauschen** (`Strahlrauschen`): weisses Rauschen durch einen Bandpass zweiter Ordnung (RBJ, Spitze 0 dB), auf
 *   Varianz 1 im Band normiert (aequivalente Rauschbreite π/2 · f/Q); die Mitte f = K · U folgt der ueber 10 ms
 *   geglaetteten Strahlgeschwindigkeit U (Turbulenz bei fester Laenge: die Spitze waechst mit der Geschwindigkeit). Der
 *   Kern speist damit einen Drucksprung im Kessel ein (AT2-3 a).
 *
 * Die Zufallsfolge ist xorshift64* nach einer SplitMix64-Mischung der Saat, die Normalverteilung nach dem polaren
 * Verfahren von Marsaglia (RZ8 a; bis dahin Box–Muller) — Bit
 * fuer Bit gleich auf jeder Plattform (ohne `std::normal_distribution`, deren Folge die Bibliothek bestimmt). Eine Saat
 * gibt immer dieselbe Folge; ohne Saat rechnet der Kern keinen dieser Bausteine (TX1 b: spaeter kann eine Textur die
 * Quelle der Schwankung ersetzen, ohne den Kern zu aendern).
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include <cstdint>

namespace lumi::core_models
{

/// Eine Zufallsfolge aus einer Saat: gleichverteilt (0, 1) und normalverteilt N(0, 1).
class RandomSequence
{
public:
    explicit RandomSequence(std::uint64_t seed);
    /// gleichverteilt in (0, 1), nie 0
    [[nodiscard]] double uniform();
    /// normalverteilt N(0, 1) (Box–Muller, je zwei Werte aus einem Paar)
    [[nodiscard]] double normal();

private:
    std::uint64_t m_state;
    bool m_hasSecond = false;
    double m_second = 0.0;
};

/// Zwei langsame Zufallsprozesse (Ornstein-Uhlenbeck, Varianz 1) mit gemeinsamer Ecke.
class Fluctuation
{
public:
    /// Startwerte aus der Folge (im stationaeren Zustand, Varianz 1).
    explicit Fluctuation(RandomSequence& sequence);
    /// Einen Takt der Laenge `dt` (s) bei der Ecke `eckHz`.
    void step(RandomSequence& sequence, double dt, double cornerHz);
    [[nodiscard]] double first() const { return m_x1; }
    [[nodiscard]] double second() const { return m_x2; }

private:
    double m_x1 = 0.0;
    double m_x2 = 0.0;
    double m_from1 = 0.0, m_from2 = 0.0, m_target1 = 0.0, m_target2 = 0.0;
    int m_counter = 0;
};

/// RZ8 a: so viele Takte liegen zwischen zwei Schritten der Schwankung (dazwischen linear).
inline constexpr int kFluctuationInterval = 16;

/// Rauschen durch einen Bandpass mit wandernder Mitte K · U, auf Varianz 1 im Band normiert.
class JetNoise
{
public:
    /// `rate` in Hz, `q` die Guete des Bandpasses, `jeU` die Mitte je Strahlgeschwindigkeit (Hz je m/s).
    JetNoise(double rate, double q, double jeU);
    /// Die Strahlgeschwindigkeit dieses Takts (m/s; nur wenn der Spalt offen ist und Luft fliesst) — sie wird ueber 10 ms
    /// geglaettet und setzt die Mitte.
    void setVelocity(double u);
    /// Der naechste Wert ξ (Varianz 1 im Band).
    [[nodiscard]] double step(RandomSequence& sequence);
    /// Die geglaettete Strahlgeschwindigkeit (m/s).
    [[nodiscard]] double smoothed() const { return m_u; }

private:
    void setCenter(double hz);
    double m_rate, m_q, m_jeU, m_smooth;
    double m_u = 0.0;
    double m_b0 = 0.0, m_b2 = 0.0, m_a1 = 0.0, m_a2 = 0.0, m_norm = 1.0;
    double m_x1 = 0.0, m_x2 = 0.0, m_y1 = 0.0, m_y2 = 0.0;
    int m_counter = 0;
};

}  // namespace lumi::kern
