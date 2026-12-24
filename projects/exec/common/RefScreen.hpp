/**
 ****************************************************************************************
 * @file   RefScreen.hpp
 * @brief  Fixed screen for reference runs — `LUMIVIZ_REF_BILDSCHIRM`
 *         (MilkdropRef, MilkdropStandalone, AvsStandalone; AvsRef only
 *         reads it — it renders without a window)
 *
 * @author Patrik Neunteufel
 * @date   September 2026 (Session 81)
 * @version 1.0.0
 *
 * @details
 * Without a setting, Windows (`CW_USEDEFAULT`) or Qt puts the windows of the
 * reference runs just anywhere — usually on the working screen. With the
 * environment variable both sides land at the top left of the work area of ONE
 * fixed monitor. Applies to all four reference tools: MilkdropRef,
 * MilkdropStandalone and AvsStandalone place their window; AvsRef has
 * none (memory framebuffer) and, if the variable is set, only reports that
 * it has no effect there — it does NOT include this header (it builds with
 * the MSVC default C++14, and there is a C++17 inline variable here):
 *
 * - `LUMIVIZ_REF_BILDSCHIRM=DISPLAY2` — device name, as shown by Windows as a
 *   digit under Settings → System → Display → "Identify"
 *   (also `\\.\DISPLAY2`, case does not matter). Preferred: stays
 *   the same if the arrangement of the monitors changes.
 * - `LUMIVIZ_REF_BILDSCHIRM=1` — fallback: index (0-based) in the
 *   enumeration order of `EnumDisplayMonitors`.
 *
 * Not set or empty → behaviour as before. Set, but no monitor
 * matches → warning with the list of present monitors, the window stays at the
 * default place (a run never fails because of placement).
 *
 * The placement only changes WHERE the window is — not its size and
 * not the image: both tools render into buffers of fixed size (`--size`).
 *
 * Deliberately **without Qt and without C++20** (like SynthAudio.hpp): `tools/MilkdropRef`
 * is a 32-bit D3D9 host outside the CMakeCraft solution. The standalone
 * only takes the monitor rectangle from here and looks up the matching
 * `QScreen` itself (Qt keeps the top left corner in high-DPI mapping).
 ****************************************************************************************
 */

#pragma once

#ifdef _WIN32

// Otherwise min/max macros over std::max in the Qt standalone (MilkdropRef
// includes windows.h beforehand anyway and writes `(std::max)`)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace lumi::tool
{

/// Name of the environment variable (one place for the tools and the docs;
/// only copy as a literal: tools/AvsRef/src/avsref_main.cpp, C++14)
inline constexpr const char* kRefScreenVar = "LUMIVIZ_REF_BILDSCHIRM";

/// A monitor as delivered by `EnumDisplayMonitors`
struct RefMonitor
{
    std::string name;  ///< Device name without `\\.\`, e.g. "DISPLAY2"
    RECT monitor{};    ///< whole monitor (virtual desktop coordinates)
    RECT workArea{};     ///< Work area (without the taskbar)
    bool primary = false;
};

namespace detail
{
inline BOOL CALLBACK collectRefMonitor(HMONITOR mon, HDC, LPRECT, LPARAM target)
{
    MONITORINFOEXA info;
    ZeroMemory(&info, sizeof(info));
    info.cbSize = sizeof(info);
    if (GetMonitorInfoA(mon, &info))
    {
        RefMonitor m;
        m.name = info.szDevice;
        if (m.name.rfind("\\\\.\\", 0) == 0) m.name.erase(0, 4);
        m.monitor = info.rcMonitor;
        m.workArea = info.rcWork;
        m.primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
        reinterpret_cast<std::vector<RefMonitor>*>(target)->push_back(m);
    }
    return TRUE;
}

inline std::string refUpper(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s.rfind("\\\\.\\", 0) == 0) s.erase(0, 4);
    return s;
}
}  // namespace detail

/// All monitors in enumeration order
inline std::vector<RefMonitor> refMonitors()
{
    std::vector<RefMonitor> list;
    EnumDisplayMonitors(nullptr, nullptr, detail::collectRefMonitor,
                        reinterpret_cast<LPARAM>(&list));
    return list;
}

/**
 * @brief Look up the monitor according to `LUMIVIZ_REF_BILDSCHIRM`
 * @param[out] matchedMonitor the selected monitor
 * @param tool prefix for the console message, e.g. "[MilkdropRef]"
 * @return true if the variable is set AND a monitor matches
 */
inline bool findRefScreen(RefMonitor& matchedMonitor, const char* tool)
{
    const char* raw = std::getenv(kRefScreenVar);
    if (raw == nullptr || *raw == '\0') return false;

    const std::string request = detail::refUpper(raw);
    const std::vector<RefMonitor> list = refMonitors();
    for (const RefMonitor& m : list)
        if (detail::refUpper(m.name) == request)
        {
            matchedMonitor = m;
            std::printf("%s Bildschirm %s (%s=%s)\n", tool, m.name.c_str(),
                        kRefScreenVar, raw);
            return true;
        }
    // Fallback index — only if the value consists entirely of digits
    char* end = nullptr;
    const long idx = std::strtol(raw, &end, 10);
    if (end != raw && *end == '\0' && idx >= 0 && idx < static_cast<long>(list.size()))
    {
        matchedMonitor = list[static_cast<size_t>(idx)];
        std::printf("%s Bildschirm %s (%s=%s, Index)\n", tool, matchedMonitor.name.c_str(),
                    kRefScreenVar, raw);
        return true;
    }
    std::fprintf(stderr, "%s WARNUNG: %s=%s passt auf keinen Monitor — Standardort. "
                         "Vorhanden:\n", tool, kRefScreenVar, raw);
    for (size_t i = 0; i < list.size(); ++i)
        std::fprintf(stderr, "  [%d] %s%s\n", static_cast<int>(i), list[i].name.c_str(),
                     list[i].primary ? " (primaer)" : "");
    return false;
}

}  // namespace lumi::tool

#endif  // _WIN32
