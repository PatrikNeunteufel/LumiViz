/**
 ****************************************************************************************
 * @file   test_LoopStab.cpp
 * @brief  Loop, Stufe 34g: die mitgelieferten Instrumente des Kerns `bar` (Klasse 4, Platte und Stab)
 *         (docs/audio/Instrumente_IC_Konzept.md 34g-5, KS1 a–KS4 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Schreiben** (Muster `grand_piano`, `test_LoopHammerSaite.cpp`): `LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN=1` schreibt
 *   die neun ausgelieferten Vorlagen (KS4 a) als `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des
 *   Programms — ohne gestimmte Werte und Bezug. Danach je Datei `InstrumentTuneTool <datei> --all --reference`
 *   (stimmt den Pegel des Partners und die Fenster des Bogens, setzt den Bezug) und `python asset/loop/instrument_katalog.py`.
 * - **Waechter** (ohne zu stimmen): jede Datei lesbar, Kern `bar`, ihre Werte die der Vorlage (bis auf die gestimmten und
 *   den Bezug), die Tastatur nach dem Umfang; die Fenster des Vibraphons gleich denen aus IC (`werte/stab_ic.txt`) und
 *   der Ton aus den Werten der Datei Bit fuer Bit gleich dem IC-Abdruck. Ob die gestimmten Werte und der Bezug zu den
 *   Werten passen, pruefen `*Instrument Stimmen*` (Abdruck) und der Bezug dort.
 * - **Hoerproben** fuer HoerTest_Helper: `LUMIVIZ_34G_WAV=hoertest/listen/stab_34g` schreibt dort `liste.json`,
 *   `klaenge/` und `klaenge.sha256` (Konzept des Helpers §11, §12).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
#include "TemplateWithoutFile.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace tonebar = lumi::core_models::tonebar;

namespace
{

QString fileOf(const tonebar::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Ein Pedal rechts (Sustain) nur fuer Instrumente mit Daempfer (den Umfang traegt seit KL4 a die Tafel).
Keyboard keyboardOf(const tonebar::ToneBarPerformance& s)
{
    Keyboard t;
    t.left = PedalArt::None;
    t.center = PedalArt::None;
    t.right = s.damper != tonebar::DamperKind::None ? PedalArt::Sustain : PedalArt::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt (die gestimmten Werte so, wie die Vorlage sie traegt).
Instrument instrumentOf(const tonebar::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = QString::fromStdString(v.title);
    s.coreName = QString::fromUtf8(tonebar::kCoreName.data(), static_cast<qsizetype>(tonebar::kCoreName.size()));
    s.coreValues = tonebar::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    // gerichtet, wie das Programm schreibt (eine leere Kurve bekommt die Vorgabe der Tafel im Umfang des Instruments);
    // die gestimmten sind noch leer — das meldet das Richten, sie stimmt danach das Werkzeug
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

/// Die Bezuege aus IC (`werte/stab_ic.txt`): Abdruecke der Toene und die Fenster des Bogens.
struct IcReference
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::vector<core_models::NoteValue>> window;
};

IcReference icReference()
{
    IcReference r;
    std::ifstream f(testpaths::folder() / "werte" / "stab_ic.txt");
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string art, name;
        z >> art >> name;
        if (art == "abdruck")
            z >> r.fingerprint[name];
        else if (art == "fenster")
        {
            std::string pair;
            while (z >> pair)
            {
                const auto same = pair.find('=');
                r.window[name].push_back({std::stoi(pair.substr(0, same)), std::strtod(pair.c_str() + same + 1, nullptr)});
            }
        }
    }
    return r;
}

}  // namespace

TEST_CASE("Loop tone bar 34g the bundled bar instruments carry their preset")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN") == 1)
        for (const tonebar::Preset& v : tonebar::templates())
        {
            if (!v.shipped) continue;
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(alsJson(instrumentOf(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --all --reference, then instrument_catalog.py");
        }

    const IcReference icb = icReference();
    const std::map<std::string, std::string>& ic = icb.fingerprint;
    REQUIRE_MESSAGE(ic.size() == 11, "werte/stab_ic.txt missing");
    REQUIRE(icb.window.size() == 6);
    const core_models::ParameterTable& table = tonebar::coreType().table;
    int checked = 0;
    for (const tonebar::Preset& v : tonebar::templates())
    {
        CAPTURE(v.name);
        QFile file(fileOf(v));
        if (!v.shipped)
        {
            CHECK_FALSE(file.exists());  // KS4 a: die Steeldrum geht nicht mit
            continue;
        }
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), "not found — LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
        Instrument actual;
        REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                        "not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("bar"));
        CHECK(s.bodyRef.isEmpty());
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.performance));
        CHECK(core_models::isUnmeasured(table, s.coreValues));
        ++checked;

        // die Werte der Vorlage (gerichtet), ohne die gestimmten und den Bezug
        core_models::Values target = tonebar::valuesFrom(v.performance);
        (void)core_models::sanitizeValues(table, target);  // meldet die leeren gestimmten — die stimmt das Werkzeug
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.tuned || a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_STAB_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }

        // die Fenster des Bogens, vom Werkzeug am Modell gestimmt, Bit fuer Bit wie IC `Stimmung.inc` (KS3 a)
        const tonebar::ToneBarPerformance performance = tonebar::performanceFrom(s.coreValues);
        if (performance.bow)
            for (const auto& [name, points] : icb.window)
            {
                CAPTURE(name);
                CHECK(s.coreValues.curve(name).points == points);
            }

        // der Ton aus den Werten der Datei Bit fuer Bit wie IC (wie test_InstrumentModelsStab: Mitte, Stufe −12)
        tonebar::ToneBarStroke n;
        n.note = (performance.noteMin + performance.noteMax) / 2;
        n.hz = 440.0 * std::exp2((n.note - 69) / 12.0);
        n.velocityLevel = -12;
        if (performance.motor) n.motor = {{0.0, 3.0}};
        std::vector<float> tone;
        tonebar::computeToneBarTone(performance, n, tone, tonebar::toneBarTail(performance, n, 48000 * 3));
        CHECK(core_models::fingerprint(tone) == ic.at("stab_" + v.performance.name + "_mitte_a-12"));
    }
    CHECK(checked == 9);
}

TEST_CASE("Loop tone bar 34g listening samples (LUMIVIZ_34G_WAV) — list for HoerTest_Helper: per instrument three placements and three strengths; IC against synth")
{
    // Werkzeug (Teilplan 34g-6): schreibt die Liste der Stabspiele im Format von HoerTest_Helper (dessen Konzept §11,
    // §12, Schema 1; Muster der IC-Liste `hoertest/listen/ic/04_platte_stab`) in den Ordner der Variable — der Hoerort
    // `…\cmake\hoerproben\LumiViz\stab_34g` (AU3, S182): `liste.json`, `klaenge/` und `klaenge.sha256`;
    // die Liste und die Abdruecke kommen danach auch versioniert nach `hoertest/listen/stab_34g` (AU3-1 a). Gerechnet wie im
    // Programm (rendereTon aus der Datei), 2 s gehalten, jeder Klang auf einen gemeinsamen Pegel (hoechstens −23 LUFS, ohne Spitze ueber
    // 0,89; BS.1770-4, `AudioCore/Lautheit`;
    // die Lautheit vorher steht als Messwert `lufs_vorher`). Ohne die Variable meldet er das und prueft nichts. Pruefen:
    // `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34G_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34G_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    constexpr int kHoldMs = 2000;
    // der gemeinsame Pegel: hoechstens −23 LUFS (wie pv1), so tief, dass keine Spitze ueber 0,89 kommt (−1 dBFS; kurze
    // Anschlaege haben eine grosse Spitze je Lautheit — IC waehlte deshalb −29,4)
    constexpr double kTargetMax = -23.0;
    constexpr double kPeakMax = 0.89;
    const auto read = [](const QString& name) {
        QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
        Instrument i;
        REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString());
        REQUIRE(fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
        i.name = name;
        return i;
    };
    struct Strength
    {
        const char* name;
        int velocityLevel;
    };
    const Strength strengths[] = {{"a-30", -30}, {"a-12", -12}, {"a0", 0}};
    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto storeLine = [&](const Instrument& inst, const QString& instrument, int height, const Strength& st, const QString& version) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(height) + QStringLiteral("_") + QString::fromLatin1(st.name);
        if (ids.contains(id)) return id;  // derselbe Klang aus der Reihe der Lagen und aus einem Vergleich
        ids << id;
        ToneSpec t;
        t.instrument = inst.name;
        t.height = height;
        t.durationMs = kHoldMs;
        t.velocityLevel = st.velocityLevel;
        Sound k = renderTone(inst, t, kRate);
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(k.data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(k.data)});
        const QJsonObject axes{{QStringLiteral("instrument"), instrument},
                                 {QStringLiteral("taste"), height},
                                 {QStringLiteral("ton"), toneName(height)},
                                 {QStringLiteral("staerke"), QString::fromLatin1(st.name)}};
        sounds.append(QJsonObject{{QStringLiteral("id"), id},
                                   {QStringLiteral("datei"), file},
                                   {QStringLiteral("fassung"), version},
                                   {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
        return id;
    };
    const auto pointId = [&] { return QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0')); };
    // je Instrument drei Lagen und drei Staerken; die Steeldrum geht nicht mit (KS4 a), wird aber gehoert — aus dem Kern
    // von LumiViz, gestimmt wie vom Werkzeug (Deluxe, LG1 a: die Liste von LumiViz loest IC 04 ab). Ihre Punkte kommen
    // ans Ende, damit die Kennungen der uebrigen bleiben, auf die schon Antworten verweisen
    const auto placementsAndStrengths = [&](const tonebar::Preset& v, const Instrument& inst, const QString& version) {
        const int placements[] = {v.performance.noteMin + 5, (v.performance.noteMin + v.performance.noteMax) / 2, v.performance.noteMax - 5};
        for (const int height : placements)
            for (const Strength& st : strengths)
            {
                const QString id = storeLine(inst, inst.title, height, st, version);
                points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                          {QStringLiteral("art"), QStringLiteral("einzel")},
                                          {QStringLiteral("klang"), id},
                                          {QStringLiteral("frage"), QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title)},
                                          {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
            }
    };
    for (const tonebar::Preset& v : tonebar::templates())
        if (v.shipped) placementsAndStrengths(v, read(QString::fromStdString(v.name)), QStringLiteral("ic"));
    // blind: das Modell aus IC gegen die Nachbildung gleichen Namens (IK2-8 a: nach dem Hoeren entscheidet Patrik)
    int pairs = 0;
    for (const char* name : {"marimba", "vibraphone", "kalimba"})
    {
        const Instrument ic = read(QString::fromLatin1(name));
        const Instrument synth = read(QStringLiteral("synth_") + QString::fromLatin1(name));
        const tonebar::ToneBarPerformance s = tonebar::performanceFrom(ic.layers[0].coreValues);
        for (const int height : {s.noteMin + 12, (s.noteMin + s.noteMax) / 2, s.noteMax - 12})
        {
            const QString a = storeLine(ic, ic.title, height, strengths[1], QStringLiteral("ic"));
            const QString b = storeLine(synth, ic.title, height, strengths[1], QStringLiteral("synth"));
            points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                      {QStringLiteral("art"), QStringLiteral("paar")},
                                      {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                      {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach %1?").arg(ic.title)}});
            ++pairs;
        }
    }
    int deluxe = 0;
    for (const tonebar::Preset& v : tonebar::templates())
        if (!v.shipped)
        {
            const QString name = QString::fromStdString(v.name);
            placementsAndStrengths(v, preset::asFromFile(instrumentOf(v), name), QStringLiteral("deluxe"));
            ++deluxe;
        }
    // der gemeinsame Pegel, jeder Klang nachgeregelt; stille kommen nicht in die Liste (PN2 a, S186 — ein Befund der
    // ungemessenen Vorgaben: in der Hoehe bei kleiner Staerke zu schwacher Anschlag); vorher ohne Ton und gleich
    // klingend heraus (LV6-3 a, LV6-1 a: die Kalimba wird linear gezupft, ihre Staerken klingen gleich)
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, kTargetMax, kPeakMax);
    const double target = level.target;
    const QStringList& silence = level.muted;
    hoerliste::withoutSounds(sounds, measuredValues, points, silence);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34g: die Stabspiele des Kerns bar, gegen die Nachbildungen; Deluxe Steeldrum")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der neun Stabspiele aus IC (ungemessen, Z2 a) und welches den Namen behaelt, IC oder "
                                                "Synth (IK2-8 a); die Steeldrum (nicht ausgeliefert, KS4 a; Tonfelder Platzhalter) als Beleg "
                                                "fuer Deluxe (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("ic"), QStringLiteral("die Vorgabe des Kerns bar aus InstrumentsCalculation (LumiViz Stufe 34g), ungemessen")},
                     {QStringLiteral("synth"), QStringLiteral("die Nachbildung aus Schichten (synth_<name>)")},
                     {QStringLiteral("deluxe"), QStringLiteral("Vorgabe des Kerns bar ohne mitgelieferte Datei (Deluxe, KS4 a), ungemessen")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34G_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Stab 34g Hoerproben*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a: Liste und Abdruecke auch versioniert unter hoertest/listen/<liste>
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs IC against synth) under " << folder.toStdString());
    MESSAGE("Level " << target << " LUFS; " << silence.size() << " silent (below −70 LUFS, not in the list, PN2 a): "
                     << silence.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without a tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same, not in the list (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(deluxe == 1);
    CHECK(pairs == 9);
    // die mittleren Noten der Paare sind schon in der Reihe der Lagen
    CHECK(sounds.size() + silence.size() + cleaned.withoutTone.size() + cleaned.same.size() == 81 + 9 + 9 + 6);
    // LV6-1 a: von der Kalimba bleibt je Ton a-12 (sie wird linear gezupft, KA1 a — Befund am Modell)
    CHECK(cleaned.same.size() == 6);
    CHECK(std::all_of(cleaned.same.begin(), cleaned.same.end(), [](const QString& id) { return id.startsWith(QStringLiteral("kalimba_")); }));
    CHECK(cleaned.withoutTone.isEmpty());
}
