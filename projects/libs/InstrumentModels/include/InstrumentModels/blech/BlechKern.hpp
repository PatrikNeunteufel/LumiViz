/**
 * @file BlechKern.hpp
 * @brief InstrumentModels, Kern `lipReed` (Klasse 7, Lippe und Rohr): Tafel, Werte ↔ Spiel, Adapter, die Vorlagen der
 *        Instrumente (Instrumente_IC_Konzept.md 34m-2, IK2-3 a, IK2-4 a, IK2-8 a, IK2-10 a, IK2-11 a)
 *
 * **Ein Kern, drei Instrumente** (KS1 a): die Tafel traegt den moeglichen Umfang MIDI 21–108, jedes Instrument seinen
 * eigenen in `noteMin`/`noteMax` (Gruppe *Keys*). Die Gruppen folgen den Abschnitten von `BlechSpiel`: *Bore* (Zylinder,
 * Zug, Ventile als Liste, die Abschnitte hinter dem Zylinder als Liste, Wandverluste, Schmettern), *Mouthpiece* (Kessel),
 * *Lip*, *Blowing* (Druck, Anblasen, Absetzen, Zugbewegung, Vokaltrakt, Growl), *Mutes* (Liste), *Tunable*, *Output*.
 * **Gestimmt** (IK2-11 a) sind die Lippe je Note bei pp, mf, ff (`lipRatioPp`, `lipRatio`, `lipRatioFf`: f_L/f), die
 * Zusatzlaenge des Zylinders je Note (`slideExtension`: Zuglage bzw. Griff) und die Anblasschwelle je Note
 * (`blowingThreshold`) — der Stimmer `InstrumentMeasure/BlechStimmen` rechnet sie (34m-3; bis dahin aus
 * `werte/blech_ic.txt`). Den Bezug `outputReference` setzt `kern::normiereNachTafel` mit der Probe von LumiViz (Mitte
 * des Umfangs, 1 s); IC normierte 0,5 s an derselben Note (Uebernahme-Journal J92).
 *
 * **Adapter** (in 34m-2 wie IC: feste Werte am Beginn der ersten Note): die Noten des Auftrags sind die Kette (T2 a: eine
 * Kette verbundener Noten ist ein Ton; Rechenweg Kette — die App bindet gebundene Noten zu einem Auftrag), je Note ab
 * ihrem Beginn, die Tonhoehe aus der Note (IC), nicht aus `hz`; gehalten bis zum Ende der letzten Note, danach setzt der
 * Druck in `releaseTime` ab. Die Expression (Spur `expression` am Beginn, ohne Spur 1 — SK4 a) waehlt den Druck zwischen
 * Schwelle und Hoechstdruck (IC), `pitch` (Cent) verstimmt Lippe und Zug, `vibrato` (Cent) moduliert die Lippe mit 5 Hz.
 * Die Stufe wirkt in 34m-2 nicht; Daempfer, Wah-Wah, Fall, Doit und Growl erreicht nur der direkte Aufruf — der Weg der
 * App kommt mit 34m-8 (laufende Anregung, Spielweisen).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Tonkern.hpp"
#include "InstrumentModels/blech/Blech.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::kern::blech
{

/// Der Name des Kerns in der Fabrik und in der `.lvinst` (`"core"`, IK2-8 a: nach dem Verfahren).
inline constexpr std::string_view kKernName = "lipReed";

/// Die Namen der gestimmten Werte, in der Reihenfolge der Tafel.
inline constexpr std::string_view kLippe = "lipRatio";
inline constexpr std::string_view kLippeLeise = "lipRatioPp";
inline constexpr std::string_view kLippeLaut = "lipRatioFf";
inline constexpr std::string_view kZug = "slideExtension";
inline constexpr std::string_view kSchwelle = "blowingThreshold";
/// Der Bezug des Ausgangs.
inline constexpr std::string_view kBezug = "outputReference";
/// Die innere Groesse: der Druck im Kessel des Mundstuecks je Frame, Pa.
inline constexpr std::string_view kInnererKessel = "mouthpiecePressure";

/// Die Art des Kerns: Tafel, Auskunft und `erzeuge`.
[[nodiscard]] const KernTyp& kernTyp();

/// Die Werte eines Spiels in der Reihenfolge der Tafel (ohne Abdruecke).
[[nodiscard]] Werte werteAus(const BlechSpiel& spiel);
/// Das Spiel aus gerichteten Werten, vorbereitet (`bereite`); fehlt ein Wert, bleibt die Vorgabe von `BlechSpiel`.
[[nodiscard]] BlechSpiel spielAus(const Werte& werte);

/// Der Anschlag fuer die Noten eines Auftrags (siehe Kopf).
[[nodiscard]] BlechAnschlag anschlagAus(const Tonauftrag& auftrag);

/// Eine Vorlage: ein Instrument des Kerns — Name der Datei, Titel, die Werte ohne gestimmte Werte und Bezug (die setzt
/// `InstrumentTuneTool`). Die Dateien kommen mit 34m-9 (IK2-8 a), soweit 34m-6 sie traegt.
struct Vorlage
{
    std::string name;
    std::string titel;
    BlechSpiel spiel;
    /// QM1 a: die Quellen der Werte ohne Kurve, die nicht die eigene Vorgabe (`lumiviz`) sind; die Tafel traegt die der
    /// ersten Vorlage. In 34m-2 leer: die Quellen der Klasse kommen mit 34m-5 und 34m-7 ins Register
    QuellenJeWert quellen;
};
/// Die drei Vorlagen in der Reihenfolge der IC-Vorgaben (Posaune, Alphorn, Trompete).
[[nodiscard]] const std::vector<Vorlage>& vorlagen();
/// Die Werte einer Vorlage mit ihren Quellen (QM1 a): `werteAus(spiel)`, dazu je Wert ohne Kurve die Quellen der
/// Vorlage, sonst `lumiviz`.
[[nodiscard]] Werte werteVon(const Vorlage& vorlage);

/// Ein Blechblasinstrument hinter `Tonkern`.
class BlechKern final : public Tonkern
{
public:
    explicit BlechKern(BlechSpiel spiel);

    /// Bis 34m-8 hoechstens eine Sekunde (das Absetzen des Drucks und der Ausklang der Bohrung).
    [[nodiscard]] Frames nachklang(const Tonauftrag& auftrag, Frames hoechstens) const override;
    /// Die Kette (Rechenweg Kette) mit `auftrag.frames` Werten; ohne Note still. Innere Groesse `mouthpiecePressure`.
    void rechne(const Tonauftrag& auftrag, std::vector<float>& ton, Innere* innere = nullptr) const override;

    [[nodiscard]] const BlechSpiel& spiel() const { return m_spiel; }

private:
    BlechSpiel m_spiel;
};

}  // namespace lumi::kern::blech
