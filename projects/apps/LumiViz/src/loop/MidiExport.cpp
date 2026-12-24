/**
 * @file MidiExport.cpp
 * @brief Loop: einen Loop oder einen Kanal als MIDI-Datei (Stufe 35f)
 */
#include "loop/MidiExport.hpp"

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/MidiLoop.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace lumi::loop::midi
{

namespace
{

/// Die MIDI-Kanaele fuer Instrumente, ab 0 gezaehlt: alle ausser dem des Schlagzeugs (ME2 a).
constexpr std::array<int, 15> kInstrumentChannels{0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15};
/// Eine Linie wird je Achtel eines Schlags abgetastet: der Import liest Werte, die dichter als ein Viertel eines Schlags
/// folgen, als Linie (`kBewegungSchlaege` in MidiLoop.cpp).
constexpr double kSamplingBeats = 0.125;
/// So weit vor einer Stelle (in Schritten) gilt der Wert von links.
constexpr double kLeft = 1e-7;
constexpr double kSame = 1e-12;

enum Controller : int
{
    kDataCoarse = 6,
    kVolume = 7,
    kPan = 10,
    kExpression = 11,
    kDataFine = 38,
    kSustain = 64,
    kSostenuto = 66,
    kSoft = 67,
    kRpnFine = 100,
    kRpnCoarse = 101,
};

/// Freie Tasten nach General MIDI fuer Spuren ohne eigene Rolle (Percussion), in dieser Folge.
constexpr std::array<int, 26> kPercKeys{54, 56, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70,
                                          71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 58, 34};

/// Was der Export von einem Instrument wissen muss.
struct Specs
{
    double range = kPitchSemitonesMax;  ///< *Pitch range*; 0 = Pitch wirkt nicht. Nicht gefunden: die ganze Spur
    int program = 0;
};

const Specs& specsOf(std::map<QString, Specs>& remembered, const QString& soundRef)
{
    const auto [place, fresh] = remembered.try_emplace(soundRef);
    if (fresh)
    {
        Instrument instrument;
        if (holeInstrument(soundRef, instrument)) place->second.range = instrumentPitchRangeHt(instrument);
        place->second.program = programFor(soundRef);
    }
    return place->second;
}

int value127(double v)
{
    return std::clamp(static_cast<int>(std::lround(127.0 * v)), 0, 127);
}

int strengthOf(double loudness)
{
    return std::clamp(static_cast<int>(std::lround(127.0 * std::sqrt(std::max(0.0, loudness)))), 1, 127);
}

/// Werte einer Linie `f` ueber [0, `laenge`) Schritte: an jeder Stuetzstelle ein Wert, dazwischen — wo sich etwas aendert —
/// je `raster` einer; vor einem Sprung zuerst der Wert von links (so liest der Import einen Sprung, keine Linie).
std::vector<LanePoint> sampleCurve(const std::function<double(double)>& f, std::vector<double> positions, double length, double grid)
{
    positions.push_back(0.0);
    positions.push_back(length);
    std::erase_if(positions, [length](double x) { return x < 0.0 || x > length; });
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end(), [](double a, double b) { return std::abs(a - b) < kLeft; }),
                  positions.end());
    std::vector<LanePoint> out;
    const auto add = [&out](double x, double v) {
        if (!out.empty() && std::abs(out.back().position - x) < kSame && std::abs(out.back().value - v) < kSame) return;
        out.push_back({x, v});
    };
    add(0.0, f(0.0));
    for (std::size_t j = 0; j + 1 < positions.size(); ++j)
    {
        const double a = positions[j];
        const double b = positions[j + 1];
        const double fromLeft = f(b - kLeft);
        if (std::abs(f(a) - fromLeft) > kSame)
        {
            add(a, f(a));
            for (double x = a + grid; x < b - grid * 0.5; x += grid) add(x, f(x));
            add(b, fromLeft);
        }
        if (j + 2 < positions.size() && std::abs(f(b) - fromLeft) > kSame)
        {
            add(b, fromLeft);
            add(b, f(b));
        }
    }
    return out;
}

/// Was ein Kanal des Loops beitraegt.
struct Contribution
{
    std::vector<MidiNote> notes;     ///< auf seinem MIDI-Kanal
    std::vector<MidiNote> beats;  ///< auf Kanal 10
    std::vector<MidiValue> control;
    std::vector<MidiValue> bend;
    std::vector<MidiValue> programme;
    QString instrument;  ///< das erste
    QString kit;         ///< das erste
};

/// Eine Spur der Datei: ein Kanal des Loops.
struct Output
{
    QString name;
    double gainDb = 0.0;
    Contribution contribution;
};

/// Zu jeder Taste die Note davor nicht laenger als bis zu ihrem Anfang; zwei an derselben Stelle: die lautere bleibt
/// (wie der Import). So liest `liesMidi` jede Note zurueck, wie sie geschrieben wurde.
void untangle(std::vector<MidiNote>& notes)
{
    std::stable_sort(notes.begin(), notes.end(), [](const MidiNote& x, const MidiNote& y) {
        return x.start != y.start ? x.start < y.start : x.height < y.height;
    });
    std::vector<MidiNote> out;
    std::map<int, std::size_t> last;  // Taste -> Stelle in `aus`
    for (MidiNote n : notes)
    {
        n.end = std::max(n.end, n.start + 1);
        if (const auto place = last.find(n.height); place != last.end())
        {
            MidiNote& before = out[place->second];
            if (before.start == n.start)
            {
                if (n.strength > before.strength) before.strength = n.strength;
                before.end = std::max(before.end, n.end);
                continue;
            }
            before.end = std::min(before.end, n.start);
        }
        last[n.height] = out.size();
        out.push_back(n);
    }
    notes = std::move(out);
}

}  // namespace

int programFor(const QString& instrument)
{
    for (int p = 0; p < 128; ++p)
        if (instrumentForProgram(p) == instrument) return p;
    Instrument fetched;
    if (!holeInstrument(instrument, fetched)) return 0;
    static const std::map<QString, int> kByKind{
        {QStringLiteral("keys"), 0},       {QStringLiteral("bass"), 33},      {QStringLiteral("lead"), 80},
        {QStringLiteral("pads"), 48},      {QStringLiteral("plucked"), 24},   {QStringLiteral("wind"), 73},
        {QStringLiteral("percussion"), 12}, {QStringLiteral("drums"), 118}};
    const auto art = kByKind.find(validKind(fetched.art));
    return art == kByKind.end() ? 0 : art->second;
}

MidiExport alsMidi(const Loop& loop, const QString& title, std::optional<int> onlyChannel)
{
    MidiExport out;
    MidiFile& d = out.file;
    MidiExportMessages& m = out.messages;
    d.format = 1;
    d.ticksPerQuarter = kExportTicksPerQuarter;
    const QString name = loop.tags.title.isEmpty() ? title : loop.tags.title;
    d.title = name.toUtf8().toStdString();
    const int perBeat = std::max(1, loop.stepsPerBeat);
    const int perBar = loop.stepsPerBar();
    const double ticksPerStep = static_cast<double>(kExportTicksPerQuarter) / perBeat;
    const double grid = kSamplingBeats * perBeat;
    const TempoMap axis = loop.timeline();
    d.timeSignatures = {{0, std::max(1, loop.beatsPerBar), 4}};

    const auto tickAtStep = [&](double step) { return static_cast<std::int64_t>(std::llround(step * ticksPerStep)); };
    // je Schritt laeuft die Datei mit dem mittleren Tempo des Schritts: innerhalb eines Schritts ist die Zeit linear in Ticks
    const auto tickAtMs = [&](double ms) {
        const double k = std::floor(axis.stepAtMs(ms));
        const double a = axis.msAt(k);
        const double b = axis.msAt(k + 1.0);
        const double fraction = b > a ? (ms - a) / (b - a) : 0.0;
        return static_cast<std::int64_t>(std::llround((k + fraction) * ticksPerStep));
    };

    std::map<QString, Specs> remembered;
    std::set<QString> countedPatterns;
    double endSteps = loop.passSteps();
    std::vector<Output> lanes;

    for (std::size_t channelIndex = 0; channelIndex < loop.channels.size(); ++channelIndex)
    {
        const Channel& channel = loop.channels[channelIndex];
        if (onlyChannel ? static_cast<int>(channelIndex) != *onlyChannel : !channel.an) continue;
        Contribution b;
        // welche Verlaeufe der Kanal traegt: nur die, die eines seiner Muster setzt
        bool withSustain = false;
        bool withSostenuto = false;
        bool withExpression = false;
        bool withPitch = false;
        bool withUna = false;
        for (const LoopClip& clip : channel.clips)
        {
            const Pattern* pattern = loop.findPattern(clip.pattern);
            if (pattern == nullptr || pattern->art != PatternKind::Instrument) continue;
            const TimeLanes& z = pattern->timeLanes;
            withSustain = withSustain || !z.from(ControlLane::Sustain).empty();
            withSostenuto = withSostenuto || !z.from(ControlLane::Sostenuto).empty();
            withExpression = withExpression || !z.from(ControlLane::Expression).empty() || !clip.expression.empty();
            withPitch = withPitch || !z.from(ControlLane::Pitch).empty();
            for (const SwitchLane& s : z.switchControl)
                withUna = withUna || (s.art == QLatin1String(kLaneUnaCorda) && !s.points.empty());
        }

        // Drum-Spuren auf Tasten: zuerst nach der Rolle, dann nach dem Namen der Taste, sonst eine freie
        std::map<std::pair<QString, std::size_t>, int> keyOf;  // (Muster, Spur) -> Taste
        std::set<int> taken;
        const auto keyFor = [&](const Pattern& pattern, std::size_t s) {
            const auto [place, fresh] = keyOf.try_emplace({pattern.name, s}, -1);
            if (!fresh) return place->second;
            const Track& lane = pattern.lanes[s];
            std::optional<Role> role = readRole(lane.role);
            if (!role)
                if (const QString art = guessRoleKind(lane); !art.isEmpty()) role = Role{art, 1};
            int key = -1;
            // der Name der Taste (so nennt der Import seine Spuren), dann eine freie Taste mit dieser Rolle, dann mit ihrer
            // Art (Percussion hat keine eigene), sonst eine freie fuer Percussion
            for (int t = 35; key < 0 && t <= 81; ++t)
                if (drumName(t) == lane.name && !taken.contains(t)) key = t;
            for (int t = 35; role && role->art != QLatin1String("perc") && t <= 81 && key < 0; ++t)
                if (roleForKey(t) == *role && !taken.contains(t)) key = t;
            for (int t = 35; role && key < 0 && t <= 81; ++t)
                if (roleForKey(t).art == role->art && role->art != QLatin1String("perc") && !taken.contains(t)) key = t;
            for (const int t : kPercKeys)
                if (key < 0 && !taken.contains(t)) key = t;
            if (key < 0) key = 81;
            taken.insert(key);
            place->second = key;
            return key;
        };

        QString currentInstrument;
        double currentPan = 2.0;  // keins
        for (const LoopClip& clip : channel.clips)
        {
            const Pattern* pattern = loop.findPattern(clip.pattern);
            if (pattern == nullptr) continue;
            if (pattern->art == PatternKind::Wave)
            {
                ++m.waveClips;
                continue;
            }
            if (clip.effectsActive()) ++m.effects;
            const double clipStep = static_cast<double>(clip.startBar) * perBar;
            const double patternSteps = static_cast<double>(pattern->bars) * perBar;
            const int times = std::max(1, clip.repeats);
            const double swing = swingOf(loop, *pattern);
            const auto onsetMs = [&](double step, int inPattern, double offset) {
                const bool shifted = (inPattern % perBeat) % 2 == 1;
                const double stepMs = axis.stepMsAt(step);
                return axis.msAt(step) + (shifted ? swing * 0.5 * stepMs : 0.0) + offset * stepMs;
            };

            if (pattern->art == PatternKind::Drumkit)
            {
                if (b.kit.isEmpty()) b.kit = pattern->kit;
                const std::size_t rows = std::min(pattern->rows.size(), pattern->lanes.size());
                for (int round = 0; round < times; ++round)
                {
                    const double before = clipStep + round * patternSteps;
                    for (std::size_t s = 0; s < rows; ++s)
                    {
                        if (pattern->lanes[s].muted) continue;
                        const std::vector<double>& row = pattern->rows[s];
                        const int count = std::min(static_cast<int>(patternSteps), static_cast<int>(row.size()));
                        for (int i = 0; i < count; ++i)
                        {
                            const double value = row[static_cast<std::size_t>(i)];
                            if (value <= 0.0) continue;
                            const double step = before + i;
                            // die Kurve Expression des Clips wirkt am Schlagzeug als Pegel e² (SK9 a): in die Staerke
                            const double e = curveAt(clip.expression, (step - clipStep) / perBar, 1.0);
                            const double loudness = value * e * e;
                            if (loudness <= 0.0) continue;
                            const std::int64_t start = tickAtMs(onsetMs(step, i, 0.0));
                            b.beats.push_back({start, start + std::max<std::int64_t>(1, std::llround(ticksPerStep)),
                                                  keyFor(*pattern, s), strengthOf(loudness)});
                            endSteps = std::max(endSteps, step + 1.0);
                        }
                    }
                }
                continue;
            }

            // --- ein Instrument
            if (pattern->muted) continue;
            const std::int64_t clipTick = tickAtStep(clipStep);
            const Specs& specs = specsOf(remembered, pattern->instrument);
            if (pattern->instrument != currentInstrument)
            {
                const std::int64_t tick = currentInstrument.isEmpty() ? 0 : clipTick;
                if (b.instrument.isEmpty()) b.instrument = pattern->instrument;
                currentInstrument = pattern->instrument;
                b.programme.push_back({tick, 0, specs.program});
                if (withPitch && specs.range > 0.0)
                {
                    // RPN 0: die Reichweite des Pitch Bend in Halbtoenen und Cent, danach RPN „keiner“
                    const int semitones = static_cast<int>(std::floor(specs.range));
                    const int cent = static_cast<int>(std::lround((specs.range - semitones) * 100.0));
                    for (const auto& [number, value] : std::array<std::pair<int, int>, 6>{
                             {{kRpnCoarse, 0}, {kRpnFine, 0}, {kDataCoarse, semitones}, {kDataFine, cent}, {kRpnCoarse, 127}, {kRpnFine, 127}}})
                        b.control.push_back({tick, number, value});
                }
            }
            if (pattern->pan != currentPan)
            {
                b.control.push_back({currentPan > 1.5 ? 0 : clipTick, kPan, std::clamp(static_cast<int>(std::lround(64.0 + 63.0 * pattern->pan)), 0, 127)});
                currentPan = pattern->pan;
            }

            const TimeLanes& z = pattern->timeLanes;
            if (countedPatterns.insert(pattern->name).second)
            {
                const bool other =
                    !z.from(ControlLane::Vibrato).empty() || !z.breath.empty() ||
                    std::any_of(z.lines.begin(), z.lines.end(), [](const LineLane& l) { return !l.points.empty(); }) ||
                    std::any_of(z.switchControl.begin(), z.switchControl.end(), [](const SwitchLane& s) {
                        return !s.points.empty() && s.art != QLatin1String(kLaneUnaCorda);
                    });
                if (other) ++m.otherLanes;
            }

            for (int round = 0; round < times; ++round)
            {
                const double before = clipStep + round * patternSteps;
                for (const Note& note : pattern->notes)
                {
                    const double step = before + note.step;
                    const double startMs = onsetMs(step, note.step, note.startOffset);
                    const double endMs = startMs + axis.durationMs(step + note.startOffset, noteDuration(note));
                    b.notes.push_back({tickAtMs(startMs), tickAtMs(endMs), note.height, strengthOf(note.loudness * pattern->loudness)});
                    endSteps = std::max(endSteps, axis.stepAtMs(endMs));
                    if (note.articulations != 0) ++m.articulations;
                    if (!note.bend.empty()) ++m.stringBend;
                }
            }

            // die Verlaeufe ueber den ganzen Clip, alle Wiederholungen
            const double length = patternSteps * times;
            const auto inPattern = [patternSteps](double x) { return std::fmod(x, patternSteps); };
            std::vector<double> starts;
            for (int round = 1; round < times; ++round) starts.push_back(round * patternSteps);
            const auto positionsOf = [&](const std::vector<LanePoint>& points) {
                std::vector<double> positions = starts;
                for (int round = 0; round < times; ++round)
                    for (const LanePoint& p : points) positions.push_back(round * patternSteps + p.position);
                return positions;
            };
            const auto line = [&](ControlLane lane, int number, const std::function<int(double)>& asValue, bool asBend = false) {
                const std::vector<LanePoint>& points = z.from(lane);
                const double defaultValue = laneDefault(lane);
                const auto f = [&](double x) { return curveAt(points, inPattern(x), defaultValue); };
                for (const LanePoint& p : sampleCurve(f, positionsOf(points), length, grid))
                {
                    const std::int64_t tick = tickAtStep(clipStep + p.position);
                    if (asBend)
                        b.bend.push_back({tick, 0, asValue(p.value)});
                    else
                        b.control.push_back({tick, number, asValue(p.value)});
                }
            };
            if (withSustain) line(ControlLane::Sustain, kSustain, value127);
            if (withSostenuto) line(ControlLane::Sostenuto, kSostenuto, value127);
            if (withPitch && specs.range > 0.0)
                line(ControlLane::Pitch, 0, [range = specs.range](double v) {
                    return std::clamp(static_cast<int>(std::lround(std::clamp(v, -range, range) / range * 8192.0)), -8192, 8191);
                }, true);
            if (withExpression)
            {
                // die Spur des Musters mal die Kurve am Clip (in Takten ab dem Anfang des Clips)
                const std::vector<LanePoint>& points = z.from(ControlLane::Expression);
                const auto f = [&](double x) { return curveAt(points, inPattern(x), 1.0) * curveAt(clip.expression, x / perBar, 1.0); };
                std::vector<double> positions = positionsOf(points);
                for (const LanePoint& p : clip.expression) positions.push_back(p.position * perBar);
                for (const LanePoint& p : sampleCurve(f, positions, length, grid))
                    b.control.push_back({tickAtStep(clipStep + p.position), kExpression, value127(p.value)});
            }
            if (withUna)
            {
                // ein Schalter: je Wiederholung der Wert am Anfang, dann jeder Punkt
                const auto una = std::find_if(z.switchControl.begin(), z.switchControl.end(),
                                              [](const SwitchLane& s) { return s.art == QLatin1String(kLaneUnaCorda); });
                static const std::vector<LanePoint> kNone;
                const std::vector<LanePoint>& points = una == z.switchControl.end() ? kNone : una->points;
                for (int round = 0; round < times; ++round)
                {
                    const double before = round * patternSteps;
                    b.control.push_back({tickAtStep(clipStep + before), kSoft, levelAt(points, 0.0) >= 0.5 ? 127 : 0});
                    for (const LanePoint& p : points)
                        if (p.position > 0.0 && p.position < patternSteps)
                            b.control.push_back({tickAtStep(clipStep + before + p.position), kSoft, p.value >= 0.5 ? 127 : 0});
                }
            }
        }
        if (b.notes.empty() && b.beats.empty()) continue;
        lanes.push_back({channel.name, channel.gainDb, std::move(b)});
    }

    // der Fader als Volume (ME3 a): 0 dB ist 127 — liegt ein Kanal darueber, steht der lauteste auf 127 (40 · lg wie Expression)
    double loudest = 0.0;
    for (const Output& lane : lanes) loudest = std::max(loudest, lane.gainDb);

    std::map<int, MidiChannel> channels;
    int instrumentChannels = 0;
    for (std::size_t i = 0; i < lanes.size(); ++i)
    {
        Output& lane = lanes[i];
        Contribution& b = lane.contribution;
        const int number = static_cast<int>(i) + 1;
        const int volume = lane.gainDb <= kChannelGainMinDb ? 0 : value127(std::pow(10.0, (lane.gainDb - loudest) / 40.0));
        std::vector<std::string> texts;
        if (!b.notes.empty()) texts.push_back(std::string(kTextInstrument) + b.instrument.toUtf8().toStdString());
        if (!b.beats.empty() && !b.kit.isEmpty()) texts.push_back(std::string(kTextKit) + b.kit.toUtf8().toStdString());
        const std::string trackName = lane.name.toUtf8().toStdString();
        if (!b.notes.empty())
        {
            const int k = kInstrumentChannels[static_cast<std::size_t>(instrumentChannels % static_cast<int>(kInstrumentChannels.size()))];
            if (instrumentChannels >= static_cast<int>(kInstrumentChannels.size())) ++m.sharedChannels;
            ++instrumentChannels;
            untangle(b.notes);
            d.voices.push_back({number, 0, k, trackName, std::move(b.notes), texts});
            MidiChannel& target = channels[k];
            target.channel = k;
            target.controllers.push_back({0, kVolume, volume});
            target.controllers.insert(target.controllers.end(), b.control.begin(), b.control.end());
            target.bend.insert(target.bend.end(), b.bend.begin(), b.bend.end());
            target.programme.insert(target.programme.end(), b.programme.begin(), b.programme.end());
        }
        if (!b.beats.empty())
        {
            untangle(b.beats);
            d.voices.push_back({number, 0, kDrumChannel, trackName, std::move(b.beats), texts});
            MidiChannel& target = channels[kDrumChannel];
            target.channel = kDrumChannel;
            target.controllers.push_back({0, kVolume, volume});
        }
    }
    std::stable_sort(d.voices.begin(), d.voices.end(), [](const MidiVoice& x, const MidiVoice& y) {
        return x.track != y.track ? x.track < y.track : x.channel < y.channel;
    });
    const auto sortByTime = [](std::vector<MidiValue>& values) {
        std::stable_sort(values.begin(), values.end(), [](const MidiValue& x, const MidiValue& y) { return x.tick < y.tick; });
    };
    for (auto& [number, channel] : channels)
    {
        sortByTime(channel.controllers);
        sortByTime(channel.bend);
        sortByTime(channel.programme);
        d.channels.push_back(std::move(channel));
    }
    d.lanes = static_cast<int>(lanes.size()) + 1;
    for (const MidiVoice& s : d.voices)
        for (const MidiNote& n : s.notes) d.end = std::max(d.end, n.end);

    // das Tempo: fest eine Angabe, mit Tempo-Spur je Schritt das mittlere des Schritts (ME3 a)
    const auto microsOf = [](double msPerBeat) { return std::clamp(std::llround(msPerBeat * 1000.0), 1LL, 0xFFFFFFLL); };
    long long previous = -1;
    const auto steps = static_cast<long long>(std::ceil(endSteps));
    for (long long k = 0; k < (axis.fixed() ? 1 : std::max(1LL, steps)); ++k)
    {
        const double stepMs = axis.durationMs(static_cast<double>(k), 1.0);
        const long long micros = microsOf(stepMs * perBeat);
        if (micros == previous) continue;
        d.tempo.push_back({tickAtStep(static_cast<double>(k)), 60'000'000.0 / static_cast<double>(micros)});
        previous = micros;
    }
    return out;
}

QStringList exportTexts(const MidiExportMessages& m)
{
    const auto tr = [](const char* text) { return QCoreApplication::translate("MidiExport", text); };
    const auto number = [](int n, const QString& one, const QString& more) { return QStringLiteral("%1 %2").arg(n).arg(n == 1 ? one : more); };
    QStringList texts;
    if (m.waveClips > 0)
        texts << tr("%1 left out: MIDI carries no recorded sound").arg(number(m.waveClips, tr("wave clip"), tr("wave clips")));
    if (m.effects > 0) texts << tr("%1 without their effects").arg(number(m.effects, tr("clip"), tr("clips")));
    if (m.articulations > 0)
        texts << tr("%1 without their articulations").arg(number(m.articulations, tr("note"), tr("notes")));
    if (m.stringBend > 0) texts << tr("%1 without the string bend").arg(number(m.stringBend, tr("note"), tr("notes")));
    if (m.otherLanes > 0)
        texts << tr("%1 with lanes MIDI does not carry (vibrato, other switches, core lines, breath marks): left out")
                     .arg(number(m.otherLanes, tr("pattern"), tr("patterns")));
    if (m.sharedChannels > 0)
        texts << tr("More than 15 tracks with notes: %1 a MIDI channel with another")
                     .arg(m.sharedChannels == 1 ? tr("1 track shares") : tr("%1 tracks share").arg(m.sharedChannels));
    return texts;
}

}  // namespace lumi::loop::midi
