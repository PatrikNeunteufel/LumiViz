/**
 * @file CoreFile.cpp
 * @brief Loop: `coreParams` according to the parameter table (34d, IK2-4 a)
 */
#include "loop/CoreFile.hpp"

#include <QJsonArray>
#include <QString>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace lumi::loop
{

namespace
{

QString text(std::string_view s)
{
    return QString::fromUtf8(s.data(), static_cast<qsizetype>(s.size()));
}

QJsonArray pairsToJson(const std::vector<core_models::NoteValue>& pairs)
{
    QJsonArray list;
    for (const core_models::NoteValue& p : pairs) list.append(QJsonArray{p.note, p.value});
    return list;
}

std::vector<core_models::NoteValue> pairsFrom(const QJsonValue& value)
{
    std::vector<core_models::NoteValue> pairs;
    for (const QJsonValue& entry : value.toArray())
    {
        const QJsonArray pair = entry.toArray();
        if (pair.size() != 2 || !pair[0].isDouble() || !pair[1].isDouble()) continue;
        pairs.push_back(core_models::NoteValue{pair[0].toInt(), pair[1].toDouble()});
    }
    return pairs;
}

QJsonObject specsToJson(const std::vector<core_models::ParameterSpec>& specs, const core_models::Values& values);
core_models::Values specsFromJson(const std::vector<core_models::ParameterSpec>& specs, const QJsonObject& o);

QJsonValue valueToJson(const core_models::ParameterSpec& a, const core_models::Value& w)
{
    switch (a.kind)
    {
    case core_models::ValueKind::Number:
        if (const auto* z = std::get_if<double>(&w)) return *z;
        break;
    case core_models::ValueKind::Integer:
        if (const auto* g = std::get_if<std::int64_t>(&w)) return static_cast<qint64>(*g);
        break;
    case core_models::ValueKind::Switch:
        if (const auto* b = std::get_if<bool>(&w)) return *b;
        break;
    case core_models::ValueKind::Choice:
        if (const auto* s = std::get_if<std::string>(&w)) return QString::fromStdString(*s);
        break;
    case core_models::ValueKind::Curve:
        if (const auto* k = std::get_if<core_models::Curve>(&w)) return curveToJson(*k);
        break;
    case core_models::ValueKind::List:
        if (const auto* l = std::get_if<core_models::List>(&w))
        {
            QJsonArray entries;
            for (const core_models::Values& e : l->entries) entries.append(specsToJson(a.fields, e));
            return entries;
        }
        break;
    }
    return QJsonValue();  // a kind that does not match: null — on reading the value is then missing
}

bool valueFromJson(const core_models::ParameterSpec& a, const QJsonValue& v, core_models::Value& w)
{
    switch (a.kind)
    {
    case core_models::ValueKind::Number:
        if (!v.isDouble()) return false;
        w = v.toDouble();
        return true;
    case core_models::ValueKind::Integer:
    {
        if (!v.isDouble()) return false;
        const double d = v.toDouble();
        if (d != std::floor(d)) return false;
        w = static_cast<std::int64_t>(v.toInteger());
        return true;
    }
    case core_models::ValueKind::Switch:
        if (!v.isBool()) return false;
        w = v.toBool();
        return true;
    case core_models::ValueKind::Choice:
        if (!v.isString()) return false;
        w = v.toString().toStdString();
        return true;
    case core_models::ValueKind::Curve:
        if (!v.isObject()) return false;
        w = curveFromJson(v);
        return true;
    case core_models::ValueKind::List:
    {
        if (!v.isArray()) return false;
        core_models::List l;
        for (const QJsonValue& e : v.toArray()) l.entries.push_back(specsFromJson(a.fields, e.toObject()));
        w = std::move(l);
        return true;
    }
    }
    return false;
}

QJsonObject specsToJson(const std::vector<core_models::ParameterSpec>& specs, const core_models::Values& values)
{
    QJsonObject o;
    for (const core_models::ParameterSpec& a : specs)
        if (const core_models::Value* w = values.find(a.name)) o[QString::fromStdString(a.name)] = valueToJson(a, *w);
    return o;
}

core_models::Values specsFromJson(const std::vector<core_models::ParameterSpec>& specs, const QJsonObject& o)
{
    core_models::Values values;
    for (const core_models::ParameterSpec& a : specs)
    {
        const QJsonValue v = o.value(QString::fromStdString(a.name));
        core_models::Value w;
        if (valueFromJson(a, v, w)) values.fields.emplace_back(a.name, std::move(w));
    }
    // what the parameter table does not know is read as well — `sanitizeValues` reports it (as a number, so that the
    // name is kept)
    for (auto it = o.begin(); it != o.end(); ++it)
    {
        const std::string name = it.key().toStdString();
        const bool known = std::any_of(specs.begin(), specs.end(), [&](const core_models::ParameterSpec& a) { return a.name == name; });
        if (!known) values.fields.emplace_back(name, it.value().toDouble(0.0));
    }
    return values;
}

/// WZ1 a: the keys of the sources, always written (even if empty)
QJsonArray keysToJson(const std::vector<std::string>& sources)
{
    QJsonArray a;
    for (const std::string& q : sources) a.append(QString::fromStdString(q));
    return a;
}

std::vector<std::string> keysFromJson(const QJsonValue& v)
{
    std::vector<std::string> sources;
    for (const QJsonValue& q : v.toArray()) sources.push_back(q.toString().toStdString());
    return sources;
}

}  // namespace

QJsonObject curveToJson(const core_models::Curve& curve)
{
    return QJsonObject{{QStringLiteral("points"), pairsToJson(curve.points)},
                       {QStringLiteral("overrides"), pairsToJson(curve.deviations)},
                       {QStringLiteral("evidence"), text(core_models::evidenceLevelName(curve.evidenceLevel))},
                       {QStringLiteral("source"), QString::fromStdString(curve.origin)},
                       {QStringLiteral("sources"), keysToJson(curve.sources)}};
}

core_models::Curve curveFromJson(const QJsonValue& value)
{
    const QJsonObject o = value.toObject();
    core_models::Curve curve;
    curve.points = pairsFrom(o.value(QStringLiteral("points")));
    curve.deviations = pairsFrom(o.value(QStringLiteral("overrides")));
    curve.evidenceLevel = core_models::EvidenceLevel::Open;
    (void)core_models::evidenceLevelFromName(o.value(QStringLiteral("evidence")).toString().toStdString(), curve.evidenceLevel);
    curve.origin = o.value(QStringLiteral("source")).toString().toStdString();
    curve.sources = keysFromJson(o.value(QStringLiteral("sources")));
    return curve;
}

QJsonObject sourcesToJson(const core_models::ParameterTable& table, const core_models::Values& values)
{
    QJsonObject o;
    for (const core_models::ParameterSpec& a : table.values)
    {
        if (a.kind == core_models::ValueKind::Curve) continue;
        const std::vector<std::string>* q = values.sourcesOf(a.name);
        o[QString::fromStdString(a.name)] = keysToJson(q != nullptr ? *q : std::vector<std::string>{});
    }
    return o;
}

void sourcesFromJson(const core_models::ParameterTable& table, const QJsonObject& o, core_models::Values& values)
{
    for (const core_models::ParameterSpec& a : table.values)
    {
        if (a.kind == core_models::ValueKind::Curve) continue;
        const QString name = QString::fromStdString(a.name);
        if (o.contains(name)) values.setSources(a.name, keysFromJson(o.value(name)));
    }
}

core_models::ParameterTable perBodyTable(const core_models::CoreType& type)
{
    core_models::ParameterTable own = type.table;
    std::erase_if(own.values, [&](const core_models::ParameterSpec& a) { return std::find(type.perBody.begin(), type.perBody.end(), a.name) == type.perBody.end(); });
    return own;
}

QJsonObject valuesToJson(const core_models::ParameterTable& table, const core_models::Values& values)
{
    QJsonObject o = specsToJson(table.values, values);
    if (!values.tunedFrom.empty())
    {
        QJsonObject tuned;
        for (const auto& [name, fingerprint] : values.tunedFrom) tuned[QString::fromStdString(name)] = QString::fromStdString(fingerprint);
        o[QStringLiteral("tuned")] = tuned;
    }
    return o;
}

core_models::Values valuesFromJson(const core_models::ParameterTable& table, const QJsonObject& o)
{
    QJsonObject without = o;
    without.remove(QStringLiteral("tuned"));
    core_models::Values values = specsFromJson(table.values, without);
    const QJsonObject tuned = o.value(QStringLiteral("tuned")).toObject();
    for (auto it = tuned.begin(); it != tuned.end(); ++it)
        values.rememberFingerprint(it.key().toStdString(), it.value().toString().toStdString());
    return values;
}

}  // namespace lumi::loop
