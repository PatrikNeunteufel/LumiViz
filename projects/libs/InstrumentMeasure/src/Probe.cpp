/**
 * @file   Probe.cpp
 * @brief  The calculation for `InstrumentMeasure/Probe.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/Probe.hpp"

namespace lumi::measure
{

std::vector<KeySum> readReport(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    std::vector<std::string> rows;
    std::string row;
    bool withSection = false;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        withSection = withSection || row == "## Je Taste und Groesse";
        rows.push_back(row);
    }
    std::vector<KeySum> keys;
    bool inside = !withSection;
    for (const std::string& z : rows)
    {
        if (z == "## Je Taste und Groesse")
        {
            inside = true;
            continue;
        }
        if (!inside) continue;
        if (z.rfind("## ", 0) == 0 || z.rfind("Gesamt:", 0) == 0)
        {
            if (withSection) break;
            continue;
        }
        if (z.rfind("    ", 0) == 0 && !keys.empty())
        {
            std::istringstream s(z);
            std::string scale, w;
            Deviation a;
            std::string model;
            s >> a.size >> scale >> w >> model >> w >> a.target >> w >> a.tolerance >> w >> a.ratio;
            std::string rest;
            s >> rest;
            a.hit = rest == "getroffen";
            a.scale = scale == "[faktor]" ? Scale::Factor : (scale == "[cent]" ? Scale::Cent : Scale::Decibel);
            a.missing = model == "-";
            if (!a.missing)
            {
                a.model = std::stod(model);
                const double d = a.scale == Scale::Factor ? std::log(a.model / a.target) : a.model - a.target;
                a.residual = d >= 0.0 ? a.ratio : -a.ratio;
            }
            else
                a.residual = a.ratio;
            KeySum& t = keys.back();
            t.hit += a.hit ? 1 : 0;
            t.missingCount += a.missing ? 1 : 0;
            t.quantities.push_back(std::move(a));
            continue;
        }
        if (const std::size_t separator = z.find(" | "); separator != std::string::npos && !z.empty() && std::isdigit(static_cast<unsigned char>(z.front())))
        {
            // the sum from the key's line (recomputed from the rounded r it would be off by hundredths)
            KeySum t;
            t.midi = std::stoi(z.substr(0, separator));
            t.sum = std::stod(z.substr(separator + 3));
            keys.push_back(std::move(t));
        }
    }
    for (KeySum& t : keys) t.done = !t.quantities.empty() && t.hit == static_cast<int>(t.quantities.size());
    return keys;
}

bool uniqueByHw2(const HearingThresholds& thresholds, const std::vector<const Deviation*>& perStart)
{
    if (perStart.empty()) return false;
    double tiny = 0.0, large = 0.0;
    for (std::size_t i = 0; i < perStart.size(); ++i)
    {
        if (perStart[i]->missing) return false;
        tiny = i == 0 ? perStart[i]->model : std::min(tiny, perStart[i]->model);
        large = i == 0 ? perStart[i]->model : std::max(large, perStart[i]->model);
    }
    const Deviation& a = *perStart.front();
    const double d = a.scale == Scale::Factor ? (tiny > 0.0 ? std::log(large / tiny) : std::numeric_limits<double>::infinity()) : large - tiny;
    if (d <= a.tolerance) return true;
    return audiblySame(thresholds, a.size, large, tiny) && audiblySame(thresholds, a.size, tiny, large);
}

double signTestP(int k, int n)
{
    if (n <= 0) return 1.0;
    const int m = std::min(k, n - k);
    double sum = 0.0;
    double binom = 1.0;  // C(n, i)
    for (int i = 0; i <= m; ++i)
    {
        sum += binom;
        binom = binom * (n - i) / (i + 1);
    }
    return std::min(1.0, 2.0 * sum * std::pow(0.5, n));
}

std::vector<bool> holm(const std::vector<double>& p, double alpha)
{
    std::vector<std::size_t> series(p.size());
    std::iota(series.begin(), series.end(), std::size_t{0});
    std::stable_sort(series.begin(), series.end(), [&p](std::size_t a, std::size_t b) { return p[a] < p[b]; });
    std::vector<bool> discarded(p.size(), false);
    const std::size_t m = p.size();
    for (std::size_t i = 0; i < m; ++i)
    {
        if (p[series[i]] > alpha / static_cast<double>(m - i)) break;
        discarded[series[i]] = true;
    }
    return discarded;
}

std::vector<QuantityFinding> findSystematic(const HearingThresholds& thresholds, const std::vector<KeySum>& keys, double alpha)
{
    std::map<std::string, QuantityFinding> per;
    std::map<std::string, std::vector<double>> magnitudes;
    for (const KeySum& t : keys)
        for (const Deviation& a : t.quantities)
        {
            QuantityFinding& b = per[a.size];
            b.size = a.size;
            ++b.keys;
            magnitudes[a.size].push_back(a.ratio);
            if (audiblyHit(thresholds, a)) continue;
            if (a.missing)
            {
                ++b.missingCount;
                continue;
            }
            ++b.notHit;
            b.tooLarge += a.residual > 0.0 ? 1 : 0;
        }
    std::vector<QuantityFinding> all;
    for (auto& [name, b] : per)
    {
        b.p = signTestP(b.tooLarge, b.notHit);
        const double limit = 3.0 * detail::median(magnitudes[name]);
        for (const KeySum& t : keys)
            for (const Deviation& a : t.quantities)
                if (a.size == name && !audiblyHit(thresholds, a) && a.ratio > limit) b.outliers.push_back(t.midi);
        all.push_back(b);
    }
    std::vector<double> p;
    std::vector<std::size_t> tested;
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i].notHit > 0)
        {
            p.push_back(all[i].p);
            tested.push_back(i);
        }
    const std::vector<bool> v = holm(p, alpha);
    for (std::size_t i = 0; i < tested.size(); ++i) all[tested[i]].systematic = v[i];
    return all;
}

HearingCounts hearingCounts(const HearingThresholds& thresholds, const std::vector<KeySum>& keys)
{
    HearingCounts z;
    for (const KeySum& t : keys)
        for (const Deviation& a : t.quantities)
        {
            ++z.quantities;
            z.hit += a.hit ? 1 : 0;
            z.audiblySame += !a.missing && audiblySame(thresholds, a.size, a.model, a.target) ? 1 : 0;
            z.audiblyHit += audiblyHit(thresholds, a) ? 1 : 0;
        }
    return z;
}

}  // namespace lumi::measure
