/**
 * @file Stimmen.cpp
 * @brief Loop: die Stimmen eines Instrument-Musters (31g)
 */

#include "loop/Stimmen.hpp"

#include <QCoreApplication>

#include <algorithm>

namespace lumi::loop
{

int stimmenZahl(const Muster& muster)
{
    int zahl = static_cast<int>(muster.stimmen.size());
    for (const Note& note : muster.noten) zahl = std::max(zahl, note.stimme);
    return std::min(zahl, kStimmenMax);
}

QString stimmenName(const Muster& muster, int nr)
{
    if (nr <= 0) return QCoreApplication::translate("lumi::loop::Stimmen", "No voice");
    if (nr <= muster.stimmen.size() && !muster.stimmen[nr - 1].isEmpty()) return muster.stimmen[nr - 1];
    return QCoreApplication::translate("lumi::loop::Stimmen", "Voice %1").arg(nr);
}

QColor stimmenFarbe(int nr)
{
    // die erste ist das Blau, in dem Noten ohne Stimmen stehen
    static constexpr QRgb farben[kStimmenFarben] = {0xff0078d7, 0xffe08a1e, 0xff2fa36b, 0xffb565d8,
                                                    0xff17a7b8, 0xffd65a94, 0xffa5a52a, 0xff8a7bf0};
    if (nr <= 0) return QColor(140, 140, 140);
    return QColor::fromRgb(farben[(nr - 1) % kStimmenFarben]);
}

int legeStimmeAn(Muster& muster, const QString& name)
{
    const int nr = stimmenZahl(muster) + 1;
    if (nr > kStimmenMax) return 0;
    // traegt eine Note eine hoehere Stimme als benannt ist, bleiben die dazwischen ohne Namen
    while (muster.stimmen.size() < nr - 1) muster.stimmen.append(QString());
    muster.stimmen.append(name);
    return nr;
}

bool benenneStimme(Muster& muster, int nr, const QString& name)
{
    if (nr < 1 || nr > stimmenZahl(muster)) return false;
    while (muster.stimmen.size() < nr) muster.stimmen.append(QString());
    muster.stimmen[nr - 1] = name;
    return true;
}

bool entferneStimme(Muster& muster, int nr)
{
    if (nr < 1 || nr > stimmenZahl(muster)) return false;
    if (nr <= muster.stimmen.size()) muster.stimmen.removeAt(nr - 1);
    for (Note& note : muster.noten)
    {
        if (note.stimme == nr)
            note.stimme = 0;
        else if (note.stimme > nr)
            --note.stimme;
    }
    return true;
}

}  // namespace lumi::loop
