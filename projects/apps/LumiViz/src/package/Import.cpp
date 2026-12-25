/**
 * @file Import.cpp
 * @brief Publish, stage P-A: look at a package and import it
 *        (Publish_Konzept.md §3, P3 a, P5 a, P6 a)
 */
#include "package/Import.hpp"

#include "core/ZipArchive.hpp"
#include "loop/Chord.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "package/Packing.hpp"
#include "shape/Contour.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>

namespace lumi::package
{

namespace
{

namespace lp = lumi::loop;
namespace sh = lumi::shape;
namespace ds = lumi::core::databackup;

const QString kOwn = QStringLiteral("user:");
const QString kManifest = QStringLiteral("manifest.json");

QString extensionOf(const QString& filePath)
{
    return QFileInfo(filePath).suffix().toLower();
}

/// Where an own file of this kind with this name is (or would be).
QString ownPath(Kind kind, const QString& name, const QString& extension)
{
    switch (kind)
    {
        case Kind::Instrument: return lp::ownFile(name);
        case Kind::Kit: return lp::ownKitFile(name);
        case Kind::Contour: return sh::ownContourFile(name);
        case Kind::Chord: return lp::ownChordFile(name);
        case Kind::Sample:
        {
            const QString folder = lp::ownSampleFolder();
            if (folder.isEmpty() || !lp::isOwnName(name)) return {};
            return QDir(folder).filePath(name + QLatin1Char('.') + extension);
        }
        case Kind::Pattern:
        case Kind::Clip:
        case Kind::Lane:
        {
            const QString folder = lp::ownExchangeFolder(*exchangeKind(kind));
            if (folder.isEmpty() || !lp::isOwnName(name)) return {};
            return QDir(folder).filePath(name + QLatin1Char('.') + kindText(kind));
        }
        case Kind::Loop: break;
    }
    return {};
}

/// The own file with this name, if it exists — a sample under any extension.
QString ownPresent(Kind kind, const QString& name, const QString& extension)
{
    if (kind == Kind::Sample) return lp::ownSampleFile(name);
    const QString filePath = ownPath(kind, name, extension);
    return !filePath.isEmpty() && QFileInfo(filePath).isFile() ? filePath : QString();
}

QByteArray readFile(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// The path in the package matches kind and name (and nothing leads outside).
bool pathFits(Kind kind, const QString& filePath, const QString& name)
{
    if (!lp::isOwnName(name)) return false;
    const QString extension = extensionOf(filePath);
    if (kind == Kind::Sample ? !lp::sampleExtensions().contains(extension) : extension != kindText(kind)) return false;
    return filePath == QStringLiteral("data/") + areaFolder(kind) + QLatin1Char('/') + name + QLatin1Char('.') + extension;
}

struct ReadResult
{
    PackageContent content;
    std::map<QString, QByteArray> data;  ///< Path in the package -> bytes, only what the manifest names
    std::map<QByteArray, QByteArray> frozen;  ///< Fingerprint -> bytes of the waveform (stage 30i)
};

/// 40 characters `0-9a-f` — what a fingerprint is called.
bool isFingerprint(const QString& text)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{40}$"));
    return pattern.match(text).hasMatch();
}

ReadResult read(const QString& file)
{
    ReadResult g;
    PackageContent& p = g.content;
    std::vector<lumi::core::ZipEntry> entries;
    QString zipError;
    if (!lumi::core::readZip(file, entries, &zipError))
    {
        p.errorText = QCoreApplication::translate("lumi::package", "Can't read the package: %1").arg(zipError);
        return g;
    }
    std::map<QString, QByteArray> all;
    for (auto& e : entries) all[e.name] = std::move(e.data);
    const auto manifestIt = all.find(kManifest);
    if (manifestIt == all.end())
    {
        p.errorText = QCoreApplication::translate("lumi::package", "This is not a LumiViz package (no manifest).");
        return g;
    }
    const QJsonObject manifest = QJsonDocument::fromJson(manifestIt->second).object();
    p.appVersion = manifest.value(QStringLiteral("appVersion")).toString();
    p.exported = QDateTime::fromString(manifest.value(QStringLiteral("exported")).toString(), Qt::ISODate);
    const int version = manifest.value(QStringLiteral("version")).toInt();
    if (manifest.value(QStringLiteral("format")).toString() != QLatin1String(ds::kFormat))
    {
        p.errorText = QCoreApplication::translate("lumi::package", "This is not a LumiViz package.");
        return g;
    }
    if (version > kPackageVersion)
    {
        p.errorText = QCoreApplication::translate("lumi::package", "This package was made with a newer LumiViz (%1). Update LumiViz to import it.")
                       .arg(p.appVersion.isEmpty() ? QStringLiteral("?") : p.appVersion);
        return g;
    }
    const QJsonObject package = manifest.value(QStringLiteral("package")).toObject();
    if (version < kPackageVersion || package.isEmpty())
    {
        p.errorText = QCoreApplication::translate("lumi::package", "This is a backup of user data, not a package. Use Settings → User data → Import....");
        return g;
    }
    const std::optional<Kind> kind = kindFromText(package.value(QStringLiteral("type")).toString());
    if (!kind)
    {
        p.errorText = QCoreApplication::translate("lumi::package", "This package holds something this LumiViz doesn't know.");
        return g;
    }
    p.kind = *kind;
    p.title = package.value(QStringLiteral("title")).toString();
    p.name = package.value(QStringLiteral("name")).toString();
    p.mainPath = package.value(QStringLiteral("main")).toString();

    const auto take = [&](PackageFile d) -> bool {
        const auto it = all.find(d.filePath);
        if (it == all.end() || !pathFits(d.kind, d.filePath, d.name) || g.data.count(d.filePath)) return false;
        d.size = it->second.size();
        g.data[d.filePath] = it->second;
        p.files.push_back(std::move(d));
        return true;
    };

    // the main item
    if (p.kind == Kind::Loop)
    {
        const QString fileName = p.mainPath.mid(8);  // to `package/`
        if (!p.mainPath.startsWith(QStringLiteral("package/")) || fileName.isEmpty() ||
            fileName.contains(QLatin1Char('/')) || fileName.contains(QLatin1Char('\\')) ||
            extensionOf(fileName) != kindText(Kind::Loop) || !all.count(p.mainPath))
        {
            p.errorText = QCoreApplication::translate("lumi::package", "The package is damaged (main file).");
            return g;
        }
        g.data[p.mainPath] = all[p.mainPath];
    }
    else
    {
        PackageFile mainEntry;
        mainEntry.kind = p.kind;
        mainEntry.filePath = p.mainPath;
        mainEntry.name = p.name;
        mainEntry.mainItem = true;
        if (!take(mainEntry))
        {
            p.errorText = QCoreApplication::translate("lumi::package", "The package is damaged (main file).");
            return g;
        }
    }
    for (const QJsonValue& value : package.value(QStringLiteral("files")).toArray())
    {
        const QJsonObject o = value.toObject();
        const std::optional<Kind> a = kindFromText(o.value(QStringLiteral("type")).toString());
        PackageFile d;
        d.kind = a.value_or(Kind::Loop);
        d.filePath = o.value(QStringLiteral("path")).toString();
        d.name = o.value(QStringLiteral("name")).toString();
        d.ownAtSender = o.value(QStringLiteral("origin")).toString() != QStringLiteral("elsewhere");
        for (const QJsonValue& v : o.value(QStringLiteral("namedBy")).toArray()) d.namedBy << v.toString();
        if (!a || *a == Kind::Loop || !take(d))
        {
            p.errorText = QCoreApplication::translate("lumi::package", "The package is damaged (%1).").arg(d.filePath);
            return g;
        }
    }
    for (const QJsonValue& value : package.value(QStringLiteral("bundled")).toArray())
    {
        const QJsonObject o = value.toObject();
        if (const auto a = kindFromText(o.value(QStringLiteral("type")).toString()))
        {
            const Ref n{*a, o.value(QStringLiteral("reference")).toString()};
            p.bundled.push_back(n);
            if (findingOfRef(n.kind, n.text, {}) != Finding::Bundled) p.bundledMissingHere.push_back(n);
        }
    }
    for (const QJsonValue& value : package.value(QStringLiteral("missing")).toArray())
    {
        const QJsonObject o = value.toObject();
        p.missing.push_back({kindFromText(o.value(QStringLiteral("type")).toString()).value_or(Kind::Sample),
                           o.value(QStringLiteral("reference")).toString(),
                           o.value(QStringLiteral("namedBy")).toString()});
    }
    // Waveforms of frozen clips (stage 30i): only for a loop, only under `frozen/<fingerprint>.wav`
    if (p.kind == Kind::Loop)
    {
        for (const QJsonValue& value : package.value(QStringLiteral("frozen")).toArray())
        {
            const QJsonObject o = value.toObject();
            const QString fingerprint = o.value(QStringLiteral("fingerprint")).toString();
            const QString filePath = o.value(QStringLiteral("path")).toString();
            const auto it = all.find(filePath);
            if (!isFingerprint(fingerprint) || filePath != frozenPath(fingerprint.toLatin1()) || it == all.end() ||
                g.frozen.count(fingerprint.toLatin1()))
            {
                p.errorText = QCoreApplication::translate("lumi::package", "The package is damaged (%1).").arg(filePath);
                return g;
            }
            p.frozenSize += it->second.size();
            ++p.frozen;
            g.frozen[fingerprint.toLatin1()] = it->second;
        }
    }

    // compare with the user folder
    for (PackageFile& d : p.files)
    {
        const QString own = ownPresent(d.kind, d.name, extensionOf(d.filePath));
        if (own.isEmpty()) continue;
        d.ownFile = own;
        const QFileInfo info(own);
        d.ownSize = info.size();
        d.ownChanged = info.lastModified();
        d.state = readFile(own) == g.data[d.filePath] ? ds::State::Same : ds::State::NameTaken;
    }
    p.ok = true;
    return g;
}

/// The names at the receiver: per kind old -> new, only where they change.
using Renaming = std::map<Kind, std::map<QString, QString>>;

QString newName(const Renaming& renaming, Kind kind, const QString& ref)
{
    if (!ref.startsWith(kOwn)) return ref;
    const auto a = renaming.find(kind);
    if (a == renaming.end()) return ref;
    const auto it = a->second.find(ref.mid(kOwn.size()));
    return it == a->second.end() ? ref : kOwn + it->second;
}

void renameRefs(lp::Instrument& instrument, const Renaming& renaming)
{
    for (lp::Layer& s : instrument.layers)
    {
        s.sample = newName(renaming, Kind::Sample, s.sample);
        s.shape = newName(renaming, Kind::Contour, s.shape);
    }
}

void renameRefs(lp::DrumKit& kit, const Renaming& renaming)
{
    for (lp::KitSound& k : kit.sounds)
    {
        k.instrument = newName(renaming, Kind::Instrument, k.instrument);
        k.sound = newName(renaming, Kind::Sample, k.sound);
    }
}

void renameRefs(lp::Loop& loop, const Renaming& renaming)
{
    for (lp::Pattern& m : loop.pattern)
    {
        m.instrument = newName(renaming, Kind::Instrument, m.instrument);
        m.kit = newName(renaming, Kind::Kit, m.kit);
        for (lp::Track& s : m.lanes)
        {
            s.instrument = newName(renaming, Kind::Instrument, s.instrument);
            s.sound = newName(renaming, Kind::Sample, s.sound);
        }
    }
}

bool writeRaw(const QString& filePath, const QByteArray& data)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile file(filePath);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

/// Writes a file of the package to `filePath`, with rewritten references.
bool write(Kind kind, const QByteArray& data, const QString& filePath, const Renaming& renaming)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    const QJsonObject json = QJsonDocument::fromJson(data).object();
    switch (kind)
    {
        case Kind::Instrument:
        {
            lp::Instrument instrument;
            if (!lp::fromJson(json, instrument)) return false;
            renameRefs(instrument, renaming);
            return lp::saveInstrument(instrument, filePath);
        }
        case Kind::Kit:
        {
            lp::DrumKit kit;
            if (!lp::fromJson(json, kit)) return false;
            renameRefs(kit, renaming);
            return lp::saveKit(filePath, kit);
        }
        case Kind::Loop:
        {
            lp::Loop loop;
            if (!lp::fromJson(json, loop)) return false;
            renameRefs(loop, renaming);
            return lp::saveLoop(loop, filePath);
        }
        case Kind::Contour:
        {
            sh::Drawing drawing;
            if (!sh::fromJson(json, drawing)) return false;
            return sh::saveDrawing(drawing, filePath);
        }
        case Kind::Sample: return writeRaw(filePath, data);
        case Kind::Chord:
        {
            lp::Chord chord;
            if (!lp::fromJson(json, chord)) return false;
            return lp::saveChord(filePath, chord);
        }
        case Kind::Pattern:
        case Kind::Clip:
        case Kind::Lane:
        {
            lp::Loop part;
            if (!lp::exchangeFromText(data, *exchangeKind(kind), part)) return false;
            renameRefs(part, renaming);
            return lp::saveExchange(*exchangeKind(kind), part, filePath);
        }
    }
    return false;
}

/// The waveforms according to FP3 a: per clip with a marker of the loop just written the fingerprint
/// at the receiver; only what equals one of them is stored.
void placeWaveforms(const ReadResult& g, const PackageSelection& choice, PackageResult& result)
{
    lp::Loop loop;
    if (choice.rate <= 0 || !lp::loadLoop(choice.target, loop)) return;
    loop.sanitize();
    const lp::InstrumentLookup strings = lp::instrumentInfo();
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        for (const lp::LoopClip& clip : loop.channels[k].clips)
        {
            if (clip.frozen.isEmpty()) continue;
            ++result.frozenClips;
            const lp::ClipPlace place{static_cast<int>(k), clip.startBar};
            const auto fitting = g.frozen.find(lp::clipFingerprint(loop, place, choice.rate, strings));
            if (fitting != g.frozen.end() &&
                lp::storeFrozenData(fitting->first, fitting->second, choice.rate) == lp::FrozenStoreResult::Stored)
                ++result.frozenPlaced;
            if (lp::frozenState(loop, place, choice.rate, strings) == lp::FrozenState::Frozen) ++result.frozenReady;
        }
}

}  // namespace

std::optional<Kind> kindFromText(const QString& text)
{
    for (const Kind kind : {Kind::Instrument, Kind::Kit, Kind::Loop, Kind::Contour, Kind::Sample, Kind::Chord, Kind::Pattern,
                          Kind::Clip, Kind::Lane})
        if (kindText(kind) == text) return kind;
    return std::nullopt;
}

QString PackageContent::fileName() const
{
    return QFileInfo(mainPath).fileName();
}

int PackageContent::taken() const
{
    int number = 0;
    for (const PackageFile& d : files) number += d.state == ds::State::NameTaken ? 1 : 0;
    return number;
}

bool isPackage(const QString& file)
{
    std::vector<lumi::core::ZipEntry> entries;
    if (!lumi::core::readZip(file, entries)) return false;
    for (const auto& e : entries)
    {
        if (e.name != kManifest) continue;
        const QJsonObject m = QJsonDocument::fromJson(e.data).object();
        return m.value(QStringLiteral("format")).toString() == QLatin1String(ds::kFormat) &&
               m.value(QStringLiteral("version")).toInt() >= kPackageVersion && m.contains(QStringLiteral("package"));
    }
    return false;
}

PackageContent openPackage(const QString& file)
{
    return read(file).content;
}

QString keepBothName(const PackageContent& content, const PackageFile& file)
{
    QSet<QString> inPackage;
    for (const PackageFile& d : content.files)
        if (d.kind == file.kind) inPackage.insert(d.name);
    for (int number = 2;; ++number)
    {
        const QString name = file.name.left(60) + QLatin1Char('_') + QString::number(number);
        if (!inPackage.contains(name) && ownPresent(file.kind, name, extensionOf(file.filePath)).isEmpty()) return name;
    }
}

QByteArray packageData(const QString& package, const QString& filePath)
{
    std::vector<lumi::core::ZipEntry> entries;
    if (!lumi::core::readZip(package, entries)) return {};
    for (const auto& e : entries)
        if (e.name == filePath) return e.data;
    return {};
}

PackageResult importPackage(const QString& file, const PackageSelection& choice)
{
    PackageResult result;
    const ReadResult g = read(file);
    const PackageContent& p = g.content;
    if (!p.ok)
    {
        result.errorText = p.errorText;
        return result;
    }
    if (p.needsTarget() && choice.target.isEmpty())
    {
        result.errorText = QCoreApplication::translate("lumi::package", "Choose where the %1 goes.").arg(QStringLiteral("loop"));
        return result;
    }

    // 1. the names at the receiver, per file (Keep both: keepBothName — the names
    // of a kind in the package differ, hence so do their new ones)
    struct Job
    {
        const PackageFile* file;
        QString name;
        bool write;
        bool replace;
    };
    std::vector<Job> jobs;
    Renaming renaming;
    for (const PackageFile& d : p.files)
    {
        const auto w = choice.perFile.find(d.filePath);
        const ds::Choice selected = w == choice.perFile.end() ? ds::Choice::Both : w->second;
        switch (d.state)
        {
            case ds::State::New:
                jobs.push_back({&d, d.name, true, false});
                ++result.fresh;
                break;
            case ds::State::Same:
                jobs.push_back({&d, d.name, false, false});
                ++result.same;
                break;
            case ds::State::NameTaken:
                if (selected == ds::Choice::Mine)
                {
                    jobs.push_back({&d, d.name, false, false});
                    ++result.ownTaken;
                }
                else if (selected == ds::Choice::Imported)
                {
                    jobs.push_back({&d, d.name, true, true});
                    ++result.replaced;
                }
                else
                {
                    const QString name = keepBothName(p, d);
                    renaming[d.kind][d.name] = name;
                    jobs.push_back({&d, name, true, false});
                    ++result.renamed;
                    result.renamings << d.name + QStringLiteral(" → ") + name;
                }
                break;
        }
    }

    // 2. write — with the references to the new names
    for (const Job& a : jobs)
    {
        const PackageFile& d = *a.file;
        const QString filePath = ownPath(d.kind, a.name, extensionOf(d.filePath));
        if (d.mainItem) result.mainFile = a.write ? filePath : d.ownFile;
        if (!a.write) continue;
        if (filePath.isEmpty())
        {
            result.errorText = QCoreApplication::translate("lumi::package", "There is no folder for your %1.").arg(areaFolder(d.kind));
            return result;
        }
        // Replace mine for a sample under a different extension: the own one goes
        if (a.replace && !d.ownFile.isEmpty() &&
            QFileInfo(d.ownFile).absoluteFilePath() != QFileInfo(filePath).absoluteFilePath())
            QFile::remove(d.ownFile);
        if (!write(d.kind, g.data.at(d.filePath), filePath, renaming))
        {
            result.errorText = QStringLiteral("Can't write %1").arg(filePath);
            return result;
        }
        if (d.kind == Kind::Sample) lp::forgetSampleData(kOwn + a.name);
    }
    if (p.needsTarget())
    {
        if (!write(p.kind, g.data.at(p.mainPath), choice.target, renaming))
        {
            result.errorText = QStringLiteral("Can't write %1").arg(choice.target);
            return result;
        }
        result.mainFile = choice.target;
        placeWaveforms(g, choice, result);
    }
    result.ok = true;
    return result;
}

}  // namespace lumi::package
