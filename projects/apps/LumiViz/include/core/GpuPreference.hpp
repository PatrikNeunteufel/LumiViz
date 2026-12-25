/**
 ****************************************************************************************
 * @file   GpuPreference.hpp
 * @brief  Persistent GPU selection via the Windows GpuPreference registration
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The GPU cannot be switched at runtime in OpenGL. The reliable
 * way to get an adjustable preference is the Windows entry per application —
 * the same that the Windows user interface writes under "Graphics settings":
 *
 *   HKCU\Software\Microsoft\DirectX\UserGpuPreferences
 *     Value name = full exe path (native separators)
 *     Data       = "GpuPreference=N;"   N: 0=Automatic, 1=Power saving,
 *                                          2=High performance
 *
 * The entry takes effect at the NEXT process start — so a change needs
 * a restart of the app (SettingsPanel triggers it at once, decision S61).
 * This registration is the ONLY control (SSOT); the former
 * export flags (NvOptimusEnablement among others) have been removed — Windows overrides
 * them anyway as soon as a UserGpuPreferences entry exists.
 *
 * The token logic (parseToken/upsertToken) is pure and testable without a registry;
 * foreign tokens in the value (e.g. "SwapEffectUpgradeEnable=1;") are preserved.
 *
 * @see GpuPreference.md for the module documentation
 ****************************************************************************************
 */

#pragma once

#include <optional>
#include <string>

/**
 * @class GpuPreference
 * @brief Reads and writes the per-application GPU preference of Windows.
 */
class GpuPreference
{
public:
    /**
     * @enum Mode
     * @brief The three Windows preference levels (numeric values = registry values).
     */
    enum class Mode
    {
        Automatic       = 0,  ///< Windows decides
        PowerSaving     = 1,  ///< prefer the integrated GPU
        HighPerformance = 2   ///< prefer the dedicated GPU
    };

    // =========================================================================
    // Token logic (pure — testable without a registry)
    // =========================================================================

    /**
     * @brief Reads the GpuPreference token from a registry data value.
     *
     * @param value Data value, e.g. "GpuPreference=2;" or with foreign tokens
     * @return Mode, or nullopt if there is no token (or an unknown one)
     */
    [[nodiscard]] static std::optional<Mode> parseToken(const std::string& value);

    /**
     * @brief Sets or replaces the GpuPreference token in a data value.
     *
     * Foreign tokens stay unchanged at their position; if the token is missing,
     * it is appended. The result always ends with ';'.
     *
     * @param value previous data value (may be empty)
     * @param mode  requested mode
     * @return new data value
     */
    [[nodiscard]] static std::string upsertToken(const std::string& value, Mode mode);

    /** @brief Readable name of a mode (for the log). */
    [[nodiscard]] static const char* modeToString(Mode mode);

    // =========================================================================
    // Registry (Windows; no-op on other platforms)
    // =========================================================================

    /**
     * @brief Reads the saved preference for an exe.
     *
     * @param exePath full path with native separators (backslashes)
     * @return Mode, or nullopt if no entry exists
     */
    [[nodiscard]] static std::optional<Mode> readForExecutable(
        const std::wstring& exePath);

    /**
     * @brief Writes the preference for an exe (creates the key).
     *
     * @param exePath full path with native separators (backslashes)
     * @param mode    requested mode
     * @return true on success
     */
    [[nodiscard]] static bool writeForExecutable(const std::wstring& exePath,
                                                 Mode mode);
};
