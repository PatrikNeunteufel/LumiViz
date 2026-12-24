/**
 * @file Import.cpp
 * @brief Publish, stage P-A: look at a package and import it
 *        (Publish_Konzept.md §3, P3 a, P5 a, P6 a)
 */
#include "package/Import.hpp"

#include "core/ZipArchive.hpp"
#include "loop/Akkord.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Freeze.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "package/Packing.hpp"
#include "shape/Contour.hpp"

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
QString ownPath(Art art, const QString& name, const QString& extension)
{
    switch (art)
    {
        case Art::Instrument: return lp::eigeneDatei(name);
        case Art::Kit: return lp::eigeneKitDatei(name);
        case Art::Contour: return sh::ownContourFile(name);
        case Art::Chord: return lp::eigeneAkkordDatei(name);
        case Art::Sample:
        {
            const QString folder = lp::eigenerSampleOrdner();
            if (folder.isEmpty() || !lp::istEigenerName(name)) return {};
            return QDir(folder).filePath(name + QLatin1Char('.') + extension);
        }
        case Art::Pattern:
        case Art::Clip:
        case Art::Lane:
        {
            const QString folder = lp::eigenerAustauschOrdner(*exchangeKind(art));
            if (folder.isEmpty() || !lp::istEigenerName(name)) return {};
            return QDir(folder).filePath(name + QLatin1Char('.') + artText(art));
        }
        case Art::Loop: break;
    }
    return {};
}

/// The own file with this name, if it exists — a sample under any extension.
QString ownPresent(Art art, const QString& name, const QString& extension)
{
    if (art == Art::Sample) return lp::eigeneSampleDatei(name);
    const QString filePath = ownPath(art, name, extension);
    return !filePath.isEmpty() && QFileInfo(filePath).isFile() ? filePath : QString();
}

QByteArray readFile(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// The path in the package matches kind and name (and nothing leads outside).
bool pathFits(Art art, const QString& filePath, const QString& name)
{
    if (!lp::istEigenerName(name)) return false;
    const QString extension = extensionOf(filePath);
    if (art == Art::Sample ? !lp::sampleEndungen().contains(extension) : extension != artText(art)) return false;
    return filePath == QStringLiteral("data/") + areaFolder(art) + QLatin1Char('/') + name + QLatin1Char('.') + extension;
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
        p.errorText = QStringLiteral("Can't read the package: %1").arg(zipError);
        return g;
    }
    std::map<QString, QByteArray> all;
    for (auto& e : entries) all[e.name] = std::move(e.data);
    const auto manifestIt = all.find(kManifest);
    if (manifestIt == all.end())
    {
        p.errorText = QStringLiteral("This is not a LumiViz package (no manifest).");
        return g;
    }
    const QJsonObject manifest = QJsonDocument::fromJson(manifestIt->second).object();
    p.appVersion = manifest.value(QStringLiteral("appVersion")).toString();
    p.exported = QDateTime::fromString(manifest.value(QStringLiteral("exported")).toString(), Qt::ISODate);
    const int version = manifest.value(QStringLiteral("version")).toInt();
    if (manifest.value(QStringLiteral("format")).toString() != QLatin1String(ds::kFormat))
    {
        p.errorText = QStringLiteral("This is not a LumiViz package.");
        return g;
    }
    if (version > kPackageVersion)
    {
        p.errorText = QStringLiteral("This package was made with a newer LumiViz (%1). Update LumiViz to import it.")
                       .arg(p.appVersion.isEmpty() ? QStringLiteral("?") : p.appVersion);
        return g;
    }
    const QJsonObject package = manifest.value(QStringLiteral("package")).toObject();
    if (version < kPackageVersion || package.isEmpty())
    {
        p.errorText = QStringLiteral("This is a backup of user data, not a package. Use Settings → User data → Import....");
        return g;
    }
    const std::optional<Art> art = kindFromText(package.value(QStringLiteral("type")).toString());
    if (!art)
    {
        p.errorText = QStringLiteral("This package holds something this LumiViz doesn't know.");
        return g;
    }
    p.art = *art;
    p.title = package.value(QStringLiteral("title")).toString();
    p.name = package.value(QStringLiteral("name")).toString();
    p.mainPath = package.value(QStringLiteral("main")).toString();

    const auto take = [&](PackageFile d) -> bool {
        const auto it = all.find(d.filePath);
        if (it == all.end() || !pathFits(d.art, d.filePath, d.name) || g.data.count(d.filePath)) return false;
        d.size = it->second.size();
        g.data[d.filePath] = it->second;
        p.files.push_back(std::move(d));
        return true;
    };

    // the main item
    if (p.art == Art::Loop)
    {
        const QString fileName = p.mainPath.mid(8);  // to `package/`
        if (!p.mainPath.startsWith(QStringLiteral("package/")) || fileName.isEmpty() ||
            fileName.contains(QLatin1Char('/')) || fileName.contains(QLatin1Char('\\')) ||
            extensionOf(fileName) != artText(Art::Loop) || !all.count(p.mainPath))
        {
            p.errorText = QStringLiteral("The package is damaged (main file).");
            return g;
        }
        g.data[p.mainPath] = all[p.mainPath];
    }
    else
    {
        PackageFile mainEntry;
        mainEntry.art = p.art;
        mainEntry.filePath = p.mainPath;
        mainEntry.name = p.name;
        mainEntry.mainItem = true;
        if (!take(mainEntry))
        {
            p.errorText = QStringLiteral("The package is damaged (main file).");
            return g;
        }
    }
    for (const QJsonValue& value : package.value(QStringLiteral("files")).toArray())
    {
        const QJsonObject o = value.toObject();
        const std::optional<Art> a = kindFromText(o.value(QStringLiteral("type")).toString());
        PackageFile d;
        d.art = a.value_or(Art::Loop);
        d.filePath = o.value(QStringLiteral("path")).toString();
        d.name = o.value(QStringLiteral("name")).toString();
        d.ownAtSender = o.value(QStringLiteral("origin")).toString() != QStringLiteral("elsewhere");
        for (const QJsonValue& v : o.value(QStringLiteral("namedBy")).toArray()) d.namedBy << v.toString();
        if (!a || *a == Art::Loop || !take(d))
        {
            p.errorText = QStringLiteral("The package is damaged (%1).").arg(d.filePath);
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
            if (findingOfRef(n.art, n.text, {}) != Finding::Bundled) p.bundledMissingHere.push_back(n);
        }
    }
    for (const QJsonValue& value : package.value(QStringLiteral("missing")).toArray())
    {
        const QJsonObject o = value.toObject();
        p.missing.push_back({kindFromText(o.value(QStringLiteral("type")).toString()).value_or(Art::Sample),
                           o.value(QStringLiteral("reference")).toString(),
                           o.value(QStringLiteral("namedBy")).toString()});
    }
    // Waveforms of frozen clips (stage 30i): only for a loop, only under `frozen/<fingerprint>.wav`
    if (p.art == Art::Loop)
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
                p.errorText = QStringLiteral("The package is damaged (%1).").arg(filePath);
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
        const QString own = ownPresent(d.art, d.name, extensionOf(d.filePath));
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
using Renaming = std::map<Art, std::map<QString, QString>>;

QString newName(const Renaming& um, Art art, const QString& ref)
{
    if (!ref.startsWith(kOwn)) return ref;
    const auto a = um.find(art);
    if (a == um.end()) return ref;
    const auto it = a->second.find(ref.mid(kOwn.size()));
    return it == a->second.end() ? ref : kOwn + it->second;
}

void renameRefs(lp::Instrument& instrument, const Renaming& um)
{
    for (lp::Schicht& s : instrument.schichten)
    {
        s.sample = newName(um, Art::Sample, s.sample);
        s.form = newName(um, Art::Contour, s.form);
    }
}

void renameRefs(lp::DrumKit& kit, const Renaming& um)
{
    for (lp::KitKlang& k : kit.klaenge)
    {
        k.instrument = newName(um, Art::Instrument, k.instrument);
        k.klang = newName(um, Art::Sample, k.klang);
    }
}

void renameRefs(lp::Loop& loop, const Renaming& um)
{
    for (lp::Muster& m : loop.muster)
    {
        m.instrument = newName(um, Art::Instrument, m.instrument);
        m.kit = newName(um, Art::Kit, m.kit);
        for (lp::Spur& s : m.spuren)
        {
            s.instrument = newName(um, Art::Instrument, s.instrument);
            s.klang = newName(um, Art::Sample, s.klang);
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
bool write(Art art, const QByteArray& data, const QString& filePath, const Renaming& um)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    const QJsonObject json = QJsonDocument::fromJson(data).object();
    switch (art)
    {
        case Art::Instrument:
        {
            lp::Instrument instrument;
            if (!lp::ausJson(json, instrument)) return false;
            renameRefs(instrument, um);
            return lp::speichereInstrument(instrument, filePath);
        }
        case Art::Kit:
        {
            lp::DrumKit kit;
            if (!lp::ausJson(json, kit)) return false;
            renameRefs(kit, um);
            return lp::speichereKit(filePath, kit);
        }
        case Art::Loop:
        {
            lp::Loop loop;
            if (!lp::ausJson(json, loop)) return false;
            renameRefs(loop, um);
            return lp::speichereLoop(loop, filePath);
        }
        case Art::Contour:
        {
            sh::Drawing drawing;
            if (!sh::fromJson(json, drawing)) return false;
            return sh::saveDrawing(drawing, filePath);
        }
        case Art::Sample: return writeRaw(filePath, data);
        case Art::Chord:
        {
            lp::Akkord chord;
            if (!lp::ausJson(json, chord)) return false;
            return lp::speichereAkkord(filePath, chord);
        }
        case Art::Pattern:
        case Art::Clip:
        case Art::Lane:
        {
            lp::Loop part;
            if (!lp::austauschAusText(data, *exchangeKind(art), part)) return false;
            renameRefs(part, um);
            return lp::speichereAustausch(*exchangeKind(art), part, filePath);
        }
    }
    return false;
}

/// The waveforms according to FP3 a: per clip with a marker of the loop just written the fingerprint
/// at the receiver; only what equals one of them is stored.
void placeWaveforms(const ReadResult& g, const PackageSelection& choice, PackageResult& result)
{
    lp::Loop loop;
    if (choice.rate <= 0 || !lp::ladeLoop(choice.target, loop)) return;
    loop.richte();
    const lp::InstrumentVon strings = lp::instrumentAuskunft();
    for (std::size_t k = 0; k < loop.kanaele.size(); ++k)
        for (const lp::LoopClip& clip : loop.kanaele[k].clips)
        {
            if (clip.frozen.isEmpty()) continue;
            ++result.frozenClips;
            const lp::ClipOrt place{static_cast<int>(k), clip.startTakt};
            const auto fitting = g.frozen.find(lp::clipAbdruck(loop, place, choice.rate, strings));
            if (fitting != g.frozen.end() &&
                lp::legeFrozenDaten(fitting->first, fitting->second, choice.rate) == lp::FrozenAblage::Gelegt)
                ++result.frozenPlaced;
            if (lp::frozenZustand(loop, place, choice.rate, strings) == lp::FrozenZustand::Frozen) ++result.frozenReady;
        }
}

}  // namespace

std::optional<Art> kindFromText(const QString& text)
{
    for (const Art art : {Art::Instrument, Art::Kit, Art::Loop, Art::Contour, Art::Sample, Art::Chord, Art::Pattern,
                          Art::Clip, Art::Lane})
        if (artText(art) == text) return art;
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
        if (d.art == file.art) inPackage.insert(d.name);
    for (int number = 2;; ++number)
    {
        const QString name = file.name.left(60) + QLatin1Char('_') + QString::number(number);
        if (!inPackage.contains(name) && ownPresent(file.art, name, extensionOf(file.filePath)).isEmpty()) return name;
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
        result.errorText = QStringLiteral("Choose where the %1 goes.").arg(QStringLiteral("loop"));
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
    Renaming um;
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
                    um[d.art][d.name] = name;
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
        const QString filePath = ownPath(d.art, a.name, extensionOf(d.filePath));
        if (d.mainItem) result.mainFile = a.write ? filePath : d.ownFile;
        if (!a.write) continue;
        if (filePath.isEmpty())
        {
            result.errorText = QStringLiteral("There is no folder for your %1.").arg(areaFolder(d.art));
            return result;
        }
        // Replace mine for a sample under a different extension: the own one goes
        if (a.replace && !d.ownFile.isEmpty() &&
            QFileInfo(d.ownFile).absoluteFilePath() != QFileInfo(filePath).absoluteFilePath())
            QFile::remove(d.ownFile);
        if (!write(d.art, g.data.at(d.filePath), filePath, um))
        {
            result.errorText = QStringLiteral("Can't write %1").arg(filePath);
            return result;
        }
        if (d.art == Art::Sample) lp::vergissSampleDaten(kOwn + a.name);
    }
    if (p.needsTarget())
    {
        if (!write(p.art, g.data.at(p.mainPath), choice.target, um))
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
