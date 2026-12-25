/**
 ****************************************************************************************
 * @file   ListeningListStore.hpp
 * @brief  Tests: where the listening lists are stored (S182, AU3, AU3-1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Listening tests (list, fingerprints and sounds together, concept HoerTest_Helper §11/§12) are kept at the **listening
 * location**
 * `…\Visuals_Project\cmake\hoerproben\<LumiViz|IC>\<list>\`, outside the repo. The list itself
 * (`liste.json`, `klaenge.sha256`) additionally stays versioned under `hoertest/listen/<list>/` (IC:
 * `hoertest/listen/ic/<list>/`) — it ties every answer to a commit. The case `*Listening lists AU3-1*` checks
 * that both are the same.
 *
 * Reads relative to the working folder — start the test exe from the project root.
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>

namespace hoerliste
{

/// The root of the repo (the working folder of the test exe).
inline QDir repo()
{
    return QDir(QDir::currentPath());
}

/// The listening location of a list: `…\cmake\hoerproben\<group>\<list>`.
inline QString listeningPoint(const QString& group, const QString& list)
{
    return QDir::cleanPath(repo().absoluteFilePath(QStringLiteral("../hoerproben/") + group + QLatin1Char('/') + list));
}

/// The versioned copy of a list in the repo (`hoertest/listen/<list>`, IC under `hoertest/listen/ic/<list>`).
inline QString inRepo(const QString& group, const QString& list)
{
    return repo().absoluteFilePath(QStringLiteral("hoertest/listen/") + (group == QLatin1String("IC") ? QStringLiteral("ic/") : QString()) + list);
}

/// After writing a list at the listening location: put `liste.json` and `klaenge.sha256` into the repo (AU3-1 a). A folder
/// inside the repo is not a listening location (AU3: the sounds belong in `cmake\hoerproben`) — the test then fails.
inline void storeInRepo(const QDir& place, const QString& group = QStringLiteral("LumiViz"))
{
    const QString filePath = QDir::cleanPath(place.absolutePath());
    const QString root = QDir::cleanPath(repo().absolutePath());
    if (filePath.startsWith(root + QLatin1Char('/'), Qt::CaseInsensitive))
    {
        FAIL_CHECK("Listening point inside the repo: " << filePath.toStdString() << " — the sounds belong in …\\cmake\\hoerproben\\"
                                         << group.toStdString() << "\\<liste> (AU3, S182)");
        return;
    }
    const QString target = inRepo(group, place.dirName());
    REQUIRE(QDir().mkpath(target));
    for (const char* name : {"liste.json", "klaenge.sha256"})
    {
        const QString q = place.filePath(QLatin1String(name));
        const QString z = QDir(target).filePath(QLatin1String(name));
        QFile::remove(z);
        REQUIRE_MESSAGE(QFile::copy(q, z), q.toStdString());
    }
    MESSAGE("List placed in the repo: " << target.toStdString());
}

}  // namespace hoerliste
