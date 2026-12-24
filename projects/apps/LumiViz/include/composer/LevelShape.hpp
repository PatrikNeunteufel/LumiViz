/**
 * @file Pegelform.hpp
 * @brief Composer: die Form einer Blende oder eines Mittelstuecks der
 *        Pegelkurve, ohne Zeit — und wie die Teile eines Clips Platz finden
 *        (docs/ui/Composer_Konzept.md §9, Stufe C4 Teil 2)
 *
 * Eine `Pegelform` ist eine Kurve in Anteilen: x = 0…1 ueber ihre Weite,
 * y = Pegel 0…1. Dauer, Weite und Lage gehoeren nicht zu ihr — sie sind
 * Parameter am Clip (Vorgabe Patrik S96). So passt dieselbe Form auf jede
 * Laenge und laesst sich als Preset halten.
 *
 * Zwei Arten:
 * - **Blende** — laeuft von (0,0) nach (1,1). Als Ausblendung wird sie an der
 *   y-Achse gespiegelt (zeitlich rueckwaerts).
 * - **Stueck** — ein Teil mitten im Clip. An der x-Achse gespiegelt tauschen
 *   oben und unten: aus einer Delle wird ein Buckel (Pegel → 1 − Pegel).
 *
 * `verteile` legt Ein-, Ausblendung und Stuecke in einen Clip: jedes Teil
 * behaelt seine eingestellte Weite, bis sich Teile beruehren; die sich
 * beruehrenden werden gleichmaessig gestaucht. Die eingestellten Werte bleiben
 * dabei unangetastet (Entscheid Patrik S96) — `verteile` rechnet nur.
 *
 * Reines Modell: kein Widget, kein GL.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include <QJsonObject>

#include <array>
#include <cstdint>
#include <vector>

namespace lumi::composer
{

/// Wie der Pegel von einem Punkt zum naechsten laeuft. Die Formen sind die
/// des Crossfades der Host-Gruppe, dazu „Halten" (Sprung am naechsten Punkt).
enum class CurveShape : int
{
    Linear = 0,
    SCurve = 1,
    EaseIn = 2,
    EaseOut = 3,
    Exponential = 4,
    Hold = 5,
    Bezier = 6,  ///< kubische Bézier-Kurve mit zwei Anfassern (C4, Wunsch Patrik S95)
};

inline constexpr int kCurveShapes = 7;

/// Die zwei Anfasser einer Bézier-Kurve: x1, y1, x2, y2 — je 0…1, x = Anteil
/// der Zeit, y = Anteil des Wegs (wie `cubic-bezier` in CSS). Die Kurve laeuft
/// von (0,0) nach (1,1).
using BezierHandles = std::array<double, 4>;
/// Die Vorgabe: eine weiche S-Kurve.
inline constexpr BezierHandles kDefaultBezier = {0.4, 0.0, 0.6, 1.0};

/// Anteil 0…1 des Wegs nach Anteil `t` 0…1 der Zeit. `Bezier` braucht seine
/// Anfasser — ohne sie (diese Fassung) laeuft die Form linear.
[[nodiscard]] double curveValue(CurveShape form, double t);
/// Der Weg einer Bézier-Kurve mit diesen Anfassern nach Anteil `t` der Zeit.
[[nodiscard]] double bezierValue(const BezierHandles& grips, double t);

struct ShapePoint
{
    double x = 0.0;  ///< Anteil der Weite, 0…1
    double y = 0.0;  ///< Pegel, 0…1
    CurveShape form = CurveShape::Linear;  ///< Form des Abschnitts BIS zum naechsten Punkt
    BezierHandles bezier = kDefaultBezier;  ///< nur bei `form == Bezier`
};

/// Anteil des Wegs im Abschnitt, der bei `punkt` beginnt — mit seinen Anfassern.
[[nodiscard]] double curveValue(const ShapePoint& point, double t);

enum class FormArt : int
{
    Fade = 0,  ///< von (0,0) nach (1,1)
    Piece = 1,  ///< mitten im Clip; beginnt bei x = 0 und endet bei x = 1
};

struct LevelShape
{
    FormArt art = FormArt::Fade;
    /// Nach x sortiert, mindestens zwei Punkte (nach `richte`).
    std::vector<ShapePoint> points;

    /// Pegel an der Stelle `x` (0…1) — so, wie die Form gezeichnet ist.
    [[nodiscard]] double value(double x) const;
    /// Sortieren, klemmen, die Enden setzen: eine Blende beginnt bei (0,0)
    /// und endet bei (1,1); ein Stueck hat je einen Punkt bei x = 0 und x = 1
    /// (fehlt er, kommt einer mit vollem Pegel dazu).
    void sanitize();
};

/// Eine Blende mit einem Abschnitt in dieser Form — das, was C4 Teil 1 kannte.
[[nodiscard]] LevelShape simpleFade(CurveShape form = CurveShape::Linear,
                                       const BezierHandles& bezier = kDefaultBezier);
/// Die Vorgabe fuer ein Stueck: eine weiche Delle von voll auf null und zurueck.
[[nodiscard]] LevelShape dip();
/// Hat die Form nur einen Abschnitt (zwei Punkte)? Dann traegt ihr erster
/// Punkt Kurvenform und Anfasser — das, was die Griffe der Zeitachse zeigen.
[[nodiscard]] bool simple(const LevelShape& form);

/// Pegel einer Blende am Anteil `x` ihrer Dauer. `amEnde` = als Ausblendung:
/// an der y-Achse gespiegelt, sie laeuft von 1 nach 0.
[[nodiscard]] double fadeLevel(const LevelShape& form, double x, bool atEnd);
/// Pegel eines Stuecks am Anteil `x` seiner Weite. `gekippt` = an der x-Achse
/// gespiegelt: oben und unten getauscht.
[[nodiscard]] double segmentLevel(const LevelShape& form, double x, bool flipped);

[[nodiscard]] bool same(const LevelShape& a, const LevelShape& b);

[[nodiscard]] QJsonObject formAlsJson(const LevelShape& form);
/// false = kein Objekt mit Punkten; die Form kommt gerichtet zurueck.
bool shapeFromJson(const QJsonObject& object, LevelShape& form);

// --- Platz im Clip ------------------------------------------------------------

/// Ein Stueck am Clip, wie es eingestellt ist.
struct SegmentPlacement
{
    double placement = 0.5;           ///< Mitte des Stuecks als Anteil der Clip-Laenge, ab Clip-Anfang
    std::int64_t extentMs = 0;    ///< eingestellte Weite
};

/// Wo ein Teil im Clip liegt, in Millisekunden ab Clip-Anfang.
struct Area
{
    std::int64_t fromMs = 0;
    std::int64_t toMs = 0;
    bool compressed = false;  ///< schmaler als eingestellt

    [[nodiscard]] std::int64_t extentMs() const { return toMs - fromMs; }
};

struct Distribution
{
    Area in;
    Area out;
    std::vector<Area> pieces;  ///< in der Reihenfolge der Eingabe
};

/**
 * Die Teile in einen Clip der Laenge `dauerMs` legen. Die Einblendung haengt
 * am Anfang, die Ausblendung am Ende, jedes Stueck mit seiner Mitte am Anteil
 * `lage` (ragt es ueber eine Kante, rueckt es hinein). Ueberdecken sich Teile,
 * teilen sie den Platz, den sie zusammen belegen, im Verhaeltnis ihrer
 * eingestellten Weiten — die Einblendung zuvorderst, die Ausblendung zuhinterst,
 * die Stuecke nach ihrer Lage.
 */
[[nodiscard]] Distribution distribute(std::int64_t durationMs, std::int64_t fadeInMs, std::int64_t fadeOutMs,
                                  const std::vector<SegmentPlacement>& pieces = {});

}  // namespace lumi::composer
