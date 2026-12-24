/**
 * @file Steg.hpp
 * @brief InstrumentCore: der Koerper am Steg, wie ihn ein Kern in seiner Saitenschleife rechnet (Instrumente_IC_Konzept.md
 *        GZ5 a, GZ5-1 a, GZ7 a; Teilplan 34k-7b)
 *
 * Die App laedt den Koerper eines Instruments einmal (`InstrumentBody`, `.lvinstbody`) und reicht ihn als `Steg` mit dem
 * Tonauftrag (`Tonauftrag::steg`); der Kern bindet `InstrumentBody` nicht ein. Ein `Steg` traegt:
 *
 * - die Moden der Koerperdatei (Frequenz, Verlustfaktor η, Richtung am Steg) — gemeinsam fuer alle Stegpunkte, damit der
 *   Kern die Punkte ueber den Koerper koppeln kann (Mitschwingen, GZ3 a: Y[(i,a),(j,b)] = Σ φ_ni φ_nj d_na d_nb c_n);
 * - je Stegpunkt den Formwert jeder Mode laengs ihrer Richtung und die Streuung φ_rms des statistischen Teils;
 * - die Dichte des statistischen Teils n(f) — der Kern rechnet daraus den Daempfer ueber den Moden,
 *   Re Y = n(f) · φ_rms² / 4 (GZ5-1 a).
 *
 * Er traegt **alle** Stegpunkte des Koerpers; welche ein Ton braucht (die gespielte Saite, die freien Saiten, ein Chor an
 * mehreren Punkten), weiss der Kern aus seiner Tafel und waehlt sie ueber `punktZu`. Die App gibt fuer jeden Stegpunkt,
 * an dem der Kern eine Kraft ausgibt (`Stegkraft`, `Tonkern::rechneAmSteg`), die Faltung mit der Antwort des ganzen
 * Koerpers dazu (GZ5 a).
 *
 * Die Richtung je Mode: Winkel gegen die Senkrechte der Decke in Grad, in der Ebene quer zu den Saiten; 0 = senkrecht
 * (jeder Koerper aus einem Bauplan), ±90 = nur parallel zur Decke (KQ35-2 a). Der Formwert steht laengs dieser Richtung:
 * senkrecht φ · cos, parallel φ · sin — wie `bridge` / `bridgeAngle` der Koerperdatei.
 *
 * Die Teile stehen in `Steg` (`Steg::Mode`, `Steg::Punkt`, `Steg::Dichte`): `zupf::StegMode` (die Stegmoden der Vorlage
 * aus IC) und `koerper::Stegpunkt` (der Ort im Bauplan) tragen dieselben Namen.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include <string>
#include <vector>

namespace lumi::core_models
{

/// Der Koerper am Steg.
struct Bridge
{
    /// Eine Mode des Koerpers.
    struct Mode
    {
        double hz = 0.0;
        double loss = 0.0;     ///< Verlustfaktor η
        double angleDegrees = 0.0;  ///< die Richtung, in der sie den Steg bewegt, gegen die Senkrechte der Decke

        [[nodiscard]] bool operator==(const Mode&) const = default;
    };

    /// Ein Stegpunkt: wo eine Saite (oder ein Chor) auf dem Steg liegt.
    struct Point
    {
        int key = -1;            ///< die Taste des Stegpunkts im Koerper (MIDI, `stegTasten` der Koerperdatei)
        std::vector<double> form;  ///< je Mode der Formwert laengs ihrer Richtung, 1/√kg
        double spread = 0.0;     ///< φ_rms der Formwerte im statistischen Teil, 1/√kg; 0 = keiner
        int bridge = 0;              ///< auf welchem Steg (S304, GZ12 a): 0 der Hauptsteg, 1 der 4'-Steg des Cembalos

        [[nodiscard]] bool operator==(const Point&) const = default;
    };

    /// Die Dichte des statistischen Teils ueber den Moden der Datei: n(f) = dichte + anstieg · (f − vonHz) fuer
    /// vonHz ≤ f < bisHz. `dichte` 0 = keiner.
    struct Density
    {
        double fromHz = 0.0;
        double toHz = 0.0;
        double density = 0.0;   ///< Moden je Hz bei `vonHz`
        double rise = 0.0;  ///< Moden je Hz², ≥ 0

        [[nodiscard]] double at(double f) const
        {
            return f < fromHz || f >= toHz ? 0.0 : density + rise * (f - fromHz);
        }

        [[nodiscard]] bool operator==(const Density&) const = default;
    };

    std::vector<Mode> modes;     ///< aufsteigend nach Frequenz
    std::vector<Point> points;   ///< je Steg und Taste hoechstens einer
    Density density;

    /// Der Stegpunkt dieser Taste auf dem Steg `steg`, oder `nullptr` (genau gesucht wie `stegpunktVon` der App, KQ22 a).
    [[nodiscard]] const Point* pointFor(int key, int bridge = 0) const;

    [[nodiscard]] bool operator==(const Bridge&) const = default;
};

/// Was an einem Steg nicht stimmt (leer = gut): eine Mode mit Frequenz ≤ 0, Verlust ≤ 0 oder Winkel ausserhalb ±90, die
/// Moden nicht aufsteigend, ein Stegpunkt mit Taste ausserhalb 0 … 127 oder doppelt, mit einer anderen Zahl Formwerte als
/// Moden, mit einem Wert, der keine Zahl ist, oder mit negativer Streuung; eine Dichte < 0 oder mit `bisHz` ≤ `vonHz`.
[[nodiscard]] std::vector<std::string> checkBridge(const Bridge& bridge);

}  // namespace lumi::kern
