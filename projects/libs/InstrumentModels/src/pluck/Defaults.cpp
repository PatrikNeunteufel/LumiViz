/**
 * @file Defaults.cpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the defaults of the five instruments (34k-7d-4
 *        (c); the strings from `pluck/Strings`, the pluck after GZ6 a, GZ10 a, GZ13 a, KQ30 a, ZW1 a, ZD1 a, ZD1-1 a, ZD2
 *        a, the end of the note after ZN1 a)
 *
 * The same numbers as the reference `werte/zupf_pruefstand.txt` (`proben/2026-11-26_S222_bezug_zupf.py`, `inputs`). The
 * version from IC (algorithm version 1, adoption journal J77) was here until S224 (ZB1 a). Untuned: the table of the
 * round-trip filter and the reference come from `InstrumentTuneTool` (ZK1 a, IK2-10 a).
 */
#include "InstrumentModels/pluck/Pluck.hpp"

#include <cmath>
#include <iterator>
#include <utility>

namespace lumi::core_models::pluck
{

namespace
{

/// Guitar, lute, oud: the key range from the set (the lowest open string up to the highest fret of the highest one).
void keyRangeFromSet(PluckPerformance& s)
{
    s.noteMin = s.stringSet.courses.front().openNote;
    s.noteMax = s.stringSet.courses.back().openNote + s.stringSet.frets;
}

/// ZG9 a: no string action without a string set (harp, harpsichord; every curve of the table carries points).
void withoutStringAction(PluckPerformance& s)
{
    s.stringAction = constantCurve(0.0, EvidenceLevel::Open, "ohne Saitensatz keine Saitenlage (ZG9 a)", s.noteMin, s.noteMax);
    s.stringAction.sources = {"lumiviz"};
}

/// ZW1 a: 16 cm from the bridge, the same for all frets.
void fixPluckPoint(PluckPerformance& s)
{
    s.pluckPoint = constantCurve(0.16, EvidenceLevel::Source,
                              "16 cm vom Steg fuer alle Buende (ZW1 a; Traube 2004 Abschn. 3.1, 3.3; Scherrer 2013 Abb. 3.7, Tab. 2.1)",
                              s.noteMin, s.noteMax);
    s.pluckPoint.sources = {"traube2004", "scherrer2013"};
}

/// QM1 a (S243): the sources of the strings per key (all curves that `setStringsPerKey` sets).
void sourcesOfStrings(PluckPerformance& s, const std::vector<std::string>& sources)
{
    for (Curve* k : {&s.length, &s.tension, &s.mass, &s.bendingStiffness, &s.lossBending, &s.lossInner, &s.lossAir, &s.diameter,
                     &s.density, &s.pluckPoint})
        k->sources = sources;
}

/// S243 (34k-9): a curve that the instrument does not read carries the values of the harpsichord as a placeholder — the
/// same numbers that the table otherwise inserts as a fallback (KS1 a), but with its own origin instead of that of the
/// harpsichord.
void placeholder(Curve& k, const Curve& fromHarpsichord, const char* reason)
{
    k = fromHarpsichord;
    k.evidenceLevel = EvidenceLevel::Open;
    k.origin = std::string("not used: ") + reason + "; the values of the harpsichord as a placeholder";
    k.sources = {"lumiviz"};
}

/// S304 (RG1 a): without registers — the curves of the 4' carry one point as a placeholder (every curve of the table
/// carries points).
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

/// S304 (GZ12 a, RG1 a to RG3 a): second 8' and 4' of the harpsichord.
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

/// Guitar, lute, oud: the instrument does not read the strings per key, the string set takes precedence (ZG2 a).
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

/// Without `forceGiven` the core does not read the force per key (pluck by displacement).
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
    s.levelPerVelocityLevel = 1.0 / 18.0;  // GZ10 a: down to pp (velocity level −18) 1 dB less
    s.tiltPerVelocityLevel = 0.0;
    s.angleDegrees = 20.0;
    s.width = 0.003;
    s.tempo = 0.0;
    s.dampS = 0.06;
    s.impulseMomentum = 0.0038;        // GZ10 a, KQ30 a, KQ75 a: 3.8 mN s at ff
    s.impulseWidth = 0.0004;
    s.impulsePerVelocityLevel = 10.0 / 9.0;   // ff, mf, pp = velocity level 0, −9, −18: 10 dB each
    withoutStringAction(s);
    registersOfHarpsichord(s);
    return s;
}

PluckPerformance buildDefaultHarp()
{
    PluckPerformance s;
    s.name = "concert_harp";
    s.noteMin = 25;  // the keys with a bridge point (KQ22 a)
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
    s.tempo = 2.0;  // m/s at release, as a distributed force impulse (S222)
    s.dampS = 0.15;
    s.sympatheticResonance = SympatheticResonance::OctavesFifthsFourths;  // GZ8 a, PD2 a
    s.sympatheticToHz = 2000.0;                          // LS3-2-1 a: limit from measurement case LS3 (S254); only the
                                                         // harp (LS3-2-3 a)
    s.hasPedals = true;                                    // PD1 a, the diagram in C major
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
    s.displacement = 0.004;  // GZ6 a: Pavlidou 1997 after Scherrer 2013 tab. 2.1
    s.levelPerVelocityLevel = 1.0;
    s.tiltPerVelocityLevel = 0.16;  // GZ6 a, fitted to Iowa MIS
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: string action at the 12th fret per string, nut 0.41 mm above the fret plane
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
    fixPluckPoint(s);  // the key range now starts at D2
    // the string action belongs to the string, not to its tuning: the sixth one at its open key D2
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
    // LI3 a (S239): transferred from the guitar (Pavlidou 1997); until S238 2 mm without a source — the left hand
    // (string action, pull-off in mm) was therefore twice as high relative to the pluck as on the guitar
    s.displacement = 0.004;
    s.levelPerVelocityLevel = 1.0;  // ZD2 a: like the guitar, transferred
    s.tiltPerVelocityLevel = 0.16;
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: at the 9th fret bass 4.5 mm, treble 2.8 mm, linear in between in the key of the open string
    s.stringAction = curveFromPoints({{s.stringSet.courses.front().openNote, 0.0045}, {s.stringSet.courses.back().openNote, 0.0028}}, EvidenceLevel::Source,
                                   "am 9. Bund 4,5 mm im Bass, 2,8 mm im Diskant (Vorreiter, Werkstattregel), dazwischen linear in der Taste der "
                                   "leeren Saite (Annahme) — ZG8 a, ZG9 a, Bericht 39");
    s.stringAction.sources = {"vorreiter-lute", "lumiviz"};
    s.stringActionNut = 0.00041;  // transferred from the guitar (assumption)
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
    s.displacement = 0.004;  // LI3 a (S239): transferred from the guitar, like the lute
    s.levelPerVelocityLevel = 1.0;  // ZD2 a
    s.tiltPerVelocityLevel = 0.16;
    s.angleDegrees = 30.0;
    s.width = 0.0075;
    s.dampS = 0.08;
    s.sympatheticResonance = SympatheticResonance::OpenStrings;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: 1.0 mm at the nut, 3.5 … 4.0 mm at the neck joint (above the fretboard), the joint at the fifth
    // (assumption)
    s.stringAction = curveFromPoints({{s.stringSet.courses.front().openNote, 0.0040}, {s.stringSet.courses.back().openNote, 0.0035}}, EvidenceLevel::Source,
                                   "am Halsansatz 3,5 – 4,0 mm ueber dem Griffbrett (Aydin-Tutak-Werkstatt), 4,0 im Bass und 3,5 im Diskant "
                                   "(Annahme); der Ansatz an der Quinte (Annahme: der Hals ein Drittel der Mensur) — ZG8 a, ZG9 a, Bericht 39");
    s.stringAction.sources = {"aydin-tutak-oud", "lumiviz"};
    s.stringActionNut = 0.0010;
    s.stringActionAt = 7.0;
    return s;
}

}  // namespace lumi::core_models::pluck
