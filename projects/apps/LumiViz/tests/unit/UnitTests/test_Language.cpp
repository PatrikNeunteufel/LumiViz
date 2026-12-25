/**
 * @file test_Language.cpp
 * @brief The language of the interface: setting, loading, texts out of tables (core/Language.hpp)
 */

#include <doctest.h>

#include "core/Language.hpp"

#include <QCoreApplication>
#include <QSettings>

namespace language = lumi::core::language;
using language::Language;
using language::trTable;

namespace
{
/// An application of its own; the settings go to a place of the tests.
struct Program
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
    Program()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("Language"));
        QSettings().clear();
    }
    ~Program()
    {
        (void)language::load(app, Language::English);
        QSettings().clear();
    }
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
};

/// Arises before main() and therefore before any language is loaded.
const QString kEarly = QCoreApplication::translate("PlayerPanel", "Volume");
const char* const kEarlyTable = "Open Audio...";
}  // namespace

TEST_SUITE("Language")
{
    TEST_CASE("Language: codes and the setting")
    {
        const Program program;
        CHECK(language::codeOf(Language::German) == QLatin1String("de"));
        CHECK(language::codeOf(Language::English) == QLatin1String("en"));
        CHECK(language::fromCode(QStringLiteral("de")) == Language::German);
        CHECK(language::fromCode(QStringLiteral("en")) == Language::English);
        CHECK(language::fromCode(QStringLiteral("fr")) == language::kDefault);
        CHECK(language::stored() == language::kDefault);  // nobody has chosen yet
        language::store(Language::English);
        CHECK(QSettings().value(QStringLiteral("ui/language")).toString() == QLatin1String("en"));
        CHECK(language::stored() == Language::English);
        language::store(Language::German);
        CHECK(language::stored() == Language::German);
    }

    TEST_CASE("Language: nothing loaded means English; German comes with load and goes with it")
    {
        Program program;
        CHECK(language::current() == Language::English);
        CHECK(trTable("Open Audio...") == QLatin1String("Open Audio..."));

        REQUIRE(language::load(program.app, Language::German));
        CHECK(language::current() == Language::German);
        CHECK(trTable("Open Audio...") == QString::fromUtf8("Audio öffnen..."));
        CHECK(QCoreApplication::translate("SettingsPanel", "Language") == QLatin1String("Sprache"));
        // the texts of Qt itself, from qtbase_de.qm
        CHECK(QCoreApplication::translate("QPlatformTheme", "Cancel") == QLatin1String("Abbrechen"));

        REQUIRE(language::load(program.app, Language::English));
        CHECK(trTable("Open Audio...") == QLatin1String("Open Audio..."));
        CHECK(QCoreApplication::translate("SettingsPanel", "Language") == QLatin1String("Language"));
        CHECK(QCoreApplication::translate("QPlatformTheme", "Cancel") == QLatin1String("Cancel"));
    }

    TEST_CASE("Language: a name the user gave stays as it is and is reported as missing")
    {
        Program program;
        REQUIRE(language::load(program.app, Language::German));
        language::forgetWithoutTranslation();
        CHECK(trTable(QStringLiteral("Mein Preset 7")) == QLatin1String("Mein Preset 7"));
        CHECK(trTable(QString()).isEmpty());
        CHECK(language::withoutTranslation() == QStringList{QStringLiteral("Mein Preset 7")});
        language::forgetWithoutTranslation();
        CHECK(language::withoutTranslation().isEmpty());
    }

    TEST_CASE("Language: a text in a static variable arises before the language and stays English")
    {
        Program program;
        REQUIRE(language::load(program.app, Language::German));
        // why tables hold the English text and are translated when shown
        CHECK(kEarly == QLatin1String("Volume"));
        CHECK(trTable(kEarlyTable) == QString::fromUtf8("Audio öffnen..."));
    }
}
