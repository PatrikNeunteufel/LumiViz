/**
 ****************************************************************************************
 * @file   test_ListeningLists.cpp
 * @brief  Listening lists (S182, AU3-1 a): the list in the repo and at the listening place are the same
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Per list in the repo (`hoertest/listen/<list>/liste.json`, IC under `hoertest/listen/ic/<list>/`) the list and the
 * fingerprints at the listening place (`…\cmake\hoerproben\<LumiViz|IC>\<list>\`, ListeningListStore.hpp) byte for byte.
 * If the listening place is missing (finished and archived, or not on this computer), the case only reports that. Lists
 * in the format of the makeshift (without `liste.json`, such as `pv1`) do not count.
 *
 * Reads from the working directory — start the test exe from the project root.
 ****************************************************************************************
 */

#include <doctest.h>

#include "ListeningListStore.hpp"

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
    // S182: three from LumiViz (stab_34g, membran_34h, klasse1_34i), eleven from IC; S186 (LG1 a): IC 01, 04, 05
    // replaced by the three from LumiViz, removed from the repo (at the listening place with `abgeloest.txt`) — eight
    // from IC remain; S192 (34j-9): IC 10 replaced by `zunge_34j` — four from LumiViz, seven from IC; S299 (34l-3): IC
    // 02 replaced by `zupf_34k`, IC 07 by `blech_34m` — nine from LumiViz, five from IC; S323 (36-12): IC 03 replaced by the list of 36-10f — four from IC;
    // S326 (37-11): IC 08 replaced by the list of 37-9 — three from IC
    CHECK(lists >= 11);
    for (const char* replaced : {"01_hammer_saite", "02_zupf_saite", "03_bogen_saite", "04_platte_stab", "05_membran", "07_lippe_rohr", "08_rohrblatt_rohr", "10_zunge"})
        CHECK_MESSAGE(!QDir(hoerliste::repo().absoluteFilePath(QStringLiteral("hoertest/listen/ic/") + QLatin1String(replaced))).exists(),
                      replaced << " is replaced (LG1 a) — do not put it back into the repo");
}
