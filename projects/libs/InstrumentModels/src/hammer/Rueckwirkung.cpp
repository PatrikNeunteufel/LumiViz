/**
 * @file Rueckwirkung.cpp
 * @brief InstrumentModels, Kern `hammerString`: der Boden bremst die Saite (31i-8, LT2 a)
 */
#include "InstrumentModels/hammer/Rueckwirkung.hpp"

#include "InstrumentCore/Curve.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lumi::kern::hammer
{

namespace
{

/// Nur bis zu diesem Anteil der hoechsten Mode: darueber fehlen dem Realteil die Moden oberhalb.
constexpr double kBisAnteil = 0.9;

double tasteHz(int taste) { return 440.0 * std::exp2((taste - 69) / 12.0); }

/// Je Mode der Beitrag zu Re Y ohne den Formwert: ω·ηω_nω / ((ω_n² − ω²)² + (ηω_nω)²).
void beitraege(const Steg& steg, double hz, std::vector<double>& aus)
{
    const double w = 2.0 * std::numbers::pi * hz;
    aus.resize(steg.moden.size());
    for (std::size_t n = 0; n < aus.size(); ++n)
    {
        const double wn = 2.0 * std::numbers::pi * steg.moden[n].hz;
        const double d = steg.moden[n].verlust * wn * w;
        const double u = wn * wn - w * w;
        aus[n] = w * d / (u * u + d * d);
    }
}

std::vector<double> formQuadrat(const Steg& steg, const Steg::Punkt& punkt)
{
    std::vector<double> q(steg.moden.size(), 0.0);
    for (std::size_t n = 0; n < q.size() && n < punkt.form.size(); ++n)
    {
        const double phi = punkt.form[n] * std::cos(steg.moden[n].winkelGrad * std::numbers::pi / 180.0);
        q[n] = phi * phi;
    }
    return q;
}

double summe(const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0.0;
    for (std::size_t n = 0; n < a.size(); ++n) s += a[n] * b[n];
    return s;
}

double median(std::vector<double>& v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t m = v.size() / 2;
    return v.size() % 2 == 1 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

}  // namespace

double saitenImpedanz(const HammerSaite& saite, int taste)
{
    const int t = std::clamp(taste, kTasteMin, kTasteMax);
    return chorAn(saite, t) * 2.0 * wertAn(saite.saitenMasseGm, t, Skala::Logarithmisch) * 1e-3 *
           wertAn(saite.saitenLaengeM, t, Skala::Logarithmisch) * tasteHz(t);
}

std::vector<Saitenlast> saitenlast(const HammerSaite& saite, int von, int bis)
{
    std::vector<Saitenlast> last;
    for (int t = std::max(von, kTasteMin); t <= std::min(bis, kTasteMax); ++t) last.push_back({t, saitenImpedanz(saite, t)});
    return last;
}

double mobilitaetRe(const Steg& steg, const Steg::Punkt& punkt, double hz)
{
    std::vector<double> b;
    beitraege(steg, hz, b);
    return summe(b, formQuadrat(steg, punkt));
}

std::vector<double> rueckwirkung(const HammerSaite& saite, int taste, const Steg& steg)
{
    const Steg::Punkt* hier = steg.punktZu(taste);
    if (hier == nullptr || steg.moden.empty()) return {};
    const std::vector<double> eigen = formQuadrat(steg, *hier);
    std::vector<std::vector<double>> gegend;
    for (int t = taste - kNachbarTasten; t <= taste + kNachbarTasten; ++t)
        if (const Steg::Punkt* p = steg.punktZu(t)) gegend.push_back(formQuadrat(steg, *p));

    const double f1 = tasteHz(taste);
    const double b = wertAn(saite.inharmonizitaet, std::clamp(taste, kTasteMin, kTasteMax), Skala::Logarithmisch);
    const double je = 2.0 * f1 * saitenImpedanz(saite, taste);
    const double bis = kBisAnteil * steg.moden.back().hz;
    std::vector<double> aus, g, werte;
    for (int k = 1;; ++k)
    {
        const double f = k * f1 * std::sqrt((1.0 + b * k * k) / (1.0 + b));
        if (f > bis) break;
        werte.clear();
        for (int h = -kNachbarHalbtoene; h <= kNachbarHalbtoene; ++h)
        {
            beitraege(steg, f * std::exp2(h / 12.0), g);
            for (const std::vector<double>& q : gegend) werte.push_back(summe(g, q));
        }
        beitraege(steg, f, g);
        aus.push_back(je * (summe(g, eigen) - median(werte)));
    }
    return aus;
}

}  // namespace lumi::kern::hammer
