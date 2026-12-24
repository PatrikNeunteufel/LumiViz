/**
 * @file Tonstand.hpp
 * @brief Loop: wie weit ein Ton beim Rechnen ist, und ob er weiterrechnen soll (Spielweisen_Konzept.md §4.2, LS1 a, LS1-1 a)
 *
 * Ein Tonauftrag rechnet je Thread einen Ton nach dem anderen (`rendereTon`). Waehrend ein Ton rechnet, haengt am Thread
 * ein `Tonstand`: wer den Ton in Stuecken rechnet, meldet daran seinen Anteil (0 … 1) und fragt, ob der Auftrag
 * abgebrochen ist. Heute meldet `rechneStegTon` (die Kerne mit dem Koerper am Steg, NK1 a): sein Anteil ist das
 * Gerechnete gegen die obere Grenze des Tons — endet der Ton frueher am Druck, springt der Anteil am Ende auf eins. Ein Ton,
 * der am Stueck rechnet, meldet nichts; der Auftrag schaetzt ihn dann nach der Zeit.
 *
 * Thread-lokal: der Ton kennt seinen Auftrag nicht, und `rendereTon` behaelt seine Schnittstelle. Ohne `TonstandAmThread`
 * (ein Ton fuer den Klang eines Tests, das Vorhoeren) melden die Funktionen ins Leere und brechen nie ab.
 */
#pragma once

#include <atomic>

namespace lumi::loop
{

/// Der Stand eines Tons — der Auftrag liest ihn aus einem anderen Thread.
struct ToneState
{
    std::atomic<double> share{0.0};      ///< 0 … 1, soweit der Ton es meldet
    const std::atomic<bool>* cancel = nullptr;  ///< der Abbruch des Auftrags; nullptr = nie
};

/// Haengt `stand` fuer seine Lebensdauer an den rufenden Thread (und den vorigen danach wieder an).
class ToneStateOnThread
{
public:
    explicit ToneStateOnThread(ToneState* status);
    ~ToneStateOnThread();
    ToneStateOnThread(const ToneStateOnThread&) = delete;
    ToneStateOnThread& operator=(const ToneStateOnThread&) = delete;

private:
    ToneState* m_before;
};

/// Den Anteil des Tons am rufenden Thread melden (0 … 1).
void reportToneShare(double share);
/// Ist der Auftrag des Tons am rufenden Thread abgebrochen? Dann darf der Ton aufhoeren; sein Ergebnis gilt nicht.
[[nodiscard]] bool toneCancelled();

}  // namespace lumi::loop
