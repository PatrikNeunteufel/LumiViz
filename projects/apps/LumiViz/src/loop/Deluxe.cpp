/**
 * @file Deluxe.cpp
 * @brief Loop: which instruments are *Deluxe* (Deluxe.hpp)
 */
#include "loop/Deluxe.hpp"

#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "core/Language.hpp"

#include <algorithm>
#include <QCoreApplication>

using lumi::core::language::trTable;

namespace lumi::loop
{

namespace
{
QString asQString(std::string_view s)
{
    return QString::fromUtf8(s.data(), static_cast<qsizetype>(s.size()));
}
}  // namespace

const std::vector<DeluxeMethod>& deluxeMethods()
{
    static const std::vector<DeluxeMethod> method = {
        {asQString(core_models::hammer::kCoreName),
         QStringLiteral("Every note is computed from a physical model: a felt hammer strikes the strings of the key, and "
                        "their force goes through the soundboard"),
         QStringLiteral("The strings and the ringing of the soundboard are computed for each key, length and strength of "
                        "a note")},
        // DX1 a (S302): the plucked string with a body — harp, lute, oud, guitars and harpsichord need more time than the
        // grand piano (level case LP3 a: 34–140 s against 30 s)
        {asQString(core_models::pluck::kCoreName),
         QStringLiteral("Every note is computed from a physical model: the plucked string, the string course and the "
                        "other strings ringing along, and their force goes through the body"),
         QStringLiteral("The strings and the ringing of the body are computed for each note, string and strength")},
    };
    return method;
}

const DeluxeMethod* deluxeOf(const Instrument& instrument)
{
    const std::vector<DeluxeMethod>& method = deluxeMethods();
    for (const Layer& layer : instrument.layers)
    {
        if (!layer.on || !isCoreLayer(layer) || layer.bodyRef.isEmpty()) continue;
        const auto matches = std::find_if(method.begin(), method.end(),
                                          [&layer](const DeluxeMethod& v) { return v.core == layer.coreName; });
        if (matches != method.end()) return &*matches;
    }
    return nullptr;
}

QString deluxeTitle()
{
    return QStringLiteral("Deluxe");
}

QString deluxeHint(const DeluxeMethod& method)
{
    return QCoreApplication::translate("lumi::loop", "%1. %2, so a loop takes longer to start; tones already computed play at once.")
        .arg(trTable(method.what), trTable(method.time));
}

}  // namespace lumi::loop
