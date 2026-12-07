// S252, Herleitung §9.1: Abschlussimpedanz ueber ka = 1 an Posaune (Zug zu) und Trompete (offen). Rechnung in
// 2026-12-07_S252_abschluss.hpp. Bau: 2026-12-06_S245_bau.bat.
#define main s250_main
#include "2026-12-07_S250_zeitschritt.cpp"
#undef main

#include "2026-12-07_S252_abschluss.hpp"

namespace
{
Bohrung ganz(const Instrument& in)
{
    Bohrung b;
    b.abschnitte = in.eingang.abschnitte;
    b.abschnitte.push_back({in.zylL, in.zylR, in.zylR});
    for (const Abschnitt& a : in.rest.abschnitte) b.abschnitte.push_back(a);
    return b;
}
}  // namespace

int main()
{
    abschluss::rechne("Posaune (Conn 88H), Zug zu", ganz(posaune(0.0)));
    abschluss::rechne("Trompete (Soares), offen", ganz(trompete()));
    return 0;
}
