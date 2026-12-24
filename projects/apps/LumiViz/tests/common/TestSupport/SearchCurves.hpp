/**
 ****************************************************************************************
 * @file   Suchkurven.hpp
 * @brief  7.5.9 (SM4 b): die Kurven der Suche — neun Groessen der Hammer-Saite mit je einem Stuetzpunkt an den
 *         gemessenen Tasten, ihre Grenzen und Startpunkte (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik
 *         S155/S157/S161: SQ2 a, ZF6 a, SP2 a, HU2 a (3), SG2 a, SG3 a)
 *
 * @details
 * Gesucht wird an den Stuetzpunkten (`lumi::kern::Kurve::punkte`), nicht an Abweichungen je Taste (SP2 a). Jede Kurve traegt
 * an jeder der 30 Tasten von *Salamander* einen Stuetzpunkt: frei an den Tasten, an denen sie wirkt (`detune`, `u leise`,
 * `u laut` nur im Chor ab zwei Saiten, `delta` nur bei einer Saite), fest mit dem Wert der Vorgabe an den uebrigen —
 * so bleibt die Kurve dort, wie die Vorgabe sie interpoliert (Lesart Claude S162: die Vorgabe an den gemessenen Tasten
 * als feste Stuetzpunkte; zwischen den gemessenen Tasten interpoliert die Kurve wie jede andere). Die Koordinate der
 * Suche ist ln(Wert) bei den Zeiten und `highDecay`, sonst der Wert; die Grenzen wirken durch Abschneiden (`klemme`).
 * Weil die Interpolation am Stuetzpunkt den Stuetzpunkt selbst liefert, wirkt der Stuetzpunkt einer Taste nur auf den
 * Ton dieser Taste (die Grundlage der Jacobi-Matrix je Kurve in 7.5.10). Mit `deltaImChor` ist δ an allen Tasten frei
 * (Probe 7.5.11, S163: im Chor steht δ sonst fest auf 0, und ohne δ wirken γ und h dort nicht — nur fuer die Werkzeuge).
 *
 * 7.5.12 (V2 a): `SuchOptionen` statt des Schalters. A1: die Suche 7.5.12 gibt δ an allen Tasten frei, mit der
 * Untergrenze 0,01 Cent (Lesart S163: numerischer Abstand von der Entartung beider Ebenen, nicht Physik). A4: `detune`
 * steht fest (`detuneFest`) — an den Tasten mit Chor ab zwei Saiten mit dem Start nach SG3 a, den die Stufe vor der
 * Suche je Taste ersetzt (`setzeFest`). A5: Startpunkt 3 ist das Spiegelbild von 2; `besterJeTaste` setzt aus mehreren
 * Laeufen je Taste den besten zusammen. Die Vorgabe `SuchOptionen{}` gibt den Suchraum von 7.5.9 bitgleich.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"

#include "GrandPianoLayer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace modeltest
{

using CurveField = lumi::core_models::Curve lumi::core_models::hammer::HammerString::*;

/// `highDecay` nach Bensa et al. 2003, Gl. 37a/b, mit dem Streuband b1 × 0,5…3, b2 × 0,5…1,5 (SQ2 a); die
/// Wellenzahl π/L mit der Laenge aus der Vorgabe (Annahme: die Laengen des C6 fehlen).
inline std::pair<double, double> bensaBand(int midi, double lengthM)
{
    const double f0 = lumi::measure::keyFrequency(midi);
    const double b1 = std::max(1e-3, 4.4e-3 * f0 - 0.04);
    const double b2 = 1.0e-6 * f0 + 1e-5;
    const double xi2 = std::pow(std::numbers::pi / lengthM, 2.0);
    const auto hd = [&](double c1, double c2) { return (c1 * b1 + c2 * b2 * xi2) / (c1 * b1 + 100.0 * c2 * b2 * xi2); };
    return {hd(0.5, 1.5), hd(3.0, 0.5)};
}

/// Eine Kurve der Suche: je freie Taste Grenzen und Start (als Wert), an den uebrigen gemessenen Tasten fest.
struct SearchCurve
{
    std::string name;
    CurveField field = nullptr;
    bool log = true;
    std::vector<int> keys;
    std::vector<double> bottom;
    std::vector<double> top;
    std::vector<double> start;
    std::vector<int> fixedKeys;
    std::vector<double> fixedValues;
    std::string origin;

    [[nodiscard]] lumi::core_models::Scale scale() const
    {
        return log ? lumi::core_models::Scale::Logarithmic : lumi::core_models::Scale::Linear;
    }
    [[nodiscard]] double coordinate(double value) const { return log ? std::log(value) : value; }
    [[nodiscard]] double value(double coordinate) const { return log ? std::exp(coordinate) : coordinate; }
    /// Die Breite des Bereichs einer freien Taste in der Koordinate (log: ln(oben/unten)).
    [[nodiscard]] double range(std::size_t i) const { return coordinate(top[i]) - coordinate(bottom[i]); }
};

/// Alle Kurven der Suche; die Parameter liegen Kurve fuer Kurve hintereinander, je Kurve in der Reihenfolge ihrer Tasten.
struct SearchSpace
{
    lumi::core_models::hammer::HammerString basis;
    std::vector<SearchCurve> curves;

    [[nodiscard]] std::size_t number() const
    {
        std::size_t n = 0;
        for (const SearchCurve& k : curves) n += k.keys.size();
        return n;
    }
    /// Der erste Parameter der Kurve `k`.
    [[nodiscard]] std::size_t ab(std::size_t k) const
    {
        std::size_t n = 0;
        for (std::size_t i = 0; i < k; ++i) n += curves[i].keys.size();
        return n;
    }
};

/// Die Schwebung von *Salamander* an einer Taste in Cent (SG3 a): der Median ueber die Teiltoene k mit Schwebung von
/// 1200·log₂(1 + f_Hz / (k·f_Taste)); ohne Schwebung `std::nullopt`. Median wie in der ganzen Messung
/// (`detail::median`: bei gerader Zahl der obere der beiden mittleren Werte).
inline std::optional<double> beatingCentAt(const lumi::measure::ToneStructure& structure, int midi)
{
    std::vector<double> cent;
    for (std::size_t i = 0; i < structure.size(); ++i)
        if (structure[i].da && structure[i].isBeating && structure[i].beatingHz > 0.0)
        {
            const double k = static_cast<double>(i + 1);
            cent.push_back(1200.0 * std::log2(1.0 + structure[i].beatingHz / (k * lumi::measure::keyFrequency(midi))));
        }
    if (cent.empty()) return std::nullopt;
    return lumi::measure::detail::median(std::move(cent));
}

/// Wie der Suchraum gebaut wird; die Vorgabe ist der von 7.5.9 (die Suche 7.5.12 nimmt `suchOptionen7512()`).
struct SearchOptions
{
    bool deltaInCourse = false;     ///< δ auch an Tasten mit zwei und drei Saiten frei (Probe 7.5.11, A1)
    double deltaLowerCent = 0.0;  ///< die Untergrenze von δ an jeder freien Taste (A1: 0,01)
    bool detuneFixed = false;      ///< `detune` nicht frei, sondern fest (A4)
    bool deltaFixed = false;       ///< δ fest wie `detune` (A4-Weg 2, S165: beide gemeinsam gesetzt)
    bool deltaStartLower = false; ///< δ startet an der Untergrenze statt an der Schwebung (A4-Weg 3, S165)
};

inline SearchOptions searchOptions7512()
{
    return {true, 0.01, true};
}

/// Der Bereich von `detune` an einer Taste (Tabelle 7.5.9: bis 6 Cent, ab 90 bis 7,5).
inline double detuneUpperCent(int key)
{
    return key < 90 ? 6.0 : 7.5;
}

/// Die neun Kurven der Suche an den `tasten` (die gemessenen von *Salamander*) um die Saite `basis` (die Vorgabe),
/// Grenzen und Start nach der Tabelle des Bauauftrags 7.5.9 §3.3 (SQ2 a, HU2 a (3), SG2 a, SG3 a), mit den Optionen
/// `optionen` (s. Dateikopf). Mit `detuneFest` steht `detune` an allen Tasten fest: im Chor ab zwei Saiten mit dem Start
/// nach SG3 a (in die Grenzen), sonst mit der Vorgabe.
inline SearchSpace searchSpace(const lumi::core_models::hammer::HammerString& basis, const std::vector<int>& keys, const lumi::measure::Structures& structures,
                         const SearchOptions& options = {})
{
    using lumi::core_models::hammer::HammerString;
    using lumi::core_models::Scale;
    SearchSpace space;
    space.basis = basis;
    const auto log = [&basis](CurveField f, int t) { return lumi::core_models::valueAtNote(basis.*f, t, lumi::core_models::Scale::Logarithmic); };
    const auto lin = [&basis](CurveField f, int t) { return lumi::core_models::valueAtNote(basis.*f, t, lumi::core_models::Scale::Linear); };
    const auto beating = [&structures](int t) -> std::optional<double> {
        const auto it = structures.find(t);
        return it != structures.end() ? beatingCentAt(it->second, t) : std::nullopt;
    };
    // eine Kurve: `frei(t)` sagt, ob die Taste frei ist; `grenzen(t)` gibt unten, oben, Start
    const auto curve = [&](std::string name, CurveField field, bool isLog, std::string origin, auto free, auto limits) {
        SearchCurve k;
        k.name = std::move(name);
        k.field = field;
        k.log = isLog;
        k.origin = std::move(origin);
        for (const int t : keys)
        {
            if (free(t))
            {
                const auto [u, o, s] = limits(t);
                k.keys.push_back(t);
                k.bottom.push_back(u);
                k.top.push_back(o);
                k.start.push_back(std::clamp(s, u, o));
            }
            else
            {
                k.fixedKeys.push_back(t);
                k.fixedValues.push_back(lumi::core_models::valueAtNote(basis.*field, t, k.scale()));
            }
        }
        space.curves.push_back(std::move(k));
    };
    using Limits = std::tuple<double, double, double>;
    const auto all = [](int) { return true; };
    const auto course2 = [&basis](int t) { return lumi::core_models::hammer::courseAt(basis, t) >= 2; };
    const auto deltaOpen = [&basis, &options](int t) { return options.deltaInCourse || lumi::core_models::hammer::courseAt(basis, t) == 1; };
    const auto deltaFree = [&](int t) { return !options.deltaFixed && deltaOpen(t); };
    const auto detuneFree = [&](int t) { return !options.detuneFixed && course2(t); };

    curve("decay", &HammerString::decayS, true, "ohne Quelle, Faktor 3", all, [&](int t) {
        const double s = log(&HammerString::decayS, t);
        return Limits{s / 3.0, 3.0 * s, s};
    });
    curve("lateDecay", &HammerString::decayLateS, true, "ohne Quelle, Faktor 3; nie kuerzer als decay", all, [&](int t) {
        const double s = log(&HammerString::decayLateS, t);
        return Limits{s / 3.0, 3.0 * s, s};
    });
    curve("highDecay", &HammerString::decayHigh, true, "Bensa 2003", all, [&](int t) {
        const auto [u, o] = bensaBand(t, log(&HammerString::stringLengthM, t));
        return Limits{u, o, log(&HammerString::decayHigh, t)};
    });
    const auto detuneLimits = [&](int t) {
        const std::optional<double> c = beating(t);
        return Limits{0.0, detuneUpperCent(t), c ? *c : lin(&HammerString::detuneCent, t)};
    };
    curve("detune", &HammerString::detuneCent, false, "Kirk, Cuenca, Plath; Start an der Schwebung (SG3 a)", detuneFree, detuneLimits);
    if (options.detuneFixed)
    {
        // A4: fest am Start nach SG3 a, wo der Chor zwei oder drei Saiten hat
        SearchCurve& d = space.curves.back();
        d.origin = "fest (A4): Start nach SG3 a, je Taste an die Schwebung gesetzt";
        for (std::size_t i = 0; i < d.fixedKeys.size(); ++i)
            if (course2(d.fixedKeys[i]))
            {
                const auto [u, o, s] = detuneLimits(d.fixedKeys[i]);
                d.fixedValues[i] = std::clamp(s, u, o);
            }
    }
    for (const auto& [name, field] : {std::pair{"u leise", &HammerString::impulseSoft}, std::pair{"u laut", &HammerString::impulseLoud}})
        curve(name, field, false, "ohne Quelle, 0-1", course2, [&, field = field](int t) {
            const double v = lin(field, t);
            return Limits{0.0, 1.0, v > 0.0 ? v : 0.25};
        });
    curve("gamma", &HammerString::polarizationAngleDegrees, false, "ohne Quelle, 0-45 Grad (SG2 a), Start 30 (HU2 a (3))", all,
          [](int) { return Limits{0.0, 45.0, 30.0}; });
    const auto deltaLimits = [&](int t) {
        const double v = lin(&HammerString::polarizationCent, t);
        const std::optional<double> c = beating(t);
        return Limits{options.deltaLowerCent, 8.0, options.deltaStartLower ? options.deltaLowerCent : (v > 0.0 ? v : (c ? *c : 0.0))};
    };
    curve("delta", &HammerString::polarizationCent, false, "Tan 2017, Mori 2004; 0-8 Cent", deltaFree, deltaLimits);
    if (options.deltaFixed)
    {
        // A4-Weg 2: fest am Start, wo δ sonst frei waere; die Stufe setzt es je Taste mit detune
        SearchCurve& d = space.curves.back();
        d.origin = "fest (A4 gemeinsam mit detune)";
        for (std::size_t i = 0; i < d.fixedKeys.size(); ++i)
            if (deltaOpen(d.fixedKeys[i]))
            {
                const auto [u, o, s] = deltaLimits(d.fixedKeys[i]);
                d.fixedValues[i] = std::clamp(s, u, o);
            }
    }
    curve("h", &HammerString::horizontalRatio, false, "0-1 (P7 a)", all,
          [&](int t) { return Limits{0.0, 1.0, lin(&HammerString::horizontalRatio, t)}; });
    return space;
}

/// Die Parameter in ihre Grenzen.
inline std::vector<double> clamp(const SearchSpace& space, std::vector<double> x)
{
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            x[j] = std::clamp(x[j], k.coordinate(k.bottom[i]), k.coordinate(k.top[i]));
    return x;
}

/// Startpunkt 1 (die Starts der Tabelle), 2 (ZF6 a, SP2 a: log-Groessen × 1,6, lineare + 0,25 des Bereichs) oder 3
/// (A5, Lesart S164: das Spiegelbild von 2 — log ÷ 1,6, lineare − 0,25 des Bereichs), dann in die Grenzen; als
/// Koordinaten.
inline std::vector<double> startPoint(const SearchSpace& space, int number)
{
    std::vector<double> x;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i)
        {
            double c = k.coordinate(k.start[i]);
            if (number == 2) c += k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]);
            else if (number == 3) c -= k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]);
            x.push_back(c);
        }
    return clamp(space, std::move(x));
}

/// Der feste Wert der Kurve `name` an `taste` (A4: `detune` je Taste nach der Stufe); falsch, wo die Taste dort nicht
/// fest ist.
inline bool setFixed(SearchSpace& space, const std::string& name, int key, double value)
{
    for (SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.fixedKeys.size(); ++i)
                if (k.fixedKeys[i] == key)
                {
                    k.fixedValues[i] = value;
                    return true;
                }
    return false;
}

/// Der Start der Kurve `name` an einer freien `taste` (A4-Weg 1: detune startet am Ergebnis von A4), in die Grenzen;
/// falsch, wo die Taste dort nicht frei ist.
inline bool setStart(SearchSpace& space, const std::string& name, int key, double value)
{
    for (SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.keys.size(); ++i)
                if (k.keys[i] == key)
                {
                    k.start[i] = std::clamp(value, k.bottom[i], k.top[i]);
                    return true;
                }
    return false;
}

/// Der feste Wert der Kurve `name` an `taste`, wenn sie dort fest ist.
inline std::optional<double> fixedValue(const SearchSpace& space, const std::string& name, int key)
{
    for (const SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.fixedKeys.size(); ++i)
                if (k.fixedKeys[i] == key) return k.fixedValues[i];
    return std::nullopt;
}

/// Die Parameter einer Taste (Indizes in x) — ein Block der Suche 7.5.12.
inline std::vector<std::size_t> parametersOfKey(const SearchSpace& space, int key)
{
    std::vector<std::size_t> p;
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            if (k.keys[i] == key) p.push_back(j);
    return p;
}

/// Ein Lauf der Suche (A5): sein Raum (mit den festen Werten nach A4), sein Punkt und je Taste Σ r².
struct SearchRun
{
    SearchSpace space;
    std::vector<double> x;
    std::vector<double> sumPerKey;  ///< in der Reihenfolge von `tasten`
};

/// Der beste Lauf je Taste zusammengesetzt (A5): je Taste der mit der kleinsten Summe (bei Gleichstand der fruehere),
/// seine Stuetzpunkte und seine festen Werte an dieser Taste. Die Laeufe teilen dieselben Kurven und Tasten.
struct BestPerKey
{
    SearchSpace space;
    std::vector<double> x;
    std::vector<std::size_t> origin;  ///< je Taste der Index des Laufs
};

inline BestPerKey bestPerKey(const std::vector<SearchRun>& runs, const std::vector<int>& keys)
{
    BestPerKey b;
    b.space = runs.front().space;
    b.x = runs.front().x;
    for (std::size_t t = 0; t < keys.size(); ++t)
    {
        std::size_t best = 0;
        for (std::size_t l = 1; l < runs.size(); ++l)
            if (runs[l].sumPerKey[t] < runs[best].sumPerKey[t]) best = l;
        b.origin.push_back(best);
        for (const std::size_t j : parametersOfKey(b.space, keys[t])) b.x[j] = runs[best].x[j];
        for (std::size_t k = 0; k < b.space.curves.size(); ++k)
        {
            SearchCurve& target = b.space.curves[k];
            const SearchCurve& from = runs[best].space.curves[k];
            for (std::size_t i = 0; i < target.fixedKeys.size(); ++i)
                if (target.fixedKeys[i] == keys[t]) target.fixedValues[i] = from.fixedValues[i];
        }
    }
    return b;
}

/// Die Saite mit den Parametern `x` (Koordinaten; in die Grenzen geklemmt): je Kurve Stuetzpunkte an allen gemessenen
/// Tasten, ohne Abweichungen; die spaete Stufe nie kuerzer als die fruehe (die Saite liest kuerzer als *Decay*).
inline lumi::core_models::hammer::HammerString stringFrom(const SearchSpace& space, const std::vector<double>& x)
{
    lumi::core_models::hammer::HammerString stringIndex = space.basis;
    const std::vector<double> xs = clamp(space, x);
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
    {
        std::vector<lumi::core_models::NoteValue> points;
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j) points.push_back({k.keys[i], k.value(xs[j])});
        for (std::size_t i = 0; i < k.fixedKeys.size(); ++i) points.push_back({k.fixedKeys[i], k.fixedValues[i]});
        std::sort(points.begin(), points.end(), [](const lumi::core_models::NoteValue& a, const lumi::core_models::NoteValue& b) { return a.note < b.note; });
        lumi::core_models::Curve& target = stringIndex.*k.field;
        target.points = std::move(points);
        target.deviations.clear();
    }
    for (lumi::core_models::NoteValue& p : stringIndex.decayLateS.points)
        p.value = std::max(p.value, lumi::core_models::valueAtNote(stringIndex.decayS, p.note, lumi::core_models::Scale::Logarithmic));
    return stringIndex;
}

}  // namespace modelltest
