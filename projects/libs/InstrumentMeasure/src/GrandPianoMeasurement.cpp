/**
 * @file   GrandPianoMeasurement.cpp
 * @brief  The calculation for `InstrumentMeasure/GrandPianoMeasurement.hpp` (derivation there). Moved verbatim out of the
 *         unit test header (Instrumente_IC_Konzept.md, subplan 34e-1): into the .cpp so that the switches of
 *         E1 a (PRIVATE) apply.
 */
#include "InstrumentMeasure/GrandPianoMeasurement.hpp"

namespace lumi::measure
{

std::vector<SalamanderKey> salamanderKeys()
{
    static const char* const names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    std::vector<SalamanderKey> keys;
    for (int midi = 21; midi <= 108; midi += 3)
        keys.push_back({midi, std::string(names[midi % 12]) + std::to_string(midi / 12 - 1)});
    return keys;
}

std::filesystem::path salamanderFile(const std::filesystem::path& folder, const SalamanderKey& key, int layer)
{
    const std::filesystem::path below = folder / "48khz24bit";
    const std::filesystem::path basis = std::filesystem::is_directory(below) ? below : folder;
    return basis / (key.name + "v" + std::to_string(layer) + ".wav");
}

double keyFrequency(int midi)
{
    return 440.0 * std::exp2((midi - 69) / 12.0);
}

std::array<double, 3> envelopeTimes(std::span<const double> tone, int rate)
{
    std::array<double, 3> times{};
    if (rate <= 0) return times;
    const auto n = static_cast<std::size_t>(std::max(1, rate / 20));
    if (tone.size() < 2 * n) return times;
    std::vector<double> sum(tone.size() + 1, 0.0);
    for (std::size_t i = 0; i < tone.size(); ++i) sum[i + 1] = sum[i] + tone[i] * tone[i];
    const std::size_t frameCount = tone.size() - n + 1;
    std::vector<double> db(frameCount);
    for (std::size_t i = 0; i < frameCount; ++i)
        db[i] = 10.0 * std::log10(std::max((sum[i + n] - sum[i]) / static_cast<double>(n), 1e-30));
    const auto peak = static_cast<std::size_t>(std::max_element(db.begin(), db.end()) - db.begin());
    constexpr double kLimits[3] = {-20.0, -30.0, -40.0};
    for (std::size_t g = 0; g < 3; ++g)
        for (std::size_t i = peak; i < frameCount; ++i)
            if (db[i] <= db[peak] + kLimits[g])
            {
                times[g] = static_cast<double>(i - peak) / rate;
                break;
            }
    return times;
}

ChannelMeasurement measureChannel(std::span<const double> tone, int rate, double nominalFrequency, const lumi::core_models::Fft& fft,
                               bool withPhantoms, std::vector<Partial>* envelopes)
{
    ChannelMeasurement m;
    m.envelopeS = envelopeTimes(tone, rate);
    const Result e = measureTone(tone, rate, nominalFrequency, fft);
    if (envelopes != nullptr)
        for (const Partial& t : e.partials)
            if (t.k <= kCurvePartials) envelopes->push_back(t);
    if (!e.detected) return m;
    m.detected = true;
    m.onsetS = e.onsetS;
    m.f0 = e.f0;
    m.b = e.b;
    m.bError = e.bError;
    m.highDetected = e.highDetected;
    m.sigmaB1 = e.sigmaB1;
    m.sigmaB3 = e.sigmaB3;
    m.highDecay = e.highDecay;
    for (const Partial& t : e.partials) m.partials.push_back({t.k, t.frequency, t.startDb, t.decay, t.beating, t.forward});
    m.levelDb = levelAtStart(tone, rate, e.onsetS);
    m.directDb = directSoundDb(tone, rate, e.onsetS);
    m.thirdOctaveDb = thirdOctaveLevels(tone, rate, e.onsetS, fft);
    if (withPhantoms) m.phantoms = phantoms(tone, rate, e, fft);
    return m;
}

std::pair<std::vector<double>, std::vector<double>> separate(std::span<const float> stereo)
{
    std::pair<std::vector<double>, std::vector<double>> lr;
    lr.first.reserve(stereo.size() / 2);
    lr.second.reserve(stereo.size() / 2);
    for (std::size_t i = 0; i + 1 < stereo.size(); i += 2)
    {
        lr.first.push_back(stereo[i]);
        lr.second.push_back(stereo[i + 1]);
    }
    return lr;
}

Partial channelMean(const Partial& a, const Partial& b)
{
    if (b.levelDb.empty()) return a;
    if (a.levelDb.empty()) return b;
    Partial m;
    m.k = a.k;
    m.frequency = 0.5 * (a.frequency + b.frequency);
    const auto mean = [](const std::vector<double>& x, const std::vector<double>& y) {
        std::vector<double> z(std::min(x.size(), y.size()));
        for (std::size_t i = 0; i < z.size(); ++i)
            z[i] = 10.0 * std::log10(std::max(0.5 * (std::pow(10.0, x[i] / 10.0) + std::pow(10.0, y[i] / 10.0)), 1e-300));
        return z;
    };
    m.levelDb = mean(a.levelDb, b.levelDb);
    m.floorDb = mean(a.floorDb, b.floorDb);
    const bool hasA = a.rangeTo > a.rangeFrom;
    const bool hasB = b.rangeTo > b.rangeFrom;
    m.rangeFrom = hasA && hasB ? std::max(a.rangeFrom, b.rangeFrom) : (hasA ? a.rangeFrom : b.rangeFrom);
    m.rangeTo = std::min(m.levelDb.size(), hasA && hasB ? std::max(a.rangeTo, b.rangeTo) : (hasA ? a.rangeTo : b.rangeTo));
    if (m.rangeTo <= m.rangeFrom) m.rangeFrom = m.rangeTo = 0;
    return m;
}

ToneCurves curvesFrom(const std::vector<Partial>& left, const std::vector<Partial>& right, double stepS)
{
    ToneCurves curves;
    for (int k = 1; k <= kCurvePartials; ++k)
    {
        const auto find = [k](const std::vector<Partial>& v) {
            for (const Partial& t : v)
                if (t.k == k) return t;
            return Partial{};
        };
        const Partial t = channelMean(find(left), find(right));
        PartialCurves& z = curves[static_cast<std::size_t>(k - 1)];
        if (t.rangeTo <= t.rangeFrom) continue;
        z.rangeFrom = t.rangeFrom;
        z.rangeTo = t.rangeTo;
        z.curve = schroederCurve(t, stepS, t.rangeFrom, t.rangeTo);
        z.covariance = autocovariance(t, stepS, t.rangeFrom, t.rangeTo);
        z.detected = !z.curve.db.empty();
    }
    return curves;
}

const Partial* partialK(const std::vector<Partial>& v, int k)
{
    for (const Partial& t : v)
        if (t.k == k) return &t;
    return nullptr;
}

std::array<ChannelMeasurement, 2> measureTone(std::span<const float> stereo, int rate, double nominalFrequency,
                                            const lumi::core_models::Fft& fft, bool withPhantoms, ToneCurves* curves,
                                            std::array<ChannelMeasurement, 2>* perChannel, ToneEnvelopes* envelopes)
{
    auto [left, right] = separate(stereo);
    const double lengthS = static_cast<double>(left.size()) / rate;
    std::vector<double> sum(left.size());
    for (std::size_t i = 0; i < sum.size(); ++i) sum[i] = left[i] + right[i];
    const std::size_t end = endBeforeFade(sum, rate);
    left.resize(end);
    right.resize(end);
    std::vector<Partial> envelopesL;
    std::vector<Partial> envelopesR;
    std::array<ChannelMeasurement, 2> tone{measureChannel(left, rate, nominalFrequency, fft, withPhantoms, &envelopesL),
                                    measureChannel(right, rate, nominalFrequency, fft, withPhantoms, &envelopesR)};
    for (ChannelMeasurement& k : tone)
    {
        k.endS = static_cast<double>(end) / rate;
        k.lengthS = lengthS;
    }
    if (curves != nullptr) *curves = curvesFrom(envelopesL, envelopesR, Settings{}.stepS);
    // 7.5.7 (ZF4 a): each channel on its own, before the forward envelope and the whole tone are replaced by the channel
    // mean — `tolerances` uses this to measure the distance between the two channels.
    if (perChannel != nullptr) *perChannel = tone;
    if (envelopes != nullptr)
    {
        envelopes->left = envelopesL;
        envelopes->right = envelopesR;
        envelopes->mean.clear();
        for (int k = 1; k <= kCurvePartials; ++k)
        {
            const Partial* l = partialK(envelopesL, k);
            const Partial* r = partialK(envelopesR, k);
            if (l == nullptr && r == nullptr) continue;
            envelopes->mean.push_back(channelMean(l != nullptr ? *l : Partial{}, r != nullptr ? *r : Partial{}));
        }
    }
    // HU2 a (S159): the forward envelope and the whole tone from the channel mean in energy (like the curves, K1 a) — the
    // same value in both channels. Reason: on the Salamander the channels diverge (C4, partial 1: on the left the
    // fundamental drops by 12 dB/s in the first 0.5 s, on the right by 23 dB/s — the left channel is 5 dB softer there
    // and carries more tail early on); the median over both channels would lie in between and describe neither of them.
    const Settings settings;
    for (int k = 1; k <= kCurvePartials; ++k)
    {
        const auto find = [k](const std::vector<Partial>& h) -> const Partial* {
            for (const Partial& t : h)
                if (t.k == k) return &t;
            return nullptr;
        };
        const Partial* l = find(envelopesL);
        const Partial* r = find(envelopesR);
        if (l == nullptr || r == nullptr || l->levelDb.empty() || r->levelDb.empty()) continue;
        const std::size_t n = std::min(l->levelDb.size(), r->levelDb.size());
        std::vector<double> center(n);
        for (std::size_t i = 0; i < n; ++i)
            center[i] = 10.0 * std::log10(0.5 * (std::pow(10.0, l->levelDb[i] / 10.0) + std::pow(10.0, r->levelDb[i] / 10.0)));
        const std::size_t searchFrames = std::min(n, static_cast<std::size_t>(0.5 / settings.stepS) + 1);
        const auto highest = static_cast<std::size_t>(std::max_element(center.begin(), center.begin() + static_cast<std::ptrdiff_t>(searchFrames)) -
                                                        center.begin());
        const std::size_t from = std::max(l->rangeFrom, r->rangeFrom);
        const std::size_t to = std::min({l->rangeTo, r->rangeTo, n});
        const Decay a = to > from && static_cast<double>(to - from) * settings.stepS >= 0.3 ? detail::twoStage(center, settings.stepS, from, to)
                                                                                                   : Decay{};
        const Forward v = detail::envelopeForward(center, settings.stepS, highest, from, to, settings.forwardS, a);
        for (ChannelMeasurement& km : tone)
            for (PartialBrief& tk : km.partials)
                if (tk.k == k) tk.forward = v;
    }
    std::vector<double> mono(end);
    for (std::size_t i = 0; i < end; ++i) mono[i] = std::sqrt(0.5 * (left[i] * left[i] + right[i] * right[i]));
    const std::array<double, 3> envelope = envelopeTimes(mono, rate);
    for (ChannelMeasurement& km : tone) km.envelopeS = envelope;
    return tone;
}

namespace detail
{

Value medianValue(std::vector<double> values)
{
    const auto count = static_cast<int>(values.size());
    if (count == 0) return {};
    return {median(std::move(values)), count};
}
}  // namespace detail

KeyValues condense(int midi, const std::vector<std::array<ChannelMeasurement, 2>>& measurements)
{
    KeyValues w;
    w.midi = midi;
    std::vector<double> b, early, late, kink, two, leastSquares, highDamping, cent, depth, depthSoft, depthLoud, direct;
    std::array<std::vector<double>, 2> earlyK, lateK, twoK;  // partials 2 and 3
    std::vector<double> forward, kinkT;                           // HU2 a: partial 1
    std::array<std::vector<double>, 2> forwardK, kinkK;           // partials 2 and 3
    std::array<std::vector<double>, 3> envelope;                  // the whole tone
    for (std::size_t e = 0; e < measurements.size(); ++e)
        for (const ChannelMeasurement& m : measurements[e])
        {
            if (!m.detected) continue;
            if (e + 1 >= 6)
            {
                for (int k = 1; k <= 3; ++k)
                    if (const PartialBrief* t = m.partial(k); t != nullptr && t->forward.detected)
                    {
                        (k == 1 ? forward : forwardK[static_cast<std::size_t>(k - 2)]).push_back(t->forward.t60);
                        if (t->forward.kinkDetected)
                            (k == 1 ? kinkT : kinkK[static_cast<std::size_t>(k - 2)]).push_back(t->forward.kinkDepthDb);
                    }
                for (std::size_t g = 0; g < 3; ++g)
                    if (m.envelopeS[g] > 0.0) envelope[g].push_back(m.envelopeS[g]);
            }
            if (m.partials.size() >= 5) b.push_back(m.b);
            if (m.highDetected)
            {
                highDamping.push_back(m.highDecay);
                const double w1 = 2.0 * std::numbers::pi * m.f0 * std::sqrt(1.0 + m.b);
                const double s1 = m.sigmaB1 + m.sigmaB3 * w1 * w1;
                if (s1 > 0.0) leastSquares.push_back(std::log(1000.0) / s1);
            }
            for (int k = 1; k <= 3; ++k)
                if (const PartialBrief* t = m.partial(k); t != nullptr && t->beating.detected)
                    cent.push_back(1200.0 * std::log2(1.0 + t->beating.frequency / t->frequency));
            if (e + 1 >= 6)
                for (int k = 1; k <= 3; ++k)
                    if (const PartialBrief* t = m.partial(k); t != nullptr && t->beating.detected)
                    {
                        depth.push_back(t->beating.dipDb);
                        if (e + 1 <= 10) depthSoft.push_back(t->beating.dipDb);
                        if (e + 1 >= 12) depthLoud.push_back(t->beating.dipDb);
                    }
            if (e + 1 >= 6)
                for (int k = 2; k <= 3; ++k)
                    if (const PartialBrief* t = m.partial(k); t != nullptr && t->decay.detected)
                    {
                        const auto j = static_cast<std::size_t>(k - 2);
                        earlyK[j].push_back(t->decay.t60Early);
                        twoK[j].push_back(t->decay.twoStage ? 1.0 : 0.0);
                        if (t->decay.twoStage) lateK[j].push_back(t->decay.t60Late);
                    }
            if (e + 1 >= 6)
                if (const PartialBrief* t = m.partial(1); t != nullptr && t->decay.detected)
                {
                    early.push_back(t->decay.t60Early);
                    two.push_back(t->decay.twoStage ? 1.0 : 0.0);
                    if (t->decay.twoStage)
                    {
                        late.push_back(t->decay.t60Late);
                        kink.push_back(t->decay.kinkS);
                    }
                }
            if (e + 1 == kLayers) direct.push_back(m.directDb);
        }
    w.b = detail::medianValue(b);
    w.t60Early = detail::medianValue(early);
    w.t60Late = detail::medianValue(late);
    w.kinkS = detail::medianValue(kink);
    if (!two.empty())
    {
        double s = 0.0;
        for (const double z : two) s += z;
        w.twoStageShare = {s / static_cast<double>(two.size()), static_cast<int>(two.size())};
    }
    for (std::size_t j = 0; j < 2; ++j)
    {
        w.t60EarlyK[j] = detail::medianValue(earlyK[j]);
        w.t60LateK[j] = detail::medianValue(lateK[j]);
        if (!twoK[j].empty())
        {
            double s = 0.0;
            for (const double z : twoK[j]) s += z;
            w.twoStageShareK[j] = {s / static_cast<double>(twoK[j].size()), static_cast<int>(twoK[j].size())};
        }
    }
    w.t60LeastSquares = detail::medianValue(leastSquares);
    w.highDecay = detail::medianValue(highDamping);
    w.forwardT60 = detail::medianValue(forward);
    w.kinkDepth = detail::medianValue(kinkT);
    for (std::size_t j = 0; j < 2; ++j)
    {
        w.forwardT60K[j] = detail::medianValue(forwardK[j]);
        w.kinkDepthK[j] = detail::medianValue(kinkK[j]);
    }
    for (std::size_t g = 0; g < 3; ++g) w.envelope[g] = detail::medianValue(envelope[g]);
    w.beatingCent = detail::medianValue(cent);
    w.depthDb = detail::medianValue(depth);
    w.depthSoft = detail::medianValue(depthSoft);
    w.depthLoud = detail::medianValue(depthLoud);
    w.direct = detail::medianValue(direct);

    // Brightness (V1 a): per channel the slope of (partial n − partial 1) over partial 1, then the median
    for (int n = 2; n <= 8; ++n)
    {
        std::vector<double> slopes;
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            std::vector<double> x, y;
            for (const auto& layer : measurements)
            {
                if (!layer[channel].detected) continue;
                const PartialBrief* t1 = layer[channel].partial(1);
                const PartialBrief* tn = layer[channel].partial(n);
                if (t1 == nullptr || tn == nullptr) continue;
                x.push_back(t1->startDb);
                y.push_back(tn->startDb - t1->startDb);
            }
            if (x.size() < 6) continue;
            const detail::StraightLines straightLines(x, y);
            slopes.push_back(straightLines.fitOver(0, x.size()).slope);
        }
        w.brightness.push_back(detail::medianValue(slopes));
    }

    // Level range: the level of the whole tone at the start, v16 against v1, median of the channels (partial 1 is hardly
    // measurable in the soft treble — finding S152: on the computed C8 it gave 110 dB instead of 51)
    if (measurements.size() == kLayers)
    {
        std::vector<double> extent;
        for (std::size_t channel = 0; channel < 2; ++channel)
            if (measurements.front()[channel].detected && measurements.back()[channel].detected)
                extent.push_back(measurements.back()[channel].levelDb - measurements.front()[channel].levelDb);
        w.levelRange = detail::medianValue(extent);
        w.thirdOctaveL = measurements[11][0].thirdOctaveDb;
        w.thirdOctaveR = measurements[11][1].thirdOctaveDb;
        std::map<int, std::vector<double>> per;
        for (const ChannelMeasurement& m : measurements.back())
            for (const Phantom& p : m.phantoms) per[p.n].push_back(p.distanceDb);
        for (auto& [n, values] : per)
            if (values.size() == 2) w.phantoms.emplace_back(n, 0.5 * (values[0] + values[1]));
    }
    return w;
}

void setRelativeLevels(std::vector<KeyValues>& values,
                               const std::vector<std::vector<std::array<ChannelMeasurement, 2>>>& measurements)
{
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        std::vector<std::vector<double>> distances(values.size());
        for (std::size_t e = 0; e < static_cast<std::size_t>(kLayers); ++e)
        {
            double sum = 0.0;
            int number = 0;
            for (const auto& key : measurements)
                if (e < key.size() && key[e][channel].detected)
                {
                    sum += key[e][channel].levelDb;
                    ++number;
                }
            if (number == 0) continue;
            const double mean = sum / number;
            for (std::size_t t = 0; t < measurements.size(); ++t)
                if (e < measurements[t].size() && measurements[t][e][channel].detected)
                    distances[t].push_back(measurements[t][e][channel].levelDb - mean);
        }
        for (std::size_t t = 0; t < values.size(); ++t)
            (channel == 0 ? values[t].levelL : values[t].levelR) = detail::medianValue(distances[t]);
    }
}

void writeLine(std::ostream& out, int midi, const char* size, const Value& w)
{
    out << midi << '\t' << size << '\t' << w.value << '\t' << w.count << '\n';
}

bool writeValues(const std::filesystem::path& filePath, const std::vector<KeyValues>& values, const char* header)
{
    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;
    out.precision(6);
    out << header;
    for (const KeyValues& w : values)
    {
        writeLine(out, w.midi, "B", w.b);
        writeLine(out, w.midi, "t60_frueh", w.t60Early);
        writeLine(out, w.midi, "t60_spaet", w.t60Late);
        writeLine(out, w.midi, "knick_s", w.kinkS);
        writeLine(out, w.midi, "zwei_stufen", w.twoStageShare);
        for (std::size_t j = 0; j < 2; ++j)
        {
            const std::string k = std::to_string(j + 2);
            writeLine(out, w.midi, ("t60_frueh_" + k).c_str(), w.t60EarlyK[j]);
            writeLine(out, w.midi, ("t60_spaet_" + k).c_str(), w.t60LateK[j]);
            writeLine(out, w.midi, ("zwei_stufen_" + k).c_str(), w.twoStageShareK[j]);
        }
        writeLine(out, w.midi, "t60_ausgleich", w.t60LeastSquares);
        writeLine(out, w.midi, "high_decay", w.highDecay);
        writeLine(out, w.midi, "schwebung_cent", w.beatingCent);
        writeLine(out, w.midi, "tiefe_db", w.depthDb);
        writeLine(out, w.midi, "tiefe_leise_db", w.depthSoft);
        writeLine(out, w.midi, "tiefe_laut_db", w.depthLoud);
        writeLine(out, w.midi, "vorwaerts_t60", w.forwardT60);
        writeLine(out, w.midi, "knick_tiefe_db", w.kinkDepth);
        for (std::size_t j = 0; j < 2; ++j)
        {
            const std::string k = std::to_string(j + 2);
            writeLine(out, w.midi, ("vorwaerts_t60_" + k).c_str(), w.forwardT60K[j]);
            writeLine(out, w.midi, ("knick_tiefe_db_" + k).c_str(), w.kinkDepthK[j]);
        }
        writeLine(out, w.midi, "huelle_20_s", w.envelope[0]);
        writeLine(out, w.midi, "huelle_30_s", w.envelope[1]);
        writeLine(out, w.midi, "huelle_40_s", w.envelope[2]);
        for (std::size_t i = 0; i < w.brightness.size(); ++i)
            writeLine(out, w.midi, ("helligkeit_" + std::to_string(i + 2)).c_str(), w.brightness[i]);
        writeLine(out, w.midi, "pegelumfang", w.levelRange);
        writeLine(out, w.midi, "pegel_links", w.levelL);
        writeLine(out, w.midi, "pegel_rechts", w.levelR);
        writeLine(out, w.midi, "direktschall", w.direct);
        for (const auto& [name, third] : {std::pair{"terz_links", &w.thirdOctaveL}, std::pair{"terz_rechts", &w.thirdOctaveR}})
        {
            out << w.midi << '\t' << name;
            for (const double v : *third) out << '\t' << v;
            out << '\n';
        }
        out << w.midi << "\tphantome";
        for (const auto& [n, db] : w.phantoms) out << '\t' << n << ':' << db;
        out << '\n';
    }
    return static_cast<bool>(out);
}

std::optional<SalamanderValues> readValues(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    SalamanderValues values;
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string> parts;
        std::stringstream s(line);
        std::string part;
        while (std::getline(s, part, '\t')) parts.push_back(part);
        if (parts.size() < 2) return std::nullopt;
        values[std::stoi(parts[0])][parts[1]] = std::vector<std::string>(parts.begin() + 2, parts.end());
    }
    return values;
}

std::vector<KeyValues> keyValuesFrom(const SalamanderValues& loaded)
{
    std::vector<KeyValues> list;
    for (const auto& [midi, rows] : loaded)
    {
        KeyValues w;
        w.midi = midi;
        const auto value = [&rows](const std::string& name) -> Value {
            const auto it = rows.find(name);
            if (it == rows.end() || it->second.size() < 2) return {};
            return {std::stod(it->second[0]), std::stoi(it->second[1])};
        };
        const auto numbers = [&rows](const std::string& name) {
            std::vector<double> z;
            if (const auto it = rows.find(name); it != rows.end())
                for (const std::string& s : it->second) z.push_back(std::stod(s));
            return z;
        };
        w.b = value("B");
        w.t60Early = value("t60_frueh");
        w.t60Late = value("t60_spaet");
        w.kinkS = value("knick_s");
        w.twoStageShare = value("zwei_stufen");
        for (std::size_t j = 0; j < 2; ++j)
        {
            const std::string k = std::to_string(j + 2);
            w.t60EarlyK[j] = value("t60_frueh_" + k);
            w.t60LateK[j] = value("t60_spaet_" + k);
            w.twoStageShareK[j] = value("zwei_stufen_" + k);
        }
        w.t60LeastSquares = value("t60_ausgleich");
        w.highDecay = value("high_decay");
        w.beatingCent = value("schwebung_cent");
        w.depthDb = value("tiefe_db");
        w.depthSoft = value("tiefe_leise_db");
        w.depthLoud = value("tiefe_laut_db");
        w.forwardT60 = value("vorwaerts_t60");
        w.kinkDepth = value("knick_tiefe_db");
        for (std::size_t j = 0; j < 2; ++j)
        {
            const std::string k = std::to_string(j + 2);
            w.forwardT60K[j] = value("vorwaerts_t60_" + k);
            w.kinkDepthK[j] = value("knick_tiefe_db_" + k);
        }
        w.envelope[0] = value("huelle_20_s");
        w.envelope[1] = value("huelle_30_s");
        w.envelope[2] = value("huelle_40_s");
        for (int n = 2; n <= 8; ++n) w.brightness.push_back(value("helligkeit_" + std::to_string(n)));
        w.levelRange = value("pegelumfang");
        w.levelL = value("pegel_links");
        w.levelR = value("pegel_rechts");
        w.direct = value("direktschall");
        w.thirdOctaveL = numbers("terz_links");
        w.thirdOctaveR = numbers("terz_rechts");
        if (const auto it = rows.find("phantome"); it != rows.end())
            for (const std::string& s : it->second)
                if (const auto colon = s.find(':'); colon != std::string::npos)
                    w.phantoms.emplace_back(std::stoi(s.substr(0, colon)), std::stod(s.substr(colon + 1)));
        list.push_back(std::move(w));
    }
    return list;
}

bool writeCurves(const std::filesystem::path& filePath, const CurveReference& reference)
{
    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;
    out << kCurvesHeader;
    for (const auto& [s, z] : reference)
    {
        if (!z.detected) continue;
        out << s.midi << '\t' << s.layer << '\t' << s.k << "\tschroeder\t" << z.rangeFrom << '\t' << z.rangeTo << '\t'
            << z.curve.firstPoint << '\t' << z.curve.validCount;
        out << std::fixed << std::setprecision(2);
        for (const double v : z.curve.db) out << '\t' << v;
        out << '\n' << std::defaultfloat << std::setprecision(4);
        out << s.midi << '\t' << s.layer << '\t' << s.k << "\tkovarianz";
        for (const double v : z.covariance.db2) out << '\t' << v;
        out << '\n' << std::defaultfloat;
    }
    return static_cast<bool>(out);
}

std::optional<CurveReference> readCurves(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    CurveReference reference;
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string> parts;
        std::stringstream s(line);
        std::string part;
        while (std::getline(s, part, '\t')) parts.push_back(part);
        if (parts.size() < 4) return std::nullopt;
        PartialCurves& z = reference[{std::stoi(parts[0]), std::stoi(parts[1]), std::stoi(parts[2])}];
        if (parts[3] == "schroeder")
        {
            if (parts.size() < 8) return std::nullopt;
            z.detected = true;
            z.rangeFrom = std::stoul(parts[4]);
            z.rangeTo = std::stoul(parts[5]);
            z.curve.gridS = 0.05;
            z.curve.firstPoint = std::stoul(parts[6]);
            z.curve.validCount = std::stoul(parts[7]);
            for (std::size_t i = 8; i < parts.size(); ++i) z.curve.db.push_back(std::stod(parts[i]));
        }
        else if (parts[3] == "kovarianz")
        {
            z.covariance.gridS = 0.02;
            for (std::size_t i = 4; i < parts.size(); ++i) z.covariance.db2.push_back(std::stod(parts[i]));
        }
        else
            return std::nullopt;
    }
    return reference;
}

const char* scaleName(Scale s)
{
    switch (s)
    {
    case Scale::Factor: return "faktor";
    case Scale::Decibel: return "db";
    case Scale::Cent: return "cent";
    }
    return "?";
}

std::optional<Scale> scaleFrom(const std::string& name)
{
    if (name == "faktor") return Scale::Factor;
    if (name == "db") return Scale::Decibel;
    if (name == "cent") return Scale::Cent;
    return std::nullopt;
}

double distanceIn(Scale s, double a, double b)
{
    return s == Scale::Factor ? std::abs(std::log(a / b)) : std::abs(a - b);
}

double meanIn(Scale s, double a, double b)
{
    return s == Scale::Factor ? std::sqrt(a * b) : 0.5 * (a + b);
}

namespace detail
{

std::optional<double> forwardT60Of(const ChannelMeasurement& m, int k)
{
    const PartialBrief* t = m.partial(k);
    return t != nullptr && t->forward.detected && t->forward.t60 > 0.0 ? std::optional<double>(t->forward.t60) : std::nullopt;
}

std::optional<double> kinkDepthOf(const ChannelMeasurement& m, int k)
{
    const PartialBrief* t = m.partial(k);
    return t != nullptr && t->forward.kinkDetected ? std::optional<double>(t->forward.kinkDepthDb) : std::nullopt;
}

std::optional<double> t60LateOf(const ChannelMeasurement& m, int k)
{
    const PartialBrief* t = m.partial(k);
    return t != nullptr && t->decay.detected && t->decay.twoStage && t->decay.t60Late > 0.0
               ? std::optional<double>(t->decay.t60Late)
               : std::nullopt;
}

std::optional<double> beatingCentOf(const ChannelMeasurement& m, int k)
{
    const PartialBrief* t = m.partial(k);
    return t != nullptr && t->beating.detected && t->frequency > 0.0
               ? std::optional<double>(1200.0 * std::log2(1.0 + t->beating.frequency / t->frequency))
               : std::nullopt;
}

std::optional<double> depthOf(const ChannelMeasurement& m, int k)
{
    const PartialBrief* t = m.partial(k);
    return t != nullptr && t->beating.detected ? std::optional<double>(t->beating.dipDb) : std::nullopt;
}

std::optional<double> envelopeOf(const ChannelMeasurement& m, int g)
{
    const double s = m.envelopeS[static_cast<std::size_t>(g)];
    return s > 0.0 ? std::optional<double>(s) : std::nullopt;
}
}  // namespace detail

std::vector<FitQuantity> fitQuantities()
{
    std::vector<FitQuantity> g;
    for (int k = 1; k <= kCurvePartials; ++k)
    {
        const std::string n = k == 1 ? "" : "_" + std::to_string(k);
        g.push_back({"vorwaerts_t60" + n, Scale::Factor, &detail::forwardT60Of, k});
        g.push_back({"knick_tiefe_db" + n, Scale::Decibel, &detail::kinkDepthOf, k});
        g.push_back({"t60_spaet" + n, Scale::Factor, &detail::t60LateOf, k});
        g.push_back({"schwebung_cent_" + std::to_string(k), Scale::Cent, &detail::beatingCentOf, k});
        g.push_back({"tiefe_db_" + std::to_string(k), Scale::Decibel, &detail::depthOf, k});
    }
    for (int i = 0; i < 3; ++i) g.push_back({"huelle_" + std::to_string(20 + 10 * i) + "_s", Scale::Factor, &detail::envelopeOf, i});
    return g;
}

Tolerance toleranceFrom(Scale scale, const std::vector<LayerValues>& layers)
{
    std::vector<double> layerDistance;
    std::vector<double> channelDistance;
    for (std::size_t i = 0; i < layers.size(); ++i)
    {
        if (i + 1 < layers.size() && layers[i].mean && layers[i + 1].mean)
            layerDistance.push_back(distanceIn(scale, *layers[i].mean, *layers[i + 1].mean));
        if (layers[i].channels[0] && layers[i].channels[1])
            channelDistance.push_back(distanceIn(scale, *layers[i].channels[0], *layers[i].channels[1]));
    }
    Tolerance tol;
    tol.scale = scale;
    tol.layerPairs = static_cast<int>(layerDistance.size());
    tol.channelPairs = static_cast<int>(channelDistance.size());
    if (!layerDistance.empty()) tol.layers = detail::median(std::move(layerDistance));
    if (!channelDistance.empty()) tol.channels = detail::median(std::move(channelDistance));
    return tol;
}

Value targetFrom(const std::vector<LayerValues>& layers)
{
    std::vector<double> w;
    for (const LayerValues& e : layers)
        if (e.mean) w.push_back(*e.mean);
    return detail::medianValue(std::move(w));
}

std::vector<QuantityPerLayer> detectionQuantities(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                                      const std::vector<std::array<ChannelMeasurement, 2>>& perChannel)
{
    std::vector<QuantityPerLayer> all;
    for (const FitQuantity& g : fitQuantities())
    {
        QuantityPerLayer per{g.name, g.scale, {}};
        for (std::size_t e = static_cast<std::size_t>(kCurvesFromLayer) - 1; e < measurements.size(); ++e)
        {
            LayerValues w;
            const std::optional<double> l = measurements[e][0].detected ? g.value(measurements[e][0], g.k) : std::nullopt;
            const std::optional<double> r = measurements[e][1].detected ? g.value(measurements[e][1], g.k) : std::nullopt;
            if (l && r) w.mean = meanIn(g.scale, *l, *r);
            else if (l || r) w.mean = l ? *l : *r;
            const auto& k = e < perChannel.size() ? perChannel[e] : measurements[e];
            w.channels[0] = k[0].detected ? g.value(k[0], g.k) : std::nullopt;
            w.channels[1] = k[1].detected ? g.value(k[1], g.k) : std::nullopt;
            per.layers.push_back(w);
        }
        all.push_back(std::move(per));
    }
    return all;
}

KeyTolerances tolerances(const std::vector<QuantityPerLayer>& quantities)
{
    KeyTolerances t;
    for (const QuantityPerLayer& g : quantities)
        if (const Tolerance tol = toleranceFrom(g.scale, g.layers); tol.isMeasured()) t[g.name] = tol;
    return t;
}

KeyTolerances tolerances(const std::vector<std::array<ChannelMeasurement, 2>>& measurements,
                                   const std::vector<std::array<ChannelMeasurement, 2>>& perChannel)
{
    return tolerances(detectionQuantities(measurements, perChannel));
}

KeyTargets targets(const std::vector<QuantityPerLayer>& quantities)
{
    KeyTargets z;
    for (const QuantityPerLayer& g : quantities)
    {
        const Value target = targetFrom(g.layers);
        const Tolerance tol = toleranceFrom(g.scale, g.layers);
        if (target.count > 0 && tol.isMeasured()) z[g.name] = {g.scale, target, tol};
    }
    return z;
}

bool writeTargets(const std::filesystem::path& filePath, const Targets& targets)
{
    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;
    out.precision(6);
    out << kTargetHeader;
    for (const auto& [midi, per] : targets)
        for (const auto& [name, z] : per)
            if (z.target.count > 0 && z.tolerance.isMeasured())
                out << midi << '\t' << name << '\t' << scaleName(z.scale) << '\t' << z.target.value << '\t' << z.target.count << '\t'
                    << z.tolerance.value() << '\t' << z.tolerance.layers << '\t' << z.tolerance.channels << '\t' << z.tolerance.layerPairs << '\t'
                    << z.tolerance.channelPairs << '\n';
    return static_cast<bool>(out);
}

std::optional<Targets> readTargets(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    Targets all;
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string> parts;
        std::stringstream s(line);
        std::string part;
        while (std::getline(s, part, '\t')) parts.push_back(part);
        if (parts.size() != 10) return std::nullopt;
        const std::optional<Scale> scale = scaleFrom(parts[2]);
        if (!scale) return std::nullopt;
        TargetQuantity z;
        z.scale = *scale;
        z.target = {std::stod(parts[3]), std::stoi(parts[4])};
        z.tolerance.scale = *scale;
        z.tolerance.layers = std::stod(parts[6]);
        z.tolerance.channels = std::stod(parts[7]);
        z.tolerance.layerPairs = std::stoi(parts[8]);
        z.tolerance.channelPairs = std::stoi(parts[9]);
        all[std::stoi(parts[0])][parts[1]] = z;
    }
    return all;
}

FloorComparison compareFloor(const std::vector<int>& keys, const std::vector<std::vector<double>>& a,
                                      const std::vector<std::vector<double>>& b, double rangeDb)
{
    const std::vector<double> centers = thirdOctaveCenters();
    const auto loudest = [](const std::vector<std::vector<double>>& x, std::size_t t) {
        return t < x.size() && !x[t].empty() ? *std::max_element(x[t].begin(), x[t].end()) : 0.0;
    };
    const auto valid = [&](std::size_t t, std::size_t band) {
        return t < a.size() && t < b.size() && band < a[t].size() && band < b[t].size() &&
               centers[band] >= 0.8 * keyFrequency(keys[t]) && a[t][band] >= loudest(a, t) - rangeDb &&
               b[t][band] >= loudest(b, t) - rangeDb;
    };
    FloorComparison v;
    v.meanDb.assign(centers.size(), -300.0);
    for (std::size_t band = 0; band < centers.size(); ++band)
    {
        double sum = 0.0;
        int number = 0;
        for (std::size_t t = 0; t < keys.size(); ++t)
            if (valid(t, band))
            {
                sum += a[t][band] - b[t][band];
                ++number;
            }
        if (number > 0) v.meanDb[band] = sum / number;
    }
    for (std::size_t t = 0; t < keys.size(); ++t)
    {
        double sum = 0.0;
        int number = 0;
        for (std::size_t band = 0; band < centers.size(); ++band)
            if (valid(t, band))
            {
                const double d = a[t][band] - b[t][band] - v.meanDb[band];
                sum += d * d;
                ++number;
            }
        v.deviationDb.push_back(number > 0 ? std::sqrt(sum / number) : 0.0);
    }
    return v;
}

}  // namespace lumi::measure
