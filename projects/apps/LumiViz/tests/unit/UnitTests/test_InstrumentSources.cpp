/**
 ****************************************************************************************
 * @file   test_InstrumentQuellen.cpp
 * @brief  Stufe 34f-2: der Waechter der Quellen — kein Wert einer mitgelieferten `.lvinst` aus einer Quelle, deren
 *         Werte nicht ausgeliefert werden duerfen; jeder Schluessel steht im Register; jede benutzte Quelle mit Pflicht
 *         zur Nennung steht in `instruments/CREDITS.md` (docs/audio/Instrumente_IC_Konzept.md IK2-12 a, WZ1 a, WZ2 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Liest vom Arbeitsordner aus (die Test-Exe aus dem Projekt-Root starten): `asset/loop/instrument_quellen.json`, jede
 * `asset/loop/instruments/*.lvinst` und `asset/loop/instruments/CREDITS.md`. Gesehen werden je Instrument die
 * Schluessel der Kurven einer Kern-Schicht (`coreParams.<name>.sources`, Fassung 22) und die der Werte ohne Kurve
 * (`coreSources.<name>`, Fassung 23, QM1 a) — jeder Wert der Tafel muss dort stehen. Rot: ein unbekannter Schluessel,
 * eine Quelle mit `shippable: false`, ein Wert ohne Schluessel, eine Pflichtquelle, die in `CREDITS.md` fehlt — dann
 * `python asset/loop/make_instrument_credits.py` (schreibt die Datei ab der Marke neu).
 *
 * **Schreiben** (QM1 a): `LUMIVIZ_KERN_QUELLEN_SCHREIBEN=1` liest jede mitgelieferte Kern-Datei, setzt die Quellen der
 * Werte ohne Kurve aus der Vorlage gleichen Namens (`membrane`, `bar`; sonst die der Tafel) und schreibt sie mit dem
 * Schreiber des Programms — **ohne neu zu stimmen** (Werte, Abdruecke und Bezug bleiben; der Diff ist nur die Fassung
 * und `coreSources`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

/// Je Schluessel, wo er benutzt wird; dazu die Fehler einer `.lvinst` (als JSON) gegen das Register.
struct Check
{
    std::map<std::string, std::set<std::string>> used;
    std::vector<std::string> errorText;
};

void checkKeys(const Register& r, const std::string& wo, const std::vector<std::string>& sources, Check& p)
{
    for (const std::string& key : sources)
    {
        p.used[key].insert(wo);
        const auto it = r.find(key);
        if (it == r.end())
            p.errorText.push_back(wo + ": nennt '" + key + "', das nicht im Register steht");
        else if (!it->second.shippable)
            p.errorText.push_back(wo + ": stammt aus '" + key + "' - daraus darf nichts ausgeliefert werden");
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
            const std::string wo = name + " " + it.key().toStdString();
            std::vector<std::string> sources;
            for (const QJsonValue& q : object.value(QStringLiteral("sources")).toArray()) sources.push_back(q.toString().toStdString());
            if (sources.empty()) p.errorText.push_back(wo + ": nennt keine Quelle");
            checkKeys(r, wo, sources, p);
        }
        // QM1 a: die Werte ohne Kurve — jeder Wert der Tafel steht in `coreSources` mit seinen Quellen
        const lumi::core_models::CoreType* type = lumi::core_models::cores().type(core);
        if (type == nullptr)
        {
            p.errorText.push_back(name + ": unbekannter Kern '" + core + "'");
            continue;
        }
        const QJsonObject sourcesPerValue = layer.value(QStringLiteral("coreSources")).toObject();
        for (const lumi::core_models::ParameterSpec& a : type->table.values)
        {
            if (a.art == lumi::core_models::ValueKind::Curve) continue;
            const std::string wo = name + " " + a.name;
            const QString key = QString::fromStdString(a.name);
            if (!sourcesPerValue.contains(key))
            {
                p.errorText.push_back(wo + ": fehlt in coreSources");
                continue;
            }
            std::vector<std::string> sources;
            for (const QJsonValue& q : sourcesPerValue.value(key).toArray()) sources.push_back(q.toString().toStdString());
            if (sources.empty()) p.errorText.push_back(wo + ": nennt keine Quelle");
            checkKeys(r, wo, sources, p);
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
    // die Eintraege aus IC §3, die nichts ausliefern lassen (IK2-12 a), und die eigene Vorgabe
    REQUIRE(r.count("tu-note-violine") == 1);
    CHECK_FALSE(r.at("tu-note-violine").shippable);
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
    CHECK(withCore >= 1);  // heute der Fluegel
    // jede benutzte Pflichtquelle steht in CREDITS.md (sonst: python asset/loop/make_instrument_credits.py)
    QFile c(kCredits);
    REQUIRE_MESSAGE(c.open(QIODevice::ReadOnly), "asset/loop/instruments/CREDITS.md missing — make_instrument_credits.py");
    const std::string credits = QString::fromUtf8(c.readAll()).toStdString();
    std::vector<std::string> missing;
    for (const auto& [key, wo] : p.used)
        if (const auto it = r.find(key); it != r.end() && it->second.creditRequired && credits.find(it->second.credit) == std::string::npos)
            missing.push_back(key + " (" + *wo.begin() + ")");
    CHECK_MESSAGE(missing.empty(), "missing in instruments/CREDITS.md — python asset/loop/make_instrument_credits.py:" << joined(missing));
}

TEST_CASE("Instrument sources 34f: the guard turns red on an ND source; on an unknown key and without a source")
{
    const Register r = readRegister();
    REQUIRE(!r.empty());
    // QM1 a: die Werte ohne Kurve des Fluegels mit der eigenen Vorgabe; `wert` bekommt `wertQuellen`
    const auto withSources = [](const QJsonArray& sources, const QString& object = {}, const QJsonArray& valueSources = {}) {
        QJsonObject curve{{QStringLiteral("points"), QJsonArray{QJsonArray{21, 1.0}}}, {QStringLiteral("sources"), sources}};
        QJsonObject perValue;
        for (const lumi::core_models::ParameterSpec& a : lumi::core_models::cores().type("hammerString")->table.values)
            if (a.art != lumi::core_models::ValueKind::Curve) perValue[QString::fromStdString(a.name)] = QJsonArray{QStringLiteral("lumiviz")};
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
    CHECK(errorsOf(withSources({QStringLiteral("salamander"), QStringLiteral("tu-note-violine")})).find("darf nichts ausgeliefert") !=
          std::string::npos);
    CHECK(errorsOf(withSources({QStringLiteral("gibt-es-nicht")})).find("nicht im Register") != std::string::npos);
    CHECK(errorsOf(withSources({})).find("nennt keine Quelle") != std::string::npos);
    // QM1 a: die Werte ohne Kurve — ND-Quelle, unbekannt, leer, fehlend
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

/// Die Werte mit den Quellen, die eine mitgelieferte Kern-Datei tragen soll (QM1 a): die der Vorlage gleichen Namens
/// (`membrane`, `bar`), sonst die Vorgaben der Tafel (der Fluegel).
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
    // S192 (34j-8): jede Kern-Datei gegen ihre eigene Vorlage — die Tafel traegt nur die Quellen der ersten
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
    return kn::defaults(kn::cores().type(core)->table);
}

}  // namespace

TEST_CASE("Instrument sources QM1 a: the core files carry the sources of their preset")
{
    namespace kn = lumi::core_models;
    const bool write = qEnvironmentVariableIntValue("LUMIVIZ_KERN_QUELLEN_SCHREIBEN") == 1;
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
            // ohne neu zu stimmen: nur der Block `coreSources` (die Werte, Abdruecke und der Bezug bleiben, wie sie sind);
            // seit KL4 a (Fassung 24) dazu Werte, die der Datei fehlen, aus der Vorlage (am Fluegel `noteMin`/`noteMax`)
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
                          "stale — LUMIVIZ_KERN_QUELLEN_SCHREIBEN=1, then instrument_catalog.py and make_instrument_credits.py");
        }
        if (!coreFile) continue;
        ++withCore;
        // KL4 a (Fassung 24): kein Umfang im Block `keyboard`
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
        // und das Programm liest sie so: je Wert ohne Kurve die Quellen der Datei
        lumi::loop::Instrument actual;
        REQUIRE(lumi::loop::fromJson(o, actual));
        for (const lumi::loop::Layer& s : actual.layers)
        {
            if (!lumi::loop::isCoreLayer(s)) continue;
            const kn::ParameterTable& table = kn::cores().type(s.coreName.toStdString())->table;
            const kn::Values target = expectedOf(table.core, QFileInfo(d).completeBaseName().toStdString());
            for (const kn::ParameterSpec& a : table.values)
            {
                if (a.art == kn::ValueKind::Curve) continue;
                CAPTURE(a.name);
                REQUIRE(s.coreValues.sourcesOf(a.name) != nullptr);
                CHECK(*s.coreValues.sourcesOf(a.name) == *target.sourcesOf(a.name));
            }
        }
    }
    CHECK(withCore == 36);  // S302 (31h-1): dazu grand_piano_glass, grand_piano_glass_thin; S274 (34m-9): dazu alphorn; S273 (34m-9): dazu trombone, trumpet; S262: dazu classical_guitar_6d (GS-4-1 a); S244 (34k-9): die fuenf Zupfinstrumente des Kerns pluckedString; S192: dazu accordion, harmonium, melodica, harmonica (34j-8); S181: dazu upright_piano, honky_tonk_piano, electric_grand_piano, clavinet_modal (34i); S180: grand_piano, neun Stabspiele (34g), sieben Trommeln (34h)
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
    // die Tafel traegt die der ersten Vorlage (Tom): dort ist der Kessel die eigene Vorgabe
    CHECK(kn::findSpec(table, "shellVolume")->sources == std::vector<std::string>{"lumiviz"});
    // die Quellen zaehlen nicht zum Vergleich (wie die Herkunft einer Kurve)
    kn::Values without = w;
    without.sources.clear();
    CHECK(without == w);
    // richten: fehlende aus der Tafel, vorhandene bleiben, in der Reihenfolge der Tafel, keine an Kurven und Listeneintraegen
    without.setSources("velocityMax", {"torin2014"});
    without.setSources("gibtEsNicht", {"lumiviz"});
    CHECK(kn::sanitizeValues(table, without).empty());  // eine Quelle zu einem unbekannten Namen faellt still weg (kein Wert)
    REQUIRE(without.sourcesOf("velocityMax") != nullptr);
    CHECK(*without.sourcesOf("velocityMax") == std::vector<std::string>{"torin2014"});
    CHECK(*without.sourcesOf("shellVolume") == std::vector<std::string>{"lumiviz"});
    CHECK(without.sourcesOf("gibtEsNicht") == nullptr);
    std::size_t withoutCurve = 0;
    for (const kn::ParameterSpec& a : table.values) withoutCurve += a.art != kn::ValueKind::Curve ? 1 : 0;
    CHECK(without.sources.size() == withoutCurve);
    for (const kn::Values& e : without.list("heads").entries) CHECK(e.sources.empty());
    // die Datei: `coreSources` hin und zurueck, auch leer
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
    // die Dateien kommen mit 34j-8; bis dahin prueft der Waechter die Vorlagen selbst — jede Kurve je Taste und jeder
    // Wert ohne Kurve nennt bekannte, auslieferbare Quellen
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
