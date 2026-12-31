/**
 * @file ToneJob.cpp
 * @brief InstrumentCore: the tone job (IK2-3 a)
 */
#include "InstrumentCore/ToneJob.hpp"

#include "InstrumentCore/Strike.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::core_models
{

const Lane* findLane(const ToneJob& job, std::string_view name)
{
    for (const Lane& s : job.lanes)
        if (s.name == name) return &s;
    return nullptr;
}

double laneValue(const Lane& lane, Frames frame, double without)
{
    const auto& p = lane.points;
    if (p.empty()) return without;
    if (frame <= p.front().frame) return p.front().value;
    if (frame >= p.back().frame) return p.back().value;
    const auto top = std::upper_bound(p.begin(), p.end(), frame, [](Frames f, const LanePoint& q) { return f < q.frame; });
    const LanePoint& b = *top;
    const LanePoint& a = *(top - 1);
    if (b.frame == a.frame) return b.value;
    const double t = static_cast<double>(frame - a.frame) / static_cast<double>(b.frame - a.frame);
    return a.value + t * (b.value - a.value);
}

ToneJob singleNote(int note, double hz, int velocityLevel, Frames hold, Frames frames, double rate)
{
    ToneJob job;
    job.rate = rate;
    job.velocityLevel = velocityLevel;
    job.frames = frames;
    job.notes.push_back(ChainNote{0, hold, note, hz, Slur::New});
    return job;
}

std::vector<std::string> checkJob(const ToneJob& job)
{
    std::vector<std::string> errorText;
    if (!(job.rate > 0.0) || !std::isfinite(job.rate)) errorText.push_back("rate must be positive");
    if (job.velocityLevel < kVelocityLevelMin || job.velocityLevel > 0) errorText.push_back("velocityLevel outside -40 ... 0");
    if (job.frames < 0) errorText.push_back("frames negative");
    if (job.vibratoRate && (!(*job.vibratoRate > 0.0) || !std::isfinite(*job.vibratoRate))) errorText.push_back("vibratoRate must be positive");
    if (!std::isfinite(job.vibratoPhase)) errorText.push_back("vibratoPhase must be finite");
    for (std::size_t i = 0; i < job.notes.size(); ++i)
    {
        const ChainNote& n = job.notes[i];
        const std::string where = "note " + std::to_string(i);
        if (n.end <= n.start) errorText.push_back(where + ": end not after start");
        if (n.note < 0 || n.note > 127) errorText.push_back(where + ": note outside 0 ... 127");
        if (!(n.hz > 0.0) || !std::isfinite(n.hz)) errorText.push_back(where + ": hz must be positive");
        if (i > 0 && n.start < job.notes[i - 1].start) errorText.push_back(where + ": not ordered by start");
        if (n.stringIndex < -1) errorText.push_back(where + ": string below -1");
        if (n.fret < -1) errorText.push_back(where + ": fret below -1");
        if (n.fret >= 0 && n.stringIndex < 0) errorText.push_back(where + ": fret without string");
        if (n.partial < 1 || n.partial > kFlageoletPartialMax)
            errorText.push_back(where + ": harmonic outside 1 ... " + std::to_string(kFlageoletPartialMax));
        if (n.direction != StrokeDirection::Down && n.direction != StrokeDirection::Up) errorText.push_back(where + ": unknown stroke direction");
        if (static_cast<int>(n.bowStyle) < static_cast<int>(BowStyle::Arco) || static_cast<int>(n.bowStyle) > static_cast<int>(BowStyle::Pizzicato))
            errorText.push_back(where + ": unknown way of bowing");
        else if (i > 0 && n.slur != Slur::New && (n.bowStyle != BowStyle::Arco || job.notes[i - 1].bowStyle != BowStyle::Arco))
            errorText.push_back(where + ": only arco notes can be bound");
        if (n.slur != Slur::New && n.slur != Slur::Legato && n.slur != Slur::Slide && n.slur != Slur::Soft)
            errorText.push_back(where + ": unknown binding");
        else if (i == 0 && n.slur != Slur::New) errorText.push_back(where + ": the first note cannot be bound");
        if (n.endGesture != EndGesture::None && n.endGesture != EndGesture::Fall && n.endGesture != EndGesture::Doit)
            errorText.push_back(where + ": unknown end gesture");
        if (n.trill.semitones < 0 || n.trill.semitones > kTrillSemitonesMax) errorText.push_back(where + ": trill outside 0 ... " + std::to_string(kTrillSemitonesMax));
        if (!(n.trill.rate >= kTrillRateMin && n.trill.rate <= kTrillRateMax) || !(n.trill.startS >= 0.0) || !std::isfinite(n.trill.startS))
            errorText.push_back(where + ": rate or start of the trill outside its limits");
        if (n.velocityLevel && (*n.velocityLevel < kVelocityLevelMin || *n.velocityLevel > 0)) errorText.push_back(where + ": velocityLevel outside -40 ... 0");
    }
    if (job.bridge)
        for (const std::string& f : checkBridge(*job.bridge)) errorText.push_back("bridge: " + f);
    for (const std::shared_ptr<const Bridge>& other : job.otherBridges)
        if (other)
            for (const std::string& f : checkBridge(*other)) errorText.push_back("other bridge: " + f);
    for (std::size_t i = 0; i < job.lanes.size(); ++i)
    {
        const Lane& s = job.lanes[i];
        for (std::size_t k = 1; k < s.points.size(); ++k)
            if (s.points[k].frame < s.points[k - 1].frame)
            {
                errorText.push_back("track " + s.name + ": points not ordered by frame");
                break;
            }
        for (std::size_t j = 0; j < i; ++j)
            if (job.lanes[j].name == s.name)
            {
                errorText.push_back("track " + s.name + ": named twice");
                break;
            }
    }
    return errorText;
}

}  // namespace lumi::core_models
