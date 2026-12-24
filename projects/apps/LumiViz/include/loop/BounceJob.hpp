/**
 * @file BounceAuftrag.hpp
 * @brief Loop: einen Clip fuer *Bounce* rechnen, ohne Oberflaeche (Stufe 15k-2; Entscheid WV7 a)
 *
 * Wie ein Clip in `FreezeAuftrag`: auf einem eigenen Thread die Toene ueber einen `Tonauftrag`
 * (aus dem Tonspeicher oder gerechnet), dann die Wellenform mit Nachklang (`rechneClip`, F3 a).
 * Wer ihn haelt, fragt `beendet` ab und nimmt danach die `welle`; die Datei legt er selbst ab
 * (auf dem Thread der Oberflaeche, `speichereAufnahme`).
 *
 * Lebenszyklus (Bootstrap_Integration.md §6.7): der Dekodierer nutzt die Engine — der Destruktor
 * bricht ab und wartet auf den Thread.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"
#include "loop/Waveform.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <mutex>
#include <optional>
#include <thread>

namespace lumi::loop
{

class BounceJob
{
public:
    /// Beginnt sofort. `loop` gerichtet; `ort` der Drum- oder Instrument-Clip darin.
    BounceJob(Loop loop, ClipPlace place, int rate, Decoder decoder);
    ~BounceJob();
    BounceJob(const BounceJob&) = delete;
    BounceJob& operator=(const BounceJob&) = delete;

    void abort();
    void wait();
    [[nodiscard]] bool finished() const { return m_finished.load(); }
    /// 0 … 1: Toene bis 0,5, Rechnen bis 1.
    [[nodiscard]] double share() const;
    /// Erst, wenn `beendet`: die Wellenform; leer = nicht gelungen oder abgebrochen.
    [[nodiscard]] std::optional<Waveform> waveform() const;
    [[nodiscard]] QStringList report() const;
    /// Der Loop, in dem gerechnet wurde, und der Clip darin.
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] ClipPlace place() const { return m_place; }

private:
    void work();

    Loop m_loop;
    ClipPlace m_place;
    int m_rate = 0;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_finished{false};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;  ///< fuer Ergebnis, Bericht und den Tonauftrag
    std::optional<Waveform> m_waveform;
    QStringList m_report;
    ToneJob* m_tones = nullptr;  ///< solange er laedt (unter der Sperre)
    std::thread m_thread;
};

}  // namespace lumi::loop
