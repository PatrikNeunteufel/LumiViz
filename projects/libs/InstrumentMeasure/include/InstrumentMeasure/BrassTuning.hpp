/**
 * @file BlechStimmen.hpp
 * @brief Messen und Stimmen am Kern `lipReed` (Klasse 7): Tonhoehe, Ansprechen und Schwankung des Kessels eines
 *        Blechblasinstruments, der Stimmer (Instrumente_IC_Konzept.md 34m-2, 34m-3, IK2-2 a, IK2-11 a)
 *
 * Uebernommen aus IC `rechnung/klassen/07_lippe_rohr/Blech.cpp` (Vorlage unter `harvest/`), der Messteil von `simuliere`
 * wortgleich: IC mass im Kern (`BlechMessung`), hier misst `InstrumentMeasure` an den inneren Groessen des Kerns
 * (`BlechInnen`, IK2-2 a) — die Schwankung als Spitze–Spitze des Kesseldrucks im letzten Fuenftel des Haltens ueber dem
 * Blasdruck (mindestens 1 Pa), die Tonhoehe mit YIN (B2, 25 … 2000 Hz) als Median der stimmhaften Rahmen im gehaltenen
 * Teil der letzten Note (ab 0,1 s nach ihrem Beginn, fruehestens ab der Haelfte des Haltens, mindestens 0,1 s, mehr als
 * die Haelfte stimmhaft) am Ausgang vor Bezug und Ausblende.
 *
 * **Der Stimmer der Rechenfassung 2** (34m-7d, S270; nach den Proben S252 `umfang_posaune`, `trompete_sw2`,
 * `umfang_alphorn`, Herleitung `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §8–§10), je spielbare Taste
 * auf dem Pool, aus dem ungestimmten Spiel (die gestimmten Kurven wirken dabei nicht):
 *
 * 1. **Register und Zug bzw. Griff** aus der linearen Analyse (`Anblasschwelle`) an der Impedanz, die die Lippe im Kern
 *    sieht (`impedanzImKern`), Lippenfrequenz in Schritten von 0,2 %: mit Zug ein Gitter von 22 Zuglagen, je Spitze die
 *    Zuglage, bei der ihr Tal (kleinste Schwelle) auf der Taste liegt, die kuerzeste gewinnt, einmal nachgestellt; traegt
 *    kein Tal die Taste, der Zug am Anschlag (§9.2). Mit Ventilen der Griff der Taste (`Taste::griff`, LR22 a
 *    Standardgriffe), das Register die Spitze mit dem naechsten Tal; ohne beides (Alphorn) ebenso.
 * 2. **Der Ort:** wo der Ton an der Schwelle auf der Taste liegt, sonst das Tal; er spannt das Kennfeld auf.
 * 3. **Lippe je Staerke im Kennfeld**, nicht mit einer Sekante (§10.1: die Sekante scheiterte an der Trompete). Zuerst das
 *    mf mit dem Blasdruck 2,06-mal die Schwelle der Analyse an jeder Lippe; **die Schwelle S der Taste ist die an der
 *    gestimmten mf-Lippe (BS2 a, Patrik S270; liest LR14 a „am gestimmten Ton“ wie die Probe `trompete_sw2`)**, dann pp
 *    und ff mit 1,25 / 3,4 · S fest (der Kern kennt eine Schwelle je Taste). Lippenfrequenz in Schritten von 0,5 % vom Ort bis zum Tal, je 4 % darueber
 *    hinaus (ohne Ort auf der Taste 12 % unter das Tal), Lauf 4 s (unter 300 Hz 6 s, Alphorn 12 s) ohne Anstoss; die beste
 *    Stelle ist der stehende Ton des richtigen Registers (±60 Cent, Hub ueber dem halben Blasdruck, das Fenster der letzten
 *    0,6 s gegen das 1,2 s davor auf 3 %) am naechsten zur Taste, dann zwischen ihr und einem Nachbarn mit Vorzeichenwechsel
 *    zweimal linear in Cent nachgeschaerft. Das Pianissimo wird so eigens gestimmt (§9.5: bei fester Lippe wandert der Ton
 *    nahe der Schwelle). **BS3 a (Patrik S274):** die gewaehlte Stelle wird zusaetzlich so gespielt, wie die App sie spielt
 *    (Tonbeginn nach LR16 a: die Lippe beginnt auf ihrer Oeffnung); haelt sie dort nicht auf ±10 Cent, gilt die naechste
 *    stehende Stelle nach Naehe zur Taste, die es tut (am Alphorn lag die pp-Lippe von Taste 66 auf der Kante des Registers,
 *    Proben `docs/modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md` §5).
 * 4. **Ende der Kennlinie** (neue Kurve `blowingEnd`): ueber dem mf auf dem Raster 2,25 … 10 · S (hoechstens 32 kPa) mit der
 *    Lippe wie im Ton zwischen den gestimmten Staerken der erste Abfall — der Ton haelt nicht oder der A-bewertete Pegel
 *    faellt um mehr als 3 dB (§9.7 Punkt 5: das Ende ist der erste Abfall); gespeichert der letzte Blasdruck davor. Liegt
 *    er unter 3,4 · S, wird ff dort gestimmt (LR17 a).
 *
 * **Register mit zwei Schwingungen (34m-10g-2d, S292):** an der festen Bohrung (Trompete, Alphorn) liegt der Ton auch unter
 * seiner Spitze; ist die zweite Schwingung an, zaehlt er dort zur naechsten Spitze statt zu der darunter (sonst nahm der Stimmer
 * am Alphorn fuer den dritten Naturton das zweite Register). Mit Zug bleibt es bei der Spitze darunter: das Tal unter der Spitze
 * ist dort 2–7 LU leiser, und der Zug waehlt die Lage. Springt der Ton an der Schwelle ueber die Taste hinweg, spannt die Stelle
 * des Registers das Feld auf, deren Ton der Taste am naechsten liegt.
 *
 * **34m-10g-2d (S292), beides ohne Wirkung, solange die Felder des Spiels 0 sind:** mit `BlechSpiel::druckHoechstPa`
 * (BF2 a, 25 kPa) liegt kein Blasdruck darueber — mf und ff werden hoechstens dort gestimmt, das Ende der Kennlinie liegt
 * hoechstens dort, ihr letzter Punkt am Deckel. Mit `zugZugabe` / `zugLageCent` wird der Zug vom Tal der Schwelle aus
 * laenger gestellt, solange S auf der Taste hoechstens um diesen Anteil steigt und der Ton hoechstens so weit ueber der
 * Spitze liegt: mit zwei Schwingungen ist S um das Tal fast flach, der Pegel aendert sich dort um 2–3 LU je 5–10 Cent.
 *
 * Der Bericht je Taste (`BlechTastenBericht`) traegt, was der Messfall 34m-7d gegen §9 und §10 haelt.
 *
 * Ohne Qt.
 */
#pragma once

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace lumi::measure
{

/// Was IC `BlechMessung` am Ton mass.
struct BrassTone
{
    double playingHz = 0.0;  ///< die Tonhoehe der letzten Note im gehaltenen Teil (YIN)
    bool isOscillating = false;
    /// Spitze–Spitze des Kesseldrucks im letzten Fuenftel des gehaltenen Teils, bezogen auf den Blasdruck — die Schwelle
    /// (Stimmer) verlangt 0,3: darunter steht nur ein kleiner Rest, kein Ton
    double cupFluctuation = 0.0;
};

/// Misst einen gerechneten Ton aus seinen inneren Groessen wie IC: `a` und `frames` wie beim Rechnen.
[[nodiscard]] BrassTone measureBrassTone(const core_models::brass::BrassInner& inner, const core_models::brass::BrassStroke& a, std::int64_t frames);

/// Einen Ton rechnen (`rechneBlechTon`) und messen; mit `ton` der Ton dazu.
[[nodiscard]] BrassTone measureBrass(const core_models::brass::BrassPerformance& performance, const core_models::brass::BrassStroke& a, std::int64_t frames,
                                  std::vector<float>* tone = nullptr);

/// Dasselbe mit vorgegebener Steuerung (`rechneBlechTonGesteuert`) — der Weg des Stimmers.
[[nodiscard]] BrassTone measureBrassControlled(const core_models::brass::BrassPerformance& performance, const core_models::brass::BrassStroke& a,
                                           const core_models::brass::BrassController& st, std::int64_t frames, std::vector<float>* tone = nullptr);

/// Die gestimmten Kurven eines Spiels (Belegkraft *Rechnung*, je spielbare Taste ein Stuetzpunkt).
struct BrassTuning
{
    core_models::Curve lip;       ///< `lipRatio` (mf)
    core_models::Curve lipSoft;  ///< `lipRatioPp`
    core_models::Curve lipLoud;   ///< `lipRatioFf`
    core_models::Curve tension;         ///< `slideExtension`
    core_models::Curve threshold;    ///< `blowingThreshold`
    core_models::Curve end;        ///< `blowingEnd`
    core_models::Curve opening;       ///< `lipOpening` (LR16 a neu, S271)
    core_models::Curve openingSoft;  ///< `lipOpeningPp`
    core_models::Curve openingLoud;   ///< `lipOpeningFf`
    core_models::Curve tail;      ///< `releaseTime` (BW4 a)
    std::vector<core_models::Curve> strengthPerLevel;  ///< `strengthAtLevel2` … `strengthAtLevel20` (BD1 a, S272)
    core_models::Curve dynamics;                      ///< `dynamicRange` (BD3 a)
    core_models::Curve lipShare;                 ///< `lipPitchShare` (ST1-2 a, S282)
};

/// ST1-2 a (S282): so weit wird die Lippe zum Messen des Anteils versetzt (± Cent) — fest, damit der Anteil nicht an der Tafel
/// der Streuung haengt; nahe an ihren Werten (6,7 … 14 Cent).
inline constexpr double kLipShareMeasurementCent = 10.0;
/// ST1-2 a (S282): der Anteil eines Versatzes der Lippe am gespielten Ton an einer Taste — der Dauerton bei mf (Expression
/// 0,5, gehalten wie `dauertonPegel`) mit *lip* auf ±`kLippenAnteilMessCent`, die Tonhoehe nahe am Ziel (`tonhoeheNahe`) der
/// letzten 1 s; gespielte Cent je Cent. Steht kein Ton: 1 (wie ohne Stimmung).
[[nodiscard]] double lipShare(const core_models::brass::BrassPerformance& performance, int note);
/// … als Kurve `lipPitchShare` ueber die Tasten `nurTasten` (leer: jede spielbare), auf dem Pool.
[[nodiscard]] core_models::Curve lipShareCurve(const core_models::brass::BrassPerformance& performance, const std::vector<int>& onlyKeys = {});

/// Was der Stimmer an einer Staerke einer Taste findet.
struct BrassStrengthReport
{
    bool isSteady = false;        ///< ein stehender Ton des richtigen Registers gefunden
    double pressurePa = 0.0;
    double lip = 0.0;        ///< f_L / Zielton
    double cent = 0.0;         ///< gegen den Zielton
    double levelDbA = -200.0;  ///< in 1 m, A-bewertet, aus den Teiltoenen des abgestrahlten Drucks
    double halfS = -1.0;       ///< Zeit bis zum halben Hub (aus der Ruhe)
    double opening = 0.0;     ///< LR16 a (neu): groesste Oeffnung der Lippe im Dauerzustand ueber dem Ruhespalt
    int positions = 0;           ///< Stellen des Kennfelds mit stehendem Ton des richtigen Registers
    int within = 0;         ///< davon auf ±10 Cent
    int runs = 0;
};

/// Was der Stimmer je Taste findet (fuer den Messfall 34m-7d).
struct BrassKeyReport
{
    int note = 0;
    double targetHz = 0.0;
    int peak = 0;            ///< das Register (1 = die erste Spitze der Impedanz)
    double extraM = 0.0;      ///< Zuglage bzw. Griff
    bool placeOnTone = false;    ///< der Ton an der Schwelle erreicht die Taste (sonst vom Tal aus)
    double valleyCent = 0.0;      ///< der Ton im Tal gegen die Taste
    double thresholdPa = 0.0;   ///< 0: das Register spricht nicht an
    double endPa = 0.0;
    double endFactor = 0.0;      ///< der Blasdruck des ersten Abfalls (bzw. der letzte gepruefte) in Vielfachen von S
    std::string endReason;
    std::array<BrassStrengthReport, 3> strength;  ///< pp, mf, ff
    double tailS = 0.0;   ///< BW4 a: Ausklang nach dem Ende des Haltens im pp (ohne pp: mf) bis −60 dB
    double seconds = 0.0;
};

/// Stimmt ein Spiel ueber seine spielbaren Tasten (siehe Kopf; `nurTasten` nicht leer: nur diese); die gestimmten Kurven
/// in `spiel` wirken dabei nicht.
/// Der Pegel des Dauertons einer Taste bei einer Expression (BD2 a): K-bewertet in 1 m ueber die letzten 0,6 s, gehalten
/// wie der Waechter (am modalen Resonator 12 s, sonst unter 300 Hz 6 s, darueber 4 s), aus den gestimmten Kurven von `spiel`.
[[nodiscard]] double sustainedToneLevel(const core_models::brass::BrassPerformance& performance, int note, double expression);

[[nodiscard]] BrassTuning brassTuning(const core_models::brass::BrassPerformance& performance, const std::vector<int>& onlyKeys = {},
                                          std::vector<BrassKeyReport>* report = nullptr);

/// Der Stimmer des Kerns `lipReed`.
[[nodiscard]] Tuner brassTuner();

}  // namespace lumi::messung
