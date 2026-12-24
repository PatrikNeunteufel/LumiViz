/**
 * @file Loop.hpp
 * @brief Loop: das Datenmodell eines Loops und die Datei `.lvloop`
 *        (docs/audio/Loop_Konzept.md §4)
 *
 * Ein Loop ist ein **Arrangement in Takten** (Entscheide Patrik S108, L3 neu
 * und L8 a): Kanaele, in den Kanaelen Clips. Ein Clip spielt ein **Muster**
 * (die „Basis") und wiederholt es; mehrere Clips koennen dasselbe Muster
 * spielen — wer das Muster aendert, aendert sie alle.
 *
 * Ein Muster traegt alles, was sein Editor einstellt: bei einem Drumkit die
 * Spuren (das Kit) und je Spur die Schritte. Eine Spur verweist auf einen
 * Klang: einen Namen aus dem mitgelieferten Kit (`kit:<Name>`) oder eine
 * Sample-Datei — eingebettet wird nichts. Bei einem Instrument (Stufe 9,
 * Entscheid I1 c) sind es das Instrument und die Noten.
 *
 * Tempo und Raster stehen im Loop und gelten fuer alles darin (L2 b). Die
 * Datei `.lvloop` ist das ganze Arrangement. Kein Qt-Widget, keine
 * Audio-Engine: reines Modell.
 */
#pragma once

#include "loop/EffectBlocks.hpp"
#include "loop/Info.hpp"  // InstrumentVon (HT5 a); bringt Saiten.hpp mit
#include "loop/Tempo.hpp"
#include "loop/WavePattern.hpp"
#include "loop/TimeLane.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// Die Fassung der Datei `.lvloop`, die das Programm schreibt (Verlauf in `Loop.cpp`); Tests pruefen gegen sie, nie
/// gegen eine Zahl. 25 seit S304 (31g, RG2 a: das obere Manual an der Note); 23 seit S284 (34m-10f-8: Atemzeichen mit Menge, EA1 a); 22 seit S281 (34m-10f-2: die Atemzeichen
/// `breaths` am Muster, AZ1 a); 21 seit S280 (34m-10e: die Linien des Kerns `lines` am Muster, AT3-1 a); 20 seit S266
/// (SPT-3: die Tempo-Spur `tempo`, TP1 a, TP1-1 a).
inline constexpr int kLoopFormatVersion = 25;
inline constexpr double kBpmMin = 20.0;
inline constexpr double kBpmMax = 400.0;
inline constexpr int kGridMax = 16;  ///< hoechstens so viele Schlaege je Takt und Schritte je Schlag
/// Ein Muster ist mindestens so lang (Entscheid Patrik B1 a, S124: zum
/// Probieren ein Takt; bis S124 war es 4).
inline constexpr int kBarsMin = 1;
/// So lang beginnt ein neues Muster — und ein neuer Clip (Vorgabe Patrik S108,
/// bestaetigt mit B1 a).
inline constexpr int kBarsNew = 4;
inline constexpr int kBarsMax = 64;   ///< hoechstens so viele Takte je Muster
/// Der Abstand des Swings eines Musters zum Swing des Loops (Stufe 15a, Entscheid Patrik
/// RS1-1 a): −1 … 1 wie `Loop::swing` (0 … 1), im Programm in Prozentpunkten.
inline constexpr double kSwingOffsetMax = 1.0;

/// Der Vorsatz eines Klangs aus dem mitgelieferten Kit: `kit:kick`.
[[nodiscard]] bool isKitSound(const QString& sound);
/// Der Vorsatz eines mitgelieferten Samples: `lib:voice_female_ah` — die Datei
/// `asset/loop/samples/voice_female_ah.wav` (Entscheid 1 a, Patrik S123).
[[nodiscard]] bool isLibrarySound(const QString& sound);
/// Mitgeliefert und schreibgeschuetzt: ein Klang des Kits oder ein
/// mitgeliefertes Sample. Eine Datei nennt ihn beim Namen, nie als Pfad.
[[nodiscard]] bool isBundledSound(const QString& sound);

/// Ein Pfad, wie ihn eine Datei des Loops traegt: relativ zu `basisOrdner`,
/// wenn die Datei darunter liegt, sonst absolut (wie in der `.lvcomp`).
[[nodiscard]] QString pathForFile(const QString& file, const QString& baseFolder);
/// Der Rueckweg: ein relativer Eintrag gilt ab `basisOrdner`.
[[nodiscard]] QString pathFromFile(const QString& entry, const QString& baseFolder);
/// Der Vorsatz eines eigenen Samples aus dem Benutzerordner: `user:table_knock`
/// (Sample.hpp, Entscheid S1 a).
[[nodiscard]] bool isOwnSound(const QString& sound);

/// So lang wird der Ton einer Spur gehalten, die ein Instrument spielt: die
/// Vorgabe und die Grenzen, in Millisekunden (Entscheid K2 a, Patrik S115).
inline constexpr int kTrackDurationMs = 250;
inline constexpr int kTrackDurationMinMs = 1;
inline constexpr int kTrackDurationMaxMs = 30000;

/// Ein fester Wert einer Spur des Kerns (Stufe 34h-5, TM2 a): die Spielweise, mit der eine Drum-Spur oder eine
/// Kit-Rolle ihr Instrument spielt — `stroke` 4 (Cross-Stick), `roll` 1, `snaresOff` 1 (InstrumentModels/trommel/
/// TrommelKern.hpp). Am Beginn jedes Schlags gesetzt; ein Kern liest nur die Spuren, die er kennt, eine Schicht ohne
/// Kern keine. Werte je Schritt kommen mit 31g.
struct CoreLaneValue
{
    QString name;
    double value = 0.0;

    [[nodiscard]] bool operator==(const CoreLaneValue&) const = default;
};
/// Nach Namen geordnet, jeder Name einmal (der letzte gilt), Namen nur aus Buchstaben — so traegt sie der Name des Tons.
[[nodiscard]] std::vector<CoreLaneValue> sanitizeCoreLanes(std::vector<CoreLaneValue> values);
/// In der Datei (`.lvloop`, `.lvkit`): `coreTracks` als Objekt Name → Zahl, immer geschrieben, wo ein Instrument spielt.
[[nodiscard]] QJsonObject coreLanesToJson(const std::vector<CoreLaneValue>& values);
[[nodiscard]] std::vector<CoreLaneValue> coreLanesFromJson(const QJsonObject& object);

/// Eine Spur eines Drumkits: ein Klang mit Lautstaerke und Panorama.
/// Seit Fassung 4 (Stufe 11c, Entscheid K1 a) hat sie drei Arten von Klang: einen
/// aus dem Kit, ein eigenes Sample — oder ein Instrument, das bei jedem
/// Schlag einen Ton spielt, immer dieselbe Note, immer gleich lang.
struct Track
{
    QString name;
    /// `kit:<Name>`, `user:<name>` (ein eigenes Sample) oder der Pfad einer
    /// Sample-Datei (absolut); leer = kein Klang. Zaehlt nicht, solange
    /// `instrument` gesetzt ist — bleibt aber stehen.
    QString sound;
    double loudness = 1.0;   ///< 0…1
    double pan = 0.0;    ///< -1 (links) … 1 (rechts)
    bool muted = false;
    /// Das Instrument, das die Spur spielt — genannt wie in einem Muster: ein
    /// mitgeliefertes beim Namen, ein eigenes als `user:<name>`, eine Datei
    /// beim Pfad. Leer = die Spur spielt `klang`.
    QString instrument;
    int height = 60;                ///< Note: die Tonhoehe jedes Schlags (MIDI-Nummer, 0…127)
    int durationMs = kTrackDurationMs;    ///< Length: so lang wird der Ton gehalten, danach klingt er aus
    /// Die Rolle im Kit (`loop/DrumKit.hpp`, Entscheide K1 a, K5 a, Patrik S123):
    /// „kick", „tom 2", „perc 1" … Leer = noch keine; ein Kitwechsel raet sie dann.
    /// In der Datei das freiwillige Feld `role` (keine neue Fassung).
    QString role;
    /// Seit Fassung 18 (Stufe 34h-5, TM2 a): die festen Werte der Spuren des Kerns, mit denen das Instrument jeden Schlag
    /// spielt (`richteKernSpuren`); leer = keine. In der Datei `coreTracks`, neben `instrument` immer geschrieben.
    std::vector<CoreLaneValue> coreTracks;

    Track() = default;
    /// Eine Spur mit einem Klang — wie sie bis Fassung 3 ganz beschrieben war.
    Track(QString trackName, QString trackSound, double volume = 1.0, double panorama = 0.0, bool isMuted = false)
        : name(std::move(trackName)), sound(std::move(trackSound)), loudness(volume), pan(panorama), muted(isMuted)
    {
    }

    /// Was der Rechenkern fuer diese Spur spielt: der Klang — oder der Name
    /// des Tons ihres Instruments (`tonKlang`). Leer = nichts.
    [[nodiscard]] QString isPlaying() const;

    [[nodiscard]] bool operator==(const Track&) const = default;
};

/// Die Art eines Musters — sie bestimmt seinen Editor: ein Drumkit (Spuren und
/// Schritte), ein Instrument (Noten mit Tonhoehe und Laenge, Stufe 9) oder eine
/// Tondatei (Wave, Stufe 15b, WV1 a).
enum class PatternKind : int
{
    Drumkit = 0,
    Instrument = 1,
    Wave = 2,
};

/// So viele Takte traegt ein Muster dieser Art hoechstens: ein Wave-Muster
/// `kWaveTakteMax` (WV3 a), die uebrigen `kTakteMax`.
[[nodiscard]] constexpr int maxBars(PatternKind art)
{
    return art == PatternKind::Wave ? kWaveBarsMax : kBarsMax;
}

/// Die Tonhoehen einer Note, als MIDI-Nummer: A0 bis C8, der Umfang eines
/// Klaviers (60 = C4, 69 = A4 mit 440 Hz). Bis Stufe 22 C1 bis C7; erweitert
/// mit Stufe 23a (Entscheid Patrik S-T1 a, S132) fuer die tiefe B-Saite eines
/// fuenfsaitigen Basses (B0) und die hohen Lagen einer Violine (bis A7).
inline constexpr int kPitchMin = 21;
inline constexpr int kPitchMax = 108;

/// Eine Note eines Instrument-Musters: ab einem Schritt, so viele Schritte
/// lang, in einer Tonhoehe.
struct Note
{
    int step = 0;    ///< 0 = der erste Schritt des Musters
    int length = 1;     ///< in Schritten, mindestens 1
    int height = 60;     ///< MIDI-Nummer, `kHoeheMin` … `kHoeheMax`
    double loudness = 1.0;  ///< 0…1 (groesser als 0 — eine Note ohne Lautstaerke gibt es nicht)
    /// Die Saite, auf der die Note gespielt wird (Stufe 23a, Entscheid S-M2 a):
    /// die Stelle in `Saitensatz::leer` des Instruments, 0 … `kSaitenMax` − 1;
    /// −1 = keine — dann waehlt das Programm sie nach der Regel des Musters.
    /// Die Piano-Roll setzt sie nicht von selbst, die Tabs immer. Ob die Note
    /// auf dieser Saite greifbar ist, weiss erst, wer das Instrument kennt.
    int stringIndex = -1;
    /// Die Artikulationen (Stufe 24a, S-W4 a): Bits aus `Artikulation`
    /// (Spielweise.hpp), 0 = keine. Wirken nur bei einem Instrument mit Saiten.
    int articulations = 0;
    /// Der Bend (Stufe 25a, S-L2 a): die Kurve der Biegung ueber dem gegriffenen
    /// Ton, leer = keiner. Wirkt nur bei einem Instrument mit Saiten.
    /// Mit Vorgabe `{}`: so meldet clang bei `Note{schritt, laenge, hoehe}` kein
    /// fehlendes Feld (anders als bei `Saitensatz::strum`).
    std::vector<BendPoint> bend{};
    /// Die Stimme (Stufe 31d-9, HD2 a, HD2-1 a): 0 = keine, 1 … `kStimmenMax`; ihr Name
    /// steht am Muster (`Muster::stimmen`). Wirkt nicht auf den Klang — nur auf Anzeige
    /// und Bearbeitung (etwa die Hand am Fluegel).
    int voice = 0;
    /// Versatz des Anfangs in Bruchteilen eines Schritts (31d-9, N1 a), 0 … < 1: die Note
    /// schlaegt bei `schritt + versatzAnfang` an. 0 = auf dem Raster.
    double startOffset = 0.0;
    /// Versatz des Endes in Bruchteilen eines Schritts (N1 a), > −1 … 0: die Note klingt
    /// `laenge + versatzEnde` Schritte lang — so auch kuerzer als ein Schritt (ein Vorschlag).
    double endOffset = 0.0;

    [[nodiscard]] bool operator==(const Note&) const = default;
};

/// So viele Stimmen traegt ein Muster hoechstens (HD2-1 a: die Kanaele von MIDI).
inline constexpr int kVoicesMax = 16;
/// So weit reicht ein Versatz hoechstens (N1 a): knapp unter einem Schritt — der
/// Anfang bleibt in seinem Schritt, die Dauer groesser als 0.
inline constexpr double kOffsetMax = 0.999;

/// Wo die Note anschlaegt, in Schritten ab dem Anfang des Musters, mit Bruchteil (N1 a).
[[nodiscard]] inline double noteStart(const Note& note)
{
    return note.step + note.startOffset;
}
/// Wie lange die Note klingt, in Schritten mit Bruchteil (N1 a); immer groesser als 0.
[[nodiscard]] inline double noteDuration(const Note& note)
{
    return note.length + note.endOffset;
}

/// Nennt ein Muster sein Instrument beim Pfad einer eigenen Datei (`.lvinst`)
/// — statt beim Namen eines mitgelieferten?
[[nodiscard]] bool isInstrumentFile(const QString& soundRef);
/// Das Instrument eines neuen Musters und eines Musters ohne Angabe: `piano`.
[[nodiscard]] QString instrumentDefault();

/// Der Vorsatz eines gerechneten Tons unter den Klaengen: `inst:piano:60:500`
/// — Instrument (Name oder Pfad), Tonhoehe, Dauer in Millisekunden.
[[nodiscard]] bool isTone(const QString& sound);
/// Der Name des Klangs zu einem Ton eines Instruments.
[[nodiscard]] QString toneSound(const QString& instrument, int height, int durationMs);
/// Den Namen wieder zerlegen. false = kein Ton. Ein Ton mit Saite und Ende
/// zerlegt sich hier auch — Saite und Ende fallen dabei weg.
bool parseTone(const QString& sound, QString& instrument, int& height, int& durationMs);

/// Ein Wechsel der Tonhoehe im Ton einer Kette verbundener Noten (Stufe 25b,
/// S-L1 a): ab `ms` nach dem Anschlag die gegriffene Tonhoehe `hoehe` — als
/// Sprung (Legato) oder gleitend (Slide).
struct ToneChange
{
    int ms = 0;
    int height = 60;
    bool glides = false;  ///< Slide; sonst Legato (Hammer-on oder Pull-off)
    // --- seit Stufe 34m-10h-3 (BH1 a): an einer Kette geblasener Noten ---
    bool soft = false;            ///< *Soft tongue*
    std::optional<int> velocityLevel{};    ///< die Anschlagstufe dieser Note; leer = die des Tons (an der Saite immer)
    bool growl = false;            ///< *Growl* dieser Note

    [[nodiscard]] bool operator==(const ToneChange&) const = default;
};
/// Ein Punkt der Biegung eines Tons (Stufe 25b, S-L2 a): `ms` nach dem Anschlag,
/// die Biegung in Vierteltoenen ueber der gegriffenen Tonhoehe.
struct ToneBend
{
    int ms = 0;
    int quarter = 0;

    [[nodiscard]] bool operator==(const ToneBend&) const = default;
};

/// Ein Punkt eines Verlaufs im Ton (Stufe 28c-1b): `ms` nach dem Anschlag ein Wert in
/// Cent — die Tonhoehe der Spur Pitch oder die Tiefe der Spur Vibrato.
struct TonePoint
{
    int ms = 0;
    int cent = 0;

    [[nodiscard]] bool operator==(const TonePoint&) const = default;
};

/// Ein Punkt eines Pegelverlaufs im Ton (Stufe 28c-2b, SK12 a): `ms` nach dem Anschlag
/// die Stärke der Expression in Tausendsteln (0 … 1000).
struct LevelPoint
{
    int ms = 0;
    int thousandths = 1000;

    [[nodiscard]] bool operator==(const LevelPoint&) const = default;
};

/// Ein Punkt einer Schalter-Spur im Ton (Stufe 34m-8, BW5 a): `ms` nach dem Anschlag ihr Wert.
struct SwitchPoint
{
    int ms = 0;
    double value = 0.0;

    [[nodiscard]] bool operator==(const SwitchPoint&) const = default;
};
/// Eine Schalter-Spur ueber dem Ton (BW5 a).
struct SwitchContour
{
    QString name;
    std::vector<SwitchPoint> points;

    [[nodiscard]] bool operator==(const SwitchContour&) const = default;
};

/// Welche Schichten ein Ton rechnet (Stufe 25c, S-L12 a): in einer Kette verbundener
/// Noten laeuft die Saite (*Extended KS*, *Waveguide*) als ein Ton ueber die Kette, mit
/// ihr jede Schicht mit *Follow string* (seit 25c-4); die uebrigen spielen je Note
/// (*Own note*). Welche folgt, sagt `folgtDerSaite` (Instrument.hpp).
enum class TonePart : int
{
    All = 0,
    Following = 1,  ///< nur die Schichten, die der Saite folgen (`:p1`)
    Own = 2,    ///< nur die Schichten mit *Own note* (`:p2`)
};

/// Ein gerechneter Ton mit allem, was ihn ausmacht (seit Stufe 23b): bei einem
/// Saiteninstrument auch die Saite und das Ende, an dem die naechste Note auf
/// derselben Saite ihn abdaempft (Entscheid S-M3 a).
struct ToneSpec
{
    QString instrument;
    int height = 60;
    int durationMs = 1;  ///< so lang wird der Ton gehalten
    int stringIndex = -1;   ///< −1 = keine (kein Saiteninstrument oder nicht greifbar)
    /// Spaetestens hier, ab dem Anschlag gezaehlt, ist der Ton still — die
    /// letzten Millisekunden blendet er aus (`kAbdaempfenMs`). 0 = kein Ende,
    /// er klingt aus wie bisher.
    int endMs = 0;
    // --- seit Stufe 24b (S-W2 a, S-W6 a, S-W7 a): was den Klang des Anschlags aendert ---
    Direction direction = Direction::Ab;  ///< Up: von der anderen Seite angeschlagen
    /// Nur die Bits, die den Klang aendern: `kPalmMute`, `kTapping`, seit 34m-8 `kFall`, `kDoit`, `kGrowl`, seit S304 `kOberesManual`. *Let ring*
    /// steckt in Dauer und Ende, *Harmonic* in `teilton`.
    int articulations = 0;
    /// Ein Flageolett: der Teilton, der klingt (2 … 6); 1 = keines. Die Tonhoehe
    /// ist die klingende, gegriffen ist sie um diesen Teilton tiefer.
    int partial = 1;
    // --- seit Stufe 25b (S-L1 a, S-L2 a): der Verlauf einer Kette und der Bend ---
    /// Die Wechsel der Tonhoehe, nach `ms` sortiert; leer = einer Tonhoehe. Der Ton
    /// beginnt mit `hoehe`.
    std::vector<ToneChange> contour{};
    /// Die Biegung, linear zwischen den Punkten, nach `ms` sortiert (zwei Punkte an
    /// derselben Stelle: ein Sprung); leer = keine.
    std::vector<ToneBend> bend{};
    /// Seit Stufe 25c (S-L12 a): welche Schichten dieser Ton rechnet.
    TonePart part = TonePart::All;
    // --- seit Stufe 28c-1b (SF4 a, SK3 a, SK10 a): die Spuren des Musters ueber dem Ton ---
    /// Die Spur Pitch: Cent ueber der Note, linear zwischen den Punkten, nach dem letzten
    /// der letzte; zwei Punkte an derselben Stelle: ein Sprung (an der Naht). Leer = keine.
    std::vector<TonePoint> pitch{};
    /// Die Spur Vibrato: die Tiefe in Cent, ebenso. Leer = das Vibrato der Schicht.
    std::vector<TonePoint> vibrato{};
    // --- seit Stufe 28c-2b (SF6 a, SF7 a, SK12 a): Expression an einem Instrument mit Saiten ---
    /// Die Spur Expression des Musters ueber dem Ton, bis zum Ende des Clips (auch im
    /// Ausklang), linear zwischen den Punkten, danach der letzte; zwei Punkte an derselben
    /// Stelle: ein Sprung (an der Naht). Leer = 1.
    std::vector<LevelPoint> patternExpression{};
    /// Die Kurve Expression am Clip ueber dem Ton, ebenso. Leer = 1. Je Abtastwert werden
    /// beide malgenommen, der Pegel ist das Quadrat (SK9 a).
    std::vector<LevelPoint> clipExpression{};
    // --- seit Stufe 31a (HA3 a, HK2 a): die Anschlagstaerke einer Hammer-Saite ---
    /// Die Stufe der Hammergeschwindigkeit (`anschlagStufe`, HammerSaite.hpp), ≤ 0;
    /// 0 = volle Staerke — und jeder Ton eines Instruments ohne Hammer.
    int velocityLevel = 0;
    // --- seit Stufe 34h-5 (TM2 a): die Spielweise einer Kern-Schicht ---
    /// Feste Werte der Spuren des Kerns am Beginn des Tons (geordnet, `richteKernSpuren`); leer = keine.
    std::vector<CoreLaneValue> coreTracks{};
    // --- seit Stufe 34m-8 (BW5 a): Schalter-Spuren ueber die Zeit fuer Kerne mit dauernder Anregung ---
    /// Je Schalter-Spur (nach Namen geordnet) ihre Stufen ueber den Ton: `ms` ab dem Anschlag, an einem Wechsel zwei Punkte
    /// an derselben Stelle; der erste Punkt ist der erste der Spur im Ton (davor gilt die Vorgabe des Instruments). Eine
    /// Spur steht hier oder in `kernSpuren`, nie in beiden. Leer = keine.
    std::vector<SwitchContour> switchContour{};
    // --- seit Stufe 34m-10d-1 (SA1 a): die Saat eines Kerns, der je Vorkommen anders klingt ---
    /// Aus Kennung des Kanals, Anfang des Clips, Wiederholung und Nummer der Note (`saatImClip`); 0 = keine (jedes Instrument,
    /// dessen Kern mit seinen Werten keinen Zufall rechnet — `InstrumentAuskunft::zufallJeVorkommen`).
    std::uint32_t seed = 0;

    [[nodiscard]] bool operator==(const ToneSpec&) const = default;
};
/// Der Name: wie `tonKlang`, bei einer Saite `:s<saite>` dahinter, dann (seit
/// Stufe 24b) `:h<teilton>` bei einem Flageolett, `:u` bei Up, `:m` bei Palm
/// mute, `:t` bei Tapping, (seit Stufe 25b, S-L6 a) `:v<ms><l|g><hoehe>,…` bei
/// einem Verlauf (seit 34m-10h-3 an geblasenen Noten auch `w` fuer Soft tongue und hinter der Hoehe `a<stufe>` und `g`
/// fuer Growl) und `:b<ms>-<viertel>,…` bei einem Bend, (seit Stufe 28c-1b)
/// `:q<ms>=<cent>,…` bei der Spur Pitch und `:w<ms>=<cent>,…` bei der Spur Vibrato,
/// (seit Stufe 28c-2b) `:x<ms>=<tausendstel>,…` bei der Spur Expression und
/// `:y<ms>=<tausendstel>,…` bei der Kurve am Clip, (seit Stufe 25c) `:p1` nur die
/// Saite, `:p2` ohne die Saite, (seit Stufe 34h-5, TM2 a) `:k<name>=<wert>,…` bei
/// festen Werten der Spuren des Kerns, (seit Stufe 34m-8, BW5 a) `:z<name>@<ms>=<wert>,…/<name>@…` bei Schalter-Spuren
/// ueber die Zeit, (seit Stufe 34m-10d-1, SA1 a) `:r<saat>` bei einer Saat, (seit Stufe 31a, HK2 a) `:a<stufe>` bei einer
/// Anschlagstufe unter 0, zuletzt `:e<ms>` bei einem Ende — ohne alles derselbe
/// Name wie bis Stufe 22.
[[nodiscard]] QString toneSound(const ToneSpec& tone);
/// Den Namen wieder zerlegen. false = kein Ton.
bool parseTone(const QString& sound, ToneSpec& tone);

/// Seit Fassung 22 (34m-10f-3, LV1 a): der Vorrat eines Spielers in Litern, wenn nichts anderes gesetzt ist (von Claude
/// gesetzt, S281, Skizze AZ1-S a: Vitalkapazitaet der Trompeter 5,3–5,7 l, eine Posaunistin blaest je Ton 3,5–3,8 l aus —
/// Bericht lippe-rohr/recherche/2026-12-17_S281 §3), und seine Grenzen.
inline constexpr double kLungsDefaultL = 4.0;
inline constexpr double kLungsMinL = 0.5;
inline constexpr double kLungsMaxL = 10.0;
/// Seit 34m-10f-3: so lange muss eine Luecke zwischen zwei Noten wenigstens dauern, damit der Spieler einatmet — die
/// kuerzeste Einatempause nach Fuks 1998 (wie `kAtemDauerVorgabeS`). Kuerzer atmet er nur an einem Atemzeichen.
inline constexpr double kBreathGapS = 0.3;

/// Seit Fassung 22 (34m-10f-3, LV1 a): die Lunge eines Instrument-Musters. Aus (Vorgabe): wie bisher, Bit fuer Bit. An und
/// das Instrument atmet (`InstrumentAuskunft::fluss`): der Vorrat sinkt mit dem Fluss je Note, ein Atemzeichen oder eine
/// Luecke von wenigstens `kLueckeAtemS` fuellt ihn ganz (Annahme von Claude, S281: gemessen ist kein Einatemfluss am Blech;
/// Kipppunkt die Texte von Bouhuys), leer endet der Ton — die Noten bis zum naechsten Einatmen bleiben stumm
/// (`lungeImClip`). In der Datei `lungs` (`on`, `capacity`), immer geschrieben.
/// FS1-1 a (S281): die Grenzen des Massstabs der Dynamik eines Musters (von Claude gesetzt).
inline constexpr double kDynamicsScaleMin = 0.1;
inline constexpr double kDynamicsScaleMax = 2.0;

struct Lungs
{
    bool an = false;
    double airSupplyL = kLungsDefaultL;
    /// FS1-1 a (S281): wie die Stufen des Musters zur gespielten Dynamik stehen — 1 = sie sind sie, 0,5 = sie sind auf die
    /// Haelfte gestaucht (die ganzen Stuecke des Blechs, AR4 a, GL1 a); der Fluss liest den Pegel durch ihn geteilt
    /// (`kern::Flussgesetz`). In der Datei `dynamicScale` in `lungs`.
    double scaleFactor = 1.0;

    [[nodiscard]] bool operator==(const Lungs&) const = default;
};

/// Ein Muster, die „Basis" eines oder mehrerer Clips. Ein **Drumkit** traegt
/// das Kit und je Spur eine Zeile, je Schritt eine Lautstaerke (0 = aus). Ein
/// **Instrument** traegt den Namen seines Instruments, Lautstaerke und
/// Panorama und seine Noten; es spielt mehrere Toene zugleich.
struct Pattern
{
    QString name;
    PatternKind art = PatternKind::Drumkit;
    int bars = kBarsNew;
    /// Swing offset (Stufe 15a, RS1-1 a): so viel swingt das Muster mehr (+) oder weniger
    /// (−) als der Loop, −`kSwingOffsetMax` … `kSwingOffsetMax`; 0 = wie der Loop. Gespielt
    /// wird `swingVon`. In der Datei `swingOffset` (seit Fassung 15, immer geschrieben).
    double swingOffset = 0.0;

    // --- Drumkit ---
    std::vector<Track> lanes;
    /// Das Kit, das zuletzt auf das Muster angewendet wurde — seine Nennung
    /// (`808`, `user:mein_trap`, ein Pfad); leer = keines (Entscheid K4 a, S123).
    /// In der Datei das freiwillige Feld `kit` (keine neue Fassung).
    QString kit;
    /// `zeilen[spur][schritt]`, 0…1; nach `Loop::richte` je Spur eine Zeile
    /// mit `takte * schritteJeTakt()` Schritten.
    std::vector<std::vector<double>> rows;

    // --- Instrument ---
    /// Das Instrument (`loop/Instrument.hpp`): der Name eines mitgelieferten,
    /// etwa `piano`, oder der Pfad einer eigenen Datei `.lvinst` (absolut).
    QString instrument;
    double loudness = 1.0;   ///< 0…1
    double pan = 0.0;    ///< -1 (links) … 1 (rechts)
    bool muted = false;
    /// Nach `Loop::richte` nach Anfang (Schritt, dann Versatz), dann Tonhoehe
    /// sortiert; je Anfang und Tonhoehe hoechstens eine, keine reicht ueber das
    /// Ende des Musters.
    std::vector<Note> notes;
    /// Die Namen der Stimmen (31d-9, HD2 a): `stimmen[0]` ist Stimme 1 einer Note,
    /// hoechstens `kStimmenMax`; leer = keine benannt. In der Datei `voices` (seit
    /// Fassung 14, immer geschrieben; Stimme und Versatz einer Note stehen in ihrer
    /// Zeile nur, wenn einer davon gesetzt ist — wie Saite und Bend).
    QStringList voices;
    /// String choice (Stufe 23a, Entscheid S-M2c a): die Regel fuer Noten ohne
    /// eigene Saite. Ein neues Muster bekommt die Vorgabe seines Instruments
    /// (`Saitensatz::wahl`). Gilt nur, wenn das Instrument Saiten traegt.
    StringChoice stringChoice = StringChoice::PerSound;
    /// Strum (Stufe 24a, S-W2 a, S-W3 a): Versatz der Saiten und das Muster der
    /// Hand fuer alle Akkorde dieses Musters. Ein neues Muster bekommt die
    /// Vorgabe seines Instruments (`Saitensatz::strum`). Gilt nur, wenn das
    /// Instrument Saiten traegt.
    Strum strum;
    /// Die Akkorde, die davon abweichen (S-W4 a): je Schritt hoechstens ein
    /// Eintrag, nach Schritt sortiert, nur an Schritten, an denen eine Note
    /// anschlaegt (`Loop::richte`). Wer Noten verschiebt, kopiert oder dreht,
    /// nimmt den Eintrag ihres Schritts mit (Auswahl.hpp, Bearbeiten.hpp).
    std::vector<Stroke> strokes;
    /// Die Spuren ueber der Zeit (Stufe 28a, SF5 d): Sustain, Sostenuto,
    /// Expression, Vibrato, Pitch und die Schalter der Klang-Spielweisen, in
    /// Schritten dieses Musters (Zeitspur.hpp). Leer = die Vorgaben des
    /// Instruments. In der Datei `lanes` (seit Fassung 12, immer geschrieben).
    /// Ein Wave-Muster traegt hier nur Expression und Pitch (Stufe 15b).
    TimeLanes timeLanes;
    /// Seit Fassung 22 (34m-10f-3, LV1 a): die Lunge (`Lunge`, oben).
    Lungs lungs;
    /// Seit Fassung 22 (34m-10f-5, ST1 a, ST1-1 a): *Spread* — zwei Spieler desselben Musters intonieren verschieden. An und das
    /// Instrument streut (`InstrumentAuskunft::streuung`): je Vorkommen einer Note ein fester Versatz aus ihrer Saat auf der
    /// Linie des Kerns (am Blech *lip*), Standardabweichung nach dem Teilton der Taste (`tonImClip`). Aus (Vorgabe): wie
    /// bisher, Bit fuer Bit. In der Datei `spread`, immer geschrieben.
    bool spread = false;

    // --- Wave (Stufe 15b) ---
    /// Datei, Ausschnitt, Lage, Gain, Blenden, Tempo, Verfahren, Autotune und Herkunft
    /// (WaveMuster.hpp); Laenge `takte` und Spuren `zeitspuren` stehen oben. Bei den
    /// anderen Arten die Vorgaben. In der Datei seit Fassung 16 (`kind: "wave"`).
    WaveSpec wave;

    [[nodiscard]] bool operator==(const Pattern&) const = default;
};

/// Der Eintrag eines Musters an einem Schritt — oder nullptr: der Akkord dort
/// folgt dem Muster.
[[nodiscard]] const Stroke* strokeAt(const Pattern& pattern, int step);
/// Einen Eintrag setzen (ersetzt den am selben Schritt); einer, der nicht
/// abweicht, entfernt ihn.
void setStroke(Pattern& pattern, const Stroke& stroke);
/// Die Eintraege in ihre Grenzen: nach Schritt sortiert, je Schritt einer (der
/// erste bleibt), keiner, der nicht abweicht, keiner an einem Schritt ohne
/// anschlagende Note. Nach jeder Aenderung an den Noten (auch in `richte`).
void sanitizeStrokes(Pattern& pattern);
/// Ein Muster bekommt die Vorgaben seines Instruments: *String choice* und
/// Strum (S-M2c a, S-W2 a) — fuer ein neues Muster und beim Wechsel des
/// Instruments.
void applyDefaults(Pattern& pattern, const StringSet& strings);
/// Beim Wechsel des Instruments (S-W13 a): je Feld (*String choice*, Strum) die
/// Vorgabe des neuen — nur, wo das Muster noch die des alten traegt. Ein
/// Instrument ohne Saiten zaehlt mit den leeren Vorgaben (`Saitensatz{}`).
/// *Anschlaege* bleiben.
void switchDefaults(Pattern& pattern, const StringSet& old, const StringSet& fresh);

// --- Effekte am Clip (Stufe 12, Entscheide Patrik S113: E2 b, F2 a) ---
// Jeder Clip traegt seine eigenen Effekte mit allen Einstellungen, gleich ob
// Drumkit oder Instrument. Seit Stufe 16a (Entscheide Patrik S117: K1 a,
// K3 a, K4 a) sind sie eine **Reihe von Bausteinen**: Filter, Distortion,
// Echo, Reverb, jeder beliebig oft, in freier Reihenfolge, hoechstens
// `kBausteineMax`. Hier steht nur das Modell.

inline constexpr double kEchoFeedbackMax = 0.9;  ///< darueber klaenge ein Echo nie aus
inline constexpr double kReverbSecMin = 0.2;
inline constexpr double kReverbSecMax = 8.0;
/// Die Grenze des Filters am Clip, in Hertz — er folgt keiner Tonhoehe.
inline constexpr double kClipFilterHzMin = 40.0;
inline constexpr double kClipFilterHzMax = 18000.0;

/// Die Zeit eines Echos als Notenwert — sie folgt dem Tempo des Loops.
enum class EchoTime : int
{
    Sixteenth = 0,
    Eighth = 1,
    DottedEighth = 2,
    Quarter = 3,
    Half = 4,
};

/// Die Laenge eines Notenwerts in Schlaegen (eine Viertel = 1).
[[nodiscard]] double echoBeats(EchoTime time);

/// Distortion: verzerrt die Summe des Clips (Drive je Schicht im Instrument
/// bleibt daneben und verzerrt je Ton).
struct ClipDistortion
{
    bool an = false;
    double drive = 0.3;  ///< 0…1
    double tone = 0.5;    ///< 0 (dunkel) … 1 (hell)
    double mix = 1.0;    ///< 0…1, der Anteil des bearbeiteten Tons

    [[nodiscard]] bool operator==(const ClipDistortion&) const = default;
};

struct ClipEcho
{
    bool an = false;
    EchoTime time = EchoTime::DottedEighth;
    double feedback = 0.4;   ///< 0…`kEchoFeedbackMax`: was jede Wiederholung an die naechste weitergibt
    double damping = 0.3;  ///< 0…1: wie schnell die Wiederholungen dunkler werden
    double mix = 0.35;       ///< 0…1

    [[nodiscard]] bool operator==(const ClipEcho&) const = default;
};

struct ClipHall
{
    bool an = false;
    double size = 0.5;    ///< 0…1, die Groesse des Raums
    double seconds = 1.8;   ///< der Nachklang, `kHallSekMin` … `kHallSekMax`
    double damping = 0.4;  ///< 0…1: wie schnell die Hoehen im Nachklang verschwinden
    double mix = 0.25;       ///< 0…1

    [[nodiscard]] bool operator==(const ClipHall&) const = default;
};

/// Filter: Art und Resonanz wie an der Schicht eines Instruments, die Grenze
/// aber in Hertz und ohne Filter envelope (K3 a).
struct ClipFilter
{
    bool an = false;
    FilterArt art = FilterArt::LowPass;
    double hz = 1000.0;     ///< `kClipFilterHzMin` … `kClipFilterHzMax`
    double resonance = 0.0;  ///< 0…1

    [[nodiscard]] bool operator==(const ClipFilter&) const = default;
};

/// Die Grenzen des Bausteins Sidechain (Stufe 15l, ST1 a), von Claude gesetzt.
inline constexpr double kSidechainDepthMaxDb = 48.0;
inline constexpr double kSidechainAttackMinMs = 0.1;
inline constexpr double kSidechainAttackMaxMs = 100.0;
inline constexpr double kSidechainReleaseMinMs = 10.0;
inline constexpr double kSidechainReleaseMaxMs = 2000.0;

/// Sidechain (Stufe 15l, Entscheide Patrik WV5 a, ST1 a): der Pegel des Clips sinkt, wenn der
/// genannte Kanal laut ist — der erste Baustein mit einem **Steuersignal**. Abgegriffen wird
/// der Kanal hinter den Effekten seiner Clips, vor Fader und Schalter (ein ausgeschalteter
/// Kanal steuert weiter). Die Huelle des Steuersignals e (Spitze beider Seiten, mit Attack
/// und Release, hoechstens 1) senkt den Clip um `tiefeDb` · e dB. Ohne Steuersignal (kein
/// Kanal, Kanal fehlt, Kreis — `steuerKanal`) laesst er den Ton, wie er ist.
struct ClipSidechain
{
    bool an = false;
    int channel = 0;            ///< die Kennung des Kanals (`Kanal::kennung`); 0 = keiner
    double depthDb = 12.0;    ///< 0 … `kSidechainTiefeMaxDb`
    double attackMs = 5.0;    ///< `kSidechainAttackMinMs` … `kSidechainAttackMaxMs`
    double releaseMs = 150.0; ///< `kSidechainReleaseMinMs` … `kSidechainReleaseMaxMs`

    [[nodiscard]] bool operator==(const ClipSidechain&) const = default;
};

/// Ein Baustein in der Reihe eines Clips. Ausgeschaltet (`an`) steht er in
/// der Reihe und wird uebersprungen. Die Folge der Arten ist die, in der bis
/// Fassung 4 der `.lvloop` fest gerechnet wurde — mit dem Filter davor; Sidechain
/// (Stufe 15l) kam hinten dazu.
using ClipEffectBlock = std::variant<ClipFilter, ClipDistortion, ClipEcho, ClipHall, ClipSidechain>;

struct ClipEffects
{
    /// Der Weg des Tons, von vorn nach hinten; leer = der Clip klingt, wie er
    /// ist. Nach `Loop::richte` hoechstens `kBausteineMax`.
    std::vector<ClipEffectBlock> series;

    [[nodiscard]] bool operator==(const ClipEffects&) const = default;
    /// Ist einer eingeschaltet? Dann zeigt der Clip die Marke „fx".
    [[nodiscard]] bool anyOn() const
    {
        return std::any_of(series.begin(), series.end(), [](const ClipEffectBlock& effectBlock) {
            return std::visit([](const auto& values) { return values.an; }, effectBlock);
        });
    }

    // --- der erste Baustein einer Art -----------------------------------
    // Kurzwege fuer den, der eine Reihe von Hand baut oder nachsieht (Tests):
    // der erste Baustein einer Art, in der alten Folge Distortion, Echo,
    // Reverb. Fenster und Klangerzeuger arbeiten seit Stufe 16 mit der
    // ganzen Reihe.

    /// Der erste Baustein dieser Art; nullptr = keiner.
    template <class Art>
    [[nodiscard]] const Art* first() const
    {
        for (const ClipEffectBlock& effectBlock : series)
            if (const Art* values = std::get_if<Art>(&effectBlock)) return values;
        return nullptr;
    }
    /// Seine Werte — oder die Vorgabe (ausgeschaltet), wenn es keinen gibt.
    template <class Art>
    [[nodiscard]] Art value() const
    {
        const Art* values = first<Art>();
        return values != nullptr ? *values : Art{};
    }
    /// Der erste Baustein dieser Art zum Aendern; fehlt er, kommt er mit der
    /// Vorgabe dazu — vor den ersten Baustein einer Art, die in der alten
    /// Folge nach ihm kommt.
    template <class Art>
    Art& hole()
    {
        for (ClipEffectBlock& effectBlock : series)
            if (Art* values = std::get_if<Art>(&effectBlock)) return *values;
        const std::size_t rank = ClipEffectBlock(Art{}).index();
        const auto slot = std::find_if(series.begin(), series.end(),
                                        [rank](const ClipEffectBlock& effectBlock) { return effectBlock.index() > rank; });
        return std::get<Art>(*series.insert(slot, ClipEffectBlock(Art{})));
    }
};

struct PlannedTone;  // Saitenplan.hpp

/// Ein Clip im Kanal: ein Muster ab einem Takt, einmal oder mehrfach
/// hintereinander. Seine Laenge ist immer ein Vielfaches der Musterlaenge.
struct LoopClip
{
    QString pattern;          ///< Name des Musters
    int startBar = 0;       ///< 0 = der erste Takt
    int repeats = 1;  ///< mindestens 1
    /// Gehoeren zum Clip, nicht zum Muster: zwei Clips derselben Basis
    /// koennen verschieden klingen.
    ClipEffects effects;
    /// Der Schalter fuer die ganze Reihe (Entscheid Patrik E1 a, S124): aus =
    /// der Clip klingt trocken, die Reihe bleibt, wie sie ist (die Marke „fx"
    /// steht matt). In der Datei `fxOn`, nur wenn aus.
    bool effectsOn = true;
    /// Der Verlauf Expression ueber den Clip (Stufe 28a, SF5 d, SK8 a): 0 … 1, in
    /// Takten ab dem Anfang des Clips, mit der Spur des Musters malgenommen; leer
    /// = 1. Punkte hinter dem Ende bleiben und sind nicht zu hoeren. In der Datei
    /// `expression` (seit Fassung 12, immer geschrieben).
    std::vector<LanePoint> expression;
    /// Freeze (Stufe 30f, Entscheid FV2 a): der Abdruck (`clipAbdruck`, 40 Hex-Zeichen)
    /// des Stands, der beim letzten Speichern eingefroren wurde; leer = nicht
    /// eingefroren. Gespielt wird die Wellenform zum **jetzigen** Abdruck — weicht er
    /// hiervon ab, ist der Clip seit dem Einfrieren veraendert. Geht nicht in den
    /// Abdruck ein. In der Datei `frozen` (seit Fassung 13, immer geschrieben).
    QString frozen;
    /// FZ8 a (S259): nur in der Fassung eines Clips (`clipFassung`, `abdruckFassung`) — die Toene seiner Saiten
    /// `[Wiederholung][Note]`, wie der Saitenplan sie im ganzen Loop setzt: mit den Enden an der Naht des Durchlaufs und an
    /// den Anschlaegen der anderen Clips im Kanal. `toeneImKanal` nimmt sie, statt sie im Clip allein neu zu setzen — so
    /// spielt der Clip allein dieselben Klaenge wie im Loop (Sanduhr, Freeze, Bounce). Leer = neu setzen. Nie in einer Datei.
    std::shared_ptr<const std::vector<std::vector<PlannedTone>>> stringsInLoop;
    /// 34m-10d-1 (SA1 a), wie FZ8 a: nur in der Fassung eines Clips — der Grund der Saat seiner Toene aus Kennung des Kanals
    /// und Anfang im ganzen Loop (`saatGrund`). Die Fassung setzt beides neu (Kennung 1, Takt 0); mit diesem Grund klingt der
    /// Clip allein wie im Loop (Sanduhr, Freeze, Bounce). Leer = aus Kanal und Clip. Nie in einer Datei.
    std::optional<std::uint32_t> seedInLoop;
    /// 31e-2 (MS1 a), wie FZ8 a: nur in der Fassung eines Clips — die Fenster des Mitschwingens, die im ganzen Loop mit einem
    /// Ton dieses Clips beginnen, je Name und Anfang (Takte bei 6 kHz im Durchlauf, `mitschwingenImKanal`). Die Fenster
    /// haengen am ganzen Kanal (die Toene der anderen Clips, die Naht des Durchlaufs); mit dieser Liste spielt der Clip allein
    /// dieselben (Sanduhr, Freeze, Bounce). Leer = neu planen. Nie in einer Datei.
    std::shared_ptr<const std::vector<std::pair<QString, std::int64_t>>> sympatheticResonanceInLoop;
    /// Wirken seine Effekte gerade — Schalter an und ein Baustein an?
    [[nodiscard]] bool effectsActive() const { return effectsOn && effects.anyOn(); }

    // Mit Konstruktor statt als Aggregat: `{muster, start, wiederholungen}`
    // steht an vielen Stellen und soll ohne die Effekte gueltig bleiben.
    LoopClip() = default;
    LoopClip(QString patternName, int start, int howOften, ClipEffects clipEffects = {})
        : pattern(std::move(patternName)), startBar(start), repeats(howOften), effects(std::move(clipEffects))
    {
    }

    [[nodiscard]] bool operator==(const LoopClip&) const = default;
};

/// Die Grenzen des Faders je Kanal in dB (Entscheid Patrik S139, LL3 a: wie das
/// Gain im Composer bis +24 dB). An der unteren Grenze schweigt der Kanal (−∞).
inline constexpr double kChannelGainMinDb = -60.0;
inline constexpr double kChannelGainMaxDb = 24.0;

struct Channel
{
    QString name;
    bool an = true;
    /// Nach `Loop::richte` nach Start sortiert und ueberlappungsfrei.
    std::vector<LoopClip> clips;
    /// Der Fader (Stufe 27e-1, LL3 a): `kKanalGainMinDb` … `kKanalGainMaxDb`,
    /// 0 = unveraendert. Er wirkt nach den Effekten der Clips, wie an einem
    /// Mischpult. In der Datei `gain` (seit Fassung 11, immer geschrieben).
    double gainDb = 0.0;
    /// Die Kennung (Stufe 15l, Entscheid Patrik ST2 a): eindeutig im Loop, ab 1; ein Baustein
    /// mit Steuersignal nennt den Kanal so — Umbenennen und Verschieben aendern nichts. 0 =
    /// noch keine: `Loop::richte` vergibt sie. In der Datei `id` (seit Fassung 17, immer).
    int id = 0;

    /// `gainDb` als Faktor auf die Amplitude: 0 dB = genau 1, an der unteren Grenze 0.
    [[nodiscard]] double gainFactor() const;

    [[nodiscard]] bool operator==(const Channel&) const = default;
};

/// Die Tags eines Loops — dasselbe Schema wie bei einem Song (Vorgabe Patrik
/// S109): liegt der Loop als Clip im Composer, zaehlt er als laufender Song,
/// und Player-Panel, Text-Vorlagen und Karaoke lesen hier, was sie bei einer
/// MP3 aus der Datei lesen. Alle Felder sind freiwillig; ohne Titel gilt der
/// Dateiname.
struct LoopTags
{
    QString title;
    QString artist;
    QString album;
    QString year;
    QString genre;
    QString trackNumber;  ///< Titelnummer
    /// Songtext wie in den Tags einer Datei abgelegt — er darf selbst
    /// LRC-Zeitmarken tragen.
    QString text;

    [[nodiscard]] bool operator==(const LoopTags&) const = default;
};

/// Die Clips, die ihre eingefrorene Wellenform spielen (Stufe 30f): je Clip — Kanal
/// (Index) und Starttakt — der Abdruck der Wellenform. Wer sie fuellt, hat nachgesehen,
/// dass die Datei zum jetzigen Abdruck vorliegt; leer = alles live, wie bis Stufe 30e.
using Frozen = std::map<std::pair<int, int>, QString>;

/// Der Klangname einer eingefrorenen Wellenform (Stufe 30f): `frozen:<abdruck>`.
[[nodiscard]] QString frozenSound(const QString& fingerprint);
/// Der Abdruck aus einem solchen Namen; leer = kein eingefrorener Klang.
[[nodiscard]] QString fingerprintOfSound(const QString& sound);

struct Loop
{
    LoopTags tags;
    double bpm = 120.0;
    int beatsPerBar = 4;
    int stepsPerBeat = 4;
    /// 0…1: verzoegert jeden zweiten Schritt eines Schlags, bei 1 um einen halben Schritt.
    double swing = 0.0;
    /// 0…1, die Lautstaerke des ganzen Loops. Die Vorgabe laesst Luft nach
    /// oben: die Spuren addieren sich, begrenzt wird nichts (Entscheid Patrik
    /// S108, L6 a). Sie wirkt nach den Effekten der Clips, wie ein Summenregler
    /// (Stufe 30, WX5 a).
    double loudness = 0.5;
    /// Der Begrenzer am Ausgang (Stufe 27e-3, Entscheide Patrik LL7 a, LL13 a): haelt
    /// die Summe unter 0 dB, solange das Loop-Panel den Loop spielt — im Composer gilt
    /// allein der Limiter der Komposition. In der Datei `limiter` (Fassung 11, immer
    /// geschrieben); fehlt es, ist er an.
    bool limiter = true;
    /// Die Tempo-Spur (SPT-3, TP1 a): Punkte in Schritten des Arrangements; vor dem ersten
    /// gilt `bpm`. Leer = das feste Tempo `bpm`, Bit fuer Bit wie bis Fassung 19. In der
    /// Datei `tempo` (Fassung 20, immer geschrieben).
    std::vector<TempoPoint> tempo;

    std::vector<Pattern> pattern;
    std::vector<Channel> channels;

    [[nodiscard]] bool operator==(const Loop&) const = default;

    [[nodiscard]] int stepsPerBar() const { return beatsPerBar * stepsPerBeat; }
    /// Die Tempoachse Schritt <-> Zeit aus `bpm`, Raster und Tempo-Spur (SPT-3).
    [[nodiscard]] TempoMap timeline() const { return TempoMap(bpm, stepsPerBeat, tempo); }
    /// Wie viele Takte ab `startTakt` `sekunden` brauchen, als Bruch (SPT-3): ohne Tempo-Spur
    /// genau `sekunden / (schlaegeJeTakt * 60 / bpm)`; 0 bei ungueltigem Tempo.
    [[nodiscard]] double barsForSeconds(int startBar, double seconds) const;
    /// Die Sekunden der Takte `startTakt` bis `startTakt + takte` (SPT-3): ohne Tempo-Spur
    /// genau `takte * (schlaegeJeTakt * 60 / bpm)`.
    [[nodiscard]] double secondsOfBars(int startBar, double bars) const;
    /// Die Zeit in einem Clip, der am Takt `startTakt` beginnt (SPT-3, TP1-5 a).
    [[nodiscard]] TimeInClip timeInClip(int startBar) const
    {
        return TimeInClip(timeline(), static_cast<double>(startBar) * stepsPerBar());
    }
    /// Das erste Muster dieses Namens; nullptr = keins.
    [[nodiscard]] const Pattern* findPattern(const QString& name) const;
    /// Laenge eines Clips in Takten: Wiederholungen mal Musterlaenge; 0, wenn
    /// es sein Muster nicht gibt.
    [[nodiscard]] int clipBars(const LoopClip& clip) const;
    /// Takte eines Durchlaufs: das Ende des letzten Clips, gleich ob sein
    /// Kanal an ist. Ohne Clips ein Takt (Stille).
    [[nodiscard]] int passBars() const;
    [[nodiscard]] int passSteps() const { return passBars() * stepsPerBar(); }
    /// Dauer eines Durchlaufs in Millisekunden (ohne Swing gerechnet — der
    /// letzte Schritt endet davon unberuehrt am Durchlauf).
    [[nodiscard]] double passMs() const;
    /// Die Klaenge aller Spuren aller Muster, jeder einmal, in der
    /// Reihenfolge ihres ersten Auftretens; Spuren ohne Klang zaehlen nicht.
    /// Dazu je Instrument-Muster die Toene seiner Noten (`tonKlang`): je
    /// Tonhoehe und Dauer einer — die Dauer haengt am Tempo.
    /// Mit `saiten` (Stufe 23b, Entscheid S-A1 a): ein Muster, dessen
    /// Instrument Saiten traegt, nennt seine Toene je Vorkommen in einem Clip,
    /// mit Saite und Ende (`toeneImKanal`, Saitenplan.hpp) — dieselbe Rechnung
    /// wie `plane`. Ohne `saiten` wie bis Stufe 22.
    /// Mit `eingefroren` (Stufe 30f): ein eingefrorener Clip nennt seine Wellenform
    /// (`frozenKlang`, hinten angehaengt in der Reihenfolge der Kanaele und Clips) statt
    /// seiner Toene — ein Muster, das nur in eingefrorenen Clips liegt, nennt keine.
    /// Ohne `eingefroren` wie bis Stufe 30e.
    /// Ein Wave-Muster mit Datei (Stufe 15c, WV8 a) nennt seinen vorab gerechneten Klang
    /// (`waveKlangName`, WaveKlang.hpp).
    [[nodiscard]] QStringList soundNames(const InstrumentLookup& strings = {}, const Frozen& frozen = {}) const;
    /// Die Dauer einer Note in Millisekunden, gerundet — wie sie im Namen
    /// ihres Tons steht.
    [[nodiscard]] int noteMs(const Note& note) const;

    /// Eine Stelle im Durchlauf in Millisekunden als Stelle in Schritten (linear,
    /// ohne Swing — wie die Marke sie zeigt).
    [[nodiscard]] double stepsFromMs(double ms) const;
    /// Wo das Muster `muster` an der Stelle `schritt` des Arrangements steht,
    /// in Schritten des Musters (S127, Entscheid Patrik W1 a): liegt die Stelle
    /// in einem Clip dieses Musters, die Stelle darin (Wiederholungen
    /// eingerechnet). Liegen mehrere Clips dieses Musters dort, die erste von
    /// `stellenImMuster`. -1 = kein Clip dieses Musters liegt dort.
    [[nodiscard]] double positionInPattern(double step, const QString& pattern) const;
    /// Alle Stellen im Muster `muster` an der Stelle `schritt` — je Clip dieses
    /// Musters, der dort in einem eingeschalteten Kanal liegt, eine (S130,
    /// Entscheid Patrik W8-2 a): zuerst der zuletzt begonnene, dann die frueher
    /// begonnenen (bei gleichem Anfang der obere Kanal zuerst). Liegt keiner in
    /// einem eingeschalteten Kanal, der erste in einem ausgeschalteten (eine
    /// Stelle). Leer = kein Clip dieses Musters liegt dort.
    [[nodiscard]] std::vector<double> positionsInPattern(double step, const QString& pattern) const;

    /// Unsinn richten: Werte in ihre Grenzen, je Muster eine Zeile je Spur in
    /// voller Laenge, Muster ohne Namen benennen; Clips nach Start sortieren,
    /// Ueberlappung im selben Kanal aufloesen (der spaetere Clip beginnt, wo
    /// der fruehere endet), Clips ohne Muster entfernen. Was auffaellt, steht
    /// danach im `bericht`.
    void sanitize(QStringList* report = nullptr);
};

/// Der Swing, mit dem `muster` spielt (Stufe 15a, RS1-1 a): der des Loops und der Offset
/// des Musters, auf 0 … 1. Mit Offset 0 genau `loop.swing`.
[[nodiscard]] double swingOf(const Loop& loop, const Pattern& pattern);

// --- Steuersignal (Stufe 15l, Entscheide Patrik WV5 a, ST2 a) ---

/// Die Kennung des Kanals, den `baustein` als Steuersignal nennt; 0 = keinen (auch jeder
/// Baustein ohne Steuersignal).
[[nodiscard]] int controlId(const ClipEffectBlock& effectBlock);
/// Die naechste freie Kennung: ueber jeder eines Kanals und jeder, die ein Baustein nennt
/// (sonst schloesse ein neuer Kanal still an den Verweis auf einen geloeschten an).
[[nodiscard]] int freeId(const Loop& loop);
/// Der Index des Kanals mit dieser Kennung; -1 = keiner (auch bei Kennung 0).
[[nodiscard]] int channelWithId(const Loop& loop, int id);
/// Der Kanal, dessen Steuersignal `baustein` in einem Clip des Kanals `kanal` bekommt: sein
/// Index. -1 = keiner — der Baustein nennt keinen, die Kennung fehlt im Loop, oder es waere
/// ein **Kreis**: der genannte Kanal ist `kanal` selbst oder haengt (auch ueber andere) an
/// einem Steuersignal aus `kanal`. Fuer den Kreis zaehlt jeder Baustein, ob an oder aus —
/// so kippt er nicht mit einem Schalter.
[[nodiscard]] int controlChannel(const Loop& loop, int channel, const ClipEffectBlock& effectBlock);
/// Ist der Baustein eingeschaltet?
[[nodiscard]] bool effectBlockOn(const ClipEffectBlock& effectBlock);
/// Die Kanaele, deren Steuersignal `clip` im Kanal `kanal` braucht, auch mittelbar (die
/// genannten Kanaele brauchen selbst eins), nach Index aufsteigend: je wirksamer Baustein
/// (Effekte des Clips wirken, Baustein an, kein Kreis). Leer = keins.
[[nodiscard]] std::vector<int> controlSources(const Loop& loop, int channel, const LoopClip& clip);

/// Der Loop als JSON. Pfade von Sample-Dateien werden relativ zu
/// `basisOrdner` abgelegt, wenn sie darunter liegen — sonst absolut.
[[nodiscard]] QJsonObject alsJson(const Loop& loop, const QString& baseFolder = {});
/// Liest einen Loop und richtet ihn. false = kein Loop (falsches Format oder
/// eine Fassung vor 2); `loop` bleibt dann, wie er war. Fehlt eine
/// Sample-Datei, steht das im `bericht`.
bool fromJson(const QJsonObject& root, Loop& loop, const QString& baseFolder = {},
             QStringList* report = nullptr);

bool saveLoop(const Loop& loop, const QString& filePath);
bool loadLoop(const QString& filePath, Loop& loop, QStringList* report = nullptr);
/// JSON als Text, wie eine `.lvloop` ihn schreibt: eingerueckt, Zahlenreihen auf
/// einer Zeile (auch fuer Dateien, die einen Loop tragen — Stufe 33, `Austausch.hpp`).
[[nodiscard]] QByteArray loopFileText(const QJsonObject& root);

}  // namespace lumi::loop
