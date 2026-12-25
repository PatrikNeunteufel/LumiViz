/**
 * @file Composition.cpp
 * @brief Composer: data model and file `.lvcomp` (stage C1b)
 */

#include "composer/Composition.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

namespace lumi::composer
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-composition");
constexpr int kVersion = 2;  // 2 (S96): fades and segments instead of the point list `levels`

/// File for storage: relative to the folder of the `.lvcomp` if it is below it.
QString forFile(const QString& file, const QString& baseFolder)
{
    if (file.isEmpty() || baseFolder.isEmpty()) return QDir::fromNativeSeparators(file);
    const QString rel = QDir(baseFolder).relativeFilePath(file);
    if (rel.startsWith(QStringLiteral("..")) || QFileInfo(rel).isAbsolute())
        return QDir::fromNativeSeparators(file);
    return rel;
}

QString fromFile(const QString& entry, const QString& baseFolder)
{
    if (entry.isEmpty()) return {};
    if (QFileInfo(entry).isAbsolute() || baseFolder.isEmpty())
        return QDir::cleanPath(QDir::fromNativeSeparators(entry));
    return QDir::cleanPath(QDir(baseFolder).absoluteFilePath(entry));
}

/// The shape of a fade-out from an old file. There the level fell from 1 to 0
/// with the curve shape (1 − f(t)); today a fade runs backward as a fade-out
/// (g(1 − t)). The same contour therefore needs g(u) = 1 − f(1 − u): the shape
/// mirrored at the midpoint.
LevelShape oldFadeOut(CurveShape shape, const BezierHandles& grips)
{
    switch (shape)
    {
        case CurveShape::EaseIn: return simpleFade(CurveShape::EaseOut);
        case CurveShape::EaseOut: return simpleFade(CurveShape::EaseIn);
        case CurveShape::Exponential:  // 1 − (1 − u)^3, exact as a Bézier
            return simpleFade(CurveShape::Bezier, {1.0 / 3.0, 1.0, 2.0 / 3.0, 1.0});
        case CurveShape::Bezier:
            return simpleFade(CurveShape::Bezier,
                                  {1.0 - grips[2], 1.0 - grips[3], 1.0 - grips[0], 1.0 - grips[1]});
        case CurveShape::Hold:
        {
            // full until the very end: read backward, a jump at the start
            LevelShape jump;
            jump.points = {ShapePoint{0.0, 0.0}, ShapePoint{0.0, 1.0}, ShapePoint{1.0, 1.0}};
            return jump;
        }
        case CurveShape::Linear:
        case CurveShape::SCurve: break;  // symmetric in itself
    }
    return simpleFade(shape);
}

}  // namespace

Distribution VisualClip::distribution() const
{
    std::vector<SegmentPlacement> placements;
    placements.reserve(pieces.size());
    for (const ClipSegment& s : pieces) placements.push_back({s.placement, s.extentMs});
    return distribute(durationMs(), in.durationMs, out.durationMs, placements);
}

double VisualClip::levelAt(std::int64_t timeInClipMs) const
{
    const double reason = std::clamp(baseLevel, 0.0, 1.0);
    if (in.durationMs <= 0 && out.durationMs <= 0 && pieces.empty()) return reason;

    const Distribution v = distribution();
    // share 0…1 within the range
    const auto share = [timeInClipMs](const Area& b) {
        return std::clamp(static_cast<double>(timeInClipMs - b.fromMs) / static_cast<double>(b.extentMs()),
                          0.0, 1.0);
    };
    if (v.in.extentMs() > 0 && timeInClipMs < v.in.toMs)
        return reason * fadeLevel(in.shape, share(v.in), false);
    if (v.out.extentMs() > 0 && timeInClipMs >= v.out.fromMs)
        return reason * fadeLevel(out.shape, share(v.out), true);
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const Area& b = v.pieces[i];
        // a segment that reaches the end of the clip also applies exactly there
        const bool behind = timeInClipMs >= b.toMs && b.toMs < durationMs();
        if (b.extentMs() <= 0 || timeInClipMs < b.fromMs || behind) continue;
        // the shape: 1 = the base level stays, 0 = fully deflected
        const double w = pieces[i].shape.value(share(b));
        return pieces[i].flipped ? reason + (1.0 - reason) * (1.0 - w) : reason * w;
    }
    return reason;
}

void VisualClip::setFades(std::int64_t fadeInMs, std::int64_t fadeOutMs, CurveShape shape)
{
    in = {std::max<std::int64_t>(0, fadeInMs), simpleFade(shape)};
    out = {std::max<std::int64_t>(0, fadeOutMs), simpleFade(shape)};
}

double VisualClip::gainFactor() const
{
    return std::pow(10.0, gainDb / 20.0);
}

bool VisualClip::isFullLevel() const
{
    return baseLevel >= 1.0 && in.durationMs <= 0 && out.durationMs <= 0 && pieces.empty();
}

void fromOldPoints(VisualClip& clip, std::vector<OldPoint> points)
{
    clip.baseLevel = 1.0;
    clip.in = {};
    clip.out = {};
    clip.pieces.clear();
    if (points.empty()) return;

    const std::int64_t duration = std::max<std::int64_t>(1, clip.durationMs());
    std::stable_sort(points.begin(), points.end(),
                     [](const OldPoint& a, const OldPoint& b) { return a.timeMs < b.timeMs; });
    for (OldPoint& p : points)
    {
        p.timeMs = std::clamp<std::int64_t>(p.timeMs, 0, duration);
        p.level = std::clamp(p.level, 0.0, 1.0);
    }

    // The pattern the fade handles wrote until S95: two points = one side;
    // three = both, joined in the middle; four = both.
    const auto null = [](double level) { return level < 0.001; };
    const auto full = [](double level) { return level > 0.999; };
    const std::size_t n = points.size();
    if (n >= 2 && n <= 4)
    {
        const bool isFadeIn = points[0].timeMs == 0 && null(points[0].level) && full(points[1].level);
        const bool isFadeOut = points[n - 1].timeMs == duration && null(points[n - 1].level) &&
                            full(points[n - 2].level);
        if ((n == 2 && isFadeIn != isFadeOut) || (n >= 3 && isFadeIn && isFadeOut))
        {
            if (isFadeIn)
                clip.in = {points[1].timeMs, simpleFade(points[0].shape, points[0].bezier)};
            if (isFadeOut)
                clip.out = {duration - points[n - 2].timeMs,
                            oldFadeOut(points[n - 2].shape, points[n - 2].bezier)};
            return;
        }
    }

    // Any other curve: one segment across the whole clip, point by point.
    ClipSegment piece;
    piece.placement = 0.5;
    piece.extentMs = duration;
    piece.shape.kind = ShapeKind::Piece;
    piece.shape.points.clear();
    if (points.front().timeMs > 0)  // before the first point its level applied
        piece.shape.points.push_back(ShapePoint{0.0, points.front().level});
    for (const OldPoint& p : points)
        piece.shape.points.push_back(ShapePoint{static_cast<double>(p.timeMs) / static_cast<double>(duration),
                                               p.level, p.shape, p.bezier});
    if (points.back().timeMs < duration)  // after the last one, the last
    {
        piece.shape.points.back().shape = CurveShape::Linear;
        piece.shape.points.push_back(ShapePoint{1.0, points.back().level});
    }
    clip.pieces.push_back(std::move(piece));
}

std::int64_t Composition::length() const
{
    return lengthMs > 0 ? lengthMs : clipEnd();
}

std::int64_t Composition::overlap() const
{
    return std::clamp<std::int64_t>(overlapMs, 0, length() / 2);
}

std::int64_t Composition::roundTripMs() const
{
    return length() - overlap();
}

std::int64_t Composition::endPositionFor(std::int64_t positionMs) const
{
    const std::int64_t window = overlap();
    if (window <= 0 || positionMs < 0 || positionMs >= window) return -1;
    return positionMs + roundTripMs();
}

double Composition::fadeAt(std::int64_t positionMs) const
{
    return masterAt(MasterKind::Total, positionMs);
}

double Composition::masterAt(MasterKind kind, std::int64_t positionMs) const
{
    if (!hasCurve(kind) || length() <= 0) return 1.0;
    return std::clamp(curveAsClip(nullptr, kind).levelAt(positionMs), 0.0, 1.0);
}

double Composition::visualLevelAt(std::int64_t positionMs) const
{
    return masterAt(MasterKind::Total, positionMs) * masterAt(MasterKind::Image, positionMs);
}

double Composition::audioLevelAt(std::int64_t positionMs) const
{
    return masterAt(MasterKind::Total, positionMs) * masterAt(MasterKind::Audio, positionMs);
}

MasterCurve Composition::masterCurve(MasterKind kind) const
{
    switch (kind)
    {
        case MasterKind::Image: return visualCurve;
        case MasterKind::Audio: return audioCurve;
        case MasterKind::Karaoke: return karaokeCurve;
        case MasterKind::Total: break;
    }
    return {fadeInMs, fadeOutMs, fadeInShape, fadeOutShape, baseLevel, totalSegments};
}

void Composition::setMasterCurve(MasterKind kind, MasterCurve curve)
{
    switch (kind)
    {
        case MasterKind::Image: visualCurve = std::move(curve); return;
        case MasterKind::Audio: audioCurve = std::move(curve); return;
        case MasterKind::Karaoke: karaokeCurve = std::move(curve); return;
        case MasterKind::Total: break;
    }
    fadeInMs = curve.fadeInMs;
    fadeOutMs = curve.fadeOutMs;
    fadeInShape = std::move(curve.fadeInShape);
    fadeOutShape = std::move(curve.fadeOutShape);
    baseLevel = curve.baseLevel;
    totalSegments = std::move(curve.pieces);
}

bool Composition::hasCurve(MasterKind kind) const
{
    switch (kind)
    {
        case MasterKind::Image: return visualCurve.isEffective();
        case MasterKind::Audio: return audioCurve.isEffective();
        case MasterKind::Karaoke: return karaokeCurve.isEffective();
        case MasterKind::Total: break;
    }
    return fadeInMs > 0 || fadeOutMs > 0 || baseLevel < 1.0 || !totalSegments.empty();
}

Clip Composition::curveAsClip(std::vector<int>* origin, MasterKind kind) const
{
    const MasterCurve curve = masterCurve(kind);
    Clip c;
    c.startMs = 0;
    c.endMs = length();
    c.baseLevel = curve.baseLevel;
    c.in = {curve.fadeInMs, curve.fadeInShape};
    c.out = {curve.fadeOutMs, curve.fadeOutShape};
    if (origin != nullptr) origin->clear();
    for (std::size_t i = 0; i < curve.pieces.size(); ++i)
    {
        const TotalSegment& s = curve.pieces[i];
        // beyond the end a segment has no effect (decision Patrik S100, F7-1 a)
        if (c.endMs <= 0 || s.centerMs >= c.endMs) continue;
        ClipSegment t;
        t.placement = static_cast<double>(s.centerMs) / static_cast<double>(c.endMs);
        t.extentMs = s.extentMs;
        t.flipped = s.flipped;
        t.shape = s.shape;
        c.pieces.push_back(std::move(t));
        if (origin != nullptr) origin->push_back(static_cast<int>(i));
    }
    return c;
}

void Composition::setCurveFromClip(const Clip& clip, MasterKind kind)
{
    const std::int64_t end = length();
    MasterCurve curve = masterCurve(kind);
    curve.baseLevel = std::clamp(clip.baseLevel, 0.0, 1.0);
    curve.fadeInMs = std::max<std::int64_t>(0, clip.in.durationMs);
    curve.fadeInShape = clip.in.shape;
    curve.fadeOutMs = std::max<std::int64_t>(0, clip.out.durationMs);
    curve.fadeOutShape = clip.out.shape;
    // what lies beyond the end was not carried by the clip — it stays
    std::vector<TotalSegment> fresh;
    for (const TotalSegment& s : curve.pieces)
        if (end <= 0 || s.centerMs >= end) fresh.push_back(s);
    if (end > 0)
    {
        for (const ClipSegment& t : clip.pieces)
        {
            TotalSegment s;
            // the center stays before the end — otherwise the segment would be gone again right away
            s.centerMs = std::clamp<std::int64_t>(
                std::llround(std::clamp(t.placement, 0.0, 1.0) * static_cast<double>(end)), 0, end - 1);
            s.extentMs = std::max<std::int64_t>(0, t.extentMs);
            s.flipped = t.flipped;
            s.shape = t.shape;
            fresh.push_back(std::move(s));
        }
    }
    curve.pieces = std::move(fresh);
    setMasterCurve(kind, std::move(curve));
}

std::int32_t seriesColor(ChannelKind kind, int nr)
{
    // image: cool, audio: warm (the colors in UI/widgets/ColorSeries, S128 N1 b)
    return ui::seriesColor(kind == ChannelKind::Audio ? ui::ColorSeries::Warm : ui::ColorSeries::Cool, nr);
}

std::int32_t Composition::freeColor(ChannelKind kind) const
{
    int sameKindCount = 0;
    for (const Channel& k : channels)
        if (k.kind == kind) ++sameKindCount;
    for (int nr = 0; nr < kSeriesColors; ++nr)
    {
        const std::int32_t color = seriesColor(kind, nr);
        const bool taken = std::any_of(channels.begin(), channels.end(), [&](const Channel& k) {
            return k.kind == kind && k.color == color;
        });
        if (!taken) return color;
    }
    return seriesColor(kind, sameKindCount);  // more channels than colors: the series wraps around
}

void Composition::assignColors()
{
    for (Channel& k : channels)
        if (k.color < 0) k.color = freeColor(k.kind);
}

std::int32_t Composition::colorOf(int channel) const
{
    if (channel < 0 || channel >= static_cast<int>(channels.size())) return seriesColor(ChannelKind::Visual, 0);
    const Channel& k = channels[static_cast<std::size_t>(channel)];
    if (k.color >= 0) return k.color;
    int slot = 0;
    for (int i = 0; i < channel; ++i)
        if (channels[static_cast<std::size_t>(i)].kind == k.kind) ++slot;
    return seriesColor(k.kind, slot);
}

std::int64_t Composition::clipEnd() const
{
    std::int64_t end = 0;
    for (const Channel& k : channels)
        for (const VisualClip& c : k.clips) end = std::max(end, c.endMs);
    return end;
}

void Composition::sanitize(QStringList* report)
{
    const auto notify = [report](const QString& text) {
        if (report != nullptr) report->append(text);
    };
    for (Channel& channel : channels)
    {
        const bool tone = channel.kind == ChannelKind::Audio;
        for (Clip& c : channel.clips)
        {
            c.startMs = std::max<std::int64_t>(0, c.startMs);
            // onset and song length exist only on audio
            c.onsetMs = tone ? std::max<std::int64_t>(0, c.onsetMs) : 0;
            c.sourceMs = tone ? std::max<std::int64_t>(0, c.sourceMs) : 0;
            // gain exists only on audio (S126, L1 a)
            c.gainDb = tone && std::isfinite(c.gainDb) ? std::clamp(c.gainDb, kGainMinDb, kGainMaxDb) : 0.0;
            if (c.endMs <= c.startMs)
            {
                notify(QCoreApplication::translate("lumi::composer", "%1: clip \"%2\" had no length — set to one second")
                          .arg(channel.name, QFileInfo(c.file).fileName()));
                c.endMs = c.startMs + 1000;
            }
            // Fades and segments: clamp nonsense. Extents beyond the clip length stay —
            // they are configured values, compression happens when computing.
            c.baseLevel = std::clamp(c.baseLevel, 0.0, 1.0);
            for (ClipFade* b : {&c.in, &c.out})
            {
                b->durationMs = std::max<std::int64_t>(0, b->durationMs);
                b->shape.kind = ShapeKind::Fade;
                b->shape.sanitize();
            }
            for (ClipSegment& s : c.pieces)
            {
                s.placement = std::clamp(s.placement, 0.0, 1.0);
                s.extentMs = std::max<std::int64_t>(0, s.extentMs);
                s.shape.kind = ShapeKind::Piece;
                s.shape.sanitize();
            }
        }
        std::stable_sort(channel.clips.begin(), channel.clips.end(),
                         [](const VisualClip& a, const VisualClip& b) { return a.startMs < b.startMs; });
        for (std::size_t i = 1; i < channel.clips.size(); ++i)
        {
            VisualClip& before = channel.clips[i - 1];
            VisualClip& c = channel.clips[i];
            if (c.startMs >= before.endMs) continue;
            notify(QCoreApplication::translate("lumi::composer", "%1: clip \"%2\" overlapped the one before — moved to its end")
                      .arg(channel.name, QFileInfo(c.file).fileName()));
            const std::int64_t duration = c.durationMs();
            c.startMs = before.endMs;
            c.endMs = std::max(c.endMs, c.startMs + std::min<std::int64_t>(duration, 1000));
        }
    }
    lengthMs = std::max<std::int64_t>(0, lengthMs);
    if (gridSeconds <= 0.0) gridSeconds = 1.0;
    // Configured values stay, even beyond the length — clamping happens when
    // computing (`overlap`, `fadeAt`); only nonsense is removed.
    overlapMs = std::max<std::int64_t>(0, overlapMs);
    fadeInMs = std::max<std::int64_t>(0, fadeInMs);
    fadeOutMs = std::max<std::int64_t>(0, fadeOutMs);
    baseLevel = std::clamp(baseLevel, 0.0, 1.0);
    for (LevelShape* f : {&fadeInShape, &fadeOutShape})
    {
        f->kind = ShapeKind::Fade;
        f->sanitize();
    }
    for (TotalSegment& s : totalSegments)
    {
        s.centerMs = std::max<std::int64_t>(0, s.centerMs);
        s.extentMs = std::max<std::int64_t>(0, s.extentMs);
        s.shape.kind = ShapeKind::Piece;
        s.shape.sanitize();
    }
    // Visual master and audio master (S101): the same rules
    for (MasterCurve* curve : {&visualCurve, &audioCurve, &karaokeCurve})
    {
        curve->fadeInMs = std::max<std::int64_t>(0, curve->fadeInMs);
        curve->fadeOutMs = std::max<std::int64_t>(0, curve->fadeOutMs);
        curve->baseLevel = std::clamp(curve->baseLevel, 0.0, 1.0);
        for (LevelShape* f : {&curve->fadeInShape, &curve->fadeOutShape})
        {
            f->kind = ShapeKind::Fade;
            f->sanitize();
        }
        for (TotalSegment& s : curve->pieces)
        {
            s.centerMs = std::max<std::int64_t>(0, s.centerMs);
            s.extentMs = std::max<std::int64_t>(0, s.extentMs);
            s.shape.kind = ShapeKind::Piece;
            s.shape.sanitize();
        }
    }
}

int Composition::audioChannel() const
{
    for (int k = 0; k < static_cast<int>(channels.size()); ++k)
        if (channels[static_cast<std::size_t>(k)].kind == ChannelKind::Audio && channels[static_cast<std::size_t>(k)].on)
            return k;
    return -1;
}

std::vector<const Clip*> Composition::audioClipsAt(std::int64_t positionMs, std::int64_t preRollMs) const
{
    // All enabled audio channels count (finding Patrik S96: an empty channel at the
    // top muted those below) — and all clips at the position play at the same time
    // (C5b, decision Patrik S97).
    std::vector<const Clip*> tones;
    for (const Channel& channel : channels)
    {
        if (channel.kind != ChannelKind::Audio || !channel.on) continue;
        for (const Clip& c : channel.clips)
            if (c.on && positionMs >= c.startMs - preRollMs && positionMs < c.endMs) tones.push_back(&c);
    }
    return tones;
}

bool isLoop(const QString& file)
{
    return file.endsWith(QStringLiteral(".lvloop"), Qt::CaseInsensitive);
}

void Composition::completeAudio(const SongLength& lengthOf)
{
    for (Channel& channel : channels)
    {
        if (channel.kind != ChannelKind::Audio) continue;
        for (Clip& c : channel.clips)
        {
            if (isLoop(c.file))
            {
                c.sourceMs = 0;  // a loop has no end: it repeats until its clip ends
                continue;
            }
            if (c.sourceMs <= 0 && lengthOf) c.sourceMs = std::max<std::int64_t>(0, lengthOf(c.file));
            if (c.sourceMs <= 0) continue;  // unknown: the clip stays as it is
            // the onset lies within the song, and the clip ends with it at the latest
            c.onsetMs = std::clamp<std::int64_t>(c.onsetMs, 0, c.sourceMs);
            const std::int64_t rest = c.sourceMs - c.onsetMs;
            if (c.durationMs() > rest) c.endMs = c.startMs + std::max<std::int64_t>(1, rest);
        }
    }
}

QJsonObject asJson(const Composition& composition, const QString& baseFolder)
{
    QJsonArray channels;
    for (const Channel& channel : composition.channels)
    {
        QJsonObject k;
        k.insert(QStringLiteral("kind"),
                 channel.kind == ChannelKind::Audio ? QStringLiteral("audio") : QStringLiteral("visual"));
        k.insert(QStringLiteral("name"), channel.name);
        k.insert(QStringLiteral("enabled"), channel.on);
        // the color of the channel (S100), if it has one: "#rrggbb"
        if (channel.color >= 0)
            k.insert(QStringLiteral("color"),
                     QStringLiteral("#%1").arg(channel.color & 0xFFFFFF, 6, 16, QLatin1Char('0')));
        QJsonArray clips;
        const bool tone = channel.kind == ChannelKind::Audio;
        {
            for (const Clip& c : channel.clips)
            {
                QJsonObject o;
                o.insert(QStringLiteral("file"), forFile(c.file, baseFolder));
                o.insert(QStringLiteral("start"), static_cast<double>(c.startMs));
                o.insert(QStringLiteral("end"), static_cast<double>(c.endMs));
                if (!c.on) o.insert(QStringLiteral("enabled"), false);  // only when off (S126, D1 c)
                if (tone)
                {
                    o.insert(QStringLiteral("offset"), static_cast<double>(c.onsetMs));
                    if (c.sourceMs > 0) o.insert(QStringLiteral("sourceLength"), static_cast<double>(c.sourceMs));
                    if (c.gainDb != 0.0) o.insert(QStringLiteral("gain"), c.gainDb);
                }
                else
                    o.insert(QStringLiteral("blend"), static_cast<int>(c.mixMode));
                // Level curve: only what the clip has — all parts are optional
                if (c.baseLevel < 1.0) o.insert(QStringLiteral("base"), c.baseLevel);
                const auto fade = [](const ClipFade& b) {
                    QJsonObject bo;
                    bo.insert(QStringLiteral("ms"), static_cast<double>(b.durationMs));
                    bo.insert(QStringLiteral("shape"), shapeAsJson(b.shape));
                    return bo;
                };
                if (c.in.durationMs > 0) o.insert(QStringLiteral("fadeIn"), fade(c.in));
                if (c.out.durationMs > 0) o.insert(QStringLiteral("fadeOut"), fade(c.out));
                if (!c.pieces.empty())
                {
                    QJsonArray pieces;
                    for (const ClipSegment& s : c.pieces)
                    {
                        QJsonObject so;
                        so.insert(QStringLiteral("pos"), s.placement);
                        so.insert(QStringLiteral("width"), static_cast<double>(s.extentMs));
                        so.insert(QStringLiteral("flipped"), s.flipped);
                        so.insert(QStringLiteral("shape"), shapeAsJson(s.shape));
                        pieces.append(so);
                    }
                    o.insert(QStringLiteral("shapes"), pieces);
                }
                clips.append(o);
            }
        }
        k.insert(QStringLiteral("clips"), clips);
        channels.append(k);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), kFormat);
    root.insert(QStringLiteral("version"), kVersion);
    root.insert(QStringLiteral("length"), static_cast<double>(composition.lengthMs));
    root.insert(QStringLiteral("gridSeconds"), composition.gridSeconds);
    // Loop and fade (S99): only what deviates from the default — a composition
    // without them looks the same in the file as before
    if (composition.overlapMs > 0 || !composition.songsOverlap || composition.visualsOverlap)
    {
        QJsonObject loop;
        loop.insert(QStringLiteral("overlap"), static_cast<double>(composition.overlapMs));
        loop.insert(QStringLiteral("songsTwice"), composition.songsOverlap);
        loop.insert(QStringLiteral("visualsTwice"), composition.visualsOverlap);
        root.insert(QStringLiteral("loop"), loop);
    }
    // the limiter (S127): only when it is off — the default is on
    if (!composition.limiter) root.insert(QStringLiteral("limiter"), false);
    if (composition.fadeInMs > 0 || composition.fadeOutMs > 0)
    {
        QJsonObject fade;
        fade.insert(QStringLiteral("in"), static_cast<double>(composition.fadeInMs));
        fade.insert(QStringLiteral("out"), static_cast<double>(composition.fadeOutMs));
        // the shapes (S100) only when they deviate from the linear default
        if (composition.fadeInMs > 0 && !same(composition.fadeInShape, simpleFade()))
            fade.insert(QStringLiteral("inShape"), shapeAsJson(composition.fadeInShape));
        if (composition.fadeOutMs > 0 && !same(composition.fadeOutShape, simpleFade()))
            fade.insert(QStringLiteral("outShape"), shapeAsJson(composition.fadeOutShape));
        root.insert(QStringLiteral("fade"), fade);
    }
    // Base level and segments of the whole composition (S100): the placement as a
    // fixed time (`at`), not as a share as on the clip (`pos`)
    if (composition.baseLevel < 1.0 || !composition.totalSegments.empty())
    {
        QJsonObject level;
        if (composition.baseLevel < 1.0) level.insert(QStringLiteral("base"), composition.baseLevel);
        QJsonArray pieces;
        for (const TotalSegment& s : composition.totalSegments)
        {
            QJsonObject so;
            so.insert(QStringLiteral("at"), static_cast<double>(s.centerMs));
            so.insert(QStringLiteral("width"), static_cast<double>(s.extentMs));
            so.insert(QStringLiteral("flipped"), s.flipped);
            so.insert(QStringLiteral("shape"), shapeAsJson(s.shape));
            pieces.append(so);
        }
        if (!pieces.isEmpty()) level.insert(QStringLiteral("shapes"), pieces);
        root.insert(QStringLiteral("level"), level);
    }
    // Visual master and audio master (S101): one object each, only when the curve
    // has an effect — a composition without them looks the same in the file as before
    const auto master = [&root](const QString& key, const MasterCurve& curve) {
        if (!curve.isEffective()) return;
        QJsonObject o;
        if (curve.fadeInMs > 0)
        {
            o.insert(QStringLiteral("in"), static_cast<double>(curve.fadeInMs));
            if (!same(curve.fadeInShape, simpleFade()))
                o.insert(QStringLiteral("inShape"), shapeAsJson(curve.fadeInShape));
        }
        if (curve.fadeOutMs > 0)
        {
            o.insert(QStringLiteral("out"), static_cast<double>(curve.fadeOutMs));
            if (!same(curve.fadeOutShape, simpleFade()))
                o.insert(QStringLiteral("outShape"), shapeAsJson(curve.fadeOutShape));
        }
        if (curve.baseLevel < 1.0) o.insert(QStringLiteral("base"), curve.baseLevel);
        QJsonArray pieces;
        for (const TotalSegment& s : curve.pieces)
        {
            QJsonObject so;
            so.insert(QStringLiteral("at"), static_cast<double>(s.centerMs));
            so.insert(QStringLiteral("width"), static_cast<double>(s.extentMs));
            so.insert(QStringLiteral("flipped"), s.flipped);
            so.insert(QStringLiteral("shape"), shapeAsJson(s.shape));
            pieces.append(so);
        }
        if (!pieces.isEmpty()) o.insert(QStringLiteral("shapes"), pieces);
        root.insert(key, o);
    };
    master(QStringLiteral("visualMaster"), composition.visualCurve);
    master(QStringLiteral("audioMaster"), composition.audioCurve);
    master(QStringLiteral("karaokeMaster"), composition.karaokeCurve);
    root.insert(QStringLiteral("channels"), channels);
    return root;
}

bool fromJson(const QJsonObject& root, Composition& composition, const QString& baseFolder,
             QStringList* report, const SongLength& lengthOf)
{
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    Composition fresh;
    fresh.lengthMs = static_cast<std::int64_t>(root.value(QStringLiteral("length")).toDouble());
    fresh.gridSeconds = root.value(QStringLiteral("gridSeconds")).toDouble(1.0);
    const QJsonObject loop = root.value(QStringLiteral("loop")).toObject();
    fresh.overlapMs = static_cast<std::int64_t>(loop.value(QStringLiteral("overlap")).toDouble());
    fresh.songsOverlap = loop.value(QStringLiteral("songsTwice")).toBool(true);
    fresh.visualsOverlap = loop.value(QStringLiteral("visualsTwice")).toBool(false);
    fresh.limiter = root.value(QStringLiteral("limiter")).toBool(true);
    const QJsonObject fade = root.value(QStringLiteral("fade")).toObject();
    fresh.fadeInMs = static_cast<std::int64_t>(fade.value(QStringLiteral("in")).toDouble());
    fresh.fadeOutMs = static_cast<std::int64_t>(fade.value(QStringLiteral("out")).toDouble());
    // without a shape (files up to S99) the linear default stays
    if (!shapeFromJson(fade.value(QStringLiteral("inShape")).toObject(), fresh.fadeInShape))
        fresh.fadeInShape = simpleFade();
    if (!shapeFromJson(fade.value(QStringLiteral("outShape")).toObject(), fresh.fadeOutShape))
        fresh.fadeOutShape = simpleFade();
    const QJsonObject level = root.value(QStringLiteral("level")).toObject();
    fresh.baseLevel = level.value(QStringLiteral("base")).toDouble(1.0);
    for (const QJsonValue& sv : level.value(QStringLiteral("shapes")).toArray())
    {
        const QJsonObject so = sv.toObject();
        TotalSegment s;
        s.centerMs = static_cast<std::int64_t>(so.value(QStringLiteral("at")).toDouble());
        s.extentMs = static_cast<std::int64_t>(so.value(QStringLiteral("width")).toDouble());
        s.flipped = so.value(QStringLiteral("flipped")).toBool(false);
        if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.shape)) s.shape = dip();
        fresh.totalSegments.push_back(std::move(s));
    }
    // Visual master and audio master (S101); without an object (files up to S100)
    // the default stays: no effect
    const auto master = [&root](const QString& key, MasterCurve& curve) {
        const QJsonObject o = root.value(key).toObject();
        curve.fadeInMs = static_cast<std::int64_t>(o.value(QStringLiteral("in")).toDouble());
        curve.fadeOutMs = static_cast<std::int64_t>(o.value(QStringLiteral("out")).toDouble());
        if (!shapeFromJson(o.value(QStringLiteral("inShape")).toObject(), curve.fadeInShape))
            curve.fadeInShape = simpleFade();
        if (!shapeFromJson(o.value(QStringLiteral("outShape")).toObject(), curve.fadeOutShape))
            curve.fadeOutShape = simpleFade();
        curve.baseLevel = o.value(QStringLiteral("base")).toDouble(1.0);
        for (const QJsonValue& sv : o.value(QStringLiteral("shapes")).toArray())
        {
            const QJsonObject so = sv.toObject();
            TotalSegment s;
            s.centerMs = static_cast<std::int64_t>(so.value(QStringLiteral("at")).toDouble());
            s.extentMs = static_cast<std::int64_t>(so.value(QStringLiteral("width")).toDouble());
            s.flipped = so.value(QStringLiteral("flipped")).toBool(false);
            if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.shape)) s.shape = dip();
            curve.pieces.push_back(std::move(s));
        }
    };
    master(QStringLiteral("visualMaster"), fresh.visualCurve);
    master(QStringLiteral("audioMaster"), fresh.audioCurve);
    master(QStringLiteral("karaokeMaster"), fresh.karaokeCurve);
    const QJsonArray channels = root.value(QStringLiteral("channels")).toArray();
    for (const QJsonValue& kv : channels)
    {
        const QJsonObject k = kv.toObject();
        Channel channel;
        channel.kind = k.value(QStringLiteral("kind")).toString() == QLatin1String("audio")
                        ? ChannelKind::Audio
                        : ChannelKind::Visual;
        channel.name = k.value(QStringLiteral("name")).toString();
        channel.on = k.value(QStringLiteral("enabled")).toBool(true);
        // without a readable color (files up to S99) it stays -1: whoever loads assigns it
        if (const QString color = k.value(QStringLiteral("color")).toString();
            color.size() == 7 && color.startsWith(QLatin1Char('#')))
        {
            bool ok = false;
            const int value = color.mid(1).toInt(&ok, 16);
            if (ok) channel.color = value;
        }
        const QJsonArray clips = k.value(QStringLiteral("clips")).toArray();
        for (const QJsonValue& cv : clips)
        {
            const QJsonObject o = cv.toObject();
            const QString file = fromFile(o.value(QStringLiteral("file")).toString(), baseFolder);
            if (report != nullptr && !file.isEmpty() && !QFileInfo::exists(file))
                report->append(QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(file)));
            {
                Clip c;
                c.file = file;
                c.startMs = static_cast<std::int64_t>(o.value(QStringLiteral("start")).toDouble());
                c.endMs = static_cast<std::int64_t>(o.value(QStringLiteral("end")).toDouble());
                c.on = o.value(QStringLiteral("enabled")).toBool(true);
                c.mixMode = static_cast<MixMode>(
                    std::clamp(o.value(QStringLiteral("blend")).toInt(), 0, kBlendModes - 1));
                if (channel.kind == ChannelKind::Audio)
                {
                    c.onsetMs = static_cast<std::int64_t>(o.value(QStringLiteral("offset")).toDouble());
                    c.sourceMs = static_cast<std::int64_t>(o.value(QStringLiteral("sourceLength")).toDouble());
                    c.gainDb = o.value(QStringLiteral("gain")).toDouble(0.0);  // missing up to S126: 0 dB
                    if (isLoop(file))
                        c.sourceMs = 0;  // a loop has no end (see `isLoop`)
                    else if (c.sourceMs <= 0 && lengthOf)
                        c.sourceMs = lengthOf(file);
                    // Until S95 an audio clip had no end: it reaches to the end of its
                    // song (without a known length `sanitize` gives it one second and
                    // reports it).
                    if (!o.contains(QStringLiteral("end")))
                        c.endMs = std::max<std::int64_t>(0, c.startMs) +
                                   std::max<std::int64_t>(0, c.sourceMs - std::max<std::int64_t>(0, c.onsetMs));
                }
                // Until S95: the level curve as points in milliseconds (`levels`).
                // It is translated into fades or a segment; only the new version is
                // written.
                const QJsonArray points = o.value(QStringLiteral("levels")).toArray();
                if (!points.isEmpty())
                {
                    std::vector<OldPoint> old;
                    for (const QJsonValue& pv : points)
                    {
                        const QJsonObject po = pv.toObject();
                        OldPoint p;
                        p.timeMs = static_cast<std::int64_t>(po.value(QStringLiteral("t")).toDouble());
                        p.level = po.value(QStringLiteral("level")).toDouble(1.0);
                        p.shape = static_cast<CurveShape>(
                            std::clamp(po.value(QStringLiteral("curve")).toInt(), 0, kCurveShapes - 1));
                        const QJsonArray grips = po.value(QStringLiteral("bezier")).toArray();
                        if (grips.size() == 4)
                            for (int i = 0; i < 4; ++i)
                                p.bezier[static_cast<std::size_t>(i)] =
                                    std::clamp(grips.at(i).toDouble(), 0.0, 1.0);
                        old.push_back(p);
                    }
                    // the length `sanitize` is about to give the clip
                    VisualClip mass = c;
                    mass.startMs = std::max<std::int64_t>(0, mass.startMs);
                    if (mass.endMs <= mass.startMs) mass.endMs = mass.startMs + 1000;
                    fromOldPoints(mass, std::move(old));
                    c.in = mass.in;
                    c.out = mass.out;
                    c.pieces = mass.pieces;
                }
                c.baseLevel = o.value(QStringLiteral("base")).toDouble(1.0);
                const auto fade = [&o](const QString& field, ClipFade& b) {
                    if (!o.value(field).isObject()) return;
                    const QJsonObject bo = o.value(field).toObject();
                    b.durationMs = static_cast<std::int64_t>(bo.value(QStringLiteral("ms")).toDouble());
                    if (!shapeFromJson(bo.value(QStringLiteral("shape")).toObject(), b.shape))
                        b.shape = simpleFade();
                };
                fade(QStringLiteral("fadeIn"), c.in);
                fade(QStringLiteral("fadeOut"), c.out);
                const QJsonArray pieces = o.value(QStringLiteral("shapes")).toArray();
                for (const QJsonValue& sv : pieces)
                {
                    const QJsonObject so = sv.toObject();
                    ClipSegment s;
                    s.placement = so.value(QStringLiteral("pos")).toDouble(0.5);
                    s.extentMs = static_cast<std::int64_t>(so.value(QStringLiteral("width")).toDouble());
                    s.flipped = so.value(QStringLiteral("flipped")).toBool(false);
                    if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.shape))
                        s.shape = dip();
                    c.pieces.push_back(std::move(s));
                }
                channel.clips.push_back(std::move(c));
            }
        }
        fresh.channels.push_back(std::move(channel));
    }
    fresh.sanitize(report);
    fresh.completeAudio(lengthOf);
    // A length that is exactly the end of the last clip says nothing of its own:
    // then the end follows the last clip (finding Patrik S95 — if a clip gets
    // shorter, the composition should not run on empty). Only what deviates from
    // that stays fixed.
    if (fresh.lengthMs == fresh.clipEnd()) fresh.lengthMs = 0;
    composition = std::move(fresh);
    return true;
}

bool saveComposition(const Composition& composition, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(asJson(composition, QFileInfo(filePath).absolutePath()));
    return file.write(doc.toJson(QJsonDocument::Indented)) >= 0 && file.commit();
}

bool loadComposition(const QString& filePath, Composition& composition, QStringList* report,
                     const SongLength& lengthOf)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return fromJson(doc.object(), composition, QFileInfo(filePath).absolutePath(), report, lengthOf);
}

}  // namespace lumi::composer
