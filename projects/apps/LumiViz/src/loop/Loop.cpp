/**
 * @file Loop.cpp
 * @brief Loop: data model and file `.lvloop`
 */

#include "loop/Loop.hpp"

#include "loop/Exchange.hpp"  // the wrapper for the origin of a wave pattern (stage 15b)
#include "loop/Noises.hpp"  // Release and pedal (S303)
#include "loop/SympatheticResonance.hpp"  // the windows of the sympathetic resonance (31e-2)
#include "loop/PedalPlan.hpp"
#include "loop/BowPlan.hpp"  // 36-8e
#include "loop/StringPlan.hpp"
#include "loop/Sample.hpp"
#include "loop/WaveSound.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace lumi::loop
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-loop");
// 2 (S108): an arrangement — channels with clips, the kit in the pattern. Version 1
// (kit at the loop, sequence as a list) existed for only one day and is not read.
// 3 (S113, decision F2 a): the effects at the clip. Version 2 is still
// read, 3 is always written.
// 4 (S115, stage 11c, decisions K1 a and K2 a): a track can also name an
// own sample (`user:<name>`) or an instrument with note and length.
// 5 (S118, stage 16a, decisions K1 a, K3 a, K4 a): the effects at the clip are
// a chain of effect blocks — `path` instead of `effects`, with the filter as the
// fourth effect block. Versions 2 to 4 are still read: their `effects`
// become the chain Distortion, Echo, Reverb.
// 6 (S124, decision B1 a): a pattern can be 1 to 3 bars long — an
// older program stretched it to 4 and appended silence; it still reads the file,
// but reports that it is newer.
// 7 (S124, decision E1 a): the switch `fxOn` at the clip — an older
// program played a switched-off clip with effects.
// 8 (S132, stage 23a, decisions S-M2 a, S-M2c a): a note can carry its string as the fifth
// value, an instrument pattern the field `stringChoice` — an
// older program would silently lose both.
// 9 (S134, stage 24a, decisions S-W2 a to S-W4 a, S-W11 a): an instrument pattern
// always carries `strum`, plus `strokes` if there are any; a note its articulations as the sixth value
// (the string is then there as the fifth value, −1 = none).
// 10 (S136, stage 25a, decisions S-L1 a, S-L2 a): the articulations legato (16)
// and slide (32), a note its bend as the seventh value (`[[time, semitones], …]`,
// string and articulations then come before it) — an older program would
// silently lose both.
// 11 (S139, stage 27e-1, decision LL3 a): the fader per channel `gain` in dB — an
// older program played every channel at 0 dB. Plus (27e-3, LL7 a) `limiter`
// at the loop.
// 12 (S140, stage 28a, decisions SF5 d, SK1 a to SK8 a): the lanes over time —
// at the instrument pattern `lanes` (Sustain, Sostenuto, Expression, Vibrato, Pitch and
// `switches`), at the clip `expression`, both always written — an older program
// would silently lose both.
// 13 (S144, stage 30f, decision FV2 a): at the clip `frozen`, the fingerprint of the
// frozen revision, always written (empty = not frozen) — an
// older program would silently lose it.
// 14 (S157, stage 31d-9, decisions HD2 a, HD2-1 a, N1 a): per note the voice and the
// offset of start and end in fractions of a step (in the note's line, if
// set), at the instrument pattern the names of the voices `voices` (always written) — an
// older program would silently lose both.
// 15 (S168, stage 15a, decision RS1-1 a): per pattern `swingOffset`, the distance of its swing
// from the loop's swing, always written — an older program silently swung wrong.
// 16 (S169, stage 15b, decisions WV1 a to WV9 a): the kind `wave` — a pattern plays an
// audio file, all fields always written; an older program would drop the pattern with
// its clips (unknown kind, with a line in the report).
// 17 (S171, stage 15l, decisions WV5 a, ST1 a, ST2 a): per channel the id `id` (always
// written) and the effect block `sidechain`, which names a channel by its id — an
// older program would drop the effect block (unknown, with a line in the report) and forget
// the ids.
// 18 (stage 34h-5, TM2 a): `coreTracks` on a drum track with an instrument.
// 19 (S265, SPT-1, decisions SV1 a, SV2 a, SPT1-1 a): every control lane and the expression at the
// clip are lines — before the first point the default applies, two points at one position are
// a jump, the pedals run as a line (switches stay steps). When an older file is read,
// a curve whose first point lies after the start gets a point there with
// that point's value, and every step of a pedal becomes a jump — it sounds the same. An older
// program would read two points at one position as one and pedal ramps as steps.
// 20 (S266, SPT-3, decisions TP1 a, TP1-1 a): the tempo lane `tempo` at the loop (position in
// steps, BPM, q of the ramp), always written — an older program silently played at the
// fixed tempo.
// 21 (S280, 34m-10e, AT3-1 a): the lines of the core `lines` in `lanes` (such as `breath`, `lip`
// for brass), always written — an older program silently dropped them.
// 22 (S281, 34m-10f-2, AZ1 a): the breath marks `breaths` in `lanes` (position in steps,
// duration in seconds), always written — an older program played the notes unshortened;
// plus (34m-10f-3, LV1 a, FS1-1 a) at the instrument pattern the lungs `lungs` (`on`, `capacity` in litres,
// `dynamicScale`),
// always written — an older program played without lungs.
// 23 (S284, 34m-10f-8, EA1 a): a breath mark in `breaths` as a triple [step, duration, amount] (amount
// 0.05 … 1 of the supply), always written; a pair from version 22 is a full breath — an older program
// does not read the amount and takes a full breath at every mark.
// 24 (S295, 34m-10h-3, BH1 a): the articulation Soft tongue (512) at the note; legato (16) and slide (32)
// now slur blown notes as well — an older program dropped the bit and tongued every note anew.
// 25 (S304, 31g, RG2 a): the upper manual of the harpsichord (1024) at the note — an older program dropped the bit and
// played the note on the lower one.
// 26 (S321, 36-8e, BO26 a, BO27 a): the way of bowing (2048 spiccato, 4096 tremolo, 8192 col legno, 16384 pizzicato;
// without one arco) and the set stroke (32768 down, 65536 up; without one alternating) at the note — an older program
// dropped the bits and bowed every note arco.
// 28 (S326, 37-8e, RO24 a, RO25 a): tongue and sound of a reed instrument (131072 staccato, 262144 slap, 524288 flutter
// tongue, 1048576 subtone) at the note, and its trill as the eleventh value of the note's line ([semitones, pairs of notes per
// second, seconds before it], only if set) — an older program dropped both.
// The newest one is always written.
constexpr int kVersion = kLoopFormatVersion;
constexpr int kVersionOldest = 2;
const QString kKitPrefix = QStringLiteral("kit:");
const QString kLibraryPrefix = QStringLiteral("lib:");
const QString kFrozenPrefix = QStringLiteral("frozen:");
const QString kKindDrumkit = QStringLiteral("drumkit");
const QString kKindInstrument = QStringLiteral("instrument");
const QString kKindWave = QStringLiteral("wave");

/// Does the text look like a fingerprint (`clipFingerprint`: 40 characters 0–9, a–f)?
bool isFingerprint(const QString& text)
{
    return text.size() == 40 && std::all_of(text.begin(), text.end(), [](QChar z) {
               return (z >= u'0' && z <= u'9') || (z >= u'a' && z <= u'f');
           });
}
const QString kTonePrefix = QStringLiteral("inst:");
const QString kInstrumentDefault = QStringLiteral("piano");
const QString kInstrumentExtension = QStringLiteral(".lvinst");
const QString kKitExtension = QStringLiteral(".lvkit");

// Paths as in the `.lvcomp` (composer/Composition.cpp): relative to the folder
// of the file if the sample is below it, otherwise absolute.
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

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

/// Qt writes every number of a list on a line of its own — with 64 steps
/// per track the file becomes unreadably long. Lists that contain only numbers
/// are put on one line here.
QByteArray numberSeriesOnOneLine(const QByteArray& json)
{
    static const QRegularExpression kSeries(QStringLiteral("\\[\\s*(-?[0-9][-0-9.eE+,\\s]*)\\]"));
    static const QRegularExpression kWhitespace(QStringLiteral("\\s+"));
    const QString text = QString::fromUtf8(json);
    QString out;
    out.reserve(text.size());
    qsizetype position = 0;
    QRegularExpressionMatchIterator matches = kSeries.globalMatch(text);
    while (matches.hasNext())
    {
        const QRegularExpressionMatch m = matches.next();
        out += QStringView(text).mid(position, m.capturedStart() - position);
        out += QLatin1Char('[') + m.captured(1).remove(kWhitespace).replace(QLatin1Char(','), QStringLiteral(", ")) +
               QLatin1Char(']');
        position = m.capturedEnd();
    }
    out += QStringView(text).mid(position);
    return out.toUtf8();
}

// --- Effects at the clip ---

struct TimeName
{
    EchoTime time;
    const char* name;
};
constexpr TimeName kEchoTimes[] = {
    {EchoTime::Sixteenth, "1/16"}, {EchoTime::Eighth, "1/8"}, {EchoTime::DottedEighth, "1/8d"},
    {EchoTime::Quarter, "1/4"},      {EchoTime::Half, "1/2"},
};

QString echoTimeName(EchoTime time)
{
    for (const TimeName& z : kEchoTimes)
        if (z.time == time) return QLatin1String(z.name);
    return QLatin1String(kEchoTimes[2].name);
}

const QString kEffectBlockFilter = QStringLiteral("filter");
const QString kEffectBlockDistortion = QStringLiteral("distortion");
const QString kEffectBlockEcho = QStringLiteral("echo");
const QString kEffectBlockReverb = QStringLiteral("reverb");
const QString kEffectBlockSidechain = QStringLiteral("sidechain");

void sanitizeEffectBlock(ClipFilter& f)
{
    const ClipFilter defaultValue;
    if (f.kind < FilterKind::LowPass || f.kind > FilterKind::Bandpass) f.kind = defaultValue.kind;
    f.hz = inLimits(f.hz, kClipFilterHzMin, kClipFilterHzMax, defaultValue.hz);
    f.resonance = inLimits(f.resonance, 0.0, 1.0, defaultValue.resonance);
}

void sanitizeEffectBlock(ClipDistortion& v)
{
    const ClipDistortion defaultValue;
    v.drive = inLimits(v.drive, 0.0, 1.0, defaultValue.drive);
    v.tone = inLimits(v.tone, 0.0, 1.0, defaultValue.tone);
    v.mix = inLimits(v.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipEcho& e)
{
    const ClipEcho defaultValue;
    if (e.time < EchoTime::Sixteenth || e.time > EchoTime::Half) e.time = defaultValue.time;
    e.feedback = inLimits(e.feedback, 0.0, kEchoFeedbackMax, defaultValue.feedback);
    e.damping = inLimits(e.damping, 0.0, 1.0, defaultValue.damping);
    e.mix = inLimits(e.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipHall& h)
{
    const ClipHall defaultValue;
    h.size = inLimits(h.size, 0.0, 1.0, defaultValue.size);
    h.seconds = inLimits(h.seconds, kReverbSecMin, kReverbSecMax, defaultValue.seconds);
    h.damping = inLimits(h.damping, 0.0, 1.0, defaultValue.damping);
    h.mix = inLimits(h.mix, 0.0, 1.0, defaultValue.mix);
}

void sanitizeEffectBlock(ClipSidechain& s)
{
    const ClipSidechain defaultValue;
    s.channel = std::max(0, s.channel);
    s.depthDb = inLimits(s.depthDb, 0.0, kSidechainDepthMaxDb, defaultValue.depthDb);
    s.attackMs = inLimits(s.attackMs, kSidechainAttackMinMs, kSidechainAttackMaxMs, defaultValue.attackMs);
    s.releaseMs = inLimits(s.releaseMs, kSidechainReleaseMinMs, kSidechainReleaseMaxMs, defaultValue.releaseMs);
}

/// The chain of a clip: at most `kEffectBlocksMax` (K4 a — whatever is behind
/// that is dropped), every value within its limits.
void sanitizeEffects(ClipEffects& e)
{
    if (e.series.size() > static_cast<std::size_t>(kEffectBlocksMax))
        e.series.erase(e.series.begin() + kEffectBlocksMax, e.series.end());
    for (ClipEffectBlock& effectBlock : e.series)
        std::visit([](auto& values) { sanitizeEffectBlock(values); }, effectBlock);
}

QJsonObject effectBlockToJson(const ClipFilter& f)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockFilter;
    v[QStringLiteral("on")] = f.on;
    v[QStringLiteral("filterType")] = filterKindName(f.kind);
    v[QStringLiteral("cutoff")] = f.hz;
    v[QStringLiteral("resonance")] = f.resonance;
    return v;
}

QJsonObject effectBlockToJson(const ClipDistortion& w)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockDistortion;
    v[QStringLiteral("on")] = w.on;
    v[QStringLiteral("drive")] = w.drive;
    v[QStringLiteral("tone")] = w.tone;
    v[QStringLiteral("mix")] = w.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipEcho& e)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockEcho;
    v[QStringLiteral("on")] = e.on;
    v[QStringLiteral("time")] = echoTimeName(e.time);
    v[QStringLiteral("feedback")] = e.feedback;
    v[QStringLiteral("damping")] = e.damping;
    v[QStringLiteral("mix")] = e.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipHall& h)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockReverb;
    v[QStringLiteral("on")] = h.on;
    v[QStringLiteral("size")] = h.size;
    v[QStringLiteral("decay")] = h.seconds;
    v[QStringLiteral("damping")] = h.damping;
    v[QStringLiteral("mix")] = h.mix;
    return v;
}

QJsonObject effectBlockToJson(const ClipSidechain& s)
{
    QJsonObject v;
    v[QStringLiteral("type")] = kEffectBlockSidechain;
    v[QStringLiteral("on")] = s.on;
    v[QStringLiteral("channel")] = s.channel;
    v[QStringLiteral("depth")] = s.depthDb;
    v[QStringLiteral("attack")] = s.attackMs;
    v[QStringLiteral("release")] = s.releaseMs;
    return v;
}

/// The chain as the list `path`, from front to back. A clip without effect blocks
/// does not carry the field; a switched-off effect block is there with its values.
QJsonArray chainToJson(const ClipEffects& e)
{
    QJsonArray series;
    for (const ClipEffectBlock& effectBlock : e.series)
        series.append(std::visit([](const auto& values) { return effectBlockToJson(values); }, effectBlock));
    return series;
}

ClipFilter filterFromJson(const QJsonObject& v)
{
    ClipFilter f;
    f.on = v.value(QStringLiteral("on")).toBool(false);
    f.kind = filterKindFrom(v.value(QStringLiteral("filterType")).toString());
    f.hz = v.value(QStringLiteral("cutoff")).toDouble(f.hz);
    f.resonance = v.value(QStringLiteral("resonance")).toDouble(f.resonance);
    return f;
}

ClipDistortion distortionFromJson(const QJsonObject& v)
{
    ClipDistortion w;
    w.on = v.value(QStringLiteral("on")).toBool(false);
    w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
    w.tone = v.value(QStringLiteral("tone")).toDouble(w.tone);
    w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
    return w;
}

ClipEcho echoFromJson(const QJsonObject& v, QStringList* report)
{
    ClipEcho e;
    e.on = v.value(QStringLiteral("on")).toBool(false);
    if (const QJsonValue time = v.value(QStringLiteral("time")); !time.isUndefined())
    {
        const QString name = time.toString();
        const auto* matches = std::find_if(std::begin(kEchoTimes), std::end(kEchoTimes),
                                           [&name](const TimeName& z) { return name == QLatin1String(z.name); });
        if (matches != std::end(kEchoTimes))
            e.time = matches->time;
        else if (report != nullptr)
        {
            const QString row = QCoreApplication::translate("lumi::loop", "Unknown echo time '%1'").arg(name);
            if (!report->contains(row)) report->append(row);
        }
    }
    e.feedback = v.value(QStringLiteral("feedback")).toDouble(e.feedback);
    e.damping = v.value(QStringLiteral("damping")).toDouble(e.damping);
    e.mix = v.value(QStringLiteral("mix")).toDouble(e.mix);
    return e;
}

ClipHall reverbFromJson(const QJsonObject& v)
{
    ClipHall h;
    h.on = v.value(QStringLiteral("on")).toBool(false);
    h.size = v.value(QStringLiteral("size")).toDouble(h.size);
    h.seconds = v.value(QStringLiteral("decay")).toDouble(h.seconds);
    h.damping = v.value(QStringLiteral("damping")).toDouble(h.damping);
    h.mix = v.value(QStringLiteral("mix")).toDouble(h.mix);
    return h;
}

ClipSidechain sidechainFromJson(const QJsonObject& v)
{
    ClipSidechain s;
    s.on = v.value(QStringLiteral("on")).toBool(false);
    s.channel = v.value(QStringLiteral("channel")).toInt(0);
    s.depthDb = v.value(QStringLiteral("depth")).toDouble(s.depthDb);
    s.attackMs = v.value(QStringLiteral("attack")).toDouble(s.attackMs);
    s.releaseMs = v.value(QStringLiteral("release")).toDouble(s.releaseMs);
    return s;
}

/// The list `path` (since version 5). An effect block this program
/// does not know is dropped — that is in the report.
ClipEffects chainFromJson(const QJsonArray& series, QStringList* report)
{
    ClipEffects e;
    for (const QJsonValue& entry : series)
    {
        const QJsonObject v = entry.toObject();
        const QString kind = v.value(QStringLiteral("type")).toString();
        if (kind == kEffectBlockFilter)
            e.series.emplace_back(filterFromJson(v));
        else if (kind == kEffectBlockDistortion)
            e.series.emplace_back(distortionFromJson(v));
        else if (kind == kEffectBlockEcho)
            e.series.emplace_back(echoFromJson(v, report));
        else if (kind == kEffectBlockReverb)
            e.series.emplace_back(reverbFromJson(v));
        else if (kind == kEffectBlockSidechain)  // since version 17
            e.series.emplace_back(sidechainFromJson(v));
        else if (report != nullptr)
        {
            const QString row = QCoreApplication::translate("lumi::loop", "Unknown effect '%1'").arg(kind);
            if (!report->contains(row)) report->append(row);
        }
    }
    return e;
}

/// The field `effects` up to version 4: three fixed effects of which the file
/// contained only what differed from the default. It becomes the chain in the
/// sequence in which they were computed — Distortion, Echo, Reverb; whatever was not
/// in the file does not become an effect block.
ClipEffects effectsFromJson(const QJsonObject& o, QStringList* report)
{
    ClipEffects e;
    if (const QJsonValue value = o.value(kEffectBlockDistortion); value.isObject())
        e.series.emplace_back(distortionFromJson(value.toObject()));
    if (const QJsonValue value = o.value(kEffectBlockEcho); value.isObject())
        e.series.emplace_back(echoFromJson(value.toObject(), report));
    if (const QJsonValue value = o.value(kEffectBlockReverb); value.isObject())
        e.series.emplace_back(reverbFromJson(value.toObject()));
    return e;
}

// --- Sounds and wave patterns ---

/// The line for the report if a named sound is missing — an own or
/// bundled sample, a file; empty = it is there (or a sound of the kit, or none).
QString missingSound(const QString& sound)
{
    if (isOwnSound(sound) || isLibrarySound(sound))
    {
        const QString file = sampleFile(sound);
        if (file.isEmpty() || !QFileInfo::exists(file)) return QCoreApplication::translate("lumi::loop", "Sample not found: %1").arg(sound);
        return {};
    }
    if (!sound.isEmpty() && !isKitSound(sound) && !QFileInfo::exists(sound))
        return QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(sound));
    return {};
}

/// A wave pattern in `o` (name, bars and kind are already there): since version 16, all
/// fields always written.
QJsonObject waveAsJson(const Pattern& m, const QString& baseFolder, QJsonObject o)
{
    const WaveSpec& w = m.wave;
    // a reference like that of a sample layer (WV2 a): an own or bundled one by name
    o[QStringLiteral("file")] =
        isBundledSound(w.file) || isOwnSound(w.file) ? w.file : forFile(w.file, baseFolder);
    o[QStringLiteral("start")] = w.start;
    o[QStringLiteral("end")] = w.end;
    o[QStringLiteral("offset")] = w.offset;
    o[QStringLiteral("lead")] = w.leadS;  // since version 27 (36-9d)
    o[QStringLiteral("gain")] = w.gainDb;
    o[QStringLiteral("fadeIn")] = w.fadeInMs;
    o[QStringLiteral("fadeOut")] = w.fadeOutMs;
    o[QStringLiteral("referenceBpm")] = w.referenceBpm;
    o[QStringLiteral("followTempo")] = w.followsTempo;
    o[QStringLiteral("pitchMethod")] = pitchKindName(w.pitchKind);
    o[QStringLiteral("lanes")] = timeLanesToJson(m.timeLanes);
    // Autotune: per section one line with start, end, target tone, cents, Strength, Speed
    QJsonArray sections;
    for (const AutotuneSection& a : w.autotune.sections)
        sections.append(QJsonArray{a.start, a.end, a.targetPitch, a.targetCent, a.strength, a.speedMs});
    o[QStringLiteral("autotune")] = QJsonObject{
        {QStringLiteral("key"), w.autotune.rootNote},
        {QStringLiteral("scale"), scaleName(w.autotune.scale)},
        {QStringLiteral("strength"), w.autotune.strength},
        {QStringLiteral("speed"), w.autotune.speedMs},
        {QStringLiteral("sections"), sections},
    };
    // the origin after Bounce (WV7 a) in the wrapper of a `.lvclip` (§4o); empty = none
    o[QStringLiteral("origin")] =
        w.origin.empty() ? QJsonObject{} : exchangeToJson(ExchangeKind::Clip, w.origin.clip(), baseFolder);
    return o;
}

void waveFromJson(const QJsonObject& o, Pattern& m, const QString& baseFolder, QStringList* report)
{
    WaveSpec& w = m.wave;
    const QString file = o.value(QStringLiteral("file")).toString();
    w.file = isBundledSound(file) || isOwnSound(file) ? file : fromFile(file, baseFolder);
    if (report != nullptr)
        if (const QString row = missingSound(w.file); !row.isEmpty() && !report->contains(row))
            report->append(row);
    w.start = o.value(QStringLiteral("start")).toDouble(0.0);
    w.end = o.value(QStringLiteral("end")).toDouble(0.0);
    w.offset = o.value(QStringLiteral("offset")).toDouble(0.0);
    w.leadS = o.value(QStringLiteral("lead")).toDouble(0.0);
    w.gainDb = o.value(QStringLiteral("gain")).toDouble(0.0);
    w.fadeInMs = o.value(QStringLiteral("fadeIn")).toDouble(0.0);
    w.fadeOutMs = o.value(QStringLiteral("fadeOut")).toDouble(0.0);
    w.referenceBpm = o.value(QStringLiteral("referenceBpm")).toDouble(120.0);
    w.followsTempo = o.value(QStringLiteral("followTempo")).toBool(false);
    w.pitchKind = pitchKindFromName(o.value(QStringLiteral("pitchMethod")).toString());
    m.timeLanes = timeLanesFromJson(o.value(QStringLiteral("lanes")).toObject());
    const QJsonObject autotune = o.value(QStringLiteral("autotune")).toObject();
    w.autotune.rootNote = autotune.value(QStringLiteral("key")).toInt(0);
    w.autotune.scale = scaleFromName(autotune.value(QStringLiteral("scale")).toString());
    w.autotune.strength = autotune.value(QStringLiteral("strength")).toDouble(w.autotune.strength);
    w.autotune.speedMs = autotune.value(QStringLiteral("speed")).toDouble(w.autotune.speedMs);
    for (const QJsonValue& av : autotune.value(QStringLiteral("sections")).toArray())
    {
        const QJsonArray values = av.toArray();
        if (values.size() < 3) continue;
        AutotuneSection a;
        a.start = values[0].toDouble();
        a.end = values[1].toDouble();
        a.targetPitch = values[2].toInt(60);
        a.targetCent = values.size() > 3 ? values[3].toInt(0) : 0;
        a.strength = values.size() > 4 ? values[4].toDouble(w.autotune.strength) : w.autotune.strength;
        a.speedMs = values.size() > 5 ? values[5].toDouble(w.autotune.speedMs) : w.autotune.speedMs;
        w.autotune.sections.push_back(a);
    }
    const QJsonObject origin = o.value(QStringLiteral("origin")).toObject();
    if (origin.isEmpty()) return;
    // what is missing in the origin is reported only by *Bounce again* — it is not played
    Loop clip;
    if (exchangeFromJson(origin, ExchangeKind::Clip, clip, baseFolder))
        w.origin = Origin(std::move(clip));
    else if (report != nullptr)
        report->append(QCoreApplication::translate("lumi::loop", "Bounce origin not readable: %1").arg(m.name));
}

}  // namespace

double echoBeats(EchoTime time)
{
    switch (time)
    {
        case EchoTime::Sixteenth: return 0.25;
        case EchoTime::Eighth: return 0.5;
        case EchoTime::DottedEighth: return 0.75;
        case EchoTime::Quarter: return 1.0;
        case EchoTime::Half: return 2.0;
    }
    return 0.75;
}

bool isKitSound(const QString& sound)
{
    return sound.startsWith(kKitPrefix);
}

bool isLibrarySound(const QString& sound)
{
    return sound.startsWith(kLibraryPrefix);
}

bool isBundledSound(const QString& sound)
{
    return isKitSound(sound) || isLibrarySound(sound);
}

QString pathForFile(const QString& file, const QString& baseFolder)
{
    return forFile(file, baseFolder);
}

QString pathFromFile(const QString& entry, const QString& baseFolder)
{
    return fromFile(entry, baseFolder);
}

bool isOwnSound(const QString& sound)
{
    return isOwnSample(sound);
}

std::vector<CoreLaneValue> sanitizeCoreLanes(std::vector<CoreLaneValue> values)
{
    std::vector<CoreLaneValue> out;
    for (CoreLaneValue& w : values)
    {
        w.name = w.name.trimmed();
        if (w.name.isEmpty() || !std::isfinite(w.value)) continue;
        if (!std::all_of(w.name.begin(), w.name.end(), [](QChar c) { return c.isLetter() && c.unicode() < 128; })) continue;
        const auto present = std::find_if(out.begin(), out.end(), [&w](const CoreLaneValue& x) { return x.name == w.name; });
        if (present != out.end())
            present->value = w.value;  // the last one applies
        else
            out.push_back(std::move(w));
    }
    std::sort(out.begin(), out.end(), [](const CoreLaneValue& a, const CoreLaneValue& b) { return a.name < b.name; });
    return out;
}

QJsonObject coreLanesToJson(const std::vector<CoreLaneValue>& values)
{
    QJsonObject o;
    for (const CoreLaneValue& w : sanitizeCoreLanes(values)) o[w.name] = w.value;
    return o;
}

std::vector<CoreLaneValue> coreLanesFromJson(const QJsonObject& object)
{
    std::vector<CoreLaneValue> values;
    for (auto it = object.begin(); it != object.end(); ++it)
        if (it.value().isDouble()) values.push_back(CoreLaneValue{it.key(), it.value().toDouble()});
    return sanitizeCoreLanes(std::move(values));
}

QString Track::isPlaying() const
{
    if (instrument.isEmpty()) return sound;
    if (coreTracks.empty()) return toneSound(instrument, height, durationMs);  // the same name as up to stage 34h
    ToneSpec tone;
    tone.instrument = instrument;
    tone.height = height;
    tone.durationMs = durationMs;
    tone.coreTracks = coreTracks;
    return toneSound(tone);
}

bool isTone(const QString& sound)
{
    return sound.startsWith(kTonePrefix);
}

QString toneSound(const QString& instrument, int height, int durationMs)
{
    return QStringLiteral("%1%2:%3:%4").arg(kTonePrefix, instrument).arg(height).arg(durationMs);
}

QString instrumentDefault()
{
    return kInstrumentDefault;
}

bool isInstrumentFile(const QString& soundRef)
{
    return soundRef.endsWith(kInstrumentExtension, Qt::CaseInsensitive);
}

namespace
{

/// 37-8e: the letters of tongue and sound behind `:c`.
constexpr std::pair<char, int> kReedLetters[] = {{'k', kStaccato}, {'s', kSlap}, {'f', kFlutterTongue}, {'u', kSubtone}};

/// `1/5.5/100` — semitones, pairs of notes per second, ms before it.
QString trillText(const core_models::Trill& trill)
{
    return QStringLiteral("%1/%2/%3").arg(trill.semitones).arg(QString::number(trill.rate, 'g', 12)).arg(std::lround(trill.startS * 1000.0));
}
bool parseTrill(QStringView text, core_models::Trill& trill)
{
    const auto parts = text.split(QLatin1Char('/'));
    if (parts.size() != 3) return false;
    bool semitonesOk = false, rateOk = false, msOk = false;
    trill = {parts[0].toInt(&semitonesOk), parts[1].toDouble(&rateOk), parts[2].toInt(&msOk) / 1000.0};
    return semitonesOk && rateOk && msOk && trill.semitones > 0 && trill.semitones <= core_models::kTrillSemitonesMax &&
           trill.rate >= core_models::kTrillRateMin && trill.rate <= core_models::kTrillRateMax && trill.startS >= 0.0;
}

}  // namespace

void sanitizeTrill(core_models::Trill& trill)
{
    trill.semitones = std::clamp(trill.semitones, 0, core_models::kTrillSemitonesMax);
    if (trill.semitones == 0)
    {
        trill = {};
        return;
    }
    // hundredths and whole ms: the name of the tone carries exactly these values
    const core_models::Trill standard;
    trill.rate = std::round(inLimits(trill.rate, core_models::kTrillRateMin, core_models::kTrillRateMax, standard.rate) * 100.0) / 100.0;
    trill.startS = std::round(inLimits(trill.startS, 0.0, kTrillStartMaxS, standard.startS) * 1000.0) / 1000.0;
}

QString toneSound(const ToneSpec& tone)
{
    QString name = toneSound(tone.instrument, tone.height, tone.durationMs);
    if (tone.stringIndex >= 0) name += QStringLiteral(":s%1").arg(tone.stringIndex);
    if (tone.partial > 1) name += QStringLiteral(":h%1").arg(tone.partial);  // since stage 24b
    if (tone.direction == Direction::Up) name += QStringLiteral(":u");
    if ((tone.articulations & kPalmMute) != 0) name += QStringLiteral(":m");
    if ((tone.articulations & kTapping) != 0) name += QStringLiteral(":t");
    // since stage 34m-8 (BW1 a, BW2 a): Fall, Doit, Growl
    if ((tone.articulations & kFall) != 0) name += QStringLiteral(":f");
    if ((tone.articulations & kDoit) != 0) name += QStringLiteral(":d");
    if ((tone.articulations & kGrowl) != 0) name += QStringLiteral(":g");
    if ((tone.articulations & kUpperManual) != 0) name += QStringLiteral(":o");  // since S304 (RG2 a)
    // since stage 36-8e: the way of bowing (1 spiccato, 2 tremolo, 3 col legno, 4 pizzicato)
    for (int k = 0; k < 4; ++k)
        if ((tone.articulations & (kSpiccato << k)) != 0) name += QStringLiteral(":n%1").arg(k + 1);
    // since 37-8e: tongue, sound and trill of a reed instrument
    if ((tone.articulations & kReedArticulations) != 0)
    {
        name += QStringLiteral(":c");
        for (const auto& [letter, bit] : kReedLetters)
            if ((tone.articulations & bit) != 0) name += QLatin1Char(letter);
    }
    if (tone.trill.semitones > 0) name += QStringLiteral(":j") + trillText(tone.trill);
    // since stage 25b (S-L6 a): the contour and the bend, readable
    if (!tone.contour.empty())
    {
        QStringList parts;
        for (const ToneChange& w : tone.contour)
        {
            QString part = QStringLiteral("%1%2%3").arg(w.ms).arg(w.glides ? QLatin1Char('g') : w.soft ? QLatin1Char('w') : QLatin1Char('l')).arg(w.height);
            if (w.velocityLevel) part += QLatin1Char('a') + QString::number(*w.velocityLevel);  // since 34m-10h-3
            if (w.growl) part += QLatin1Char('g');
            if (w.flutter) part += QLatin1Char('f');  // since 37-8e
            if (w.subtone) part += QLatin1Char('u');
            if (w.trill.semitones > 0) part += QLatin1Char('t') + trillText(w.trill);
            parts << part;
        }
        name += QStringLiteral(":v") + parts.join(QLatin1Char(','));
    }
    if (!tone.bend.empty())
    {
        QStringList parts;
        for (const ToneBend& b : tone.bend) parts << QStringLiteral("%1-%2").arg(b.ms).arg(b.quarter);
        name += QStringLiteral(":b") + parts.join(QLatin1Char(','));
    }
    // since stage 28c-1b: the lanes Pitch and Vibrato, per point ms and cents; since 28c-2b
    // Expression, per point ms and thousandths
    const auto contourText = [](const auto& points, auto value) {
        QStringList parts;
        for (const auto& p : points) parts << QStringLiteral("%1=%2").arg(p.ms).arg(p.*value);
        return parts.join(QLatin1Char(','));
    };
    if (!tone.pitch.empty()) name += QStringLiteral(":q") + contourText(tone.pitch, &TonePoint::cent);
    if (!tone.vibrato.empty()) name += QStringLiteral(":w") + contourText(tone.vibrato, &TonePoint::cent);
    if (!tone.patternExpression.empty()) name += QStringLiteral(":x") + contourText(tone.patternExpression, &LevelPoint::thousandths);
    if (!tone.clipExpression.empty()) name += QStringLiteral(":y") + contourText(tone.clipExpression, &LevelPoint::thousandths);
    if (tone.part != TonePart::All) name += QStringLiteral(":p%1").arg(static_cast<int>(tone.part));  // since stage 25c
    // since stage 34h-5 (TM2 a): the fixed values of the core's tracks, ordered
    if (const std::vector<CoreLaneValue> values = sanitizeCoreLanes(tone.coreTracks); !values.empty())
    {
        QStringList parts;
        for (const CoreLaneValue& w : values) parts << w.name + QLatin1Char('=') + QString::number(w.value, 'g', 12);
        name += QStringLiteral(":k") + parts.join(QLatin1Char(','));
    }
    // since stage 34m-8 (BW5 a): switch lanes over time
    if (!tone.switchContour.empty())
    {
        QStringList lanes;
        for (const SwitchContour& v : tone.switchContour)
        {
            QStringList points;
            for (const SwitchPoint& p : v.points) points << QStringLiteral("%1=%2").arg(p.ms).arg(QString::number(p.value, 'g', 12));
            lanes << v.name + QLatin1Char('@') + points.join(QLatin1Char(','));
        }
        name += QStringLiteral(":z") + lanes.join(QLatin1Char('/'));
    }
    if (tone.startMs > 0) name += QStringLiteral(":i%1").arg(tone.startMs);  // since 38-8
    if (tone.seed != 0) name += QStringLiteral(":r%1").arg(tone.seed);  // since stage 34m-10d-1 (SA1 a)
    if (tone.velocityLevel < 0) name += QStringLiteral(":a%1").arg(tone.velocityLevel);  // since stage 31a (HK2 a)
    if (tone.endMs > 0) name += QStringLiteral(":e%1").arg(tone.endMs);
    return name;
}

namespace
{

/// `:v240l59,480g62` — per change ms, `l`, `g` or (34m-10h-3) `w`, the pitch; on blown notes followed by `a<velocityLevel>`
/// and `g` for growl (`240w62a-6g`).
bool parseContour(QStringView text, std::vector<ToneChange>& contour)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        qsizetype kind = 0;
        while (kind < part.size() && part[kind].isDigit()) ++kind;
        if (kind == 0 || kind + 1 >= part.size()) return false;
        const QChar character = part[kind];
        if (character != QLatin1Char('l') && character != QLatin1Char('g') && character != QLatin1Char('w')) return false;
        bool msOk = false;
        bool pitchOk = false;
        const int ms = part.left(kind).toInt(&msOk);
        ToneChange w{ms, 0, character == QLatin1Char('g'), character == QLatin1Char('w')};
        QStringView rest = part.mid(kind + 1);
        if (const qsizetype t = rest.indexOf(QLatin1Char('t')); t >= 0)  // since 37-8e, from the back: trill, subtone, flutter
        {
            if (!parseTrill(rest.mid(t + 1), w.trill)) return false;
            rest = rest.left(t);
        }
        for (const auto& [letter, field] : {std::pair{'u', &ToneChange::subtone}, std::pair{'f', &ToneChange::flutter}})
            if (rest.endsWith(QLatin1Char(letter)))
            {
                w.*field = true;
                rest.chop(1);
            }
        if (rest.endsWith(QLatin1Char('g')))
        {
            w.growl = true;
            rest.chop(1);
        }
        if (const qsizetype a = rest.indexOf(QLatin1Char('a')); a >= 0)
        {
            bool velocityLevelOk = false;
            w.velocityLevel = rest.mid(a + 1).toInt(&velocityLevelOk);
            if (!velocityLevelOk || *w.velocityLevel > 0) return false;
            rest = rest.left(a);
        }
        w.height = rest.toInt(&pitchOk);
        if (!msOk || !pitchOk) return false;
        contour.push_back(w);
    }
    return !contour.empty();
}
/// `:b0-0,90-8` — per point ms and quarters.
bool parseBend(QStringView text, std::vector<ToneBend>& bend)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype tick = part.indexOf(QLatin1Char('-'));
        if (tick <= 0) return false;
        bool msOk = false;
        bool quarterOk = false;
        const int ms = part.left(tick).toInt(&msOk);
        const int quarter = part.mid(tick + 1).toInt(&quarterOk);
        if (!msOk || !quarterOk || ms < 0 || quarter < 0) return false;
        bend.push_back(ToneBend{ms, quarter});
    }
    return !bend.empty();
}
/// `:q0=0,500=-150` — per point ms and cents (stage 28c-1b; the value may be negative);
/// `:x0=1000,500=250` — per point ms and thousandths (stage 28c-2b; 0 … 1000).
template <class Point>
bool parsePoints(QStringView text, std::vector<Point>& points)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype same = part.indexOf(QLatin1Char('='));
        if (same <= 0) return false;
        bool msOk = false;
        bool valueOk = false;
        const int ms = part.left(same).toInt(&msOk);
        const int value = part.mid(same + 1).toInt(&valueOk);
        if (!msOk || !valueOk || ms < 0) return false;
        if constexpr (std::is_same_v<Point, LevelPoint>)
            if (value < 0 || value > 1000) return false;
        points.push_back(Point{ms, value});
    }
    return !points.empty();
}

/// `:zmute@0=2/wah@0=1,120=1,120=0` — per switch lane the name, `@`, the points ms=value (stage 34m-8, BW5 a).
bool parseSwitchContour(QStringView text, std::vector<SwitchContour>& contour)
{
    for (const QStringView lane : text.split(QLatin1Char('/')))
    {
        const qsizetype at = lane.indexOf(QLatin1Char('@'));
        if (at <= 0) return false;
        SwitchContour v{lane.left(at).toString(), {}};
        for (const QStringView part : lane.mid(at + 1).split(QLatin1Char(',')))
        {
            const qsizetype same = part.indexOf(QLatin1Char('='));
            if (same <= 0) return false;
            bool msOk = false, valueOk = false;
            const int ms = part.left(same).toInt(&msOk);
            const double value = part.mid(same + 1).toDouble(&valueOk);
            if (!msOk || !valueOk || ms < 0) return false;
            v.points.push_back({ms, value});
        }
        contour.push_back(std::move(v));
    }
    return !contour.empty();
}

/// `:kroll=1,stroke=4` — per value the name (letters) and the number (stage 34h-5).
bool parseCoreLanes(QStringView text, std::vector<CoreLaneValue>& values)
{
    for (const QStringView part : text.split(QLatin1Char(',')))
    {
        const qsizetype same = part.indexOf(QLatin1Char('='));
        if (same <= 0) return false;
        bool ok = false;
        const double value = part.mid(same + 1).toDouble(&ok);
        if (!ok) return false;
        values.push_back(CoreLaneValue{part.left(same).toString(), value});
    }
    return !values.empty();
}

/// Split the name of a tone (without the prefix). From the back: the extras
/// `:e<ms>`, `:s<n>` (since stage 23b), `:h<n>`, `:u`, `:m`, `:t` (since stage
/// 24b), `:v…`, `:b…` (since stage 25b), `:q…`, `:w…` (since stage 28c-1b), `:x…`, `:y…` (since stage 28c-2b),
/// `:p1`, `:p2` (since stage 25c), `:a<velocityLevel>` (since stage 31a), then duration and pitch as pure numbers —
/// before them the instrument, which as a path may itself contain a colon (C:/…).
bool parseToneRemainder(QString rest, ToneSpec& tone)
{
    ToneSpec extra;
    for (int round = 0; round < 24; ++round)
    {
        const qsizetype before = rest.lastIndexOf(QLatin1Char(':'));
        if (before < 0 || before + 2 > rest.size()) break;
        const QStringView piece = QStringView(rest).mid(before + 1);
        if (piece == QLatin1String("u"))
            extra.direction = Direction::Up;
        else if (piece == QLatin1String("p1"))
            extra.part = TonePart::Following;
        else if (piece == QLatin1String("p2"))
            extra.part = TonePart::Own;
        else if (piece == QLatin1String("m"))
            extra.articulations |= kPalmMute;
        else if (piece == QLatin1String("t"))
            extra.articulations |= kTapping;
        else if (piece == QLatin1String("f"))
            extra.articulations |= kFall;
        else if (piece == QLatin1String("d"))
            extra.articulations |= kDoit;
        else if (piece == QLatin1String("g"))
            extra.articulations |= kGrowl;
        else if (piece == QLatin1String("o"))
            extra.articulations |= kUpperManual;
        else if (piece.front() == QLatin1Char('n') && piece.size() == 2 && piece[1] >= QLatin1Char('1') && piece[1] <= QLatin1Char('4'))
            extra.articulations |= kSpiccato << (piece[1].digitValue() - 1);
        else if (piece.front() == QLatin1Char('c') && piece.size() > 1)
        {
            // since 37-8e: tongue and sound; only these letters in their order, otherwise it belongs to the instrument
            int bits = 0;
            QString again;
            for (const auto& [letter, bit] : kReedLetters)
                if (piece.mid(1).contains(QLatin1Char(letter))) bits |= bit, again += QLatin1Char(letter);
            if (piece.mid(1) != again) break;
            extra.articulations |= bits;
        }
        else if (piece.front() == QLatin1Char('j') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parseTrill(piece.mid(1), extra.trill)) return false;
        }
        else if (piece.front() == QLatin1Char('i') && piece.size() > 1 && piece[1].isDigit())
        {
            bool ok = false;
            extra.startMs = piece.mid(1).toInt(&ok);
            if (!ok) return false;
        }
        else if (piece.front() == QLatin1Char('v') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parseContour(piece.mid(1), extra.contour)) return false;
        }
        else if (piece.front() == QLatin1Char('b') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parseBend(piece.mid(1), extra.bend)) return false;
        }
        else if (piece.front() == QLatin1Char('q') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.pitch)) return false;
        }
        else if (piece.front() == QLatin1Char('w') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.vibrato)) return false;
        }
        else if (piece.front() == QLatin1Char('x') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.patternExpression)) return false;
        }
        else if (piece.front() == QLatin1Char('y') && piece.size() > 1 && piece[1].isDigit())
        {
            if (!parsePoints(piece.mid(1), extra.clipExpression)) return false;
        }
        else if (piece.front() == QLatin1Char('k') && piece.size() > 1 && piece[1].isLetter())
        {
            // since stage 34h-5 (TM2 a): fixed values of the core's tracks
            if (!parseCoreLanes(piece.mid(1), extra.coreTracks)) return false;
            extra.coreTracks = sanitizeCoreLanes(std::move(extra.coreTracks));
        }
        else if (piece.front() == QLatin1Char('z') && piece.size() > 1 && piece[1].isLetter())
        {
            // since stage 34m-8 (BW5 a): switch lanes over time
            if (!parseSwitchContour(piece.mid(1), extra.switchContour)) return false;
        }
        else if (piece.front() == QLatin1Char('r') && piece.size() > 1 && piece[1].isDigit())
        {
            // since stage 34m-10d-1 (SA1 a): the seed of a core with randomness, never 0
            bool ok = false;
            const qulonglong seed = piece.mid(1).toULongLong(&ok);
            if (!ok || seed == 0 || seed > 0xFFFFFFFFull) return false;
            extra.seed = static_cast<std::uint32_t>(seed);
        }
        else if (piece.front() == QLatin1Char('a') && piece.size() > 2 && piece[1] == QLatin1Char('-'))
        {
            // since stage 31a (HK2 a): the velocity level, always below 0
            bool ok = false;
            const int velocityLevel = piece.mid(1).toInt(&ok);
            if (!ok || velocityLevel >= 0) return false;
            extra.velocityLevel = velocityLevel;
        }
        else
        {
            const QChar kind = piece.front();
            if (kind != QLatin1Char('s') && kind != QLatin1Char('e') && kind != QLatin1Char('h')) break;
            bool ok = false;
            const int value = piece.mid(1).toInt(&ok);
            if (!ok || value < 0) return false;
            (kind == QLatin1Char('s') ? extra.stringIndex : kind == QLatin1Char('e') ? extra.endMs : extra.partial) = value;
        }
        rest.truncate(before);
    }
    const qsizetype beforeDuration = rest.lastIndexOf(QLatin1Char(':'));
    const qsizetype beforePitch = beforeDuration > 0 ? rest.lastIndexOf(QLatin1Char(':'), beforeDuration - 1) : -1;
    if (beforePitch <= 0) return false;
    bool pitchOk = false;
    bool durationOk = false;
    const int h = rest.mid(beforePitch + 1, beforeDuration - beforePitch - 1).toInt(&pitchOk);
    const int ms = rest.mid(beforeDuration + 1).toInt(&durationOk);
    if (!pitchOk || !durationOk || ms <= 0) return false;
    extra.instrument = rest.left(beforePitch);
    extra.height = h;
    extra.durationMs = ms;
    tone = std::move(extra);
    return true;
}

}  // namespace

bool parseTone(const QString& sound, ToneSpec& tone)
{
    return isTone(sound) && parseToneRemainder(sound.mid(kTonePrefix.size()), tone);
}

bool parseTone(const QString& sound, QString& instrument, int& height, int& durationMs)
{
    ToneSpec tone;
    if (!parseTone(sound, tone)) return false;
    instrument = tone.instrument;
    height = tone.height;
    durationMs = tone.durationMs;
    return true;
}

const Pattern* Loop::findPattern(const QString& name) const
{
    const auto it = std::find_if(pattern.begin(), pattern.end(), [&name](const Pattern& m) { return m.name == name; });
    return it == pattern.end() ? nullptr : &*it;
}

double swingOf(const Loop& loop, const Pattern& pattern)
{
    // without an offset exactly the loop's swing — old loops compute bit for bit as up to version 14
    if (pattern.swingOffset == 0.0) return loop.swing;
    return std::clamp(loop.swing + pattern.swingOffset, 0.0, 1.0);
}

double Channel::gainFactor() const
{
    if (gainDb <= kChannelGainMinDb) return 0.0;  // at the lower limit: −∞
    return std::pow(10.0, std::min(gainDb, kChannelGainMaxDb) / 20.0);
}

int Loop::clipBars(const LoopClip& clip) const
{
    const Pattern* m = findPattern(clip.pattern);
    return m != nullptr ? std::max(1, clip.repeats) * m->bars : 0;
}

int Loop::passBars() const
{
    int end = 0;
    for (const Channel& channel : channels)
        for (const LoopClip& clip : channel.clips) end = std::max(end, clip.startBar + clipBars(clip));
    return std::max(1, end);
}

double Loop::passMs() const
{
    if (bpm <= 0.0 || stepsPerBeat <= 0) return 0.0;
    // SPT-3: without a tempo lane exactly `passSteps() * 60000.0 / bpm / stepsPerBeat`
    return timeline().durationMs(0.0, passSteps());
}

double Loop::barsForSeconds(int startBar, double seconds) const
{
    const double barSeconds = bpm > 0.0 ? beatsPerBar * 60.0 / bpm : 0.0;
    if (barSeconds <= 0.0 || stepsPerBeat <= 0) return 0.0;
    if (tempo.empty()) return seconds / barSeconds;
    const TempoMap axis = timeline();
    const double from = static_cast<double>(startBar) * stepsPerBar();
    return (axis.stepAtMs(axis.msAt(from) + seconds * 1000.0) - from) / stepsPerBar();
}

double Loop::secondsOfBars(int startBar, double bars) const
{
    const double barSeconds = bpm > 0.0 ? beatsPerBar * 60.0 / bpm : 0.0;
    if (barSeconds <= 0.0 || stepsPerBeat <= 0) return 0.0;
    if (tempo.empty()) return bars * barSeconds;
    const double from = static_cast<double>(startBar) * stepsPerBar();
    return timeline().durationMs(from, bars * stepsPerBar()) / 1000.0;
}

double Loop::stepsFromMs(double ms) const
{
    if (!tempo.empty() && bpm > 0.0 && stepsPerBeat > 0) return timeline().stepAtMs(ms);
    const double duration = passMs();
    return duration > 0.0 ? ms / duration * passSteps() : 0.0;
}

double Loop::positionInPattern(double step, const QString& name) const
{
    const std::vector<double> positions = positionsInPattern(step, name);
    return positions.empty() ? -1.0 : positions.front();
}

std::vector<double> Loop::positionsInPattern(double step, const QString& name) const
{
    const Pattern* m = findPattern(name);
    if (m == nullptr || step < 0.0) return {};
    const int perBar = stepsPerBar();
    const double patternSteps = static_cast<double>(m->bars) * perBar;
    if (patternSteps <= 0.0) return {};
    struct Match
    {
        int startBar;
        double position;
    };
    // switched-on channels first: what is heard takes precedence — a switched-off one only
    // if no other one is there
    for (const bool onlyOn : {true, false})
    {
        std::vector<Match> matches;
        for (const Channel& channel : channels)
        {
            if (onlyOn != channel.on) continue;
            for (const LoopClip& clip : channel.clips)
            {
                if (clip.pattern != name) continue;
                const double start = static_cast<double>(clip.startBar) * perBar;
                const double end = start + static_cast<double>(clipBars(clip)) * perBar;
                if (step >= start && step < end)
                    matches.push_back({clip.startBar, std::fmod(step - start, patternSteps)});
            }
        }
        if (matches.empty()) continue;
        if (!onlyOn) return {matches.front().position};
        // W8-2 a: the one that started last first — with the same start the upper channel stays in front
        std::stable_sort(matches.begin(), matches.end(),
                         [](const Match& a, const Match& b) { return a.startBar > b.startBar; });
        std::vector<double> positions;
        positions.reserve(matches.size());
        for (const Match& t : matches) positions.push_back(t.position);
        return positions;
    }
    return {};
}

QString frozenSound(const QString& fingerprint)
{
    return kFrozenPrefix + fingerprint;
}

QString fingerprintOfSound(const QString& sound)
{
    return sound.startsWith(kFrozenPrefix) ? sound.mid(kFrozenPrefix.size()) : QString();
}

QStringList Loop::soundNames(const InstrumentLookup& strings, const Frozen& frozen) const
{
    QStringList names;
    QSet<QString> seen;
    const auto take = [&](const QString& sound) {
        if (sound.isEmpty() || seen.contains(sound)) return;
        seen.insert(sound);
        names << sound;
    };
    // frozen clips (stage 30f) play their waveform, not their tones
    const auto isFrozen = [&](std::size_t k, const LoopClip& clip) {
        return frozen.contains({static_cast<int>(k), clip.startBar});
    };
    // a pattern that is only in frozen clips needs no sounds — one without a
    // clip names them as before
    const auto used = [&](const Pattern& m) {
        if (frozen.empty()) return true;
        bool isPlaced = false;
        for (std::size_t k = 0; k < channels.size(); ++k)
            for (const LoopClip& clip : channels[k].clips)
            {
                if (clip.pattern != m.name) continue;
                if (!isFrozen(k, clip)) return true;
                isPlaced = true;
            }
        return !isPlaced;
    };
    // the tones of the string instruments per occurrence (stage 23b) — the same calculation as `plane`
    std::vector<std::vector<ClipTones>> perChannel;
    if (strings)
        for (std::size_t k = 0; k < channels.size(); ++k) perChannel.push_back(tonesInChannel(*this, k, strings));
    for (const Pattern& m : pattern)
    {
        if (!used(m)) continue;
        if (m.kind == PatternKind::Wave)
        {
            // Stage 15c (WV8 a): per wave pattern one sound computed ahead; none without a file
            if (m.wave.file.isEmpty()) continue;
            if (tempo.empty())
            {
                take(waveSoundName(waveSoundOf(*this, m)));
                continue;
            }
            // SPT-3 (SPT3-1 a): with a tempo lane one per repeat of a clip — the same calculation as `plane`
            for (std::size_t k = 0; k < channels.size(); ++k)
                for (const LoopClip& clip : channels[k].clips)
                {
                    if (clip.pattern != m.name || isFrozen(k, clip)) continue;
                    for (int r = 0; r < clip.repeats; ++r) take(waveSoundName(waveSoundOf(*this, m, clip.startBar, r)));
                }
            continue;
        }
        if (m.kind != PatternKind::Instrument)
        {
            for (const Track& lane : m.lanes) take(lane.isPlaying());
            continue;
        }
        const InstrumentInfo info = strings ? strings(m.instrument) : InstrumentInfo{};
        if (!info.strings.isStringInstrument())
        {
            // GS-5-5: for the harp also with *Let ring*; SPT-3: with a tempo lane every duration depends on its position
            // XB1 a (S296): with expression in the tone likewise
            if (!playsPerOccurrence(m, info) && tempo.empty() && !playsExpressionInTone(*this, m, info))
            {
                for (const Note& note : m.notes)
                {
                    // Stage 31b (HK2 a): on a hammered string with the velocity level — as in `plane`
                    ToneSpec tone;
                    tone.instrument = m.instrument;
                    tone.height = note.height;
                    tone.durationMs = noteMs(note);
                    tone.velocityLevel = velocityLevelOfNote(note, info.velocityLevelInName);
                    tone.partial = partialOfNote(note, info);  // GS-5-4 (GS13 a), like `toneInClip`
                    take(toneSound(tone));
                }
                continue;
            }
            // with pedal (stage 28b), pitch or vibrato (28c-1b): per occurrence — the same calculation as `plane`
            for (std::size_t k = 0; k < channels.size(); ++k)
                for (const LoopClip& clip : channels[k].clips)
                {
                    if (clip.pattern != m.name || isFrozen(k, clip)) continue;
                    // S259: the ends of *Let ring* for the harp once per clip (otherwise quadratic in the notes)
                    const std::vector<double> harpEnds = harpEndsInClip(*this, m, clip.repeats, info);
                    const std::uint32_t reason = seedBaseOf(channels[k], clip);  // 34m-10d-1 (SA1 a)
                    const std::vector<int> lungs = lungsInClip(*this, m, clip, info);  // 34m-10f-3 (LV1 a)
                    const std::vector<int> slurs = slursInPattern(*this, m, info);  // 34m-10h-3
                    const BowedClip bowed = bowedClip(*this, m, clip.repeats, clip.startBar, info, &clip);  // 36-8e
                    for (int r = 0; r < clip.repeats; ++r)
                        for (std::size_t i = 0; i < m.notes.size(); ++i)
                            for (const ToneSpec& tone : tonesInClip(*this, bowed.at(m, r), clip.repeats, r, i, info, harpEnds, clip.startBar,
                                                                    reason, lungs, slurs, &clip, bowed.planned()))
                                take(toneSound(tone));  // without a supply none, in a chain that of the head
                }
            continue;
        }
        for (std::size_t k = 0; k < channels.size(); ++k)
            for (std::size_t c = 0; c < channels[k].clips.size(); ++c)
            {
                if (channels[k].clips[c].pattern != m.name || isFrozen(k, channels[k].clips[c])) continue;
                for (const std::vector<PlannedTone>& round : perChannel[k][c])
                    for (const PlannedTone& tone : round)
                    {
                        take(toneSound(tone));
                        for (const ToneSpec& extra : tone.extra) take(toneSound(extra));  // Stage 25c
                    }
            }
    }
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const LoopClip& clip : channels[k].clips)
            if (const auto place = frozen.find({static_cast<int>(k), clip.startBar}); place != frozen.end())
                take(frozenSound(place->second));
    // S303 (GR2 a): per channel the noises of the mechanics — the same calculation as `plane`
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const PlannedNoise& g : noisesInChannel(*this, k, strings, frozen)) take(g.name);
    // 31e-2 (MS1 a): per channel the windows of the sympathetic resonance — the same calculation as `plane`
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const PlannedSympatheticResonance& window : sympatheticResonanceInChannel(*this, k, strings, frozen)) take(window.name);
    return names;
}

int Loop::noteMs(const Note& note) const
{
    if (bpm <= 0.0 || stepsPerBeat <= 0) return 1;
    // with the offset of the end (31d-9, N1 a); without it as up to version 13
    return std::max(1, static_cast<int>(std::lround(noteDuration(note) * 60000.0 / bpm / stepsPerBeat)));
}

const Stroke* strokeAt(const Pattern& pattern, int step)
{
    for (const Stroke& stroke : pattern.strokes)
        if (stroke.step == step) return &stroke;
    return nullptr;
}

void setStroke(Pattern& pattern, const Stroke& stroke)
{
    std::vector<Stroke>& list = pattern.strokes;
    list.erase(std::remove_if(list.begin(), list.end(),
                               [&stroke](const Stroke& a) { return a.step == stroke.step; }),
                list.end());
    if (stroke.deviates()) list.push_back(stroke);
    sanitizeStrokes(pattern);
}

void sanitizeStrokes(Pattern& pattern)
{
    std::vector<Stroke>& list = pattern.strokes;
    for (Stroke& stroke : list)
    {
        // −1 means "like the pattern"; so does anything that is not a number or is negative
        stroke.spreadMs = std::isfinite(stroke.spreadMs) && stroke.spreadMs >= 0.0
                                ? std::min(stroke.spreadMs, kSpreadMaxMs)
                                : -1.0;
        const int kind = static_cast<int>(stroke.kind);
        if (kind < static_cast<int>(StrokeKind::Hand) || kind > static_cast<int>(StrokeKind::Together))
            stroke.kind = StrokeKind::Hand;
    }
    const auto withoutNote = [&pattern](const Stroke& stroke) {
        return std::none_of(pattern.notes.begin(), pattern.notes.end(),
                            [&stroke](const Note& note) { return note.step == stroke.step; });
    };
    list.erase(std::remove_if(list.begin(), list.end(),
                               [&withoutNote](const Stroke& a) { return !a.deviates() || withoutNote(a); }),
                list.end());
    std::stable_sort(list.begin(), list.end(),
                     [](const Stroke& a, const Stroke& b) { return a.step < b.step; });
    list.erase(std::unique(list.begin(), list.end(),
                            [](const Stroke& a, const Stroke& b) { return a.step == b.step; }),
                list.end());
}

void applyDefaults(Pattern& pattern, const StringSet& strings)
{
    pattern.stringChoice = strings.choice;
    pattern.strum = strings.strum;
}

void switchDefaults(Pattern& pattern, const StringSet& old, const StringSet& fresh)
{
    // without strings the empty defaults apply — that way a new base with the
    // first guitar becomes a guitar with that guitar's defaults
    const StringSet without;
    const StringSet& previous = old.isStringInstrument() ? old : without;
    const StringSet& after = fresh.isStringInstrument() ? fresh : without;
    if (pattern.stringChoice == previous.choice) pattern.stringChoice = after.choice;
    if (pattern.strum == previous.strum) pattern.strum = after.strum;
}

void Loop::sanitize(QStringList* report)
{
    bpm = inLimits(bpm, kBpmMin, kBpmMax, 120.0);
    beatsPerBar = std::clamp(beatsPerBar, 1, kGridMax);
    stepsPerBeat = std::clamp(stepsPerBeat, 1, kGridMax);
    swing = inLimits(swing, 0.0, 1.0, 0.0);
    loudness = inLimits(loudness, 0.0, 1.0, 0.5);
    sanitizeTempo(tempo, kBpmMin, kBpmMax);

    QStringList names;
    for (std::size_t i = 0; i < pattern.size(); ++i)
    {
        Pattern& m = pattern[i];
        if (m.name.isEmpty()) m.name = QStringLiteral("Pattern %1").arg(i + 1);
        if (names.contains(m.name))
        {
            if (report != nullptr) report->append(QCoreApplication::translate("lumi::loop", "Pattern name used twice: %1").arg(m.name));
        }
        else
            names.append(m.name);
        m.bars = std::clamp(m.bars, kBarsMin, maxBars(m.kind));
        m.swingOffset = inLimits(m.swingOffset, -kSwingOffsetMax, kSwingOffsetMax, 0.0);
        if (m.kind == PatternKind::Wave)
        {
            // an audio file has neither tracks nor notes, no swing offset (RS1-1 a) and of
            // the lanes over time only Expression and Pitch (stage 15b)
            m.lanes.clear();
            m.rows.clear();
            m.kit.clear();
            m.instrument.clear();
            m.notes.clear();
            m.voices.clear();
            m.stringChoice = StringChoice::PerSound;
            m.strum = Strum{};
            m.strokes.clear();
            m.loudness = 1.0;
            m.pan = 0.0;
            m.muted = false;
            m.swingOffset = 0.0;
            for (const ControlLane lane : kAllControlLanes)
                if (lane != ControlLane::Expression && lane != ControlLane::Pitch) m.timeLanes.from(lane).clear();
            m.timeLanes.switchControl.clear();
            m.timeLanes.lines.clear();  // 34m-10e: a wave pattern has no core
            m.timeLanes.breath.clear();    // 34m-10f-2: nor any notes a breath would shorten
            m.lungs = Lungs{};            // 34m-10f-3
            m.spread = false;           // 34m-10f-5
            const double steps = static_cast<double>(m.bars) * stepsPerBar();
            sanitizeTimeLanes(m.timeLanes, steps);
            sanitizeWave(m.wave, steps);
            continue;
        }
        m.wave = WaveSpec{};  // only a wave pattern carries them
        if (m.kind == PatternKind::Instrument)
        {
            // an instrument has no tracks; its notes stay in the pattern
            m.lanes.clear();
            m.rows.clear();
            if (m.instrument.isEmpty()) m.instrument = kInstrumentDefault;
            m.loudness = inLimits(m.loudness, 0.0, 1.0, 1.0);
            m.pan = inLimits(m.pan, -1.0, 1.0, 0.0);
            const int steps = m.bars * stepsPerBar();
            for (Note& note : m.notes)
            {
                note.height = std::clamp(note.height, kPitchMin, kPitchMax);
                note.length = std::clamp(note.length, 1, std::max(1, steps - note.step));
                note.loudness = inLimits(note.loudness, 0.0, 1.0, 1.0);
                if (note.stringIndex < -1 || note.stringIndex >= kStringsMax) note.stringIndex = -1;
                note.articulations &= kAllArticulations;
                // 36-8e: one way of bowing and one stroke; of several the first bit applies
                for (const int group : {kBowStyles, kBowDirections})
                    if (const int bits = note.articulations & group; bits != 0)
                        note.articulations = (note.articulations & ~group) | (bits & -bits);
                sanitizeBend(note.bend);
                sanitizeTrill(note.trill);  // 37-8e
                // 31d-9: voice 0 … 16 (HD2-1 a), offset of the start 0 … < 1, of the end > −1 … 0 (N1 a);
                // the note does not end behind the pattern
                note.voice = std::clamp(note.voice, 0, kVoicesMax);
                note.startOffset = inLimits(note.startOffset, 0.0, kOffsetMax, 0.0);
                note.endOffset = inLimits(note.endOffset, -kOffsetMax, 0.0, 0.0);
                if (const double excess = noteStart(note) + noteDuration(note) - steps; excess > 0.0)
                    note.endOffset = std::max(-kOffsetMax, note.endOffset - excess);
            }
            while (m.voices.size() > kVoicesMax) m.voices.removeLast();
            if (m.stringChoice != StringChoice::Hand) m.stringChoice = StringChoice::PerSound;
            sanitizeStrum(m.strum, handPositions(m.strum.grid, beatsPerBar, stepsPerBeat));
            m.notes.erase(std::remove_if(m.notes.begin(), m.notes.end(),
                                         [steps](const Note& n) {
                                             return n.step < 0 || n.step >= steps || n.loudness <= 0.0;
                                         }),
                          m.notes.end());
            // by start (step, then offset), then pitch; one per start and pitch (31d-9:
            // two equal tones in the same step with different offsets both stay)
            std::stable_sort(m.notes.begin(), m.notes.end(), [](const Note& a, const Note& b) {
                if (a.step != b.step) return a.step < b.step;
                if (a.startOffset != b.startOffset) return a.startOffset < b.startOffset;
                return a.height < b.height;
            });
            m.notes.erase(std::unique(m.notes.begin(), m.notes.end(),
                                      [](const Note& a, const Note& b) {
                                          return a.step == b.step && a.startOffset == b.startOffset &&
                                                 a.height == b.height;
                                      }),
                          m.notes.end());
            sanitizeStrokes(m);
            sanitizeTimeLanes(m.timeLanes, steps);
            // 34m-10f-3 (LV1 a): the supply within its limits
            m.lungs.airSupplyL = std::isfinite(m.lungs.airSupplyL) ? std::clamp(m.lungs.airSupplyL, kLungsMinL, kLungsMaxL) : kLungsDefaultL;
            m.lungs.scaleFactor = std::isfinite(m.lungs.scaleFactor) ? std::clamp(m.lungs.scaleFactor, kDynamicsScaleMin, kDynamicsScaleMax) : 1.0;
            continue;
        }
        m.instrument.clear();
        m.notes.clear();
        m.stringChoice = StringChoice::PerSound;
        m.strum = Strum{};
        m.strokes.clear();
        m.timeLanes = TimeLanes{};  // a drum kit carries no lanes over time
        m.lungs = Lungs{};            // 34m-10f-3: nor does it breathe
        m.spread = false;           // 34m-10f-5: nor does it have a spread
        m.loudness = 1.0;
        m.pan = 0.0;
        m.muted = false;
        for (Track& lane : m.lanes)
        {
            lane.loudness = inLimits(lane.loudness, 0.0, 1.0, 1.0);
            lane.pan = inLimits(lane.pan, -1.0, 1.0, 0.0);
        }
        m.rows.resize(m.lanes.size());
        const auto steps = static_cast<std::size_t>(m.bars * stepsPerBar());
        for (std::vector<double>& row : m.rows)
        {
            row.resize(steps, 0.0);
            for (double& value : row) value = inLimits(value, 0.0, 1.0, 0.0);
        }
    }

    for (Channel& channel : channels)
    {
        // Clips without a pattern go: they would have no length
        const auto missing = [&](const LoopClip& clip) {
            if (names.contains(clip.pattern)) return false;
            if (report != nullptr) report->append(QCoreApplication::translate("lumi::loop", "Pattern not found: %1").arg(clip.pattern));
            return true;
        };
        channel.clips.erase(std::remove_if(channel.clips.begin(), channel.clips.end(), missing), channel.clips.end());
        for (LoopClip& clip : channel.clips)
        {
            clip.startBar = std::max(0, clip.startBar);
            clip.repeats = std::max(1, clip.repeats);
            sanitizeEffects(clip.effects);
            sanitizePoints(clip.expression, 0.0, 1.0);  // Points behind the end stay (SK8 a)
            // Freeze (30f): only a fingerprint counts, otherwise not frozen
            if (!clip.frozen.isEmpty() && !isFingerprint(clip.frozen))
            {
                if (report != nullptr) report->append(QCoreApplication::translate("lumi::loop", "Frozen mark not valid: %1").arg(clip.frozen));
                clip.frozen.clear();
            }
        }
        std::stable_sort(channel.clips.begin(), channel.clips.end(),
                         [](const LoopClip& a, const LoopClip& b) { return a.startBar < b.startBar; });
        // Overlap: the later clip starts where the earlier one ends
        int free = 0;
        for (LoopClip& clip : channel.clips)
        {
            clip.startBar = std::max(clip.startBar, free);
            free = clip.startBar + clipBars(clip);
        }
    }

    // Stage 15l (ST2 a): a missing or duplicate id gets the next free one
    // (`freeId`); the first of two equal ones stays
    int next = freeId(*this);
    QSet<int> taken;
    for (Channel& channel : channels)
    {
        if (channel.id <= 0 || taken.contains(channel.id)) channel.id = next++;
        taken.insert(channel.id);
    }
    // a link into nowhere or in a circle stays and sounds without a control signal (WV5 a)
    if (report == nullptr) return;
    for (std::size_t k = 0; k < channels.size(); ++k)
        for (const LoopClip& clip : channels[k].clips)
            for (const ClipEffectBlock& effectBlock : clip.effects.series)
            {
                const int id = controlId(effectBlock);
                if (id <= 0) continue;
                const int target = channelWithId(*this, id);
                QString row;
                if (target < 0)
                    row = QCoreApplication::translate("lumi::loop", "Sidechain channel not found: %1 (channel %2)").arg(id).arg(channels[k].name);
                else if (controlChannel(*this, static_cast<int>(k), effectBlock) < 0)
                    row = QCoreApplication::translate("lumi::loop", "Sidechain in a loop: %1 from %2")
                                .arg(channels[k].name, channels[static_cast<std::size_t>(target)].name);
                if (!row.isEmpty() && !report->contains(row)) report->append(row);
            }
}

int controlId(const ClipEffectBlock& effectBlock)
{
    const auto* sidechain = std::get_if<ClipSidechain>(&effectBlock);
    return sidechain != nullptr ? sidechain->channel : 0;
}

int freeId(const Loop& loop)
{
    int highest = 0;
    for (const Channel& channel : loop.channels)
    {
        highest = std::max(highest, channel.id);
        for (const LoopClip& clip : channel.clips)
            for (const ClipEffectBlock& effectBlock : clip.effects.series) highest = std::max(highest, controlId(effectBlock));
    }
    return highest + 1;
}

bool effectBlockOn(const ClipEffectBlock& effectBlock)
{
    return std::visit([](const auto& values) { return values.on; }, effectBlock);
}

std::vector<int> controlSources(const Loop& loop, int channel, const LoopClip& clip)
{
    std::vector<bool> inside(loop.channels.size(), false);
    const auto take = [&](const auto& self, int k, const LoopClip& c) -> void {
        if (!c.effectsActive()) return;
        for (const ClipEffectBlock& effectBlock : c.effects.series)
        {
            if (!effectBlockOn(effectBlock)) continue;
            const int target = controlChannel(loop, k, effectBlock);
            if (target < 0 || inside[static_cast<std::size_t>(target)]) continue;
            inside[static_cast<std::size_t>(target)] = true;
            for (const LoopClip& advance : loop.channels[static_cast<std::size_t>(target)].clips) self(self, target, advance);
        }
    };
    take(take, channel, clip);
    std::vector<int> sources;
    for (std::size_t k = 0; k < inside.size(); ++k)
        if (inside[k]) sources.push_back(static_cast<int>(k));
    return sources;
}

int channelWithId(const Loop& loop, int id)
{
    if (id <= 0) return -1;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        if (loop.channels[k].id == id) return static_cast<int>(k);
    return -1;
}

int controlChannel(const Loop& loop, int channel, const ClipEffectBlock& effectBlock)
{
    const int target = channelWithId(loop, controlId(effectBlock));
    if (target < 0) return -1;
    // a circle: from the named channel, control signals (every effect block, on or off) lead back to `channel`
    std::vector<bool> seen(loop.channels.size(), false);
    std::vector<int> open{target};
    while (!open.empty())
    {
        const int k = open.back();
        open.pop_back();
        if (k == channel) return -1;
        if (seen[static_cast<std::size_t>(k)]) continue;
        seen[static_cast<std::size_t>(k)] = true;
        for (const LoopClip& clip : loop.channels[static_cast<std::size_t>(k)].clips)
            for (const ClipEffectBlock& b : clip.effects.series)
                if (const int advance = channelWithId(loop, controlId(b)); advance >= 0) open.push_back(advance);
    }
    return target;
}

QJsonObject asJson(const Loop& loop, const QString& baseFolder)
{
    QJsonObject root;
    root[QStringLiteral("format")] = kFormat;
    root[QStringLiteral("version")] = kVersion;
    root[QStringLiteral("bpm")] = loop.bpm;
    root[QStringLiteral("beatsPerBar")] = loop.beatsPerBar;
    root[QStringLiteral("stepsPerBeat")] = loop.stepsPerBeat;
    root[QStringLiteral("swing")] = loop.swing;
    root[QStringLiteral("volume")] = loop.loudness;
    root[QStringLiteral("limiter")] = loop.limiter;  // since version 11, always written
    root[QStringLiteral("tempo")] = tempoAsJson(loop.tempo);  // since version 20, always written
    // the tags: only what is set — a loop without tags does not carry the block
    QJsonObject tags;
    const auto tag = [&tags](const char* name, const QString& value) {
        if (!value.isEmpty()) tags[QLatin1String(name)] = value;
    };
    tag("title", loop.tags.title);
    tag("artist", loop.tags.artist);
    tag("album", loop.tags.album);
    tag("year", loop.tags.year);
    tag("genre", loop.tags.genre);
    tag("track", loop.tags.trackNumber);
    tag("lyrics", loop.tags.text);
    if (!tags.isEmpty()) root[QStringLiteral("tags")] = tags;

    QJsonArray pattern;
    for (const Pattern& m : loop.pattern)
    {
        QJsonObject o;
        o[QStringLiteral("name")] = m.name;
        o[QStringLiteral("bars")] = m.bars;
        if (m.kind == PatternKind::Wave)
        {
            // since version 16, all fields always — without a swing offset (RS1-1 a)
            o[QStringLiteral("kind")] = kKindWave;
            pattern.append(waveAsJson(m, baseFolder, o));
            continue;
        }
        o[QStringLiteral("swingOffset")] = m.swingOffset;  // since version 15, always
        if (m.kind == PatternKind::Instrument)
        {
            o[QStringLiteral("kind")] = kKindInstrument;
            // a bundled one by name, an own file by path — like a sample
            o[QStringLiteral("instrument")] =
                isInstrumentFile(m.instrument) ? forFile(m.instrument, baseFolder) : m.instrument;
            o[QStringLiteral("volume")] = m.loudness;
            o[QStringLiteral("pan")] = m.pan;
            o[QStringLiteral("mute")] = m.muted;
            // one line per note: step, length, pitch, volume — since
            // version 8 the string as the fifth value, only if the note carries one;
            // since version 9 the articulations as the sixth (the string then as −1),
            // since version 10 the bend as the seventh (string and articulations then before it);
            // since version 14 as the eighth to tenth voice, offset of the start, offset of the
            // end — only if one of them is set (everything before it then written out). The
            // line carries what the note needs; "no voice, on the grid" never changes
            QJsonArray notes;
            for (const Note& note : m.notes)
            {
                QJsonArray row{note.step, note.length, note.height, note.loudness};
                const bool withTrill = note.trill.semitones != 0;  // since version 28
                const bool withVoice = note.voice != 0 || note.startOffset != 0.0 || note.endOffset != 0.0 || withTrill;
                const bool withBend = !note.bend.empty() || withVoice;
                if (note.stringIndex >= 0 || note.articulations != 0 || withBend) row.append(note.stringIndex);
                if (note.articulations != 0 || withBend) row.append(note.articulations);
                if (withBend) row.append(bendAsJson(note.bend));
                if (withVoice)
                {
                    row.append(note.voice);
                    row.append(note.startOffset);
                    row.append(note.endOffset);
                }
                if (withTrill) row.append(QJsonArray{note.trill.semitones, note.trill.rate, note.trill.startS});
                notes.append(row);
            }
            o[QStringLiteral("notes")] = notes;
            o[QStringLiteral("voices")] = QJsonArray::fromStringList(m.voices);  // since version 14, always
            // since version 8; Per chord is the default and is not written
            if (m.stringChoice != StringChoice::PerSound)
                o[QStringLiteral("stringChoice")] = stringChoiceName(m.stringChoice);
            // since version 9, always (S-W11 a): the file sounds the same whatever the default will be later
            o[QStringLiteral("strum")] = strumAsJson(m.strum);
            if (!m.strokes.empty())
            {
                QJsonArray strokes;
                for (const Stroke& stroke : m.strokes)
                {
                    QJsonObject a{{QStringLiteral("step"), stroke.step},
                                  {QStringLiteral("stroke"), strokeKindName(stroke.kind)}};
                    if (stroke.spreadMs >= 0.0) a[QStringLiteral("spread")] = stroke.spreadMs;
                    strokes.append(a);
                }
                o[QStringLiteral("strokes")] = strokes;
            }
            o[QStringLiteral("lanes")] = timeLanesToJson(m.timeLanes);  // since version 12, always
            // 34m-10f-3 (LV1 a): the lungs, always since version 22
            o[QStringLiteral("lungs")] = QJsonObject{{QStringLiteral("on"), m.lungs.on},
                                                     {QStringLiteral("capacity"), m.lungs.airSupplyL},
                                                     {QStringLiteral("dynamicScale"), m.lungs.scaleFactor}};
            o[QStringLiteral("spread")] = m.spread;  // 34m-10f-5 (ST1 a): always since version 22
            pattern.append(o);
            continue;
        }
        o[QStringLiteral("kind")] = kKindDrumkit;
        QJsonArray lanes;
        for (const Track& lane : m.lanes)
        {
            QJsonObject s;
            s[QStringLiteral("name")] = lane.name;
            s[QStringLiteral("sound")] = isBundledSound(lane.sound) || isOwnSound(lane.sound)
                                             ? lane.sound
                                             : forFile(lane.sound, baseFolder);
            s[QStringLiteral("volume")] = lane.loudness;
            s[QStringLiteral("pan")] = lane.pan;
            s[QStringLiteral("mute")] = lane.muted;
            if (!lane.instrument.isEmpty())
            {
                // since version 4; `sound` stays next to it — an older program then plays that one
                s[QStringLiteral("instrument")] =
                    isInstrumentFile(lane.instrument) ? forFile(lane.instrument, baseFolder) : lane.instrument;
                s[QStringLiteral("note")] = lane.height;
                s[QStringLiteral("length")] = lane.durationMs;
                s[QStringLiteral("coreTracks")] = coreLanesToJson(lane.coreTracks);  // since version 18, always written
            }
            // since S123 (decision K1 a): optional, an older program does not read it
            if (!lane.role.isEmpty()) s[QStringLiteral("role")] = lane.role;
            lanes.append(s);
        }
        o[QStringLiteral("tracks")] = lanes;
        // since S123 (decision K4 a): the kit applied most recently, optional
        if (!m.kit.isEmpty())
            o[QStringLiteral("kit")] = m.kit.endsWith(kKitExtension, Qt::CaseInsensitive) ? forFile(m.kit, baseFolder) : m.kit;
        QJsonArray rows;
        for (const std::vector<double>& row : m.rows)
        {
            QJsonArray values;
            for (const double value : row) values.append(value);
            rows.append(values);
        }
        o[QStringLiteral("rows")] = rows;
        pattern.append(o);
    }
    root[QStringLiteral("patterns")] = pattern;

    QJsonArray channels;
    for (const Channel& channel : loop.channels)
    {
        QJsonObject k;
        k[QStringLiteral("name")] = channel.name;
        k[QStringLiteral("enabled")] = channel.on;
        k[QStringLiteral("gain")] = channel.gainDb;  // since version 11, always written
        k[QStringLiteral("id")] = channel.id;   // since version 17, always written
        QJsonArray clips;
        for (const LoopClip& clip : channel.clips)
        {
            QJsonObject c;
            c[QStringLiteral("pattern")] = clip.pattern;
            c[QStringLiteral("start")] = clip.startBar;
            c[QStringLiteral("repeat")] = clip.repeats;
            if (!clip.effects.series.empty()) c[QStringLiteral("path")] = chainToJson(clip.effects);
            if (!clip.effectsOn) c[QStringLiteral("fxOn")] = false;  // since version 7
            c[QStringLiteral("expression")] = pointsToJson(clip.expression);  // since version 12, always
            c[QStringLiteral("frozen")] = clip.frozen;                         // since version 13, always
            clips.append(c);
        }
        k[QStringLiteral("clips")] = clips;
        channels.append(k);
    }
    root[QStringLiteral("channels")] = channels;
    return root;
}

bool fromJson(const QJsonObject& root, Loop& loop, const QString& baseFolder, QStringList* report)
{
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    const int version = root.value(QStringLiteral("version")).toInt(kVersion);
    if (version < kVersionOldest) return false;
    if (report != nullptr && version > kVersion)
        report->append(QCoreApplication::translate("lumi::loop", "File was written by a newer version"));

    Loop fresh;
    fresh.bpm = root.value(QStringLiteral("bpm")).toDouble(fresh.bpm);
    fresh.beatsPerBar = root.value(QStringLiteral("beatsPerBar")).toInt(fresh.beatsPerBar);
    fresh.stepsPerBeat = root.value(QStringLiteral("stepsPerBeat")).toInt(fresh.stepsPerBeat);
    fresh.swing = root.value(QStringLiteral("swing")).toDouble(fresh.swing);
    fresh.loudness = root.value(QStringLiteral("volume")).toDouble(fresh.loudness);
    fresh.limiter = root.value(QStringLiteral("limiter")).toBool(true);  // since version 11; if it is missing: on
    fresh.tempo = tempoFromJson(root.value(QStringLiteral("tempo")).toArray());  // since version 20; if it is missing: fixed
    const QJsonObject tags = root.value(QStringLiteral("tags")).toObject();
    fresh.tags.title = tags.value(QStringLiteral("title")).toString();
    fresh.tags.artist = tags.value(QStringLiteral("artist")).toString();
    fresh.tags.album = tags.value(QStringLiteral("album")).toString();
    fresh.tags.year = tags.value(QStringLiteral("year")).toString();
    fresh.tags.genre = tags.value(QStringLiteral("genre")).toString();
    fresh.tags.trackNumber = tags.value(QStringLiteral("track")).toString();
    fresh.tags.text = tags.value(QStringLiteral("lyrics")).toString();

    for (const QJsonValue& mv : root.value(QStringLiteral("patterns")).toArray())
    {
        const QJsonObject o = mv.toObject();
        Pattern m;
        m.name = o.value(QStringLiteral("name")).toString();
        // a kind this version does not know: the pattern is left out,
        // its clips are reported by `sanitize`
        const QString kind = o.value(QStringLiteral("kind")).toString(kKindDrumkit);
        if (kind != kKindDrumkit && kind != kKindInstrument && kind != kKindWave)
        {
            if (report != nullptr)
                report->append(QCoreApplication::translate("lumi::loop", "Unknown pattern kind '%1': %2").arg(kind, m.name));
            continue;
        }
        m.bars = o.value(QStringLiteral("bars")).toInt(kBarsNew);
        if (kind == kKindWave)  // since version 16
        {
            m.kind = PatternKind::Wave;
            waveFromJson(o, m, baseFolder, report);
            fresh.pattern.push_back(std::move(m));
            continue;
        }
        m.swingOffset = o.value(QStringLiteral("swingOffset")).toDouble(0.0);  // since version 15; if it is missing: like
                                                                               // the loop
        if (kind == kKindInstrument)
        {
            m.kind = PatternKind::Instrument;
            m.instrument = o.value(QStringLiteral("instrument")).toString();
            if (isInstrumentFile(m.instrument))
            {
                m.instrument = fromFile(m.instrument, baseFolder);
                if (report != nullptr && !QFileInfo::exists(m.instrument))
                {
                    const QString row =
                        QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(m.instrument));
                    if (!report->contains(row)) report->append(row);
                }
            }
            m.loudness = o.value(QStringLiteral("volume")).toDouble(1.0);
            m.pan = o.value(QStringLiteral("pan")).toDouble(0.0);
            m.muted = o.value(QStringLiteral("mute")).toBool(false);
            for (const QJsonValue& nv : o.value(QStringLiteral("notes")).toArray())
            {
                const QJsonArray values = nv.toArray();
                if (values.size() < 3) continue;
                Note note;
                note.step = values[0].toInt();
                note.length = values[1].toInt(1);
                note.height = values[2].toInt(60);
                note.loudness = values.size() > 3 ? values[3].toDouble(1.0) : 1.0;
                note.stringIndex = values.size() > 4 ? values[4].toInt(-1) : -1;  // since version 8
                note.articulations = values.size() > 5 ? values[5].toInt(0) : 0;  // since version 9
                if (values.size() > 6) note.bend = bendFromJson(values[6].toArray());  // since version 10
                // since version 14; if they are missing: no voice, on the grid
                note.voice = values.size() > 7 ? values[7].toInt(0) : 0;
                note.startOffset = values.size() > 8 ? values[8].toDouble(0.0) : 0.0;
                note.endOffset = values.size() > 9 ? values[9].toDouble(0.0) : 0.0;
                if (values.size() > 10)  // since version 28
                {
                    const QJsonArray trill = values[10].toArray();
                    const core_models::Trill standard;
                    note.trill = {trill.at(0).toInt(0), trill.at(1).toDouble(standard.rate), trill.at(2).toDouble(standard.startS)};
                }
                m.notes.push_back(std::move(note));
            }
            for (const QJsonValue& name : o.value(QStringLiteral("voices")).toArray())  // since version 14
                m.voices.append(name.toString());
            m.stringChoice = stringChoiceFromName(o.value(QStringLiteral("stringChoice")).toString());
            // since version 9; if it is missing, the default applies
            m.strum = strumFromJson(o.value(QStringLiteral("strum")).toObject());
            for (const QJsonValue& av : o.value(QStringLiteral("strokes")).toArray())
            {
                const QJsonObject a = av.toObject();
                Stroke stroke;
                stroke.step = a.value(QStringLiteral("step")).toInt(-1);
                stroke.kind = strokeKindFromName(a.value(QStringLiteral("stroke")).toString());
                stroke.spreadMs = a.value(QStringLiteral("spread")).toDouble(-1.0);
                m.strokes.push_back(stroke);
            }
            // since version 12; if it is missing, the defaults of the instrument apply
            m.timeLanes = timeLanesFromJson(o.value(QStringLiteral("lanes")).toObject());
            // 34m-10f-3: since version 22; before that without lungs
            const QJsonObject lungs = o.value(QStringLiteral("lungs")).toObject();
            m.lungs.on = lungs.value(QStringLiteral("on")).toBool(false);
            m.lungs.airSupplyL = lungs.value(QStringLiteral("capacity")).toDouble(kLungsDefaultL);
            m.lungs.scaleFactor = lungs.value(QStringLiteral("dynamicScale")).toDouble(1.0);
            m.spread = o.value(QStringLiteral("spread")).toBool(false);  // 34m-10f-5: if it is missing, without spread
            fresh.pattern.push_back(std::move(m));
            continue;
        }
        for (const QJsonValue& sv : o.value(QStringLiteral("tracks")).toArray())
        {
            const QJsonObject s = sv.toObject();
            Track lane;
            lane.name = s.value(QStringLiteral("name")).toString();
            const QString sound = s.value(QStringLiteral("sound")).toString();
            lane.sound = isBundledSound(sound) || isOwnSound(sound) ? sound : fromFile(sound, baseFolder);
            lane.loudness = s.value(QStringLiteral("volume")).toDouble(1.0);
            lane.pan = s.value(QStringLiteral("pan")).toDouble(0.0);
            lane.muted = s.value(QStringLiteral("mute")).toBool(false);
            // since version 4: an instrument with note and length
            lane.instrument = s.value(QStringLiteral("instrument")).toString();
            if (isInstrumentFile(lane.instrument)) lane.instrument = fromFile(lane.instrument, baseFolder);
            lane.height = std::clamp(s.value(QStringLiteral("note")).toInt(lane.height), 0, 127);
            lane.durationMs = std::clamp(s.value(QStringLiteral("length")).toInt(lane.durationMs), kTrackDurationMinMs, kTrackDurationMaxMs);
            // since version 18 (stage 34h-5): the articulation of the instrument; before that there is none
            if (!lane.instrument.isEmpty()) lane.coreTracks = coreLanesFromJson(s.value(QStringLiteral("coreTracks")).toObject());
            // since S123: the role in the kit, as it is (it is checked when the kit is changed, DrumKit.hpp)
            lane.role = s.value(QStringLiteral("role")).toString().trimmed().toLower();
            if (report != nullptr)
            {
                // what is missing is in the report — for the sound only if the track actually plays it
                QString row;
                if (!lane.instrument.isEmpty())
                {
                    if (isInstrumentFile(lane.instrument) && !QFileInfo::exists(lane.instrument))
                        row = QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(lane.instrument));
                }
                else
                    row = missingSound(lane.sound);
                if (!row.isEmpty() && !report->contains(row)) report->append(row);
            }
            m.lanes.push_back(std::move(lane));
        }
        for (const QJsonValue& zv : o.value(QStringLiteral("rows")).toArray())
        {
            std::vector<double> row;
            for (const QJsonValue& value : zv.toArray()) row.push_back(value.toDouble());
            m.rows.push_back(std::move(row));
        }
        // since S123: the kit applied most recently
        m.kit = o.value(QStringLiteral("kit")).toString();
        if (m.kit.endsWith(kKitExtension, Qt::CaseInsensitive)) m.kit = fromFile(m.kit, baseFolder);
        fresh.pattern.push_back(std::move(m));
    }

    for (const QJsonValue& kv : root.value(QStringLiteral("channels")).toArray())
    {
        const QJsonObject k = kv.toObject();
        Channel channel;
        channel.name = k.value(QStringLiteral("name")).toString();
        channel.on = k.value(QStringLiteral("enabled")).toBool(true);
        // since version 11; if it is missing: 0 dB
        channel.gainDb = std::clamp(k.value(QStringLiteral("gain")).toDouble(0.0), kChannelGainMinDb, kChannelGainMaxDb);
        channel.id = k.value(QStringLiteral("id")).toInt(0);  // since version 17; if it is missing: `sanitize` assigns it
        for (const QJsonValue& cv : k.value(QStringLiteral("clips")).toArray())
        {
            const QJsonObject c = cv.toObject();
            LoopClip clip;
            clip.pattern = c.value(QStringLiteral("pattern")).toString();
            clip.startBar = c.value(QStringLiteral("start")).toInt(0);
            clip.repeats = c.value(QStringLiteral("repeat")).toInt(1);
            clip.effectsOn = c.value(QStringLiteral("fxOn")).toBool(true);
            clip.expression = pointsFromJson(c.value(QStringLiteral("expression")).toArray());  // since version 12
            clip.frozen = c.value(QStringLiteral("frozen")).toString();  // since version 13; if it is missing: not frozen
            // since version 5 the chain `path`; before that the three fixed `effects`
            if (const QJsonValue series = c.value(QStringLiteral("path")); series.isArray())
                clip.effects = chainFromJson(series.toArray(), report);
            else
                clip.effects = effectsFromJson(c.value(QStringLiteral("effects")).toObject(), report);
            channel.clips.push_back(std::move(clip));
        }
        fresh.channels.push_back(std::move(channel));
    }

    // up to version 18, before the first point of a curve its value applied, and a pedal as a step —
    // since 19 the default and a line (SV1 a, SV2 a, SPT-1): converted, so that the file sounds the same
    if (version < 19)
    {
        for (Pattern& m : fresh.pattern) timeLanesBeforeVersion19(m.timeLanes);
        for (Channel& channel : fresh.channels)
            for (LoopClip& clip : channel.clips) completeStart(clip.expression);
    }
    fresh.sanitize(report);
    loop = std::move(fresh);
    return true;
}

bool saveLoop(const Loop& loop, const QString& filePath)
{
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    return file.write(loopFileText(asJson(loop, QFileInfo(filePath).absolutePath()))) >= 0 && file.commit();
}

QByteArray loopFileText(const QJsonObject& root)
{
    return numberSeriesOnOneLine(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool loadLoop(const QString& filePath, Loop& loop, QStringList* report)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return fromJson(doc.object(), loop, QFileInfo(filePath).absolutePath(), report);
}

}  // namespace lumi::loop
