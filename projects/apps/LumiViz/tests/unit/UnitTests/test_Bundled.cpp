/**
 * @file test_Bundled.cpp
 * @brief Where a bundled area lies: beside the exe or in the
 *        project folder (docs/core-services/Datenablage_Konzept.md, stage A1;
 *        decision D9 a with switch) — the search itself, in a
 *        throwaway folder, without settings
 */

#include <doctest.h>

#include "core/Bundled.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

namespace
{

using lumi::core::bundled::Origin;
using lumi::core::bundled::search;

void place(const QString& filePath)
{
    REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("x");
}

/// A tree as in the repo: `<root>/asset/<area>/README.md` and the exe
/// four levels deeper under `out`.
struct Tree
{
    QTemporaryDir tmp;
    QString root;
    QString exe;

    Tree()
    {
        REQUIRE(tmp.isValid());
        root = QDir(tmp.path()).filePath(QStringLiteral("repo"));
        exe = QDir(root).filePath(QStringLiteral("out/build/x/bin"));
        REQUIRE(QDir().mkpath(exe));
    }
    [[nodiscard]] QString inProject(const QString& area) const
    {
        return QDir(root).filePath(QStringLiteral("asset/") + area);
    }
    [[nodiscard]] QString besideExe(const QString& area) const
    {
        return QDir(exe).filePath(QStringLiteral("asset/") + area);
    }
};

const QString kAnchor = QStringLiteral("README.md");

}  // namespace

TEST_CASE("Bundled: nothing anywhere — no match")
{
    const Tree tree;
    const auto foundItem = search(tree.exe, QStringLiteral("loop"), kAnchor, false);
    CHECK(foundItem.folder.isEmpty());
    CHECK(foundItem.origin == Origin::None);
    CHECK(search(tree.exe, QString(), kAnchor, false).folder.isEmpty());
}

TEST_CASE("Bundled: only in the project — found upward and the anchor decides")
{
    const Tree tree;
    REQUIRE(QDir().mkpath(tree.inProject(QStringLiteral("loop"))));
    // without an anchor it is not a find: just any folder `asset/loop` above the exe is not enough
    CHECK(search(tree.exe, QStringLiteral("loop"), kAnchor, false).folder.isEmpty());

    place(tree.inProject(QStringLiteral("loop")) + QStringLiteral("/README.md"));
    for (const bool projectFirst : {false, true})
    {
        const auto foundItem = search(tree.exe, QStringLiteral("loop"), kAnchor, projectFirst);
        CHECK(QDir(foundItem.folder) == QDir(tree.inProject(QStringLiteral("loop"))));
        CHECK(foundItem.origin == Origin::Project);
    }
}

TEST_CASE("Bundled: only beside the exe — the copy is valid without an anchor (exe passed on)")
{
    const Tree tree;
    REQUIRE(QDir().mkpath(tree.besideExe(QStringLiteral("karaoke/trails"))));
    for (const bool projectFirst : {false, true})
    {
        const auto foundItem = search(tree.exe, QStringLiteral("karaoke/trails"), kAnchor, projectFirst);
        CHECK(QDir(foundItem.folder) == QDir(tree.besideExe(QStringLiteral("karaoke/trails"))));
        CHECK(foundItem.origin == Origin::BesideExe);
    }
}

TEST_CASE("Bundled: both there — the copy first; with the switch the project (D9 a)")
{
    const Tree tree;
    REQUIRE(QDir().mkpath(tree.besideExe(QStringLiteral("nodepresets"))));
    place(tree.inProject(QStringLiteral("nodepresets")) + QStringLiteral("/README.md"));

    const auto defaultValue = search(tree.exe, QStringLiteral("nodepresets"), kAnchor, false);
    CHECK(defaultValue.origin == Origin::BesideExe);
    CHECK(QDir(defaultValue.folder) == QDir(tree.besideExe(QStringLiteral("nodepresets"))));

    const auto toggled = search(tree.exe, QStringLiteral("nodepresets"), kAnchor, true);
    CHECK(toggled.origin == Origin::Project);
    CHECK(QDir(toggled.folder) == QDir(tree.inProject(QStringLiteral("nodepresets"))));
}

TEST_CASE("Bundled: a copy whose anchor was copied along does not count as the project")
{
    // the format icons: their anchor `lumiviz.ico` also lies beside the exe
    const Tree tree;
    const QString area = QStringLiteral("img/logo/icons");
    const QString anchor = QStringLiteral("lumiviz.ico");
    place(tree.besideExe(area) + QLatin1Char('/') + anchor);

    const auto foundItem = search(tree.exe, area, anchor, true);
    CHECK(foundItem.origin == Origin::BesideExe);
}

TEST_CASE("Bundled: twelve folders upward counting the program folder")
{
    const Tree tree;
    place(tree.inProject(QStringLiteral("loop")) + QStringLiteral("/README.md"));
    // twelve folders below the root: it would be the thirteenth
    QString low = tree.root;
    for (int i = 0; i < lumi::core::bundled::kLevelsUpward; ++i) low += QStringLiteral("/e");
    REQUIRE(QDir().mkpath(low));
    CHECK(search(low, QStringLiteral("loop"), kAnchor, false).folder.isEmpty());

    // eleven below: the root is the twelfth
    QString limit = tree.root;
    for (int i = 0; i < lumi::core::bundled::kLevelsUpward - 1; ++i) limit += QStringLiteral("/e");
    REQUIRE(QDir().mkpath(limit));
    CHECK(search(limit, QStringLiteral("loop"), kAnchor, false).origin == Origin::Project);

    // the program folder itself counts too: if the search starts in the project root
    // (a test without an app in the working folder), `asset/loop` there is the find —
    // it then counts as the folder beside the exe
    const auto inRoot = search(tree.root, QStringLiteral("loop"), kAnchor, true);
    CHECK(QDir(inRoot.folder) == QDir(tree.inProject(QStringLiteral("loop"))));
    CHECK(inRoot.origin == Origin::BesideExe);
}
