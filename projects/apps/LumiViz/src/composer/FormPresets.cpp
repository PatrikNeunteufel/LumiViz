/**
 * @file FormPresets.cpp
 * @brief Composer: Kurvenformen als Presets (Stufe C4 Teil 2)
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

/// Test-Wurzel (leer = normales Verhalten). Nur ueber setzeWurzelFuerTests gesetzt.
QString& testRoot()
{
    static QString root;
    return root;
}

QString subfolder(FormArt art)
{
    return art == FormArt::Piece ? QStringLiteral("composer/shapes") : QStringLiteral("composer/fades");
}

/// Alle Presets eines Verzeichnisses als Eintraege, nach Namen sortiert.
void collect(const QString& folder, FormArt art, bool bundled, std::vector<Entry>& out)
{
    if (folder.isEmpty()) return;
    const QDir dir(folder);
    if (!dir.exists()) return;
    const QStringList files = dir.entryList({QLatin1Char('*') + QLatin1String(extension(art))},
                                              QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString& file : files)
        out.push_back({QFileInfo(file).completeBaseName(), dir.filePath(file), bundled});
}

/// Neben der Exe oder im Projektordner (core/Mitgeliefert.hpp, S114).
QString findAsset(const QString& below)
{
    return lumi::core::bundled::folder(below);
}

}  // namespace

const char* extension(FormArt art)
{
    return art == FormArt::Piece ? ".lvshape" : ".lvfade";
}

QString assetFolder(FormArt art)
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("asset/") + subfolder(art));
    // einmal aufgeloest und gemerkt
    static const QString kFades = findAsset(subfolder(FormArt::Fade));
    static const QString kPieces = findAsset(subfolder(FormArt::Piece));
    return art == FormArt::Piece ? kPieces : kFades;
}

QString userFolder(FormArt art)
{
    if (!testRoot().isEmpty())
        return QDir(testRoot()).filePath(QStringLiteral("user/") + subfolder(art));
    const QString basis = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (basis.isEmpty()) return {};
    return QDir(basis).filePath(subfolder(art));
}

std::vector<Entry> list(FormArt art)
{
    std::vector<Entry> own;
    collect(userFolder(art), art, false, own);
    std::vector<Entry> out;
    collect(assetFolder(art), art, true, out);
    // ein eigenes mit dem Namen eines mitgelieferten verdraengt es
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

Entry find(FormArt art, const QString& name)
{
    for (const Entry& e : list(art))
        if (QString::compare(e.name, name, Qt::CaseInsensitive) == 0) return e;
    return {};
}

bool load(const QString& filePath, FormArt art, LevelShape& form)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != kFormat) return false;
    LevelShape loaded;
    if (!shapeFromJson(root, loaded) || loaded.art != art) return false;
    form = std::move(loaded);
    return true;
}

bool save(const QString& name, const LevelShape& form, QString* filePath)
{
    const QString clean = lumi::multieffect::nodepresets::sanitize(name);
    const QString folder = userFolder(form.art);
    if (clean.isEmpty() || folder.isEmpty()) return false;
    if (!QDir().mkpath(folder)) return false;

    LevelShape sanitized = form;
    sanitized.sanitize();
    QJsonObject root = formAlsJson(sanitized);
    root.insert(QStringLiteral("format"), kFormat);
    root.insert(QStringLiteral("version"), kVersion);

    const QString target = QDir(folder).filePath(clean + QLatin1String(extension(form.art)));
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(QJsonDocument(root).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
        return false;
    if (filePath != nullptr) *filePath = target;
    return true;
}

bool deleteEntry(FormArt art, const Entry& entry)
{
    if (entry.bundled || entry.filePath.isEmpty()) return false;
    // nur, was wirklich im Benutzerordner liegt
    const QString folder = QDir::cleanPath(userFolder(art));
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
