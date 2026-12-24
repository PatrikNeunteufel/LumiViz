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

#include "InstrumentCore/ToneJob.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::core_models
{

/// *Slide time* (S-L10 a): die Grenzen, ms je Halbton.
inline constexpr double kGlideMsMin = 5.0;
inline constexpr double kGlideMsMax = 60.0;

/// Ein Wechsel der Hand: am Frame `ankunft` ist sie auf `ton` (MIDI); mit `gleitet` gleitet sie dorthin (Slide), sonst
/// springt sie (Legato).
struct HandChange
{
    Frames arrival = 0;
    int tone = 60;
    bool glides = false;

    [[nodiscard]] bool operator==(const HandChange&) const = default;
};

/// Der Weg der Hand (siehe Kopf).
class HandPath
{
public:
    /// Ein Abschnitt: ab `start` gleitet die Hand (beim Legato = `ankunft`), bei `ankunft` ist sie dort.
    struct Section
    {
        std::int64_t start = 0;
        std::int64_t arrival = 0;
        int from = 60;
        int to = 60;
        bool glides = false;
    };
    /// Der Anteil eines Bundschritts, den ein stufiger Slide auf dem Bund haelt (S-L9 a: 1 − 0,57 aus der Messung).
    static constexpr double kFretHold = 0.43;

    HandPath() = default;
    /// `kopfTon` ist die Hoehe am Anschlag; die Wechsel in ihrer Reihenfolge (eine Ankunft vor dem vorigen Wechsel wird auf ihn
    /// gezogen); `biegung` je Punkt Frame und Halbtoene; `rate` und `msJeHalbton` fuer die Dauer eines Slide.
    HandPath(double rate, int headTone, const std::vector<HandChange>& changes, std::vector<std::pair<std::int64_t, double>> bend,
            bool fretless, double msPerSemitone);

    /// Die Spuren: `tonhoehe` je Punkt Frame und Halbtoene (gekappt), `vibratoCent` je Punkt Frame und Tiefe in Cent (unter 0
    /// zaehlt als 0), das Vibrato mit `vibratoHz` und dem Einsatz `einsatzMs` (die Tiefe waechst bis dahin linear).
    void setLanes(double rate, std::vector<std::pair<std::int64_t, double>> pitch, const std::vector<std::pair<std::int64_t, double>>& vibratoCent,
                     double vibratoHz, double onsetMs);

    [[nodiscard]] double headPitch() const { return m_headPitch; }
    /// Gleitet ein Slide glatt (ohne Buende)? Seit 0.14.0 (34k-8d-4: der Kern rechnet dann die Schnelle beim Gleiten, ZG8 a).
    [[nodiscard]] bool fretless() const { return m_fretless; }
    [[nodiscard]] const std::vector<Section>& sections() const { return m_sections; }
    /// So viele Abschnitte haben bei `t` begonnen (0 = noch der Kopf).
    [[nodiscard]] std::size_t begun(std::int64_t t) const;
    /// Wie weit ein Slide bei `t` ist (0 … 1); nur gueltig zwischen `start` und `ankunft`.
    [[nodiscard]] static double share(const Section& ab, std::int64_t t);
    /// Die gegriffene Tonhoehe bei `t`, ohne Biegung.
    [[nodiscard]] double toneAt(std::int64_t t) const;
    /// Die Biegung bei `t`, in Halbtoenen.
    [[nodiscard]] double bendAt(std::int64_t t) const;
    /// Was die Spuren bei `t` zur Tonhoehe geben, in Halbtoenen.
    [[nodiscard]] double laneAt(std::int64_t t) const;
    /// Fuehrt der Weg das Vibrato (die Spur Vibrato traegt Punkte)?
    [[nodiscard]] bool drivesVibrato() const { return !m_vibratoLane.empty(); }
    [[nodiscard]] bool hasLanes() const { return !m_pitchLane.empty() || !m_vibratoLane.empty(); }
    /// Das Verhaeltnis der klingenden Frequenz bei `t` zu der am Anschlag (ohne Biegung am Anschlag gerechnet: ein Pre-bend
    /// beginnt hoeher).
    [[nodiscard]] double ratio(std::int64_t t) const;
    /// Die ganze Hoehe bei `t` gegen den Kopf, in Halbtoenen: Hand, Biegung und Spuren (seit 34k-8c, fuer den Kern).
    [[nodiscard]] double semitonesAt(std::int64_t t) const { return toneAt(t) + bendAt(t) + laneAt(t) - m_headPitch; }
    /// Das groesste und das kleinste Verhaeltnis, das vorkommt.
    [[nodiscard]] double highest() const;
    [[nodiscard]] double lowest() const;
    /// Bleibt die Hoehe ueber den ganzen Ton beim Kopf (keine Wechsel, keine Biegung, keine Spuren)?
    [[nodiscard]] bool isFixed() const { return m_sections.empty() && m_bend.empty() && !hasLanes(); }
    /// Von `von` nach `nach` bei `w` (0 … 1) des Wegs: mit Buenden stufig, ohne glatt.
    [[nodiscard]] double glide(int from, int to, double w) const;

private:
    /// Linear zwischen den Punkten; vor dem ersten der erste, nach dem letzten der letzte; an zwei Punkten derselben Stelle gilt
    /// der spaetere. Ohne Punkte 0.
    [[nodiscard]] static double linear(const std::vector<std::pair<std::int64_t, double>>& points, std::int64_t t);

    bool m_fretless = false;
    double m_headPitch = 60.0;
    std::vector<Section> m_sections;
    std::vector<std::pair<std::int64_t, double>> m_bend;
    std::vector<std::pair<std::int64_t, double>> m_pitchLane;
    std::vector<std::pair<std::int64_t, double>> m_vibratoLane;
    double m_vibratoStep = 0.0;
    double m_vibratoOnset = 1.0;
};

}  // namespace lumi::kern
