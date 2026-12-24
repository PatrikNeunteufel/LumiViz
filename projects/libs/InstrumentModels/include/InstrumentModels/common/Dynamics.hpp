/**
 * @file Dynamik.hpp
 * @brief InstrumentModels, gemeinsam: die Anschlagstufe an Kernen mit dauernder Anregung — Stufe → Staerke je Taste und
 *        der Rest als Pegel (Instrumente_IC_Konzept.md ZV10 a; BD1 a, BD3 a, S272)
 *
 * Ein Kern, dessen Staerke ein Blasdruck oder Wind ist (Zunge, Blech), traegt je Taste zehn gestimmte Kurven
 * `strengthAtLevel2` … `strengthAtLevel20`: die Staerke (Expression 0 … 1), bei der die Taste 2, 4 … 20 dB leiser klingt
 * als bei Staerke 1, und die Kurve `dynamicRange`: wie viel leiser sie bei Staerke 0 klingt (dB, ≥ 0). Eine Stufe
 * zwischen zwei Stuetzstellen wird linear gelesen, die letzte Stuetzstelle ist (−Dynamik, 0). **Unter der Dynamik der
 * Taste** blaest der Kern Staerke 0 und senkt seinen Ausgang um den Rest (BD3 a): Pegel = 10^((Stufe + Dynamik)/20) —
 * eine Note bei −x dB klingt so an jeder Taste x dB leiser, unter pp mit dem Klang von pp.
 *
 * Gemessen werden die Kurven am Dauerton (BD2 a: der Pegel am Ende des Haltens, wie die Zunge ZV10 a), vom Stimmer der
 * Klasse (`InstrumentMeasure/Dynamik.hpp`).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneCore.hpp"  // Spur, spurWert (XB1 a)

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::dynamics
{

/// Die Stufen der Kurven Stufe → Staerke: −2, −4 … −20 dB.
inline constexpr int kLevels = 10;
[[nodiscard]] constexpr int velocityLevelDb(int k) { return -2 * (k + 1); }  ///< k = 0 … kStufen − 1
/// Der Name der gestimmten Kurve der Stufe k: `strengthAtLevel2` … `strengthAtLevel20`.
[[nodiscard]] std::string levelName(int k);
/// Der Name der gestimmten Kurve der Dynamik je Taste (dB, Staerke 1 gegen 0).
inline constexpr std::string_view kDynamics = "dynamicRange";

/// Was eine Stufe an einer Taste ergibt.
struct AtLevel
{
    double strength = 1.0;  ///< die Expression, mit der der Kern blaest (mal der Spur `expression`, SK4 a)
    double level = 1.0;    ///< der Faktor am Ausgang (unter der Dynamik der Taste < 1, sonst 1)
};

/// Die Stufe `stufeDb` (≤ 0) an der Taste `note` (schon auf den Umfang geklemmt) aus den Kurven (siehe Kopf). Ohne
/// gestimmte Kurven Staerke und Pegel 1 (die Stufe wirkt nicht); ohne Dynamik kein Rest (unter −20 dB der Wert dort).
[[nodiscard]] AtLevel atLevel(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevelDb);

/// Seit 0.60.0 (S296, XB1 a): dieselbe Stufe mit einem Faktor der Spuren (Expression, am Blech mal dem Atem): er wirkt auf der
/// Stufe in dB — Stufe + 40 · lg Faktor (der Pegel e² der Expression, SK9 a), hoechstens 0 dB —, unter der Dynamik der Taste
/// bleibt der Rest als Pegel (BD3 a). So folgt die Lautheit der gezeichneten Kurve und die Klangfarbe der Anregung. Faktor 1:
/// genau `anStufe`. Ohne gestimmte Kurven (die Stufe wirkt dort nicht) die Staerke mal dem Faktor, hoechstens 1.
[[nodiscard]] AtLevel atLevelWithFactor(const std::vector<Curve>& strengthPerLevel, const Curve& dynamicsDb, int note, double velocityLevelDb, double factor);

/// Seit 0.60.0 (XB1 a): Staerke und Rest ueber die Zeit aus einer oder zwei Spuren, deren Produkt der Faktor ist.
struct LevelContour
{
    AtLevel start;      ///< am Frame 0
    Lane strength, rest;  ///< leer, wo nichts laeuft (es gilt `anfang`); sonst je Millisekunde und an jedem Punkt
};
/// `a` und `b` in Frames ab dem Beginn des Tons (leer = 1); `anBei` die Stufe zum Faktor (`anStufeMitFaktor`). Tragen beide hoechstens
/// einen Punkt, laeuft nichts.
[[nodiscard]] LevelContour levelContour(const Lane& a, const Lane& b, double rate, const std::function<AtLevel(double factor)>& atFactor);

}  // namespace lumi::kern::dynamik
