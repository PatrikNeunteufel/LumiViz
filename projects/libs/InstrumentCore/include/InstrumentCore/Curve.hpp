/**
 * @file Kurve.hpp
 * @brief InstrumentCore: eine Groesse als Kurve ueber den Tonumfang — Stuetzpunkte (Note, Wert), dazwischen
 *        monoton kubisch interpoliert, Abweichungen je Note, Grenzen durch Klemmen, Belegkraft und Herkunft
 *        (IC AUFTRAG_BAU §3; IC Lehre L2: gesetzt werden Kurven, nicht Werte je Note)
 *
 * Uebernommen aus IC `rechnung/gemeinsam/Kurve.hpp` (`bb7e6d6`); nur Namensraum, dieser Kopf und das fehlende
 * `<initializer_list>` geaendert (Instrumente_IC_Konzept.md IK2-2 a, KN2 a; Uebernahme-Journal). Die Tafel eines Kerns
 * nennt ihre Kurven in dieser Form (IK2-4 a); die `Tastenkurve` des Fluegels (`loop/HammerSaite.hpp`, Qt-JSON) weicht
 * ihr in 34d.
 *
 * Nach `Tastenkurve` in LumiViz (`loop/HammerSaite.hpp`, HK1 a; in IC „das Vorbild“): zwischen den
 * Punkten wird in der Skala der Groesse monoton kubisch interpoliert (Fritsch–Butland wie PCHIP), vor dem ersten
 * und nach dem letzten Punkt gilt der Randwert; eine Note kann eine Abweichung tragen, die den Wert der Kurve dort
 * ersetzt. Die Rechnung ist Bit fuer Bit die des Vorbilds (geprueft im Test der Hammer-Saite).
 *
 * Abweichung vom Vorbild: der Tonumfang ist nicht fest A0 … C8, sondern wird beim Richten angegeben (jede Klasse
 * hat ihren Umfang, MIDI 0 … 127); jede Kurve traegt ihre Herkunft (L2, AUFTRAG_BAU §4 Punkt 2: „Quelle mit Seite,
 * Rechnung mit Skript, oder ‚offen‘ mit Vorgabe und Grund“). Reines C++, kein Qt.
 */
#pragma once

#include <initializer_list>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// Der groesste Tonumfang einer Kurve (MIDI).
inline constexpr int kNoteMin = 0;
inline constexpr int kNoteMax = 127;

/// In welcher Skala eine Groesse zwischen den Stuetzpunkten verlaeuft.
enum class Scale : int
{
    Linear = 0,
    /// in ln(Wert) interpoliert — nur fuer Groessen ueber null
    Logarithmic = 1,
};

/// Wie belegt eine Kurve ist (AUFTRAG_BAU §7: keine Zahl ohne Herkunft).
enum class EvidenceLevel : int
{
    Source = 0,      ///< aus einer Quelle mit Seite (selbst nachgelesen)
    Calculation = 1,    ///< gerechnet, Skript oder Formel im Repo
    Measured = 2,    ///< an einer Aufnahme gemessen und durch das Modell gesetzt
    Open = 3,       ///< „offen“: Vorgabe mit Grund, keine Quelle
};

/// Ein Wert an einer Note.
struct NoteValue
{
    int note = 60;
    double value = 0.0;

    [[nodiscard]] bool operator==(const NoteValue&) const = default;
};

/// Eine Groesse ueber den Tonumfang: Stuetzpunkte, Abweichungen je Note, Herkunft.
struct Curve
{
    std::vector<NoteValue> points;
    /// eine Note mit eigenem Wert; leer = ueberall die Kurve
    std::vector<NoteValue> deviations;
    EvidenceLevel evidenceLevel = EvidenceLevel::Open;
    /// woher die Werte kommen: Quelle mit Seite, Rechnung, oder Grund der Vorgabe
    std::string origin;
    /// die Schluessel der Quellen im Register (`asset/loop/instrument_quellen.json`, WZ1 a, IK2-12 a); zaehlen wie die
    /// Herkunft nicht zum Klang
    std::vector<std::string> sources;

    /// gleich heisst: dieselben Werte (die Herkunft zaehlt nicht zum Klang)
    [[nodiscard]] bool operator==(const Curve& o) const { return points == o.points && deviations == o.deviations; }
};

/// Der Wert an einer Note: die Abweichung, wenn die Note eine traegt, sonst die Kurve. Ohne Stuetzpunkte 0. Eine
/// Note ausserhalb gilt als die naechste am Rand.
[[nodiscard]] double valueAtNote(const Curve& curve, int note, Scale scale);

/// Eine Kurve in ihre Grenzen: Noten auf `noteMin` … `noteMax`, nach Note sortiert, je Note der erste Eintrag,
/// Werte auf `von` … `bis` (nicht endliche fallen weg). Fehlen alle Stuetzpunkte, gilt `ersatz` mit seiner Belegkraft,
/// Herkunft und seinen Quellen, ebenso gerichtet (34g: eine Tafel fuer viele Instrumente, KS1 a).
void sanitizeCurve(Curve& curve, double from, double to, const Curve& fallback, int noteMin = kNoteMin, int noteMax = kNoteMax);

/// Eine Kurve aus Punkten mit Herkunft.
[[nodiscard]] Curve curveFromPoints(std::initializer_list<NoteValue> points, EvidenceLevel evidenceLevel = EvidenceLevel::Open,
                                    std::string origin = {});

/// Eine flache Kurve (ein Wert ueber den ganzen Umfang).
[[nodiscard]] Curve constantCurve(double value, EvidenceLevel evidenceLevel, std::string origin, int noteMin = kNoteMin,
                                  int noteMax = kNoteMax);

/// Die Grenzen einer Groesse mit ihrem Beleg (wie SQ2 a beim Fluegel).
struct Limits
{
    double from = 0.0;
    double to = 0.0;
    std::string evidence;
};

/// Wie eine Kurve als Text steht (fuer Berichte und `modell.md`): „n:w n:w …“.
[[nodiscard]] std::string curveAsText(const Curve& curve);

}  // namespace lumi::kern
