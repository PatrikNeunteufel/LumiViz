/**
 * @file test_LangSnapshotFiles.cpp
 * @brief V2 and V3: every file the program writes, and every identifier it
 * stores, before and after the conversion of the code to English
 * (Englische_Codebasis_Plan.md §3.2)
 *
 * V2 reads each bundled file, writes it again and keeps the SHA-256 of what was
 * written, together with the messages of the reader; presets of AVS and
 * MilkDrop are imported and written as an effect chain. The list of files comes
 * from `LUMIVIZ_LANG_FILES` (one path per line, `git ls-files asset`): files of
 * the user in the same folder do not count. V3 lists the names that stand in
 * files and settings: panels, nodes and their fields, methods of sound with
 * their values, shortcuts, tones, the keys of the settings.
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "LangSnapshot.hpp"
#include "PaketBestand.hpp"
#include "audio/Playlist.hpp"
#include "composer/FormPresets.hpp"
#include "composer/Komposition.hpp"
#include "composer/Mute.hpp"
#include "core/DataBackup.hpp"
#include "core/ZipArchive.hpp"
#include "loop/Akkord.hpp"
#include "loop/Austausch.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/Koerper.hpp"
#include "loop/KoerperBauplan.hpp"
#include "loop/Loop.hpp"
#include "package/Packing.hpp"
#include "package/Collector.hpp"
#include "services/DialogRegistry.hpp"
#include "services/EventBus.hpp"
#include "services/MenuRegistry.hpp"
#include "services/PanelRegistry.hpp"
#include "services/ShortcutRegistry.hpp"
#include "services/VisualizerRegistry.hpp"
#include "shape/Contour.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"
#include "visualizers/multieffect/TrailPresetStore.hpp"

#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <functional>
#include <map>
#include <variant>

namespace
{

namespace lp = lumi::loop;
namespace me = lumi::multieffect;
using langsnapshot::sha256;
using langsnapshot::Writer;

struct Program
{
    int argc = 1;
    char arg0[17] = "IntegrationTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    langsnapshot::OwnUser user;
    explicit Program(const char* name) : user(QString::fromLatin1(name)) {}
};

QByteArray contentOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// Reads `from`, writes `to`; false = one of the two failed. Messages go to the report.
using RoundTrip = std::function<bool(const QString& from, const QString& to, QStringList& report)>;

/// A reader and writer with the usual signature.
template <typename T, bool (*Load)(const QString&, T&, bool*), bool (*Save)(const QString&, const T&)>
bool pathFirst(const QString& from, const QString& to, QStringList& report)
{
    T value;
    bool tooNew = false;
    if (!Load(from, value, &tooNew)) return false;
    if (tooNew) report << QStringLiteral("too new");
    return Save(to, value);
}

bool chain(const QString& from, const QString& to, QStringList& report)
{
    if (lumi::milkdrop::isMilkdropFile(from))
    {
        lumi::milkdrop::PresetState state;
        return lumi::milkdrop::loadPresetFromFile(from, state, &report) && lumi::milkdrop::savePresetToFile(state, to);
    }
    me::ChainNode root;
    return me::loadChainFromFile(from, root, &report) && me::saveChainToFile(root, to);
}

bool nodePreset(const QString& from, const QString& to, QStringList& report)
{
    // The key of the node is the name of the folder.
    const QString key = QFileInfo(from).dir().dirName();
    QJsonObject values;
    if (!me::nodepresets::loadJson(from, key, values, &report)) return false;
    QFile file(to);
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(values).toJson()) > 0;
}

/// Presets saved by name go to the user folder of the case; the file is moved from there.
bool moved(bool saved, const QString& path, const QString& to) { return saved && QFile::rename(path, to); }

const std::map<QString, RoundTrip>& roundTrips()
{
    using lumi::composer::FormArt;
    static const auto curve = [](FormArt kind)
    {
        return [kind](const QString& from, const QString& to, QStringList&)
        {
            lumi::composer::Pegelform form;
            QString path;
            return lumi::composer::formpresets::lade(from, kind, form) &&
                   moved(lumi::composer::formpresets::speichere(QStringLiteral("snapshot"), form, &path), path, to);
        };
    };
    static const std::map<QString, RoundTrip> all = {
        {QStringLiteral("lvloop"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             lp::Loop loop;
             return lp::ladeLoop(from, loop, &report) && lp::speichereLoop(loop, to);
         }},
        {QStringLiteral("lvinst"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             lp::Instrument instrument;
             bool tooNew = false;
             if (!lp::ladeInstrument(from, instrument, &tooNew)) return false;
             if (tooNew) report << QStringLiteral("too new");
             return lp::speichereInstrument(instrument, to);
         }},
        {QStringLiteral("lvkit"), pathFirst<lp::DrumKit, lp::ladeKit, lp::speichereKit>},
        {QStringLiteral("lvchord"), pathFirst<lp::Akkord, lp::ladeAkkord, lp::speichereAkkord>},
        {QStringLiteral("lvcontour"),
         [](const QString& from, const QString& to, QStringList&)
         {
             lumi::shape::Zeichnung drawing;
             return lumi::shape::ladeZeichnung(from, drawing) && lumi::shape::speichereZeichnung(drawing, to);
         }},
        {QStringLiteral("lvinstbody"),
         [](const QString& from, const QString& to, QStringList&)
         {
             lumi::body::Body body;
             return lp::ladeKoerper(from, body) && lp::speichereKoerper(body, to);
         }},
        {QStringLiteral("lvinstbodyplan"),
         [](const QString& from, const QString& to, QStringList&)
         {
             lumi::body::BuildPlan plan;
             return lp::ladeBauplan(from, plan) && lp::speichereBauplan(plan, to);
         }},
        {QStringLiteral("lvcomp"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             lumi::composer::Komposition composition;
             return lumi::composer::ladeKomposition(from, composition, &report) &&
                    lumi::composer::speichereKomposition(composition, to);
         }},
        {QStringLiteral("lvfade"), curve(FormArt::Blende)},
        {QStringLiteral("lvshape"), curve(FormArt::Stueck)},
        {QStringLiteral("lvmute"),
         [](const QString& from, const QString& to, QStringList&)
         {
             lumi::composer::MuteProfil profile;
             QString path;
             return lumi::composer::muteprofile::lade(from, profile) &&
                    moved(lumi::composer::muteprofile::speichere(QStringLiteral("snapshot"), profile, &path), path, to);
         }},
        {QStringLiteral("lvtrail"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             me::ChainNode list;
             QString path;
             return me::trailpresets::load(from, list, &report) &&
                    moved(me::trailpresets::save(QStringLiteral("snapshot"), list, &path), path, to);
         }},
        {QStringLiteral("lvkar"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             MultiEffectVisualizer visualizer;
             return visualizer.ladeKaraokeDatei(from, &report) && visualizer.speichereKaraokeDatei(to);
         }},
        {QStringLiteral("lvfx"), chain},
        {QStringLiteral("lvfx2"), chain},
        {QStringLiteral("json"), nodePreset},
        {QStringLiteral("avs"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             MultiEffectVisualizer visualizer;
             return visualizer.loadAvsFile(from, &report) && visualizer.saveChainFile(to);
         }},
        {QStringLiteral("milk"),
         [](const QString& from, const QString& to, QStringList& report)
         {
             MultiEffectVisualizer visualizer;
             return visualizer.loadMilkFile(from, &report) && visualizer.saveChainFile(to);
         }},
    };
    return all;
}

QStringList listedFiles()
{
    const QString list = qEnvironmentVariable("LUMIVIZ_LANG_FILES");
    REQUIRE_MESSAGE(!list.isEmpty(), "LUMIVIZ_LANG_FILES names the list of the bundled files");
    QStringList files = QString::fromUtf8(contentOf(list)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (QString& f : files) f = f.trimmed();
    REQUIRE(files.size() > 1000);
    files.sort();
    return files;
}

/// The entries of an archive: names and content, not the packed bytes (they hold the time).
void writeArchive(Writer& writer, const QString& key, const QString& path)
{
    std::vector<lumi::core::ZipEintrag> entries;
    QString error;
    REQUIRE_MESSAGE(lumi::core::leseZip(path, entries, &error), error.toStdString());
    for (const lumi::core::ZipEintrag& entry : entries)
    {
        QByteArray content = entry.daten;
        if (entry.name.endsWith(QStringLiteral("manifest.json")))
        {
            QJsonObject manifest = QJsonDocument::fromJson(content).object();
            REQUIRE(!manifest.isEmpty());
            manifest.remove(QStringLiteral("exported")); // when it was written
            content = QJsonDocument(manifest).toJson();
            writer.line(key + QLatin1Char(' ') + entry.name, QString::fromUtf8(content));
            continue;
        }
        writer.line(key + QLatin1Char(' ') + entry.name, sha256(content));
    }
}

QString text(const std::string& s) { return QString::fromStdString(s); }

void writeParameter(Writer& writer, const QString& key, const lumi::core_models::ParameterSpec& value)
{
    const QString at = key + QLatin1Char('/') + text(value.name);
    QStringList choices, depends;
    for (const std::string& c : value.choices) choices << text(c);
    for (const std::string& d : value.dependsOn) depends << text(d);
    writer.line(at, QStringList{text(value.title), text(value.group), text(value.unit),
                                QString::number(value.from, 'g', 17), QString::number(value.to, 'g', 17),
                                choices.join(QLatin1Char(',')), depends.join(QLatin1Char(',')), text(value.origin),
                                value.tuned ? QStringLiteral("tuned") : QString()}
                        .join(QStringLiteral(" | ")));
    for (const lumi::core_models::ParameterSpec& field : value.fields) writeParameter(writer, at, field);
}

template <std::size_t... I> void writeNodes(Writer& writer, std::index_sequence<I...>)
{
    const auto one = [&writer](const me::EffectParams& params)
    {
        me::ChainNode node;
        node.params = params;
        const QJsonObject json = me::nodeToJson(node);
        const QString key = QStringLiteral("node ") + me::effectTypeKey(params);
        writer.line(key, QString::fromLatin1(me::effectTypeName(params)));
        for (const QString& field : me::nodepresets::fieldNames(params))
            writer.line(key + QLatin1Char('/') + field,
                        QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("v"), json.value(field)}})
                                              .toJson(QJsonDocument::Compact)));
    };
    (one(me::EffectParams(std::in_place_index<I>)), ...);
}

} // namespace

TEST_SUITE("Lang snapshot")
{
    TEST_CASE("Lang snapshot V2: every bundled file read and written again")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Files");
        QTemporaryDir temp;
        REQUIRE(temp.isValid());
        Writer writer(QStringLiteral("files_bundled.txt"));
        writer.hide(temp.path(), QStringLiteral("<case>"));
        std::map<QString, int> written, refused;
        for (const QString& file : listedFiles())
        {
            const QString suffix = QFileInfo(file).suffix().toLower();
            const auto trip = roundTrips().find(suffix);
            if (trip == roundTrips().end()) continue;
            // Only presets of nodes are JSON files of the program.
            if (suffix == QStringLiteral("json") && !file.startsWith(QStringLiteral("asset/nodepresets/"))) continue;
            CAPTURE(file.toStdString());
            const QString to = temp.filePath(QStringLiteral("out.") + suffix);
            QFile::remove(to);
            QStringList report;
            const bool ok = trip->second(langsnapshot::repository() + QLatin1Char('/') + file, to, report);
            ++(ok ? written : refused)[suffix];
            writer.line(file, ok ? sha256(contentOf(to)) : QStringLiteral("refused"));
            for (const QString& message : report) writer.line(file + QStringLiteral(" report"), message);
        }
        for (const auto& [suffix, count] : written) MESSAGE(suffix.toStdString() << ": " << count << " written");
        for (const auto& [suffix, count] : refused) MESSAGE(suffix.toStdString() << ": " << count << " refused");
        for (const char* suffix :
             {"lvloop", "lvinst", "lvkit", "lvcontour", "lvinstbody", "lvinstbodyplan", "lvcomp", "lvfade", "lvshape",
              "lvmute", "lvtrail", "lvkar", "lvfx", "lvfx2", "json", "avs", "milk"})
            CHECK_MESSAGE(written[QString::fromLatin1(suffix)] > 0, suffix);
    }

    TEST_CASE("Lang snapshot V2: playlist, package and data export")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Packages");
        QTemporaryDir temp;
        REQUIRE(temp.isValid());
        Writer writer(QStringLiteral("files_packages.txt"));
        writer.hide(temp.path(), QStringLiteral("<case>"));
        {
            EventBus bus;
            Playlist playlist(bus);
            for (const char* sample : {"kick", "snare"})
            {
                const QString file = temp.filePath(QString::fromLatin1(sample) + QStringLiteral(".wav"));
                QFile out(file);
                REQUIRE(out.open(QIODevice::WriteOnly));
                out.close();
                playlist.addTrack(file);
            }
            for (const char* suffix : {"m3u", "m3u8", "pls", "json"})
            {
                const QString to = temp.filePath(QStringLiteral("list.") + QString::fromLatin1(suffix));
                const bool ok = playlist.save(to);
                writer.line(QStringLiteral("playlist ") + QString::fromLatin1(suffix),
                            ok ? QString::fromUtf8(contentOf(to)) : QStringLiteral("refused"));
            }
        }
        {
            const Bestand stock;
            writer.hide(stock.tmp.path(), QStringLiteral("<stock>"));
            writeArchive(writer, QStringLiteral("package"), packeTitan(stock));
        }
        {
            // One file in each area of the user folder.
            const QString user = temp.filePath(QStringLiteral("user"));
            lumi::core::datensicherung::ExportWahl choice;
            for (const auto& area : lumi::core::datensicherung::bereiche())
            {
                choice.bereiche << area.id;
                writer.line(QStringLiteral("area ") + area.id,
                            area.titel + QStringLiteral(" | ") + area.ordner.join(QLatin1Char(',')) +
                                QStringLiteral(" | ") + area.ohne.join(QLatin1Char(',')));
                for (const QString& folder : area.ordner)
                {
                    REQUIRE(QDir().mkpath(user + QLatin1Char('/') + folder));
                    QFile file(user + QLatin1Char('/') + folder + QStringLiteral("/one.txt"));
                    REQUIRE(file.open(QIODevice::WriteOnly));
                    file.write(area.id.toUtf8());
                }
            }
            choice.einstellungen = true;
            const QString to = temp.filePath(QStringLiteral("all.lvdata"));
            const auto result = lumi::core::datensicherung::exportiere(
                user, choice, QJsonObject{{QStringLiteral("lyrics/onlineSearch"), true}}, to, QStringLiteral("1.2.3"));
            REQUIRE_MESSAGE(result.ok, result.fehler.toStdString());
            writeArchive(writer, QStringLiteral("export"), to);
        }
        CHECK(writer.lines() > 20);
    }

    TEST_CASE("Lang snapshot V3: identifiers stored in files and settings")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Ids");
        Writer writer(QStringLiteral("ids_program.txt"));
        for (const PanelDescriptor& p : PanelRegistry::instance().descriptors())
            writer.line(QStringLiteral("panel ") + text(p.id), text(p.title) + QStringLiteral(" | ") +
                                                                   text(p.menuPath) + QStringLiteral(" | ") +
                                                                   QString::number(p.order));
        std::vector<DialogDescriptor> dialogs = DialogRegistry::instance().descriptors();
        std::sort(dialogs.begin(), dialogs.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
        for (const DialogDescriptor& d : dialogs)
            writer.line(QStringLiteral("dialog ") + text(d.id), text(d.title) + QStringLiteral(" | ") +
                                                                    text(d.menuPath) + QStringLiteral(" | ") +
                                                                    text(d.shortcut));
        std::vector<VisualizerDescriptor> visualizers = VisualizerRegistry::instance().descriptors();
        std::sort(visualizers.begin(), visualizers.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
        for (const VisualizerDescriptor& v : visualizers)
            writer.line(QStringLiteral("visualizer ") + text(v.id), text(v.name) + QStringLiteral(" | ") +
                                                                        text(v.category) + QStringLiteral(" | ") +
                                                                        text(v.description));
        for (const lumi::services::ShortcutAction& a : lumi::services::shortcutActions())
            writer.line(
                QStringLiteral("shortcut ") + QString::fromUtf8(a.id.data(), static_cast<qsizetype>(a.id.size())),
                QString::fromUtf8(a.label.data(), static_cast<qsizetype>(a.label.size())) + QStringLiteral(" | ") +
                    QString::fromUtf8(a.defaultSequence.data(), static_cast<qsizetype>(a.defaultSequence.size())));
        writeNodes(writer, std::make_index_sequence<std::variant_size_v<me::EffectParams>>{});
        for (const std::string& name : lumi::core_models::cores().names())
        {
            const lumi::core_models::CoreType* type = lumi::core_models::cores().type(name);
            REQUIRE(type != nullptr);
            const QString key = QStringLiteral("core ") + text(name);
            writer.line(key,
                        text(type->table.title) + QStringLiteral(" | ") + QString::number(type->table.algorithmVersion));
            for (const std::string& track : type->info.lanes)
                writer.line(key + QStringLiteral(" track"), text(track));
            for (const lumi::core_models::ParameterSpec& value : type->table.values) writeParameter(writer, key, value);
        }
        CHECK(writer.lines() > 1000);
    }

    TEST_CASE("Lang snapshot V3: names of the tones of every bundled loop")
    {
        if (!langsnapshot::wanted()) return;
        const Program program("Tones");
        Writer writer(QStringLiteral("ids_tones.txt"));
        int loops = 0;
        for (const QString& file : listedFiles())
        {
            // Whole pieces have tens of thousands of tones; the ways to name them are in the demos.
            if (!file.endsWith(QStringLiteral(".lvloop")) || file.contains(QStringLiteral("/full/"))) continue;
            CAPTURE(file.toStdString());
            lp::Loop loop;
            if (!lp::ladeLoop(langsnapshot::repository() + QLatin1Char('/') + file, loop)) continue;
            QStringList names = loop.klangNamen(lp::instrumentAuskunft());
            names.sort();
            writer.line(file, QString::number(names.size()) + QLatin1Char(' ') +
                                  sha256(names.join(QLatin1Char('\n')).toUtf8()));
            for (qsizetype i = 0; i < names.size(); i += std::max<qsizetype>(1, names.size() / 12))
                writer.line(file, names[i]);
            ++loops;
        }
        CHECK(loops > 50);
    }
}
