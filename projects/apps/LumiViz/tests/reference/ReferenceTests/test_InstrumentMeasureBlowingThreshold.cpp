/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureAnblasschwelle.cpp
 * @brief  InstrumentMeasure: Pruefstand Anblasschwelle am Kern `lipReed` (Klasse 7; 34m-4, seit 34m-7b an der
 *         Rechenfassung 2 nach LR28 a)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine.
 *
 * - Die Analyse und der modale Resonator gegen die Probe S252
 *   (`docs/modellierung/lippe-rohr/proben/2026-12-07_S252_alphorn_komplex.txt`, eigener Code): am Alphorn mit Lippe D und
 *   dem Abschluss kleiner ka, wie die Probe rechnete, der Faktor der Schwelle B / A je am eigenen Tal an den Naturtoenen
 *   2–21 auf 0,006.
 * - Die Impedanz, die der Pruefstand im Zeitschritt misst (`schleifenImpedanz`), gleich der des Kerns im Frequenzbereich
 *   (`impedanzImKern`): Posaune Zug zu und halb, Alphorn.
 * - Der Kern gegen die Analyse (Ton, Schwelle, Pegel) steht seit 34m-7b in `test_InstrumentModelsBlech.cpp`.
 *
 * Entfernt mit 34m-7b (LR28 a): der Vergleich mit der Probe S246 (Bohrungen und Lippe der IC-Vorlage), der Kern gegen die
 * Analyse mit Faktor 1,5 und ±10 Cent (ersetzt durch den engeren Fall in `test_InstrumentModelsBlech.cpp`) und die
 * Messfaelle `LUMIVIZ_34M4_MESSUNG`, `LUMIVIZ_34M4_SPUR` — sie zerlegten die Frage am Alphorn in Filterlaenge und den
 * einen Takt der Kopplung der Rechenfassung 1, die es nicht mehr gibt (LR2 a, LR23 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentModels/brass/Brass.hpp"
#include "InstrumentModels/common/Tube.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::brass;
using namespace lumi::measure;

namespace
{

const double kFis1 = 440.0 * std::exp2((30 - 69) / 12.0);

const PeakThreshold* next(const std::vector<PeakThreshold>& t, double target)
{
    const PeakThreshold* best = nullptr;
    for (const PeakThreshold& x : t)
        if (x.threshold.pressurePa > 0.0 && (!best || std::abs(std::log(x.peak.hz / target)) < std::abs(std::log(best->peak.hz / target)))) best = &x;
    return best;
}

}  // namespace

TEST_CASE("InstrumentMeasure 34m-7b blowing threshold: analysis and modal resonator on the alphorn (RT3 e)")
{
    // Bis S273 gegen die Probe S252 (32 Pole, Bohrung nach LR19 a); seit LR11-2 a und RT3 e (S274) gilt die Probe nicht
    // mehr: geprueft wird, dass die Schwelle des modalen Resonators (B) an jeder Spitze nahe der genauen Analyse (A) liegt.
    // mit dem Abschluss der Vorgabe (nach Silva, LR20 a); die Probe S252 rechnete mit `Abschluss::Offen`
    BrassPerformance s = buildDefaultAlphorn();
    prepare(s);
    const LipLinear l = lipFrom(s);
    const std::vector<PeakThreshold> a = thresholdPerPeak(gridOfBore(s, 0.0, 1100.0), l);
    const std::vector<PeakThreshold> b =
        thresholdPerPeak(gridFrom([&](double hz) { return impedanceInCore(s, 0.0, hz); }, 15.0, 1100.0), l);
    // „B am eigenen Tal / A am eigenen Tal“, Naturtoene 2–18 (BF2 a); Grenze 1,10 wie „Kern gegen die Analyse“ (34m-7b)
    double smallest = 1e9, largest = 0.0;
    std::ostringstream rows;
    for (int n = 2; n <= 18; ++n)
    {
        const PeakThreshold *sa = next(a, n * kFis1), *sb = next(b, n * kFis1);
        CAPTURE(n);
        REQUIRE(sa != nullptr);
        REQUIRE(sb != nullptr);
        const double factor = sb->threshold.pressurePa / sa->threshold.pressurePa;
        rows << " " << n << ": " << factor;
        smallest = std::min(smallest, factor), largest = std::max(largest, factor);
        CHECK(factor >= 0.95);
        CHECK(factor <= 1.10);
    }
    MESSAGE("B / A at the natural tones 2-18: " << smallest << " … " << largest << "\n" << rows.str());
}

TEST_CASE("InstrumentMeasure 34m-7b blowing threshold: the impedance in the time step equal to that of the core")
{
    const BrassPerformance p = buildDefaultTrombone();
    for (const double extra : {0.0, 0.53})
    {
        const LoopImpedance z = loopImpedance(p, extra);
        CHECK(z.hasDecayed);
        double largest = 0.0;
        for (const double hz : {58.0, 113.0, 175.0, 234.0, 300.0, 413.0, 600.0, 720.0})
            largest = std::max(largest, std::abs(z.at(hz) / impedanceInCore(p, extra, hz) - 1.0));
        MESSAGE("Trombone extra " << extra << " m: time step against frequency domain largest relative deviation " << largest);
        // die gebrochene Laufzeit wird im Zeitschritt linear gelesen (bis 0,9 kHz unter 0,4 % je Umlauf); die Bins liegen
        // 0,09 Hz auseinander
        CHECK(largest < 0.05);
    }
    const BrassPerformance al = buildDefaultAlphorn();
    const LoopImpedance z = loopImpedance(al, 0.0);
    double largest = 0.0;
    for (const double hz : {92.5, 185.0, 370.0, 555.0, 740.0, 1000.0}) largest = std::max(largest, std::abs(z.at(hz) / impedanceInCore(al, 0.0, hz) - 1.0));
    MESSAGE("Alphorn: time step against frequency domain largest relative deviation " << largest);
    CHECK(largest < 0.01);
}
