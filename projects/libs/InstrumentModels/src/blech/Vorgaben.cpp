/**
 * @file Vorgaben.cpp
 * @brief InstrumentModels, Klasse 7, Rechenfassung 2 (34m-7b): Vorgaben — Posaune, Alphorn, Trompete
 *
 * Herleitung und Entscheide: `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md`, Konzept §6 (Teilplan 34m-7).
 * Bohrungen in `blech/Bohrungen` (LR7 a, LR22 a, LR19 a). Die Daempfer der Posaune und der Vokaltrakt wie in Rechenfassung
 * 1 (IC, Werte offen).
 */
#include "InstrumentModels/blech/Blech.hpp"
#include "InstrumentModels/blech/Bohrungen.hpp"

#include <cmath>

namespace lumi::kern::blech
{

namespace
{

/// Fis1, der Grundton der Naturtoene des Alphorns (LR10 a, Taste 30).
const double kFis1Hz = 440.0 * std::exp2((30 - 69) / 12.0);

double hzVon(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

/// 34m-10f-1: der Luftfluss der Posaune nach Fréour 2013 (Dissertation McGill, ein Spieler, Tenorposaune), abgelesen am
/// Seitenbild (Bericht `lippe-rohr/recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md` §1.3): Fig. 6.12 die
/// bequeme Staerke als mf (±0,005 l/s, f₀ ±5 Hz), Fig. 6.13 die Spanne pp → ff → pp, ihr Kleinstes als pp, ihr Groesstes
/// als ff (±0,02 l/s). Die Zuordnung „bequem = mf“ und „Spanne = pp … ff“ ist von Claude (S281).
std::vector<FlussPunkt> flussPosaune()
{
    return {
        // Fig. 6.12, bequeme Staerke (mf)
        {114.0, 0.0, 0.320, 0.0},
        {170.0, 0.0, 0.345, 0.0},
        {228.0, 0.0, 0.323, 0.0},
        {283.0, 0.0, 0.308, 0.0},
        {340.0, 0.0, 0.262, 0.0},
        {450.0, 0.0, 0.257, 0.0},
        {570.0, 0.0, 0.197, 0.0},
        // Fig. 6.13, kleinster und groesster Fluss je Ton (pp, ff)
        {114.0, 0.12, 0.0, 0.78},
        {168.0, 0.19, 0.0, 0.78},
        {228.0, 0.15, 0.0, 0.62},
        {283.0, 0.17, 0.0, 0.61},
        {340.0, 0.14, 0.0, 0.48},
        {450.0, 0.12, 0.0, 0.49},
    };
}

/// 34m-10f-3 (FS1 a): die gespielte Dynamik der Posaune je Taste — pp und mf aus der Iowa-Aufnahme 1997 gegen ff an derselben
/// Taste, ueber fuenf Nachbartasten gemittelt (DT2 a, S276: `lippe-rohr/proben/2026-12-15_S276_dynamiktafel_posaune.py`;
/// dieselben Zahlen wie `STUFEN_POSAUNE` in `asset/loop/make_ganze_stuecke.py`).
std::vector<DynamikPunkt> dynamikPosaune()
{
    return {
        {34, -20.2, -9.4, 0.0}, {41, -20.6, -9.1, 0.0}, {42, -21.1, -9.2, 0.0}, {43, -21.9, -9.0, 0.0},
        {44, -21.9, -8.8, 0.0}, {45, -21.7, -8.8, 0.0}, {46, -21.8, -8.7, 0.0}, {47, -21.3, -8.7, 0.0},
        {48, -21.5, -8.7, 0.0}, {49, -22.4, -9.1, 0.0}, {50, -22.9, -9.5, 0.0}, {51, -23.2, -9.8, 0.0},
        {52, -23.5, -10.0, 0.0}, {53, -23.6, -9.9, 0.0}, {54, -23.7, -10.0, 0.0}, {55, -24.0, -10.0, 0.0},
        {56, -24.2, -9.9, 0.0}, {57, -24.7, -9.5, 0.0}, {58, -24.3, -9.2, 0.0}, {59, -24.3, -8.9, 0.0},
        {60, -24.2, -8.8, 0.0}, {61, -23.8, -8.7, 0.0}, {62, -23.9, -8.8, 0.0}, {63, -23.4, -8.9, 0.0},
        {64, -22.3, -8.6, 0.0}, {65, -21.1, -8.4, 0.0}, {66, -20.3, -8.2, 0.0}, {67, -19.0, -7.7, 0.0},
        {68, -18.5, -7.6, 0.0}, {69, -18.0, -7.4, 0.0}, {70, -17.6, -7.2, 0.0}, {71, -17.4, -7.1, 0.0},
        {72, -17.1, -7.2, 0.0}, {73, -17.1, -7.2, 0.0}, {74, -17.1, -7.2, 0.0},
    };
}

/// 34m-10f-5 (ST1-1 a): die Streuung der Intonation je Teilton nach Bertsch 1998 Tab. 1 (35 Trompeter, klingend F3–F5, SD je
/// Ton gegen gleichstufig), je Teilton gemittelt (S281); ueber 6 wie 6, Teilton 1 wie 2 (`streuungCent`). An Posaune und
/// Alphorn als Annahme.
std::vector<StreuPunkt> streuungNachBertsch() { return {{2, 14.0}, {3, 9.9}, {4, 7.4}, {5, 6.7}, {6, 8.3}}; }

}  // namespace

BlechSpiel baueVorgabePosaune()
{
    BlechSpiel s;
    s.name = "Posaune";
    // LR17 a: der Pedalton B♭1 (34) und E2 … D5 ohne E2 (41 … 74)
    s.noteMin = 34;
    s.noteMax = 74;
    s.tasten.push_back({34, 0});
    for (int n = 41; n <= 74; ++n) s.tasten.push_back({n, 0});
    s.resonator = Resonator::Schleife;
    s.bohrung = posauneConn88H();
    s.mundstueckM = 0.07897;  // Braden Abb. 5.3: das Mundrohr ab x = 7,897 cm (Herleitung §7.3)
    s.zugMaxM = kZugConn88HM;
    // die Lippe nach LR8 a: Mattéoli u. a. 2021 Tab. 1 (µ = 1/0,11 kg/m², 12 mm) mit Guete 12 und H = 0,141 m·Hz / f_L
    s.lippeMasseJeFlaeche = 1.0 / 0.11;
    s.lippeGuete = 12.0;
    s.lippeBreiteM = 0.012;
    s.lippeSpaltM = 1.41e-3;
    s.lippeSpaltBeiHz = 100.0;
    s.lippeSpaltExponent = -1.0;
    s.beta = 1.2;
    // Daempfer (T3b a, IC): Straight um 77 Hz, Cup −20 dB um 1 kHz, Harmon mit Wah-Wah — Werte offen
    s.daempfer = {{77.0, 5.0, 0.1, 0.0, "straight"}, {1000.0, 2.0, 0.1, 0.0, "cup"}, {1500.0, 3.0, 0.05, 0.01, "harmon"}};
    // 34m-10d-2 (AT1 a, AT1-1 a, AT1-2 a): Schwankung gegen Iowa pp / ff und TU ff gesetzt (16 Saaten); mf als Mittel
    // von pp und ff (AT1-2 a). Proben `docs/modellierung/lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md`
    s.lippeStreuPp = 0.004, s.lippeStreuMf = 0.003, s.lippeStreuFf = 0.002;
    s.druckStreuPp = 0.05, s.druckStreuMf = 0.03, s.druckStreuFf = 0.01;
    s.streuEckPp = 1.0, s.streuEckMf = 1.0, s.streuEckFf = 1.0;
    // AT2-3 a: Turbulenz im Kessel, gegen Iowa pp / mf / ff und TU pp / ff je Oktave 250 Hz – 2 kHz gesetzt (4 Saaten,
    // RMS 5,1 dB; Messbericht §3g)
    s.strahlRauschenPp = 0.005, s.strahlRauschenMf = 0.003, s.strahlRauschenFf = 0.005;
    s.strahlRauschenQ = 3.0;
    s.strahlRauschenJeU = 8.0;
    s.fluss = flussPosaune();
    s.dynamikTafel = dynamikPosaune();
    s.rohrGrundHz = 440.0 * std::exp2((34 - 69) / 12.0);  // ST1-1 a: B♭1, die Tenorposaune in B♭ ohne Zug
    s.streuung = streuungNachBertsch();
    bereite(s);
    return s;
}

BlechSpiel baueVorgabeAlphorn()
{
    BlechSpiel s;
    s.name = "Alphorn";
    // LR19 a: die Naturtoene 2 … 21 auf ihren Tasten (Herleitung §6.1); sie klingen auf n · Fis1 (LR10 a)
    constexpr int tasten[20] = {42, 49, 54, 58, 61, 64, 66, 68, 70, 72, 73, 74, 76, 77, 78, 79, 80, 81, 82, 83};
    s.noteMin = 42;
    s.noteMax = 83;
    for (int n = 2; n <= 21; ++n) s.tasten.push_back({tasten[n - 2], n});
    s.naturGrundHz = kFis1Hz;
    s.resonator = Resonator::Modal;
    // die ganze Bohrung als Eingang (der modale Resonator teilt sie nicht)
    s.bohrung.eingang = alphorn();
    s.bohrung.zylinderRadiusM = s.bohrung.eingang.abschnitte.back().radiusAusM;
    s.bohrung.zylinderLaengeM = 0.0;
    s.bohrung.rest = Bohrung{};
    s.bohrung.rest.ende = Abschluss::Unbeflanscht;
    s.bohrung.herkunft = s.bohrung.eingang.herkunft;
    s.mundstueckM = 0.100;  // Schneider 1995
    s.modalPole = 117;      // RT3 e: alle Pole unter 6 kHz der Bohrung nach LR11-2 a (wie die Bank des Ausgangs); vorher 32 (LR23 a)
    // die Lippe D nach LR15 a: Doc u. a. 2023 Tab. II (µ 9, Guete 20, 12 mm, H = 0,242 mm · (f_L / 235 Hz)^(−0,333))
    s.lippeMasseJeFlaeche = 9.0;
    s.lippeGuete = 20.0;
    s.lippeBreiteM = 0.012;
    s.lippeSpaltM = 0.242e-3;
    s.lippeSpaltBeiHz = 235.0;
    s.lippeSpaltExponent = -0.333;
    s.beta = 0.0;  // ohne Schmettern (B = 0,25, Herleitung §7.3)
    // 34m-10d-2: gegen das Naturhorn der TU (pp / ff, eingeschwungen, 4 Saaten) — kein Alphorn gemessen, die Werte folgen
    // dem Naturhorn nur in der Groessenordnung (bekannte Abweichung); mf als Mittel von pp und ff
    s.lippeStreuPp = 0.006, s.lippeStreuMf = 0.006, s.lippeStreuFf = 0.006;
    s.druckStreuPp = 0.07, s.druckStreuMf = 0.06, s.druckStreuFf = 0.05;
    s.streuEckPp = 0.5, s.streuEckMf = 0.5, s.streuEckFf = 0.5;
    // AT2-3 a: Turbulenz im Kessel, gegen das Naturhorn der TU pp / ff je Oktave 250 Hz – 2 kHz (nur > 10 dB ueber dem
    // Boden; 4 Saaten, RMS 3,7 dB); mf als Mittel von pp und ff (Messbericht §3g)
    s.strahlRauschenPp = 0.002, s.strahlRauschenMf = 0.006, s.strahlRauschenFf = 0.010;
    s.strahlRauschenQ = 1.0;
    s.strahlRauschenJeU = 16.0;
    // FG1 a (S281): am Alphorn ist kein Fluss gemessen — das Gesetz der Posaune (Mundstueck und Lage am naechsten), Annahme
    s.fluss = flussPosaune();
    // FS1 a (S281): keine Aufnahme des Alphorns gemessen — je Naturton −21,5 / −9 / 0 dB, das Mittel der Posaune (Annahme)
    for (const Taste& t : s.tasten) s.dynamikTafel.push_back({t.note, -21.5, -9.0, 0.0});
    s.streuung = streuungNachBertsch();  // ST1-1 a: der Teilton ist der Naturton der Taste
    bereite(s);
    return s;
}

BlechSpiel baueVorgabeTrompete()
{
    BlechSpiel s;
    s.name = "Trompete";
    s.noteMin = 54;  // LR22 a: F♯3 … A♯5, Standardgriffe
    s.noteMax = 82;
    // die Standardgriffe der B♭-Trompete je klingender Taste (notiert zwei Halbtoene hoeher, Gis3 … C6; Bit k = Ventil k
    // mit Ventil 1 = zwei, 2 = ein, 3 = drei Halbtoene), wie die Probe 2026-12-07_S252_trompete_sw2.cpp (Herleitung §10.1)
    constexpr int griffe[29] = {6, 3, 1, 2, 0, 7, 5, 6, 3, 1, 2, 0, 6, 3, 1, 2, 0, 3, 1, 2, 0, 1, 2, 0, 6, 3, 1, 2, 0};
    for (int n = 54; n <= 82; ++n) s.tasten.push_back({n, 0, griffe[n - 54]});
    s.resonator = Resonator::Schleife;
    s.bohrung = trompeteSmithWatkins();
    s.mundstueckM = 0.08739;  // Harrison-Harsley Abb. 4.15: das Mundrohr beginnt hinter dem Sprung bei 87,4 mm
    // die Ventile: 2 / 1 / 3 Halbtoene aus der wirksamen Laenge L = c/(2 · 116,54 Hz) = 1,4725 m (Herleitung §10.1)
    // LF1 a (S287): mit der Luft des Instruments — sonst stuenden die Ventile gegen die offene Bohrung verstimmt
    const double l = s.luft.schall / (2.0 * 116.54);
    s.ventilM = {l * (std::exp2(2.0 / 12.0) - 1.0), l * (std::exp2(1.0 / 12.0) - 1.0), l * (std::exp2(3.0 / 12.0) - 1.0)};
    // die Lippe nach HP5 a / LR22 a: Doc u. a. 2023 Tab. II (µ 9, Guete 20, 12 mm), H = 0,448 mm · (f_L / 246,4 Hz)^(−0,608)
    s.lippeMasseJeFlaeche = 9.0;
    s.lippeGuete = 20.0;
    s.lippeBreiteM = 0.012;
    s.lippeSpaltM = 0.448e-3;
    s.lippeSpaltBeiHz = 246.4;
    s.lippeSpaltExponent = -0.608;
    s.beta = 1.2;
    // 34m-10d-2 (AT1 a, AT1-1 a, AT1-2 a): Schwankung gegen Iowa pp / mf / ff und TU ff gesetzt (16 Saaten)
    s.lippeStreuPp = 0.003, s.lippeStreuMf = 0.002, s.lippeStreuFf = 0.0025;
    s.druckStreuPp = 0.06, s.druckStreuMf = 0.05, s.druckStreuFf = 0.04;
    s.streuEckPp = 0.5, s.streuEckMf = 0.3, s.streuEckFf = 0.5;
    // AT2-3 a: Turbulenz im Kessel, gegen Iowa pp / mf / ff und TU pp / ff je Oktave 250 Hz – 2 kHz gesetzt (4 Saaten,
    // RMS 3,8 dB; die Guete 8 … 40 gleich auf 0,1 dB; Messbericht §3g)
    s.strahlRauschenPp = 0.003, s.strahlRauschenMf = 0.003, s.strahlRauschenFf = 0.008;
    s.strahlRauschenQ = 20.0;
    s.strahlRauschenJeU = 32.0;
    // 34m-10f-1: der Luftfluss nach Fréour, Caussé & Cossette 2010 (hal-00541405), Q1 im Stimmzug, Mittel ueber die
    // Spieler mit Messwert (Bericht S281 §1.1; „unter Erfassung“ zaehlt nicht mit)
    s.fluss = {
        {hzVon(58), 0.134, 0.347, 0.477},  // B♭3
        {hzVon(74), 0.063, 0.197, 0.297},  // D5
        {hzVon(82), 0.028, 0.103, 0.187},  // B♭5
    };
    // FS1 a (S281): die gespielte Dynamik je Taste — der Abstand pp–ff aus der TU-Trompete (Weinzierl u. a.), ueber fuenf
    // Nachbartasten gemittelt, mf bei 0,61 des Wegs wie an der Iowa-Posaune (AR3-1 a, S276:
    // `lippe-rohr/proben/2026-12-15_S276_dynamiktafel_trompete.py`; dieselben Zahlen wie `STUFEN_TROMPETE`)
    s.dynamikTafel = {
        {54, -25.6, -10.0, 0.0}, {55, -24.5, -9.6, 0.0}, {56, -24.0, -9.4, 0.0}, {57, -22.9, -8.9, 0.0},
        {58, -22.7, -8.9, 0.0}, {59, -22.2, -8.7, 0.0}, {60, -22.8, -8.9, 0.0}, {61, -24.1, -9.4, 0.0},
        {62, -24.6, -9.6, 0.0}, {63, -26.0, -10.1, 0.0}, {64, -26.6, -10.4, 0.0}, {65, -26.8, -10.5, 0.0},
        {66, -26.1, -10.2, 0.0}, {67, -25.5, -9.9, 0.0}, {68, -25.2, -9.8, 0.0}, {69, -24.8, -9.7, 0.0},
        {70, -24.5, -9.6, 0.0}, {71, -24.3, -9.5, 0.0}, {72, -24.1, -9.4, 0.0}, {73, -23.1, -9.0, 0.0},
        {74, -23.0, -9.0, 0.0}, {75, -22.7, -8.8, 0.0}, {76, -22.5, -8.8, 0.0}, {77, -21.6, -8.4, 0.0},
        {78, -20.7, -8.1, 0.0}, {79, -18.8, -7.3, 0.0}, {80, -17.2, -6.7, 0.0}, {81, -15.8, -6.2, 0.0},
        {82, -15.3, -6.0, 0.0},
    };
    s.rohrGrundHz = 116.54;  // ST1-1 a: B♭2, wie die Ventile (Herleitung §10.1)
    s.streuung = streuungNachBertsch();
    bereite(s);
    return s;
}

}  // namespace lumi::kern::blech
