/**
 * @file Editing.cpp
 * @brief Composer: move clips, drag them at the edges, delete them (stage C3a)
 */

#include "composer/Editing.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <vector>

namespace lumi::composer
{

namespace
{
using Clips = std::vector<VisualClip>;

/// The channel and its clip — nullptr if one of them does not exist.
Clips* clipsOf(Composition& composition, int channel, int clip)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return nullptr;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return nullptr;
    return &k.clips;
}

void moveBy(VisualClip& clip, std::int64_t delta)
{
    clip.startMs += delta;
    clip.endMs += delta;
}

/// Hold: the start that is nearest to `request` and at which a clip
/// of length `duration` fits between the others. Behind the last one there is always room.
std::int64_t nearestSlot(const Clips& other, std::int64_t request, std::int64_t duration)
{
    std::int64_t best = -1;
    std::int64_t distance = std::numeric_limits<std::int64_t>::max();
    const auto check = [&](std::int64_t from, std::int64_t to) {
        if (to - from < duration) return;
        const std::int64_t slot = std::clamp(request, from, to - duration);
        const std::int64_t a = std::llabs(slot - request);
        if (a < distance)
        {
            distance = a;
            best = slot;
        }
    };
    std::int64_t free = 0;
    for (const VisualClip& o : other)
    {
        check(free, o.startMs);
        free = std::max(free, o.endMs);
    }
    const std::int64_t back = std::max(request, free);
    if (best < 0 || std::llabs(back - request) < distance) best = back;
    return best;
}

/// Shorten: everything within [from, to) gives way. Of a clip that encloses
/// the range entirely, the front part remains.
void shorten(Clips& other, std::int64_t from, std::int64_t to)
{
    for (VisualClip& o : other)
    {
        if (o.endMs <= from || o.startMs >= to) continue;
        if (o.startMs < from)
            setLimits(o, o.startMs, from);
        else if (o.endMs > to)
            setLimits(o, to, o.endMs);
        else
            o.endMs = o.startMs;  // completely covered
    }
    other.erase(std::remove_if(other.begin(), other.end(),
                                [](const VisualClip& o) { return o.durationMs() < kMinClipMs; }),
                 other.end());
}

/// Pushing to the left: the first `n` clips lie to the left of the edge `limit`
/// and give way to it. Returns by how much the edge has to move to the right
/// because there was no more room at the start of the timeline.
std::int64_t pushLeft(Clips& other, int n, std::int64_t limit)
{
    int pushed = 0;
    for (int i = n - 1; i >= 0; --i)
    {
        VisualClip& o = other[static_cast<std::size_t>(i)];
        if (o.endMs <= limit) break;
        moveBy(o, limit - o.endMs);
        limit = o.startMs;
        ++pushed;
    }
    if (pushed == 0) return 0;
    const std::int64_t front = other[static_cast<std::size_t>(n - pushed)].startMs;
    if (front >= 0) return 0;
    for (int i = n - pushed; i < n; ++i) moveBy(other[static_cast<std::size_t>(i)], -front);
    return -front;
}

/// Pushing to the right: the clips from slot `n` on give way to the edge `limit`.
void pushRight(Clips& other, int n, std::int64_t limit)
{
    for (int i = n; i < static_cast<int>(other.size()); ++i)
    {
        VisualClip& o = other[static_cast<std::size_t>(i)];
        if (o.startMs >= limit) break;
        moveBy(o, limit - o.startMs);
        limit = o.endMs;
    }
}

/// Sort the edited clip back in; returns its slot.
int insertInto(Clips& other, VisualClip self)
{
    const auto place = std::find_if(other.begin(), other.end(), [&self](const VisualClip& o) {
        return o.startMs >= self.startMs;
    });
    const int slot = static_cast<int>(place - other.begin());
    other.insert(place, std::move(self));
    return slot;
}

/// Place the clip `self` (not in `other`) at `start`, according to the rule
/// `impulse`. `left` = how many of the others lie to its left for pushing;
/// -1 = determine from the position (those whose center lies before its own).
int placeClip(Clips& other, VisualClip self, std::int64_t start, Collision impulse, int left)
{
    const std::int64_t duration = self.durationMs();
    if (left < 0)
    {
        left = 0;
        for (const VisualClip& o : other)
            if (o.startMs + o.endMs < 2 * start + duration) ++left;
    }
    switch (impulse)
    {
        case Collision::Hold:
            start = nearestSlot(other, start, duration);
            break;
        case Collision::Shorten:
            shorten(other, start, start + duration);
            break;
        case Collision::Move:
            start += pushLeft(other, left, start);
            pushRight(other, left, start + duration);
            break;
    }
    self.startMs = start;
    self.endMs = start + duration;
    return insertInto(other, std::move(self));
}

/// A length that has been set grows along when a clip extends beyond it.
void adjustLength(Composition& composition)
{
    if (composition.lengthMs <= 0) return;
    for (const Channel& k : composition.channels)
        for (const VisualClip& c : k.clips)
            composition.lengthMs = std::max(composition.lengthMs, c.endMs);
}
}  // namespace

void setLimits(VisualClip& clip, std::int64_t startMs, std::int64_t endMs)
{
    // The fades are attached to their edges, the segments to their share — and
    // all keep their set extent (Patrik's decision, S96). What no longer
    // has room is compressed by `VisualClip::distribution` when computing.
    // Audio: if something is taken away at the front, the song starts correspondingly later —
    // what remains is heard at the same position. (For the image the onset
    // does not count; `sanitize` and the file do not know it there.)
    clip.onsetMs = std::max<std::int64_t>(0, clip.onsetMs + (startMs - clip.startMs));
    clip.startMs = startMs;
    clip.endMs = startMs + std::max<std::int64_t>(0, endMs - startMs);
}

int moveClip(Composition& composition, int channel, int clip, std::int64_t newStartMs,
                   Collision impulse)
{
    return shiftClip(composition, channel, clip, channel, newStartMs, impulse);
}

int shiftClip(Composition& composition, int fromChannel, int clip, int toChannel,
                 std::int64_t newStartMs, Collision impulse)
{
    Clips* source = clipsOf(composition, fromChannel, clip);
    if (source == nullptr) return -1;
    // a clip only changes into a channel of its kind: image to image, audio to audio
    if (toChannel < 0 || toChannel >= static_cast<int>(composition.channels.size()) ||
        composition.channels[static_cast<std::size_t>(toChannel)].kind !=
            composition.channels[static_cast<std::size_t>(fromChannel)].kind)
        return -1;
    VisualClip self = (*source)[static_cast<std::size_t>(clip)];
    source->erase(source->begin() + clip);
    Clips* clips = &composition.channels[static_cast<std::size_t>(toChannel)].clips;

    // In its own channel the previous predecessors are to the left.
    const int slot = placeClip(*clips, std::move(self), std::max<std::int64_t>(0, newStartMs),
                                impulse, toChannel == fromChannel ? clip : -1);
    adjustLength(composition);
    return slot;
}

int dragEdge(Composition& composition, int channel, int clip, bool left, std::int64_t timeMs,
               Collision impulse)
{
    Clips* clips = clipsOf(composition, channel, clip);
    if (clips == nullptr) return -1;
    VisualClip self = (*clips)[static_cast<std::size_t>(clip)];
    clips->erase(clips->begin() + clip);
    // Audio: the clip never shows more than the song has — not before the start
    // of the song at the front, not beyond its end at the back
    const bool tone = composition.channels[static_cast<std::size_t>(channel)].kind == ChannelKind::Audio;
    if (tone)
    {
        if (left)
            timeMs = std::max(timeMs, self.startMs - self.onsetMs);
        else if (self.sourceMs > 0)
            timeMs = std::min(timeMs, self.startMs + (self.sourceMs - self.onsetMs));
    }

    if (left)
    {
        std::int64_t t = std::clamp<std::int64_t>(timeMs, 0, self.endMs - kMinClipMs);
        switch (impulse)
        {
            case Collision::Hold:
                if (clip > 0) t = std::max(t, (*clips)[static_cast<std::size_t>(clip - 1)].endMs);
                break;
            case Collision::Shorten:
                shorten(*clips, t, self.endMs);
                break;
            case Collision::Move:
                t += pushLeft(*clips, clip, t);
                t = std::min(t, self.endMs - kMinClipMs);
                break;
        }
        setLimits(self, t, self.endMs);
    }
    else
    {
        std::int64_t t = std::max(timeMs, self.startMs + kMinClipMs);
        switch (impulse)
        {
            case Collision::Hold:
                if (clip < static_cast<int>(clips->size()))
                    t = std::min(t, (*clips)[static_cast<std::size_t>(clip)].startMs);
                break;
            case Collision::Shorten:
                shorten(*clips, self.startMs, t);
                break;
            case Collision::Move:
                pushRight(*clips, clip, t);
                break;
        }
        setLimits(self, self.startMs, t);
    }
    const int slot = insertInto(*clips, std::move(self));
    adjustLength(composition);
    return slot;
}

bool deleteClip(Composition& composition, int channel, int clip)
{
    Clips* clips = clipsOf(composition, channel, clip);
    if (clips == nullptr) return false;
    clips->erase(clips->begin() + clip);
    return true;
}

namespace
{
/// Put a new clip into a channel of the kind `art` — the shared way
/// for presets and songs.
int insert(Composition& composition, int channel, ChannelKind kind, const QString& file,
             std::int64_t startMs, std::int64_t durationMs, std::int64_t sourceMs, Collision impulse);
}  // namespace

int insertClip(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t durationMs, Collision impulse)
{
    return insert(composition, channel, ChannelKind::Visual, file, startMs, durationMs, 0, impulse);
}

int insertSong(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t songMs, Collision impulse)
{
    // without a known length: as long as a new image clip. A loop is one pass long
    // at first (`songMs`) and can be dragged to any greater
    // length: it carries no song length.
    return insert(composition, channel, ChannelKind::Audio, file, startMs, songMs > 0 ? songMs : kNewClipMs,
                    isLoop(file) ? 0 : std::max<std::int64_t>(0, songMs), impulse);
}

namespace
{
int insert(Composition& composition, int channel, ChannelKind kind, const QString& file,
             std::int64_t startMs, std::int64_t durationMs, std::int64_t sourceMs, Collision impulse)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return -1;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (k.kind != kind) return -1;

    std::int64_t start = std::max<std::int64_t>(0, startMs);
    std::int64_t duration = std::max(durationMs, kMinClipMs);
    if (impulse == Collision::Hold)
    {
        // If the clip falls into a free area, it reaches at most to the next clip.
        bool free = true;
        std::int64_t next = std::numeric_limits<std::int64_t>::max();
        for (const VisualClip& o : k.clips)
        {
            if (o.startMs <= start && start < o.endMs) free = false;
            if (o.startMs > start) next = std::min(next, o.startMs);
        }
        if (free && next - start >= kMinClipMs) duration = std::min(duration, next - start);
    }
    VisualClip fresh;
    fresh.file = file;
    fresh.startMs = start;
    fresh.endMs = start + duration;
    fresh.sourceMs = sourceMs;
    const int slot = placeClip(k.clips, std::move(fresh), start, impulse, -1);
    adjustLength(composition);
    return slot;
}
}  // namespace

int insertCopy(Composition& composition, int channel, ChannelKind kind, const Clip& templateValue,
                  std::int64_t startMs, Collision impulse)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return -1;
    Channel& k = composition.channels[static_cast<std::size_t>(channel)];
    if (k.kind != kind) return -1;
    // Fades are attached to the edges, segments to their share, the onset to the
    // song: everything moves with the clip if only start and end shift.
    Clip fresh = templateValue;
    const std::int64_t duration = std::max(templateValue.durationMs(), kMinClipMs);
    const std::int64_t start = std::max<std::int64_t>(0, startMs);
    fresh.startMs = start;
    fresh.endMs = start + duration;
    const int slot = placeClip(k.clips, std::move(fresh), start, impulse, -1);
    adjustLength(composition);
    return slot;
}

int insertChannel(Composition& composition, const QString& name, ChannelKind kind)
{
    Channel fresh;
    fresh.kind = kind;
    fresh.name = name;
    if (fresh.name.isEmpty())
    {
        // Image channels are named CH1, CH2 ...; audio channels A1, A2 ...
        const QString pattern = kind == ChannelKind::Audio ? QStringLiteral("A%1") : QStringLiteral("CH%1");
        for (int n = 1; fresh.name.isEmpty(); ++n)
        {
            const QString candidate = pattern.arg(n);
            const bool assign =
                std::any_of(composition.channels.begin(), composition.channels.end(),
                            [&candidate](const Channel& k) { return k.name == candidate; });
            if (!assign) fresh.name = candidate;
        }
    }
    // S100 (Patrik's decision K1 b): the next free color of the series of its kind
    fresh.color = composition.freeColor(kind);
    composition.channels.push_back(std::move(fresh));
    return static_cast<int>(composition.channels.size()) - 1;
}

bool deleteChannel(Composition& composition, int channel)
{
    if (channel < 0 || channel >= static_cast<int>(composition.channels.size())) return false;
    composition.channels.erase(composition.channels.begin() + channel);
    return true;
}

bool moveChannel(Composition& composition, int from, int to)
{
    const int count = static_cast<int>(composition.channels.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) return false;
    auto& k = composition.channels;
    if (from < to)
        std::rotate(k.begin() + from, k.begin() + from + 1, k.begin() + to + 1);
    else
        std::rotate(k.begin() + to, k.begin() + from, k.begin() + from + 1);
    return true;
}

bool isSortedByKind(const Composition& composition, bool visualFirst)
{
    const ChannelKind first = visualFirst ? ChannelKind::Visual : ChannelKind::Audio;
    bool secondSeen = false;
    for (const Channel& k : composition.channels)
    {
        if (k.kind != first)
            secondSeen = true;
        else if (secondSeen)
            return false;  // a channel of the first kind behind one of the second
    }
    return true;
}

std::vector<int> sortByKind(Composition& composition, bool visualFirst)
{
    if (isSortedByKind(composition, visualFirst)) return {};
    const ChannelKind first = visualFirst ? ChannelKind::Visual : ChannelKind::Audio;
    const int count = static_cast<int>(composition.channels.size());
    // the old slots in the new order — stable: within a kind everything stays
    std::vector<int> order(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) order[static_cast<std::size_t>(i)] = i;
    std::stable_partition(order.begin(), order.end(), [&](int old) {
        return composition.channels[static_cast<std::size_t>(old)].kind == first;
    });
    std::vector<Channel> fresh;
    fresh.reserve(composition.channels.size());
    std::vector<int> slot(static_cast<std::size_t>(count), -1);
    for (int n = 0; n < count; ++n)
    {
        const int old = order[static_cast<std::size_t>(n)];
        slot[static_cast<std::size_t>(old)] = n;
        fresh.push_back(std::move(composition.channels[static_cast<std::size_t>(old)]));
    }
    composition.channels = std::move(fresh);
    return slot;
}

int slotAfterMove(int channel, int from, int to)
{
    if (channel < 0 || from == to) return channel;
    if (channel == from) return to;
    if (from < to && channel > from && channel <= to) return channel - 1;
    if (to < from && channel >= to && channel < from) return channel + 1;
    return channel;
}

Composition newComposition()
{
    Composition k;
    (void)insertChannel(k);
    return k;
}

bool readFades(const VisualClip& clip, Fades& fades)
{
    fades = Fades{};
    // a shape with points of its own does not present itself as a curve shape with handles
    if ((clip.in.durationMs > 0 && !simple(clip.in.shape)) ||
        (clip.out.durationMs > 0 && !simple(clip.out.shape)))
        return false;
    if (clip.in.durationMs > 0)
    {
        fades.fadeInMs = clip.in.durationMs;
        fades.fadeInShape = clip.in.shape.points.front().shape;
        fades.fadeInBezier = clip.in.shape.points.front().bezier;
    }
    if (clip.out.durationMs > 0)
    {
        fades.fadeOutMs = clip.out.durationMs;
        fades.fadeOutShape = clip.out.shape.points.front().shape;
        fades.fadeOutBezier = clip.out.shape.points.front().bezier;
    }
    return true;
}

void setFades(VisualClip& clip, const Fades& fades)
{
    clip.in = {std::max<std::int64_t>(0, fades.fadeInMs),
                simpleFade(fades.fadeInShape, fades.fadeInBezier)};
    clip.out = {std::max<std::int64_t>(0, fades.fadeOutMs),
                simpleFade(fades.fadeOutShape, fades.fadeOutBezier)};
}

void bakeLength(VisualClip& clip)
{
    const Distribution v = clip.distribution();
    const std::int64_t duration = clip.durationMs();
    if (v.in.compressed) clip.in.durationMs = v.in.extentMs();
    if (v.out.compressed) clip.out.durationMs = v.out.extentMs();
    for (std::size_t i = 0; i < clip.pieces.size(); ++i)
    {
        if (!v.pieces[i].compressed) continue;
        clip.pieces[i].extentMs = v.pieces[i].extentMs();
        if (duration > 0)
            clip.pieces[i].placement = static_cast<double>(v.pieces[i].fromMs + v.pieces[i].toMs) /
                                   (2.0 * static_cast<double>(duration));
    }
}

bool hasPart(const VisualClip& clip, Part part)
{
    switch (part.kind)
    {
        case PartKind::In: return clip.in.durationMs > 0;
        case PartKind::Off: return clip.out.durationMs > 0;
        case PartKind::Segment:
            return part.piece >= 0 && part.piece < static_cast<int>(clip.pieces.size());
        case PartKind::None: break;
    }
    return false;
}

Area rangeOf(const VisualClip& clip, Part part)
{
    if (!hasPart(clip, part)) return {};
    const Distribution v = clip.distribution();
    if (part.kind == PartKind::In) return v.in;
    if (part.kind == PartKind::Off) return v.out;
    return v.pieces[static_cast<std::size_t>(part.piece)];
}

Part partAt(const VisualClip& clip, std::int64_t timeInClipMs)
{
    // the same order as `VisualClip::levelAt`
    const Distribution v = clip.distribution();
    if (v.in.extentMs() > 0 && timeInClipMs < v.in.toMs) return {PartKind::In, -1};
    if (v.out.extentMs() > 0 && timeInClipMs >= v.out.fromMs) return {PartKind::Off, -1};
    for (int i = 0; i < static_cast<int>(v.pieces.size()); ++i)
    {
        const Area& b = v.pieces[static_cast<std::size_t>(i)];
        if (b.extentMs() > 0 && timeInClipMs >= b.fromMs && timeInClipMs < b.toMs)
            return {PartKind::Segment, i};
    }
    return {};
}

int insertSegment(VisualClip& clip, std::int64_t centerMs)
{
    const std::int64_t duration = std::max<std::int64_t>(1, clip.durationMs());
    ClipSegment fresh;
    fresh.placement = std::clamp(static_cast<double>(centerMs) / static_cast<double>(duration), 0.0, 1.0);
    fresh.extentMs = std::max<std::int64_t>(1, std::min(kNewSegmentMs, duration / 4));
    clip.pieces.push_back(std::move(fresh));
    return static_cast<int>(clip.pieces.size()) - 1;
}

bool deleteSegment(VisualClip& clip, int piece)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    clip.pieces.erase(clip.pieces.begin() + piece);
    return true;
}

Area clearanceOf(const VisualClip& clip, int piece)
{
    Area space{0, std::max<std::int64_t>(0, clip.durationMs()), false};
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return space;
    const Distribution v = clip.distribution();
    const Area& self = v.pieces[static_cast<std::size_t>(piece)];
    const std::int64_t center = self.fromMs + self.toMs;  // duplicate — good enough for comparing
    if (v.in.extentMs() > 0) space.fromMs = std::max(space.fromMs, v.in.toMs);
    if (v.out.extentMs() > 0) space.toMs = std::min(space.toMs, v.out.fromMs);
    for (int j = 0; j < static_cast<int>(v.pieces.size()); ++j)
    {
        if (j == piece) continue;
        const Area& b = v.pieces[static_cast<std::size_t>(j)];
        if (b.extentMs() <= 0) continue;
        const std::int64_t otherCenterTwice = b.fromMs + b.toMs;
        // with equal centers the slot in the list decides — as when distributing
        if (otherCenterTwice < center || (otherCenterTwice == center && j < piece))
            space.fromMs = std::max(space.fromMs, b.toMs);
        else
            space.toMs = std::min(space.toMs, b.fromMs);
    }
    space.toMs = std::max(space.toMs, space.fromMs);
    return space;
}

bool moveSegment(VisualClip& clip, int piece, std::int64_t centerMs)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    bakeLength(clip);
    const std::int64_t duration = clip.durationMs();
    if (duration <= 0) return true;
    ClipSegment& s = clip.pieces[static_cast<std::size_t>(piece)];
    const Area space = clearanceOf(clip, piece);
    const std::int64_t front = s.extentMs / 2;  // the way `distribute` divides the center
    const std::int64_t back = s.extentMs - front;
    const std::int64_t center = space.extentMs() >= s.extentMs
                                   ? std::clamp(centerMs, space.fromMs + front, space.toMs - back)
                                   : (space.fromMs + space.toMs) / 2;
    s.placement = std::clamp(static_cast<double>(center) / static_cast<double>(duration), 0.0, 1.0);
    return true;
}

bool setSegmentExtent(VisualClip& clip, int piece, std::int64_t extentMs)
{
    if (piece < 0 || piece >= static_cast<int>(clip.pieces.size())) return false;
    bakeLength(clip);
    const Area self = clip.distribution().pieces[static_cast<std::size_t>(piece)];
    const Area space = clearanceOf(clip, piece);
    const std::int64_t center = (self.fromMs + self.toMs) / 2;
    // the center stays: equally far to both sides, up to the nearer neighbor
    const std::int64_t maximum = 2 * std::min(center - space.fromMs, space.toMs - center);
    ClipSegment& s = clip.pieces[static_cast<std::size_t>(piece)];
    s.extentMs = std::clamp(extentMs, kMinSegmentMs, std::max(kMinSegmentMs, maximum));
    // the center as it is visible (a segment at the edge had been moved inward)
    if (clip.durationMs() > 0)
        s.placement = std::clamp(static_cast<double>(center) / static_cast<double>(clip.durationMs()), 0.0, 1.0);
    return true;
}

const char* curveShapeName(CurveShape shape)
{
    switch (shape)
    {
        case CurveShape::Linear: return "Linear";
        case CurveShape::SCurve: return "S-curve";
        case CurveShape::EaseIn: return "Ease in";
        case CurveShape::EaseOut: return "Ease out";
        case CurveShape::Exponential: return "Exponential";
        case CurveShape::Hold: return "Hold";
        case CurveShape::Bezier: return "Bezier";
    }
    return "Linear";
}

bool same(const Composition& a, const Composition& b)
{
    return asJson(a) == asJson(b);
}

}  // namespace lumi::composer
