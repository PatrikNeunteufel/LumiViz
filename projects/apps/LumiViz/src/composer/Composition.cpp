/**
 * @file Komposition.cpp
 * @brief Composer: Datenmodell und Datei `.lvcomp` (Stufe C1b)
 */

#include "composer/Composition.hpp"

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
constexpr int kVersion = 2;  // 2 (S96): Blenden und Stuecke statt der Punktliste `levels`

/// Datei fuer die Ablage: relativ zum Ordner der `.lvcomp`, wenn sie darunter liegt.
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

/// Die Form einer Ausblendung aus einer alten Datei. Dort fiel der Pegel mit
/// der Kurvenform von 1 auf 0 (1 − f(t)); heute laeuft eine Blende als
/// Ausblendung rueckwaerts (g(1 − t)). Derselbe Verlauf braucht also
/// g(u) = 1 − f(1 − u): die Form am Mittelpunkt gespiegelt.
LevelShape oldFadeOut(CurveShape form, const BezierHandles& grips)
{
    switch (form)
    {
        case CurveShape::EaseIn: return simpleFade(CurveShape::EaseOut);
        case CurveShape::EaseOut: return simpleFade(CurveShape::EaseIn);
        case CurveShape::Exponential:  // 1 − (1 − u)^3, als Bézier genau
            return simpleFade(CurveShape::Bezier, {1.0 / 3.0, 1.0, 2.0 / 3.0, 1.0});
        case CurveShape::Bezier:
            return simpleFade(CurveShape::Bezier,
                                  {1.0 - grips[2], 1.0 - grips[3], 1.0 - grips[0], 1.0 - grips[1]});
        case CurveShape::Hold:
        {
            // voll bis zum Schluss: rueckwaerts gelesen ein Sprung am Anfang
            LevelShape jump;
            jump.points = {ShapePoint{0.0, 0.0}, ShapePoint{0.0, 1.0}, ShapePoint{1.0, 1.0}};
            return jump;
        }
        case CurveShape::Linear:
        case CurveShape::SCurve: break;  // in sich symmetrisch
    }
    return simpleFade(form);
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
    // Anteil 0…1 im Bereich
    const auto share = [timeInClipMs](const Area& b) {
        return std::clamp(static_cast<double>(timeInClipMs - b.fromMs) / static_cast<double>(b.extentMs()),
                          0.0, 1.0);
    };
    if (v.in.extentMs() > 0 && timeInClipMs < v.in.toMs)
        return reason * fadeLevel(in.form, share(v.in), false);
    if (v.out.extentMs() > 0 && timeInClipMs >= v.out.fromMs)
        return reason * fadeLevel(out.form, share(v.out), true);
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const Area& b = v.pieces[i];
        // ein Stueck, das bis ans Clip-Ende reicht, gilt auch genau dort
        const bool behind = timeInClipMs >= b.toMs && b.toMs < durationMs();
        if (b.extentMs() <= 0 || timeInClipMs < b.fromMs || behind) continue;
        // die Form: 1 = der Grundpegel bleibt, 0 = ganz ausgelenkt
        const double w = pieces[i].form.value(share(b));
        return pieces[i].flipped ? reason + (1.0 - reason) * (1.0 - w) : reason * w;
    }
    return reason;
}

void VisualClip::setFades(std::int64_t fadeInMs, std::int64_t fadeOutMs, CurveShape form)
{
    in = {std::max<std::int64_t>(0, fadeInMs), simpleFade(form)};
    out = {std::max<std::int64_t>(0, fadeOutMs), simpleFade(form)};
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

    // Das Muster, das die Blenden-Griffe bis S95 schrieben: zwei Punkte = eine
    // Seite; drei = beide, in der Mitte vereint; vier = beide.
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
                clip.in = {points[1].timeMs, simpleFade(points[0].form, points[0].bezier)};
            if (isFadeOut)
                clip.out = {duration - points[n - 2].timeMs,
                            oldFadeOut(points[n - 2].form, points[n - 2].bezier)};
            return;
        }
    }

    // Jede andere Kurve: ein Stueck ueber den ganzen Clip, Punkt fuer Punkt.
    ClipSegment piece;
    piece.placement = 0.5;
    piece.extentMs = duration;
    piece.form.art = FormArt::Piece;
    piece.form.points.clear();
    if (points.front().timeMs > 0)  // vor dem ersten Punkt galt dessen Pegel
        piece.form.points.push_back(ShapePoint{0.0, points.front().level});
    for (const OldPoint& p : points)
        piece.form.points.push_back(ShapePoint{static_cast<double>(p.timeMs) / static_cast<double>(duration),
                                               p.level, p.form, p.bezier});
    if (points.back().timeMs < duration)  // nach dem letzten der letzte
    {
        piece.form.points.back().form = CurveShape::Linear;
        piece.form.points.push_back(ShapePoint{1.0, points.back().level});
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
    return masterAt(MasterArt::Total, positionMs);
}

double Composition::masterAt(MasterArt art, std::int64_t positionMs) const
{
    if (!hasCurve(art) || length() <= 0) return 1.0;
    return std::clamp(curveAsClip(nullptr, art).levelAt(positionMs), 0.0, 1.0);
}

double Composition::visualLevelAt(std::int64_t positionMs) const
{
    return masterAt(MasterArt::Total, positionMs) * masterAt(MasterArt::Image, positionMs);
}

double Composition::audioLevelAt(std::int64_t positionMs) const
{
    return masterAt(MasterArt::Total, positionMs) * masterAt(MasterArt::Audio, positionMs);
}

MasterCurve Composition::masterCurve(MasterArt art) const
{
    switch (art)
    {
        case MasterArt::Image: return visualCurve;
        case MasterArt::Audio: return audioCurve;
        case MasterArt::Karaoke: return karaokeCurve;
        case MasterArt::Total: break;
    }
    return {fadeInMs, fadeOutMs, fadeInShape, fadeOutShape, baseLevel, totalSegments};
}

void Composition::setMasterCurve(MasterArt art, MasterCurve curve)
{
    switch (art)
    {
        case MasterArt::Image: visualCurve = std::move(curve); return;
        case MasterArt::Audio: audioCurve = std::move(curve); return;
        case MasterArt::Karaoke: karaokeCurve = std::move(curve); return;
        case MasterArt::Total: break;
    }
    fadeInMs = curve.fadeInMs;
    fadeOutMs = curve.fadeOutMs;
    fadeInShape = std::move(curve.fadeInShape);
    fadeOutShape = std::move(curve.fadeOutShape);
    baseLevel = curve.baseLevel;
    totalSegments = std::move(curve.pieces);
}

bool Composition::hasCurve(MasterArt art) const
{
    switch (art)
    {
        case MasterArt::Image: return visualCurve.isEffective();
        case MasterArt::Audio: return audioCurve.isEffective();
        case MasterArt::Karaoke: return karaokeCurve.isEffective();
        case MasterArt::Total: break;
    }
    return fadeInMs > 0 || fadeOutMs > 0 || baseLevel < 1.0 || !totalSegments.empty();
}

Clip Composition::curveAsClip(std::vector<int>* origin, MasterArt art) const
{
    const MasterCurve curve = masterCurve(art);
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
        // hinter dem Ende wirkt ein Stueck nicht (Entscheid Patrik S100, F7-1 a)
        if (c.endMs <= 0 || s.centerMs >= c.endMs) continue;
        ClipSegment t;
        t.placement = static_cast<double>(s.centerMs) / static_cast<double>(c.endMs);
        t.extentMs = s.extentMs;
        t.flipped = s.flipped;
        t.form = s.form;
        c.pieces.push_back(std::move(t));
        if (origin != nullptr) origin->push_back(static_cast<int>(i));
    }
    return c;
}

void Composition::setCurveFromClip(const Clip& clip, MasterArt art)
{
    const std::int64_t end = length();
    MasterCurve curve = masterCurve(art);
    curve.baseLevel = std::clamp(clip.baseLevel, 0.0, 1.0);
    curve.fadeInMs = std::max<std::int64_t>(0, clip.in.durationMs);
    curve.fadeInShape = clip.in.form;
    curve.fadeOutMs = std::max<std::int64_t>(0, clip.out.durationMs);
    curve.fadeOutShape = clip.out.form;
    // was hinter dem Ende liegt, trug der Clip nicht — es bleibt
    std::vector<TotalSegment> fresh;
    for (const TotalSegment& s : curve.pieces)
        if (end <= 0 || s.centerMs >= end) fresh.push_back(s);
    if (end > 0)
    {
        for (const ClipSegment& t : clip.pieces)
        {
            TotalSegment s;
            // die Mitte bleibt vor dem Ende — sonst waere das Stueck gleich wieder weg
            s.centerMs = std::clamp<std::int64_t>(
                std::llround(std::clamp(t.placement, 0.0, 1.0) * static_cast<double>(end)), 0, end - 1);
            s.extentMs = std::max<std::int64_t>(0, t.extentMs);
            s.flipped = t.flipped;
            s.form = t.form;
            fresh.push_back(std::move(s));
        }
    }
    curve.pieces = std::move(fresh);
    setMasterCurve(art, std::move(curve));
}

std::int32_t seriesColor(ChannelKind art, int nr)
{
    // Bild: kuehl, Ton: warm (die Farben in UI/widgets/Farbreihen, S128 N1 b)
    return ui::seriesColor(art == ChannelKind::Audio ? ui::ColorSeries::Warm : ui::ColorSeries::Cool, nr);
}

std::int32_t Composition::freeColor(ChannelKind art) const
{
    int sameKindCount = 0;
    for (const Channel& k : channels)
        if (k.art == art) ++sameKindCount;
    for (int nr = 0; nr < kSeriesColors; ++nr)
    {
        const std::int32_t color = seriesColor(art, nr);
        const bool taken = std::any_of(channels.begin(), channels.end(), [&](const Channel& k) {
            return k.art == art && k.color == color;
        });
        if (!taken) return color;
    }
    return seriesColor(art, sameKindCount);  // mehr Kanaele als Farben: die Reihe laeuft um
}

void Composition::assignColors()
{
    for (Channel& k : channels)
        if (k.color < 0) k.color = freeColor(k.art);
}

std::int32_t Composition::colorOf(int channel) const
{
    if (channel < 0 || channel >= static_cast<int>(channels.size())) return seriesColor(ChannelKind::Visual, 0);
    const Channel& k = channels[static_cast<std::size_t>(channel)];
    if (k.color >= 0) return k.color;
    int slot = 0;
    for (int i = 0; i < channel; ++i)
        if (channels[static_cast<std::size_t>(i)].art == k.art) ++slot;
    return seriesColor(k.art, slot);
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
        const bool tone = channel.art == ChannelKind::Audio;
        for (Clip& c : channel.clips)
        {
            c.startMs = std::max<std::int64_t>(0, c.startMs);
            // Einsatz und Song-Laenge gibt es nur am Ton
            c.onsetMs = tone ? std::max<std::int64_t>(0, c.onsetMs) : 0;
            c.quellMs = tone ? std::max<std::int64_t>(0, c.quellMs) : 0;
            // Gain gibt es nur am Ton (S126, L1 a)
            c.gainDb = tone && std::isfinite(c.gainDb) ? std::clamp(c.gainDb, kGainMinDb, kGainMaxDb) : 0.0;
            if (c.endMs <= c.startMs)
            {
                notify(QStringLiteral("%1: clip \"%2\" had no length — set to one second")
                          .arg(channel.name, QFileInfo(c.file).fileName()));
                c.endMs = c.startMs + 1000;
            }
            // Blenden und Stuecke: Unsinn klemmen. Weiten ueber die Clip-Laenge
            // hinaus bleiben — sie sind eingestellt, gestaucht wird beim Rechnen.
            c.baseLevel = std::clamp(c.baseLevel, 0.0, 1.0);
            for (ClipFade* b : {&c.in, &c.out})
            {
                b->durationMs = std::max<std::int64_t>(0, b->durationMs);
                b->form.art = FormArt::Fade;
                b->form.sanitize();
            }
            for (ClipSegment& s : c.pieces)
            {
                s.placement = std::clamp(s.placement, 0.0, 1.0);
                s.extentMs = std::max<std::int64_t>(0, s.extentMs);
                s.form.art = FormArt::Piece;
                s.form.sanitize();
            }
        }
        std::stable_sort(channel.clips.begin(), channel.clips.end(),
                         [](const VisualClip& a, const VisualClip& b) { return a.startMs < b.startMs; });
        for (std::size_t i = 1; i < channel.clips.size(); ++i)
        {
            VisualClip& before = channel.clips[i - 1];
            VisualClip& c = channel.clips[i];
            if (c.startMs >= before.endMs) continue;
            notify(QStringLiteral("%1: clip \"%2\" overlapped the one before — moved to its end")
                      .arg(channel.name, QFileInfo(c.file).fileName()));
            const std::int64_t duration = c.durationMs();
            c.startMs = before.endMs;
            c.endMs = std::max(c.endMs, c.startMs + std::min<std::int64_t>(duration, 1000));
        }
    }
    lengthMs = std::max<std::int64_t>(0, lengthMs);
    if (gridSeconds <= 0.0) gridSeconds = 1.0;
    // Eingestellte Werte bleiben, auch ueber die Laenge hinaus — geklemmt wird
    // beim Rechnen (`ueberlappung`, `blendeBei`); nur Unsinn geht weg.
    overlapMs = std::max<std::int64_t>(0, overlapMs);
    fadeInMs = std::max<std::int64_t>(0, fadeInMs);
    fadeOutMs = std::max<std::int64_t>(0, fadeOutMs);
    baseLevel = std::clamp(baseLevel, 0.0, 1.0);
    for (LevelShape* f : {&fadeInShape, &fadeOutShape})
    {
        f->art = FormArt::Fade;
        f->sanitize();
    }
    for (TotalSegment& s : totalSegments)
    {
        s.centerMs = std::max<std::int64_t>(0, s.centerMs);
        s.extentMs = std::max<std::int64_t>(0, s.extentMs);
        s.form.art = FormArt::Piece;
        s.form.sanitize();
    }
    // Visual-Master und Audio-Master (S101): dieselben Regeln
    for (MasterCurve* curve : {&visualCurve, &audioCurve, &karaokeCurve})
    {
        curve->fadeInMs = std::max<std::int64_t>(0, curve->fadeInMs);
        curve->fadeOutMs = std::max<std::int64_t>(0, curve->fadeOutMs);
        curve->baseLevel = std::clamp(curve->baseLevel, 0.0, 1.0);
        for (LevelShape* f : {&curve->fadeInShape, &curve->fadeOutShape})
        {
            f->art = FormArt::Fade;
            f->sanitize();
        }
        for (TotalSegment& s : curve->pieces)
        {
            s.centerMs = std::max<std::int64_t>(0, s.centerMs);
            s.extentMs = std::max<std::int64_t>(0, s.extentMs);
            s.form.art = FormArt::Piece;
            s.form.sanitize();
        }
    }
}

int Composition::audioChannel() const
{
    for (int k = 0; k < static_cast<int>(channels.size()); ++k)
        if (channels[static_cast<std::size_t>(k)].art == ChannelKind::Audio && channels[static_cast<std::size_t>(k)].an)
            return k;
    return -1;
}

std::vector<const Clip*> Composition::audioClipsAt(std::int64_t positionMs, std::int64_t preRollMs) const
{
    // Alle eingeschalteten Audio-Kanaele zaehlen (Befund Patrik S96: ein leerer
    // Kanal oben machte die darunter stumm) — und alle Clips an der Stelle
    // spielen zugleich (C5b, Entscheid Patrik S97).
    std::vector<const Clip*> tones;
    for (const Channel& channel : channels)
    {
        if (channel.art != ChannelKind::Audio || !channel.an) continue;
        for (const Clip& c : channel.clips)
            if (c.an && positionMs >= c.startMs - preRollMs && positionMs < c.endMs) tones.push_back(&c);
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
        if (channel.art != ChannelKind::Audio) continue;
        for (Clip& c : channel.clips)
        {
            if (isLoop(c.file))
            {
                c.quellMs = 0;  // ein Loop hat kein Ende: er wiederholt sich, bis sein Clip endet
                continue;
            }
            if (c.quellMs <= 0 && lengthOf) c.quellMs = std::max<std::int64_t>(0, lengthOf(c.file));
            if (c.quellMs <= 0) continue;  // unbekannt: der Clip bleibt, wie er ist
            // der Einsatz liegt im Song, und der Clip hoert spaetestens mit ihm auf
            c.onsetMs = std::clamp<std::int64_t>(c.onsetMs, 0, c.quellMs);
            const std::int64_t rest = c.quellMs - c.onsetMs;
            if (c.durationMs() > rest) c.endMs = c.startMs + std::max<std::int64_t>(1, rest);
        }
    }
}

QJsonObject alsJson(const Composition& composition, const QString& baseFolder)
{
    QJsonArray channels;
    for (const Channel& channel : composition.channels)
    {
        QJsonObject k;
        k.insert(QStringLiteral("kind"),
                 channel.art == ChannelKind::Audio ? QStringLiteral("audio") : QStringLiteral("visual"));
        k.insert(QStringLiteral("name"), channel.name);
        k.insert(QStringLiteral("enabled"), channel.an);
        // die Farbe des Kanals (S100), wenn er eine hat: "#rrggbb"
        if (channel.color >= 0)
            k.insert(QStringLiteral("color"),
                     QStringLiteral("#%1").arg(channel.color & 0xFFFFFF, 6, 16, QLatin1Char('0')));
        QJsonArray clips;
        const bool tone = channel.art == ChannelKind::Audio;
        {
            for (const Clip& c : channel.clips)
            {
                QJsonObject o;
                o.insert(QStringLiteral("file"), forFile(c.file, baseFolder));
                o.insert(QStringLiteral("start"), static_cast<double>(c.startMs));
                o.insert(QStringLiteral("end"), static_cast<double>(c.endMs));
                if (!c.an) o.insert(QStringLiteral("enabled"), false);  // nur, wenn aus (S126, D1 c)
                if (tone)
                {
                    o.insert(QStringLiteral("offset"), static_cast<double>(c.onsetMs));
                    if (c.quellMs > 0) o.insert(QStringLiteral("sourceLength"), static_cast<double>(c.quellMs));
                    if (c.gainDb != 0.0) o.insert(QStringLiteral("gain"), c.gainDb);
                }
                else
                    o.insert(QStringLiteral("blend"), static_cast<int>(c.mixMode));
                // Pegelkurve: nur, was der Clip hat — alle Teile sind freiwillig
                if (c.baseLevel < 1.0) o.insert(QStringLiteral("base"), c.baseLevel);
                const auto fade = [](const ClipFade& b) {
                    QJsonObject bo;
                    bo.insert(QStringLiteral("ms"), static_cast<double>(b.durationMs));
                    bo.insert(QStringLiteral("shape"), formAlsJson(b.form));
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
                        so.insert(QStringLiteral("shape"), formAlsJson(s.form));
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
    // Schleife und Blende (S99): nur, was von der Vorgabe abweicht — eine
    // Komposition ohne sie sieht in der Datei aus wie bisher
    if (composition.overlapMs > 0 || !composition.songsOverlap || composition.visualsOverlap)
    {
        QJsonObject loop;
        loop.insert(QStringLiteral("overlap"), static_cast<double>(composition.overlapMs));
        loop.insert(QStringLiteral("songsTwice"), composition.songsOverlap);
        loop.insert(QStringLiteral("visualsTwice"), composition.visualsOverlap);
        root.insert(QStringLiteral("loop"), loop);
    }
    // der Limiter (S127): nur, wenn er aus ist — die Vorgabe ist an
    if (!composition.limiter) root.insert(QStringLiteral("limiter"), false);
    if (composition.fadeInMs > 0 || composition.fadeOutMs > 0)
    {
        QJsonObject fade;
        fade.insert(QStringLiteral("in"), static_cast<double>(composition.fadeInMs));
        fade.insert(QStringLiteral("out"), static_cast<double>(composition.fadeOutMs));
        // die Formen (S100) nur, wenn sie von der linearen Vorgabe abweichen
        if (composition.fadeInMs > 0 && !same(composition.fadeInShape, simpleFade()))
            fade.insert(QStringLiteral("inShape"), formAlsJson(composition.fadeInShape));
        if (composition.fadeOutMs > 0 && !same(composition.fadeOutShape, simpleFade()))
            fade.insert(QStringLiteral("outShape"), formAlsJson(composition.fadeOutShape));
        root.insert(QStringLiteral("fade"), fade);
    }
    // Grundpegel und Stuecke der ganzen Komposition (S100): die Lage als feste
    // Zeit (`at`), nicht als Anteil wie am Clip (`pos`)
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
            so.insert(QStringLiteral("shape"), formAlsJson(s.form));
            pieces.append(so);
        }
        if (!pieces.isEmpty()) level.insert(QStringLiteral("shapes"), pieces);
        root.insert(QStringLiteral("level"), level);
    }
    // Visual-Master und Audio-Master (S101): je ein Objekt, nur wenn die Kurve
    // wirkt — eine Komposition ohne sie sieht in der Datei aus wie bisher
    const auto master = [&root](const QString& key, const MasterCurve& curve) {
        if (!curve.isEffective()) return;
        QJsonObject o;
        if (curve.fadeInMs > 0)
        {
            o.insert(QStringLiteral("in"), static_cast<double>(curve.fadeInMs));
            if (!same(curve.fadeInShape, simpleFade()))
                o.insert(QStringLiteral("inShape"), formAlsJson(curve.fadeInShape));
        }
        if (curve.fadeOutMs > 0)
        {
            o.insert(QStringLiteral("out"), static_cast<double>(curve.fadeOutMs));
            if (!same(curve.fadeOutShape, simpleFade()))
                o.insert(QStringLiteral("outShape"), formAlsJson(curve.fadeOutShape));
        }
        if (curve.baseLevel < 1.0) o.insert(QStringLiteral("base"), curve.baseLevel);
        QJsonArray pieces;
        for (const TotalSegment& s : curve.pieces)
        {
            QJsonObject so;
            so.insert(QStringLiteral("at"), static_cast<double>(s.centerMs));
            so.insert(QStringLiteral("width"), static_cast<double>(s.extentMs));
            so.insert(QStringLiteral("flipped"), s.flipped);
            so.insert(QStringLiteral("shape"), formAlsJson(s.form));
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
    // ohne Form (Dateien bis S99) bleibt die lineare Vorgabe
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
        if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.form)) s.form = dip();
        fresh.totalSegments.push_back(std::move(s));
    }
    // Visual-Master und Audio-Master (S101); ohne Objekt (Dateien bis S100)
    // bleibt die Vorgabe: wirkt nicht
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
            if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.form)) s.form = dip();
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
        channel.art = k.value(QStringLiteral("kind")).toString() == QLatin1String("audio")
                        ? ChannelKind::Audio
                        : ChannelKind::Visual;
        channel.name = k.value(QStringLiteral("name")).toString();
        channel.an = k.value(QStringLiteral("enabled")).toBool(true);
        // ohne lesbare Farbe (Dateien bis S99) bleibt -1: wer laedt, vergibt sie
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
                c.an = o.value(QStringLiteral("enabled")).toBool(true);
                c.mixMode = static_cast<MixMode>(
                    std::clamp(o.value(QStringLiteral("blend")).toInt(), 0, kBlendModes - 1));
                if (channel.art == ChannelKind::Audio)
                {
                    c.onsetMs = static_cast<std::int64_t>(o.value(QStringLiteral("offset")).toDouble());
                    c.quellMs = static_cast<std::int64_t>(o.value(QStringLiteral("sourceLength")).toDouble());
                    c.gainDb = o.value(QStringLiteral("gain")).toDouble(0.0);  // fehlt bis S126: 0 dB
                    if (isLoop(file))
                        c.quellMs = 0;  // ein Loop hat kein Ende (siehe `istLoop`)
                    else if (c.quellMs <= 0 && lengthOf)
                        c.quellMs = lengthOf(file);
                    // Bis S95 hatte ein Ton-Clip kein Ende: er reicht bis zum
                    // Schluss seines Songs (ohne bekannte Laenge gibt `richte`
                    // ihm eine Sekunde und meldet es).
                    if (!o.contains(QStringLiteral("end")))
                        c.endMs = std::max<std::int64_t>(0, c.startMs) +
                                   std::max<std::int64_t>(0, c.quellMs - std::max<std::int64_t>(0, c.onsetMs));
                }
                // Bis S95: die Pegelkurve als Punkte in Millisekunden (`levels`).
                // Sie wird in Blenden oder ein Stueck uebersetzt; geschrieben
                // wird nur noch die neue Fassung.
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
                        p.form = static_cast<CurveShape>(
                            std::clamp(po.value(QStringLiteral("curve")).toInt(), 0, kCurveShapes - 1));
                        const QJsonArray grips = po.value(QStringLiteral("bezier")).toArray();
                        if (grips.size() == 4)
                            for (int i = 0; i < 4; ++i)
                                p.bezier[static_cast<std::size_t>(i)] =
                                    std::clamp(grips.at(i).toDouble(), 0.0, 1.0);
                        old.push_back(p);
                    }
                    // die Laenge, die `richte` dem Clip gleich gibt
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
                    if (!shapeFromJson(bo.value(QStringLiteral("shape")).toObject(), b.form))
                        b.form = simpleFade();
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
                    if (!shapeFromJson(so.value(QStringLiteral("shape")).toObject(), s.form))
                        s.form = dip();
                    c.pieces.push_back(std::move(s));
                }
                channel.clips.push_back(std::move(c));
            }
        }
        fresh.channels.push_back(std::move(channel));
    }
    fresh.sanitize(report);
    fresh.completeAudio(lengthOf);
    // Eine Laenge, die genau das Ende des letzten Clips ist, sagt nichts
    // Eigenes: dann folgt das Ende dem letzten Clip (Befund Patrik S95 — wird
    // ein Clip kuerzer, soll die Komposition nicht leer weiterlaufen). Fest
    // bleibt nur, was davon abweicht.
    if (fresh.lengthMs == fresh.clipEnd()) fresh.lengthMs = 0;
    composition = std::move(fresh);
    return true;
}

bool saveComposition(const Composition& composition, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(composition, QFileInfo(filePath).absolutePath()));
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
