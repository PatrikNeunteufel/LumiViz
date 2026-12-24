/**
 * @file Kurve.cpp
 * @brief InstrumentCore: Kurven ueber den Tonumfang (Interpolation wie `Tastenkurve`, HK1 a; aus IC
 *        `rechnung/gemeinsam/Kurve.cpp` `bb7e6d6`, nur der Namensraum geaendert)
 */
#include "InstrumentCore/Curve.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>

namespace lumi::core_models
{

namespace
{

/// Monoton kubisch zwischen den Punkten: die Steigungen nach Fritsch und Butland, wie PCHIP — innen das gewichtete
/// harmonische Mittel der Nachbarsehnen (0 bei einem Wechsel der Richtung), am Rand die Formel aus drei Punkten, auf
/// die Richtung der ersten Sehne begrenzt. Mit zwei Punkten: die Gerade. (Wortgleich zum Vorbild.)
std::vector<double> slopes(const std::vector<double>& x, const std::vector<double>& y)
{
    const std::size_t n = x.size();
    std::vector<double> m(n, 0.0);
    if (n < 2) return m;
    std::vector<double> h(n - 1);
    std::vector<double> d(n - 1);
    for (std::size_t k = 0; k + 1 < n; ++k)
    {
        h[k] = x[k + 1] - x[k];
        d[k] = (y[k + 1] - y[k]) / h[k];
    }
    if (n == 2)
    {
        m[0] = m[1] = d[0];
        return m;
    }
    for (std::size_t k = 1; k + 1 < n; ++k)
    {
        if (d[k - 1] * d[k] <= 0.0) continue;
        const double w1 = 2.0 * h[k] + h[k - 1];
        const double w2 = h[k] + 2.0 * h[k - 1];
        m[k] = (w1 + w2) / (w1 / d[k - 1] + w2 / d[k]);
    }
    const auto endSlope = [](double h0, double h1, double d0, double d1) {
        double s = ((2.0 * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
        if (s * d0 <= 0.0)
            s = 0.0;
        else if (d0 * d1 < 0.0 && std::abs(s) > 3.0 * std::abs(d0))
            s = 3.0 * d0;
        return s;
    };
    m[0] = endSlope(h[0], h[1], d[0], d[1]);
    m[n - 1] = endSlope(h[n - 2], h[n - 3], d[n - 2], d[n - 3]);
    return m;
}

double toScale(double value, Scale scale)
{
    return scale == Scale::Logarithmic ? std::log(std::max(value, 1e-300)) : value;
}

double fromScale(double value, Scale scale)
{
    return scale == Scale::Logarithmic ? std::exp(value) : value;
}

void sanitizePairs(std::vector<NoteValue>& pairs, double from, double to, int noteMin, int noteMax)
{
    std::vector<NoteValue> good;
    for (NoteValue p : pairs)
    {
        if (!std::isfinite(p.value)) continue;
        p.note = std::clamp(p.note, noteMin, noteMax);
        p.value = std::clamp(p.value, from, to);
        good.push_back(p);
    }
    // je Note der erste Eintrag
    std::stable_sort(good.begin(), good.end(), [](const NoteValue& a, const NoteValue& b) { return a.note < b.note; });
    good.erase(std::unique(good.begin(), good.end(), [](const NoteValue& a, const NoteValue& b) { return a.note == b.note; }),
              good.end());
    pairs = std::move(good);
}

}  // namespace

double valueAtNote(const Curve& curve, int note, Scale scale)
{
    for (const NoteValue& a : curve.deviations)
        if (a.note == note) return a.value;
    const auto& p = curve.points;
    if (p.empty()) return 0.0;
    if (note <= p.front().note) return p.front().value;
    if (note >= p.back().note) return p.back().value;
    std::vector<double> x;
    std::vector<double> y;
    x.reserve(p.size());
    y.reserve(p.size());
    for (const NoteValue& w : p)
    {
        x.push_back(w.note);
        y.push_back(toScale(w.value, scale));
    }
    const std::vector<double> m = slopes(x, y);
    const auto top = std::upper_bound(x.begin(), x.end(), static_cast<double>(note));
    const auto k = static_cast<std::size_t>(std::distance(x.begin(), top)) - 1;
    const double h = x[k + 1] - x[k];
    const double t = (note - x[k]) / h;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double value = (2 * t3 - 3 * t2 + 1) * y[k] + (t3 - 2 * t2 + t) * h * m[k] + (-2 * t3 + 3 * t2) * y[k + 1] +
                        (t3 - t2) * h * m[k + 1];
    return fromScale(value, scale);
}

void sanitizeCurve(Curve& curve, double from, double to, const Curve& fallback, int noteMin, int noteMax)
{
    sanitizePairs(curve.points, from, to, noteMin, noteMax);
    sanitizePairs(curve.deviations, from, to, noteMin, noteMax);
    if (curve.points.empty())
    {
        curve.points = fallback.points;
        curve.evidenceLevel = fallback.evidenceLevel;
        curve.origin = fallback.origin;
        curve.sources = fallback.sources;  // 34g: die Quellen gehen mit der Herkunft (WZ1 a)
        // 34g (KS1 a): der Ersatz in denselben Umfang — eine Tafel fuer viele Instrumente hat Vorgaben ueber den
        // Umfang eines Instruments hinaus (Abweichung von IC, dort deckte der Umfang einer Klasse ihre Vorgaben)
        sanitizePairs(curve.points, from, to, noteMin, noteMax);
    }
}

Curve curveFromPoints(std::initializer_list<NoteValue> points, EvidenceLevel evidenceLevel, std::string origin)
{
    Curve curve;
    curve.points.assign(points.begin(), points.end());
    curve.evidenceLevel = evidenceLevel;
    curve.origin = std::move(origin);
    return curve;
}

Curve constantCurve(double value, EvidenceLevel evidenceLevel, std::string origin, int noteMin, int noteMax)
{
    return curveFromPoints({{noteMin, value}, {noteMax, value}}, evidenceLevel, std::move(origin));
}

std::string curveAsText(const Curve& curve)
{
    std::ostringstream text;
    text.precision(6);
    for (std::size_t i = 0; i < curve.points.size(); ++i)
        text << (i ? " " : "") << curve.points[i].note << ':' << curve.points[i].value;
    return text.str();
}

}  // namespace lumi::kern
