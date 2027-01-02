/**
 * @file JetPipe.cpp
 * @brief Class 9: one note of a flute (derivation in the header)
 */
#include "InstrumentModels/woodwind/JetPipe.hpp"

#include "InstrumentModels/common/Fluctuation.hpp"
#include "PlayerChain.hpp"
#include "PlayerTools.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::woodwind
{

using namespace player;

namespace
{

constexpr double kPi = std::numbers::pi;

/// What is left of a circle beside a lip that covers it up to `width` from the far side.
double segment(double radius, double width)
{
    const double w = std::clamp(width, 0.0, 2.0 * radius), d = radius - w;
    return radius * radius * std::acos(d / radius) - d * std::sqrt(radius * radius - d * d);
}

/// What the player does at one point of the grid.
struct Move
{
    JetEmbouchure embouchure;
    double areaM2 = 1e-4;  ///< of the mouth
    double level = 1.0;
    double speed = 1.0;  ///< time of the calculation per time of the note
};

/// From one note to the next.
Move between(const Move& a, const Move& b, double x)
{
    Move m = b;
    JetEmbouchure& e = m.embouchure;
    const JetEmbouchure &f = a.embouchure, &t = b.embouchure;
    e.pressurePa = geometric(f.pressurePa, t.pressurePa, x);
    e.openingM = geometric(f.openingM, t.openingM, x);
    e.massFactor = geometric(f.massFactor, t.massFactor, x);
    e.jet.heightM = geometric(f.jet.heightM, t.jet.heightM, x);
    e.jet.wayM = geometric(f.jet.wayM, t.jet.wayM, x);
    e.jet.aim = f.jet.aim + x * (t.jet.aim - f.jet.aim);
    e.jet.meets = f.jet.meets + x * (t.jet.meets - f.jet.meets);
    m.areaM2 = geometric(a.areaM2, b.areaM2, x);
    m.level = a.level + x * (b.level - a.level);
    m.speed = geometric(a.speed, b.speed, x);
    return m;
}

std::vector<Move> movesOf(const JetPipePerformance& p, const FlutePipes& pipes, const JetPipeStroke& a, std::size_t count)
{
    constexpr double kMostBreath = 0.35;  // of the vibrato, in strength
    std::vector<Move> moves(count);
    std::optional<Drift> drift, apart;
    if (a.seed != 0 && (p.pitchSpreadCent.any() || p.strengthSpread.any() || p.pressureSpread > 0.0)) drift.emplace(a.seed, p.spreadCornerHz);
    if (a.seed != 0 && p.levelSpreadDb > 0.0) apart.emplace(a.seed + 1, p.spreadCornerHz);
    std::size_t links = 0;  // that have begun
    double running = a.tremulant.at(0);
    for (std::size_t g = 0; g < count; ++g)
    {
        const double t = static_cast<double>(g) * 1e-3;
        const auto frame = static_cast<Frames>(std::llround(t * a.rate));
        if (g > 0 && drift) drift->step(p.spreadCornerHz);
        if (g > 0 && apart) apart->step(p.spreadCornerHz);
        const double wave = std::sin(2.0 * kPi * a.vibratoHz * t + a.vibratoPhase), vibrato = a.vibratoCent.at(frame);
        /// What note `n` of the chain wants (0 = the first).
        const auto moveOf = [&](std::size_t n) {
            const int note = n == 0 ? a.note : a.chain[n - 1].note;
            const double hz = glidingHz(p, a, t, n == 0 ? a.hz : a.chain[n - 1].hz);
            double strength = std::clamp((n == 0 ? a.strength : a.chain[n - 1].strength).at(frame), 0.0, 1.0);
            Move m;
            double rest = 1.0;
            if ((n == 0 ? a.colour : a.chain[n - 1].colour).flutter)
            {
                // a soft note takes more air than its level asks for
                const double loud = std::max(strength, p.flutterDepth);
                rest = std::pow(10.0, (strength - loud) * valueAtNote(p.dynamicsDb, note, Scale::Linear) / 20.0);
                strength = loud - p.flutterDepth * (0.5 - 0.5 * std::cos(2.0 * kPi * p.flutterHz * t));
            }
            double cent = a.pitchCent.at(frame) + vibrato * wave, pressure = 1.0;
            if (p.headLow > 1.0 && p.headSoftDb > 0.0)
                if (const double low = -std::min(0.0, a.head.at(frame)) * p.headSoftDb, range = valueAtNote(p.dynamicsDb, note, Scale::Linear); low > 0.0)
                {
                    const double less = range > 0.0 ? std::min(strength, low / range) : 0.0;
                    strength -= less;
                    rest *= std::pow(10.0, -(low - less * range) / 20.0);
                }
            strength += std::clamp(p.vibratoBreath * vibrato, -kMostBreath, kMostBreath) * wave;  // beyond pp and ff the geometric way goes on
            cent += correctionAt(p, note, strength);
            m.level = rest * (n == 0 ? a.level : a.chain[n - 1].level).at(frame);
            if (drift)
            {
                cent += p.pitchSpreadCent.at(strength) * drift->pitch();
                pressure = std::exp(p.pressureSpread * drift->strength());
                strength += p.strengthSpread.at(strength) * drift->strength();
            }
            if (apart) m.level *= std::pow(10.0, p.levelSpreadDb * apart->pitch() / 20.0);
            const int lipNote = n > 0 && a.chain[n - 1].lipNote >= 0 ? a.chain[n - 1].lipNote : note;
            m.embouchure = jetEmbouchureAt(p, lipNote, strength, a.lip.at(frame));
            if (p.headLow > 1.0) moveHead(p, note, a.head.at(frame), m.embouchure, cent);
            m.embouchure.pressurePa *= pressure;
            if (const FlutePipes::Note* tube = pipes.at(note)) m.areaM2 = mouthAreaAt(p, tube->flute->mouth, lipNote);
            m.speed = std::clamp(hz / (440.0 * std::exp2((note - 69) / 12.0)) * std::exp2(cent / 1200.0), 0.25, 4.0);
            return m;
        };
        while (links < a.chain.size() && t > changeS(p, a, links)) ++links;
        moves[g] = moveOf(links);
        if (links > 0)
        {
            const std::size_t k = links - 1;
            const ChangeTimes change = changeTimes(p, a, k);
            const double began = changeS(p, a, k), x = moved(t, began, motionS(p, a, k, change.lipS));
            if (x < 1.0) moves[g] = between(moveOf(k), moves[g], x);
            if (!a.chain[k].tongued && !change.step && p.slurDip > 0.0)
                moves[g].embouchure.pressurePa *= 1.0 - p.slurDip * (1.0 - moved(t, began, motionS(p, a, k, p.slurDipS))) * moved(t, began, 0.002);
        }
        if (p.rank)
        {
            running += (a.tremulant.at(frame) - running) * (1.0 - std::exp(-1e-3 / (p.tremulantS / 3.0)));
            if (running > 1e-6) moves[g].embouchure.pressurePa *= 1.0 + running * p.tremulantDepth * std::sin(2.0 * kPi * p.tremulantHz * t + a.tremulantPhase);
        }
        if (const double covered = coveredAt(p, a, t); covered > 0.0) moves[g].embouchure.pressurePa *= (1.0 - covered) * (1.0 - covered);
    }
    return moves;
}

/// The shutters of a swell box: softer and duller the further they are closed; open they leave the sound as it is.
void closeShutters(const JetPipePerformance& p, const JetPipeStroke& a, std::vector<float>& tone)
{
    if (!p.rank || (a.swell.lane.points.empty() && a.swell.value >= 1.0)) return;
    const double part = 1.0 - std::exp(-2.0 * kPi * p.swellClosedHz / a.rate);
    double low = 0.0;
    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        const double open = std::clamp(a.swell.at(static_cast<Frames>(i)), 0.0, 1.0), x = tone[i];
        low += part * (x - low);
        tone[i] = static_cast<float>(std::pow(10.0, p.swellClosedDb * (1.0 - open) / 20.0) * (low + open * (x - low)));
    }
}

}  // namespace

FlutePipes pipesOf(const JetPipePerformance& p)
{
    if (!p.rank) return FlutePipes(p.instrument);
    PipeScale s = p.scale;
    s.celsius = p.instrument.celsius;
    return FlutePipes(s, p.noteMin, p.noteMax);
}

double mouthAreaAt(const JetPipePerformance& p, const Mouth& mouth, int note)
{
    if (p.mouthAreaM2 > 0.0) return p.mouthAreaM2;
    if (p.openLowM <= 0.0) return valueAtNote(p.way, note, Scale::Logarithmic) * valueAtNote(p.openingFf, note, Scale::Logarithmic);
    const double x = std::clamp(static_cast<double>(note - p.openLowKey) / std::max(1, p.openHighKey - p.openLowKey), 0.0, 1.0);
    return segment(mouth.holeOutRadiusM, p.openLowM + x * (p.openHighM - p.openLowM));
}

JetEmbouchure jetEmbouchureAt(const JetPipePerformance& p, int note, double strength, double lip)
{
    const auto between = [&](const Curve& soft, const Curve& loud) {
        return geometric(valueAtNote(soft, note, Scale::Logarithmic), valueAtNote(loud, note, Scale::Logarithmic), strength);
    };
    const double firm = std::clamp(lip, -1.0, 1.0), aimPp = valueAtNote(p.aimPp, note, Scale::Linear), aimFf = valueAtNote(p.aimFf, note, Scale::Linear);
    JetEmbouchure e;
    e.pressurePa = between(p.pressurePp, p.pressureFf);
    e.openingM = between(p.openingPp, p.openingFf) * std::pow(p.lipReach, -firm);
    e.massFactor = valueAtNote(p.mass, note, Scale::Logarithmic);
    e.jet.heightM = p.lipRatio > 0.0 ? e.openingM / p.lipRatio : p.slitM * std::exp2(p.slitPerOctave * (60 - note) / 12.0);
    e.jet.wayM = valueAtNote(p.way, note, Scale::Logarithmic);
    e.jet.aim = aimPp + strength * (aimFf - aimPp) + firm * p.lipAim;
    e.jet.meets = p.edgeWidthM > 0.0 ? std::min(1.0, e.openingM / p.edgeWidthM) : 1.0;
    e.jet.velocity = std::sqrt(2.0 * e.pressurePa / airAt(p.instrument.celsius).density);
    return e;
}

double correctionAt(const JetPipePerformance& p, int note, double strength)
{
    return betweenStrengths(p.correctionPp, p.correctionMf, p.correctionFf, note, strength);
}

bool isTuned(const JetPipePerformance& p)
{
    const Curve* needed[] = {&p.pressurePp, &p.pressureFf, &p.openingPp, &p.openingFf, &p.way, &p.aimPp, &p.aimFf, &p.mass};
    return std::none_of(std::begin(needed), std::end(needed), [](const Curve* c) { return c->points.empty(); });
}

double airFlowAt(const JetPipePerformance& p, int note, double strength)
{
    if (p.rank || !isTuned(p) || fingeringFor(p.instrument, note) == nullptr) return 0.0;
    const JetEmbouchure e = jetEmbouchureAt(p, note, std::clamp(strength, 0.0, 1.0));
    return 1000.0 * e.jet.velocity * e.openingM * e.jet.heightM;
}

void moveHead(const JetPipePerformance& p, int note, double semitones, JetEmbouchure& e, double& cent)
{
    const double way = std::clamp(semitones, -2.0, 0.5), part = way < 0.0 ? std::min(1.0, -way) : 2.0 * way;
    const double byAir = valueAtNote(way < 0.0 ? p.headLowCent : p.headHighCent, note, Scale::Linear);
    if (byAir != 0.0) e.massFactor *= std::pow(way < 0.0 ? p.headLow : p.headHigh, part);  // a key whose register does not bear it goes by the tube alone
    cent += 100.0 * way - part * byAir;
}

void computeJetPipe(const JetPipePerformance& p, const FlutePipes& pipes, const JetPipeStroke& stroke, Frames frames, std::vector<float>& tone, JetPipeInner* inner)
{
    const std::optional<JetPipeStroke> shorter = playable(stroke, [&](int key) { return pipes.at(key) != nullptr; });
    const JetPipeStroke& a = shorter ? *shorter : stroke;
    tone.assign(static_cast<std::size_t>(std::max<Frames>(0, frames)), 0.0f);
    const FlutePipes::Note* note = pipes.at(a.note);
    if (note == nullptr || !isTuned(p) || tone.empty() || a.rate <= 0) return;

    const std::vector<Move> moves = movesOf(p, pipes, a, static_cast<std::size_t>(1000.0 * static_cast<double>(tone.size()) / a.rate) + 3);
    std::vector<double> speeds(moves.size());
    std::transform(moves.begin(), moves.end(), speeds.begin(), [](const Move& m) { return m.speed; });
    Clock clock(std::move(speeds), 0.0);
    const std::shared_ptr<const Reader> reader = Reader::at(a.rate, clock.semitones());
    const std::size_t lead = reader->half();  // silence in front of the note, for the reader
    const std::size_t steps = static_cast<std::size_t>(clock.end()) + reader->half() + 2;

    const Mouth& mouth = note->flute->mouth;
    const Air& air = pipes.air();
    const double area = moves.front().areaM2, rise = std::max(1e-3, std::min(p.attackS, p.attackPeriods / a.hz));
    /// The jet at `t` ms of the note, with the pressure that has come up by then.
    struct Now
    {
        AirJet jet;
        double massFactor = 1.0;
        double jetArea = 0.0;
        double areaM2 = 0.0;
    };
    const double releaseS = a.tongueEnds ? p.staccatoTongueS : p.releaseS;
    const auto at = [&](double t) {
        const double x = std::clamp(t, 0.0, static_cast<double>(moves.size() - 1)), s = 1e-3 * t;
        const auto g = std::min(static_cast<std::size_t>(x), moves.size() - 2);
        const JetEmbouchure &e = moves[g].embouchure, &f = moves[g + 1].embouchure;
        const double w = x - static_cast<double>(g);
        const auto mix = [w](double from, double to) { return from + w * (to - from); };
        const double up = std::clamp(s / rise, 0.0, 1.0), held = s <= a.holdS ? 1.0 : 1.0 - moved(s, a.holdS, releaseS);
        Now n;
        n.jet = {std::sqrt(2.0 * mix(e.pressurePa, f.pressurePa) * up * up * (3.0 - 2.0 * up) * held / air.density), mix(e.jet.heightM, f.jet.heightM),
                 mix(e.jet.wayM, f.jet.wayM), mix(e.jet.aim, f.jet.aim), mix(e.jet.meets, f.jet.meets)};
        n.massFactor = mix(e.massFactor, f.massFactor);
        n.jetArea = mix(e.openingM, f.openingM) * n.jet.heightM;
        n.areaM2 = mix(moves[g].areaM2, moves[g + 1].areaM2);
        return n;
    };

    JetRun run({area, lumpedMass(mouth)}, air, Pipe(note->filter));
    std::optional<RandomSequence> random;
    std::optional<JetNoise> noise;
    if (a.seed != 0 && p.jetNoise > 0.0) random.emplace(std::uint64_t{a.seed} | std::uint64_t{1} << 32), noise.emplace(kPipeRate, p.jetNoiseQ, p.jetNoisePlace);
    std::vector<Sounding> sounding{{note->filter, 0, {}, {}}};
    sounding.front().forward.reserve(steps);
    std::size_t link = 0;  // the next change of the fingering …
    const auto due = [&](std::size_t k) { return k < a.chain.size() ? changeS(p, a, k) : std::numeric_limits<double>::infinity(); };
    double changeAt = due(0);  // … and its time
    std::vector<double> flow, displacement, blown;
    if (inner != nullptr) flow.resize(lead + steps), displacement.resize(lead + steps), blown.resize(lead + steps);
    double t0 = clock.timeAt(0);
    Now now = at(t0);
    run.move(now.jet, now.massFactor, 0, now.areaM2);
    for (std::size_t from = 0; from < steps; from += kGridStep)
    {
        const double t1 = clock.timeAt(from + kGridStep);
        const Now next = at(t1);
        run.move(next.jet, next.massFactor, kGridStep, next.areaM2);
        for (std::size_t k = 0; k < kGridStep && from + k < steps; ++k)
        {
            const std::size_t i = from + k;
            const double x = static_cast<double>(k) / kGridStep, u = run.jetVelocity(), jetArea = now.jetArea + x * (next.jetArea - now.jetArea);
            double jump = 0.0;
            if (noise)
            {
                noise->setVelocity(u / now.jet.wayM);
                jump = p.jetNoise * jetArea / now.areaM2 * 0.5 * air.density * u * u * noise->step(*random);
            }
            if (const double t = 1e-3 * (t0 + x * (t1 - t0)); t >= changeAt)
            {
                if (!run.changing())
                {
                    const std::shared_ptr<const PipeFilter> filter = pipes.at(a.chain[link].note)->filter;
                    run.beginChange(Pipe(filter));
                    sounding.back().gain.resize(sounding.back().forward.size(), 1.0);
                    sounding.push_back({filter, i, {}, {}});
                }
                const double part = (t - changeAt) / motionS(p, a, link, changeTimes(p, a, link).fingerS);
                if (part < 1.0) run.turn(part);
                else run.endChange(), changeAt = due(++link);
            }
            double push = 0.0;
            if (const double n = a.hz * 1e-3 * (t0 + x * (t1 - t0)); n < p.tonguePushPeriods)
                push = p.tonguePush * std::sin(2.0 * kPi * n) * (0.5 + 0.5 * std::cos(kPi * n / p.tonguePushPeriods));
            const double wave = run.step(jump, push);
            if (run.changing())
            {
                Sounding &old = sounding[sounding.size() - 2], &fresh = sounding.back();
                old.forward.push_back(wave), old.gain.push_back(run.oldGain());
                fresh.forward.push_back(run.nextForward()), fresh.gain.push_back(run.nextGain());
            }
            else sounding.back().forward.push_back(wave);
            if (inner != nullptr) flow[lead + i] = run.mouthFlow(), displacement[lead + i] = run.displacement(), blown[lead + i] = u * jetArea;
        }
        now = next;
        t0 = t1;
    }

    std::vector<double> outside = soundOf(sounding, steps);
    outside.insert(outside.begin(), lead, 0.0);
    if (inner != nullptr) inner->mouthFlowM3S.resize(tone.size()), inner->displacementM.resize(tone.size()), inner->airFlowM3S.resize(tone.size());
    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        const double t = 1000.0 * static_cast<double>(i) / a.rate;
        const auto g = static_cast<std::size_t>(t);
        const double x = t - static_cast<double>(g);
        const Move &from = moves[g], &to = moves[g + 1];
        const double place = static_cast<double>(lead) + clock.at(g) + kGridStep * x * (from.speed + 0.5 * x * (to.speed - from.speed));
        tone[i] = static_cast<float>((from.level + x * (to.level - from.level)) * reader->read(outside, place) / p.outputReference);
        if (inner != nullptr)
            inner->mouthFlowM3S[i] = reader->read(flow, place), inner->displacementM[i] = reader->read(displacement, place), inner->airFlowM3S[i] = reader->read(blown, place);
    }
    closeShutters(p, a, tone);
}

}  // namespace lumi::core_models::woodwind
