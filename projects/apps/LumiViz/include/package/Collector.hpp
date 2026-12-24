/**
 * @file Sammler.hpp
 * @brief Publish, Stufe P-A: was ein Ding nennt — ueber alle Stufen gesammelt
 *        (docs/core-services/Publish_Konzept.md §2a, §3; Entscheide P1 a, P3 a,
 *        Patrik S125)
 *
 * Ein Loop nennt Instrumente, Klaenge und ein Kit; ein Kit Klaenge und
 * Instrumente; ein Instrument Samples und Formen. `sammle` geht von einer Datei
 * aus alle Nennungen ab und teilt sie in drei Haufen:
 *
 *  - **Zugehoerige** — eigene (`user:<name>`) und Dateien an freiem Ort; sie
 *    gehen ins Paket und heissen beim Empfaenger `user:<name>` (P3 a).
 *  - **Mitgeliefertes** — `piano`, `kit:kick`, `lib:clap_1`, `heart`, `808`;
 *    nur der Name geht mit.
 *  - **Fehlendes** — eine Nennung, deren Datei es nicht gibt.
 *
 * Kein Qt-Widget, schreibt nichts. Wer Mitgeliefertes pruefen will (Instrumente,
 * Formen, Kits), braucht eine `QCoreApplication` — wie ueberall im Loop.
 */
#pragma once

#include "loop/Austausch.hpp"

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace lumi::package
{

/// Die Arten der Loop-Familie (Stufe P-A); Komposition und Effect chain folgen in P-B.
enum class Art : int
{
    Instrument = 0,
    Kit,
    Loop,
    Contour,
    Sample,
    /// Ein Akkord (`.lvchord`, Stufe 26a, S-T3 a): nennt nichts, wird von nichts genannt —
    /// er geht nur als Hauptding ins Paket.
    Chord,
    /// Muster, Clip und Spur als Dateien (Loop, Stufe 33, PE1-1 a): sie nennen wie ein Loop,
    /// werden nicht genannt und kommen beim Empfaenger in seinen Benutzerordner.
    Pattern,
    Clip,
    Lane,
};

/// Wie die Art im Manifest und im Namen des Pakets steht: `lvinst`, `lvkit`,
/// `lvloop`, `lvcontour`, `sample`, `lvchord`, `lvpattern`, `lvclip`, `lvtrack`.
[[nodiscard]] QString artText(Art art);
/// Muster, Clip und Spur als Art der Dateien im Loop (`loop/Austausch.hpp`); nichts = keine davon.
[[nodiscard]] std::optional<loop::AustauschArt> exchangeKind(Art art);
/// Die Art einer Datei nach ihrer Endung; ein Sample an jeder Endung von
/// `loop::sampleEndungen`. Leer = keine Art, die sich veroeffentlichen laesst.
[[nodiscard]] std::optional<Art> kindOfFile(const QString& file);

enum class Origin : int
{
    Own,      ///< im Benutzerordner der Art (`user:<name>`)
    FreePlace,  ///< irgendwo sonst — neben dem Loop, auf der Platte
};

/// Eine Datei, die mit ins Paket geht.
struct Dependency
{
    Art art = Art::Sample;
    QString file;  ///< absolut, wie sie beim Absender liegt
    /// Der Name beim Empfaenger: `user:<name>`. Eigene behalten ihren Namen,
    /// eine Datei an freiem Ort bekommt ihn aus dem Dateinamen
    /// (`loop::eigenerName`); gleiche Namen einer Art werden `<name>_2`.
    QString name;
    Origin origin = Origin::Own;
    /// Die Nennungen, die auf sie zeigten, so wie das Modell sie traegt (ein
    /// Pfad absolut) — die schreibt das Packen um.
    QStringList refs;
    /// Wer sie nennt: die Titel, nach der Reihenfolge des Fundes, je einmal.
    QStringList namedBy;
};

struct MissingItem
{
    Art art = Art::Sample;
    QString ref;
    QString namedBy;

    [[nodiscard]] bool operator==(const MissingItem&) const = default;
};

/// Eine Nennung mit ihrer Art — fuer Mitgeliefertes, dessen Name allein die
/// Art nicht sagt (`piano` ist ein Instrument, `heart` eine Form).
struct Ref
{
    Art art = Art::Sample;
    QString text;

    [[nodiscard]] bool operator==(const Ref&) const = default;
};

struct FoundItem
{
    bool ok = false;
    QString errorText;  ///< nur wenn `ok` false ist: die Hauptdatei fehlt oder ist nicht lesbar
    Art art = Art::Loop;
    QString mainFile;  ///< absolut
    QString title;       ///< wie das Programm das Ding nennt
    /// Fuer Instrument, Kit, Kontur, Sample und Akkord: der Name beim Empfaenger
    /// (`user:<name>`). Ein Loop hat keinen — er kommt dorthin, wo der
    /// Empfaenger ihn ablegt.
    QString mainName;
    /// Nach Art (in der Reihenfolge von `Art`), darin nach Name.
    std::vector<Dependency> dependencies;
    /// Die Nennungen des Mitgelieferten, nach Text sortiert, je einmal.
    std::vector<Ref> bundled;
    std::vector<MissingItem> missing;

    /// Die Zugehoerige einer Art mit diesem Namen; nullptr = keine.
    [[nodiscard]] const Dependency* find(Art art, const QString& name) const;
};

/// Sammelt, was `datei` nennt, ueber alle Stufen. Jede Datei kommt einmal vor,
/// auch wenn sie mehrfach genannt wird.
[[nodiscard]] FoundItem collect(const QString& file);

/// Was eine Nennung beim Leser ist.
enum class Finding : int
{
    Nothing,        ///< leer oder ein gerechneter Ton
    Bundled,  ///< und da
    File,         ///< eigen oder an freiem Ort, und da
    Missing,
};
/// Loest eine Nennung einer Art auf, wie der Sammler (ein relativer Pfad ab
/// `basis`); bei `Befund::Datei` steht in `datei` der Pfad.
[[nodiscard]] Finding findingOfRef(Art art, const QString& ref, const QString& basis, QString* file = nullptr);
/// Die Datei, auf die eine Nennung zeigt. Leer = Mitgeliefertes, nichts oder fehlt.
[[nodiscard]] QString fileOfRef(Art art, const QString& ref, const QString& basis);
/// Ein Schluessel, der eine Datei einmal zaehlt, auch unter zwei Schreibweisen.
[[nodiscard]] QString fileKey(const QString& file);

}  // namespace lumi::paket
