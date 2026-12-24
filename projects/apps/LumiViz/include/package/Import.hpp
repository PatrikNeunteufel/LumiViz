/**
 * @file Import.hpp
 * @brief Publish, Stufe P-A: ein Paket `.lvdata` Fassung 2 ansehen und
 *        einlesen (docs/core-services/Publish_Konzept.md §3; Entscheide P3 a,
 *        P5 a, P6 a, Patrik S125)
 *
 * Jede Zugehoerige kommt in den Benutzerordner ihrer Art, das Hauptding auch —
 * ausser einem Loop, der dorthin kommt, wo der Empfaenger ihn ablegt. Gibt es
 * einen Namen schon mit anderem Inhalt, entscheidet je Datei die Wahl (P6 a):
 * **Keep both** (Vorgabe) — die aus dem Paket heisst `<name>_2`, und jede
 * Nennung im Paket wird mitgeaendert; **Replace mine**; **Use mine** — das
 * Paket nennt dann die eigene. Was Byte fuer Byte gleich ist, wird nicht
 * geschrieben.
 *
 * Gelesen wird nur, was das Manifest nennt, und nur unter Pfaden, die zu Art
 * und Namen passen; alles andere im Archiv bleibt liegen. Kein Qt-Widget.
 *
 * Wellenformen eingefrorener Clips (Stufe 30i, FP3 a): erst Loop und Dateien
 * schreiben, dann je Clip mit Marke den Abdruck beim Empfaenger rechnen; in den
 * Ordner `frozen` kommt nur, was einem davon gleicht, und nur, wo noch keine
 * lesbare Datei liegt.
 */
#pragma once

#include "core/DataBackup.hpp"
#include "package/Collector.hpp"

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <map>
#include <optional>
#include <vector>

namespace lumi::package
{

/// Die Art zu ihrem Text im Manifest (`artText`); leer = unbekannt.
[[nodiscard]] std::optional<Art> kindFromText(const QString& text);

/// Eine Datei im Paket, gehalten gegen den Benutzerordner.
struct PackageFile
{
    Art art = Art::Sample;
    QString filePath;  ///< im Paket (`data/samples/kick.wav`)
    QString name;  ///< wie sie im Paket heisst (`kick`)
    bool mainItem = false;
    bool ownAtSender = true;  ///< `origin` im Manifest: `own` oder `elsewhere`
    QStringList namedBy;
    qint64 size = 0;
    QDateTime changed;
    lumi::core::databackup::State state = lumi::core::databackup::State::New;
    QString ownFile;  ///< nur bei `Gleich` und `NameVergeben`: die Datei des Empfaengers
    qint64 ownSize = 0;
    QDateTime ownChanged;
};

struct PackageContent
{
    bool ok = false;
    QString errorText;
    QString appVersion;
    QDateTime exported;
    Art art = Art::Loop;
    QString title;
    QString name;       ///< der Name des Hauptdings; leer bei einem Loop
    QString mainPath;  ///< im Paket
    /// Das Hauptding (wenn seine Art einen Ordner hat) und die Zugehoerigen,
    /// in der Reihenfolge des Manifests.
    std::vector<PackageFile> files;
    std::vector<Ref> bundled;
    /// Mitgeliefertes, das es beim Empfaenger nicht gibt (eine aeltere Fassung).
    std::vector<Ref> bundledMissingHere;
    /// Was schon beim Absender fehlte.
    std::vector<MissingItem> missing;
    /// Wellenformen eingefrorener Clips im Paket (nur bei einem Loop) und ihre Bytes zusammen.
    int frozen = 0;
    qint64 frozenSize = 0;

    /// Braucht das Hauptding einen Ablageort (`PaketWahl::ziel`)? Ein Loop ja.
    [[nodiscard]] bool needsTarget() const { return art == Art::Loop; }
    /// Der Dateiname des Hauptdings, wie der Absender ihn hatte (`titan.lvloop`).
    [[nodiscard]] QString fileName() const;
    /// So viele Namen gibt es schon mit anderem Inhalt.
    [[nodiscard]] int taken() const;
};

/// Ist `datei` ein Paket (Fassung 2 mit dem Block `package`)? Liest nur das Manifest.
[[nodiscard]] bool isPackage(const QString& file);

/// Ein Paket ansehen und gegen den Benutzerordner halten. Schreibt nichts.
[[nodiscard]] PackageContent openPackage(const QString& file);

struct PackageSelection
{
    /// Pfad im Paket -> Wahl; was fehlt, ist **Keep both** (`Wahl::Beide`, P6 a).
    std::map<QString, lumi::core::databackup::Choice> perFile;
    /// Wohin das Hauptding kommt, wenn `brauchtZiel()`: der ganze Pfad.
    QString target;
    /// Die Ausgaberate des Empfaengers — mit ihr wird der Abdruck gerechnet (FP3 a);
    /// 0 = keine Wellenformen ablegen.
    int rate = 0;
};

struct PackageResult
{
    bool ok = false;
    QString errorText;
    int fresh = 0;             ///< neue Namen geschrieben
    int replaced = 0;         ///< eigene ersetzt (Replace mine)
    int renamed = 0;       ///< unter neuem Namen dazugelegt (Keep both)
    int ownTaken = 0;  ///< die eigene genommen (Use mine)
    int same = 0;          ///< schon da, Byte fuer Byte gleich
    /// Je umbenannte Datei „bass → bass_2", fuer die Meldung.
    QStringList renamings;
    /// Wo das Hauptding jetzt liegt.
    QString mainFile;
    /// Eingefrorene Clips (FP3 a): so viele traegt der importierte Loop, so viele spielen
    /// jetzt ihre Wellenform, so viele davon kamen aus dem Paket.
    int frozenClips = 0;
    int frozenReady = 0;
    int frozenPlaced = 0;
};

/// Liest das Paket ein.
[[nodiscard]] PackageResult importPackage(const QString& file, const PackageSelection& choice);

/// Der Name, den **Keep both** einer Datei gibt: `<name>_2`, `_3` … — der
/// erste, den es weder beim Empfaenger noch im Paket gibt. Fuer den Dialog.
[[nodiscard]] QString keepBothName(const PackageContent& content, const PackageFile& file);
/// Die Bytes einer Datei im Paket (`pfad` wie in `PaketDatei`); leer = keine.
[[nodiscard]] QByteArray packageData(const QString& package, const QString& filePath);

}  // namespace lumi::paket
