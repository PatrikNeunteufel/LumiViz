/**
 * @file DataBackup.hpp
 * @brief Export and import the user's own data — the rules, without a
 *        window (docs/core-services/Datenablage_Konzept.md, stage A4;
 *        decisions Patrik S114: D5 a, D6 a, D7 a, E1 a)
 *
 * The user's own named items — presets, templates, trails, fades, instruments — are
 * in the user folder of the app, one subfolder per area. The export
 * writes selected areas to ONE file `.lvdata` (a zip):
 *
 *     manifest.json            format, format version, LumiViz version, date, numbers
 *     data/<path in the user folder>
 *     settings.json            only if selected; only what may go along
 *
 * The import reads such a file, says for each file whether the name already
 * exists, and writes according to a rule. It writes ONLY to the folders of the
 * known areas: an entry with `..`, a drive or a path
 * outside is not touched and is counted (`Content::omitted`).
 *
 * No Qt widget. The settings come in as `QSettings` — a file in the test,
 * the registry in the program.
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
/// The version that this program writes; it does not read a higher one.
inline constexpr int kVersion = 1;
inline constexpr const char* kExtension = ".lvdata";

/// An area of the user folder as it appears as a row in the dialog.
struct Area
{
    QString id;          ///< fixed, is in the manifest (`visuals`, `lyrics`)
    QString title;       ///< as it appears in the program (English)
    QStringList folder;  ///< relative to the user folder, with all subfolders
    QStringList without;    ///< File names that never go along (current status, cache)
    bool initiallyOn = true;  ///< initially checked in the Export dialog
};

/// The areas in the order of the dialog.
[[nodiscard]] const std::vector<Area>& areas();
[[nodiscard]] const Area* findArea(const QString& id);

/// The user folder of the app (`AppDataLocation`); empty = Qt names none.
[[nodiscard]] QString userFolder();

struct File
{
    QString rel;  ///< relative to the user folder, with `/`
    qint64 size = 0;
    QDateTime changed;
};

/// The files of an area, sorted by path. If the folder is missing: empty.
[[nodiscard]] std::vector<File> collect(const QString& userFolder, const Area& range);

// --- Settings ---------------------------------------------------------------

/// Does this key go into an export — and is it accepted from an
/// import? A fixed list (Datenablage_Konzept.md §4a): a new
/// key goes along only once it is entered there. Window placement,
/// remembered paths, the status of the last session and `shadertoy/apiKey`
/// never go along.
[[nodiscard]] bool isSettingIncluded(const QString& key);
/// What goes along of the settings, as JSON.
[[nodiscard]] QJsonObject readSettings(QSettings& settings);
/// Sets from `values` what may go along; everything else stays untouched,
/// even if it is in `values`. Returns how many were set.
int writeSettings(QSettings& settings, const QJsonObject& values);

// --- Export -----------------------------------------------------------------

struct ExportSelection
{
    QStringList areas;        ///< the `id` of the selected areas
    bool settings = false;  ///< plus `settings.json`
};

struct ExportResult
{
    bool ok = false;
    int files = 0;   ///< without manifest and settings
    int areas = 0;  ///< Areas with at least one file
    QString errorText;
};

/// Writes `target` (completely or not at all). `settings` only if the selection
/// requests them (`readSettings`).
[[nodiscard]] ExportResult exportData(const QString& userFolder, const ExportSelection& choice,
                                        const QJsonObject& settings, const QString& target,
                                        const QString& appVersion);

// --- Import -----------------------------------------------------------------

enum class State
{
    New,           ///< the name does not exist in the user folder
    Same,        ///< it exists, identical byte for byte — does not count as the same name
    NameTaken,  ///< it exists with different content
};

struct ImportFile
{
    QString rel;
    qint64 size = 0;
    QDateTime changed;
    State state = State::New;
    qint64 ownSize = 0;   ///< only for `NameTaken`
    QDateTime ownChanged;  ///< only for `NameTaken`
};

struct ImportArea
{
    QString id;
    std::vector<ImportFile> files;
    /// This many names already exist (with different content).
    [[nodiscard]] int takenCount() const;
};

struct Content
{
    bool ok = false;
    QString errorText;
    int version = 0;
    QString appVersion;
    QDateTime exported;
    /// Only areas that are in the file, in the order of `areas()`.
    std::vector<ImportArea> areas;
    bool hasSettings = false;
    QJsonObject settings;
    /// Entries that belong to no known area or whose path
    /// is not in order — they are never written.
    int omitted = 0;
};

/// Look at a `.lvdata` and compare it with the user folder. Writes nothing.
[[nodiscard]] Content openFile(const QString& file, const QString& userFolder);

/// What happens to a name that already exists (D7 a).
enum class Rule
{
    KeepMine,  ///< skip the imported file (default)
    Replace,       ///< replace the own one
    KeepBoth,  ///< the imported one gets a number appended to its name
    PerFile,        ///< according to `ImportSelection::perFile`
};

enum class Choice
{
    Mine,
    Imported,
    Both,
};

struct ImportSelection
{
    QStringList areas;  ///< the `id` of the selected areas
    Rule rule = Rule::KeepMine;
    /// Only for `Rule::PerFile`: path (`rel`) -> choice. For whatever is missing the own one is kept.
    std::map<QString, Choice> perFile;
};

struct ImportResult
{
    bool ok = false;
    int imported = 0;     ///< new files written
    int replaced = 0;        ///< own ones replaced
    int renamed = 0;      ///< added under a new name
    int skipped = 0;  ///< name taken, the own one stayed
    int same = 0;         ///< already there, identical byte for byte
    QString errorText;
};

/// Writes the selected areas to the user folder. The settings are
/// set by the caller itself (`Content::settings`, `writeSettings`).
[[nodiscard]] ImportResult importData(const QString& file, const QString& userFolder, const ImportSelection& choice);

/// The name under which a file is placed beside one of the same name:
/// `Neon.json` -> `Neon_2.json`, the first number that `isTaken` does not know; the
/// stem is shortened to 60 characters. Up to S125 it was `Neon (2).json` — a name
/// that the program ignores for instruments, samples, kits and shapes (P6 a).
[[nodiscard]] QString nameWithNumber(const QString& rel, const std::function<bool(const QString&)>& isTaken);

}  // namespace lumi::core::databackup
