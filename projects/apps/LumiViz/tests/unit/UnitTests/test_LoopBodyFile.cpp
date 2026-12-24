/**
 ****************************************************************************************
 * @file   test_LoopKoerperDatei.cpp
 * @brief  Loop, Stufe 31c-5d: der gerechnete Koerper `.lvinstbody` und sein Waechter
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S147/S148: BM3 a, BM5 a,
 *         PL31c-5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung.
 *
 * - Die Datei: Hin- und Rueckweg gleich (Zahlen genau), jedes Feld geschrieben, der Samen als
 *   Text auch mit 64 Bit; falsches Format, zu neue Fassung und kaputte Moden abgewiesen.
 * - Der Abdruck des Bauplans: gleich bei gleichem Bauplan, anders, sobald sich etwas aendert.
 * - Der Waechter (vom Arbeitsordner aus, die Test-Exe aus dem Projekt-Root starten): jeder
 *   mitgelieferte Koerper unter `asset/loop/instrument_bodies/` passt zu seinem Bauplan und
 *   zur Fassung der Rechnung (`kRechenFassung`) — sonst `InstrumentBodyTool` neu laufen
 *   lassen; Stegpunkte und Hoerorte wie im Bauplan, Moden aufsteigend im Fenster, der
 *   statistische Teil schliesst an, die Datei unter rund 10 MB (Kipppunkt von BM3 c). Mit Hohlraum
 *   (F-K1 a) traegt jede Mode ihren Anteil der Luft; die Daempfung ist die der Platte mal ihrem
 *   Anteil plus Anteil der Luft / Guete, die Anteile der Luft summieren sich zu hoechstens 1.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Soundboard.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>
#include <complex>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

kp::Body kleinerKoerper()
{
    kp::Body k;
    k.title = "Pruefkoerper";
    k.description = "von Hand";
    k.buildPlan = "pruef.lvinstbodyplan";
    k.buildPlanFingerprint = std::string(64, 'a');
    k.calculation = {kp::kAlgorithmVersion, "CDT 2.0.1", "Spectra", 3, 5000.0, 0.0, 5000.0, 1234, 12.5};
    k.bridgeKeys = {60, 61, 62};
    k.listeningPoints = {"left", "right"};
    k.air = {1.2, 343.0};
    k.damping = {1.0e-5, 0.05, 0.1};
    k.materialNames = {"spruce", "glass"};
    k.materialLoss = {0.0, 1.0e-3};
    for (int i = 0; i < 2; ++i)
    {
        kp::ModeInBody m;
        m.frequencyHz = 100.0 + 0.1 * i + 1.0 / 3.0;  // nicht in wenigen Stellen darstellbar
        m.lossFactor = 0.0113;
        m.airShare = i == 0 ? 2.0 / 3.0 : 0.0;
        m.materialShare = {1.0 / 3.0, 2.0 / 3.0};
        m.atBridgePoint = {1.0 / 7.0, -2.5, 3.0e-9};
        m.radiation = {{0.1, -0.2}, {1.0 / 3.0, 2.0e-12}};
        m.bridgeAngleDegrees = i == 0 ? -12.0 - 1.0 / 3.0 : 90.0;  // KQ35-2 a
        m.springShare = i == 0 ? 0.25 + 1.0 / 300.0 : 0.0;     // KQ53 a
        k.modes.push_back(m);
    }
    k.statistics.fromHz = 5000.0;
    k.statistics.toHz = 20000.0;
    k.statistics.density = 0.238;
    k.statistics.rise = 2.1e-5;
    k.statistics.bridgeSpread = {0.1, 0.2, 0.3};
    k.statistics.listeningMagnitude = {0.0067, 0.0069};
    k.statistics.bridgeAngleDegrees = 12.0 + 2.0 / 3.0;  // KQ35-2 a
    k.statistics.parallelShare = 0.4 + 1.0 / 300.0;  // KQ35-1 a
    k.statistics.seed = 0x8000000000000005ull;  // passt nicht in eine JSON-Zahl
    k.statistics.bandFromHz = 2500.0;
    k.statistics.bandToHz = 5000.0;
    k.statistics.bandModes = 528;
    k.statistics.materialShare = {0.25, 0.75};
    k.statistics.materialLoss = k.materialLoss;  // die Datei traegt sie einmal, am Koerper
    return k;
}

}  // namespace

TEST_CASE("Loop Koerper 31c-5d Datei")
{
    const kp::Body k = kleinerKoerper();
    const QJsonObject json = alsJson(k);
    CHECK(json.value(QStringLiteral("format")).toString() == QLatin1String(kBodyFormat));
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBodyVersion);
    for (const char* feld : {"title", "description", "units", "origin", "plan", "measurement", "computation", "bridgePoints",
                             "listeningPoints", "air", "damping", "materials", "modes", "statistical"})
        CHECK_MESSAGE(json.contains(QLatin1String(feld)), feld);
    // S304 (RG1 a, Fassung 9): der Steg je Stegpunkt; ohne Angabe der Hauptsteg
    {
        CHECK(k.bridgeOf(1) == 0);
        kp::Body zwei = k;
        zwei.bridgeKeys = {60, 61, 60};
        zwei.bridgeIndices = {0, 0, 1};
        kp::Body gelesen;
        REQUIRE(fromJson(alsJson(zwei), gelesen));
        CHECK(gelesen == zwei);
        CHECK(gelesen.bridgeOf(2) == 1);
        CHECK(bridgePointOf(gelesen, 60) == 0);
        CHECK(bridgePointOf(gelesen, 60, 1) == 2);
    }
    // KQ25 a (Fassung 4): die Herkunft steht immer in der Datei; ein gerechneter Koerper nennt `plan`
    CHECK(json.value(QStringLiteral("origin")).toString() == QStringLiteral("plan"));
    {
        kp::Body gemessen = k;
        gemessen.origin = kp::Origin::Measurement;
        gemessen.buildPlan.clear();
        gemessen.buildPlanFingerprint.clear();
        gemessen.measurement = "pruef.lvinstbodyfit";
        gemessen.measurementFingerprint = std::string(64, 'b');
        gemessen.fitVersion = kp::kFitVersion;
        const QJsonObject mj = alsJson(gemessen);
        CHECK(mj.value(QStringLiteral("origin")).toString() == QStringLiteral("measurement"));
        CHECK(mj.value(QStringLiteral("measurement")).toObject().value(QStringLiteral("fitVersion")).toInt() == kp::kFitVersion);
        CHECK(mj.value(QStringLiteral("units")).toString().contains(QStringLiteral("measured")));
        kp::Body mz;
        REQUIRE(fromJson(mj, mz));
        CHECK(mz == gemessen);
        CHECK(mz.origin == kp::Origin::Measurement);
        // eine unbekannte Herkunft macht die Datei unlesbar
        QJsonObject fremdeHerkunft = mj;
        fremdeHerkunft[QStringLiteral("origin")] = QStringLiteral("guess");
        CHECK_FALSE(fromJson(fremdeHerkunft, mz));
        // Fassung 3 (vor KQ25 a): ohne `origin` und `measurement` — ein Koerper aus einem Bauplan
        QJsonObject drei = json;
        drei[QStringLiteral("version")] = 3;
        drei.remove(QStringLiteral("origin"));
        drei.remove(QStringLiteral("measurement"));
        kp::Body ausDrei;
        REQUIRE(fromJson(drei, ausDrei));
        CHECK(ausDrei == k);
        // der Abdruck einer Beschreibung haengt nicht an den Zeilenenden
        CHECK(measurementFingerprint(QByteArray("{\n \"a\": 1\n}\n")) == measurementFingerprint(QByteArray("{\r\n \"a\": 1\r\n}\r\n")));
        CHECK(measurementFingerprint(QByteArray("{\n \"a\": 1\n}\n")) != measurementFingerprint(QByteArray("{\n \"a\": 2\n}\n")));
    }
    CHECK(json.value(QStringLiteral("statistical")).toObject().value(QStringLiteral("seed")).toString() ==
          QStringLiteral("9223372036854775813"));

    kp::Body zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == k);

    // KQ35-2 a (Fassung 5): die Richtung am Steg steht immer in der Datei, je Mode und im statistischen Teil
    {
        const QJsonObject stJson = json.value(QStringLiteral("statistical")).toObject();
        CHECK(stJson.contains(QStringLiteral("bridgeAngle")));
        CHECK(stJson.contains(QStringLiteral("parallelFactor")));
        QJsonArray ohne;
        for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray())
        {
            QJsonObject o = e.toObject();
            CHECK(o.contains(QStringLiteral("bridgeAngle")));
            o.remove(QStringLiteral("bridgeAngle"));
            ohne.append(o);
        }
        // Fassung 4: ohne die Felder — jede Mode senkrecht, keine Moden parallel zur Decke
        QJsonObject vier = json;
        vier[QStringLiteral("version")] = 4;
        vier[QStringLiteral("modes")] = ohne;
        QJsonObject stOhne = stJson;
        stOhne.remove(QStringLiteral("bridgeAngle"));
        stOhne.remove(QStringLiteral("parallelFactor"));
        vier[QStringLiteral("statistical")] = stOhne;
        kp::Body ausVier;
        REQUIRE(fromJson(vier, ausVier));
        kp::Body senkrecht = k;
        for (kp::ModeInBody& m : senkrecht.modes) m.bridgeAngleDegrees = 0.0;
        senkrecht.statistics.bridgeAngleDegrees = 0.0;
        senkrecht.statistics.parallelShare = 0.0;
        CHECK(ausVier == senkrecht);
        // ein Winkel ueber 90 Grad macht die Datei unlesbar
        QJsonArray schief = json.value(QStringLiteral("modes")).toArray();
        QJsonObject erste = schief[0].toObject();
        erste[QStringLiteral("bridgeAngle")] = 91.0;
        schief[0] = erste;
        QJsonObject kaputterWinkel = json;
        kaputterWinkel[QStringLiteral("modes")] = schief;
        kp::Body nicht;
        CHECK_FALSE(fromJson(kaputterWinkel, nicht));
    }

    // KQ53 a (Fassung 6): der Anteil der Federn steht immer in der Datei, je Mode
    {
        QJsonArray ohne;
        for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray())
        {
            QJsonObject o = e.toObject();
            CHECK(o.contains(QStringLiteral("springShare")));
            o.remove(QStringLiteral("springShare"));
            ohne.append(o);
        }
        // Fassung 5: ohne das Feld — keine Federn
        QJsonObject fuenf = json;
        fuenf[QStringLiteral("version")] = 5;
        fuenf[QStringLiteral("modes")] = ohne;
        kp::Body ausFuenf;
        REQUIRE(fromJson(fuenf, ausFuenf));
        kp::Body ohneFedern = k;
        for (kp::ModeInBody& m : ohneFedern.modes) m.springShare = 0.0;
        CHECK(ausFuenf == ohneFedern);
        // ein Anteil ueber 1 macht die Datei unlesbar
        QJsonArray zuViel = json.value(QStringLiteral("modes")).toArray();
        QJsonObject erste = zuViel[0].toObject();
        erste[QStringLiteral("springShare")] = 1.5;
        zuViel[0] = erste;
        QJsonObject kaputterAnteil = json;
        kaputterAnteil[QStringLiteral("modes")] = zuViel;
        kp::Body nicht;
        CHECK_FALSE(fromJson(kaputterAnteil, nicht));
    }

    // ein leerer Koerper geht auch hin und zurueck
    kp::Body leer;
    REQUIRE(fromJson(alsJson(kp::Body{}), leer));
    CHECK(leer == kp::Body{});

    bool zuNeu = true;
    kp::Body bleibt = kleinerKoerper();
    QJsonObject fremd = json;
    fremd[QStringLiteral("format")] = QLatin1String(kBuildPlanFormat);
    CHECK_FALSE(fromJson(fremd, bleibt, &zuNeu));
    CHECK_FALSE(zuNeu);
    QJsonObject neuer = json;
    neuer[QStringLiteral("version")] = kp::kBodyVersion + 1;
    CHECK_FALSE(fromJson(neuer, bleibt, &zuNeu));
    CHECK(zuNeu);
    // eine Mode mit zu wenigen Werten am Steg
    QJsonObject kaputt = json;
    QJsonArray moden = json.value(QStringLiteral("modes")).toArray();
    QJsonObject mode = moden[0].toObject();
    mode[QStringLiteral("bridge")] = QJsonArray{1.0};
    moden[0] = mode;
    kaputt[QStringLiteral("modes")] = moden;
    CHECK_FALSE(fromJson(kaputt, bleibt));
    CHECK(bleibt == kleinerKoerper());
    // Anteile, die nicht zu den Werkstoffen passen
    QJsonObject kaputtAnteil = json;
    moden = json.value(QStringLiteral("modes")).toArray();
    mode = moden[0].toObject();
    mode[QStringLiteral("materialShares")] = QJsonArray{1.0};
    moden[0] = mode;
    kaputtAnteil[QStringLiteral("modes")] = moden;
    CHECK_FALSE(fromJson(kaputtAnteil, bleibt));

    // Fassung 1 (vor DM1 a): ohne Werkstoffe und Anteile — bleibt lesbar
    QJsonObject alt = json;
    alt[QStringLiteral("version")] = 1;
    alt.remove(QStringLiteral("materials"));
    moden = json.value(QStringLiteral("modes")).toArray();
    for (int i = 0; i < moden.size(); ++i)
    {
        QJsonObject o = moden[i].toObject();
        o.remove(QStringLiteral("materialShares"));
        moden[i] = o;
    }
    alt[QStringLiteral("modes")] = moden;
    QJsonObject altStat = alt.value(QStringLiteral("statistical")).toObject();
    altStat.remove(QStringLiteral("materialShares"));
    alt[QStringLiteral("statistical")] = altStat;
    kp::Body ausAlt;
    REQUIRE(fromJson(alt, ausAlt));
    CHECK(ausAlt.materialNames.empty());
    CHECK(ausAlt.modes.size() == 2);
    CHECK(ausAlt.modes[0].materialShare.empty());
    CHECK(ausAlt.modes[0].lossFactor == k.modes[0].lossFactor);
    CHECK(ausAlt.statistics.materialShare.empty());

    // Fassung 2 (vor F-K1 a): ohne den Anteil der Luft — bleibt lesbar, der Anteil ist 0
    for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray()) CHECK(e.toObject().contains(QStringLiteral("airShare")));
    QJsonObject zwei = json;
    zwei[QStringLiteral("version")] = 2;
    moden = json.value(QStringLiteral("modes")).toArray();
    for (int i = 0; i < moden.size(); ++i)
    {
        QJsonObject o = moden[i].toObject();
        o.remove(QStringLiteral("airShare"));
        moden[i] = o;
    }
    zwei[QStringLiteral("modes")] = moden;
    kp::Body ausZwei;
    REQUIRE(fromJson(zwei, ausZwei));
    CHECK(ausZwei.modes[0].airShare == 0.0);
    CHECK(ausZwei.modes[0].lossFactor == k.modes[0].lossFactor);

    // ueber eine Datei
    const QString pfad = QDir::temp().filePath(QStringLiteral("lumiviz_test_koerper") + QLatin1String(kBodyExtension));
    REQUIRE(saveBody(k, pfad));
    kp::Body geladen;
    REQUIRE(loadBody(pfad, geladen));
    CHECK(geladen == k);
    QFile::remove(pfad);
}

TEST_CASE("Loop Koerper 31c-5d Abdruck")
{
    kp::BuildPlan plan;
    plan.title = "Pruefplatte";
    plan.plate.material = "spruce";
    plan.plate.thickness = 0.008;
    plan.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}};
    const QString a = buildPlanFingerprint(plan);
    CHECK(a.size() == 64);
    CHECK(a == buildPlanFingerprint(plan));
    kp::BuildPlan anders = plan;
    anders.plate.thickness = 0.009;
    CHECK(buildPlanFingerprint(anders) != a);
    anders = plan;
    anders.listeningPoints.push_back({"left", {0.5, 0.2}, 0.15, "von Hand"});
    CHECK(buildPlanFingerprint(anders) != a);
}

TEST_CASE("Loop Koerper 31c-5d Waechter")
{
    const QDir ordner(QStringLiteral("asset/loop/instrument_bodies"));
    REQUIRE_MESSAGE(ordner.exists(), "die Test-Exe aus dem Projekt-Root starten");
    const QStringList koerper = ordner.entryList({QStringLiteral("*") + QLatin1String(kBodyExtension)}, QDir::Files, QDir::Name);
    CHECK(koerper.contains(QStringLiteral("steinway_d") + QLatin1String(kBodyExtension)));
    CHECK(koerper.contains(QStringLiteral("oud") + QLatin1String(kBodyExtension)));
    CHECK(koerper.contains(QStringLiteral("lute") + QLatin1String(kBodyExtension)));
    CHECK(koerper.contains(QStringLiteral("harpsichord") + QLatin1String(kBodyExtension)));
    CHECK(koerper.contains(QStringLiteral("concert_harp") + QLatin1String(kBodyExtension)));
    CHECK(koerper.contains(QStringLiteral("classical_guitar") + QLatin1String(kBodyExtension)));  // gemessen (KQ25 a)
    for (const QString& name : koerper)
    {
        CAPTURE(name.toStdString());
        const QString pfad = ordner.filePath(name);
        kp::Body k;
        REQUIRE(loadBody(pfad, k));
        if (k.origin == kp::Origin::Measurement)
        {
            // KQ25 a: ein gemessener Koerper haengt an seiner Beschreibung `.lvinstbodyfit` und an der Fassung des
            // Fits. Sonst neu schreiben: python asset/loop/instrument_bodies/make_gitarre.py <Messdatei>
            QFile fitDatei(ordner.filePath(QString::fromStdString(k.measurement)));
            REQUIRE_MESSAGE(fitDatei.open(QIODevice::ReadOnly), "Beschreibung ", k.measurement, " fehlt");
            const QByteArray inhalt = fitDatei.readAll();
            CHECK_MESSAGE(k.measurementFingerprint == measurementFingerprint(inhalt).toStdString(),
                          "die Beschreibung hat sich geaendert — make_gitarre.py neu laufen lassen");
            CHECK_MESSAGE(k.fitVersion == kp::kFitVersion, "der Fit hat sich geaendert (kFitFassung) — make_gitarre.py neu laufen lassen");
            const QJsonObject fit = QJsonDocument::fromJson(inhalt).object();
            CHECK(fit.value(QStringLiteral("format")).toString() == QLatin1String(kFitFormat));
            CHECK(fit.value(QStringLiteral("fitVersion")).toInt() == kp::kFitVersion);
            CHECK_FALSE(fit.value(QStringLiteral("source")).toString().isEmpty());
            const QJsonArray punkte = fit.value(QStringLiteral("bridgePoints")).toArray();
            REQUIRE(static_cast<std::size_t>(punkte.size()) == k.bridgeKeys.size());
            for (int i = 0; i < punkte.size(); ++i)
            {
                CHECK(punkte[i].toObject().value(QStringLiteral("key")).toInt() == k.bridgeKeys[static_cast<std::size_t>(i)]);
                CHECK_FALSE(punkte[i].toObject().value(QStringLiteral("source")).toString().isEmpty());
            }
            const QJsonArray orte = fit.value(QStringLiteral("listeningPoints")).toArray();
            REQUIRE(static_cast<std::size_t>(orte.size()) == k.listeningPoints.size());
            for (int i = 0; i < orte.size(); ++i)
                CHECK(orte[i].toObject().value(QStringLiteral("name")).toString().toStdString() == k.listeningPoints[static_cast<std::size_t>(i)]);
            // kein Bauplan, keine Werkstoffe: die Daempfung ist je Mode gemessen
            CHECK(k.buildPlan.empty());
            CHECK(k.materialNames.empty());
            REQUIRE_FALSE(k.modes.empty());
            int falsch = 0;
            for (std::size_t i = 0; i < k.modes.size(); ++i)
            {
                const kp::ModeInBody& m = k.modes[i];
                falsch += (m.frequencyHz >= k.calculation.fromHz && m.frequencyHz < k.calculation.toHz) ? 0 : 1;
                falsch += (i == 0 || m.frequencyHz >= k.modes[i - 1].frequencyHz) ? 0 : 1;
                falsch += (m.lossFactor > 0.0 && m.lossFactor < 0.5) ? 0 : 1;
                falsch += (m.materialShare.empty() && m.airShare == 0.0) ? 0 : 1;
                // KQ35-1 a: eine Mode nur parallel zur Decke strahlt nicht ab
                if (std::abs(m.bridgeAngleDegrees) == 90.0)
                    for (const std::complex<double>& g : m.radiation) falsch += g == std::complex<double>{0.0, 0.0} ? 0 : 1;
            }
            CHECK(falsch == 0);
            // KQ26 a: ein statistischer Teil schliesst an, seine Groessen stammen aus der Messung. Die Beschreibung
            // nennt die Moden, mit denen das Skript den Pegel gestellt hat — es muessen die von `ziehe` sein.
            if (k.statistics.density > 0.0)
            {
                CHECK(k.statistics.fromHz == k.calculation.toHz);
                CHECK(k.statistics.toHz > k.statistics.fromHz);
                CHECK(k.statistics.bridgeSpread.size() == k.bridgeKeys.size());
                CHECK(k.statistics.listeningMagnitude.size() == k.listeningPoints.size());
                CHECK(k.statistics.materialShare.empty());
                CHECK(k.statistics.damping.lossFactor(k.statistics.fromHz) > 0.0);
                const std::vector<kp::ModeInBody> gezogen = kp::drawModes(k.statistics);
                const QJsonObject st = fit.value(QStringLiteral("check")).toObject().value(QStringLiteral("statistical")).toObject();
                REQUIRE(static_cast<int>(gezogen.size()) == st.value(QStringLiteral("drawnModes")).toInt());
                const QJsonArray erste = st.value(QStringLiteral("drawnFirstHz")).toArray();
                REQUIRE(static_cast<std::size_t>(erste.size()) <= gezogen.size());
                for (int i = 0; i < erste.size(); ++i)
                    CHECK(gezogen[static_cast<std::size_t>(i)].frequencyHz == doctest::Approx(erste[i].toDouble()).epsilon(1e-9));
                CHECK(gezogen.back().frequencyHz == doctest::Approx(st.value(QStringLiteral("drawnLastHz")).toDouble()).epsilon(1e-9));
                int daneben = 0;
                for (const kp::ModeInBody& m : gezogen) daneben += (m.lossFactor > 0.0 && m.lossFactor < 0.5) ? 0 : 1;
                CHECK(daneben == 0);
            }
            MESSAGE(name.toStdString(), ": ", k.modes.size(), " gemessene Moden bis ", k.calculation.toHz, " Hz, statistisch bis ",
                    k.statistics.toHz, " Hz");
            continue;
        }
        kp::BuildPlan plan;
        REQUIRE_MESSAGE(loadBuildPlan(ordner.filePath(QString::fromStdString(k.buildPlan)), plan), "Bauplan ", k.buildPlan, " fehlt");

        // passt der Koerper zu seinem Bauplan und zur Rechnung? Sonst neu rechnen:
        //   InstrumentBodyTool asset/loop/instrument_bodies/<name>.lvinstbodyplan --to <bis>
        CHECK_MESSAGE(k.buildPlanFingerprint == buildPlanFingerprint(plan).toStdString(),
                      "der Bauplan hat sich geaendert — InstrumentBodyTool neu laufen lassen");
        CHECK_MESSAGE(k.calculation.version == kp::kAlgorithmVersion, "die Rechnung hat sich geaendert (kRechenFassung) — InstrumentBodyTool neu laufen lassen");

        // Stegpunkte und Hoerorte wie im Bauplan
        REQUIRE(k.bridgeKeys.size() == plan.bridgePoints.size());
        for (std::size_t i = 0; i < k.bridgeKeys.size(); ++i) CHECK(k.bridgeKeys[i] == plan.bridgePoints[i].key);
        REQUIRE(k.listeningPoints.size() == plan.listeningPoints.size());
        for (std::size_t i = 0; i < k.listeningPoints.size(); ++i) CHECK(k.listeningPoints[i] == plan.listeningPoints[i].name);

        // die Werkstoffe wie im Bauplan, mit ihrem Verlustfaktor (DM1 a)
        REQUIRE(k.materialNames.size() == plan.materials.size());
        REQUIRE(k.materialLoss.size() == plan.materials.size());
        for (std::size_t w = 0; w < k.materialNames.size(); ++w)
        {
            CHECK(k.materialNames[w] == plan.materials[w].name);
            CHECK(k.materialLoss[w] == plan.materials[w].lossFactor);
        }

        // Moden aufsteigend im Fenster, je Mode Anteile je Werkstoff (Summe 1), die Daempfung daraus
        // (DM1 a); der statistische Teil schliesst an
        REQUIRE_FALSE(k.modes.empty());
        // KQ49 a, KQ53 a: mit Federn an Punkten traegt jede Mode den Anteil der Federn; deren Verlust liegt zwischen
        // dem kleinsten und dem groessten Verlustfaktor der Federn (genau, wenn alle denselben tragen)
        double federVerlustVon = 0.0, federVerlustBis = 0.0;
        for (std::size_t f = 0; f < plan.pointSprings.size(); ++f)
        {
            const double v = plan.pointSprings[f].lossFactor;
            federVerlustVon = f == 0 ? v : std::min(federVerlustVon, v);
            federVerlustBis = f == 0 ? v : std::max(federVerlustBis, v);
        }
        int falsch = 0, mitFedern = 0;
        double luftSumme = 0.0;
        for (std::size_t i = 0; i < k.modes.size(); ++i)
        {
            const kp::ModeInBody& m = k.modes[i];
            falsch += (m.frequencyHz >= k.calculation.fromHz && m.frequencyHz < k.calculation.toHz) ? 0 : 1;
            falsch += (i == 0 || m.frequencyHz >= k.modes[i - 1].frequencyHz) ? 0 : 1;
            double summe = 0.0;
            for (const double a : m.materialShare) summe += a;
            falsch += m.materialShare.size() == k.materialNames.size() && std::abs(summe - 1.0) < 1e-9 ? 0 : 1;
            const double etaPlatte = kp::lossFactorFromShares(k.damping, m.frequencyHz, m.materialShare, k.materialLoss);
            falsch += m.springShare >= 0.0 && m.springShare < 1.0 && (!plan.pointSprings.empty() || m.springShare == 0.0) ? 0 : 1;
            mitFedern += m.springShare > 0.0 ? 1 : 0;
            // mit Federn (KQ49 a): die Platte mal ihrem Anteil plus der Verlust der Federn; mit Hohlraum (F-K1 a): das
            // mal dem Anteil der Platte plus Anteil der Luft / Guete
            double etaVon = (1.0 - m.springShare) * etaPlatte + m.springShare * federVerlustVon;
            double etaBis = (1.0 - m.springShare) * etaPlatte + m.springShare * federVerlustBis;
            falsch += m.airShare >= 0.0 && m.airShare <= 1.0 && (plan.cavity.an() || m.airShare == 0.0) ? 0 : 1;
            // KQ59 a, KQ63 a: im Rohr ist ein Teil der Luft laengs, mit eigener Guete; sonst 0
            falsch += m.tubeShare >= 0.0 && m.tubeShare <= m.airShare + 1e-12 && (plan.cavity.asTube() || m.tubeShare == 0.0) ? 0 : 1;
            // KQ71 a (Fassung 8): der Verlust der Luft steht je Mode in der Datei; mit Muendungskorrektur und Gueten
            // (KQ63 a) muss er zu den Anteilen passen, mit den Oeffnungen aus ihrer Geometrie mindestens den inneren
            // Verlust tragen (positiv mit Luft)
            falsch += plan.cavity.an() || m.airLoss == 0.0 ? 0 : 1;
            if (plan.cavity.an())
            {
                if (!plan.cavity.fromGeometry())
                {
                    const double luftVerlust = (m.airShare - m.tubeShare) / plan.cavity.qFactor +
                                               (plan.cavity.asTube() ? m.tubeShare / plan.cavity.tube.qFactor : 0.0);
                    falsch += std::abs(m.airLoss - luftVerlust) <= 1e-12 + 1e-9 * luftVerlust ? 0 : 1;
                }
                else
                    falsch += m.airShare <= 1e-9 || m.airLoss > 0.0 ? 0 : 1;
                etaVon = (1.0 - m.airShare) * etaVon + m.airLoss;
                etaBis = (1.0 - m.airShare) * etaBis + m.airLoss;
            }
            luftSumme += m.airShare - m.tubeShare;
            falsch += m.lossFactor > etaVon - 1e-12 && m.lossFactor < etaBis + 1e-12 ? 0 : 1;
        }
        CHECK(falsch == 0);
        // ein Bauplan mit Federn gibt (fast) jeder Mode einen Anteil — sonst ist der Koerper ohne sie gerechnet
        if (!plan.pointSprings.empty()) CHECK(mitFedern > static_cast<int>(k.modes.size()) / 2);
        // die Luft in den Loechern ist ein Freiheitsgrad: ueber alle Moden hoechstens 1, im Fenster fast alles; im Rohr
        // (KQ59 a) ist es einer je Loch und Oeffnung, ohne die Moden der Frequenz 0 (Durchfluss ohne Druck)
        if (plan.cavity.an())
        {
            const double grenze =
                plan.cavity.asTube() ? static_cast<double>(plan.plate.holes.size() + plan.cavity.openings.size()) : 1.0;
            CHECK(luftSumme <= grenze + 1e-9);
            CHECK(luftSumme > 0.9);
        }
        if (k.statistics.density > 0.0)
        {
            CHECK(k.statistics.fromHz == k.calculation.toHz);
            CHECK(k.statistics.bridgeSpread.size() == k.bridgeKeys.size());
            CHECK(k.statistics.listeningMagnitude.size() == k.listeningPoints.size());
        }
        const double mb = static_cast<double>(QFileInfo(pfad).size()) / 1048576.0;
        MESSAGE(name.toStdString(), ": ", k.modes.size(), " Moden bis ", k.calculation.toHz, " Hz, statistisch bis ", k.statistics.toHz,
                " Hz, ", mb, " MB");
        CHECK_MESSAGE(mb < 10.0, "der Koerper waechst ueber rund 10 MB — Kipppunkt von BM3 c (binaer)");
    }
}
