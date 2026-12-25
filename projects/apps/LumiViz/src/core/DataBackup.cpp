/**
 * @file DataBackup.cpp
 * @brief Export and import the user's own data (Datenablage_Konzept.md, A4)
 */

#include "core/DataBackup.hpp"

#include "core/SettingNames.hpp"

#include "core/ZipArchive.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace lumi::core::databackup
{

namespace
{

const QString kManifest = QStringLiteral("manifest.json");
const QString kSettings = QStringLiteral("settings.json");
const QString kData = QStringLiteral("data/");

/// A path from an archive that can be trusted: relative, with `/`, without
/// `.`/`..`, without drive, without an empty segment.
bool isPathOk(const QString& rel)
{
    if (rel.isEmpty() || rel.startsWith(QLatin1Char('/')) || rel.endsWith(QLatin1Char('/'))) return false;
    if (rel.contains(QLatin1Char('\\')) || rel.contains(QLatin1Char(':'))) return false;
    const QStringList pieces = rel.split(QLatin1Char('/'));
    return std::none_of(pieces.begin(), pieces.end(), [](const QString& s) {
        return s.isEmpty() || s == QLatin1String(".") || s == QLatin1String("..") || s.trimmed() != s;
    });
}

/// The area in whose folder `rel` lies and which also accepts the file.
const Area* areaOf(const QString& rel)
{
    const QString name = rel.mid(rel.lastIndexOf(QLatin1Char('/')) + 1);
    for (const Area& range : areas())
        for (const QString& folder : range.folder)
            if (rel.startsWith(folder + QLatin1Char('/'), Qt::CaseInsensitive))
                return range.without.contains(name, Qt::CaseInsensitive) ? nullptr : &range;
    return nullptr;
}

QByteArray read(const QString& filePath, bool* ok)
{
    QFile file(filePath);
    *ok = file.open(QIODevice::ReadOnly);
    return *ok ? file.readAll() : QByteArray();
}

struct Archive
{
    bool ok = false;
    QString errorText;
    QJsonObject manifest;
    std::vector<ZipEntry> entries;
};

Archive readArchive(const QString& file)
{
    Archive archive;
    if (!readZip(file, archive.entries, &archive.errorText)) return archive;
    const auto manifest = std::find_if(archive.entries.begin(), archive.entries.end(),
                                       [](const ZipEntry& e) { return e.name == kManifest; });
    if (manifest == archive.entries.end())
    {
        archive.errorText = QStringLiteral("This is not a LumiViz data file (no manifest).");
        return archive;
    }
    archive.manifest = QJsonDocument::fromJson(manifest->data).object();
    if (archive.manifest.value(QStringLiteral("format")).toString() != QLatin1String(kFormat))
    {
        archive.errorText = QStringLiteral("This is not a LumiViz data file.");
        return archive;
    }
    if (archive.manifest.value(QStringLiteral("version")).toInt(0) > kVersion)
    {
        archive.errorText = QStringLiteral("This file was exported with a newer LumiViz (%1). Update LumiViz to import it.")
                            .arg(archive.manifest.value(QStringLiteral("appVersion")).toString());
        return archive;
    }
    archive.ok = true;
    return archive;
}

// --- Settings: value <-> JSON ------------------------------------------------

QJsonValue asJson(const QVariant& entryValue)
{
    switch (entryValue.typeId())
    {
        case QMetaType::Bool: return entryValue.toBool();
        case QMetaType::Int:
        case QMetaType::UInt:
        case QMetaType::LongLong:
        case QMetaType::ULongLong: return entryValue.toLongLong();
        case QMetaType::Double:
        case QMetaType::Float: return entryValue.toDouble();
        case QMetaType::QStringList: return QJsonArray::fromStringList(entryValue.toStringList());
        case QMetaType::QVariantList:
        {
            QJsonArray field;
            for (const QVariant& piece : entryValue.toList()) field.append(asJson(piece));
            return field;
        }
        case QMetaType::QByteArray:
            return QJsonObject{{QStringLiteral("base64"), QString::fromLatin1(entryValue.toByteArray().toBase64())}};
        default: return entryValue.toString();
    }
}

QVariant fromJson(const QJsonValue& entryValue)
{
    if (entryValue.isBool()) return entryValue.toBool();
    if (entryValue.isDouble())
    {
        const double number = entryValue.toDouble();
        const auto whole = static_cast<qlonglong>(number);
        return static_cast<double>(whole) == number ? QVariant(whole) : QVariant(number);
    }
    if (entryValue.isArray())
    {
        const QJsonArray field = entryValue.toArray();
        const bool textOnly = std::all_of(field.begin(), field.end(), [](const QJsonValue& s) { return s.isString(); });
        if (textOnly)
        {
            QStringList list;
            for (const QJsonValue& piece : field) list << piece.toString();
            return list;
        }
        QVariantList list;
        for (const QJsonValue& piece : field) list << fromJson(piece);
        return list;
    }
    if (entryValue.isObject())
        return QByteArray::fromBase64(entryValue.toObject().value(QStringLiteral("base64")).toString().toLatin1());
    return entryValue.toString();
}

}  // namespace

const std::vector<Area>& areas()
{
    static const std::vector<Area> kAreas = {
        {QStringLiteral("visuals"), QStringLiteral("Visualizer presets"),
         {QStringLiteral("presets/visuals"), QStringLiteral("presets/smoothing"), QStringLiteral("presets/audio")},
         {}, true},
        {QStringLiteral("gradients"), QStringLiteral("Gradients"), {QStringLiteral("presets/gradients")}, {}, true},
        {QStringLiteral("nodepresets"), QStringLiteral("Module presets"), {QStringLiteral("nodepresets")}, {}, true},
        {QStringLiteral("shadertemplates"), QStringLiteral("Shader templates"), {QStringLiteral("shadertemplates")},
         {}, true},
        // `current.lvkar` is the current status of the karaoke layer, not a preset
        {QStringLiteral("karaoke"), QStringLiteral("Karaoke presets and trails"), {QStringLiteral("karaoke")},
         {QStringLiteral("current.lvkar")}, true},
        {QStringLiteral("composer"), QStringLiteral("Composer fades, shapes, mutes"), {QStringLiteral("composer")},
         {}, true},
        {QStringLiteral("shadertoy"), QStringLiteral("Shadertoy imports"), {QStringLiteral("shadertoy")}, {}, true},
        {QStringLiteral("instruments"), QStringLiteral("Instruments"), {QStringLiteral("instruments")}, {}, true},
        // own kits (loop, stage 21a; decision K3 a, S123): patterns name them as `user:<name>`
        {QStringLiteral("kits"), QStringLiteral("Kits"), {QStringLiteral("kits")}, {}, true},
        // own chords (loop, stage 26a; decision S-T3 a, S137): chord diagrams and voicings as `user:<name>`
        {QStringLiteral("chords"), QStringLiteral("Chords"), {QStringLiteral("chords")}, {}, true},
        // own patterns, clips and tracks (loop, stage 33; decision PE1-1 a, S167): `.lvpattern`
        // under `patterns`, `.lvclip` and `.lvtrack` under `tracks`
        {QStringLiteral("patterns"), QStringLiteral("Patterns"), {QStringLiteral("patterns")}, {}, true},
        {QStringLiteral("tracks"), QStringLiteral("Tracks and clips"), {QStringLiteral("tracks")}, {}, true},
        // own samples (loop, stage 11a; decision S1 a): instruments name them as `user:<name>`
        {QStringLiteral("samples"), QStringLiteral("Samples"), {QStringLiteral("samples")}, {}, true},
        // own shapes (sound from a shape, stage 19a; decision D2 a): layers name them as `user:<name>`
        {QStringLiteral("shapes"), QStringLiteral("Shapes"), {QStringLiteral("contours")}, {}, true},
        // loaded lyrics with the offsets (`offsets.json`); `notfound.json`
        // only remembers failed searches
        {QStringLiteral("lyrics"), QStringLiteral("Downloaded lyrics"), {QStringLiteral("lyrics")},
         {QStringLiteral("notfound.json")}, false},
    };
    return kAreas;
}

const Area* findArea(const QString& id)
{
    const auto& all = areas();
    const auto match = std::find_if(all.begin(), all.end(), [&id](const Area& b) { return b.id == id; });
    return match == all.end() ? nullptr : &*match;
}

QString userFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

std::vector<File> collect(const QString& userFolder, const Area& range)
{
    std::vector<File> files;
    if (userFolder.isEmpty()) return files;
    const QDir root(userFolder);
    for (const QString& folder : range.folder)
    {
        const QString filePath = root.filePath(folder);
        if (!QFileInfo(filePath).isDir()) continue;
        QDirIterator run(filePath, QDir::Files, QDirIterator::Subdirectories);
        while (run.hasNext())
        {
            const QFileInfo info(run.next());
            if (range.without.contains(info.fileName(), Qt::CaseInsensitive)) continue;
            files.push_back({root.relativeFilePath(info.absoluteFilePath()), info.size(), info.lastModified()});
        }
    }
    std::sort(files.begin(), files.end(),
              [](const File& a, const File& b) { return QString::compare(a.rel, b.rel, Qt::CaseInsensitive) < 0; });
    return files;
}

// --- Settings ---------------------------------------------------------------

bool isSettingIncluded(const QString& key)
{
    // whole groups
    static const QStringList kGroups = {
        QStringLiteral("shortcuts/"),
        QStringLiteral("milkdrop/"),
        QStringLiteral("configpanel/preview/"),
    };
    // single keys
    static const QSet<QString> kSingle = {
        QStringLiteral("effectPalette/favorites"),
        QStringLiteral("effectPalette/recent"),
        // the "Instruments" window (S114, stage 14c): names as a pattern names them
        QStringLiteral("instrumentPalette/favorites"),
        QStringLiteral("instrumentPalette/recent"),
        // E1 a: favorites of the presets, full file paths — they go along as they are
        QStringLiteral("presets/chain/favorites"),
        QStringLiteral("presets/karaoke/favorites"),
        QStringLiteral("player/shuffle"),
        QStringLiteral("player/repeatMode"),
        QStringLiteral("player/resumePlayback"),
        QStringLiteral("composer/atEnd"),
        QStringLiteral("composer/loop"),
        QStringLiteral("composer/resume"),
        QStringLiteral("composer/playerResumes"),
        QStringLiteral("composer/resumesWhenSwitchedOn"),
        QStringLiteral("composer/newClipSeconds"),
        QStringLiteral("composer/rowHeightPercent"),
        QStringLiteral("composer/syncEffectChain"),
        QStringLiteral("composer/muteProfile"),
        QStringLiteral("import/avsRenderScaleDivisor"),
        QStringLiteral("editor/indentWidth"),
        QStringLiteral("editor/spaceAroundOperators"),
        QStringLiteral("editor/maxBlankLines"),
        QStringLiteral("lyrics/onlineSearch"),
        QStringLiteral("lyrics/saveLocation"),
        QStringLiteral("lyricsSync/prerollMs"),
        QStringLiteral("karaoke/enabled"),
        QStringLiteral("loop/drumRightClickDeletes"),
        QStringLiteral("loop/notesRightClickDeletes"),
        QStringLiteral("camera/recordingDuration"),
    };
    if (kSingle.contains(key)) return true;
    return std::any_of(kGroups.begin(), kGroups.end(),
                       [&key](const QString& group) { return key.startsWith(group); });
}

QJsonObject readSettings(QSettings& settings)
{
    QJsonObject values;
    const QStringList all = settings.allKeys();
    for (const QString& key : all)
        if (isSettingIncluded(key)) values.insert(key, asJson(settings.value(key)));
    return values;
}

int writeSettings(QSettings& settings, const QJsonObject& values)
{
    int applied = 0;
    for (auto it = values.begin(); it != values.end(); ++it)
    {
        const QString key = currentSettingName(it.key());  // a backup may be older than the names of today
        if (!isSettingIncluded(key)) continue;
        settings.setValue(key, fromJson(it.value()));
        ++applied;
    }
    return applied;
}

// --- Export -----------------------------------------------------------------

ExportResult exportData(const QString& userFolder, const ExportSelection& choice, const QJsonObject& settings,
                          const QString& target, const QString& appVersion)
{
    ExportResult result;
    const QDir root(userFolder);
    std::vector<ZipEntry> entries;
    QJsonObject groups;
    for (const Area& range : areas())
    {
        if (!choice.areas.contains(range.id)) continue;
        const std::vector<File> files = collect(userFolder, range);
        if (files.empty()) continue;
        for (const File& file : files)
        {
            bool ok = false;
            QByteArray data = read(root.filePath(file.rel), &ok);
            if (!ok)
            {
                result.errorText = QStringLiteral("Could not read '%1'.").arg(QDir::toNativeSeparators(file.rel));
                return result;
            }
            entries.push_back({kData + file.rel, std::move(data), file.changed});
        }
        groups.insert(range.id, static_cast<int>(files.size()));
        result.files += static_cast<int>(files.size());
        ++result.areas;
    }

    const QJsonObject manifest{
        {QStringLiteral("format"), QLatin1String(kFormat)},
        {QStringLiteral("version"), kVersion},
        {QStringLiteral("app"), QStringLiteral("LumiViz")},
        {QStringLiteral("appVersion"), appVersion},
        {QStringLiteral("exported"), QDateTime::currentDateTime().toString(Qt::ISODate)},
        {QStringLiteral("groups"), groups},
        {QStringLiteral("settings"), choice.settings},
    };
    // the manifest first: whoever opens the file by hand sees it at the top
    entries.insert(entries.begin(),
                     {kManifest, QJsonDocument(manifest).toJson(QJsonDocument::Indented), QDateTime()});
    if (choice.settings)
        entries.push_back(
            {kSettings, QJsonDocument(settings).toJson(QJsonDocument::Indented), QDateTime()});

    result.ok = writeZip(target, entries, &result.errorText);
    return result;
}

// --- Import -----------------------------------------------------------------

int ImportArea::takenCount() const
{
    return static_cast<int>(std::count_if(files.begin(), files.end(), [](const ImportFile& d) {
        return d.state == State::NameTaken;
    }));
}

Content openFile(const QString& file, const QString& userFolder)
{
    Content content;
    const Archive archive = readArchive(file);
    if (!archive.ok)
    {
        content.errorText = archive.errorText;
        return content;
    }
    content.version = archive.manifest.value(QStringLiteral("version")).toInt(0);
    content.appVersion = archive.manifest.value(QStringLiteral("appVersion")).toString();
    content.exported =
        QDateTime::fromString(archive.manifest.value(QStringLiteral("exported")).toString(), Qt::ISODate);

    const QDir root(userFolder);
    std::map<QString, std::vector<ImportFile>> perArea;
    for (const ZipEntry& entry : archive.entries)
    {
        if (entry.name == kManifest) continue;
        if (entry.name == kSettings)
        {
            content.hasSettings = true;
            content.settings = QJsonDocument::fromJson(entry.data).object();
            continue;
        }
        const QString rel = entry.name.startsWith(kData) ? entry.name.mid(kData.size()) : QString();
        const Area* range = isPathOk(rel) ? areaOf(rel) : nullptr;
        if (range == nullptr)
        {
            ++content.omitted;
            continue;
        }
        ImportFile fresh{rel, entry.data.size(), entry.changed, State::New, 0, {}};
        const QFileInfo own(root.filePath(rel));
        if (own.isFile())
        {
            bool ok = false;
            const QByteArray present = read(own.absoluteFilePath(), &ok);
            if (ok && present == entry.data)
                fresh.state = State::Same;
            else
            {
                fresh.state = State::NameTaken;
                fresh.ownSize = own.size();
                fresh.ownChanged = own.lastModified();
            }
        }
        perArea[range->id].push_back(std::move(fresh));
    }
    for (const Area& range : areas())
    {
        const auto match = perArea.find(range.id);
        if (match == perArea.end()) continue;
        std::sort(match->second.begin(), match->second.end(), [](const ImportFile& a, const ImportFile& b) {
            return QString::compare(a.rel, b.rel, Qt::CaseInsensitive) < 0;
        });
        content.areas.push_back({range.id, std::move(match->second)});
    }
    content.ok = true;
    return content;
}

QString nameWithNumber(const QString& rel, const std::function<bool(const QString&)>& isTaken)
{
    const int cut = rel.lastIndexOf(QLatin1Char('/')) + 1;
    const QString folder = rel.left(cut);
    const QString file = rel.mid(cut);
    // the extension is what follows the last dot — `Neon.v2.json` -> `Neon.v2 (2).json`
    const int point = file.lastIndexOf(QLatin1Char('.'));
    const QString naturalNote = point > 0 ? file.left(point) : file;
    const QString extension = point > 0 ? file.mid(point) : QString();
    // `<naturalNote>_<number>` (S125, P6 a): an own name only has a-z, digits and `_`
    // and at most 64 characters (`isOwnName`) — just like `addToOwnInstruments`
    for (int number = 2;; ++number)
    {
        const QString attempt = folder + QStringLiteral("%1_%2%3").arg(naturalNote.left(60)).arg(number).arg(extension);
        if (!isTaken(attempt)) return attempt;
    }
}

ImportResult importData(const QString& file, const QString& userFolder, const ImportSelection& choice)
{
    ImportResult result;
    if (userFolder.isEmpty())
    {
        result.errorText = QStringLiteral("There is no user data folder.");
        return result;
    }
    const Archive archive = readArchive(file);
    if (!archive.ok)
    {
        result.errorText = archive.errorText;
        return result;
    }
    const QDir root(userFolder);
    QSet<QString> written;  // what this import has already created (in lower case)

    const auto write = [&](const QString& rel, const ZipEntry& entry) {
        const QString filePath = root.filePath(rel);
        if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
        QSaveFile target(filePath);
        if (!target.open(QIODevice::WriteOnly) || target.write(entry.data) != entry.data.size() || !target.commit())
            return false;
        // take the date of the file along: a later import compares with it
        if (entry.changed.isValid())
        {
            QFile applied(filePath);
            if (applied.open(QIODevice::ReadWrite))
                applied.setFileTime(entry.changed, QFileDevice::FileModificationTime);
        }
        written.insert(rel.toLower());
        return true;
    };
    const auto fail = [&](const QString& rel) {
        result.errorText = QStringLiteral("Could not write '%1'.").arg(QDir::toNativeSeparators(rel));
        return result;
    };

    for (const ZipEntry& entry : archive.entries)
    {
        if (!entry.name.startsWith(kData)) continue;
        const QString rel = entry.name.mid(kData.size());
        const Area* range = isPathOk(rel) ? areaOf(rel) : nullptr;
        if (range == nullptr || !choice.areas.contains(range->id)) continue;

        const QFileInfo own(root.filePath(rel));
        if (!own.isFile())
        {
            if (!write(rel, entry)) return fail(rel);
            ++result.imported;
            continue;
        }
        bool ok = false;
        const QByteArray present = read(own.absoluteFilePath(), &ok);
        if (ok && present == entry.data)
        {
            ++result.same;
            continue;
        }

        Choice what = Choice::Mine;
        switch (choice.rule)
        {
            case Rule::KeepMine: what = Choice::Mine; break;
            case Rule::Replace: what = Choice::Imported; break;
            case Rule::KeepBoth: what = Choice::Both; break;
            case Rule::PerFile:
            {
                const auto match = choice.perFile.find(rel);
                what = match == choice.perFile.end() ? Choice::Mine : match->second;
                break;
            }
        }
        if (what == Choice::Mine)
        {
            ++result.skipped;
        }
        else if (what == Choice::Imported)
        {
            if (!write(rel, entry)) return fail(rel);
            ++result.replaced;
        }
        else
        {
            const QString fresh = nameWithNumber(rel, [&](const QString& attempt) {
                return written.contains(attempt.toLower()) || QFileInfo::exists(root.filePath(attempt));
            });
            if (!write(fresh, entry)) return fail(fresh);
            ++result.renamed;
        }
    }
    result.ok = true;
    return result;
}

}  // namespace lumi::core::databackup
