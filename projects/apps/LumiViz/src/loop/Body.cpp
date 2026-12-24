/**
 * @file Body.cpp
 * @brief The file `.lvinstbody` (stage 31c-5d, BM3 a)
 */

#include "loop/Body.hpp"

#include "loop/BodyBuildPlan.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <complex>

namespace lumi::loop
{

namespace
{

using body::Body;
using body::ModeInBody;
using body::StatisticalPart;

QString text(const std::string& s)
{
    return QString::fromStdString(s);
}

std::string text(const QJsonValue& v)
{
    return v.toString().toStdString();
}

QJsonArray numbersToJson(const std::vector<double>& numbers)
{
    QJsonArray a;
    for (const double z : numbers) a.append(z);
    return a;
}

bool numbersFromJson(const QJsonValue& v, std::vector<double>& numbers)
{
    numbers.clear();
    for (const QJsonValue& e : v.toArray())
    {
        if (!e.isDouble()) return false;
        numbers.push_back(e.toDouble());
    }
    return true;
}

QJsonArray complexToJson(const std::vector<std::complex<double>>& numbers)
{
    QJsonArray a;
    for (const auto& z : numbers) a.append(QJsonArray{z.real(), z.imag()});
    return a;
}

bool complexFromJson(const QJsonValue& v, std::vector<std::complex<double>>& numbers)
{
    numbers.clear();
    for (const QJsonValue& e : v.toArray())
    {
        const QJsonArray p = e.toArray();
        if (p.size() != 2 || !p[0].isDouble() || !p[1].isDouble()) return false;
        numbers.emplace_back(p[0].toDouble(), p[1].toDouble());
    }
    return true;
}

}  // namespace

QJsonObject alsJson(const Body& k)
{
    QJsonArray keys;
    for (const int t : k.bridgeKeys) keys.append(t);
    QJsonArray bridges;
    for (std::size_t p = 0; p < k.bridgeKeys.size(); ++p) bridges.append(k.bridgeOf(p));
    QJsonArray places;
    for (const std::string& o : k.listeningPoints) places.append(text(o));
    QJsonArray modes;
    for (const ModeInBody& m : k.modes)
    {
        modes.append(QJsonObject{
            {QStringLiteral("f"), m.frequencyHz},
            {QStringLiteral("eta"), m.lossFactor},
            {QStringLiteral("airShare"), m.airShare},
            {QStringLiteral("springShare"), m.springShare},  // KQ53 a (version 6): always written
            {QStringLiteral("tubeShare"), m.tubeShare},     // KQ59 a, KQ63 a (version 7): always written
            {QStringLiteral("airLoss"), m.airLoss},      // KQ71 a (version 8): always written
            {QStringLiteral("materialShares"), numbersToJson(m.materialShare)},
            {QStringLiteral("bridge"), numbersToJson(m.atBridgePoint)},
            {QStringLiteral("bridgeAngle"), m.bridgeAngleDegrees},  // KQ35-2 a (version 5): always written
            {QStringLiteral("radiation"), complexToJson(m.radiation)},
        });
    }
    QJsonArray materialNames;
    for (std::size_t w = 0; w < k.materialNames.size(); ++w)
        materialNames.append(QJsonObject{{QStringLiteral("name"), text(k.materialNames[w])},
                                      {QStringLiteral("lossFactor"), w < k.materialLoss.size() ? k.materialLoss[w] : 0.0}});
    const StatisticalPart& s = k.statistics;
    const body::Calculation& r = k.calculation;
    return QJsonObject{
        {QStringLiteral("format"), QLatin1String(kBodyFormat)},
        {QStringLiteral("version"), body::kBodyVersion},
        {QStringLiteral("title"), text(k.title)},
        {QStringLiteral("description"), text(k.description)},
        {QStringLiteral("units"),
         k.origin == body::Origin::Measurement
             ? QStringLiteral("f in Hz; eta loss factor; bridge: mode shape at the bridge point along the direction of "
                              "bridgeAngle, 1/sqrt(kg) (modal mass 1/value^2); bridgeAngle: direction in which the mode "
                              "moves the bridge, degrees from the normal of the top plate, across the strings (normal "
                              "component bridge * cos, in-plane component bridge * sin; 90 = in-plane only); radiation: "
                              "complex pressure per modal acceleration at the listening point, sqrt(kg)/m^2 (fitted to "
                              "the measured pressure per force)")
             : QStringLiteral("f in Hz; eta loss factor; bridge: mode shape at the bridge point along the direction of "
                              "bridgeAngle, 1/sqrt(kg) (modal mass 1/value^2); bridgeAngle: direction in which the mode "
                              "moves the bridge, degrees from the normal of the plate (0 for a body from a plan); "
                              "radiation: complex pressure per modal acceleration at the listening point, sqrt(kg)/m^2 "
                              "(Rayleigh, baffled plate)")},
        // KQ25 a (version 4): where the body comes from — both always written
        {QStringLiteral("origin"), k.origin == body::Origin::Measurement ? QStringLiteral("measurement") : QStringLiteral("plan")},
        {QStringLiteral("plan"),
         QJsonObject{{QStringLiteral("file"), text(k.buildPlan)}, {QStringLiteral("fingerprint"), text(k.buildPlanFingerprint)}}},
        {QStringLiteral("measurement"),
         QJsonObject{{QStringLiteral("file"), text(k.measurement)},
                     {QStringLiteral("fingerprint"), text(k.measurementFingerprint)},
                     {QStringLiteral("fitVersion"), k.fitVersion}}},
        {QStringLiteral("computation"),
         QJsonObject{
             {QStringLiteral("version"), r.version},
             {QStringLiteral("mesher"), text(r.meshProvider)},
             {QStringLiteral("solver"), text(r.solver)},
             {QStringLiteral("order"), r.order},
             {QStringLiteral("meshForHz"), r.meshForHz},
             {QStringLiteral("fromHz"), r.fromHz},
             {QStringLiteral("toHz"), r.toHz},
             {QStringLiteral("unknowns"), r.freeQuantities},
             {QStringLiteral("seconds"), r.seconds},
         }},
        {QStringLiteral("bridgePoints"), keys},
        {QStringLiteral("bridgePointBridges"), bridges},  // GZ12 a (version 9): always written
        {QStringLiteral("listeningPoints"), places},
        {QStringLiteral("air"),
         QJsonObject{{QStringLiteral("density"), k.air.density}, {QStringLiteral("speedOfSound"), k.air.speedOfSound}}},
        {QStringLiteral("damping"),
         QJsonObject{
             {QStringLiteral("law"), QStringLiteral("alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)")},
             {QStringLiteral("a"), k.damping.a},
             {QStringLiteral("b"), k.damping.b},
             {QStringLiteral("c"), k.damping.c},
             {QStringLiteral("source"), text(k.damping.source)},  // since HU4-1 a from the build plan
             {QStringLiteral("perMaterial"),
              QStringLiteral("eta = law + sum over materials with lossFactor > 0 of share * (lossFactor - law); share = strain "
                             "energy of the mode in that material / total (DM1 a, S149)")},
         }},
        {QStringLiteral("materials"), materialNames},
        {QStringLiteral("modes"), modes},
        {QStringLiteral("statistical"),
         QJsonObject{
             {QStringLiteral("fromHz"), s.fromHz},
             {QStringLiteral("toHz"), s.toHz},
             {QStringLiteral("density"), s.density},
             {QStringLiteral("rise"), s.rise},
             {QStringLiteral("bridgeSpread"), numbersToJson(s.bridgeSpread)},
             // KQ35-2 a, KQ35-1 a (version 5): both always written
             {QStringLiteral("bridgeAngle"), s.bridgeAngleDegrees},
             {QStringLiteral("parallelFactor"), s.parallelShare},
             {QStringLiteral("radiation"), numbersToJson(s.listeningMagnitude)},
             {QStringLiteral("seed"), QString::number(s.seed)},
             {QStringLiteral("bandFromHz"), s.bandFromHz},
             {QStringLiteral("bandToHz"), s.bandToHz},
             {QStringLiteral("bandModes"), s.bandModes},
             {QStringLiteral("materialShares"), numbersToJson(s.materialShare)},
             {QStringLiteral("damping"),
              QJsonObject{{QStringLiteral("a"), s.damping.a}, {QStringLiteral("b"), s.damping.b}, {QStringLiteral("c"), s.damping.c}}},
         }},
    };
}

bool fromJson(const QJsonObject& root, Body& body, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != QLatin1String(kBodyFormat)) return false;
    if (root.value(QStringLiteral("version")).toInt() > body::kBodyVersion)
    {
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    Body fresh;
    fresh.title = text(root.value(QStringLiteral("title")));
    fresh.description = text(root.value(QStringLiteral("description")));
    const QJsonObject plan = root.value(QStringLiteral("plan")).toObject();
    fresh.buildPlan = text(plan.value(QStringLiteral("file")));
    fresh.buildPlanFingerprint = text(plan.value(QStringLiteral("fingerprint")));
    // since version 4 (KQ25 a); before that always from a build plan. An unknown origin makes the file unreadable.
    const QString origin = root.value(QStringLiteral("origin")).toString(QStringLiteral("plan"));
    if (origin == QLatin1String("measurement"))
        fresh.origin = body::Origin::Measurement;
    else if (origin != QLatin1String("plan"))
        return false;
    const QJsonObject measurement = root.value(QStringLiteral("measurement")).toObject();
    fresh.measurement = text(measurement.value(QStringLiteral("file")));
    fresh.measurementFingerprint = text(measurement.value(QStringLiteral("fingerprint")));
    fresh.fitVersion = measurement.value(QStringLiteral("fitVersion")).toInt();
    const QJsonObject r = root.value(QStringLiteral("computation")).toObject();
    fresh.calculation.version = r.value(QStringLiteral("version")).toInt();
    fresh.calculation.meshProvider = text(r.value(QStringLiteral("mesher")));
    fresh.calculation.solver = text(r.value(QStringLiteral("solver")));
    fresh.calculation.order = r.value(QStringLiteral("order")).toInt();
    fresh.calculation.meshForHz = r.value(QStringLiteral("meshForHz")).toDouble();
    fresh.calculation.fromHz = r.value(QStringLiteral("fromHz")).toDouble();
    fresh.calculation.toHz = r.value(QStringLiteral("toHz")).toDouble();
    fresh.calculation.freeQuantities = r.value(QStringLiteral("unknowns")).toInt();
    fresh.calculation.seconds = r.value(QStringLiteral("seconds")).toDouble();
    for (const QJsonValue& e : root.value(QStringLiteral("bridgePoints")).toArray()) fresh.bridgeKeys.push_back(e.toInt());
    // since version 9 (GZ12 a); before that every point lies on the main bridge. Only 0 means empty — so an old file
    // reads the same
    for (const QJsonValue& e : root.value(QStringLiteral("bridgePointBridges")).toArray()) fresh.bridgeIndices.push_back(e.toInt());
    if (!fresh.bridgeIndices.empty() && fresh.bridgeIndices.size() != fresh.bridgeKeys.size()) return false;
    if (std::all_of(fresh.bridgeIndices.begin(), fresh.bridgeIndices.end(), [](int s) { return s == 0; })) fresh.bridgeIndices.clear();
    for (const QJsonValue& e : root.value(QStringLiteral("listeningPoints")).toArray()) fresh.listeningPoints.push_back(text(e));
    const QJsonObject air = root.value(QStringLiteral("air")).toObject();
    fresh.air.density = air.value(QStringLiteral("density")).toDouble();
    fresh.air.speedOfSound = air.value(QStringLiteral("speedOfSound")).toDouble();
    const QJsonObject d = root.value(QStringLiteral("damping")).toObject();
    fresh.damping = {d.value(QStringLiteral("a")).toDouble(), d.value(QStringLiteral("b")).toDouble(),
                     d.value(QStringLiteral("c")).toDouble(), text(d.value(QStringLiteral("source")))};
    // since version 2 (DM1 a); version 1 has none — then empty
    for (const QJsonValue& e : root.value(QStringLiteral("materials")).toArray())
    {
        const QJsonObject o = e.toObject();
        fresh.materialNames.push_back(text(o.value(QStringLiteral("name"))));
        fresh.materialLoss.push_back(o.value(QStringLiteral("lossFactor")).toDouble());
    }
    for (const QJsonValue& e : root.value(QStringLiteral("modes")).toArray())
    {
        const QJsonObject o = e.toObject();
        ModeInBody m;
        m.frequencyHz = o.value(QStringLiteral("f")).toDouble();
        m.lossFactor = o.value(QStringLiteral("eta")).toDouble();
        m.airShare = o.value(QStringLiteral("airShare")).toDouble();  // since version 3 (F-K1 a); before that 0
        m.springShare = o.value(QStringLiteral("springShare")).toDouble();  // since version 6 (KQ53 a); before that 0
        if (!(m.springShare >= 0.0 && m.springShare <= 1.0)) return false;
        m.tubeShare = o.value(QStringLiteral("tubeShare")).toDouble();  // since version 7 (KQ59 a); before that 0
        if (!(m.tubeShare >= 0.0 && m.tubeShare <= m.airShare + 1e-12)) return false;
        m.airLoss = o.value(QStringLiteral("airLoss")).toDouble();  // since version 8 (KQ71 a); before that 0
        if (!(m.airLoss >= 0.0)) return false;
        if (!numbersFromJson(o.value(QStringLiteral("materialShares")), m.materialShare)) return false;
        if (!numbersFromJson(o.value(QStringLiteral("bridge")), m.atBridgePoint)) return false;
        m.bridgeAngleDegrees = o.value(QStringLiteral("bridgeAngle")).toDouble();  // since version 5 (KQ35-2 a); before that 0
        if (!(std::abs(m.bridgeAngleDegrees) <= 90.0)) return false;
        if (!complexFromJson(o.value(QStringLiteral("radiation")), m.radiation)) return false;
        // per mode as many values as there are bridge points and listening points — and materials, if it carries shares
        if (m.atBridgePoint.size() != fresh.bridgeKeys.size() || m.radiation.size() != fresh.listeningPoints.size()) return false;
        if (!m.materialShare.empty() && m.materialShare.size() != fresh.materialNames.size()) return false;
        fresh.modes.push_back(std::move(m));
    }
    const QJsonObject s = root.value(QStringLiteral("statistical")).toObject();
    StatisticalPart& st = fresh.statistics;
    st.fromHz = s.value(QStringLiteral("fromHz")).toDouble();
    st.toHz = s.value(QStringLiteral("toHz")).toDouble();
    st.density = s.value(QStringLiteral("density")).toDouble();
    st.rise = s.value(QStringLiteral("rise")).toDouble();
    if (!numbersFromJson(s.value(QStringLiteral("bridgeSpread")), st.bridgeSpread)) return false;
    if (!numbersFromJson(s.value(QStringLiteral("radiation")), st.listeningMagnitude)) return false;
    // since version 5 (KQ35-2 a, KQ35-1 a); before that 0
    st.bridgeAngleDegrees = s.value(QStringLiteral("bridgeAngle")).toDouble();
    st.parallelShare = s.value(QStringLiteral("parallelFactor")).toDouble();
    if (!(st.bridgeAngleDegrees >= 0.0 && st.bridgeAngleDegrees < 90.0) || !(st.parallelShare >= 0.0)) return false;
    bool seedOk = false;
    st.seed = s.value(QStringLiteral("seed")).toString().toULongLong(&seedOk);
    if (!seedOk && st.density > 0.0) return false;
    st.bandFromHz = s.value(QStringLiteral("bandFromHz")).toDouble();
    st.bandToHz = s.value(QStringLiteral("bandToHz")).toDouble();
    st.bandModes = s.value(QStringLiteral("bandModes")).toInt();
    const QJsonObject sd = s.value(QStringLiteral("damping")).toObject();
    st.damping = {sd.value(QStringLiteral("a")).toDouble(), sd.value(QStringLiteral("b")).toDouble(),
                    sd.value(QStringLiteral("c")).toDouble(), {}};
    if (!numbersFromJson(s.value(QStringLiteral("materialShares")), st.materialShare)) return false;
    if (!st.materialShare.empty() && st.materialShare.size() != fresh.materialNames.size()) return false;
    st.materialLoss = fresh.materialLoss;
    body = std::move(fresh);
    return true;
}

bool saveBody(const Body& body, const QString& filePath)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(body));
    return file.write(doc.toJson(QJsonDocument::Indented)) >= 0 && file.commit();
}

bool loadBody(const QString& filePath, Body& body, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return fromJson(doc.object(), body, tooNew);
}

QString measurementFingerprint(const QByteArray& content)
{
    // without carriage returns: the fingerprint does not depend on the line endings Git checks the file out with
    QByteArray without = content;
    without.replace('\r', "");
    return QString::fromLatin1(QCryptographicHash::hash(without, QCryptographicHash::Sha256).toHex());
}

QString buildPlanFingerprint(const body::BuildPlan& plan)
{
    // Version 12 (GZ12 a) only adds to every bridge point which bridge it lies on — the calculation does not read that.
    // If everything lies on the main bridge, the fingerprint is therefore that of version 11: the bodies from these
    // build plans remain valid.
    QJsonObject content = alsJson(plan);
    if (std::all_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [](const body::BridgePoint& s) { return s.bridge == 0; }))
    {
        QJsonArray points = content.value(QStringLiteral("bridgePoints")).toArray();
        for (QJsonValueRef p : points)
        {
            QJsonObject o = p.toObject();
            o.remove(QStringLiteral("bridge"));
            p = o;
        }
        content.insert(QStringLiteral("bridgePoints"), points);
        if (body::kBuildPlanVersion == 12) content.insert(QStringLiteral("version"), 11);
    }
    const QByteArray json = QJsonDocument(content).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(json, QCryptographicHash::Sha256).toHex());
}

}  // namespace lumi::loop
