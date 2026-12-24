/**
 * @file Pluck.cpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the strings from the curves and the note in the loop
 *        (34k-7d-4 (c); derivation in the header of `Pluck.hpp`). The version from IC (algorithm version 1) was here
 *        until S224 (ZB1 a).
 */
#include "InstrumentModels/pluck/Pluck.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <string_view>
#include <utility>

namespace lumi::core_models::pluck
{

std::optional<KeyString> keyStringFrom(const PluckPerformance& s, int key)
{
    if (key < s.noteMin || key > s.noteMax || s.length.points.empty()) return std::nullopt;
    const auto has = [&](const Curve& k) {
        return std::any_of(k.points.begin(), k.points.end(), [&](const NoteValue& p) { return p.note == key; });
    };
    if (!has(s.length)) return std::nullopt;
    const auto on = [&](const Curve& k) { return valueAtNote(k, key, Scale::Linear); };
    KeyString t;
    t.values.tension = on(s.tension);
    t.values.mass = on(s.mass);
    t.values.bendingStiffness = on(s.bendingStiffness);
    t.values.lossBending = on(s.lossBending);
    t.values.lossInner = on(s.lossInner);
    t.values.lossAir = on(s.lossAir);
    t.values.diameter = on(s.diameter);
    t.values.density = on(s.density);
    t.length = on(s.length);
    t.pluckPoint = valueAtNote(s.pluckPoint, key, Scale::Linear);
    t.bridgeKey = key;
    return t;
}

bool isStringOfKey(const PluckPerformance& s, const HarpString& h)
{
    if (h.pedal == 0) return true;
    if (h.pedal > 0) return !isNaturalNote(h.key());
    return !isNaturalNote(h.key()) && (h.key() < s.noteMin + 1);  // the lowest string open
}

HarpString harpStringOfKey(const PluckPerformance& s, int key)
{
    if (isNaturalNote(key)) return {key, 0};
    return key <= s.noteMin ? HarpString{key + 1, -1} : HarpString{key - 1, 1};
}

HarpString playedHarpString(const PluckPerformance& s, int note)
{
    return playedHarpString(s, note, s.pedals);
}

HarpString playedHarpString(const PluckPerformance& s, int note, const Pedals& diagram)
{
    // GS-5-5: the same rule that the planning uses for *Let ring* (PD3 a, otherwise the string of the key after KQ22 a)
    const int naturalNote = playedNaturalNote(note, diagram, s.noteMin, s.noteMax);
    return {naturalNote, note - naturalNote};
}

Pedals diagramFrom(const PluckPerformance& s, const ToneJob& job)
{
    static constexpr std::array<std::string_view, 7> kNames = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    Pedals p = s.pedals;
    if (!s.hasPedals) return p;
    for (std::size_t i = 0; i < kNames.size(); ++i)
        if (const Lane* lane = findLane(job, kNames[i]); lane != nullptr && !lane->points.empty())
            p[i] = std::clamp(static_cast<int>(std::lround(laneValue(*lane, 0, static_cast<double>(p[i])))), -1, 1);
    return p;
}

std::optional<KeyString> keyStringFrom(const PluckPerformance& s, const HarpString& h)
{
    if (isStringOfKey(s, h)) return keyStringFrom(s, h.key());
    std::optional<KeyString> t = keyStringFrom(s, h.naturalNote);
    if (!t) return t;
    const double factor = std::exp2(-h.pedal / 12.0);
    t->length *= factor;
    t->pluckPoint *= factor;
    return t;  // the bridge point stays that of the white key
}

std::vector<HarpString> pedalPositions(const PluckPerformance& s)
{
    std::vector<HarpString> v;
    if (!s.hasPedals) return v;
    for (const int naturalNote : harpStrings(s.noteMin, s.noteMax, Pedals{0, 0, 0, 0, 0, 0, 0}))
        for (const int pedal : {-1, 1})
            if (const HarpString h{naturalNote, pedal}; !isStringOfKey(s, h) && keyStringFrom(s, naturalNote)) v.push_back(h);
    return v;
}

void setStringsPerKey(PluckPerformance& s, const std::function<std::optional<KeyString>(int)>& stringIndex, EvidenceLevel evidenceLevel,
                        const std::string& origin)
{
    Curve* all[] = {&s.length, &s.tension, &s.mass, &s.bendingStiffness, &s.lossBending, &s.lossInner, &s.lossAir, &s.diameter,
                     &s.density, &s.pluckPoint};
    for (Curve* k : all)
    {
        *k = Curve{};
        k->evidenceLevel = evidenceLevel;
        k->origin = origin;
    }
    for (int key = s.noteMin; key <= s.noteMax; ++key)
    {
        const std::optional<KeyString> t = stringIndex(key);
        if (!t) continue;
        const double w[] = {t->length, t->values.tension, t->values.mass, t->values.bendingStiffness, t->values.lossBending, t->values.lossInner,
                            t->values.lossAir, t->values.diameter, t->values.density, t->pluckPoint};
        for (std::size_t i = 0; i < std::size(all); ++i) all[i]->points.push_back({key, w[i]});
    }
}

namespace
{
/// The string of a key (harp, harpsichord) with its filter; `stringKey` as in the table (−1: the string of the key);
/// empty with `errorText` if it does not work.
std::optional<LoopString> stringOfKey(const std::vector<RoundTripEntry>& table, const KeyString& t, int key, int stringKey,
                                            bool withFilter, std::string& errorText)
{
    if (!withFilter) return LoopString{t.values, t.length, {}};
    const auto e = std::find_if(table.begin(), table.end(), [&](const RoundTripEntry& u) { return u.key == key && u.stringKey == stringKey; });
    if (e == table.end())
    {
        errorText = "the loop filter table has no entry for this key";
        return std::nullopt;
    }
    if (e->rate() != kLoopRate)
    {
        errorText = "the loop filter table was designed for another rate";
        return std::nullopt;
    }
    roundtrip::RoundTripFilter f = e->filter;
    if (!roundtrip::tuneAtFundamental(f, t.values, t.length))
    {
        errorText = "the loop filter does not fit this string";
        return std::nullopt;
    }
    return LoopString{t.values, t.length, f};
}

/// The strings of a course at a placement; empty with `errorText` if one does not work.
std::vector<LoopString> stringsOfCourse(const PluckPerformance& s, std::size_t c, int placement, bool withFilter, std::string& errorText)
{
    const StringSet& stringSet = s.stringSet;
    const StringCourse& course = stringSet.courses[c];
    std::vector<LoopString> strings;
    for (std::size_t i = 0; i < course.strings.size(); ++i)
    {
        const CourseString& cs = course.strings[i];
        const double length = stringSet.scaleLength * cs.lengthFactor * std::exp2(-placement / 12.0);
        if (!withFilter)
        {
            strings.push_back({cs.values, length, {}});
            continue;
        }
        // every string has a table, in unison that of the first one (34k-7d-3)
        auto e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(),
                              [&](const RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == static_cast<int>(i); });
        if (e == s.roundTrip.end())
            e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(), [&](const RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == 0; });
        if (e == s.roundTrip.end())
        {
            errorText = "the loop filter table has no entry for this string";
            return {};
        }
        if (e->rate() != kLoopRate)
        {
            errorText = "the loop filter table was designed for another rate";
            return {};
        }
        roundtrip::StringTable table = e->table;
        table.frets = stringSet.frets;
        table.scaleLength = stringSet.scaleLength;
        // the placement of the length: a course detuned in unison is shifted by −12 lb(factor) frets
        const double placementLength = placement - 12.0 * std::log2(cs.lengthFactor);
        const std::optional<roundtrip::RoundTripFilter> f = roundtrip::filterAt(table, cs.values, placementLength);
        if (!f)
        {
            errorText = "the loop filter does not fit this string";
            return {};
        }
        strings.push_back({cs.values, length, *f});
    }
    return strings;
}

/// The course of a note: the given one; if not given, the highest one whose open key is not above the note (like the
/// test bench).
std::size_t courseOfNote(const StringSet& stringSet, int note, int stringIndex)
{
    if (stringIndex >= 0 && static_cast<std::size_t>(stringIndex) < stringSet.courses.size()) return static_cast<std::size_t>(stringIndex);
    std::size_t c = 0;
    for (std::size_t i = 0; i < stringSet.courses.size(); ++i)
        if (stringSet.courses[i].openNote <= note) c = i;
    return c;
}
}  // namespace

int capoFrom(const PluckPerformance& s, const ChainNote& n)
{
    if (!s.perString() || n.stringIndex < 0 || n.fret < 0 || static_cast<std::size_t>(n.stringIndex) >= s.stringSet.courses.size()) return 0;
    const int capo = n.note - s.stringSet.courses[static_cast<std::size_t>(n.stringIndex)].openNote - n.fret;
    return capo >= 0 && capo <= s.stringSet.frets ? capo : 0;
}

std::vector<FreeString> freeStrings(const PluckPerformance& s, int note, int stringIndex, bool withFilter, int capo)
{
    return freeStrings(s, note, stringIndex, withFilter, capo, s.pedals);
}

std::vector<FreeString> freeStrings(const PluckPerformance& s, int note, int stringIndex, bool withFilter, int capo, const Pedals& pedals)
{
    std::vector<FreeString> free;
    std::string errorText;
    const auto add = [&](LoopString sa, int bridgeKey) {
        sa.plucked = false;
        free.push_back({std::move(sa), bridgeKey});
    };
    if (s.sympatheticResonance == SympatheticResonance::OpenStrings && s.perString())
    {
        const std::size_t played = courseOfNote(s.stringSet, note, stringIndex);
        for (std::size_t c = 0; c < s.stringSet.courses.size(); ++c)
            if (c != played)
                for (LoopString& sa : stringsOfCourse(s, c, capo, withFilter, errorText)) add(std::move(sa), s.stringSet.courses[c].bridgeKey);
    }
    else if (s.sympatheticResonance == SympatheticResonance::OctavesFifthsFourths && !s.perString())
    {
        // PD2 a: the strings in the position of their pedal whose tone is 0, 5 or 7 semitones modulo 12 from the note;
        // not the one played (PD3 a)
        const Pedals none{0, 0, 0, 0, 0, 0, 0};
        const Pedals& diagram = s.hasPedals ? pedals : none;
        const HarpString played = s.hasPedals ? playedHarpString(s, note, diagram) : harpStringOfKey(s, note);
        for (const int naturalNote : harpStrings(s.noteMin, s.noteMax, none))
        {
            const HarpString h{naturalNote, pedalOf(naturalNote, diagram)};
            const int distance = ((h.key() - note) % 12 + 12) % 12;
            if (naturalNote == played.naturalNote || (distance != 0 && distance != 5 && distance != 7)) continue;
            const std::optional<KeyString> t = keyStringFrom(s, h);
            if (!t) continue;
            const int stringKey = isStringOfKey(s, h) ? -1 : naturalNote;
            if (std::optional<LoopString> sa = stringOfKey(s.roundTrip, *t, h.key(), stringKey, withFilter, errorText)) add(std::move(*sa), t->bridgeKey);
        }
    }
    return free;
}

double freeToSilence(const FreeString& stringIndex, const Bridge& bridge, const Bridge::Point& point)
{
    const double f1 = roundtrip::fundamentalOfString(stringIndex.stringIndex.values, stringIndex.stringIndex.length);
    if (f1 <= 0.0 || point.shape.size() != bridge.modes.size()) return 0.0;
    const double w = 2.0 * std::numbers::pi * f1;
    std::complex<double> Y = 0.0;
    for (std::size_t n = 0; n < bridge.modes.size(); ++n)
    {
        const Bridge::Mode& m = bridge.modes[n];
        const double phi = point.shape[n] * std::cos(m.angleDegrees * std::numbers::pi / 180.0);
        const double wn = 2.0 * std::numbers::pi * m.hz;
        Y += phi * phi * std::complex<double>(0.0, w) / std::complex<double>(wn * wn - w * w, m.loss * wn * w);
    }
    const double z0 = std::sqrt(stringIndex.stringIndex.values.tension * stringIndex.stringIndex.values.mass);
    const double perRoundTrip = roundtrip::roundTripOfString(stringIndex.stringIndex.values, stringIndex.stringIndex.length, f1).magnitude * std::abs((z0 * Y - 1.0) / (z0 * Y + 1.0));
    if (perRoundTrip <= 0.0 || perRoundTrip >= 1.0) return 0.0;
    return std::log(1000.0) / (-std::log(perRoundTrip) * f1);
}

PluckNote pluckNote(const PluckPerformance& s, int note, int stringIndex, double velocityLevel, long long hold, double rate)
{
    return pluckNote(s, note, stringIndex, velocityLevel, hold, rate, s.pedals);
}

PluckNote pluckNote(const PluckPerformance& s, int note, int stringIndex, double velocityLevel, long long hold, double rate, const Pedals& pedals)
{
    PluckNote n;
    if (rate != kCoreRate)
    {
        n.errorText = "the plucked string computes at 48 kHz only";
        return n;
    }
    double xp = 0.0;
    if (!s.perString())
    {
        // PD3 a: on the harp the diagram determines the string
        const HarpString h = s.hasPedals ? playedHarpString(s, note, pedals) : HarpString{note, 0};
        const bool own = s.hasPedals && !isStringOfKey(s, h);
        const std::optional<KeyString> t = own ? keyStringFrom(s, h) : keyStringFrom(s, note);
        if (!t)
        {
            n.errorText = "no string for this key";
            return n;
        }
        std::optional<LoopString> sa = stringOfKey(s.roundTrip, *t, note, own ? h.naturalNote : -1, true, n.errorText);
        if (!sa) return n;
        n.strings.push_back(std::move(*sa));
        n.bridgeKey = t->bridgeKey;
        xp = t->pluckPoint;
    }
    else
    {
        const StringSet& stringSet = s.stringSet;
        const std::size_t c = courseOfNote(stringSet, note, stringIndex);
        const int placement = note - stringSet.courses[c].openNote;
        if (placement < 0 || placement > stringSet.frets)
        {
            n.errorText = "the note is not on this string";
            return n;
        }
        n.strings = stringsOfCourse(s, c, placement, true, n.errorText);
        if (!n.errorText.empty()) return n;
        n.bridgeKey = stringSet.courses[c].bridgeKey;  // GS-4-2 a: the place of the string at the bridge, not its tuning
        xp = valueAtNote(s.pluckPoint, note, Scale::Linear);
    }
    // the pluck by velocity level (GZ6 a, GZ10 a, ZD1 a, ZD2 a): displacement or force and the release velocity in the same
    // ratio, plus the tilt without a level
    const double factor = std::pow(10.0, s.levelPerVelocityLevel * velocityLevel / 20.0);
    const KeyString first{n.strings.front().values, n.strings.front().length, xp, n.bridgeKey};
    double d = s.displacement * factor;
    if (s.forceGiven)
    {
        const double F = valueAtNote(s.force, note, Scale::Logarithmic) * factor;
        d = F * xp * (first.length - xp) / (first.values.tension * first.length);
    }
    n.pluck = {xp, d, s.angleDegrees, s.width, s.tempo * factor, velocityLevel, s.tiltPerVelocityLevel};
    n.impulseMomentum = s.impulseMomentum * std::pow(10.0, s.impulsePerVelocityLevel * velocityLevel / 20.0);  // GZ10 a
    // ZN1 a: the damper at the nut from the end of the note on, by 60 dB in `dampS`
    const long long from = std::llround(kPreRoll * rate) + std::max(0LL, hold);
    for (LoopString& sa : n.strings)
    {
        const double z0 = std::sqrt(sa.values.tension * sa.values.mass);
        const double f1 = roundtrip::fundamentalOfString(sa.values, sa.length);
        if (s.buffStop)  // GZ11 a
        {
            if (nutFilterFor(sa.values, s.feltResistance, s.feltDistance).advance >= static_cast<std::size_t>(std::max(1, sa.filter.delayWhole)))
            {
                n.errorText = "the buff stop is too far from the nut for this string";
                return n;
            }
            sa.nutResistance = s.feltResistance;
            sa.nutDistance = s.feltDistance;
        }
        sa.damperStart = from;
        sa.damperRamp = std::llround(s.dampS * rate);
        sa.damperConductance = f1 > 0.0 ? conductanceForDecay(z0, f1, s.dampS) : 0.0;
    }
    return n;
}

RegisterState registersFrom(const PluckPerformance& s, const ToneJob& job)
{
    const auto on = [&](std::string_view name, bool fallback) {
        const Lane* lane = findLane(job, name);
        return lane != nullptr && !lane->points.empty() ? laneValue(*lane, 0, fallback ? 1.0 : 0.0) >= 0.5 : fallback;
    };
    return {on(kRegisterNames[0], s.eightBack != 0), on(kRegisterNames[1], s.eightFront != 0), on(kRegisterNames[2], s.fourFoot != 0),
            on(kRegisterNames[3], s.coupler != 0), on(kRegisterNames[4], s.buffStop)};
}

std::optional<KeyString> fourFootFrom(const PluckPerformance& s, int key)
{
    if (!s.hasRegisters || key < s.noteMin || key > s.noteMax || s.fourLength.points.empty()) return std::nullopt;
    const auto on = [&](const Curve& k) { return valueAtNote(k, key, Scale::Linear); };
    KeyString t;
    t.values.tension = on(s.fourTension);
    t.values.mass = on(s.fourMass);
    t.values.bendingStiffness = on(s.fourBendingStiffness);
    t.values.lossBending = on(s.fourLossBending);
    t.values.diameter = on(s.fourDiameter);
    t.values.density = on(s.fourDensity);
    t.length = on(s.fourLength);
    t.pluckPoint = on(s.fourPluckPoint);
    t.bridgeKey = key;
    return t;
}

std::vector<RegisterString> registerStrings(const PluckPerformance& s, const PluckNote& back, int key, const RegisterState& registerState, Manual manual,
                                          std::string& errorText)
{
    std::vector<RegisterString> strings;
    if (!s.hasRegisters || !back.errorText.empty() || back.strings.empty()) return strings;
    const LoopString& basis = back.strings.front();
    const bool top = manual == Manual::Top;
    const bool onlyPlucked = s.sympatheticResonance != SympatheticResonance::Register;
    // another string of the key: plucked with `factor` times the force of the back 8', damped at the same time
    const auto add = [&](const std::vector<RoundTripEntry>& table, const KeyString& t, double factor, int bridge, bool plucked) {
        std::string reason;
        std::optional<LoopString> sa = stringOfKey(table, t, key, -1, true, reason);
        if (!sa && !plucked) return true;  // a silent string without a filter is missing only from the sympathetic
                                           // resonance (the tuning reports it)
        if (!sa)
        {
            errorText = reason;
            return false;
        }
        const double f1 = roundtrip::fundamentalOfString(sa->values, sa->length);
        sa->damperStart = basis.damperStart;
        sa->damperRamp = basis.damperRamp;
        sa->damperConductance = f1 > 0.0 ? conductanceForDecay(std::sqrt(sa->values.tension * sa->values.mass), f1, s.dampS) : 0.0;
        sa->plucked = plucked;
        PluckSpec z = back.pluck;
        const double force = back.pluck.displacement * basis.values.tension * basis.length / (back.pluck.place * (basis.length - back.pluck.place)) * factor;
        z.place = t.pluckPoint;
        z.displacement = force * t.pluckPoint * (t.length - t.pluckPoint) / (t.values.tension * t.length);
        strings.push_back({std::move(*sa), z, bridge, plucked});
        return true;
    };
    if (!top && (registerState.eightBack || !onlyPlucked))
    {
        RegisterString r{basis, back.pluck, 0, registerState.eightBack};
        r.stringIndex.plucked = registerState.eightBack;
        r.stringIndex.nutResistance = 0.0;
        if (registerState.buffStop)  // GZ11 a, RG1 a: the felt lies at the nut of the back 8'
        {
            if (nutFilterFor(basis.values, s.feltResistance, s.feltDistance).advance >= static_cast<std::size_t>(std::max(1, basis.filter.delayWhole)))
            {
                errorText = "the buff stop is too far from the nut for this string";
                return {};
            }
            r.stringIndex.nutResistance = s.feltResistance;
            r.stringIndex.nutDistance = s.feltDistance;
        }
        strings.push_back(std::move(r));
    }
    if ((top || registerState.coupler) && (registerState.eightFront || !onlyPlucked))
    {
        KeyString t{basis.values, basis.length * std::exp2(-s.frontCent / 1200.0), 0.0, key};
        const double fromNut = basis.length - back.pluck.place + s.frontOffset;
        t.pluckPoint = std::max(0.05 * t.length, t.length - fromNut);
        if (!add(s.roundTrip, t, 1.0, 0, registerState.eightFront)) return {};
    }
    if (!top && (registerState.fourFoot || !onlyPlucked))
    {
        const std::optional<KeyString> t = fourFootFrom(s, key);
        if (!t)
        {
            errorText = "no 4' string for this key";
            return {};
        }
        if (!add(s.fourRoundTrip, *t, std::pow(10.0, s.fourForceDb / 20.0), 1, registerState.fourFoot)) return {};
    }
    return strings;
}

std::size_t chainMembers(const ToneJob& job)
{
    std::size_t g = job.notes.empty() ? 0 : 1;
    while (g < job.notes.size() && job.notes[g].slur != Slur::New) ++g;
    return g;
}

std::optional<ChainPath> chainPath(const PluckPerformance& s, const ToneJob& job, std::string& errorText)
{
    if (!s.perString() || job.notes.empty()) return std::nullopt;
    const ChainNote& head = job.notes.front();
    const std::size_t members = chainMembers(job);
    // the lanes relative to the start of the first note: the bend in semitones, the vibrato as a depth in cents
    const auto points = [&](std::string_view name, double factor) {
        std::vector<std::pair<std::int64_t, double>> p;
        if (const Lane* lane = findLane(job, name))
            for (const LanePoint& q : lane->points) p.push_back({q.frame - head.start, q.value * factor});
        return p;
    };
    std::vector<std::pair<std::int64_t, double>> bend = points(lane::kBend, 0.01);
    const std::vector<std::pair<std::int64_t, double>> vibrato = points(lane::kVibrato, 1.0);
    if (members == 1 && bend.empty() && vibrato.empty()) return std::nullopt;
    std::vector<HandChange> changes;
    for (std::size_t g = 1; g < members; ++g)
    {
        const ChainNote& n = job.notes[g];
        if (n.stringIndex >= 0 && n.stringIndex != head.stringIndex)
        {
            errorText = "a bound note lies on another string";
            return std::nullopt;
        }
        changes.push_back({n.start - head.start, n.note, n.slur == Slur::Slide});
    }
    ChainPath k{HandPath(job.rate, head.note, changes, std::move(bend), s.stringSet.fretless, s.glideMsPerSemitone), members};
    if (!vibrato.empty()) k.path.setLanes(job.rate, {}, vibrato, s.vibratoHz, s.vibratoOnsetMs);
    return k;
}

double heightAboveFret(const PluckPerformance& s, int openNote, double fret, double from)
{
    if (!s.perString() || s.stringAction.points.empty() || !(s.stringActionAt > 0.0)) return 0.0;
    const double reference = valueAtNote(s.stringAction, openNote, Scale::Linear);
    const double xr = std::exp2(-s.stringActionAt / 12.0), xb = std::exp2(-fret / 12.0);  // share of the scale length from the bridge
    const double bridge = s.stringActionNut + (reference - s.stringActionNut) / (1.0 - xr);
    if (from <= 0.0) return s.stringActionNut + (bridge - s.stringActionNut) * (1.0 - xb);
    return bridge * (1.0 - xb / std::exp2(-from / 12.0));
}

std::vector<RingPoint> palmMutePoints(const PluckPerformance& s, const roundtrip::StringValues& stringIndex)
{
    std::vector<RingPoint> points;
    if (!(stringIndex.tension > 0.0) || !(stringIndex.mass > 0.0) || !(s.palmMuteTo > s.palmMuteFrom) || !(s.palmMuteFrom >= 0.0)) return points;
    const double c0 = std::sqrt(stringIndex.tension / stringIndex.mass);
    const double rho = s.palmMute * s.palmMute / 3.0;
    for (int i = 0; i < 3; ++i)
    {
        const double x = s.palmMuteFrom + (i + 0.5) * (s.palmMuteTo - s.palmMuteFrom) / 3.0;
        const std::size_t bars = static_cast<std::size_t>(std::max(1.0, std::round(x * kLoopRate / c0)));
        if (!points.empty() && points.back().ticks == bars)
            points.back().rho += rho;
        else
            points.push_back({bars, rho});
    }
    return points;
}

bool setPlacementRun(const PluckPerformance& s, PluckNote& n, int key, int stringIndex, const HandPath& path, long long hold, double rate)
{
    if (!s.perString() || !n.errorText.empty()) return n.errorText.empty();
    const StringSet& stringSet = s.stringSet;
    const std::size_t c = courseOfNote(stringSet, key, stringIndex);
    const int placement = key - stringSet.courses[c].openNote;
    const StringCourse& course = stringSet.courses[c];
    const long long preRoll = std::llround(kPreRoll * rate);
    for (std::size_t i = 0; i < n.strings.size() && i < course.strings.size(); ++i)
    {
        LoopString& sa = n.strings[i];
        const CourseString& cs = course.strings[i];
        // the table of the string like `stringsOfCourse`
        auto e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(),
                              [&](const RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == static_cast<int>(i); });
        if (e == s.roundTrip.end())
            e = std::find_if(s.roundTrip.begin(), s.roundTrip.end(), [&](const RoundTripEntry& u) { return u.course == static_cast<int>(c) && u.string == 0; });
        if (e == s.roundTrip.end())
        {
            n.errorText = "the loop filter table has no entry for this string";
            return false;
        }
        roundtrip::StringTable table = e->table;
        table.frets = stringSet.frets;
        table.scaleLength = stringSet.scaleLength;
        const double start = placement - 12.0 * std::log2(cs.lengthFactor);
        auto run = std::make_shared<const PlacementRun>(std::move(table), cs.values, start, path, preRoll, s.slideLossDb);
        const std::optional<roundtrip::RoundTripFilter> startFilter = run->valid() ? run->filterAt(run->placementAt(0)) : std::nullopt;
        if (!startFilter)
        {
            n.errorText = "the loop filter does not fit this string along the way of the hand";
            return false;
        }
        sa.filter = *startFilter;
        // ZN1 a: the damper at the end of the chain, at the placement the path reaches then
        const double f1 = roundtrip::fundamentalOfString(sa.values, run->lengthAt(run->placementAt((preRoll + std::max(0LL, hold)) * static_cast<long long>(kOversampling))));
        const double z0 = std::sqrt(sa.values.tension * sa.values.mass);
        sa.damperConductance = f1 > 0.0 ? conductanceForDecay(z0, f1, s.dampS) : 0.0;
        sa.placement = std::move(run);
    }
    return true;
}

PluckClip buildPluckClip(const PluckPerformance& s, const Bridge& bridge, const std::vector<ClipNote>& notes, bool damp)
{
    PluckClip c;
    LoopJob& a = c.job;
    a.bridge = &bridge;
    a.preRoll = kPreRoll;
    a.sympatheticToHz = s.sympatheticToHz;  // LS3-2-1 a
    std::vector<std::vector<std::size_t>> stringsAt;  // per bridge point its strings
    const auto pointOf = [&](int key) -> std::optional<std::size_t> {
        const Bridge::Point* p = bridge.pointFor(key);
        if (p == nullptr) return std::nullopt;
        const auto present = std::find(a.points.begin(), a.points.end(), p);
        const auto k = static_cast<std::size_t>(present - a.points.begin());
        if (present == a.points.end())
        {
            a.points.push_back(p);
            c.keys.push_back(key);
            stringsAt.emplace_back();
        }
        return k;
    };
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        const ClipNote& n = notes[i];
        const PluckNote note = pluckNote(s, n.note, n.stringIndex, n.velocityLevel, n.end - n.start, kCoreRate);
        const std::optional<std::size_t> k = note.errorText.empty() ? pointOf(note.bridgeKey) : std::nullopt;
        if (!k)
        {
            c.errorText = note.errorText.empty() ? "no bridge point for this key" : note.errorText;
            return c;
        }
        if (stringsAt[*k].empty())
            for (LoopString sa : note.strings)
            {
                sa.point = *k;
                sa.damperStart = -1;
                stringsAt[*k].push_back(a.strings.size());
                a.strings.push_back(std::move(sa));
            }
        for (std::size_t j = 0; j < stringsAt[*k].size(); ++j)
        {
            LoopString& sa = a.strings[stringsAt[*k][j]];
            if (j >= note.strings.size() || sa.length != note.strings[j].length)
            {
                c.errorText = "two notes on one string need the same length";
                return c;
            }
            if (damp && note.strings[j].damperStart + n.start > sa.damperStart)
            {
                sa.damperStart = note.strings[j].damperStart + n.start;
                sa.damperRamp = note.strings[j].damperRamp;
                sa.damperConductance = note.strings[j].damperConductance;
            }
            a.plucks.push_back({stringsAt[*k][j], note.pluck, n.start});
            c.noteOfPluck.push_back(i);
        }
    }
    const std::size_t plucked = a.points.size();
    for (const ClipNote& n : notes)
    {
        // the strings of a note completely before their point counts as occupied (a course has several)
        const std::size_t previous = a.points.size();
        for (FreeString& f : freeStrings(s, n.note, n.stringIndex))
        {
            const std::optional<std::size_t> k = pointOf(f.bridgeKey);
            if (!k || *k < plucked || (*k < previous && !stringsAt[*k].empty())) continue;
            f.stringIndex.point = *k;
            stringsAt[*k].push_back(a.strings.size());
            a.strings.push_back(std::move(f.stringIndex));
        }
    }
    return c;
}

LoopForce computePluckClip(const PluckClip& clip, std::size_t frames)
{
    return Loop(clip.job).advance(frames);
}

}  // namespace lumi::core_models::pluck
