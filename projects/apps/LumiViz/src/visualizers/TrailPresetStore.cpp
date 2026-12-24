/**
 ****************************************************************************************
 * @file   TrailPresetStore.cpp
 * @brief  Trail-Presets der Karaoke-Ebene: die Trail-Liste samt Kindern als Datei
 ****************************************************************************************
 */

#include "visualizers/multieffect/TrailPresetStore.hpp"

#include "core/Bundled.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QStandardPaths>

#include <algorithm>
#include <functional>

namespace lumi::multieffect::trailpresets {

namespace
{
/// Test-Wurzel (leer = normales Verhalten). Nur ueber setRootForTesting gesetzt.
QString& testRoot()
{
    static QString root;
    return root;
}

/// Alle *.lvtrail eines Verzeichnisses als Eintraege, nach Namen sortiert.
void collect(const QString& dirPath, bool builtin, std::vector<Entry>& out)
{
    if (dirPath.isEmpty()) return;
    const QDir dir(dirPath);
    if (!dir.exists()) return;
    const QStringList files = dir.entryList(
        {QLatin1Char('*') + QLatin1String(kExtension)}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString& file : files)
    {
        Entry e;
        e.name = QFileInfo(file).completeBaseName();
        e.path = dir.filePath(file);
        e.builtin = builtin;
        out.push_back(std::move(e));
    }
}

void withoutIds(ChainNode& n)
{
    n.nodeId = 0;
    for (ChainNode& kind : n.children) withoutIds(kind);
}
}  // namespace

QString assetDir()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("asset"));

    // neben der Exe oder im Projektordner (core/Mitgeliefert.hpp, S114);
    // einmal aufgeloest und gemerkt
    static const QString kDir = lumi::core::bundled::folder(QStringLiteral("karaoke/trails"));
    return kDir;
}

QString userDir()
{
    if (!testRoot().isEmpty()) return QDir(testRoot()).filePath(QStringLiteral("user"));

    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) return QString();
    return QDir(base).filePath(QStringLiteral("karaoke/trails"));
}

std::vector<Entry> list()
{
    std::vector<Entry> own;
    collect(userDir(), false, own);
    std::vector<Entry> out;
    collect(assetDir(), true, out);
    // ein eigenes mit dem Namen eines mitgelieferten verdraengt es
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&own](const Entry& e) {
                                 return std::any_of(own.cbegin(), own.cend(),
                                                    [&e](const Entry& o) {
                                                        return QString::compare(
                                                                   o.name, e.name,
                                                                   Qt::CaseInsensitive) == 0;
                                                    });
                             }),
              out.end());
    out.insert(out.end(), own.begin(), own.end());
    return out;
}

Entry find(const QString& name)
{
    for (const Entry& e : list())
        if (QString::compare(e.name, name, Qt::CaseInsensitive) == 0) return e;
    return Entry{};
}

ChainNode forLayer(ChainNode list)
{
    if (auto* lp = std::get_if<ListParams>(&list.params))
    {
        lp->blendIn = BlendMode::Ignore;
        lp->blendOut = BlendMode::Ignore;
    }
    list.displayName = "Karaoke Trail";
    // „Trail on" (das Auge der Liste) gehoert nicht zum Preset: in der Datei
    // steht die Liste immer an, die Ebene behaelt beim Laden ihren Schalter
    list.enabled = true;
    // genau EIN Lyrics Trail, und der am Ende
    const auto isTrail = [](const ChainNode& n) {
        return std::holds_alternative<LyricsTrailParams>(n.params);
    };
    std::vector<ChainNode> trails;
    for (const ChainNode& kind : list.children)
        if (isTrail(kind)) trails.push_back(kind);
    list.children.erase(std::remove_if(list.children.begin(), list.children.end(), isTrail),
                         list.children.end());
    if (trails.empty())
    {
        // die Vorgaben der Ebene (MultiEffectVisualizer::baueKaraokeEbene)
        ChainNode trail;
        LyricsTrailParams tp;
        tp.holdMs = 120;
        tp.yShift = -7;
        tp.blend = 1;
        trail.params = tp;
        trails.push_back(std::move(trail));
    }
    list.children.push_back(trails.front());
    withoutIds(list);
    return list;
}

ChainNode forChain(ChainNode list, const QString& name)
{
    if (auto* lp = std::get_if<ListParams>(&list.params))
    {
        lp->blendIn = BlendMode::Ignore;
        lp->blendOut = BlendMode::Additive;
    }
    list.displayName = name.toStdString();
    list.enabled = true;
    withoutIds(list);
    return list;
}

bool isTrailList(const ChainNode& node)
{
    return std::holds_alternative<ListParams>(node.params) &&
           std::any_of(node.children.cbegin(), node.children.cend(), [](const ChainNode& k) {
               return std::holds_alternative<LyricsTrailParams>(k.params);
           });
}

bool same(const ChainNode& a, const ChainNode& b)
{
    return nodeToJson(forLayer(a)) == nodeToJson(forLayer(b));
}

bool load(const QString& path, ChainNode& outList, QStringList* report)
{
    ChainNode loaded;
    if (!loadChainFromFile(path, loaded, report)) return false;
    if (!std::holds_alternative<ListParams>(loaded.params))
    {
        if (report != nullptr)
            report->append(QStringLiteral("not a trail preset (expected an Effect List)"));
        return false;
    }
    outList = forLayer(std::move(loaded));
    return true;
}

bool save(const QString& name, const ChainNode& list, QString* outPath)
{
    const QString clean = nodepresets::sanitize(name);
    const QString folder = userDir();
    if (clean.isEmpty() || folder.isEmpty()) return false;
    if (!std::holds_alternative<ListParams>(list.params)) return false;
    if (!QDir().mkpath(folder)) return false;
    const QString filePath = QDir(folder).filePath(clean + QLatin1String(kExtension));
    if (!saveChainToFile(forLayer(list), filePath)) return false;
    if (outPath != nullptr) *outPath = filePath;
    return true;
}

bool remove(const Entry& entry)
{
    if (entry.builtin || entry.path.isEmpty()) return false;
    // nur, was wirklich im Benutzerordner liegt
    const QString folder = QDir::cleanPath(userDir());
    if (folder.isEmpty() ||
        QDir::cleanPath(QFileInfo(entry.path).absolutePath())
                .compare(folder, Qt::CaseInsensitive) != 0)
        return false;
    return QFile::remove(entry.path);
}

void setRootForTesting(const QString& root)
{
    testRoot() = root;
}

}  // namespace lumi::multieffect::trailpresets
