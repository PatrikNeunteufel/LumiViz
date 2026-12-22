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

using koerper::Bauplan;
using koerper::Leiste;
using koerper::Material;
using koerper::MaterialArt;
using koerper::Punkt2;
using koerper::Raster;
using koerper::Stegpunkt;

QString text(const std::string& s)
{
    return QString::fromStdString(s);
}

std::string text(const QJsonValue& v)
{
    return v.toString().toStdString();
}

QJsonArray punktAlsJson(Punkt2 p)
{
    return QJsonArray{p.x, p.y};
}

bool punktAusJson(const QJsonValue& v, Punkt2& p)
{
    const QJsonArray a = v.toArray();
    if (a.size() != 2 || !a[0].isDouble() || !a[1].isDouble()) return false;
    p = {a[0].toDouble(), a[1].toDouble()};
    return true;
}

QJsonArray linieAlsJson(const std::vector<Punkt2>& linie)
{
    QJsonArray a;
    for (const Punkt2& p : linie) a.append(punktAlsJson(p));
    return a;
}

bool linieAusJson(const QJsonValue& v, std::vector<Punkt2>& linie)
{
    linie.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Punkt2 p;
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
        {QStringLiteral("kind"), m.art == MaterialArt::Isotrop ? QStringLiteral("isotropic") : QStringLiteral("orthotropic")},
        {QStringLiteral("density"), m.dichte},
        {QStringLiteral("ex"), m.ex},
        {QStringLiteral("ey"), m.ey},
        {QStringLiteral("gxy"), m.gxy},
        {QStringLiteral("gxz"), m.gxz},
        {QStringLiteral("gyz"), m.gyz},
        {QStringLiteral("nuxy"), m.nuxy},
        {QStringLiteral("lossFactor"), m.verlustfaktor},
        {QStringLiteral("source"), text(m.quelle)},
    };
}

Material materialAusJson(const QJsonObject& o)
{
    Material m;
    m.name = text(o.value(QStringLiteral("name")));
    m.art = o.value(QStringLiteral("kind")).toString() == QLatin1String("isotropic") ? MaterialArt::Isotrop : MaterialArt::Orthotrop;
    m.dichte = o.value(QStringLiteral("density")).toDouble();
    m.ex = o.value(QStringLiteral("ex")).toDouble();
    m.ey = o.value(QStringLiteral("ey")).toDouble();
    m.gxy = o.value(QStringLiteral("gxy")).toDouble();
    m.gxz = o.value(QStringLiteral("gxz")).toDouble();
    m.gyz = o.value(QStringLiteral("gyz")).toDouble();
    m.nuxy = o.value(QStringLiteral("nuxy")).toDouble();
    m.verlustfaktor = o.value(QStringLiteral("lossFactor")).toDouble();
    m.quelle = text(o.value(QStringLiteral("source")));
    return m;
}

QJsonObject rasterAlsJson(const Raster& r)
{
    return QJsonObject{
        {QStringLiteral("origin"), punktAlsJson(r.ursprung)},
        {QStringLiteral("step"), r.schritt},
        {QStringLiteral("nx"), r.nx},
        {QStringLiteral("ny"), r.ny},
        {QStringLiteral("values"), zahlenAlsJson(r.werte)},
    };
}

Raster rasterAusJson(const QJsonObject& o)
{
    Raster r;
    punktAusJson(o.value(QStringLiteral("origin")), r.ursprung);
    r.schritt = o.value(QStringLiteral("step")).toDouble();
    r.nx = o.value(QStringLiteral("nx")).toInt();
    r.ny = o.value(QStringLiteral("ny")).toInt();
    r.werte = zahlenAusJson(o.value(QStringLiteral("values")));
    return r;
}

QJsonObject leisteAlsJson(const Leiste& l)
{
    return QJsonObject{
        {QStringLiteral("name"), text(l.name)},
        {QStringLiteral("material"), text(l.material)},
        {QStringLiteral("line"), linieAlsJson(l.linie)},
        {QStringLiteral("height"), zahlenAlsJson(l.hoehe)},
        {QStringLiteral("width"), zahlenAlsJson(l.breite)},
    };
}

bool leisteAusJson(const QJsonValue& v, Leiste& l)
{
    const QJsonObject o = v.toObject();
    l.name = text(o.value(QStringLiteral("name")));
    l.material = text(o.value(QStringLiteral("material")));
    l.hoehe = zahlenAusJson(o.value(QStringLiteral("height")));
    l.breite = zahlenAusJson(o.value(QStringLiteral("width")));
    return linieAusJson(o.value(QStringLiteral("line")), l.linie);
}

QJsonArray leistenAlsJson(const std::vector<Leiste>& leisten)
{
    QJsonArray a;
    for (const Leiste& l : leisten) a.append(leisteAlsJson(l));
    return a;
}

bool leistenAusJson(const QJsonValue& v, std::vector<Leiste>& leisten)
{
    leisten.clear();
    for (const QJsonValue& e : v.toArray())
    {
        Leiste l;
        if (!leisteAusJson(e, l)) return false;
        leisten.push_back(std::move(l));
    }
    return true;
}

}  // namespace

QJsonObject alsJson(const Bauplan& plan)
{
    QJsonArray materialien;
    for (const Material& m : plan.materialien) materialien.append(materialAlsJson(m));
    QJsonArray punkte;
    for (const Stegpunkt& s : plan.stegpunkte)
    {
        punkte.append(QJsonObject{
            {QStringLiteral("key"), s.taste},
            {QStringLiteral("bridge"), s.steg},  // seit Fassung 12 (GZ12 a), immer geschrieben
            {QStringLiteral("x"), s.ort.x},
            {QStringLiteral("y"), s.ort.y},
            {QStringLiteral("source"), text(s.quelle)},
        });
    }
    QJsonArray hoerorte;
    for (const koerper::Hoerort& h : plan.hoerorte)
    {
        hoerorte.append(QJsonObject{
            {QStringLiteral("name"), text(h.name)},
            {QStringLiteral("x"), h.ort.x},
            {QStringLiteral("y"), h.ort.y},
            {QStringLiteral("z"), h.hoehe},
            {QStringLiteral("source"), text(h.quelle)},
        });
    }
    const koerper::Platte& p = plan.platte;
    QJsonArray loecher;
    for (const auto& loch : p.loecher) loecher.append(linieAlsJson(loch));
    QJsonArray oeffnungen;
    for (const koerper::Oeffnung& o : plan.hohlraum.oeffnungen)
    {
        oeffnungen.append(QJsonObject{
            {QStringLiteral("x"), o.ort.x},
            {QStringLiteral("y"), o.ort.y},
            {QStringLiteral("z"), o.hoehe},
            {QStringLiteral("area"), o.flaeche},
            {QStringLiteral("lipLength"), o.lippe},
            {QStringLiteral("length"), o.laenge},  // seit Fassung 11 (KQ71 a), immer geschrieben
            {QStringLiteral("source"), text(o.quelle)},
        });
    }
    QJsonArray querschnitte;
    for (const koerper::Querschnitt& q : plan.hohlraum.rohr.querschnitte)
        querschnitte.append(QJsonObject{{QStringLiteral("y"), q.y}, {QStringLiteral("area"), q.flaeche}});
    // seit Fassung 11 (KQ71 a): der innere Verlust, gemessen mit den Oeffnungen `openings` offen
    QJsonArray innenOffen, innenPunkte;
    for (const int i : plan.hohlraum.innen.offen) innenOffen.append(i);
    for (const koerper::GuetePunkt& g : plan.hohlraum.innen.punkte)
        innenPunkte.append(QJsonObject{{QStringLiteral("f"), g.hz}, {QStringLiteral("q"), g.q}});
    QJsonArray abschnitte;
    for (const koerper::Randabschnitt& a : plan.rand.abschnitte)
    {
        QJsonArray kanten;
        kanten.append(a.kanteVon);
        kanten.append(a.kanteBis);
        abschnitte.append(QJsonObject{
            {QStringLiteral("name"), text(a.name)},
            {QStringLiteral("edges"), kanten},
            {QStringLiteral("translationalStiffness"), a.wegfeder},
            {QStringLiteral("rotationalStiffness"), a.drehfeder},
            {QStringLiteral("source"), text(a.quelle)},
        });
    }
    QJsonArray punktfedern;
    for (const koerper::Punktfeder& f : plan.punktfedern)
    {
        punktfedern.append(QJsonObject{
            {QStringLiteral("x"), f.ort.x},
            {QStringLiteral("y"), f.ort.y},
            {QStringLiteral("stiffness"), f.steife},
            {QStringLiteral("lossFactor"), f.verlustfaktor},
            {QStringLiteral("source"), text(f.quelle)},
        });
    }
    return QJsonObject{
        {QStringLiteral("format"), QLatin1String(kBauplanFormat)},
        {QStringLiteral("version"), koerper::kBauplanFassung},
        {QStringLiteral("title"), text(plan.titel)},
        {QStringLiteral("description"), text(plan.beschreibung)},
        {QStringLiteral("source"), text(plan.quelle)},
        {QStringLiteral("units"), QStringLiteral("SI: m, kg/m^3, Pa")},
        {QStringLiteral("materials"), materialien},
        {QStringLiteral("plate"),
         QJsonObject{
             {QStringLiteral("material"), text(p.material)},
             {QStringLiteral("grainAngle"), p.faserWinkelGrad},
             {QStringLiteral("outline"), linieAlsJson(p.umriss)},
             {QStringLiteral("thickness"), p.dicke},
             {QStringLiteral("thicknessGrid"), rasterAlsJson(p.dickeRaster)},
             // seit Fassung 4 (KQ7 a), immer geschrieben
             {QStringLiteral("holes"), loecher},
         }},
        {QStringLiteral("ribs"), leistenAlsJson(plan.rippen)},
        {QStringLiteral("bridges"), leistenAlsJson(plan.stege)},
        {QStringLiteral("bridgePoints"), punkte},
        {QStringLiteral("listeningPoints"), hoerorte},
        // seit Fassung 3 (HU4 a, HU4-1 a), immer geschrieben
        {QStringLiteral("backside"),
         QJsonObject{
             {QStringLiteral("rimDepth"), plan.rueckseite.randtiefe},
             {QStringLiteral("shadowHz"), plan.rueckseite.schattenHz},
             {QStringLiteral("source"), text(plan.rueckseite.quelle)},
         }},
        {QStringLiteral("damping"),
         QJsonObject{
             {QStringLiteral("a"), plan.daempfung.a},
             {QStringLiteral("b"), plan.daempfung.b},
             {QStringLiteral("c"), plan.daempfung.c},
             {QStringLiteral("law"), QStringLiteral("alpha(f) = a f^2 + b f + c in 1/s, f in Hz; eta = alpha / (2 pi f)")},
             {QStringLiteral("source"), text(plan.daempfung.quelle)},
         }},
        // seit Fassung 4 (F-K1 a, KQ8 a), immer geschrieben
        {QStringLiteral("cavity"),
         QJsonObject{
             {QStringLiteral("volume"), plan.hohlraum.volumen},
             {QStringLiteral("endCorrection"), plan.hohlraum.muendung},
             {QStringLiteral("q"), plan.hohlraum.guete},
             {QStringLiteral("source"), text(plan.hohlraum.quelle)},
             // seit Fassung 5 (KQ17 a), immer geschrieben
             {QStringLiteral("openings"), oeffnungen},
             // seit Fassung 10 (KQ59 a, KQ61 a, KQ63 a), immer geschrieben
             {QStringLiteral("kind"), plan.hohlraum.art == koerper::HohlraumArt::Rohr ? QStringLiteral("tube") : QStringLiteral("singlePressure")},
             {QStringLiteral("tube"),
              QJsonObject{
                  {QStringLiteral("sections"), querschnitte},
                  {QStringLiteral("q"), plan.hohlraum.rohr.guete},
                  {QStringLiteral("source"), text(plan.hohlraum.rohr.quelle)},
              }},
             // seit Fassung 11 (KQ71 a), immer geschrieben
             {QStringLiteral("openingModel"),
              plan.hohlraum.modell == koerper::OeffnungsModell::Geometrie ? QStringLiteral("geometry") : QStringLiteral("endCorrection")},
             {QStringLiteral("surroundings"),
              plan.hohlraum.umgebung == koerper::OeffnungsUmgebung::Frei ? QStringLiteral("free") : QStringLiteral("wall")},
             {QStringLiteral("innerLoss"),
              QJsonObject{
                  {QStringLiteral("openings"), innenOffen},
                  {QStringLiteral("points"), innenPunkte},
                  {QStringLiteral("source"), text(plan.hohlraum.innen.quelle)},
              }},
         }},
        // seit Fassung 6 (KQ18 a), immer geschrieben
        {QStringLiteral("rim"),
         QJsonObject{
             {QStringLiteral("support"), plan.rand.elastisch() ? QStringLiteral("elastic") : QStringLiteral("clamped")},
             {QStringLiteral("rotationalStiffness"), plan.rand.drehfeder},
             {QStringLiteral("source"), text(plan.rand.quelle)},
             // seit Fassung 7 (KQ20 a), immer geschrieben
             {QStringLiteral("sections"), abschnitte},
         }},
        // seit Fassung 8 (KQ31-1 a), immer geschrieben
        {QStringLiteral("barOverlap"), plan.leistenUebereinander == koerper::LeistenUebereinander::Addieren ? QStringLiteral("add")
                                                                                                           : QStringLiteral("first")},
        // seit Fassung 9 (KQ46 a, KQ49 a), immer geschrieben: Federn an Punkten, N/m gegen w
        {QStringLiteral("pointSprings"), punktfedern},
    };
}

bool ausJson(const QJsonObject& wurzel, Bauplan& plan, bool* zuNeu)
{
    if (zuNeu != nullptr) *zuNeu = false;
    if (wurzel.value(QStringLiteral("format")).toString() != QLatin1String(kBauplanFormat)) return false;
    if (wurzel.value(QStringLiteral("version")).toInt() > koerper::kBauplanFassung)
    {
        if (zuNeu != nullptr) *zuNeu = true;
        return false;
    }
    Bauplan neu;
    neu.titel = text(wurzel.value(QStringLiteral("title")));
    neu.beschreibung = text(wurzel.value(QStringLiteral("description")));
    neu.quelle = text(wurzel.value(QStringLiteral("source")));
    for (const QJsonValue& e : wurzel.value(QStringLiteral("materials")).toArray()) neu.materialien.push_back(materialAusJson(e.toObject()));
    const QJsonObject platte = wurzel.value(QStringLiteral("plate")).toObject();
    neu.platte.material = text(platte.value(QStringLiteral("material")));
    neu.platte.faserWinkelGrad = platte.value(QStringLiteral("grainAngle")).toDouble();
    if (!linieAusJson(platte.value(QStringLiteral("outline")), neu.platte.umriss)) return false;
    neu.platte.dicke = platte.value(QStringLiteral("thickness")).toDouble();
    neu.platte.dickeRaster = rasterAusJson(platte.value(QStringLiteral("thicknessGrid")).toObject());
    // seit Fassung 4 (KQ7 a); fehlt die Liste, hat die Platte keine Loecher
    for (const QJsonValue& e : platte.value(QStringLiteral("holes")).toArray())
    {
        std::vector<Punkt2> loch;
        if (!linieAusJson(e, loch)) return false;
        neu.platte.loecher.push_back(std::move(loch));
    }
    if (!leistenAusJson(wurzel.value(QStringLiteral("ribs")), neu.rippen)) return false;
    if (!leistenAusJson(wurzel.value(QStringLiteral("bridges")), neu.stege)) return false;
    for (const QJsonValue& e : wurzel.value(QStringLiteral("bridgePoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        neu.stegpunkte.push_back({o.value(QStringLiteral("key")).toInt(),
                                  {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                  text(o.value(QStringLiteral("source"))),
                                  o.value(QStringLiteral("bridge")).toInt()});  // seit Fassung 12; davor der Hauptsteg
    }
    // seit Fassung 2; in Fassung 1 fehlt die Liste — dann keine Hoerorte
    for (const QJsonValue& e : wurzel.value(QStringLiteral("listeningPoints")).toArray())
    {
        const QJsonObject o = e.toObject();
        neu.hoerorte.push_back({text(o.value(QStringLiteral("name"))),
                                {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()},
                                o.value(QStringLiteral("z")).toDouble(),
                                text(o.value(QStringLiteral("source")))});
    }
    // seit Fassung 3; fehlt der Block, bleibt die Rueckseite aus (Schallwand wie bis Fassung 2)
    const QJsonObject rueck = wurzel.value(QStringLiteral("backside")).toObject();
    neu.rueckseite.randtiefe = rueck.value(QStringLiteral("rimDepth")).toDouble();
    neu.rueckseite.schattenHz = rueck.value(QStringLiteral("shadowHz")).toDouble();
    neu.rueckseite.quelle = text(rueck.value(QStringLiteral("source")));
    // seit Fassung 3 (HU4-1 a); fehlt der Block, gilt RT-0425 Gl. 1 mit c = 0 wie bis Fassung 2
    if (wurzel.contains(QStringLiteral("damping")))
    {
        const QJsonObject d = wurzel.value(QStringLiteral("damping")).toObject();
        const koerper::Daempfung vorgabe;
        neu.daempfung.a = d.value(QStringLiteral("a")).toDouble(vorgabe.a);
        neu.daempfung.b = d.value(QStringLiteral("b")).toDouble(vorgabe.b);
        neu.daempfung.c = d.value(QStringLiteral("c")).toDouble(vorgabe.c);
        neu.daempfung.quelle = text(d.value(QStringLiteral("source")));
    }
    // seit Fassung 4 (F-K1 a); fehlt der Block, gibt es keinen Hohlraum (die Platte allein wie bis Fassung 3)
    if (wurzel.contains(QStringLiteral("cavity")))
    {
        const QJsonObject c = wurzel.value(QStringLiteral("cavity")).toObject();
        const koerper::Hohlraum vorgabe;
        neu.hohlraum.volumen = c.value(QStringLiteral("volume")).toDouble();
        neu.hohlraum.muendung = c.value(QStringLiteral("endCorrection")).toDouble(vorgabe.muendung);
        neu.hohlraum.guete = c.value(QStringLiteral("q")).toDouble(vorgabe.guete);
        neu.hohlraum.quelle = text(c.value(QStringLiteral("source")));
        // seit Fassung 5 (KQ17 a); fehlt die Liste, tritt die Luft nur durch die Loecher der Platte
        for (const QJsonValue& e : c.value(QStringLiteral("openings")).toArray())
        {
            const QJsonObject o = e.toObject();
            koerper::Oeffnung oe;
            oe.ort = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
            oe.hoehe = o.value(QStringLiteral("z")).toDouble();
            oe.flaeche = o.value(QStringLiteral("area")).toDouble();
            oe.lippe = o.value(QStringLiteral("lipLength")).toDouble();
            oe.laenge = o.value(QStringLiteral("length")).toDouble();  // seit Fassung 11 (KQ71 a); davor 0
            oe.quelle = text(o.value(QStringLiteral("source")));
            neu.hohlraum.oeffnungen.push_back(std::move(oe));
        }
        // seit Fassung 10 (KQ59 a); fehlt das Feld, ein Druck wie bis Fassung 9. Eine unbekannte Art: nicht raten
        const QString art = c.value(QStringLiteral("kind")).toString(QStringLiteral("singlePressure"));
        if (art == QLatin1String("tube")) neu.hohlraum.art = koerper::HohlraumArt::Rohr;
        else if (art != QLatin1String("singlePressure")) return false;
        const QJsonObject rohr = c.value(QStringLiteral("tube")).toObject();
        neu.hohlraum.rohr.guete = rohr.value(QStringLiteral("q")).toDouble(vorgabe.rohr.guete);
        neu.hohlraum.rohr.quelle = text(rohr.value(QStringLiteral("source")));
        for (const QJsonValue& e : rohr.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            neu.hohlraum.rohr.querschnitte.push_back({o.value(QStringLiteral("y")).toDouble(), o.value(QStringLiteral("area")).toDouble()});
        }
        // seit Fassung 11 (KQ71 a); fehlen die Felder, Muendungskorrektur und Gueten wie bis Fassung 10. Unbekannte
        // Werte: nicht raten
        const QString modell = c.value(QStringLiteral("openingModel")).toString(QStringLiteral("endCorrection"));
        if (modell == QLatin1String("geometry")) neu.hohlraum.modell = koerper::OeffnungsModell::Geometrie;
        else if (modell != QLatin1String("endCorrection")) return false;
        const QString umgebung = c.value(QStringLiteral("surroundings")).toString(QStringLiteral("wall"));
        if (umgebung == QLatin1String("free")) neu.hohlraum.umgebung = koerper::OeffnungsUmgebung::Frei;
        else if (umgebung != QLatin1String("wall")) return false;
        const QJsonObject innen = c.value(QStringLiteral("innerLoss")).toObject();
        for (const QJsonValue& e : innen.value(QStringLiteral("openings")).toArray()) neu.hohlraum.innen.offen.push_back(e.toInt());
        for (const QJsonValue& e : innen.value(QStringLiteral("points")).toArray())
        {
            const QJsonObject o = e.toObject();
            neu.hohlraum.innen.punkte.push_back({o.value(QStringLiteral("f")).toDouble(), o.value(QStringLiteral("q")).toDouble()});
        }
        neu.hohlraum.innen.quelle = text(innen.value(QStringLiteral("source")));
    }
    // seit Fassung 6 (KQ18 a); fehlt der Block, ist der Rand eingespannt wie bis Fassung 5
    if (wurzel.contains(QStringLiteral("rim")))
    {
        const QJsonObject r = wurzel.value(QStringLiteral("rim")).toObject();
        const QString halt = r.value(QStringLiteral("support")).toString();
        if (halt == QLatin1String("elastic")) neu.rand.halt = koerper::Rand::Halt::Elastisch;
        else if (halt != QLatin1String("clamped")) return false;  // ein unbekannter Halt: nicht raten
        neu.rand.drehfeder = r.value(QStringLiteral("rotationalStiffness")).toDouble();
        neu.rand.quelle = text(r.value(QStringLiteral("source")));
        // seit Fassung 7 (KQ20 a); fehlt die Liste, traegt der ganze Rand den einen Halt
        for (const QJsonValue& e : r.value(QStringLiteral("sections")).toArray())
        {
            const QJsonObject o = e.toObject();
            const QJsonArray kanten = o.value(QStringLiteral("edges")).toArray();
            if (kanten.size() != 2) return false;
            koerper::Randabschnitt a;
            a.name = text(o.value(QStringLiteral("name")));
            a.kanteVon = kanten.at(0).toInt(-1);
            a.kanteBis = kanten.at(1).toInt(-1);
            a.wegfeder = o.value(QStringLiteral("translationalStiffness")).toDouble();
            a.drehfeder = o.value(QStringLiteral("rotationalStiffness")).toDouble();
            a.quelle = text(o.value(QStringLiteral("source")));
            neu.rand.abschnitte.push_back(std::move(a));
        }
    }
    // seit Fassung 8 (KQ31-1 a); fehlt das Feld, zaehlt nur die erste Leiste wie bis Fassung 7
    if (wurzel.contains(QStringLiteral("barOverlap")))
    {
        const QString art = wurzel.value(QStringLiteral("barOverlap")).toString();
        if (art == QLatin1String("add")) neu.leistenUebereinander = koerper::LeistenUebereinander::Addieren;
        else if (art != QLatin1String("first")) return false;  // eine unbekannte Art: nicht raten
    }
    // seit Fassung 9 (KQ46 a, KQ49 a); fehlt die Liste, gibt es keine Federn an Punkten
    for (const QJsonValue& e : wurzel.value(QStringLiteral("pointSprings")).toArray())
    {
        const QJsonObject o = e.toObject();
        koerper::Punktfeder f;
        f.ort = {o.value(QStringLiteral("x")).toDouble(), o.value(QStringLiteral("y")).toDouble()};
        f.steife = o.value(QStringLiteral("stiffness")).toDouble();
        f.verlustfaktor = o.value(QStringLiteral("lossFactor")).toDouble();
        f.quelle = text(o.value(QStringLiteral("source")));
        neu.punktfedern.push_back(std::move(f));
    }
    plan = std::move(neu);
    return true;
}

bool speichereBauplan(const Bauplan& plan, const QString& pfad)
{
    if (!QDir().mkpath(QFileInfo(pfad).absolutePath())) return false;
    QSaveFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(alsJson(plan));
    return datei.write(doc.toJson(QJsonDocument::Indented)) >= 0 && datei.commit();
}

bool ladeBauplan(const QString& pfad, Bauplan& plan, bool* zuNeu)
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
