/**
 ****************************************************************************************
 * @file   test_LoopBlech.cpp
 * @brief  Stufe 34m-8: der Kern `lipReed` im Ton der App — Schalter-Spuren ueber die Zeit (BW5 a), Fall, Doit und Growl
 *         an der Note (BW1 a, BW2 a), der Daempfer als Spur `mute` (BW3 a) (docs/audio/Instrumente_IC_Konzept.md 34m-8)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Die Posaune als Kern-Schicht mit der Stimmung aus `werte/blech_ic.txt` (die
 * `.lvinst` kommen mit 34m-9). Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/Cores.hpp"
#include "LoopWithoutEngine.hpp"
#include "UI/widgets/OperationHelp.hpp"  // setzeDialogBeobachterFuerTests (34m-10f-6b)
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentMeasure/BrassMeasurement.hpp"  // tonhoeheNahe (34m-10f-5 Messfall)
#include "loop/Info.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/CoreView.hpp"  // 34m-10h-4
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Articulation.hpp"
#include "loop/Keyboard.hpp"
#include "loop/Waveform.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QDoubleSpinBox>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QSlider>
#include <QSpinBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <variant>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace brass = lumi::core_models::brass;

namespace
{

constexpr int kRate = 48000;

/// Die Posaune als Kern-Schicht: die Vorlage mit den gestimmten Kurven aus `werte/blech_ic.txt` und Bezug 1.
Instrument trombone()
{
    const brass::Preset* v = nullptr;
    for (const brass::Preset& x : brass::presets())
        if (x.name == "trombone") v = &x;
    REQUIRE(v != nullptr);
    core_models::Values w = brass::valuesOf(*v);
    std::ifstream f("projects/apps/LumiViz/tests/common/TestSupport/werte/blech_ic.txt");
    REQUIRE_MESSAGE(f.good(), "werte/blech_ic.txt not found — start the test exe from the project root");
    std::map<std::string, core_models::Curve> curves;
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string art, instrument, name, hex;
        int note = 0;
        double value = 0.0;
        if (!(z >> art >> instrument) || art != "kurve" || instrument != "trombone") continue;
        z >> name >> note >> hex >> value;
        curves[name].points.push_back({note, value});
    }
    REQUIRE(curves.size() == 22);  // seit S272 dazu zehn Stufen und die Dynamik (BD1 a, BD3 a), seit S282 der Anteil der Lippe (ST1-2 a)
    for (auto& [name, k] : curves)
    {
        k.evidenceLevel = core_models::EvidenceLevel::Calculation;
        k.origin = "werte/blech_ic.txt";
        w.set(name, k);
    }
    w.set(std::string(brass::kReference), 1.0);
    Instrument i;
    i.title = QStringLiteral("Trombone");
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
    s.coreValues = w;
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);
    REQUIRE_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
    i.layers[0] = s;
    return i;
}

const Instrument& theTrombone()
{
    static const Instrument i = trombone();
    return i;
}

ToneSpec tone(int height, int durationMs)
{
    ToneSpec t;
    t.instrument = QStringLiteral("trombone");
    t.height = height;
    t.durationMs = durationMs;
    return t;
}

// --- 34m-9: die mitgelieferten Dateien (LR11-1 a: Posaune und Trompete; das Alphorn wartet auf die Herleitung) ---------

const std::vector<std::string>& bundled()
{
    static const std::vector<std::string> n = {"trombone", "trumpet", "alphorn"};  // das Alphorn seit S274 (LR11-2 a, RT3 e, BS3 a)
    return n;
}

const brass::Preset& templateValue(std::string_view name)
{
    for (const brass::Preset& v : brass::presets())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return brass::presets().front();
}

QString fileOf(const brass::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Ohne Pedale (ein Blech hat keinen Daempfer im Sinne der Tastatur; den Umfang traegt die Tafel, KL4 a).
Keyboard keyboardOf(const brass::BrassPerformance& s)
{
    Keyboard t;
    t.left = PedalArt::None;
    t.center = PedalArt::None;
    t.right = PedalArt::None;
    t.bassSustainTo = s.noteMin;
    sanitizeKeyboard(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt — ohne gestimmte Werte und Bezug (die setzt das Werkzeug).
Instrument forWriting(const brass::Preset& v)
{
    Instrument i;
    i.title = QString::fromStdString(v.title);
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
    s.coreValues = brass::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    std::vector<std::string> errorText;
    sanitizeLayer(s, &errorText);  // meldet die leeren gestimmten — die stimmt das Werkzeug
    i.layers[0] = s;
    i.keyboard = keyboardOf(v.performance);
    return i;
}

/// Die Stimmung und der Bezug aus `werte/blech_ic.txt` je Instrument.
struct EvidenceBrass
{
    std::map<std::string, std::map<std::string, std::vector<core_models::NoteValue>>> curves;
    std::map<std::string, double> reference;
};

const EvidenceBrass& evidenceBrass()
{
    static const EvidenceBrass b = [] {
        EvidenceBrass r;
        std::ifstream f("projects/apps/LumiViz/tests/common/TestSupport/werte/blech_ic.txt");
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string art, instrument;
            if (!(z >> art >> instrument)) continue;
            if (art == "kurve")
            {
                std::string name, hex;
                int note = 0;
                double value = 0.0;
                z >> name >> note >> hex >> value;
                std::uint64_t bits = std::stoull(hex, nullptr, 16);
                std::memcpy(&value, &bits, sizeof value);
                r.curves[instrument][name].push_back({note, value});
            }
            else if (art == "bezugLv")
            {
                std::string hex;
                z >> hex;
                double value = 0.0;
                std::uint64_t bits = std::stoull(hex, nullptr, 16);
                std::memcpy(&value, &bits, sizeof value);
                r.reference[instrument] = value;
            }
        }
        return r;
    }();
    return b;
}

/// Das Alphorn als Kern-Schicht aus der Vorlage (ohne Stimmung: die spielbaren Tasten haengen nur an der Liste).
Instrument alphornWithoutTuning()
{
    Instrument i;
    i.title = QStringLiteral("Alphorn");
    Layer s;
    s.name = i.title;
    s.coreName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
    s.coreValues = brass::valuesOf(templateValue("alphorn"));
    i.layers[0] = s;
    return i;
}

}  // namespace

TEST_CASE("Loop brass 34m-9: trombone and trumpet and alphorn carry their preset and their tuning (LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN)")
{
    // LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1 schreibt alle, =<name>[,<name>…] nur diese (S274: das Alphorn allein)
    const QString write = qEnvironmentVariable("LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN");
    if (!write.isEmpty())
        for (const std::string& n : bundled())
        {
            if (write != QStringLiteral("1") && !write.split(QLatin1Char(',')).contains(QString::fromStdString(n))) continue;
            const brass::Preset& v = templateValue(n);
            QFile out(fileOf(v));
            REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments not found — start from the project root");
            REQUIRE(out.write(QJsonDocument(alsJson(forWriting(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst written — then InstrumentTuneTool <file> --all --reference, then instrument_catalog.py");
        }
    // Zwischenstand zum Ausprobieren (S273, nicht mitgeliefert, LR11-1 a): das Alphorn als Datei ausserhalb des Repos
    if (const QString demo = qEnvironmentVariable("LUMIVIZ_BLECH_DEMO_ALPHORN"); !demo.isEmpty())
    {
        Instrument i = forWriting(templateValue("alphorn"));
        i.title = QStringLiteral("Alphorn (demo)");
        i.layers[0].name = i.title;
        QFile out(demo);
        REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(out.write(QJsonDocument(alsJson(i)).toJson(QJsonDocument::Indented)) > 0);
        MESSAGE("Demo written: " << demo.toStdString() << " — then InstrumentTuneTool <file> --all --reference");
    }

    const core_models::ParameterTable& table = brass::coreType().table;
    for (const std::string& n : bundled())
    {
        const brass::Preset& v = templateValue(n);
        CAPTURE(v.name);
        QFile file(fileOf(v));
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), v.name << " not found — LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1, then InstrumentTuneTool");
        Instrument actual;
        REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                        v.name << " not readable (not tuned?) — InstrumentTuneTool <file> --all --reference");
        REQUIRE(actual.layers.size() == 1);
        const Layer& s = actual.layers[0];
        REQUIRE(isCoreLayer(s));
        CHECK(s.coreName == QStringLiteral("lipReed"));
        REQUIRE(actual.keyboard.has_value());
        CHECK(*actual.keyboard == keyboardOf(v.performance));
        core_models::Values sanitized = s.coreValues;
        CHECK(core_models::sanitizeValues(table, sanitized).empty());  // vollstaendig gestimmt, mit Bezug

        // die Werte der Vorlage (gerichtet), ohne die gestimmten und den Bezug
        core_models::Values target = brass::valuesOf(v);
        (void)core_models::sanitizeValues(table, target);
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (a.tuned || a.name == table.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.coreValues.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *target.find(a.name), "stale — LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_catalog.py");
        }
        // die Stimmung des Werkzeugs gleich der des Stimmers in der Bezugsdatei, Punkt fuer Punkt; der Bezug ebenso
        int tuned = 0;
        for (const core_models::ParameterSpec& a : table.values)
        {
            if (!a.tuned) continue;
            CAPTURE(a.name);
            REQUIRE(evidenceBrass().curves.count(v.name) == 1);
            CHECK_MESSAGE(s.coreValues.curve(a.name).points == evidenceBrass().curves.at(v.name).at(a.name), "stale — InstrumentTuneTool <file> --all --reference");
            ++tuned;
        }
        CHECK(tuned == 22);  // seit S282 mit dem Anteil der Lippe (ST1-2 a)
        REQUIRE_MESSAGE(evidenceBrass().reference.count(v.name) == 1, "bezugLv missing — LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1");
        CHECK(s.coreValues.number(table.referenceValue) == evidenceBrass().reference.at(v.name));
    }
}

TEST_CASE("Loop brass 34m-9: keys that cannot be played in info and Creator and editor (NT1 a)")
{
    // die Posaune: 34 und 41–74 (LR17 a) — die Luecke 35–40 stumm, ohne Naturtoene
    const std::vector<core_models::PlayableKey> p = corePlayableKeys(theTrombone());
    REQUIRE(p.size() == 35);
    CHECK(p.front().note == 34);
    CHECK(p[1].note == 41);
    CHECK(p.back().note == 74);
    CHECK(std::all_of(p.begin(), p.end(), [](const core_models::PlayableKey& t) { return t.naturalTone == 0; }));
    CHECK(keyIsSounding(p, 34));
    CHECK_FALSE(keyIsSounding(p, 37));
    CHECK_FALSE(keyIsSounding(p, 75));
    CHECK(keyIsSounding({}, 37));  // ohne Angabe klingt jede Taste

    // das Alphorn: 17 Naturtoene 2–18 (BF2 a), die Taste mit ihrer Nummer
    const Instrument alphorn = alphornWithoutTuning();
    const std::vector<core_models::PlayableKey> a = corePlayableKeys(alphorn);
    REQUIRE(a.size() == 17);
    CHECK(a.front().note == 42);
    CHECK(a.front().naturalTone == 2);
    CHECK(a.back().note == 80);
    CHECK(a.back().naturalTone == 18);
    CHECK(core_models::middlePlayableKey(brass::coreType(), alphorn.layers[0].coreValues) == 61);

    // eine ausgeschaltete Schicht zaehlt nicht; eine andere eingeschaltete hebt die Einschraenkung auf; der Versatz verschiebt
    Instrument withOffset = alphorn;
    withOffset.layers[0].offsetSemitones = 12;
    CHECK(corePlayableKeys(withOffset).front().note == 30);
    Instrument withSine = alphorn;
    withSine.layers.push_back(Layer{});
    CHECK(corePlayableKeys(withSine).empty());

    int argc = 1;
    char name[] = "LumiViz.IntegrationTests";
    char* argv[] = {name, nullptr};
    std::unique_ptr<QApplication> own;
    if (QApplication::instance() == nullptr) own = std::make_unique<QApplication>(argc, argv);

    // Creator: die Klaviatur C3–C5 — am Alphorn klingen nur die Naturtoene, eine stumme Taste gibt keinen Ton
    KeyStrip bar;
    bar.resize(300, 48);
    bar.setPlayable(a);
    CHECK(bar.isPlaying(54));
    CHECK_FALSE(bar.isPlaying(55));
    CHECK(bar.hintOf(54).isEmpty());
    CHECK(bar.hintOf(55).contains(QStringLiteral("natural tone")));
    int requested = -1;
    QObject::connect(&bar, &KeyStrip::key, [&](int h) { requested = h; });
    const auto click = [&](int height) {
        QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(bar.placeOf(height)), QPointF(bar.mapToGlobal(bar.placeOf(height))), Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&bar, &pressure);
        QMouseEvent los(QEvent::MouseButtonRelease, QPointF(bar.placeOf(height)), QPointF(bar.mapToGlobal(bar.placeOf(height))), Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&bar, &los);
    };
    click(55);
    CHECK(requested == -1);
    click(54);
    CHECK(requested == 54);

    // Editor: eine Note auf G4 (67) ist stumm, der Hinweis nennt die beiden naechsten Naturtoene
    NoteGrid grid;
    grid.setPlayable(a);
    CHECK(grid.keySoundsHere(66));
    CHECK_FALSE(grid.keySoundsHere(67));
    CHECK(grid.mutedHint(66).isEmpty());
    CHECK(grid.mutedHint(67) == QStringLiteral("This instrument plays only its natural tones — this note stays silent. Nearest: F#4 (8) or G#4 (9)"));
    grid.setPlayable(p);
    CHECK(grid.mutedHint(37) == QStringLiteral("The core does not play this key — this note stays silent. Nearest: A#1 or F2"));

    // Bild fuer die Sichtpruefung (wie die Skizze): LUMIVIZ_EDITOR_BLECH_BILD=<datei.png> legt dazu <datei>_stumm.png ab
    if (const QString image = qEnvironmentVariable("LUMIVIZ_EDITOR_BLECH_BILD"); !image.isEmpty())
    {
        Pattern m;
        m.art = PatternKind::Instrument;
        m.bars = 1;
        m.notes = {Note{0, 4, 66, 0.8}, Note{4, 4, 68, 0.8}, Note{8, 4, 67, 0.8}, Note{12, 4, 70, 0.8}};
        grid.setPlayable(a);
        grid.resize(900, 420);
        grid.setPattern(m, 4, 4);
        grid.setScroll(0, std::max(0, grid.rollYMax() / 2));
        QPixmap px(grid.size());
        grid.render(&px);
        QString filePath = image;
        filePath.replace(QStringLiteral(".png"), QStringLiteral("_stumm.png"));
        CHECK(px.save(filePath));
        KeyStrip displayOnly;
        displayOnly.resize(420, 60);
        displayOnly.setPlayable(a);
        QPixmap pk(displayOnly.size());
        displayOnly.render(&pk);
        filePath.replace(QStringLiteral("_stumm.png"), QStringLiteral("_tasten.png"));
        CHECK(pk.save(filePath));
    }
}

TEST_CASE("Loop brass 34m-8: info; name of the tone and planning of the switch lanes over time (BW5 a)")
{
    const InstrumentInfo a = infoOf(theTrombone());
    CHECK(a.switchesOverTime);
    CHECK(a.blown);
    const auto k = [&](const char* name) {
        const auto it = std::find_if(a.switches.begin(), a.switches.end(), [&](const CoreSwitch& s) { return s.name == QLatin1String(name); });
        REQUIRE(it != a.switches.end());
        return *it;
    };
    CHECK(k("mute").integer);
    CHECK(k("mute").defaultValue == 0.0);
    CHECK(k("wah").defaultValue == 1.0);

    // der Name traegt Verlauf und Spielweise und zerlegt sich wieder
    ToneSpec t = tone(58, 800);
    t.articulations = kFall | kGrowl;
    t.switchContour = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 1.0}, {200, 1.0}, {200, 0.0}, {400, 0.0}, {400, 1.0}}}};
    const QString name = toneSound(t);
    CHECK(name.contains(QStringLiteral(":f")));
    CHECK(name.contains(QStringLiteral(":g")));
    CHECK(name.contains(QStringLiteral(":zmute@0=3/wah@0=1,200=1,200=0,400=0,400=1")));
    ToneSpec back;
    REQUIRE(parseTone(name, back));
    CHECK(back == t);

    // die Planung: ein Takt bei 120 bpm (125 ms je Schritt), eine Note ueber den ganzen Takt, Wah ab Schritt 4 zu, ab 8 offen,
    // dazu Fall und Growl an der Note; die Spur mute erst ab Schritt 2 — davor der Wert ohne Spur
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("trombone");
    m.notes = {Note{0, 16, 58}};
    m.notes.front().articulations = kFall | kGrowl | kPalmMute;
    m.timeLanes.switchControl = {SwitchLane{QStringLiteral("mute"), {{2.0, 3.0}}},
                             SwitchLane{QStringLiteral("wah"), {{4.0, 0.0}, {8.0, 1.0}}}};
    const ToneSpec planned = toneInClip(loop, m, 1, 0, 0, a);
    CHECK(planned.articulations == (kFall | kGrowl));  // Palm mute liest der Kern nicht
    CHECK(planned.coreTracks.empty());
    REQUIRE(planned.switchContour.size() == 2);
    CHECK(planned.switchContour[0] == SwitchContour{QStringLiteral("mute"), {{0, 0.0}, {250, 0.0}, {250, 3.0}}});
    CHECK(planned.switchContour[1] == SwitchContour{QStringLiteral("wah"), {{0, 1.0}, {500, 1.0}, {500, 0.0}, {1000, 0.0}, {1000, 1.0}}});

    // SR2 a (S273): durch die Datei (Schreiben, Lesen, Richten) bleiben Harmon (3) und ein halb offenes Wah (0,5) — bis S273
    // rundete das Richten jeden Schalter auf −1 … 1
    {
        Loop withFile = loop;
        Pattern d = m;
        d.name = QStringLiteral("Notes");
        d.timeLanes.switchControl = {SwitchLane{QStringLiteral("mute"), {{2.0, 3.0}}}, SwitchLane{QStringLiteral("wah"), {{4.0, 0.5}}}};
        withFile.pattern = {d};
        withFile.channels = {{d.name, true, {{d.name, 0, 1}}}};
        Loop loaded;
        REQUIRE(fromJson(alsJson(withFile), loaded));
        loaded.sanitize();
        const Pattern& g = loaded.pattern.front();
        const ToneSpec fromFile = toneInClip(loaded, g, 1, 0, 0, a);
        REQUIRE(fromFile.switchContour.size() == 2);
        CHECK(fromFile.switchContour[0] == SwitchContour{QStringLiteral("mute"), {{0, 0.0}, {250, 0.0}, {250, 3.0}}});
        CHECK(fromFile.switchContour[1] == SwitchContour{QStringLiteral("wah"), {{0, 1.0}, {500, 1.0}, {500, 0.5}}});
    }

    // ohne dauernde Anregung (Harfe, Pedale): weiter der Wert am Anschlag
    InstrumentInfo without = a;
    without.switchesOverTime = false;
    without.blown = false;
    const ToneSpec atOnset = toneInClip(loop, m, 1, 0, 0, without);
    CHECK(atOnset.switchContour.empty());
    CHECK(atOnset.articulations == 0);
}

TEST_CASE("Loop brass 34m-8: wah; mute; fall and growl reach the core through the tone of the app")
{
    const Instrument& p = theTrombone();
    ToneSpec open = tone(58, 800);
    const Sound k0 = renderTone(p, open, kRate);
    REQUIRE_FALSE(k0.data.empty());
    // der Harmon (3) mit der Hand: zu ab 200 ms, offen ab 400 ms — anders als der Harmon ohne Hand
    ToneSpec harmon = open;
    harmon.switchContour = {{QStringLiteral("mute"), {{0, 3.0}}}};
    ToneSpec wah = open;
    wah.switchContour = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 1.0}, {200, 1.0}, {200, 0.0}, {400, 0.0}, {400, 1.0}}}};
    const Sound kh = renderTone(p, harmon, kRate), kw = renderTone(p, wah, kRate);
    CHECK(kh.data != k0.data);
    CHECK(kw.data != kh.data);
    // Fall und Growl an der Note
    for (const int bit : {kFall, kDoit, kGrowl})
    {
        CAPTURE(bit);
        ToneSpec t = open;
        t.articulations = bit;
        CHECK(renderTone(p, t, kRate).data != k0.data);
    }
}

TEST_CASE("Loop brass 34m-10e: the lines breath and lip — info; file; planning through the tone; name; core (AT3-1 a)")
{
    const InstrumentInfo a = infoOf(theTrombone());
    REQUIRE(a.lines.size() == 2);
    CHECK(a.lines[0] == CoreLineSpec{QStringLiteral("breath"), 0.0, 2.0, 1.0, QString()});  // SB1 a: bis 2
    CHECK(a.lines[1] == CoreLineSpec{QStringLiteral("lip"), -brass::kLipCentMax, brass::kLipCentMax, 0.0, QStringLiteral("cent")});
    // die Linien sind keine Schalter
    for (const CoreSwitch& s : a.switches) CHECK((s.name != QLatin1String("breath") && s.name != QLatin1String("lip")));

    // ein Takt bei 120 bpm (125 ms je Schritt), eine Note ueber den Takt; Atem ab Schritt 4 von 1 auf 0,6 bis Schritt 12,
    // Lippe −30 Cent ab dem Anfang
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Notes");
    m.bars = 1;
    m.instrument = QStringLiteral("trombone");
    m.notes = {Note{0, 16, 58}};
    m.timeLanes.lines = {LineLane{QStringLiteral("breath"), {{4.0, 1.0}, {12.0, 0.6}}},
                           LineLane{QStringLiteral("lip"), {{0.0, -30.0}}}};
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};

    // die Datei: `lines` steht immer da (auch leer), Fassung 21, und kommt unverändert zurueck
    {
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        loaded.sanitize();
        CHECK(loaded.pattern.front().timeLanes.lines == m.timeLanes.lines);
        Loop without = loop;
        without.pattern.front().timeLanes.lines.clear();
        const QJsonObject empty = alsJson(without);
        const QJsonObject lanes =
            empty.value(QStringLiteral("patterns")).toArray().first().toObject().value(QStringLiteral("lanes")).toObject();
        CHECK(lanes.contains(QStringLiteral("lines")));
        // Wiederholen beim Verlaengern nimmt die Linien mit
        Loop longer = loop;
        REQUIRE(setPatternBars(longer, QStringLiteral("Notes"), 2, true));
        REQUIRE(longer.pattern.front().timeLanes.lines.size() == 2);
        CHECK(longer.pattern.front().timeLanes.lines[0].points.size() == 4);
    }

    // die Planung: ueber die ganze Dauer (dauernde Anregung), auf der Bahn der Schalter — die Vorgabe 1 bis Schritt 4
    const ToneSpec planned = toneInClip(loop, m, 1, 0, 0, a);
    CHECK(planned.coreTracks.empty());
    REQUIRE(planned.switchContour.size() == 2);
    CHECK(planned.switchContour[0].name == QLatin1String("breath"));
    CHECK(planned.switchContour[0].points.front() == SwitchPoint{0, 1.0});
    CHECK(std::find(planned.switchContour[0].points.begin(), planned.switchContour[0].points.end(), SwitchPoint{1500, 0.6}) !=
          planned.switchContour[0].points.end());
    CHECK(planned.switchContour[1].name == QLatin1String("lip"));
    CHECK(planned.switchContour[1].points.front() == SwitchPoint{0, -30.0});
    // der Name traegt beide und zerlegt sich wieder
    const QString name = toneSound(planned);
    CHECK(name.contains(QStringLiteral(":zbreath@0=1")));
    CHECK(name.contains(QStringLiteral("/lip@0=-30")));
    ToneSpec back;
    REQUIRE(parseTone(name, back));
    CHECK(back.switchContour == planned.switchContour);
    // geklemmt nach dem Kern: Lippe −5000 Cent wird −1200
    Pattern farEnd = m;
    farEnd.timeLanes.lines = {LineLane{QStringLiteral("lip"), {{0.0, -5000.0}}}};
    CHECK(toneInClip(loop, farEnd, 1, 0, 0, a).switchContour.front().points.front().value == -brass::kLipCentMax);
    // ohne dauernde Anregung: der Wert am Anschlag
    InstrumentInfo atOnset = a;
    atOnset.switchesOverTime = false;
    const ToneSpec fixed = toneInClip(loop, m, 1, 0, 0, atOnset);
    CHECK(fixed.switchContour.empty());
    CHECK(fixed.coreTracks == std::vector<CoreLaneValue>{{QStringLiteral("breath"), 1.0}, {QStringLiteral("lip"), -30.0}});

    // der Ton der App: Atem und Lippe erreichen den Kern
    const Instrument& p = theTrombone();
    ToneSpec open = tone(58, 800);
    const Sound k0 = renderTone(p, open, kRate);
    ToneSpec breath = open;
    breath.switchContour = {{QStringLiteral("breath"), {{0, 1.0}, {300, 1.0}, {600, 0.6}}}};
    ToneSpec lip = open;
    lip.switchContour = {{QStringLiteral("lip"), {{0, -30.0}}}};
    CHECK(renderTone(p, breath, kRate).data != k0.data);
    CHECK(renderTone(p, lip, kRate).data != k0.data);
    // eine Linie, die ueberall die Vorgabe traegt, aendert nichts
    ToneSpec defaultValue = open;
    defaultValue.switchContour = {{QStringLiteral("breath"), {{0, 1.0}}}, {QStringLiteral("lip"), {{0, 0.0}}}};
    CHECK(renderTone(p, defaultValue, kRate).data == k0.data);
}

TEST_CASE("Loop brass 34m-10d-1: seed per occurrence — info; planning; name; version of a clip; tone (SA1 a)")
{
    // seit 34m-10d-2 tragen die Vorgaben Schwankung und Rauschen; die Posaune ohne Zufall setzt sie auf 0
    REQUIRE_FALSE(theTrombone().layers.empty());
    CHECK(infoOf(theTrombone()).randomPerOccurrence);
    Instrument p = theTrombone();
    for (const char* n : {"lipSpreadPp", "lipSpreadMf", "lipSpreadFf", "pressureSpreadPp", "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",
                          "jetNoiseMf", "jetNoiseFf"})
        p.layers.front().coreValues.set(n, 0.0);
    CHECK_FALSE(infoOf(p).randomPerOccurrence);
    Instrument z = p;
    REQUIRE_FALSE(z.layers.empty());
    z.layers.front().coreValues.set("lipSpreadMf", 0.003);
    for (const char* n : {"jetNoisePp", "jetNoiseMf", "jetNoiseFf"}) z.layers.front().coreValues.set(n, 0.02);  // in jeder Staerke
    const InstrumentInfo a = infoOf(z);
    REQUIRE(a.randomPerOccurrence);

    // zwei Kanaele mit demselben Muster, je zwei Durchlaeufe zu zwei Noten
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Notes");
    m.bars = 1;
    m.instrument = QStringLiteral("trombone");
    m.notes = {Note{0, 4, 58}, Note{8, 4, 58}};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("A"), true, {{m.name, 0, 2}}}, {QStringLiteral("B"), true, {{m.name, 0, 2}}}};
    loop.sanitize();
    REQUIRE(loop.channels[0].id != loop.channels[1].id);
    const Pattern& mu = loop.pattern.front();
    CHECK(playsPerOccurrence(mu, a));
    std::vector<std::uint32_t> seeds;
    for (std::size_t k = 0; k < 2; ++k)
    {
        const std::uint32_t reason = seedBaseOf(loop.channels[k], loop.channels[k].clips.front());
        for (int r = 0; r < 2; ++r)
            for (std::size_t i = 0; i < 2; ++i)
            {
                const ToneSpec t = toneInClip(loop, mu, 2, r, i, a, {}, 0, reason);
                CHECK(t.seed != 0u);
                CHECK(toneInClip(loop, mu, 2, r, i, a, {}, 0, reason) == t);  // bei jedem Planen dieselbe
                const QString name = toneSound(t);
                CHECK(name.contains(QStringLiteral(":r%1").arg(t.seed)));
                ToneSpec back;
                REQUIRE(parseTone(name, back));
                CHECK(back == t);
                seeds.push_back(t.seed);
            }
    }
    std::vector<std::uint32_t> different = seeds;
    std::sort(different.begin(), different.end());
    different.erase(std::unique(different.begin(), different.end()), different.end());
    CHECK(different.size() == seeds.size());  // je Kanal, Durchlauf und Note eine andere
    // ohne Zufall keine Saat, derselbe Name wie bisher
    const ToneSpec without = toneInClip(loop, mu, 2, 0, 0, infoOf(p), {}, 0, seedBaseOf(loop.channels[0], loop.channels[0].clips.front()));
    CHECK(without.seed == 0u);
    CHECK_FALSE(toneSound(without).contains(QStringLiteral(":r")));

    // die Fassung eines Clips (Freeze, Sanduhr, Bounce) nennt dieselben Klaenge wie der ganze Loop — sie setzt Kennung und
    // Anfang neu, der Grund der Saat kommt mit (`LoopClip::saatImLoop`)
    const InstrumentLookup from = [&](const QString&) { return a; };
    const QStringList all = loop.soundNames(from);
    QStringList perChannel[2];
    for (int k = 0; k < 2; ++k)
    {
        const std::optional<Loop> version = clipVersion(loop, ClipPlace{k, 0}, from);
        REQUIRE(version.has_value());
        for (const QString& name : version->soundNames(from))
            if (name.contains(QStringLiteral(":r")))
            {
                CHECK_MESSAGE(all.contains(name), name.toStdString());
                perChannel[k] << name;
            }
        CHECK(perChannel[k].size() == 4);
    }
    for (const QString& name : perChannel[0]) CHECK_FALSE(perChannel[1].contains(name));

    // der Ton: ohne Saat wie ohne Zufall, mit Saat wiederholbar und je Saat anders
    const ToneSpec t0 = tone(58, 600);
    const Sound k0 = renderTone(p, t0, kRate);
    REQUIRE_FALSE(k0.data.empty());
    CHECK(renderTone(z, t0, kRate).data == k0.data);
    ToneSpec t5 = t0, t6 = t0;
    t5.seed = 5;
    t6.seed = 6;
    const Sound k5 = renderTone(z, t5, kRate);
    CHECK(k5.data != k0.data);
    CHECK(renderTone(z, t5, kRate).data == k5.data);
    CHECK(renderTone(z, t6, kRate).data != k5.data);
}

TEST_CASE("Loop brass 34m-8: the editor after the sketch — lanes mute and wah; Fall; Doit; Growl (LUMIVIZ_EDITOR_BLECH_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const InstrumentInfo a = infoOf(theTrombone());
    NoteGrid grid;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("trombone");
    m.notes = {Note{0, 6, 58}, Note{8, 6, 53}};
    m.timeLanes.switchControl = {SwitchLane{QStringLiteral("mute"), {{4.0, 3.0}}},
                             SwitchLane{QStringLiteral("wah"), {{4.0, 0.0}, {6.0, 1.0}, {10.0, 0.0}, {12.0, 1.0}}}};
    grid.setPattern(m, 4, 4);
    grid.setCoreSwitches(a.switches, a.blown);
    grid.resize(NoteGrid::kKeyboardWidth + 20 * NoteGrid::kStepWidth, 600);
    CHECK(grid.playsBlown());

    // die Zeile Lanes bietet beide Schalter an; mute in Stufen bis Harmon, wah von 0 bis 1
    const NoteGrid::StripLane mute{ControlLane::Sustain, QStringLiteral("mute")}, wah{ControlLane::Sustain, QStringLiteral("wah")};
    const std::vector<NoteGrid::StripLane> offered = grid.offeredLanes();
    CHECK(std::find(offered.begin(), offered.end(), mute) != offered.end());
    CHECK(std::find(offered.begin(), offered.end(), wah) != offered.end());
    CHECK(grid.laneRange(mute) == std::pair<double, double>{0.0, 3.0});
    CHECK(grid.laneRange(wah) == std::pair<double, double>{0.0, 1.0});
    CHECK(grid.laneValueText(mute, 0.0) == QStringLiteral("Open"));
    CHECK(grid.laneValueText(mute, 3.0) == QStringLiteral("Harmon"));
    CHECK(grid.laneValueText(wah, 0.25) == QStringLiteral("0.25"));

    // Fall, Doit, Growl an der markierten Note; Fall und Doit schliessen sich aus
    grid.markAll();
    REQUIRE(grid.toggleArticulation(kFall));
    REQUIRE(grid.toggleArticulation(kGrowl));
    CHECK(grid.pattern().notes[0].articulations == (kFall | kGrowl));
    REQUIRE(grid.toggleArticulation(kDoit));
    CHECK(grid.pattern().notes[0].articulations == (kDoit | kGrowl));
    CHECK(NoteGrid::articulationAbbreviation(kDoit | kGrowl) == QString::fromUtf8("Gr ↗"));
    // an einem Instrument ohne geblasene Spielweise nicht
    NoteGrid without;
    without.setPattern(m, 4, 4);
    without.markAll();
    CHECK_FALSE(without.toggleArticulation(kFall));

    if (const char* image = std::getenv("LUMIVIZ_EDITOR_BLECH_BILD"))
    {
        grid.showLanesWithValues();
        CHECK(grid.grab().save(QString::fromLocal8Bit(image)));
        MESSAGE("Image: " << image);
    }
}

TEST_CASE("Loop brass 34m-10e: breath and lip in the instrument editor after the sketch — through the editor (LUMIVIZ_EDITOR_ATEM_BILD)")
{
    // wie im Programm: das Raster meldet, der Editor baut die neue Fassung des Loops, sie kommt mit setLoop zurueck; die
    // Posaune ist die mitgelieferte (`trombone.lvinst`)
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Notes");
    m.bars = 1;
    m.instrument = QStringLiteral("trombone");
    m.notes = {Note{0, 6, 58}, Note{8, 6, 53}};
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, m.name));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 20 * NoteGrid::kStepWidth, 700);
    const auto notes = [&]() -> const Pattern& { return *loop.findPattern(m.name); };
    const auto click = [](QWidget& target, QPoint place) {
        QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&target, &pressure);
        QMouseEvent los(QEvent::MouseButtonRelease, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&target, &los);
    };

    // die Zeile Lanes: breath und lip nach den Steuer-Spuren, vor den Schaltern des Kerns
    const NoteGrid::StripLane breath{ControlLane::Sustain, {}, false, QStringLiteral("breath")};
    const NoteGrid::StripLane lip{ControlLane::Sustain, {}, false, QStringLiteral("lip")};
    const NoteGrid::StripLane mute{ControlLane::Sustain, QStringLiteral("mute")};
    const std::vector<NoteGrid::StripLane> offered = grid->offeredLanes();
    const auto slot = [&](const NoteGrid::StripLane& s) { return std::find(offered.begin(), offered.end(), s) - offered.begin(); };
    REQUIRE(slot(breath) < static_cast<std::ptrdiff_t>(offered.size()));
    REQUIRE(slot(lip) == slot(breath) + 1);
    CHECK(slot(lip) < slot(mute));
    const std::vector<QCheckBox*>& checkBox = editor.laneCheckBoxes();
    REQUIRE(checkBox.size() == offered.size());
    CHECK(checkBox[static_cast<std::size_t>(slot(breath))]->text() == QStringLiteral("breath"));
    CHECK(checkBox[static_cast<std::size_t>(slot(lip))]->text() == QStringLiteral("lip"));
    CHECK(checkBox[static_cast<std::size_t>(slot(breath))]->toolTip().isEmpty());  // die Posaune traegt sie
    // Bereich, Vorgabe, Wert als Text
    CHECK(grid->laneRange(breath) == std::pair<double, double>{0.0, 2.0});  // SB1 a: bis 2
    CHECK(grid->laneRange(lip) == std::pair<double, double>{-brass::kLipCentMax, brass::kLipCentMax});
    CHECK(grid->defaultOfLane(breath) == 1.0);
    CHECK(grid->defaultOfLane(lip) == 0.0);
    CHECK(grid->laneValueText(lip, -35.0) == QStringLiteral("-35 cents"));
    CHECK(grid->laneValueText(breath, 0.6) == QStringLiteral("0.60"));

    // breath und lip einblenden; ein Klick in die leere Spur breath legt sie im Muster an
    checkBox[static_cast<std::size_t>(slot(breath))]->setChecked(true);
    checkBox[static_cast<std::size_t>(slot(lip))]->setChecked(true);
    REQUIRE(grid->visibleLanes().size() == 2);
    CHECK(reported.isEmpty());
    CHECK(grid->laneGesture(QPoint(grid->xOfPosition(4.0) + 3, grid->yOfValue(0, 0.6))).contains(QStringLiteral("velocity × Expression × breath")));
    click(*grid, QPoint(grid->xOfPosition(4.0) + 3, grid->yOfValue(0, 0.6)));
    REQUIRE(reported.size() == 1);
    CHECK(reported.back() == QStringLiteral("Add lane point"));
    REQUIRE(notes().timeLanes.lines.size() == 1);
    CHECK(notes().timeLanes.lines[0].name == QStringLiteral("breath"));
    REQUIRE(notes().timeLanes.lines[0].points.size() == 1);
    CHECK(notes().timeLanes.lines[0].points[0].position == 4.0);
    CHECK(notes().timeLanes.lines[0].points[0].value == doctest::Approx(0.6).epsilon(0.05));
    // lip: in ganzen Cent, um die Mittellinie
    click(*grid, QPoint(grid->xOfPosition(8.0), grid->yOfValue(1, -300.0)));
    REQUIRE(notes().timeLanes.lines.size() == 2);
    const LineLane& l = notes().timeLanes.lines[1];
    CHECK(l.name == QStringLiteral("lip"));
    REQUIRE(l.points.size() == 1);
    CHECK(l.points[0].value == std::round(l.points[0].value));
    CHECK(l.points[0].value < -200.0);
    CHECK(l.points[0].value > -400.0);
    // der Loop klingt mit beiden: die Planung gibt sie in den Ton
    const ToneSpec planned = toneInClip(loop, notes(), 1, 0, 0, infoOf(theTrombone()));
    REQUIRE(planned.switchContour.size() == 2);
    CHECK(planned.switchContour[0].name == QStringLiteral("breath"));

    // 34m-8 nachgezogen (S280): auch ein Schalter des Kerns, den das Muster noch nicht traegt, entsteht beim ersten Punkt
    checkBox[static_cast<std::size_t>(slot(mute))]->setChecked(true);
    const int nr = static_cast<int>(grid->visibleLanes().size()) - 1;
    REQUIRE(grid->visibleLanes()[static_cast<std::size_t>(nr)] == mute);
    click(*grid, QPoint(grid->xOfPosition(2.0) + 3, grid->yOfValue(nr, 3.0)));
    REQUIRE(notes().timeLanes.switchControl.size() == 1);
    CHECK(notes().timeLanes.switchControl[0].art == QStringLiteral("mute"));
    CHECK(notes().timeLanes.switchControl[0].points == std::vector<LanePoint>{{2.0, 3.0}});

    // nach dem Schliessen und Oeffnen: die Linien mit Werten sind eingeblendet (SK1 a)
    InstrumentEditor again;
    REQUIRE(again.showState(loop, m.name));
    const std::vector<NoteGrid::StripLane> visible = again.grid()->visibleLanes();
    CHECK(std::find(visible.begin(), visible.end(), breath) != visible.end());
    CHECK(std::find(visible.begin(), visible.end(), lip) != visible.end());

    if (const char* image = std::getenv("LUMIVIZ_EDITOR_ATEM_BILD"))
    {
        Loop withSlur = loop;
        Pattern& n = withSlur.pattern.front();
        n.timeLanes.from(ControlLane::Expression) = {{0.0, 0.5}, {8.0, 0.5}, {12.0, 0.9}};
        n.timeLanes.lines = {LineLane{QStringLiteral("breath"), {{6.0, 1.0}, {9.0, 0.6}, {12.0, 0.6}, {14.0, 1.0}}},
                               LineLane{QStringLiteral("lip"), {{11.0, 0.0}, {13.0, -60.0}}}};
        InstrumentEditor shown;
        REQUIRE(shown.showState(withSlur, m.name));
        shown.resize(900, 700);
        CHECK(shown.grab().save(QString::fromLocal8Bit(image)));
        MESSAGE("Image: " << image);
    }
}

TEST_CASE("Loop brass 34m-10f-6a: the row Breath in the instrument editor after the sketch AZ1-S a — through the editor "
          "(LUMIVIZ_EDITOR_BREATH_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // die mitgelieferte Alphorn-Demo ohne Atmung: dieselben Noten wie alphorn_breath_demo (S283)
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    REQUIRE(loop.findPattern(name) != nullptr);
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    const auto alphorn = [&]() -> const Pattern& { return *loop.findPattern(name); };

    // die Zeile steht da, Lungs aus, Spread aus, Vorrat 4 l
    REQUIRE(editor.breathRow() != nullptr);
    CHECK_FALSE(editor.breathRow()->isHidden());
    CHECK_FALSE(editor.lungsCheckBox()->isChecked());
    CHECK_FALSE(editor.spreadCheckBox()->isHidden());
    CHECK_FALSE(editor.spreadCheckBox()->isChecked());
    CHECK(editor.airSupplyField()->value() == doctest::Approx(4.0));
    CHECK(editor.breathSum()->text() == QStringLiteral("off – sounds as before"));
    CHECK(editor.breathButton()->isEnabled());

    // Lungs an: ein Schritt; ohne Atemzeichen wird der Vorrat leer (die Demo braucht ein Zeichen je Alphorn; bis S295 zwei, mit der Expression nach XB1 a zehren leise Noten weniger)
    editor.lungsCheckBox()->click();
    REQUIRE(reported == QStringList{QStringLiteral("Lungs on")});
    CHECK(alphorn().lungs.an);
    CHECK(editor.breathSum()->text().startsWith(QStringLiteral("Lungs 4.0 l · ")));  // die Summe rechnet noch
    editor.waitForBreath();
    const QString without = editor.breathSum()->text();
    MESSAGE("without breath marks: " << without.toStdString());
    CHECK(without.startsWith(QStringLiteral("Lungs 4.0 l · used ")));
    CHECK_FALSE(without.endsWith(QStringLiteral("· 0 empty")));
    CHECK(editor.breathSum()->styleSheet().contains(QStringLiteral("color")));

    // Breathe from notes…: im Hintergrund, dann ein Schritt; dieselben Zeichen wie in der mitgelieferten Fassung
    REQUIRE(editor.breatheFromNotes());
    CHECK_FALSE(editor.breathButton()->isEnabled());
    CHECK_FALSE(editor.breatheFromNotes());  // laeuft schon
    editor.waitForBreath();
    CHECK_FALSE(editor.isStillBreathing());
    CHECK(editor.breathButton()->isEnabled());
    REQUIRE(reported.size() == 2);
    CHECK(reported.back() == QStringLiteral("Breathe from notes"));
    Loop delivered;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), delivered));
    CHECK(alphorn().timeLanes.breath == delivered.findPattern(name)->timeLanes.breath);
    const QString with = editor.breathSum()->text();
    MESSAGE("with breath marks: " << with.toStdString() << " — " << editor.findChild<QLabel*>(QStringLiteral("editorBreathMessage"))->text().toStdString());
    CHECK(with.endsWith(QStringLiteral("· 0 empty")));
    CHECK(editor.breathSum()->styleSheet().isEmpty());
    CHECK(editor.findChild<QLabel*>(QStringLiteral("editorBreathMessage"))->text().startsWith(QStringLiteral("1 breath marks set")));
    // noch einmal: die Zeichen stehen schon, nichts aendert sich, kein Schritt
    REQUIRE(editor.breatheFromNotes());
    editor.waitForBreath();
    CHECK(reported.size() == 2);

    // Vorrat und Spread
    editor.airSupplyField()->setValue(3.0);
    REQUIRE(reported.size() == 3);
    CHECK(reported.back() == QStringLiteral("Lung capacity 3.0 l"));
    CHECK(alphorn().lungs.airSupplyL == doctest::Approx(3.0));
    editor.waitForBreath();
    CHECK(editor.breathSum()->text().startsWith(QStringLiteral("Lungs 3.0 l")));
    editor.spreadCheckBox()->click();
    REQUIRE(reported.size() == 4);
    CHECK(reported.back() == QStringLiteral("Spread on"));
    CHECK(alphorn().spread);
    editor.lungsCheckBox()->click();
    CHECK(reported.back() == QStringLiteral("Lungs off"));
    CHECK(editor.breathSum()->text() == QStringLiteral("off – sounds as before"));

    // die Summe rechnet ein eigener Faden: am laengsten Stueck mit Lunge (Kuehreihen, 734 Noten) haelt eine Aenderung
    // den Editor nicht auf (S283: synchron 124 ms je Aenderung)
    Loop kueh;
    // seit 6E-1 a (S284) atmet das Stueck selbst
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/kuehreihen_appenzeller_demo.lvloop"), kueh));
    InstrumentEditor longEditor;
    REQUIRE(longEditor.showState(kueh, QStringLiteral("Alphorn")));
    const auto t0 = std::chrono::steady_clock::now();
    longEditor.waitForBreath();
    const double sumMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(longEditor.breathSum()->text().endsWith(QStringLiteral("· 0 empty")));
    double setLoopMs = 1e9;
    for (int i = 0; i < 3; ++i)
    {
        Loop l = kueh;
        l.pattern.front().loudness = 0.5 + 0.1 * i;  // eine Aenderung, die die Summe neu rechnen laesst
        const auto t1 = std::chrono::steady_clock::now();
        longEditor.setLoop(l);
        setLoopMs = std::min(setLoopMs, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
    }
    longEditor.waitForBreath();
    MESSAGE("Kuehreihen: sum on the thread " << sumMs << " ms, setLoop " << setLoopMs << " ms — "
                                               << longEditor.breathSum()->text().toStdString());
    CHECK(setLoopMs < 60.0);
    CHECK(longEditor.breathSum()->text().endsWith(QStringLiteral("· 0 empty")));

    // ein Instrument, das nicht atmet: keine Zeile
    Loop piano;
    Pattern k;
    k.art = PatternKind::Instrument;
    k.name = QStringLiteral("Piano");
    k.bars = 1;
    k.instrument = QStringLiteral("grand_piano");
    k.notes = {Note{0, 4, 60}};
    piano.pattern = {k};
    piano.channels = {{k.name, true, {{k.name, 0, 1}}}};
    piano.sanitize();
    InstrumentEditor withoutBreath;
    REQUIRE(withoutBreath.showState(piano, k.name));
    CHECK(withoutBreath.breathRow()->isHidden());
    CHECK_FALSE(withoutBreath.breatheFromNotes());

    if (const char* image = std::getenv("LUMIVIZ_EDITOR_BREATH_BILD"))
    {
        InstrumentEditor shown;
        REQUIRE(shown.showState(delivered, name));
        shown.waitForBreath();
        shown.resize(1100, 700);
        CHECK(shown.grab().save(QString::fromLocal8Bit(image)));
        MESSAGE("Image: " << image);
    }
}

namespace
{

/// 34m-10: ein mitgeliefertes Blech-Instrument, wie das Programm es liest.
Instrument brassFromFile(const std::string& name)
{
    QFile file(fileOf(templateValue(name)));
    Instrument i;
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), name << " not found — start the test exe from the project root");
    REQUIRE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), i));
    i.name = QString::fromStdString(name);
    return i;
}

/// Ein Muster aus Noten, ueber Planung (mit der Auskunft der Instrumente) und Rechenkern gerechnet — wie im Programm.
std::vector<float> brassAsInProgram(const Pattern& m, double bpm)
{
    Loop loop;
    loop.bpm = bpm;
    loop.pattern.push_back(m);
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

}  // namespace

TEST_CASE("Loop brass 34m-10 listening samples (LUMIVIZ_34M_WAV) — list for HoerTest_Helper: trombone; trumpet and alphorn; placement; strength; articulations")
{
    // Werkzeug (Teilplan 34m-10, AL1 a, Muster `Loop Zunge 34j-9 Hoerproben`): schreibt die Liste im Format von
    // HoerTest_Helper (Schema 1) in den Ordner der Variable — der Hoerort `…\cmake\hoerproben\LumiViz\blech_34m` (AU3), Liste
    // und Abdruecke danach auch unter `hoertest/listen/blech_34m` (AU3-1 a). Sie loest IC `07_lippe_rohr` ab (LG1 a). Gerechnet
    // wie im Programm (rendereTon aus der Datei, Legato ueber Planung und Rechenkern), jeder Klang auf einen gemeinsamen Pegel.
    // Je Instrument tief / mitte / hoch auf spielbaren Tasten (NT1 a) bei −18 / −9 / 0 (2 s), Crescendo ueber die Expression
    // (der Blasdruck, 0 → 1 in 2,5 s), Vibrato (20 Cent), Fall, Doit, Growl, Legato; an der Posaune die Daempfer und das Wah.
    // Das Alphorn seit S274 (LR11-2 a), dazu sein 2. Naturton leise und laut. Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString folder = qEnvironmentVariable("LUMIVIZ_34M_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_34M_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kHoldMs = 2000;
    struct Strength
    {
        const char* name;
        int velocityLevel;
    };
    const Strength strengths[] = {{"a-18", -18}, {"a-9", -9}, {"a0", 0}};
    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto addEntry = [&](const QString& id, std::vector<float> data, const QJsonObject& axes, const QString& version) {
        REQUIRE_FALSE(ids.contains(id));
        ids << id;
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version},
                                   {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
    };
    const auto axesOf = [](const Instrument& inst, int height, const QString& strength, const QString& articulation) {
        QJsonObject a{{QStringLiteral("instrument"), inst.title}, {QStringLiteral("taste"), height}, {QStringLiteral("ton"), toneName(height)},
                      {QStringLiteral("staerke"), strength}};
        if (!articulation.isEmpty()) a[QStringLiteral("spielweise")] = articulation;
        return a;
    };
    // 34m-10d-4: jeder Ton mit einer festen Saat aus seiner Kennung wie ein Vorkommen im Programm (SA1 a) — ohne sie
    // klingen Schwankung und Geraeusch nicht; `atem = false` rechnet ohne Saat (der Vergleich im Paar)
    const auto seedFrom = [](const QString& id) {
        std::uint32_t h = 2166136261u;  // FNV-1a
        for (const QChar c : id)
        {
            h ^= c.unicode();
            h *= 16777619u;
        }
        return h == 0u ? 1u : h;
    };
    const auto storeLine = [&](const Instrument& inst, const ToneSpec& t, const Strength& st, const QString& version, const QString& articulation = {},
                             bool breath = true) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(t.height) + QStringLiteral("_") + QString::fromLatin1(st.name) +
                           (articulation.isEmpty() ? QString() : QStringLiteral("_") + articulation);
        ToneSpec a = t;
        a.instrument = inst.name;
        a.velocityLevel = st.velocityLevel;
        a.seed = breath ? seedFrom(id) : 0u;
        addEntry(id, renderTone(inst, a, kRate).data, axesOf(inst, t.height, QString::fromLatin1(st.name), articulation), version);
        return id;
    };
    const auto pointId = [&] { return QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto single = [&](const QString& id, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), prompt},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    const auto pair = [&](const QString& a, const QString& b, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), prompt}});
    };
    int planned = 0;
    for (const std::string& name : {std::string("trombone"), std::string("trumpet"), std::string("alphorn")})
    {
        const Instrument inst = brassFromFile(name);
        const std::vector<core_models::PlayableKey> sp = corePlayableKeys(inst);
        REQUIRE(sp.size() >= 7);
        const int low = sp[2].note, center = sp[sp.size() / 2].note, high = sp[sp.size() - 3].note;
        // je Instrument drei Lagen und drei Staerken
        for (const int height : {low, center, high})
            for (const Strength& st : strengths)
            {
                single(storeLine(inst, tone(height, kHoldMs), st, QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.title));
                ++planned;
            }
        // 34m-10d-4: Schwankung und Geraeusch (AT1-1 a, AT2-3 a) — derselbe Ton mit und ohne Atem, in mf und ff
        for (const Strength& st : {strengths[1], strengths[2]})
        {
            const QString with = storeLine(inst, tone(center, 3000), st, QStringLiteral("atem"), QStringLiteral("atem"));
            const QString without = storeLine(inst, tone(center, 3000), st, QStringLiteral("atem"), QStringLiteral("ohne_atem"), false);
            pair(with, without, QStringLiteral("Welcher klingt natuerlicher gespielt (Schwankung, Atemgeraeusch)?"));
            planned += 2;
        }
        // der Blasdruck: Crescendo und Vibrato an der Mitte
        ToneSpec c = tone(center, 3000);
        c.patternExpression = {{0, 0}, {2500, 1000}};
        single(storeLine(inst, c, strengths[2], QStringLiteral("blasdruck"), QStringLiteral("crescendo")),
               QStringLiteral("Waechst der Ton glaubhaft mit dem Blasdruck (lauter, heller, schmetternd im ff)?"));
        ToneSpec v = tone(center, kHoldMs);
        v.vibrato = {{0, 20}};
        single(storeLine(inst, v, strengths[1], QStringLiteral("blasdruck"), QStringLiteral("vibrato")),
               QStringLiteral("Klingt das Vibrato (Lippe, 5,5 Hz) glaubhaft?"));
        planned += 2;
        // Fall, Doit, Growl an der Note (BW1 a, BW2 a)
        const std::pair<int, const char*> gestures[] = {{kFall, "fall"}, {kDoit, "doit"}, {kGrowl, "growl"}};
        for (const auto& [art, word] : gestures)
        {
            ToneSpec g = tone(center, 1500);
            g.articulations = art;
            single(storeLine(inst, g, strengths[1], QStringLiteral("spielweise"), QString::fromLatin1(word)),
                   QStringLiteral("Klingt der %1 glaubhaft?").arg(QString::fromLatin1(word)));
            ++planned;
        }
        // Legato ueber Planung und Rechenkern: eine Sekunde, dann die naechste spielbare Taste darueber gebunden
        {
            Pattern m;
            m.name = QStringLiteral("Legato");
            m.art = PatternKind::Instrument;
            m.bars = 1;
            m.instrument = inst.name;
            const auto advance = std::find_if(sp.begin(), sp.end(), [&](const core_models::PlayableKey& t) { return t.note >= center + 2; });
            REQUIRE(advance != sp.end());
            m.notes = {Note{0, 8, center, 0.7}, Note{8, 8, advance->note, 0.7}};
            m.notes[1].articulations = kLegato;
            const QString id = inst.name + QStringLiteral("_") + QString::number(center) + QStringLiteral("_legato");
            addEntry(id, brassAsInProgram(m, 60.0), axesOf(inst, center, QStringLiteral("a-9"), QStringLiteral("legato")),
                      QStringLiteral("spielweise"));
            single(id, QStringLiteral("Klingt der gebundene Wechsel (ohne neuen Anstoss) glaubhaft?"));
            ++planned;
        }
        // an der Posaune die Daempfer (BW3 a) und das Wah mit dem Harmon
        if (name == "trombone")
        {
            const char* damper[] = {"", "straight", "cup", "harmon"};
            for (int d = 1; d <= 3; ++d)
            {
                ToneSpec t = tone(center, kHoldMs);
                t.switchContour = {{QStringLiteral("mute"), {{0, static_cast<double>(d)}}}};
                single(storeLine(inst, t, strengths[1], QStringLiteral("daempfer"), QString::fromLatin1(damper[d])),
                       QStringLiteral("Klingt der %1-Daempfer glaubhaft?").arg(QString::fromLatin1(damper[d])));
                ++planned;
            }
            ToneSpec w = tone(center, 3000);
            w.switchContour = {{QStringLiteral("mute"), {{0, 3.0}}},
                                 {QStringLiteral("wah"), {{0, 0.0}, {500, 0.0}, {500, 1.0}, {1000, 1.0}, {1000, 0.0}, {1500, 0.0}, {2000, 0.5}}}};
            single(storeLine(inst, w, strengths[1], QStringLiteral("daempfer"), QStringLiteral("wah")),
                   QStringLiteral("Klingt das Wah (Harmon, die Hand zu, auf, halb) glaubhaft?"));
            ++planned;
        }
        // am Alphorn der 2. Naturton (LR11-2 a: Kessel als Napf, Verlaengerung in Kegel 1) leise und laut
        if (name == "alphorn")
        {
            for (const Strength& st : {strengths[0], strengths[2]})
            {
                single(storeLine(inst, tone(sp.front().note, 3000), st, QStringLiteral("naturton2")),
                       QStringLiteral("Klingt der tiefe 2. Naturton glaubhaft (spricht an, steht, Farbe)?"));
                ++planned;
            }
        }
    }

    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, -23.0, 0.89);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m: Klasse 7 Lippe und Rohr — Posaune, Trompete und Alphorn")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der Instrumente des Kerns lipReed (ungemessen, Z2 a): Lage und Staerke, der "
                                                "Blasdruck (Crescendo, Vibrato), Fall, Doit, Growl, Legato, an der Posaune Daempfer und Wah, am "
                                                "Alphorn der 2. Naturton. Loest IC 07_lippe_rohr ab (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("die mitgelieferte Datei (Kern lipReed, Rechenfassung 4, gestimmt), ungemessen")},
                     {QStringLiteral("atem"), QStringLiteral("derselbe Ton mit und ohne Schwankung und Atemgeraeusch (34m-10d)")},
                     {QStringLiteral("blasdruck"), QStringLiteral("dieselbe Datei mit Blasdruck ueber der Zeit (Expression, Vibrato; SK4 a)")},
                     {QStringLiteral("spielweise"), QStringLiteral("Fall, Doit, Growl an der Note, Legato ueber die Planung")},
                     {QStringLiteral("daempfer"), QStringLiteral("die Posaune mit Straight, Cup, Harmon und dem Wah des Harmon")},
                     {QStringLiteral("naturton2"), QStringLiteral("das Alphorn auf dem 2. Naturton (LR11-2 a), leise und laut")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34M_WAV=<dieser Ordner> LumiViz.IntegrationTests "
                      "--test-case=\"Loop Blech 34m-10 Hoerproben*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);  // AU3-1 a
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points in " << folder.toStdString());
    MESSAGE("Level " << level.target << " LUFS; " << level.muted.size() << " still: " << level.muted.join(QStringLiteral(", ")).toStdString());
    MESSAGE("without tone (LV6-3 a): " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                                   << "; sounding the same (LV6-1 a): " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(planned == 3 * (9 + 4 + 2 + 3 + 1) + 4 + 2);  // 34m-10d-4: je Instrument zwei Paare mit / ohne Atem
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(level.muted.isEmpty());
}

namespace
{

/// 34m-10g-3 (S293): die Klaenge des Vergleichs alte gegen neue Lippe am Alphorn — in jeder Fassung dieselben Toene mit
/// derselben Saat, dazu drei Loops ganz.
struct ComparisonTone
{
    int height;
    int velocityLevel;
    const char* art;  ///< "" = gehalten, "crescendo"
};
constexpr ComparisonTone kComparisonTones[] = {{42, -9, ""}, {54, -9, ""}, {61, -18, ""}, {61, -9, ""}, {61, 0, ""}, {66, -18, ""},
                                              {66, -9, ""}, {66, 0, ""}, {73, -18, ""}, {73, -9, ""}, {73, 0, ""}, {78, -9, ""},
                                              {66, 0, "crescendo"}};
constexpr const char* kComparisonLoops[] = {"Alphorn_PN_edit", "alphorn_demo", "alphorn_breath_demo"};

QString comparisonId(const ComparisonTone& v)
{
    return QStringLiteral("ton_%1_a%2").arg(v.height).arg(v.velocityLevel) + (*v.art ? QStringLiteral("_") + QLatin1String(v.art) : QString());
}

}  // namespace

TEST_CASE("Loop brass 34m-10g-3 comparison: old against new lip on the alphorn (LUMIVIZ_LIPPE_VERGLEICH_KLAENGE; …_LISTE)")
{
    // Werkzeug (S293; Anlass: ein Alphornspieler nannte Rechenfassung 3 „noch ziemlich synthetisch“, Offene_Punkte §7).
    // LUMIVIZ_LIPPE_VERGLEICH_KLAENGE=<ordner> rechnet Toene und Loops mit dem gebauten Kern und der Datei im Repo.
    // LUMIVIZ_LIPPE_VERGLEICH_LISTE=<hoerort> stellt aus zwei solchen Ordnern (…_ALT, …_NEU) die Liste aus Paaren zusammen.
    const QString folder = qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_KLAENGE");
    const QString list = qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_LISTE");
    if (folder.isEmpty() && list.isEmpty())
    {
        MESSAGE("LUMIVIZ_LIPPE_VERGLEICH_KLAENGE / …_LISTE not set — no comparison");
        return;
    }
    QStringList ids;
    for (const ComparisonTone& v : kComparisonTones) ids << comparisonId(v);
    for (const char* l : kComparisonLoops) ids << QStringLiteral("loop_") + QLatin1String(l);
    if (!folder.isEmpty())
    {
        const QDir dir(folder);
        REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
        const Instrument inst = brassFromFile("alphorn");
        std::vector<hoerliste::Sound> computed;
        const auto add = [&](const QString& id, std::vector<float> data) {
            const float peak = hoerliste::peakOf(data);
            REQUIRE_MESSAGE(peak > 0.0f, id.toStdString() << " is silent");
            for (float& x : data) x *= 0.8f / peak;  // 16 Bit; der Pegel der Liste kommt beim Zusammenstellen
            computed.push_back({id, QStringLiteral("klaenge/") + id + QStringLiteral(".wav"), std::move(data)});
        };
        std::uint32_t seed = 293u;
        for (const ComparisonTone& v : kComparisonTones)
        {
            ToneSpec t = tone(v.height, *v.art ? 3500 : 3000);
            t.instrument = inst.name;
            t.velocityLevel = v.velocityLevel;
            t.seed = seed++;
            if (*v.art) t.patternExpression = {{0, 0}, {3000, 1000}};
            add(comparisonId(v), renderTone(inst, t, kRate).data);
        }
        for (const char* l : kComparisonLoops)
        {
            Loop loop;
            REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(l)), loop));
            const Procedure procedure = plane(loop, kRate, instrumentInfo());
            const Sounds sounds = looptest::soundsWithoutEngine(procedure);
            std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
            compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
            add(QStringLiteral("loop_") + QLatin1String(l), std::move(out));
        }
        (void)hoerliste::writeSounds(dir, computed, kRate);
        MESSAGE(computed.size() << " sounds in " << folder.toStdString());
        return;
    }
    const QDir old(qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_ALT")), fresh(qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_NEU"));
    const QDir dir(list);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    std::vector<hoerliste::Sound> all;
    QJsonArray sounds, measuredValues, points;
    for (const QString& id : ids)
    {
        for (const bool isNew : {false, true})
        {
            const QString kid = id + (isNew ? QStringLiteral("_neu") : QStringLiteral("_alt"));
            std::vector<float> data = looptest::readWav((isNew ? fresh : old).filePath(QStringLiteral("klaenge/") + id + QStringLiteral(".wav"))).data;
            REQUIRE_MESSAGE(!data.empty(), kid.toStdString() << " is missing");
            const QString file = QStringLiteral("klaenge/") + kid + QStringLiteral(".wav");
            const QString version = isNew ? QStringLiteral("neu") : QStringLiteral("alt");
            const QJsonObject axes{{QStringLiteral("instrument"), QStringLiteral("Alphorn")}, {QStringLiteral("klang"), id}};
            sounds.append(QJsonObject{{QStringLiteral("id"), kid}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version},
                                       {QStringLiteral("achsen"), axes}});
            measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes}, {QStringLiteral("fassung"), version}, {QStringLiteral("werte"), QJsonArray{QJsonObject{
                                             {QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                             {QStringLiteral("wert"), std::round(lumi::audio::measureLoudness(data, kRate).lufs * 100.0) / 100.0},
                                             {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
            all.push_back({kid, file, std::move(data)});
        }
        points.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0'))},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{id + QStringLiteral("_alt"), id + QStringLiteral("_neu")}},
                                  {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach einem gespielten Alphorn, weniger synthetisch?")}});
    }
    const hoerliste::Level level = hoerliste::match(all, kRate, -23.0, 0.89);
    CHECK(level.muted.isEmpty());
    const QStringList sums = hoerliste::writeSounds(dir, all, kRate);
    const QJsonObject j{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m-10g-3: Alphorn — Lippe mit einer gegen zwei Schwingungen")},
        {QStringLiteral("ziel"), QStringLiteral("Dieselben Toene und Loops vor und nach Rechenfassung 4 (S293), je Paar blind. Anlass: das Urteil "
                                                "eines Alphornspielers ueber Alphorn_PN_edit in Rechenfassung 3 (S285)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("alt"), QStringLiteral("Rechenfassung 3 (bis S292): eine Schwingung der Lippe, Luft 20 °C")},
                     {QStringLiteral("neu"), QStringLiteral("Rechenfassung 4 (S293): zwei Schwingungen nach LW1 a / NG1 a, Luft 26,85 °C")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(j).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit LUMIVIZ_LIPPE_VERGLEICH_LISTE (S293)\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);
    MESSAGE(sounds.size() << " sounds, " << points.size() << " pairs, " << level.target << " LUFS in " << list.toStdString());
}

TEST_CASE("Loop brass 34m-10h-5 listening samples (LUMIVIZ_BOEGEN_LISTE=<hoerort>): solo voices of the whole pieces slurred against tongued")
{
    // Werkzeug (S297): Ausschnitte der drei Solostimmen aus den mitgelieferten Dateien, je Paar dieselben Noten mit den Boegen der
    // Vorlage und ohne jede Bindung; die Stellen in Schritten des Loops. Ohne Begleitung — sie verdeckt den Wechsel.
    const QString list = qEnvironmentVariable("LUMIVIZ_BOEGEN_LISTE");
    if (list.isEmpty())
    {
        MESSAGE("LUMIVIZ_BOEGEN_LISTE not set — no listening samples");
        return;
    }
    const struct
    {
        const char *file, *pattern, *instrument, *position;
        double from, to;
    } excerpts[] = {
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "einleitung_t9", 128, 368},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "cantabile_t24", 368, 512},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "laeufe_t33", 512, 640},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "kadenz_t45", 704, 813},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "thema_t60", 973, 1097},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "variation1_t87", 1485, 1609},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "variation2_t114", 1997, 2121},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "andante_t3", 32, 256},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "allegro_t43", 719, 911},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "dolce_t61", 935, 1127},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "andante2_t110", 1523, 1667},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "ruf_t1", 0, 176},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "lo_t43", 336, 472},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "laeufe_t60", 472, 624},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "schluss_t103", 848, 1104},
    };
    const QDir dir(list);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    std::vector<hoerliste::Sound> all;
    QJsonArray sounds, measuredValues, points;
    for (const auto& a : excerpts)
    {
        const QString id = QLatin1String(a.instrument) + QLatin1Char('_') + QLatin1String(a.position);
        for (const bool slurred : {false, true})
        {
            Loop loop;
            REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(a.file)), loop));
            std::erase_if(loop.channels, [&](const Channel& k) { return k.name != QLatin1String(a.pattern); });
            REQUIRE(loop.channels.size() == 1);
            for (Pattern& m : loop.pattern)
            {
                // nur die Noten des Ausschnitts (und was davor noch klingt) rechnen
                std::erase_if(m.notes, [&](const Note& n) { return n.step < a.from - 32.0 || n.step >= a.to; });
                if (!slurred)
                    for (Note& n : m.notes) n.articulations &= ~kSlurred;
            }
            loop.limiter = false;
            const TimeInClip time = loop.timeInClip(0);
            const Procedure procedure = plane(loop, kRate, instrumentInfo());
            const Sounds tones = looptest::soundsWithoutEngine(procedure, true);
            std::vector<float> whole(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
            compute(procedure, tones, 0, static_cast<int>(procedure.passFrames), whole.data());
            const auto frame = [&](double step) {
                return static_cast<std::size_t>(std::clamp(time.ms(0.0, step) * kRate / 1000.0, 0.0, static_cast<double>(procedure.passFrames)));
            };
            std::vector<float> data(whole.begin() + static_cast<std::ptrdiff_t>(2 * frame(a.from)), whole.begin() + static_cast<std::ptrdiff_t>(2 * frame(a.to)));
            REQUIRE_MESSAGE(hoerliste::peakOf(data) > 0.0f, id.toStdString() << " is silent");
            const QString version = slurred ? QStringLiteral("gebunden") : QStringLiteral("gestossen");
            const QString kid = id + QLatin1Char('_') + version;
            const QString file = QStringLiteral("klaenge/") + kid + QStringLiteral(".wav");
            const QJsonObject axes{{QStringLiteral("instrument"), QLatin1String(a.instrument)}, {QStringLiteral("klang"), id}};
            sounds.append(QJsonObject{{QStringLiteral("id"), kid}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version},
                                       {QStringLiteral("achsen"), axes}});
            measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes}, {QStringLiteral("fassung"), version}, {QStringLiteral("werte"), QJsonArray{QJsonObject{
                                             {QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                             {QStringLiteral("wert"), std::round(lumi::audio::measureLoudness(data, kRate).lufs * 100.0) / 100.0},
                                             {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
            all.push_back({kid, file, std::move(data)});
        }
        points.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0'))},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{id + QStringLiteral("_gestossen"), id + QStringLiteral("_gebunden")}},
                                  {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach einem Spieler, der die Phrase blaest — ohne Loch und ohne Schmieren?")}});
    }
    const hoerliste::Level level = hoerliste::match(all, kRate, -23.0, 0.89);
    CHECK(level.muted.isEmpty());
    const QStringList sums = hoerliste::writeSounds(dir, all, kRate);
    const QJsonObject j{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m-10h-5: Blech — die ganzen Stuecke gebunden gegen gestossen")},
        {QStringLiteral("ziel"), QStringLiteral("Die Solostimmen von Arban, Guilmant und Kuehreihen mit den Boegen der Vorlage (S297) gegen dieselben Noten ohne "
                                                "Bindung, je Paar blind. Kipppunkte: BH1 a (Stoss der Posaune), BH4 a (Loecher in der 2. Variation), KH7 a (Silben)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"), QJsonObject{{QStringLiteral("gestossen"), QStringLiteral("jede Note neu angestossen (bis S296)")},
                                                  {QStringLiteral("gebunden"), QStringLiteral("Boegen der Vorlage, im Kuehreihen nach den Silben (S297)")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(j).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit LUMIVIZ_BOEGEN_LISTE (S297)\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);
    MESSAGE(sounds.size() << " sounds, " << points.size() << " pairs, " << level.target << " LUFS in " << list.toStdString());
}

TEST_CASE("Loop brass 34m compute time: trombone; trumpet and alphorn through the path of the app; share of real time (numbers only)")
{
    // Meldet nur Zahlen (wie `*34j-9 Rechenzeit*`): je Ton 2 s gehalten ueber rendereTon (Planung des Kerns, Ton, Nachklang),
    // bei Stufe 0, mit laufendem Crescendo und an der Posaune mit Harmon und Wah (vier Saetze je Takt, der schwerste Fall);
    // das Beste aus drei Laeufen. Die Grenze von 4,6 % prueft Claude von Hand mit der Taktprobe (RZ1-1 a); den Kern allein
    // misst `LUMIVIZ_34M7C_ZEIT`.
    double heaviest = 0.0;
    std::string which;
    const auto miss = [&](const Instrument& inst, const ToneSpec& t, const std::string& was) {
        double best = 1e9;
        std::size_t frames = 0;
        // 34m-10d-4: mit Saat wie ein Vorkommen im Programm (Schwankung und Geraeusch, SA1 a); abwechselnd ohne Saat
        // gemessen, damit der Anteil des Zufalls nicht an der Waerme haengt
        ToneSpec withSeed = t;
        withSeed.seed = 7u;
        double without = 1e9;
        for (int i = 0; i < 3; ++i)
        {
            auto t0 = std::chrono::steady_clock::now();
            const Sound k = renderTone(inst, withSeed, kRate);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            frames = k.data.size() / 2;
            t0 = std::chrono::steady_clock::now();
            (void)renderTone(inst, t, kRate);
            without = std::min(without, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        const double x = best / (static_cast<double>(frames) / kRate);
        MESSAGE(inst.name.toStdString() << " " << was << " at " << t.height << ": " << 100.0 * x << " % of real time (without random "
                                        << 100.0 * without / (static_cast<double>(frames) / kRate) << " %)");
        if (x > heaviest)
        {
            heaviest = x;
            which = inst.name.toStdString() + " " + was;
        }
    };
    for (const std::string& name : {std::string("trombone"), std::string("trumpet"), std::string("alphorn")})
    {
        const Instrument inst = brassFromFile(name);
        const std::vector<core_models::PlayableKey> sp = corePlayableKeys(inst);
        for (const int height : {sp.front().note, sp[sp.size() / 2].note, sp.back().note})
        {
            ToneSpec t = tone(height, 2000);
            t.instrument = inst.name;
            miss(inst, t, "ruhig");
        }
        ToneSpec c = tone(sp[sp.size() / 2].note, 2000);
        c.instrument = inst.name;
        c.patternExpression = {{0, 0}, {2000, 1000}};
        miss(inst, c, "Crescendo");
        if (name == "trombone")
        {
            ToneSpec w = c;
            w.switchContour = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 0.0}, {1000, 1.0}, {2000, 0.5}}}};
            miss(inst, w, "Harmon und Wah");
        }
    }
    MESSAGE("heaviest tone: " << which << " " << 100.0 * heaviest << " % of real time");
    CHECK(heaviest > 0.0);
}

TEST_CASE("Loop brass S304 measurement case: the core of the alphorn requested by one and by 15 threads at once (numbers only)")
{
    if (std::getenv("LUMIVIZ_ALPHORN_START") == nullptr)
    {
        MESSAGE("LUMIVIZ_ALPHORN_START=1 measures the preparation of the alphorn");
        return;
    }
    const Instrument alphorn = brassFromFile("alphorn");
    // ein leicht anderer Wert je Lauf: ein neuer Abdruck, also nichts gemerkt
    const auto run = [&](int threads, double plus) {
        Layer s = alphorn.layers.front();
        const auto value = std::find_if(s.coreValues.fields.begin(), s.coreValues.fields.end(), [](const auto& f) { return f.first == "airTemperature"; });
        REQUIRE(value != s.coreValues.fields.end());
        std::get<double>(value->second) += plus;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::thread> all;
        for (int t = 0; t < threads; ++t) all.emplace_back([&s] { (void)toneCoreFor(s); });
        for (std::thread& t : all) t.join();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };
    for (int i = 0; i < 3; ++i)
    {
        const double single = run(1, 1e-4 * (2 * i + 1));
        const double many = run(15, 1e-4 * (2 * i + 2));
        MESSAGE("toneCoreFor(alphorn): one thread " << single << " s, 15 threads at once " << many << " s");
    }
    ToneSpec t = tone(66, 395);
    t.instrument = alphorn.name;
    (void)renderTone(alphorn, t, kRate);
    const auto t0 = std::chrono::steady_clock::now();
    (void)renderTone(alphorn, t, kRate);
    MESSAGE("the tone 66:395 itself: " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s");
}

TEST_CASE("Loop brass 34m-10f-3: the lungs through the info of the brass instruments — law; breath line; planning")
{
    // die Auskunft traegt das Gesetz des Kerns aus den Werten der Datei und die Atem-Linie `breath`
    for (const std::string& name : bundled())
    {
        CAPTURE(name);
        const Instrument i = brassFromFile(name);
        const InstrumentInfo a = infoOf(i);
        REQUIRE(a.flow.has_value());
        CHECK(a.flow->breathLine == QStringLiteral("breath"));
        const core_models::FlowLaw target = brass::coreType().flowLawFrom(i.layers.front().coreValues);
        REQUIRE(target);
        for (const core_models::PlayableKey& t : corePlayableKeys(i))
            CHECK((*a.flow->law)(t.note, -9.0, 0.7, 1.0) == target(t.note, -9.0, 0.7, 1.0));
    }
    // ein anderes Instrument atmet nicht
    CHECK_FALSE(infoOf(Instrument{}).flow.has_value());

    // die Trompete haelt einen langen ff-Ton mit 0,5 l nicht ganz: Atem und Stufe gehen in den Fluss ein
    const Instrument trumpet = brassFromFile("trumpet");
    const InstrumentInfo a = infoOf(trumpet);
    Loop loop;
    loop.bpm = 60.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Lang");
    m.bars = 2;
    m.instrument = QStringLiteral("trumpet");
    m.notes = {Note{0, 16, 58}, Note{16, 16, 58}};  // je 4 s, ohne Luecke
    m.lungs = Lungs{true, 0.5};
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    const LoopClip& clip = loop.channels[0].clips[0];
    const std::vector<int> end = lungsInClip(loop, loop.pattern[0], clip, a);
    REQUIRE(end.size() == 2);
    CHECK(end[0] > 0);
    CHECK(end[0] < 4000);
    // leer setzt der Spieler ab — die Luecke bis zur naechsten Note reicht zum Atmen: sie klingt gleich lang
    CHECK(end[1] == end[0]);
    // ein Atem von 0 auf der Linie blaest pp: weniger Luft, der Ton haelt laenger
    Loop soft = loop;
    soft.pattern[0].timeLanes.lines = {LineLane{QStringLiteral("breath"), {{0.0, 0.0}}}};
    soft.sanitize();
    const std::vector<int> endSoft = lungsInClip(soft, soft.pattern[0], soft.channels[0].clips[0], a);
    REQUIRE(endSoft.size() == 2);
    CHECK((endSoft[0] < 0 || endSoft[0] > end[0]));
    // ohne Luecke (zwei Noten zu 3 s hintereinander): die zweite bekommt keinen Atem und endet, sobald der Rest verbraucht ist;
    // die Planung ueber die Auskunft spielt beide
    Loop dense = loop;
    dense.pattern[0].notes = {Note{0, 12, 58}, Note{12, 12, 58}};
    dense.pattern[0].lungs = Lungs{true, 1.5};
    dense.sanitize();
    const std::vector<int> endDense = lungsInClip(dense, dense.pattern[0], dense.channels[0].clips[0], a);
    REQUIRE(endDense.size() == 2);
    CAPTURE(endDense[0]);
    CAPTURE(endDense[1]);
    CHECK(endDense[0] == -1);  // 3 s ff kosten rund 1,4 l
    CHECK(endDense[1] > 0);    // die zweite wird leer
    const InstrumentLookup from = [&](const QString&) { return a; };
    std::size_t beats = 0;
    for (const Voice& s : plane(dense, kRate, from).voices) beats += s.strikes.size();
    CHECK(beats == 2);
}

TEST_CASE("Loop brass 34m-10f-3 measurement case: the lungs in the whole pieces against the report S281 (LUMIVIZ_LUNGE_MESSUNG=<datei.md>)")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_LUNGE_MESSUNG");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_LUNGE_MESSUNG not set — nothing measured");
        return;
    }
    const InstrumentLookup from = instrumentInfo();
    std::ostringstream out;
    out << "# 34m-10f-3: Lunge in den ganzen Stuecken (Messfall)\n\n"
        << "Je Stueck und Vorrat: Luft gesamt, Einatmen (Noten nach einem Atem), Noten, die leer enden, stumme Noten; "
           "ohne Atemzeichen, *Lungs* an.\n\n"
        << "| Stueck | Vorrat l | Luft l | Noten | Einatmen | leer endend | stumm |\n|---|---|---|---|---|---|---|\n";
    for (const char* file : {"arban_fantaisie_brillante_demo", "guilmant_morceau_op88_demo", "kuehreihen_appenzeller_demo"})
        for (const double airSupply : {3.6, 4.0, 5.5})
        {
            Loop loop;
            REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(file)), loop));
            double air = 0.0;
            int notes = 0, inhale = 0, emptyEnd = 0, muted = 0;
            for (Pattern& m : loop.pattern)
            {
                if (m.art != PatternKind::Instrument) continue;
                const InstrumentInfo a = from(m.instrument);
                if (!a.flow) continue;
                m.lungs.an = true;  // der Massstab der Dynamik bleibt der des Stuecks (FS1-1 a)
                m.timeLanes.breath.clear();  // seit 6e (S284) tragen die Stuecke Atemzeichen; gemessen wird ohne sie
                m.lungs.airSupplyL = airSupply;
                for (const Channel& k : loop.channels)
                    for (const LoopClip& c : k.clips)
                    {
                        if (c.pattern != m.name) continue;
                        const std::vector<LungsState> st = lungsStatesInClip(loop, m, c, a);
                        const std::vector<int> e = lungsInClip(loop, m, c, a);
                        double before = -1.0;
                        for (std::size_t i = 0; i < st.size(); ++i)
                        {
                            ++notes;
                            if (e[i] == 0)
                            {
                                ++muted;
                                continue;
                            }
                            if (e[i] > 0) ++emptyEnd;
                            if (before >= 0.0 && st[i].previous > before + 1e-9) ++inhale;
                            air += st[i].previous - st[i].after;
                            before = st[i].after;
                        }
                    }
            }
            out << "| " << file << " | " << airSupply << " | " << air << " | " << notes << " | " << inhale << " | " << emptyEnd
                << " | " << muted << " |\n";
        }
    // 34m-10f-4 (AZ2 a, AZ3 a): Breathe from notes an jedem Stueck mit 4 l, danach die Lunge noch einmal
    out << "\n| Stueck | Zeichen an Luecken | Zeichen in Phrasen | ohne Abhilfe | danach leer endend | danach stumm | Zeit s |\n"
           "|---|---|---|---|---|---|---|\n";
    for (const char* file : {"arban_fantaisie_brillante_demo", "guilmant_morceau_op88_demo", "kuehreihen_appenzeller_demo"})
    {
        Loop loop;
        REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(file)), loop));
        int gaps = 0, phrases = 0, without = 0, emptyEnd = 0, muted = 0;
        const auto start = std::chrono::steady_clock::now();
        for (Pattern& m : loop.pattern)
        {
            if (m.art != PatternKind::Instrument) continue;
            const InstrumentInfo a = from(m.instrument);
            if (!a.flow) continue;
            m.lungs.airSupplyL = 4.0;
            const BreathPrefill vb = breathFromNotes(loop, m.name, a);
            gaps += vb.atGaps;
            phrases += vb.inPhrases;
            without += vb.withoutRemedy;
            m.timeLanes.breath = vb.breath;
            m.lungs.an = true;
            for (const Channel& k : loop.channels)
                for (const LoopClip& c : k.clips)
                    if (c.pattern == m.name)
                        for (const int e : lungsInClip(loop, m, c, a))
                        {
                            if (e == 0) ++muted;
                            if (e > 0) ++emptyEnd;
                        }
        }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        out << "| " << file << " | " << gaps << " | " << phrases << " | " << without << " | " << emptyEnd << " | " << muted << " | " << s
            << " |\n";
    }
    // die Staerke e des Kerns an der Stufe der Tafel (Iowa / TU, `make_ganze_stuecke.py` STUFEN_*) und der Fluss dort gegen
    // den Fluss bei pp / mf / ff des Gesetzes
    out << "\n| Instrument | Taste | Dynamik | Stufe dB | e des Kerns | Fluss ueber e l/s | Fluss ueber den Pegel (FS1 a) l/s | Fluss der "
           "Dynamik l/s |\n|---|---|---|---|---|---|---|---|\n";
    const struct
    {
        const char* name;
        int pianoKey;
        double pp, mf;
    } table[] = {{"trumpet", 58, -22.7, -8.9}, {"trumpet", 66, -26.1, -10.2}, {"trumpet", 74, -23.0, -9.0}, {"trumpet", 82, -15.3, -6.0},
                 {"trombone", 46, -21.8, -8.7}, {"trombone", 58, -24.3, -9.2}, {"trombone", 65, -21.1, -8.4}};
    for (const auto& z : table)
    {
        const Instrument i = brassFromFile(z.name);
        const brass::BrassPerformance s = brass::performanceFrom(i.layers.front().coreValues);
        const core_models::FlowLaw g = brass::coreType().flowLawFrom(i.layers.front().coreValues);
        const std::pair<const char*, double> dyn[] = {{"pp", z.pp}, {"mf", z.mf}, {"ff", 0.0}};
        for (std::size_t k = 0; k < 3; ++k)
        {
            const int velocityLevel = static_cast<int>(std::lround(dyn[k].second));
            const double e = brass::levelAt(s, z.pianoKey, velocityLevel).strength;
            out << "| " << z.name << " | " << z.pianoKey << " | " << dyn[k].first << " | " << velocityLevel << " | " << e << " | "
                << brass::flowLs(s, z.pianoKey, e) << " | " << g(z.pianoKey, velocityLevel, 1.0, 1.0) << " | "
                << brass::flowLs(s, z.pianoKey, 0.5 * static_cast<double>(k)) << " |\n";
        }
    }
    std::ofstream f(target.toStdString());
    REQUIRE(f.good());
    f << out.str();
    MESSAGE(out.str());
}

TEST_CASE("Loop brass 34m-10f-5: Spread — a fixed offset on lip per occurrence; two channels differ; off is bit for bit (ST1 a)")
{
    // die Auskunft traegt das Gesetz des Kerns aus den Werten der Datei und die Linie `lip`
    for (const std::string& name : bundled())
    {
        CAPTURE(name);
        const Instrument i = brassFromFile(name);
        const InstrumentInfo a = infoOf(i);
        REQUIRE(a.spread.has_value());
        CHECK(a.spread->line == QStringLiteral("lip"));
        const core_models::SpreadLaw target = brass::coreType().spreadLawFrom(i.layers.front().coreValues);
        REQUIRE(target);
        for (const core_models::PlayableKey& t : corePlayableKeys(i)) CHECK((*a.spread->law)(t.note) == target(t.note));
    }
    CHECK_FALSE(infoOf(Instrument{}).spread.has_value());

    // der Versatz: normalverteilt mit der Standardabweichung, auf 0,1 Cent; ohne Streuung 0; dieselbe Stelle, derselbe Wert
    {
        double sum = 0.0, squares = 0.0;
        constexpr int kDraws = 20000;
        for (int k = 0; k < kDraws; ++k)
        {
            const double c = intonationImClip(10.0, seedBase(1 + k % 50, k / 50), k % 7, static_cast<std::size_t>(k % 13));
            CHECK(std::abs(c * 10.0 - std::round(c * 10.0)) < 1e-9);
            sum += c;
            squares += c * c;
        }
        const double mean = sum / kDraws;
        const double sd = std::sqrt(squares / kDraws - mean * mean);
        MESSAGE("intonationImClip at SD 10: mean " << mean << " Cent, SD " << sd << " Cent");
        CHECK(std::abs(mean) < 0.3);
        CHECK(sd == doctest::Approx(10.0).epsilon(0.03));
        CHECK(intonationImClip(0.0, seedBase(3, 0), 0, 0) == 0.0);
        CHECK(intonationImClip(8.0, seedBase(3, 0), 1, 2) == intonationImClip(8.0, seedBase(3, 0), 1, 2));
    }

    // zwei Kanaele mit demselben Muster der Trompete
    const Instrument trumpet = brassFromFile("trumpet");
    const InstrumentInfo a = infoOf(trumpet);
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Zwei");
    m.bars = 1;
    m.instrument = QStringLiteral("trumpet");
    m.notes = {Note{0, 4, 58}, Note{4, 4, 66}, Note{8, 4, 72}, Note{12, 4, 78}};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("A"), true, {{m.name, 0, 2}}}, {QStringLiteral("B"), true, {{m.name, 0, 2}}}};
    loop.channels[0].id = 1;
    loop.channels[1].id = 2;
    loop.sanitize();
    const auto tones = [&](const Loop& l, std::size_t k) {
        const LoopClip& clip = l.channels[k].clips[0];
        const Pattern& mu = l.pattern[0];
        const std::uint32_t reason = seedBaseOf(l.channels[k], clip);
        std::vector<ToneSpec> out;
        for (int r = 0; r < clip.repeats; ++r)
            for (std::size_t i = 0; i < mu.notes.size(); ++i)
                out.push_back(toneInClip(l, mu, clip.repeats, r, i, a, {}, clip.startBar, reason));
        return out;
    };
    const auto lip = [](const ToneSpec& t) -> std::optional<double> {
        for (const CoreLaneValue& w : t.coreTracks)
            if (w.name == QStringLiteral("lip")) return w.value;
        return std::nullopt;
    };
    // aus: kein Versatz — die Toene wie ohne das Feld
    const std::vector<ToneSpec> fromA = tones(loop, 0);
    for (const ToneSpec& t : fromA) CHECK_FALSE(lip(t).has_value());

    Loop an = loop;
    an.pattern[0].spread = true;
    an.sanitize();
    // *Spread* meldet „je Vorkommen“ selbst (das Blech plant ohnehin je Vorkommen wegen seines Zufalls, SA1 a)
    InstrumentInfo withoutRandom = a;
    withoutRandom.randomPerOccurrence = false;
    CHECK_FALSE(playsPerOccurrence(loop.pattern[0], withoutRandom));
    CHECK(playsPerOccurrence(an.pattern[0], withoutRandom));
    const std::vector<ToneSpec> anA = tones(an, 0);
    const std::vector<ToneSpec> anB = tones(an, 1);
    REQUIRE(anA.size() == 8);
    REQUIRE(anB.size() == 8);
    int different = 0;
    for (std::size_t i = 0; i < anA.size(); ++i)
    {
        CAPTURE(i);
        const std::size_t note = i % 4;
        const double sd = (*a.spread->law)(an.pattern[0].notes[note].height);
        const int round = static_cast<int>(i / 4);
        const double expectedA = intonationImClip(sd, seedBaseOf(an.channels[0], an.channels[0].clips[0]), round, note);
        const double expectedB = intonationImClip(sd, seedBaseOf(an.channels[1], an.channels[1].clips[0]), round, note);
        CHECK(lip(anA[i]).value_or(0.0) == expectedA);
        CHECK(lip(anB[i]).value_or(0.0) == expectedB);
        if (expectedA != expectedB) ++different;
        // nur die Lippe aendert sich: ohne Versatz waeren die Toene gleich
        ToneSpec without = anA[i];
        std::erase_if(without.coreTracks, [](const CoreLaneValue& w) { return w.name == QStringLiteral("lip"); });
        CHECK(without == fromA[i]);
        // im Namen: der Versatz ist Teil des Klangs
        if (expectedA != 0.0) CHECK(toneSound(anA[i]).contains(QStringLiteral(":klip=")));
    }
    CHECK(different >= 7);
    // die zweite Wiederholung zieht anders als die erste
    CHECK(lip(anA[0]) != lip(anA[4]));

    // mit Punkten auf lip: der Versatz kommt dazu, ueber die ganze Dauer
    Loop withLine = an;
    withLine.pattern[0].timeLanes.lines = {LineLane{QStringLiteral("lip"), {{0.0, -30.0}, {16.0, 20.0}}}};
    withLine.sanitize();
    Loop withLineOff = withLine;
    withLineOff.pattern[0].spread = false;
    const std::vector<ToneSpec> lineOn = tones(withLine, 0);
    const std::vector<ToneSpec> lineOff = tones(withLineOff, 0);
    for (std::size_t i = 0; i < lineOn.size(); ++i)
    {
        CAPTURE(i);
        const double offset = lip(anA[i]).value_or(0.0);
        const auto contour = [](const ToneSpec& t) {
            for (const SwitchContour& v : t.switchContour)
                if (v.name == QStringLiteral("lip")) return v.points;
            return std::vector<SwitchPoint>{};
        };
        const std::vector<SwitchPoint> pa = contour(lineOn[i]);
        const std::vector<SwitchPoint> po = contour(lineOff[i]);
        REQUIRE(pa.size() == po.size());
        REQUIRE_FALSE(pa.empty());
        for (std::size_t p = 0; p < pa.size(); ++p)
        {
            CHECK(pa[p].ms == po[p].ms);
            CHECK(pa[p].value == doctest::Approx(po[p].value + offset).epsilon(1e-12).scale(1.0));
        }
    }

    // die Datei: `spread` steht immer da und kommt zurueck
    {
        const QJsonObject json = alsJson(an);
        const QJsonObject pattern = json.value(QStringLiteral("patterns")).toArray().first().toObject();
        CHECK(pattern.value(QStringLiteral("spread")).toBool());
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.pattern.front().spread);
        const QJsonObject without = alsJson(loop).value(QStringLiteral("patterns")).toArray().first().toObject();
        CHECK(without.contains(QStringLiteral("spread")));
        CHECK_FALSE(without.value(QStringLiteral("spread")).toBool());
        QJsonObject old = json;
        QJsonArray patterns2 = old.value(QStringLiteral("patterns")).toArray();
        QJsonObject m0 = patterns2.first().toObject();
        m0.remove(QStringLiteral("spread"));
        patterns2[0] = m0;
        old[QStringLiteral("patterns")] = patterns2;
        Loop withoutField;
        REQUIRE(fromJson(old, withoutField));
        CHECK_FALSE(withoutField.pattern.front().spread);
    }

    // die Planung ueber die Auskunft: beide Kanaele spielen, ihre Klaenge unterscheiden sich
    const InstrumentLookup from = [&](const QString&) { return a; };
    const QStringList names = an.soundNames(from);
    std::size_t withLip = 0;
    for (const QString& n : names) withLip += n.contains(QStringLiteral(":klip=")) ? 1 : 0;
    CHECK(withLip >= 14);
}

TEST_CASE("Loop brass 34m-10f-5 measurement case: offset on lip against the played pitch; two channels (LUMIVIZ_STREUUNG_MESSUNG=<datei.md>)")
{
    // Messfall, ohne Variable nur eine Meldung. Teil A: je Instrument und Taste der Kern allein (ohne Saat, 3 s gehalten, mf
    // = Stufe −9 dB und ff = 0), die Linie lip fest auf 0, +SD, −SD (SD nach dem Teilton, `streuungCent`); gemessen der
    // Grundton am Ende (`grundtonAmEnde`). Teil B: zwei Kanaele mit demselben Muster der Trompete (acht Noten zu 1 s, mf) ueber
    // Planung und Rechenkern, jeder allein gerechnet, mit und ohne *Spread*; je Note der Grundton in 0,56–0,9 s.
    const QString target = qEnvironmentVariable("LUMIVIZ_STREUUNG_MESSUNG");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_STREUUNG_MESSUNG not set — no measurement");
        return;
    }
    const auto cent = [](double a, double b) { return 1200.0 * std::log2(a / b); };
    // die Tonhoehe nahe am Ziel (`tonhoeheNahe`, ST1-2 a): `grundtonAmEnde` sprang im ersten Lauf S282 an tiefen Toenen auf
    // Oktaven und Obertoene
    const auto toneNear = [](const std::vector<double>& x, double target, double durationS) { return lumi::measure::pitchNear(x, target, durationS); };
    std::ostringstream md;
    md.setf(std::ios::fixed);
    md.precision(1);
    md << "# Messfall 34m-10f-5: Streuung der Intonation (ST1 a, ST1-1 a, ST1-2 a)\n\n"
          "> **Sitzung:** LumiViz S282, 2026-12-17 (Anlass: der Teilplan 34m-10f-5, dann der Entscheid ST1-2)  \n"
          "> **Rechenweg:** `LumiViz.IntegrationTests` (Release-clang), Fall „Loop Blech 34m-10f-5 Messfall“ mit\n"
          "> `LUMIVIZ_STREUUNG_MESSUNG=<datei.md>`; die Instrumente aus `asset/loop/instruments`, die Tonhoehe mit `tonhoeheNahe`\n"
          "> (`InstrumentMeasure/BlechMessung`). Die Datei schreibt der Fall bei jedem Lauf neu.\n\n";
    md << "## A. Versatz auf *lip* gegen die gespielte Tonhoehe (Kern allein, ohne Saat)\n\n";
    md << "| Instrument | Taste | Teilton | SD (Cent) | Staerke | Ton bei 0 (Cent zum Ziel) | +SD | −SD | Anteil (+SD − −SD) / 2 SD "
          "| gespielte SD wie gebaut | noetige SD auf lip | Anteil auf pitch | gespielte SD auf pitch | SD auf lip nach ST1-2 a "
          "| gespielte SD nach ST1-2 a |\n";
    md << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const std::string& name : bundled())
    {
        const Instrument inst = brassFromFile(name);
        const brass::BrassPerformance s = brass::performanceFrom(inst.layers.front().coreValues);
        const auto longLength = static_cast<std::int64_t>(3.0 * kRate);
        std::vector<double> shares, played, needed, pitchShares, playedPitch, playedA, ratioA;
        int k = 0;
        for (const core_models::PlayableKey& t : corePlayableKeys(inst))
        {
            if (k++ % 3 != 0 && t.note != s.noteMax) continue;
            const double sd = brass::spreadCent(s, t.note);
            for (const auto& [strength, velocityLevel] : {std::pair<const char*, int>{"mf", -9}, {"ff", 0}})
            {
                const auto rootNote = [&](double lip, std::string_view laneName = brass::kLaneLip) {
                    core_models::ToneJob a = core_models::singleNote(t.note, brass::targetToneHz(s, t.note), velocityLevel, longLength, longLength, kRate);
                    if (lip != 0.0) a.lanes = {core_models::Lane{std::string(laneName), {{0, lip}}}};
                    brass::BrassInner inner;
                    std::vector<float> tone;
                    brass::computeBrassTone(s, brass::strokeFrom(a, s), tone, longLength, &inner);
                    return toneNear(inner.sum, brass::targetToneHz(s, t.note), 1.0);
                };
                const double f0 = rootNote(0.0), fp = rootNote(sd), fm = rootNote(-sd);
                md << "| " << name << " | " << t.note << " | " << brass::partialAt(s, t.note) << " | " << sd << " | " << strength << " | ";
                if (f0 <= 0.0 || fp <= 0.0 || fm <= 0.0)
                {
                    md << "kein Ton | | | | | | | | | |\n";
                    continue;
                }
                const double z = brass::targetToneHz(s, t.note);
                const double share = (cent(fp, z) - cent(fm, z)) / (2.0 * sd);
                shares.push_back(share);
                played.push_back(share * sd);
                needed.push_back(share > 1e-3 ? sd / share : 1e9);
                // Option b: derselbe Versatz auf pitch (Lippe und Zug)
                const double gp = rootNote(sd, core_models::lane::kPitch), gm = rootNote(-sd, core_models::lane::kPitch);
                const double sharePitch = gp > 0.0 && gm > 0.0 ? (cent(gp, z) - cent(gm, z)) / (2.0 * sd) : 0.0;
                pitchShares.push_back(sharePitch);
                playedPitch.push_back(sharePitch * sd);
                // ST1-2 a: mit dem gestimmten Anteil — die SD auf lip ist streuungAufLippe; gemessen, was bei ±dieser SD gespielt
                // ankommt (nicht hochgerechnet: der Kern ist an manchen Tasten nicht linear)
                const double onLip = brass::spreadOnLip(s, t.note);
                const double ap = rootNote(onLip), am = rootNote(-onLip);
                const double withShare = ap > 0.0 && am > 0.0 ? 0.5 * (cent(ap, z) - cent(am, z)) : 0.0;
                playedA.push_back(withShare);
                ratioA.push_back(withShare / sd);
                md << cent(f0, z) << " | " << cent(fp, f0) << " | " << cent(fm, f0) << " | ";
                md.precision(2);
                md << share << " | " << share * sd << " | " << (share > 1e-3 ? sd / share : 1e9) << " | " << sharePitch << " | "
                   << sharePitch * sd << " | " << brass::spreadOnLip(s, t.note) << " | " << withShare << " |\n";
                md.precision(1);
            }
        }
        std::sort(shares.begin(), shares.end());
        std::sort(needed.begin(), needed.end());
        if (!shares.empty())
        {
            const auto oversampling = static_cast<long>(std::count_if(needed.begin(), needed.end(), [](double v) { return v > 50.0; }));
            double q = 0.0, qp = 0.0;
            for (const double g : played) q += g * g;
            for (const double g : playedPitch) qp += g * g;
            std::sort(pitchShares.begin(), pitchShares.end());
            md.precision(2);
            md << "| **" << name << "** | | | | | | | | Median " << shares[shares.size() / 2] << ", kleinster " << shares.front()
               << ", groesster " << shares.back() << " | RMS " << std::sqrt(q / static_cast<double>(played.size())) << " | groesste "
               << needed.back() << ", ueber 50 Cent: " << oversampling << " of " << needed.size() << " | Median "
               << pitchShares[pitchShares.size() / 2] << ", kleinster " << pitchShares.front() << ", groesster " << pitchShares.back()
               << " | RMS " << std::sqrt(qp / static_cast<double>(playedPitch.size())) << " | | ";
            std::sort(ratioA.begin(), ratioA.end());
            const auto matches = std::count_if(ratioA.begin(), ratioA.end(), [](double v) { return v > 0.8 && v < 1.25; });
            md << "gespielt / Ziel: Median " << ratioA[ratioA.size() / 2] << ", kleinster " << ratioA.front()
               << ", groesster " << ratioA.back() << ", in 0,8 … 1,25: " << matches << " of " << ratioA.size() << " |\n";
            md.precision(1);
        }
    }
    md << "\nGespielte SD (Option „Lippe wie gebaut“) = Anteil × SD; noetige SD auf *lip* (Option „auf den gespielten Ton "
          "gestimmt“) = SD / Anteil; Option „auf *pitch*“ (Lippe und Zug): derselbe Versatz auf die Spur Pitch, gespielte SD = "
          "Anteil auf pitch × SD.\n";

    md << "\n## B. Zwei Kanaele mit demselben Muster der Trompete (Planung und Rechenkern)\n\n";
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Zwei");
    m.bars = 2;
    m.instrument = QStringLiteral("trumpet");
    const int keys[8] = {58, 62, 66, 70, 74, 78, 65, 72};
    for (int i = 0; i < 8; ++i) m.notes.push_back(Note{i * 4, 4, keys[i], 0.5754});
    const auto channel = [&](bool spread, int id) {
        Loop loop;
        loop.bpm = 60.0;
        loop.stepsPerBeat = 4;
        loop.pattern = {m};
        loop.pattern[0].spread = spread;
        loop.channels = {{QStringLiteral("K"), true, {{m.name, 0, 1}}}};
        loop.channels[0].id = id;
        loop.sanitize();
        const Procedure procedure = plane(loop, kRate, instrumentInfo());
        const Sounds sounds = looptest::soundsWithoutEngine(procedure);
        std::vector<float> out(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
        compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), out.data());
        std::vector<double> hz;
        for (int i = 0; i < 8; ++i)
        {
            const auto from = static_cast<std::size_t>((i + 0.2) * kRate), to = static_cast<std::size_t>((i + 0.9) * kRate);
            std::vector<double> x;
            for (std::size_t f = from; f < to && 2 * f < out.size(); ++f) x.push_back(out[2 * f]);
            hz.push_back(toneNear(x, 440.0 * std::exp2((keys[i] - 69) / 12.0), 0.5));
        }
        return hz;
    };
    const auto sdOf = [](const std::vector<double>& d) {
        double s = 0.0, q = 0.0;
        for (const double x : d) s += x, q += x * x;
        const double n = static_cast<double>(d.size());
        return std::sqrt(std::max(0.0, q / n - (s / n) * (s / n)));
    };
    md << "| Note | Taste | ohne *Spread* K2 − K1 (Cent) | mit *Spread* K2 − K1 (Cent) | geplant lip K2 − K1 (Cent) |\n|---|---|---|---|---|\n";
    const std::vector<double> without1 = channel(false, 1), without2 = channel(false, 2), with1 = channel(true, 1), with2 = channel(true, 2);
    const InstrumentInfo a = infoOf(brassFromFile("trumpet"));
    std::vector<double> dWithout, dWith;
    for (int i = 0; i < 8; ++i)
    {
        const double sd = (*a.spread->law)(keys[i]);
        const double planned = intonationImClip(sd, seedBase(2, 0), 0, static_cast<std::size_t>(i)) -
                               intonationImClip(sd, seedBase(1, 0), 0, static_cast<std::size_t>(i));
        const bool all = without1[i] > 0 && without2[i] > 0 && with1[i] > 0 && with2[i] > 0;
        md << "| " << i + 1 << " | " << keys[i] << " | ";
        if (!all)
        {
            md << "kein Ton | | " << planned << " |\n";
            continue;
        }
        dWithout.push_back(cent(without2[i], without1[i]));
        dWith.push_back(cent(with2[i], with1[i]));
        md << dWithout.back() << " | " << dWith.back() << " | " << planned << " |\n";
    }
    md.precision(2);
    md << "\nSD des Abstands K2 − K1 ueber die Noten: ohne *Spread* " << sdOf(dWithout) << " Cent, mit *Spread* " << sdOf(dWith)
       << " Cent.\n";
    std::ofstream f(target.toStdString());
    REQUIRE(f.good());
    f << md.str();
    MESSAGE(md.str());
    REQUIRE(dWith.size() >= 6);
    CHECK(sdOf(dWith) > 2.0 * sdOf(dWithout));  // zwei Kanaele mit demselben Muster messbar verschieden
}

TEST_CASE("Loop brass 34m-10g-3 measurement case: tones of the pieces that flip off their key (LUMIVIZ_KIPPER_MESSUNG=<datei.md>)")
{
    // Werkzeug (S293): je Stueck des Blechs jeder geplante Ton (mit Streuung, Schwankung, Spuren) allein gerechnet; gekippt ist er,
    // wenn sein Grundton ueber 40–100 % der Dauer mehr als 60 Cent neben der Taste liegt. Spur Pitch, Bend und Noten unter
    // 120 ms zaehlen nicht. Seit S297 (34m-10h-5) auch die gebundenen: eine Kette wird als ein Ton gerechnet, jede ihrer Noten
    // an ihrem Abschnitt gemessen (nicht die vor einem Slide, die schon gleitet). LUMIVIZ_KIPPER_NUR=<teil des Namens>.
    const QString target = qEnvironmentVariable("LUMIVIZ_KIPPER_MESSUNG");
    if (target.isEmpty())
    {
        MESSAGE("LUMIVIZ_KIPPER_MESSUNG not set — no measurement");
        return;
    }
    const QString only = qEnvironmentVariable("LUMIVIZ_KIPPER_NUR");
    std::ostringstream md;
    md << "# Messfall 34m-10g-3: Toene, die von ihrer Taste kippen\n\n| Stueck | Instrument | Noten | gemessen | davon gebunden | gekippt | welche (Taste: Cent, lip) "
          "|\n|---|---|---|---|---|---|---|\n";
    for (const char* piece : {"alphorn_breath_demo", "brass_demo", "full/kuehreihen_appenzeller_demo", "full/guilmant_morceau_op88_demo",
                               "full/arban_fantaisie_brillante_demo"})
    {
        if (!only.isEmpty() && !QLatin1String(piece).contains(only)) continue;
        Loop loop;
        REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(piece)), loop));
        const Procedure procedure = plane(loop, 48000, instrumentInfo());
        for (const std::string& n : bundled())
        {
            const Instrument inst = brassFromFile(n);
            const brass::BrassPerformance performance = brass::performanceFrom(inst.layers[0].coreValues);
            std::vector<ToneSpec> tones;
            for (const QString& name : procedure.soundNames)
            {
                ToneSpec t;
                if (parseTone(name, t) && t.instrument == inst.name) tones.push_back(t);
            }
            if (tones.empty()) continue;
            // je Ton seine Noten: eine, in einer Kette jede ab ihrem Wechsel
            struct Section
            {
                int fromMs = 0, toMs = 0, height = 60;
                bool slurred = false, glides = false;
                double cent = 1e9;
            };
            std::vector<std::vector<Section>> sections(tones.size());
            std::size_t notes = 0;
            for (std::size_t i = 0; i < tones.size(); ++i)
            {
                sections[i].push_back({0, tones[i].durationMs, tones[i].height});
                for (const ToneChange& w : tones[i].contour)
                {
                    sections[i].back().toMs = w.ms;
                    sections[i].back().glides = w.glides;
                    sections[i].push_back({w.ms, tones[i].durationMs, w.height, true});
                }
                notes += sections[i].size();
            }
            lumi::core_models::parallelJe(tones.size(), [&](std::size_t i) {
                const ToneSpec& t = tones[i];
                if (!t.bend.empty() || !t.pitch.empty()) return;
                const auto measurable = [](const Section& a) { return !a.glides && a.toMs - a.fromMs >= 120; };
                if (std::none_of(sections[i].begin(), sections[i].end(), measurable)) return;
                const std::vector<float> d = renderTone(inst, t, 48000).data;
                for (Section& a : sections[i])
                {
                    if (!measurable(a)) continue;
                    const auto from = static_cast<std::size_t>(a.fromMs) * 48;
                    const auto to = std::min(d.size() / 2, static_cast<std::size_t>(a.toMs) * 48);
                    if (to <= from) continue;
                    std::vector<double> x;
                    for (std::size_t f = from + 2 * (to - from) / 5; f < to; ++f) x.push_back(d[2 * f]);
                    const double target = brass::targetToneHz(performance, a.height);
                    const double hz = lumi::measure::pitchNear(x, target, static_cast<double>(x.size()) / 48000.0);
                    if (hz > 0.0) a.cent = 1200.0 * std::log2(hz / target);
                }
            });
            std::size_t measured = 0, slurred = 0, flipped = 0;
            std::ostringstream who;
            for (std::size_t i = 0; i < tones.size(); ++i)
            for (const Section& a : sections[i])
            {
                if (a.cent > 1e8) continue;
                ++measured;
                if (a.slurred) ++slurred;
                if (std::abs(a.cent) <= 60.0) continue;
                ++flipped;
                double lip = 0.0;
                for (const SwitchContour& s : tones[i].switchContour)
                    if (s.name == QString::fromUtf8(brass::kLaneLip.data(), static_cast<qsizetype>(brass::kLaneLip.size())) && !s.points.empty())
                        lip = s.points.front().value;
                for (const CoreLaneValue& s : tones[i].coreTracks)
                    if (s.name == QString::fromUtf8(brass::kLaneLip.data(), static_cast<qsizetype>(brass::kLaneLip.size()))) lip = s.value;
                who << " " << a.height << (a.slurred ? " (gebunden)" : "") << ": " << std::lround(a.cent) << ", " << std::lround(lip) << ";";
            }
            md << "| " << piece << " | " << n << " | " << notes << " | " << measured << " | " << slurred << " | " << flipped << " |" << who.str() << " |\n";
            MESSAGE(std::string(piece) << " " << n << ": " << flipped << " of " << measured << " notes (" << slurred << " slurred) flipped:" << who.str());
        }
    }
    std::ofstream f(target.toStdString());
    REQUIRE(f.good());
    f << md.str();
}

TEST_CASE("Loop brass 34m-10f-7 SB1-1 a: a push on the line breath above 1 drains the lungs faster")
{
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    const Pattern* m = loop.findPattern(name);
    REQUIRE(m != nullptr);
    REQUIRE(m->lungs.an);
    const InstrumentInfo a = instrumentInfo()(m->instrument);
    REQUIRE(a.flow);
    const LoopClip clip(name, 0, 1);
    const auto consumed = [&](double breath) {
        Pattern x = *m;
        x.timeLanes.lines = {LineLane{QStringLiteral("breath"), {{0.0, breath}}}};
        const std::vector<LungsState> st = lungsStatesInClip(loop, x, clip, a);
        REQUIRE_FALSE(st.empty());
        return st.front().previous - st.front().after;  // die erste Note
    };
    const double one = consumed(1.0);
    const double shear = consumed(1.5);
    MESSAGE("first note: " << one << " l with breath 1, " << shear << " l with breath 1.5");
    CHECK(shear > one);
    // die App klemmt die Linie nach dem Bereich des Kerns (0 … 2): 3 zehrt wie 2
    CHECK(consumed(3.0) == doctest::Approx(consumed(2.0)));
}

TEST_CASE("Loop brass 34m-10f-8 EA1 a: breath marks with amount; the filling as a ramp over the duration; file as triples")
{
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    const Pattern* m = loop.findPattern(name);
    REQUIRE(m != nullptr);
    REQUIRE(m->lungs.an);
    REQUIRE(m->timeLanes.breath.size() >= 1);  // bis S295 zwei; mit der Expression nach XB1 a genuegt eines
    for (const BreathMark& a : m->timeLanes.breath) CHECK(a.amount == 1.0);  // die Datei atmet ganz
    const InstrumentInfo a = instrumentInfo()(m->instrument);
    REQUIRE(a.flow);
    const LoopClip clip = loop.channels.front().clips.front();  // mit seiner Expression: ohne sie ist der Vorrat am Zeichen leer
    REQUIRE(clip.pattern == name);
    const double full = m->lungs.airSupplyL;
    const std::vector<LungsState> whole = lungsStatesInClip(loop, *m, clip, a);
    REQUIRE(whole.size() == m->notes.size());

    // mit 100 % fuellt jedes Zeichen ganz (wie Fassung 22); die Rampe liegt vor dem Anschlag, hoechstens so lang wie der Atem,
    // nicht vor dem Ende der Note davor; eine Luecke ohne Zeichen springt am Anschlag
    int ramps = 0;
    for (std::size_t k = 1; k < whole.size(); ++k)
    {
        const LungsState& s = whole[k];
        CAPTURE(k);
        CHECK(s.inhaleFromMs <= s.inhaleToMs);
        CHECK(s.inhaleToMs <= s.onsetMs + 1e-9);
        if (!s.inhaled) continue;
        CHECK(s.previous == full);
        if (s.inhaleToMs > s.inhaleFromMs)
        {
            ++ramps;
            CHECK(s.inhaleToMs - s.inhaleFromMs <= 1000.0 * kBreathDurationMaxS);
            CHECK(s.inhaleFromMs >= whole[k - 1].onsetMs + whole[k - 1].endMs - 1e-6);
        }
        else
            CHECK((s.inhaleToMs == s.onsetMs || s.inhaleToMs < s.onsetMs));
    }
    MESSAGE("Ramps at breath marks in Alphorn 1: " << ramps);
    CHECK(ramps >= 1);

    // mit 40 %: an jedem Zeichen der Vorrat davor plus 40 % des vollen, hoechstens voll
    Pattern half = *m;
    for (BreathMark& z : half.timeLanes.breath) z.amount = 0.4;
    const std::vector<LungsState> part = lungsStatesInClip(loop, half, clip, a);
    REQUIRE(part.size() == whole.size());
    int checked = 0;
    for (std::size_t k = 1; k < part.size(); ++k)
    {
        if (!part[k].inhaled || part[k].inhaleToMs <= part[k].inhaleFromMs || part[k - 1].after <= 0.0) continue;
        CAPTURE(k);
        CHECK(part[k].previous == doctest::Approx(std::min(full, part[k - 1].after + 0.4 * full)).epsilon(1e-12));
        ++checked;
    }
    CHECK(checked >= 1);
    double less = 0.0;
    for (std::size_t k = 0; k < part.size(); ++k) less += whole[k].previous - part[k].previous;
    CHECK(less > 0.0);

    // die Datei: ein Tripel [Schritt, Dauer, Menge]; ein Paar (Fassung 22) atmet ganz; Grenzen beim Richten
    TimeLanes z;
    z.breath = {{4.0, 0.3, 0.4}};
    const QJsonObject o = timeLanesToJson(z);
    REQUIRE(o.value(QStringLiteral("breaths")).toArray().size() == 1);
    CHECK(o.value(QStringLiteral("breaths")).toArray()[0].toArray().size() == 3);
    CHECK(timeLanesFromJson(o).breath == z.breath);
    QJsonObject pair;
    QJsonArray pairs;  // verschachtelt mit append: QJsonArray{QJsonArray{…}} liest MSVC als Kopie
    pairs.append(QJsonArray{8.0, 0.5});
    pair[QStringLiteral("breaths")] = pairs;
    REQUIRE(timeLanesFromJson(pair).breath.size() == 1);
    CHECK(timeLanesFromJson(pair).breath[0].amount == 1.0);
    std::vector<BreathMark> raw = {{2.0, 0.3, 0.0}, {6.0, 0.3, 3.0}};
    sanitizeBreath(raw, 16.0);
    REQUIRE(raw.size() == 2);
    CHECK(raw[0].amount == kBreathAmountMin);
    CHECK(raw[1].amount == 1.0);
}

TEST_CASE("Loop brass 34m-10f-6b: the lane Breath marks in the instrument editor after the sketch AZ1-S a — through the editor "
          "(LUMIVIZ_EDITOR_BREATH_MARKS_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    // eigene Zeichen: die der Datei setzt "Breathe from notes" seit 34m-10h-3 anders (nicht in eine Bindung)
    for (Pattern& x : loop.pattern)
        if (x.name == name) x.timeLanes.breath = {{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}};
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 130 * NoteGrid::kStepWidth, 700);
    const auto breath = [&]() -> const std::vector<BreathMark>& { return loop.findPattern(name)->timeLanes.breath; };
    const auto mouse = [&](QEvent::Type art, QPoint place, Qt::MouseButtons pressed) {
        const Qt::MouseButton button = art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
        QMouseEvent e(art, QPointF(place), QPointF(grid->mapToGlobal(place)), button, pressed, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &e);
    };

    // die Spur steht zwischen Tab und Noten, nur weil das Alphorn atmet
    REQUIRE(grid->breathes());
    CHECK(grid->breathHeight() == NoteGrid::kBreathHeight);
    CHECK(grid->gridTop() == grid->breathTop() + NoteGrid::kBreathHeight);
    REQUIRE(breath() == std::vector<BreathMark>{{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    const int y = grid->breathTop() + NoteGrid::kBreathHeight / 2;
    CHECK(grid->breathMarkAt(QPoint(grid->xOfPosition(28.0) + 2, y)) == 0);
    CHECK(grid->breathMarkAt(QPoint(grid->xOfPosition(28.0) + 2, grid->gridTop() + 3)) == -1);
    CHECK(grid->laneGesture(QPoint(grid->xOfPosition(28.0), y)).startsWith(QStringLiteral("Drag: move the breath mark")));

    // der gekuerzte Teil: eine Note, die bis in den Atem vor 28 klingt, endet um 0,3 s davor (66 bpm, 4 Schritte je Schlag)
    const Pattern& m = *loop.findPattern(name);
    const double breathSteps = 0.3 * 66.0 / 60.0 * 4.0;
    int shortened = 0;
    for (int i = 0; i < static_cast<int>(m.notes.size()); ++i)
    {
        const Note& n = m.notes[static_cast<std::size_t>(i)];
        const double end = noteStart(n) + noteDuration(n);
        const double withBreath = grid->breathEndOf(i);
        CHECK(withBreath <= end);
        if (withBreath < end - 1e-9)
        {
            ++shortened;
            // es endet vor einem der Zeichen um die Dauer des Atems (oder am Ende des Durchlaufs vor dem Zeichen bei 0)
            const bool fits = std::any_of(breath().begin(), breath().end(), [&](const BreathMark& a) {
                return std::abs(withBreath - (a.position - breathSteps)) < 1e-6;
            });
            CHECK(fits);
        }
    }
    MESSAGE("shortened notes in Alphorn 1: " << shortened);
    CHECK(shortened >= 1);

    // Klick an einer freien Stelle: ein Zeichen mit 0,3 s; Ziehen verschiebt es; je ein Schritt
    const QPoint free(grid->xOfPosition(40.0) + 1, y);
    mouse(QEvent::MouseButtonPress, free, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, free, Qt::NoButton);
    REQUIRE(reported == QStringList{QStringLiteral("Add breath mark")});
    CHECK(breath() == std::vector<BreathMark>{{28.0, 0.3}, {40.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    mouse(QEvent::MouseButtonPress, free, Qt::LeftButton);
    mouse(QEvent::MouseMove, QPoint(grid->xOfPosition(44.0) + 1, y), Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(44.0) + 1, y), Qt::NoButton);
    REQUIRE(reported.size() == 2);
    CHECK(reported.back() == QStringLiteral("Move breath mark"));
    CHECK(breath()[1].position == 44.0);
    // greifen ohne ziehen aendert nichts; auf ein anderes Zeichen zieht man nicht
    mouse(QEvent::MouseButtonPress, QPoint(grid->xOfPosition(44.0), y), Qt::LeftButton);
    mouse(QEvent::MouseMove, QPoint(grid->xOfPosition(64.0), y), Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, QPoint(grid->xOfPosition(64.0), y), Qt::NoButton);
    CHECK(reported.size() == 2);

    // Doppelklick: Dauer und Menge (34m-10f-8, EA1 a) in einem Dialog, ein Schritt
    QString title;
    lumi::ui::setDialogObserverForTests([&](QDialog& d) {
        auto* duration = d.findChild<QDoubleSpinBox*>(QStringLiteral("breathDuration"));
        auto* amount = d.findChild<QSpinBox*>(QStringLiteral("breathAmount"));
        REQUIRE(duration != nullptr);
        REQUIRE(amount != nullptr);
        title = d.windowTitle();
        CHECK(duration->value() == doctest::Approx(0.3));
        CHECK(amount->value() == 100);
        CHECK(amount->minimum() == 5);
        duration->setValue(0.5);
        amount->setValue(40);
        return static_cast<int>(QDialog::Accepted);
    });
    mouse(QEvent::MouseButtonDblClick, QPoint(grid->xOfPosition(44.0), y), Qt::LeftButton);
    lumi::ui::setDialogObserverForTests({});
    CHECK(title == QStringLiteral("Breath mark"));
    REQUIRE(reported.size() == 3);
    CHECK(reported.back() == QStringLiteral("Breath mark 0.5 s, 40 %"));
    CHECK(breath()[1].duration == doctest::Approx(0.5));
    CHECK(breath()[1].amount == doctest::Approx(0.4));
    // nur die Dauer: die Menge bleibt
    CHECK(grid->setBreathDuration(1, 0.6));
    CHECK(breath()[1].amount == doctest::Approx(0.4));
    CHECK(reported.back() == QStringLiteral("Breath mark 0.6 s, 40 %"));
    CHECK_FALSE(grid->setBreathMark(1, 0.6, 0.4));
    REQUIRE(reported.size() == 4);

    // Rechtsklick loescht; an einer freien Stelle der Spur geschieht nichts
    const QPoint onSign(grid->xOfPosition(44.0), y);
    QContextMenuEvent right(QContextMenuEvent::Mouse, onSign, grid->mapToGlobal(onSign));
    QCoreApplication::sendEvent(grid, &right);
    REQUIRE(reported.size() == 5);
    CHECK(reported.back() == QStringLiteral("Delete breath mark"));
    CHECK(breath() == std::vector<BreathMark>{{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    const QPoint empty(grid->xOfPosition(50.0), y);
    QContextMenuEvent rightClickEmpty(QContextMenuEvent::Mouse, empty, grid->mapToGlobal(empty));
    QCoreApplication::sendEvent(grid, &rightClickEmpty);
    CHECK(reported.size() == 5);

    // ein Instrument, das nicht atmet: keine Spur, die Noten beginnen direkt unter den Tab-Linien
    Loop piano;
    Pattern k;
    k.art = PatternKind::Instrument;
    k.name = QStringLiteral("Piano");
    k.bars = 1;
    k.instrument = QStringLiteral("grand_piano");
    k.notes = {Note{0, 4, 60}};
    piano.pattern = {k};
    piano.channels = {{k.name, true, {{k.name, 0, 1}}}};
    piano.sanitize();
    InstrumentEditor withoutBreath;
    REQUIRE(withoutBreath.showState(piano, k.name));
    CHECK_FALSE(withoutBreath.grid()->breathes());
    CHECK(withoutBreath.grid()->gridTop() == withoutBreath.grid()->breathTop());

    if (const char* image = std::getenv("LUMIVIZ_EDITOR_BREATH_MARKS_BILD"))
    {
        InstrumentEditor shown;
        REQUIRE(shown.showState(loop, name));
        shown.waitForBreath();
        shown.resize(1300, 760);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.show();  // erst gezeigt hat das Raster seine Groesse, dann sitzt der Ausschnitt
        QCoreApplication::processEvents();
        shown.grid()->showPitch(64);
        shown.grid()->setScroll(16 * NoteGrid::kStepWidth, shown.grid()->rollY());
        CHECK(shown.grab().save(QString::fromLocal8Bit(image)));
        MESSAGE("Image: " << image);
    }
}

TEST_CASE("Loop brass 34m-10f-6c: the lane Lungs in the instrument editor after the sketch AZ1-S a — through the editor "
          "(LUMIVIZ_EDITOR_LUNGS_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // die Alphorn-Demo mit Lunge an, aber ohne Atemzeichen: zwei Stellen mit leerem Vorrat (6a)
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    NoteGrid* grid = editor.grid();
    grid->resize(NoteGrid::kKeyboardWidth + 130 * NoteGrid::kStepWidth, 760);

    // Lungs aus: die Spur steht da, ausgegraut, ohne Staende
    CHECK(grid->lungsHeight() == NoteGrid::kLungsHeight);
    CHECK(grid->loudnessTop() == grid->lungsTop() - NoteGrid::kLoudnessHeight);
    CHECK_FALSE(grid->lungsDisplay().an);
    CHECK(grid->airSupplyAt(10.0) < 0.0);

    // Lungs an: nach dem Faden je Note ein Stand; der Vorrat beginnt voll und sinkt
    editor.lungsCheckBox()->click();
    editor.waitForBreath();
    const Pattern& m = *loop.findPattern(name);
    const NoteGrid::LungsDisplay& a = grid->lungsDisplay();
    REQUIRE(a.an);
    REQUIRE(a.states.size() == m.notes.size());
    REQUIRE(a.ends.size() == m.notes.size());
    CHECK(grid->airSupplyAt(0.0) == doctest::Approx(4.0));
    CHECK(grid->airSupplyAt(4.0) < 4.0);
    // zwei Noten werden leer (wie die Summe sagt), sie sind rot und enden frueher
    int empty = 0;
    for (int i = 0; i < static_cast<int>(m.notes.size()); ++i)
    {
        const Note& n = m.notes[static_cast<std::size_t>(i)];
        if (!grid->lungsEmptyAt(i))
        {
            CHECK(grid->lungsEndOf(i) == doctest::Approx(noteStart(n) + noteDuration(n)));
            continue;
        }
        ++empty;
        CHECK(grid->lungsEndOf(i) < noteStart(n) + noteDuration(n));
        CHECK(grid->airSupplyAt(grid->lungsEndOf(i)) == doctest::Approx(0.0).epsilon(0.02));
    }
    CHECK(empty == 2);
    CHECK(editor.breathSum()->text().endsWith(QStringLiteral("· 2 empty")));

    // Breathe from notes…: danach wird nichts mehr leer, und an jedem Atemzeichen fuellt sich der Vorrat wieder
    REQUIRE(editor.breatheFromNotes());
    editor.waitForBreath();
    REQUIRE(grid->lungsDisplay().states.size() == m.notes.size());
    for (int i = 0; i < static_cast<int>(loop.findPattern(name)->notes.size()); ++i) CHECK_FALSE(grid->lungsEmptyAt(i));
    for (const BreathMark& z : loop.findPattern(name)->timeLanes.breath)
        CHECK(grid->airSupplyAt(z.position + 0.01) > grid->airSupplyAt(z.position - 0.5));

    // Lungs aus: wieder ausgegraut
    editor.lungsCheckBox()->click();
    CHECK_FALSE(grid->lungsDisplay().an);
    CHECK_FALSE(grid->lungsEmptyAt(0));

    if (const char* image = std::getenv("LUMIVIZ_EDITOR_LUNGS_BILD"))
    {
        Loop without;
        REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), without));
        const_cast<Pattern*>(without.findPattern(name))->lungs.an = true;
        InstrumentEditor shown;
        REQUIRE(shown.showState(without, name));
        shown.resize(1300, 820);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.show();
        QCoreApplication::processEvents();
        shown.waitForBreath();
        QCoreApplication::processEvents();  // die Summe hat neuen Text: das Layout zieht nach
        shown.grid()->showPitch(66);
        shown.grid()->setScroll(16 * NoteGrid::kStepWidth, shown.grid()->rollY());
        CHECK(shown.grab().save(QString::fromLocal8Bit(image)));
        MESSAGE("Image: " << image);
    }
}

namespace
{
// S283 (A1 a, A2 a): die Fassungen „mit Atmung und Lippe“ zweier Blech-Loops — je Muster eines Instruments, das atmet:
// Vorrat 4 l (der Massstab der Dynamik bleibt der des Stuecks, FS1-1 a), *Breathe from notes* (AZ2 a, AZ3 a), *Lungs* an,
// *Spread* an (ST1-2 a). Die Linien *breath* und *lip* bleiben leer, die Expression am Clip bleibt.
struct BreathDemo
{
    const char* templateValue;  // relativ zu asset/loop/modelled_instruments, ohne .lvloop
    const char* target;
    const char* title;
    double loudness;  // Lautstaerke des Loops (LV1 a); < 0 = die der Vorlage
};
// Seit 6E-1 a (S284) atmet der Kuehreihen selbst (Fall 34m-10f-6e); die eigene Fassung mit Atmung entfaellt.
constexpr BreathDemo kBreathDemos[] = {
    {"alphorn_demo", "alphorn_breath_demo", "Alphorn demo (breath and lip)", -1.0},
};

struct BreathDemoReport
{
    int pattern = 0, atGaps = 0, inPhrases = 0, withoutRemedy = 0, notes = 0, endingEmpty = 0, muted = 0;
};

Loop breathDemoFrom(const BreathDemo& d, BreathDemoReport& b)
{
    Loop loop;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.templateValue)), loop));
    if (d.title != nullptr) loop.tags.title = QString::fromUtf8(d.title);  // ohne Titel der des Stuecks (6e)
    if (d.loudness >= 0.0) loop.loudness = d.loudness;
    const InstrumentLookup from = instrumentInfo();
    for (Pattern& m : loop.pattern)
    {
        if (m.art != PatternKind::Instrument) continue;
        const InstrumentInfo a = from(m.instrument);
        if (!a.flow) continue;
        ++b.pattern;
        m.lungs.airSupplyL = 4.0;
        const BreathPrefill vb = breathFromNotes(loop, m.name, a);
        b.atGaps += vb.atGaps;
        b.inPhrases += vb.inPhrases;
        b.withoutRemedy += vb.withoutRemedy;
        m.timeLanes.breath = vb.breath;
        m.lungs.an = true;
        m.spread = true;
        for (const Channel& k : loop.channels)
            for (const LoopClip& c : k.clips)
                if (c.pattern == m.name)
                    for (const int e : lungsInClip(loop, m, c, a))
                    {
                        ++b.notes;
                        if (e == 0) ++b.muted;
                        if (e > 0) ++b.endingEmpty;
                    }
    }
    return loop;
}
}  // namespace

TEST_CASE("Loop brass 34m-10f-6e: the whole pieces of the brass breathe — every file as its writer "
          "(LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN=1)")
{
    // S284 (6E-1 a, 6E-2 a): nach `make_ganze_stuecke.py` setzt dieser Schritt an jedem Muster eines Instruments, das atmet,
    // *Breathe from notes* mit 4 l, *Lungs* an und *Spread* an (wie A1 a); Titel und Lautstaerke bleiben die des
    // Python-Schreibers. Er ist ein Fixpunkt: auf die mitgelieferte Datei angewandt aendert er nichts — laeuft der
    // Python-Schreiber neu, fehlen die Zeichen, und dieser Fall wird rot, bis der Schritt wieder gelaufen ist.
    const bool write = qEnvironmentVariableIsSet("LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN");
    constexpr BreathDemo kPieces[] = {
        {"full/arban_fantaisie_brillante_demo", "full/arban_fantaisie_brillante_demo", nullptr, -1.0},
        {"full/guilmant_morceau_op88_demo", "full/guilmant_morceau_op88_demo", nullptr, -1.0},
        {"full/kuehreihen_appenzeller_demo", "full/kuehreihen_appenzeller_demo", nullptr, -1.0},
    };
    for (const BreathDemo& d : kPieces)
    {
        const std::string target = d.target;
        CAPTURE(target);
        BreathDemoReport b;
        const Loop fresh = breathDemoFrom(d, b);
        CHECK(b.muted == 0);
        CHECK(b.withoutRemedy == 0);
        const QString filePath = QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.target));
        if (write)
            REQUIRE(saveLoop(fresh, filePath));
        else
        {
            Loop throughText;
            REQUIRE(fromJson(QJsonDocument::fromJson(loopFileText(alsJson(fresh))).object(), throughText));
            Loop delivered;
            REQUIRE(loadLoop(filePath, delivered));
            CHECK_MESSAGE(alsJson(throughText) == alsJson(delivered),
                          "after make_whole_pieces.py write again with LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN=1");
            for (const Pattern& m : delivered.pattern)
                if (m.art == PatternKind::Instrument && instrumentInfo()(m.instrument).flow)
                {
                    CHECK(m.lungs.an);
                    CHECK(m.spread);
                    CHECK_FALSE(m.timeLanes.breath.empty());
                }
        }
        double largestL = 0.0;
        int phrases = 0;
        const InstrumentLookup from = instrumentInfo();
        for (const Pattern& m : fresh.pattern)
        {
            const InstrumentInfo a = from(m.instrument);
            if (m.art != PatternKind::Instrument || !a.flow) continue;
            for (const Channel& k : fresh.channels)
                for (const LoopClip& c : k.clips)
                    if (c.pattern == m.name)
                    {
                        double since = 0.0;
                        for (const LungsState& s : lungsStatesInClip(fresh, m, c, a))
                        {
                            if (s.inhaled)
                            {
                                ++phrases;
                                since = 0.0;
                            }
                            since += s.previous - s.after;
                            largestL = std::max(largestL, since);
                        }
                    }
        }
        MESSAGE(std::string(d.templateValue) << ": " << b.pattern << " patterns, marks at gaps " << b.atGaps << ", in phrases " << b.inPhrases
                          << ", without remedy " << b.withoutRemedy << "; " << b.notes << " notes, ending empty " << b.endingEmpty << ", silent "
                          << b.muted << "; " << phrases << " times breathing in, largest phrase " << largestL << " l");
        CHECK(b.pattern > 0);
    }
}

// Der Kuehreihen mit Atmung als eigene Datei entfaellt mit 6E-1 a (S284): das Stueck selbst atmet.

TEST_CASE("Loop brass S283 breath demos: alphorn_breath_demo as its writer "
          "(LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN=1)")
{
    const bool write = qEnvironmentVariableIsSet("LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN");
    for (const BreathDemo& d : kBreathDemos)
    {
        const std::string target = d.target;
        CAPTURE(target);
        BreathDemoReport b;
        const Loop fresh = breathDemoFrom(d, b);
        MESSAGE(target << ": " << b.pattern << " patterns, marks at gaps " << b.atGaps << ", in phrases " << b.inPhrases
                       << ", without remedy " << b.withoutRemedy << "; " << b.notes << " notes, ending empty " << b.endingEmpty
                       << ", silent " << b.muted);
        CHECK(b.pattern > 0);
        CHECK(b.muted == 0);
        const QString filePath = QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.target));
        if (write)
        {
            REQUIRE(saveLoop(fresh, filePath));
            continue;
        }
        // die Datei ist die Ausgabe des Schreibers (FA1 a): einmal durch den Text, dann gegen die mitgelieferte
        Loop throughText;
        REQUIRE(fromJson(QJsonDocument::fromJson(loopFileText(alsJson(fresh))).object(), throughText));
        Loop delivered;
        REQUIRE(loadLoop(filePath, delivered));
        CHECK_MESSAGE(alsJson(throughText) == alsJson(delivered), "write again with LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN=1");
    }
}

// --- 34m-10h-3 (S295): gebundene geblasene Noten in der App ---------------------------------------------------------------

namespace
{

/// Ein Loop mit einem Muster von `takte` Takten (4/4, vier Schritte je Schlag, 120 bpm: 125 ms je Schritt) und einem Clip.
Loop slurLoop(const QString& instrument, std::vector<Note> notes, int bars = 2)
{
    Loop loop;
    loop.bpm = 120.0;
    loop.stepsPerBeat = 4;
    Pattern m;
    m.art = PatternKind::Instrument;
    m.name = QStringLiteral("Notes");
    m.bars = bars;
    m.instrument = instrument;
    m.notes = std::move(notes);
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
    loop.sanitize();
    return loop;
}

Note slurredNote(int step, int length, int height, int bits, double loudness = 1.0)
{
    Note n{step, length, height, loudness};
    n.articulations = bits;
    return n;
}

/// Die Toene eines Vorkommens wie `plane` und `Loop::klangNamen`.
std::vector<ToneSpec> tonesOf(const Loop& loop, std::size_t note, const InstrumentInfo& a, int round = 0)
{
    const Pattern& m = loop.pattern.front();
    const LoopClip& c = loop.channels.front().clips.front();
    return tonesInClip(loop, m, c.repeats, round, note, a, {}, c.startBar, seedBaseOf(loop.channels.front(), c), lungsInClip(loop, m, c, a),
                       slursInPattern(loop, m, a));
}

}  // namespace

TEST_CASE("Loop brass 34m-10h-3: which notes slur — voice; rest; breath mark; Fall; silent keys (BH1 a)")
{
    const InstrumentInfo a = infoOf(theTrombone());
    CHECK(a.slurs);
    CHECK_FALSE(a.ownLayers);
    CHECK(a.soundingKeys.size() == 35);
    const auto slurs = [&](const Loop& l) { return slursInPattern(l, l.pattern.front(), a); };
    // ohne Bindung leer; je Art eine Bindung an die vorige
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, Note{4, 4, 60}})).empty());
    for (const int bit : {kLegato, kSlide, kSoft})
        CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, slurredNote(4, 4, 60, bit)})) == std::vector<int>{-1, 0});
    // Growl oder Fall allein binden nicht
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, slurredNote(4, 4, 60, kGrowl | kFall)})).empty());
    // eine Pause von einem Schritt bindet nicht, ein gekuerztes Ende schon (N1 a); die erste Note hat keine vorige
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 3, 58}, slurredNote(4, 4, 60, kLegato)})).empty());
    Loop shortened = slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, slurredNote(4, 4, 60, kLegato)});
    shortened.pattern.front().notes[0].endOffset = -0.4;
    CHECK(slurs(shortened) == std::vector<int>{-1, 0});
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {slurredNote(0, 4, 58, kLegato)})).empty());
    // ein Atemzeichen dazwischen loest, eines danach nicht
    Loop breath = slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, slurredNote(4, 4, 60, kLegato), slurredNote(8, 4, 62, kLegato)});
    breath.pattern.front().timeLanes.breath = {BreathMark{4.0, 0.3}};
    CHECK(slurs(breath) == std::vector<int>{-1, -1, 1});
    // nach einem Fall und an einer stummen Taste (37) nicht
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {slurredNote(0, 4, 58, kFall), slurredNote(4, 4, 60, kLegato)})).empty());
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 4, 37}, slurredNote(4, 4, 41, kLegato)})).empty());
    // zwei Stimmen: jede fuer sich
    Loop voices = slurLoop(QStringLiteral("trombone"), {Note{0, 4, 46}, Note{0, 4, 58}, slurredNote(4, 4, 48, kLegato), slurredNote(4, 4, 60, kLegato)});
    {
        std::vector<Note>& n = voices.pattern.front().notes;
        n[0].voice = n[2].voice = 1;
        n[1].voice = n[3].voice = 2;
    }
    CHECK(slurs(voices) == std::vector<int>{-1, -1, 0, 1});
    // zwei Noten zugleich ohne Stimme: die naechste in der Tonhoehe, jede einmal
    CHECK(slurs(slurLoop(QStringLiteral("trombone"), {Note{0, 4, 46}, Note{0, 4, 58}, slurredNote(4, 4, 48, kLegato), slurredNote(4, 4, 60, kLegato)})) ==
          std::vector<int>{-1, -1, 0, 1});
    // ein Instrument, dessen Kern nicht bindet, bleibt wie es war
    InstrumentInfo without = a;
    without.slurs = false;
    const Loop l = slurLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, slurredNote(4, 4, 60, kLegato)});
    CHECK(slursInPattern(l, l.pattern.front(), without).empty());
    CHECK(tonesOf(l, 1, without).size() == 1);
}

TEST_CASE("Loop brass 34m-10h-3: the chain in the tone — contour; velocity level; Growl; name; file (version 24); planning like soundNames")
{
    const InstrumentInfo a = infoOf(theTrombone());
    Loop loop = slurLoop(QStringLiteral("trombone"),
                             {slurredNote(0, 4, 58, 0, 0.8), slurredNote(4, 4, 62, kLegato, 0.5), slurredNote(8, 2, 60, kSoft | kGrowl, 1.0),
                              slurredNote(10, 6, 58, kSlide | kFall, 0.7), slurredNote(16, 4, 65, 0)});
    const std::vector<ToneSpec> header = tonesOf(loop, 0, a);
    REQUIRE(header.size() == 1);
    const ToneSpec& k = header.front();
    CHECK(k.height == 58);
    CHECK(k.durationMs == 2000);  // bis zum Ende der letzten gebundenen Note
    CHECK(k.articulations == kFall);
    CHECK(k.part == TonePart::All);
    REQUIRE(k.contour.size() == 3);
    CHECK(k.contour[0] == ToneChange{500, 62, false, false, velocityLevelOfNote(loop.pattern.front().notes[1], true), false});
    CHECK(k.contour[1] == ToneChange{1000, 60, false, true, 0, true});
    CHECK(k.contour[2] == ToneChange{1250, 58, true, false, velocityLevelOfNote(loop.pattern.front().notes[3], true), false});
    for (const std::size_t i : {1u, 2u, 3u}) CHECK(tonesOf(loop, i, a).empty());  // sie klingen im Ton des Kopfes
    REQUIRE(tonesOf(loop, 4, a).size() == 1);
    CHECK(tonesOf(loop, 4, a).front().contour.empty());
    // der Name hin und zurueck
    const QString name = toneSound(k);
    CHECK(name.contains(QStringLiteral(":v500l62a-6,1000w60a0g,1250g58a-3")));
    ToneSpec back;
    REQUIRE(parseTone(name, back));
    CHECK(back == k);
    // die Datei behaelt Soft tongue
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    Loop loaded;
    REQUIRE(fromJson(json, loaded));
    loaded.sanitize();
    CHECK(loaded.pattern.front().notes == loop.pattern.front().notes);
    // die Planung nennt dieselben Klaenge wie der Loop, jeder wird angeschlagen
    const InstrumentLookup from = [&](const QString&) { return a; };
    const Procedure procedure = plane(loop, kRate, from);
    QStringList names = loop.soundNames(from);
    CHECK(names.size() == 2);
    std::size_t beats = 0;
    for (const Voice& s : procedure.voices) beats += s.strikes.size();
    CHECK(beats == 2);
    CHECK(names.contains(name));
    // eine Kette ueber 26 s setzt neu an
    std::vector<Note> longLength{Note{0, 64, 58}};
    for (int i = 1; i < 5; ++i) longLength.push_back(slurredNote(64 * i, 64, i % 2 == 0 ? 58 : 60, kLegato));
    const Loop longLoop = slurLoop(QStringLiteral("trombone"), longLength, 20);  // je Note 8 s
    REQUIRE(tonesOf(longLoop, 0, a).size() == 1);
    CHECK(tonesOf(longLoop, 0, a).front().durationMs == 24000);
    CHECK(tonesOf(longLoop, 2, a).empty());
    REQUIRE(tonesOf(longLoop, 3, a).size() == 1);
    CHECK(tonesOf(longLoop, 3, a).front().durationMs == 16000);
    // klingt neben dem Kern eine Schicht, die nicht folgt, spielt sie jede Note fuer sich
    InstrumentInfo mixed = a;
    mixed.ownLayers = true;
    const std::vector<ToneSpec> two = tonesOf(loop, 0, mixed);
    REQUIRE(two.size() == 2);
    CHECK(two[0].part == TonePart::Own);
    CHECK(two[0].durationMs == 500);
    CHECK(two[1].part == TonePart::Following);
    REQUIRE(tonesOf(loop, 1, mixed).size() == 1);
    CHECK(tonesOf(loop, 1, mixed).front().part == TonePart::Own);
}

TEST_CASE("Loop brass 34m-10h-3: the tone of the app with a chain equals the core sample by sample")
{
    const Instrument& p = theTrombone();
    const Layer& layer = p.layers.front();
    const InstrumentInfo a = infoOf(p);
    Loop loop = slurLoop(QStringLiteral("trombone"), {slurredNote(0, 4, 58, 0, 0.9), slurredNote(4, 4, 54, kLegato, 0.7), slurredNote(8, 4, 58, kSlide, 1.0),
                                                          slurredNote(12, 4, 62, kSoft, 0.8)});
    loop.pattern.front().timeLanes.lines = {LineLane{QStringLiteral("breath"), {{0.0, 1.0}, {14.0, 0.8}}}};
    loop.sanitize();
    const std::vector<ToneSpec> tones = tonesOf(loop, 0, a);
    REQUIRE(tones.size() == 1);
    ToneSpec tone = tones.front();
    const Sound sound = renderTone(p, tone, kRate);
    REQUIRE(sound.data.size() > 2 * 2 * static_cast<std::size_t>(kRate));
    // derselbe Auftrag von Hand
    core_models::ToneJob job;
    job.rate = kRate;
    job.seed = tone.seed;
    job.velocityLevel = tone.velocityLevel;
    const int notes[] = {58, 54, 58, 62};
    const core_models::Slur kinds[] = {core_models::Slur::New, core_models::Slur::Legato, core_models::Slur::Slide, core_models::Slur::Soft};
    for (int i = 0; i < 4; ++i)
    {
        core_models::ChainNote n;
        n.start = i * kRate / 2;
        n.end = (i + 1) * kRate / 2;
        n.note = notes[i];
        n.hz = toneHz(notes[i]);
        n.slur = kinds[i];
        if (i > 0) n.velocityLevel = velocityLevelOfNote(loop.pattern.front().notes[static_cast<std::size_t>(i)], true);
        job.notes.push_back(n);
    }
    REQUIRE(tone.switchContour.size() == 1);
    core_models::Lane breath{"breath", {}};
    for (const SwitchPoint& q : tone.switchContour.front().points) breath.points.push_back({std::llround(q.ms * static_cast<double>(kRate) / 1000.0), q.value});
    job.lanes = {breath};
    REQUIRE(core_models::checkJob(job).empty());
    const std::shared_ptr<const core_models::ToneCore> toneCore = toneCoreFor(layer);
    REQUIRE(toneCore);
    job.frames = static_cast<core_models::Frames>(sound.data.size() / 2);
    std::vector<float> mono;
    toneCore->compute(job, mono);
    // die Schicht nimmt ihren Pegel mal; sonst ist es derselbe Ton (ohne Anfang und Ende, wo die Huelle blendet)
    const std::size_t from = static_cast<std::size_t>(kRate) / 5, to = 2 * static_cast<std::size_t>(kRate) - 100;
    double cross = 0.0, square = 0.0, largest = 0.0, rest = 0.0;
    for (std::size_t i = from; i < to; ++i)
    {
        cross += static_cast<double>(sound.data[2 * i]) * mono[i];
        square += static_cast<double>(mono[i]) * mono[i];
    }
    const double factor = cross / square;
    for (std::size_t i = from; i < to; ++i)
    {
        largest = std::max(largest, std::abs(static_cast<double>(sound.data[2 * i])));
        rest = std::max(rest, std::abs(sound.data[2 * i] - factor * mono[i]));
    }
    MESSAGE("Factor of the layer " << factor << ", largest deviation " << rest / largest << " of the peak");
    CHECK(rest <= 1e-6 * largest);
    // gebunden klingt anders als einzeln gestossen
    ToneSpec alone = tone;
    alone.contour.clear();
    CHECK(renderTone(p, alone, kRate).data != sound.data);
}

TEST_CASE("Loop brass 34m-10h-3: lungs and breath marks and spread across the chain")
{
    const InstrumentInfo a = infoOf(theTrombone());
    REQUIRE(a.flow);
    // sechs Noten zu je einer Sekunde, alle gebunden; ein Vorrat, der in der vierten leer wird
    std::vector<Note> notes{slurredNote(0, 8, 58, 0)};
    for (int i = 1; i < 6; ++i) notes.push_back(slurredNote(8 * i, 8, i % 2 == 0 ? 58 : 60, kLegato));
    Loop loop = slurLoop(QStringLiteral("trombone"), notes, 4);
    Pattern& m = loop.pattern.front();
    m.lungs.an = true;
    const LoopClip& clip = loop.channels.front().clips.front();
    m.lungs.airSupplyL = kLungsMaxL;
    const std::vector<LungsState> full = lungsStatesInClip(loop, m, clip, a);
    REQUIRE(full.size() == 6);
    CHECK(full[0].inhaled);
    for (std::size_t i = 1; i < 6; ++i) CHECK_FALSE(full[i].inhaled);
    const double jeNote = full[0].previous - full[0].after;
    CHECK(jeNote > 0.0);
    m.lungs.airSupplyL = std::clamp(3.5 * jeNote, kLungsMinL, kLungsMaxL);
    const std::vector<int> ends = lungsInClip(loop, m, clip, a);
    std::size_t empty = 0;
    while (empty < ends.size() && ends[empty] < 0) ++empty;
    REQUIRE(empty < ends.size());
    REQUIRE(empty > 0);
    CHECK(ends[empty] > 0);
    for (std::size_t i = empty + 1; i < ends.size(); ++i) CHECK(ends[i] == 0);  // gebunden: kein Atem mehr
    const std::vector<ToneSpec> header = tonesOf(loop, 0, a);
    REQUIRE(header.size() == 1);
    CHECK(header.front().durationMs == static_cast<int>(empty) * 1000 + ends[empty]);
    CHECK(header.front().contour.size() == empty);
    // ein Atemzeichen vor der vierten teilt die Kette und fuellt den Vorrat
    m.timeLanes.breath = {BreathMark{24.0, 0.3}};
    REQUIRE(tonesOf(loop, 3, a).size() == 1);
    CHECK(tonesOf(loop, 0, a).front().contour.size() == 2);
    CHECK(tonesOf(loop, 0, a).front().durationMs == 2700);  // vor dem Atem endet der Ton
    CHECK(lungsStatesInClip(loop, m, clip, a)[3].inhaled);
    // eine Luecke unter einem Schritt ist keine Pause — auch im langsamen Tempo atmet dort niemand
    m.timeLanes.breath.clear();
    m.lungs.airSupplyL = kLungsMaxL;
    Loop slow = loop;
    slow.bpm = 30.0;  // 500 ms je Schritt
    slow.pattern.front().notes[0].endOffset = -0.9;
    CHECK_FALSE(lungsStatesInClip(slow, slow.pattern.front(), clip, a)[1].inhaled);
    CHECK(lungsStatesInClip(slow, slow.pattern.front(), clip, a)[0].durationMs == 4000.0);

    // Breathe from notes loest lieber keine Bindung: vier Paare, zwischen den Paaren eine neue Note
    std::vector<Note> pairs;
    for (int i = 0; i < 8; ++i) pairs.push_back(slurredNote(8 * i, 8, i % 2 == 0 ? 58 : 60, i % 2 == 0 ? 0 : kLegato));
    Loop phrases = slurLoop(QStringLiteral("trombone"), pairs, 4);
    phrases.pattern.front().lungs.airSupplyL = std::clamp(4.5 * jeNote, kLungsMinL, kLungsMaxL);
    const BreathPrefill breath = breathFromNotes(phrases, QStringLiteral("Notes"), a);
    CHECK_FALSE(breath.breath.empty());
    for (const BreathMark& z : breath.breath)
    {
        CAPTURE(z.position);
        CHECK(static_cast<int>(z.position) % 16 == 0);
    }

    // Spread: je Note der Kette ihr Versatz, als Stufen auf lip — dieselben Werte wie einzeln gespielt
    m.lungs.an = false;
    m.spread = true;
    REQUIRE(a.spread);
    const ToneSpec with = tonesOf(loop, 0, a).front();
    const auto lip = std::find_if(with.switchContour.begin(), with.switchContour.end(), [](const SwitchContour& v) { return v.name == QLatin1String("lip"); });
    REQUIRE(lip != with.switchContour.end());
    const std::uint32_t reason = seedBaseOf(loop.channels.front(), clip);
    for (std::size_t i = 0; i < 6; ++i)
    {
        const double target = intonationImClip((*a.spread->law)(m.notes[i].height), reason, 0, i);
        const int ms = static_cast<int>(i) * 1000;
        double actual = lip->points.front().value;
        for (const SwitchPoint& q : lip->points)
            if (q.ms <= ms) actual = q.value;
        CHECK(actual == doctest::Approx(target));
    }
    // ueber einer gezeichneten Linie kommt er dazu
    m.timeLanes.lines = {LineLane{QStringLiteral("lip"), {{0.0, 0.0}, {48.0, 60.0}}}};
    const ToneSpec oversampling = tonesOf(loop, 0, a).front();
    const auto line = std::find_if(oversampling.switchContour.begin(), oversampling.switchContour.end(), [](const SwitchContour& v) { return v.name == QLatin1String("lip"); });
    REQUIRE(line != oversampling.switchContour.end());
    double at3 = 0.0;
    for (const SwitchPoint& q : line->points)
        if (q.ms <= 3000) at3 = q.value;
    CHECK(at3 == doctest::Approx(30.0 + intonationImClip((*a.spread->law)(m.notes[3].height), reason, 0, 3)));
    // der Name traegt alles
    ToneSpec back;
    REQUIRE(parseTone(toneSound(oversampling), back));
    CHECK(toneSound(back) == toneSound(oversampling));
}

// --- S296: 34m-10h-4 (XB2 a) der Editor und der Creator, XB1 a die Expression im Ton -------------------------------------------

TEST_CASE("Loop brass 34m-10h-4: slurred notes in the instrument editor after the sketch XB2 a — through the editor (LUMIVIZ_EDITOR_BINDUNG_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // G4 A4 C5 | G4 G4 F4 | E4 B4 | nach einer Pause A4 — wie die Skizze
    Loop loop = slurLoop(QStringLiteral("trumpet"),
                             {Note{0, 4, 67}, Note{4, 4, 69}, Note{8, 4, 72}, Note{13, 3, 67}, Note{16, 3, 67}, Note{19, 3, 65}, Note{23, 4, 64}, Note{27, 3, 71},
                              Note{32, 4, 69}, Note{36, 4, 67}},
                             3);
    const QString name = loop.pattern.front().name;
    InstrumentEditor editor;
    QStringList reported;
    QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
        reported << was;
        loop = fresh;
        editor.setLoop(loop);
    });
    REQUIRE(editor.showState(loop, name));
    NoteGrid* grid = editor.grid();
    REQUIRE(grid->isSlurring());
    grid->resize(1300, 700);
    grid->showPitch(68);
    const auto kindOf = [&](int step) {
        for (const Note& n : loop.findPattern(name)->notes)
            if (n.step == step) return n.articulations;
        return -1;
    };
    const auto slotAt = [&](int step) {
        const std::vector<Note>& notes = grid->pattern().notes;
        for (std::size_t i = 0; i < notes.size(); ++i)
            if (notes[i].step == step) return static_cast<int>(i);
        return -1;
    };
    const auto mark = [&](std::vector<int> steps) {
        std::vector<NotePlace> markers;
        for (const int s : steps) markers.push_back({s, grid->pattern().notes[static_cast<std::size_t>(slotAt(s))].height});
        grid->mark(markers);
    };
    const auto rightClickOn = [&](int step) {
        const Note& n = grid->pattern().notes[static_cast<std::size_t>(slotAt(step))];
        const QPoint place(grid->xFromStep(n.step) + 4, grid->yOfPitch(n.height) + 4);
        QContextMenuEvent right(QContextMenuEvent::Mouse, place, grid->mapToGlobal(place));
        QCoreApplication::sendEvent(grid, &right);
    };
    const auto pianoKey = [&](int key) {
        QKeyEvent pressure(QEvent::KeyPress, key, Qt::NoModifier);
        QCoreApplication::sendEvent(grid, &pressure);
    };

    // das Menue: die Ueberschrift, vier Wahlen mit ihren Tasten (gestossen gilt), dann Fall, Doit, Growl; die Wahl Legato
    QStringList entries;
    mark({4, 8});
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions())
            if (a->isCheckable()) entries << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
        return menu.findChild<QAction*>(QStringLiteral("instrumentBind%1").arg(kLegato));
    });
    rightClickOn(4);
    CHECK(entries == QStringList{QStringLiteral("Tongued (not bound) [x]"), QStringLiteral("Legato"), QStringLiteral("Soft tongue"), QStringLiteral("Slide"),
                                   QStringLiteral("Fall"), QStringLiteral("Doit"), QStringLiteral("Growl")});
    CHECK(reported == QStringList{QStringLiteral("Legato on")});
    CHECK(kindOf(4) == kLegato);
    CHECK(kindOf(8) == kLegato);
    CHECK(grid->slurs().previous[static_cast<std::size_t>(slotAt(8))] == slotAt(4));

    // Soft tongue und Slide ueber das Menue; eines schliesst das andere aus, Tongued nimmt alle weg
    const auto select = [&](int step, int bit) {
        mark({step});
        lumi::ui::setMenuObserverForTests([bit](QMenu& menu) -> QAction* { return menu.findChild<QAction*>(QStringLiteral("instrumentBind%1").arg(bit)); });
        rightClickOn(step);
    };
    select(16, kSlide);
    CHECK(kindOf(16) == kSlide);
    select(16, kSoft);
    CHECK(kindOf(16) == kSoft);
    select(16, 0);
    CHECK(kindOf(16) == 0);
    CHECK(reported.back() == QStringLiteral("Tongued"));
    lumi::ui::setMenuObserverForTests({});

    // die Tasten: T an zwei Noten, S am Slide, L schaltet an und aus
    mark({16, 19});
    pianoKey(Qt::Key_T);
    CHECK(kindOf(16) == kSoft);
    CHECK(kindOf(19) == kSoft);
    CHECK(reported.back() == QStringLiteral("Soft tongue on"));
    mark({27});
    pianoKey(Qt::Key_S);
    CHECK(kindOf(27) == kSlide);
    mark({32});
    pianoKey(Qt::Key_L);
    CHECK(kindOf(32) == kLegato);
    pianoKey(Qt::Key_L);
    CHECK(kindOf(32) == 0);
    CHECK(reported.back() == QStringLiteral("Legato off"));
    pianoKey(Qt::Key_L);

    // was bindet und warum nicht: nach der Pause keine Bindung; Kuerzel und Tooltip
    const Slurs b = grid->slurs();
    CHECK(b.previous[static_cast<std::size_t>(slotAt(32))] == -1);
    CHECK(b.obstacle[static_cast<std::size_t>(slotAt(32))] == SlurObstacle::Pause);
    CHECK(b.obstacle[static_cast<std::size_t>(slotAt(27))] == SlurObstacle::Nothing);
    CHECK(grid->slurText(slotAt(32)) == QStringLiteral("Legato has no effect: there is a rest of 1 step or more before it — it starts with the tongue"));
    CHECK(grid->slurText(slotAt(8)) == QStringLiteral("Legato from A4: bound, without the tongue"));
    CHECK(grid->slurText(slotAt(0)).isEmpty());
    CHECK(NoteGrid::brassAbbreviation(kLegato, true).isEmpty());
    CHECK(NoteGrid::brassAbbreviation(kLegato, false) == QStringLiteral("L"));
    CHECK(NoteGrid::brassAbbreviation(kSoft | kGrowl, true) == QStringLiteral("ST Gr"));
    // Atemzeichen, Fall davor, stumme Tasten, erste Note
    {
        Pattern m = *loop.findPattern(name);
        const InstrumentInfo a = instrumentInfo()(QStringLiteral("trumpet"));
        const auto reason = [&](int step) {
            for (std::size_t i = 0; i < m.notes.size(); ++i)
                if (m.notes[i].step == step) return slursWithReason(loop, m, a).obstacle[i];
            return SlurObstacle::Nothing;
        };
        m.timeLanes.breath = {{8.0, 0.3, 1.0}};
        CHECK(reason(8) == SlurObstacle::Breath);
        m.timeLanes.breath.clear();
        for (Note& n : m.notes)
        {
            if (n.step == 0) n.articulations = kLegato;
            if (n.step == 4) n.articulations |= kFall;
            if (n.step == 16) n.height = 24;
        }
        CHECK(reason(0) == SlurObstacle::NoPrevious);
        CHECK(reason(8) == SlurObstacle::EndGesture);
        CHECK(reason(16) == SlurObstacle::Muted);
        CHECK(reason(19) == SlurObstacle::PreviousMuted);
    }
    // die Hinweiszeile steht da; an einem Klavier nicht, und dort schalten die Tasten nichts
    auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"));
    REQUIRE(hint != nullptr);
    CHECK_FALSE(hint->isHidden());
    Loop piano = slurLoop(QStringLiteral("grand_piano"), {Note{0, 4, 60}, Note{4, 4, 62}});
    InstrumentEditor other;
    REQUIRE(other.showState(piano, piano.pattern.front().name));
    CHECK_FALSE(other.grid()->isSlurring());
    CHECK(other.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->isHidden());
    other.grid()->markAll();
    CHECK_FALSE(other.grid()->toggleArticulation(kLegato));
    CHECK_FALSE(other.grid()->setSlurKind(kSlide));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_EDITOR_BINDUNG_BILD"); !target.isEmpty())
    {
        mark({36});
        (void)grid->toggleArticulation(kFall);
        mark({23});
        (void)grid->toggleArticulation(kGrowl);
        grid->mark({});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1400, 860);
        editor.show();
        grid->showPitch(68);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(target));
    }
}

TEST_CASE("Loop brass 34m-10h-4: the values of slurred notes in the Creator — controls; gray; Defaults; tone (LUMIVIZ_CREATOR_BINDUNG_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const char* all[] = {"softTongueDepth", "softTongueWidth", "slideLegatoTongue", "glissandoTime", "slideAcceleration", "valveTime"};
    const auto valueOf = [](const InstrumentCreator& c, const char* name) {
        return std::get<double>(*c.instrument().layers.front().coreValues.find(name));
    };
    for (const char* instrument : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(instrument);
        Instrument inst;
        REQUIRE(holeInstrument(QLatin1String(instrument), inst));
        InstrumentCreator creator;
        creator.openInstrument(inst);
        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        CHECK(view->groups().front() == QStringLiteral("Bound notes"));
        CHECK_FALSE(view->groupClosed(QStringLiteral("Bound notes")));
        CHECK(view->groupClosed(QStringLiteral("Lip")));
        const bool tension = std::string(instrument) == "trombone", valves = std::string(instrument) == "trumpet";
        for (const char* n : all)
        {
            CAPTURE(n);
            QSlider* control = view->sliderOf(QLatin1String(n));
            REQUIRE(control != nullptr);
            const std::string w = n;
            const bool isEffective = w == "valveTime" ? valves : w == "slideLegatoTongue" || w == "slideAcceleration" ? tension : true;
            CHECK(control->isEnabledTo(view) == isEffective);
        }
        CHECK(view->sliderOf(QStringLiteral("lipQ")) == nullptr);
        CHECK_FALSE(creator.changed());
        // ein Zug am Regler aendert den Wert der Schicht, der Regler bleibt derselbe (er wird nicht neu gebaut)
        QSlider* depth = view->sliderOf(QStringLiteral("softTongueDepth"));
        depth->setValue(800);
        CHECK(valueOf(creator, "softTongueDepth") == doctest::Approx(0.8));
        CHECK(creator.changed());
        CHECK(view->sliderOf(QStringLiteral("softTongueDepth")) == depth);
        CHECK(std::any_of(view->rows().begin(), view->rows().end(),
                          [](const QString& z) { return z == QStringLiteral("Bound notes / Soft tongue depth: 80 % [Set by you]"); }));
        view->sliderOf(QStringLiteral("glissandoTime"))->setValue(0);
        CHECK(valueOf(creator, "glissandoTime") == doctest::Approx(0.025));
        // der Ton: eine weich gestossene Bindung klingt mit dem tieferen Stoss anders, ein einzelner Ton Bit fuer Bit gleich; die
        // Stimmung veraltet nicht
        ToneSpec single = tone(instrument == std::string("alphorn") ? 54 : 58, 500);
        single.instrument = inst.name;
        ToneSpec slurred = single;
        slurred.contour.push_back(ToneChange{250, instrument == std::string("alphorn") ? 61 : 60, false, true});
        CHECK(renderTone(creator.instrument(), single, kRate).data == renderTone(inst, single, kRate).data);
        CHECK(renderTone(creator.instrument(), slurred, kRate).data != renderTone(inst, slurred, kRate).data);
        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_BINDUNG_BILD"); !target.isEmpty() && tension)
        {
            creator.setAttribute(Qt::WA_DontShowOnScreen);
            creator.resize(1500, 800);
            creator.show();
            QCoreApplication::processEvents();
            CHECK(creator.grab().save(target));
        }
        // Defaults: wieder die Werte des Kerns
        auto* defaults = creator.findChild<QPushButton*>(QStringLiteral("creatorCoreDefaults"));
        REQUIRE(defaults != nullptr);
        defaults->click();
        CHECK(creator.instrument().layers.front().coreValues == inst.layers.front().coreValues);
    }
}

TEST_CASE("Loop brass S296 XB1 a: the expression on brass and reed in the tone — planning; names; loudness e²; timbre; a piano keeps the level")
{
    const InstrumentLookup from = instrumentInfo();
    for (const char* instrument : {"trombone", "accordion"})
    {
        CAPTURE(instrument);
        Loop loop = slurLoop(QLatin1String(instrument), {Note{0, 14, 58}, Note{16, 14, 58}});
        Pattern& m = loop.pattern.front();
        m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {16.0, 1.0}, {16.0, 0.5}};
        loop.channels.front().clips.front().expression = {{0.0, 1.0}, {1.0, 1.0}, {2.0, 1.0}};
        loop.sanitize();
        const InstrumentInfo a = from(m.instrument);
        REQUIRE(expressionInTone(a));
        const Procedure procedure = plane(loop, kRate, from);
        CHECK(procedure.expressions.empty());  // kein Pegel mehr hinter dem Ton
        REQUIRE(procedure.soundNames.size() == 2);
        for (const Voice& s : procedure.voices) CHECK(s.sound >= 0);  // `klangNamen` und `plane` nennen dieselben Toene
        ToneSpec loudness, soft;
        REQUIRE(parseTone(procedure.soundNames[0], loudness));
        REQUIRE(parseTone(procedure.soundNames[1], soft));
        CHECK(loudness.patternExpression.empty());
        REQUIRE_FALSE(soft.patternExpression.empty());
        CHECK(soft.patternExpression.front().thousandths == 500);
        CHECK(soft.patternExpression.back().ms <= soft.durationMs);
        // Lautheit wie e² (−12 dB), die Klangfarbe dunkler
        const Sounds sounds = looptest::soundsWithoutEngine(procedure);
        const auto part = [&](const Sound& k) {
            return std::vector<float>(k.data.begin() + kRate, k.data.begin() + 3 * kRate);  // 0,5 … 1,5 s
        };
        REQUIRE(sounds[0]);
        REQUIRE(sounds[1]);
        const std::vector<float> x = part(*sounds[0]), y = part(*sounds[1]);
        const double difference = lumi::audio::measureLoudness(y, kRate).lufs - lumi::audio::measureLoudness(x, kRate).lufs;
        MESSAGE(std::string(instrument) << ": Expression 0.5 against 1 " << difference << " LU");
        CHECK(std::abs(difference + 12.04) < 1.5);
        // nicht nur leiser: auf gleichen Pegel gebracht ein anderer Ton
        double cross = 0.0, xx = 0.0, yy = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            cross += static_cast<double>(x[i]) * y[i];
            xx += static_cast<double>(x[i]) * x[i];
            yy += static_cast<double>(y[i]) * y[i];
        }
        CHECK(std::abs(cross) / std::sqrt(xx * yy) < 0.999);
        // nur die Kurve am Clip: auch dann je Vorkommen
        Loop clipOnly = loop;
        clipOnly.pattern.front().timeLanes.from(ControlLane::Expression).clear();
        clipOnly.channels.front().clips.front().expression = {{0.0, 1.0}, {2.0, 0.2}};
        clipOnly.sanitize();
        const Procedure b = plane(clipOnly, kRate, from);
        CHECK(b.expressions.empty());
        CHECK(b.soundNames.size() == 2);
        for (const Voice& s : b.voices) CHECK(s.sound >= 0);
        // eine Expression, die ueberall 1 ist, aendert nichts
        Loop one = clipOnly, without = clipOnly;
        one.channels.front().clips.front().expression = {{0.0, 1.0}};
        without.channels.front().clips.front().expression.clear();
        CHECK(plane(one, kRate, from).soundNames == plane(without, kRate, from).soundNames);
    }
    Loop piano = slurLoop(QStringLiteral("grand_piano"), {Note{0, 4, 60}});
    piano.pattern.front().timeLanes.from(ControlLane::Expression) = {{0.0, 0.5}};
    piano.sanitize();
    CHECK(plane(piano, kRate, from).expressions.size() == 1);
}
