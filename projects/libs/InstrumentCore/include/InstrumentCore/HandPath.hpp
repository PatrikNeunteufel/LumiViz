/**
 * @file HandPath.hpp
 * @brief InstrumentCore: the path of the fretting hand over a tone — legato, slide, bend, vibrato
 *        (Instrumente_IC_Konzept.md ZG3 b, 34k-8c; until library 0.12.0 in the app, `loop/Instrument.cpp`, stages 25c,
 *        28c-1b)
 *
 * Per sample the fretted pitch of the hand and what comes on top of it, in semitones:
 *
 * - Up to a change the previous pitch; a **legato** jumps at the frame of the target note; a **slide** glides
 *   `msPerSemitone` per semitone (S-L10 a, within `kGlideMsMin` … `kGlideMsMax`) and ends at the frame of the target
 *   note, at the earliest from the previous change on — stepped with frets (per fret `kFretHold` hold, the rest
 *   transition, S-L9 a), smooth without frets; linear in cents.
 * - The **bend** linear between its points, in semitones.
 * - The **lanes**: a pitch in semitones (the Pitch lane, already capped to its limits) and the depth of a vibrato in
 *   cents with rate and onset (SF4 a, SK10 a).
 *
 * The string layer and *Follow string* of the app and the core `pluckedString` compute with the same path (ZG3 b); the
 * app converts its milliseconds to frames with `std::llround(ms · rate / 1000)`, as before the move — identical bit for
 * bit.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneJob.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::core_models
{

/// *Slide time* (S-L10 a): the limits, ms per semitone.
inline constexpr double kGlideMsMin = 5.0;
inline constexpr double kGlideMsMax = 60.0;

/// A change of the hand: at frame `arrival` it is at `tone` (MIDI); with `glides` it glides there (slide), otherwise
/// it jumps (legato).
struct HandChange
{
    Frames arrival = 0;
    int tone = 60;
    bool glides = false;

    [[nodiscard]] bool operator==(const HandChange&) const = default;
};

/// The path of the hand (see header).
class HandPath
{
public:
    /// A section: from `start` on the hand glides (for legato = `arrival`), at `arrival` it is there.
    struct Section
    {
        std::int64_t start = 0;
        std::int64_t arrival = 0;
        int from = 60;
        int to = 60;
        bool glides = false;
    };
    /// The share of a fret step that a stepped slide holds on the fret (S-L9 a: 1 − 0.57 from the measurement).
    static constexpr double kFretHold = 0.43;

    HandPath() = default;
    /// `headTone` is the pitch at the onset; the changes in their order (an arrival before the previous change is pulled
    /// onto it); `bend` frame and semitones per point; `rate` and `msPerSemitone` for the duration of a slide.
    HandPath(double rate, int headTone, const std::vector<HandChange>& changes, std::vector<std::pair<std::int64_t, double>> bend,
            bool fretless, double msPerSemitone);

    /// The lanes: `pitch` frame and semitones per point (capped), `vibratoCent` frame and depth in cents per point (below 0
    /// counts as 0), the vibrato with `vibratoHz` and the onset `onsetMs` (until then the depth grows linearly).
    void setLanes(double rate, std::vector<std::pair<std::int64_t, double>> pitch, const std::vector<std::pair<std::int64_t, double>>& vibratoCent,
                     double vibratoHz, double onsetMs);

    [[nodiscard]] double headPitch() const { return m_headPitch; }
    /// Does a slide glide smoothly (without frets)? Since 0.14.0 (34k-8d-4: the core then computes the velocity while
    /// gliding, ZG8 a).
    [[nodiscard]] bool fretless() const { return m_fretless; }
    [[nodiscard]] const std::vector<Section>& sections() const { return m_sections; }
    /// This many sections have started at `t` (0 = still the head).
    [[nodiscard]] std::size_t begun(std::int64_t t) const;
    /// How far a slide has got at `t` (0 … 1); valid only between `start` and `arrival`.
    [[nodiscard]] static double share(const Section& from, std::int64_t t);
    /// The fretted pitch at `t`, without bend.
    [[nodiscard]] double toneAt(std::int64_t t) const;
    /// The bend at `t`, in semitones.
    [[nodiscard]] double bendAt(std::int64_t t) const;
    /// What the lanes add to the pitch at `t`, in semitones.
    [[nodiscard]] double laneAt(std::int64_t t) const;
    /// Does the path carry the vibrato (the Vibrato lane has points)?
    [[nodiscard]] bool drivesVibrato() const { return !m_vibratoLane.empty(); }
    [[nodiscard]] bool hasLanes() const { return !m_pitchLane.empty() || !m_vibratoLane.empty(); }
    /// The ratio of the sounding frequency at `t` to that at the onset (computed without bend at the onset: a pre-bend
    /// starts higher).
    [[nodiscard]] double ratio(std::int64_t t) const;
    /// The whole pitch at `t` against the head, in semitones: hand, bend and lanes (since 34k-8c, for the core).
    [[nodiscard]] double semitonesAt(std::int64_t t) const { return toneAt(t) + bendAt(t) + laneAt(t) - m_headPitch; }
    /// The largest and the smallest ratio that occurs.
    [[nodiscard]] double highest() const;
    [[nodiscard]] double lowest() const;
    /// Does the pitch stay at the head over the whole tone (no changes, no bend, no lanes)?
    [[nodiscard]] bool isFixed() const { return m_sections.empty() && m_bend.empty() && !hasLanes(); }
    /// From `from` to `to` at `w` (0 … 1) of the way: stepped with frets, smooth without.
    [[nodiscard]] double glide(int from, int to, double w) const;

private:
    /// Linear between the points; before the first the first, after the last the last; of two points at the same position
    /// the later one applies. 0 without points.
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

}  // namespace lumi::core_models
