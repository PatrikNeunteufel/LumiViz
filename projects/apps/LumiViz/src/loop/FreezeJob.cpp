/**
 * @file FreezeJob.cpp
 * @brief Loop: freeze clips without the interface (stage 30g)
 */

#include "loop/FreezeJob.hpp"

#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Waveform.hpp"

#include <QCoreApplication>
#include <QFileInfo>

#include <utility>

namespace lumi::loop
{

namespace
{

QString text(const char* source)
{
    return QCoreApplication::translate("lumi::loop::FreezeJob", source);
}

}  // namespace

FreezeJob::FreezeJob(Loop loop, std::vector<ClipPlace> places, int rate, Decoder decoder)
    : m_loop(std::move(loop)), m_places(std::move(places)), m_rate(rate), m_decoder(std::move(decoder))
{
    m_thread = std::thread([this] { work(); });
}

FreezeJob::~FreezeJob()
{
    abort();
    wait();
}

void FreezeJob::abort()
{
    m_cancel.store(true);
    const std::lock_guard<std::mutex> support(m_lock);
    if (m_tones != nullptr) m_tones->abort();
}

void FreezeJob::wait()
{
    if (m_thread.joinable()) m_thread.join();
}

FreezeStatus FreezeJob::status() const
{
    FreezeStatus status;
    status.clip = m_clip.load();
    status.clips = static_cast<int>(m_places.size());
    status.share = m_share.load();
    {
        const std::lock_guard<std::mutex> support(m_lock);
        // while loading the tones: their share up to one half
        if (m_tones != nullptr && m_tones->total() > 0)
            status.share = 0.5 * static_cast<double>(m_tones->doneCount()) / m_tones->total();
    }
    status.finished = finished();
    return status;
}

std::optional<FreezeResult> FreezeJob::result() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    return m_result;
}

void FreezeJob::work()
{
    FreezeResult result;
    for (std::size_t i = 0; i < m_places.size(); ++i)
    {
        m_clip.store(static_cast<int>(i));
        m_share.store(0.0);
        if (m_cancel.load() || !freeze(m_places[i], result))
        {
            result.cancelled = true;
            break;
        }
    }
    {
        const std::lock_guard<std::mutex> support(m_lock);
        m_result = std::move(result);
    }
    m_finished.store(true);  // last: whoever sees `finished` finds the result
}

bool FreezeJob::freeze(const ClipPlace& place, FreezeResult& result)
{
    // the info about the strings lives on this thread — only this thread asks for it
    const InstrumentLookup strings = instrumentInfo();
    const QByteArray fingerprint = clipFingerprint(m_loop, place, m_rate, strings);
    const std::optional<Loop> version = clipVersion(m_loop, place, strings);
    if (fingerprint.isEmpty() || !version)
    {
        result.failed.push_back(place);
        result.report << text("Clip not found: bar %1").arg(place.startBar + 1);
        return true;
    }
    // already there (identical clips share a file): nothing to compute
    if (QFileInfo(frozenFile(fingerprint)).isFile())
    {
        result.stored.push_back(place);
        return true;
    }

    // --- the tones: from the cache, otherwise on several CPU cores
    std::shared_ptr<const Sounds> sounds;
    {
        ToneJob tones(version->soundNames(strings), m_rate, m_decoder);
        if (!tones.fromCache())
        {
            {
                const std::lock_guard<std::mutex> support(m_lock);
                m_tones = &tones;
            }
            if (!m_cancel.load()) tones.start();
            tones.wait();
            const std::lock_guard<std::mutex> support(m_lock);
            m_tones = nullptr;
        }
        if (m_cancel.load()) return false;
        sounds = std::make_shared<const Sounds>(tones.sounds());
        for (const QString& row : tones.report())
            if (!result.report.contains(row)) result.report << row;
    }

    // --- the waveform (F3 a) and the file
    m_share.store(0.5);
    const Progress progress = [this](double share) {
        m_share.store(0.5 + 0.5 * share);
        return !m_cancel.load();
    };
    const std::optional<Waveform> waveform = computeClip(m_loop, place, m_rate, sounds, strings, progress);
    if (m_cancel.load()) return false;
    if (!waveform || waveform->sound.frames() == 0 || !storeFrozen(fingerprint, waveform->sound.data, m_rate))
    {
        result.failed.push_back(place);
        result.report << text("Clip could not be frozen: bar %1").arg(place.startBar + 1);
        return true;
    }
    m_share.store(1.0);
    result.stored.push_back(place);
    return true;
}

}  // namespace lumi::loop
