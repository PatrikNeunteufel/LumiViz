#pragma once
/**
 * @file SettingNames.hpp
 * @brief Keys of the settings that have a new name (Englische_Codebasis_Variablen.md)
 *
 * Some keys used to be German. The first start of a program that knows the new
 * names takes the old values over, and so does the import of a data backup
 * that was written before. A value that exists under the new name wins.
 */

#include <QString>

class QSettings;

namespace lumi::core
{

/// The name a key has today; a key that was never renamed stays as it is.
QString currentSettingName(const QString& key);

/// Moves the values of old keys to the new ones and removes the old keys.
/// Returns how many values were taken over.
int renameOldSettings(QSettings& settings);

}  // namespace lumi::core
