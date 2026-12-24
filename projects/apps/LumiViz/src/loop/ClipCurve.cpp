/**
 * @file ClipKurve.cpp
 * @brief Loop: die Kurven am Clip (Stufe 28g, Ü1 a, Ü2 a)
 */
#include "loop/ClipCurve.hpp"

#include <QCoreApplication>
#include <qnamespace.h>

#include <algorithm>

namespace lumi::loop
{

QString kennungExpression()
{
    return QStringLiteral("expression");
}

const std::vector<ClipKurve>& clipKurven()
{
    static const std::vector<ClipKurve> kurven = [] {
        ClipKurve expression;
        expression.kennung = kennungExpression();
        expression.name = QCoreApplication::translate("lumi::loop::Taktachse", "Expression");
        expression.taste = Qt::Key_E;
        expression.minimum = 0.0;
        expression.maximum = 1.0;
        expression.vorgabe = 1.0;
        expression.lies = [](const LoopClip& clip) -> const std::vector<SpurPunkt>& { return clip.expression; };
        expression.aendere = [](LoopClip& clip) -> std::vector<SpurPunkt>& { return clip.expression; };
        expression.wertText = [](double wert) {
            return wert <= 0.0 ? QCoreApplication::translate("lumi::loop::Taktachse", "silent")
                               : QCoreApplication::translate("lumi::loop::Taktachse", "%1 dB")
                                     .arg(expressionDb(wert), 0, 'f', 1);
        };
        return std::vector<ClipKurve>{expression};
    }();
    return kurven;
}

const ClipKurve* clipKurve(const QString& kennung)
{
    const auto& kurven = clipKurven();
    const auto treffer = std::find_if(kurven.begin(), kurven.end(), [&](const ClipKurve& k) { return k.kennung == kennung; });
    return treffer != kurven.end() ? &*treffer : nullptr;
}

bool stillAufGanzerLaenge(const LoopClip& clip, double takte)
{
    const std::vector<SpurPunkt>& punkte = clip.expression;
    if (punkte.empty()) return false;
    // die Linie ist stueckweise linear: still ist sie, wenn sie an beiden Enden und an jedem
    // Punkt dazwischen 0 ist (ein Sprung sind zwei Punkte an einer Stelle — beide zaehlen)
    if (kurveBei(punkte, 0.0, 1.0) > 0.0 || kurveBei(punkte, takte, 1.0) > 0.0) return false;
    return std::all_of(punkte.begin(), punkte.end(),
                       [takte](const SpurPunkt& p) { return p.stelle <= 0.0 || p.stelle >= takte || p.wert <= 0.0; });
}

}  // namespace lumi::loop
