/**
 ****************************************************************************************
 * @file   HoerlisteAblage.hpp
 * @brief  Tests: wo die Hoerlisten liegen (S182, AU3, AU3-1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Hoerproben (Liste, Abdruecke und Klaenge beisammen, Konzept HoerTest_Helper §11/§12) liegen am **Hoerort**
 * `…\Visuals_Project\cmake\hoerproben\<LumiViz|IC>\<liste>\`, ausserhalb des Repos. Die Liste selbst
 * (`liste.json`, `klaenge.sha256`) bleibt zusaetzlich versioniert unter `hoertest/listen/<liste>/` (IC:
 * `hoertest/listen/ic/<liste>/`) — sie bindet jede Antwort an einen Commit. Der Fall `*Hoerlisten AU3-1*` prueft,
 * dass beide gleich sind.
 *
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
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

/// Der Root des Repos (der Arbeitsordner der Test-Exe).
inline QDir repo()
{
    return QDir(QDir::currentPath());
}

/// Der Hoerort einer Liste: `…\cmake\hoerproben\<gruppe>\<liste>`.
inline QString listeningPoint(const QString& group, const QString& list)
{
    return QDir::cleanPath(repo().absoluteFilePath(QStringLiteral("../hoerproben/") + group + QLatin1Char('/') + list));
}

/// Die versionierte Kopie einer Liste im Repo (`hoertest/listen/<liste>`, IC unter `hoertest/listen/ic/<liste>`).
inline QString imRepo(const QString& group, const QString& list)
{
    return repo().absoluteFilePath(QStringLiteral("hoertest/listen/") + (group == QLatin1String("IC") ? QStringLiteral("ic/") : QString()) + list);
}

/// Nach dem Schreiben einer Liste am Hoerort: `liste.json` und `klaenge.sha256` ins Repo legen (AU3-1 a). Ein Ordner
/// innerhalb des Repos ist kein Hoerort (AU3: die Klaenge gehoeren nach `cmake\hoerproben`) — dann rot.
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
    const QString target = imRepo(group, place.dirName());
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
