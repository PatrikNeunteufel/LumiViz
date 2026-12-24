/**
 * @file Deluxe.cpp
 * @brief Loop: welche Instrumente *Deluxe* sind (Deluxe.hpp)
 */
#include "loop/Deluxe.hpp"

#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"

#include <algorithm>

namespace lumi::loop
{

namespace
{
QString alsQString(std::string_view s)
{
    return QString::fromUtf8(s.data(), static_cast<qsizetype>(s.size()));
}
}  // namespace

const std::vector<DeluxeVerfahren>& deluxeVerfahren()
{
    static const std::vector<DeluxeVerfahren> verfahren = {
        {alsQString(core_models::hammer::kCoreName),
         QStringLiteral("Every note is computed from a physical model: a felt hammer strikes the strings of the key, and "
                        "their force goes through the soundboard"),
         QStringLiteral("The strings and the ringing of the soundboard are computed for each key, length and strength of "
                        "a note")},
        // DX1 a (S302): die gezupfte Saite mit Koerper — Harfe, Laute, Oud, Gitarren und Cembalo brauchen mehr Zeit als der
        // Fluegel (Pegelfall LP3 a: 34–140 s gegen 30 s)
        {alsQString(core_models::pluck::kCoreName),
         QStringLiteral("Every note is computed from a physical model: the plucked string, the string course and the "
                        "other strings ringing along, and their force goes through the body"),
         QStringLiteral("The strings and the ringing of the body are computed for each note, string and strength")},
    };
    return verfahren;
}

const DeluxeVerfahren* deluxeVon(const Instrument& instrument)
{
    const std::vector<DeluxeVerfahren>& verfahren = deluxeVerfahren();
    for (const Schicht& schicht : instrument.schichten)
    {
        if (!schicht.an || !istKernSchicht(schicht) || schicht.koerper.isEmpty()) continue;
        const auto treffer = std::find_if(verfahren.begin(), verfahren.end(),
                                          [&schicht](const DeluxeVerfahren& v) { return v.kern == schicht.kernName; });
        if (treffer != verfahren.end()) return &*treffer;
    }
    return nullptr;
}

QString deluxeTitel()
{
    return QStringLiteral("Deluxe");
}

QString deluxeHinweis(const DeluxeVerfahren& verfahren)
{
    return QStringLiteral("%1. %2, so a loop takes longer to start; tones already computed play at once.")
        .arg(verfahren.was, verfahren.zeit);
}

}  // namespace lumi::loop
