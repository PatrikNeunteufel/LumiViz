/**
 * @file Exchange.cpp
 * @brief Loop: patterns, clips and tracks as files (stage 33, S167)
 */

#include "loop/Exchange.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <map>

namespace lumi::loop
{

namespace
{

QString formatOf(ExchangeKind kind)
{
    switch (kind)
    {
    case ExchangeKind::Pattern: return QStringLiteral("lumiviz-pattern");
    case ExchangeKind::Clip: return QStringLiteral("lumiviz-clip");
    case ExchangeKind::Lane: return QStringLiteral("lumiviz-track");
    }
    return {};
}

/// An empty loop with tempo, time signature, grid and swing of `loop`.
Loop frameOf(const Loop& loop)
{
    Loop part;
    part.bpm = loop.bpm;
    part.beatsPerBar = loop.beatsPerBar;
    part.stepsPerBeat = loop.stepsPerBeat;
    part.swing = loop.swing;
    return part;
}

/// Does the small loop have the layout of its kind?
bool hasLayout(ExchangeKind kind, const Loop& part)
{
    switch (kind)
    {
    case ExchangeKind::Pattern: return part.pattern.size() == 1 && part.channels.empty();
    case ExchangeKind::Clip:
        return part.channels.size() == 1 && part.channels[0].clips.size() == 1 &&
               part.findPattern(part.channels[0].clips[0].pattern) != nullptr;
    case ExchangeKind::Lane: return part.channels.size() == 1;
    }
    return false;
}

}  // namespace

QString exchangeExtension(ExchangeKind kind)
{
    switch (kind)
    {
    case ExchangeKind::Pattern: return QLatin1String(kPatternFileExtension);
    case ExchangeKind::Clip: return QLatin1String(kClipFileExtension);
    case ExchangeKind::Lane: return QLatin1String(kTrackFileExtension);
    }
    return {};
}

std::optional<ExchangeKind> exchangeKindOfFile(const QString& file)
{
    for (const ExchangeKind kind : {ExchangeKind::Pattern, ExchangeKind::Clip, ExchangeKind::Lane})
        if (file.endsWith(exchangeExtension(kind), Qt::CaseInsensitive)) return kind;
    return std::nullopt;
}

namespace
{

QString& basisInTest()
{
    static QString basis;
    return basis;
}

}  // namespace

QString ownExchangeFolder(ExchangeKind kind)
{
    const QString basis = !basisInTest().isEmpty() ? basisInTest()
                                                   : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (basis.isEmpty()) return {};
    return QDir(basis).filePath(kind == ExchangeKind::Pattern ? QStringLiteral("patterns") : QStringLiteral("tracks"));
}

void setExchangeBaseForTests(const QString& basis)
{
    basisInTest() = basis;
}

std::optional<Loop> patternFile(const Loop& loop, const QString& name)
{
    const Pattern* pattern = loop.findPattern(name);
    if (pattern == nullptr) return std::nullopt;
    Loop part = frameOf(loop);
    part.pattern = {*pattern};
    return part;
}

std::optional<Loop> clipFile(const Loop& loop, int channel, int clip)
{
    if (channel < 0 || channel >= static_cast<int>(loop.channels.size())) return std::nullopt;
    const Channel& k = loop.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return std::nullopt;
    LoopClip c = k.clips[static_cast<std::size_t>(clip)];
    const Pattern* pattern = loop.findPattern(c.pattern);
    if (pattern == nullptr) return std::nullopt;
    c.startBar = 0;
    Loop part = frameOf(loop);
    part.pattern = {*pattern};
    Channel only;
    only.name = k.name;
    only.id = k.id;  // Stage 15l: a link of the clip to its channel stays one
    only.clips = {std::move(c)};
    part.channels = {std::move(only)};
    return part;
}

std::optional<Loop> trackFile(const Loop& loop, int channel)
{
    if (channel < 0 || channel >= static_cast<int>(loop.channels.size())) return std::nullopt;
    const Channel& k = loop.channels[static_cast<std::size_t>(channel)];
    Loop part = frameOf(loop);
    for (const Pattern& m : loop.pattern)
        if (std::any_of(k.clips.begin(), k.clips.end(), [&m](const LoopClip& c) { return c.pattern == m.name; }))
            part.pattern.push_back(m);
    part.channels = {k};
    return part;
}

QJsonObject exchangeToJson(ExchangeKind kind, const Loop& part, const QString& baseFolder)
{
    QJsonObject envelope;
    envelope[QStringLiteral("format")] = formatOf(kind);
    envelope[QStringLiteral("version")] = kExchangeFormatVersion;
    envelope[QStringLiteral("loop")] = asJson(part, baseFolder);
    return envelope;
}

QByteArray exchangeText(ExchangeKind kind, const Loop& part, const QString& baseFolder)
{
    return loopFileText(exchangeToJson(kind, part, baseFolder));
}

bool saveExchange(ExchangeKind kind, const Loop& part, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    return file.write(exchangeText(kind, part, QFileInfo(filePath).absolutePath())) >= 0 && file.commit();
}

bool loadExchange(const QString& filePath, ExchangeKind kind, Loop& part, QStringList* report, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    return exchangeFromText(file.readAll(), kind, part, QFileInfo(filePath).absolutePath(), report, tooNew);
}

bool exchangeFromText(const QByteArray& text, ExchangeKind kind, Loop& part, const QString& baseFolder,
                      QStringList* report, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(text, &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return exchangeFromJson(doc.object(), kind, part, baseFolder, report, tooNew);
}

bool exchangeFromJson(const QJsonObject& envelope, ExchangeKind kind, Loop& part, const QString& baseFolder,
                      QStringList* report, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (envelope.value(QStringLiteral("format")).toString() != formatOf(kind)) return false;
    if (envelope.value(QStringLiteral("version")).toInt(1) > kExchangeFormatVersion)
    {
        if (tooNew != nullptr) *tooNew = true;  // a version from tomorrow: rather nothing than something wrong
        return false;
    }
    Loop loaded;
    QStringList here;
    if (!fromJson(envelope.value(QStringLiteral("loop")).toObject(), loaded, baseFolder, &here))
        return false;
    if (!hasLayout(kind, loaded)) return false;
    if (report != nullptr) *report = here;
    part = std::move(loaded);
    return true;
}

Conversion convertGrid(Loop& part, int beatsPerBar, int stepsPerBeat)
{
    // floating point: a remainder below this limit counts as exactly on the step
    constexpr double kExact = 1e-9;
    Conversion u;
    beatsPerBar = std::clamp(beatsPerBar, 1, kGridMax);
    stepsPerBeat = std::clamp(stepsPerBeat, 1, kGridMax);
    if (part.beatsPerBar == beatsPerBar && part.stepsPerBeat == stepsPerBeat) return u;

    const double step = static_cast<double>(stepsPerBeat) / part.stepsPerBeat;  // old → new
    const double bar = static_cast<double>(part.beatsPerBar) / beatsPerBar;        // old → new
    for (Pattern& m : part.pattern)
    {
        const int beats = m.bars * part.beatsPerBar;
        const int bars = std::clamp(static_cast<int>(std::ceil(static_cast<double>(beats) / beatsPerBar - kExact)),
                                     kBarsMin, maxBars(m.kind));
        const int steps = bars * beatsPerBar * stepsPerBeat;

        // a wave pattern (stage 15b): the placement in steps; section and autotune are given
        // in seconds of the file and stay, the origin carries its own grid
        m.wave.offset *= step;

        for (Note& n : m.notes)
        {
            const double start = (n.step + n.startOffset) * step;
            n.step = static_cast<int>(std::floor(start + kExact));
            n.startOffset = std::max(0.0, start - n.step);
            if (n.startOffset < kExact) n.startOffset = 0.0;
            const double duration = (n.length + n.endOffset) * step;
            n.length = std::max(1, static_cast<int>(std::ceil(duration - kExact)));
            n.endOffset = std::min(0.0, duration - n.length);
            if (n.endOffset > -kExact) n.endOffset = 0.0;
        }
        for (Stroke& a : m.strokes) a.step = static_cast<int>(std::floor(a.step * step + kExact));
        for (std::vector<LanePoint>& lane : m.timeLanes.controller)
            for (LanePoint& p : lane) p.position *= step;
        for (SwitchLane& lane : m.timeLanes.switchControl)
            for (LanePoint& p : lane.points) p.position *= step;
        for (LineLane& lane : m.timeLanes.lines)  // 34m-10e
            for (LanePoint& p : lane.points) p.position *= step;
        for (BreathMark& p : m.timeLanes.breath) p.position *= step;  // 34m-10f-2

        for (std::vector<double>& row : m.rows)
        {
            std::vector<double> fresh(static_cast<std::size_t>(steps), 0.0);
            for (std::size_t i = 0; i < row.size(); ++i)
            {
                if (row[i] <= 0.0) continue;
                const double target = static_cast<double>(i) * step;
                const int j = std::clamp(static_cast<int>(std::floor(target + 0.5 - kExact)), 0, steps - 1);
                if (std::abs(target - j) > kExact) ++u.shifted;
                double& there = fresh[static_cast<std::size_t>(j)];
                if (there > 0.0) ++u.merged;
                there = std::max(there, row[i]);
            }
            row = std::move(fresh);
        }
        m.bars = bars;
    }
    for (Channel& k : part.channels)
        for (LoopClip& c : k.clips)
            for (LanePoint& p : c.expression) p.position *= bar;
    part.beatsPerBar = beatsPerBar;
    part.stepsPerBeat = stepsPerBeat;
    part.sanitize();
    return u;
}

namespace
{

/// The name under which `pattern` is stored in `target`: its own, `_2`, `_3`, … — the first one
/// that is free or holds a pattern with the same content. `true` = it is already there.
std::pair<QString, bool> nameIn(const Loop& target, const Pattern& pattern)
{
    for (int n = 1;; ++n)
    {
        const QString name = n == 1 ? pattern.name : QStringLiteral("%1_%2").arg(pattern.name).arg(n);
        const Pattern* there = target.findPattern(name);
        if (there == nullptr) return {name, false};
        Pattern same = pattern;
        same.name = name;
        if (*there == same) return {name, true};
    }
}

/// Does the channel have room from `bar` for `bars` bars?
bool hasRoom(const Loop& loop, const Channel& channel, int bar, int bars)
{
    return std::none_of(channel.clips.begin(), channel.clips.end(), [&](const LoopClip& c) {
        const int start = c.startBar;
        const int end = start + loop.clipBars(c);
        return start < bar + bars && bar < end;
    });
}

}  // namespace

Insertion insertInto(Loop& target, Loop part, ExchangeKind kind, int channel, int bar)
{
    Insertion e;
    if (!hasLayout(kind, part)) return e;
    e.converted = part.beatsPerBar != target.beatsPerBar || part.stepsPerBeat != target.stepsPerBeat;
    e.conversion = convertGrid(part, target.beatsPerBar, target.stepsPerBeat);

    // the patterns: share or store under a free name; after that the clips refer to the new one
    // (first all names, then the clips — otherwise a new name would match an old one of the file)
    std::map<QString, QString> newNames;
    for (Pattern& m : part.pattern)
    {
        const auto [name, exists] = nameIn(target, m);
        newNames[m.name] = name;
        if (name != m.name) e.renamed << QStringLiteral("%1 → %2").arg(m.name, name);
        m.name = name;
        if (!exists) target.pattern.push_back(m);
    }
    for (Channel& k : part.channels)
        for (LoopClip& c : k.clips)
            if (const auto it = newNames.find(c.pattern); it != newNames.end()) c.pattern = it->second;

    // Stage 15l (ST2 a): the channel of the file gets its id in the target — a new one or that of the
    // channel the clip goes into; an effect block that refers to it follows. If one refers to a channel
    // outside the file, it is left without a control signal: the id of another loop would hit an
    // arbitrary channel here.
    const int old = part.channels.empty() ? 0 : part.channels[0].id;
    const auto references = [&](int id) {
        for (Channel& k : part.channels)
            for (LoopClip& c : k.clips)
                for (ClipEffectBlock& effectBlock : c.effects.series)
                    if (auto* sidechain = std::get_if<ClipSidechain>(&effectBlock); sidechain != nullptr && sidechain->channel > 0)
                    {
                        if (sidechain->channel == old) sidechain->channel = id;
                        else
                        {
                            sidechain->channel = 0;
                            ++e.withoutControlSignal;
                        }
                    }
    };

    if (kind == ExchangeKind::Lane)
    {
        const int fresh = freeId(target);
        references(fresh);
        part.channels[0].id = fresh;
        target.channels.push_back(part.channels[0]);
        e.channel = static_cast<int>(target.channels.size()) - 1;
        e.newChannel = true;
        target.sanitize();
        return e;
    }

    LoopClip clip = kind == ExchangeKind::Clip ? part.channels[0].clips[0] : LoopClip(part.pattern[0].name, 0, 1);
    clip.startBar = std::max(0, bar);
    const int bars = target.clipBars(clip);
    if (channel >= 0 && channel < static_cast<int>(target.channels.size()) &&
        hasRoom(target, target.channels[static_cast<std::size_t>(channel)], clip.startBar, bars))
    {
        if (kind == ExchangeKind::Clip)
        {
            references(target.channels[static_cast<std::size_t>(channel)].id);
            clip.effects = part.channels[0].clips[0].effects;
        }
        target.channels[static_cast<std::size_t>(channel)].clips.push_back(std::move(clip));
        e.channel = channel;
    }
    else
    {
        Channel fresh;
        fresh.name = kind == ExchangeKind::Clip ? part.channels[0].name : part.pattern[0].name;
        fresh.id = freeId(target);
        if (kind == ExchangeKind::Clip)
        {
            references(fresh.id);
            clip.effects = part.channels[0].clips[0].effects;
        }
        fresh.clips = {std::move(clip)};
        target.channels.push_back(std::move(fresh));
        e.channel = static_cast<int>(target.channels.size()) - 1;
        e.newChannel = true;
    }
    target.sanitize();
    return e;
}

}  // namespace lumi::loop
