/**
 * @file AirJet.cpp
 * @brief Class 9: the jet across the mouth and its time step with the tube (derivation in the header)
 */
#include "InstrumentModels/woodwind/AirJet.hpp"

#include "InstrumentModels/common/DotProduct.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/FlutePipe.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <utility>

namespace lumi::core_models::woodwind
{

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr double kBickley = 0.4;  // half width of the jet where it leaves, per height
constexpr double kDisturbance = 1e-4;  // of the half width

// the grid of the responses: 2 % in the delay, 3 % in the width per way
constexpr double kLeastDelayS = 5e-5, kDelayRatio = 1.02;
constexpr int kDelays = 280;  // up to 12.5 ms: a slower wave arrives behind the end of the response
constexpr double kLeastWidth = 0.08, kWidthRatio = 1.03;
constexpr int kWidths = 80;  // up to 0.83

/// Cell below a value and the part of the way to the next one.
std::pair<int, double> placeOn(double value, double least, double ratio, int count)
{
    const double x = std::clamp(std::log(std::max(value, 1e-12) / least) / std::log(ratio), 0.0, static_cast<double>(count - 1));
    const int i = std::min(static_cast<int>(x), count - 2);
    return {i, x - i};
}

}  // namespace

double halfWidthAtEdge(const AirJet& jet) { return kBickley * jet.heightM + kJetWidening * jet.wayM; }

const JetResponses& JetResponses::at(int rate)
{
    static std::mutex guard;
    static std::map<int, std::unique_ptr<const JetResponses>> known;
    const std::lock_guard<std::mutex> lock(guard);
    std::unique_ptr<const JetResponses>& r = known[rate];
    if (r == nullptr) r.reset(new JetResponses(rate));
    return *r;
}

JetResponses::JetResponses(int rate)
    : m_rate(rate), m_head(static_cast<std::size_t>(0.0027 * rate) / 16 * 16), m_tail((static_cast<std::size_t>(0.0107 * rate) - m_head) / (16 * kShared) * 16), m_cells(std::make_unique<Cell[]>(static_cast<std::size_t>(kDelays) * kWidths))
{
}

Complex JetResponses::displacement(double delayS, double widthPerWay, double hz)
{
    const double w = 2.0 * kPi * hz, k = w * delayS * widthPerWay;
    const double growth = (0.74 * (1.0 - std::exp(-3.0 * k)) - 0.37 * k) / widthPerWay;
    return (1.0 - std::polar(std::exp(growth), -w * delayS)) / Complex(0.0, w);
}

const std::vector<double>& JetResponses::cell(int delay, int width) const
{
    Cell& c = m_cells[static_cast<std::size_t>(width) * kDelays + static_cast<std::size_t>(delay)];
    std::call_once(c.once, [&] {
        const double delayS = kLeastDelayS * std::pow(kDelayRatio, delay), widthPerWay = kLeastWidth * std::pow(kWidthRatio, width);
        const std::size_t n = (std::size_t{1} << 11) * static_cast<std::size_t>(std::max(1, (m_rate + 24000) / 48000)), half = n / 2;
        std::vector<Complex> x(half + 1);
        for (std::size_t k = 0; k <= half; ++k)
        {
            const double r = static_cast<double>(k) / static_cast<double>(half);
            x[k] = displacement(delayS, widthPerWay, std::max(0.5, static_cast<double>(k) * m_rate / static_cast<double>(n))) *
                   (r > 0.8 ? 0.5 + 0.5 * std::cos(kPi * (r - 0.8) / 0.2) : 1.0);
        }
        x.front() = x.front().real();
        x.back() = x.back().real();
        const std::vector<double> whole = fixedFir(x, n, m_head + kShared * m_tail);
        c.fir.assign(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(m_head));
        for (std::size_t k = m_head; k < whole.size(); k += kShared)
        {
            double sum = 0.0;
            for (std::size_t j = 0; j < kShared; ++j) sum += whole[k + j];
            c.fir.push_back(sum / static_cast<double>(kShared));
        }
    });
    return c.fir;
}

void JetResponses::mix(double delayS, double widthPerWay, std::vector<double>& out, std::vector<double>& work) const
{
    const auto [d, x] = placeOn(delayS, kLeastDelayS, kDelayRatio, kDelays);
    const auto [w, y] = placeOn(widthPerWay, kLeastWidth, kWidthRatio, kWidths);
    mixLinear(cell(d, w).data(), cell(d + 1, w).data(), x, out.data(), length());
    if (y <= 0.0) return;
    std::vector<double> upper(length());
    mixLinear(cell(d, w + 1).data(), cell(d + 1, w + 1).data(), x, upper.data(), length());
    work = out;
    mixLinear(work.data(), upper.data(), y, out.data(), length());
}

JetRun::JetRun(const JetMouth& mouth, const Air& air, Pipe pipe)
    : m_responses(JetResponses::at(pipe.rate())), m_pipe(std::move(pipe)), m_air(air), m_step(1.0 / m_pipe.rate()), m_area(mouth.areaM2),
      m_mass(air.density * mouth.massPerDensity), m_resistance(radiationResistance(mouth.massPerDensity, air)),
      m_firNow(m_responses.length()), m_firNext(m_responses.length()),
      m_work(m_responses.length()), m_velocity(m_responses.head()),
      m_sums(JetResponses::kShared, History(m_responses.head() / JetResponses::kShared + m_responses.tail()))
{
}

JetRun::State JetRun::stateOf(const AirJet& jet, double massFactor, double areaM2) const
{
    State s;
    s.area = areaM2 > 0.0 ? areaM2 : m_area;
    s.loss = 0.5 * m_air.density / (kEdgeVena * s.area * s.area);
    s.velocity = std::max(0.0, jet.velocity);
    s.halfWidth = halfWidthAtEdge(jet);
    const double slower = std::sqrt(kBickley * jet.heightM / s.halfWidth);  // the momentum stays
    s.strength = jet.meets * m_air.density * 4.0 / kPi * std::sqrt(2.0 * jet.heightM * jet.wayM) * s.halfWidth * s.velocity * slower / jet.wayM;
    s.offset = jet.aim * s.halfWidth;
    s.mass = m_mass * massFactor;
    s.delay = std::min(1.0, jet.wayM / (kJetWave * std::max(s.velocity, 1e-6)));
    s.widthPerWay = s.halfWidth / jet.wayM;
    return s;
}

void JetRun::beginChange(Pipe next)
{
    m_other.emplace(std::move(next));
    turn(0.0);
}

void JetRun::turn(double part)
{
    m_gain = std::cos(0.5 * kPi * part);
    m_nextGain = std::sin(0.5 * kPi * part);
}

void JetRun::endChange()
{
    if (!m_other) return;
    m_pipe = std::move(*m_other);
    m_other.reset();
    m_gain = 1.0, m_nextGain = 0.0, m_nextForward = 0.0;
}

void JetRun::move(const AirJet& jet, double massFactor, std::size_t samples, double areaM2)
{
    const State to = stateOf(jet, massFactor, areaM2);
    if (!m_set)
    {
        m_now = m_next = to;
        m_responses.mix(to.delay, to.widthPerWay, m_firNow, m_work);
        m_firNext = m_firNow;
        m_set = true;
    }
    else
    {
        m_now = m_next;
        if (!m_sameFir) std::swap(m_firNow, m_firNext);
        m_sameFir = to.delay == m_now.delay && to.widthPerWay == m_now.widthPerWay;
        if (!m_sameFir) m_responses.mix(to.delay, to.widthPerWay, m_firNext, m_work);
        m_next = to;
    }
    m_samples = samples;
    m_at = 0;
}

double JetRun::carried(const std::vector<double>& fir) const
{
    const std::size_t head = m_responses.head();
    return dotProduct(fir.data(), m_velocity.data(), head) + dotProduct(fir.data() + head, m_sums[m_phase].data() + head / JetResponses::kShared, m_responses.tail());
}

double JetRun::step(double jumpPa, double push)
{
    const double x = part();
    const auto between = [x](double a, double b) { return a + x * (b - a); };
    if (m_at < m_samples) ++m_at;
    m_eta = carried(m_firNow);
    if (!m_sameFir) m_eta += x * (carried(m_firNext) - m_eta);
    const double b = between(m_now.halfWidth, m_next.halfWidth), mass = between(m_now.mass, m_next.mass);
    const double area = between(m_now.area, m_next.area), loss = between(m_now.loss, m_next.loss);
    m_seed ^= m_seed >> 12, m_seed ^= m_seed << 25, m_seed ^= m_seed >> 27;
    const double chance = static_cast<double>((m_seed * 0x2545F4914F6CDD1Dull) >> 11) / 9007199254740992.0 - 0.5;
    const double q =
        between(m_now.strength, m_next.strength) * std::tanh((kJetDrive * m_eta - between(m_now.offset, m_next.offset)) / b + kDisturbance * chance + push);

    // u = (q + phi)/mass + (e + dq/dt)/resistance, phi the integral of e = jump − pressure at the tube − loss
    const double lead = 0.5 * m_step / mass + 1.0 / m_resistance, before = m_other ? m_gain * m_pipe.previous() + m_nextGain * m_other->previous() : m_pipe.previous();
    const double pass = m_other ? m_gain * m_gain * m_pipe.passThrough() + m_nextGain * m_nextGain * m_other->passThrough() : m_pipe.passThrough();
    const double d = (q + m_phi + 0.5 * m_step * m_edge) / mass + (q - m_source) / (m_step * m_resistance) - lead * (before - jumpPa), c = 1.0 + lead * pass;
    m_flow = std::copysign(2.0 * std::abs(d) / (c + std::sqrt(c * c + 4.0 * lead * loss * std::abs(d))), d);
    const double e = jumpPa - before - pass * m_flow - loss * m_flow * std::abs(m_flow);
    m_phi += 0.5 * m_step * (e + m_edge);
    m_edge = e;
    m_source = q;
    m_velocity.push(m_flow / area);
    double sum = 0.0;
    for (std::size_t j = 0; j < JetResponses::kShared; ++j) sum += m_velocity.data()[j];
    m_phase = (m_phase + 1) % JetResponses::kShared;
    m_sums[m_phase].push(sum);
    if (!m_other) return m_pipe.after(m_flow);
    m_nextForward = m_other->after(m_nextGain * m_flow);
    return m_pipe.after(m_gain * m_flow);
}

}  // namespace lumi::core_models::woodwind
