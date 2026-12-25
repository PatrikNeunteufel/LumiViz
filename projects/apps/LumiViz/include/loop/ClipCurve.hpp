/**
 * @file ClipCurve.hpp
 * @brief Loop: the curves on the clip that an overlay of the bar ruler edits
 *        (stage 28g; docs/audio/Spielweisen_Konzept.md, Patrik's decisions S280 Ü1 a, Ü2 a)
 *
 * A curve on the clip is a line of `LanePoint` in bars from the start of the clip, with
 * a default that applies as long as it has no points. The bar ruler edits every curve in
 * the same way — draw, grab, undo, *Clear* —, in an **overlay** that a key (without a
 * modifier) switches on and off. Today there is only the expression (`LoopClip::expression`).
 * Later curves (parameters of effects and plugins in the node editor) come as further
 * entries: the id must then also be able to carry "node / parameter", therefore it is a
 * text and the access a function, not a field.
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/TimeLane.hpp"

#include <QString>

#include <functional>
#include <vector>

namespace lumi::loop
{

/// A curve on the clip, the way an overlay edits it.
struct ClipCurve
{
    QString id;        ///< fixed and unique, for example "expression"
    QString name;           ///< for button, hint and undo, for example "Expression"
    int key = 0;          ///< `Qt::Key`, without a modifier (Ü2 a)
    double minimum = 0.0;   ///< at the bottom of the clip
    double maximum = 1.0;   ///< at the top of the clip
    double defaultValue = 1.0;   ///< the value without points (and before the first one)
    /// The points of this curve on the clip, for reading and for changing.
    std::function<const std::vector<LanePoint>&(const LoopClip&)> read;
    std::function<std::vector<LanePoint>&(LoopClip&)> change;
    /// A value as the hint names it: "−12.0 dB", "silent".
    std::function<QString(double)> valueText;

    /// The value as a share of the range (0 bottom, 1 top) and back.
    [[nodiscard]] double share(double value) const
    {
        return maximum > minimum ? (value - minimum) / (maximum - minimum) : 0.0;
    }
    [[nodiscard]] double valueFromShare(double share) const { return minimum + share * (maximum - minimum); }
};

/// All curves on the clip, in the order of the buttons; today only the expression.
[[nodiscard]] const std::vector<ClipCurve>& clipCurves();
/// The curve with this id; nullptr = none.
[[nodiscard]] const ClipCurve* clipCurve(const QString& id);
/// The id of the expression.
[[nodiscard]] QString expressionId();

/// Is the expression of the clip 0 over its whole length — it does not sound (finding S280)?
/// `bars` is the length of the clip with all repeats. Never without points.
[[nodiscard]] bool silentOverWholeLength(const LoopClip& clip, double bars);

}  // namespace lumi::loop
