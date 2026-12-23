/**
 * @file abdruck_blech.cpp
 * @brief Beleg 34m-1 (S247): die Abdruecke der Klasse 7 aus der IC-Vorlage, ohne Aenderung an der Vorlage
 *
 * IC fuehrt fuer die Klasse 7 drei Abdruecke (`blech_Posaune_m58_mf`, `blech_Alphorn_m57_mf`, `blech_Trompete_m70_mf` in
 * `werte/abdruck_msvc.txt`). Dieses Programm rechnet mit der Vorlage unter `harvest/instruments-calculation/rechnung`
 * unter MSVC (`/MD`, die Plattform von `abdruck_msvc.txt`) die uebrigen, die LumiViz in 34m-2 Bit fuer Bit nachbilden
 * muss (Instrumente_IC_Konzept.md, Teilplan 34m). Es gehoert zu keinem Bau; der Baubefehl steht in `abdruck_blech.bat`
 * daneben, die Ausgabe ist `tests/common/TestSupport/werte/blech_ic.txt`.
 *
 * Inhalt (nur die drei spielbaren Instrumente; Tuba, Horn, Didgeridoo sind in der Vorlage Gerueste ohne Ton):
 * - die drei IC-Abdruecke (Expression 0,5, 0,6 s gehalten, 28 800 Frames) als Gegenprobe zu `abdruck_msvc.txt` — das
 *   Programm endet mit 1, wenn einer abweicht;
 * - je Instrument tief / mitte / hoch des Umfangs bei Expression 0 / 0,5 / 1, 0,4 s gehalten, 28 800 Frames (mit dem
 *   Absetzen und dem Ausklang);
 * - je Instrument an der Mitte bei Expression 0,5: Vibrato (20 Cent, 5,5 Hz), Bend (−50 Cent), Kette (fuenf Halbtoene
 *   darunter, die Mitte ab 0,2 s), Fall und Doit (5 Halbtoene in 0,25 s), Growl (eine Oktave darunter gesungen), der
 *   Druck im Kessel statt des abgestrahlten Drucks mit der Messung (Tonhoehe, schwingt, Schwankung des Kessels);
 * - an der Posaune je Daempfer (Straight, Cup, Harmon) und Wah-Wah am Harmon (zu bis 0,15 s, offen ab 0,25 s);
 * - je Instrument der Bezug `ausgangBezug` aus IC `normiere` (0,5 s bei Expression 1 an der Mitte) und mit der Probe von
 *   LumiViz (`kern::bezugsProbe`: Mitte von noteMin … noteMax, Expression 1, 1 s);
 * - je Instrument die fuenf Kurven aus `Stimmung.inc` Punkt fuer Punkt in Hex.
 *
 * Ein Ton, der einen nicht endlichen Wert traegt (die Vorlage rechnet am Alphorn in der tiefen Lage NaN, Befund S245),
 * steht nicht als Abdruck, sondern als Marke `nichtendlich <name> <erster Frame> <Abdruck der Frames davor>`: die Bits
 * eines NaN legt der Compiler nicht fest, der endliche Anfang ist Bit fuer Bit nachzubilden.
 */
#include "klassen/07_lippe_rohr/Blech.hpp"
#include "gemeinsam/Werkzeug.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

using namespace ic;
using namespace ic::blech;

namespace
{

constexpr std::int64_t kFrames = 28800;  // 0,6 s bei 48 kHz

std::string hexVon(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

double hzVon(int n)
{
    return 440.0 * std::exp2((n - 69) / 12.0);
}

BlechAnschlag ton(int note, double e, double haltenS = 0.4)
{
    BlechAnschlag a;
    a.kette = {{0.0, note, hzVon(note)}};
    a.expression = e;
    a.haltenS = haltenS;
    return a;
}

/// Der Abdruck oder, traegt der Ton einen nicht endlichen Wert, die Marke. Gibt den Abdruck zurueck (leer bei der Marke).
std::string ausgabe(const std::string& name, const std::vector<float>& t)
{
    for (std::size_t i = 0; i < t.size(); ++i)
        if (!std::isfinite(t[i]))
        {
            std::printf("nichtendlich %s %zu %s\n", name.c_str(), i, abdruck(std::span<const float>(t.data(), i)).c_str());
            return {};
        }
    const std::string a = abdruck(t);
    std::printf("abdruck %s %s\n", name.c_str(), a.c_str());
    return a;
}

std::string zeile(const std::string& name, const BlechSpiel& s, const BlechAnschlag& a, std::int64_t frames = kFrames)
{
    std::vector<float> t;
    rechneBlechTon(s, a, t, frames);
    return ausgabe(name, t);
}

/// IC `normiere` (klassen/07_lippe_rohr/Vorgaben.cpp:48–61) mit waehlbarer Note und Laenge der Probe.
double bezugMit(BlechSpiel s, int note, double sekunden)
{
    s.ausgangBezug = 1.0;
    BlechAnschlag a = ton(note, 1.0, sekunden);
    std::vector<float> t;
    rechneBlechTon(s, a, t, static_cast<std::int64_t>(sekunden * a.rate));
    const double sp = spitze(t);
    return sp > 0.0 ? sp / 0.5 : 1.0;
}

void kurve(const char* instrument, const char* name, const Kurve& k)
{
    for (const auto& p : k.punkte)
        std::printf("kurve %s %s %d %s %.17g\n", instrument, name, p.note, hexVon(p.wert).c_str(), p.wert);
    for (const auto& p : k.abweichungen)
        std::printf("kurveAbweichung %s %s %d %s %.17g\n", instrument, name, p.note, hexVon(p.wert).c_str(), p.wert);
}

}  // namespace

int main()
{
    std::printf("# Bezuege der Klasse 7 aus InstrumentsCalculation (Vorlage unter harvest/), gerechnet 34m-1 (S247)\n");
    std::printf("# mit docs/modellierung/anbindung-ic/abdruck_blech.cpp unter MSVC (/MD) — nicht von Hand aendern\n");
    std::printf("# abdruck <name> <sha256>: 28800 Frames bei 48 kHz; _e0/_e05/_e1 = Expression; 0,4 s gehalten, ausser den\n");
    std::printf("#   drei IC-Abdruecken blech_<Instrument>_m<n>_mf (IC test_blech: Expression 0,5, 0,6 s gehalten)\n");
    std::printf("# nichtendlich <name> <erster Frame> <sha256 der Frames davor>: der Ton traegt ab diesem Frame NaN oder Inf\n");
    std::printf("# messung <name> <spielHz hex> <schwingt 0|1> <kesselSchwankung hex>: BlechMessung des Tons <name>\n");
    std::printf("# bezug <name> <hex der 64 Bit> <Zahl>: ausgangBezug nach IC normiere (0,5 s, Expression 1, Mitte)\n");
    std::printf("# bezugLv <name> <hex> <Zahl>: dieselbe Rechnung mit der Probe von LumiViz (Mitte noteMin…noteMax, 1 s)\n");
    std::printf("# kurve <name> <lippeJeNote|lippeJeNoteLeise|lippeJeNoteLaut|zugJeNote|schwelleJeNote> <note> <hex> <Zahl>:\n");
    std::printf("#   die Stimmung aus Stimmung.inc\n");

    struct Fall
    {
        const char* name;
        BlechSpiel s;
    };
    const std::vector<Fall> faelle = {{"Posaune", baueVorgabePosaune()},
                                      {"Alphorn", baueVorgabeAlphorn()},
                                      {"Trompete", baueVorgabeTrompete()}};

    // die drei IC-Abdruecke (test_blech.cpp:281–299) gegen werte/abdruck_msvc.txt
    int fehler = 0;
    {
        const struct
        {
            std::size_t fall;
            int note;
            const char* name;
            const char* soll;
        } icFaelle[] = {{0, 58, "blech_Posaune_m58_mf", "b4cb41f7a591980c7750e4e46f9fc9344809352a30deeead5287e13de09b8517"},
                  {1, 57, "blech_Alphorn_m57_mf", "f52f6d81fcfb995a45738ec8215f1a6112ebffac8372013f9e290e09820feae6"},
                  {2, 70, "blech_Trompete_m70_mf", "dfb941447d7d9601c00f6d7460970317a8540794e389b32e95254beca7ba4ce4"}};
        for (const auto& f : icFaelle)
        {
            const std::string ist = zeile(f.name, faelle[f.fall].s, ton(f.note, 0.5, 0.6));
            if (ist != f.soll)
            {
                ++fehler;
                std::printf("# FEHLER: %s weicht von abdruck_msvc.txt ab\n", f.name);
            }
        }
    }

    // tief / mitte / hoch bei Expression 0 / 0,5 / 1
    const struct
    {
        const char* name;
        double e;
    } stufen[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const Fall& f : faelle)
    {
        const int noten[] = {f.s.noteMin, (f.s.noteMin + f.s.noteMax) / 2, f.s.noteMax};
        for (const int n : noten)
            for (const auto& st : stufen)
                zeile("blech_" + std::string(f.name) + "_m" + std::to_string(n) + "_" + st.name, f.s, ton(n, st.e));
    }

    // die Spielweisen an der Mitte
    for (const Fall& f : faelle)
    {
        const int mitte = (f.s.noteMin + f.s.noteMax) / 2;
        const std::string basis = "blech_" + std::string(f.name) + "_m" + std::to_string(mitte);
        BlechAnschlag v = ton(mitte, 0.5);
        v.vibratoCent = 20.0;
        v.vibratoHz = 5.5;
        zeile(basis + "_vibrato", f.s, v);
        BlechAnschlag b = ton(mitte, 0.5);
        b.pitchCent = -50.0;
        zeile(basis + "_bend", f.s, b);
        BlechAnschlag k = ton(mitte - 5, 0.5);
        k.kette.push_back({0.2, mitte, hzVon(mitte)});
        zeile(basis + "_kette", f.s, k);
        BlechAnschlag fa = ton(mitte, 0.5);
        fa.ende = Endart::Fall;
        zeile(basis + "_fall", f.s, fa);
        BlechAnschlag d = ton(mitte, 0.5);
        d.ende = Endart::Doit;
        zeile(basis + "_doit", f.s, d);
        BlechAnschlag g = ton(mitte, 0.5);
        g.growl = true;
        zeile(basis + "_growl", f.s, g);
        BlechAnschlag ke = ton(mitte, 0.5);
        ke.kesselAusgeben = true;
        std::vector<float> t;
        BlechMessung m;
        rechneBlechTon(f.s, ke, t, kFrames, &m);
        ausgabe(basis + "_kessel", t);
        std::printf("messung %s_kessel %s %d %s\n", basis.c_str(), hexVon(m.spielHz).c_str(), m.schwingt ? 1 : 0,
                    hexVon(m.kesselSchwankung).c_str());
    }

    // die Daempfer der Posaune und Wah-Wah am Harmon
    {
        const BlechSpiel& s = faelle[0].s;
        const int mitte = (s.noteMin + s.noteMax) / 2;
        const std::string basis = "blech_Posaune_m" + std::to_string(mitte);
        for (int d = 0; d < static_cast<int>(s.daempfer.size()); ++d)
        {
            BlechAnschlag a = ton(mitte, 0.5);
            a.daempfer = d;
            zeile(basis + "_" + s.daempfer[static_cast<std::size_t>(d)].name, s, a);
            if (s.daempfer[static_cast<std::size_t>(d)].restZu > 0.0)
            {
                a.wah = {{0.0, 0.0}, {0.15, 0.0}, {0.25, 1.0}};
                zeile(basis + "_" + s.daempfer[static_cast<std::size_t>(d)].name + "_wah", s, a);
            }
        }
    }

    // die Bezuege
    for (const Fall& f : faelle)
    {
        const int mitte = (f.s.noteMin + f.s.noteMax) / 2;
        const double icBezug = bezugMit(f.s, mitte, 0.5);
        if (hexVon(icBezug) != hexVon(f.s.ausgangBezug))
        {
            ++fehler;
            std::printf("# FEHLER: %s normiere hier anders als in der Vorgabe\n", f.name);
        }
        std::printf("bezug %s %s %.17g\n", f.name, hexVon(f.s.ausgangBezug).c_str(), f.s.ausgangBezug);
        const double lv = bezugMit(f.s, mitte, 1.0);
        std::printf("bezugLv %s %s %.17g\n", f.name, hexVon(lv).c_str(), lv);
    }

    // die Kurven
    for (const Fall& f : faelle)
    {
        kurve(f.name, "lippeJeNote", f.s.lippeJeNote);
        kurve(f.name, "lippeJeNoteLeise", f.s.lippeJeNoteLeise);
        kurve(f.name, "lippeJeNoteLaut", f.s.lippeJeNoteLaut);
        kurve(f.name, "zugJeNote", f.s.zugJeNote);
        kurve(f.name, "schwelleJeNote", f.s.schwelleJeNote);
    }
    std::printf("# IC-Abdruecke und normiere nachgerechnet: %s\n", fehler == 0 ? "gleich fuer alle drei" : "UNGLEICH");
    return fehler == 0 ? 0 : 1;
}
