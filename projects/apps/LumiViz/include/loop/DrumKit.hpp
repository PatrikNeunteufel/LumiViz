/**
 * @file DrumKit.hpp
 * @brief Loop: Kits als eigene Einheit — Rollen, die Datei `.lvkit`, der
 *        Kitwechsel (docs/audio/Loop_Konzept.md §4l, Entscheide K1 a bis K9 a,
 *        Patrik S123; Stufe 21a)
 *
 * Ein Kit nennt je **Rolle** einen Klang mit Volume und Pan (K3 a). Eine
 * Drum-Spur traegt ihre Rolle (`Spur::rolle`, K1 a); ein Kitwechsel gibt jeder
 * Spur den Klang ihrer Rolle aus dem neuen Kit und laesst die Schritte stehen.
 *
 * - **Rollen** (K5 a): kick, snare, clap, rim, hat, open hat, ride, crash, tom,
 *   perc, fx — jede nummeriert mehrfach. Als Text: tom und perc immer mit
 *   Nummer („tom 1"), die anderen erst ab der zweiten („crash 2").
 * - **Kitwechsel** (K2 a, K5 a): gleiche Rolle mit gleicher Nummer; fehlt die
 *   Nummer im Kit, die hoechste vorhandene derselben Art; fehlt die Art, behaelt
 *   die Spur ihren Klang. Rollen des Kits ohne Spur werden nicht angelegt.
 * - **Ablage** (K3 a): mitgeliefert unter `asset/loop/kits`, beim Dateinamen
 *   genannt (`808`); eigene im Benutzerordner unter `kits`, als `user:<name>`;
 *   sonst der Pfad einer Datei.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace lumi::loop
{

// --- Rollen ------------------------------------------------------------------

/// Die Arten von Rollen, in der Reihenfolge, in der sie angeboten werden.
[[nodiscard]] const QStringList& roleKinds();

/// Eine Rolle: ihre Art und ihre Nummer (ab 1).
struct Role
{
    QString art;
    int number = 1;

    [[nodiscard]] bool operator==(const Role&) const = default;
};

/// „tom 2" → {tom, 2}; „Open Hat" → {open hat, 1}; „tom" → {tom, 1}. Leer, wenn
/// die Art keine bekannte ist oder die Nummer kein Zaehler ab 1.
[[nodiscard]] std::optional<Role> readRole(const QString& text);
/// Die Rolle als Text: tom und perc immer mit Nummer, die anderen ab der zweiten.
[[nodiscard]] QString roleText(const Role& role);

/// Die Art der Rolle, die eine Spur wohl spielt — aus ihrem Instrument, ihrem
/// Klang, sonst ihrem Namen (K1 a). Leer = nicht zu erraten.
[[nodiscard]] QString guessRoleKind(const Track& lane);
/// Gibt jeder Drum-Spur ohne Rolle eine geratene und nummeriert je Art weiter,
/// ohne vergebene Nummern doppelt zu nutzen; Toms von tief nach hoch, wenn der
/// Name es sagt (low, floor vor high). Spuren mit Rolle bleiben, wie sie sind.
void guessRoles(Pattern& pattern);

// --- Das Kit -----------------------------------------------------------------

/// Ein Klang des Kits fuer eine Rolle — die Felder wie an einer Drum-Spur.
struct KitSound
{
    QString role;                ///< als Text (`rollenText`)
    QString sound;                ///< `kit:`, `lib:`, `user:` oder ein Pfad; bleibt neben einem Instrument stehen
    QString instrument;           ///< leer = es spielt `klang`
    int height = 36;               ///< Note des Instruments (C2, wie die Drums gebaut sind)
    int durationMs = kTrackDurationMs;   ///< Length des Instruments
    double loudness = 1.0;            ///< 0…1
    double pan = 0.0;             ///< -1…1
    /// Seit Fassung 2 (Stufe 34h-5, TM2 a): die Spielweise des Instruments (`Spur::kernSpuren`) — die Rolle *rim* ist die
    /// Snare mit `stroke` 4. In der Datei `coreTracks`, neben `instrument` immer geschrieben.
    std::vector<CoreLaneValue> coreTracks;

    [[nodiscard]] bool operator==(const KitSound&) const = default;
};

struct DrumKit
{
    QString name;         ///< die Nennung: `808`, `user:mein_trap` oder der Pfad; steht nicht in der Datei
    QString title;
    QString description;
    std::vector<KitSound> sounds;

    /// Der Klang fuer eine Rolle nach den Regeln des Kitwechsels: gleiche Nummer,
    /// sonst die hoechste derselben Art; nullptr = die Art fehlt.
    [[nodiscard]] const KitSound* findFor(const Role& role) const;

    [[nodiscard]] bool operator==(const DrumKit&) const = default;
};

inline constexpr int kKitFormatVersion = 2;  // seit Stufe 34h-5 (TM2 a): `coreTracks` je Rolle mit Instrument
inline constexpr const char* kKitFileExtension = ".lvkit";

/// Als JSON; ein Pfad unter `basisOrdner` steht relativ (wie in der `.lvloop`).
[[nodiscard]] QJsonObject alsJson(const DrumKit& kit, const QString& baseFolder = {});
/// Aus JSON; unbekannte Rollen und doppelte fallen weg. `zuNeu` = eine Fassung
/// von morgen (dann false).
bool fromJson(const QJsonObject& root, DrumKit& kit, const QString& baseFolder = {}, bool* tooNew = nullptr);
bool loadKit(const QString& filePath, DrumKit& kit, bool* tooNew = nullptr);
bool saveKit(const QString& filePath, const DrumKit& kit);

// --- Ablage ------------------------------------------------------------------

/// `asset/loop/kits` — neben der Exe oder im Projektordner. Leer = nicht da.
[[nodiscard]] QString bundledKitFolder();
/// Die mitgelieferten Kits, nach Titel; einmal gelesen.
[[nodiscard]] const std::vector<DrumKit>& bundledKits();
/// Der Ordner der eigenen Kits im Benutzerordner (`kits`).
[[nodiscard]] QString ownKitFolder();
void setOwnKitFolderForTests(const QString& folder);
/// Die Datei eines eigenen Kits beim Namen (`eigenerName`); leer = kein gueltiger Name.
[[nodiscard]] QString ownKitFile(const QString& name);
/// Die eigenen Kits als `user:<name>`, nach Titel; jedes Mal neu gelesen.
[[nodiscard]] std::vector<DrumKit> ownKits();
/// Ein Kit nach seiner Nennung holen: mitgeliefert, `user:<name>` oder Pfad.
bool holeKit(const QString& soundRef, DrumKit& kit);

// --- Kitwechsel --------------------------------------------------------------

struct KitChange
{
    int hit = 0;            ///< so viele Spuren haben einen Klang aus dem Kit bekommen
    QStringList withoutCounterpart;  ///< Rollen der Spuren, die das Kit nicht hat (sie behalten ihren Klang)
    QStringList missing;          ///< Rollen des Kits ohne Spur (fuer Add track, K2 a)
    QStringList created;         ///< Rollen, fuer die eine Spur angelegt wurde (K10 a)
    QStringList removed;         ///< Namen der leeren Spuren, die wegfielen (K10 a)
};

/// Die beiden Haken im Menue des Knopfs Kit (Entscheid K10 a, S124).
struct KitOptions
{
    /// „Add all roles of the kit": Rollen des Kits ohne Spur werden Spuren.
    bool allRoles = false;
    /// „Remove empty tracks the kit doesn't have": eine Spur, deren Rolle das
    /// Kit nicht hat und die keinen gesetzten Schritt traegt, faellt weg.
    bool removeEmpty = false;
};

/// Das Kit auf ein Drum-Muster anwenden: erst die fehlenden Rollen raten, dann
/// je Spur Klang, Instrument, Note, Length, Volume und Pan aus dem Kit; die
/// Schritte bleiben. Setzt `muster.kit`.
KitChange applyKit(Pattern& pattern, const DrumKit& kit);
/// Das Kit auf ein Drum-Muster des Loops anwenden, mit den Haken aus K10 a:
/// erst wie `wendeKitAn(Muster&, …)`, dann (wenn verlangt) leere Spuren mit
/// einer Rolle, die das Kit nicht hat, weg — Spuren ohne Rolle bleiben immer —
/// und fuer jede fehlende Rolle eine Spur mit leeren Schritten, an ihrem Platz
/// in der Reihenfolge des Kits (vor der ersten Spur, deren Rolle im Kit spaeter
/// kommt; Spuren, die das Kit nicht kennt, bleiben dahinter). Die Felder der
/// neuen Spur kommen aus dem Kit (`spurAusKitKlang`). Ohne das Muster: leer.
KitChange applyKit(Loop& loop, const QString& pattern, const DrumKit& kit, const KitOptions& options);
/// Eine neue Spur fuer einen Klang des Kits: Name aus der Rolle („Open hat"),
/// Rolle, Klang, Instrument mit Note und Length, Volume und Pan.
[[nodiscard]] Track trackFromKitSound(const KitSound& sound);
/// „open hat" → „Open hat"; vergeben im Muster, dann „Open hat (2)", …
[[nodiscard]] QString freeTrackName(const Pattern& pattern, const QString& role);

/// Weicht das Muster vom Kit ab, das es nennt — „(changed)" (K4 a)? Eine Spur
/// ohne Rolle oder mit einer Rolle, die das Kit nicht hat, zaehlt nicht.
[[nodiscard]] bool deviates(const Pattern& pattern, const DrumKit& kit);
/// Ein Kit aus den Spuren eines Musters (Save as kit...): je Spur mit Rolle ein
/// Klang; Spuren ohne Rolle bekommen vorher eine geratene.
[[nodiscard]] DrumKit kitFromPattern(const Pattern& pattern, const QString& title);

// --- Wer ein Kit nennt (Stufe 21c, „Used by" im Fenster Kits) ----------------

/// So viele zuletzt geoeffnete Loops merkt sich das Programm.
inline constexpr int kRecentLoopsMax = 10;
/// Ein Loop ist geladen oder gespeichert worden: vorn in die Liste.
void rememberOpenedLoop(const QString& filePath);
/// Die zuletzt geoeffneten Loops, juengster zuerst, nur die, die es noch gibt.
[[nodiscard]] QStringList recentlyOpenedLoops();
/// Die mitgelieferten Loops: jede `.lvloop` unter `asset/loop`, auch in Unterordnern.
[[nodiscard]] QStringList bundledLoopFiles();
/// In Tests: statt des Ordners diese Dateien — die Liste aus `asset/Asset.cmake`, damit
/// Arbeitsdateien unter `asset/loop` nicht mitzaehlen (KF1 a, S167, wie W1 a). Ohne Wert
/// (`std::nullopt`) zurueck auf den Ordner.
void setBundledLoopsForTests(std::optional<QStringList> files);
/// Nennt ein Muster des Loops dieses Kit (Feld `kit`, K4 a)?
[[nodiscard]] bool namesKit(const Loop& loop, const QString& soundRef);
/// Die Dateien unter `dateien`, deren Loop das Kit nennt — beim Dateinamen ohne
/// Endung, jede einmal, in der Reihenfolge von `dateien`.
[[nodiscard]] QStringList loopsWithKit(const QString& soundRef, const QStringList& files);

}  // namespace lumi::loop
