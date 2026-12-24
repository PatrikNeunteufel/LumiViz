/**
 * @file FreezeAuftrag.hpp
 * @brief Loop: Clips einfrieren ohne Oberflaeche — Toene laden, rechnen, ablegen
 *        (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30g; Entscheide F2 a, F3 a, FZ4 a)
 *
 * Ein Auftrag laeuft auf einem eigenen Thread und nimmt die Clips nacheinander: je
 * Clip die Toene ueber einen `Tonauftrag` (aus dem Tonspeicher oder gerechnet, auf
 * mehreren Kernen), die Wellenform (`rechneClip`, F3 a) und die Datei im Ordner
 * `frozen` (`legeFrozen`) unter dem **jetzigen** Abdruck des Clips. Liegt sie schon
 * vor, wird nichts gerechnet. Wer ihn haelt, fragt `stand` ab (etwa je Takt einer
 * Uhr) und kann ihn abbrechen; danach steht das `ergebnis` da.
 *
 * Lebenszyklus (Bootstrap_Integration.md §6.7): der Dekodierer nutzt die Engine —
 * der Destruktor bricht ab und wartet auf den Thread.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"

#include <QByteArray>
#include <QStringList>

#include <atomic>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace lumi::loop
{

struct FreezeStatus
{
    int clip = 0;          ///< der wievielte gerade dran ist, ab 0
    int clips = 0;         ///< so viele sind es
    double share = 0.0;   ///< am laufenden Clip: Toene bis 0,5, Rechnen bis 1
    bool finished = false;
};

struct FreezeResult
{
    bool cancelled = false;
    std::vector<ClipPlace> stored;     ///< Clips, deren Wellenform jetzt vorliegt (auch die schon da war)
    std::vector<ClipPlace> failed;
    QStringList report;             ///< Klaenge, die nicht zu laden waren; was nicht gelang
};

class FreezeJob
{
public:
    /// Beginnt sofort, auf einem eigenen Thread. `loop` gerichtet.
    FreezeJob(Loop loop, std::vector<ClipPlace> places, int rate, Decoder decoder);
    ~FreezeJob();
    FreezeJob(const FreezeJob&) = delete;
    FreezeJob& operator=(const FreezeJob&) = delete;

    /// Anhalten; wartet nicht. Was schon abgelegt ist, bleibt.
    void abort();
    /// Warten, bis der Thread fertig ist (fuer Tests).
    void wait();

    [[nodiscard]] FreezeStatus status() const;
    [[nodiscard]] bool finished() const { return m_finished.load(); }
    /// Erst, wenn `beendet`.
    [[nodiscard]] std::optional<FreezeResult> result() const;
    /// Die Clips des Auftrags (fuer die Marke „computing…“).
    [[nodiscard]] const std::vector<ClipPlace>& places() const { return m_places; }

private:
    void work();
    /// Einen Clip; false = abgebrochen.
    bool freeze(const ClipPlace& place, FreezeResult& result);

    Loop m_loop;
    std::vector<ClipPlace> m_places;
    int m_rate = 0;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_finished{false};
    std::atomic<int> m_clip{0};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;           ///< fuer das Ergebnis und den Tonauftrag
    std::optional<FreezeResult> m_result;
    ToneJob* m_tones = nullptr;         ///< solange er laedt (unter der Sperre)
    std::thread m_thread;
};

}  // namespace lumi::loop
