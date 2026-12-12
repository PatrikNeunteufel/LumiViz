/**
 * @file TempoZeile.cpp
 * @brief Loop: die Tempo-Zeile ohne Widget (Loop_Konzept §4q, SPT-5, TP1-3 a)
 */
#include "loop/TempoZeile.hpp"

#include "loop/Loop.hpp"      // kBpmMin, kBpmMax
#include "loop/Zeitspur.hpp"  // kZeitspurPunkteMax

#include <algorithm>
#include <iterator>

namespace lumi::loop
{

TempoBereich tempoBereich(double bpm, const std::vector<TempoPunkt>& punkte)
{
    double klein = bpm;
    double gross = bpm;
    for (const TempoPunkt& p : punkte)
    {
        klein = std::min(klein, p.bpm);
        gross = std::max(gross, p.bpm);
    }
    const double rand = kTempoRandAnteil * (gross - klein);
    TempoBereich bereich;
    bereich.unten = std::clamp(std::min(klein - rand, bpm - kTempoRandMinBpm), kBpmMin, kBpmMax);
    bereich.oben = std::clamp(std::max(gross + rand, bpm + kTempoRandMinBpm), kBpmMin, kBpmMax);
    return bereich;
}

bool imTempoSprung(const std::vector<TempoPunkt>& punkte, std::size_t i)
{
    if (i >= punkte.size()) return false;
    return (i > 0 && punkte[i - 1].stelle == punkte[i].stelle) ||
           (i + 1 < punkte.size() && punkte[i + 1].stelle == punkte[i].stelle);
}

bool beginntTempoRampe(const std::vector<TempoPunkt>& punkte, std::size_t i)
{
    return i + 1 < punkte.size() && punkte[i + 1].stelle != punkte[i].stelle && punkte[i + 1].bpm != punkte[i].bpm;
}

int legeTempoPunkt(std::vector<TempoPunkt>& punkte, TempoPunkt punkt)
{
    if (punkt.stelle < 0.0) return -1;
    // an einer Stelle mit Punkt: er nimmt dessen Tempo — an einem Sprung der zweite
    const auto ort =
        std::find_if(punkte.rbegin(), punkte.rend(), [&](const TempoPunkt& p) { return p.stelle == punkt.stelle; });
    if (ort != punkte.rend())
    {
        ort->bpm = punkt.bpm;
        return static_cast<int>(std::prev(ort.base()) - punkte.begin());
    }
    if (static_cast<int>(punkte.size()) >= kZeitspurPunkteMax) return -1;
    const auto danach = std::upper_bound(punkte.begin(), punkte.end(), punkt,
                                         [](const TempoPunkt& a, const TempoPunkt& b) { return a.stelle < b.stelle; });
    // mitten in einer Rampe: beide Teile behalten ihre Form (TP1-1 a)
    if (danach != punkte.begin() && danach != punkte.end()) punkt.q = std::prev(danach)->q;
    const auto neu = punkte.insert(danach, punkt);
    return static_cast<int>(neu - punkte.begin());
}

int legeTempoSprung(std::vector<TempoPunkt>& punkte, int index)
{
    if (index < 0 || index >= static_cast<int>(punkte.size())) return -1;
    if (imTempoSprung(punkte, static_cast<std::size_t>(index)) || static_cast<int>(punkte.size()) >= kZeitspurPunkteMax)
        return -1;
    punkte.insert(punkte.begin() + index + 1, punkte[static_cast<std::size_t>(index)]);
    return index + 1;
}

}  // namespace lumi::loop
