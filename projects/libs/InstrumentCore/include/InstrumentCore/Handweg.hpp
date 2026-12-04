/**
 * @file Handweg.hpp
 * @brief InstrumentCore: der Weg der greifenden Hand ueber einen Ton — Legato, Slide, Bend, Vibrato (Instrumente_IC_Konzept.md
 *        ZG3 b, 34k-8c; bis Bibliothek 0.12.0 in der App, `loop/Instrument.cpp`, Stufen 25c, 28c-1b)
 *
 * Je Abtastwert die gegriffene Tonhoehe der Hand und was obendrauf kommt, in Halbtoenen:
 *
 * - Bis zu einem Wechsel die vorige Hoehe; ein **Legato** springt am Frame der Zielnote; ein **Slide** gleitet `msJeHalbton`
 *   je Halbton (S-L10 a, in `kGleitMsMin` … `kGleitMsMax`) und endet am Frame der Zielnote, fruehestens ab dem vorigen
 *   Wechsel — mit Buenden stufig (je Bund `kBundHalt` Halt, der Rest Uebergang, S-L9 a), ohne Buende glatt; linear in Cent.
 * - Die **Biegung** (Bend) linear zwischen ihren Punkten, in Halbtoenen.
 * - Die **Spuren**: eine Tonhoehe in Halbtoenen (die Spur Pitch, schon auf ihre Grenzen gekappt) und die Tiefe eines Vibratos in
 *   Cent mit Rate und Einsatz (SF4 a, SK10 a).
 *
 * Saiten-Schicht und *Follow string* der App und der Kern `pluckedString` rechnen mit demselben Weg (ZG3 b); die App rechnet
 * ihre Millisekunden mit `std::llround(ms · rate / 1000)` in Frames um, wie vor dem Umzug — Bit fuer Bit gleich.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Tonauftrag.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::kern
{

/// *Slide time* (S-L10 a): die Grenzen, ms je Halbton.
inline constexpr double kGleitMsMin = 5.0;
inline constexpr double kGleitMsMax = 60.0;

/// Ein Wechsel der Hand: am Frame `ankunft` ist sie auf `ton` (MIDI); mit `gleitet` gleitet sie dorthin (Slide), sonst
/// springt sie (Legato).
struct HandWechsel
{
    Frames ankunft = 0;
    int ton = 60;
    bool gleitet = false;

    [[nodiscard]] bool operator==(const HandWechsel&) const = default;
};

/// Der Weg der Hand (siehe Kopf).
class Handweg
{
public:
    /// Ein Abschnitt: ab `start` gleitet die Hand (beim Legato = `ankunft`), bei `ankunft` ist sie dort.
    struct Abschnitt
    {
        std::int64_t start = 0;
        std::int64_t ankunft = 0;
        int von = 60;
        int nach = 60;
        bool gleitet = false;
    };
    /// Der Anteil eines Bundschritts, den ein stufiger Slide auf dem Bund haelt (S-L9 a: 1 − 0,57 aus der Messung).
    static constexpr double kBundHalt = 0.43;

    Handweg() = default;
    /// `kopfTon` ist die Hoehe am Anschlag; die Wechsel in ihrer Reihenfolge (eine Ankunft vor dem vorigen Wechsel wird auf ihn
    /// gezogen); `biegung` je Punkt Frame und Halbtoene; `rate` und `msJeHalbton` fuer die Dauer eines Slide.
    Handweg(double rate, int kopfTon, const std::vector<HandWechsel>& wechsel, std::vector<std::pair<std::int64_t, double>> biegung,
            bool bundlos, double msJeHalbton);

    /// Die Spuren: `tonhoehe` je Punkt Frame und Halbtoene (gekappt), `vibratoCent` je Punkt Frame und Tiefe in Cent (unter 0
    /// zaehlt als 0), das Vibrato mit `vibratoHz` und dem Einsatz `einsatzMs` (die Tiefe waechst bis dahin linear).
    void setzeSpuren(double rate, std::vector<std::pair<std::int64_t, double>> tonhoehe, const std::vector<std::pair<std::int64_t, double>>& vibratoCent,
                     double vibratoHz, double einsatzMs);

    [[nodiscard]] double kopf() const { return m_kopf; }
    /// Gleitet ein Slide glatt (ohne Buende)? Seit 0.14.0 (34k-8d-4: der Kern rechnet dann die Schnelle beim Gleiten, ZG8 a).
    [[nodiscard]] bool bundlos() const { return m_bundlos; }
    [[nodiscard]] const std::vector<Abschnitt>& abschnitte() const { return m_abschnitte; }
    /// So viele Abschnitte haben bei `t` begonnen (0 = noch der Kopf).
    [[nodiscard]] std::size_t begonnen(std::int64_t t) const;
    /// Wie weit ein Slide bei `t` ist (0 … 1); nur gueltig zwischen `start` und `ankunft`.
    [[nodiscard]] static double anteil(const Abschnitt& ab, std::int64_t t);
    /// Die gegriffene Tonhoehe bei `t`, ohne Biegung.
    [[nodiscard]] double tonBei(std::int64_t t) const;
    /// Die Biegung bei `t`, in Halbtoenen.
    [[nodiscard]] double biegungBei(std::int64_t t) const;
    /// Was die Spuren bei `t` zur Tonhoehe geben, in Halbtoenen.
    [[nodiscard]] double spurBei(std::int64_t t) const;
    /// Fuehrt der Weg das Vibrato (die Spur Vibrato traegt Punkte)?
    [[nodiscard]] bool fuehrtVibrato() const { return !m_spurVibrato.empty(); }
    [[nodiscard]] bool hatSpuren() const { return !m_spurTon.empty() || !m_spurVibrato.empty(); }
    /// Das Verhaeltnis der klingenden Frequenz bei `t` zu der am Anschlag (ohne Biegung am Anschlag gerechnet: ein Pre-bend
    /// beginnt hoeher).
    [[nodiscard]] double verhaeltnis(std::int64_t t) const;
    /// Die ganze Hoehe bei `t` gegen den Kopf, in Halbtoenen: Hand, Biegung und Spuren (seit 34k-8c, fuer den Kern).
    [[nodiscard]] double halbtoeneBei(std::int64_t t) const { return tonBei(t) + biegungBei(t) + spurBei(t) - m_kopf; }
    /// Das groesste und das kleinste Verhaeltnis, das vorkommt.
    [[nodiscard]] double hoechstes() const;
    [[nodiscard]] double tiefstes() const;
    /// Bleibt die Hoehe ueber den ganzen Ton beim Kopf (keine Wechsel, keine Biegung, keine Spuren)?
    [[nodiscard]] bool fest() const { return m_abschnitte.empty() && m_biegung.empty() && !hatSpuren(); }
    /// Von `von` nach `nach` bei `w` (0 … 1) des Wegs: mit Buenden stufig, ohne glatt.
    [[nodiscard]] double gleite(int von, int nach, double w) const;

private:
    /// Linear zwischen den Punkten; vor dem ersten der erste, nach dem letzten der letzte; an zwei Punkten derselben Stelle gilt
    /// der spaetere. Ohne Punkte 0.
    [[nodiscard]] static double linear(const std::vector<std::pair<std::int64_t, double>>& punkte, std::int64_t t);

    bool m_bundlos = false;
    double m_kopf = 60.0;
    std::vector<Abschnitt> m_abschnitte;
    std::vector<std::pair<std::int64_t, double>> m_biegung;
    std::vector<std::pair<std::int64_t, double>> m_spurTon;
    std::vector<std::pair<std::int64_t, double>> m_spurVibrato;
    double m_vibratoSchritt = 0.0;
    double m_vibratoEinsatz = 1.0;
};

}  // namespace lumi::kern
