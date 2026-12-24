/**
 * @file Bundled.cpp
 * @brief Where a bundled area is (Datenablage_Konzept.md, stage A1)
 */

#include "core/Bundled.hpp"

#include <BasicLogger.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <mutex>
#include <set>

namespace lumi::core::bundled
{

namespace
{

/// An empty program folder (no `QCoreApplication`, for example in a test
/// without an app) means the same as up to S114: the working folder.
QString start(const QString& exeFolder)
{
    return QDir(exeFolder).absolutePath();
}

QString copyBesideExe(const QString& exeFolder, const QString& area)
{
    return QDir(start(exeFolder)).filePath(QStringLiteral("asset/") + area);
}

/// Starting from the program folder itself, as up to S114. The copy next to the exe
/// (`except`) does not count here, even if its anchor was copied along (the
/// icons).
QString upward(const QString& exeFolder, const QString& area, const QString& anchor, const QString& except)
{
    QDir dir(start(exeFolder));
    for (int i = 0; i < kLevelsUpward; ++i)
    {
        const QString candidate = dir.filePath(QStringLiteral("asset/") + area);
        if (candidate != except && QFileInfo::exists(candidate + QLatin1Char('/') + anchor)) return candidate;
        if (!dir.cdUp()) break;
    }
    return {};
}

}  // namespace

FoundItem search(const QString& exeFolder, const QString& area, const QString& anchor, bool projectFirst)
{
    if (area.isEmpty()) return {};
    const QString besideExe = copyBesideExe(exeFolder, area);
    const QString copy = QFileInfo(besideExe).isDir() ? besideExe : QString();
    const QString project = upward(exeFolder, area, anchor, besideExe);
    if (projectFirst && !project.isEmpty()) return {project, Origin::Project};
    if (!copy.isEmpty()) return {copy, Origin::BesideExe};
    if (!project.isEmpty()) return {project, Origin::Project};
    return {};
}

QString folder(const QString& area, const QString& anchor)
{
    const QString exe = QCoreApplication::applicationDirPath();
    const FoundItem foundItem = search(exe, area, anchor, projectFirst());

    // say once per area where it is read from
    static std::mutex lock;
    static std::set<QString> reported;
    bool fresh = false;
    {
        const std::lock_guard<std::mutex> holder(lock);
        fresh = reported.insert(area).second;
    }
    if (fresh)
    {
        // without an app object the search started in the working folder — that is not "next to the exe" (ANFUEHRUNG_OK)
        const char* cameFrom = foundItem.origin == Origin::BesideExe  ? (exe.isEmpty() ? "working folder" : "next to the executable")
                            : foundItem.origin == Origin::Project ? "project folder"
                                                                 : "not found";
        BasicLogger::logInfo("Bundled data '" + area.toStdString() + "': " + cameFrom +
                             (foundItem.folder.isEmpty() ? std::string()
                                                    : " (" + QDir::toNativeSeparators(foundItem.folder).toStdString() + ")"));
    }
    return foundItem.folder;
}

bool projectFirst()
{
    return QSettings().value(QLatin1String(kKeyProjectFirst), false).toBool();
}

void setProjectFirst(bool an)
{
    QSettings().setValue(QLatin1String(kKeyProjectFirst), an);
}

bool projectPresent()
{
    const QString exe = QCoreApplication::applicationDirPath();
    const QString area = QStringLiteral("img/logo/icons");
    return !upward(exe, area, QStringLiteral("lumiviz.ico"), copyBesideExe(exe, area)).isEmpty();
}

}  // namespace lumi::core::bundled
