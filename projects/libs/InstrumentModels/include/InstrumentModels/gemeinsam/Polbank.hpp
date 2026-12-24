/**
 * @file Polbank.hpp
 * @brief Gemeinsam: eine Bank komplexer Pole im Zeitschritt — skalar oder mit AVX, zur Laufzeit gewaehlt (34m-7c, S270)
 *
 * Je Pol p_n und Gewicht g_n ein Zustand z_n; je Takt mit dem Eingang e:
 *
 *     z_n ← p_n · z_n + e,     Ausgang = Σ 2 · Re(g_n · z_n)   (mit dem neuen z_n)
 *
 * Das ist der Takt des modalen Resonators (`ModalKern`: e = U·Δt, g = Residuum · Pol) und der Bank im Ausgang des
 * Alphorns (`Rohrausgang`: e = U·Δt, g = Gewicht; LR23 a, LR27 a). Die komplexe Multiplikation steht ausgeschrieben
 * (Re = p_r z_r − p_i z_i, Im = p_r z_i + p_i z_r, wie `std::complex` fuer endliche Werte), Pole und Gewichte als getrennte
 * Felder (Real- und Imaginaerteil), auf ein Vielfaches von 4 mit Polen und Gewichten null aufgefuellt.
 *
 * - **skalar**: die Summe in vier Teilsummen fester Reihenfolge (Pol 4m + k in Teilsumme k), am Ende (s0 + s1) + (s2 + s3);
 * - **AVX**: dieselben vier Teilsummen als die vier Lanes — jede Rechnung in derselben Reihenfolge, ohne FMA. Bit fuer Bit
 *   wie skalar (Test „34m-7c“).
 *
 * Bis S270 rechneten `ModalKern` und `Rohrausgang` ueber `std::complex` mit einer Summe der Reihe nach; die Zustaende sind
 * dieselben, die Summe rundet in der neuen Reihenfolge auf der Ebene einzelner Bits anders.
 *
 * Gewaehlt wird ueber `taktMitAvx()` (`gemeinsam/Avx`).
 */
#pragma once

#include "InstrumentCore/Modal.hpp"
#include "InstrumentModels/gemeinsam/Avx.hpp"

#include <cstddef>
#include <vector>

namespace lumi::core_models
{

class Polbank
{
public:
    Polbank() = default;
    /// Je Pol ein Gewicht (gleich viele).
    Polbank(const std::vector<Complex>& pol, const std::vector<Complex>& gewicht);

    /// Den Eingang dieses Takts eintragen; liefert Σ 2 · Re(g · z) mit den neuen Zustaenden.
    double schritt(double eingang);

    /// Die Zahl der Pole (ohne die aufgefuellten).
    [[nodiscard]] std::size_t groesse() const { return m_echt; }

private:
    std::vector<double> m_pr, m_pi, m_gr, m_gi, m_zr, m_zi;
    std::size_t m_echt = 0;
};

}  // namespace lumi::kern
