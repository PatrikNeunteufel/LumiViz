// S252, Herleitung §9.1: Abschlussimpedanz ueber ka = 1 am Alphorn (Bohrung nach §4.1, Streckung 1,0964 wie mit der
// Lippe D). Rechnung in 2026-12-07_S252_abschluss.hpp. Bau: 2026-12-06_S245_bau.bat.
#define main s250_main
#include "2026-12-07_S250_alphorn.cpp"
#undef main

#include "2026-12-07_S252_abschluss.hpp"

int main()
{
    abschluss::rechne("Alphorn in Fis, Streckung 1,0964", alphorn(1.0964));
    return 0;
}
