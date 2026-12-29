/**
 * @file Collector.cpp
 * @brief Publish, stage P-A: what an item refers to (Publish_Konzept.md §2a, §3)
 */
#include "package/Collector.hpp"

#include "loop/Chord.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "shape/Contour.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSet>

#include <algorithm>
#include <map>

namespace lumi::package
{

namespace
{

namespace lp = lumi::loop;
namespace sh = lumi::shape;

const QString kOwn = QStringLiteral("user:");

/// What a reference is after it has been resolved.
struct Resolution
{
    enum What
    {
        Nothing,         ///< empty or a computed tone — does not count
        Bundled,
        File,          ///< own or in a free place: `filePath`
        Missing,
    } what = Nothing;
    QString filePath;
};

QString absolute(const QString& filePath, const QString& basis)
{
    const QFileInfo info(filePath);
    if (info.isAbsolute() || basis.isEmpty()) return QDir::cleanPath(info.absoluteFilePath());
    return QDir::cleanPath(QDir(basis).absoluteFilePath(filePath));
}

Resolution asFile(const QString& filePath)
{
    if (filePath.isEmpty() || !QFileInfo(filePath).isFile()) return {Resolution::Missing, {}};
    return {Resolution::File, filePath};
}

Resolution resolveSample(const QString& ref, const QString& basis)
{
    if (ref.isEmpty() || lp::isTone(ref)) return {};
    if (lp::isBundledSound(ref))
        return {QFileInfo(lp::soundFile(ref)).isFile() ? Resolution::Bundled : Resolution::Missing, {}};
    if (ref.startsWith(kOwn)) return asFile(lp::ownSampleFile(ref.mid(kOwn.size())));
    return asFile(absolute(ref, basis));
}

Resolution resolveInstrument(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (ref.startsWith(kOwn)) return asFile(lp::ownFile(ref.mid(kOwn.size())));
    if (lp::isInstrumentFile(ref)) return asFile(absolute(ref, basis));
    if (lp::isLocalInstrument(ref)) return {Resolution::Missing, {}};  // 36-10d: the receiver has none and must not get it
    return lp::findInstrument(ref) != nullptr ? Resolution{Resolution::Bundled, {}}
                                                   : Resolution{Resolution::Missing, {}};
}

Resolution resolveContour(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (sh::isOwnDrawing(ref)) return asFile(sh::ownContourFile(ref.mid(kOwn.size())));
    if (sh::isContourFile(ref)) return asFile(absolute(ref, basis));
    const auto& all = sh::drawings();
    const bool present = std::any_of(all.begin(), all.end(), [&ref](const sh::Drawing& z) { return z.name == ref; });
    return {present ? Resolution::Bundled : Resolution::Missing, {}};
}

Resolution resolveKit(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (ref.startsWith(kOwn)) return asFile(lp::ownKitFile(ref.mid(kOwn.size())));
    if (ref.endsWith(QLatin1String(lp::kKitFileExtension), Qt::CaseInsensitive) || QFileInfo(ref).isAbsolute())
        return asFile(absolute(ref, basis));
    const auto& all = lp::bundledKits();
    const bool present = std::any_of(all.begin(), all.end(), [&ref](const lp::DrumKit& k) { return k.name == ref; });
    return {present ? Resolution::Bundled : Resolution::Missing, {}};
}

/// The folder of the own files of a kind.
QString ownFolder(Kind kind)
{
    switch (kind)
    {
        case Kind::Instrument: return lp::ownInstrumentFolder();
        case Kind::Kit: return lp::ownKitFolder();
        case Kind::Contour: return sh::ownContourFolder();
        case Kind::Sample: return lp::ownSampleFolder();
        case Kind::Chord: return lp::ownChordFolder();
        case Kind::Pattern:
        case Kind::Clip:
        case Kind::Lane: return lp::ownExchangeFolder(*exchangeKind(kind));
        case Kind::Loop: break;
    }
    return {};
}

/// If the file is in the folder of the own ones of its kind and carries an own
/// name, it is an own one — even if it was referred to as a path (set by
/// Claude, Publish_Konzept.md §6). Returns the name; empty = free place.
QString ownNameOf(Kind kind, const QString& file)
{
    const QString folder = ownFolder(kind);
    if (folder.isEmpty()) return {};
    const QFileInfo info(file);
    if (QDir::cleanPath(info.absolutePath()).compare(QDir::cleanPath(QDir(folder).absolutePath()),
                                                     Qt::CaseInsensitive) != 0)
        return {};
    const QString name = info.completeBaseName();
    return lp::isOwnName(name) ? name : QString();
}

QString defaultName(Kind kind)
{
    switch (kind)
    {
        case Kind::Instrument: return QStringLiteral("instrument");
        case Kind::Kit: return QStringLiteral("kit");
        case Kind::Contour: return QStringLiteral("shape");
        case Kind::Sample: return QStringLiteral("sample");
        case Kind::Chord: return QStringLiteral("chord");
        case Kind::Pattern: return QStringLiteral("pattern");
        case Kind::Clip: return QStringLiteral("clip");
        case Kind::Lane: return QStringLiteral("track");
        case Kind::Loop: return QStringLiteral("loop");
    }
    return QStringLiteral("file");
}

/// A key that counts a file once, even under two spellings.
QString keyOf(const QString& file)
{
    const QString canonical = QFileInfo(file).canonicalFilePath();
    return (canonical.isEmpty() ? QDir::cleanPath(file) : canonical).toLower();
}

class Collector
{
public:
    FoundItem foundItem;

    void takeMainItem(Kind kind, const QString& file)
    {
        foundItem.kind = kind;
        foundItem.mainFile = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
        m_seen.insert(keyOf(foundItem.mainFile));
        foundItem.title = openFile(kind, foundItem.mainFile);
        if (!foundItem.ok) return;
        if (kind != Kind::Loop)
        {
            foundItem.mainName = ownNameOf(kind, foundItem.mainFile);
            if (foundItem.mainName.isEmpty()) foundItem.mainName = nameFromFile(kind, foundItem.mainFile);
            m_taken[kind].insert(foundItem.mainName);
        }
        while (!m_pending.empty())
        {
            const std::size_t slot = m_pending.back();
            m_pending.pop_back();
            const Dependency z = m_raw[slot];
            (void)openFile(z.kind, z.file);
        }
        assignNames();
    }

private:
    std::vector<Dependency> m_raw;
    std::vector<std::size_t> m_pending;  ///< not yet searched for its references
    std::map<QString, std::size_t> m_slot;
    QSet<QString> m_seen;
    std::map<Kind, QSet<QString>> m_taken;
    std::vector<Ref> m_bundled;
    QString m_from;  ///< the title of what is currently being searched

    static QString nameFromFile(Kind kind, const QString& file)
    {
        QString name = lp::ownName(QFileInfo(file).completeBaseName());
        return name.isEmpty() ? defaultName(kind) : name;
    }

    /// Reads the file and visits its references. Returns its title.
    QString openFile(Kind kind, const QString& file)
    {
        const QString basis = QFileInfo(file).absolutePath();
        const QString fileName = QFileInfo(file).completeBaseName();
        switch (kind)
        {
            case Kind::Instrument:
            {
                lp::Instrument instrument;
                if (!lp::loadInstrument(file, instrument)) return failure(file);
                m_from = instrument.title.isEmpty() ? fileName : instrument.title;
                for (const lp::Layer& layer : instrument.layers)
                {
                    if (layer.oscillation == lp::Oscillation::Sample)
                        visit(Kind::Sample, layer.sample, basis);
                    else if (layer.oscillation == lp::Oscillation::Shape)
                        visit(Kind::Contour, layer.shape, basis);
                }
                return m_from;
            }
            case Kind::Kit:
            {
                lp::DrumKit kit;
                if (!lp::loadKit(file, kit)) return failure(file);
                m_from = kit.title.isEmpty() ? fileName : kit.title;
                for (const lp::KitSound& sound : kit.sounds)
                {
                    // what plays: the instrument, otherwise the sound (KitSound::sound stays as it is)
                    if (!sound.instrument.isEmpty())
                        visit(Kind::Instrument, sound.instrument, basis);
                    else
                        visit(Kind::Sample, sound.sound, basis);
                }
                return m_from;
            }
            case Kind::Loop:
            {
                lp::Loop loop;
                if (!lp::loadLoop(file, loop)) return failure(file);
                m_from = fileName;
                visitPatterns(loop, basis);
                return m_from;
            }
            case Kind::Pattern:
            case Kind::Clip:
            case Kind::Lane:
            {
                // a small loop (stage 33): it refers to what its patterns refer to
                lp::Loop part;
                if (!lp::loadExchange(file, *exchangeKind(kind), part)) return failure(file);
                m_from = fileName;
                visitPatterns(part, basis);
                return m_from;
            }
            case Kind::Contour:
            {
                sh::Drawing drawing;
                if (!sh::loadDrawing(file, drawing)) return failure(file);
                // a drawing refers to nothing — the name of the template is only for display
                return drawing.title.isEmpty() ? fileName : drawing.title;
            }
            case Kind::Sample:
                if (!QFileInfo(file).isFile()) return failure(file);
                return fileName;
            case Kind::Chord:
            {
                lp::Chord chord;
                if (!lp::loadChord(file, chord)) return failure(file);
                return chord.title;  // a chord refers to nothing
            }
        }
        return {};
    }

    /// What the patterns of a loop refer to: instrument, kit, per track instrument or sample;
    /// a wave pattern its file as a sample (stage 15e, WV2 a) and what its origin refers to.
    void visitPatterns(const lp::Loop& loop, const QString& basis)
    {
        for (const lp::Pattern& pattern : loop.pattern)
        {
            if (pattern.kind == lp::PatternKind::Wave)
            {
                visit(Kind::Sample, pattern.wave.file, basis);
                if (!pattern.wave.origin.empty()) visitPatterns(pattern.wave.origin.clip(), basis);
                continue;
            }
            if (pattern.kind == lp::PatternKind::Instrument)
            {
                visit(Kind::Instrument, pattern.instrument, basis);
                continue;
            }
            visit(Kind::Kit, pattern.kit, basis);
            for (const lp::Track& lane : pattern.lanes)
            {
                if (!lane.instrument.isEmpty())
                    visit(Kind::Instrument, lane.instrument, basis);
                else
                    visit(Kind::Sample, lane.sound, basis);
            }
        }
    }

    /// The main file cannot be read: no found item. A dependency that
    /// cannot be read goes along anyway — only without its references.
    QString failure(const QString& file)
    {
        if (foundItem.mainFile == file)
        {
            foundItem.ok = false;
            foundItem.errorText = QFileInfo(file).isFile() ? QStringLiteral("Can't read %1").arg(file)
                                                    : QStringLiteral("File not found: %1").arg(file);
        }
        return QFileInfo(file).completeBaseName();
    }

    void visit(Kind kind, const QString& ref, const QString& basis)
    {
        Resolution a;
        switch (kind)
        {
            case Kind::Instrument: a = resolveInstrument(ref, basis); break;
            case Kind::Kit: a = resolveKit(ref, basis); break;
            case Kind::Contour: a = resolveContour(ref, basis); break;
            case Kind::Sample: a = resolveSample(ref, basis); break;
            case Kind::Chord:  // is not referred to, and neither are the following ones
            case Kind::Pattern:
            case Kind::Clip:
            case Kind::Lane:
            case Kind::Loop: break;
        }
        switch (a.what)
        {
            case Resolution::Nothing: return;
            case Resolution::Bundled:
                if (std::find(m_bundled.begin(), m_bundled.end(), Ref{kind, ref}) == m_bundled.end())
                    m_bundled.push_back({kind, ref});
                return;
            case Resolution::Missing:
            {
                const MissingItem missingEntry{kind, ref, m_from};
                if (std::find(foundItem.missing.begin(), foundItem.missing.end(), missingEntry) == foundItem.missing.end())
                    foundItem.missing.push_back(missingEntry);
                return;
            }
            case Resolution::File: break;
        }
        const QString key = keyOf(a.filePath);
        if (m_seen.contains(key) && !m_slot.count(key)) return;  // the main file itself
        auto it = m_slot.find(key);
        if (it == m_slot.end())
        {
            Dependency z;
            z.kind = kind;
            z.file = QDir::cleanPath(QFileInfo(a.filePath).absoluteFilePath());
            const QString ownName = ownNameOf(kind, z.file);
            z.origin = ownName.isEmpty() ? Origin::FreePlace : Origin::Own;
            z.name = ownName;
            m_raw.push_back(z);
            it = m_slot.emplace(key, m_raw.size() - 1).first;
            m_seen.insert(key);
            m_pending.push_back(m_raw.size() - 1);
        }
        Dependency& z = m_raw[it->second];
        if (!z.refs.contains(ref)) z.refs << ref;
        if (!m_from.isEmpty() && !z.namedBy.contains(m_from)) z.namedBy << m_from;
    }

    /// Own ones keep their name; a file in a free place gets one from its
    /// file name that is still free within its kind (`<name>_2`).
    void assignNames()
    {
        for (const Dependency& z : m_raw)
            if (z.origin == Origin::Own) m_taken[z.kind].insert(z.name);
        for (Dependency& z : m_raw)
        {
            if (z.origin == Origin::Own) continue;
            const QString reason = nameFromFile(z.kind, z.file);
            QString name = reason;
            for (int number = 2; m_taken[z.kind].contains(name); ++number)
                name = reason.left(60) + QLatin1Char('_') + QString::number(number);
            m_taken[z.kind].insert(name);
            z.name = name;
        }
        foundItem.dependencies = m_raw;
        std::stable_sort(foundItem.dependencies.begin(), foundItem.dependencies.end(), [](const Dependency& a, const Dependency& b) {
            if (a.kind != b.kind) return static_cast<int>(a.kind) < static_cast<int>(b.kind);
            return a.name < b.name;
        });
        foundItem.bundled = m_bundled;
        std::sort(foundItem.bundled.begin(), foundItem.bundled.end(),
                  [](const Ref& a, const Ref& b) { return a.text < b.text; });
    }
};

}  // namespace

QString kindText(Kind kind)
{
    switch (kind)
    {
        case Kind::Instrument: return QStringLiteral("lvinst");
        case Kind::Kit: return QStringLiteral("lvkit");
        case Kind::Loop: return QStringLiteral("lvloop");
        case Kind::Contour: return QStringLiteral("lvcontour");
        case Kind::Sample: return QStringLiteral("sample");
        case Kind::Chord: return QStringLiteral("lvchord");
        case Kind::Pattern: return QStringLiteral("lvpattern");
        case Kind::Clip: return QStringLiteral("lvclip");
        case Kind::Lane: return QStringLiteral("lvtrack");
    }
    return {};
}

std::optional<lp::ExchangeKind> exchangeKind(Kind kind)
{
    switch (kind)
    {
        case Kind::Pattern: return lp::ExchangeKind::Pattern;
        case Kind::Clip: return lp::ExchangeKind::Clip;
        case Kind::Lane: return lp::ExchangeKind::Lane;
        default: break;
    }
    return std::nullopt;
}

std::optional<Kind> kindOfFile(const QString& file)
{
    const QString extension = QFileInfo(file).suffix().toLower();
    if (extension == QLatin1String("lvpattern")) return Kind::Pattern;
    if (extension == QLatin1String("lvclip")) return Kind::Clip;
    if (extension == QLatin1String("lvtrack")) return Kind::Lane;
    if (extension == QLatin1String("lvinst")) return Kind::Instrument;
    if (extension == QLatin1String("lvkit")) return Kind::Kit;
    if (extension == QLatin1String("lvloop")) return Kind::Loop;
    if (extension == QLatin1String("lvcontour")) return Kind::Contour;
    if (extension == QLatin1String("lvchord")) return Kind::Chord;
    if (lp::sampleExtensions().contains(extension)) return Kind::Sample;
    return std::nullopt;
}

const Dependency* FoundItem::find(Kind wanted, const QString& name) const
{
    for (const Dependency& z : dependencies)
        if (z.kind == wanted && z.name == name) return &z;
    return nullptr;
}

Finding findingOfRef(Kind kind, const QString& ref, const QString& basis, QString* file)
{
    Resolution a;
    switch (kind)
    {
        case Kind::Instrument: a = resolveInstrument(ref, basis); break;
        case Kind::Kit: a = resolveKit(ref, basis); break;
        case Kind::Contour: a = resolveContour(ref, basis); break;
        case Kind::Sample: a = resolveSample(ref, basis); break;
        case Kind::Chord:
        case Kind::Pattern:
        case Kind::Clip:
        case Kind::Lane:
        case Kind::Loop: break;
    }
    if (file != nullptr) *file = a.what == Resolution::File ? a.filePath : QString();
    switch (a.what)
    {
        case Resolution::Nothing: return Finding::Nothing;
        case Resolution::Bundled: return Finding::Bundled;
        case Resolution::File: return Finding::File;
        case Resolution::Missing: break;
    }
    return Finding::Missing;
}

QString fileOfRef(Kind kind, const QString& ref, const QString& basis)
{
    QString file;
    return findingOfRef(kind, ref, basis, &file) == Finding::File ? file : QString();
}

QString fileKey(const QString& file)
{
    return keyOf(file);
}

FoundItem collect(const QString& file)
{
    Collector collector;
    const std::optional<Kind> kind = kindOfFile(file);
    if (!kind)
    {
        collector.foundItem.errorText = QCoreApplication::translate("lumi::package", "Not a file LumiViz can publish: %1").arg(file);
        return collector.foundItem;
    }
    collector.foundItem.ok = true;
    collector.takeMainItem(*kind, file);
    return collector.foundItem;
}

}  // namespace lumi::package
