/**
 * @file ExportJob.cpp
 * @brief Loop: *Export audio…* without the interface (stage 30c)
 */

#include "loop/ExportJob.hpp"

#include "loop/Instrument.hpp"

#include <QCoreApplication>
#include <QFileInfo>
#include <QRegularExpression>

#include <cmath>
#include <utility>

namespace lumi::loop
{

namespace
{

/// Whatever is not allowed in file names becomes `_`.
QString toFileName(QString name)
{
    static const QRegularExpression forbidden(QStringLiteral(R"([\\/:*?"<>|\x00-\x1f])"));
    name.replace(forbidden, QStringLiteral("_"));
    name = name.trimmed();
    return name.isEmpty() ? QStringLiteral("loop") : name;
}

}  // namespace

ExportJob::ExportJob(ExportRequest request, Decoder decoder)
    : m_request(std::move(request)), m_decoder(std::move(decoder))
{
    m_thread = std::thread([this] { work(); });
}

ExportJob::~ExportJob()
{
    abort();
    wait();
}

void ExportJob::abort()
{
    m_cancel.store(true);
    const std::lock_guard<std::mutex> support(m_lock);
    if (m_tones != nullptr) m_tones->abort();
}

void ExportJob::wait()
{
    if (m_thread.joinable()) m_thread.join();
}

ExportStatus ExportJob::status() const
{
    ExportStatus status;
    status.phase = static_cast<ExportPhase>(m_phase.load());
    status.tonesTotal = m_tonesTotal.load();
    {
        const std::lock_guard<std::mutex> support(m_lock);
        status.tonesDone = m_tones != nullptr ? m_tones->doneCount() : m_tonesDone.load();
    }
    status.share = m_share.load();
    return status;
}

bool ExportJob::finished() const
{
    const auto phase = static_cast<ExportPhase>(m_phase.load());
    return phase == ExportPhase::Done || phase == ExportPhase::Cancelled || phase == ExportPhase::Error;
}

std::optional<ExportResult> ExportJob::result() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    return m_result;
}

void ExportJob::endWith(ExportPhase phase, ExportResult result)
{
    {
        const std::lock_guard<std::mutex> support(m_lock);
        m_result = std::move(result);
    }
    m_phase.store(static_cast<int>(phase));  // last: whoever sees `finished` finds the result
}

void ExportJob::work()
{
    ExportResult result;
    result.rate = m_request.rate;
    // the info about the strings lives on this thread — only this thread asks for it
    const InstrumentLookup strings = instrumentInfo();
    QStringList names;
    switch (m_request.kind)
    {
    case ExportKind::Clip:
        if (const std::optional<Loop> version = clipVersion(m_request.loop, m_request.clip, strings)) names = version->soundNames(strings);
        else
        {
            result.errorText = QCoreApplication::translate("lumi::loop::ExportJob", "The clip is not in the loop any more.");
            endWith(ExportPhase::Error, std::move(result));
            return;
        }
        break;
    case ExportKind::Loop:
        names = loopSoundNames(m_request.loop, m_request.end, m_request.passes, strings);
        break;
    case ExportKind::Excerpt:
        names = m_request.loop.soundNames(strings);
        break;
    }

    // --- the tones: from the cache, otherwise on several CPU cores
    std::shared_ptr<const Sounds> sounds;
    {
        ToneJob tones(names, m_request.rate, m_decoder);
        m_tonesTotal.store(tones.total());
        if (!tones.fromCache())
        {
            {
                const std::lock_guard<std::mutex> support(m_lock);
                m_tones = &tones;
            }
            if (!m_cancel.load()) tones.start();
            tones.wait();
            const std::lock_guard<std::mutex> support(m_lock);
            m_tonesDone.store(tones.doneCount());
            m_tones = nullptr;
        }
        else
            m_tonesDone.store(tones.total());
        if (m_cancel.load())
        {
            endWith(ExportPhase::Cancelled, std::move(result));
            return;
        }
        sounds = std::make_shared<const Sounds>(tones.sounds());
        result.report = tones.report();
    }

    // --- the waveform
    m_phase.store(static_cast<int>(ExportPhase::Computing));
    const Progress progress = [this](double share) {
        m_share.store(share);
        return !m_cancel.load();
    };
    std::optional<Waveform> waveform;
    switch (m_request.kind)
    {
    case ExportKind::Clip:
        waveform = computeClip(m_request.loop, m_request.clip, m_request.rate, sounds, strings, progress);
        break;
    case ExportKind::Loop:
        waveform = computeLoop(m_request.loop, m_request.end, m_request.passes, m_request.rate, sounds, strings, progress);
        break;
    case ExportKind::Excerpt:
        waveform = computeExcerpt(m_request.loop, m_request.offsetMs, m_request.lengthMs, m_request.rate, sounds, strings,
                                 progress);
        break;
    }
    if (m_cancel.load())
    {
        endWith(ExportPhase::Cancelled, std::move(result));
        return;
    }
    if (!waveform || waveform->sound.frames() == 0)
    {
        result.errorText = QCoreApplication::translate("lumi::loop::ExportJob", "There is nothing to export.");
        endWith(ExportPhase::Error, std::move(result));
        return;
    }

    // --- the file: 16 bit with dither (WX2 a)
    m_phase.store(static_cast<int>(ExportPhase::Writing));
    result.frames = waveform->sound.frames();
    result.clipFrames = waveform->clipFrames;
    result.tailTruncated = waveform->tailTruncated;
    result.wav = audio::writeWav(m_request.file, waveform->sound.data, m_request.rate, m_request.depth,
                                      m_request.depth == audio::WavDepth::Pcm16);
    if (!result.wav.written)
    {
        result.errorText = QCoreApplication::translate("lumi::loop::ExportJob", "The file could not be written.");
        endWith(ExportPhase::Error, std::move(result));
        return;
    }
    result.bytes = QFileInfo(m_request.file).size();
    endWith(ExportPhase::Done, std::move(result));
}

QString exportName(const QString& loopName, const ExportRequest& request)
{
    const QString loop = toFileName(loopName);
    switch (request.kind)
    {
    case ExportKind::Clip:
    {
        const int nr = findClip(request.loop, request.clip);
        const QString basis =
            nr >= 0 ? request.loop.channels[static_cast<std::size_t>(request.clip.channel)].clips[static_cast<std::size_t>(nr)].pattern
                    : QString();
        return toFileName(QStringLiteral("%1_%2_bar%3").arg(loop, basis).arg(request.clip.startBar + 1)) +
               QStringLiteral(".wav");
    }
    case ExportKind::Loop:
        return loop + QStringLiteral(".wav");
    case ExportKind::Excerpt:
    {
        const auto seconds = static_cast<qint64>(std::llround(request.offsetMs / 1000.0));
        return QStringLiteral("%1_%2-%3.wav").arg(loop).arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
    }
    }
    return loop + QStringLiteral(".wav");
}

QString depthText(audio::WavDepth depth)
{
    switch (depth)
    {
    case audio::WavDepth::Float32: return QCoreApplication::translate("lumi::loop::ExportJob", "32-bit float");
    case audio::WavDepth::Pcm24: return QCoreApplication::translate("lumi::loop::ExportJob", "24-bit");
    case audio::WavDepth::Pcm16: return QCoreApplication::translate("lumi::loop::ExportJob", "16-bit");
    }
    return {};
}

}  // namespace lumi::loop
