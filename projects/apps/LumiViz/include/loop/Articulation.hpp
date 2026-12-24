/**
 * @file Spielweise.hpp
 * @brief Loop: die Spielweisen eines Saiteninstruments — Strum und die
 *        Artikulationen einer Note (docs/audio/Saiten_Konzept.md, Stufe 24a;
 *        Entscheide Patrik S134: S-W2 a, S-W3 a, S-W4 a, S-W6 a)
 *
 * **Strum** (S-W2 a) steht als Vorgabe am Muster: der Versatz der Saiten
 * (*Spread*) und das Muster der Hand (*Hand*, S-W3 a) — je Stelle eines Takts
 * ein Anschlag nach unten oder oben. Ein neues Muster bekommt die Vorgabe des
 * Instruments (`Saitensatz::strum`). Ein Akkord — die Noten, die am selben
 * Schritt anschlagen — kann abweichen: ein `Anschlag` in der Liste des Musters
 * (S-W4 a).
 *
 * Die **Artikulationen** gehoeren der Note (S-W4 a: was eine Saite betrifft,
 * steht an der Note; was die Hand betrifft, am Zeitpunkt).
 *
 * Hier steht nur das Modell — wie es klingt und wann es anschlaegt, rechnen
 * erst die Stufen 24b und 24c. Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>

#include <optional>

#include <vector>

namespace lumi::loop
{

/// Die Richtung eines Anschlags der Hand.
enum class Direction : int
{
    Ab = 0,   ///< Down: die tiefe Saite zuerst
    Up = 1,  ///< Up: die hohe Saite zuerst
};

/// Das Raster der Hand (S-W3 a): so dicht liegen die Stellen eines Takts, an
/// denen sie ab und auf geht.
enum class HandGrid : int
{
    Strike = 0,        ///< *Beat*
    HalfBeat = 1,  ///< *1/2 beat* — die Vorgabe (von Claude gesetzt: Achtel bei 4/4)
    Step = 2,       ///< *Step*
};

/// Spread: der Abstand zweier benachbarter Saiten beim Anschlag, in ms
/// (S-W12 a) — die Vorgabe nach Freire 2018 (SMC, Table 6, S. 547:
/// sechssaitig gestrummt 8–11 ms je Saite, „adagio"), die Grenze von Claude
/// gesetzt (ein langsam gebrochener Akkord).
inline constexpr double kDefaultSpreadMs = 8.0;
inline constexpr double kSpreadMaxMs = 100.0;
/// So viele Stellen traegt das Muster der Hand hoechstens: ein Takt im
/// feinsten Raster (`kRasterMax` Schlaege mit je `kRasterMax` Schritten).
inline constexpr int kHandPositionsMax = 256;

/// Strum: die Vorgabe eines Musters — und eines Instruments fuer neue Muster.
struct Strum
{
    double spreadMs = kDefaultSpreadMs;  ///< Spread: von einer Saite zur naechsten, 0 … `kSpreadMaxMs`
    HandGrid grid = HandGrid::HalfBeat;
    /// Je Stelle eines Takts die Richtung; eine Stelle dahinter wechselt ab
    /// (gerade Stellen Down, ungerade Up). Leer = *Alternate*. Gerichtet steht
    /// hier nichts, was ohnehin abwechselt (`richteStrum`).
    std::vector<Direction> hand;

    [[nodiscard]] bool operator==(const Strum&) const = default;
};

/// Die Richtung an einer Stelle der Hand: die gesetzte oder die abwechselnde.
[[nodiscard]] inline Direction directionAtPosition(const Strum& strum, int position)
{
    if (position >= 0 && position < static_cast<int>(strum.hand.size())) return strum.hand[static_cast<std::size_t>(position)];
    return position % 2 == 0 ? Direction::Ab : Direction::Up;
}
/// So viele Stellen hat ein Takt im Raster der Hand.
[[nodiscard]] int handPositions(HandGrid grid, int beatsPerBar, int stepsPerBeat);
/// Die Stelle der Hand, auf der ein Schritt des Musters anschlaegt — liegt er
/// zwischen zwei Stellen, die vorige (von Claude gesetzt, S-W3 a).
[[nodiscard]] int handPositionOf(HandGrid grid, int step, int beatsPerBar, int stepsPerBeat);
/// Werte in ihre Grenzen; das Muster der Hand hoechstens `stellen` lang, und
/// hinten weg, was ohnehin abwechselt.
void sanitizeStrum(Strum& strum, int positions = kHandPositionsMax);

/// Wie das Raster in einer Datei steht: `beat`, `halfBeat`, `step`.
[[nodiscard]] QLatin1String handGridName(HandGrid grid);
/// Fehlt es oder ist es unbekannt: `halfBeat`.
[[nodiscard]] HandGrid handGridFromName(const QString& name);
/// Das Muster der Hand als Text, je Stelle `D` oder `U`; und zurueck — ein
/// anderes Zeichen gilt als die abwechselnde Richtung an dieser Stelle.
[[nodiscard]] QString handAlsText(const std::vector<Direction>& hand);
[[nodiscard]] std::vector<Direction> handFromText(const QString& text);
/// Strum in einer Datei (`.lvloop` am Muster, `.lvinst` unter `strings`):
/// `spread` in ms, `hand` das Raster, `pattern` das Muster der Hand (nur, wenn
/// es eines gibt). Gelesen wird ungerichtet — wer liest, richtet.
[[nodiscard]] QJsonObject strumAlsJson(const Strum& strum);
[[nodiscard]] Strum strumFromJson(const QJsonObject& o);

/// Wie ein Akkord angeschlagen wird, der vom Muster abweicht (S-W4 a).
enum class StrokeKind : int
{
    Hand = 0,      ///< *Follow hand*: die Richtung der Stelle — dann weicht nur der Versatz ab
    Ab = 1,        ///< *Down*
    Up = 2,       ///< *Up*
    Together = 3,  ///< *Together*: alle Saiten zugleich
};

/// Die Abweichung eines Akkords: am Schritt, an dem seine Noten anschlagen.
struct Stroke
{
    int step = 0;
    StrokeKind art = StrokeKind::Hand;
    double spreadMs = -1.0;  ///< −1 = wie das Muster, sonst 0 … `kSpreadMaxMs`

    /// Weicht er ueberhaupt ab? Ein Eintrag „wie das Muster" in beidem faellt weg.
    [[nodiscard]] bool deviates() const { return art != StrokeKind::Hand || spreadMs >= 0.0; }
    [[nodiscard]] bool operator==(const Stroke&) const = default;
};

/// Wie die Art in einer Datei steht: `hand`, `down`, `up`, `together`.
[[nodiscard]] QLatin1String strokeKindName(StrokeKind art);
/// Unbekannt: `hand`.
[[nodiscard]] StrokeKind strokeKindFromName(const QString& name);

/// Die Artikulationen einer Note (S-W1 a, erste Stufe) als Bits von
/// `Note::artikulationen`; frei kombinierbar (von Claude gesetzt).
enum Articulation : int
{
    kPalmMute = 1,  ///< *Palm mute*: der Handballen daempft am Steg
    kLetRing = 2,   ///< *Let ring*: klingt bis zur naechsten Note auf derselben Saite
    kTapping = 4,   ///< *Tapping*: am Bund angeschlagen
    kHarmonic = 8,  ///< *Harmonic*: ein Flageolett (S-W7 a)
    // --- zweite Stufe (Stufe 25a, S-L1 a): an der Zielnote, sie kommt von der vorigen
    // Note auf derselben Saite und wird nicht angeschlagen
    kLegato = 16,  ///< *Legato*: Hammer-on (hoeher) oder Pull-off (tiefer) — nach der Richtung benannt
    kSlide = 32,   ///< *Slide*: gleitet von der vorigen Note auf derselben Saite her
    // --- Stufe 34m-8 (BW1 a, BW2 a): geblasene Noten, an einem Kern mit `geblaseneSpielweise`
    kFall = 64,    ///< *Fall*: am Ende gleitet die Lippe abwaerts
    kDoit = 128,   ///< *Doit*: am Ende gleitet die Lippe aufwaerts
    kGrowl = 256,  ///< *Growl*: in den Ton gesungen
    // --- Stufe 34m-10h-3 (BH1 a): wie Legato und Slide an der Zielnote, nur an einem geblasenen Instrument
    kSoft = 512,  ///< *Soft tongue*: gebunden mit weichem Stoss der Zunge
    // --- S304 (31g, RG2 a): nur an einem Instrument mit zwei Manualen (`hatManuale`)
    kUpperManual = 1024,  ///< *Manual: Upper*: die Note liegt auf dem oberen Manual; ohne das Bit auf dem unteren
};
/// Alle Bits, die dieses Programm kennt — andere fallen beim Lesen weg.
inline constexpr int kAllArticulations = kPalmMute | kLetRing | kTapping | kHarmonic | kLegato | kSlide | kFall | kDoit | kGrowl | kSoft | kUpperManual;
/// Die Bits einer geblasenen Note (34m-8); Fall und Doit schliessen sich aus.
inline constexpr int kBlown = kFall | kDoit | kGrowl;
/// Die Bits, die eine Note mit der vorigen auf ihrer Saite verbinden.
inline constexpr int kConnected = kLegato | kSlide;
/// … und die, die eine geblasene Note an die vorige binden (34m-10h-3, BH1 a); sie schliessen sich aus.
inline constexpr int kSlurred = kLegato | kSlide | kSoft;

/// Ein Punkt der Kurve eines Bends (Stufe 25a, S-L2 a).
struct BendPoint
{
    double time = 0.0;       ///< Anteil der Notenlaenge, 0 … 1 — wird die Note laenger, dehnt sich der Bend
    double semitones = 0.0;  ///< die Biegung ueber dem gegriffenen Ton, 0 … `kBendHalbtoeneMax`, in Vierteln

    [[nodiscard]] bool operator==(const BendPoint&) const = default;
};
/// So weit biegt ein Bend hoechstens (S-L15 b: vier Halbtoene, zwei Ganztoene — vorher
/// drei nach S-L2 a) — und in welchem Raster (Vierteltoene).
inline constexpr double kBendSemitonesMax = 4.0;
inline constexpr double kBendGrid = 0.25;
/// So viele Punkte traegt eine Kurve hoechstens (von Claude gesetzt: die Vorlagen
/// brauchen vier, eine gezeichnete Kurve selten mehr als acht).
inline constexpr int kBendPointsMax = 16;

/// Werte in ihre Grenzen, die Biegung ins Raster, nach der Zeit sortiert;
/// zweimal dieselbe Zeit: der spaetere Punkt gilt (er ist der Sprung); hoechstens
/// `kBendPunkteMax`. Biegt die Kurve nirgends, ist sie leer — kein Bend.
void sanitizeBend(std::vector<BendPoint>& bend);
/// Die Biegung zur Zeit `zeit` (Anteil der Note), linear zwischen den Punkten;
/// vor dem ersten der erste, nach dem letzten der letzte; ohne Punkte 0.
[[nodiscard]] double bendAt(const std::vector<BendPoint>& bend, double time);
/// Die Vorlagen eines Bends (Stufe 26d, S-L2 a, S-L3 a F): sie schreiben Punkte —
/// gespeichert wird die Kurve, nicht der Name.
enum class BendTemplate : int
{
    None = 0,       ///< None: kein Bend
    Bend,            ///< hinauf und gehalten
    BendRelease,     ///< Bend and release: hinauf, gehalten, zurueck
    PreBend,         ///< Pre-bend: schon gebogen angeschlagen, gehalten
    PreBendRelease,  ///< Pre-bend and release: gebogen angeschlagen, dann zurueck
};
/// Die Punkte einer Vorlage mit dieser Hoehe (Halbtoene, im Raster, bis
/// `kBendHalbtoeneMax`). Die Zeiten sind von Claude gesetzt (S137): Bend steigt im
/// ersten Drittel der Note; Bend and release steigt bis 0,3, haelt bis 0,6, ist bei 0,9
/// zurueck; Pre-bend and release haelt bis 0,5 und ist bei 0,8 zurueck.
[[nodiscard]] std::vector<BendPoint> bendTemplate(BendTemplate art, double semitones);
/// Die Vorlage, deren Form die Kurve hat (gleich welche Hoehe); nichts = eine eigene Form.
[[nodiscard]] std::optional<BendTemplate> bendTemplateOf(const std::vector<BendPoint>& bend);
/// Die hoechste Biegung einer Kurve; 0 = kein Bend.
[[nodiscard]] double bendHeight(const std::vector<BendPoint>& bend);
/// Wie die Hoehe eines Bends geschrieben wird, in Ganztoenen wie in Tabs: „½" (ein
/// Halbton), „full" (zwei), „1½" (drei), „2" (vier); dazwischen Achtel und Viertel („¼", „¾", „1¼").
[[nodiscard]] QString bendText(double semitones);

/// Der Bend in der `.lvloop` (seit Fassung 10): je Punkt `[zeit, halbtoene]`.
/// Gelesen wird ungerichtet — wer liest, richtet.
[[nodiscard]] QJsonArray bendAlsJson(const std::vector<BendPoint>& bend);
[[nodiscard]] std::vector<BendPoint> bendFromJson(const QJsonArray& values);

}  // namespace lumi::loop
