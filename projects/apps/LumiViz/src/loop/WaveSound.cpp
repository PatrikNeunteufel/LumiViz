/**
 * @file WaveKlang.cpp
 * @brief Loop: der Klang eines Wave-Musters (Stufe 15c, S169)
 */

#include "loop/WaveSound.hpp"

#include "loop/Autotune.hpp"
#include "loop/TimeStretcher.hpp"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>

namespace lumi::loop
{

namespace
{

const QString kWavePrefix = QStringLiteral("wave:");
constexpr int kValueCount = 7;
const QString kVoice = QStringLiteral("voice");

QString number(double value)
{
    return QString::number(value, 'g', 17);  // genau zurueckzulesen
}

}  // namespace

bool isWaveSound(const QString& name)
{
    return name.startsWith(kWavePrefix);
}

QString waveSoundName(const WaveSound& k)
{
    const QStringList values{number(k.startS),  number(k.endS),  number(k.offsetMs), number(k.lengthMs),
                            number(k.gainDb),  number(k.fadeInMs), number(k.fadeOutMs)};
    QString name = kWavePrefix + values.join(QLatin1Char(','));
    for (const LanePoint& p : k.pitch) name += QLatin1Char(';') + number(p.position) + QLatin1Char(':') + number(p.value);
    // Stufe 15i: je Abschnitt Autotune `;at:<anfang>:<ende>:<ton>:<cent>:<strength>:<speed>`
    for (const AutotuneSection& a : k.autotune)
        name += QStringLiteral(";at:") + QStringList{number(a.start), number(a.end), QString::number(a.targetPitch),
                                                     QString::number(a.targetCent), number(a.strength), number(a.speedMs)}
                                             .join(QLatin1Char(':'));
    if (k.laneBpm > 0.0)
    {
        // SPT3-1 a: die Spur der Wiederholung statt eines Faktors
        name += QStringLiteral(";spur:") + number(k.laneBpm) + QLatin1Char(':') + QString::number(k.laneGrid) +
                QLatin1Char(':') + number(k.referenceBpm);
        for (const TempoPoint& p : k.lane)
            name += QLatin1Char(':') + number(p.position) + QLatin1Char('/') + number(p.bpm) + QLatin1Char('/') + QString::number(p.q);
    }
    else if (k.tempo != 1.0)
        name += QStringLiteral(";tempo:") + number(k.tempo);  // Stufe 15j
    if (k.voice && (!k.pitch.empty() || !k.autotune.empty() || k.stretched())) name += QLatin1Char(';') + kVoice;
    return name + QLatin1Char('|') + k.file;
}

bool parseWaveSound(const QString& name, WaveSound& k)
{
    if (!isWaveSound(name)) return false;
    const QString rest = name.mid(kWavePrefix.size());
    const qsizetype separator = rest.indexOf(QLatin1Char('|'));  // ein Pfad traegt nie `|`
    if (separator < 0) return false;
    // Stufe 15f: hinter den Werten je Punkt der Spur Pitch `;<ms>:<halbtoene>`
    const QStringList parts = rest.left(separator).split(QLatin1Char(';'));
    std::vector<LanePoint> pitch;
    std::vector<AutotuneSection> autotune;
    double tempo = 1.0;
    bool voice = false;
    WaveSound withLane;  // SPT3-1 a: nur `spurBpm`, `spurRaster`, `bezugBpm`, `spur`
    for (qsizetype i = 1; i < parts.size(); ++i)
    {
        // Stufe 15h: `;voice` als letztes, nur mit Spur oder Follow tempo
        if (parts[i] == kVoice && i + 1 == parts.size() &&
            (!pitch.empty() || !autotune.empty() || tempo != 1.0 || withLane.laneBpm > 0.0))
        {
            voice = true;
            continue;
        }
        // SPT3-1 a: `;spur:<bpm>:<raster>:<bezug>:<stelle>/<bpm>/<q>…` an der Stelle des Tempos
        if (parts[i].startsWith(QLatin1String("spur:")))
        {
            if (tempo != 1.0 || withLane.laneBpm > 0.0) return false;
            const QStringList w = parts[i].mid(5).split(QLatin1Char(':'));
            if (w.size() < 3) return false;
            bool ok[3] = {};
            withLane.laneBpm = w[0].toDouble(&ok[0]);
            withLane.laneGrid = w[1].toInt(&ok[1]);
            withLane.referenceBpm = w[2].toDouble(&ok[2]);
            if (!ok[0] || !ok[1] || !ok[2] || !(withLane.laneBpm > 0.0) || withLane.laneGrid <= 0 || !(withLane.referenceBpm > 0.0))
                return false;
            for (qsizetype j = 3; j < w.size(); ++j)
            {
                const QStringList p = w[j].split(QLatin1Char('/'));
                if (p.size() != 3) return false;
                bool okP[3] = {};
                const TempoPoint point{p[0].toDouble(&okP[0]), p[1].toDouble(&okP[1]), p[2].toInt(&okP[2])};
                if (!okP[0] || !okP[1] || !okP[2] || !std::isfinite(point.position) || !(point.bpm > 0.0)) return false;
                withLane.lane.push_back(point);
            }
            continue;
        }
        if (withLane.laneBpm > 0.0) return false;  // nach der Spur kommt nur noch `voice`
        // Stufe 15j: `;tempo:<faktor>` nach den Abschnitten
        if (parts[i].startsWith(QLatin1String("tempo:")))
        {
            bool ok = false;
            tempo = parts[i].mid(6).toDouble(&ok);
            if (!ok || !std::isfinite(tempo) || tempo <= 0.0 || tempo == 1.0) return false;
            continue;
        }
        if (tempo != 1.0) return false;  // nach dem Tempo kommt nur noch `voice`
        // Stufe 15i: ein Abschnitt Autotune
        if (parts[i].startsWith(QLatin1String("at:")))
        {
            const QStringList w = parts[i].mid(3).split(QLatin1Char(':'));
            if (w.size() != 6) return false;
            bool ok[6] = {};
            const AutotuneSection a{w[0].toDouble(&ok[0]), w[1].toDouble(&ok[1]), w[2].toInt(&ok[2]),
                                      w[3].toInt(&ok[3]), w[4].toDouble(&ok[4]), w[5].toDouble(&ok[5])};
            if (!std::all_of(std::begin(ok), std::end(ok), [](bool b) { return b; })) return false;
            if (!std::isfinite(a.start) || !std::isfinite(a.end) || !std::isfinite(a.strength) || !std::isfinite(a.speedMs))
                return false;
            autotune.push_back(a);
            continue;
        }
        if (!autotune.empty()) return false;  // Punkte der Spur Pitch stehen vor den Abschnitten
        const QStringList pair = parts[i].split(QLatin1Char(':'));
        if (pair.size() != 2) return false;
        bool positionOk = false;
        bool valueOk = false;
        const LanePoint p{pair[0].toDouble(&positionOk), pair[1].toDouble(&valueOk)};
        if (!positionOk || !valueOk || !std::isfinite(p.position) || !std::isfinite(p.value)) return false;
        pitch.push_back(p);
    }
    const QStringList values = parts.front().split(QLatin1Char(','));
    if (values.size() != kValueCount) return false;
    double z[kValueCount] = {};
    for (int i = 0; i < kValueCount; ++i)
    {
        bool ok = false;
        z[i] = values[i].toDouble(&ok);
        if (!ok || !std::isfinite(z[i])) return false;
    }
    WaveSound fresh;
    fresh.file = rest.mid(separator + 1);
    fresh.startS = z[0];
    fresh.endS = z[1];
    fresh.offsetMs = z[2];
    fresh.lengthMs = z[3];
    fresh.gainDb = z[4];
    fresh.fadeInMs = z[5];
    fresh.fadeOutMs = z[6];
    fresh.pitch = std::move(pitch);
    fresh.autotune = std::move(autotune);
    fresh.tempo = tempo;
    fresh.laneBpm = withLane.laneBpm;
    fresh.laneGrid = withLane.laneGrid;
    fresh.referenceBpm = withLane.referenceBpm;
    fresh.lane = std::move(withLane.lane);
    fresh.voice = voice;
    k = std::move(fresh);
    return true;
}

WaveSound waveSoundOf(const Loop& loop, const Pattern& pattern, int startBar, int round)
{
    if (!loop.tempo.empty() && loop.bpm > 0.0 && loop.stepsPerBeat > 0)
    {
        // SPT-3: Lage, Laenge und Spur Pitch in den Millisekunden dieser Wiederholung
        const TempoMap axis = loop.timeline();
        const double perBar = loop.stepsPerBar();
        const double start = (static_cast<double>(startBar) + static_cast<double>(round) * pattern.bars) * perBar;
        const double length = static_cast<double>(pattern.bars) * perBar;
        const WaveSpec& w = pattern.wave;
        WaveSound k;
        k.file = w.file;
        k.startS = w.start;
        k.endS = w.end;
        k.offsetMs = axis.durationMs(start, w.offset);
        k.lengthMs = axis.durationMs(start, length);
        k.gainDb = w.gainDb;
        k.fadeInMs = w.fadeInMs;
        k.fadeOutMs = w.fadeOutMs;
        const std::vector<LanePoint>& pitch = pattern.timeLanes.from(ControlLane::Pitch);
        if (std::any_of(pitch.begin(), pitch.end(), [](const LanePoint& p) { return p.value != 0.0; }))
            for (const LanePoint& p : pitch) k.pitch.push_back({axis.durationMs(start, p.position), p.value});
        for (const AutotuneSection& a : w.autotune.sections)
            if (a.strength > 0.0) k.autotune.push_back(a);
        if (w.followsTempo && w.referenceBpm > 0.0)
        {
            // SPT3-1 a: die Datei folgt den Schritten — die Spur der Wiederholung ab ihrem Anfang
            const TempoExcerpt out = tempoExcerpt(loop.tempo, loop.bpm, loop.stepsPerBeat, start, start + length);
            k.laneBpm = out.bpm;
            k.laneGrid = loop.stepsPerBeat;
            k.referenceBpm = w.referenceBpm;
            k.lane = out.points;
        }
        k.voice = (!k.pitch.empty() || !k.autotune.empty() || k.stretched()) && w.pitchKind == PitchKind::Voice;
        return k;
    }
    const double stepMs =
        loop.bpm > 0.0 && loop.stepsPerBeat > 0 ? 60000.0 / loop.bpm / loop.stepsPerBeat : 0.0;
    const WaveSpec& w = pattern.wave;
    WaveSound k;
    k.file = w.file;
    k.startS = w.start;
    k.endS = w.end;
    k.offsetMs = w.offset * stepMs;
    k.lengthMs = static_cast<double>(pattern.bars) * loop.stepsPerBar() * stepMs;
    k.gainDb = w.gainDb;
    k.fadeInMs = w.fadeInMs;
    k.fadeOutMs = w.fadeOutMs;
    // Stufe 15f: die Spur Pitch in Millisekunden — nur, wenn ein Punkt die Tonhoehe aendert
    const std::vector<LanePoint>& pitch = pattern.timeLanes.from(ControlLane::Pitch);
    if (std::any_of(pitch.begin(), pitch.end(), [](const LanePoint& p) { return p.value != 0.0; }))
        for (const LanePoint& p : pitch) k.pitch.push_back({p.position * stepMs, p.value});
    // Stufe 15i: nur Abschnitte, die etwas tun (Strength ueber 0)
    for (const AutotuneSection& a : w.autotune.sections)
        if (a.strength > 0.0) k.autotune.push_back(a);
    k.tempo = waveTempoFactor(w, loop.bpm);  // Stufe 15j
    k.voice = (!k.pitch.empty() || !k.autotune.empty() || k.tempo != 1.0) && w.pitchKind == PitchKind::Voice;  // Stufe 15h
    return k;
}

double waveNeededSeconds(const WaveSound& k)
{
    // bis zum Ende der letzten hoerbaren Stelle: der Musteranfang liegt bei start − versatz in der Datei
    // mit Follow tempo (Stufe 15j) braucht eine Sekunde des Musters `tempo` Sekunden der Datei
    double to = k.startS + (k.lengthMs - k.offsetMs) / 1000.0 * (k.tempo > 0.0 ? k.tempo : 1.0);
    if (k.laneBpm > 0.0 && k.laneGrid > 0 && k.referenceBpm > 0.0)
    {
        // SPT3-1 a: die Datei folgt den Schritten der Wiederholung, zum Bezugstempo
        const TempoMap axis(k.laneBpm, k.laneGrid, k.lane);
        to = k.startS + (axis.stepAtMs(k.lengthMs) - axis.stepAtMs(k.offsetMs)) * 60.0 / (k.referenceBpm * k.laneGrid);
    }
    if (k.endS > 0.0) to = std::min(to, k.endS);
    return std::max(0.0, to) + 0.01;  // ein Rest fuer das Runden auf Abtastwerte
}

double waveGainFactor(double gainDb)
{
    if (gainDb <= kWaveGainMinDb) return 0.0;  // an der unteren Grenze: −∞, wie der Fader
    return std::pow(10.0, std::min(gainDb, kWaveGainMaxDb) / 20.0);
}

Sound computeWave(const WaveSound& k, const std::vector<float>& file, int rate, const PitchContour* contour)
{
    Sound sound;
    if (rate <= 0) return sound;
    const auto fileFrames = static_cast<std::int64_t>(file.size() / 2);
    const std::int64_t n = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil(k.lengthMs * rate / 1000.0 - 1e-9)));
    const std::int64_t end = k.endS > 0.0 ? std::min<std::int64_t>(fileFrames, std::llround(k.endS * rate)) : fileFrames;
    // Stufe 15j: mit *Follow tempo* liegt Abtastwert k des Musters bei start + (k − v) · r in der
    // Datei (v = die Lage in Abtastwerten, r = `tempo`); ohne genau wie seit 15c
    const bool stretched = k.stretched();
    const double v = k.offsetMs * rate / 1000.0;
    const std::int64_t d = std::llround((k.startS - k.offsetMs / 1000.0) * rate);
    // SPT3-1 a: unter einer Tempo-Spur liegt Abtastwert o des Musters bei start + (s(o) − s(v)) · B der Datei
    // (s die Stelle in Schritten auf der Spur der Wiederholung, B Abtastwerte je Schritt zum Bezugstempo)
    const bool withLane = k.laneBpm > 0.0 && k.laneGrid > 0 && k.referenceBpm > 0.0;
    const TempoMap axis(withLane ? k.laneBpm : 1.0, withLane ? k.laneGrid : 1, withLane ? k.lane : std::vector<TempoPoint>{});
    const double sv = withLane ? axis.stepAtMs(k.offsetMs) : 0.0;
    const double referenceFrames = withLane ? rate * 60.0 / (k.referenceBpm * k.laneGrid) : 0.0;
    const auto fileAt = [&](double o) {
        return k.startS * rate + (axis.stepAtMs(o * 1000.0 / rate) - sv) * referenceFrames;
    };
    std::int64_t a = 0;
    std::int64_t b = 0;
    std::int64_t from = 0;  // der erste Abtastwert der Datei im hoerbaren Stueck
    std::int64_t to = 0;
    if (!stretched)
    {
        a = std::max<std::int64_t>(0, std::llround(k.startS * rate) - d);
        b = std::min(n, end - d);
        from = a + d;
        to = b + d;
    }
    else if (withLane)
    {
        const double start = k.startS * rate;
        a = std::max<std::int64_t>(0, std::llround(v));
        const double sEnd = sv + (static_cast<double>(end) - start) / referenceFrames;
        b = std::min<std::int64_t>(n, std::llround(axis.msAt(sEnd) * rate / 1000.0));
        from = std::clamp<std::int64_t>(std::llround(fileAt(static_cast<double>(a))), 0, fileFrames);
        to = std::clamp<std::int64_t>(std::llround(fileAt(static_cast<double>(b))), from, fileFrames);
    }
    else
    {
        const double start = k.startS * rate;
        a = std::max<std::int64_t>(0, std::llround(v));
        b = std::min<std::int64_t>(n, std::llround(v + (static_cast<double>(end) - start) / k.tempo));
        from = std::clamp<std::int64_t>(std::llround(start + (static_cast<double>(a) - v) * k.tempo), 0, fileFrames);
        to = std::clamp<std::int64_t>(std::llround(start + (static_cast<double>(b) - v) * k.tempo), from, fileFrames);
    }
    if (b <= a || to <= from) return sound;
    // die Sekunde der Datei unter Abtastwert i des hoerbaren Stuecks
    const auto fileSecond = [&k, &fileAt, withLane, stretched, a, d, v, rate](std::int64_t i) {
        if (withLane) return fileAt(static_cast<double>(a + i)) / rate;
        return stretched ? k.startS + (static_cast<double>(a + i) - v) * k.tempo / rate : static_cast<double>(a + i + d) / rate;
    };
    // die Zeitkarte des Dehners: Abtastwert o des Stuecks -> Abtastwert seiner Eingabe; ohne Spur keine
    const std::function<double(double)> map =
        withLane ? std::function<double(double)>([&fileAt, a, from](double o) {
                      return fileAt(static_cast<double>(a) + o) - static_cast<double>(from);
                  })
                : std::function<double(double)>{};

    const double gain = waveGainFactor(k.gainDb);
    const double fadeIn = k.fadeInMs * rate / 1000.0;
    const double fadeOut = k.fadeOutMs * rate / 1000.0;
    // das hoerbare Stueck aus der Datei; mit Spur Pitch, Autotune oder Follow tempo durch den Dehner
    std::vector<float> piece(file.begin() + static_cast<std::ptrdiff_t>(2 * from),
                              file.begin() + static_cast<std::ptrdiff_t>(2 * to));
    // Stufe 15i: die Korrektur aus Autotune je Rahmen der Datei
    const bool withAutotune = !k.autotune.empty() && contour != nullptr && !contour->hz.empty();
    const std::vector<double> correction = withAutotune ? autotuneCorrection(k.autotune, *contour) : std::vector<double>{};
    if (!k.pitch.empty() || withAutotune || stretched)
        piece = (k.voice ? timeStretcherForVoice() : timeStretcher())
                     .compute(piece, rate, b - a, [&k, &correction, &fileSecond, contour, withAutotune, a, rate](std::int64_t i) {
                         const double lane = k.pitch.empty() ? 0.0 : curveAt(k.pitch, 1000.0 * static_cast<double>(a + i) / rate, 0.0);
                         const double dragged = withAutotune ? autotuneAt(correction, *contour, fileSecond(i)) : 0.0;
                         return lane + dragged;
                     },
                             map);
    sound.data.assign(static_cast<std::size_t>(2 * b), 0.0f);
    for (std::int64_t i = a; i < b; ++i)
    {
        double w = gain;
        if (fadeIn > 0.0) w *= std::min(1.0, static_cast<double>(i - a) / fadeIn);
        if (fadeOut > 0.0) w *= std::min(1.0, static_cast<double>(b - i) / fadeOut);
        const auto source = static_cast<std::size_t>(2 * (i - a));
        sound.data[static_cast<std::size_t>(2 * i)] = static_cast<float>(piece[source] * w);
        sound.data[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(piece[source + 1] * w);
    }
    return sound;
}

}  // namespace lumi::loop
