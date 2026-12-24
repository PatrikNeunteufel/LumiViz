/**
 * @file Zeitspur.hpp
 * @brief Loop: die Spuren ueber der Zeit — Pedale, Expression, Vibrato, Pitch
 *        und die Schalter der Klang-Spielweisen (docs/audio/Spielweisen_Konzept.md,
 *        Stufe 28a; Entscheide Patrik S139/S140: SF5 d, SK1 a bis SK8 a)
 *
 * Ein Instrument-Muster traegt fuenf **Steuer-Spuren** (SF3 a, SF5 d) und die
 * **Schalter** seiner Klang-Spielweisen (SF8 a) — die Regler eines Keyboards
 * ueber der Zeit, in Schritten des Musters. Ein Clip traegt dazu einen Verlauf
 * **Expression** in Takten ab seinem Anfang (SK8 a), mit der Spur des Musters
 * malgenommen.
 *
 * Eine leere Spur ist die Vorgabe des Instruments: kein Pedal, Expression 1,
 * Vibrato und Pitch von der Schicht. Hier steht nur das Modell — wie es klingt,
 * rechnen die Stufen 28b und 28c. Kein Qt-Widget, keine Audio-Engine.
 *
 * `Spur` heisst im Loop schon die Spur eines Drumkits; daher `Zeitspur`.
 */
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>

#include <array>
#include <cmath>
#include <vector>

namespace lumi::loop
{

/// Ein Punkt einer Spur: an einer Stelle ein Wert. Die Stelle zaehlt im Muster
/// in Schritten, am Clip in Takten, jeweils mit Bruchteil.
struct LanePoint
{
    double position = 0.0;
    double value = 0.0;

    [[nodiscard]] bool operator==(const LanePoint&) const = default;
};

/// So viele Punkte traegt eine Spur hoechstens (von Claude gesetzt: eine Grenze
/// fuer die Datei — ein Muster von 64 Takten mit 16 Punkten je Takt braucht 1024).
inline constexpr int kTimeLanePointsMax = 4096;

/// Die fuenf Steuer-Spielweisen (SF3 a), in der Reihenfolge der Spuren im Editor
/// (Skizze §1a).
enum class ControlLane : int
{
    Sustain = 0,    ///< Pedal: Noten klingen weiter, bis es losgelassen wird
    Sostenuto = 1,  ///< Pedal: nur die beim Treten klingenden Noten werden gehalten
    Expression = 2, ///< Staerke ueber der Zeit, 0 … 1 (SK4 a)
    Vibrato = 3,    ///< Tiefe ueber der Zeit, in Cent (SF4 a)
    Pitch = 4,      ///< Tonhoehe ueber der Zeit, in Halbtoenen (SK3 a)
};
inline constexpr int kControlLanes = 5;
inline constexpr std::array<ControlLane, kControlLanes> kAllControlLanes{
    ControlLane::Sustain, ControlLane::Sostenuto, ControlLane::Expression, ControlLane::Vibrato, ControlLane::Pitch};

/// Die Grenzen der Werte: Pedale und Expression 0 … 1, Vibrato in Cent wie
/// `vibratoDepth` einer Schicht, Pitch so weit, wie die groesste *Pitch range*
/// reicht (SK3 a: die Grenze des Instruments gilt erst beim Rechnen).
inline constexpr double kVibratoCentMax = 100.0;
inline constexpr double kPitchSemitonesMax = 24.0;
[[nodiscard]] double laneMin(ControlLane lane);
[[nodiscard]] double laneMax(ControlLane lane);
/// Die Tiefe des Vibratos „wie die Schicht“: die Vorgabe der Spur Vibrato (SV1 a). Die Spur
/// selbst traegt nie diesen Wert; im Verlauf eines Tons (`TonPunkt::cent`) steht er, wo die
/// Spur noch keinen Punkt hat — die Schicht setzt dort ihre eigene Tiefe ein.
inline constexpr double kVibratoOfLayer = -1.0;
/// Die Vorgabe einer Steuer-Spur (SV1 a): sie gilt bis zum ersten Punkt — Pedale 0 (oben),
/// Expression 1, Pitch 0, Vibrato die Tiefe der Schicht (`kVibratoDerSchicht`).
[[nodiscard]] double laneDefault(ControlLane lane);
/// Wie die Spur in einer Datei heisst: `sustain`, `sostenuto`, `expression`,
/// `vibrato`, `pitch`.
[[nodiscard]] QLatin1String controlLaneName(ControlLane lane);
/// Der Pegel einer Expression `e` in dB (SK9 a: e², also 40 · lg e); bei 0 −∞.
[[nodiscard]] inline double expressionDb(double e)
{
    return 40.0 * std::log10(e);
}

/// Die Grenzen eines Schalters in der Datei (SR2 a, S273): ein Schutz, kein Bereich — gerundet und geklemmt wird beim Lesen
/// nach dem Bereich des Kerns (`KernSchalter::von`, `bis`, `ganzzahl`); bis S273 ganz von −1 bis 1 (GS-5-3, GS12 a).
inline constexpr double kSwitchMin = -16.0;
inline constexpr double kSwitchMax = 16.0;

/// Ein Schalter einer Klang-Spielweise ueber der Zeit (SF8 a), etwa *Una corda*:
/// an (1) oder aus (0) ab jeder Stelle; seit GS-5-3 (GS12 a) auch −1 — die Pedale
/// der Harfe stehen auf ♭ (−1), ♮ (0) oder ♯ (1). Beim Namen genannt; welche es
/// gibt, bringen die Bauarten (ab der Hammer-Saite); was ein Schalter davon nimmt,
/// sagt der Kern (`KernSchalter`).
struct SwitchLane
{
    QString art;  ///< der Name in der Datei, etwa `unaCorda`
    std::vector<LanePoint> points;

    [[nodiscard]] bool operator==(const SwitchLane&) const = default;
};

/// Die Grenzen einer Linie des Kerns in der Datei (34m-10e, AT3-1 a): ein Schutz wie bei den Schaltern — geklemmt wird
/// beim Lesen nach dem Bereich des Kerns (`KernLinieAngabe::von`, `bis`).
inline constexpr double kLineMin = -100000.0;
inline constexpr double kLineMax = 100000.0;

/// Seit Fassung 21 (34m-10e, AT3-1 a): eine Linie, die der Kern eines Instruments liest, etwa *Atem* (`breath`) und *Lippe*
/// (`lip`) am Blech — beim Namen wie ein Schalter, aber linear zwischen den Punkten wie die Steuer-Spuren (SV1 a, SV2 a);
/// was sie bedeutet und welchen Bereich sie hat, sagt der Kern (`KernLinieAngabe`).
struct LineLane
{
    QString name;  ///< der Name in der Datei, etwa `breath`
    std::vector<LanePoint> points;

    [[nodiscard]] bool operator==(const LineLane&) const = default;
};

/// Seit Fassung 22 (34m-10f-2, AZ1 a): ein Atemzeichen dauert so lange, wenn nichts anderes gesetzt ist — die kuerzeste
/// Einatempause nach Fuks 1998 (Rohrblatt; Bericht lippe-rohr/recherche/2026-12-17_S281 §4).
inline constexpr double kDefaultBreathDurationS = 0.3;
/// Die Grenzen der Dauer eines Atemzeichens (von Claude gesetzt, S281: ein Schnappen bis ein langes Atemholen).
inline constexpr double kBreathDurationMinS = 0.05;
inline constexpr double kBreathDurationMaxS = 5.0;
/// So kurz wird eine Note vor einem Atemzeichen hoechstens (von Claude gesetzt, S281): ist sie kuerzer als der Atem, bleibt
/// ihr Anschlag hoerbar.
inline constexpr int kBreathNoteMinMs = 30;
/// 34m-10f-8 (EA1 a): so wenig atmet ein Zeichen hoechstens ein (von Claude gesetzt, S284: 5 % des Vorrats — darunter ist es
/// kein Atemzug mehr).
inline constexpr double kBreathAmountMin = 0.05;

/// Seit Fassung 22 (34m-10f-2, AZ1 a), mit Menge seit Fassung 23 (34m-10f-8, EA1 a): ein Atemzeichen. In der Datei ein Tripel
/// `[Schritt, Dauer, Menge]`, immer geschrieben; ein Paar (Fassung 22) atmet ganz.
struct BreathMark
{
    double position = 0.0;                ///< in Schritten des Musters
    double duration = kDefaultBreathDurationS;  ///< Sekunden: so lange vor dem Zeichen endet die Note davor, so lange fuellt er
    double amount = 1.0;                 ///< der Anteil des Vorrats (*Lungs*), den er einatmet (`kAtemMengeMin` … 1)

    [[nodiscard]] bool operator==(const BreathMark&) const = default;
};
/// 34m-10f-8: die Atemzeichen gerichtet — im Muster von 0 bis vor das Ende `schritte` (ohne Ende: jede Stelle), Dauer und Menge
/// in ihren Grenzen, nach der Stelle geordnet, je Stelle eines (das spaetere gilt).
void sanitizeBreath(std::vector<BreathMark>& breath, double steps);

/// Die Spuren eines Instrument-Musters.
struct TimeLanes
{
    std::array<std::vector<LanePoint>, kControlLanes> controller{};
    std::vector<SwitchLane> switchControl;
    std::vector<LineLane> lines;  ///< seit Fassung 21, nach dem Namen geordnet
    /// Seit Fassung 22 (34m-10f-2, AZ1 a): die Atemzeichen (`Atemzeichen`). Jede Note, die vor dem Zeichen anschlaegt und bis in
    /// den Atem klingt, endet um die Dauer vor ihm (die Note selbst bleibt, `atemMs` in Pedalplan.hpp). Ein Zeichen am Anfang
    /// des Musters gilt am Ende der vorigen Wiederholung (und am Ende des Clips). Je Stelle eines; in der Datei `breaths` in
    /// `lanes`, immer geschrieben
    std::vector<BreathMark> breath;

    [[nodiscard]] std::vector<LanePoint>& from(ControlLane lane) { return controller[static_cast<std::size_t>(lane)]; }
    [[nodiscard]] const std::vector<LanePoint>& from(ControlLane lane) const
    {
        return controller[static_cast<std::size_t>(lane)];
    }
    /// Traegt keine Spur einen Punkt?
    [[nodiscard]] bool empty() const;

    [[nodiscard]] bool operator==(const TimeLanes&) const = default;
};

/// Wie eine Spur zwischen ihren Punkten verlaeuft (SV2 a, SPT1-1 a).
enum class LaneKind
{
    Line,  ///< linear zwischen den Punkten; zwei Punkte an einer Stelle sind ein Sprung (Steuer-Spuren, Clip, Tempo)
    Step,  ///< ein Punkt gilt bis zum naechsten (Schalter: sie kennen keine Werte dazwischen)
};

/// Punkte in ihre Grenzen: Werte auf `min` … `max`; nach der Stelle sortiert;
/// hoechstens `kZeitspurPunkteMax`. Je Stelle: als Linie hoechstens zwei Punkte — der
/// erste und der letzte, ein Sprung (SV2 a; gleiche Werte werden einer) —, als Stufe
/// einer (der spaetere gilt). Mit `ende` > 0 (im Muster) liegen die Stellen in
/// 0 … `ende`, Punkte ab dem Ende gehen, wie Noten. Am Clip (`ende` = 0) bleiben
/// Punkte vor dem Anfang und hinter dem Ende stehen (SK8 a) — sie sind nur nicht
/// zu hoeren.
void sanitizePoints(std::vector<LanePoint>& points, double min, double max, double end = 0.0, LaneKind art = LaneKind::Line);
/// Alle Spuren eines Musters von `schritte` Schritten richten (Steuer-Spuren und Linien
/// des Kerns als Linie, Schalter als Stufe); Schalter und Linien ohne Namen gehen, je Name
/// bleibt der erste, sortiert nach dem Namen (wie in der Datei).
void sanitizeTimeLanes(TimeLanes& lanes, double steps);

/// Der Wert einer Stufenspur (Schalter) an `stelle`: der des letzten Punkts davor
/// (oder an ihr); vor dem ersten `vorher`. Ohne Punkte `vorher`.
[[nodiscard]] double levelAt(const std::vector<LanePoint>& points, double position, double previous = 0.0);
/// Der Wert einer Linie an `stelle` (SV1 a, SV2 a): vor dem ersten Punkt die `vorgabe`,
/// linear zwischen den Punkten, nach dem letzten dessen Wert; an einem Sprung (zwei
/// Punkte an einer Stelle) genau dort der Wert des zweiten. Ohne Punkte `vorgabe`.
[[nodiscard]] double curveAt(const std::vector<LanePoint>& points, double position, double defaultValue);

/// Liest eine Linie aus einer Datei vor Fassung 19 (SV1 a): liegt ihr erster Punkt nach
/// dem Anfang, bekommt sie dort einen Punkt mit dessen Wert — bis Fassung 18 galt vor
/// dem ersten Punkt sein Wert, nicht die Vorgabe. So klingt eine alte Datei gleich.
void completeStart(std::vector<LanePoint>& points);
/// Liest ein Pedal aus einer Datei vor Fassung 19 (SV2 a): bis dahin galt ein Wert bis
/// zum naechsten Punkt; jetzt laeuft die Spur als Linie — vor jedem Punkt, dessen Wert
/// ein anderer ist als der davor, steht derselbe Ort mit dem alten Wert (ein Sprung).
void stepToLine(std::vector<LanePoint>& points, double previous = 0.0);
/// Alle Steuer-Spuren eines Musters aus einer Datei vor Fassung 19: Pedale als Linie,
/// Expression, Vibrato und Pitch mit dem Punkt am Anfang. Schalter bleiben Stufen.
void timeLanesBeforeVersion19(TimeLanes& lanes);

/// In einer Datei je Punkt `[stelle, wert]`. Gelesen wird ungerichtet — wer
/// liest, richtet.
[[nodiscard]] QJsonArray pointsToJson(const std::vector<LanePoint>& points);
[[nodiscard]] std::vector<LanePoint> pointsFromJson(const QJsonArray& values);
/// Die Spuren eines Musters in der `.lvloop` (seit Fassung 12, immer geschrieben):
/// je Steuer-Spur ihr Name, dazu `switches` mit je Schalter seinem Namen, seit Fassung 21
/// `lines` mit je Linie des Kerns ihrem Namen.
[[nodiscard]] QJsonObject timeLanesToJson(const TimeLanes& lanes);
[[nodiscard]] TimeLanes timeLanesFromJson(const QJsonObject& o);

}  // namespace lumi::loop
