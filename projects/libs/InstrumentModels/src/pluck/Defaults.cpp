/**
 * @file Vorgaben.cpp
 * @brief InstrumentModels, Kern `pluckedString` Rechenfassung 2: die Vorgaben der fuenf Instrumente (34k-7d-4 (c); die Saiten
 *        aus `zupf/Saiten`, der Zupf nach GZ6 a, GZ10 a, GZ13 a, KQ30 a, ZW1 a, ZD1 a, ZD1-1 a, ZD2 a, das Notenende nach ZN1 a)
 *
 * Dieselben Zahlen wie der Bezug `werte/zupf_pruefstand.txt` (`proben/2026-11-26_S222_bezug_zupf.py`, `eingaben`). Die
 * Fassung aus IC (Rechenfassung 1, Uebernahme-Journal J77) stand hier bis S224 (ZB1 a). Ungestimmt: die Tafel des
 * Umlauf-Filters und der Bezug kommen aus `InstrumentTuneTool` (ZK1 a, IK2-10 a).
 */
#include "InstrumentModels/pluck/Pluck.hpp"

#include <cmath>
#include <iterator>
#include <utility>

namespace lumi::core_models::pluck
{

namespace
{

/// Gitarre, Laute, Oud: der Umfang aus dem Satz (die tiefste leere Saite bis zum hoechsten Bund der hoechsten).
void keyRangeFromSet(PluckPerformance& s)
{
    s.noteMin = s.stringSet.courses.front().openNote;
    s.noteMax = s.stringSet.courses.back().openNote + s.stringSet.frets;
}

/// ZG9 a: ohne Saitensatz keine Saitenlage (Harfe, Cembalo; jede Kurve der Tafel traegt Punkte).
void withoutStringAction(PluckPerformance& s)
{
    s.stringAction = constantCurve(0.0, EvidenceLevel::Open, "ohne Saitensatz keine Saitenlage (ZG9 a)", s.noteMin, s.noteMax);
    s.stringAction.sources = {"lumiviz"};
}

/// ZW1 a: 16 cm vom Steg, fuer alle Buende gleich.
void fixPluckPoint(PluckPerformance& s)
{
    s.pluckPoint = constantCurve(0.16, EvidenceLevel::Source,
                              "16 cm vom Steg fuer alle Buende (ZW1 a; Traube 2004 Abschn. 3.1, 3.3; Scherrer 2013 Abb. 3.7, Tab. 2.1)",
                              s.noteMin, s.noteMax);
    s.pluckPoint.sources = {"traube2004", "scherrer2013"};
}

/// QM1 a (S243): die Quellen der Saiten je Taste (alle Kurven, die `setzeSaitenJeTaste` setzt).
void sourcesOfStrings(PluckPerformance& s, const std::vector<std::string>& sources)
{
    for (Curve* k : {&s.length, &s.tension, &s.mass, &s.bendingStiffness, &s.lossBending, &s.lossInner, &s.lossAir, &s.diameter,
                     &s.density, &s.pluckPoint})
        k->sources = sources;
}

/// S243 (34k-9): eine Kurve, die das Instrument nicht liest, traegt die Werte des Cembalos als Platzhalter — dieselben
/// Zahlen, die die Tafel sonst als Ersatz einsetzt (KS1 a), aber mit eigener Herkunft statt der des Cembalos.
void placeholder(Curve& k, const Curve& fromHarpsichord, const char* reason)
{
    k = fromHarpsichord;
    k.evidenceLevel = EvidenceLevel::Open;
    k.origin = std::string("not used: ") + reason + "; the values of the harpsichord as a placeholder";
    k.sources = {"lumiviz"};
}

/// S304 (RG1 a): ohne Register — die Kurven des 4' tragen einen Punkt als Platzhalter (jede Kurve der Tafel traegt Punkte).
void withoutRegisters(PluckPerformance& s)
{
    const KeyString c = harpsichordFourFoot(60);
    const std::pair<Curve*, double> all[] = {{&s.fourLength, c.length},         {&s.fourTension, c.values.tension},
                                              {&s.fourMass, c.values.mass},     {&s.fourBendingStiffness, c.values.bendingStiffness},
                                              {&s.fourLossBending, c.values.lossBending},
                                              {&s.fourDiameter, c.values.diameter},
                                              {&s.fourDensity, c.values.density},   {&s.fourPluckPoint, c.pluckPoint}};
    for (const auto& [k, value] : all)
    {
        *k = curveFromPoints({{60, value}}, EvidenceLevel::Open, "not used: only the harpsichord has registers (RG1 a); its 4' string at C4 as a placeholder");
        k->sources = {"lumiviz"};
    }
}

/// S304 (GZ12 a, RG1 a bis RG3 a): zweites 8' und 4' des Cembalos.
void registersOfHarpsichord(PluckPerformance& s)
{
    s.hasRegisters = true;
    Curve* all[] = {&s.fourLength, &s.fourTension, &s.fourMass, &s.fourBendingStiffness, &s.fourLossBending, &s.fourDiameter, &s.fourDensity, &s.fourPluckPoint};
    for (Curve* k : all)
    {
        k->evidenceLevel = EvidenceLevel::Source;
        k->origin = "the 4' strings: lengths after Hubbard / Di Veroli at six keys, logarithmic between (fits Taskin 1769: c 605, c' 337, c'' 163 mm); "
                      "wire of the Taskin 1769 (Di Veroli Tab. 7, 8; density and E assumed); loss like the 8' — GZ12 a";
        k->sources = {"diveroli2011", "lumiviz"};
    }
    s.fourPluckPoint.origin = "the share of the 8' of the same key times the ratio of the shares 4' / 8' on a copy after Ruckers (Fletcher & Beebe 2010 "
                             "Fig. 8.4, read from the figure), at most the middle — RG3 a";
    s.fourPluckPoint.sources = {"fletcher-beebe2010", "diveroli2011"};
    for (int t = s.noteMin; t <= s.noteMax; ++t)
    {
        const KeyString v = harpsichordFourFoot(t);
        const double w[] = {v.length, v.values.tension, v.values.mass, v.values.bendingStiffness, v.values.lossBending, v.values.diameter, v.values.density, v.pluckPoint};
        for (std::size_t i = 0; i < std::size(all); ++i) all[i]->points.push_back({t, w[i]});
    }
    s.sympatheticResonance = SympatheticResonance::Register;  // GZ8 a
}

/// Gitarre, Laute, Oud: die Saiten je Taste liest das Instrument nicht, der Saitensatz geht vor (ZG2 a).
void stringsAsPlaceholder(PluckPerformance& s)
{
    const PluckPerformance c = buildDefaultHarpsichord();
    const char* reason = "the string set holds the strings (ZG2 a)";
    placeholder(s.length, c.length, reason);
    placeholder(s.tension, c.tension, reason);
    placeholder(s.mass, c.mass, reason);
    placeholder(s.bendingStiffness, c.bendingStiffness, reason);
    placeholder(s.lossBending, c.lossBending, reason);
    placeholder(s.lossInner, c.lossInner, reason);
    placeholder(s.lossAir, c.lossAir, reason);
    placeholder(s.diameter, c.diameter, reason);
    placeholder(s.density, c.density, reason);
    withoutRegisters(s);
}

/// Ohne `kraftGegeben` liest der Kern die Kraft je Taste nicht (Zupf nach Auslenkung).
void forceAsPlaceholder(PluckPerformance& s)
{
    placeholder(s.force, buildDefaultHarpsichord().force, "plucked by displacement (pluckBy)");
}

}  // namespace

PluckPerformance buildDefaultHarpsichord()
{
    PluckPerformance s;
    s.name = "harpsichord";
    s.noteMin = 29;  // FF … f³ (Taskin 1769)
    s.noteMax = 89;
    setStringsPerKey(s, [](int t) { return std::optional<KeyString>(harpsichordString(t)); }, EvidenceLevel::Source,
                       "ein 8′ je Taste: Mensur und Zupfpunkt des Taskin 1769 an elf Tasten, dazwischen logarithmisch; Draht nach Di Veroli "
                       "(Tab. 7, 8; Dichte und E Annahme); Verlust: Luft nach Stokes, Biegung η = 0,001 (Annahme) — KQ2 a, GZ12 a");
    sourcesOfStrings(s, {"diveroli2011", "lumiviz"});
    s.forceGiven = true;
    std::vector<NoteValue> force;
    for (int t = s.noteMin; t <= s.noteMax; ++t) force.push_back({t, 1.07 * std::pow(10.0, -2.8 / 20.0 * (t - 60) / 12.0)});
    s.force = Curve{force, {}, EvidenceLevel::Source,
                    "1,07 N an C4 bei ff, −2,8 dB je Oktave (KQ30 a: Chadefaux u. a. 2013 Tab. 1/2 S. 158 an G4; Form GZ13 a angepasst an "
                    "fuenf VCSL-Cembali)",
                    {"chadefaux2013", "vcsl-zupf"}};
    s.levelPerVelocityLevel = 1.0 / 18.0;  // GZ10 a: bis pp (Stufe −18) 1 dB weniger
    s.tiltPerVelocityLevel = 0.0;
    s.angleDegrees = 20.0;
    s.width = 0.003;
    s.tempo = 0.0;
    s.dampS = 0.06;
    s.impulseMomentum = 0.0038;        // GZ10 a, KQ30 a, KQ75 a: 3,8 mN s bei ff
    s.impulseWidth = 0.0004;
    s.impulsePerVelocityLevel = 10.0 / 9.0;   // ff, mf, pp = Stufe 0, −9, −18: je 10 dB
    withoutStringAction(s);
    registersOfHarpsichord(s);
    return s;
}

PluckPerformance buildDefaultHarp()
{
    PluckPerformance s;
    s.name = "concert_harp";
    s.noteMin = 25;  // die Tasten mit Stegpunkt (KQ22 a)
    s.noteMax = 104;
    setStringsPerKey(s, [](int t) { return harpString(t); }, EvidenceLevel::Source,
                       "46 Saiten nach Bell 1988 Tab. 2.1 / 2.2 (Nylon, Darm, Metall; Kupfer als voller Ring Annahme), je Taste ueber die "
                       "Pedale in der Mitte (KQ22 a); Zupfort 0,36 der Laenge (Chadefaux u. a. 2012); Verluste der Metallsaiten an der "
                       "VCSL-Harfe angepasst unter der Grenze aus Le Carrou u. a. 2009 (HM2 a); die TU-Harfe nur als Gegenprobe (S243, QL2 a: "
                       "dieselben Werte allein an VCSL)");
    sourcesOfStrings(s, {"bell1988", "lecarrou2009", "vcsl-zupf"});
    s.pluckPoint.sources = {"chadefaux2012"};
    forceAsPlaceholder(s);
    s.displacement = 0.004;  // Chadefaux u. a. 2012
    s.levelPerVelocityLevel = 1.0;  // ZD1 a, ZD1-1 a
    s.tiltPerVelocityLevel = 0.0;
    s.angleDegrees = 25.0;
    s.width = 0.0075;
    s.tempo = 2.0;  // m/s beim Abloesen, als verteilter Kraftstoss (S222)
    s.dampS = 0.15;
    s.sympatheticResonance = SympatheticResonance::OctavesFifthsFourths;  // GZ8 a, PD2 a
    s.sympatheticToHz = 2000.0;                          // LS3-2-1 a: Grenze aus dem Messfall LS3 (S254); nur die Harfe (LS3-2-3 a)
    s.hasPedals = true;                                    // PD1 a, das Diagramm in C-Dur
    withoutStringAction(s);
    withoutRegisters(s);
    return s;
}

PluckPerformance buildDefaultGuitar()
{
    PluckPerformance s;
    s.name = "classical_guitar";
    s.stringSet = guitarStringSet();
    keyRangeFromSet(s);
    stringsAsPlaceholder(s);
    forceAsPlaceholder(s);
    fixPluckPoint(s);
    s.displacement = 0.004;  // GZ6 a: Pavlidou 1997 nach Scherrer 2013 Tab. 2.1
    s.levelPerVelocityLevel = 1.0;
    s.tiltPerVelocityLevel = 0.16;  // GZ6 a, angepasst an Iowa MIS
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: Saitenlage am 12. Bund je Saite, Sattel 0,41 mm ueber der Bundebene
    s.stringAction = curveFromPoints({{40, 0.0037}, {45, 0.0036}, {50, 0.0035}, {55, 0.0033}, {59, 0.0032}, {64, 0.0029}}, EvidenceLevel::Source,
                                   "am 12. Bund je Saite 6 … 1: 3,7 / 3,6 / 3,5 / 3,3 / 3,2 / 2,9 mm (Lee 2024 S. 3, „medium“; gemessen Median 2,8 mm an "
                                   "50 Gitarren, Mores 2021 S. 1) — ZG8 a, ZG9 a, Bericht 39");
    s.stringAction.sources = {"lee2024", "mores2021"};
    s.stringActionNut = 0.00041;
    s.stringActionAt = 12.0;
    return s;
}

PluckPerformance buildDefaultGuitar6D()
{
    PluckPerformance s = buildDefaultGuitar();
    s.name = "classical_guitar_6d";
    s.stringSet = guitar6DStringSet();
    keyRangeFromSet(s);
    fixPluckPoint(s);  // der Umfang beginnt jetzt bei D2
    // die Saitenlage gehoert zur Saite, nicht zu ihrer Stimmung: die sechste an ihrer leeren Taste D2
    s.stringAction.points.front().note = s.stringSet.courses.front().openNote;
    return s;
}

PluckPerformance buildDefaultLute()
{
    PluckPerformance s;
    s.name = "lute";
    s.stringSet = luteStringSet();
    keyRangeFromSet(s);
    stringsAsPlaceholder(s);
    forceAsPlaceholder(s);
    fixPluckPoint(s);
    // LI3 a (S239): von der Gitarre uebertragen (Pavlidou 1997); bis S238 2 mm ohne Quelle — die linke Hand (Saitenlage,
    // Pull-off in mm) lag damit gegen den Zupf doppelt so hoch wie an der Gitarre
    s.displacement = 0.004;
    s.levelPerVelocityLevel = 1.0;  // ZD2 a: wie die Gitarre, uebertragen
    s.tiltPerVelocityLevel = 0.16;
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: am 9. Bund Bass 4,5 mm, Diskant 2,8 mm, dazwischen linear in der Taste der leeren Saite
    s.stringAction = curveFromPoints({{s.stringSet.courses.front().openNote, 0.0045}, {s.stringSet.courses.back().openNote, 0.0028}}, EvidenceLevel::Source,
                                   "am 9. Bund 4,5 mm im Bass, 2,8 mm im Diskant (Vorreiter, Werkstattregel), dazwischen linear in der Taste der "
                                   "leeren Saite (Annahme) — ZG8 a, ZG9 a, Bericht 39");
    s.stringAction.sources = {"vorreiter-lute", "lumiviz"};
    s.stringActionNut = 0.00041;  // von der Gitarre uebertragen (Annahme)
    s.stringActionAt = 9.0;
    return s;
}

PluckPerformance buildDefaultOud()
{
    PluckPerformance s;
    s.name = "oud";
    s.stringSet = oudStringSet();
    keyRangeFromSet(s);
    stringsAsPlaceholder(s);
    forceAsPlaceholder(s);
    fixPluckPoint(s);
    s.displacement = 0.004;  // LI3 a (S239): von der Gitarre uebertragen, wie die Laute
    s.levelPerVelocityLevel = 1.0;  // ZD2 a
    s.tiltPerVelocityLevel = 0.16;
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: 1,0 mm am Sattel, 3,5 … 4,0 mm am Halsansatz (ueber dem Griffbrett), der Ansatz an der Quinte (Annahme)
    s.stringAction = curveFromPoints({{s.stringSet.courses.front().openNote, 0.0040}, {s.stringSet.courses.back().openNote, 0.0035}}, EvidenceLevel::Source,
                                   "am Halsansatz 3,5 – 4,0 mm ueber dem Griffbrett (Aydin-Tutak-Werkstatt), 4,0 im Bass und 3,5 im Diskant "
                                   "(Annahme); der Ansatz an der Quinte (Annahme: der Hals ein Drittel der Mensur) — ZG8 a, ZG9 a, Bericht 39");
    s.stringAction.sources = {"aydin-tutak-oud", "lumiviz"};
    s.stringActionNut = 0.0010;
    s.stringActionAt = 7.0;
    return s;
}

}  // namespace lumi::kern::zupf
