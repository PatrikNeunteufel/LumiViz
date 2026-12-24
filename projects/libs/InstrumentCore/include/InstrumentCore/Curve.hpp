/**
 * @file Curve.hpp
 * @brief InstrumentCore: a quantity as a curve over the key range — nodes (note, value), interpolated in between
 *        by monotone cubics, deviations per note, limits by clamping, evidence level and origin
 *        (IC AUFTRAG_BAU §3; IC lesson L2: curves are set, not values per note)
 *
 * Adopted from IC `rechnung/gemeinsam/Curve.hpp` (`bb7e6d6`); only namespace, this header and the missing
 * `<initializer_list>` changed (Instrumente_IC_Konzept.md IK2-2 a, KN2 a; adoption journal). The parameter table of a core
 * names its curves in this form (IK2-4 a); the `Tastenkurve` of the grand piano (`loop/HammerString.hpp`, Qt JSON)
 * gives way to it in 34d.
 *
 * Modelled on `Tastenkurve` in LumiViz (`loop/HammerString.hpp`, HK1 a; in IC "the original"): between the
 * points, interpolation is monotone cubic in the scale of the quantity (Fritsch–Butland like PCHIP), before the first
 * and after the last point the boundary value applies; a note can carry a deviation that replaces the value of the curve
 * there. The calculation is bit for bit that of the original (checked in the test of the hammer string).
 *
 * Difference from the original: the key range is not fixed to A0 … C8 but given when sanitizing (every class
 * has its range, MIDI 0 … 127); every curve carries its origin (L2, AUFTRAG_BAU §4 item 2: "source with page,
 * calculation with script, or 'open' with default and reason"). Pure C++, no Qt.
 */
#pragma once

#include <initializer_list>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// The largest key range of a curve (MIDI).
inline constexpr int kNoteMin = 0;
inline constexpr int kNoteMax = 127;

/// The scale in which a quantity runs between the nodes.
enum class Scale : int
{
    Linear = 0,
    /// interpolated in ln(value) — only for quantities above zero
    Logarithmic = 1,
};

/// How well a curve is supported by evidence (AUFTRAG_BAU §7: no number without an origin).
enum class EvidenceLevel : int
{
    Source = 0,      ///< from a source with page (looked up in person)
    Calculation = 1,    ///< computed, script or formula in the repo
    Measured = 2,    ///< measured on a recording and set through the model
    Open = 3,       ///< "open": default with a reason, no source
};

/// A value at a note.
struct NoteValue
{
    int note = 60;
    double value = 0.0;

    [[nodiscard]] bool operator==(const NoteValue&) const = default;
};

/// A quantity over the key range: nodes, deviations per note, origin.
struct Curve
{
    std::vector<NoteValue> points;
    /// a note with its own value; empty = the curve everywhere
    std::vector<NoteValue> deviations;
    EvidenceLevel evidenceLevel = EvidenceLevel::Open;
    /// where the values come from: source with page, calculation, or reason for the default
    std::string origin;
    /// the keys of the sources in the register (`asset/loop/instrument_quellen.json`, WZ1 a, IK2-12 a); like the
    /// origin they do not count towards the sound
    std::vector<std::string> sources;

    /// equal means: the same values (the origin does not count towards the sound)
    [[nodiscard]] bool operator==(const Curve& o) const { return points == o.points && deviations == o.deviations; }
};

/// The value at a note: the deviation if the note carries one, otherwise the curve. 0 without nodes. A
/// note outside is treated as the nearest one at the boundary.
[[nodiscard]] double valueAtNote(const Curve& curve, int note, Scale scale);

/// Bring a curve into its limits: notes to `noteMin` … `noteMax`, sorted by note, the first entry per note,
/// values to `from` … `to` (non-finite ones are dropped). If all nodes are missing, `fallback` applies with its
/// evidence level, origin and its sources, sanitized the same way (34g: one table for many instruments, KS1 a).
void sanitizeCurve(Curve& curve, double from, double to, const Curve& fallback, int noteMin = kNoteMin, int noteMax = kNoteMax);

/// A curve from points with an origin.
[[nodiscard]] Curve curveFromPoints(std::initializer_list<NoteValue> points, EvidenceLevel evidenceLevel = EvidenceLevel::Open,
                                    std::string origin = {});

/// A flat curve (one value over the whole range).
[[nodiscard]] Curve constantCurve(double value, EvidenceLevel evidenceLevel, std::string origin, int noteMin = kNoteMin,
                                  int noteMax = kNoteMax);

/// The limits of a quantity with their evidence (like SQ2 a for the grand piano).
struct Limits
{
    double from = 0.0;
    double to = 0.0;
    std::string evidence;
};

/// How a curve is written as text (for reports and `modell.md`): "n:w n:w …".
[[nodiscard]] std::string curveAsText(const Curve& curve);

}  // namespace lumi::core_models
