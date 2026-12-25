/**
 ****************************************************************************************
 * @file   NodePresetStore.cpp
 * @brief  Implementation of the node presets (see NodePresetStore.hpp)
 ****************************************************************************************
 */

#include "visualizers/multieffect/NodePresetStore.hpp"

#include "core/Bundled.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include <algorithm>

namespace lumi::multieffect::nodepresets {
namespace {

constexpr int kFormatVersion = 1;
const char* const kFormatTag = "lumiviz-nodepreset";

/// Test root (empty = normal behavior). Set only through setRootForTesting.
QString& testRoot()
{
    static QString root;
    return root;
}

/**
 * Root of the bundled presets — next to the exe or in the
 * project folder (core/Bundled.hpp, S114). Resolved once and remembered;
 * empty if `asset/nodepresets` is nowhere to be found.
 */
QString assetRoot()
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("asset"));

    static const QString kRoot = lumi::core::bundled::folder(QStringLiteral("nodepresets"));
    return kRoot;
}

/// Root of the user presets (is not created).
QString userRoot()
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("user"));

    const QString base =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) return QString();
    return QDir(base).filePath(QStringLiteral("nodepresets"));
}

/// All *.json of a directory as entries.
void collect(const QString& dirPath, bool builtin, std::vector<Entry>& out)
{
    if (dirPath.isEmpty()) return;
    QDir dir(dirPath);
    if (!dir.exists()) return;
    const QStringList files =
        dir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QString& file : files)
    {
        Entry e;
        e.name = QFileInfo(file).completeBaseName();
        e.path = dir.filePath(file);
        e.builtin = builtin;
        out.push_back(std::move(e));
    }
}

} // namespace

QString sanitize(const QString& name)
{
    QString out;
    out.reserve(name.size());
    for (const QChar c : name)
    {
        if (c.isLetterOrNumber() || c == QLatin1Char(' ') || c == QLatin1Char('_') ||
            c == QLatin1Char('-'))
            out.append(c);
        else
            out.append(QLatin1Char('_'));
    }
    out = out.trimmed();
    // A name that consists only of replacement characters is not a name.
    if (std::all_of(out.cbegin(), out.cend(),
                    [](QChar c) { return c == QLatin1Char('_'); }))
        return QString();
    return out;
}

QString userDir(const QString& typeKey)
{
    const QString root = userRoot();
    if (root.isEmpty() || typeKey.isEmpty()) return QString();
    return QDir(root).filePath(typeKey);
}

QString assetDir(const QString& typeKey)
{
    const QString root = assetRoot();
    if (root.isEmpty() || typeKey.isEmpty()) return QString();
    return QDir(root).filePath(typeKey);
}

std::vector<Entry> list(const QString& typeKey)
{
    std::vector<Entry> out;
    collect(assetDir(typeKey), true, out);
    collect(userDir(typeKey), false, out);

    // User beats asset: asset entries of the same name are dropped.
    std::vector<Entry> merged;
    merged.reserve(out.size());
    for (const Entry& e : out)
    {
        const auto same = [&e](const Entry& o) {
            return QString::compare(o.name, e.name, Qt::CaseInsensitive) == 0;
        };
        if (e.builtin && std::any_of(out.cbegin(), out.cend(), [&](const Entry& o) {
                return !o.builtin && same(o);
            }))
            continue;
        merged.push_back(e);
    }
    std::sort(merged.begin(), merged.end(), [](const Entry& a, const Entry& b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    return merged;
}

bool loadJson(const QString& path, const QString& expectKey, QJsonObject& inOut,
              QStringList* report)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray raw = file.readAll();
    file.close();

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;

    const QJsonObject node = doc.object().value(QStringLiteral("node")).toObject();
    if (node.isEmpty()) return false;

    // The type MUST fit: otherwise the node changes its kind on loading, and
    // an unknown key would silently turn it into a passthrough.
    const QString key = node.value(QStringLiteral("type")).toString();
    if (key != expectKey)
    {
        if (report != nullptr)
            report->append(QCoreApplication::translate("lumi::multieffect::nodepresets", "preset is for '%1', node is '%2'")
                               .arg(key, expectKey));
        return false;
    }

    // Merge instead of replacement: the current fields as the base, those of the
    // file on top. A partial preset (SuperScope figure: only the EEL slots) thus leaves
    // color/width/blend untouched.
    for (auto it = node.constBegin(); it != node.constEnd(); ++it)
        if (it.key() != QLatin1String("type")) inOut[it.key()] = it.value();
    return true;
}

bool load(const QString& path, const QString& expectKey, EffectParams& inOut,
          QStringList* report)
{
    ChainNode base;
    base.params = inOut;
    QJsonObject merged = nodeToJson(base);
    if (!loadJson(path, expectKey, merged, report)) return false;
    // loadJson does not pass `type` through — here it has been checked (== expectKey)
    // and determines the kind: otherwise a fresh `inOut` carries the default type.
    merged[QStringLiteral("type")] = expectKey;
    inOut = nodeFromJson(merged, report).params;
    return true;
}

const QStringList& nodeFrameKeys()
{
    static const QStringList kFrameKeys = {
        QStringLiteral("type"),    QStringLiteral("name"),     QStringLiteral("description"),
        QStringLiteral("enabled"), QStringLiteral("children"), QStringLiteral("scriptsActive"),
        QStringLiteral("mods"),    QStringLiteral("modulationActive"),  // F4 (S85)
    };
    return kFrameKeys;
}

QStringList fieldNames(const EffectParams& params)
{
    ChainNode tmp;
    tmp.params = params;
    QJsonObject node = nodeToJson(tmp);
    for (const QString& frame : nodeFrameKeys()) node.remove(frame);
    QStringList out = node.keys();
    out.sort(Qt::CaseInsensitive);
    return out;
}

bool save(const QString& name, const EffectParams& params, const QStringList& fields,
          QString* outPath)
{
    // Only the params: the node frame (name, description, children, enabled)
    // does not belong in a preset (concept §8.2).
    ChainNode tmp;
    tmp.params = params;
    QJsonObject node = nodeToJson(tmp);
    for (const QString& frame : nodeFrameKeys()) node.remove(frame);
    return saveJson(name, effectTypeKey(params), node, fields, outPath);
}

bool saveJson(const QString& name, const QString& typeKey, const QJsonObject& fields,
              const QStringList& selection, QString* outPath)
{
    const QString clean = sanitize(name);
    if (clean.isEmpty() || typeKey.isEmpty()) return false;

    const QString dirPath = userDir(typeKey);
    if (dirPath.isEmpty()) return false;
    QDir dir;
    if (!dir.mkpath(dirPath)) return false;

    // Deselected fields are dropped — `type` is ALWAYS added (the type guard
    // on loading depends on it). Empty selection = everything.
    QJsonObject node = fields;
    if (!selection.isEmpty())
        for (const QString& key : node.keys())
            if (!selection.contains(key)) node.remove(key);
    node[QStringLiteral("type")] = typeKey;

    QJsonObject root;
    root[QStringLiteral("format")] = QLatin1String(kFormatTag);
    root[QStringLiteral("formatVersion")] = kFormatVersion;
    root[QStringLiteral("node")] = node;

    const QString path = QDir(dirPath).filePath(clean + QStringLiteral(".json"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const qint64 written =
        file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    if (written <= 0) return false;

    if (outPath != nullptr) *outPath = path;
    return true;
}

bool remove(const Entry& entry)
{
    if (entry.builtin || entry.path.isEmpty()) return false;
    return QFile::remove(entry.path);
}

void setRootForTesting(const QString& root)
{
    testRoot() = root;
}

} // namespace lumi::multieffect::nodepresets
