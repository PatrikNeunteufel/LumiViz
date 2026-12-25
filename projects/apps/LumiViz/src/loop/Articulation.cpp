/**
 * @file Articulation.cpp
 * @brief Loop: strum and the articulations of a note (stage 24a)
 */

#include "loop/Articulation.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

int handPositions(HandGrid grid, int beatsPerBar, int stepsPerBeat)
{
    const int beats = std::max(1, beatsPerBar);
    switch (grid)
    {
    case HandGrid::Strike:
        return beats;
    case HandGrid::Step:
        return beats * std::max(1, stepsPerBeat);
    case HandGrid::HalfBeat:
        break;
    }
    return 2 * beats;
}

int handPositionOf(HandGrid grid, int step, int beatsPerBar, int stepsPerBeat)
{
    const int steps = std::max(1, stepsPerBeat);
    const int perBar = std::max(1, beatsPerBar) * steps;
    const int inBar = ((step % perBar) + perBar) % perBar;
    switch (grid)
    {
    case HandGrid::Strike:
        return inBar / steps;
    case HandGrid::Step:
        return inBar;
    case HandGrid::HalfBeat:
        break;
    }
    // rounded down to an integer: with an odd number of steps per beat
    // (triplets) the half position lies between two steps — the previous one applies
    return inBar * 2 / steps;
}

void sanitizeStrum(Strum& strum, int positions)
{
    strum.spreadMs = std::isfinite(strum.spreadMs) ? std::clamp(strum.spreadMs, 0.0, kSpreadMaxMs) : kDefaultSpreadMs;
    if (strum.grid != HandGrid::Strike && strum.grid != HandGrid::Step) strum.grid = HandGrid::HalfBeat;
    const auto limit = static_cast<std::size_t>(std::clamp(positions, 0, kHandPositionsMax));
    if (strum.hand.size() > limit) strum.hand.resize(limit);
    for (Direction& direction : strum.hand)
        if (direction != Direction::Up) direction = Direction::Down;
    // drop from the end what alternates anyway: a pattern has exactly one notation
    while (!strum.hand.empty())
    {
        const int last = static_cast<int>(strum.hand.size()) - 1;
        const Direction alternating = last % 2 == 0 ? Direction::Down : Direction::Up;
        if (strum.hand.back() != alternating) break;
        strum.hand.pop_back();
    }
}

QLatin1String handGridName(HandGrid grid)
{
    switch (grid)
    {
    case HandGrid::Strike:
        return QLatin1String("beat");
    case HandGrid::Step:
        return QLatin1String("step");
    case HandGrid::HalfBeat:
        break;
    }
    return QLatin1String("halfBeat");
}

HandGrid handGridFromName(const QString& name)
{
    if (name == QLatin1String("beat")) return HandGrid::Strike;
    if (name == QLatin1String("step")) return HandGrid::Step;
    return HandGrid::HalfBeat;
}

QString handAsText(const std::vector<Direction>& hand)
{
    QString text;
    text.reserve(static_cast<qsizetype>(hand.size()));
    for (const Direction direction : hand) text.append(direction == Direction::Up ? QLatin1Char('U') : QLatin1Char('D'));
    return text;
}

std::vector<Direction> handFromText(const QString& text)
{
    std::vector<Direction> hand;
    hand.reserve(static_cast<std::size_t>(text.size()));
    for (qsizetype i = 0; i < text.size(); ++i)
    {
        const QChar character = text.at(i).toUpper();
        if (character == QLatin1Char('D'))
            hand.push_back(Direction::Down);
        else if (character == QLatin1Char('U'))
            hand.push_back(Direction::Up);
        else
            hand.push_back(i % 2 == 0 ? Direction::Down : Direction::Up);
    }
    return hand;
}

QJsonObject strumAsJson(const Strum& strum)
{
    QJsonObject o{{QStringLiteral("spread"), strum.spreadMs}, {QStringLiteral("hand"), handGridName(strum.grid)}};
    if (!strum.hand.empty()) o[QStringLiteral("pattern")] = handAsText(strum.hand);
    return o;
}

Strum strumFromJson(const QJsonObject& o)
{
    Strum strum;
    strum.spreadMs = o.value(QStringLiteral("spread")).toDouble(strum.spreadMs);
    strum.grid = handGridFromName(o.value(QStringLiteral("hand")).toString());
    strum.hand = handFromText(o.value(QStringLiteral("pattern")).toString());
    return strum;
}

QLatin1String strokeKindName(StrokeKind kind)
{
    switch (kind)
    {
    case StrokeKind::Down:
        return QLatin1String("down");
    case StrokeKind::Up:
        return QLatin1String("up");
    case StrokeKind::Together:
        return QLatin1String("together");
    case StrokeKind::Hand:
        break;
    }
    return QLatin1String("hand");
}

StrokeKind strokeKindFromName(const QString& name)
{
    if (name == QLatin1String("down")) return StrokeKind::Down;
    if (name == QLatin1String("up")) return StrokeKind::Up;
    if (name == QLatin1String("together")) return StrokeKind::Together;
    return StrokeKind::Hand;
}

void sanitizeBend(std::vector<BendPoint>& bend)
{
    for (BendPoint& p : bend)
    {
        p.time = std::isfinite(p.time) ? std::clamp(p.time, 0.0, 1.0) : 0.0;
        const double h = std::isfinite(p.semitones) ? std::clamp(p.semitones, 0.0, kBendSemitonesMax) : 0.0;
        p.semitones = std::round(h / kBendGrid) * kBendGrid;
    }
    std::stable_sort(bend.begin(), bend.end(), [](const BendPoint& a, const BendPoint& b) { return a.time < b.time; });
    // the same time twice: the later one applies — the jump (such as a pre-bend that is at the start)
    std::vector<BendPoint> sanitized;
    for (const BendPoint& p : bend)
    {
        if (!sanitized.empty() && sanitized.back().time == p.time)
            sanitized.back() = p;
        else
            sanitized.push_back(p);
    }
    if (sanitized.size() > static_cast<std::size_t>(kBendPointsMax)) sanitized.resize(static_cast<std::size_t>(kBendPointsMax));
    if (std::all_of(sanitized.begin(), sanitized.end(), [](const BendPoint& p) { return p.semitones == 0.0; }))
        sanitized.clear();
    bend = std::move(sanitized);
}

std::vector<BendPoint> bendTemplate(BendTemplate kind, double semitones)
{
    std::vector<BendPoint> points;
    const double h = semitones;
    switch (kind)
    {
    case BendTemplate::None: break;
    case BendTemplate::Bend: points = {{0.0, 0.0}, {0.3, h}}; break;
    case BendTemplate::BendRelease: points = {{0.0, 0.0}, {0.3, h}, {0.6, h}, {0.9, 0.0}}; break;
    case BendTemplate::PreBend: points = {{0.0, h}}; break;
    case BendTemplate::PreBendRelease: points = {{0.0, h}, {0.5, h}, {0.8, 0.0}}; break;
    }
    sanitizeBend(points);
    return points;
}

double bendHeight(const std::vector<BendPoint>& bend)
{
    double height = 0.0;
    for (const BendPoint& p : bend) height = std::max(height, p.semitones);
    return height;
}

std::optional<BendTemplate> bendTemplateOf(const std::vector<BendPoint>& bend)
{
    if (bend.empty()) return BendTemplate::None;
    const double h = bendHeight(bend);
    for (const BendTemplate kind : {BendTemplate::Bend, BendTemplate::BendRelease, BendTemplate::PreBend, BendTemplate::PreBendRelease})
        if (bendTemplate(kind, h) == bend) return kind;
    return std::nullopt;
}

QString bendText(double semitones)
{
    // in whole tones, rounded to eighths: this is how tabs write the height of a bend
    const int eighth = static_cast<int>(std::lround(std::max(0.0, semitones) * 4.0));  // one semitone = four eighths
    const int whole = eighth / 8;
    static const char* const kFraction[] = {"", "⅛", "¼", "⅜", "½", "⅝", "¾", "⅞"};
    const QString fraction = QString::fromUtf8(kFraction[eighth % 8]);
    if (whole == 0) return fraction.isEmpty() ? QStringLiteral("0") : fraction;
    if (whole == 1 && fraction.isEmpty()) return QStringLiteral("full");
    return QString::number(whole) + fraction;
}

double bendAt(const std::vector<BendPoint>& bend, double time)
{
    if (bend.empty()) return 0.0;
    if (time <= bend.front().time) return bend.front().semitones;
    for (std::size_t i = 1; i < bend.size(); ++i)
    {
        const BendPoint& a = bend[i - 1];
        const BendPoint& b = bend[i];
        if (time <= b.time)
            return b.time > a.time ? a.semitones + (b.semitones - a.semitones) * (time - a.time) / (b.time - a.time) : b.semitones;
    }
    return bend.back().semitones;
}

QJsonArray bendAsJson(const std::vector<BendPoint>& bend)
{
    QJsonArray values;
    for (const BendPoint& p : bend) values.append(QJsonArray{p.time, p.semitones});
    return values;
}

std::vector<BendPoint> bendFromJson(const QJsonArray& values)
{
    std::vector<BendPoint> bend;
    for (const QJsonValue& v : values)
    {
        const QJsonArray pair = v.toArray();
        if (pair.size() < 2) continue;
        bend.push_back(BendPoint{pair[0].toDouble(0.0), pair[1].toDouble(0.0)});
    }
    return bend;
}

}  // namespace lumi::loop
