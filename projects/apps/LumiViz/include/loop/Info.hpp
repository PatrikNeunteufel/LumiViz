/**
 * @file Auskunft.hpp
 * @brief Loop: was die Planung ueber ein Instrument erfaehrt — die Auskunft beim
 *        Namen (Entscheide Patrik S132: S-A1 a; S146: HT5 a)
 *
 * Die Planung (`plane`, `Loop::klangNamen`, Freeze, Export, Composer) kennt keine
 * Instrumente; sie bekommt eine Auskunft herein. Seit Stufe 31b (HT5 a) traegt sie
 * alles, was die Namen der Toene bestimmt: die Saiten eines Saiteninstruments und
 * ob die Toene die Anschlagstufe tragen (seit 34d aus der Auskunft des Kerns, HK2 a).
 * Wer Instrumente kennt, liefert sie (`instrumentAuskunft`, Instrument.hpp).
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/StringSets.hpp"

#include <QString>

#include "loop/Keyboard.hpp"  // TastenGeraeusche (S303)

#include "InstrumentCore/ToneCore.hpp"  // kern::Flussgesetz (34m-10f-3)

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// Ein Schalter, den der Kern eines Instruments liest (GS-5-1, GS12 a): eine Schalter-Spur des Musters mit diesem Namen
/// setzt ihn am Anfang jeder Note. Der Bereich kommt aus der Angabe gleichen Namens in der Tafel des Kerns (die Pedale der
/// Harfe −1 … 1, ganzzahlig), sonst 0 … 1.
struct KernSchalter
{
    QString name;
    double von = 0.0;
    double bis = 1.0;
    bool ganzzahl = false;
    /// Seit 34m-8 (BW5 a): der Wert ohne Spur — der des Instruments (`Schicht::kernWerte`), sonst die Vorgabe der Tafel;
    /// er gilt vor dem ersten Punkt einer Spur in jedem Durchlauf
    double vorgabe = 0.0;
    /// Seit 34m-8 (Skizze S271): die Namen der Stufen 0, 1, … einer ganzzahligen Spur (`kern::KernTyp::stufenNamen`, etwa
    /// `mute`: open, straight, cup, harmon); leer = ohne Namen. Gibt es Namen, reicht die Spur bis zur letzten Stufe.
    std::vector<QString> stufen;

    [[nodiscard]] bool operator==(const KernSchalter&) const = default;
};

/// Seit 34m-10e (AT3-1 a): eine Linie, die der Kern eines Instruments liest (`kern::KernLinie`) — eine Linien-Spur des
/// Musters mit diesem Namen gibt ihm ihre Werte ueber den Ton, geklemmt auf `von` … `bis`; ohne Punkte gilt `vorgabe`.
struct KernLinieAngabe
{
    QString name;
    double von = 0.0;
    double bis = 1.0;
    double vorgabe = 0.0;
    QString einheit;  ///< etwa `cent`; leer = ohne

    [[nodiscard]] bool operator==(const KernLinieAngabe&) const = default;
};

/// Seit GS-5-4 / GS-5-5 (GS13 a, GS14 a): eine Harfe mit Pedalmechanik — das Diagramm der Tafel (C D E F G A H, −1 … 1)
/// und der Umfang ihrer Saiten. Damit findet die Planung die Saite einer Note unter dem Diagramm (`gespielterStamm`, wie der
/// Kern), das Flageolett (Teilton 2) und das Ende von *Let ring*.
struct HarfenAuskunft
{
    std::array<int, 7> tafel{};
    int noteMin = 0;
    int noteMax = 127;

    [[nodiscard]] bool operator==(const HarfenAuskunft&) const = default;
};

/// Seit 34m-10f-3 (AZ1 a, LV1 a): wie ein Instrument atmet — sein Flussgesetz (`kern::KernTyp::flussAus` aus den Werten der
/// ersten eingeschalteten Kern-Schicht mit Gesetz) und die Linie, die mit der Expression den Faktor bildet. Gleich heisst:
/// dasselbe Gesetz (derselbe Zeiger) und dieselbe Linie.
struct FlussAuskunft
{
    std::shared_ptr<const core_models::FlowLaw> gesetz;
    QString atemLinie;  ///< leer = keine (der Faktor ist dann die Expression allein)

    [[nodiscard]] bool operator==(const FlussAuskunft& o) const { return gesetz == o.gesetz && atemLinie == o.atemLinie; }
};

/// Seit 34m-10f-5 (ST1 a, ST1-1 a): wie die Intonation eines Instruments streut — je Taste die Standardabweichung in Cent
/// (`kern::KernTyp::streuungAus` aus den Werten der ersten eingeschalteten Kern-Schicht mit Gesetz) und die Linie des Kerns,
/// auf die der Versatz je Vorkommen geht. Gleich heisst: dasselbe Gesetz (derselbe Zeiger) und dieselbe Linie.
struct StreuAuskunft
{
    std::shared_ptr<const core_models::SpreadLaw> gesetz;
    QString linie;

    [[nodiscard]] bool operator==(const StreuAuskunft& o) const { return gesetz == o.gesetz && linie == o.linie; }
};

/// Seit S306 (HP7-3 a, HP7-4 a): der Daempfer eines Instruments mit Hammer-Saite — die Spur *Sustain* setzt ihn auf 16 Stufen.
/// Gleich heisst: dasselbe Gesetz (derselbe Zeiger), dieselbe Spur, dieselben Schichten.
struct DaempferAuskunft
{
    /// So lange (s bis −60 dB) klingt eine gespielte Hoehe auf einer Stufe — die laengste der Schichten mit Daempfer, ihr
    /// Versatz eingerechnet; 0 = kein Daempfer an dieser Taste.
    std::shared_ptr<const core_models::DamperLaw> gesetz;
    QString spur;  ///< die Spur des Kerns (`kern::KernAuskunft::daempferSpur`)
    /// Klingen daneben Schichten ohne Daempfer? Die haelt das Pedal wie bisher ab `kPedalSchwelle` (SK6 a).
    bool andereSchichten = false;

    [[nodiscard]] bool operator==(const DaempferAuskunft& o) const
    {
        return gesetz == o.gesetz && spur == o.spur && andereSchichten == o.andereSchichten;
    }
};

}  // namespace lumi::loop

namespace lumi::core_models::hammer
{
class SympatheticResonance;
}

namespace lumi::loop
{

/// Seit 31e-2 (UF8 a, MS1 a): was die Planung vom Mitschwingen eines Instruments braucht (`loop/Mitschwingen.hpp`) — das
/// Modell des Kerns, den Kern der Schicht (er sagt, wie lange die Kraft eines Tons wirkt), Versatz und Einsatz der Schicht.
/// Gleich heisst: dasselbe Modell und derselbe Kern (dieselben Zeiger), dieselbe Schicht.
struct MitschwingAuskunft
{
    std::shared_ptr<const core_models::hammer::SympatheticResonance> modell;
    std::shared_ptr<const core_models::ToneCore> tonkern;
    int versatz = 0;         ///< Halbtoene der Schicht
    double einsatzMs = 0.0;  ///< ihr Einsatz

    [[nodiscard]] bool operator==(const MitschwingAuskunft&) const = default;
};

/// Seit S303 (GR2 a): die Geraeusche der Mechanik (`loop/Geraeusche.hpp`) — welcher Satz und das `level` des Instruments.
struct GeraeuschAuskunft
{
    TastenGeraeusche satz = TastenGeraeusche::Fluegel;
    double laut = 1.0;

    [[nodiscard]] bool operator==(const GeraeuschAuskunft&) const = default;
};

/// Was die Planung ueber ein Instrument wissen muss.
struct InstrumentAuskunft
{
    /// Die Saiten; leer = kein Saiteninstrument.
    Saitensatz saiten;
    /// Tragen die Toene die Anschlagstufe im Namen (`:a<stufe>`, HK2 a)? Ja, wenn eine eingeschaltete Kern-Schicht
    /// einen Kern traegt, dessen Auskunft es sagt (`kern::KernAuskunft::stufeImNamen`, 34d; bis dahin `hammer`).
    bool stufeImNamen = false;
    /// Seit GS-5-1 (GS12 a): die Schalter der eingeschalteten Kern-Schichten — die Spuren des Kerns ohne Expression,
    /// Pitch, Vibrato und Bend (`kern::KernAuskunft::spuren`), nach Namen geordnet. Leer = keine (jede Schalter-Spur
    /// bleibt ohne Wirkung).
    std::vector<KernSchalter> schalter;
    /// Seit 34m-10e (AT3-1 a): die Linien der eingeschalteten Kern-Schichten (`kern::KernAuskunft::linien`), nach Namen
    /// geordnet; sie stehen nicht unter `schalter`. Leer = keine (jede Linien-Spur bleibt ohne Wirkung).
    std::vector<KernLinieAngabe> linien;
    /// Seit 34m-8 (BW5 a): eine eingeschaltete Kern-Schicht regt dauernd an (`kern::KernAuskunft::anregungDauernd`) — dann
    /// bekommen ihre Toene die Schalter-Spuren ueber die ganze Dauer (`TonAngabe::schalterVerlauf`), sonst den Wert am Anschlag.
    bool schalterUeberDieZeit = false;
    /// Seit 34m-8 (BW1 a, BW2 a): eine eingeschaltete Kern-Schicht liest Fall, Doit und Growl der Note
    /// (`kern::KernAuskunft::geblaseneSpielweise`) — die Toene tragen dann diese Bits (`TonAngabe::artikulationen`).
    bool geblasen = false;
    /// Seit 34m-10h-3 (BH1 a): eine eingeschaltete Kern-Schicht spielt gebundene geblasene Noten als einen Ton (`bindetGeblasen`:
    /// Rechenweg Kette, dauernde Anregung, geblasene Spielweise) — *Legato*, *Slide* und *Soft tongue* binden dann ohne Saitensatz
    /// (`bindungenImMuster`).
    bool bindet = false;
    /// Seit 34m-10h-3: neben ihr klingen Schichten, die der Kette nicht folgen (*Own note*) — sie spielen je Note ihren Ton.
    bool eigeneSchichten = false;
    /// Seit 34m-10h-3: die klingenden Tasten eines solchen Instruments, aufsteigend; leer = alle. Eine stumme Taste bindet nicht.
    std::vector<int> klingendeTasten;
    /// Seit GS-5-4 (GS13 a, GS14 a): die Harfe (`harfeVon`); leer an jedem anderen Instrument. Ihr Kern spielt *Harmonic*
    /// ohne Saitensatz als Flageolett mit Teilton 2 auf der Saite eine Oktave tiefer, und *Let ring* haelt bis zum
    /// naechsten Zupf derselben Saite oder dem Wechsel ihres Pedals (`tonImClip`).
    std::optional<HarfenAuskunft> harfe;
    /// Seit 34m-10d-1 (SA1 a): eine eingeschaltete Kern-Schicht rechnet mit ihren Werten Zufall
    /// (`kern::KernTyp::zufallJeVorkommenAus`) — dann plant die App die Toene je Vorkommen, jeder mit seiner Saat
    /// (`TonAngabe::saat`).
    bool zufallJeVorkommen = false;
    /// Seit 34m-10f-3: das Instrument atmet (`FlussAuskunft`); leer = nicht — ein Muster mit *Lungs* bleibt dann ohne Wirkung.
    std::optional<FlussAuskunft> fluss;
    /// Seit 34m-10f-5: die Intonation streut (`StreuAuskunft`); leer = nicht — ein Muster mit *Spread* bleibt dann ohne Wirkung.
    std::optional<StreuAuskunft> streuung;
    /// Seit S306: der Daempfer folgt der Spur *Sustain* stufenlos (`DaempferAuskunft`); leer = das Pedal schaltet nur.
    std::optional<DaempferAuskunft> daempfer;
    /// Seit 31e-2: die Saiten schwingen ueber den Koerper mit (`loop/Mitschwingen.hpp`); leer = nicht — kein Fenster.
    std::optional<MitschwingAuskunft> mitschwingen;
    /// Seit S303 (GR2 a): Loslass- und Pedalgeraeusche; leer = keine.
    std::optional<GeraeuschAuskunft> geraeusche;

    InstrumentAuskunft() = default;
    /// Eine Auskunft, die nur Saiten kennt — ohne Stufe im Namen.
    InstrumentAuskunft(Saitensatz saitenDesInstruments, bool mitStufe = false)  // NOLINT(google-explicit-constructor)
        : saiten(std::move(saitenDesInstruments)), stufeImNamen(mitStufe)
    {
    }

    [[nodiscard]] bool operator==(const InstrumentAuskunft&) const = default;
};

/// Die Auskunft beim Namen, den ein Muster nennt. Leer (keine Funktion) = jedes
/// Instrument gilt als eines ohne Saiten und ohne Hammer — alles wie bis Stufe 22.
using InstrumentVon = std::function<InstrumentAuskunft(const QString& instrument)>;

}  // namespace lumi::loop
