/**
 * @file BounceJob.cpp
 * @brief Loop: compute a clip for *Bounce* (stage 15k-2, S170)
 */

#include "loop/BounceJob.hpp"

#include "loop/Instrument.hpp"  // instrumentInfo

#include <QCoreApplication>

#include <utility>

namespace lumi::loop
{

BounceJob::BounceJob(Loop loop, ClipPlace place, int rate, Decoder decoder)
    : m_loop(std::move(loop)), m_place(place), m_rate(rate), m_decoder(std::move(decoder))
{
    m_thread = std::thread([this] { work(); });
}

BounceJob::~BounceJob()
{
    abort();
    wait();
}

void BounceJob::abort()
{
    m_cancel.store(true);
    const std::lock_guard<std::mutex> support(m_lock);
    if (m_tones != nullptr) m_tones->abort();
}

void BounceJob::wait()
{
    if (m_thread.joinable()) m_thread.join();
}

double BounceJob::share() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    if (m_tones != nullptr && m_tones->total() > 0) return 0.5 * static_cast<double>(m_tones->doneCount()) / m_tones->total();
    return m_share.load();
}

std::optional<Waveform> BounceJob::waveform() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    return m_waveform;
}

QStringList BounceJob::report() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    return m_report;
}

void BounceJob::work()
{
    // the info about the strings lives on this thread — only it queries it (as with Freeze)
    const InstrumentLookup strings = instrumentInfo();
    std::optional<Waveform> waveform;
    QStringList report;
    if (const std::optional<Loop> version = clipVersion(m_loop, m_place, strings))
    {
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
            sounds = std::make_shared<const Sounds>(tones.sounds());
            report << tones.report();
        }
        if (!m_cancel.load())
        {
            m_share.store(0.5);
            waveform = computeClip(m_loop, m_place, m_rate, sounds, strings, [this](double share) {
                m_share.store(0.5 + 0.5 * share);
                return !m_cancel.load();
            }, ClipStart::WithLead);
        }
    }
    else
        report << QCoreApplication::translate("lumi::loop::BounceJob", "Clip not found: bar %1").arg(m_place.startBar + 1);
    if (m_cancel.load()) waveform.reset();
    {
        const std::lock_guard<std::mutex> support(m_lock);
        m_waveform = std::move(waveform);
        m_report = std::move(report);
    }
    m_finished.store(true);  // last: whoever sees `finished` finds the result
}

}  // namespace lumi::loop
