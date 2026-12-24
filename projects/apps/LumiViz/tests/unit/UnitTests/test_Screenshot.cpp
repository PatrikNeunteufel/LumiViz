/**
 ****************************************************************************************
 * @file   test_Screenshot.cpp
 * @brief  Gates for the screenshot store (S52): folder name per run,
 *         file name from the preset path, collision sequence
 *
 * Checked is what can be checked without a window — the three pure rules.
 * Capturing itself needs a GL context and remains a visual test.
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/managers/ScreenshotManager.hpp"

#include <QDate>
#include <QDateTime>
#include <QTime>

#include <set>

TEST_SUITE("Screenshot")
{
    TEST_CASE("Folder name of a run sorts itself chronologically")
    {
        const QDateTime t(QDate(2026, 7, 27), QTime(11, 47, 57));
        CHECK(ScreenshotManager::sessionFolderName(t) ==
              QStringLiteral("2026-07-27_11-47-57"));

        // Alphabetical = chronological: otherwise the last run cannot be found.
        const QDateTime later(QDate(2026, 7, 27), QTime(11, 48, 0));
        CHECK(ScreenshotManager::sessionFolderName(t) <
              ScreenshotManager::sessionFolderName(later));
        // No colons — forbidden in paths on Windows.
        CHECK_FALSE(ScreenshotManager::sessionFolderName(t).contains(QLatin1Char(':')));
    }

    TEST_CASE("File name keeps the extension as part of the name")
    {
        // S45: an .avs and its .lvfx twin share the base name — without the
        // extension in the name the second one overwrites the screenshot of the first.
        CHECK(ScreenshotManager::shotBaseName(
                  QStringLiteral("C:/presets/Alien Alloy.avs")) ==
              QStringLiteral("Alien Alloy_avs"));
        CHECK(ScreenshotManager::shotBaseName(
                  QStringLiteral("C:/presets/Alien Alloy.lvfx")) ==
              QStringLiteral("Alien Alloy_lvfx"));
        CHECK(ScreenshotManager::shotBaseName(QStringLiteral("C:/p/a.b.milk")) ==
              QStringLiteral("a_b_milk"));

        // A usable name even without a preset (own chain).
        CHECK(ScreenshotManager::shotBaseName(QString()) == QStringLiteral("visual"));
    }

    TEST_CASE("File name can be written even with raw preset names")
    {
        // AVS preset names regularly contain characters that Windows rejects in
        // file names — without replacement, saving would fail silently.
        const QString name =
            ScreenshotManager::shotBaseName(QStringLiteral("C:/p/Whacko: V?.avs"));
        for (const QChar c : QStringLiteral("<>:\"/\\|?*"))
        {
            CAPTURE(c.unicode());
            CHECK_FALSE(name.contains(c));
        }
        CHECK(name.endsWith(QStringLiteral("_avs")));
    }

    TEST_CASE("A second capture of the same preset does not overwrite")
    {
        std::set<QString> present;
        const auto exists = [&present](const QString& n) {
            return present.count(n) != 0;
        };

        const QString base = QStringLiteral("Alien Alloy_avs");
        CHECK(ScreenshotManager::uniqueBaseName(base, exists) == base);

        present.insert(base);
        CHECK(ScreenshotManager::uniqueBaseName(base, exists) == base + "_2");

        present.insert(base + "_2");
        CHECK(ScreenshotManager::uniqueBaseName(base, exists) == base + "_3");

        // Another preset stays untouched by the counter.
        CHECK(ScreenshotManager::uniqueBaseName(QStringLiteral("Andere_avs"), exists) ==
              QStringLiteral("Andere_avs"));
    }
}
