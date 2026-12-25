/**
 ****************************************************************************************
 * @file   AppInfo.hpp
 * @brief  Name and version of the application — the ONLY source in the code (S73)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * Both values come from `Solution.json` (`apps[0].name` / `apps[0].version`).
 * The root `CMakeLists.txt` reads them from there and passes them in as
 * `LUMI_APP_NAME` / `LUMI_APP_VERSION`.
 *
 * **Do not write them anywhere else.** Until S73 they existed three times: in
 * `Solution.json`, hard-coded in `Application.cpp` and as the literal `"Version 0.1.0"`
 * in the About dialog. Two of them were never kept up to date — the About dialog
 * permanently showed a version that did not exist.
 *
 * The fallback values below only apply if someone compiles these files without the
 * root `CMakeLists.txt` (in a foreign build, for instance). They are deliberately
 * recognizable as such, so that a wrong value stands out instead of looking
 * plausible.
 ****************************************************************************************
 */

#pragma once

#include <QString>

#ifndef LUMI_APP_NAME
#define LUMI_APP_NAME "LumiViz (Name nicht aus Solution.json)"
#endif

#ifndef LUMI_APP_VERSION
#define LUMI_APP_VERSION "0.0.0-unbekannt"
#endif

namespace lumi
{

/// Application name, e.g. "LumiViz".
[[nodiscard]] inline QString appName()
{
    return QStringLiteral(LUMI_APP_NAME);
}

/// Version without prefix, e.g. "0.2.0".
[[nodiscard]] inline QString appVersion()
{
    return QStringLiteral(LUMI_APP_VERSION);
}

/// Ready for display, e.g. "LumiViz 0.2.0".
[[nodiscard]] inline QString appNameAndVersion()
{
    return appName() + QLatin1Char(' ') + appVersion();
}

}  // namespace lumi
