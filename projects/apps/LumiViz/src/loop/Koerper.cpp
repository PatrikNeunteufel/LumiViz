/**
 * @file Koerper.cpp
 * @brief Die Datei `.lvinstbody` (Stufe 31c-5d, BM3 a)
 */

#include "loop/Koerper.hpp"

#include "loop/KoerperBauplan.hpp"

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

QJsonArray zahlenAlsJson(const std::vector<double>& zahlen)
{
    QJsonArray a;
    for (const double z : zahlen) a.append(z);
    return a;
}

bool zahlenAusJson(const QJsonValue& v, std::vector<double>& zahlen)
{
    zahlen.clear();
    for (const QJsonValue& e : v.toArray())
    {
        if (!e.isDouble()) return false;
        zahlen.push_back(e.toDouble());
    }
    return true;
}

QJsonArray komplexAlsJson(const std::vector<std::complex<double>>& zahlen)
{
    QJsonArray a;
    for (const auto& z : zahlen) a.append(QJsonArray{z.real(), z.imag()});
    return a;
}

bool komplexAusJson(const QJsonValue& v, std::vector<std::complex<double>>& zahlen)
{
    zahlen.clear();
    for (const QJsonValue& e : v.toArray())
    {
        const QJsonArray p = e.toArray();
        if (p.size() != 2 || !p[0].isDouble() || !p[1].isDouble()) return false;
        zahlen.emplace_back(p[0].toDouble(), p[1].toDouble());
    }
    return true;
}

}  // namespace

QJsonObject alsJson(const Body& k)
{
    QJsonArray tasten;
    for (const int t : k.bridgeKeys) tasten.append(t);
    QJsonArray stege;
    for (std::size_t p = 0; p < k.bridgeKeys.size(); ++p) stege.append(k.bridgeOf(p));
    QJsonArray orte;
    for (const std::string& o : k.listeningPoints) orte.append(text(o));
    QJsonArray moden;
    for (const ModeInBody& m : k.modes)
    {
        moden.append(QJsonObject{
            {QStringLiteral("f"), m.frequencyHz},
            {QStringLiteral("eta"), m.lossFactor},
            {QStringLiteral("airShare"), m.airShare},
            {QStringLiteral("springShare"), m.springShare},  // KQ53 a (Fassung 6): immer geschrieben
            {QStringLiteral("tubeShare"), m.tubeShare},     // KQ59 a, KQ63 a (Fassung 7): immer geschrieben
            {QStringLiteral("airLoss"), m.airLoss},      // KQ71 a (Fassung 8): immer geschrieben
            {QStringLiteral("materialShares"), zahlenAlsJson(m.materialShare)},
            {QStringLiteral("bridge"), zahlenAlsJson(m.atBridgePoint)},
            {QStringLiteral("bridgeAngle"), m.bridgeAngleDegrees},  // KQ35-2 a (Fassung 5): immer geschrieben
            {QStringLiteral("radiation"), komplexAlsJson(m.radiation)},
        });
    }
    QJsonArray werkstoffe;
    for (std::size_t w = 0; w < k.materialNames.size(); ++w)
        werkstoffe.append(QJsonObject{{QStringLiteral("name"), text(k.materialNames[w])},
                                      {QStringLiteral("lossFactor"), w < k.materialLoss.size() ? k.materialLoss[w] : 0.0}});
    const StatisticalPart& s = k.statistics;
    const body::Calculation& r = k.calculation;
    return QJsonObject{
        {QStringLiteral("format"), QLatin1String(kKoerperFormat)},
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
        // KQ25 a (Fassung 4): woraus der Koerper stammt — beides immer geschrieben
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
        {QStringLiteral("bridgePoints"), tasten},
        {QStringLiteral("bridgePointBridges"), stege},  // GZ12 a (Fassung 9): immer geschrieben
        {QStringLiteral("listeningPoints"), orte},
        {QStringLiteral("air"),
         QJsonObject{{QStringLiteral("density"), k.air.density}, {QStringLiteral("speedOfSound"), k.air.speedOfSound}}},
        {QStringLiteral("damping"),
         QJsonObject{
             {QStringLiteral("law"), QStringLiteral("alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)")},
             {QStringLiteral("a"), k.damping.a},
             {QStringLiteral("b"), k.damping.b},
             {QStringLiteral("c"), k.damping.c},
             {QStringLiteral("source"), text(k.damping.source)},  // seit HU4-1 a aus dem Bauplan
             {QStringLiteral("perMaterial"),
              QStringLiteral("eta = law + sum over materials with lossFactor > 0 of share * (lossFactor - law); share = strain "
                             "energy of the mode in that material / total (DM1 a, S149)")},
         }},
        {QStringLiteral("materials"), werkstoffe},
        {QStringLiteral("modes"), moden},
        {QStringLiteral("statistical"),
         QJsonObject{
             {QStringLiteral("fromHz"), s.fromHz},
             {QStringLiteral("toHz"), s.toHz},
             {QStringLiteral("density"), s.density},
             {QStringLiteral("rise"), s.rise},
             {QStringLiteral("bridgeSpread"), zahlenAlsJson(s.bridgeSpread)},
             // KQ35-2 a, KQ35-1 a (Fassung 5): beides immer geschrieben
             {QStringLiteral("bridgeAngle"), s.bridgeAngleDegrees},
             {QStringLiteral("parallelFactor"), s.parallelShare},
             {QStringLiteral("radiation"), zahlenAlsJson(s.listeningMagnitude)},
             {QStringLiteral("seed"), QString::number(s.seed)},
             {QStringLiteral("bandFromHz"), s.bandFromHz},
             {QStringLiteral("bandToHz"), s.bandToHz},
             {QStringLiteral("bandModes"), s.bandModes},
             {QStringLiteral("materialShares"), zahlenAlsJson(s.materialShare)},
             {QStringLiteral("damping"),
              QJsonObject{{QStringLiteral("a"), s.damping.a}, {QStringLiteral("b"), s.damping.b}, {QStringLiteral("c"), s.damping.c}}},
         }},
    };
}

bool ausJson(const QJsonObject& wurzel, Body& koerper, bool* zuNeu)
{
    if (zuNeu != nullptr) *zuNeu = false;
    if (wurzel.value(QStringLiteral("format")).toString() != QLatin1String(kKoerperFormat)) return false;
    if (wurzel.value(QStringLiteral("version")).toInt() > body::kBodyVersion)
    {
        if (zuNeu != nullptr) *zuNeu = true;
        return false;
    }
    Body neu;
    neu.title = text(wurzel.value(QStringLiteral("title")));
    neu.description = text(wurzel.value(QStringLiteral("description")));
    const QJsonObject plan = wurzel.value(QStringLiteral("plan")).toObject();
    neu.buildPlan = text(plan.value(QStringLiteral("file")));
    neu.buildPlanFingerprint = text(plan.value(QStringLiteral("fingerprint")));
    // seit Fassung 4 (KQ25 a); davor immer aus einem Bauplan. Eine unbekannte Herkunft macht die Datei unlesbar.
    const QString herkunft = wurzel.value(QStringLiteral("origin")).toString(QStringLiteral("plan"));
    if (herkunft == QLatin1String("measurement"))
        neu.origin = body::Origin::Measurement;
    else if (herkunft != QLatin1String("plan"))
        return false;
    const QJsonObject messung = wurzel.value(QStringLiteral("measurement")).toObject();
    neu.measurement = text(messung.value(QStringLiteral("file")));
    neu.measurementFingerprint = text(messung.value(QStringLiteral("fingerprint")));
    neu.fitVersion = messung.value(QStringLiteral("fitVersion")).toInt();
    const QJsonObject r = wurzel.value(QStringLiteral("computation")).toObject();
    neu.calculation.version = r.value(QStringLiteral("version")).toInt();
    neu.calculation.meshProvider = text(r.value(QStringLiteral("mesher")));
    neu.calculation.solver = text(r.value(QStringLiteral("solver")));
    neu.calculation.order = r.value(QStringLiteral("order")).toInt();
    neu.calculation.meshForHz = r.value(QStringLiteral("meshForHz")).toDouble();
    neu.calculation.fromHz = r.value(QStringLiteral("fromHz")).toDouble();
    neu.calculation.toHz = r.value(QStringLiteral("toHz")).toDouble();
    neu.calculation.freeQuantities = r.value(QStringLiteral("unknowns")).toInt();
    neu.calculation.seconds = r.value(QStringLiteral("seconds")).toDouble();
    for (const QJsonValue& e : wurzel.value(QStringLiteral("bridgePoints")).toArray()) neu.bridgeKeys.push_back(e.toInt());
    // seit Fassung 9 (GZ12 a); davor liegt jeder Punkt auf dem Hauptsteg. Nur 0 heisst leer — so liest sich eine alte Datei gleich
    for (const QJsonValue& e : wurzel.value(QStringLiteral("bridgePointBridges")).toArray()) neu.bridgeIndices.push_back(e.toInt());
    if (!neu.bridgeIndices.empty() && neu.bridgeIndices.size() != neu.bridgeKeys.size()) return false;
    if (std::all_of(neu.bridgeIndices.begin(), neu.bridgeIndices.end(), [](int s) { return s == 0; })) neu.bridgeIndices.clear();
    for (const QJsonValue& e : wurzel.value(QStringLiteral("listeningPoints")).toArray()) neu.listeningPoints.push_back(text(e));
    const QJsonObject luft = wurzel.value(QStringLiteral("air")).toObject();
    neu.air.density = luft.value(QStringLiteral("density")).toDouble();
    neu.air.speedOfSound = luft.value(QStringLiteral("speedOfSound")).toDouble();
    const QJsonObject d = wurzel.value(QStringLiteral("damping")).toObject();
    neu.damping = {d.value(QStringLiteral("a")).toDouble(), d.value(QStringLiteral("b")).toDouble(),
                     d.value(QStringLiteral("c")).toDouble(), text(d.value(QStringLiteral("source")))};
    // seit Fassung 2 (DM1 a); Fassung 1 hat keine — dann leer
    for (const QJsonValue& e : wurzel.value(QStringLiteral("materials")).toArray())
    {
        const QJsonObject o = e.toObject();
        neu.materialNames.push_back(text(o.value(QStringLiteral("name"))));
        neu.materialLoss.push_back(o.value(QStringLiteral("lossFactor")).toDouble());
    }
    for (const QJsonValue& e : wurzel.value(QStringLiteral("modes")).toArray())
    {
        const QJsonObject o = e.toObject();
        ModeInBody m;
        m.frequencyHz = o.value(QStringLiteral("f")).toDouble();
        m.lossFactor = o.value(QStringLiteral("eta")).toDouble();
        m.airShare = o.value(QStringLiteral("airShare")).toDouble();  // seit Fassung 3 (F-K1 a); davor 0
        m.springShare = o.value(QStringLiteral("springShare")).toDouble();  // seit Fassung 6 (KQ53 a); davor 0
        if (!(m.springShare >= 0.0 && m.springShare <= 1.0)) return false;
        m.tubeShare = o.value(QStringLiteral("tubeShare")).toDouble();  // seit Fassung 7 (KQ59 a); davor 0
        if (!(m.tubeShare >= 0.0 && m.tubeShare <= m.airShare + 1e-12)) return false;
        m.airLoss = o.value(QStringLiteral("airLoss")).toDouble();  // seit Fassung 8 (KQ71 a); davor 0
        if (!(m.airLoss >= 0.0)) return false;
        if (!zahlenAusJson(o.value(QStringLiteral("materialShares")), m.materialShare)) return false;
        if (!zahlenAusJson(o.value(QStringLiteral("bridge")), m.atBridgePoint)) return false;
        m.bridgeAngleDegrees = o.value(QStringLiteral("bridgeAngle")).toDouble();  // seit Fassung 5 (KQ35-2 a); davor 0
        if (!(std::abs(m.bridgeAngleDegrees) <= 90.0)) return false;
        if (!komplexAusJson(o.value(QStringLiteral("radiation")), m.radiation)) return false;
        // je Mode so viele Werte, wie es Stegpunkte und Hoerorte gibt — und Werkstoffe, wenn sie Anteile traegt
        if (m.atBridgePoint.size() != neu.bridgeKeys.size() || m.radiation.size() != neu.listeningPoints.size()) return false;
        if (!m.materialShare.empty() && m.materialShare.size() != neu.materialNames.size()) return false;
        neu.modes.push_back(std::move(m));
    }
    const QJsonObject s = wurzel.value(QStringLiteral("statistical")).toObject();
    StatisticalPart& st = neu.statistics;
    st.fromHz = s.value(QStringLiteral("fromHz")).toDouble();
    st.toHz = s.value(QStringLiteral("toHz")).toDouble();
    st.density = s.value(QStringLiteral("density")).toDouble();
    st.rise = s.value(QStringLiteral("rise")).toDouble();
    if (!zahlenAusJson(s.value(QStringLiteral("bridgeSpread")), st.bridgeSpread)) return false;
    if (!zahlenAusJson(s.value(QStringLiteral("radiation")), st.listeningMagnitude)) return false;
    // seit Fassung 5 (KQ35-2 a, KQ35-1 a); davor 0
    st.bridgeAngleDegrees = s.value(QStringLiteral("bridgeAngle")).toDouble();
    st.parallelShare = s.value(QStringLiteral("parallelFactor")).toDouble();
    if (!(st.bridgeAngleDegrees >= 0.0 && st.bridgeAngleDegrees < 90.0) || !(st.parallelShare >= 0.0)) return false;
    bool samenGut = false;
    st.seed = s.value(QStringLiteral("seed")).toString().toULongLong(&samenGut);
    if (!samenGut && st.density > 0.0) return false;
    st.bandFromHz = s.value(QStringLiteral("bandFromHz")).toDouble();
    st.bandToHz = s.value(QStringLiteral("bandToHz")).toDouble();
    st.bandModes = s.value(QStringLiteral("bandModes")).toInt();
    const QJsonObject sd = s.value(QStringLiteral("damping")).toObject();
    st.damping = {sd.value(QStringLiteral("a")).toDouble(), sd.value(QStringLiteral("b")).toDouble(),
                    sd.value(QStringLiteral("c")).toDouble(), {}};
    if (!zahlenAusJson(s.value(QStringLiteral("materialShares")), st.materialShare)) return false;
    if (!st.materialShare.empty() && st.materialShare.size() != neu.materialNames.size()) return false;
    st.materialLoss = neu.materialLoss;
    koerper = std::move(neu);
    return true;
}

bool speichereKoerper(const Body& koerper, const QString& pfad)
{
    if (!QDir().mkpath(QFileInfo(pfad).absolutePath())) return false;
    QSaveFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(koerper));
    return datei.write(doc.toJson(QJsonDocument::Indented)) >= 0 && datei.commit();
}

bool ladeKoerper(const QString& pfad, Body& koerper, bool* zuNeu)
{
    if (zuNeu != nullptr) *zuNeu = false;
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return false;
    QJsonParseError fehler;
    const QJsonDocument doc = QJsonDocument::fromJson(datei.readAll(), &fehler);
    if (fehler.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return ausJson(doc.object(), koerper, zuNeu);
}

QString messungAbdruck(const QByteArray& inhalt)
{
    // ohne Wagenruecklauf: der Abdruck haengt nicht daran, mit welchen Zeilenenden Git die Datei auscheckt
    QByteArray ohne = inhalt;
    ohne.replace('\r', "");
    return QString::fromLatin1(QCryptographicHash::hash(ohne, QCryptographicHash::Sha256).toHex());
}

QString bauplanAbdruck(const body::BuildPlan& plan)
{
    // Fassung 12 (GZ12 a) gibt jedem Stegpunkt nur dazu, auf welchem Steg er liegt — die Rechnung liest das nicht. Liegt alles auf
    // dem Hauptsteg, ist der Abdruck deshalb der der Fassung 11: die Koerper aus diesen Bauplaenen gelten weiter.
    QJsonObject inhalt = alsJson(plan);
    if (std::all_of(plan.bridgePoints.begin(), plan.bridgePoints.end(), [](const body::BridgePoint& s) { return s.bridge == 0; }))
    {
        QJsonArray punkte = inhalt.value(QStringLiteral("bridgePoints")).toArray();
        for (QJsonValueRef p : punkte)
        {
            QJsonObject o = p.toObject();
            o.remove(QStringLiteral("bridge"));
            p = o;
        }
        inhalt.insert(QStringLiteral("bridgePoints"), punkte);
        if (body::kBuildPlanVersion == 12) inhalt.insert(QStringLiteral("version"), 11);
    }
    const QByteArray json = QJsonDocument(inhalt).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(json, QCryptographicHash::Sha256).toHex());
}

}  // namespace lumi::loop
