/**
 * @file BlechKern.hpp
 * @brief InstrumentModels, Kern `lipReed` (Klasse 7, Lippe und Rohr): Tafel, Werte ↔ Spiel, Adapter, die Vorlagen der
 *        Instrumente (Instrumente_IC_Konzept.md 34m-2, IK2-3 a, IK2-4 a, IK2-8 a, IK2-10 a, IK2-11 a)
 *
 * **Rechenfassung 2** (34m-7b, LR28 a): ersetzt die Uebernahme aus IC (Rechenfassung 1, belegt mit S247).
 *
 * **Ein Kern, drei Instrumente** (KS1 a): die Tafel traegt den moeglichen Umfang MIDI 21–108, jedes Instrument seinen
 * eigenen in `noteMin`/`noteMax` und die spielbaren Tasten als Liste `keys` mit dem Naturton (Gruppe *Keys*). Die
 * Gruppen folgen den Abschnitten von `BlechSpiel`: *Bore* (Art des Rohrs `loop` / `modal`, Zylinder, Zug, Ventile als
 * Liste, die Abschnitte hinter dem Zylinder als Liste, Wandverluste, Pole des modalen Rohrs, Schmettern), *Mouthpiece*
 * (Mundstueck und Mundrohr als Liste — am modalen Rohr die ganze Bohrung — und die Laenge des Mundstuecks), *Lip* (mit
 * dem Gesetz des Ruhespalts, LR25 a), *Blowing* (Faktoren fuer pp und ff, Anblasen, Absetzen, Zugbewegung,
 * Vokaltrakt, Growl), *Mutes* (Liste), *Tunable*, *Output*. Der Abschluss ist immer der ohne Flansch nach Silva u. a.
 * (LR20 a). **Gestimmt** (IK2-11 a) sind die Lippe je Note bei pp, mf, ff (`lipRatioPp`, `lipRatio`, `lipRatioFf`:
 * f_L/Zielton), die Zusatzlaenge des Zylinders je Note (`slideExtension`: Zuglage bzw. Griff), die Schwelle je Note
 * (`blowingThreshold`) und das Ende der Kennlinie (`blowingEnd`) — der Stimmer `InstrumentMeasure/BlechStimmen` (neu in
 * 34m-7d). Den Bezug `outputReference` setzt `kern::normiereNachTafel` mit der Probe von LumiViz (Mitte des Umfangs,
 * 1 s).
 *
 * **Adapter** (in 34m-2 wie IC: feste Werte am Beginn der ersten Note): die Noten des Auftrags sind die Kette (T2 a: eine
 * Kette verbundener Noten ist ein Ton; Rechenweg Kette — die App bindet gebundene Noten zu einem Auftrag), je Note ab
 * ihrem Beginn, der Zielton aus der Taste (gleichstufig oder Naturton, LR10 a), nicht aus `hz`; eine Taste ausserhalb
 * der Liste klingt nicht; seit 34m-10h-1 Staerke und Rest je Note der Kette an ihrer Taste und ihrer Stufe
 * (`KettenNote::stufe`, ohne Angabe die des Auftrags; `BlechAnschlag::jeGlied`); gehalten bis zum Ende der letzten Note, danach setzt der
 * Druck in `releaseTime` ab. Die Expression (Spur `expression` am Beginn, ohne Spur 1 — SK4 a) waehlt den Druck nach
 * LR14 a (1,25 … 3,4 mal die Schwelle, hoechstens das Ende der Kennlinie), `pitch` (Cent) verstimmt Lippe und Zug,
 * `vibrato` (Cent) moduliert die Lippe mit 5 Hz. Die Stufe wirkt bis 34m-8 nicht; Daempfer, Wah-Wah, Fall, Doit und Growl erreicht nur der direkte Aufruf — der Weg der
 * App kommt mit 34m-8 (laufende Anregung, Spielweisen).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::brass
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`, IK2-8 a: nach dem Verfahren).
inline constexpr std::string_view kCoreName = "lipReed";

/// Die Namen der gestimmten Werte, in der Reihenfolge der Tafel.
inline constexpr std::string_view kLip = "lipRatio";
inline constexpr std::string_view kLipSoft = "lipRatioPp";
inline constexpr std::string_view kLipLoud = "lipRatioFf";
inline constexpr std::string_view kSlide = "slideExtension";
inline constexpr std::string_view kThreshold = "blowingThreshold";
inline constexpr std::string_view kEnd = "blowingEnd";
/// LR16 a (neu, S271): die groesste Oeffnung der Lippe im Dauerzustand ueber dem Ruhespalt bei mf, pp, ff.
inline constexpr std::string_view kOpening = "lipOpening";
inline constexpr std::string_view kOpeningSoft = "lipOpeningPp";
inline constexpr std::string_view kOpeningLoud = "lipOpeningFf";
/// BW4 a (S271): der Ausklang nach dem Ende des Haltens, im pp bis −60 dB gemessen (wie `releaseTime` der Zunge, ZV11 a).
inline constexpr std::string_view kTail = "releaseTime";
/// ST1-2 a (S282): der Anteil eines Versatzes der Lippe am gespielten Ton je Taste bei mf (gespielte Cent je Cent auf *lip*) —
/// die Streuung je Vorkommen teilt ihre Standardabweichung durch ihn (`streuungAufLippe`); geht nicht in den Ton ein.
inline constexpr std::string_view kLipShare = "lipPitchShare";
/// Der Bezug des Ausgangs.
inline constexpr std::string_view kReference = "outputReference";
/// Die innere Groesse: der Druck an der Lippe (im Mundstueck) je Frame, Pa.
inline constexpr std::string_view kInnerCup = "mouthpiecePressure";
/// 34m-8 (BW3 a): die Schalter-Spuren des Kerns — der Daempfer (Ganzzahl, 0 = offen; am Beginn jeder Kette) und die Hand am
/// Daempfer (1 = offen … 0 = zu, ueber die Zeit). Gleichnamig in der Tafel: die Werte ohne Spur und der Bereich der Spur.
inline constexpr std::string_view kLaneMute = "mute";
inline constexpr std::string_view kLaneWah = "wah";
/// 34m-10e (AT3 a, AT3-1 a): die Linie *Atem*, 0 … 1, Vorgabe 1 — malgenommen mit Stufe und Expression waehlt sie Blasdruck
/// und gestimmte Lippe (AT3-2 a)
inline constexpr std::string_view kLaneBreath = "breath";
/// SB1 a, SB1-1 a (S284): die Linie *Atem* reicht bis 2 — ueber 1 ein Schub auf der Stufe in dB (Stufe + 40 · lg (Expression ×
/// Atem), hoechstens ff; `stufeMitFaktor`); seit XB1 a (S296) auch unter 1.
inline constexpr double kBreathMax = kBreathFactorMax;
/// 34m-10e (AT3 a): die Linie *Lippe*, die Abweichung der Lippenfrequenz von der gestimmten in Cent, Vorgabe 0; der Zug folgt
/// ihr nicht
inline constexpr std::string_view kLaneLip = "lip";
/// Die Grenze der Linie *Lippe* in Cent (von Claude gesetzt, S280: eine Oktave je Richtung — weiter springt die Lippe ohnehin
/// auf einen anderen Naturton)
inline constexpr double kLipCentMax = 1200.0;
/// 34m-8 (Skizze S271): die Arten eines Daempfers (Feld `kind` der Liste `mutes`).
inline constexpr std::array<std::string_view, 6> kMuteKinds = {"straight", "cup", "harmon", "plunger", "bucket", "practice"};

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const CoreType& coreType();

/// Die Werte eines Spiels in der Reihenfolge der Tafel (ohne Abdruecke).
[[nodiscard]] Values valuesFrom(const BrassPerformance& performance);
/// Das Spiel aus gerichteten Werten, vorbereitet (`bereite`); fehlt ein Wert, bleibt die Vorgabe von `BlechSpiel`.
[[nodiscard]] BrassPerformance performanceFrom(const Values& values);

/// Der Anschlag fuer die Noten eines Auftrags (siehe Kopf); der Zielton je Note aus dem Spiel (`zieltonHz`).
[[nodiscard]] BrassStroke strokeFrom(const ToneJob& job, const BrassPerformance& performance);

/// Eine Vorlage: ein Instrument des Kerns — Name der Datei, Titel, die Werte ohne gestimmte Werte und Bezug (die setzt
/// `InstrumentTuneTool`). Die Dateien kommen mit 34m-9 (IK2-8 a), soweit 34m-6 sie traegt.
struct Preset
{
    std::string name;
    std::string title;
    BrassPerformance performance;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind; die Tafel traegt die der
    /// ersten Vorlage. In 34m-2 leer: die Quellen der Klasse kommen mit 34m-5 und 34m-7 ins Register
    SourcesPerValue sources;
};
/// Die drei Vorlagen in der Reihenfolge der IC-Vorgaben (Posaune, Alphorn, Trompete).
[[nodiscard]] const std::vector<Preset>& presets();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a): `werteAus(spiel)`, dazu je Wert ohne Kurve die Quellen der
/// Vorlage, sonst `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& preset);

/// Ein Blechblasinstrument hinter `Tonkern`.
class BrassCore final : public ToneCore
{
public:
    explicit BrassCore(BrassPerformance performance);

    /// BW4 a: der gestimmte Ausklang der letzten Note (`releaseTime`, im pp bis −60 dB, das Absetzen eingeschlossen); ohne
    /// Stimmung 1 s.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// Die Kette (Rechenweg Kette) mit `auftrag.frames` Werten; ohne Note still. Innere Groesse `mouthpiecePressure`.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const BrassPerformance& performance() const { return m_performance; }

private:
    BrassPerformance m_performance;
};

}  // namespace lumi::kern::blech
