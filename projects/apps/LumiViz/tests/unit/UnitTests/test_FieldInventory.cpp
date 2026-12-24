/**
 ****************************************************************************************
 * @file   test_FieldInventory.cpp
 * @brief  Field inventory of all node types (node parameter concept, strand E/F)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 *
 * @details
 * Strand E (§9) needs the answer to "which fields exist at all?" —
 * and **by machine**, not copied out by hand. This file generates it
 * generically: it visits EVERY alternative of `EffectParams`, constructs it
 * with defaults, serializes it with `nodeToJson` and lists the fields with
 * `nodepresets::fieldNames()` — that is, with exactly the same source from which
 * the default settings and the field selection in the panel live. A new node type
 * or a new field thus appears without a line of maintenance here.
 *
 * The result is a **golden** under `asset/calibration/fields/inventory.json`:
 * | Purpose | who reads it |
 * |---|---|
 * | Target list of the field presets (§9) | `make_field_probes.py` |
 * | Gate against fields without a tooltip (§10) | later, same file |
 * | Guard against silent field changes | this test |
 *
 * Rewrite (after an intended change):
 * set `LUMIVIZ_UPDATE_FIELD_INVENTORY=1` and run the suite once.
 * The comparison normalizes line endings so that `core.autocrlf` does not break it.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QByteArray>
#include <QFile>
#include <QtGlobal>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace lumi::multieffect;
namespace np = lumi::multieffect::nodepresets;

namespace
{

/// Repo root from the path of THIS file (like test_ChainSerializer/test_NodePresetStore).
std::filesystem::path repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return p;
}

std::filesystem::path goldenPath()
{
    return repoRoot() / "asset" / "calibration" / "fields" / "inventory.json";
}

/**
 * Short name of the JSON kind. The preset generator decides by it HOW it
 * changes a field — a number gets a different counter-value than a text
 * (script field) or a list (color table, kernel).
 */
const char* valueKind(const QJsonValue& v)
{
    switch (v.type())
    {
    case QJsonValue::Bool:   return "bool";
    case QJsonValue::Double: return "zahl";
    case QJsonValue::String: return "text";
    case QJsonValue::Array:  return "liste";
    case QJsonValue::Object: return "objekt";
    case QJsonValue::Null:   return "null";
    default:                 return "unbekannt";
    }
}

/// Inventory of ONE type: key, display name, fields with default value and kind.
QJsonObject inventoryFor(const EffectParams& params)
{
    ChainNode tmp;
    tmp.params = params;
    const QJsonObject node = nodeToJson(tmp);

    QJsonArray fields;
    for (const QString& name : np::fieldNames(params))
    {
        const QJsonValue v = node.value(name);
        QJsonObject f;
        f[QStringLiteral("name")] = name;
        f[QStringLiteral("art")] = QLatin1String(valueKind(v));
        f[QStringLiteral("default")] = v;
        if (v.isArray()) f[QStringLiteral("laenge")] = v.toArray().size();
        fields.append(f);
    }

    QJsonObject out;
    out[QStringLiteral("typkey")] = effectTypeKey(params);
    out[QStringLiteral("name")] = QString::fromLatin1(effectTypeName(params));
    out[QStringLiteral("felder")] = fields;
    return out;
}

/**
 * Visits every alternative of the variant. The fold expression over the
 * index sequence is the only place that means "all types" — there is
 * deliberately NO enumeration here that one could forget to maintain.
 */
template <std::size_t... I>
std::vector<QJsonObject> buildAll(std::index_sequence<I...>)
{
    std::vector<QJsonObject> v;
    v.reserve(sizeof...(I));
    (v.push_back(inventoryFor(EffectParams(std::in_place_index<I>))), ...);
    std::sort(v.begin(), v.end(), [](const QJsonObject& a, const QJsonObject& b) {
        return a.value(QStringLiteral("typkey")).toString()
               < b.value(QStringLiteral("typkey")).toString();
    });
    return v;
}

std::vector<QJsonObject> allTypes()
{
    return buildAll(std::make_index_sequence<std::variant_size_v<EffectParams>>{});
}

/// The inventory as file content (sorted, so that the golden diff means something).
QByteArray renderInventory(const std::vector<QJsonObject>& types)
{
    QJsonArray arr;
    int fieldCount = 0;
    for (const QJsonObject& o : types)
    {
        arr.append(o);
        fieldCount += o.value(QStringLiteral("felder")).toArray().size();
    }

    QJsonObject sum;
    sum[QStringLiteral("typen")] = static_cast<int>(types.size());
    sum[QStringLiteral("felder")] = fieldCount;

    QJsonObject doc;
    doc[QStringLiteral("schema")] = 1;
    doc[QStringLiteral("summe")] = sum;
    doc[QStringLiteral("typen")] = arr;
    return QJsonDocument(doc).toJson(QJsonDocument::Indented);
}

/// Align line endings — otherwise `core.autocrlf` decides between green and red.
QByteArray normalizeEol(QByteArray in)
{
    in.replace("\r\n", "\n");
    return in;
}

} // namespace

TEST_CASE("Field inventory: every node type has its own type key that is not empty")
{
    const std::vector<QJsonObject> types = allTypes();
    CHECK(types.size() == std::variant_size_v<EffectParams>);

    std::set<QString> seen;
    for (const QJsonObject& o : types)
    {
        const QString key = o.value(QStringLiteral("typkey")).toString();
        const QString name = o.value(QStringLiteral("name")).toString();
        CHECK_MESSAGE(!key.isEmpty(), "type without a key: " << name.toStdString());
        // A duplicate key means: two types share one store —
        // default settings and field presets would end up in the same folder.
        CHECK_MESSAGE(seen.insert(key).second,
                      "type key assigned twice: " << key.toStdString()
                                                         << " (" << name.toStdString() << ")");
    }
}

TEST_CASE("Field inventory: every field survives the round trip")
{
    // Struct -> JSON -> struct -> JSON. Because the first JSON names EVERY field,
    // no old-format branch takes effect; what is checked is only whether writer and
    // reader know the same field. A field that only the writer knows
    // is noticed here — and such a field would be adjustable in the panel but
    // lost when saving.
    //
    // The DEFAULTS are no longer the subject of a runtime test: since the
    // SSOT rebuild (S56) the deserializer takes them from the struct
    // (`getInt(o, "x", p.x)`), so there is no second source any more. That is guarded
    // statically in the harvester. A test with an EMPTY JSON would even be
    // misleading here: it triggers the old-format migrations, and those
    // then compute from missing values (finding S56).
    for (const QJsonObject& type : allTypes())
    {
        const QString key = type.value(QStringLiteral("typkey")).toString();

        QJsonObject first;
        first[QStringLiteral("type")] = key;
        for (const QJsonValue& f : type.value(QStringLiteral("felder")).toArray())
            first[f.toObject().value(QStringLiteral("name")).toString()] =
                f.toObject().value(QStringLiteral("default"));

        QStringList report;
        const QJsonObject second = nodeToJson(nodeFromJson(first, &report));

        for (const QJsonValue& f : type.value(QStringLiteral("felder")).toArray())
        {
            const QString name = f.toObject().value(QStringLiteral("name")).toString();
            CHECK_MESSAGE(second.value(name) == first.value(name),
                          "field does not survive the round trip: "
                              << key.toStdString() << "." << name.toStdString());
        }
    }
}

TEST_CASE("Field inventory: the golden is up to date")
{
    const QByteArray now = renderInventory(allTypes());
    const std::filesystem::path path = goldenPath();
    const std::string pathStr = path.string();

    if (qEnvironmentVariableIsSet("LUMIVIZ_UPDATE_FIELD_INVENTORY"))
    {
        std::filesystem::create_directories(path.parent_path());
        QFile out(QString::fromStdString(pathStr));
        REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(out.write(now) == now.size());
        out.close();
        MESSAGE("Field inventory written anew: " << pathStr);
    }

    QFile in(QString::fromStdString(pathStr));
    REQUIRE_MESSAGE(in.open(QIODevice::ReadOnly),
                    "Field inventory missing — run once with LUMIVIZ_UPDATE_FIELD_INVENTORY=1 "
                    "to create it: "
                        << pathStr);
    const QByteArray golden = in.readAll();
    in.close();

    CHECK_MESSAGE(normalizeEol(golden) == normalizeEol(now),
                  "Field inventory deviates from the golden. If the change is intended, run once "
                  "with LUMIVIZ_UPDATE_FIELD_INVENTORY=1 and commit the file "
                  "as well: "
                      << pathStr);
}
