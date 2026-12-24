/**
 * @file Sammler.cpp
 * @brief Publish, Stufe P-A: was ein Ding nennt (Publish_Konzept.md §2a, §3)
 */
#include "package/Collector.hpp"

#include "loop/Akkord.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "shape/Contour.hpp"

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

/// Was eine Nennung ist, nachdem sie aufgeloest wurde.
struct Resolution
{
    enum Was
    {
        Nothing,         ///< leer oder ein gerechneter Ton — zaehlt nicht
        Bundled,
        File,          ///< eigen oder an freiem Ort: `pfad`
        Missing,
    } was = Nothing;
    QString filePath;
};

QString absolut(const QString& filePath, const QString& basis)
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
    if (ref.isEmpty() || lp::istTon(ref)) return {};
    if (lp::istMitgelieferterKlang(ref))
        return {QFileInfo(lp::klangDatei(ref)).isFile() ? Resolution::Bundled : Resolution::Missing, {}};
    if (ref.startsWith(kOwn)) return asFile(lp::eigeneSampleDatei(ref.mid(kOwn.size())));
    return asFile(absolut(ref, basis));
}

Resolution resolveInstrument(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (ref.startsWith(kOwn)) return asFile(lp::eigeneDatei(ref.mid(kOwn.size())));
    if (lp::istInstrumentDatei(ref)) return asFile(absolut(ref, basis));
    return lp::findeInstrument(ref) != nullptr ? Resolution{Resolution::Bundled, {}}
                                                   : Resolution{Resolution::Missing, {}};
}

Resolution resolveContour(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (sh::isOwnDrawing(ref)) return asFile(sh::ownContourFile(ref.mid(kOwn.size())));
    if (sh::isContourFile(ref)) return asFile(absolut(ref, basis));
    const auto& all = sh::drawings();
    const bool da = std::any_of(all.begin(), all.end(), [&ref](const sh::Drawing& z) { return z.name == ref; });
    return {da ? Resolution::Bundled : Resolution::Missing, {}};
}

Resolution resolveKit(const QString& ref, const QString& basis)
{
    if (ref.isEmpty()) return {};
    if (ref.startsWith(kOwn)) return asFile(lp::eigeneKitDatei(ref.mid(kOwn.size())));
    if (ref.endsWith(QLatin1String(lp::kKitDateiEndung), Qt::CaseInsensitive) || QFileInfo(ref).isAbsolute())
        return asFile(absolut(ref, basis));
    const auto& all = lp::mitgelieferteKits();
    const bool da = std::any_of(all.begin(), all.end(), [&ref](const lp::DrumKit& k) { return k.name == ref; });
    return {da ? Resolution::Bundled : Resolution::Missing, {}};
}

/// Der Ordner der eigenen Dateien einer Art.
QString ownFolder(Art art)
{
    switch (art)
    {
        case Art::Instrument: return lp::eigenerInstrumentOrdner();
        case Art::Kit: return lp::eigenerKitOrdner();
        case Art::Contour: return sh::ownContourFolder();
        case Art::Sample: return lp::eigenerSampleOrdner();
        case Art::Chord: return lp::eigenerAkkordOrdner();
        case Art::Pattern:
        case Art::Clip:
        case Art::Lane: return lp::eigenerAustauschOrdner(*exchangeKind(art));
        case Art::Loop: break;
    }
    return {};
}

/// Liegt die Datei im Ordner der eigenen ihrer Art und traegt einen eigenen
/// Namen, ist sie eigen — auch wenn sie als Pfad genannt wurde (von Claude
/// gesetzt, Publish_Konzept.md §6). Zurueck: der Name; leer = freier Ort.
QString ownNameOf(Art art, const QString& file)
{
    const QString folder = ownFolder(art);
    if (folder.isEmpty()) return {};
    const QFileInfo info(file);
    if (QDir::cleanPath(info.absolutePath()).compare(QDir::cleanPath(QDir(folder).absolutePath()),
                                                     Qt::CaseInsensitive) != 0)
        return {};
    const QString name = info.completeBaseName();
    return lp::istEigenerName(name) ? name : QString();
}

QString defaultName(Art art)
{
    switch (art)
    {
        case Art::Instrument: return QStringLiteral("instrument");
        case Art::Kit: return QStringLiteral("kit");
        case Art::Contour: return QStringLiteral("shape");
        case Art::Sample: return QStringLiteral("sample");
        case Art::Chord: return QStringLiteral("chord");
        case Art::Pattern: return QStringLiteral("pattern");
        case Art::Clip: return QStringLiteral("clip");
        case Art::Lane: return QStringLiteral("track");
        case Art::Loop: return QStringLiteral("loop");
    }
    return QStringLiteral("file");
}

/// Ein Schluessel, der eine Datei einmal zaehlt, auch unter zwei Schreibweisen.
QString keyOf(const QString& file)
{
    const QString canonical = QFileInfo(file).canonicalFilePath();
    return (canonical.isEmpty() ? QDir::cleanPath(file) : canonical).toLower();
}

class Collector
{
public:
    FoundItem foundItem;

    void takeMainItem(Art art, const QString& file)
    {
        foundItem.art = art;
        foundItem.mainFile = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
        m_seen.insert(keyOf(foundItem.mainFile));
        foundItem.title = openFile(art, foundItem.mainFile);
        if (!foundItem.ok) return;
        if (art != Art::Loop)
        {
            foundItem.mainName = ownNameOf(art, foundItem.mainFile);
            if (foundItem.mainName.isEmpty()) foundItem.mainName = nameFromFile(art, foundItem.mainFile);
            m_taken[art].insert(foundItem.mainName);
        }
        while (!m_pending.empty())
        {
            const std::size_t slot = m_pending.back();
            m_pending.pop_back();
            const Dependency z = m_raw[slot];
            (void)openFile(z.art, z.file);
        }
        assignNames();
    }

private:
    std::vector<Dependency> m_raw;
    std::vector<std::size_t> m_pending;  ///< noch nicht nach ihren Nennungen abgesucht
    std::map<QString, std::size_t> m_slot;
    QSet<QString> m_seen;
    std::map<Art, QSet<QString>> m_taken;
    std::vector<Ref> m_bundled;
    QString m_from;  ///< der Titel dessen, was gerade abgesucht wird

    static QString nameFromFile(Art art, const QString& file)
    {
        QString name = lp::eigenerName(QFileInfo(file).completeBaseName());
        return name.isEmpty() ? defaultName(art) : name;
    }

    /// Liest die Datei und besucht ihre Nennungen. Zurueck: ihr Titel.
    QString openFile(Art art, const QString& file)
    {
        const QString basis = QFileInfo(file).absolutePath();
        const QString fileName = QFileInfo(file).completeBaseName();
        switch (art)
        {
            case Art::Instrument:
            {
                lp::Instrument instrument;
                if (!lp::ladeInstrument(file, instrument)) return failure(file);
                m_from = instrument.titel.isEmpty() ? fileName : instrument.titel;
                for (const lp::Schicht& layer : instrument.schichten)
                {
                    if (layer.schwingung == lp::Schwingung::Sample)
                        visit(Art::Sample, layer.sample, basis);
                    else if (layer.schwingung == lp::Schwingung::Form)
                        visit(Art::Contour, layer.form, basis);
                }
                return m_from;
            }
            case Art::Kit:
            {
                lp::DrumKit kit;
                if (!lp::ladeKit(file, kit)) return failure(file);
                m_from = kit.titel.isEmpty() ? fileName : kit.titel;
                for (const lp::KitKlang& sound : kit.klaenge)
                {
                    // was spielt: das Instrument, sonst der Klang (KitKlang::klang bleibt stehen)
                    if (!sound.instrument.isEmpty())
                        visit(Art::Instrument, sound.instrument, basis);
                    else
                        visit(Art::Sample, sound.klang, basis);
                }
                return m_from;
            }
            case Art::Loop:
            {
                lp::Loop loop;
                if (!lp::ladeLoop(file, loop)) return failure(file);
                m_from = fileName;
                visitPatterns(loop, basis);
                return m_from;
            }
            case Art::Pattern:
            case Art::Clip:
            case Art::Lane:
            {
                // ein kleiner Loop (Stufe 33): er nennt, was seine Muster nennen
                lp::Loop part;
                if (!lp::ladeAustausch(file, *exchangeKind(art), part)) return failure(file);
                m_from = fileName;
                visitPatterns(part, basis);
                return m_from;
            }
            case Art::Contour:
            {
                sh::Drawing drawing;
                if (!sh::loadDrawing(file, drawing)) return failure(file);
                // eine Zeichnung nennt nichts — der Name der Vorlage ist nur zur Anzeige
                return drawing.title.isEmpty() ? fileName : drawing.title;
            }
            case Art::Sample:
                if (!QFileInfo(file).isFile()) return failure(file);
                return fileName;
            case Art::Chord:
            {
                lp::Akkord chord;
                if (!lp::ladeAkkord(file, chord)) return failure(file);
                return chord.titel;  // ein Akkord nennt nichts
            }
        }
        return {};
    }

    /// Was die Muster eines Loops nennen: Instrument, Kit, je Spur Instrument oder Sample;
    /// ein Wave-Muster seine Datei als Sample (Stufe 15e, WV2 a) und was seine Herkunft nennt.
    void visitPatterns(const lp::Loop& loop, const QString& basis)
    {
        for (const lp::Muster& pattern : loop.muster)
        {
            if (pattern.art == lp::MusterArt::Wave)
            {
                visit(Art::Sample, pattern.wave.datei, basis);
                if (!pattern.wave.herkunft.leer()) visitPatterns(pattern.wave.herkunft.clip(), basis);
                continue;
            }
            if (pattern.art == lp::MusterArt::Instrument)
            {
                visit(Art::Instrument, pattern.instrument, basis);
                continue;
            }
            visit(Art::Kit, pattern.kit, basis);
            for (const lp::Spur& lane : pattern.spuren)
            {
                if (!lane.instrument.isEmpty())
                    visit(Art::Instrument, lane.instrument, basis);
                else
                    visit(Art::Sample, lane.klang, basis);
            }
        }
    }

    /// Die Hauptdatei laesst sich nicht lesen: kein Fund. Eine Zugehoerige, die
    /// sich nicht lesen laesst, geht trotzdem mit — nur ohne ihre Nennungen.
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

    void visit(Art art, const QString& ref, const QString& basis)
    {
        Resolution a;
        switch (art)
        {
            case Art::Instrument: a = resolveInstrument(ref, basis); break;
            case Art::Kit: a = resolveKit(ref, basis); break;
            case Art::Contour: a = resolveContour(ref, basis); break;
            case Art::Sample: a = resolveSample(ref, basis); break;
            case Art::Chord:  // wird nicht genannt, ebenso die folgenden
            case Art::Pattern:
            case Art::Clip:
            case Art::Lane:
            case Art::Loop: break;
        }
        switch (a.was)
        {
            case Resolution::Nothing: return;
            case Resolution::Bundled:
                if (std::find(m_bundled.begin(), m_bundled.end(), Ref{art, ref}) == m_bundled.end())
                    m_bundled.push_back({art, ref});
                return;
            case Resolution::Missing:
            {
                const MissingItem missingEntry{art, ref, m_from};
                if (std::find(foundItem.missing.begin(), foundItem.missing.end(), missingEntry) == foundItem.missing.end())
                    foundItem.missing.push_back(missingEntry);
                return;
            }
            case Resolution::File: break;
        }
        const QString key = keyOf(a.filePath);
        if (m_seen.contains(key) && !m_slot.count(key)) return;  // die Hauptdatei selbst
        auto it = m_slot.find(key);
        if (it == m_slot.end())
        {
            Dependency z;
            z.art = art;
            z.file = QDir::cleanPath(QFileInfo(a.filePath).absoluteFilePath());
            const QString ownName = ownNameOf(art, z.file);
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

    /// Eigene behalten ihren Namen; eine Datei an freiem Ort bekommt einen aus
    /// dem Dateinamen, der in ihrer Art noch frei ist (`<name>_2`).
    void assignNames()
    {
        for (const Dependency& z : m_raw)
            if (z.origin == Origin::Own) m_taken[z.art].insert(z.name);
        for (Dependency& z : m_raw)
        {
            if (z.origin == Origin::Own) continue;
            const QString reason = nameFromFile(z.art, z.file);
            QString name = reason;
            for (int number = 2; m_taken[z.art].contains(name); ++number)
                name = reason.left(60) + QLatin1Char('_') + QString::number(number);
            m_taken[z.art].insert(name);
            z.name = name;
        }
        foundItem.dependencies = m_raw;
        std::stable_sort(foundItem.dependencies.begin(), foundItem.dependencies.end(), [](const Dependency& a, const Dependency& b) {
            if (a.art != b.art) return static_cast<int>(a.art) < static_cast<int>(b.art);
            return a.name < b.name;
        });
        foundItem.bundled = m_bundled;
        std::sort(foundItem.bundled.begin(), foundItem.bundled.end(),
                  [](const Ref& a, const Ref& b) { return a.text < b.text; });
    }
};

}  // namespace

QString artText(Art art)
{
    switch (art)
    {
        case Art::Instrument: return QStringLiteral("lvinst");
        case Art::Kit: return QStringLiteral("lvkit");
        case Art::Loop: return QStringLiteral("lvloop");
        case Art::Contour: return QStringLiteral("lvcontour");
        case Art::Sample: return QStringLiteral("sample");
        case Art::Chord: return QStringLiteral("lvchord");
        case Art::Pattern: return QStringLiteral("lvpattern");
        case Art::Clip: return QStringLiteral("lvclip");
        case Art::Lane: return QStringLiteral("lvtrack");
    }
    return {};
}

std::optional<lp::AustauschArt> exchangeKind(Art art)
{
    switch (art)
    {
        case Art::Pattern: return lp::AustauschArt::Muster;
        case Art::Clip: return lp::AustauschArt::Clip;
        case Art::Lane: return lp::AustauschArt::Spur;
        default: break;
    }
    return std::nullopt;
}

std::optional<Art> kindOfFile(const QString& file)
{
    const QString extension = QFileInfo(file).suffix().toLower();
    if (extension == QLatin1String("lvpattern")) return Art::Pattern;
    if (extension == QLatin1String("lvclip")) return Art::Clip;
    if (extension == QLatin1String("lvtrack")) return Art::Lane;
    if (extension == QLatin1String("lvinst")) return Art::Instrument;
    if (extension == QLatin1String("lvkit")) return Art::Kit;
    if (extension == QLatin1String("lvloop")) return Art::Loop;
    if (extension == QLatin1String("lvcontour")) return Art::Contour;
    if (extension == QLatin1String("lvchord")) return Art::Chord;
    if (lp::sampleEndungen().contains(extension)) return Art::Sample;
    return std::nullopt;
}

const Dependency* FoundItem::find(Art wanted, const QString& name) const
{
    for (const Dependency& z : dependencies)
        if (z.art == wanted && z.name == name) return &z;
    return nullptr;
}

Finding findingOfRef(Art art, const QString& ref, const QString& basis, QString* file)
{
    Resolution a;
    switch (art)
    {
        case Art::Instrument: a = resolveInstrument(ref, basis); break;
        case Art::Kit: a = resolveKit(ref, basis); break;
        case Art::Contour: a = resolveContour(ref, basis); break;
        case Art::Sample: a = resolveSample(ref, basis); break;
        case Art::Chord:
        case Art::Pattern:
        case Art::Clip:
        case Art::Lane:
        case Art::Loop: break;
    }
    if (file != nullptr) *file = a.was == Resolution::File ? a.filePath : QString();
    switch (a.was)
    {
        case Resolution::Nothing: return Finding::Nothing;
        case Resolution::Bundled: return Finding::Bundled;
        case Resolution::File: return Finding::File;
        case Resolution::Missing: break;
    }
    return Finding::Missing;
}

QString fileOfRef(Art art, const QString& ref, const QString& basis)
{
    QString file;
    return findingOfRef(art, ref, basis, &file) == Finding::File ? file : QString();
}

QString fileKey(const QString& file)
{
    return keyOf(file);
}

FoundItem collect(const QString& file)
{
    Collector collector;
    const std::optional<Art> art = kindOfFile(file);
    if (!art)
    {
        collector.foundItem.errorText = QStringLiteral("Not a file LumiViz can publish: %1").arg(file);
        return collector.foundItem;
    }
    collector.foundItem.ok = true;
    collector.takeMainItem(*art, file);
    return collector.foundItem;
}

}  // namespace lumi::paket
