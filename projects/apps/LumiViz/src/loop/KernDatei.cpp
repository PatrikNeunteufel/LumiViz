/**
 * @file KernDatei.cpp
 * @brief Loop: `coreParams` nach der Tafel (34d, IK2-4 a)
 */
#include "loop/KernDatei.hpp"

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

QJsonArray paareAlsJson(const std::vector<core_models::NoteValue>& paare)
{
    QJsonArray liste;
    for (const core_models::NoteValue& p : paare) liste.append(QJsonArray{p.note, p.value});
    return liste;
}

std::vector<core_models::NoteValue> paareAus(const QJsonValue& wert)
{
    std::vector<core_models::NoteValue> paare;
    for (const QJsonValue& eintrag : wert.toArray())
    {
        const QJsonArray paar = eintrag.toArray();
        if (paar.size() != 2 || !paar[0].isDouble() || !paar[1].isDouble()) continue;
        paare.push_back(core_models::NoteValue{paar[0].toInt(), paar[1].toDouble()});
    }
    return paare;
}

QJsonObject angabenAlsJson(const std::vector<core_models::ParameterSpec>& angaben, const core_models::Values& werte);
core_models::Values angabenAusJson(const std::vector<core_models::ParameterSpec>& angaben, const QJsonObject& o);

QJsonValue wertAlsJson(const core_models::ParameterSpec& a, const core_models::Value& w)
{
    switch (a.art)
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
        if (const auto* k = std::get_if<core_models::Curve>(&w)) return kurveAlsJson(*k);
        break;
    case core_models::ValueKind::List:
        if (const auto* l = std::get_if<core_models::List>(&w))
        {
            QJsonArray eintraege;
            for (const core_models::Values& e : l->entries) eintraege.append(angabenAlsJson(a.fields, e));
            return eintraege;
        }
        break;
    }
    return QJsonValue();  // eine Art, die nicht passt: null — beim Lesen fehlt der Wert dann
}

bool wertAusJson(const core_models::ParameterSpec& a, const QJsonValue& v, core_models::Value& w)
{
    switch (a.art)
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
        w = kurveAusJson(v);
        return true;
    case core_models::ValueKind::List:
    {
        if (!v.isArray()) return false;
        core_models::List l;
        for (const QJsonValue& e : v.toArray()) l.entries.push_back(angabenAusJson(a.fields, e.toObject()));
        w = std::move(l);
        return true;
    }
    }
    return false;
}

QJsonObject angabenAlsJson(const std::vector<core_models::ParameterSpec>& angaben, const core_models::Values& werte)
{
    QJsonObject o;
    for (const core_models::ParameterSpec& a : angaben)
        if (const core_models::Value* w = werte.find(a.name)) o[QString::fromStdString(a.name)] = wertAlsJson(a, *w);
    return o;
}

core_models::Values angabenAusJson(const std::vector<core_models::ParameterSpec>& angaben, const QJsonObject& o)
{
    core_models::Values werte;
    for (const core_models::ParameterSpec& a : angaben)
    {
        const QJsonValue v = o.value(QString::fromStdString(a.name));
        core_models::Value w;
        if (wertAusJson(a, v, w)) werte.fields.emplace_back(a.name, std::move(w));
    }
    // was die Tafel nicht kennt, wird mitgelesen — `richteWerte` meldet es (als Zahl, damit der Name erhalten bleibt)
    for (auto it = o.begin(); it != o.end(); ++it)
    {
        const std::string name = it.key().toStdString();
        const bool bekannt = std::any_of(angaben.begin(), angaben.end(), [&](const core_models::ParameterSpec& a) { return a.name == name; });
        if (!bekannt) werte.fields.emplace_back(name, it.value().toDouble(0.0));
    }
    return werte;
}

/// WZ1 a: die Schluessel der Quellen, immer geschrieben (auch leer)
QJsonArray schluesselAlsJson(const std::vector<std::string>& quellen)
{
    QJsonArray a;
    for (const std::string& q : quellen) a.append(QString::fromStdString(q));
    return a;
}

std::vector<std::string> schluesselAusJson(const QJsonValue& v)
{
    std::vector<std::string> quellen;
    for (const QJsonValue& q : v.toArray()) quellen.push_back(q.toString().toStdString());
    return quellen;
}

}  // namespace

QJsonObject kurveAlsJson(const core_models::Curve& kurve)
{
    return QJsonObject{{QStringLiteral("points"), paareAlsJson(kurve.points)},
                       {QStringLiteral("overrides"), paareAlsJson(kurve.deviations)},
                       {QStringLiteral("evidence"), text(core_models::evidenceLevelName(kurve.evidenceLevel))},
                       {QStringLiteral("source"), QString::fromStdString(kurve.origin)},
                       {QStringLiteral("sources"), schluesselAlsJson(kurve.sources)}};
}

core_models::Curve kurveAusJson(const QJsonValue& wert)
{
    const QJsonObject o = wert.toObject();
    core_models::Curve kurve;
    kurve.points = paareAus(o.value(QStringLiteral("points")));
    kurve.deviations = paareAus(o.value(QStringLiteral("overrides")));
    kurve.evidenceLevel = core_models::EvidenceLevel::Open;
    (void)core_models::evidenceLevelFromName(o.value(QStringLiteral("evidence")).toString().toStdString(), kurve.evidenceLevel);
    kurve.origin = o.value(QStringLiteral("source")).toString().toStdString();
    kurve.sources = schluesselAusJson(o.value(QStringLiteral("sources")));
    return kurve;
}

QJsonObject quellenAlsJson(const core_models::ParameterTable& tafel, const core_models::Values& werte)
{
    QJsonObject o;
    for (const core_models::ParameterSpec& a : tafel.values)
    {
        if (a.art == core_models::ValueKind::Curve) continue;
        const std::vector<std::string>* q = werte.sourcesOf(a.name);
        o[QString::fromStdString(a.name)] = schluesselAlsJson(q != nullptr ? *q : std::vector<std::string>{});
    }
    return o;
}

void quellenAusJson(const core_models::ParameterTable& tafel, const QJsonObject& o, core_models::Values& werte)
{
    for (const core_models::ParameterSpec& a : tafel.values)
    {
        if (a.art == core_models::ValueKind::Curve) continue;
        const QString name = QString::fromStdString(a.name);
        if (o.contains(name)) werte.setSources(a.name, schluesselAusJson(o.value(name)));
    }
}

QJsonObject werteAlsJson(const core_models::ParameterTable& tafel, const core_models::Values& werte)
{
    QJsonObject o = angabenAlsJson(tafel.values, werte);
    if (!werte.tunedFrom.empty())
    {
        QJsonObject gestimmt;
        for (const auto& [name, abdruck] : werte.tunedFrom) gestimmt[QString::fromStdString(name)] = QString::fromStdString(abdruck);
        o[QStringLiteral("tuned")] = gestimmt;
    }
    return o;
}

core_models::Values werteAusJson(const core_models::ParameterTable& tafel, const QJsonObject& o)
{
    QJsonObject ohne = o;
    ohne.remove(QStringLiteral("tuned"));
    core_models::Values werte = angabenAusJson(tafel.values, ohne);
    const QJsonObject gestimmt = o.value(QStringLiteral("tuned")).toObject();
    for (auto it = gestimmt.begin(); it != gestimmt.end(); ++it)
        werte.rememberFingerprint(it.key().toStdString(), it.value().toString().toStdString());
    return werte;
}

}  // namespace lumi::loop
