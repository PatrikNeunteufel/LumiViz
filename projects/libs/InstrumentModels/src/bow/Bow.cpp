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

/// The distance from the bridge at which the string is touched at first, share of the sounding length.
double placeOf(const BowPerformance& p, const BowStroke& stroke, double open, double length)
{
    if (stroke.style == BowStyle::Spiccato) return p.spiccatoPlace;
    if (stroke.style == BowStyle::Pizzicato) return std::min(p.pluckPlace * open / length, 0.5);
    return stroke.path.at(stroke.start.strength).distance;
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
    if (place > 0.0)
    {
        p.distance = place;
        p.force *= press;
    }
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

KeyPath keyPath(const BowPerformance& performance, int string, int note, BowContact contact, bool muted)
{
    KeyPath k;
    const bool far = contact == BowContact::Tasto;
    if (contact == BowContact::Ponticello)
    {
        k.place = performance.ponticello;
        k.press = performance.ponticelloForce;
    }
    const std::vector<StringPath>* path = &performance.pathFor(far, muted);
    if (path->empty() && !far) path = &performance.path;
    k.softest = performance.softest;
    k.loudest = performance.loudest;
    k.distance = performance.distance;
    if (far)
    {
        const double factor = std::pow(10.0, -performance.tastoSofter / 20.0);
        k.softest *= factor;
        k.loudest *= factor;
        k.distance.fill(performance.tasto);
    }
    const bool tuned = string >= 0 && static_cast<std::size_t>(string) < path->size();
    for (std::size_t i = 0; i < kStrengths; ++i)
    {
        k.force[i] = 0.5 * performance.forceLimit;
        k.acceleration[i] = 2.0;
        k.level[i] = 5.0 * (static_cast<double>(i) - (kStrengths - 1));
    }
    if (!tuned) return k;
    const StringPath& p = (*path)[static_cast<std::size_t>(string)];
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

int stringFor(const BowPerformance& performance, const std::vector<int>& notes, int asked, bool shakes)
{
    if (notes.size() == 1) return stringFor(performance, notes.front(), asked, shakes);
    const auto plays = [&](int i, bool stopped) {
        const InstrumentString& s = performance.strings[static_cast<std::size_t>(i)];
        return std::all_of(notes.begin(), notes.end(), [&](int n) { return n >= s.openKey + (stopped ? 1 : 0) && n <= s.openKey + s.highest; });
    };
    const int n = static_cast<int>(performance.strings.size());
    if (asked >= 0 && asked < n && plays(asked, false)) return asked;
    for (const bool stopped : {true, false})
        for (int i = n - 1; i >= 0; --i)
            if ((shakes || !stopped) && plays(i, stopped)) return i;
    return notes.empty() ? -1 : stringFor(performance, notes.front(), asked, shakes);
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
               double length, double distance, double rate, const std::vector<BodyMode>& body, double muteMass)
    : m_string(string.values, string.torsion, string.length, distance * length, rate, body, finger), m_friction(friction, std::move(steady), rate)
{
    m_string.setMute(muteMass);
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
    s.hold = job.notes.back().end - n.start;
    s.up = n.direction == StrokeDirection::Up;
    s.seed = job.seed;
    s.vibratoRate = job.vibratoRate;
    s.vibratoPhase = job.vibratoPhase;
    if (pitch != nullptr) s.pitchCent = laneValue(*pitch, n.start, 0.0);
    if (vibrato != nullptr) s.vibratoCent = laneValue(*vibrato, n.start, 0.0);
    if (runs(pitch)) s.pitch = moved(pitch);
    if (runs(vibrato)) s.vibrato = moved(vibrato);
    const bool shakes = s.pitchCent != 0.0 || s.vibratoCent != 0.0 || runs(pitch) || runs(vibrato);
    std::vector<int> notes;
    for (const ChainNote& x : job.notes) notes.push_back(x.note);
    s.string = stringFor(performance, notes, n.stringIndex, shakes);
    if (s.string < 0) return s;
    const bool express = expression != nullptr && std::any_of(expression->points.begin(), expression->points.end(), [](const LanePoint& p) { return p.value != 1.0; });
    const auto dynamicsOf = [&](const ChainNote& x, const KeyPath& path, dynamics::AtLevel& start, Lane& strength, Lane& rest) {
        const double level = static_cast<double>(x.velocityLevel.value_or(job.velocityLevel));
        // XB1 a: the expression acts on the velocity level in dB
        const auto atFactor = [&](double f) { return path.atLevel(f > 0.0 ? std::min(0.0, level + 40.0 * std::log10(f)) : -200.0); };
        start = atFactor(1.0);
        if (!express) return;
        Lane e = moved(expression);
        for (LanePoint& p : e.points) p.value = std::clamp(p.value, 0.0, 1.0);
        dynamics::LevelContour c = dynamics::levelContour(e, Lane{}, job.rate, atFactor);
        start = c.start;
        strength = std::move(c.strength);
        rest = std::move(c.rest);
    };
    // a switch lane applies from its first point on, before that the value of the instrument
    const auto stepAt = [&](std::string_view name, Frames at, int without) {
        const Lane* l = findLane(job, name);
        if (l == nullptr || l->points.empty() || l->points.front().frame > at) return without;
        return static_cast<int>(std::lround(laneValue(*l, at, without)));
    };
    const bool muted = stepAt(kLaneMute, n.start, performance.mute) > 0;
    if (muted) s.muteMass = performance.muteMass;
    const auto contactAt = [&](Frames at) { return static_cast<BowContact>(std::clamp(stepAt(kLaneContact, at, performance.contact), 0, 2)); };
    s.style = n.bowStyle;
    s.path = keyPath(performance, s.string, n.note, contactAt(n.start), muted);
    dynamicsOf(n, s.path, s.start, s.strength, s.rest);
    if (s.style != BowStyle::Arco && s.style != BowStyle::Tremolo)
    {
        // one push: the level at the start holds, linear in dB
        const double e = expression != nullptr ? std::clamp(laneValue(*expression, n.start, 1.0), 0.0, 1.0) : 1.0;
        s.levelDb = static_cast<double>(n.velocityLevel.value_or(job.velocityLevel)) + (e > 0.0 ? 40.0 * std::log10(e) : -200.0);
        s.start = {0.5, 1.0};
        s.strength = s.rest = Lane{};
        s.spiccatoForce = 0.3 * performance.forceLimit;
        if (static_cast<std::size_t>(s.string) < performance.spiccato.size())
        {
            const SpiccatoPath& p = performance.spiccato[static_cast<std::size_t>(s.string)];
            s.spiccatoSpeed = valueAtNote(p.speed, n.note, Scale::Logarithmic);
            s.spiccatoForce = valueAtNote(p.force, n.note, Scale::Logarithmic);
            s.spiccatoLag = valueAtNote(p.lag, n.note, Scale::Linear);
        }
    }
    const InstrumentString& string = performance.strings[static_cast<std::size_t>(s.string)];
    for (std::size_t i = 1; i < job.notes.size(); ++i)
    {
        const ChainNote& x = job.notes[i];
        if (x.note < string.openKey || x.note > string.openKey + string.highest) continue;
        BowLink k;
        k.start = x.start - n.start;
        k.note = x.note;
        k.hz = x.hz;
        k.glides = x.slur == Slur::Slide;
        k.path = keyPath(performance, s.string, x.note, contactAt(x.start), muted);
        dynamicsOf(x, k.path, k.level, k.strength, k.rest);
        s.links.push_back(std::move(k));
    }
    return s;
}

BowRun::BowRun(const BowPerformance& performance, std::shared_ptr<const SteadyFriction> steady, const BowStroke& stroke, const std::vector<BodyMode>& body)
    : m_stroke(stroke),
      m_values(tunedTo(performance.strings[static_cast<std::size_t>(stroke.string)], stroke.note, stroke.hz)),
      m_length(lengthFor(m_values, stroke.hz)),
      m_bowing(m_values, performance.finger, performance.friction, std::move(steady), m_length, placeOf(performance, stroke, m_values.length, m_length), stroke.rate, body, stroke.muteMass),
      m_dt(1.0 / stroke.rate),
      m_liftFrames(std::max(1.0, performance.liftTime * stroke.rate)),
      m_vibratoRate(stroke.vibratoRate.value_or(performance.vibratoRate)),
      m_cent(performance.fluctuationCent),
      m_db(performance.fluctuationDb),
      m_corner(performance.fluctuationCorner),
      m_forceLimit(performance.forceLimit),
      m_tremoloRate(performance.tremoloRate),
      m_tremoloForce(performance.tremoloForce),
      m_contactTime(performance.spiccatoTime),
      m_contactShare(performance.spiccatoContact),
      m_forceFall(performance.spiccatoForceFall),
      m_loudness(std::pow(10.0, stroke.levelDb / 20.0)),
      m_pluck(performance.pluckForce),
      m_release(performance.pluckRelease),
      m_stickMass(performance.stickMass),
      m_stickStiffness(performance.stickStiffness),
      m_stickSpeed(performance.stickSpeed * m_loudness),
      m_touches(stroke.style == BowStyle::ColLegno)
{
    if (m_stroke.up) m_direction = -1.0;
    m_members.push_back({&m_stroke.path, &m_stroke.strength, &m_stroke.rest, m_stroke.start, m_length, 0, 0, 0, false});
    const auto move = static_cast<Frames>(std::llround(performance.slurTime * stroke.rate));
    for (const BowLink& k : m_stroke.links)
    {
        Member& before = m_members.back();
        Member m{&k.path, &k.strength, &k.rest, k.level, lengthFor(m_values, k.hz), k.start, k.start, k.start, k.glides};
        if (k.glides)
            m.from = std::max(before.arrival, k.start - static_cast<Frames>(std::llround(12.0 * std::abs(std::log2(before.length / m.length)) * performance.slideTime * stroke.rate)));
        m.settled = std::max(m.arrival, m.from + move);
        before.settled = std::min(before.settled, m.from);
        m_members.push_back(m);
    }
    // strokes of the same time over the whole note, none longer than the bow
    double way = 0.0;
    for (Frames t = 0; t < stroke.hold; t += wayStep()) way += wayFrom(t);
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
    m_place = m_distance * m_length;
    m_target = m_point.speed;
    m_force = pressed(m_point.force);
    m_rest = stroke.start.level;
    m_phase = stroke.vibratoPhase;
}

Frames BowRun::wayStep() const
{
    return std::max<Frames>(1, static_cast<Frames>(m_stroke.rate / 200.0));
}

double BowRun::wayFrom(Frames t) const
{
    return aimAt(t).point.speed * static_cast<double>(std::min(wayStep(), m_stroke.hold - t)) * m_dt;
}

std::vector<Frames> BowRun::plannedTurns() const
{
    std::vector<Frames> turns;
    if (m_stroke.style != BowStyle::Arco || m_changesLeft <= 0) return turns;
    double way = 0.0, done = 0.0;
    for (Frames t = 0; t < m_stroke.hold; t += wayStep()) way += wayFrom(t);
    for (Frames t = 0; t < m_stroke.hold; t += wayStep())
    {
        done += wayFrom(t);
        while (static_cast<int>(turns.size()) < m_changesLeft && done >= way * static_cast<double>(turns.size() + 1) / (m_changesLeft + 1))
            turns.push_back(std::min(t + wayStep(), m_stroke.hold));
    }
    return turns;
}

double BowRun::pressed(double force) const
{
    return m_stroke.style == BowStyle::Tremolo ? std::max(force, std::min(force * m_tremoloForce, m_forceLimit)) : force;
}

double BowRun::bridgeAfterHit(double t)
{
    constexpr double kFade = 0.3;  // s, far below every pitch
    const double free = m_bowing.string().approach();
    double f = 0.0;
    if (m_stroke.style == BowStyle::Pizzicato)
    {
        const double after = t - m_release;
        const double share = after < 0.0 ? 0.5 - 0.5 * std::cos(std::numbers::pi * t / m_release) : after < kFade ? 0.5 + 0.5 * std::cos(std::numbers::pi * after / kFade) : 0.0;
        f = m_direction * m_pluck * m_loudness * share;
    }
    else if (m_touches)
    {
        // both ways after this tick, linear in the force
        const double g = m_bowing.string().admittance(), gap = m_stickWay - m_stringWay + m_dt * (m_stickSpeed - m_direction * free);
        f = std::max(0.0, m_stickStiffness * gap / (1.0 + m_stickStiffness * m_dt * (g + m_dt / m_stickMass)));
        m_stickSpeed -= f * m_dt / m_stickMass;
        m_stickWay += m_stickSpeed * m_dt;
        m_stringWay += (m_direction * free + g * f) * m_dt;
        // thrown back, it does not come again
        m_touches = f > 0.0 || m_stickSpeed > 0.0;
        f *= m_direction;
    }
    return m_bowing.string().apply(f);
}

BowRun::Aim BowRun::aimOf(const Member& m, Frames t) const
{
    Aim a;
    a.point = m.path->at(laneValue(*m.strength, t, m.level.strength));
    a.place = a.point.distance * m.length;
    a.rest = laneValue(*m.rest, t, m.level.level);
    return a;
}

BowRun::Aim BowRun::aimAt(Frames t) const
{
    std::size_t i = m_members.size() - 1;
    while (i > 0 && m_members[i].from > t) --i;
    const Member& m = m_members[i];
    Aim to = aimOf(m, t);
    if (i == 0 || t >= m.settled) return to;
    const Aim from = aimOf(m_members[i - 1], t);
    const double w = static_cast<double>(t - m.from) / static_cast<double>(m.settled - m.from);
    const auto mixed = [w](double a, double b) { return a * std::pow(b / a, w); };
    to.point.speed = mixed(from.point.speed, to.point.speed);
    to.point.force = mixed(from.point.force, to.point.force);
    to.point.acceleration = mixed(from.point.acceleration, to.point.acceleration);
    to.place = mixed(from.place, to.place);
    to.rest = from.rest + w * (to.rest - from.rest);
    return to;
}

void BowRun::control()
{
    const Frames then = m_frame + kControl;
    const double wave = m_fluctuation ? std::pow(10.0, m_db * m_fluctuation->first() / 20.0) : 1.0;
    const bool chain = m_members.size() > 1;
    const Aim aim = aimAt(then);
    if (chain || !m_stroke.strength.points.empty()) m_point = aim.point;
    // the least Helmholtz force follows the speed: the hand presses along
    m_target = m_point.speed * wave;
    double force = pressed(m_point.force) * wave;
    if (m_stroke.style == BowStyle::Spiccato && m_frame == 0) m_loudness *= wave;
    const double lifted = static_cast<double>(then - m_stroke.hold) / m_liftFrames;
    if (lifted > 0.0) force *= lifted < 1.0 ? 0.5 + 0.5 * std::cos(std::numbers::pi * lifted) : 0.0;
    m_forceStep = (force - m_force) / static_cast<double>(kControl);
    m_restStep = (aim.rest - m_rest) / static_cast<double>(kControl);
    // the finger: legato jumps, a slide glides evenly in cents
    double base = m_length;
    bool jumps = false;
    while (m_member + 1 < m_members.size() && m_members[m_member + 1].arrival <= then)
    {
        jumps = jumps || !m_members[m_member + 1].glides;
        base = m_members[++m_member].length;
    }
    if (m_member + 1 < m_members.size() && m_members[m_member + 1].from <= then)
    {
        const Member &from = m_members[m_member], &to = m_members[m_member + 1];
        base = from.length * std::pow(to.length / from.length, static_cast<double>(then - to.from) / static_cast<double>(to.arrival - to.from));
    }
    if (!chain && std::abs(m_point.distance - m_distance) > 1e-3 * m_distance)
    {
        m_distance = m_point.distance;
        m_bowing.string().setBowPlace(m_distance * m_bowing.string().length());
    }
    double cents = laneValue(m_stroke.pitch, then, m_stroke.pitchCent);
    const double vibrato = laneValue(m_stroke.vibrato, then, m_stroke.vibratoCent);
    if (vibrato != 0.0) cents += vibrato * std::sin(m_phase);
    m_phase += 2.0 * std::numbers::pi * m_vibratoRate * static_cast<double>(kControl) * m_dt;
    if (m_fluctuation && base < m_values.length) cents += m_cent * m_fluctuation->second();
    if (cents != m_cents || base != m_length)
    {
        m_cents = cents;
        m_length = base;
        const double length = m_length * std::exp2(-cents / 1200.0);
        if (jumps)
            m_bowing.string().jumpTo(length);
        else
            m_bowing.string().glideTo(length);
    }
    if (chain && std::abs(aim.place - m_place) > 1e-3 * m_place)
    {
        m_place = aim.place;
        m_bowing.string().setBowPlace(m_place);
    }
}

double BowRun::next()
{
    if (m_fluctuation) m_fluctuation->step(*m_random, m_dt, m_corner);
    if (m_frame % kControl == 0) control();
    const double t = static_cast<double>(m_frame) * m_dt;
    if (m_stroke.style == BowStyle::Pizzicato || m_stroke.style == BowStyle::ColLegno)
    {
        ++m_frame;
        return bridgeAfterHit(t);
    }
    bool on = m_force > 0.0 || m_forceStep > 0.0;
    double full = m_target;
    if (m_stroke.style == BowStyle::Spiccato)
    {
        const double half = 0.5 * m_contactShare * m_contactTime, u = t - half, pi = std::numbers::pi;  // u = 0 in the middle of the contact
        const double edge = std::cos(2.0 * pi * half / m_contactTime);
        on = std::abs(u) < half;
        full = m_stroke.spiccatoSpeed * m_loudness;
        m_force = on ? m_stroke.spiccatoForce * std::pow(m_loudness, m_forceFall) * (std::cos(2.0 * pi * u / m_contactTime) - edge) / (1.0 - edge) : 0.0;
        m_speed = on ? m_direction * full * std::sin(pi * (u / m_contactTime + m_stroke.spiccatoLag / 360.0)) : 0.0;
    }
    else if (m_stroke.style == BowStyle::Tremolo)
    {
        if (on)
        {
            // the mean over a stroke is the ordinary speed, so the peak is pi / 2 times it (BO48 a)
            m_speed = m_direction * 0.5 * std::numbers::pi * m_target * std::sin(std::numbers::pi * m_tremoloRate * t);
            m_force = std::max(0.0, m_force + m_forceStep);
            if (m_force < 1e-9) m_force = 0.0;
            if (const auto strokes = static_cast<Frames>(m_tremoloRate * t); strokes > m_strokesDone)
            {
                m_strokesDone = strokes;
                m_changes.push_back(t);
            }
        }
    }
    else if (on)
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
    if (on && m_counter.step(m_bowing.relative(), m_speed, full)) m_slips.push_back(static_cast<double>(m_frame) * m_dt);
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
