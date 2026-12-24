/**
 ****************************************************************************************
 * @file   Schwebungsstufe.hpp
 * @brief  7.5.12 (V2 a, A4): `detune` je Taste vor der Suche an die Schwebungsfrequenz von *Salamander* gesetzt, dann
 *         fest (docs/audio/Spielweisen_Konzept.md §4.1, „Teilplan nach V2 a“; Bauauftrag 7.5.12 §5)
 *
 * @details
 * Probe 7.5.11 (S163): das Ziel ueber `detune` ist wellig (2–4 Minima, Kanten) — Levenberg–Marquardt findet dort nicht
 * das globale Minimum. Deshalb wird `detune` vorher je Taste eindimensional gesetzt. Messgroesse ist die
 * Schwebungsfrequenz des Modells je Teilton k = 1…3, gemessen mit derselben Kette wie das Ziel (`strukturAus` je Ebene
 * der Suche am Kanalmittel, `verdichteStruktur` ueber die Ebenen). Ziel (Lesart S164): g = Σ_k (ln f_Modell,k /
 * f_Salamander,k)² ueber die Teiltoene mit Schwebung im Ziel; ein Teilton, der im Ziel schwebt, im Modell nicht, zaehlt
 * (ln 3)². Verfahren: 15 Rasterpunkte ueber den Bereich, dann Goldener Schnitt im Intervall der Nachbarn des besten
 * Rasterpunkts, bis die halbe Breite unter 0,01 Cent liegt oder nach hoechstens 8 Schritten; zum Schluss die Mitte des
 * letzten Intervalls — der beste ausgewertete Punkt gilt (`minimiere1D`, reines C++). Alle Tasten gehen je Schritt in
 * einen Aufruf: eine „Spalte“ ist eine Saite, die an jeder Taste ihren eigenen Wert traegt (eine Taste haengt nur an
 * ihrem Stuetzpunkt, Lesart S161). Gesetzt werden die Tasten mit Chor ab zwei Saiten und Schwebung im Ziel; die
 * uebrigen behalten den Start nach SG3 a.
 ****************************************************************************************
 */

#pragma once

#include "ModelTone.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Search.hpp"
#include "SearchCurves.hpp"

#include "GrandPianoLayer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace modeltest
{

// ---- der eindimensionale Loeser (ohne Ton) ------------------------------------------------------------------------

/// Viele Aufgaben zugleich: `spalten[s][i]` ist der Wert fuer Aufgabe i in der Spalte s; zurueck g in derselben Form.
using Target1DColumns = std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>& columns)>;

struct Minimum1D
{
    double x = 0.0;
    double g = 0.0;
    int evaluations = 0;
};

/// Je Aufgabe i das Minimum von g ueber [unten[i], oben[i]] (s. Dateikopf). `aufrufe` (wenn gegeben) zaehlt die
/// Aufrufe von `ziel`.
inline std::vector<Minimum1D> minimize1D(const std::vector<double>& bottom, const std::vector<double>& top, const Target1DColumns& target,
                                          int gridPoints = 15, double precision = 0.01, int maxSteps = 8, int* callCount = nullptr)
{
    const std::size_t n = bottom.size();
    std::vector<Minimum1D> m(n);
    if (n == 0) return m;
    const auto callTarget = [&](const std::vector<std::vector<double>>& columns) {
        if (callCount != nullptr) ++*callCount;
        for (Minimum1D& e : m) e.evaluations += static_cast<int>(columns.size());
        return target(columns);
    };
    const auto remember = [&m](std::size_t i, double x, double g) {
        if (g < m[i].g)
        {
            m[i].x = x;
            m[i].g = g;
        }
    };

    // das Raster
    std::vector<std::vector<double>> grid(static_cast<std::size_t>(gridPoints), std::vector<double>(n));
    for (int s = 0; s < gridPoints; ++s)
        for (std::size_t i = 0; i < n; ++i)
            grid[static_cast<std::size_t>(s)][i] = bottom[i] + (top[i] - bottom[i]) * static_cast<double>(s) / (gridPoints - 1);
    const std::vector<std::vector<double>> gr = callTarget(grid);
    std::vector<double> a(n), b(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        std::size_t best = 0;
        for (std::size_t s = 1; s < grid.size(); ++s)
            if (gr[s][i] < gr[best][i]) best = s;
        m[i].x = grid[best][i];
        m[i].g = gr[best][i];
        a[i] = grid[best > 0 ? best - 1 : 0][i];
        b[i] = grid[std::min(best + 1, grid.size() - 1)][i];
    }

    // der Goldene Schnitt in [a, b]
    const double phi = (std::sqrt(5.0) - 1.0) / 2.0;
    std::vector<double> c(n), d(n), gc(n), gd(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        c[i] = b[i] - phi * (b[i] - a[i]);
        d[i] = a[i] + phi * (b[i] - a[i]);
    }
    {
        const std::vector<std::vector<double>> g = callTarget({c, d});
        for (std::size_t i = 0; i < n; ++i)
        {
            gc[i] = g[0][i];
            gd[i] = g[1][i];
            remember(i, c[i], gc[i]);
            remember(i, d[i], gd[i]);
        }
    }
    for (int step = 0; step < maxSteps; ++step)
    {
        bool advance = false;
        for (std::size_t i = 0; i < n; ++i) advance = advance || (b[i] - a[i]) / 2.0 >= precision;
        if (!advance) break;
        std::vector<double> fresh(n);
        std::vector<bool> left(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            left[i] = gc[i] < gd[i];
            if (left[i])
            {
                b[i] = d[i];
                d[i] = c[i];
                gd[i] = gc[i];
                c[i] = b[i] - phi * (b[i] - a[i]);
                fresh[i] = c[i];
            }
            else
            {
                a[i] = c[i];
                c[i] = d[i];
                gc[i] = gd[i];
                d[i] = a[i] + phi * (b[i] - a[i]);
                fresh[i] = d[i];
            }
        }
        const std::vector<double> g = callTarget({fresh}).front();
        for (std::size_t i = 0; i < n; ++i)
        {
            (left[i] ? gc[i] : gd[i]) = g[i];
            remember(i, fresh[i], g[i]);
        }
    }

    // die Mitte des letzten Intervalls
    std::vector<double> center(n);
    for (std::size_t i = 0; i < n; ++i) center[i] = (a[i] + b[i]) / 2.0;
    const std::vector<double> g = callTarget({center}).front();
    for (std::size_t i = 0; i < n; ++i) remember(i, center[i], g[i]);
    return m;
}

// ---- die Schwebung des Modells -------------------------------------------------------------------------------

/// Je Saite und Taste die Struktur des Modells (Teiltoene 1–3), gemessen wie das Ziel: `strukturAus` je Ebene der
/// Suche am Kanalmittel, `verdichteStruktur` ueber die Ebenen. Alle Toene auf einem Pool, die laengsten zuerst.
inline std::vector<std::vector<lumi::measure::ToneStructure>> structuresOfModel(const std::vector<lumi::core_models::hammer::HammerString>& strings,
                                                                                 const std::vector<int>& keys,
                                                                                 const lumi::measure::Structures& structures)
{
    std::vector<lumi::loop::Instrument> instruments;
    for (const lumi::core_models::hammer::HammerString& s : strings) instruments.push_back(grandPianoWith(s));
    std::vector<int> duration;
    for (const int m : keys)
    {
        const auto it = structures.find(m);
        duration.push_back(durationMsFrom(it != structures.end() ? it->second : lumi::measure::ToneStructure{}));
    }
    const std::size_t je = kSearchLayers.size();
    const std::size_t number = strings.size() * keys.size() * je;
    std::vector<std::size_t> series(number);
    std::iota(series.begin(), series.end(), std::size_t{0});
    std::stable_sort(series.begin(), series.end(), [&](std::size_t a, std::size_t b) { return duration[(a / je) % keys.size()] > duration[(b / je) % keys.size()]; });
    std::vector<lumi::measure::ToneEnvelopes> envelopes(number);
    parallelJe(number, [&](std::size_t i) {
        const std::size_t job = series[i];
        const std::size_t key = (job / je) % keys.size();
        const std::size_t stringIndex = job / (je * keys.size());
        envelopes[job] = measureLayer(instruments[stringIndex], keys[key], kSearchLayers[job % je], duration[key]).envelopes;
    }, poolThreads());
    std::vector<std::vector<lumi::measure::ToneStructure>> all(strings.size(), std::vector<lumi::measure::ToneStructure>(keys.size()));
    for (std::size_t s = 0; s < strings.size(); ++s)
        for (std::size_t t = 0; t < keys.size(); ++t)
            for (int k = 1; k <= lumi::measure::kCurvePartials; ++k)
            {
                std::vector<lumi::measure::PartialStructure> perLayer;
                for (std::size_t e = 0; e < je; ++e)
                    if (const lumi::measure::Partial* tt = lumi::measure::partialK(envelopes[(s * keys.size() + t) * je + e].mean, k); tt != nullptr)
                        perLayer.push_back(lumi::measure::structureFrom(*tt, lumi::measure::keyFrequency(keys[t])));
                all[s][t][static_cast<std::size_t>(k - 1)] = lumi::measure::condenseStructure(perLayer);
            }
    return all;
}

/// Hat das Ziel an der Taste Schwebung (mindestens ein Teilton 1–3)?
inline bool beatsInTarget(const lumi::measure::ToneStructure& target)
{
    for (const lumi::measure::PartialStructure& s : target)
        if (s.da && s.isBeating && s.beatingHz > 0.0) return true;
    return false;
}

/// Der Fehlbetrag eines Teiltons, der im Ziel schwebt und im Modell nicht (Lesart S164, wie r = 10 in 7.5.9).
inline const double kBeatingMissing = std::log(3.0) * std::log(3.0);

/// g = Σ_k (ln f_Modell,k / f_Ziel,k)² ueber die Teiltoene mit Schwebung im Ziel (s. Dateikopf).
inline double beatingDistance(const lumi::measure::ToneStructure& model, const lumi::measure::ToneStructure& target)
{
    double g = 0.0;
    for (std::size_t k = 0; k < target.size(); ++k)
    {
        if (!(target[k].da && target[k].isBeating && target[k].beatingHz > 0.0)) continue;
        if (model[k].da && model[k].isBeating && model[k].beatingHz > 0.0)
        {
            const double l = std::log(model[k].beatingHz / target[k].beatingHz);
            g += l * l;
        }
        else
            g += kBeatingMissing;
    }
    return g;
}

// ---- die Stufe ------------------------------------------------------------------------------------------------

/// Je Taste, was die Stufe getan hat; die Frequenzen je Teilton 1–3 (0 = keine Schwebung).
struct DetuneKey
{
    int key = 0;
    bool isSet = false;   ///< Chor ab zwei Saiten und Schwebung im Ziel
    std::string reason;      ///< warum nicht gesetzt
    double previous = 0.0;    ///< Cent, am Start nach SG3 a
    double after = 0.0;   ///< Cent
    double gBefore = 0.0;
    double gAfter = 0.0;
    std::array<double, lumi::measure::kCurvePartials> targetHz{};
    std::array<double, lumi::measure::kCurvePartials> modelBeforeHz{};
    std::array<double, lumi::measure::kCurvePartials> modelAfterHz{};
    bool withDelta = false;  ///< A4-Weg 2 (S165): δ gemeinsam mit detune gesetzt
    double deltaBefore = 0.0;
    double deltaAfter = 0.0;
};

struct DetuneStep
{
    SearchSpace space;  ///< mit `detune` je Taste gesetzt
    std::vector<DetuneKey> keys;
    int callCount = 0;
    int evaluations = 0;  ///< Saiten × gesetzte Tasten
    double seconds = 0.0;
};

inline std::array<double, lumi::measure::kCurvePartials> beatingHz(const lumi::measure::ToneStructure& s)
{
    std::array<double, lumi::measure::kCurvePartials> hz{};
    for (std::size_t k = 0; k < s.size(); ++k) hz[k] = s[k].da && s[k].isBeating ? s[k].beatingHz : 0.0;
    return hz;
}

/// Die Saite zu `x` im Raum `raum` mit `detune` an den Tasten `tasten` auf `werte` gesetzt.
inline lumi::core_models::hammer::HammerString stringWithDetune(SearchSpace space, const std::vector<double>& x, const std::vector<int>& keys, const std::vector<double>& values)
{
    for (std::size_t i = 0; i < keys.size(); ++i) setFixed(space, "detune", keys[i], values[i]);
    return stringFrom(space, x);
}

/// A4: `detune` je Taste der Aufgabe gesetzt, die uebrigen Parameter am Punkt `x` (Startpunkt der Suche). Der Raum der
/// Aufgabe muss `detune` fest tragen (`SuchOptionen::detuneFest`).
inline DetuneStep stepDetune(const SearchTask& a, const std::vector<double>& x)
{
    const auto startTime = std::chrono::steady_clock::now();
    DetuneStep st;
    st.space = a.space;
    std::vector<int> isSet;
    std::vector<double> bottom, top, start;
    std::vector<lumi::measure::ToneStructure> target;
    for (const int t : a.keys)
    {
        DetuneKey d;
        d.key = t;
        d.previous = fixedValue(a.space, "detune", t).value_or(0.0);
        d.after = d.previous;
        const auto z = a.structures.find(t);
        if (z != a.structures.end()) d.targetHz = beatingHz(z->second);
        if (lumi::core_models::hammer::courseAt(a.space.basis, t) < 2) d.reason = "eine Saite";
        else if (z == a.structures.end() || !beatsInTarget(z->second)) d.reason = "keine Schwebung im Ziel";
        else if (!fixedValue(a.space, "detune", t)) d.reason = "detune nicht fest";
        else
        {
            d.isSet = true;
            isSet.push_back(t);
            bottom.push_back(0.0);
            top.push_back(detuneUpperCent(t));
            start.push_back(d.previous);
            target.push_back(z->second);
        }
        st.keys.push_back(d);
    }
    if (!isSet.empty())
    {
        // je Spalte eine Saite; die erste Spalte des Rasteraufrufs ist zugleich der Start (g vorher)
        std::vector<lumi::measure::ToneStructure> amStart;
        bool startOpen = true;
        const Target1DColumns g = [&](const std::vector<std::vector<double>>& columns) {
            std::vector<lumi::core_models::hammer::HammerString> strings;
            if (startOpen) strings.push_back(stringWithDetune(a.space, x, isSet, start));
            for (const std::vector<double>& s : columns) strings.push_back(stringWithDetune(a.space, x, isSet, s));
            const auto m = structuresOfModel(strings, isSet, a.structures);
            st.evaluations += static_cast<int>(strings.size() * isSet.size());
            std::size_t ab = 0;
            if (startOpen)
            {
                amStart = m.front();
                startOpen = false;
                ab = 1;
            }
            std::vector<std::vector<double>> values;
            for (std::size_t s = ab; s < m.size(); ++s)
            {
                values.emplace_back();
                for (std::size_t i = 0; i < isSet.size(); ++i) values.back().push_back(beatingDistance(m[s][i], target[i]));
            }
            return values;
        };
        const std::vector<Minimum1D> min = minimize1D(bottom, top, g, 15, 0.01, 8, &st.callCount);
        std::size_t i = 0;
        for (DetuneKey& d : st.keys)
        {
            if (!d.isSet) continue;
            d.gBefore = beatingDistance(amStart[i], target[i]);
            d.modelBeforeHz = beatingHz(amStart[i]);
            // der Start bleibt, wenn er nicht schlechter ist als das Gefundene
            if (min[i].g < d.gBefore) d.after = min[i].x;
            d.gAfter = std::min(min[i].g, d.gBefore);
            setFixed(st.space, "detune", d.key, d.after);
            ++i;
        }
        // die Frequenzen des Modells am Ergebnis (fuer den Bericht)
        const auto m = structuresOfModel({stringFrom(st.space, x)}, isSet, a.structures);
        st.evaluations += static_cast<int>(isSet.size());
        ++st.callCount;
        i = 0;
        for (DetuneKey& d : st.keys)
            if (d.isSet) d.modelAfterHz = beatingHz(m.front()[i++]);
    }
    st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
    return st;
}

/// Die Schwebung am Punkt `x` je Taste der Aufgabe gemessen (nach der Suche, nur Bericht): g und die Frequenzen.
inline std::vector<DetuneKey> beatingAt(const SearchTask& a, const std::vector<double>& x, const std::vector<DetuneKey>& afterStep)
{
    std::vector<int> isSet;
    for (const DetuneKey& d : afterStep)
        if (d.isSet) isSet.push_back(d.key);
    std::vector<DetuneKey> end = afterStep;
    if (isSet.empty()) return end;
    const auto m = structuresOfModel({stringFrom(a.space, x)}, isSet, a.structures);
    std::size_t i = 0;
    for (DetuneKey& d : end)
    {
        if (!d.isSet) continue;
        d.gAfter = beatingDistance(m.front()[i], a.structures.at(d.key));
        d.modelAfterHz = beatingHz(m.front()[i]);
        ++i;
    }
    return end;
}

// ---- die Datei a4_<start>.txt ---------------------------------------------------------------------------------

inline std::string stepText(const std::vector<DetuneKey>& keys)
{
    std::ostringstream s;
    s << std::setprecision(17)
      << "# taste\tgesetzt\tdetune_vorher\tdetune_nachher\tg_vorher\tg_nachher\tziel_hz_1..3\tmodell_vorher_hz_1..3\tmodell_nachher_hz_1..3\tgrund"
         "\tmit_delta\tdelta_vorher\tdelta_nachher\n";
    for (const DetuneKey& d : keys)
    {
        s << d.key << '\t' << (d.isSet ? 1 : 0) << '\t' << d.previous << '\t' << d.after << '\t' << d.gBefore << '\t' << d.gAfter;
        for (const auto* hz : {&d.targetHz, &d.modelBeforeHz, &d.modelAfterHz})
            for (const double v : *hz) s << '\t' << v;
        s << '\t' << (d.reason.empty() ? "-" : d.reason) << '\t' << (d.withDelta ? 1 : 0) << '\t' << d.deltaBefore << '\t' << d.deltaAfter << '\n';
    }
    return s.str();
}

/// Liest, was `stufeText` geschrieben hat (Wiederaufnahme: A4 wird nicht neu gerechnet).
inline std::optional<std::vector<DetuneKey>> readStep(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    std::vector<DetuneKey> keys;
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.front() == '#') continue;
        std::istringstream s(row);
        std::vector<std::string> f;
        std::string part;
        while (std::getline(s, part, '\t')) f.push_back(part);
        if (f.size() < 16) continue;
        DetuneKey d;
        d.key = std::stoi(f[0]);
        d.isSet = f[1] == "1";
        d.previous = std::stod(f[2]);
        d.after = std::stod(f[3]);
        d.gBefore = std::stod(f[4]);
        d.gAfter = std::stod(f[5]);
        for (std::size_t k = 0; k < 3; ++k)
        {
            d.targetHz[k] = std::stod(f[6 + k]);
            d.modelBeforeHz[k] = std::stod(f[9 + k]);
            d.modelAfterHz[k] = std::stod(f[12 + k]);
        }
        d.reason = f[15] == "-" ? std::string() : f[15];
        if (f.size() >= 19)
        {
            d.withDelta = f[16] == "1";
            d.deltaBefore = std::stod(f[17]);
            d.deltaAfter = std::stod(f[18]);
        }
        keys.push_back(d);
    }
    if (keys.empty()) return std::nullopt;
    return keys;
}

/// Der Raum mit `detune` (und δ, wo gemeinsam gesetzt) wie in der Stufe.
inline SearchSpace spaceAfterStep(SearchSpace space, const std::vector<DetuneKey>& keys)
{
    for (const DetuneKey& d : keys)
        if (d.isSet)
        {
            setFixed(space, "detune", d.key, d.after);
            if (d.withDelta) setFixed(space, "delta", d.key, d.deltaAfter);
        }
    return space;
}

/// A4-Weg 1 (S165): `detune` startet am Ergebnis der Stufe und bleibt frei — der Raum `frei` (detune frei) bekommt die
/// Starts.
inline SearchSpace spaceWithStartFromStep(SearchSpace free, const std::vector<DetuneKey>& keys)
{
    for (const DetuneKey& d : keys)
        if (d.isSet) setStart(free, "detune", d.key, d.after);
    return free;
}

/// A4-Weg 2 (S165): `detune` und δ je Taste gemeinsam an die Schwebung, dann beide fest. Lesart S165: ein Raster 7 × 7
/// ueber beide Bereiche (detune 0 bis 6 bzw. 7,5 Cent, δ von der Untergrenze bis 8 Cent), dann zwei Runden
/// abwechselnd je Koordinate `minimiere1D` (5 Rasterpunkte, Goldener Schnitt) im Intervall ± einem Rasterschritt um den
/// besten Punkt, in der zweiten Runde ± einem Viertel; der Start bleibt, wenn er nicht schlechter ist. Der Raum muss
/// `detune` und δ fest tragen (`SuchOptionen::detuneFest`, `deltaFest`).
inline DetuneStep stepDetuneDelta(const SearchTask& a, const std::vector<double>& x)
{
    const auto startTime = std::chrono::steady_clock::now();
    DetuneStep st;
    st.space = a.space;
    std::vector<int> isSet;
    std::vector<double> dLower, dUpper, pLower, pUpper;
    std::vector<lumi::measure::ToneStructure> target;
    for (const int t : a.keys)
    {
        DetuneKey d;
        d.key = t;
        d.previous = fixedValue(a.space, "detune", t).value_or(0.0);
        d.after = d.previous;
        d.deltaBefore = fixedValue(a.space, "delta", t).value_or(0.0);
        d.deltaAfter = d.deltaBefore;
        const auto z = a.structures.find(t);
        if (z != a.structures.end()) d.targetHz = beatingHz(z->second);
        if (lumi::core_models::hammer::courseAt(a.space.basis, t) < 2) d.reason = "eine Saite";
        else if (z == a.structures.end() || !beatsInTarget(z->second)) d.reason = "keine Schwebung im Ziel";
        else if (!fixedValue(a.space, "detune", t) || !fixedValue(a.space, "delta", t)) d.reason = "detune oder delta nicht fest";
        else
        {
            d.isSet = true;
            d.withDelta = true;
            isSet.push_back(t);
            dLower.push_back(0.0);
            dUpper.push_back(detuneUpperCent(t));
            pLower.push_back(0.01);  // die Untergrenze von A1
            pUpper.push_back(8.0);
            target.push_back(z->second);
        }
        st.keys.push_back(d);
    }
    if (isSet.empty())
    {
        st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
        return st;
    }
    const std::size_t n = isSet.size();
    const auto stringIndex = [&](const std::vector<double>& detune, const std::vector<double>& delta) {
        SearchSpace r = a.space;
        for (std::size_t i = 0; i < n; ++i)
        {
            setFixed(r, "detune", isSet[i], detune[i]);
            setFixed(r, "delta", isSet[i], delta[i]);
        }
        return stringFrom(r, x);
    };
    // je Spalte ein Paar (detune, δ) je Taste; zurueck g je Spalte und Taste
    const auto values = [&](const std::vector<std::vector<double>>& detune, const std::vector<std::vector<double>>& delta) {
        std::vector<lumi::core_models::hammer::HammerString> strings;
        for (std::size_t s = 0; s < detune.size(); ++s) strings.push_back(stringIndex(detune[s], delta[s]));
        const auto m = structuresOfModel(strings, isSet, a.structures);
        ++st.callCount;
        st.evaluations += static_cast<int>(strings.size() * n);
        std::vector<std::vector<double>> g(m.size(), std::vector<double>(n));
        for (std::size_t s = 0; s < m.size(); ++s)
            for (std::size_t i = 0; i < n; ++i) g[s][i] = beatingDistance(m[s][i], target[i]);
        return g;
    };
    std::vector<double> startD, startP;
    for (const DetuneKey& d : st.keys)
        if (d.isSet)
        {
            startD.push_back(d.previous);
            startP.push_back(d.deltaBefore);
        }

    // das Raster 7 × 7 und der Start in einem Aufruf
    constexpr int kGrid = 7;
    std::vector<std::vector<double>> rd, rp;
    rd.push_back(startD);
    rp.push_back(startP);
    for (int u = 0; u < kGrid; ++u)
        for (int v = 0; v < kGrid; ++v)
        {
            rd.emplace_back(n);
            rp.emplace_back(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                rd.back()[i] = dLower[i] + (dUpper[i] - dLower[i]) * u / (kGrid - 1);
                rp.back()[i] = pLower[i] + (pUpper[i] - pLower[i]) * v / (kGrid - 1);
            }
        }
    const std::vector<std::vector<double>> gr = values(rd, rp);
    std::vector<double> gStart(n), bestD(n), bestP(n), bestG(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        gStart[i] = gr[0][i];
        std::size_t b = 1;
        for (std::size_t s = 2; s < gr.size(); ++s)
            if (gr[s][i] < gr[b][i]) b = s;
        bestD[i] = rd[b][i];
        bestP[i] = rp[b][i];
        bestG[i] = gr[b][i];
    }
    // zwei Runden je Koordinate
    for (int round = 0; round < 2; ++round)
    {
        const double share = round == 0 ? 1.0 : 0.25;
        for (int coordinate = 0; coordinate < 2; ++coordinate)
        {
            std::vector<double> bottom(n), top(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const double step = share * (coordinate == 0 ? (dUpper[i] - dLower[i]) : (pUpper[i] - pLower[i])) / (kGrid - 1);
                const double center = coordinate == 0 ? bestD[i] : bestP[i];
                bottom[i] = std::max(coordinate == 0 ? dLower[i] : pLower[i], center - step);
                top[i] = std::min(coordinate == 0 ? dUpper[i] : pUpper[i], center + step);
            }
            const Target1DColumns g = [&](const std::vector<std::vector<double>>& columns) {
                std::vector<std::vector<double>> d, p;
                for (const std::vector<double>& s : columns)
                {
                    d.push_back(coordinate == 0 ? s : bestD);
                    p.push_back(coordinate == 0 ? bestP : s);
                }
                return values(d, p);
            };
            const std::vector<Minimum1D> m = minimize1D(bottom, top, g, 5, 0.01, 8);
            for (std::size_t i = 0; i < n; ++i)
                if (m[i].g < bestG[i])
                {
                    (coordinate == 0 ? bestD[i] : bestP[i]) = m[i].x;
                    bestG[i] = m[i].g;
                }
        }
    }
    std::size_t i = 0;
    for (DetuneKey& d : st.keys)
    {
        if (!d.isSet) continue;
        d.gBefore = gStart[i];
        if (bestG[i] < gStart[i])
        {
            d.after = bestD[i];
            d.deltaAfter = bestP[i];
        }
        d.gAfter = std::min(bestG[i], gStart[i]);
        setFixed(st.space, "detune", d.key, d.after);
        setFixed(st.space, "delta", d.key, d.deltaAfter);
        ++i;
    }
    // die Frequenzen am Start und am Ergebnis (fuer den Bericht)
    {
        std::vector<double> nd, np;
        for (const DetuneKey& d : st.keys)
            if (d.isSet)
            {
                nd.push_back(d.after);
                np.push_back(d.deltaAfter);
            }
        const auto m = structuresOfModel({stringIndex(startD, startP), stringIndex(nd, np)}, isSet, a.structures);
        ++st.callCount;
        st.evaluations += static_cast<int>(2 * n);
        i = 0;
        for (DetuneKey& d : st.keys)
            if (d.isSet)
            {
                d.modelBeforeHz = beatingHz(m[0][i]);
                d.modelAfterHz = beatingHz(m[1][i]);
                ++i;
            }
    }
    st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
    return st;
}

}  // namespace modelltest
