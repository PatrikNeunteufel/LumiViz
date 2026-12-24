/**
 * @file Mitgeliefert.cpp
 * @brief Wo ein mitgelieferter Bereich liegt (Datenablage_Konzept.md, Stufe A1)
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

/// Ein leerer Programmordner (kein `QCoreApplication`, etwa in einem Test
/// ohne App) heisst wie bis S114: der Arbeitsordner.
QString start(const QString& exeFolder)
{
    return QDir(exeFolder).absolutePath();
}

QString copyBesideExe(const QString& exeFolder, const QString& area)
{
    return QDir(start(exeFolder)).filePath(QStringLiteral("asset/") + area);
}

/// Ab dem Programmordner selbst, wie bis S114. Die Kopie neben der Exe
/// (`ausser`) zaehlt hier nicht, auch wenn ihr Anker mitkopiert wurde (die
/// Icons).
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

    // je Bereich einmal sagen, woher gelesen wird
    static std::mutex lock;
    static std::set<QString> reported;
    bool fresh = false;
    {
        const std::lock_guard<std::mutex> holder(lock);
        fresh = reported.insert(area).second;
    }
    if (fresh)
    {
        // ohne App-Objekt begann die Suche im Arbeitsordner — das ist nicht „neben der Exe“ (ANFUEHRUNG_OK)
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

}  // namespace lumi::core::mitgeliefert
