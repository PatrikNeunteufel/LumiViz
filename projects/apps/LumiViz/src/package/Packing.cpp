/**
 * @file Packing.cpp
 * @brief Publish, stage P-A: a found item as a package (Publish_Konzept.md §3, P5 a)
 */
#include "package/Packing.hpp"

#include "core/DataBackup.hpp"
#include "core/ZipArchive.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <map>
#include <set>
#include <vector>

namespace lumi::package
{

namespace
{

namespace lp = lumi::loop;
namespace ds = lumi::core::databackup;
using lumi::core::ZipEntry;

const QString kOwn = QStringLiteral("user:");

/// Rewrites the references of a file to the names at the receiver.
class Rewriter
{
public:
    explicit Rewriter(const FoundItem& foundItem)
    {
        for (const Dependency& z : foundItem.dependencies) m_names[z.art][fileKey(z.file)] = z.name;
    }

    /// The file, rewritten, as bytes — instrument, kit and loop. Empty =
    /// to be copied unchanged (a shape, a sample, or not readable).
    [[nodiscard]] QByteArray rewritten(Art art, const QString& file) const
    {
        const QString basis = QFileInfo(file).absolutePath();
        switch (art)
        {
            case Art::Instrument:
            {
                lp::Instrument instrument;
                if (!lp::loadInstrument(file, instrument)) return {};
                for (lp::Layer& layer : instrument.layers)
                {
                    if (layer.oscillation == lp::Oscillation::Sample)
                        layer.sample = fresh(Art::Sample, layer.sample, basis);
                    else if (layer.oscillation == lp::Oscillation::Form)
                        layer.form = fresh(Art::Contour, layer.form, basis);
                }
                return QJsonDocument(lp::alsJson(instrument)).toJson(QJsonDocument::Indented);
            }
            case Art::Kit:
            {
                lp::DrumKit kit;
                if (!lp::loadKit(file, kit)) return {};
                for (lp::KitSound& sound : kit.sounds)
                {
                    if (!sound.instrument.isEmpty())
                        sound.instrument = fresh(Art::Instrument, sound.instrument, basis);
                    else
                        sound.sound = fresh(Art::Sample, sound.sound, basis);
                }
                return QJsonDocument(lp::alsJson(kit)).toJson(QJsonDocument::Indented);
            }
            case Art::Loop:
            {
                lp::Loop loop;
                if (!lp::loadLoop(file, loop)) return {};
                rewritePatterns(loop, basis);
                return QJsonDocument(lp::alsJson(loop)).toJson(QJsonDocument::Indented);
            }
            case Art::Pattern:
            case Art::Clip:
            case Art::Lane:
            {
                lp::Loop part;
                if (!lp::loadExchange(file, *exchangeKind(art), part)) return {};
                rewritePatterns(part, basis);
                return lp::exchangeText(*exchangeKind(art), part);
            }
            case Art::Contour:
            case Art::Sample:
            case Art::Chord: break;
        }
        return {};
    }

private:
    std::map<Art, std::map<QString, QString>> m_names;

    /// What the patterns of a loop name, changed to the names at the receiver.
    void rewritePatterns(lp::Loop& loop, const QString& basis) const
    {
        for (lp::Pattern& pattern : loop.pattern)
        {
            if (pattern.art == lp::PatternKind::Wave)
            {
                // Stage 15e (WV2 a): the file like a sample; the origin rewritten in the same way
                pattern.wave.file = fresh(Art::Sample, pattern.wave.file, basis);
                if (!pattern.wave.origin.empty())
                {
                    lp::Loop origin = pattern.wave.origin.clip();
                    rewritePatterns(origin, basis);
                    pattern.wave.origin = lp::Origin(std::move(origin));
                }
                continue;
            }
            if (pattern.art == lp::PatternKind::Instrument)
            {
                pattern.instrument = fresh(Art::Instrument, pattern.instrument, basis);
                continue;
            }
            pattern.kit = fresh(Art::Kit, pattern.kit, basis);
            for (lp::Track& lane : pattern.lanes)
            {
                if (!lane.instrument.isEmpty())
                    lane.instrument = fresh(Art::Instrument, lane.instrument, basis);
                else
                    lane.sound = fresh(Art::Sample, lane.sound, basis);
            }
        }
    }

    /// If the reference points to a dependency, it is called `user:<name>`; otherwise it stays.
    [[nodiscard]] QString fresh(Art art, const QString& ref, const QString& basis) const
    {
        const QString file = fileOfRef(art, ref, basis);
        if (file.isEmpty()) return ref;
        const auto art_ = m_names.find(art);
        if (art_ == m_names.end()) return ref;
        const auto it = art_->second.find(fileKey(file));
        return it == art_->second.end() ? ref : kOwn + it->second;
    }
};

QString extensionOf(Art art, const QString& file)
{
    if (art == Art::Sample) return QFileInfo(file).suffix().toLower();
    return artText(art);
}

QString originText(Origin origin)
{
    return origin == Origin::Own ? QStringLiteral("own") : QStringLiteral("elsewhere");
}

}  // namespace

QString areaFolder(Art art)
{
    switch (art)
    {
        case Art::Instrument: return QStringLiteral("instruments");
        case Art::Kit: return QStringLiteral("kits");
        case Art::Contour: return QStringLiteral("contours");
        case Art::Sample: return QStringLiteral("samples");
        case Art::Chord: return QStringLiteral("chords");
        case Art::Pattern: return QStringLiteral("patterns");
        case Art::Clip:
        case Art::Lane: return QStringLiteral("tracks");
        case Art::Loop: break;
    }
    return {};
}

QString areaId(Art art)
{
    switch (art)
    {
        case Art::Instrument: return QStringLiteral("instruments");
        case Art::Kit: return QStringLiteral("kits");
        case Art::Contour: return QStringLiteral("shapes");
        case Art::Sample: return QStringLiteral("samples");
        case Art::Chord: return QStringLiteral("chords");
        case Art::Pattern: return QStringLiteral("patterns");
        case Art::Clip:
        case Art::Lane: return QStringLiteral("tracks");
        case Art::Loop: break;
    }
    return {};
}

QString packageName(const FoundItem& foundItem)
{
    QString name = foundItem.mainName;
    if (name.isEmpty()) name = lp::ownName(QFileInfo(foundItem.mainFile).completeBaseName());
    if (name.isEmpty()) name = QStringLiteral("package");
    return name + QLatin1Char('.') + artText(foundItem.art) + QLatin1String(ds::kExtension);
}

QString mainPath(const FoundItem& foundItem)
{
    if (areaFolder(foundItem.art).isEmpty()) return QStringLiteral("package/") + QFileInfo(foundItem.mainFile).fileName();
    return QStringLiteral("data/") + areaFolder(foundItem.art) + QLatin1Char('/') + foundItem.mainName + QLatin1Char('.') +
           extensionOf(foundItem.art, foundItem.mainFile);
}

QString packagePath(const Dependency& z)
{
    return QStringLiteral("data/") + areaFolder(z.art) + QLatin1Char('/') + z.name + QLatin1Char('.') +
           extensionOf(z.art, z.file);
}

std::vector<FrozenPart> frozenParts(const lp::Loop& loop, int rate, const lp::InstrumentLookup& strings)
{
    std::vector<FrozenPart> parts;
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
    {
        const lp::Channel& channel = loop.channels[k];
        for (const lp::LoopClip& clip : channel.clips)
        {
            if (clip.frozen.isEmpty()) continue;
            FrozenPart part;
            part.place = lp::ClipPlace{static_cast<int>(k), clip.startBar};
            part.label = QStringLiteral("%1 · bar %2")
                               .arg(channel.name.isEmpty() ? clip.pattern : channel.name)
                               .arg(clip.startBar + 1);
            part.fingerprint = lp::clipFingerprint(loop, part.place, rate, strings);
            if (lp::frozenState(loop, part.place, rate, strings) == lp::FrozenState::Frozen)
            {
                part.file = lp::frozenFile(part.fingerprint);
                part.size = QFileInfo(part.file).size();
            }
            parts.push_back(std::move(part));
        }
    }
    return parts;
}

std::vector<FrozenPart> frozenParts(const QString& loopFile, int rate, const lp::InstrumentLookup& strings)
{
    lp::Loop loop;
    if (!lp::loadLoop(loopFile, loop)) return {};
    loop.sanitize();
    return frozenParts(loop, rate, strings);
}

QString frozenPath(const QByteArray& fingerprint)
{
    return QStringLiteral("frozen/") + QString::fromLatin1(fingerprint) + QStringLiteral(".wav");
}

PackResult pack(const FoundItem& foundItem, const QString& target, const QString& appVersion, const std::vector<QByteArray>& frozen)
{
    PackResult result;
    if (!foundItem.ok)
    {
        result.errorText = foundItem.errorText.isEmpty() ? QStringLiteral("Nothing to publish") : foundItem.errorText;
        return result;
    }
    const Rewriter rewriter(foundItem);
    std::vector<ZipEntry> entries;
    std::map<QString, int> groups;

    const auto take = [&](Art art, const QString& file, const QString& filePath) -> bool {
        QByteArray data = rewriter.rewritten(art, file);
        if (data.isEmpty())
        {
            QFile f(file);
            if (!f.open(QIODevice::ReadOnly))
            {
                result.errorText = QStringLiteral("Can't read %1").arg(file);
                return false;
            }
            data = f.readAll();
        }
        result.size += data.size();
        entries.push_back({filePath, std::move(data), QFileInfo(file).lastModified()});
        ++result.files;
        if (!areaId(art).isEmpty()) ++groups[areaId(art)];
        return true;
    };

    if (!take(foundItem.art, foundItem.mainFile, mainPath(foundItem))) return result;
    QJsonArray files;
    for (const Dependency& z : foundItem.dependencies)
    {
        if (!take(z.art, z.file, packagePath(z))) return result;
        files.append(QJsonObject{{QStringLiteral("path"), packagePath(z)},
                                   {QStringLiteral("type"), artText(z.art)},
                                   {QStringLiteral("name"), z.name},
                                   {QStringLiteral("origin"), originText(z.origin)},
                                   {QStringLiteral("namedBy"), QJsonArray::fromStringList(z.namedBy)}});
    }
    QJsonArray missing;
    for (const MissingItem& f : foundItem.missing)
        missing.append(QJsonObject{{QStringLiteral("type"), artText(f.art)},
                                 {QStringLiteral("reference"), f.ref},
                                 {QStringLiteral("namedBy"), f.namedBy}});

    // the waveforms of frozen clips (stage 30i, FP1 a): only a loop has any
    QJsonArray waveforms;
    std::set<QByteArray> taken;
    for (const QByteArray& fingerprint : frozen)
    {
        const QString file = lp::frozenFile(fingerprint);
        if (foundItem.art != Art::Loop || file.isEmpty() || !taken.insert(fingerprint).second) continue;
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly)) continue;  // cleaned up in the meantime: the receiver computes
        QByteArray data = f.readAll();
        result.size += data.size();
        entries.push_back({frozenPath(fingerprint), std::move(data), QDateTime()});
        ++result.files;
        ++result.frozen;
        waveforms.append(QJsonObject{{QStringLiteral("path"), frozenPath(fingerprint)},
                                        {QStringLiteral("fingerprint"), QString::fromLatin1(fingerprint)}});
    }

    QJsonArray bundled;
    for (const Ref& n : foundItem.bundled)
        bundled.append(QJsonObject{{QStringLiteral("type"), artText(n.art)}, {QStringLiteral("reference"), n.text}});
    QJsonObject groupsJson;
    for (const auto& [id, number] : groups) groupsJson.insert(id, number);
    const QJsonObject package{
        {QStringLiteral("type"), artText(foundItem.art)},
        {QStringLiteral("title"), foundItem.title},
        {QStringLiteral("name"), foundItem.mainName},
        {QStringLiteral("main"), mainPath(foundItem)},
        {QStringLiteral("files"), files},
        {QStringLiteral("bundled"), bundled},
        {QStringLiteral("missing"), missing},
        {QStringLiteral("media"), QJsonArray()},  // Stage P-B (P4 a)
        {QStringLiteral("frozen"), waveforms},
    };
    const QJsonObject manifest{
        {QStringLiteral("format"), QLatin1String(ds::kFormat)},
        {QStringLiteral("version"), kPackageVersion},
        {QStringLiteral("app"), QStringLiteral("LumiViz")},
        {QStringLiteral("appVersion"), appVersion},
        {QStringLiteral("exported"), QDateTime::currentDateTime().toString(Qt::ISODate)},
        {QStringLiteral("groups"), groupsJson},
        {QStringLiteral("settings"), false},
        {QStringLiteral("package"), package},
    };
    // the manifest first, as in the export of all data
    entries.insert(entries.begin(),
                     {QStringLiteral("manifest.json"), QJsonDocument(manifest).toJson(QJsonDocument::Indented), QDateTime()});
    result.ok = lumi::core::writeZip(target, entries, &result.errorText);
    return result;
}

}  // namespace lumi::package
