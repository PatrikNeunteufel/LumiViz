/**
 * @file Autotune.hpp
 * @brief Loop: compute the Autotune lane of a wave pattern — correction from target notes and
 *        measured pitch, *Detect notes* (docs/audio/Loop_Konzept.md §4p; Patrik's decisions
 *        WV4 a, WV9 a, stage 15i)
 *
 * **Correction:** per frame of the pitch contour (pYIN, `loop/PYin`) in a section, the
 * difference from the sung tone to the target tone in semitones, times *Strength*. A silent frame
 * in the section holds the last value, outside it is 0. The value follows this with *Speed*: after
 * *Speed* 95 % of the way is done (one pole, τ = Speed / 3; set by Claude); Speed 0 jumps
 * — the well-known hard timbre (WV9 a). Outside the sections the correction fades away with the
 * Speed of the last section. The Pitch lane is added during computation (`WaveSound`).
 *
 * ***Detect notes*:** per sung frame the nearest tone of the key; a tone stays until another one
 * is nearer by more than 0.3 semitones (hysteresis, against vibrato at the boundary); a
 * silent gap of up to 60 ms belongs to the note, a longer one ends it; notes below 80 ms are
 * dropped (all set by Claude). Also whether the measurement sees **a voice** — then the
 * wave editor suggests *Voice* (WV6 a).
 *
 * Plain C++ without Qt; times in seconds of the file.
 */
#pragma once

#include "loop/PYin.hpp"
#include "loop/WavePattern.hpp"

#include <vector>

namespace lumi::loop
{

/// The hysteresis, the shortest gap and the shortest note of *Detect notes* (set by Claude).
inline constexpr double kNoteHysteresis = 0.3;
inline constexpr double kNoteGapS = 0.06;
inline constexpr double kNoteMinS = 0.08;

/// MIDI number with fraction for a frequency (A4 = 69 = 440 Hz).
[[nodiscard]] double midiFromHz(double hz);
/// Does the tone (MIDI) belong to the key?
[[nodiscard]] bool inKey(int tone, int rootNote, Scale scale);
/// The tone of the key that is nearest to `midi`.
[[nodiscard]] int nearestTone(double midi, int rootNote, Scale scale);

/// The correction in semitones per frame of the contour (`contour.hz.size()` values).
[[nodiscard]] std::vector<double> autotuneCorrection(const std::vector<AutotuneSection>& sections,
                                                    const PitchContour& contour);
/// The correction at second `seconds` of the file: linear between the frames, 0 outside.
[[nodiscard]] double autotuneAt(const std::vector<double>& correction, const PitchContour& contour, double seconds);

/// What *Detect notes* finds.
struct NoteDetection
{
    std::vector<AutotuneSection> sections;  ///< with Strength and Speed of the default
    bool singleVoice = false;  ///< at least 30 % sung, the sum of the candidates in the median ≥ 0.6
};

/// Notes between the seconds `from` and `to` of the file by key and defaults of `autotune`.
[[nodiscard]] NoteDetection detectNotes(const PitchContour& contour, const Autotune& autotune, double from, double to);

/// Replace the sections between `from` and `to` with `newOnes`: what lies entirely inside goes; what
/// reaches in is cut off at the boundary. Then sanitized (`sanitizeAutotune`).
void replaceSections(Autotune& autotune, const std::vector<AutotuneSection>& newOnes, double from, double to);

/// Split a section at `seconds` into two (*Ctrl+click*); false = there is none there, or too
/// close to the edge (below `kNoteMinS / 2`).
bool splitSection(Autotune& autotune, double seconds);
/// Join section `i` with the following one (target tone, Strength, Speed of the first); false = there is
/// no following one.
bool joinSections(Autotune& autotune, std::size_t i);

}  // namespace lumi::loop
