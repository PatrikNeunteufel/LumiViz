/**
 * @file ClipCurve.cpp
 * @brief Loop: the curves on the clip (stage 28g, Ü1 a, Ü2 a)
 */
#include "loop/ClipCurve.hpp"

#include <QCoreApplication>
#include <qnamespace.h>

#include <algorithm>

namespace lumi::loop
{

QString expressionId()
{
    return QStringLiteral("expression");
}

const std::vector<ClipCurve>& clipCurves()
{
    static const std::vector<ClipCurve> curves = [] {
        ClipCurve expression;
        expression.id = expressionId();
        expression.name = QCoreApplication::translate("lumi::loop::BarRuler", "Expression");
        expression.key = Qt::Key_E;
        expression.minimum = 0.0;
        expression.maximum = 1.0;
        expression.defaultValue = 1.0;
        expression.read = [](const LoopClip& clip) -> const std::vector<LanePoint>& { return clip.expression; };
        expression.change = [](LoopClip& clip) -> std::vector<LanePoint>& { return clip.expression; };
        expression.valueText = [](double value) {
            return value <= 0.0 ? QCoreApplication::translate("lumi::loop::BarRuler", "silent")
                               : QCoreApplication::translate("lumi::loop::BarRuler", "%1 dB")
                                     .arg(expressionDb(value), 0, 'f', 1);
        };
        return std::vector<ClipCurve>{expression};
    }();
    return curves;
}

const ClipCurve* clipCurve(const QString& id)
{
    const auto& curves = clipCurves();
    const auto matches = std::find_if(curves.begin(), curves.end(), [&](const ClipCurve& k) { return k.id == id; });
    return matches != curves.end() ? &*matches : nullptr;
}

bool silentOverWholeLength(const LoopClip& clip, double bars)
{
    const std::vector<LanePoint>& points = clip.expression;
    if (points.empty()) return false;
    // the line is piecewise linear: it is silent if it is 0 at both ends and at every
    // point in between (a jump is two points at one position — both count)
    if (curveAt(points, 0.0, 1.0) > 0.0 || curveAt(points, bars, 1.0) > 0.0) return false;
    return std::all_of(points.begin(), points.end(),
                       [bars](const LanePoint& p) { return p.position <= 0.0 || p.position >= bars || p.value <= 0.0; });
}

}  // namespace lumi::loop
