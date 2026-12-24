/**
 * @file Aufnahme.cpp
 * @brief Loop: eine Aufnahme zuschneiden und speichern (Stufe 11b)
 */

#include "loop/Recording.hpp"

#include "audio/WavFile.hpp"
#include "loop/Instrument.hpp"
#include "loop/Sample.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

std::int64_t framesOf(const std::vector<float>& stereo)
{
    return static_cast<std::int64_t>(stereo.size() / 2);
}

Excerpt limited(Excerpt excerpt, std::int64_t frames)
{
    excerpt.from = std::clamp<std::int64_t>(excerpt.from, 0, frames);
    excerpt.to = std::clamp<std::int64_t>(excerpt.to, excerpt.from, frames);
    return excerpt;
}

float magnitude(const std::vector<float>& stereo, std::int64_t frame)
{
    const auto i = static_cast<std::size_t>(2 * frame);
    return std::max(std::abs(stereo[i]), std::abs(stereo[i + 1]));
}

}  // namespace

float peakIn(const std::vector<float>& stereo, Excerpt excerpt)
{
    const Excerpt a = limited(excerpt, framesOf(stereo));
    float largest = 0.0f;
    for (std::int64_t f = a.from; f < a.to; ++f) largest = std::max(largest, magnitude(stereo, f));
    return largest;
}

Excerpt withoutSilence(const std::vector<float>& stereo, int rate)
{
    const std::int64_t frames = framesOf(stereo);
    const Excerpt whole{0, frames};
    const float peak = peakIn(stereo, whole);
    if (frames == 0 || rate <= 0 || peak <= 0.0f) return whole;
    const auto threshold = static_cast<float>(peak * kSilenceShare);
    std::int64_t first = 0;
    while (first < frames && magnitude(stereo, first) < threshold) ++first;
    std::int64_t last = frames - 1;
    while (last > first && magnitude(stereo, last) < threshold) --last;
    const auto before = static_cast<std::int64_t>(kSilenceBeforeMs * rate / 1000.0);
    const auto to = static_cast<std::int64_t>(kSilenceAfterMs * rate / 1000.0);
    return limited({first - before, last + 1 + to}, frames);
}

std::vector<float> cutOut(const std::vector<float>& stereo, int rate, Excerpt excerpt, bool normalize, Fades fades)
{
    const Excerpt a = limited(excerpt, framesOf(stereo));
    const std::int64_t frames = a.frames();
    if (frames <= 0 || rate <= 0) return {};
    std::vector<float> out(stereo.begin() + 2 * a.from, stereo.begin() + 2 * a.to);

    if (normalize)
    {
        const float peak = peakIn(out, {0, frames});
        if (peak > 0.0f)
        {
            const auto factor = static_cast<float>(kNormalPeak / peak);
            for (float& value : out) value *= factor;
        }
    }
    // an beiden Enden kurz auf null: ein Schnitt mitten im Ton knackt sonst
    const std::int64_t fade = std::min<std::int64_t>(static_cast<std::int64_t>(kCutFadeMs * rate / 1000.0), frames / 2);
    for (std::int64_t f = 0; f < fade; ++f)
    {
        const float share = static_cast<float>(f) / static_cast<float>(fade);
        for (const std::int64_t position : {f, frames - 1 - f})
        {
            // ein Ende, an dem nicht geschnitten wurde, bleibt wie es ist — der Anschlag eines Schlags etwa
            if (position == f ? !fades.front : !fades.back) continue;
            out[static_cast<std::size_t>(2 * position)] *= share;
            out[static_cast<std::size_t>(2 * position + 1)] *= share;
        }
    }
    return out;
}

bool writeWav(const QString& filePath, const std::vector<float>& stereo, int rate)
{
    // derselbe Schreiber wie Export audio… und Freeze (Stufe 30b) — 16 Bit ohne Dither, wie seit 11b
    if (framesOf(stereo) <= 0 || rate <= 0) return false;
    return audio::writeWav(filePath, stereo, rate, audio::WavDepth::Pcm16).written;
}

QString suggestRecordingTitle()
{
    const QString reason = QStringLiteral("Recording");
    for (int number = 1;; ++number)
    {
        const QString title = number == 1 ? reason : QStringLiteral("%1 %2").arg(reason).arg(number);
        if (ownSampleFile(ownName(title)).isEmpty()) return title;
    }
}

QString suggestCopyTitle(const QString& title)
{
    // der Name ohne Endung: aus „cello.mp3" wird „cello 2", nicht „cello.mp3 2"
    const QString reason = QFileInfo(title).completeBaseName();
    if (ownName(reason).isEmpty()) return suggestRecordingTitle();
    for (int number = 2;; ++number)
    {
        const QString copy = QStringLiteral("%1 %2").arg(reason).arg(number);
        if (ownSampleFile(ownName(copy)).isEmpty()) return copy;
    }
}

QString saveRecording(const std::vector<float>& stereo, int rate, const QString& title)
{
    const QString name = ownName(title);
    const QString folder = ownSampleFolder();
    if (name.isEmpty() || folder.isEmpty() || framesOf(stereo) <= 0 || rate <= 0) return {};
    if (!QDir().mkpath(folder)) return {};
    const QString soundRef = QLatin1String(kSamplePrefix) + name;
    const QString target = QDir(folder).filePath(name + QStringLiteral(".wav"));

    // was unter dem Namen gemerkt ist, gilt nicht mehr — solange die alte Datei noch da ist: ihr Schluessel
    forgetSampleData(soundRef);
    if (!writeWav(target, stereo, rate)) return {};
    // derselbe Name mit anderer Endung waere ein zweites Sample dieses Namens: weg damit
    for (const QString& extension : sampleExtensions())
        if (extension != QLatin1String("wav")) QFile::remove(QDir(folder).filePath(name + QLatin1Char('.') + extension));
    forgetSampleData(soundRef);
    countInstrumentRevision();  // wer Toene mit diesem Sample gerechnet hat, rechnet neu
    return soundRef;
}

}  // namespace lumi::loop
