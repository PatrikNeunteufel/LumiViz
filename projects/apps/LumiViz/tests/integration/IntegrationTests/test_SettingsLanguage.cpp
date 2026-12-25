/**
 * @file test_SettingsLanguage.cpp
 * @brief Settings, page Language: the choice is stored, asks for the restart and shows up again
 *
 * The question is answered by the observer of the dialogs; "Restart now" is not pressed here (it would end the
 * program), that is a point of the list docs/ui/Sichttest_Sprachwahl.md.
 */

#include <doctest.h>

#include "UI/panels/SettingsPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "core/Language.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QComboBox>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>

namespace language = lumi::core::language;
using language::Language;

TEST_SUITE("Settings Language")
{
    TEST_CASE("Settings Language: the choice is stored and asks once for the restart")
    {
        int argc = 1;
        char arg0[] = "IntegrationTests";
        char* argv[] = {arg0, nullptr};
        QApplication app(argc, argv);
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("SettingsLanguage"));
        QSettings().clear();
        REQUIRE(language::load(app, Language::English));
        language::store(Language::English);

        int asked = 0;
        QStringList buttons;
        lumi::ui::setDialogObserverForTests([&](QDialog& dialog) {
            REQUIRE(dialog.objectName() == QLatin1String("languageRestart"));
            ++asked;
            buttons.clear();
            const auto* box = qobject_cast<const QMessageBox*>(&dialog);
            REQUIRE(box != nullptr);
            for (const QAbstractButton* button : box->buttons()) buttons << button->text();
            return static_cast<int>(QDialog::Rejected);
        });
        ServiceContainer services;
        {
            SettingsPanel settings(services);
            auto* combo = settings.findChild<QComboBox*>(QStringLiteral("settingsLanguage"));
            REQUIRE(combo != nullptr);
            // each language under its own name, whatever the interface speaks
            REQUIRE(combo->count() == 2);
            CHECK(combo->itemText(0) == QLatin1String("Deutsch"));
            CHECK(combo->itemText(1) == QLatin1String("English"));
            CHECK(combo->currentText() == QLatin1String("English"));

            combo->setCurrentIndex(0);
            CHECK(asked == 1);
            CHECK(buttons.contains(QStringLiteral("Restart now")));
            CHECK(buttons.contains(QStringLiteral("Later")));
            CHECK(language::stored() == Language::German);
            CHECK(language::current() == Language::English);  // the running program keeps its language

            combo->setCurrentIndex(1);
            CHECK(asked == 1);  // back to what is shown: nothing to restart for
            CHECK(language::stored() == Language::English);
            combo->setCurrentIndex(0);
        }
        CHECK(asked == 2);
        {
            SettingsPanel settings(services);
            const auto* combo = settings.findChild<QComboBox*>(QStringLiteral("settingsLanguage"));
            REQUIRE(combo != nullptr);
            CHECK(combo->currentText() == QLatin1String("Deutsch"));
        }
        lumi::ui::setDialogObserverForTests({});
        QSettings().clear();
    }
}
