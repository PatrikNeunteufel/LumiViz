/**
 * @file   HearingThresholds.cpp
 * @brief  The calculation for `InstrumentMeasure/HearingThresholds.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/HearingThresholds.hpp"

namespace lumi::measure
{

LoadedHearingThresholds readHearingThresholds(const std::filesystem::path& filePath)
{
    LoadedHearingThresholds g;
    std::ifstream in(filePath, std::ios::binary);
    if (!in)
    {
        g.errorText = "Datei fehlt: " + filePath.string();
        return g;
    }
    HearingThresholds h;
    std::string row;
    int number = 0;
    while (std::getline(in, row))
    {
        ++number;
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.front() == '#') continue;
        std::istringstream s(row);
        std::vector<std::string> f;
        std::string part;
        while (std::getline(s, part, '\t')) f.push_back(part);
        const auto broken = [&](const std::string& was) {
            g.errorText = filePath.string() + " Zeile " + std::to_string(number) + ": " + was;
            return g;
        };
        if (f.size() < 4) return broken("weniger als vier Spalten");
        HearingThreshold w;
        w.pattern = f[0];
        if (f[1] == "faktor") w.scale = HearingScale::Factor;
        else if (f[1] == "db") w.scale = HearingScale::Decibel;
        else if (f[1] == "ewert") w.scale = HearingScale::Ewert;
        else return broken("Skala " + f[1] + " unbekannt");
        if (w.scale != HearingScale::Ewert)
        {
            try
            {
                w.bottom = std::stod(f[2]);
                w.top = std::stod(f[3]);
            }
            catch (const std::exception&)
            {
                return broken("Grenzen keine Zahlen");
            }
        }
        if (f.size() > 4) w.source = f[4];
        h.rows.push_back(std::move(w));
    }
    if (h.rows.empty())
    {
        g.errorText = "keine Zeilen in " + filePath.string();
        return g;
    }
    g.values = std::move(h);
    return g;
}

double ewertM(double ppDb)
{
    return std::tanh(std::max(ppDb, 0.0) * std::numbers::ln10 / 40.0);
}

double ewertPp(double m)
{
    return m >= 1.0 ? std::numeric_limits<double>::infinity() : 40.0 / std::numbers::ln10 * std::atanh(std::max(m, 0.0));
}

double ewertD(double m)
{
    const double lg = m > 0.0 ? 20.0 * std::log10(m) : -std::numeric_limits<double>::infinity();
    if (lg >= -18.0) return 1.2;
    if (lg >= -28.0) return 1.2 + (-18.0 - lg) / 10.0 * (4.1 - 1.2);
    return 4.1;
}

bool exponentEqual(double a, double b)
{
    const double tiny = std::min(a, b);
    const double large = std::max(a, b);
    if (large < 0.87) return true;
    const double mk = ewertM(tiny);
    return large <= ewertPp(mk * std::pow(10.0, ewertD(mk) / 20.0));
}

bool audiblySame(const HearingThresholds& thresholds, const std::string& size, double model, double target)
{
    const HearingThreshold* h = thresholds.findFor(size);
    if (h == nullptr) return false;
    switch (h->scale)
    {
    case HearingScale::Factor:
    {
        if (model <= 0.0 || target <= 0.0) return false;
        const double d = std::log(model / target);
        return -h->bottom <= d && d <= h->top;
    }
    case HearingScale::Decibel:
    {
        const double d = model - target;
        return -h->bottom <= d && d <= h->top;
    }
    case HearingScale::Ewert: return exponentEqual(model, target);
    }
    return false;
}

bool audiblyHit(const HearingThresholds& thresholds, const Deviation& a)
{
    return !a.missing && (a.hit || audiblySame(thresholds, a.size, a.model, a.target));
}

}  // namespace lumi::measure
