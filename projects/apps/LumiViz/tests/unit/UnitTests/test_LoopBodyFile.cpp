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

kp::Body smallBody()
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

TEST_CASE("Loop body 31c-5d File")
{
    const kp::Body k = smallBody();
    const QJsonObject json = alsJson(k);
    CHECK(json.value(QStringLiteral("format")).toString() == QLatin1String(kBodyFormat));
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBodyVersion);
    for (const char* field : {"title", "description", "units", "origin", "plan", "measurement", "computation", "bridgePoints",
                             "listeningPoints", "air", "damping", "materials", "modes", "statistical"})
        CHECK_MESSAGE(json.contains(QLatin1String(field)), field);
    // S304 (RG1 a, Fassung 9): der Steg je Stegpunkt; ohne Angabe der Hauptsteg
    {
        CHECK(k.bridgeOf(1) == 0);
        kp::Body two = k;
        two.bridgeKeys = {60, 61, 60};
        two.bridgeIndices = {0, 0, 1};
        kp::Body loaded;
        REQUIRE(fromJson(alsJson(two), loaded));
        CHECK(loaded == two);
        CHECK(loaded.bridgeOf(2) == 1);
        CHECK(bridgePointOf(loaded, 60) == 0);
        CHECK(bridgePointOf(loaded, 60, 1) == 2);
    }
    // KQ25 a (Fassung 4): die Herkunft steht immer in der Datei; ein gerechneter Koerper nennt `plan`
    CHECK(json.value(QStringLiteral("origin")).toString() == QStringLiteral("plan"));
    {
        kp::Body measured = k;
        measured.origin = kp::Origin::Measurement;
        measured.buildPlan.clear();
        measured.buildPlanFingerprint.clear();
        measured.measurement = "pruef.lvinstbodyfit";
        measured.measurementFingerprint = std::string(64, 'b');
        measured.fitVersion = kp::kFitVersion;
        const QJsonObject mj = alsJson(measured);
        CHECK(mj.value(QStringLiteral("origin")).toString() == QStringLiteral("measurement"));
        CHECK(mj.value(QStringLiteral("measurement")).toObject().value(QStringLiteral("fitVersion")).toInt() == kp::kFitVersion);
        CHECK(mj.value(QStringLiteral("units")).toString().contains(QStringLiteral("measured")));
        kp::Body mz;
        REQUIRE(fromJson(mj, mz));
        CHECK(mz == measured);
        CHECK(mz.origin == kp::Origin::Measurement);
        // eine unbekannte Herkunft macht die Datei unlesbar
        QJsonObject foreignOrigin = mj;
        foreignOrigin[QStringLiteral("origin")] = QStringLiteral("guess");
        CHECK_FALSE(fromJson(foreignOrigin, mz));
        // Fassung 3 (vor KQ25 a): ohne `origin` und `measurement` — ein Koerper aus einem Bauplan
        QJsonObject three = json;
        three[QStringLiteral("version")] = 3;
        three.remove(QStringLiteral("origin"));
        three.remove(QStringLiteral("measurement"));
        kp::Body fromThree;
        REQUIRE(fromJson(three, fromThree));
        CHECK(fromThree == k);
        // der Abdruck einer Beschreibung haengt nicht an den Zeilenenden
        CHECK(measurementFingerprint(QByteArray("{\n \"a\": 1\n}\n")) == measurementFingerprint(QByteArray("{\r\n \"a\": 1\r\n}\r\n")));
        CHECK(measurementFingerprint(QByteArray("{\n \"a\": 1\n}\n")) != measurementFingerprint(QByteArray("{\n \"a\": 2\n}\n")));
    }
    CHECK(json.value(QStringLiteral("statistical")).toObject().value(QStringLiteral("seed")).toString() ==
          QStringLiteral("9223372036854775813"));

    kp::Body back;
    REQUIRE(fromJson(json, back));
    CHECK(back == k);

    // KQ35-2 a (Fassung 5): die Richtung am Steg steht immer in der Datei, je Mode und im statistischen Teil
    {
        const QJsonObject stJson = json.value(QStringLiteral("statistical")).toObject();
        CHECK(stJson.contains(QStringLiteral("bridgeAngle")));
        CHECK(stJson.contains(QStringLiteral("parallelFactor")));
        QJsonArray without;
        for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray())
        {
            QJsonObject o = e.toObject();
            CHECK(o.contains(QStringLiteral("bridgeAngle")));
            o.remove(QStringLiteral("bridgeAngle"));
            without.append(o);
        }
        // Fassung 4: ohne die Felder — jede Mode senkrecht, keine Moden parallel zur Decke
        QJsonObject four = json;
        four[QStringLiteral("version")] = 4;
        four[QStringLiteral("modes")] = without;
        QJsonObject stWithout = stJson;
        stWithout.remove(QStringLiteral("bridgeAngle"));
        stWithout.remove(QStringLiteral("parallelFactor"));
        four[QStringLiteral("statistical")] = stWithout;
        kp::Body fromFour;
        REQUIRE(fromJson(four, fromFour));
        kp::Body vertical = k;
        for (kp::ModeInBody& m : vertical.modes) m.bridgeAngleDegrees = 0.0;
        vertical.statistics.bridgeAngleDegrees = 0.0;
        vertical.statistics.parallelShare = 0.0;
        CHECK(fromFour == vertical);
        // ein Winkel ueber 90 Grad macht die Datei unlesbar
        QJsonArray skewed = json.value(QStringLiteral("modes")).toArray();
        QJsonObject first = skewed[0].toObject();
        first[QStringLiteral("bridgeAngle")] = 91.0;
        skewed[0] = first;
        QJsonObject brokenAngle = json;
        brokenAngle[QStringLiteral("modes")] = skewed;
        kp::Body rejected;
        CHECK_FALSE(fromJson(brokenAngle, rejected));
    }

    // KQ53 a (Fassung 6): der Anteil der Federn steht immer in der Datei, je Mode
    {
        QJsonArray without;
        for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray())
        {
            QJsonObject o = e.toObject();
            CHECK(o.contains(QStringLiteral("springShare")));
            o.remove(QStringLiteral("springShare"));
            without.append(o);
        }
        // Fassung 5: ohne das Feld — keine Federn
        QJsonObject five = json;
        five[QStringLiteral("version")] = 5;
        five[QStringLiteral("modes")] = without;
        kp::Body fromFive;
        REQUIRE(fromJson(five, fromFive));
        kp::Body withoutSprings = k;
        for (kp::ModeInBody& m : withoutSprings.modes) m.springShare = 0.0;
        CHECK(fromFive == withoutSprings);
        // ein Anteil ueber 1 macht die Datei unlesbar
        QJsonArray tooMuch = json.value(QStringLiteral("modes")).toArray();
        QJsonObject first = tooMuch[0].toObject();
        first[QStringLiteral("springShare")] = 1.5;
        tooMuch[0] = first;
        QJsonObject brokenShare = json;
        brokenShare[QStringLiteral("modes")] = tooMuch;
        kp::Body rejected;
        CHECK_FALSE(fromJson(brokenShare, rejected));
    }

    // ein leerer Koerper geht auch hin und zurueck
    kp::Body empty;
    REQUIRE(fromJson(alsJson(kp::Body{}), empty));
    CHECK(empty == kp::Body{});

    bool tooNew = true;
    kp::Body stays = smallBody();
    QJsonObject foreign = json;
    foreign[QStringLiteral("format")] = QLatin1String(kBuildPlanFormat);
    CHECK_FALSE(fromJson(foreign, stays, &tooNew));
    CHECK_FALSE(tooNew);
    QJsonObject newer = json;
    newer[QStringLiteral("version")] = kp::kBodyVersion + 1;
    CHECK_FALSE(fromJson(newer, stays, &tooNew));
    CHECK(tooNew);
    // eine Mode mit zu wenigen Werten am Steg
    QJsonObject broken = json;
    QJsonArray modes = json.value(QStringLiteral("modes")).toArray();
    QJsonObject mode = modes[0].toObject();
    mode[QStringLiteral("bridge")] = QJsonArray{1.0};
    modes[0] = mode;
    broken[QStringLiteral("modes")] = modes;
    CHECK_FALSE(fromJson(broken, stays));
    CHECK(stays == smallBody());
    // Anteile, die nicht zu den Werkstoffen passen
    QJsonObject brokenShareStat = json;
    modes = json.value(QStringLiteral("modes")).toArray();
    mode = modes[0].toObject();
    mode[QStringLiteral("materialShares")] = QJsonArray{1.0};
    modes[0] = mode;
    brokenShareStat[QStringLiteral("modes")] = modes;
    CHECK_FALSE(fromJson(brokenShareStat, stays));

    // Fassung 1 (vor DM1 a): ohne Werkstoffe und Anteile — bleibt lesbar
    QJsonObject old = json;
    old[QStringLiteral("version")] = 1;
    old.remove(QStringLiteral("materials"));
    modes = json.value(QStringLiteral("modes")).toArray();
    for (int i = 0; i < modes.size(); ++i)
    {
        QJsonObject o = modes[i].toObject();
        o.remove(QStringLiteral("materialShares"));
        modes[i] = o;
    }
    old[QStringLiteral("modes")] = modes;
    QJsonObject oldStat = old.value(QStringLiteral("statistical")).toObject();
    oldStat.remove(QStringLiteral("materialShares"));
    old[QStringLiteral("statistical")] = oldStat;
    kp::Body fromOld;
    REQUIRE(fromJson(old, fromOld));
    CHECK(fromOld.materialNames.empty());
    CHECK(fromOld.modes.size() == 2);
    CHECK(fromOld.modes[0].materialShare.empty());
    CHECK(fromOld.modes[0].lossFactor == k.modes[0].lossFactor);
    CHECK(fromOld.statistics.materialShare.empty());

    // Fassung 2 (vor F-K1 a): ohne den Anteil der Luft — bleibt lesbar, der Anteil ist 0
    for (const QJsonValue& e : json.value(QStringLiteral("modes")).toArray()) CHECK(e.toObject().contains(QStringLiteral("airShare")));
    QJsonObject two = json;
    two[QStringLiteral("version")] = 2;
    modes = json.value(QStringLiteral("modes")).toArray();
    for (int i = 0; i < modes.size(); ++i)
    {
        QJsonObject o = modes[i].toObject();
        o.remove(QStringLiteral("airShare"));
        modes[i] = o;
    }
    two[QStringLiteral("modes")] = modes;
    kp::Body fromTwo;
    REQUIRE(fromJson(two, fromTwo));
    CHECK(fromTwo.modes[0].airShare == 0.0);
    CHECK(fromTwo.modes[0].lossFactor == k.modes[0].lossFactor);

    // ueber eine Datei
    const QString filePath = QDir::temp().filePath(QStringLiteral("lumiviz_test_koerper") + QLatin1String(kBodyExtension));
    REQUIRE(saveBody(k, filePath));
    kp::Body loaded;
    REQUIRE(loadBody(filePath, loaded));
    CHECK(loaded == k);
    QFile::remove(filePath);
}

TEST_CASE("Loop body 31c-5d Fingerprint")
{
    kp::BuildPlan plan;
    plan.title = "Pruefplatte";
    plan.plate.material = "spruce";
    plan.plate.thickness = 0.008;
    plan.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}};
    const QString a = buildPlanFingerprint(plan);
    CHECK(a.size() == 64);
    CHECK(a == buildPlanFingerprint(plan));
    kp::BuildPlan different = plan;
    different.plate.thickness = 0.009;
    CHECK(buildPlanFingerprint(different) != a);
    different = plan;
    different.listeningPoints.push_back({"left", {0.5, 0.2}, 0.15, "von Hand"});
    CHECK(buildPlanFingerprint(different) != a);
}

TEST_CASE("Loop body 31c-5d Guard")
{
    const QDir folder(QStringLiteral("asset/loop/instrument_bodies"));
    REQUIRE_MESSAGE(folder.exists(), "start the test exe from the project root");
    const QStringList body = folder.entryList({QStringLiteral("*") + QLatin1String(kBodyExtension)}, QDir::Files, QDir::Name);
    CHECK(body.contains(QStringLiteral("steinway_d") + QLatin1String(kBodyExtension)));
    CHECK(body.contains(QStringLiteral("oud") + QLatin1String(kBodyExtension)));
    CHECK(body.contains(QStringLiteral("lute") + QLatin1String(kBodyExtension)));
    CHECK(body.contains(QStringLiteral("harpsichord") + QLatin1String(kBodyExtension)));
    CHECK(body.contains(QStringLiteral("concert_harp") + QLatin1String(kBodyExtension)));
    CHECK(body.contains(QStringLiteral("classical_guitar") + QLatin1String(kBodyExtension)));  // gemessen (KQ25 a)
    for (const QString& name : body)
    {
        CAPTURE(name.toStdString());
        const QString filePath = folder.filePath(name);
        kp::Body k;
        REQUIRE(loadBody(filePath, k));
        if (k.origin == kp::Origin::Measurement)
        {
            // KQ25 a: ein gemessener Koerper haengt an seiner Beschreibung `.lvinstbodyfit` und an der Fassung des
            // Fits. Sonst neu schreiben: python asset/loop/instrument_bodies/make_gitarre.py <Messdatei>
            QFile fitFile(folder.filePath(QString::fromStdString(k.measurement)));
            REQUIRE_MESSAGE(fitFile.open(QIODevice::ReadOnly), "description ", k.measurement, " missing");
            const QByteArray content = fitFile.readAll();
            CHECK_MESSAGE(k.measurementFingerprint == measurementFingerprint(content).toStdString(),
                          "the description has changed — run make_guitar.py again");
            CHECK_MESSAGE(k.fitVersion == kp::kFitVersion, "the fit has changed (kFitVersion) — run make_guitar.py again");
            const QJsonObject fit = QJsonDocument::fromJson(content).object();
            CHECK(fit.value(QStringLiteral("format")).toString() == QLatin1String(kFitFormat));
            CHECK(fit.value(QStringLiteral("fitVersion")).toInt() == kp::kFitVersion);
            CHECK_FALSE(fit.value(QStringLiteral("source")).toString().isEmpty());
            const QJsonArray points = fit.value(QStringLiteral("bridgePoints")).toArray();
            REQUIRE(static_cast<std::size_t>(points.size()) == k.bridgeKeys.size());
            for (int i = 0; i < points.size(); ++i)
            {
                CHECK(points[i].toObject().value(QStringLiteral("key")).toInt() == k.bridgeKeys[static_cast<std::size_t>(i)]);
                CHECK_FALSE(points[i].toObject().value(QStringLiteral("source")).toString().isEmpty());
            }
            const QJsonArray places = fit.value(QStringLiteral("listeningPoints")).toArray();
            REQUIRE(static_cast<std::size_t>(places.size()) == k.listeningPoints.size());
            for (int i = 0; i < places.size(); ++i)
                CHECK(places[i].toObject().value(QStringLiteral("name")).toString().toStdString() == k.listeningPoints[static_cast<std::size_t>(i)]);
            // kein Bauplan, keine Werkstoffe: die Daempfung ist je Mode gemessen
            CHECK(k.buildPlan.empty());
            CHECK(k.materialNames.empty());
            REQUIRE_FALSE(k.modes.empty());
            int wrong = 0;
            for (std::size_t i = 0; i < k.modes.size(); ++i)
            {
                const kp::ModeInBody& m = k.modes[i];
                wrong += (m.frequencyHz >= k.calculation.fromHz && m.frequencyHz < k.calculation.toHz) ? 0 : 1;
                wrong += (i == 0 || m.frequencyHz >= k.modes[i - 1].frequencyHz) ? 0 : 1;
                wrong += (m.lossFactor > 0.0 && m.lossFactor < 0.5) ? 0 : 1;
                wrong += (m.materialShare.empty() && m.airShare == 0.0) ? 0 : 1;
                // KQ35-1 a: eine Mode nur parallel zur Decke strahlt nicht ab
                if (std::abs(m.bridgeAngleDegrees) == 90.0)
                    for (const std::complex<double>& g : m.radiation) wrong += g == std::complex<double>{0.0, 0.0} ? 0 : 1;
            }
            CHECK(wrong == 0);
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
                const std::vector<kp::ModeInBody> dragged = kp::drawModes(k.statistics);
                const QJsonObject st = fit.value(QStringLiteral("check")).toObject().value(QStringLiteral("statistical")).toObject();
                REQUIRE(static_cast<int>(dragged.size()) == st.value(QStringLiteral("drawnModes")).toInt());
                const QJsonArray first = st.value(QStringLiteral("drawnFirstHz")).toArray();
                REQUIRE(static_cast<std::size_t>(first.size()) <= dragged.size());
                for (int i = 0; i < first.size(); ++i)
                    CHECK(dragged[static_cast<std::size_t>(i)].frequencyHz == doctest::Approx(first[i].toDouble()).epsilon(1e-9));
                CHECK(dragged.back().frequencyHz == doctest::Approx(st.value(QStringLiteral("drawnLastHz")).toDouble()).epsilon(1e-9));
                int beside = 0;
                for (const kp::ModeInBody& m : dragged) beside += (m.lossFactor > 0.0 && m.lossFactor < 0.5) ? 0 : 1;
                CHECK(beside == 0);
            }
            MESSAGE(name.toStdString(), ": ", k.modes.size(), " measured modes up to ", k.calculation.toHz, " Hz, statistical up to ",
                    k.statistics.toHz, " Hz");
            continue;
        }
        kp::BuildPlan plan;
        REQUIRE_MESSAGE(loadBuildPlan(folder.filePath(QString::fromStdString(k.buildPlan)), plan), "build plan ", k.buildPlan, " missing");

        // passt der Koerper zu seinem Bauplan und zur Rechnung? Sonst neu rechnen:
        //   InstrumentBodyTool asset/loop/instrument_bodies/<name>.lvinstbodyplan --to <bis>
        CHECK_MESSAGE(k.buildPlanFingerprint == buildPlanFingerprint(plan).toStdString(),
                      "the build plan has changed — run InstrumentBodyTool again");
        CHECK_MESSAGE(k.calculation.version == kp::kAlgorithmVersion, "the calculation has changed (kAlgorithmVersion) — run InstrumentBodyTool again");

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
        double springLossFrom = 0.0, springLossTo = 0.0;
        for (std::size_t f = 0; f < plan.pointSprings.size(); ++f)
        {
            const double v = plan.pointSprings[f].lossFactor;
            springLossFrom = f == 0 ? v : std::min(springLossFrom, v);
            springLossTo = f == 0 ? v : std::max(springLossTo, v);
        }
        int wrong = 0, withSprings = 0;
        double airSum = 0.0;
        for (std::size_t i = 0; i < k.modes.size(); ++i)
        {
            const kp::ModeInBody& m = k.modes[i];
            wrong += (m.frequencyHz >= k.calculation.fromHz && m.frequencyHz < k.calculation.toHz) ? 0 : 1;
            wrong += (i == 0 || m.frequencyHz >= k.modes[i - 1].frequencyHz) ? 0 : 1;
            double sum = 0.0;
            for (const double a : m.materialShare) sum += a;
            wrong += m.materialShare.size() == k.materialNames.size() && std::abs(sum - 1.0) < 1e-9 ? 0 : 1;
            const double etaPlate = kp::lossFactorFromShares(k.damping, m.frequencyHz, m.materialShare, k.materialLoss);
            wrong += m.springShare >= 0.0 && m.springShare < 1.0 && (!plan.pointSprings.empty() || m.springShare == 0.0) ? 0 : 1;
            withSprings += m.springShare > 0.0 ? 1 : 0;
            // mit Federn (KQ49 a): die Platte mal ihrem Anteil plus der Verlust der Federn; mit Hohlraum (F-K1 a): das
            // mal dem Anteil der Platte plus Anteil der Luft / Guete
            double etaFrom = (1.0 - m.springShare) * etaPlate + m.springShare * springLossFrom;
            double etaTo = (1.0 - m.springShare) * etaPlate + m.springShare * springLossTo;
            wrong += m.airShare >= 0.0 && m.airShare <= 1.0 && (plan.cavity.an() || m.airShare == 0.0) ? 0 : 1;
            // KQ59 a, KQ63 a: im Rohr ist ein Teil der Luft laengs, mit eigener Guete; sonst 0
            wrong += m.tubeShare >= 0.0 && m.tubeShare <= m.airShare + 1e-12 && (plan.cavity.asTube() || m.tubeShare == 0.0) ? 0 : 1;
            // KQ71 a (Fassung 8): der Verlust der Luft steht je Mode in der Datei; mit Muendungskorrektur und Gueten
            // (KQ63 a) muss er zu den Anteilen passen, mit den Oeffnungen aus ihrer Geometrie mindestens den inneren
            // Verlust tragen (positiv mit Luft)
            wrong += plan.cavity.an() || m.airLoss == 0.0 ? 0 : 1;
            if (plan.cavity.an())
            {
                if (!plan.cavity.fromGeometry())
                {
                    const double airLoss = (m.airShare - m.tubeShare) / plan.cavity.qFactor +
                                               (plan.cavity.asTube() ? m.tubeShare / plan.cavity.tube.qFactor : 0.0);
                    wrong += std::abs(m.airLoss - airLoss) <= 1e-12 + 1e-9 * airLoss ? 0 : 1;
                }
                else
                    wrong += m.airShare <= 1e-9 || m.airLoss > 0.0 ? 0 : 1;
                etaFrom = (1.0 - m.airShare) * etaFrom + m.airLoss;
                etaTo = (1.0 - m.airShare) * etaTo + m.airLoss;
            }
            airSum += m.airShare - m.tubeShare;
            wrong += m.lossFactor > etaFrom - 1e-12 && m.lossFactor < etaTo + 1e-12 ? 0 : 1;
        }
        CHECK(wrong == 0);
        // ein Bauplan mit Federn gibt (fast) jeder Mode einen Anteil — sonst ist der Koerper ohne sie gerechnet
        if (!plan.pointSprings.empty()) CHECK(withSprings > static_cast<int>(k.modes.size()) / 2);
        // die Luft in den Loechern ist ein Freiheitsgrad: ueber alle Moden hoechstens 1, im Fenster fast alles; im Rohr
        // (KQ59 a) ist es einer je Loch und Oeffnung, ohne die Moden der Frequenz 0 (Durchfluss ohne Druck)
        if (plan.cavity.an())
        {
            const double limit =
                plan.cavity.asTube() ? static_cast<double>(plan.plate.holes.size() + plan.cavity.openings.size()) : 1.0;
            CHECK(airSum <= limit + 1e-9);
            CHECK(airSum > 0.9);
        }
        if (k.statistics.density > 0.0)
        {
            CHECK(k.statistics.fromHz == k.calculation.toHz);
            CHECK(k.statistics.bridgeSpread.size() == k.bridgeKeys.size());
            CHECK(k.statistics.listeningMagnitude.size() == k.listeningPoints.size());
        }
        const double mb = static_cast<double>(QFileInfo(filePath).size()) / 1048576.0;
        MESSAGE(name.toStdString(), ": ", k.modes.size(), " modes up to ", k.calculation.toHz, " Hz, statistical up to ", k.statistics.toHz,
                " Hz, ", mb, " MB");
        CHECK_MESSAGE(mb < 10.0, "the body grows past about 10 MB — tipping point of BM3 c (binary)");
    }
}
