/**
 * @file test_SearchFolders.cpp
 * @brief The list of search folders for images and textures of imported presets
 *        (core/SearchFolders.hpp, request by Patrik S116) — the list in the
 *        settings, the search for a file, and what MilkDrop makes of it
 *
 * Without a window and without the app: own settings (`LumiVizTest` /
 * `SearchFolders`), throwaway folder.
 */

#include <doctest.h>

#include "core/SearchFolders.hpp"
#include "visualizers/milkdrop/MilkdropTextureResolve.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("SearchFolders"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

QString file(const QTemporaryDir& tmp, const QString& rel)
{
    const QString filePath = QDir(tmp.path()).filePath(rel);
    REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("x");
    return QDir::cleanPath(filePath);
}

}  // namespace

TEST_SUITE("SearchFolders")
{
    TEST_CASE("SearchFolders: the list in the settings — the old single folder applies until it is written")
    {
        namespace so = lumi::core::searchfolders;
        const OwnSettings settings;

        CHECK(so::list().isEmpty());
        // the former folder (`import/imageSearchDir`) is the first entry
        QSettings().setValue(QLatin1String(so::kOldKey), QStringLiteral("D:\\Bilder\\avs"));
        CHECK(so::list() == QStringList{QStringLiteral("D:/Bilder/avs")});

        // setting: without empty ones, without duplicates (spelled differently too), in order
        so::setList({QStringLiteral("D:/Bilder/avs"), QString(), QStringLiteral("  "), QStringLiteral("E:/Milk/"),
                        QStringLiteral("d:\\bilder\\AVS"), QStringLiteral("E:/Milk/textures")});
        CHECK(so::list() == QStringList{QStringLiteral("D:/Bilder/avs"), QStringLiteral("E:/Milk"),
                                         QStringLiteral("E:/Milk/textures")});
        CHECK_FALSE(QSettings().contains(QLatin1String(so::kOldKey)));  // the old key is gone

        // an empty list stays empty — the old folder does not come back
        QSettings().setValue(QLatin1String(so::kOldKey), QStringLiteral("D:/alt"));
        so::setList({});
        CHECK(so::list().isEmpty());
    }

    TEST_CASE("SearchFolders: find a file — by the given name or only by the file name; the first folder wins")
    {
        namespace so = lumi::core::searchfolders;
        const OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString one = QDir(tmp.path()).filePath(QStringLiteral("eins"));
        const QString two = QDir(tmp.path()).filePath(QStringLiteral("zwei"));
        const QString inTwo = file(tmp, QStringLiteral("zwei/texer_circle.bmp"));
        const QString low = file(tmp, QStringLiteral("zwei/pack/bild.jpg"));
        REQUIRE(QDir().mkpath(one));

        CHECK(so::findFile(QStringLiteral("texer_circle.bmp")).isEmpty());  // the list is empty
        so::setList({one, QStringLiteral("X:/gibt/es/nicht"), two});
        CHECK(so::findFile(QStringLiteral("texer_circle.bmp")) == inTwo);
        CHECK(so::findFile(QStringLiteral("pack/bild.jpg")) == low);              // with a subfolder, as named
        CHECK(so::findFile(QStringLiteral("C:\\Winamp\\avs\\texer_circle.bmp")) == inTwo);  // a foreign path: only the name
        CHECK(so::findFile(QStringLiteral("bild.jpg")).isEmpty());                 // subfolders are not searched
        CHECK(so::findFile(QStringLiteral("fehlt.bmp")).isEmpty());
        CHECK(so::findFile(QString()).isEmpty());
        CHECK(so::findFile(QStringLiteral("pack")).isEmpty());                     // a folder is not a file
        // the same file in an earlier folder wins
        const QString inOne = file(tmp, QStringLiteral("eins/texer_circle.bmp"));
        CHECK(so::findFile(QStringLiteral("texer_circle.bmp")) == inOne);
    }

    TEST_CASE("SearchFolders: MilkDrop searches textures and sprites first beside the preset and then in the list")
    {
        namespace so = lumi::core::searchfolders;
        const OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString presets = QDir(tmp.path()).filePath(QStringLiteral("auswahl/presets"));
        REQUIRE(QDir().mkpath(presets));
        const QString collection = QDir(tmp.path()).filePath(QStringLiteral("sammlung"));
        const QString lines = file(tmp, QStringLiteral("sammlung/textures/lines2.jpg"));
        const QString star = file(tmp, QStringLiteral("sammlung/sprites/stern.png"));
        const QString lose = file(tmp, QStringLiteral("sammlung/wolke.png"));

        // without a list: nothing lies with the preset
        CHECK(lumi::milkdrop::resolveTextureFile(presets, QStringLiteral("lines2")).isEmpty());
        CHECK(lumi::milkdrop::resolveSpriteFile(presets, QStringLiteral("stern.png")).isEmpty());
        CHECK(lumi::milkdrop::textureSearchDirs(QString()).isEmpty());

        so::setList({collection});
        CHECK(lumi::milkdrop::resolveTextureFile(presets, QStringLiteral("lines2")) == lines);
        CHECK(lumi::milkdrop::resolveTextureFile(presets, QStringLiteral("wolke")) == lose);
        CHECK(lumi::milkdrop::resolveSpriteFile(presets, QStringLiteral("stern.png")) == star);
        CHECK(lumi::milkdrop::resolveSpriteFile(presets, QStringLiteral("textures\\lines2.jpg")) == lines);
        // a node without a preset folder finds it too
        CHECK(lumi::milkdrop::resolveTextureFile(QString(), QStringLiteral("lines2")) == lines);
        // the folders of the list come after those of the preset
        const QStringList dirs = lumi::milkdrop::textureSearchDirs(presets);
        CHECK(dirs.first() == QDir(presets).absolutePath() + QStringLiteral("/textures"));
        CHECK(dirs.mid(dirs.size() - 3) == QStringList{collection + QStringLiteral("/textures"),
                                                       collection + QStringLiteral("/sprites"), collection});

        // what lies with the preset applies first
        const QString besidePreset = file(tmp, QStringLiteral("auswahl/textures/lines2.png"));
        CHECK(lumi::milkdrop::resolveTextureFile(presets, QStringLiteral("lines2")) == besidePreset);
    }
}
