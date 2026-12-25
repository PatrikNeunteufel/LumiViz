/**
 * @file FormPresets.cpp
 * @brief Composer: curve shapes as presets (stage C4 part 2)
 */

#include "composer/FormPresets.hpp"

#include "core/Bundled.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace lumi::composer::formpresets
{

namespace
{

const QString kFormat = QStringLiteral("lumiviz-curve");
constexpr int kVersion = 1;

/// Test root (empty = normal behavior). Set only through setRootForTests.
QString& testRoot()
{
    static QString root;
    return root;
}

QString subfolder(ShapeKind kind)
{
    return kind == ShapeKind::Piece ? QStringLiteral("composer/shapes") : QStringLiteral("composer/fades");
}

/// All presets of a directory as entries, sorted by name.
void collect(const QString& folder, ShapeKind kind, bool bundled, std::vector<Entry>& out)
{
    if (folder.isEmpty()) return;
    const QDir dir(folder);
    if (!dir.exists()) return;
    const QStringList files = dir.entryList({QLatin1Char('*') + QLatin1String(extension(kind))},
                                              QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString& file : files)
        out.push_back({QFileInfo(file).completeBaseName(), dir.filePath(file), bundled});
}

/// Next to the exe or in the project folder (core/Bundled.hpp, S114).
QString findAsset(const QString& below)
{
    return lumi::core::bundled::folder(below);
}

}  // namespace

const char* extension(ShapeKind kind)
{
    return kind == ShapeKind::Piece ? ".lvshape" : ".lvfade";
}

QString assetFolder(ShapeKind kind)
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("asset/") + subfolder(kind));
    // resolved once and remembered
    static const QString kFades = findAsset(subfolder(ShapeKind::Fade));
    static const QString kPieces = findAsset(subfolder(ShapeKind::Piece));
    return kind == ShapeKind::Piece ? kPieces : kFades;
}

QString userFolder(ShapeKind kind)
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("user/") + subfolder(kind));
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (basis.isEmpty()) return {};
    return QDir(basis).filePath(subfolder(kind));
}

std::vector<Entry> list(ShapeKind kind)
{
    std::vector<Entry> own;
    collect(userFolder(kind), kind, false, own);
    std::vector<Entry> out;
    collect(assetFolder(kind), kind, true, out);
    // one of the user's own with the name of a bundled one displaces it
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&own](const Entry& e) {
                                 return std::any_of(own.cbegin(), own.cend(), [&e](const Entry& o) {
                                     return QString::compare(o.name, e.name, Qt::CaseInsensitive) == 0;
                                 });
                             }),
              out.end());
    out.insert(out.end(), own.begin(), own.end());
    return out;
}

Entry find(ShapeKind kind, const QString& name)
{
    for (const Entry& e : list(kind))
        if (QString::compare(e.name, name, Qt::CaseInsensitive) == 0) return e;
    return {};
}

bool load(const QString& filePath, ShapeKind kind, LevelShape& shape)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    LevelShape loaded;
    if (!shapeFromJson(root, loaded) || loaded.kind != kind) return false;
    shape = std::move(loaded);
    return true;
}

bool save(const QString& name, const LevelShape& shape, QString* filePath)
{
    const QString clean = lumi::multieffect::nodepresets::sanitize(name);
    const QString folder = userFolder(shape.kind);
    if (clean.isEmpty() || folder.isEmpty()) return false;
    if (!QDir().mkpath(folder)) return false;

    LevelShape sanitized = shape;
    sanitized.sanitize();
    QJsonObject root = shapeAsJson(sanitized);
    root.insert(QStringLiteral("format"), kFormat);
    root.insert(QStringLiteral("version"), kVersion);

    const QString target = QDir(folder).filePath(clean + QLatin1String(extension(shape.kind)));
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(root).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
        return false;
    if (filePath != nullptr) *filePath = target;
    return true;
}

bool deleteEntry(ShapeKind kind, const Entry& entry)
{
    if (entry.bundled || entry.filePath.isEmpty()) return false;
    // only what really is in the user folder
    const QString folder = QDir::cleanPath(userFolder(kind));
    if (folder.isEmpty() || QDir::cleanPath(QFileInfo(entry.filePath).absolutePath())
                                    .compare(folder, Qt::CaseInsensitive) != 0)
        return false;
    return QFile::remove(entry.filePath);
}

void setRootForTests(const QString& root)
{
    testRoot() = root;
}

}  // namespace lumi::composer::formpresets
