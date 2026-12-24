/**
 * @file KoerperBauplan.cpp
 * @brief Die Datei `.lvinstbodyplan` (Stufe 31c-1, BM3 a; Fassung 2 mit Hoerorten seit 31c-5a, BM6 a)
 */

#include "loop/KoerperBauplan.hpp"

#include "core/Mitgeliefert.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <limits>

namespace lumi::loop
{

namespace
{

using body::BuildPlan;
using body::Rib;
using body::Material;
using body::MaterialArt;
using body::Point2;
using body::Grid;
using body::BridgePoint;

QString text(const std::string& s)
{
    return QString::fromStdString(s);
}

std::string text(const QJsonValue& v)
{
    return v.toString().toStdString();
}

QJsonArray punktAlsJson(Point2 p)
{
    return QJsonArray{p.x, p.y};
}

bool punktAusJson(const QJsonValue& v, Point2& p)
{
    const QJsonArray a = v.toArray();
    if (a.size() != 2 || !a[0].isDouble() || !a[1].isDouble()) return false;
    p = {a[0].toDouble(), a[1].toDouble()};
    return true;
}

QJsonArray linieAlsJson(const std::vector<Point2>& linie)
{
    QJsonArray a;
    for (const Point2& p : linie) a.append(punktAlsJson(p));
    return a;
}

bool linieAusJson(const QJsonValue& v, std::vector<Point2>& linie)
{
    linie.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Point2 p;
        if (!punktAusJson(e, p)) return false;
        linie.push_back(p);
    }
    return true;
}

QJsonArray zahlenAlsJson(const std::vector<double>& zahlen)
{
    // NaN kennt JSON nicht: es steht als null in der Datei
    QJsonArray a;
    for (const double z : zahlen) a.append(std::isnan(z) ? QJsonValue() : QJsonValue(z));
    return a;
}

std::vector<double> zahlenAusJson(const QJsonValue& v)
{
    std::vector<double> zahlen;
    for (const QJsonValue& e : v.toArray())
        zahlen.push_back(e.isDouble() ? e.toDouble() : std::numeric_limits<double>::quiet_NaN());
    return zahlen;
}

QJsonObject materialAlsJson(const Material& m)
{
    return QJsonObject{
        {QStringLiteral("name"), text(m.name)},
        {QStringLiteral("kind"), m.art == MaterialArt::Isotropic ? QStringLiteral("isotropic") : QStringLiteral("orthotropic")},
        {QStringLiteral("density"), m.density},
        {QStringLiteral("ex"), m.ex},
        {QStringLiteral("ey"), m.ey},
        {QStringLiteral("gxy"), m.gxy},
        {QStringLiteral("gxz"), m.gxz},
        {QStringLiteral("gyz"), m.gyz},
        {QStringLiteral("nuxy"), m.nuxy},
        {QStringLiteral("lossFactor"), m.lossFactor},
        {QStringLiteral("source"), text(m.source)},
    };
}

Material materialAusJson(const QJsonObject& o)
{
    Material m;
    m.name = text(o.value(QStringLiteral("name")));
    m.art = o.value(QStringLiteral("kind")).toString() == QLatin1String("isotropic") ? MaterialArt::Isotropic : MaterialArt::Orthotropic;
    m.density = o.value(QStringLiteral("density")).toDouble();
    m.ex = o.value(QStringLiteral("ex")).toDouble();
    m.ey = o.value(QStringLiteral("ey")).toDouble();
    m.gxy = o.value(QStringLiteral("gxy")).toDouble();
    m.gxz = o.value(QStringLiteral("gxz")).toDouble();
    m.gyz = o.value(QStringLiteral("gyz")).toDouble();
    m.nuxy = o.value(QStringLiteral("nuxy")).toDouble();
    m.lossFactor = o.value(QStringLiteral("lossFactor")).toDouble();
    m.source = text(o.value(QStringLiteral("source")));
    return m;
}

QJsonObject rasterAlsJson(const Grid& r)
{
    return QJsonObject{
        {QStringLiteral("origin"), punktAlsJson(r.originPoint)},
        {QStringLiteral("step"), r.step},
        {QStringLiteral("nx"), r.nx},
        {QStringLiteral("ny"), r.ny},
        {QStringLiteral("values"), zahlenAlsJson(r.values)},
    };
}

Grid rasterAusJson(const QJsonObject& o)
{
    Grid r;
    punktAusJson(o.value(QStringLiteral("origin")), r.originPoint);
    r.step = o.value(QStringLiteral("step")).toDouble();
    r.nx = o.value(QStringLiteral("nx")).toInt();
    r.ny = o.value(QStringLiteral("ny")).toInt();
    r.values = zahlenAusJson(o.value(QStringLiteral("values")));
    return r;
}

QJsonObject leisteAlsJson(const Rib& l)
{
    return QJsonObject{
        {QStringLiteral("name"), text(l.name)},
        {QStringLiteral("material"), text(l.material)},
        {QStringLiteral("line"), linieAlsJson(l.line)},
        {QStringLiteral("height"), zahlenAlsJson(l.height)},
        {QStringLiteral("width"), zahlenAlsJson(l.width)},
    };
}

bool leisteAusJson(const QJsonValue& v, Rib& l)
{
    const QJsonObject o = v.toObject();
    l.name = text(o.value(QStringLiteral("name")));
    l.material = text(o.value(QStringLiteral("material")));
    l.height = zahlenAusJson(o.value(QStringLiteral("height")));
    l.width = zahlenAusJson(o.value(QStringLiteral("width")));
    return linieAusJson(o.value(QStringLiteral("line")), l.line);
}

QJsonArray leistenAlsJson(const std::vector<Rib>& leisten)
{
    QJsonArray a;
    for (const Rib& l : leisten) a.append(leisteAlsJson(l));
    return a;
}

bool leistenAusJson(const QJsonValue& v, std::vector<Rib>& leisten)
{
    leisten.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Rib l;
        if (!leisteAusJson(e, l)) return false;
        leisten.push_back(std::move(l));
    }
    return true;
}

}  // namespace

QJsonObject alsJson(const BuildPlan& plan)
{
    QJsonArray materialien;
    for (const Material& m : plan.materials) materialien.append(materialAlsJson(m));
    QJsonArray punkte;
    for (const BridgePoint& s : plan.bridgePoints)
    {
        punkte.append(QJsonObject{
            {QStringLiteral("key"), s.key},
            {QStringLiteral("bridge"), s.bridge},  // seit Fassung 12 (GZ12 a), immer geschrieben
            {QStringLiteral("x"), s.place.x},
            {QStringLiteral("y"), s.place.y},
            {QStringLiteral("source"), text(s.source)},
        });
    }
    QJsonArray hoerorte;
    for (const body::ListeningPoint& h : plan.listeningPoints)
    {
        hoerorte.append(QJsonObject{
            {QStringLiteral("name"), text(h.name)},
            {QStringLiteral("x"), h.place.x},
            {QStringLiteral("y"), h.place.y},
            {QStringLiteral("z"), h.height},
            {QStringLiteral("source"), text(h.source)},
        });
    }
    const body::Plate& p = plan.plate;
    QJsonArray loecher;
    for (const auto& loch : p.holes) loecher.append(linieAlsJson(loch));
    QJsonArray oeffnungen;
    for (const body::Opening& o : plan.cavity.openings)
    {
        oeffnungen.append(QJsonObject{
            {QStringLiteral("x"), o.place.x},
            {QStringLiteral("y"), o.place.y},
            {QStringLiteral("z"), o.height},
            {QStringLiteral("area"), o.area},
            {QStringLiteral("lipLength"), o.lip},
            {QStringLiteral("length"), o.length},  // seit Fassung 11 (KQ71 a), immer geschrieben
            {QStringLiteral("source"), text(o.source)},
        });
    }
    QJsonArray querschnitte;
    for (const body::CrossSection& q : plan.cavity.tube.crossSections)
        querschnitte.append(QJsonObject{{QStringLiteral("y"), q.y}, {QStringLiteral("area"), q.area}});
    // seit Fassung 11 (KQ71 a): der innere Verlust, gemessen mit den Oeffnungen `openings` offen
    QJsonArray innenOffen, innenPunkte;
    for (const int i : plan.cavity.inner.open) innenOffen.append(i);
    for (const body::QFactorPoint& g : plan.cavity.inner.points)
        innenPunkte.append(QJsonObject{{QStringLiteral("f"), g.hz}, {QStringLiteral("q"), g.q}});
    QJsonArray abschnitte;
    for (const body::RimSection& a : plan.rim.sections)
    {
        QJsonArray kanten;
        kanten.append(a.edgeFrom);
        kanten.append(a.edgeTo);
        abschnitte.append(QJsonObject{
            {QStringLiteral("name"), text(a.name)},
            {QStringLiteral("edges"), kanten},
            {QStringLiteral("translationalStiffness"), a.translationSpring},
            {QStringLiteral("rotationalStiffness"), a.torsionSpring},
            {QStringLiteral("source"), text(a.source)},
        });
    }
    QJsonArray punktfedern;
    for (const body::PointSpring& f : plan.pointSprings)
    {
        punktfedern.append(QJsonObject{
            {QStringLiteral("x"), f.place.x},
            {QStringLiteral("y"), f.place.y},
            {QStringLiteral("stiffness"), f.stiffness},
            {QStringLiteral("lossFactor"), f.lossFactor},
            {QStringLiteral("source"), text(f.source)},
        });
    }
    return QJsonObject{
        {QStringLiteral("format"), QLatin1String(kBauplanFormat)},
        {QStringLiteral("version"), body::kBuildPlanVersion},
        {QStringLiteral("title"), text(plan.title)},
        {QStringLiteral("description"), text(plan.description)},
        {QStringLiteral("source"), text(plan.source)},
        {QStringLiteral("units"), QStringLiteral("SI: m, kg/m^3, Pa")},
        {QStringLiteral("materials"), materialien},
        {QStringLiteral("plate"),
         QJsonObject{
             {QStringLiteral("material"), text(p.material)},
             {QStringLiteral("grainAngle"), p.grainAngleDegrees},
             {QStringLiteral("outline"), linieAlsJson(p.outline)},
             {QStringLiteral("thickness"), p.thickness},
             {QStringLiteral("thicknessGrid"), rasterAlsJson(p.thicknessGrid)},
             // seit Fassung 4 (KQ7 a), immer geschrieben
             {QStringLiteral("holes"), loecher},
         }},
        {QStringLiteral("ribs"), leistenAlsJson(plan.ribs)},
        {QStringLiteral("bridges"), leistenAlsJson(plan.bridges)},
        {QStringLiteral("bridgePoints"), punkte},
        {QStringLiteral("listeningPoints"), hoerorte},
        // seit Fassung 3 (HU4 a, HU4-1 a), immer geschrieben
        {QStringLiteral("backside"),
         QJsonObject{
             {QStringLiteral("rimDepth"), plan.backSide.rimDepth},
             {QStringLiteral("shadowHz"), plan.backSide.shadowHz},
             {QStringLiteral("source"), text(plan.backSide.source)},
         }},
        {QStringLiteral("damping"),
         QJsonObject{
             {QStringLiteral("a"), plan.damping.a},
             {QStringLiteral("b"), plan.damping.b},
             {QStringLiteral("c"), plan.damping.c},
             {QStringLiteral("law"), QStringLiteral("alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)")},
             {QStringLiteral("source"), text(plan.damping.source)},
         }},
        // seit Fassung 4 (F-K1 a, KQ8 a), immer geschrieben
        {QStringLiteral("cavity"),
         QJsonObject{
             {QStringLiteral("volume"), plan.cavity.volumeM3},
             {QStringLiteral("endCorrection"), plan.cavity.mouthOpening},
             {QStringLiteral("q"), plan.cavity.qFactor},
             {QStringLiteral("source"), text(plan.cavity.source)},
             // seit Fassung 5 (KQ17 a), immer geschrieben
             {QStringLiteral("openings"), oeffnungen},
             // seit Fassung 10 (KQ59 a, KQ61 a, KQ63 a), immer geschrieben
             {QStringLiteral("kind"), plan.cavity.art == body::CavityKind::Tube ? QStringLiteral("tube") : QStringLiteral("singlePressure")},
             {QStringLiteral("tube"),
              QJsonObject{
                  {QStringLiteral("sections"), querschnitte},
                  {QStringLiteral("q"), plan.cavity.tube.qFactor},
                  {QStringLiteral("source"), text(plan.cavity.tube.source)},
              }},
             // seit Fassung 11 (KQ71 a), immer geschrieben
             {QStringLiteral("openingModel"),
              plan.cavity.model == body::OpeningModel::Geometry ? QStringLiteral("geometry") : QStringLiteral("endCorrection")},
             {QStringLiteral("surroundings"),
              plan.cavity.environment == body::OpeningEnvironment::Free ? QStringLiteral("free") : QStringLiteral("wall")},
             {QStringLiteral("innerLoss"),
              QJsonObject{
                  {QStringLiteral("openings"), innenOffen},
                  {QStringLiteral("points"), innenPunkte},
                  {QStringLiteral("source"), text(plan.cavity.inner.source)},
              }},
         }},
        // seit Fassung 6 (KQ18 a), immer geschrieben
        {QStringLiteral("rim"),
         QJsonObject{
             {QStringLiteral("support"), plan.rim.isElastic() ? QStringLiteral("elastic") : QStringLiteral("clamped")},
             {QStringLiteral("rotationalStiffness"), plan.rim.torsionSpring},
             {QStringLiteral("source"), text(plan.rim.source)},
             // seit Fassung 7 (KQ20 a), immer geschrieben
             {QStringLiteral("sections"), abschnitte},
         }},
        // seit Fassung 8 (KQ31-1 a), immer geschrieben
        {QStringLiteral("barOverlap"), plan.ribStacking == body::RibStacking::Add ? QStringLiteral("add")
                                                                                                           : QStringLiteral("first")},
        // seit Fassung 9 (KQ46 a, KQ49 a), immer geschrieben: Federn an Punkten, N/m gegen w
        {QStringLiteral("pointSprings"), punktfedern},
    };
}

bool ausJson(const QJsonObject& wurzel, BuildPlan& plan, bool* zuNeu)
{
    if (zuNeu != nullptr) *zuNeu = false;
    if (wurzel.value(QStringLiteral("format")).toString() != QLatin1String(kBauplanFormat)) return false;
    if (wurzel.value(QStringLiteral("version")).toInt() > body::kBuildPlanVersion)
    {
        if (zuNeu != nullptr) *zuNeu = true;
        return false;
    }
    BuildPlan neu;
    neu.title = text(wurzel.value(QStringLiteral("title")));
    neu.description = text(wurzel.value(QStringLiteral("description")));
    neu.source = text(wurzel.value(QStringLiteral("source")));
    for (const QJsonValue& e : wurzel.value(QStringLiteral("materials")).toArray()) neu.materials.push_back(materialAusJson(e.toObject()));
    const QJsonObject platte = wurzel.value(QStringLiteral("plate")).toObject();
    neu.plate.material = text(platte.value(QStringLiteral("material")));
    neu.plate.grainAngleDegrees = platte.value(QStringLiteral("grainAngle")).toDouble();
    if (!linieAusJson(platte.value(QStringLiteral("outline")), neu.plate.outline)) return false;
    neu.plate.thickness = platte.value(QStringLiteral("thickness")).toDouble();
    neu.plate.thicknessGrid = rasterAusJson(platte.value(QStringLiteral("thicknessGrid")).toObject());
    // seit Fassung 4 (KQ7 a); fehlt die Liste, hat die Platte keine Loecher
    for (const QJsonValue& e : platte.value(QStringLiteral("holes")).toArray())
    {
        std::vector<Point2> loch;
        if (!linieAusJson(e, loch)) return false;
        neu.plate.holes.push_back(std::move(loch));
    }
    if (!leistenAusJson(wurzel.value(QStringLiteral("ribs")), neu.ribs)) return false;
    if (!leistenAusJson(wurzel.value(QStringLiteral("bridges")), neu.bridges)) return false;
    for (const QJsonValue& e : wurzel.value(QStringLiteral("bridgePoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        neu.bridgePoints.push_back({o.value(QStringLiteral("key")).toInt(),
                                  {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                  text(o.value(QStringLiteral("source"))),
                                  o.value(QStringLiteral("bridge")).toInt()});  // seit Fassung 12; davor der Hauptsteg
    }
    // seit Fassung 2; in Fassung 1 fehlt die Liste — dann keine Hoerorte
    for (const QJsonValue& e : wurzel.value(QStringLiteral("listeningPoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        neu.listeningPoints.push_back({text(o.value(QStringLiteral("name"))),
                                {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                o.value(QStringLiteral("z")).toDouble(),
                                text(o.value(QStringLiteral("source")))});
    }
    // seit Fassung 3; fehlt der Block, bleibt die Rueckseite aus (Schallwand wie bis Fassung 2)
    const QJsonObject rueck = wurzel.value(QStringLiteral("backside")).toObject();
    neu.backSide.rimDepth = rueck.value(QStringLiteral("rimDepth")).toDouble();
    neu.backSide.shadowHz = rueck.value(QStringLiteral("shadowHz")).toDouble();
    neu.backSide.source = text(rueck.value(QStringLiteral("source")));
    // seit Fassung 3 (HU4-1 a); fehlt der Block, gilt RT-0425 Gl. 1 mit c = 0 wie bis Fassung 2
    if (wurzel.contains(QStringLiteral("damping")))
    {
        const QJsonObject d = wurzel.value(QStringLiteral("damping")).toObject();
        const body::Damping vorgabe;
        neu.damping.a = d.value(QStringLiteral("a")).toDouble(vorgabe.a);
        neu.damping.b = d.value(QStringLiteral("b")).toDouble(vorgabe.b);
        neu.damping.c = d.value(QStringLiteral("c")).toDouble(vorgabe.c);
        neu.damping.source = text(d.value(QStringLiteral("source")));
    }
    // seit Fassung 4 (F-K1 a); fehlt der Block, gibt es keinen Hohlraum (die Platte allein wie bis Fassung 3)
    if (wurzel.contains(QStringLiteral("cavity")))
    {
        const QJsonObject c = wurzel.value(QStringLiteral("cavity")).toObject();
        const body::Cavity vorgabe;
        neu.cavity.volumeM3 = c.value(QStringLiteral("volume")).toDouble();
        neu.cavity.mouthOpening = c.value(QStringLiteral("endCorrection")).toDouble(vorgabe.mouthOpening);
        neu.cavity.qFactor = c.value(QStringLiteral("q")).toDouble(vorgabe.qFactor);
        neu.cavity.source = text(c.value(QStringLiteral("source")));
        // seit Fassung 5 (KQ17 a); fehlt die Liste, tritt die Luft nur durch die Loecher der Platte
        for (const QJsonValue& e : c.value(QStringLiteral("openings")).toArray())
        {
            const QJsonObject o = e.toObject();
            body::Opening oe;
            oe.place = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
            oe.height = o.value(QStringLiteral("z")).toDouble();
            oe.area = o.value(QStringLiteral("area")).toDouble();
            oe.lip = o.value(QStringLiteral("lipLength")).toDouble();
            oe.length = o.value(QStringLiteral("length")).toDouble();  // seit Fassung 11 (KQ71 a); davor 0
            oe.source = text(o.value(QStringLiteral("source")));
            neu.cavity.openings.push_back(std::move(oe));
        }
        // seit Fassung 10 (KQ59 a); fehlt das Feld, ein Druck wie bis Fassung 9. Eine unbekannte Art: nicht raten
        const QString art = c.value(QStringLiteral("kind")).toString(QStringLiteral("singlePressure"));
        if (art == QLatin1String("tube")) neu.cavity.art = body::CavityKind::Tube;
        else if (art != QLatin1String("singlePressure")) return false;
        const QJsonObject rohr = c.value(QStringLiteral("tube")).toObject();
        neu.cavity.tube.qFactor = rohr.value(QStringLiteral("q")).toDouble(vorgabe.tube.qFactor);
        neu.cavity.tube.source = text(rohr.value(QStringLiteral("source")));
        for (const QJsonValue& e : rohr.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            neu.cavity.tube.crossSections.push_back({o.value(QStringLiteral("y")).toDouble(), o.value(QStringLiteral("area")).toDouble()});
        }
        // seit Fassung 11 (KQ71 a); fehlen die Felder, Muendungskorrektur und Gueten wie bis Fassung 10. Unbekannte
        // Werte: nicht raten
        const QString modell = c.value(QStringLiteral("openingModel")).toString(QStringLiteral("endCorrection"));
        if (modell == QLatin1String("geometry")) neu.cavity.model = body::OpeningModel::Geometry;
        else if (modell != QLatin1String("endCorrection")) return false;
        const QString umgebung = c.value(QStringLiteral("surroundings")).toString(QStringLiteral("wall"));
        if (umgebung == QLatin1String("free")) neu.cavity.environment = body::OpeningEnvironment::Free;
        else if (umgebung != QLatin1String("wall")) return false;
        const QJsonObject innen = c.value(QStringLiteral("innerLoss")).toObject();
        for (const QJsonValue& e : innen.value(QStringLiteral("openings")).toArray()) neu.cavity.inner.open.push_back(e.toInt());
        for (const QJsonValue& e : innen.value(QStringLiteral("points")).toArray())
        {
            const QJsonObject o = e.toObject();
            neu.cavity.inner.points.push_back({o.value(QStringLiteral("f")).toDouble(), o.value(QStringLiteral("q")).toDouble()});
        }
        neu.cavity.inner.source = text(innen.value(QStringLiteral("source")));
    }
    // seit Fassung 6 (KQ18 a); fehlt der Block, ist der Rand eingespannt wie bis Fassung 5
    if (wurzel.contains(QStringLiteral("rim")))
    {
        const QJsonObject r = wurzel.value(QStringLiteral("rim")).toObject();
        const QString halt = r.value(QStringLiteral("support")).toString();
        if (halt == QLatin1String("elastic")) neu.rim.support = body::Rim::Support::Elastic;
        else if (halt != QLatin1String("clamped")) return false;  // ein unbekannter Halt: nicht raten
        neu.rim.torsionSpring = r.value(QStringLiteral("rotationalStiffness")).toDouble();
        neu.rim.source = text(r.value(QStringLiteral("source")));
        // seit Fassung 7 (KQ20 a); fehlt die Liste, traegt der ganze Rand den einen Halt
        for (const QJsonValue& e : r.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            const QJsonArray kanten = o.value(QStringLiteral("edges")).toArray();
            if (kanten.size() != 2) return false;
            body::RimSection a;
            a.name = text(o.value(QStringLiteral("name")));
            a.edgeFrom = kanten.at(0).toInt(-1);
            a.edgeTo = kanten.at(1).toInt(-1);
            a.translationSpring = o.value(QStringLiteral("translationalStiffness")).toDouble();
            a.torsionSpring = o.value(QStringLiteral("rotationalStiffness")).toDouble();
            a.source = text(o.value(QStringLiteral("source")));
            neu.rim.sections.push_back(std::move(a));
        }
    }
    // seit Fassung 8 (KQ31-1 a); fehlt das Feld, zaehlt nur die erste Leiste wie bis Fassung 7
    if (wurzel.contains(QStringLiteral("barOverlap")))
    {
        const QString art = wurzel.value(QStringLiteral("barOverlap")).toString();
        if (art == QLatin1String("add")) neu.ribStacking = body::RibStacking::Add;
        else if (art != QLatin1String("first")) return false;  // eine unbekannte Art: nicht raten
    }
    // seit Fassung 9 (KQ46 a, KQ49 a); fehlt die Liste, gibt es keine Federn an Punkten
    for (const QJsonValue& e : wurzel.value(QStringLiteral("pointSprings")).toArray())
    {
        const QJsonObject o = e.toObject();
        body::PointSpring f;
        f.place = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
        f.stiffness = o.value(QStringLiteral("stiffness")).toDouble();
        f.lossFactor = o.value(QStringLiteral("lossFactor")).toDouble();
        f.source = text(o.value(QStringLiteral("source")));
        neu.pointSprings.push_back(std::move(f));
    }
    plan = std::move(neu);
    return true;
}

bool speichereBauplan(const BuildPlan& plan, const QString& pfad)
{
    if (!QDir().mkpath(QFileInfo(pfad).absolutePath())) return false;
    QSaveFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(plan));
    return datei.write(doc.toJson(QJsonDocument::Indented)) >= 0 && datei.commit();
}

bool ladeBauplan(const QString& pfad, BuildPlan& plan, bool* zuNeu)
{
    if (zuNeu != nullptr) *zuNeu = false;
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return false;
    QJsonParseError fehler;
    const QJsonDocument doc = QJsonDocument::fromJson(datei.readAll(), &fehler);
    if (fehler.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return ausJson(doc.object(), plan, zuNeu);
}

QString mitgelieferterKoerperOrdner()
{
    const QString loop = lumi::core::mitgeliefert::ordner(QStringLiteral("loop"));
    if (loop.isEmpty()) return {};
    const QString ordner = loop + QStringLiteral("/instrument_bodies");
    return QFileInfo(ordner).isDir() ? ordner : QString();
}

}  // namespace lumi::loop
