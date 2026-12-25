/**
 * @file test_SettingNames.cpp
 * @brief Keys of the settings that were German take their values along (core/SettingNames.hpp)
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "core/SettingNames.hpp"

#include <QDir>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

using lumi::core::currentSettingName;
using lumi::core::renameOldSettings;

TEST_SUITE("SettingNames")
{
    TEST_CASE("Setting names: the first start takes the old values over and removes the old keys")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QSettings settings(QDir(folder.path()).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
        settings.setValue(QStringLiteral("kamera/aufnahmeDauer"), 12);
        settings.setValue(QStringLiteral("milkdrop/pufferWechsel"), QStringLiteral("loeschen"));
        settings.setValue(QStringLiteral("milkdrop/pufferFadingProzent"), 35);
        settings.setValue(QStringLiteral("milkdrop/pufferAusblendSek"), 4.5);
        settings.setValue(QStringLiteral("milkdrop/sichtBlende"), false);
        settings.setValue(QStringLiteral("player/shuffle"), true);

        CHECK(renameOldSettings(settings) == 5);
        CHECK(settings.value(QStringLiteral("camera/recordingDuration")).toInt() == 12);
        CHECK(settings.value(QStringLiteral("milkdrop/bufferChange")).toString() == QLatin1String("loeschen"));
        CHECK(settings.value(QStringLiteral("milkdrop/bufferFadingPercent")).toInt() == 35);
        CHECK(settings.value(QStringLiteral("milkdrop/bufferFadeSec")).toDouble() == doctest::Approx(4.5));
        CHECK(settings.value(QStringLiteral("milkdrop/viewBlend"), true).toBool() == false);
        CHECK(settings.value(QStringLiteral("player/shuffle")).toBool());
        CHECK(settings.allKeys().size() == 6);  // the old keys are gone

        CHECK(renameOldSettings(settings) == 0);  // a second start finds nothing to do
        CHECK(settings.allKeys().size() == 6);
    }

    TEST_CASE("Setting names: a value under the new name wins")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QSettings settings(QDir(folder.path()).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
        settings.setValue(QStringLiteral("kamera/aufnahmeDauer"), 12);
        settings.setValue(QStringLiteral("camera/recordingDuration"), 7);
        CHECK(renameOldSettings(settings) == 0);
        CHECK(settings.value(QStringLiteral("camera/recordingDuration")).toInt() == 7);
        CHECK_FALSE(settings.contains(QStringLiteral("kamera/aufnahmeDauer")));
    }

    TEST_CASE("Setting names: a data backup with the old keys arrives under the new ones")
    {
        CHECK(currentSettingName(QStringLiteral("milkdrop/pufferWechsel")) == QLatin1String("milkdrop/bufferChange"));
        CHECK(currentSettingName(QStringLiteral("player/shuffle")) == QLatin1String("player/shuffle"));
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QSettings settings(QDir(folder.path()).filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
        const QJsonObject old{{QStringLiteral("kamera/aufnahmeDauer"), 9}, {QStringLiteral("milkdrop/sichtBlende"), false}};
        CHECK(lumi::core::databackup::writeSettings(settings, old) == 2);
        CHECK(settings.value(QStringLiteral("camera/recordingDuration")).toInt() == 9);
        CHECK(settings.contains(QStringLiteral("milkdrop/viewBlend")));
        CHECK_FALSE(settings.contains(QStringLiteral("kamera/aufnahmeDauer")));
    }
}
