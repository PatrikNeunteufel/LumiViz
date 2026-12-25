/**
 ****************************************************************************************
 * @file   TestPaths.hpp
 * @brief  Where the shared reference files of the test programs are (`werte/`, `koerper/`)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Since S304 (TA1 a) there are three test programs: `UnitTests`, `IntegrationTests`, `ReferenceTests`. Helper files and
 * reference values exist once, next to this file. A test refers to their location via `testpaths`, never via its own.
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

/// The same folder for Qt.
inline QDir qFolder()
{
    return QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
}

}  // namespace testpaths
