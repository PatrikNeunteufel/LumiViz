/**
 ****************************************************************************************
 * @file   test_InstrumentSources.cpp
 * @brief  Stage 34f-2: the guard of the sources — no value of a bundled `.lvinst` from a source whose
 *         values must not be shipped; every key is in the register; every used source with an obligation
 *         to be named is in `instruments/CREDITS.md` (docs/audio/Instrumente_IC_Konzept.md IK2-12 a, WZ1 a, WZ2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Reads from the working directory (start the test exe from the project root): `asset/loop/instrument_quellen.json`, every
 * `asset/loop/instruments/*.lvinst` and `asset/loop/instruments/CREDITS.md`. Looked at per instrument are the
 * keys of the curves of a core layer (`coreParams.<name>.sources`, version 22) and those of the values without a curve
 * (`coreSources.<name>`, version 23, QM1 a) — every value of the parameter table must be there. Red: an unknown key,
 * a source with `shippable: false`, a value without a key, a mandatory source that is missing in `CREDITS.md` — then
 * `python asset/loop/make_instrument_credits.py` (rewrites the file from the marker on). The same for the resonating
 * bodies: `bodies` in the register names the sources of every bundled `instrument_bodies/*.lvinstbody` (36-10g).
 *
 * **Writing** (QM1 a): `LUMIVIZ_CORE_SOURCES_WRITE=1` reads every bundled core file, sets the sources of the
 * values without a curve from the preset of the same name (`membrane`, `bar`; otherwise those of the table) and writes
 * it with the writer of the program — **without tuning anew** (values, fingerprints and reference stay; the diff is
 * only the version and `coreSources`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/bow/BowCore.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QString>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{

const QString kRegister = QStringLiteral("asset/loop/instrument_quellen.json");
const QString kInstruments = QStringLiteral("asset/loop/instruments");
const QString kCredits = QStringLiteral("asset/loop/instruments/CREDITS.md");

struct Source
{
    std::string credit;
    bool creditRequired = false;
    bool shippable = true;
};

using Register = std::map<std::string, Source>;

QJsonObject readJson(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

Register readRegister(std::vector<std::string>* errorText = nullptr)
{
    Register r;
    for (const QJsonValue& v : readJson(kRegister).value(QStringLiteral("sources")).toArray())
    {
        const QJsonObject o = v.toObject();
        const std::string key = o.value(QStringLiteral("key")).toString().toStdString();
        const bool complete = o.contains(QStringLiteral("credit")) && o.contains(QStringLiteral("license")) &&
                                  o.value(QStringLiteral("creditRequired")).isBool() && o.value(QStringLiteral("shippable")).isBool();
        if (errorText != nullptr && (key.empty() || !complete)) errorText->push_back("Eintrag unvollstaendig: " + key);
        if (errorText != nullptr && r.count(key) != 0) errorText->push_back("Schluessel doppelt: " + key);
        r[key] = Source{o.value(QStringLiteral("credit")).toString().toStdString(), o.value(QStringLiteral("creditRequired")).toBool(),
                        o.value(QStringLiteral("shippable")).toBool()};
    }
    return r;
}

/// Per key, where it is used; in addition the errors of an `.lvinst` (as JSON) against the register.
struct Check
{
    std::map<std::string, std::set<std::string>> used;
    std::vector<std::string> errorText;
};

void checkKeys(const Register& r, const std::string& where, const std::vector<std::string>& sources, Check& p)
{
    for (const std::string& key : sources)
    {
        p.used[key].insert(where);
        const auto it = r.find(key);
        if (it == r.end())
            p.errorText.push_back(where + ": nennt '" + key + "', das nicht im Register steht");
        else if (!it->second.shippable)
            p.errorText.push_back(where + ": stammt aus '" + key + "' - daraus darf nichts ausgeliefert werden");
    }
}

void checkInstrument(const Register& r, const std::string& name, const QJsonObject& instrument, Check& p)
{
    for (const QJsonValue& s : instrument.value(QStringLiteral("layers")).toArray())
    {
        const QJsonObject layer = s.toObject();
        if (!layer.contains(QStringLiteral("core"))) continue;
        const std::string core = layer.value(QStringLiteral("core")).toString().toStdString();
        const QJsonObject values = layer.value(QStringLiteral("coreParams")).toObject();
        for (auto it = values.begin(); it != values.end(); ++it)
        {
            const QJsonObject object = it.value().toObject();
            if (!object.contains(QStringLiteral("points"))) continue;
            const std::string where = name + " " + it.key().toStdString();
            std::vector<std::string> sources;
            for (const QJsonValue& q : object.value(QStringLiteral("sources")).toArray()) sources.push_back(q.toString().toStdString());
            if (sources.empty()) p.errorText.push_back(where + ": nennt keine Quelle");
            checkKeys(r, where, sources, p);
        }
        // QM1 a: the values without a curve — every value of the table is in `coreSources` with its sources
        const lumi::core_models::CoreType* type = lumi::core_models::cores().type(core);
        if (type == nullptr)
        {
            p.errorText.push_back(name + ": unbekannter Kern '" + core + "'");
            continue;
        }
        const QJsonObject sourcesPerValue = layer.value(QStringLiteral("coreSources")).toObject();
        for (const lumi::core_models::ParameterSpec& a : type->table.values)
        {
            if (a.kind == lumi::core_models::ValueKind::Curve) continue;
            const std::string where = name + " " + a.name;
            const QString key = QString::fromStdString(a.name);
            if (!sourcesPerValue.contains(key))
            {
                p.errorText.push_back(where + ": fehlt in coreSources");
                continue;
            }
            std::vector<std::string> sources;
            for (const QJsonValue& q : sourcesPerValue.value(key).toArray()) sources.push_back(q.toString().toStdString());
            if (sources.empty()) p.errorText.push_back(where + ": nennt keine Quelle");
            checkKeys(r, where, sources, p);
        }
    }
}

std::string joined(const std::vector<std::string>& z)
{
    std::string s;
    for (const std::string& t : z) s += "\n  " + t;
    return s;
}

}  // namespace

TEST_CASE("Instrument sources 34f: the register is complete and unique")
{
    std::vector<std::string> errorText;
    const Register r = readRegister(&errorText);
    REQUIRE_MESSAGE(!r.empty(), "asset/loop/instrument_quellen.json not found — start from the project root");
    CHECK_MESSAGE(errorText.empty(), joined(errorText));
    // the entries from IC §3 that allow nothing to be shipped (IK2-12 a), and our own default
    REQUIRE(r.count("tu-note-violine") == 1);
    CHECK(r.at("tu-note-violine").shippable);  // figures measured by LumiViz only (BO12-2 a)
    REQUIRE(r.count("weinzierl2017") == 1);
    CHECK_FALSE(r.at("weinzierl2017").shippable);
    REQUIRE(r.count("lumiviz") == 1);
    CHECK_FALSE(r.at("lumiviz").creditRequired);
    CHECK(r.size() >= 31);
}

TEST_CASE("Instrument sources 34f: every bundled .lvinst names only known sources that may be shipped")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    const QStringList files = QDir(kInstruments).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!files.isEmpty(), "asset/loop/instruments not found — start from the project root");
    Check p;
    int withCore = 0;
    for (const QString& d : files)
    {
        const QJsonObject o = readJson(kInstruments + QLatin1Char('/') + d);
        for (const QJsonValue& s : o.value(QStringLiteral("layers")).toArray())
            if (s.toObject().contains(QStringLiteral("core")))
            {
                ++withCore;
                break;
            }
        checkInstrument(r, QFileInfo(d).completeBaseName().toStdString(), o, p);
    }
    CHECK_MESSAGE(p.errorText.empty(), joined(p.errorText));
    MESSAGE(withCore << " instruments with a core, " << p.used.size() << " sources used");
    CHECK(withCore >= 1);  // today the grand piano
    // every used mandatory source is in CREDITS.md (otherwise: python asset/loop/make_instrument_credits.py)
    QFile c(kCredits);
    REQUIRE_MESSAGE(c.open(QIODevice::ReadOnly), "asset/loop/instruments/CREDITS.md missing — make_instrument_credits.py");
    const std::string credits = QString::fromUtf8(c.readAll()).toStdString();
    std::vector<std::string> missing;
    for (const auto& [key, where] : p.used)
        if (const auto it = r.find(key); it != r.end() && it->second.creditRequired && credits.find(it->second.credit) == std::string::npos)
            missing.push_back(key + " (" + *where.begin() + ")");
    CHECK_MESSAGE(missing.empty(), "missing in instruments/CREDITS.md — python asset/loop/make_instrument_credits.py:" << joined(missing));
}

TEST_CASE("Instrument sources 36-10g: every bundled body names known sources that may be shipped and are credited")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    const QJsonObject bodies = readJson(kRegister).value(QStringLiteral("bodies")).toObject();
    const QStringList files =
        QDir(QStringLiteral("asset/loop/instrument_bodies")).entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!files.isEmpty(), "asset/loop/instrument_bodies not found — start from the project root");
    QFile c(kCredits);
    REQUIRE(c.open(QIODevice::ReadOnly));
    const QStringList rows = QString::fromUtf8(c.readAll()).section(QStringLiteral("## Resonating bodies"), 1).split(QLatin1Char('\n'));
    Check p;
    for (const QString& file : files)
    {
        const QString name = QFileInfo(file).completeBaseName();
        CAPTURE(name.toStdString());
        std::vector<std::string> sources;
        for (const QJsonValue& q : bodies.value(name).toArray()) sources.push_back(q.toString().toStdString());
        CHECK_MESSAGE(!sources.empty(), "no entry under `bodies` in asset/loop/instrument_quellen.json");
        checkKeys(r, name.toStdString(), sources, p);
        for (const std::string& key : sources)
        {
            const auto it = r.find(key);
            if (it == r.end()) continue;
            const QString credit = QString::fromStdString(it->second.credit);
            bool named = false;
            for (const QString& row : rows) named = named || (row.contains(credit) && row.contains(QLatin1Char('`') + name + QLatin1Char('`')));
            CHECK_MESSAGE(named, key << " missing in instruments/CREDITS.md — python asset/loop/make_instrument_credits.py");
        }
    }
    CHECK_MESSAGE(p.errorText.empty(), joined(p.errorText));
    for (const QString& name : bodies.keys())
        CHECK_MESSAGE(files.contains(name + QStringLiteral(".lvinstbody")), name.toStdString() << ": no such body");
}

TEST_CASE("Instrument sources 34f: the guard turns red on an ND source; on an unknown key and without a source")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    // QM1 a: the values without a curve of the grand piano with our own default; `value` gets `valueSources`
    const auto withSources = [](const QJsonArray& sources, const QString& object = {}, const QJsonArray& valueSources = {}) {
        QJsonObject curve{{QStringLiteral("points"), QJsonArray{QJsonArray{21, 1.0}}}, {QStringLiteral("sources"), sources}};
        QJsonObject perValue;
        for (const lumi::core_models::ParameterSpec& a : lumi::core_models::cores().type("hammerString")->table.values)
            if (a.kind != lumi::core_models::ValueKind::Curve) perValue[QString::fromStdString(a.name)] = QJsonArray{QStringLiteral("lumiviz")};
        if (!object.isEmpty()) perValue[object] = valueSources;
        QJsonObject layer{{QStringLiteral("core"), QStringLiteral("hammerString")},
                            {QStringLiteral("coreParams"), QJsonObject{{QStringLiteral("decay"), curve}}},
                            {QStringLiteral("coreSources"), perValue}};
        return QJsonObject{{QStringLiteral("layers"), QJsonArray{layer}}};
    };
    const auto errorsOf = [&](const QJsonObject& o) {
        Check p;
        checkInstrument(r, "probe", o, p);
        return joined(p.errorText);
    };
    CHECK(errorsOf(withSources({QStringLiteral("salamander")})).empty());
    CHECK(errorsOf(withSources({QStringLiteral("salamander"), QStringLiteral("weinzierl2017")})).find("darf nichts ausgeliefert") !=
          std::string::npos);
    CHECK(errorsOf(withSources({QStringLiteral("gibt-es-nicht")})).find("nicht im Register") != std::string::npos);
    CHECK(errorsOf(withSources({})).find("nennt keine Quelle") != std::string::npos);
    // QM1 a: the values without a curve — ND source, unknown, empty, missing
    const QJsonArray salamander{QStringLiteral("salamander")};
    const QString undamped = QStringLiteral("undampedFrom");
    REQUIRE(lumi::core_models::findSpec(lumi::core_models::cores().type("hammerString")->table, "undampedFrom") != nullptr);
    CHECK(errorsOf(withSources(salamander, undamped, salamander)).empty());
    CHECK(errorsOf(withSources(salamander, undamped, {QStringLiteral("weinzierl2017")})).find("darf nichts ausgeliefert") != std::string::npos);
    CHECK(errorsOf(withSources(salamander, undamped, {QStringLiteral("gibt-es-nicht")})).find("nicht im Register") != std::string::npos);
    CHECK(errorsOf(withSources(salamander, undamped, {})).find("undampedFrom: nennt keine Quelle") != std::string::npos);
    {
        QJsonObject o = withSources(salamander);
        QJsonArray layers = o.value(QStringLiteral("layers")).toArray();
        QJsonObject s0 = layers[0].toObject();
        QJsonObject perValue = s0.value(QStringLiteral("coreSources")).toObject();
        perValue.remove(undamped);
        s0[QStringLiteral("coreSources")] = perValue;
        layers[0] = s0;
        o[QStringLiteral("layers")] = layers;
        CHECK(errorsOf(o).find("undampedFrom: fehlt in coreSources") != std::string::npos);
    }
    QJsonObject foreign = withSources({QStringLiteral("salamander")});
    QJsonArray layers = foreign.value(QStringLiteral("layers")).toArray();
    QJsonObject s0 = layers[0].toObject();
    s0[QStringLiteral("core")] = QStringLiteral("gibtEsNicht");
    layers[0] = s0;
    foreign[QStringLiteral("layers")] = layers;
    CHECK(errorsOf(foreign).find("unbekannter Kern") != std::string::npos);
}

namespace
{

/// The values with the sources that a bundled core file should carry (QM1 a): those of the preset of the same name
/// (`membrane`, `bar`), otherwise the defaults of the table (the grand piano).
lumi::core_models::Values expectedOf(const std::string& core, const std::string& name)
{
    namespace kn = lumi::core_models;
    if (core == kn::drum::kCoreName)
        for (const kn::drum::Preset& v : kn::drum::templates())
            if (v.name == name) return kn::drum::valuesOf(v);
    if (core == kn::tonebar::kCoreName)
        for (const kn::tonebar::Preset& v : kn::tonebar::templates())
            if (v.name == name) return kn::tonebar::valuesOf(v);
    if (core == kn::hammer::kCoreName)
        for (const kn::hammer::Preset& v : kn::hammer::templates())
            if (v.name == name) return kn::hammer::valuesOf(v);
    // S192 (34j-8): every core file against its own preset — the table carries only the sources of the first
    if (core == kn::struckstring::kCoreName)
        for (const kn::struckstring::Preset& v : kn::struckstring::templates())
            if (v.name == name) return kn::struckstring::valuesOf(v);
    if (core == kn::reed::kCoreName)
        for (const kn::reed::Preset& v : kn::reed::templates())
            if (v.name == name) return kn::reed::valuesOf(v);
    if (core == kn::pluck::kCoreName)  // S243 (34k-9)
        for (const kn::pluck::Preset& v : kn::pluck::templates())
            if (v.name == name) return kn::pluck::valuesOf(v);
    if (core == kn::brass::kCoreName)  // S273 (34m-9)
        for (const kn::brass::Preset& v : kn::brass::presets())
            if (v.name == name) return kn::brass::valuesOf(v);
    if (core == kn::bow::kCoreName)  // S323 (36-10b); a section carries the sources of its player (36-10c)
        for (const kn::bow::Preset& v : kn::bow::templates())
            if (v.name == name || v.name + "_section" == name) return kn::bow::valuesOf(v);
    if (core == kn::woodwind::kCoreName)  // S326 (37-9)
        for (const kn::woodwind::Preset& v : kn::woodwind::presets())
            if (v.name == name) return kn::woodwind::valuesOf(v);
    if (core == kn::woodwind::jet::kCoreName)  // S331 (38-9)
        for (const kn::woodwind::jet::Preset& v : kn::woodwind::jet::presets())
            if (v.name == name) return kn::woodwind::jet::valuesOf(v);
    return kn::defaults(kn::cores().type(core)->table);
}

}  // namespace

TEST_CASE("Instrument sources QM1 a: the core files carry the sources of their preset")
{
    namespace kn = lumi::core_models;
    const bool write = qEnvironmentVariableIntValue("LUMIVIZ_CORE_SOURCES_WRITE") == 1;
    const QStringList files = QDir(kInstruments).entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE_MESSAGE(!files.isEmpty(), "asset/loop/instruments not found — start from the project root");
    int withCore = 0;
    for (const QString& d : files)
    {
        const QString filePath = kInstruments + QLatin1Char('/') + d;
        QJsonObject o = readJson(filePath);
        QJsonArray layers = o.value(QStringLiteral("layers")).toArray();
        bool coreFile = false;
        for (qsizetype i = 0; i < layers.size(); ++i)
        {
            QJsonObject s = layers[i].toObject();
            if (!s.contains(QStringLiteral("core"))) continue;
            coreFile = true;
            const std::string core = s.value(QStringLiteral("core")).toString().toStdString();
            const std::string name = QFileInfo(d).completeBaseName().toStdString();
            CAPTURE(name);
            const kn::CoreType* type = kn::cores().type(core);
            REQUIRE(type != nullptr);
            const kn::Values target = expectedOf(core, name);
            // without tuning anew: only the block `coreSources` (the values, fingerprints and the reference stay as
            // they are); since KL4 a (version 24) also values that the file lacks, from the preset (on the grand piano
            // `noteMin`/`noteMax`)
            if (write)
            {
                s[QStringLiteral("coreSources")] = lumi::loop::sourcesToJson(type->table, target);
                QJsonObject values = s.value(QStringLiteral("coreParams")).toObject();
                const QJsonObject templateValue = lumi::loop::valuesToJson(type->table, target);
                for (auto it = templateValue.begin(); it != templateValue.end(); ++it)
                    if (!values.contains(it.key())) values[it.key()] = it.value();
                s[QStringLiteral("coreParams")] = values;
            }
            layers[i] = s;
            CHECK_MESSAGE(s.value(QStringLiteral("coreSources")).toObject() == lumi::loop::sourcesToJson(type->table, target),
                          "stale — LUMIVIZ_CORE_SOURCES_WRITE=1, then instrument_catalog.py and make_instrument_credits.py");
        }
        if (!coreFile) continue;
        ++withCore;
        // KL4 a (version 24): no key range in the block `keyboard`
        if (write && o.contains(QStringLiteral("keyboard")))
        {
            QJsonObject keyboard = o.value(QStringLiteral("keyboard")).toObject();
            keyboard.remove(QStringLiteral("range"));
            o[QStringLiteral("keyboard")] = keyboard;
        }
        CHECK_FALSE(o.value(QStringLiteral("keyboard")).toObject().contains(QStringLiteral("range")));
        if (write)
        {
            o[QStringLiteral("layers")] = layers;
            o[QStringLiteral("version")] = lumi::loop::kInstrumentFormatVersion;
            QFile out(filePath);
            REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
            REQUIRE(out.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(d.toStdString() << " written — then instrument_catalog.py");
        }
        CHECK(o.value(QStringLiteral("version")).toInt() == lumi::loop::kInstrumentFormatVersion);
        // and the program reads them this way: per value without a curve the sources of the file
        lumi::loop::Instrument actual;
        REQUIRE(lumi::loop::fromJson(o, actual));
        for (const lumi::loop::Layer& s : actual.layers)
        {
            if (!lumi::loop::isCoreLayer(s)) continue;
            const kn::ParameterTable& table = kn::cores().type(s.coreName.toStdString())->table;
            const kn::Values target = expectedOf(table.core, QFileInfo(d).completeBaseName().toStdString());
            for (const kn::ParameterSpec& a : table.values)
            {
                if (a.kind == kn::ValueKind::Curve) continue;
                CAPTURE(a.name);
                REQUIRE(s.coreValues.sourcesOf(a.name) != nullptr);
                CHECK(*s.coreValues.sourcesOf(a.name) == *target.sourcesOf(a.name));
            }
        }
    }
    CHECK(withCore == 52);  // S331 (38-9): flute, alto_flute, shakuhachi, pipe_organ; S326 (37-9): six reed instruments; S323 (36-10c): three string sections; S323 (36-10b): violin, viola, cello; S302 (31h-1): added grand_piano_glass, grand_piano_glass_thin; S274 (34m-9): added
                            // alphorn; S273 (34m-9): added trombone, trumpet; S262: added classical_guitar_6d (GS-4-1
                            // a); S244 (34k-9): the five plucked instruments of the core pluckedString; S192: added
                            // accordion, harmonium, melodica, harmonica (34j-8); S181: added upright_piano,
                            // honky_tonk_piano, electric_grand_piano, clavinet_modal (34i); S180: grand_piano, nine
                            // tone bar instruments (34g), seven drums (34h)
}

TEST_CASE("Instrument sources QM1 a: sources on the value — sanitize; compare; file")
{
    namespace kn = lumi::core_models;
    const kn::ParameterTable& table = kn::drum::coreType().table;
    const kn::drum::Preset& timpani = kn::drum::templates()[1];
    REQUIRE(timpani.name == "timpani");
    kn::Values w = kn::drum::valuesOf(timpani);
    REQUIRE(w.sourcesOf("shellVolume") != nullptr);
    CHECK(*w.sourcesOf("shellVolume") == std::vector<std::string>{"packer1993"});
    // the table carries those of the first preset (tom): there the shell is our own default
    CHECK(kn::findSpec(table, "shellVolume")->sources == std::vector<std::string>{"lumiviz"});
    // the sources do not count toward the comparison (like the origin of a curve)
    kn::Values without = w;
    without.sources.clear();
    CHECK(without == w);
    // sanitize: missing ones from the table, existing ones stay, in the order of the table, none on curves and list entries
    without.setSources("velocityMax", {"torin2014"});
    without.setSources("gibtEsNicht", {"lumiviz"});
    CHECK(kn::sanitizeValues(table, without).empty());  // a source for an unknown name is dropped silently (no value)
    REQUIRE(without.sourcesOf("velocityMax") != nullptr);
    CHECK(*without.sourcesOf("velocityMax") == std::vector<std::string>{"torin2014"});
    CHECK(*without.sourcesOf("shellVolume") == std::vector<std::string>{"lumiviz"});
    CHECK(without.sourcesOf("gibtEsNicht") == nullptr);
    std::size_t withoutCurve = 0;
    for (const kn::ParameterSpec& a : table.values) withoutCurve += a.kind != kn::ValueKind::Curve ? 1 : 0;
    CHECK(without.sources.size() == withoutCurve);
    for (const kn::Values& e : without.list("heads").entries) CHECK(e.sources.empty());
    // the file: `coreSources` there and back, also empty
    w.setSources("poisson", {});
    const QJsonObject j = lumi::loop::sourcesToJson(table, w);
    CHECK(j.size() == static_cast<qsizetype>(withoutCurve));
    CHECK(j.value(QStringLiteral("poisson")).toArray().isEmpty());
    kn::Values back = kn::drum::valuesFrom(timpani.performance);
    lumi::loop::sourcesFromJson(table, j, back);
    CHECK(back.sources == w.sources);
}

TEST_CASE("Instrument sources 34j-6: the presets of the core freeReed name only keys from the register")
{
    // the files come with 34j-8; until then the guard checks the presets themselves — every curve per key and every
    // value without a curve names known, shippable sources
    const Register r = readRegister();
    REQUIRE(!r.empty());
    Check p;
    for (const lumi::core_models::reed::Preset& v : lumi::core_models::reed::templates())
    {
        const lumi::core_models::Values w = lumi::core_models::reed::valuesOf(v);
        for (const auto& [name, object] : w.fields)
            if (const auto* k = std::get_if<lumi::core_models::Curve>(&object); k != nullptr && !k->points.empty())
            {
                if (k->sources.empty()) p.errorText.push_back(v.name + " " + name + ": nennt keine Quelle");
                checkKeys(r, v.name + " " + name, k->sources, p);
            }
        for (const auto& [name, sources] : w.sources)
        {
            if (sources.empty()) p.errorText.push_back(v.name + " " + name + ": nennt keine Quelle");
            checkKeys(r, v.name + " " + name, sources, p);
        }
    }
    CHECK_MESSAGE(p.errorText.empty(), joined(p.errorText));
    MESSAGE(p.used.size() << " sources in the presets of the reed");
    CHECK(p.used.count("adachi2026") == 1);
    CHECK(p.used.count("millot2007") == 1);
}

TEST_CASE("Instrument sources 37-7d: the presets of the core reedPipe name only keys from the register")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    Check p;
    for (const lumi::core_models::woodwind::Preset& v : lumi::core_models::woodwind::presets())
        for (const auto& [name, sources] : lumi::core_models::woodwind::valuesOf(v).sources)
        {
            if (sources.empty()) p.errorText.push_back(v.name + " " + name + ": names no source");
            checkKeys(r, v.name + " " + name, sources, p);
        }
    CHECK_MESSAGE(p.errorText.empty(), joined(p.errorText));
    for (const char* key : {"debut2005", "nederveen1967", "rachor2024", "grothe2014", "chen2009", "petersen2020", "jensch2021"}) CHECK(p.used.count(key) == 1);
}

TEST_CASE("Instrument sources 38-7c: the presets of the core jetPipe name only keys from the register")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    Check p;
    namespace jet = lumi::core_models::woodwind::jet;
    for (const jet::Preset& v : jet::presets())
        for (const auto& [name, sources] : jet::valuesOf(v).sources)
        {
            if (sources.empty()) p.errorText.push_back(v.name + " " + name + ": names no source");
            checkKeys(r, v.name + " " + name, sources, p);
        }
    CHECK_MESSAGE(p.errorText.empty(), joined(p.errorText));
    for (const char* key : {"dickens2007", "wolfe2001", "wolfe2003", "fletcher1975", "yoshikawa2015", "castellengo1999", "toepfer1855"}) CHECK(p.used.count(key) == 1);
}

TEST_CASE("Instrument sources 36-10d: nothing of the double bass is in the repo or goes along with the program (BO16 a)")
{
    // its body and the way of the bow tuned with it come from raw data without a licence (Rau et al. 2023). When Mark Rau has
    // settled it: docs/modellierung/bogen-saite/2026-12-28_S317_koerper_kontrabass.md section 5
    REQUIRE(readRegister().count("rau2023") == 1);
    CHECK_FALSE(readRegister().at("rau2023").shippable);

    // 1. the repo: what git tracks (staged files as well), by name and by content
    const auto git = [](const QStringList& arguments, int& code) {
        QProcess p;
        p.start(QStringLiteral("git"), arguments);
        if (!p.waitForStarted() || !p.waitForFinished(60000)) return code = -1, QString();
        code = p.exitCode();
        return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    };
    int code = 0;
    const QString tracked = git({QStringLiteral("ls-files"), QStringLiteral("--"), QStringLiteral("asset/loop/local"), QStringLiteral("*double_bass*.lvinst"),
                                 QStringLiteral("*double_bass*.lvinstbody"), QStringLiteral("*double_bass*.lvinstbodyfit")},
                                code);
    if (code == 0)
    {
        CHECK_MESSAGE(tracked.isEmpty(), tracked.toStdString());
        // under another name: a tuned way, a body or an instrument that names the double bass; 1 = nothing found
        const QString named = git({QStringLiteral("grep"), QStringLiteral("--cached"), QStringLiteral("-l"), QStringLiteral("double_bass"), QStringLiteral("--"),
                                   QStringLiteral("*.lvinst"), QStringLiteral("*.lvinstbody"), QStringLiteral("*.lvinstbodyfit"), QStringLiteral("*.json"),
                                   QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/werte")},
                                  code);
        CHECK_MESSAGE(named.isEmpty(), named.toStdString());
        CHECK(code == 1);
        // and git would not take the files either
        for (const std::string file : {"asset/loop/local/bow_path.json", "asset/loop/local/instruments/x.lvinst", "asset/loop/instruments/double_bass.lvinst",
                                 "asset/loop/instruments/double_bass_section.lvinst", "asset/loop/instrument_bodies/double_bass.lvinstbody"})
        {
            CAPTURE(file);
            (void)git({QStringLiteral("check-ignore"), QStringLiteral("-q"), QString::fromStdString(file)}, code);
            CHECK(code == 0);
        }
    }
    else
        MESSAGE("no git here - only what goes along is checked");

    // 2. what goes along: every file the list of asset/Asset.cmake takes from asset/loop
    QFile list(QStringLiteral("asset/Asset.cmake"));
    REQUIRE(list.open(QIODevice::ReadOnly | QIODevice::Text));
    const QRegularExpressionMatch block =
        QRegularExpression(QStringLiteral("\\nlumi_asset\\(loop\\s+ONLY([^)]*)\\)")).match(QString::fromUtf8(list.readAll()));
    REQUIRE(block.hasMatch());
    int files = 0;
    QRegularExpressionMatchIterator patterns = QRegularExpression(QStringLiteral("\"([^\"]+)\"")).globalMatch(block.captured(1));
    while (patterns.hasNext())
    {
        const QString pattern = patterns.next().captured(1);
        CAPTURE(pattern.toStdString());
        CHECK_FALSE(pattern.startsWith(QStringLiteral("local")));
        CHECK_FALSE(pattern.startsWith(QStringLiteral("*/")));
        const QString below = pattern.contains(QLatin1Char('/')) ? pattern.section(QLatin1Char('/'), 0, -2) : QStringLiteral(".");
        for (const QString& name : QDir(QStringLiteral("asset/loop/") + below).entryList({pattern.section(QLatin1Char('/'), -1)}, QDir::Files))
        {
            ++files;
            CHECK_MESSAGE(!name.startsWith(QStringLiteral("double_bass")), name.toStdString());
        }
    }
    CHECK(files > 200);
}
