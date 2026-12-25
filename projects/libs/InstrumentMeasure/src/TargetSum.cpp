/**
 * @file   TargetSum.cpp
 * @brief  The calculation for `InstrumentMeasure/TargetSum.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/TargetSum.hpp"

namespace lumi::measure
{

double lowerLimit(Scale scale, double target)
{
    switch (scale)
    {
    case Scale::Factor: return kLowerLimitFactor;
    case Scale::Decibel: return kLowerLimitDb;
    case Scale::Cent: return kLowerLimitCentShare * std::abs(target);
    }
    return 0.0;
}

KeySum compare(int midi, const KeyTargets& target, const std::vector<QuantityPerLayer>& model)
{
    KeySum t;
    t.midi = midi;
    for (const auto& [name, z] : target)
    {
        Deviation a;
        a.size = name;
        a.scale = z.scale;
        a.target = z.target.value;
        a.tolerance = std::max(z.tolerance.value(), lowerLimit(z.scale, z.target.value));
        const auto it = std::find_if(model.begin(), model.end(), [&name](const QuantityPerLayer& g) { return g.name == name; });
        const Value m = it != model.end() ? targetFrom(it->layers) : Value{};
        const bool valid = m.count > 0 && (z.scale != Scale::Factor || (m.value > 0.0 && z.target.value > 0.0));
        if (valid && a.tolerance > 0.0)
        {
            a.model = m.value;
            a.residual = (z.scale == Scale::Factor ? std::log(m.value / z.target.value) : m.value - z.target.value) / a.tolerance;
            a.ratio = std::abs(a.residual);
        }
        else
        {
            a.missing = true;
            a.ratio = kMissingRatio;
            a.residual = kMissingRatio;
        }
        a.hit = !a.missing && a.ratio <= 1.0;
        t.sum += a.ratio * a.ratio;
        t.hit += a.hit ? 1 : 0;
        t.missingCount += a.missing ? 1 : 0;
        t.quantities.push_back(std::move(a));
    }
    t.done = !t.quantities.empty() && t.hit == static_cast<int>(t.quantities.size());
    return t;
}

std::vector<QuantityPerLayer> modelQuantities(const std::vector<ToneEnvelopes>& layers,
                                                  const std::vector<std::array<ChannelMeasurement, 2>>& measurements, const ToneStructure& structure)
{
    std::vector<QuantityPerLayer> all = structureQuantities(layers, structure);
    for (int g = 0; g < 3; ++g)
    {
        QuantityPerLayer per{"huelle_" + std::to_string(20 + 10 * g) + "_s", Scale::Factor, {}};
        for (const std::array<ChannelMeasurement, 2>& m : measurements)
        {
            LayerValues w;
            for (std::size_t k = 0; k < 2; ++k)
                w.channels[k] = m[k].detected ? detail::envelopeOf(m[k], g) : std::nullopt;
            w.mean = w.channels[0] ? w.channels[0] : w.channels[1];
            per.layers.push_back(w);
        }
        all.push_back(std::move(per));
    }
    return all;
}

std::vector<double> residuals(const std::vector<KeySum>& keys)
{
    std::vector<double> r;
    for (const KeySum& t : keys)
        for (const Deviation& a : t.quantities) r.push_back(a.residual);
    return r;
}

Total total(const std::vector<KeySum>& keys)
{
    Total g;
    for (const KeySum& t : keys)
    {
        g.sum += t.sum;
        g.quantities += static_cast<int>(t.quantities.size());
        g.hit += t.hit;
        g.missingCount += t.missingCount;
        g.done += t.done ? 1 : 0;
    }
    g.keys = static_cast<int>(keys.size());
    if (g.keys > 0)
    {
        const double mean = g.sum / g.keys;
        for (const KeySum& t : keys)
            if (t.sum > 3.0 * mean) g.outliers.push_back(t.midi);
    }
    return g;
}

std::string formatReport(const std::vector<KeySum>& keys, bool itemized)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(3);
    s << "Taste | Summe r^2 | getroffen / alle | fehlend | groesste r\n";
    for (const KeySum& t : keys)
    {
        std::vector<const Deviation*> sorted;
        for (const Deviation& a : t.quantities) sorted.push_back(&a);
        std::sort(sorted.begin(), sorted.end(), [](const Deviation* a, const Deviation* b) { return a->ratio > b->ratio; });
        s << t.midi << " | " << t.sum << " | " << t.hit << " / " << t.quantities.size() << " | " << t.missingCount << " |";
        for (std::size_t i = 0; i < std::min<std::size_t>(3, sorted.size()); ++i)
            s << ' ' << sorted[i]->size << ' ' << sorted[i]->ratio << (sorted[i]->missing ? " (fehlt)" : "") << (i + 1 < 3 ? ";" : "");
        s << (t.done ? " | fertig" : "") << '\n';
        if (itemized)
            for (const Deviation& a : t.quantities)
                s << "    " << a.size << " [" << scaleName(a.scale) << "] Modell " << (a.missing ? std::string("-") : std::to_string(a.model))
                  << " Ziel " << a.target << " Toleranz " << a.tolerance << " r " << a.ratio << (a.hit ? " getroffen" : "") << '\n';
    }
    const Total g = total(keys);
    s << "Gesamt: Summe r^2 " << g.sum << ", getroffen " << g.hit << " / " << g.quantities << ", fehlend " << g.missingCount << ", fertige Tasten "
      << g.done << " / " << g.keys << ", Ausreisser";
    if (g.outliers.empty()) s << " keine";
    for (const int m : g.outliers) s << ' ' << m;
    s << '\n';
    return s.str();
}

}  // namespace lumi::measure
