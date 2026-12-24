/**
 * @file   StructureMeasurement.cpp
 * @brief  The calculation for `InstrumentMeasure/StructureMeasurement.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/StructureMeasurement.hpp"

namespace lumi::measure
{

double beatingToHz(double nominalFrequency, const Settings& settings)
{
    const double windowS = std::clamp(settings.windowPeriods / nominalFrequency, 0.02, 0.5);
    return std::min(settings.beatingToHz, 0.5 / windowS);
}

PartialStructure structureFrom(const Partial& m, double nominalFrequency, const Settings& settings)
{
    PartialStructure s;
    if (m.rangeTo <= m.rangeFrom || m.rangeTo > m.levelDb.size()) return s;
    if (static_cast<double>(m.rangeTo - m.rangeFrom) * settings.stepS < 0.3) return s;
    s.present = true;
    s.from = m.rangeFrom;
    s.to = m.rangeTo;
    s.layers = 1;
    const Decay a = detail::twoStage(m.levelDb, settings.stepS, s.from, s.to);
    if (!a.detected) return s;
    if (a.twoStage)
    {
        s.kink = true;
        s.kinkS = a.kinkS;
        s.withKink = 1;
    }
    const std::vector<double> rest = detail::residualAroundSteps(m.levelDb, settings.stepS, s.from, s.to, a);
    const Beating beatingFound = detail::findBeating(rest, settings.stepS, beatingToHz(nominalFrequency, settings));
    if (beatingFound.detected)
    {
        s.isBeating = true;
        s.beatingHz = beatingFound.frequency;
        s.withBeating = 1;
    }
    return s;
}

PartialStructure condenseStructure(const std::vector<PartialStructure>& layers)
{
    std::vector<double> from, to, kink, hz;
    int present = 0, withKink = 0, withBeating = 0;
    for (const PartialStructure& e : layers)
    {
        if (!e.present) continue;
        ++present;
        from.push_back(static_cast<double>(e.from));
        to.push_back(static_cast<double>(e.to));
        if (e.kink)
        {
            ++withKink;
            kink.push_back(e.kinkS);
        }
        if (e.isBeating)
        {
            ++withBeating;
            hz.push_back(e.beatingHz);
        }
    }
    PartialStructure s;
    if (present == 0) return s;
    s.present = true;
    s.layers = present;
    s.withKink = withKink;
    s.withBeating = withBeating;
    s.from = static_cast<std::size_t>(std::lround(detail::median(std::move(from))));
    s.to = static_cast<std::size_t>(std::lround(detail::median(std::move(to))));
    if (2 * withKink >= present)
    {
        s.kink = true;
        s.kinkS = detail::median(std::move(kink));
    }
    if (2 * withBeating >= present)
    {
        s.isBeating = true;
        s.beatingHz = detail::median(std::move(hz));
    }
    return s;
}

StructureValues measureAtStructure(const Partial& t, const PartialStructure& s, const Settings& settings, double marginS)
{
    StructureValues w;
    if (!s.present || t.levelDb.empty()) return w;
    const double step = settings.stepS;
    const std::size_t from = s.from;
    const std::size_t to = std::min(s.to, t.levelDb.size());
    if (to <= from + 10) return w;
    w.measured = true;
    // the peak as in `measureTone`: within the first 0.5 s
    const std::size_t search = std::min(t.levelDb.size(), static_cast<std::size_t>(0.5 / step) + 1);
    const auto highest =
        static_cast<std::size_t>(std::max_element(t.levelDb.begin(), t.levelDb.begin() + static_cast<std::ptrdiff_t>(search)) - t.levelDb.begin());
    const auto kinkIdx = s.kink ? static_cast<std::size_t>(std::lround(s.kinkS / step)) : from;
    const bool kinkInside = s.kink && kinkIdx > from && kinkIdx + 10 < to;
    Decay a;
    a.detected = true;
    a.twoStage = kinkInside;
    a.kinkS = s.kinkS;
    a.fromS = static_cast<double>(from) * step;
    a.toS = static_cast<double>(to - 1) * step;
    w.forward = detail::envelopeForward(t.levelDb, step, highest, from, to, settings.forwardS, a);

    // the late stage: the Schroeder curve from the kink on (without a kink from `from` on), one straight line up to
    // `marginS` before the end
    const std::size_t start = kinkInside ? kinkIdx : from;
    {
        const std::size_t n = to - start;
        std::vector<double> E(n + 1, 0.0);
        for (std::size_t j = n; j-- > 0;) E[j] = E[j + 1] + std::pow(10.0, t.levelDb[start + j] / 10.0);
        if (E[0] > 0.0)
        {
            const auto rim = static_cast<std::size_t>(std::lround(marginS / step));
            const std::size_t end = n > rim + 10 ? n - rim : n;
            std::vector<double> zt(end), zl(end);
            for (std::size_t j = 0; j < end; ++j)
            {
                zt[j] = static_cast<double>(start + j) * step;
                zl[j] = 10.0 * std::log10(std::max(E[j], 1e-300) / E[0]);
            }
            const detail::StraightLines::StraightLine g = detail::StraightLines(zt, zl).fitOver(0, end);
            if (g.slope < 0.0)
            {
                w.late = true;
                w.t60Late = -60.0 / g.slope;
            }
        }
    }

    // the beating at the structure's frequency
    if (s.isBeating && s.beatingHz > 0.0)
    {
        const std::vector<double> rest = detail::residualAroundSteps(t.levelDb, step, from, to, a);
        if (rest.size() >= 20)
        {
            std::complex<double> sum{};
            const std::complex<double> rotate = std::polar(1.0, -2.0 * std::numbers::pi * s.beatingHz * step);
            std::complex<double> phasor{1.0, 0.0};
            for (const double r : rest)
            {
                sum += r * phasor;
                phasor *= rotate;
            }
            w.beating = true;
            w.beatingDb = 2.0 * (2.0 * std::abs(sum) / static_cast<double>(rest.size()));
            const double period = 1.0 / (s.beatingHz * step);
            std::vector<double> depths;
            for (std::size_t i = 0;; ++i)
            {
                const auto startFrame = static_cast<std::size_t>(std::lround(static_cast<double>(i) * period));
                const auto end = static_cast<std::size_t>(std::lround(static_cast<double>(i + 1) * period));
                if (end > rest.size() || end <= startFrame) break;
                const auto [bottom, top] =
                    std::minmax_element(rest.begin() + static_cast<std::ptrdiff_t>(startFrame), rest.begin() + static_cast<std::ptrdiff_t>(end));
                depths.push_back(*top - *bottom);
            }
            if (!depths.empty()) w.dipDb = detail::median(std::move(depths));
        }
    }
    return w;
}

std::vector<QuantityPerLayer> structureQuantities(const std::vector<ToneEnvelopes>& envelopes, const ToneStructure& structure,
                                                    const Settings& settings)
{
    std::vector<QuantityPerLayer> all;
    for (int k = 1; k <= kCurvePartials; ++k)
    {
        const std::string n = k == 1 ? "" : "_" + std::to_string(k);
        const std::string kk = "_" + std::to_string(k);
        QuantityPerLayer forward{"vorwaerts_t60" + n, Scale::Factor, {}};
        QuantityPerLayer kink{"knick_tiefe_db" + n, Scale::Decibel, {}};
        QuantityPerLayer late{"t60_spaet" + n, Scale::Factor, {}};
        QuantityPerLayer beatingQuantity{"schwebung_db" + kk, Scale::Decibel, {}};
        QuantityPerLayer depth{"tiefe_db" + kk, Scale::Decibel, {}};
        const PartialStructure& s = structure[static_cast<std::size_t>(k - 1)];
        for (const ToneEnvelopes& h : envelopes)
        {
            const std::array<const std::vector<Partial>*, 3> sides{&h.mean, &h.left, &h.right};
            std::array<StructureValues, 3> w;
            for (std::size_t i = 0; i < 3; ++i)
                if (const Partial* t = partialK(*sides[i], k); t != nullptr) w[i] = measureAtStructure(*t, s, settings);
            const auto value = [&w](auto&& out) {
                LayerValues e;
                e.mean = out(w[0]);
                e.channels[0] = out(w[1]);
                e.channels[1] = out(w[2]);
                return e;
            };
            forward.layers.push_back(value([](const StructureValues& x) {
                return x.measured && x.forward.detected && x.forward.t60 > 0.0 ? std::optional<double>(x.forward.t60) : std::nullopt;
            }));
            kink.layers.push_back(value([](const StructureValues& x) {
                return x.measured && x.forward.kinkDetected ? std::optional<double>(x.forward.kinkDepthDb) : std::nullopt;
            }));
            late.layers.push_back(
                value([](const StructureValues& x) { return x.measured && x.late && x.t60Late > 0.0 ? std::optional<double>(x.t60Late) : std::nullopt; }));
            beatingQuantity.layers.push_back(
                value([](const StructureValues& x) { return x.measured && x.beating ? std::optional<double>(x.beatingDb) : std::nullopt; }));
            depth.layers.push_back(value(
                [](const StructureValues& x) { return x.measured && x.beating && x.dipDb > 0.0 ? std::optional<double>(x.dipDb) : std::nullopt; }));
        }
        for (QuantityPerLayer* g : {&forward, &kink, &late, &beatingQuantity, &depth}) all.push_back(std::move(*g));
    }
    return all;
}

std::vector<QuantityPerLayer> envelopeQuantities(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                                   const std::vector<std::array<ChannelMeasurement, 2>>& single)
{
    std::vector<QuantityPerLayer> all;
    for (const QuantityPerLayer& g : detectionQuantities(measurements, single))
        if (g.name.rfind("huelle_", 0) == 0) all.push_back(g);
    return all;
}

bool writeStructure(const std::filesystem::path& filePath, const Structures& structures)
{
    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;
    out.precision(6);
    out << kStructureHeader;
    for (const auto& [midi, tone] : structures)
        for (std::size_t i = 0; i < tone.size(); ++i)
        {
            const PartialStructure& s = tone[i];
            if (!s.present) continue;
            out << midi << '\t' << i + 1 << '\t' << s.from << '\t' << s.to << '\t' << (s.kink ? s.kinkS : 0.0) << '\t'
                << (s.isBeating ? s.beatingHz : 0.0) << '\t' << s.layers << '\t' << s.withKink << '\t' << s.withBeating << '\n';
        }
    return static_cast<bool>(out);
}

std::optional<Structures> readStructure(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    Structures all;
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.front() == '#') continue;
        std::vector<std::string> parts;
        std::stringstream s(row);
        std::string part;
        while (std::getline(s, part, '\t')) parts.push_back(part);
        if (parts.size() != 9) return std::nullopt;
        const int k = std::stoi(parts[1]);
        if (k < 1 || k > kCurvePartials) return std::nullopt;
        PartialStructure& t = all[std::stoi(parts[0])][static_cast<std::size_t>(k - 1)];
        t.present = true;
        t.from = std::stoul(parts[2]);
        t.to = std::stoul(parts[3]);
        t.kinkS = std::stod(parts[4]);
        t.kink = t.kinkS > 0.0;
        t.beatingHz = std::stod(parts[5]);
        t.isBeating = t.beatingHz > 0.0;
        t.layers = std::stoi(parts[6]);
        t.withKink = std::stoi(parts[7]);
        t.withBeating = std::stoi(parts[8]);
    }
    return all;
}

}  // namespace lumi::measure
