/**
 ****************************************************************************************
 * @file   test_Hoerlisten.cpp
 * @brief  Hoerlisten (S182, AU3-1 a): die Liste im Repo und am Hoerort sind gleich
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Je Liste im Repo (`hoertest/listen/<liste>/liste.json`, IC unter `hoertest/listen/ic/<liste>/`) die Liste und die
 * Abdruecke am Hoerort (`…\cmake\hoerproben\<LumiViz|IC>\<liste>\`, HoerlisteAblage.hpp) Byte fuer Byte.
 * Fehlt der Hoerort (abgeschlossen und archiviert, oder nicht auf diesem Rechner), meldet der Fall das nur. Listen im
 * Format des Behelfs (ohne `liste.json`, etwa `pv1`) zaehlen nicht.
 *
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "HoerlisteStore.hpp"

#include <QDir>
#include <QFile>

#include <utility>

namespace
{

QByteArray content(const QString& filePath)
{
    QFile f(filePath);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

}  // namespace

TEST_CASE("Listening lists AU3-1 a: the list in the repo and the one at the listening point are the same")
{
    int lists = 0, compared = 0;
    for (const auto& [group, root] : {std::pair{QStringLiteral("LumiViz"), QStringLiteral("hoertest/listen")},
                                         std::pair{QStringLiteral("IC"), QStringLiteral("hoertest/listen/ic")}})
    {
        const QDir dir(hoerliste::repo().absoluteFilePath(root));
        for (const QString& list : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
            if (!QFile::exists(dir.filePath(list + QStringLiteral("/liste.json")))) continue;
            ++lists;
            const QString place = hoerliste::listeningPoint(group, list);
            CAPTURE(place.toStdString());
            if (!QDir(place).exists())
            {
                MESSAGE("listening point missing (archived or not here): " << place.toStdString());
                continue;
            }
            for (const char* name : {"liste.json", "klaenge.sha256"})
            {
                const QByteArray a = content(dir.filePath(list + QLatin1Char('/') + QLatin1String(name)));
                const QByteArray b = content(QDir(place).filePath(QLatin1String(name)));
                CHECK_MESSAGE(!a.isEmpty(), name);
                CHECK_MESSAGE(a == b, group.toStdString() << "/" << list.toStdString() << "/" << name);
            }
            ++compared;
        }
    }
    MESSAGE(lists << " lists in the repo, " << compared << " compared at the listening point");
    // S182: drei von LumiViz (stab_34g, membran_34h, klasse1_34i), elf aus IC; S186 (LG1 a): IC 01, 04, 05 durch die
    // drei von LumiViz abgeloest, aus dem Repo entfernt (am Hoerort mit `abgeloest.txt`) — bleiben acht aus IC; S192 (34j-9):
    // IC 10 durch `zunge_34j` abgeloest — vier von LumiViz, sieben aus IC; S299 (34l-3): IC 02 durch `zupf_34k`, IC 07 durch
    // `blech_34m` abgeloest — neun von LumiViz, fuenf aus IC
    CHECK(lists >= 11);
    for (const char* replaced : {"01_hammer_saite", "02_zupf_saite", "04_platte_stab", "05_membran", "07_lippe_rohr", "10_zunge"})
        CHECK_MESSAGE(!QDir(hoerliste::repo().absoluteFilePath(QStringLiteral("hoertest/listen/ic/") + QLatin1String(replaced))).exists(),
                      replaced << " is replaced (LG1 a) — do not put it back into the repo");
}
