/**
 * @file SettingNames.cpp
 * @brief Keys of the settings that have a new name, see SettingNames.hpp
 */

#include "core/SettingNames.hpp"

#include <QLatin1String>
#include <QSettings>

namespace
{
struct Renamed
{
    const char* old;
    const char* now;
};
constexpr Renamed kRenamed[] = {
    {"kamera/aufnahmeDauer", "camera/recordingDuration"},
    {"milkdrop/pufferAusblendSek", "milkdrop/bufferFadeSec"},
    {"milkdrop/pufferFadingProzent", "milkdrop/bufferFadingPercent"},
    {"milkdrop/pufferWechsel", "milkdrop/bufferChange"},
    {"milkdrop/sichtBlende", "milkdrop/viewBlend"},
};
}  // namespace

namespace lumi::core
{

QString currentSettingName(const QString& key)
{
    for (const Renamed& r : kRenamed)
        if (key == QLatin1String(r.old)) return QLatin1String(r.now);
    return key;
}

int renameOldSettings(QSettings& settings)
{
    int taken = 0;
    for (const Renamed& r : kRenamed)
    {
        const QString old = QLatin1String(r.old);
        const QString now = QLatin1String(r.now);
        if (!settings.contains(old)) continue;
        if (!settings.contains(now))
        {
            settings.setValue(now, settings.value(old));
            ++taken;
        }
        settings.remove(old);
    }
    return taken;
}

}  // namespace lumi::core
