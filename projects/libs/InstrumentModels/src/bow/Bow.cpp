/**
 * @file Bow.cpp
 * @brief InstrumentModels, family 3: how the bow is led and a bowed note as it runs (see header)
 */
#include "InstrumentModels/bow/Bow.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace lumi::core_models::bow
{

namespace
{
/// Speed, force and distance get new targets this often, the length of the string likewise (0.67 ms at 48 kHz).
constexpr Frames kControl = 32;

double between(const std::array<double, kStrengths>& v, double strength)
{
    const double x = std::clamp(strength, 0.0, 1.0) * (kStrengths - 1);
    const auto i = static_cast<std::size_t>(std::min(x, static_cast<double>(kStrengths) - 2.0));
    const double t = x - static_cast<double>(i);
    if (t <= 0.0) return v[i];
    if (t >= 1.0) return v[i + 1];
    return v[i] * std::pow(v[i + 1] / v[i], t);
}

/// The strings of the instrument tuned to the pitch of the note against equal temperament at 440 Hz.
InstrumentString tunedTo(InstrumentString s, int note, double hz)
{
    const double ratio = hz / (440.0 * std::exp2((note - 69) / 12.0));
    if (ratio != 1.0) s.values.tension *= ratio * ratio;
    return s;
}

bool runs(const Lane* lane) { return lane != nullptr && lane->points.size() > 1; }
}  // namespace

BowPoint KeyPath::at(double strength) const
{
    BowPoint p;
    p.distance = between(distance, strength);
    p.force = between(force, strength);
    p.acceleration = between(acceleration, strength);
    p.speed = p.distance * softest * std::pow(loudest / softest, std::clamp(strength, 0.0, 1.0));
    return p;
}

dynamics::AtLevel KeyPath::atLevel(double levelDb) const
{
    if (levelDb >= 0.0) return {1.0, 1.0};
    if (levelDb <= level.front()) return {0.0, std::pow(10.0, (levelDb - level.front()) / 20.0)};
    std::size_t i = 0;
    while (i + 2 < level.size() && levelDb > level[i + 1]) ++i;
    const double step = level[i + 1] - level[i];
    return {(static_cast<double>(i) + (step > 0.0 ? (levelDb - level[i]) / step : 0.0)) / (kStrengths - 1), 1.0};
}

KeyPath keyPath(const BowPerformance& performance, int string, int note)
{
    KeyPath k;
    k.softest = performance.softest;
    k.loudest = performance.loudest;
    k.distance = performance.distance;
    const bool tuned = string >= 0 && static_cast<std::size_t>(string) < performance.path.size();
    for (std::size_t i = 0; i < kStrengths; ++i)
    {
        k.force[i] = 0.5 * performance.forceLimit;
        k.acceleration[i] = 2.0;
        k.level[i] = 5.0 * (static_cast<double>(i) - (kStrengths - 1));
    }
    if (!tuned) return k;
    const StringPath& p = performance.path[static_cast<std::size_t>(string)];
    k.loudest = valueAtNote(p.loudest, note, Scale::Logarithmic);
    for (std::size_t i = 0; i < kStrengths; ++i)
    {
        k.distance[i] = valueAtNote(p.distance[i], note, Scale::Logarithmic);
        k.force[i] = valueAtNote(p.force[i], note, Scale::Logarithmic);
        k.acceleration[i] = valueAtNote(p.acceleration[i], note, Scale::Logarithmic);
        k.level[i] = i + 1 < kStrengths ? valueAtNote(p.level[i], note, Scale::Linear) : 0.0;
    }
    return k;
}

int stringFor(const BowPerformance& performance, int note, int asked, bool shakes)
{
    const auto plays = [&](int i) {
        const InstrumentString& s = performance.strings[static_cast<std::size_t>(i)];
        return note >= s.openKey && note <= s.openKey + s.highest;
    };
    const int n = static_cast<int>(performance.strings.size());
    if (asked >= 0 && asked < n && plays(asked)) return asked;
    int found = -1;
    for (int i = n - 1; i >= 0; --i)
    {
        if (!plays(i)) continue;
        if (!shakes || note > performance.strings[static_cast<std::size_t>(i)].openKey) return i;
        if (found < 0) found = i;
    }
    return found;
}

std::vector<BodyMode> bodyAt(const Bridge* bridge, int key)
{
    std::vector<BodyMode> modes;
    const Bridge::Point* p = bridge != nullptr ? bridge->pointFor(key) : nullptr;
    if (p == nullptr) return modes;
    for (std::size_t i = 0; i < bridge->modes.size(); ++i)
        if (p->shape[i] != 0.0) modes.push_back({bridge->modes[i].hz, bridge->modes[i].loss, p->shape[i]});
    return modes;
}

bool SlipCounter::step(double relative, double bow, double full)
{
    const double r = std::abs(relative), scale = std::max(std::abs(bow), 0.02 * full);
    if (!m_slides && r > 0.5 * scale)
    {
        m_slides = true;
        return true;
    }
    if (m_slides && r < 0.15 * scale) m_slides = false;
    return false;
}

double lengthFor(const InstrumentString& string, double hz)
{
    // a stiff string sounds a trace higher than its length says
    double length = string.length;
    for (int i = 0; i < 4; ++i) length = std::min(string.length, length * modeOmega(string.values, length, 1) / (2.0 * std::numbers::pi * hz));
    return length > string.length * (1.0 - 1e-3) ? string.length : length;
}

Bowing::Bowing(const InstrumentString& string, const Finger& finger, const FrictionValues& friction, std::shared_ptr<const SteadyFriction> steady,
               double length, double distance, double rate, const std::vector<BodyMode>& body)
    : m_string(string.values, string.torsion, string.length, distance * length, rate, body, finger), m_friction(friction, std::move(steady), rate)
{
    if (length < string.length)
    {
        m_string.jumpTo(length);
        m_string.setBowPlace(distance * length);
    }
}

double Bowing::step(double bow, double force)
{
    const double free = m_string.approach();
    return m_string.apply(m_friction.step(bow, free, m_string.admittance(), force));
}

BowStroke strokeFrom(const BowPerformance& performance, const ToneJob& job)
{
    BowStroke s;
    s.rate = job.rate;
    s.string = -1;
    if (job.notes.empty()) return s;
    const ChainNote& n = job.notes.front();
    const Lane *pitch = findLane(job, lane::kPitch), *vibrato = findLane(job, lane::kVibrato), *expression = findLane(job, lane::kExpression);
    const auto moved = [&](const Lane* l) {
        Lane m = *l;
        for (LanePoint& p : m.points) p.frame -= n.start;
        return m;
    };
    s.note = n.note;
    s.hz = n.hz;
    s.hold = n.end - n.start;
    s.seed = job.seed;
    if (pitch != nullptr) s.pitchCent = laneValue(*pitch, n.start, 0.0);
    if (vibrato != nullptr) s.vibratoCent = laneValue(*vibrato, n.start, 0.0);
    if (runs(pitch)) s.pitch = moved(pitch);
    if (runs(vibrato)) s.vibrato = moved(vibrato);
    const bool shakes = s.pitchCent != 0.0 || s.vibratoCent != 0.0 || runs(pitch) || runs(vibrato);
    s.string = stringFor(performance, n.note, n.stringIndex, shakes);
    if (s.string < 0) return s;
    s.path = keyPath(performance, s.string, n.note);
    const double level = static_cast<double>(n.velocityLevel.value_or(job.velocityLevel));
    // XB1 a: the expression acts on the velocity level in dB
    const auto atFactor = [&](double f) { return s.path.atLevel(f > 0.0 ? std::min(0.0, level + 40.0 * std::log10(f)) : -200.0); };
    s.start = atFactor(1.0);
    if (expression != nullptr && std::any_of(expression->points.begin(), expression->points.end(), [](const LanePoint& p) { return p.value != 1.0; }))
    {
        Lane e = moved(expression);
        for (LanePoint& p : e.points) p.value = std::clamp(p.value, 0.0, 1.0);
        dynamics::LevelContour c = dynamics::levelContour(e, Lane{}, job.rate, atFactor);
        s.start = c.start;
        s.strength = std::move(c.strength);
        s.rest = std::move(c.rest);
    }
    return s;
}

BowRun::BowRun(const BowPerformance& performance, std::shared_ptr<const SteadyFriction> steady, const BowStroke& stroke, const std::vector<BodyMode>& body)
    : m_stroke(stroke),
      m_values(tunedTo(performance.strings[static_cast<std::size_t>(stroke.string)], stroke.note, stroke.hz)),
      m_length(lengthFor(m_values, stroke.hz)),
      m_bowing(m_values, performance.finger, performance.friction, std::move(steady), m_length, stroke.path.at(stroke.start.strength).distance, stroke.rate, body),
      m_dt(1.0 / stroke.rate),
      m_liftFrames(std::max(1.0, performance.liftTime * stroke.rate)),
      m_vibratoRate(performance.vibratoRate),
      m_cent(performance.fluctuationCent),
      m_db(performance.fluctuationDb),
      m_corner(performance.fluctuationCorner)
{
    // strokes of the same time over the whole note, none longer than the bow
    double way = 0.0;
    const Frames step = std::max<Frames>(1, static_cast<Frames>(stroke.rate / 200.0));
    for (Frames t = 0; t < stroke.hold; t += step)
        way += stroke.path.at(laneValue(stroke.strength, t, stroke.start.strength)).speed * static_cast<double>(std::min(step, stroke.hold - t)) * m_dt;
    const double strokes = std::max(1.0, std::ceil(way / performance.bowLength));
    m_changesLeft = static_cast<int>(strokes) - 1;
    // speeding up and braking take half of speed² / acceleration each
    const BowPoint start = stroke.path.at(stroke.start.strength);
    m_strokeLength = std::max(0.25 * way / strokes, way / strokes - start.speed * start.speed / start.acceleration);
    if (stroke.seed != 0 && (m_cent > 0.0 || m_db > 0.0))
    {
        m_random.emplace(stroke.seed);
        m_fluctuation.emplace(*m_random);
    }
    m_point = stroke.path.at(stroke.start.strength);
    m_distance = m_point.distance;
    m_target = m_point.speed;
    m_force = m_point.force;
    m_rest = stroke.start.level;
}

void BowRun::control()
{
    const Frames then = m_frame + kControl;
    const double wave = m_fluctuation ? std::pow(10.0, m_db * m_fluctuation->first() / 20.0) : 1.0;
    if (!m_stroke.strength.points.empty()) m_point = m_stroke.path.at(laneValue(m_stroke.strength, then, m_stroke.start.strength));
    // the least Helmholtz force follows the speed: the hand presses along
    m_target = m_point.speed * wave;
    double force = m_point.force * wave;
    const double lifted = static_cast<double>(then - m_stroke.hold) / m_liftFrames;
    if (lifted > 0.0) force *= lifted < 1.0 ? 0.5 + 0.5 * std::cos(std::numbers::pi * lifted) : 0.0;
    m_forceStep = (force - m_force) / static_cast<double>(kControl);
    m_restStep = (laneValue(m_stroke.rest, then, m_stroke.start.level) - m_rest) / static_cast<double>(kControl);
    if (std::abs(m_point.distance - m_distance) > 1e-3 * m_distance)
    {
        m_distance = m_point.distance;
        m_bowing.string().setBowPlace(m_distance * m_bowing.string().length());
    }
    double cents = laneValue(m_stroke.pitch, then, m_stroke.pitchCent);
    const double vibrato = laneValue(m_stroke.vibrato, then, m_stroke.vibratoCent);
    if (vibrato != 0.0) cents += vibrato * std::sin(m_phase);
    m_phase += 2.0 * std::numbers::pi * m_vibratoRate * static_cast<double>(kControl) * m_dt;
    if (m_fluctuation && m_length < m_values.length) cents += m_cent * m_fluctuation->second();
    if (cents != m_cents)
    {
        m_cents = cents;
        m_bowing.string().glideTo(m_length * std::exp2(-cents / 1200.0));
    }
}

double BowRun::next()
{
    if (m_fluctuation) m_fluctuation->step(*m_random, m_dt, m_corner);
    if (m_frame % kControl == 0) control();
    const bool on = m_force > 0.0 || m_forceStep > 0.0;
    if (on)
    {
        // brake so that the bow stands still at the end of the stroke, then on in the other direction (BO21 a)
        const double brake = 0.5 * m_speed * m_speed / m_point.acceleration;
        if (m_changesLeft > 0 && m_travel + brake >= m_strokeLength && m_speed * m_direction > 0.0)
        {
            --m_changesLeft;
            m_direction = -m_direction;
            m_travel = -brake;
            m_changes.push_back(static_cast<double>(m_frame) * m_dt + std::abs(m_speed) / m_point.acceleration);
        }
        const double wanted = m_direction * m_target, most = m_point.acceleration * m_dt;
        m_speed += std::clamp(wanted - m_speed, -most, most);
        m_travel += m_speed * m_direction * m_dt;
        m_force += m_forceStep;
        if (m_force < 1e-9) m_force = 0.0;
    }
    m_rest += m_restStep;
    const double bridge = m_bowing.step(m_speed, m_force);
    if (on && m_counter.step(m_bowing.relative(), m_speed, m_target)) m_slips.push_back(static_cast<double>(m_frame) * m_dt);
    ++m_frame;
    return bridge * m_rest;
}

double ringTime(const BowPerformance& performance, int string, int note)
{
    const InstrumentString& s = performance.strings[static_cast<std::size_t>(string)];
    const double length = s.length * std::exp2(-(note - s.openKey) / 12.0);
    const roundtrip::StringValues v = stoppedValues(s.values, s.length, length, performance.finger);
    double slowest = modeDecay(v, length, 1);
    for (int n = 2; n <= 8; ++n) slowest = std::min(slowest, modeDecay(v, length, n));
    return performance.liftTime + std::log(1000.0) / slowest;
}

}  // namespace lumi::core_models::bow
