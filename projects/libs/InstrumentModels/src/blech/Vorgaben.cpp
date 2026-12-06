/**
 * @file Vorgaben.cpp
 * @brief InstrumentModels, Klasse 7: Vorgaben — Posaune, Alphorn, Trompete (IC; die Gerueste Tuba, Horn, Didgeridoo
 *        ohne Ton sind nicht uebernommen, Uebernahme-Journal J92)
 *
 * Belegkraft: *Quelle* (nachgelesen IC Session 1: Willemsen et al. 2021 Tab. 1 S. 157, Marcinnò et al. 2026 Tab. 3
 * S. 18, Petiot et al. 2023 Tab. 1 S. 376 Mundruck), *nur Bericht* (`recherche/2026-10-26_physik_spielweisen.md`,
 * `…_alphorn_didgeridoo.md`), *Rechnung*, *offen*. Tabelle: `klassen/Klasse 7 - Lippe und Rohr/modell.md`.
 *
 * Uebernommen aus IC `rechnung/klassen/07_lippe_rohr/Vorgaben.cpp` (Vorlage unter `harvest/`), die Werte wortgleich;
 * geaendert (34m-2, J92): ungestimmt — die Stimmung (`Stimmung.inc`) und `normiere` setzt `InstrumentTuneTool`
 * (IK2-11 a, IK2-10 a); ohne `kennzeichen`; die Namen der Daempfer stehen im Kommentar.
 */
#include "InstrumentModels/blech/Blech.hpp"

#include <cmath>
#include <numbers>

namespace lumi::kern::blech
{

namespace
{

/// Ein Schallstueck als Bessel-Horn r(x) ∝ (d1 + L − x)^(−ε) von r0 auf r1 (Benade, Lehrbuch — offen: das Profil der
/// Quelle fehlt, nur Anfangs- und Endradius), in `stuecke` Kegelstuempfe.
std::vector<Abschnitt> besselHorn(double laengeM, double r0, double r1, double eps, int stuecke = 60)
{
    const double d1 = laengeM / (std::pow(r1 / r0, 1.0 / eps) - 1.0);
    const auto r = [&](double x) { return r1 * std::pow((d1 + laengeM - x) / d1, -eps); };
    std::vector<Abschnitt> a;
    for (int i = 0; i < stuecke; ++i)
    {
        const double x0 = laengeM * i / stuecke, x1 = laengeM * (i + 1) / stuecke;
        a.push_back({x1 - x0, r(x0), r(x1)});
    }
    return a;
}

}  // namespace

BlechSpiel baueVorgabePosaune()
{
    BlechSpiel s;
    s.name = "Posaune";
    s.noteMin = 40;  // E2 … F5 (Tenorposaune, offen)
    s.noteMax = 77;
    // Willemsen, Bilbao, Ducceschi, Serafin 2021 (DAFx20in21), Tab. 1 S. 157 (nachgelesen; „Geometry of a measured
    // trombone taken from [16]“ = Smyth & Scott 2011): Innenzug 70,8 cm r 0,69; Aussenzug ausgezogen 53 r 0,72 (zweimal);
    // Zugbogen 17,7 r 0,74; Innenzug 71,1 r 0,69; Schwanenhals 24,1 r 0,71; Stimmzug 25,4 r 0,75 → 1,07; Schallstueck
    // 50,2 r 1 → 10,8. Der Zylinder: die Zugrohre mit dem mittleren Radius 0,7 cm (Rechnung, offen: die Spruenge
    // 0,69/0,72/0,74 fehlen); der Zug fuegt zweimal den Aussenzug hinzu (0 … 1,06 m; Gesamtlaenge 2,593–3,653 m, Tab. 2)
    s.zylinderRadiusM = 0.007;
    s.zylinderGrundM = 0.708 + 0.177 + 0.711;
    s.zugMaxM = 2.0 * 0.53;
    s.rest.abschnitte = {{0.241, 0.0071, 0.0071}, {0.254, 0.0075, 0.0107}};
    for (const Abschnitt& a : besselHorn(0.502, 0.010, 0.108, 0.7)) s.rest.abschnitte.push_back(a);
    s.rest.herkunft = "Willemsen et al. 2021 Tab. 1 (nachgelesen); das Profil des Schallstuecks als Bessel-Horn ε = 0,7 (offen)";
    s.kesselM3 = 11.6e-6;  // Boutin 2013: Kesselvolumen „11.6 cm³“ (nur Bericht, Wortlaut im Bericht)
    // die Lippe: Breite 0,01 m, Ruhespalt H0 = 2,9·10⁻⁴ m (Willemsen Tab. 2, nur Bericht); µ = 1,3 kg/m², Q = 5
    // (Petiot et al. 2023 Tab. 2 an der Trompete, nur Bericht — uebertragen, offen)
    s.lippeBreiteM = 0.01;
    s.lippeSpaltM = 2.9e-4;
    s.lippeMasseJeFlaeche = 1.3;
    s.lippeGuete = 5.0;
    // der Druck: 500 bis 14 000 Pa (Petiot Tab. 1: „500 to 14000“, nachgelesen; Willemsen Tab. 2 nennt bis 6000 Pa —
    // nur Bericht — die hohe Lage spricht darunter im Modell nicht an); je Note der Weg ueber die Schwelle (stimme)
    s.druckMinPa = 500.0;
    s.druckMaxPa = 14000.0;
    s.beta = 1.2;
    // Daempfer (T3b a): Straight mit der Stoerresonanz um 77 Hz (nur Bericht), Cup −20 dB um 1 kHz (nur Bericht) —
    // als Helmholtz-Zweig mit Restflaeche; Werte offen. Wah-Wah am Harmon: die Hand schliesst den Stiel bis auf ein
    // Fuenftel der Restflaeche (0,01 — offen)
    s.daempfer = {{77.0, 5.0, 0.1}, {1000.0, 2.0, 0.1}, {1500.0, 3.0, 0.05, 0.01}};  // Straight, Cup, Harmon
    bereite(s);
    return s;
}

BlechSpiel baueVorgabeAlphorn()
{
    BlechSpiel s;
    s.name = "Alphorn";
    s.noteMin = 42;  // Fis-Horn: Naturtoene ab 92 Hz bis 556 Hz (Marcinnò Tab. 1 S. 10, nur Bericht) — 42 … 73
    s.noteMax = 73;
    // Marcinnò et al. 2026 (arXiv 2607.22823), Tab. 3 S. 18 (nachgelesen), Horn 3: L1 … L4 = 539,92 / 844,91 / 754,84 /
    // 444,94 mm, R2 … R4 = 16,00 / 28,50 / 44,00 mm; R1 und das Ende des Bechers stehen nicht in der Tabelle — R1 aus
    // der Bohrung des Mundstuecks 5,5 mm (Lechgold, nur Bericht), der Becher 0,5 m von 44 auf 90 mm (Abb. 3b,
    // abgelesen, ungefaehr) als Bessel-Horn (offen)
    s.zylinderRadiusM = 0.00275;
    s.zylinderGrundM = 0.01;  // kein Zylinder: ein Zentimeter am Mundstueck traegt die Schleife
    s.zugMaxM = 0.0;
    s.rest.abschnitte = {{0.53992, 0.00275, 0.016}, {0.84491, 0.016, 0.0285}, {0.75484, 0.0285, 0.044}, {0.44494, 0.044, 0.044}};
    // die vierte Laenge endet bei R4 (Tab. 3 hat R2–R4 an den Enden von Kegel 1–3); Kegel 4 als Zylinder bis zum Becher (offen)
    for (const Abschnitt& a : besselHorn(0.5, 0.044, 0.090, 0.7)) s.rest.abschnitte.push_back(a);
    s.rest.verluste = true;
    s.rest.herkunft = "Marcinnò et al. 2026 Tab. 3 (nachgelesen); R1, Becher offen";
    // Kessel: Halbkugel mit 19 mm (Lechgold „19 mm Kesselinnendurchmesser“, nur Bericht): (π/12)·d³ (Rechnung)
    s.kesselM3 = std::numbers::pi / 12.0 * std::pow(0.019, 3);
    s.lippeBreiteM = 0.01;
    s.lippeSpaltM = 2.9e-4;
    s.lippeMasseJeFlaeche = 1.3;
    s.lippeGuete = 5.0;
    s.druckMinPa = 500.0;
    s.druckMaxPa = 14000.0;
    s.beta = 1.2;  // fast ohne Zylinder: das Schmettern bleibt schwach (Myers: B klein bei konischen Bohrungen, nur Bericht)
    bereite(s);
    return s;
}

BlechSpiel baueVorgabeTrompete()
{
    BlechSpiel s;
    s.name = "Trompete";
    s.noteMin = 54;  // klingend F♯3 … A♯5 (offen)
    s.noteMax = 82;
    // Soares, Cochelin, Fréour, Vergez, Arimoto, Acta Acustica 2025, 9, 68, Abb. 4 S. 9 (nachgelesen, CC BY 4.0): die
    // vereinfachte B♭-Trompete in sieben Abschnitten („approximates the bore geometry of a typical Bb trumpet“, als
    // Prototyp gebaut und gemessen), Punkte 1 … 8: r = 8 / 8 / 2 / 5 / 5 / 15 / 20 / 60 mm bei z = −1355 / −1345 / −1340 /
    // −1270 / −430 / −80 / −40 / 0 mm. Kessel (1–2), Kehle (2–3) und Seele (3–4) als ein Volumen am Eingang (Rechnung:
    // 2,01 + 0,44 + 2,86 = 5,31 cm³; als Zylinder mit r = 5 mm waeren das 68 mm statt 85 mm — offen), der Zylinder 4–5
    // traegt die Ventile, 5–8 der Rest bis zum Becher
    const auto kegelVolumen = [](double h, double r0, double r1) { return std::numbers::pi * h / 3.0 * (r0 * r0 + r0 * r1 + r1 * r1); };
    s.kesselM3 = kegelVolumen(0.010, 0.008, 0.008) + kegelVolumen(0.005, 0.008, 0.002) + kegelVolumen(0.070, 0.002, 0.005);
    s.zylinderRadiusM = 0.005;
    s.zylinderGrundM = 1.270 - 0.430;
    s.zugMaxM = 0.0;
    s.rest.abschnitte = {{0.350, 0.005, 0.015}, {0.040, 0.015, 0.020}, {0.040, 0.020, 0.060}};
    s.rest.verluste = true;
    s.rest.herkunft = "Soares et al. 2025 Abb. 4 (nachgelesen)";
    // die Ventile: 2 / 1 / 3 Halbtoene, je L·(2^(k/12) − 1) mit der Laenge der Bohrung L = 1,355 m (Rechnung — die
    // Verlaengerung echter Ventilzuege und der Fehler der Kombinationen offen)
    const double l = 1.355;
    s.ventilM = {l * (std::exp2(2.0 / 12.0) - 1.0), l * (std::exp2(1.0 / 12.0) - 1.0), l * (std::exp2(3.0 / 12.0) - 1.0)};
    // die Lippe wie bei der Posaune (µ, Q: Petiot et al. 2023 Tab. 2 an der Trompete, nur Bericht; Breite und Ruhespalt
    // von der Posaune uebertragen — offen); der Druck 500 … 14 000 Pa (Petiot et al. 2023 Tab. 1, nachgelesen: Trompete)
    s.lippeBreiteM = 0.01;
    s.lippeSpaltM = 2.9e-4;
    s.lippeMasseJeFlaeche = 1.3;
    s.lippeGuete = 5.0;
    s.druckMinPa = 500.0;
    s.druckMaxPa = 14000.0;
    s.beta = 1.2;
    bereite(s);
    return s;
}

}  // namespace lumi::kern::blech
