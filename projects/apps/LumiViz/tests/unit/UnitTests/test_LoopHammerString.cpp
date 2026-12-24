/**
 ****************************************************************************************
 * @file   test_LoopHammerSaite.cpp
 * @brief  Loop, Stufe 31a: Modell und Datei der Hammer-Saite
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S145: HS1 a, HA1 a
 *         bis HA4 a; S146: HK1 a, HK2 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; ohne Dateien aus dem Repo bis auf einen Fall:
 * der Waechter ueber `asset/loop/instruments/grand_piano.lvinst` (31d-8, SP1 a) liest vom
 * Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 * `LUMIVIZ_GRAND_PIANO_SCHREIBEN=1` schreibt die Datei aus der Vorgabe neu (nach jeder neuen
 * Vorgabe in `baueVorgabe()`); danach `python asset/loop/instrument_katalog.py`.
 *
 * - Kurven ueber die Tastatur (HK1 a): Randwert, Abweichung je Taste, monoton kubisch
 *   ohne Ueberschwingen, die logarithmische Skala, Richten.
 * - Die Vorgaben: Hammer und Saiten nach Chabassier & Durufle RT-0425 (HT1 a, HT2 a), B nach
 *   Rigaud Gl. 5, der Chor.
 * - Die Datei: Fassung 21 (34d, IK2-4 a, FU1 a, FU2 a): `core` `hammerString`, `coreParams` nach der Tafel
 *   (jede Kurve mit `evidence` und `source`, `undampedFrom` in der Tafel), `body` an der Schicht, `keyboard`
 *   ohne `undampedFrom`; ein fehlender Wert oder ein unbekannter Kern macht die Datei unlesbar (IK2-11 a);
 *   Fassung 20 (`modal`) gilt nicht mehr als Fluegel; die Tastatur in ihren Grenzen.
 * - Die Anschlagstaerke (HK2 a): Stufen, Hammergeschwindigkeit, Rest, `:a<stufe>`.
 * - Die Hammer-Saite ist keine gegriffene Saite; seit 31b klingt sie (gemessen in
 *   test_LoopHammerTon.cpp).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Strike.hpp"
#include "GrandPianoLayer.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>

using namespace lumi::loop;
using namespace lumi::core_models::hammer;
using lumi::core_models::velocityRemainder;
using lumi::core_models::velocityLevelOf;
using lumi::core_models::kVelocityLevelMin;

namespace
{

lumi::core_models::Curve curve(std::initializer_list<lumi::core_models::NoteValue> points)
{
    lumi::core_models::Curve k;
    k.points.assign(points.begin(), points.end());
    return k;
}

/// Ein Instrument mit einer Kern-Schicht des Fluegels und einer Tastatur.
Instrument modelledGrand()
{
    Instrument instrument;
    instrument.title = QStringLiteral("Test grand");
    instrument.layers[0] = grandpianotest::grandPianoLayer();
    instrument.keyboard = Keyboard{};
    return instrument;
}

Instrument back(const Instrument& instrument)
{
    Instrument loaded;
    REQUIRE(fromJson(alsJson(instrument), loaded));
    return loaded;
}

/// Die erste Schicht einer Datei und ihr `coreParams`.
QJsonObject firstLayer(const QJsonObject& json)
{
    return json.value(QStringLiteral("layers")).toArray().first().toObject();
}

/// Die erste Schicht in der Datei ersetzen.
void setFirstLayer(QJsonObject& json, const QJsonObject& layer)
{
    QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
    layers[0] = layer;
    json[QStringLiteral("layers")] = layers;
}

/// Das mitgelieferte `grand_piano` (31d-8, SP1 a): die Vorgabe der Hammer-Saite mit dem Boden des
/// Steinway D und der Tastatur der Vorgabe — wie es das Programm schreibt.
Instrument grandPiano()
{
    Instrument instrument = modelledGrand();
    instrument.title = QStringLiteral("Grand Piano");
    instrument.keyboard->noises = KeyNoises::GrandPiano;  // S303 (GR2 a)
    instrument.layers[0] = grandpianotest::grandPianoLayer(defaultHammerString(), QStringLiteral("lib:steinway_d"));
    instrument.layers[0].name = QStringLiteral("Hammer string");
    // wie in der Datei bis Fassung 20 (`waveform` `string`); eine Kern-Schicht rechnet ueber `Tonkern`, die Schwingung
    // aendert daran nichts
    instrument.layers[0].oscillation = Oscillation::String;
    return instrument;
}

const QString kGrandPianoFile = QStringLiteral("asset/loop/instruments/grand_piano.lvinst");

}  // namespace

TEST_CASE("Loop hammer string 31d-8 grand_piano carries the default")
{
    // Werkzeug: die Datei aus der Vorgabe neu schreiben (Titel, Schicht, Kurven, Tastatur); Art, Genres,
    // Beschreibung und Pegel setzt danach `instrument_katalog.py` — sie aendern Kurven und Tastatur nicht
    const Instrument target = grandPiano();
    if (qEnvironmentVariableIntValue("LUMIVIZ_GRAND_PIANO_SCHREIBEN") == 1)
    {
        QFile out(kGrandPianoFile);
        REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate),
                        "asset/loop/instruments not found — start from the project root");
        REQUIRE(out.write(QJsonDocument(alsJson(target)).toJson(QJsonDocument::Indented)) > 0);
        MESSAGE("grand_piano.lvinst written — then python asset/loop/instrument_catalog.py");
    }

    QFile file(kGrandPianoFile);
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), "grand_piano.lvinst not found — start from the project root");
    Instrument actual;
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                    "grand_piano.lvinst not readable (version 21?) — LUMIVIZ_GRAND_PIANO_SCHREIBEN=1, then instrument_catalog.py");
    CHECK(actual.title == target.title);
    CHECK(actual.art == QStringLiteral("keys"));
    REQUIRE(actual.layers.size() == 1);
    REQUIRE(isCoreLayer(actual.layers[0]));
    CHECK(actual.layers[0].coreName == QStringLiteral("hammerString"));
    CHECK(actual.layers[0].bodyRef == QStringLiteral("lib:steinway_d"));
    CHECK_MESSAGE(grandpianotest::stringOf(actual.layers[0]) == grandpianotest::stringOf(target.layers[0]),
                  "grand_piano.lvinst is stale — LUMIVIZ_GRAND_PIANO_SCHREIBEN=1, then instrument_catalog.py");
    CHECK(grandpianotest::pedalsOf(actual.layers[0]) == grandpianotest::pedalsOf(target.layers[0]));
    CHECK_MESSAGE(actual.keyboard == target.keyboard, "keyboard missing or different — does instrument_catalog.complete enter `keyboard`?");
}

TEST_CASE("Loop hammer string 31a Curve")
{
    SUBCASE("edge value; deviation; without points")
    {
        const lumi::core_models::Curve k = curve({{40, 2.0}, {80, 4.0}});
        CHECK(valueAtNote(k, 21, lumi::core_models::Scale::Linear) == doctest::Approx(2.0));
        CHECK(valueAtNote(k, 108, lumi::core_models::Scale::Linear) == doctest::Approx(4.0));
        CHECK(valueAtNote(k, 60, lumi::core_models::Scale::Linear) == doctest::Approx(3.0));  // zwei Punkte: die Gerade
        lumi::core_models::Curve with = k;
        with.deviations = {{60, 9.0}};
        CHECK(valueAtNote(with, 60, lumi::core_models::Scale::Linear) == doctest::Approx(9.0));
        CHECK(valueAtNote(with, 61, lumi::core_models::Scale::Linear) == doctest::Approx(3.05));
        CHECK(valueAtNote(lumi::core_models::Curve{}, 60, lumi::core_models::Scale::Linear) == 0.0);
    }
    SUBCASE("monotone cubic: hits the points and does not overshoot")
    {
        // ein Sprung mit flachen Stuecken davor und danach — ein gewoehnlicher Spline
        // schwaenge hier ueber 1 und unter 0
        const lumi::core_models::Curve k = curve({{21, 0.0}, {40, 0.0}, {45, 1.0}, {108, 1.0}});
        for (const lumi::core_models::NoteValue& p : k.points) CHECK(valueAtNote(k, p.note, lumi::core_models::Scale::Linear) == doctest::Approx(p.value));
        double previous = -1.0;
        for (int t = 21; t <= 108; ++t)
        {
            const double w = valueAtNote(k, t, lumi::core_models::Scale::Linear);
            CHECK(w >= 0.0);
            CHECK(w <= 1.0);
            CHECK(w >= previous - 1e-12);  // steigt nur
            previous = w;
        }
        // glatt: zwischen 40 und 45 kein gerader Weg
        CHECK(valueAtNote(k, 41, lumi::core_models::Scale::Linear) < 0.2);
        CHECK(valueAtNote(k, 44, lumi::core_models::Scale::Linear) > 0.8);
    }
    SUBCASE("logarithmic: an exponential function exactly from a few points")
    {
        // eine Exponentialfunktion (wie Q0 bei Stulov) ist in ln eine Gerade — monoton kubisch gibt
        // sie genau wieder
        const auto exponential = [](int n) { return 183.0 * std::exp(0.045 * n); };
        const lumi::core_models::Curve k = curve({{21, exponential(1)}, {69, exponential(49)}, {108, exponential(88)}});
        for (int t = 21; t <= 108; t += 7)
            CHECK(valueAtNote(k, t, lumi::core_models::Scale::Logarithmic) == doctest::Approx(exponential(t - 20)).epsilon(1e-9));
        // in den Werten selbst dagegen laege sie dazwischen zu hoch (gemessen: gut 6 %)
        CHECK(valueAtNote(k, 45, lumi::core_models::Scale::Linear) > exponential(25) * 1.05);
    }
    SUBCASE("sanitize: sorted; once per key; limits; fallback")
    {
        lumi::core_models::Curve k = curve({{80, 5.0}, {10, 1.0}, {80, 7.0}, {60, std::nan("")}, {200, 50.0}});
        sanitizeCurve(k, 0.0, 10.0, curve({{21, 3.0}}), kKeyMin, kKeyMax);  // der Umfang des Fluegels, nicht MIDI
        REQUIRE(k.points.size() == 3);
        CHECK(k.points[0] == lumi::core_models::NoteValue{21, 1.0});
        CHECK(k.points[1] == lumi::core_models::NoteValue{80, 5.0});  // der erste an 80 bleibt
        CHECK(k.points[2] == lumi::core_models::NoteValue{108, 10.0});
        lumi::core_models::Curve empty;
        sanitizeCurve(empty, 0.0, 10.0, curve({{21, 3.0}}), kKeyMin, kKeyMax);
        CHECK(empty.points == std::vector<lumi::core_models::NoteValue>{{21, 3.0}});
    }
}

TEST_CASE("Loop hammer string 31a Defaults")
{
    // RT-0425 Gl. 2–4 gegen Anhang A (C1 = Taste 4, G6 = Taste 71, am Bild gelesen)
    CHECK(rtHammerMassG(4) == doctest::Approx(10.95).epsilon(1e-3));
    CHECK(rtHammerExponent(4) == doctest::Approx(2.310).epsilon(1e-3));
    CHECK(rtHammerStiffnessNm(4) == doctest::Approx(7.160e7).epsilon(2e-3));
    CHECK(rtHammerMassG(71) == doctest::Approx(6.77).epsilon(2e-3));
    CHECK(rtHammerExponent(71) == doctest::Approx(3.015).epsilon(1e-3));
    CHECK(rtHammerStiffnessNm(71) == doctest::Approx(2.585e11).epsilon(2e-3));
    // umgerechnet auf mm: K·u^p mit u = 1 mm
    CHECK(rtHammerStiffness(4) == doctest::Approx(rtHammerStiffnessNm(4) * std::pow(1e-3, rtHammerExponent(4))));
    // Rigaud Gl. 5: im Diskant traegt der Bassteg kaum noch etwas (bei C8 5·10⁻⁵ des Werts) —
    // e^(0,0926·108 − 13,64)
    CHECK(rigaudB(108, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(std::exp(0.0926 * 108 - 13.64)).epsilon(1e-4));
    // abgelesen aus Abb. 1: B(A0) ≈ 2,8·10⁻⁴, das Minimum um m = 40 bei ≈ 1,35·10⁻⁴
    CHECK(rigaudB(21, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(2.8e-4).epsilon(0.05));
    CHECK(rigaudB(41, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(1.35e-4).epsilon(0.05));

    // Stulov & Kartofelev 2009 Gl. 9 (HU3-1 c): an Taste 1 m 11,0 g, p 3,715, τ 2,70 µs; an Taste 88 m 5,33 g, p 5,02,
    // τ 1,66 µs. HS-3 a (S187), Kartofelev & Stulov 2014 Gl. 5 und 7: ε = 0,9894 + 0,000088 N (0,9895 … 0,9972 nach der
    // Arbeit), Q0 = 15 500·e^(0,059 N)·(1 − ε) — an Taste 1 173 N/mm^p, an 88 7960; Gegenprobe VITA 2010 an n = 70:
    // Q0 = 4270 N/mm^p im Dreiparametermodell (Befund S186 §5)
    CHECK(stulovHammerMassG(1) == doctest::Approx(11.0001));
    CHECK(stulovHammerExponent(88) == doctest::Approx(5.02));
    CHECK(stulovHammerHysteresis(1) == doctest::Approx(0.9895).epsilon(1e-4));
    CHECK(stulovHammerHysteresis(88) == doctest::Approx(0.9972).epsilon(1e-4));
    CHECK(stulovHammerStiffness(1) == doctest::Approx(172.8).epsilon(0.002));
    CHECK(stulovHammerStiffness(88) == doctest::Approx(7960.0).epsilon(0.002));
    CHECK(stulovHammerStiffness(70) == doctest::Approx(4270.0).epsilon(0.01));
    CHECK(stulovHammerRelaxationUs(88) == doctest::Approx(1.66).epsilon(0.01));
    const HammerString& v = defaultHammerString();
    for (const int key : {21, 27, 33, 39, 45, 51, 57, 63, 69, 75, 81, 87, 93, 99, 105, 108})
    {
        CHECK(valueAtNote(v.hammerMassG, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerMassG(key - 20)));
        CHECK(valueAtNote(v.hammerExponent, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerExponent(key - 20)));
        CHECK(valueAtNote(v.hammerStiffness, key, lumi::core_models::Scale::Logarithmic) == doctest::Approx(stulovHammerStiffness(key - 20)));
        CHECK(valueAtNote(v.hammerHysteresis, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerHysteresis(key - 20)));
        CHECK(valueAtNote(v.hammerRelaxationUs, key, lumi::core_models::Scale::Logarithmic) == doctest::Approx(stulovHammerRelaxationUs(key - 20)));
    }
    // zwischen den Stuetzpunkten: p genau (eine Gerade), Q0 genau (eine Gerade in ln), Masse, ε und τ nah (Parabeln), B nah
    for (int key = 21; key <= 108; ++key)
    {
        CHECK(valueAtNote(v.hammerMassG, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerMassG(key - 20)).epsilon(0.01));
        CHECK(valueAtNote(v.hammerExponent, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerExponent(key - 20)).epsilon(0.001));
        CHECK(valueAtNote(v.hammerStiffness, key, lumi::core_models::Scale::Logarithmic) == doctest::Approx(stulovHammerStiffness(key - 20)).epsilon(0.005));
        CHECK(valueAtNote(v.hammerHysteresis, key, lumi::core_models::Scale::Linear) == doctest::Approx(stulovHammerHysteresis(key - 20)).epsilon(0.01));
        CHECK(valueAtNote(v.hammerRelaxationUs, key, lumi::core_models::Scale::Logarithmic) == doctest::Approx(stulovHammerRelaxationUs(key - 20)).epsilon(0.02));
        CHECK(valueAtNote(v.inharmonicity, key, lumi::core_models::Scale::Logarithmic) ==
              doctest::Approx(rigaudB(key, kRigaudBassSlope, kRigaudBassIntercept)).epsilon(0.1));
    }
    // die Saiten an Tasten, die keine Stuetzpunkte sind, gegen RT-0425 Anhang A (L, d, ρ, T0):
    // µ = ρπd²/4, f_l0/f0 = √(EA/T0) mit E = 2,02·10¹¹ Pa — auf 2 %
    struct Row
    {
        int key;
        double length, dMm, rho, t0;
    };
    for (const Row& z : {Row{30, 1.879, 1.370, 33851.0, 1515.0}, Row{46, 1.403, 1.067, 7850.0, 754.0},
                           Row{69, 0.404, 0.947, 7850.0, 701.0}, Row{72, 0.344, 0.932, 7850.0, 696.0},
                           Row{100, 0.076, 0.802, 7850.0, 646.0}})
    {
        CAPTURE(z.key);
        const double area = 3.141592653589793 * std::pow(z.dMm * 1e-3, 2) / 4.0;
        CHECK(valueAtNote(v.stringLengthM, z.key, lumi::core_models::Scale::Logarithmic) == doctest::Approx(z.length).epsilon(0.02));
        CHECK(valueAtNote(v.stringMassGm, z.key, lumi::core_models::Scale::Logarithmic) ==
              doctest::Approx(z.rho * area * 1e3).epsilon(0.02));
        CHECK(valueAtNote(v.longitudinalRatio, z.key, lumi::core_models::Scale::Linear) ==
              doctest::Approx(std::sqrt(2.02e11 * area / z.t0)).epsilon(0.02));
    }
    CHECK(valueAtNote(v.strikePosition, 60, lumi::core_models::Scale::Linear) == doctest::Approx(0.12));
    // der Chor (vorlaeufig): eine, zwei, drei Saiten
    CHECK(courseAt(v, 21) == 1);
    CHECK(courseAt(v, 30) == 1);
    CHECK(courseAt(v, 31) == 2);
    CHECK(courseAt(v, 48) == 2);
    CHECK(courseAt(v, 49) == 3);
    CHECK(courseAt(v, 108) == 3);
    // eine neue Kern-Schicht des Fluegels traegt die Vorgaben schon
    CHECK(grandpianotest::stringOf(grandpianotest::grandPianoLayer()) == v);
}

TEST_CASE("Loop hammer string 34d File")
{
    SUBCASE("core; values by the table; body and keyboard there and back; always written")
    {
        Instrument instrument = modelledGrand();
        HammerString h = grandpianotest::stringOf(instrument.layers[0]);
        h.detuneCent.deviations = {{60, 3.5}};
        h.course = curve({{21, 2.0}, {108, 3.0}});
        h.impulseSoft = curve({{21, 0.1}, {108, 0.4}});  // hin und zurueck nicht die Vorgabe
        h.impulseLoud = curve({{21, 0.3}, {108, 0.2}});
        grandpianotest::setString(instrument.layers[0], h);
        grandpianotest::setUndampedFrom(instrument.layers[0], 80);
        instrument.layers[0].bodyRef = QStringLiteral("lib:steinway_d");
        instrument.keyboard->left = PedalArt::Soft;
        instrument.keyboard->center = PedalArt::Moderator;

        const QJsonObject json = alsJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // seit KL4 a: kein `range` im Block `keyboard`; seit QM1 a: Quellen je Wert `coreSources`; seit 34f-1: Quellen je Kurve (WZ1 a); seit 34d: der Kern (IK2-4 a, FU1 a, FU2 a)
        const QJsonObject layer = firstLayer(json);
        CHECK(layer.value(QStringLiteral("core")).toString() == QStringLiteral("hammerString"));
        CHECK(layer.value(QStringLiteral("body")).toString() == QStringLiteral("lib:steinway_d"));
        for (const char* path : {"hammerString", "stringModel", "excitation", "pluckPosition"})
        {
            CAPTURE(path);
            CHECK_FALSE(layer.contains(QLatin1String(path)));  // bis Fassung 20, oder nur an der gezupften Saite
        }
        // jeder Wert der Tafel, in ihrer Reihenfolge; jede Kurve mit Belegkraft und Herkunft
        const QJsonObject values = layer.value(QStringLiteral("coreParams")).toObject();
        const lumi::core_models::ParameterTable& table = coreType().table;
        CHECK(values.size() == static_cast<qsizetype>(table.values.size()));
        for (const lumi::core_models::ParameterSpec& a : table.values)
        {
            CAPTURE(a.name);
            const QJsonValue w = values.value(QString::fromStdString(a.name));
            REQUIRE_FALSE(w.isUndefined());
            if (a.art != lumi::core_models::ValueKind::Curve) continue;
            const QJsonObject k = w.toObject();
            CHECK(k.value(QStringLiteral("points")).isArray());
            CHECK(k.value(QStringLiteral("overrides")).isArray());  // auch leer
            CHECK(k.value(QStringLiteral("evidence")).isString());
            CHECK(k.value(QStringLiteral("source")).isString());
        }
        CHECK(values.value(QStringLiteral("undampedFrom")).toInt() == 80);  // seit FU2 a in der Tafel
        const QJsonObject keyboard = json.value(QStringLiteral("keyboard")).toObject();
        CHECK_FALSE(keyboard.contains(QStringLiteral("range")));  // seit KL4 a in der Tafel (noteMin, noteMax)
        CHECK(values.value(QStringLiteral("noteMin")).toInt() == 21);
        CHECK(values.value(QStringLiteral("noteMax")).toInt() == 108);
        CHECK_FALSE(keyboard.contains(QStringLiteral("undampedFrom")));
        const QJsonObject pedals = keyboard.value(QStringLiteral("pedals")).toObject();
        CHECK(pedals.value(QStringLiteral("left")).toString() == QStringLiteral("soft"));
        CHECK(pedals.value(QStringLiteral("middle")).toString() == QStringLiteral("practice"));
        CHECK(pedals.value(QStringLiteral("right")).toString() == QStringLiteral("sustain"));

        const Instrument loaded = back(instrument);
        CHECK(grandpianotest::stringOf(loaded.layers[0]) == h);
        CHECK(grandpianotest::pedalsOf(loaded.layers[0]).undampedFrom == 80);
        CHECK(loaded.layers[0].bodyRef == QStringLiteral("lib:steinway_d"));
        CHECK(loaded.keyboard == instrument.keyboard);
        CHECK(loaded == instrument);
    }
    SUBCASE("a missing value makes the file unreadable — no silent fallback (IK2-11 a)")
    {
        QJsonObject json = alsJson(modelledGrand());
        QJsonObject layer = firstLayer(json);
        QJsonObject values = layer.value(QStringLiteral("coreParams")).toObject();
        values.remove(QStringLiteral("strikeUnevennessLoud"));
        layer[QStringLiteral("coreParams")] = values;
        setFirstLayer(json, layer);
        Instrument loaded;
        CHECK_FALSE(fromJson(json, loaded));
    }
    SUBCASE("a core that this program does not know does so too")
    {
        QJsonObject json = alsJson(modelledGrand());
        QJsonObject layer = firstLayer(json);
        layer[QStringLiteral("core")] = QStringLiteral("gibtEsNicht");
        setFirstLayer(json, layer);
        Instrument loaded;
        CHECK_FALSE(fromJson(json, loaded));
    }
    SUBCASE("this program no longer reads version 20 with `modal` and `hammerString` as a grand piano")
    {
        // seit 34d ist der Fluegel der Kern `hammerString` (keine Rueckwaerts-Pflege, das Programm ist unveroeffentlicht);
        // eine alte Schicht wird eine Saite Classic, die mitgelieferten Dateien stehen in Fassung 21
        QJsonObject json = alsJson(modelledGrand());
        json[QStringLiteral("version")] = 20;
        QJsonObject layer = firstLayer(json);
        layer.remove(QStringLiteral("core"));
        layer.remove(QStringLiteral("coreParams"));
        layer[QStringLiteral("stringModel")] = QStringLiteral("modal");
        layer[QStringLiteral("excitation")] = QStringLiteral("hammer");
        layer[QStringLiteral("hammerString")] = QJsonObject{};
        setFirstLayer(json, layer);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK_FALSE(isCoreLayer(loaded.layers[0]));
        CHECK(loaded.layers[0].stringModel == StringModel::Classic);
    }
    SUBCASE("a plucked string writes Pluck and an instrument without a keyboard writes no block")
    {
        Instrument instrument;
        instrument.layers[0].oscillation = Oscillation::String;
        instrument.layers[0].stringModel = StringModel::Waveguide;
        const QJsonObject json = alsJson(instrument);
        const QJsonObject layer = firstLayer(json);
        CHECK(layer.value(QStringLiteral("excitation")).toString() == QStringLiteral("pluck"));
        CHECK_FALSE(layer.contains(QStringLiteral("core")));
        CHECK_FALSE(layer.contains(QStringLiteral("coreParams")));
        CHECK_FALSE(json.contains(QStringLiteral("keyboard")));
        const Instrument loaded = back(instrument);
        CHECK_FALSE(isCoreLayer(loaded.layers[0]));
        CHECK(loaded.layers[0].stringModel == StringModel::Waveguide);
        CHECK_FALSE(loaded.keyboard.has_value());
        // Classic schreibt weiter nur `damping`, wie bis Fassung 15
        Instrument classic;
        classic.layers[0].oscillation = Oscillation::String;
        const QJsonObject k = firstLayer(alsJson(classic));
        CHECK_FALSE(k.contains(QStringLiteral("excitation")));
    }
    SUBCASE("the keyboard within its limits")
    {
        QJsonObject o = keyboardToJson(Keyboard{});
        o[QStringLiteral("range")] = QJsonArray{40, 30};  // bis Fassung 23: wird ueberlesen (KL4 a, der Umfang in der Tafel)
        o[QStringLiteral("undampedFrom")] = 70;           // aus Fassung 20: wird ueberlesen
        o[QStringLiteral("bassSustainBelow")] = 200;
        o[QStringLiteral("pedals")] = QJsonObject{{QStringLiteral("left"), QStringLiteral("sustain")},
                                                  {QStringLiteral("middle"), QStringLiteral("wurst")}};
        const Keyboard t = keyboardFromJson(o);
        CHECK(t.bassSustainTo == kKeyboardMax + 1);   // bis zur hoechsten Taste + 1
        CHECK_FALSE(keyboardToJson(t).contains(QStringLiteral("range")));
        CHECK(t.left == PedalArt::None);             // Sustain gehoert nach rechts
        CHECK(t.center == PedalArt::None);             // unbekannt
        CHECK(t.right == PedalArt::Sustain);          // fehlt: die Vorgabe
        CHECK_FALSE(keyboardToJson(t).contains(QStringLiteral("undampedFrom")));
        for (const PedalArt art : {PedalArt::UnaCorda, PedalArt::Soft})
            CHECK(pedalAllowed(PedalSlot::Left, art));
        CHECK_FALSE(pedalAllowed(PedalSlot::Center, PedalArt::UnaCorda));
        CHECK(pedalAllowed(PedalSlot::Right, PedalArt::None));
    }
    SUBCASE("the second plane and the impulse per string within their limits (P7 a; US4 a)")
    {
        // ausserhalb der Grenzen: γ 0 … 90°, δ 0 … 20 Cent, h 0 … 1, u 0 … 1
        HammerString s = defaultHammerString();
        s.polarizationAngleDegrees = curve({{21, -5.0}, {108, 120.0}});
        s.polarizationCent = curve({{21, -1.0}, {108, 30.0}});
        s.horizontalRatio = curve({{21, -0.5}, {108, 2.0}});
        s.impulseSoft = curve({{21, -0.2}, {108, 1.5}});
        s.impulseLoud = curve({{21, 2.0}, {108, -1.0}});
        sanitizeHammerString(s);
        CHECK(s.polarizationAngleDegrees == curve({{21, 0.0}, {108, 90.0}}));
        CHECK(s.polarizationCent == curve({{21, 0.0}, {108, 20.0}}));
        CHECK(s.horizontalRatio == curve({{21, 0.0}, {108, 1.0}}));
        CHECK(s.impulseSoft == curve({{21, 0.0}, {108, 1.0}}));
        CHECK(s.impulseLoud == curve({{21, 1.0}, {108, 0.0}}));
    }
    SUBCASE("this program does not read a version from tomorrow")
    {
        QJsonObject json = alsJson(modelledGrand());
        json[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
        Instrument loaded;
        bool tooNew = false;
        CHECK_FALSE(fromJson(json, loaded, &tooNew));
        CHECK(tooNew);
    }
}

TEST_CASE("Loop hammer string 31a Strike")
{
    CHECK(velocityLevelOf(1.0) == 0);
    CHECK(velocityLevelOf(0.5) == -6);   // −6,02 dB
    CHECK(velocityLevelOf(0.1) == -20);
    CHECK(velocityLevelOf(0.001) == kVelocityLevelMin);  // −60 dB: die leiseste
    CHECK(velocityLevelOf(0.0) == kVelocityLevelMin);
    CHECK(velocityLevelOf(1.5) == 0);
    CHECK(hammerTempo(0) == doctest::Approx(5.0));
    CHECK(hammerTempo(-20) == doctest::Approx(0.5));
    CHECK(hammerTempo(kVelocityLevelMin) == doctest::Approx(0.05));
    // der Rest gleicht genau aus: Stufe mal Rest ist die Lautstaerke der Note
    for (const double loudness : {1.0, 0.8, 0.5, 0.3, 0.07, 0.001})
    {
        CAPTURE(loudness);
        const int velocityLevel = velocityLevelOf(loudness);
        CHECK(velocityRemainder(loudness, velocityLevel) * std::pow(10.0, velocityLevel / 20.0) == doctest::Approx(loudness));
        if (loudness >= 0.01) CHECK(std::abs(20.0 * std::log10(velocityRemainder(loudness, velocityLevel))) <= 0.5 + 1e-9);
    }

    SUBCASE("in the name of the tone")
    {
        ToneSpec tone;
        tone.instrument = QStringLiteral("grand_piano");
        tone.height = 60;
        tone.durationMs = 500;
        CHECK(toneSound(tone) == QStringLiteral("inst:grand_piano:60:500"));  // Stufe 0: kein Zusatz
        tone.velocityLevel = -6;
        tone.part = TonePart::Own;
        tone.endMs = 800;
        const QString name = toneSound(tone);
        CHECK(name == QStringLiteral("inst:grand_piano:60:500:p2:a-6:e800"));
        ToneSpec splitSpec;
        REQUIRE(parseTone(name, splitSpec));
        CHECK(splitSpec == tone);
        // ein Pfad mit Doppelpunkt davor stoert nicht
        tone.instrument = QStringLiteral("C:/a-1/fluegel.lvinst");
        REQUIRE(parseTone(toneSound(tone), splitSpec));
        CHECK(splitSpec == tone);
        // `:v` bleibt der Verlauf einer Kette
        tone.contour = {ToneChange{240, 62, false}};
        REQUIRE(parseTone(toneSound(tone), splitSpec));
        CHECK(splitSpec == tone);
        CHECK_FALSE(parseTone(QStringLiteral("inst:grand_piano:60:500:a-x"), splitSpec));
    }
}

TEST_CASE("Loop hammer string 31a No fretted string; sounds since 31b")
{
    const Instrument instrument = modelledGrand();
    CHECK(velocityLevelInName(instrument));
    CHECK(isCoreLayer(instrument.layers[0]));
    CHECK_FALSE(isStringLayer(instrument.layers[0]));  // keine gegriffene Saite
    CHECK_FALSE(layerFollowsString(instrument.layers[0]));
    const Sound sound = renderTone(instrument, 60, 300.0, 48000);
    REQUIRE_FALSE(sound.data.empty());
    CHECK(std::any_of(sound.data.begin(), sound.data.end(), [](float w) { return w != 0.0f; }));
    Instrument out = instrument;
    out.layers[0].an = false;
    CHECK_FALSE(velocityLevelInName(out));
}
