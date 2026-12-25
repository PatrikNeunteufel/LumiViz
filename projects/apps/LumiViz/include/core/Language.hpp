#pragma once
/**
 * @file Language.hpp
 * @brief The language of the interface: German or English (Englische_Codebasis_Plan.md §4)
 *
 * The source language is English. German comes from `lumiviz_de.ts` in
 * `projects/apps/LumiViz/language/`, which the build turns into a resource of the
 * program; the texts of Qt itself come from `qtbase_de.qm`. There is no file for English.
 *
 * Two ways lead to a German text:
 *
 * - `tr("…")` where the text is written in the code of the interface.
 * - `trTable(text)` where the text comes out of a table: descriptions of
 *   parameters, names of modules, menus, the libraries without Qt, titles
 *   and descriptions of bundled files. The table stays English; the text is translated at
 *   the moment it is shown. Its context in the .ts file is `Table`. What is not in
 *   there stays as it is, so a name the user gave is never touched.
 *
 * Logic never looks at a shown text. Whatever has to be recognized again has an
 * identifier of its own (item data, a key).
 *
 * The setting takes effect at the next start (EN5 a). `load()` is called once, before the
 * first window. Texts in static variables arise earlier: they must be marked
 * and go through `trTable()`.
 */

#include <QString>
#include <QStringList>

#include <string>
#include <string_view>

class QCoreApplication;

namespace lumi::core::language
{

enum class Language
{
    English,
    German
};

/// The key in the settings; the values are `en` and `de`.
inline constexpr const char* kSettingKey = "ui/language";

/// What holds as long as nobody has chosen.
inline constexpr Language kDefault = Language::English;

/// `en`, `de`
QString codeOf(Language language);
/// The language of a code; nothing known gives the default.
Language fromCode(const QString& code);

/// The language in the settings.
Language stored();
void store(Language language);

/// Loads the texts of a language into the application and drops those loaded before.
/// False if a file of the language is missing; the interface is then English.
bool load(QCoreApplication& app, Language language);

/// The language loaded last; English as long as `load()` has not run.
Language current();

/// A text out of a table, in the language of the interface.
QString trTable(const QString& text);
QString trTable(const char* text);
QString trTable(const std::string& text);
QStringList trTable(const QStringList& texts);

/// Texts `trTable()` was asked for in German and found none, in the order they came. For the tests.
QStringList withoutTranslation();
void forgetWithoutTranslation();

}  // namespace lumi::core::language
