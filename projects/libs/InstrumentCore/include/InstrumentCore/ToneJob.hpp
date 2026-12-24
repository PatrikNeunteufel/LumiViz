/**
 * @file Tonauftrag.hpp
 * @brief InstrumentCore: was ein Kern rechnen soll — Notenfolge, Stufe, Spuren, Rate, Laenge (Instrumente_IC_Konzept.md
 *        IK2-3 a)
 *
 * Ein Auftrag traegt eine Note, eine Kette (ein Ton ueber mehrere Noten) oder die Noten eines Clips (IC T2 a). **Zeit
 * ueberall in Frames** (`Frames`, auch die Punkte der Spuren), gezaehlt ab dem Anfang des Tons. Die Tonhoehe kommt
 * von aussen (`hz`; die Stimmung bleibt in der App, `tonHz`). Die Staerke ist die Anschlagstufe in dB (≤ 0, wie
 * `:a<stufe>`, `Anschlag.hpp`); dazu die Expression als Spur 0 … 1. Wie ein Kern daraus seine `staerke` 0 … 1 macht,
 * steht in seinem Adapter und im Uebernahme-Journal.
 *
 * `KettenNote` gab es in IC viermal je Klasse (Bogen, Blech, Rohrblatt, Luftstrahl: `{abS, note, hz}` in Sekunden) —
 * hier einmal, in Frames (IK2-2 a).
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::kern
{

/// Zeit in Abtastwerten (IK2-3 a).
using Frames = std::int64_t;

/// Seit 0.12.0 (34k-8b, GZ1-1 a): in welche Richtung die Saite angeschlagen wird — Down (die tiefe Saite eines Akkords
/// zuerst, wie die App `Richtung::Ab` zaehlt) oder Up.
enum class Anschlagrichtung : int
{
    Ab = 0,
    Auf = 1,
};

/// Seit 0.13.0 (34k-8c, ZG3 b; ersetzt `bool gleitet`): wie eine Note an die vorige gebunden ist.
enum class Bindung : int
{
    Neu = 0,     ///< neu angeschlagen
    Legato = 1,  ///< aus der vorigen gebunden, die Hand springt (Hammer-on, Pull-off)
    Slide = 2,   ///< aus der vorigen gebunden, die Hand gleitet
    /// Seit 0.23.0 (34m-10h-2, BH1 a): gebunden mit weichem Stoss der Zunge (*Soft tongue* am Blech). Kerne ohne Blech lesen sie
    /// wie Legato
    Weich = 3,
};

/// Seit 0.15.0 (34m-8, BW1 a): eine Geste am Ende einer geblasenen Note — die Lippe gleitet ab (*Fall*) oder hinauf (*Doit*).
/// Kerne ohne Blechblaeser lesen sie nicht.
enum class Endgeste : int
{
    Keine = 0,
    Fall = 1,
    Doit = 2,
};

/// S304 (RG2 a, F-5 a): auf welchem Manual eine Note gespielt wird. Kerne mit einem Manual lesen es nicht.
enum class Manual : int
{
    Unten = 0,
    Oben = 1,
};

/// Seit 0.12.0: der hoechste Teilton eines Flageoletts (`KettenNote::teilton`; die App nimmt ihn als `kFlageolettTeiltonMax`).
inline constexpr int kFlageolettTeiltonMax = 6;

/// Eine Note einer Notenfolge.
struct KettenNote
{
    Frames beginn = 0;     ///< ab hier klingt die Note (Frames ab Anfang des Tons)
    Frames ende = 0;       ///< hier wird sie losgelassen (> beginn)
    int note = 60;         ///< MIDI 0 … 127
    double hz = 261.6255653005986;
    /// Seit 0.13.0 (ZG3 b): neu angeschlagen oder aus der vorigen Note gebunden (Legato, Slide); bis 0.12.0 `bool gleitet`
    Bindung bindung = Bindung::Neu;
    /// Seit 0.7.0 (34k-7b, ZK2 a): die Saite des Saitensatzes, auf der die Note klingt (0 … , die Stelle in
    /// `Saitensatz::leer` der App; ein Chor ist eine Saite), und der Bund darauf (0 = leer, gezaehlt ab dem Capo).
    /// −1 = ohne Angabe — dann waehlt der Kern wie bisher; Kerne ohne Saitensatz lesen beides nicht.
    int saite = -1;
    int bund = -1;
    /// Seit 0.12.0 (34k-8b, GZ1-1 a, ZG1 a): wie die Note am Saitensatz gespielt wird. Ohne Angabe (Down, nichts gedaempft,
    /// gezupft, Teilton 1) wie bisher; Kerne ohne Saitensatz lesen es nicht.
    Anschlagrichtung richtung = Anschlagrichtung::Ab;
    bool gedaempft = false;  ///< *Palm mute*: der Handballen liegt nahe am Steg auf der Saite
    bool getippt = false;    ///< *Tapping*: der Finger schlaegt die Saite am Bund an, statt sie zu zupfen
    /// *Harmonic*: der Teilton, der klingt (2 … `kFlageolettTeiltonMax`; 1 = keines). `note` und `hz` sind die klingende
    /// Hoehe, gegriffen ist die Saite um diesen Teilton tiefer (`bund` zaehlt die gegriffene Stelle).
    int teilton = 1;
    /// Seit 0.15.0 (34m-8, BW1 a, BW2 a): Endgeste und Growl einer geblasenen Note. Ohne Angabe (keine, ohne Growl) wie
    /// bisher; ein Kern mit Ketten liest die Endgeste an der Note, die die Kette beendet
    Endgeste endgeste = Endgeste::Keine;
    bool growl = false;
    /// Seit 0.22.0 (34m-10h-1): die eigene Anschlagstufe der Note in dB, `kAnschlagStufeMin` … 0; ohne Angabe die des
    /// Auftrags. Gebundene Noten einer Kette tragen verschiedene Staerken; der Kern `lipReed` liest sie je Glied. Kerne, deren
    /// Kette nur einmal angeschlagen wird (`pluckedString`), lesen sie nicht
    std::optional<int> stufe = std::nullopt;
    /// S304 (RG2 a): das Manual der Note (das Cembalo); ohne Angabe das untere
    Manual manual = Manual::Unten;

    [[nodiscard]] bool operator==(const KettenNote&) const = default;
};

/// Ein Punkt einer Spur.
struct SpurPunkt
{
    Frames frame = 0;
    double wert = 0.0;

    [[nodiscard]] bool operator==(const SpurPunkt&) const = default;
};

/// Eine Spur ueber die Zeit: zwischen den Punkten linear, davor der erste, danach der letzte Wert.
struct Spur
{
    std::string name;
    std::vector<SpurPunkt> punkte;

    [[nodiscard]] bool operator==(const Spur&) const = default;
};

/// Die festen Namen der Spuren (IK2-3 a); weitere nennt ein Kern in seiner Auskunft (`motor`, `balg`, `register`,
/// `rotary` …).
namespace spur
{
inline constexpr std::string_view kExpression = "expression";  ///< 0 … 1
inline constexpr std::string_view kPitch = "pitch";            ///< Cent
inline constexpr std::string_view kVibrato = "vibrato";        ///< Cent
inline constexpr std::string_view kBend = "bend";              ///< Cent ueber der gegriffenen Hoehe (seit 0.13.0, ZG3 b)
}  // namespace spur

/// Der Auftrag an einen Kern.
struct Tonauftrag
{
    double rate = 48000.0;
    /// die Notenfolge, nach `beginn` geordnet; eine Note bei einem Kern mit Rechenweg Note
    std::vector<KettenNote> noten;
    /// die Anschlagstufe in dB, `kAnschlagStufeMin` … 0
    int stufe = 0;
    /// so viele Werte rechnet der Kern (Ende der letzten Note plus Nachklang, von der App bestimmt)
    Frames frames = 0;
    std::vector<Spur> spuren;
    /// Seit 0.7.0 (34k-7b, GZ7 a): der Koerper am Steg, fuer einen Kern, der ihn in seiner Saitenschleife rechnet
    /// (`KernAuskunft::stegImAuftrag`) oder seit 0.27.0 seine Bremsung liest (`KernTyp::saitenlastAus`); die App laedt ihn je Instrument einmal und teilt ihn ueber alle Auftraege.
    /// `nullptr` = ohne Koerper (starrer Steg). Der Vergleich der Auftraege vergleicht den Zeiger.
    std::shared_ptr<const Steg> steg;
    /// Seit 0.17.0 (34m-10d-1, SA1 a): die Saat der Zufallsprozesse eines Kerns, der je Vorkommen anders klingt
    /// (`KernTyp::zufallJeVorkommenAus`). Die App setzt sie je Vorkommen der Note (Kanal, Clip, Wiederholung, Note); 0 = ohne
    /// Zufall — der Kern rechnet dann Bit fuer Bit wie ohne seine Werte des Zufalls (Stimmer, Bezug, Messung).
    std::uint32_t saat = 0;

    [[nodiscard]] bool operator==(const Tonauftrag&) const = default;
};

/// Die Spur mit diesem Namen, oder `nullptr`.
[[nodiscard]] const Spur* findeSpur(const Tonauftrag& auftrag, std::string_view name);

/// Der Wert einer Spur an einem Frame (linear zwischen den Punkten, an den Raendern der Randwert); ohne Punkte
/// `ohne`.
[[nodiscard]] double spurWert(const Spur& spur, Frames frame, double ohne);

/// Ein Auftrag fuer eine Note: `beginn` 0, `ende` = `halten`, `frames` Werte.
[[nodiscard]] Tonauftrag einzelnote(int note, double hz, int stufe, Frames halten, Frames frames, double rate);

/// Was an einem Auftrag nicht stimmt (leer = gut): Rate ≤ 0, Stufe ausserhalb, `frames` < 0, eine Note mit
/// `ende` ≤ `beginn` oder ausserhalb 0 … 127, Noten nicht nach `beginn` geordnet, Spurpunkte nicht nach Frame
/// geordnet, ein Spurname doppelt; seit 0.7.0 Saite oder Bund unter −1, ein Bund ohne Saite, und was `pruefeSteg` am
/// Steg findet (mit „steg: “ davor); seit 0.12.0 ein Teilton ausserhalb 1 … `kFlageolettTeiltonMax` und eine
/// Richtung ausserhalb von Down und Up; seit 0.13.0 eine unbekannte Bindung und eine gebundene erste Note; seit 0.22.0 eine
/// Stufe der Note ausserhalb `kAnschlagStufeMin` … 0.
[[nodiscard]] std::vector<std::string> pruefeAuftrag(const Tonauftrag& auftrag);

}  // namespace lumi::kern
