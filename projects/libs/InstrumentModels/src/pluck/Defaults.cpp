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

namespace lumi::core_models::zupf
{

namespace
{

/// Gitarre, Laute, Oud: der Umfang aus dem Satz (die tiefste leere Saite bis zum hoechsten Bund der hoechsten).
void umfangAusSatz(ZupfSpiel& s)
{
    s.noteMin = s.satz.choere.front().leer;
    s.noteMax = s.satz.choere.back().leer + s.satz.buende;
}

/// ZG9 a: ohne Saitensatz keine Saitenlage (Harfe, Cembalo; jede Kurve der Tafel traegt Punkte).
void ohneSaitenlage(ZupfSpiel& s)
{
    s.saitenlage = constantCurve(0.0, EvidenceLevel::Open, "ohne Saitensatz keine Saitenlage (ZG9 a)", s.noteMin, s.noteMax);
    s.saitenlage.sources = {"lumiviz"};
}

/// ZW1 a: 16 cm vom Steg, fuer alle Buende gleich.
void zupfortFest(ZupfSpiel& s)
{
    s.zupfort = constantCurve(0.16, EvidenceLevel::Source,
                              "16 cm vom Steg fuer alle Buende (ZW1 a; Traube 2004 Abschn. 3.1, 3.3; Scherrer 2013 Abb. 3.7, Tab. 2.1)",
                              s.noteMin, s.noteMax);
    s.zupfort.sources = {"traube2004", "scherrer2013"};
}

/// QM1 a (S243): die Quellen der Saiten je Taste (alle Kurven, die `setzeSaitenJeTaste` setzt).
void quellenDerSaiten(ZupfSpiel& s, const std::vector<std::string>& quellen)
{
    for (Curve* k : {&s.laenge, &s.zug, &s.masse, &s.biegesteife, &s.verlustBiegung, &s.verlustInnen, &s.verlustLuft, &s.durchmesser,
                     &s.dichte, &s.zupfort})
        k->sources = quellen;
}

/// S243 (34k-9): eine Kurve, die das Instrument nicht liest, traegt die Werte des Cembalos als Platzhalter — dieselben
/// Zahlen, die die Tafel sonst als Ersatz einsetzt (KS1 a), aber mit eigener Herkunft statt der des Cembalos.
void platzhalter(Curve& k, const Curve& vomCembalo, const char* grund)
{
    k = vomCembalo;
    k.evidenceLevel = EvidenceLevel::Open;
    k.origin = std::string("not used: ") + grund + "; the values of the harpsichord as a placeholder";
    k.sources = {"lumiviz"};
}

/// S304 (RG1 a): ohne Register — die Kurven des 4' tragen einen Punkt als Platzhalter (jede Kurve der Tafel traegt Punkte).
void ohneRegister(ZupfSpiel& s)
{
    const Tastensaite c = cembaloVierfuss(60);
    const std::pair<Curve*, double> alle[] = {{&s.vierLaenge, c.laenge},         {&s.vierZug, c.werte.zug},
                                              {&s.vierMasse, c.werte.masse},     {&s.vierBiegesteife, c.werte.biegesteife},
                                              {&s.vierVerlustBiegung, c.werte.verlustBiegung},
                                              {&s.vierDurchmesser, c.werte.durchmesser},
                                              {&s.vierDichte, c.werte.dichte},   {&s.vierZupfort, c.zupfort}};
    for (const auto& [k, wert] : alle)
    {
        *k = curveFromPoints({{60, wert}}, EvidenceLevel::Open, "not used: only the harpsichord has registers (RG1 a); its 4' string at C4 as a placeholder");
        k->sources = {"lumiviz"};
    }
}

/// S304 (GZ12 a, RG1 a bis RG3 a): zweites 8' und 4' des Cembalos.
void registerDesCembalos(ZupfSpiel& s)
{
    s.hatRegister = true;
    Curve* alle[] = {&s.vierLaenge, &s.vierZug, &s.vierMasse, &s.vierBiegesteife, &s.vierVerlustBiegung, &s.vierDurchmesser, &s.vierDichte, &s.vierZupfort};
    for (Curve* k : alle)
    {
        k->evidenceLevel = EvidenceLevel::Source;
        k->origin = "the 4' strings: lengths after Hubbard / Di Veroli at six keys, logarithmic between (fits Taskin 1769: c 605, c' 337, c'' 163 mm); "
                      "wire of the Taskin 1769 (Di Veroli Tab. 7, 8; density and E assumed); loss like the 8' — GZ12 a";
        k->sources = {"diveroli2011", "lumiviz"};
    }
    s.vierZupfort.origin = "the share of the 8' of the same key times the ratio of the shares 4' / 8' on a copy after Ruckers (Fletcher & Beebe 2010 "
                             "Fig. 8.4, read from the figure), at most the middle — RG3 a";
    s.vierZupfort.sources = {"fletcher-beebe2010", "diveroli2011"};
    for (int t = s.noteMin; t <= s.noteMax; ++t)
    {
        const Tastensaite v = cembaloVierfuss(t);
        const double w[] = {v.laenge, v.werte.zug, v.werte.masse, v.werte.biegesteife, v.werte.verlustBiegung, v.werte.durchmesser, v.werte.dichte, v.zupfort};
        for (std::size_t i = 0; i < std::size(alle); ++i) alle[i]->points.push_back({t, w[i]});
    }
    s.mitschwingen = Mitschwingen::Register;  // GZ8 a
}

/// Gitarre, Laute, Oud: die Saiten je Taste liest das Instrument nicht, der Saitensatz geht vor (ZG2 a).
void saitenAlsPlatzhalter(ZupfSpiel& s)
{
    const ZupfSpiel c = baueVorgabeCembalo();
    const char* grund = "the string set holds the strings (ZG2 a)";
    platzhalter(s.laenge, c.laenge, grund);
    platzhalter(s.zug, c.zug, grund);
    platzhalter(s.masse, c.masse, grund);
    platzhalter(s.biegesteife, c.biegesteife, grund);
    platzhalter(s.verlustBiegung, c.verlustBiegung, grund);
    platzhalter(s.verlustInnen, c.verlustInnen, grund);
    platzhalter(s.verlustLuft, c.verlustLuft, grund);
    platzhalter(s.durchmesser, c.durchmesser, grund);
    platzhalter(s.dichte, c.dichte, grund);
    ohneRegister(s);
}

/// Ohne `kraftGegeben` liest der Kern die Kraft je Taste nicht (Zupf nach Auslenkung).
void kraftAlsPlatzhalter(ZupfSpiel& s)
{
    platzhalter(s.kraft, baueVorgabeCembalo().kraft, "plucked by displacement (pluckBy)");
}

}  // namespace

ZupfSpiel baueVorgabeCembalo()
{
    ZupfSpiel s;
    s.name = "harpsichord";
    s.noteMin = 29;  // FF … f³ (Taskin 1769)
    s.noteMax = 89;
    setzeSaitenJeTaste(s, [](int t) { return std::optional<Tastensaite>(cembaloSaite(t)); }, EvidenceLevel::Source,
                       "ein 8′ je Taste: Mensur und Zupfpunkt des Taskin 1769 an elf Tasten, dazwischen logarithmisch; Draht nach Di Veroli "
                       "(Tab. 7, 8; Dichte und E Annahme); Verlust: Luft nach Stokes, Biegung η = 0,001 (Annahme) — KQ2 a, GZ12 a");
    quellenDerSaiten(s, {"diveroli2011", "lumiviz"});
    s.kraftGegeben = true;
    std::vector<NoteValue> kraft;
    for (int t = s.noteMin; t <= s.noteMax; ++t) kraft.push_back({t, 1.07 * std::pow(10.0, -2.8 / 20.0 * (t - 60) / 12.0)});
    s.kraft = Curve{kraft, {}, EvidenceLevel::Source,
                    "1,07 N an C4 bei ff, −2,8 dB je Oktave (KQ30 a: Chadefaux u. a. 2013 Tab. 1/2 S. 158 an G4; Form GZ13 a angepasst an "
                    "fuenf VCSL-Cembali)",
                    {"chadefaux2013", "vcsl-zupf"}};
    s.pegelJeStufe = 1.0 / 18.0;  // GZ10 a: bis pp (Stufe −18) 1 dB weniger
    s.neigungJeStufe = 0.0;
    s.winkelGrad = 20.0;
    s.breite = 0.003;
    s.tempo = 0.0;
    s.daempfenS = 0.06;
    s.stossImpuls = 0.0038;        // GZ10 a, KQ30 a, KQ75 a: 3,8 mN s bei ff
    s.stossBreite = 0.0004;
    s.stossJeStufe = 10.0 / 9.0;   // ff, mf, pp = Stufe 0, −9, −18: je 10 dB
    ohneSaitenlage(s);
    registerDesCembalos(s);
    return s;
}

ZupfSpiel baueVorgabeHarfe()
{
    ZupfSpiel s;
    s.name = "concert_harp";
    s.noteMin = 25;  // die Tasten mit Stegpunkt (KQ22 a)
    s.noteMax = 104;
    setzeSaitenJeTaste(s, [](int t) { return harfenSaite(t); }, EvidenceLevel::Source,
                       "46 Saiten nach Bell 1988 Tab. 2.1 / 2.2 (Nylon, Darm, Metall; Kupfer als voller Ring Annahme), je Taste ueber die "
                       "Pedale in der Mitte (KQ22 a); Zupfort 0,36 der Laenge (Chadefaux u. a. 2012); Verluste der Metallsaiten an der "
                       "VCSL-Harfe angepasst unter der Grenze aus Le Carrou u. a. 2009 (HM2 a); die TU-Harfe nur als Gegenprobe (S243, QL2 a: "
                       "dieselben Werte allein an VCSL)");
    quellenDerSaiten(s, {"bell1988", "lecarrou2009", "vcsl-zupf"});
    s.zupfort.sources = {"chadefaux2012"};
    kraftAlsPlatzhalter(s);
    s.auslenkung = 0.004;  // Chadefaux u. a. 2012
    s.pegelJeStufe = 1.0;  // ZD1 a, ZD1-1 a
    s.neigungJeStufe = 0.0;
    s.winkelGrad = 25.0;
    s.breite = 0.0075;
    s.tempo = 2.0;  // m/s beim Abloesen, als verteilter Kraftstoss (S222)
    s.daempfenS = 0.15;
    s.mitschwingen = Mitschwingen::OktavenQuintenQuarten;  // GZ8 a, PD2 a
    s.mitschwingenBisHz = 2000.0;                          // LS3-2-1 a: Grenze aus dem Messfall LS3 (S254); nur die Harfe (LS3-2-3 a)
    s.hatPedale = true;                                    // PD1 a, das Diagramm in C-Dur
    ohneSaitenlage(s);
    ohneRegister(s);
    return s;
}

ZupfSpiel baueVorgabeGitarre()
{
    ZupfSpiel s;
    s.name = "classical_guitar";
    s.satz = saitensatzGitarre();
    umfangAusSatz(s);
    saitenAlsPlatzhalter(s);
    kraftAlsPlatzhalter(s);
    zupfortFest(s);
    s.auslenkung = 0.004;  // GZ6 a: Pavlidou 1997 nach Scherrer 2013 Tab. 2.1
    s.pegelJeStufe = 1.0;
    s.neigungJeStufe = 0.16;  // GZ6 a, angepasst an Iowa MIS
    s.winkelGrad = 30.0;
    s.breite = 0.0075;
    s.daempfenS = 0.08;
    s.mitschwingen = Mitschwingen::LeereSaiten;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: Saitenlage am 12. Bund je Saite, Sattel 0,41 mm ueber der Bundebene
    s.saitenlage = curveFromPoints({{40, 0.0037}, {45, 0.0036}, {50, 0.0035}, {55, 0.0033}, {59, 0.0032}, {64, 0.0029}}, EvidenceLevel::Source,
                                   "am 12. Bund je Saite 6 … 1: 3,7 / 3,6 / 3,5 / 3,3 / 3,2 / 2,9 mm (Lee 2024 S. 3, „medium“; gemessen Median 2,8 mm an "
                                   "50 Gitarren, Mores 2021 S. 1) — ZG8 a, ZG9 a, Bericht 39");
    s.saitenlage.sources = {"lee2024", "mores2021"};
    s.saitenlageSattel = 0.00041;
    s.saitenlageBei = 12.0;
    return s;
}

ZupfSpiel baueVorgabeGitarre6D()
{
    ZupfSpiel s = baueVorgabeGitarre();
    s.name = "classical_guitar_6d";
    s.satz = saitensatzGitarre6D();
    umfangAusSatz(s);
    zupfortFest(s);  // der Umfang beginnt jetzt bei D2
    // die Saitenlage gehoert zur Saite, nicht zu ihrer Stimmung: die sechste an ihrer leeren Taste D2
    s.saitenlage.points.front().note = s.satz.choere.front().leer;
    return s;
}

ZupfSpiel baueVorgabeLaute()
{
    ZupfSpiel s;
    s.name = "lute";
    s.satz = saitensatzLaute();
    umfangAusSatz(s);
    saitenAlsPlatzhalter(s);
    kraftAlsPlatzhalter(s);
    zupfortFest(s);
    // LI3 a (S239): von der Gitarre uebertragen (Pavlidou 1997); bis S238 2 mm ohne Quelle — die linke Hand (Saitenlage,
    // Pull-off in mm) lag damit gegen den Zupf doppelt so hoch wie an der Gitarre
    s.auslenkung = 0.004;
    s.pegelJeStufe = 1.0;  // ZD2 a: wie die Gitarre, uebertragen
    s.neigungJeStufe = 0.16;
    s.winkelGrad = 30.0;
    s.breite = 0.0075;
    s.daempfenS = 0.08;
    s.mitschwingen = Mitschwingen::LeereSaiten;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: am 9. Bund Bass 4,5 mm, Diskant 2,8 mm, dazwischen linear in der Taste der leeren Saite
    s.saitenlage = curveFromPoints({{s.satz.choere.front().leer, 0.0045}, {s.satz.choere.back().leer, 0.0028}}, EvidenceLevel::Source,
                                   "am 9. Bund 4,5 mm im Bass, 2,8 mm im Diskant (Vorreiter, Werkstattregel), dazwischen linear in der Taste der "
                                   "leeren Saite (Annahme) — ZG8 a, ZG9 a, Bericht 39");
    s.saitenlage.sources = {"vorreiter-lute", "lumiviz"};
    s.saitenlageSattel = 0.00041;  // von der Gitarre uebertragen (Annahme)
    s.saitenlageBei = 9.0;
    return s;
}

ZupfSpiel baueVorgabeOud()
{
    ZupfSpiel s;
    s.name = "oud";
    s.satz = saitensatzOud();
    umfangAusSatz(s);
    saitenAlsPlatzhalter(s);
    kraftAlsPlatzhalter(s);
    zupfortFest(s);
    s.auslenkung = 0.004;  // LI3 a (S239): von der Gitarre uebertragen, wie die Laute
    s.pegelJeStufe = 1.0;  // ZD2 a
    s.neigungJeStufe = 0.16;
    s.winkelGrad = 30.0;
    s.breite = 0.0075;
    s.daempfenS = 0.08;
    s.mitschwingen = Mitschwingen::LeereSaiten;  // GZ3 a, GZ8 a
    // ZG8 a, ZG9 a: 1,0 mm am Sattel, 3,5 … 4,0 mm am Halsansatz (ueber dem Griffbrett), der Ansatz an der Quinte (Annahme)
    s.saitenlage = curveFromPoints({{s.satz.choere.front().leer, 0.0040}, {s.satz.choere.back().leer, 0.0035}}, EvidenceLevel::Source,
                                   "am Halsansatz 3,5 – 4,0 mm ueber dem Griffbrett (Aydin-Tutak-Werkstatt), 4,0 im Bass und 3,5 im Diskant "
                                   "(Annahme); der Ansatz an der Quinte (Annahme: der Hals ein Drittel der Mensur) — ZG8 a, ZG9 a, Bericht 39");
    s.saitenlage.sources = {"aydin-tutak-oud", "lumiviz"};
    s.saitenlageSattel = 0.0010;
    s.saitenlageBei = 7.0;
    return s;
}

}  // namespace lumi::kern::zupf
