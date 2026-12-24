/**
 * @file Datensicherung.hpp
 * @brief Die eigenen Daten exportieren und importieren — die Regeln, ohne
 *        Fenster (docs/core-services/Datenablage_Konzept.md, Stufe A4;
 *        Entscheide Patrik S114: D5 a, D6 a, D7 a, E1 a)
 *
 * Eigenes mit Namen — Presets, Vorlagen, Trails, Blenden, Instrumente — liegt
 * im Benutzerordner der App, je Bereich in einem Unterordner. Der Export
 * schreibt gewaehlte Bereiche in EINE Datei `.lvdata` (ein Zip):
 *
 *     manifest.json            Format, Fassung, LumiViz-Version, Datum, Zahlen
 *     data/<Pfad im Benutzerordner>
 *     settings.json            nur wenn gewaehlt; nur was mitgehen darf
 *
 * Der Import liest eine solche Datei, sagt je Datei, ob es den Namen schon
 * gibt, und schreibt nach einer Regel. Er schreibt NUR in die Ordner der
 * bekannten Bereiche: ein Eintrag mit `..`, einem Laufwerk oder einem Pfad
 * ausserhalb wird nicht angefasst und gezaehlt (`Inhalt::ausgelassen`).
 *
 * Kein Qt-Widget. Die Einstellungen kommen als `QSettings` herein — im Test
 * eine Datei, im Programm die Registry.
 */
#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <map>
#include <vector>

class QSettings;

namespace lumi::core::databackup
{

inline constexpr const char* kFormat = "lumiviz-data";
/// Die Fassung, die dieses Programm schreibt; eine hoehere liest es nicht.
inline constexpr int kVersion = 1;
inline constexpr const char* kExtension = ".lvdata";

/// Ein Bereich des Benutzerordners, wie er im Dialog als Zeile steht.
struct Area
{
    QString id;          ///< fest, steht im Manifest (`visuals`, `lyrics`)
    QString title;       ///< wie er im Programm steht (Englisch)
    QStringList folder;  ///< relativ zum Benutzerordner, mit allen Unterordnern
    QStringList without;    ///< Dateinamen, die nie mitgehen (laufender Stand, Zwischenspeicher)
    bool initiallyOn = true;  ///< im Dialog Export anfangs angehakt
};

/// Die Bereiche in der Reihenfolge des Dialogs.
[[nodiscard]] const std::vector<Area>& areas();
[[nodiscard]] const Area* findArea(const QString& id);

/// Der Benutzerordner der App (`AppDataLocation`); leer = Qt nennt keinen.
[[nodiscard]] QString userFolder();

struct File
{
    QString rel;  ///< relativ zum Benutzerordner, mit `/`
    qint64 size = 0;
    QDateTime changed;
};

/// Die Dateien eines Bereichs, nach Pfad sortiert. Fehlt der Ordner: leer.
[[nodiscard]] std::vector<File> collect(const QString& userFolder, const Area& range);

// --- Einstellungen ----------------------------------------------------------

/// Geht dieser Schluessel in einen Export — und wird er aus einem Import
/// angenommen? Eine feste Liste (Datenablage_Konzept.md §4a): ein neuer
/// Schluessel geht erst mit, wenn er dort eingetragen ist. Fensterlage,
/// gemerkte Pfade, der Stand der letzten Sitzung und `shadertoy/apiKey`
/// gehen nie.
[[nodiscard]] bool isSettingIncluded(const QString& key);
/// Was von den Einstellungen mitgeht, als JSON.
[[nodiscard]] QJsonObject readSettings(QSettings& settings);
/// Setzt aus `werte`, was mitgehen darf; alles andere bleibt unberuehrt,
/// auch wenn es in `werte` steht. Zurueck: so viele gesetzt.
int writeSettings(QSettings& settings, const QJsonObject& values);

// --- Export -----------------------------------------------------------------

struct ExportSelection
{
    QStringList areas;        ///< die `id` der gewaehlten Bereiche
    bool settings = false;  ///< `settings.json` dazu
};

struct ExportResult
{
    bool ok = false;
    int files = 0;   ///< ohne Manifest und Einstellungen
    int areas = 0;  ///< Bereiche mit mindestens einer Datei
    QString errorText;
};

/// Schreibt `ziel` (ganz oder gar nicht). `einstellungen` nur, wenn die Wahl
/// sie verlangt (`leseEinstellungen`).
[[nodiscard]] ExportResult exportData(const QString& userFolder, const ExportSelection& choice,
                                        const QJsonObject& settings, const QString& target,
                                        const QString& appVersion);

// --- Import -----------------------------------------------------------------

enum class State
{
    New,           ///< den Namen gibt es im Benutzerordner nicht
    Same,        ///< es gibt ihn, Byte fuer Byte gleich — zaehlt nicht als gleicher Name
    NameTaken,  ///< es gibt ihn mit anderem Inhalt
};

struct ImportFile
{
    QString rel;
    qint64 size = 0;
    QDateTime changed;
    State state = State::New;
    qint64 ownSize = 0;   ///< nur bei `NameVergeben`
    QDateTime ownChanged;  ///< nur bei `NameVergeben`
};

struct ImportArea
{
    QString id;
    std::vector<ImportFile> files;
    /// So viele Namen gibt es schon (mit anderem Inhalt).
    [[nodiscard]] int takenCount() const;
};

struct Content
{
    bool ok = false;
    QString errorText;
    int version = 0;
    QString appVersion;
    QDateTime exported;
    /// Nur Bereiche, die in der Datei stecken, in der Reihenfolge von `bereiche()`.
    std::vector<ImportArea> areas;
    bool hasSettings = false;
    QJsonObject settings;
    /// Eintraege, die in keinen bekannten Bereich gehoeren oder deren Pfad
    /// nicht in Ordnung ist — sie werden nie geschrieben.
    int omitted = 0;
};

/// Eine `.lvdata` ansehen und gegen den Benutzerordner halten. Schreibt nichts.
[[nodiscard]] Content openFile(const QString& file, const QString& userFolder);

/// Was mit einem Namen geschieht, den es schon gibt (D7 a).
enum class Rule
{
    KeepMine,  ///< die importierte Datei auslassen (Vorgabe)
    Replace,       ///< die eigene ersetzen
    KeepBoth,  ///< die importierte bekommt eine Zahl an den Namen
    PerFile,        ///< nach `ImportWahl::jeDatei`
};

enum class Choice
{
    Mine,
    Imported,
    Both,
};

struct ImportSelection
{
    QStringList areas;  ///< die `id` der gewaehlten Bereiche
    Rule rule = Rule::KeepMine;
    /// Nur bei `Regel::JeDatei`: Pfad (`rel`) -> Wahl. Was fehlt, behaelt die eigene.
    std::map<QString, Choice> perFile;
};

struct ImportResult
{
    bool ok = false;
    int imported = 0;     ///< neue Dateien geschrieben
    int replaced = 0;        ///< eigene ersetzt
    int renamed = 0;      ///< unter neuem Namen dazugelegt
    int skipped = 0;  ///< Name vergeben, die eigene blieb
    int same = 0;         ///< schon da, Byte fuer Byte gleich
    QString errorText;
};

/// Schreibt die gewaehlten Bereiche in den Benutzerordner. Die Einstellungen
/// setzt der Aufrufer selbst (`Inhalt::einstellungen`, `schreibeEinstellungen`).
[[nodiscard]] ImportResult importData(const QString& file, const QString& userFolder, const ImportSelection& choice);

/// Der Name, unter dem eine Datei neben einer gleichnamigen liegt:
/// `Neon.json` -> `Neon_2.json`, die erste Zahl, die `istVergeben` nicht kennt; der
/// Stamm wird auf 60 Zeichen gekuerzt. Bis S125 hiess es `Neon (2).json` — ein Name,
/// den das Programm bei Instrumenten, Samples, Kits und Formen uebergeht (P6 a).
[[nodiscard]] QString nameWithNumber(const QString& rel, const std::function<bool(const QString&)>& isTaken);

}  // namespace lumi::core::datensicherung
