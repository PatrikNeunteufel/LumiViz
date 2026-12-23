/**
 * @file abdruck_blech_stimme.cpp
 * @brief Beleg 34m-3 (S247, BS1 a): die Stimmung der Klasse 7, mit IC `stimme` aus der Vorlage unter MSVC gerechnet
 *
 * `klassen/07_lippe_rohr/Stimmung.inc` der Vorlage ist auf einer anderen Plattform entstanden (IC lief in Cloud-Sitzungen
 * unter Linux): IC `stimme` trifft sie unter Windows mit dem heutigen Code nur bis rund 5e-8 relativ (S247: 217 von 495
 * Punkten in den letzten Stellen daneben; Schwellen, Register, Griffe gleich). Der Stimmer von LumiViz
 * (`InstrumentMeasure/BlechStimmen`, 34m-3) wird deshalb gegen diese Rechnung Bit fuer Bit geprueft, gegen `Stimmung.inc`
 * nur gemeldet. Dieses Programm stimmt die drei spielbaren Vorgaben der Vorlage frisch (`baueVorgabe…(false)`,
 * `bereite`, `stimme(s, 1)`, wie `werkzeuge/stimme_blech.cpp`) und schreibt die Kurven. Es gehoert zu keinem Bau; der
 * Baubefehl steht in `abdruck_blech_stimme.bat` daneben, die Ausgabe ist `tests/common/TestSupport/werte/blech_stimmung_ic.txt`.
 * Der Reihe nach rund 8 min.
 */
#include "klassen/07_lippe_rohr/Blech.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

using namespace ic;
using namespace ic::blech;

namespace
{

std::string hexVon(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

void kurve(const char* instrument, const char* name, const Kurve& k)
{
    for (const auto& p : k.punkte)
        std::printf("kurve %s %s %d %s %.17g\n", instrument, name, p.note, hexVon(p.wert).c_str(), p.wert);
}

}  // namespace

int main()
{
    std::printf("# Stimmung der Klasse 7 aus InstrumentsCalculation (Vorlage unter harvest/), gerechnet 34m-3 (S247, BS1 a)\n");
    std::printf("# mit docs/modellierung/anbindung-ic/abdruck_blech_stimme.cpp unter MSVC (/MD) — nicht von Hand aendern\n");
    std::printf("# kurve <name> <lippeJeNote|lippeJeNoteLeise|lippeJeNoteLaut|zugJeNote|schwelleJeNote> <note> <hex> <Zahl>:\n");
    std::printf("#   IC stimme(s, 1) an der frischen Vorgabe; Stimmung.inc (werte/blech_ic.txt) stammt von einer anderen Plattform\n");
    for (const auto& bau : {&baueVorgabePosaune, &baueVorgabeAlphorn, &baueVorgabeTrompete})
    {
        BlechSpiel s = bau(false);
        bereite(s);
        stimme(s, 1);
        const char* n = s.name.c_str();
        kurve(n, "lippeJeNote", s.lippeJeNote);
        kurve(n, "lippeJeNoteLeise", s.lippeJeNoteLeise);
        kurve(n, "lippeJeNoteLaut", s.lippeJeNoteLaut);
        kurve(n, "zugJeNote", s.zugJeNote);
        kurve(n, "schwelleJeNote", s.schwelleJeNote);
        std::fprintf(stderr, "%s gestimmt\n", n);
    }
    return 0;
}
