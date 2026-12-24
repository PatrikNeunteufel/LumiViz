/**
 * @file ExportAuftrag.hpp
 * @brief Loop: *Export audio…* ohne Oberflaeche — Toene laden, rechnen, schreiben
 *        (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30c; Entscheide WX1 a bis WX9 a)
 *
 * Ein Auftrag laeuft auf einem eigenen Thread, in drei Schritten: die Toene ueber
 * einen `Tonauftrag` (aus dem Tonspeicher oder gerechnet, auf mehreren Kernen),
 * die Wellenform (`loop/Wellenform`), die Datei (`audio::schreibeWav`). Wer ihn
 * haelt, fragt `stand` ab (etwa je Takt einer Uhr) und kann ihn abbrechen; danach
 * steht das `ergebnis` da.
 *
 * Lebenszyklus (Bootstrap_Integration.md §6.7): der Dekodierer nutzt die Engine —
 * der Destruktor bricht ab und wartet auf den Thread; ein Auftrag endet also vor
 * der Engine, wenn sein Halter es tut.
 */
#pragma once

#include "audio/WavFile.hpp"
#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"
#include "loop/Waveform.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace lumi::loop
{

/// Was exportiert wird.
enum class ExportArt
{
    Clip,        ///< ein Clip im Loop-Panel (F3 a)
    Loop,        ///< der ganze Loop im Loop-Panel (WX7 a)
    Excerpt,  ///< ein Loop-Clip des Composers (WX3 a)
};

struct ExportRequest
{
    ExportArt art = ExportArt::Clip;
    Loop loop;                            ///< gerichtet
    ClipPlace clip;                         ///< nur `Clip`
    LoopEnd end = LoopEnd::Seamless;    ///< nur `Loop`
    int passes = 1;                  ///< nur `Loop`
    double offsetMs = 0.0;               ///< nur `Ausschnitt`: die Stelle im Loop, an der der Clip beginnt
    double lengthMs = 0.0;                ///< nur `Ausschnitt`: die Laenge des Clips
    QString file;
    audio::WavDepth depth = audio::WavDepth::Float32;
    int rate = 44100;
};

enum class ExportPhase
{
    Tones,      ///< die Toene werden geladen
    Computing,    ///< die Wellenform entsteht
    Writing,  ///< die Datei
    Done,
    Cancelled,
    Error,
};

struct ExportStatus
{
    ExportPhase phase = ExportPhase::Tones;
    int tonesDone = 0;
    int tonesTotal = 0;
    double share = 0.0;  ///< beim Rechnen: 0 … 1
};

struct ExportResult
{
    QString errorText;                      ///< leer = geschrieben
    std::int64_t frames = 0;             ///< in der Datei
    std::int64_t clipFrames = 0;         ///< davon Clip oder Durchlaeufe, der Rest ist Nachklang
    bool tailTruncated = false;
    int rate = 0;
    audio::WavResult wav;
    qint64 bytes = 0;                    ///< so gross ist die Datei
    QStringList report;                 ///< Klaenge, die nicht zu laden waren
};

class ExportJob
{
public:
    /// Beginnt sofort, auf einem eigenen Thread.
    ExportJob(ExportRequest request, Decoder decoder);
    ~ExportJob();
    ExportJob(const ExportJob&) = delete;
    ExportJob& operator=(const ExportJob&) = delete;

    /// Anhalten; wartet nicht. Danach endet der Auftrag mit `Abgebrochen`, ohne Datei.
    void abort();
    /// Warten, bis der Thread fertig ist (fuer Tests).
    void wait();

    [[nodiscard]] ExportStatus status() const;
    /// Fertig, abgebrochen oder fehlgeschlagen?
    [[nodiscard]] bool finished() const;
    /// Erst, wenn `beendet`.
    [[nodiscard]] std::optional<ExportResult> result() const;

private:
    void work();
    void endWith(ExportPhase phase, ExportResult result);

    ExportRequest m_request;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_phase{static_cast<int>(ExportPhase::Tones)};
    std::atomic<int> m_tonesDone{0};
    std::atomic<int> m_tonesTotal{0};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;           ///< fuer das Ergebnis und den Tonauftrag
    std::optional<ExportResult> m_result;
    ToneJob* m_tones = nullptr;         ///< solange er laedt (unter der Sperre)
    std::thread m_thread;
};

/// Der Vorschlag fuer den Dateinamen: `<Loop>_<Basis>_bar<N>.wav` fuer einen Clip,
/// `<Loop>.wav` fuer den ganzen Loop, `<Loop>_<m-ss>.wav` fuer einen Loop-Clip des
/// Composers (die Stelle im Loop). Zeichen, die in Dateinamen nicht gehen, werden zu `_`.
[[nodiscard]] QString exportName(const QString& loopName, const ExportRequest& request);

/// Die Art als Text im Fenster und in der Rueckmeldung: „32-bit float“, „24-bit“, „16-bit“.
[[nodiscard]] QString depthText(audio::WavDepth depth);

}  // namespace lumi::loop
