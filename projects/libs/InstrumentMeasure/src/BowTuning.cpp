/**
 * @file BowTuning.cpp
 * @brief Measuring and tuning at the core `bowedString` (derivation in the header)
 */
#include "InstrumentMeasure/BowTuning.hpp"

#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentModels/bow/BowCore.hpp"

#include "AudioCore/Loudness.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <optional>
#include <span>
#include <utility>

namespace lumi::measure
{

using namespace core_models;
using bow::BowPoint;
using bow::kStrengths;

namespace
{
constexpr double kAccelerations[] = {0.5, 0.7, 1.0, 1.4, 2.0, 2.8, 4.0, 5.6, 8.0, 11.0};
constexpr int kForces = 14;  ///< steps of √2 below the greatest force

double hzOf(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

double middleOf(std::vector<double> v)
{
    const auto m = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
    std::nth_element(v.begin(), m, v.end());
    return *m;
}
}  // namespace

double longestAttack(double hz) { return std::max(0.09, 18.0 / hz); }

double oneSlipPerPeriod(const std::vector<double>& slips, double hz, double from, double to)
{
    double good = 0.0;
    for (std::size_t i = 1; i < slips.size(); ++i)
    {
        const double d = slips[i] - slips[i - 1];
        if (slips[i - 1] >= from && slips[i] <= to && std::abs(d * hz - 1.0) < 0.12) good += d;
    }
    return good / (to - from);
}

double timeToPitch(const std::vector<double>& force, double rate, double hz, double heldFrom)
{
    // without the slow part of the bridge force: minus the mean over two periods
    const auto n = force.size(), w = static_cast<std::size_t>(2.0 * rate / hz);
    if (n < 4 * w) return -1.0;
    std::vector<double> x(n - w);
    double sum = 0.0;
    for (std::size_t i = 0; i < w; ++i) sum += force[i];
    for (std::size_t i = 0; i + w < n; ++i)
    {
        x[i] = force[i + w / 2] - sum / static_cast<double>(w);
        sum += force[i + w] - force[i];
    }
    const auto r = static_cast<std::size_t>(std::max(0.01 * rate, 2.0 * rate / hz)), h = static_cast<std::size_t>(0.002 * rate);
    std::vector<double> p;
    for (std::size_t i = 0; i + r < x.size(); i += h)
    {
        double s = 0.0;
        for (std::size_t j = 0; j < r; ++j) s += x[i + j] * x[i + j];
        p.push_back(10.0 * std::log10(s / static_cast<double>(r) + 1e-20));
    }
    if (p.empty()) return -1.0;
    const std::size_t steady = std::min(p.size() - 1, static_cast<std::size_t>(heldFrom * rate) / h);
    const double threshold = middleOf(std::vector<double>(p.begin() + static_cast<std::ptrdiff_t>(steady), p.end())) - 30.0;
    std::size_t on = 0;
    while (on < p.size() && p[on] <= threshold) ++on;
    if (on == p.size()) return -1.0;
    const std::size_t a = on * h, b = std::min(x.size(), a + static_cast<std::size_t>((3.0 * longestAttack(hz) + 0.05) * rate));
    // 60 samples per period are enough for 50 cents
    const auto step = static_cast<std::size_t>(std::clamp(rate / (60.0 * hz), 1.0, 8.0));
    std::vector<double> low;
    for (std::size_t i = a; i + step <= b; i += step)
    {
        double s = 0.0;
        for (std::size_t j = 0; j < step; ++j) s += x[i + j];
        low.push_back(s / static_cast<double>(step));
    }
    const auto track = pitch(std::span<const double>(low), static_cast<int>(rate) / static_cast<int>(step), 0.45 * hz, 2.3 * hz, std::max(0.02, 1.5 / hz), 0.002);
    int run = 0;
    for (std::size_t q = 0; q < track.hz.size(); ++q)
    {
        run = track.hz[q] > 0.0 && std::abs(1200.0 * std::log2(track.hz[q] / hz)) < 50.0 ? run + 1 : 0;
        if (run == 13) return (static_cast<double>(q) - 12.0) * 0.002;
    }
    return -1.0;
}

BowingMeasurement measureBowing(const bow::BowPerformance& performance, const std::shared_ptr<const bow::SteadyFriction>& steady, const BowingTest& test,
                                const std::vector<bow::BodyMode>& body)
{
    const bow::InstrumentString& s = performance.strings[static_cast<std::size_t>(test.string)];
    const double rate = bow::kBowRate, hz = hzOf(test.note), dt = 1.0 / rate;
    const auto n = static_cast<std::size_t>(test.seconds * rate), from = n / 2;
    bow::Bowing bowing(s, performance.finger, performance.friction, steady, bow::lengthFor(s, hz), test.point.distance, rate, body, test.muteMass);
    bow::SlipCounter counter;
    std::vector<double> force(n), slips;
    // `one` counts the good gaps from `from` on: once more than a tenth of that time has gone to others it cannot be reached
    const double most = 0.1 * static_cast<double>(n - from) * dt + 2.4 / hz;
    double good = 0.0, begin = -1.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double t = static_cast<double>(i) * dt, since = t - static_cast<double>(from) * dt;
        if (since > good + most) return {};
        const double v = std::min(test.point.speed, test.point.acceleration * t);
        force[i] = bowing.step(v, test.point.force);
        if (!counter.step(bowing.relative(), v, test.point.speed)) continue;
        slips.push_back(t);
        if (since < 0.0) continue;
        if (begin >= 0.0 && std::abs((t - begin) * hz - 1.0) < 0.12) good += t - begin;
        begin = t;
    }
    BowingMeasurement m;
    m.one = oneSlipPerPeriod(slips, hz, static_cast<double>(from) * dt, test.seconds);
    if (m.one <= 0.9) return m;  // nothing below matters then
    const std::span<const double> held(force.data() + from, n - from);
    double mean = 0.0, square = 0.0;
    for (const double x : held) mean += x;
    mean /= static_cast<double>(held.size());
    for (const double x : held) square += (x - mean) * (x - mean);
    const double ideal = std::sqrt(s.values.tension * s.values.mass) * test.point.speed / test.point.distance / std::sqrt(12.0);
    m.level = 10.0 * std::log10(square / static_cast<double>(held.size()) / (ideal * ideal) + 1e-20);
    // the envelope of the fundamental: heterodyne, Hann over four periods
    const auto w = static_cast<std::size_t>(4.0 * rate / hz);
    double lo = 1e30, hi = 0.0;
    for (std::size_t a = 0; a + w < held.size(); a += std::max<std::size_t>(96, w / 8))
    {
        std::complex<double> z = 0.0;
        for (std::size_t i = 0; i < w; i += 2)
        {
            const double h = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * (static_cast<double>(i) + 0.5) / static_cast<double>(w));
            z += h * held[a + i] * std::polar(1.0, -2.0 * std::numbers::pi * hz * static_cast<double>(a + i) * dt);
        }
        lo = std::min(lo, std::abs(z)), hi = std::max(hi, std::abs(z));
    }
    if (hi > 0.0) m.depth = (hi - lo) / (hi + lo);
    if (test.attack) m.tone = timeToPitch(force, rate, hz, static_cast<double>(from) * dt);
    audio::LoudnessMeasurement loudness(static_cast<int>(rate));
    std::vector<float> stereo;
    stereo.reserve(2 * held.size());
    for (const double x : held) stereo.insert(stereo.end(), 2, static_cast<float>(x - mean));
    loudness.feed(stereo.data(), stereo.size() / 2);
    m.lufs = loudness.result().momentaryMaxLufs;
    return m;
}

namespace
{
struct Found
{
    BowPoint point;
    std::size_t distance = 0;  ///< index into the distances to try
    bool holds = false, speaks = false, joined = false;
};

class KeyTuner
{
public:
    KeyTuner(const bow::BowPerformance& p, const std::shared_ptr<const bow::SteadyFriction>& steady, int string, int note, const Bridge* bridge, BowWay way)
        : m_p(p), m_steady(steady), m_string(string), m_note(note), m_hz(hzOf(note)),
          m_body(bow::bodyAt(bridge, p.strings[static_cast<std::size_t>(string)].openKey)), m_muteMass(way.muted ? p.muteMass : 0.0)
    {
        if (way.tasto)
        {
            m_distances = {p.tasto};
            return;
        }
        // the distances to try: those of the way and two beyond it
        for (std::size_t i = kStrengths; i-- > 0;) m_distances.push_back(p.distance[i]);
        m_distances.push_back(p.distance[0] * 7.5 / 6.5);
        m_distances.push_back(p.distance[0] * 7.5 / 5.5);
    }

    /// The point for the strength `ratio` = v / β, from the distance `first` (index into `distances()`) outwards: the first
    /// that holds, speaks and is joined to `louder` (nullptr = none) by a point halfway that speaks as well; otherwise the
    /// first that speaks, otherwise the first that holds.
    Found find(double ratio, std::size_t strength, std::size_t first, const BowPoint* louder)
    {
        // from the wanted force over the least one (BO22 a) towards the double, in steps of at most √2
        const double wanted = m_p.forceOverLeast[strength], octaves = std::log2(2.0 / wanted);
        const int steps = static_cast<int>(std::ceil(std::abs(octaves) / 0.5 - 1e-9));
        Found best;
        for (std::size_t d = std::min(first, m_distances.size() - 1); d < m_distances.size(); ++d)
        {
            BowPoint point;
            point.distance = m_distances[d];
            point.speed = ratio * point.distance;
            if (point.speed > m_p.speedLimit) break;
            const Least least = findForce(point);
            if (least.force <= 0.0) continue;
            double before = 0.0;
            for (int i = 0; i <= steps; ++i)
            {
                const double over = wanted * std::exp2(steps == 0 ? 0.0 : octaves * i / steps);
                point.force = std::min(least.force * (least.atLimit ? std::min(over, m_p.forceOverLeastAtLimit) : over), m_p.forceLimit);
                if (point.force == before) continue;
                before = point.force;
                Found f{point, d, true, false, false};
                f.speaks = findAcceleration(f.point);
                f.joined = f.speaks && (louder == nullptr || joins(f.point, *louder));
                if (f.joined) return f;
                if (!best.holds || (f.speaks && !best.speaks)) best = f;
            }
        }
        return best;
    }

    BowingMeasurement measure(const BowPoint& point, double seconds, bool attack)
    {
        checkCancel();
        return measureBowing(m_p, m_steady, {m_string, m_note, point, seconds, attack, m_muteMass}, m_body);
    }
    [[nodiscard]] double holdTime() const { return std::clamp(150.0 / m_hz, 1.0, 3.0); }

private:
    bool joins(const BowPoint& a, const BowPoint& b)
    {
        const auto middle = [](double x, double y) { return std::sqrt(x * y); };
        const BowPoint p{middle(a.distance, b.distance), middle(a.speed, b.speed), middle(a.force, b.force), middle(a.acceleration, b.acceleration)};
        return measure(p, std::clamp(p.speed / p.acceleration + 0.1 + 36.0 / m_hz, 0.4, 2.0), true).speaks(m_hz);
    }

    struct Least
    {
        double force = 0.0;    ///< the least force of a Helmholtz motion, 0 = none
        bool atLimit = false;  ///< only the two greatest forces hold
    };
    Least findForce(BowPoint point)
    {
        point.acceleration = 1.0;
        int run = 0;
        for (int k = kForces - 1; k >= 0; --k)
        {
            point.force = m_p.forceLimit * std::exp2(-0.5 * k);
            run = measure(point, holdTime(), false).holds() ? run + 1 : 0;
            if (run < 3) continue;
            // the least force is two steps of √2 below this one
            return {0.5 * point.force, false};
        }
        if (run == 2)
        {
            // at the limit one step of √2 has to do
            return {m_p.forceLimit * std::exp2(-0.5), true};
        }
        return {};
    }

    bool findAcceleration(BowPoint& point)
    {
        constexpr int n = static_cast<int>(std::size(kAccelerations));
        bool good[n] = {};
        for (int i = 0; i < n; ++i)
        {
            BowPoint p = point;
            p.acceleration = kAccelerations[i];
            const double ramp = p.speed / p.acceleration;
            if (ramp > m_p.longestRamp) continue;
            const double seconds = std::clamp(ramp + 0.1 + 36.0 / m_hz, 0.4, 2.0);
            good[i] = true;
            for (const double f : {1.0, 0.9, 1.1})
            {
                p.force = point.force * f;
                if (good[i]) good[i] = measure(p, seconds, true).speaks(m_hz);
            }
        }
        int best = -1;
        double bestScore = 0.0;
        for (int from = 0; from < n; ++from)
        {
            if (!good[from] || (from > 0 && good[from - 1])) continue;
            int to = from;
            while (to + 1 < n && good[to + 1]) ++to;
            for (const int middle : {(from + to) / 2, (from + to + 1) / 2})
            {
                const double off = std::abs(std::log(point.speed / kAccelerations[middle] / 0.15));
                const double score = (to - from + 1) - 0.1 * off;
                if (best < 0 || score > bestScore) best = middle, bestScore = score;
            }
        }
        if (best >= 0)
        {
            point.acceleration = kAccelerations[best];
            return true;
        }
        point.acceleration = std::clamp(point.speed / 0.15, kAccelerations[0], kAccelerations[n - 1]);
        return false;
    }

    const bow::BowPerformance& m_p;
    std::shared_ptr<const bow::SteadyFriction> m_steady;
    int m_string, m_note;
    double m_hz;
    std::vector<bow::BodyMode> m_body;
    double m_muteMass;
    std::vector<double> m_distances;
};
}  // namespace

TunedKey tuneBowKey(const bow::BowPerformance& asked, const std::shared_ptr<const bow::SteadyFriction>& steady, int string, int note, const Bridge* bridge, BowWay way)
{
    bow::BowPerformance performance = asked;
    if (way.tasto || way.muted)
    {
        if (static_cast<std::size_t>(string) < asked.path.size()) performance.loudest = valueAtNote(asked.path[static_cast<std::size_t>(string)].loudest, note, Scale::Logarithmic);
        if (way.tasto)
        {
            const double factor = std::pow(10.0, -asked.tastoSofter / 20.0);
            performance.loudest *= factor;
            performance.softest *= factor;
            performance.distance.fill(asked.tasto);
        }
    }
    KeyTuner tuner(performance, steady, string, note, bridge, way);
    TunedKey t;
    t.string = string;
    t.note = note;
    constexpr std::size_t kFf = kStrengths - 1;
    // BO20 a: the greatest strength that holds and speaks — and from which the way down to pp has no gap
    std::array<Found, kStrengths> best;
    int fewest = 1000;
    for (double ratio = performance.loudest; ratio > 2.0 * performance.softest && fewest > 0; ratio /= 1.1615)
    {
        std::array<Found, kStrengths> w;
        w[kFf] = tuner.find(ratio, kFf, 0, nullptr);
        if (!w[kFf].holds) continue;
        int missing = w[kFf].speaks ? 0 : 3;
        for (std::size_t k = kFf; k-- > 0 && missing < fewest;)
        {
            const double r = performance.softest * std::pow(ratio / performance.softest, static_cast<double>(k) / kFf);
            // louder is never farther from the bridge
            w[k] = tuner.find(r, k, std::max(kFf - k, w[k + 1].distance), &w[k + 1].point);
            missing += w[k].joined ? 0 : w[k].speaks ? 1 : w[k].holds ? 2 : 3;
            if (w[k].holds) continue;
            w[k].distance = w[k + 1].distance;
            w[k].point = w[k + 1].point;
            w[k].point.speed = r * w[k].point.distance;
            w[k].point.force *= w[k].point.speed / w[k + 1].point.speed;
        }
        if (missing >= fewest) continue;
        fewest = missing;
        best = w;
        t.loudest = ratio;
    }
    if (t.loudest <= 0.0)
    {
        // nothing holds: the middle of the way, so that the key sounds at all
        t.loudest = 2.0 * performance.softest;
        for (std::size_t k = 0; k < kStrengths; ++k)
            best[k].point = {performance.distance[0], performance.distance[0] * performance.softest * std::exp2(static_cast<double>(k) / kFf), 0.5 * performance.forceLimit, 2.0};
    }
    double before = 0.0;
    for (std::size_t k = kStrengths; k-- > 0;)
    {
        t.point[k] = best[k].point;
        t.holds[k] = best[k].holds;
        t.speaks[k] = best[k].speaks;
        t.joined[k] = k == kFf || best[k].joined;
        const double lufs = tuner.measure(t.point[k], tuner.holdTime(), false).lufs;
        if (k == kFf) before = lufs;
        // a strength that did not sound gives no level: the way says how much softer it should be
        const double expected = -20.0 * std::log10(t.loudest / performance.softest) * static_cast<double>(kFf - k) / kFf;
        t.level[k] = lufs > -150.0 && before > -150.0 ? lufs - before : expected;
        if (k < kFf) t.level[k] = std::min(t.level[k], t.level[k + 1] - 0.1);
    }
    return t;
}

namespace
{
/// Every `step`-th key of every string and its highest one.
std::vector<std::pair<int, int>> placesOf(const bow::BowPerformance& performance, int step)
{
    std::vector<std::pair<int, int>> places;
    for (std::size_t s = 0; s < performance.strings.size(); ++s)
    {
        const bow::InstrumentString& x = performance.strings[s];
        for (int k = 0; k < x.highest; k += step) places.emplace_back(static_cast<int>(s), x.openKey + k);
        places.emplace_back(static_cast<int>(s), x.openKey + x.highest);
    }
    return places;
}
}  // namespace

std::vector<TunedKey> tuneBowKeys(const bow::BowPerformance& performance, const Bridge* bridge, int step, BowWay way)
{
    const auto steady = std::make_shared<const bow::SteadyFriction>(performance.friction);
    const auto places = placesOf(performance, step);
    std::vector<TunedKey> keys(places.size());
    parallelCancellable(places.size(), [&](std::size_t i) { keys[i] = tuneBowKey(performance, steady, places[i].first, places[i].second, bridge, way); });
    return keys;
}

std::vector<bow::StringPath> pathsFrom(const std::vector<TunedKey>& keys, std::size_t strings)
{
    std::vector<bow::StringPath> paths(strings);
    for (const TunedKey& t : keys)
    {
        bow::StringPath& p = paths[static_cast<std::size_t>(t.string)];
        const auto add = [&](Curve& c, double v) {
            c.points.push_back({t.note, v});
            c.evidenceLevel = EvidenceLevel::Calculation;
        };
        add(p.loudest, t.loudest);
        for (std::size_t k = 0; k < kStrengths; ++k)
        {
            add(p.distance[k], t.point[k].distance);
            add(p.force[k], t.point[k].force);
            add(p.acceleration[k], t.point[k].acceleration);
            if (k + 1 < kStrengths) add(p.level[k], t.level[k]);
        }
    }
    return paths;
}

SpiccatoMeasurement measureSpiccato(const bow::BowPerformance& performance, const std::shared_ptr<const bow::SteadyFriction>& steady, int string, int note,
                                    const SpiccatoPoint& point, double levelDb, const std::vector<bow::BodyMode>& body)
{
    checkCancel();
    const double contact = performance.spiccatoTime * performance.spiccatoContact, seconds = contact + 0.1;
    bow::BowStroke stroke;
    stroke.note = note;
    stroke.string = string;
    stroke.hz = hzOf(note);
    stroke.hold = static_cast<Frames>(seconds * stroke.rate);
    stroke.path = bow::keyPath(performance, string, note);
    stroke.start = {0.5, 1.0};
    stroke.style = BowStyle::Spiccato;
    stroke.levelDb = levelDb;
    stroke.spiccatoSpeed = point.speed;
    stroke.spiccatoForce = point.force;
    stroke.spiccatoLag = point.lag;
    bow::BowRun run(performance, steady, stroke, body);
    std::vector<float> stereo;
    stereo.reserve(static_cast<std::size_t>(0.9 * stroke.rate));
    for (Frames i = 0; i < stroke.hold; ++i) stereo.insert(stereo.end(), 2, static_cast<float>(run.next()));
    stereo.resize(std::max(stereo.size(), static_cast<std::size_t>(0.9 * stroke.rate)), 0.0f);
    SpiccatoMeasurement m;
    m.one = oneSlipPerPeriod(run.slips(), stroke.hz, 0.0, contact);
    m.slips = static_cast<double>(run.slips().size()) / (contact * stroke.hz);
    audio::LoudnessMeasurement loudness(static_cast<int>(stroke.rate));
    loudness.feed(stereo.data(), stereo.size() / 2);
    m.lufs = loudness.result().momentaryMaxLufs;
    return m;
}

TunedSpiccato tuneSpiccatoKey(const bow::BowPerformance& performance, const std::shared_ptr<const bow::SteadyFriction>& steady, int string, int note, const Bridge* bridge)
{
    const auto body = bow::bodyAt(bridge, performance.strings[static_cast<std::size_t>(string)].openKey);
    const double hz = hzOf(note);
    const bow::KeyPath path = bow::keyPath(performance, string, note);
    const double wanted = measureBowing(performance, steady, {string, note, path.at(1.0), std::clamp(150.0 / hz, 1.0, 3.0), false, 0.0}, body).lufs - performance.spiccatoSofter;
    const auto measure = [&](const SpiccatoPoint& p, double db) { return measureSpiccato(performance, steady, string, note, p, db, body); };
    struct Candidate
    {
        SpiccatoPoint point;
        double score, one, worst, lufs, soft = 0.0, softer = 0.0;
    };
    std::vector<Candidate> all;
    for (int i = 0; i < 12; ++i)
        for (const double lag : {40.0, 55.0, 70.0, 85.0, 100.0, 115.0, 130.0, 145.0})
        {
            const double ratio = 0.7 * std::exp2(0.5 * i);  // N per m/s
            const double fastest = std::min(performance.speedLimit, performance.forceLimit / ratio);
            SpiccatoPoint p{std::min(0.4, fastest), std::min(0.4, fastest) * ratio, lag};
            SpiccatoMeasurement m = measure(p, 0.0);
            for (int again = 0; again < 2 && wanted > -150.0 && m.lufs > -150.0 && std::abs(m.lufs - wanted) > 0.5; ++again)
            {
                const double speed = std::clamp(p.speed * std::pow(10.0, (wanted - m.lufs) / 20.0), 0.02, fastest);
                p = {speed, speed * ratio, lag};
                m = measure(p, 0.0);
            }
            all.push_back({p, m.one, m.one, 0.0, m.lufs});
        }
    // equally clean ones: the louder miss counts less than a dirty motion, but it counts
    const auto off = [&](const Candidate& c) { return wanted > -150.0 ? std::abs(c.lufs - wanted) : 0.0; };
    for (Candidate& c : all) c.score -= 0.02 * off(c);
    std::stable_sort(all.begin(), all.end(), [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
    all.resize(12);
    for (Candidate& c : all)
    {
        c.soft = measure(c.point, -8.0).one, c.softer = measure(c.point, -16.0).one;
        c.worst = std::min({c.one, c.soft, c.softer});
        double sum = c.one + c.soft + c.softer;
        for (const double f : {0.85, 1.18}) sum += measure({c.point.speed, std::min(c.point.force * f, performance.forceLimit), c.point.lag}, 0.0).one;
        c.score = 0.5 * (c.worst + sum / 5.0) - 0.02 * off(c);
    }
    const Candidate& best = *std::max_element(all.begin(), all.end(), [](const Candidate& a, const Candidate& b) { return a.score < b.score; });
    return {string, note, best.point, best.one, best.soft, best.softer, best.worst, best.lufs - wanted};
}

std::vector<TunedSpiccato> tuneSpiccatoKeys(const bow::BowPerformance& performance, const Bridge* bridge, int step)
{
    const auto steady = std::make_shared<const bow::SteadyFriction>(performance.friction);
    const auto places = placesOf(performance, step);
    std::vector<TunedSpiccato> keys(places.size());
    parallelCancellable(places.size(), [&](std::size_t i) { keys[i] = tuneSpiccatoKey(performance, steady, places[i].first, places[i].second, bridge); });
    return keys;
}

std::vector<bow::SpiccatoPath> spiccatoFrom(const std::vector<TunedSpiccato>& keys, std::size_t strings)
{
    std::vector<bow::SpiccatoPath> paths(strings);
    for (const TunedSpiccato& t : keys)
    {
        bow::SpiccatoPath& p = paths[static_cast<std::size_t>(t.string)];
        for (const auto& [curve, value] : {std::pair{&p.speed, t.point.speed}, {&p.force, t.point.force}, {&p.lag, t.point.lag}})
        {
            curve->points.push_back({t.note, value});
            curve->evidenceLevel = EvidenceLevel::Calculation;
        }
    }
    return paths;
}

Tuner bowTuner()
{
    Tuner t;
    t.core = std::string(bow::kCoreName);
    t.tuneAtBridge = [](const Factory&, const Values& values, const std::vector<std::string>& names, const Bridge* bridge) {
        TunedValues v;
        bow::BowPerformance p = bow::performanceFrom(values);
        // tuned with another body than the values name, the list would look fresh and be wrong
        if (p.bodyChecksum != bow::bodyChecksum(p, bridge)) return v;
        // the ordinary way first, the others start from it
        const struct
        {
            std::string_view name;
            std::vector<bow::StringPath>& path;
            BowWay way;
        } ways[] = {{bow::kBowPath, p.path, {}},
                    {bow::kBowPathTasto, p.pathTasto, {true, false}},
                    {bow::kBowPathMuted, p.pathMuted, {false, true}},
                    {bow::kBowPathTastoMuted, p.pathTastoMuted, {true, true}}};
        for (const auto& w : ways)
        {
            if (std::find(names.begin(), names.end(), w.name) == names.end()) continue;
            w.path = pathsFrom(tuneBowKeys(p, bridge, 1, w.way), p.strings.size());
            v.emplace_back(std::string(w.name), *bow::valuesFrom(p).find(w.name));
        }
        if (std::find(names.begin(), names.end(), bow::kBowSpiccato) != names.end())
        {
            p.spiccato = spiccatoFrom(tuneSpiccatoKeys(p, bridge), p.strings.size());
            v.emplace_back(std::string(bow::kBowSpiccato), *bow::valuesFrom(p).find(bow::kBowSpiccato));
        }
        return v;
    };
    return t;
}

}  // namespace lumi::measure
