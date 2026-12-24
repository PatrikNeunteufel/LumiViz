/**
 ****************************************************************************************
 * @file   TestPfade.hpp
 * @brief  Wo die gemeinsamen Bezugsdateien der Testprogramme liegen (`werte/`, `koerper/`)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Seit S304 (TA1 a) gibt es drei Testprogramme: `UnitTests`, `IntegrationTests`, `ReferenceTests`. Hilfsdateien und
 * Bezugswerte liegen einmal, neben dieser Datei. Ein Test nennt ihren Ort ueber `testpfade`, nie ueber seinen eigenen.
 ****************************************************************************************
 */

#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>

#include <filesystem>

namespace testpaths
{

/// `projects/apps/LumiViz/tests/common/TestSupport`
inline std::filesystem::path folder()
{
    return std::filesystem::path(__FILE__).parent_path();
}

/// Derselbe Ordner fuer Qt.
inline QDir qFolder()
{
    return QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
}

}  // namespace testpfade
