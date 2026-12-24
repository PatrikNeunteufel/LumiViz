/**
 * @file Mitschwingen.hpp
 * @brief Loop: das Mitschwingen der ungedaempften Saiten des Fluegels als Klang je Pedalfenster
 *        (docs/audio/Spielweisen_Konzept.md Stufe 31e-2; Entscheide UF8 a, UF9 a, MS1 a, MS2 a)
 *
 * Gerechnet wird im Kern (`kern::hammer::Mitschwingen`, InstrumentModels); hier steht, wie die Planung es einteilt, wie
 * ein Fenster heisst und wie sein Klang entsteht.
 *
 * - **Wer mitschwingt:** ein Instrument mit einer eingeschalteten Kern-Schicht `hammerString` mit Koerper — die erste
 *   solche (`mitschwingSchicht`). Ein Instrument ohne sie klingt Bit fuer Bit wie bis 31e-1.
 * - **Fenster** (MS1 a): je Kanal und Instrument die Strecken zwischen zwei Mal Treten des Sustain-Pedals, ihre Grenzen auf
 *   20 ms gelegt (`kMitschwingRaster`: so faellt der Anfang bei 44,1, 48, 88,2 und 96 kHz auf einen ganzen Frame).
 *   Eine Strecke ueber 4 s zerfaellt in gleich lange Stuecke, die Nachbarn ueberblenden dort 1 s (MS1-4 a,
 *   `kMitschwingHoechstensS`, `kMitschwingBlendeS`): ohne Pedal reichte ein Fenster sonst ueber das ganze Stueck. Das
 *   System ist linear: der Klang eines Fensters ist die Antwort auf die Kraefte aller Toene, soweit sie in ihm wirken, weiter
 *   durch die spaeteren Daempferlagen, bis er 0,5 s lang 80 dB unter seiner Spitze bleibt (MS1-1 a,
 *   `kMitschwingEndeDb`); die Summe ueber die Fenster ist der Klang des Ganzen bis auf diesen Rest (gemessen −84 dB
 *   gegen das Mitschwingen, −91 dB gegen den Ton).
 * - **Offen** ist eine Saite (UF8 a), solange das Sustain-Pedal getreten oder ihre Taste gehalten ist — gehalten heisst
 *   wie in der Planung ohne Sustain (`gehaltenBis`: die Note und was Sostenuto faengt) —, ab `undampedFrom` immer.
 * - **Der Name** (`mit:`) traegt alles, wovon der Klang abhaengt: das Instrument, je Ton seinen Namen, seine Stelle, sein
 *   Ende (der naechste Anschlag derselben Stimme schneidet ihn) und seinen Faktor (Rest der Anschlagstufe mal Lautstaerke
 *   des Musters), dazu die Strecken der Saiten, die das Fenster anregen kann, bis es verklungen ist
 *   (`kern::hammer::Mitschwingen::reichweite`). Zeiten in Takten der Rechnung (6 kHz) ab dem Anfang des Fensters — der
 *   Name haengt nicht an der Rate der Ausgabe und nicht an der Lage im Loop; der Tonspeicher merkt ihn unter Rate und
 *   Abdruck des Instruments wie einen Ton. Eine Bearbeitung rechnet nur die Fenster neu, deren Name sich aendert.
 * - **Die Kraefte** der Toene (bei 6 kHz, in Einheiten von `kHammerKraftBezug`) legt `rendereTon` beim Rechnen jedes Tons
 *   im Tonspeicher ab (`legeKraftAb`); fehlt eine, rechnet das Fenster den Ton (`kraftFuer`).
 * - **Im Ablauf** (`plane`) ist ein Fenster eine Stimme mit einem Schlag am Anfang des Fensters, die sich nicht selbst
 *   schneidet (wie eine eingefrorene Wellenform), mit Fader, Lautstaerke des Loops, Bus, Expression und Panorama des
 *   Clips seines ersten Tons. Sein Nachklang reicht ueber das Ende des Durchlaufs in den naechsten.
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/Auskunft.hpp"
#include "loop/Loop.hpp"
#include "loop/Rechenkern.hpp"

#include "InstrumentModels/hammer/SympatheticResonance.hpp"

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace lumi::loop
{

struct BodenImKlang;
struct Instrument;
struct Schicht;

/// Die Grenzen der Fenster liegen auf diesem Raster (Takte bei 6 kHz): 20 ms.
inline constexpr std::int64_t kMitschwingRaster = 120;
/// Hoechstens so lange klingt ein Fenster nach dem Ende seiner Kraefte (wie ein Ton, `kTonMaxSekunden`).
inline constexpr double kMitschwingNachMaxS = 30.0;
/// Ein Fenster endet, wenn sein Druck 0,5 s lang so weit (dB) unter seiner Spitze bleibt (MS1-1 a: 198 statt 320 MB an
/// der Nocturne Op. 9 Nr. 2, Rest −84 dB gegen das Mitschwingen). Teil der Klangfassung: wer ihn aendert, zaehlt
/// `kKlangfassung` hoch.
inline constexpr double kMitschwingEndeDb = 80.0;

/// MS1-4 a (S304): laenger ist keine Strecke eines Fensters (s) — eine laengere zwischen zwei Mal Treten zerfaellt in gleich
/// lange Stuecke. Sonst reicht ein Fenster ohne Pedal ueber das ganze Stueck, und der Start wartet darauf (Etude 31 s).
inline constexpr double kMitschwingHoechstensS = 4.0;
/// So lange (s) ueberblenden zwei Stuecke an einer solchen Teilung: die Gewichte ihrer Kraefte sind zusammen 1, die Summe
/// bleibt dieselbe, und keines beginnt oder endet mit einem Sprung. Hoechstens die Haelfte von `kMitschwingHoechstensS`
/// (das kuerzeste Stueck). Beide sind Teil der Klangfassung.
inline constexpr double kMitschwingBlendeS = 1.0;

/// Der Vorsatz der Namen: `mit:`.
[[nodiscard]] bool istMitschwingKlang(const QString& klang);

/// Ein Ton in einem Fenster: Zeiten in Takten bei 6 kHz ab dem Anfang des Fensters.
struct MitschwingTon
{
    QString ton;               ///< sein Name (`tonKlang`)
    std::int64_t ab = 0;       ///< sein Anschlag (vor dem Fenster negativ)
    std::int64_t bis = 0;      ///< bis hierher wirkt seine Kraft im Fenster (Ende des Fensters, Schnitt der Stimme)
    double faktor = 1.0;       ///< Rest der Anschlagstufe mal Lautstaerke des Musters

    [[nodiscard]] bool operator==(const MitschwingTon&) const = default;
};

/// Ein Fenster, wie sein Name es beschreibt.
struct MitschwingFenster
{
    QString instrument;
    std::int64_t ende = 0;  ///< so weit rechnet es (`reichweite`)
    std::vector<MitschwingTon> toene;
    /// MS1-4 a: die Ueberblendung mit dem Nachbarn an einer Teilung ohne Treten — die Kraefte steigen in [0, blendeEin)
    /// von 0 auf 1 und fallen ab `blendeAusAb` in `blendeAus` Takten von 1 auf 0; 0 = harte Grenze (an jedem Treten).
    std::int64_t blendeEin = 0;
    std::int64_t blendeAusAb = 0;
    std::int64_t blendeAus = 0;
    /// je Taste mit Daempfer, deren Saite es anregen kann, ihre Strecken in [0, ende)
    std::vector<std::pair<int, std::vector<core_models::hammer::OpenStretch>>> offen;

    [[nodiscard]] bool operator==(const MitschwingFenster&) const = default;
};

[[nodiscard]] QString mitschwingKlang(const MitschwingFenster& fenster);
[[nodiscard]] bool zerlegeMitschwingKlang(const QString& klang, MitschwingFenster& fenster);

/// Die Schicht, deren Toene mitschwingen lassen: die erste eingeschaltete Kern-Schicht `hammerString` mit Koerper, den es
/// gibt; −1 = keine.
[[nodiscard]] int mitschwingSchicht(const Instrument& instrument);
/// Die Auskunft fuer ein Instrument; leer ohne `mitschwingSchicht`.
[[nodiscard]] std::optional<MitschwingAuskunft> mitschwingAuskunft(const Instrument& instrument);
/// Das Modell einer Schicht (gemerkt unter dem Abdruck ihrer Werte und ihres Koerpers); nullptr, wenn sie keine
/// `hammerString` mit Koerper ist.
[[nodiscard]] std::shared_ptr<const core_models::hammer::SympatheticResonance> mitschwingModellFuer(const Schicht& schicht);
/// Der Koerper fuer das Mitschwingen: die Moden der Datei, der Formwert senkrecht, die Abstrahlung zu den Hoerorten links
/// und rechts des Klangs (`BodenImKlang::links`, `rechts`).
[[nodiscard]] core_models::hammer::SympatheticBody mitschwingKoerperAus(const BodenImKlang& boden);

/// Ein Fenster, wie `plane` es braucht.
struct GeplantesMitschwingen
{
    QString name;
    std::int64_t takt = 0;   ///< der Anfang im Durchlauf, Takte bei 6 kHz (ein Vielfaches von `kMitschwingRaster`)
    std::size_t clip = 0;    ///< der Clip seines ersten Tons im Kanal
};

/// Die Fenster eines Kanals (siehe Kopf). Ohne Auskunft oder ohne Instrument, das mitschwingt, keine. Die Toene eingefrorener
/// Clips regen mit an; ein Fenster, dessen erster Ton in einem eingefrorenen Clip liegt, faellt weg (es steckt in dessen
/// Wellenform). Traegt ein Clip `LoopClip::mitschwingenImLoop` (die Fassung eines Clips, FZ8 a), gelten diese Fenster, ohne
/// neu zu planen. `horizontDb`: bis zu welchem Pegel einer Saite ihre
/// Strecken in den Namen kommen (`reichweite`); die Planung nimmt die Vorgabe −120 dB, ein Messfall vergleicht andere.
/// `hoechstensS`: die groesste Strecke eines Fensters (MS1-4 a); 0 = ohne Grenze (nur Messfall und Test).
[[nodiscard]] std::vector<GeplantesMitschwingen> mitschwingenImKanal(const Loop& loop, std::size_t kanal, const InstrumentVon& saiten,
                                                                     const Eingefroren& eingefroren = {},
                                                                     double horizontDb = core_models::hammer::kSympatheticThresholdDb,
                                                                     double hoechstensS = kMitschwingHoechstensS);

/// Die Kraft eines Tons bei 6 kHz ablegen (aus `rendereTon`): `mono` bei `rate` in Einheiten von `kHammerKraftBezug`, ab dem
/// Einsatz `einsatz` (Frames) der Schicht. Nur fuer die Schicht `mitschwingSchicht`.
void legeKraftAb(const Instrument& instrument, const TonAngabe& ton, int rate, std::span<const float> mono, std::int64_t einsatz);

/// Solange es lebt, nimmt `legeKraftAb` auf diesem Thread diesen Abdruck des Instruments (`instrumentAbdruck`), statt ihn je
/// Ton neu zu bilden (er liest das ganze Instrument als JSON). Wer Toene eines Instruments rechnet und den Abdruck schon kennt
/// (der Tonauftrag), setzt ihn um `rendereTon`.
class KraftAbdruckAmThread
{
public:
    explicit KraftAbdruckAmThread(const QByteArray& abdruck);
    ~KraftAbdruckAmThread();
    KraftAbdruckAmThread(const KraftAbdruckAmThread&) = delete;
    KraftAbdruckAmThread& operator=(const KraftAbdruckAmThread&) = delete;

private:
    const QByteArray* m_vorher = nullptr;
};
/// Die Kraft eines Tons bei 6 kHz (Mono in `Klang::daten`) aus dem Tonspeicher — sonst wird der Ton gerechnet (und als Ton
/// abgelegt). nullptr = das Instrument laesst ihn nicht mitschwingen.
[[nodiscard]] std::shared_ptr<const Klang> kraftFuer(const Instrument& instrument, const QByteArray& abdruck, const QString& ton, int rate);
/// Der Klang eines Fensters bei `rate` (Stereo, in Einheiten von `kSchalldruckBezug`, mal Lautstaerke des Instruments und
/// Pan der Schicht). `abdruck` = `instrumentAbdruck(instrument)`. Leer ohne `mitschwingSchicht`. `stilleDb`: die Rechnung
/// endet, wenn der Druck ueber 0,5 s so weit unter seiner Spitze bleibt (die Planung nimmt `kMitschwingEndeDb`, ein
/// Messfall vergleicht andere).
[[nodiscard]] Klang rendereMitschwingen(const Instrument& instrument, const QByteArray& abdruck, const MitschwingFenster& fenster, int rate,
                                        double stilleDb = kMitschwingEndeDb);

}  // namespace lumi::loop
