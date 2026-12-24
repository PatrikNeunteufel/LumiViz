/**
 * @file BodyBuildPlan.cpp
 * @brief The file `.lvinstbodyplan` (stage 31c-1, BM3 a; version 2 with listening points since 31c-5a, BM6 a)
 */

#include "loop/BodyBuildPlan.hpp"

#include "core/Bundled.hpp"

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
using body::MaterialKind;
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

QJsonArray pointToJson(Point2 p)
{
    return QJsonArray{p.x, p.y};
}

bool pointFromJson(const QJsonValue& v, Point2& p)
{
    const QJsonArray a = v.toArray();
    if (a.size() != 2 || !a[0].isDouble() || !a[1].isDouble()) return false;
    p = {a[0].toDouble(), a[1].toDouble()};
    return true;
}

QJsonArray lineToJson(const std::vector<Point2>& line)
{
    QJsonArray a;
    for (const Point2& p : line) a.append(pointToJson(p));
    return a;
}

bool lineFromJson(const QJsonValue& v, std::vector<Point2>& line)
{
    line.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Point2 p;
        if (!pointFromJson(e, p)) return false;
        line.push_back(p);
    }
    return true;
}

QJsonArray numbersToJson(const std::vector<double>& numbers)
{
    // JSON does not know NaN: it is null in the file
    QJsonArray a;
    for (const double z : numbers) a.append(std::isnan(z) ? QJsonValue() : QJsonValue(z));
    return a;
}

std::vector<double> numbersFromJson(const QJsonValue& v)
{
    std::vector<double> numbers;
    for (const QJsonValue& e : v.toArray())
        numbers.push_back(e.isDouble() ? e.toDouble() : std::numeric_limits<double>::quiet_NaN());
    return numbers;
}

QJsonObject materialAsJson(const Material& m)
{
    return QJsonObject{
        {QStringLiteral("name"), text(m.name)},
        {QStringLiteral("kind"), m.kind == MaterialKind::Isotropic ? QStringLiteral("isotropic") : QStringLiteral("orthotropic")},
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

Material materialFromJson(const QJsonObject& o)
{
    Material m;
    m.name = text(o.value(QStringLiteral("name")));
    m.kind = o.value(QStringLiteral("kind")).toString() == QLatin1String("isotropic") ? MaterialKind::Isotropic : MaterialKind::Orthotropic;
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

QJsonObject gridToJson(const Grid& r)
{
    return QJsonObject{
        {QStringLiteral("origin"), pointToJson(r.originPoint)},
        {QStringLiteral("step"), r.step},
        {QStringLiteral("nx"), r.nx},
        {QStringLiteral("ny"), r.ny},
        {QStringLiteral("values"), numbersToJson(r.values)},
    };
}

Grid gridFromJson(const QJsonObject& o)
{
    Grid r;
    pointFromJson(o.value(QStringLiteral("origin")), r.originPoint);
    r.step = o.value(QStringLiteral("step")).toDouble();
    r.nx = o.value(QStringLiteral("nx")).toInt();
    r.ny = o.value(QStringLiteral("ny")).toInt();
    r.values = numbersFromJson(o.value(QStringLiteral("values")));
    return r;
}

QJsonObject ribToJson(const Rib& l)
{
    return QJsonObject{
        {QStringLiteral("name"), text(l.name)},
        {QStringLiteral("material"), text(l.material)},
        {QStringLiteral("line"), lineToJson(l.line)},
        {QStringLiteral("height"), numbersToJson(l.height)},
        {QStringLiteral("width"), numbersToJson(l.width)},
    };
}

bool ribFromJson(const QJsonValue& v, Rib& l)
{
    const QJsonObject o = v.toObject();
    l.name = text(o.value(QStringLiteral("name")));
    l.material = text(o.value(QStringLiteral("material")));
    l.height = numbersFromJson(o.value(QStringLiteral("height")));
    l.width = numbersFromJson(o.value(QStringLiteral("width")));
    return lineFromJson(o.value(QStringLiteral("line")), l.line);
}

QJsonArray ribsToJson(const std::vector<Rib>& ribList)
{
    QJsonArray a;
    for (const Rib& l : ribList) a.append(ribToJson(l));
    return a;
}

bool ribsFromJson(const QJsonValue& v, std::vector<Rib>& ribList)
{
    ribList.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Rib l;
        if (!ribFromJson(e, l)) return false;
        ribList.push_back(std::move(l));
    }
    return true;
}

}  // namespace

QJsonObject asJson(const BuildPlan& plan)
{
    QJsonArray materials;
    for (const Material& m : plan.materials) materials.append(materialAsJson(m));
    QJsonArray points;
    for (const BridgePoint& s : plan.bridgePoints)
    {
        points.append(QJsonObject{
            {QStringLiteral("key"), s.key},
            {QStringLiteral("bridge"), s.bridge},  // since version 12 (GZ12 a), always written
            {QStringLiteral("x"), s.place.x},
            {QStringLiteral("y"), s.place.y},
            {QStringLiteral("source"), text(s.source)},
        });
    }
    QJsonArray listeningPoints;
    for (const body::ListeningPoint& h : plan.listeningPoints)
    {
        listeningPoints.append(QJsonObject{
            {QStringLiteral("name"), text(h.name)},
            {QStringLiteral("x"), h.place.x},
            {QStringLiteral("y"), h.place.y},
            {QStringLiteral("z"), h.height},
            {QStringLiteral("source"), text(h.source)},
        });
    }
    const body::Plate& p = plan.plate;
    QJsonArray holes;
    for (const auto& hole : p.holes) holes.append(lineToJson(hole));
    QJsonArray openings;
    for (const body::Opening& o : plan.cavity.openings)
    {
        openings.append(QJsonObject{
            {QStringLiteral("x"), o.place.x},
            {QStringLiteral("y"), o.place.y},
            {QStringLiteral("z"), o.height},
            {QStringLiteral("area"), o.area},
            {QStringLiteral("lipLength"), o.lip},
            {QStringLiteral("length"), o.length},  // since version 11 (KQ71 a), always written
            {QStringLiteral("source"), text(o.source)},
        });
    }
    QJsonArray crossSections;
    for (const body::CrossSection& q : plan.cavity.tube.crossSections)
        crossSections.append(QJsonObject{{QStringLiteral("y"), q.y}, {QStringLiteral("area"), q.area}});
    // since version 11 (KQ71 a): the inner loss, measured with the openings `openings` open
    QJsonArray innerOpen, innerPoints;
    for (const int i : plan.cavity.inner.open) innerOpen.append(i);
    for (const body::QFactorPoint& g : plan.cavity.inner.points)
        innerPoints.append(QJsonObject{{QStringLiteral("f"), g.hz}, {QStringLiteral("q"), g.q}});
    QJsonArray sections;
    for (const body::RimSection& a : plan.rim.sections)
    {
        QJsonArray edges;
        edges.append(a.edgeFrom);
        edges.append(a.edgeTo);
        sections.append(QJsonObject{
            {QStringLiteral("name"), text(a.name)},
            {QStringLiteral("edges"), edges},
            {QStringLiteral("translationalStiffness"), a.translationSpring},
            {QStringLiteral("rotationalStiffness"), a.torsionSpring},
            {QStringLiteral("source"), text(a.source)},
        });
    }
    QJsonArray pointSprings;
    for (const body::PointSpring& f : plan.pointSprings)
    {
        pointSprings.append(QJsonObject{
            {QStringLiteral("x"), f.place.x},
            {QStringLiteral("y"), f.place.y},
            {QStringLiteral("stiffness"), f.stiffness},
            {QStringLiteral("lossFactor"), f.lossFactor},
            {QStringLiteral("source"), text(f.source)},
        });
    }
    return QJsonObject{
        {QStringLiteral("format"), QLatin1String(kBuildPlanFormat)},
        {QStringLiteral("version"), body::kBuildPlanVersion},
        {QStringLiteral("title"), text(plan.title)},
        {QStringLiteral("description"), text(plan.description)},
        {QStringLiteral("source"), text(plan.source)},
        {QStringLiteral("units"), QStringLiteral("SI: m, kg/m^3, Pa")},
        {QStringLiteral("materials"), materials},
        {QStringLiteral("plate"),
         QJsonObject{
             {QStringLiteral("material"), text(p.material)},
             {QStringLiteral("grainAngle"), p.grainAngleDegrees},
             {QStringLiteral("outline"), lineToJson(p.outline)},
             {QStringLiteral("thickness"), p.thickness},
             {QStringLiteral("thicknessGrid"), gridToJson(p.thicknessGrid)},
             // since version 4 (KQ7 a), always written
             {QStringLiteral("holes"), holes},
         }},
        {QStringLiteral("ribs"), ribsToJson(plan.ribs)},
        {QStringLiteral("bridges"), ribsToJson(plan.bridges)},
        {QStringLiteral("bridgePoints"), points},
        {QStringLiteral("listeningPoints"), listeningPoints},
        // since version 3 (HU4 a, HU4-1 a), always written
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
        // since version 4 (F-K1 a, KQ8 a), always written
        {QStringLiteral("cavity"),
         QJsonObject{
             {QStringLiteral("volume"), plan.cavity.volumeM3},
             {QStringLiteral("endCorrection"), plan.cavity.mouthOpening},
             {QStringLiteral("q"), plan.cavity.qFactor},
             {QStringLiteral("source"), text(plan.cavity.source)},
             // since version 5 (KQ17 a), always written
             {QStringLiteral("openings"), openings},
             // since version 10 (KQ59 a, KQ61 a, KQ63 a), always written
             {QStringLiteral("kind"), plan.cavity.kind == body::CavityKind::Tube ? QStringLiteral("tube") : QStringLiteral("singlePressure")},
             {QStringLiteral("tube"),
              QJsonObject{
                  {QStringLiteral("sections"), crossSections},
                  {QStringLiteral("q"), plan.cavity.tube.qFactor},
                  {QStringLiteral("source"), text(plan.cavity.tube.source)},
              }},
             // since version 11 (KQ71 a), always written
             {QStringLiteral("openingModel"),
              plan.cavity.model == body::OpeningModel::Geometry ? QStringLiteral("geometry") : QStringLiteral("endCorrection")},
             {QStringLiteral("surroundings"),
              plan.cavity.environment == body::OpeningEnvironment::Free ? QStringLiteral("free") : QStringLiteral("wall")},
             {QStringLiteral("innerLoss"),
              QJsonObject{
                  {QStringLiteral("openings"), innerOpen},
                  {QStringLiteral("points"), innerPoints},
                  {QStringLiteral("source"), text(plan.cavity.inner.source)},
              }},
         }},
        // since version 6 (KQ18 a), always written
        {QStringLiteral("rim"),
         QJsonObject{
             {QStringLiteral("support"), plan.rim.isElastic() ? QStringLiteral("elastic") : QStringLiteral("clamped")},
             {QStringLiteral("rotationalStiffness"), plan.rim.torsionSpring},
             {QStringLiteral("source"), text(plan.rim.source)},
             // since version 7 (KQ20 a), always written
             {QStringLiteral("sections"), sections},
         }},
        // since version 8 (KQ31-1 a), always written
        {QStringLiteral("barOverlap"), plan.ribStacking == body::RibStacking::Add ? QStringLiteral("add")
                                                                                                           : QStringLiteral("first")},
        // since version 9 (KQ46 a, KQ49 a), always written: springs at points, N/m against w
        {QStringLiteral("pointSprings"), pointSprings},
    };
}

bool fromJson(const QJsonObject& root, BuildPlan& plan, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    if (root.value(QStringLiteral("format")).toString() != QLatin1String(kBuildPlanFormat)) return false;
    if (root.value(QStringLiteral("version")).toInt() > body::kBuildPlanVersion)
    {
        if (tooNew != nullptr) *tooNew = true;
        return false;
    }
    BuildPlan fresh;
    fresh.title = text(root.value(QStringLiteral("title")));
    fresh.description = text(root.value(QStringLiteral("description")));
    fresh.source = text(root.value(QStringLiteral("source")));
    for (const QJsonValue& e : root.value(QStringLiteral("materials")).toArray()) fresh.materials.push_back(materialFromJson(e.toObject()));
    const QJsonObject plate = root.value(QStringLiteral("plate")).toObject();
    fresh.plate.material = text(plate.value(QStringLiteral("material")));
    fresh.plate.grainAngleDegrees = plate.value(QStringLiteral("grainAngle")).toDouble();
    if (!lineFromJson(plate.value(QStringLiteral("outline")), fresh.plate.outline)) return false;
    fresh.plate.thickness = plate.value(QStringLiteral("thickness")).toDouble();
    fresh.plate.thicknessGrid = gridFromJson(plate.value(QStringLiteral("thicknessGrid")).toObject());
    // since version 4 (KQ7 a); if the list is missing, the plate has no holes
    for (const QJsonValue& e : plate.value(QStringLiteral("holes")).toArray())
    {
        std::vector<Point2> hole;
        if (!lineFromJson(e, hole)) return false;
        fresh.plate.holes.push_back(std::move(hole));
    }
    if (!ribsFromJson(root.value(QStringLiteral("ribs")), fresh.ribs)) return false;
    if (!ribsFromJson(root.value(QStringLiteral("bridges")), fresh.bridges)) return false;
    for (const QJsonValue& e : root.value(QStringLiteral("bridgePoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        fresh.bridgePoints.push_back({o.value(QStringLiteral("key")).toInt(),
                                  {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                  text(o.value(QStringLiteral("source"))),
                                  o.value(QStringLiteral("bridge")).toInt()});  // since version 12; before that the main
                                                                                // bridge
    }
    // since version 2; in version 1 the list is missing — then no listening points
    for (const QJsonValue& e : root.value(QStringLiteral("listeningPoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        fresh.listeningPoints.push_back({text(o.value(QStringLiteral("name"))),
                                {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                o.value(QStringLiteral("z")).toDouble(),
                                text(o.value(QStringLiteral("source")))});
    }
    // since version 3; if the block is missing, the back side is left out (baffle as up to version 2)
    const QJsonObject back = root.value(QStringLiteral("backside")).toObject();
    fresh.backSide.rimDepth = back.value(QStringLiteral("rimDepth")).toDouble();
    fresh.backSide.shadowHz = back.value(QStringLiteral("shadowHz")).toDouble();
    fresh.backSide.source = text(back.value(QStringLiteral("source")));
    // since version 3 (HU4-1 a); if the block is missing, RT-0425 eq. 1 applies with c = 0 as up to version 2
    if (root.contains(QStringLiteral("damping")))
    {
        const QJsonObject d = root.value(QStringLiteral("damping")).toObject();
        const body::Damping defaultValue;
        fresh.damping.a = d.value(QStringLiteral("a")).toDouble(defaultValue.a);
        fresh.damping.b = d.value(QStringLiteral("b")).toDouble(defaultValue.b);
        fresh.damping.c = d.value(QStringLiteral("c")).toDouble(defaultValue.c);
        fresh.damping.source = text(d.value(QStringLiteral("source")));
    }
    // since version 4 (F-K1 a); if the block is missing, there is no cavity (the plate alone as up to version 3)
    if (root.contains(QStringLiteral("cavity")))
    {
        const QJsonObject c = root.value(QStringLiteral("cavity")).toObject();
        const body::Cavity defaultValue;
        fresh.cavity.volumeM3 = c.value(QStringLiteral("volume")).toDouble();
        fresh.cavity.mouthOpening = c.value(QStringLiteral("endCorrection")).toDouble(defaultValue.mouthOpening);
        fresh.cavity.qFactor = c.value(QStringLiteral("q")).toDouble(defaultValue.qFactor);
        fresh.cavity.source = text(c.value(QStringLiteral("source")));
        // since version 5 (KQ17 a); if the list is missing, the air passes only through the holes of the plate
        for (const QJsonValue& e : c.value(QStringLiteral("openings")).toArray())
        {
            const QJsonObject o = e.toObject();
            body::Opening opening;
            opening.place = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
            opening.height = o.value(QStringLiteral("z")).toDouble();
            opening.area = o.value(QStringLiteral("area")).toDouble();
            opening.lip = o.value(QStringLiteral("lipLength")).toDouble();
            opening.length = o.value(QStringLiteral("length")).toDouble();  // since version 11 (KQ71 a); before that 0
            opening.source = text(o.value(QStringLiteral("source")));
            fresh.cavity.openings.push_back(std::move(opening));
        }
        // since version 10 (KQ59 a); if the field is missing, one pressure as up to version 9. An unknown kind: do not
        // guess
        const QString kind = c.value(QStringLiteral("kind")).toString(QStringLiteral("singlePressure"));
        if (kind == QLatin1String("tube")) fresh.cavity.kind = body::CavityKind::Tube;
        else if (kind != QLatin1String("singlePressure")) return false;
        const QJsonObject tube = c.value(QStringLiteral("tube")).toObject();
        fresh.cavity.tube.qFactor = tube.value(QStringLiteral("q")).toDouble(defaultValue.tube.qFactor);
        fresh.cavity.tube.source = text(tube.value(QStringLiteral("source")));
        for (const QJsonValue& e : tube.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            fresh.cavity.tube.crossSections.push_back({o.value(QStringLiteral("y")).toDouble(), o.value(QStringLiteral("area")).toDouble()});
        }
        // since version 11 (KQ71 a); if the fields are missing, end correction and Q factors as up to version 10. Unknown
        // values: do not guess
        const QString model = c.value(QStringLiteral("openingModel")).toString(QStringLiteral("endCorrection"));
        if (model == QLatin1String("geometry")) fresh.cavity.model = body::OpeningModel::Geometry;
        else if (model != QLatin1String("endCorrection")) return false;
        const QString environment = c.value(QStringLiteral("surroundings")).toString(QStringLiteral("wall"));
        if (environment == QLatin1String("free")) fresh.cavity.environment = body::OpeningEnvironment::Free;
        else if (environment != QLatin1String("wall")) return false;
        const QJsonObject inner = c.value(QStringLiteral("innerLoss")).toObject();
        for (const QJsonValue& e : inner.value(QStringLiteral("openings")).toArray()) fresh.cavity.inner.open.push_back(e.toInt());
        for (const QJsonValue& e : inner.value(QStringLiteral("points")).toArray())
        {
            const QJsonObject o = e.toObject();
            fresh.cavity.inner.points.push_back({o.value(QStringLiteral("f")).toDouble(), o.value(QStringLiteral("q")).toDouble()});
        }
        fresh.cavity.inner.source = text(inner.value(QStringLiteral("source")));
    }
    // since version 6 (KQ18 a); if the block is missing, the rim is clamped as up to version 5
    if (root.contains(QStringLiteral("rim")))
    {
        const QJsonObject r = root.value(QStringLiteral("rim")).toObject();
        const QString support = r.value(QStringLiteral("support")).toString();
        if (support == QLatin1String("elastic")) fresh.rim.support = body::Rim::Support::Elastic;
        else if (support != QLatin1String("clamped")) return false;  // an unknown support: do not guess
        fresh.rim.torsionSpring = r.value(QStringLiteral("rotationalStiffness")).toDouble();
        fresh.rim.source = text(r.value(QStringLiteral("source")));
        // since version 7 (KQ20 a); if the list is missing, the whole rim has the one support
        for (const QJsonValue& e : r.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            const QJsonArray edges = o.value(QStringLiteral("edges")).toArray();
            if (edges.size() != 2) return false;
            body::RimSection a;
            a.name = text(o.value(QStringLiteral("name")));
            a.edgeFrom = edges.at(0).toInt(-1);
            a.edgeTo = edges.at(1).toInt(-1);
            a.translationSpring = o.value(QStringLiteral("translationalStiffness")).toDouble();
            a.torsionSpring = o.value(QStringLiteral("rotationalStiffness")).toDouble();
            a.source = text(o.value(QStringLiteral("source")));
            fresh.rim.sections.push_back(std::move(a));
        }
    }
    // since version 8 (KQ31-1 a); if the field is missing, only the first rib counts as up to version 7
    if (root.contains(QStringLiteral("barOverlap")))
    {
        const QString kind = root.value(QStringLiteral("barOverlap")).toString();
        if (kind == QLatin1String("add")) fresh.ribStacking = body::RibStacking::Add;
        else if (kind != QLatin1String("first")) return false;  // an unknown kind: do not guess
    }
    // since version 9 (KQ46 a, KQ49 a); if the list is missing, there are no springs at points
    for (const QJsonValue& e : root.value(QStringLiteral("pointSprings")).toArray())
    {
        const QJsonObject o = e.toObject();
        body::PointSpring f;
        f.place = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
        f.stiffness = o.value(QStringLiteral("stiffness")).toDouble();
        f.lossFactor = o.value(QStringLiteral("lossFactor")).toDouble();
        f.source = text(o.value(QStringLiteral("source")));
        fresh.pointSprings.push_back(std::move(f));
    }
    plan = std::move(fresh);
    return true;
}

bool saveBuildPlan(const BuildPlan& plan, const QString& filePath)
{
    if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(asJson(plan));
    return file.write(doc.toJson(QJsonDocument::Indented)) >= 0 && file.commit();
}

bool loadBuildPlan(const QString& filePath, BuildPlan& plan, bool* tooNew)
{
    if (tooNew != nullptr) *tooNew = false;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &errorText);
    if (errorText.error != QJsonParseError::NoError || !doc.isObject()) return false;
    return fromJson(doc.object(), plan, tooNew);
}

QString bundledBodyFolder()
{
    const QString loop = lumi::core::bundled::folder(QStringLiteral("loop"));
    if (loop.isEmpty()) return {};
    const QString folder = loop + QStringLiteral("/instrument_bodies");
    return QFileInfo(folder).isDir() ? folder : QString();
}

}  // namespace lumi::loop
