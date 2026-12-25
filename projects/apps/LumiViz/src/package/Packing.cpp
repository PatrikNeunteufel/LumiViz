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

#include <QCoreApplication>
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
        for (const Dependency& z : foundItem.dependencies) m_names[z.kind][fileKey(z.file)] = z.name;
    }

    /// The file, rewritten, as bytes — instrument, kit and loop. Empty =
    /// to be copied unchanged (a shape, a sample, or not readable).
    [[nodiscard]] QByteArray rewritten(Kind kind, const QString& file) const
    {
        const QString basis = QFileInfo(file).absolutePath();
        switch (kind)
        {
            case Kind::Instrument:
            {
                lp::Instrument instrument;
                if (!lp::loadInstrument(file, instrument)) return {};
                for (lp::Layer& layer : instrument.layers)
                {
                    if (layer.oscillation == lp::Oscillation::Sample)
                        layer.sample = fresh(Kind::Sample, layer.sample, basis);
                    else if (layer.oscillation == lp::Oscillation::Shape)
                        layer.shape = fresh(Kind::Contour, layer.shape, basis);
                }
                return QJsonDocument(lp::asJson(instrument)).toJson(QJsonDocument::Indented);
            }
            case Kind::Kit:
            {
                lp::DrumKit kit;
                if (!lp::loadKit(file, kit)) return {};
                for (lp::KitSound& sound : kit.sounds)
                {
                    if (!sound.instrument.isEmpty())
                        sound.instrument = fresh(Kind::Instrument, sound.instrument, basis);
                    else
                        sound.sound = fresh(Kind::Sample, sound.sound, basis);
                }
                return QJsonDocument(lp::asJson(kit)).toJson(QJsonDocument::Indented);
            }
            case Kind::Loop:
            {
                lp::Loop loop;
                if (!lp::loadLoop(file, loop)) return {};
                rewritePatterns(loop, basis);
                return QJsonDocument(lp::asJson(loop)).toJson(QJsonDocument::Indented);
            }
            case Kind::Pattern:
            case Kind::Clip:
            case Kind::Lane:
            {
                lp::Loop part;
                if (!lp::loadExchange(file, *exchangeKind(kind), part)) return {};
                rewritePatterns(part, basis);
                return lp::exchangeText(*exchangeKind(kind), part);
            }
            case Kind::Contour:
            case Kind::Sample:
            case Kind::Chord: break;
        }
        return {};
    }

private:
    std::map<Kind, std::map<QString, QString>> m_names;

    /// What the patterns of a loop name, changed to the names at the receiver.
    void rewritePatterns(lp::Loop& loop, const QString& basis) const
    {
        for (lp::Pattern& pattern : loop.pattern)
        {
            if (pattern.kind == lp::PatternKind::Wave)
            {
                // Stage 15e (WV2 a): the file like a sample; the origin rewritten in the same way
                pattern.wave.file = fresh(Kind::Sample, pattern.wave.file, basis);
                if (!pattern.wave.origin.empty())
                {
                    lp::Loop origin = pattern.wave.origin.clip();
                    rewritePatterns(origin, basis);
                    pattern.wave.origin = lp::Origin(std::move(origin));
                }
                continue;
            }
            if (pattern.kind == lp::PatternKind::Instrument)
            {
                pattern.instrument = fresh(Kind::Instrument, pattern.instrument, basis);
                continue;
            }
            pattern.kit = fresh(Kind::Kit, pattern.kit, basis);
            for (lp::Track& lane : pattern.lanes)
            {
                if (!lane.instrument.isEmpty())
                    lane.instrument = fresh(Kind::Instrument, lane.instrument, basis);
                else
                    lane.sound = fresh(Kind::Sample, lane.sound, basis);
            }
        }
    }

    /// If the reference points to a dependency, it is called `user:<name>`; otherwise it stays.
    [[nodiscard]] QString fresh(Kind kind, const QString& ref, const QString& basis) const
    {
        const QString file = fileOfRef(kind, ref, basis);
        if (file.isEmpty()) return ref;
        const auto kind_ = m_names.find(kind);
        if (kind_ == m_names.end()) return ref;
        const auto it = kind_->second.find(fileKey(file));
        return it == kind_->second.end() ? ref : kOwn + it->second;
    }
};

QString extensionOf(Kind kind, const QString& file)
{
    if (kind == Kind::Sample) return QFileInfo(file).suffix().toLower();
    return kindText(kind);
}

QString originText(Origin origin)
{
    return origin == Origin::Own ? QStringLiteral("own") : QStringLiteral("elsewhere");
}

}  // namespace

QString areaFolder(Kind kind)
{
    switch (kind)
    {
        case Kind::Instrument: return QStringLiteral("instruments");
        case Kind::Kit: return QStringLiteral("kits");
        case Kind::Contour: return QStringLiteral("contours");
        case Kind::Sample: return QStringLiteral("samples");
        case Kind::Chord: return QStringLiteral("chords");
        case Kind::Pattern: return QStringLiteral("patterns");
        case Kind::Clip:
        case Kind::Lane: return QStringLiteral("tracks");
        case Kind::Loop: break;
    }
    return {};
}

QString areaId(Kind kind)
{
    switch (kind)
    {
        case Kind::Instrument: return QStringLiteral("instruments");
        case Kind::Kit: return QStringLiteral("kits");
        case Kind::Contour: return QStringLiteral("shapes");
        case Kind::Sample: return QStringLiteral("samples");
        case Kind::Chord: return QStringLiteral("chords");
        case Kind::Pattern: return QStringLiteral("patterns");
        case Kind::Clip:
        case Kind::Lane: return QStringLiteral("tracks");
        case Kind::Loop: break;
    }
    return {};
}

QString packageName(const FoundItem& foundItem)
{
    QString name = foundItem.mainName;
    if (name.isEmpty()) name = lp::ownName(QFileInfo(foundItem.mainFile).completeBaseName());
    if (name.isEmpty()) name = QStringLiteral("package");
    return name + QLatin1Char('.') + kindText(foundItem.kind) + QLatin1String(ds::kExtension);
}

QString mainPath(const FoundItem& foundItem)
{
    if (areaFolder(foundItem.kind).isEmpty()) return QStringLiteral("package/") + QFileInfo(foundItem.mainFile).fileName();
    return QStringLiteral("data/") + areaFolder(foundItem.kind) + QLatin1Char('/') + foundItem.mainName + QLatin1Char('.') +
           extensionOf(foundItem.kind, foundItem.mainFile);
}

QString packagePath(const Dependency& z)
{
    return QStringLiteral("data/") + areaFolder(z.kind) + QLatin1Char('/') + z.name + QLatin1Char('.') +
           extensionOf(z.kind, z.file);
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
        result.errorText = foundItem.errorText.isEmpty() ? QCoreApplication::translate("lumi::package", "Nothing to publish") : foundItem.errorText;
        return result;
    }
    const Rewriter rewriter(foundItem);
    std::vector<ZipEntry> entries;
    std::map<QString, int> groups;

    const auto take = [&](Kind kind, const QString& file, const QString& filePath) -> bool {
        QByteArray data = rewriter.rewritten(kind, file);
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
        if (!areaId(kind).isEmpty()) ++groups[areaId(kind)];
        return true;
    };

    if (!take(foundItem.kind, foundItem.mainFile, mainPath(foundItem))) return result;
    QJsonArray files;
    for (const Dependency& z : foundItem.dependencies)
    {
        if (!take(z.kind, z.file, packagePath(z))) return result;
        files.append(QJsonObject{{QStringLiteral("path"), packagePath(z)},
                                   {QStringLiteral("type"), kindText(z.kind)},
                                   {QStringLiteral("name"), z.name},
                                   {QStringLiteral("origin"), originText(z.origin)},
                                   {QStringLiteral("namedBy"), QJsonArray::fromStringList(z.namedBy)}});
    }
    QJsonArray missing;
    for (const MissingItem& f : foundItem.missing)
        missing.append(QJsonObject{{QStringLiteral("type"), kindText(f.kind)},
                                 {QStringLiteral("reference"), f.ref},
                                 {QStringLiteral("namedBy"), f.namedBy}});

    // the waveforms of frozen clips (stage 30i, FP1 a): only a loop has any
    QJsonArray waveforms;
    std::set<QByteArray> taken;
    for (const QByteArray& fingerprint : frozen)
    {
        const QString file = lp::frozenFile(fingerprint);
        if (foundItem.kind != Kind::Loop || file.isEmpty() || !taken.insert(fingerprint).second) continue;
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
        bundled.append(QJsonObject{{QStringLiteral("type"), kindText(n.kind)}, {QStringLiteral("reference"), n.text}});
    QJsonObject groupsJson;
    for (const auto& [id, number] : groups) groupsJson.insert(id, number);
    const QJsonObject package{
        {QStringLiteral("type"), kindText(foundItem.kind)},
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
