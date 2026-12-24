/**
 * @file Uhr.hpp
 * @brief Composer: die Uhr mit eigenem Transport (Konzept §4, Entscheid C2 a)
 *
 * Ohne Audiokanal laeuft die Zeit des Composers nach der Wanduhr: Start,
 * Stopp, an den Anfang, Sprung. Die Stelle auf der Zeitachse bestimmt das
 * Bild — nicht die verstrichene Zeit. Am Ende der Komposition haelt die Uhr;
 * in der Schleife (Loop, C2b) beginnt sie dort von vorn.
 *
 * Die Zeitquelle ist austauschbar (Test); Vorgabe ist eine stetige Uhr.
 * Kein Qt-Objekt, kein Thread: wer zeichnet, fragt `stelleMs()`.
 */
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>

namespace lumi::composer
{

class Clock
{
public:
    using TimeSource = std::function<std::int64_t()>;  ///< Millisekunden, stetig steigend

    Clock() : m_source(&Clock::wallClockMs) {}
    explicit Clock(TimeSource source) : m_source(std::move(source)) {}

    /// Laenge der Komposition; 0 = kein Ende. Eine Stelle dahinter wird geklemmt.
    void setLengthMs(std::int64_t lengthMs)
    {
        const std::int64_t position = returnMs();
        m_lengthMs = std::max<std::int64_t>(0, lengthMs);
        setPosition(position);
    }
    [[nodiscard]] std::int64_t lengthMs() const { return m_lengthMs; }

    /// Ueberlappung in der Schleife (Entscheide Patrik S99, Konzept §4): der
    /// Anfang beginnt um diese Zeit vor dem Ende — ein Umlauf dauert die
    /// Laenge weniger die Ueberlappung, und im Fenster laufen zwei Stellen
    /// zugleich (`stelleMs` vorn, `zweiteStelleMs` hinten). Ohne Schleife
    /// wirkt sie nicht.
    void setOverlapMs(std::int64_t overlapMs)
    {
        const std::int64_t position = returnMs();
        const bool wasRunning = running();
        m_overlapMs = std::max<std::int64_t>(0, overlapMs);
        m_running = wasRunning;
        setPosition(position);
    }
    /// Die Ueberlappung, die wirkt: hoechstens die halbe Laenge.
    [[nodiscard]] std::int64_t overlapMs() const { return std::min(m_overlapMs, m_lengthMs / 2); }
    /// Die Dauer eines Umlaufs in der Schleife.
    [[nodiscard]] std::int64_t roundTripMs() const { return m_lengthMs - overlapMs(); }

    void start()
    {
        if (running()) return;
        std::int64_t position = returnMs();
        // am Ende angekommen: von vorn
        if (m_lengthMs > 0 && position >= m_lengthMs) position = 0;
        m_positionMs = position;
        m_anchorMs = m_source();
        m_running = true;
    }
    void stop()
    {
        // im Fenster die hintere Stelle merken: nach dem Halt laufen wieder beide
        m_positionMs = returnMs();
        m_running = false;
    }
    void toStart() { jumpTo(0); }
    /// An eine Stelle springen; ob die Uhr laeuft, bleibt.
    void jumpTo(std::int64_t position) { setPosition(position); }

    /// Schleife (C2b, Knopf Loop): am Ende beginnt die Uhr von vorn, statt zu
    /// halten. Ohne Laenge gibt es kein Ende, also auch keine Schleife.
    void setLoop(bool an)
    {
        if (an == m_loop) return;
        // die Stelle festhalten: ohne Schleife zaehlt die rohe Zeit wieder ganz
        // — und ob sie laeuft: eine am Ende stehende Uhr laeuft nicht los
        // — im Fenster die hintere: ohne Schleife spielt die Komposition ihr Ende aus
        const std::int64_t position = returnMs();
        const bool wasRunning = running();
        m_loop = an;
        m_running = wasRunning;
        setPosition(position);
    }
    [[nodiscard]] bool loop() const { return m_loop; }

    /// Laeuft die Uhr? Am Ende der Komposition haelt sie von selbst — ausser
    /// in der Schleife.
    [[nodiscard]] bool running() const
    {
        return m_running && (loops() || !(m_lengthMs > 0 && raw() >= m_lengthMs));
    }
    /// Gestartet und am Ende von selbst zum Stehen gekommen (nicht angehalten).
    [[nodiscard]] bool atEnd() const { return m_running && !running(); }
    [[nodiscard]] std::int64_t positionMs() const
    {
        const std::int64_t s = raw();
        if (m_lengthMs <= 0) return s;
        if (!loops()) return std::min(s, m_lengthMs);
        const std::int64_t roundTrip = roundTripMs();
        if (m_running) return s % roundTrip;
        // steht: die Stelle bleibt, wo sie ist — im hinteren Fenster zeigt sie nach vorn
        const std::int64_t position = std::min(s, m_lengthMs);
        return overlapMs() > 0 && position >= roundTrip ? position - roundTrip : position;
    }
    /// Die Stelle im hinteren Fenster, die in der Schleife zugleich mit
    /// `stelleMs` laeuft; -1 = keine. Es gibt sie nur, wenn schon ein Ende
    /// da ist, das hineinspielt: nicht in der ersten Runde und nicht nach
    /// einem Sprung ins vordere Fenster. Ein Sprung ins hintere Fenster
    /// dagegen zeigt beide.
    [[nodiscard]] std::int64_t secondPositionMs() const
    {
        if (!loops() || overlapMs() <= 0) return -1;
        const std::int64_t s = raw();
        const std::int64_t roundTrip = roundTripMs();
        if (s < roundTrip) return -1;
        const std::int64_t front = m_running ? s % roundTrip : std::min(s, m_lengthMs) - roundTrip;
        return front < overlapMs() ? front + roundTrip : -1;
    }
    /// Die Stelle, an die ein `springe` den jetzigen Stand wiederherstellt:
    /// im Fenster die hintere (dann laufen wieder beide), sonst `stelleMs`.
    [[nodiscard]] std::int64_t returnMs() const
    {
        const std::int64_t second = secondPositionMs();
        return second >= 0 ? second : positionMs();
    }
    /// Hat die Schleife schon einmal umgeschlagen (oder steht die Uhr hinter
    /// dem Umlauf)? Dann spielt im vorderen Fenster das Ende hinein.
    [[nodiscard]] bool wrapped() const { return loops() && raw() >= roundTripMs(); }

private:
    static std::int64_t wallClockMs()
    {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
    [[nodiscard]] bool loops() const { return m_loop && m_lengthMs > 0; }
    [[nodiscard]] std::int64_t raw() const
    {
        return m_running ? m_positionMs + (m_source() - m_anchorMs) : m_positionMs;
    }
    void setPosition(std::int64_t position)
    {
        position = std::max<std::int64_t>(0, position);
        if (m_lengthMs > 0) position = std::min(position, m_lengthMs);
        m_positionMs = position;
        if (m_running) m_anchorMs = m_source();
    }

    TimeSource m_source;
    std::int64_t m_positionMs = 0;  ///< Stelle beim letzten Start / Stopp / Sprung
    std::int64_t m_anchorMs = 0;   ///< Zeit der Quelle bei diesem Ereignis
    std::int64_t m_lengthMs = 0;
    std::int64_t m_overlapMs = 0;  ///< eingestellt; was wirkt, sagt `ueberlappungMs()`
    bool m_running = false;
    bool m_loop = false;
};

}  // namespace lumi::composer
