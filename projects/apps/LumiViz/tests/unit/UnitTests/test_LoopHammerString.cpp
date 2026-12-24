/**
 ****************************************************************************************
 * @file   test_LoopHammerString.cpp
 * @brief  Loop, stage 31a: model and file of the hammer string
 *         (docs/audio/Spielweisen_Konzept.md §4.1, decisions Patrik S145: HS1 a, HA1 a
 *         to HA4 a; S146: HK1 a, HK2 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without engine, without a Qt application; without files from the repo except for one case:
 * the guard over `asset/loop/instruments/grand_piano.lvinst` (31d-8, SP1 a) reads from the
 * working directory — start the test exe from the project root.
 * `LUMIVIZ_GRAND_PIANO_SCHREIBEN=1` writes the file anew from the default (after every new
 * default in `buildDefaults()`); then `python asset/loop/instrument_catalog.py`.
 *
 * - Curves across the keyboard (HK1 a): edge value, deviation per key, monotone cubic
 *   without overshoot, the logarithmic scale, sanitizing.
 * - The defaults: hammer and strings after Chabassier & Durufle RT-0425 (HT1 a, HT2 a), B after
 *   Rigaud eq. 5, the course.
 * - The file: version 21 (34d, IK2-4 a, FU1 a, FU2 a): `core` `hammerString`, `coreParams` according to the parameter table
 *   (every curve with `evidence` and `source`, `undampedFrom` in the table), `body` on the layer, `keyboard`
 *   without `undampedFrom`; a missing value or an unknown core makes the file unreadable (IK2-11 a);
 *   version 20 (`modal`) no longer counts as a grand piano; the keyboard within its limits.
 * - The strike strength (HK2 a): velocity levels, hammer velocity, remainder, `:a<velocityLevel>`.
 * - The hammer string is not a fretted string; since 31b it sounds (measured in
 *   test_LoopHammerTone.cpp).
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

/// An instrument with a core layer of the grand piano and a keyboard.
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
    REQUIRE(fromJson(asJson(instrument), loaded));
    return loaded;
}

/// The first layer of a file and its `coreParams`.
QJsonObject firstLayer(const QJsonObject& json)
{
    return json.value(QStringLiteral("layers")).toArray().first().toObject();
}

/// Replace the first layer in the file.
void setFirstLayer(QJsonObject& json, const QJsonObject& layer)
{
    QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
    layers[0] = layer;
    json[QStringLiteral("layers")] = layers;
}

/// The bundled `grand_piano` (31d-8, SP1 a): the default of the hammer string with the soundboard of the
/// Steinway D and the keyboard of the default — as the program writes it.
Instrument grandPiano()
{
    Instrument instrument = modelledGrand();
    instrument.title = QStringLiteral("Grand Piano");
    instrument.keyboard->noises = KeyNoises::GrandPiano;  // S303 (GR2 a)
    instrument.layers[0] = grandpianotest::grandPianoLayer(defaultHammerString(), QStringLiteral("lib:steinway_d"));
    instrument.layers[0].name = QStringLiteral("Hammer string");
    // as in the file up to version 20 (`waveform` `string`); a core layer computes through `ToneCore`, the oscillation
    // changes nothing about that
    instrument.layers[0].oscillation = Oscillation::String;
    return instrument;
}

const QString kGrandPianoFile = QStringLiteral("asset/loop/instruments/grand_piano.lvinst");

}  // namespace

TEST_CASE("Loop hammer string 31d-8 grand_piano carries the default")
{
    // Tool: write the file anew from the default (title, layer, curves, keyboard); kind, genres,
    // description and level are then set by `instrument_catalog.py` — they do not change curves and keyboard
    const Instrument target = grandPiano();
    if (qEnvironmentVariableIntValue("LUMIVIZ_GRAND_PIANO_SCHREIBEN") == 1)
    {
        QFile out(kGrandPianoFile);
        REQUIRE_MESSAGE(out.open(QIODevice::WriteOnly | QIODevice::Truncate),
                        "asset/loop/instruments not found — start from the project root");
        REQUIRE(out.write(QJsonDocument(asJson(target)).toJson(QJsonDocument::Indented)) > 0);
        MESSAGE("grand_piano.lvinst written — then python asset/loop/instrument_catalog.py");
    }

    QFile file(kGrandPianoFile);
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), "grand_piano.lvinst not found — start from the project root");
    Instrument actual;
    REQUIRE_MESSAGE(fromJson(QJsonDocument::fromJson(file.readAll()).object(), actual),
                    "grand_piano.lvinst not readable (version 21?) — LUMIVIZ_GRAND_PIANO_SCHREIBEN=1, then instrument_catalog.py");
    CHECK(actual.title == target.title);
    CHECK(actual.kind == QStringLiteral("keys"));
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
        CHECK(valueAtNote(k, 60, lumi::core_models::Scale::Linear) == doctest::Approx(3.0));  // two points: the straight line
        lumi::core_models::Curve with = k;
        with.deviations = {{60, 9.0}};
        CHECK(valueAtNote(with, 60, lumi::core_models::Scale::Linear) == doctest::Approx(9.0));
        CHECK(valueAtNote(with, 61, lumi::core_models::Scale::Linear) == doctest::Approx(3.05));
        CHECK(valueAtNote(lumi::core_models::Curve{}, 60, lumi::core_models::Scale::Linear) == 0.0);
    }
    SUBCASE("monotone cubic: hits the points and does not overshoot")
    {
        // a jump with flat pieces before and after it — an ordinary spline
        // would swing above 1 and below 0 here
        const lumi::core_models::Curve k = curve({{21, 0.0}, {40, 0.0}, {45, 1.0}, {108, 1.0}});
        for (const lumi::core_models::NoteValue& p : k.points) CHECK(valueAtNote(k, p.note, lumi::core_models::Scale::Linear) == doctest::Approx(p.value));
        double previous = -1.0;
        for (int t = 21; t <= 108; ++t)
        {
            const double w = valueAtNote(k, t, lumi::core_models::Scale::Linear);
            CHECK(w >= 0.0);
            CHECK(w <= 1.0);
            CHECK(w >= previous - 1e-12);  // only rises
            previous = w;
        }
        // smooth: no straight path between 40 and 45
        CHECK(valueAtNote(k, 41, lumi::core_models::Scale::Linear) < 0.2);
        CHECK(valueAtNote(k, 44, lumi::core_models::Scale::Linear) > 0.8);
    }
    SUBCASE("logarithmic: an exponential function exactly from a few points")
    {
        // an exponential function (like Q0 in Stulov) is a straight line in ln — monotone cubic reproduces
        // it exactly
        const auto exponential = [](int n) { return 183.0 * std::exp(0.045 * n); };
        const lumi::core_models::Curve k = curve({{21, exponential(1)}, {69, exponential(49)}, {108, exponential(88)}});
        for (int t = 21; t <= 108; t += 7)
            CHECK(valueAtNote(k, t, lumi::core_models::Scale::Logarithmic) == doctest::Approx(exponential(t - 20)).epsilon(1e-9));
        // in the values themselves, by contrast, it would lie too high in between (measured: a good 6 %)
        CHECK(valueAtNote(k, 45, lumi::core_models::Scale::Linear) > exponential(25) * 1.05);
    }
    SUBCASE("sanitize: sorted; once per key; limits; fallback")
    {
        lumi::core_models::Curve k = curve({{80, 5.0}, {10, 1.0}, {80, 7.0}, {60, std::nan("")}, {200, 50.0}});
        sanitizeCurve(k, 0.0, 10.0, curve({{21, 3.0}}), kKeyMin, kKeyMax);  // the key range of the grand piano, not MIDI
        REQUIRE(k.points.size() == 3);
        CHECK(k.points[0] == lumi::core_models::NoteValue{21, 1.0});
        CHECK(k.points[1] == lumi::core_models::NoteValue{80, 5.0});  // the first at 80 stays
        CHECK(k.points[2] == lumi::core_models::NoteValue{108, 10.0});
        lumi::core_models::Curve empty;
        sanitizeCurve(empty, 0.0, 10.0, curve({{21, 3.0}}), kKeyMin, kKeyMax);
        CHECK(empty.points == std::vector<lumi::core_models::NoteValue>{{21, 3.0}});
    }
}

TEST_CASE("Loop hammer string 31a Defaults")
{
    // RT-0425 eqs. 2–4 against appendix A (C1 = key 4, G6 = key 71, read off the figure)
    CHECK(rtHammerMassG(4) == doctest::Approx(10.95).epsilon(1e-3));
    CHECK(rtHammerExponent(4) == doctest::Approx(2.310).epsilon(1e-3));
    CHECK(rtHammerStiffnessNm(4) == doctest::Approx(7.160e7).epsilon(2e-3));
    CHECK(rtHammerMassG(71) == doctest::Approx(6.77).epsilon(2e-3));
    CHECK(rtHammerExponent(71) == doctest::Approx(3.015).epsilon(1e-3));
    CHECK(rtHammerStiffnessNm(71) == doctest::Approx(2.585e11).epsilon(2e-3));
    // converted to mm: K·u^p with u = 1 mm
    CHECK(rtHammerStiffness(4) == doctest::Approx(rtHammerStiffnessNm(4) * std::pow(1e-3, rtHammerExponent(4))));
    // Rigaud eq. 5: in the treble the bass bridge contributes hardly anything (at C8 5·10⁻⁵ of the value) —
    // e^(0.0926·108 − 13.64)
    CHECK(rigaudB(108, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(std::exp(0.0926 * 108 - 13.64)).epsilon(1e-4));
    // read off fig. 1: B(A0) ≈ 2.8·10⁻⁴, the minimum around m = 40 at ≈ 1.35·10⁻⁴
    CHECK(rigaudB(21, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(2.8e-4).epsilon(0.05));
    CHECK(rigaudB(41, kRigaudBassSlope, kRigaudBassIntercept) == doctest::Approx(1.35e-4).epsilon(0.05));

    // Stulov & Kartofelev 2009 eq. 9 (HU3-1 c): at key 1 m 11.0 g, p 3.715, τ 2.70 µs; at key 88 m 5.33 g, p 5.02,
    // τ 1.66 µs. HS-3 a (S187), Kartofelev & Stulov 2014 eqs. 5 and 7: ε = 0.9894 + 0.000088 N (0.9895 … 0.9972
    // according to the paper), Q0 = 15 500·e^(0.059 N)·(1 − ε) — at key 1 173 N/mm^p, at 88 7960; counter-check VITA
    // 2010 at n = 70: Q0 = 4270 N/mm^p in the three-parameter model (finding S186 §5)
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
    // between the support points: p exact (a straight line), Q0 exact (a straight line in ln), mass, ε and τ close
    // (parabolas), B close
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
    // the strings at keys that are not support points, against RT-0425 appendix A (L, d, ρ, T0):
    // µ = ρπd²/4, f_l0/f0 = √(EA/T0) with E = 2.02·10¹¹ Pa — to 2 %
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
    // the course (provisional): one, two, three strings
    CHECK(courseAt(v, 21) == 1);
    CHECK(courseAt(v, 30) == 1);
    CHECK(courseAt(v, 31) == 2);
    CHECK(courseAt(v, 48) == 2);
    CHECK(courseAt(v, 49) == 3);
    CHECK(courseAt(v, 108) == 3);
    // a new core layer of the grand piano already carries the defaults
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
        h.impulseSoft = curve({{21, 0.1}, {108, 0.4}});  // there and back, not the default
        h.impulseLoud = curve({{21, 0.3}, {108, 0.2}});
        grandpianotest::setString(instrument.layers[0], h);
        grandpianotest::setUndampedFrom(instrument.layers[0], 80);
        instrument.layers[0].bodyRef = QStringLiteral("lib:steinway_d");
        instrument.keyboard->left = PedalKind::Soft;
        instrument.keyboard->center = PedalKind::Moderator;

        const QJsonObject json = asJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // since KL4 a: no `range` in the block
                                                                                           // `keyboard`; since QM1 a: sources per
                                                                                           // value `coreSources`; since 34f-1:
                                                                                           // sources per curve (WZ1 a); since 34d:
                                                                                           // the core (IK2-4 a, FU1 a, FU2 a)
        const QJsonObject layer = firstLayer(json);
        CHECK(layer.value(QStringLiteral("core")).toString() == QStringLiteral("hammerString"));
        CHECK(layer.value(QStringLiteral("body")).toString() == QStringLiteral("lib:steinway_d"));
        for (const char* path : {"hammerString", "stringModel", "excitation", "pluckPosition"})
        {
            CAPTURE(path);
            CHECK_FALSE(layer.contains(QLatin1String(path)));  // up to version 20, or only on the plucked string
        }
        // every value of the parameter table, in its order; every curve with evidence level and origin
        const QJsonObject values = layer.value(QStringLiteral("coreParams")).toObject();
        const lumi::core_models::ParameterTable& table = coreType().table;
        CHECK(values.size() == static_cast<qsizetype>(table.values.size()));
        for (const lumi::core_models::ParameterSpec& a : table.values)
        {
            CAPTURE(a.name);
            const QJsonValue w = values.value(QString::fromStdString(a.name));
            REQUIRE_FALSE(w.isUndefined());
            if (a.kind != lumi::core_models::ValueKind::Curve) continue;
            const QJsonObject k = w.toObject();
            CHECK(k.value(QStringLiteral("points")).isArray());
            CHECK(k.value(QStringLiteral("overrides")).isArray());  // also empty
            CHECK(k.value(QStringLiteral("evidence")).isString());
            CHECK(k.value(QStringLiteral("source")).isString());
        }
        CHECK(values.value(QStringLiteral("undampedFrom")).toInt() == 80);  // since FU2 a in the table
        const QJsonObject keyboard = json.value(QStringLiteral("keyboard")).toObject();
        CHECK_FALSE(keyboard.contains(QStringLiteral("range")));  // since KL4 a in the table (noteMin, noteMax)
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
        QJsonObject json = asJson(modelledGrand());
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
        QJsonObject json = asJson(modelledGrand());
        QJsonObject layer = firstLayer(json);
        layer[QStringLiteral("core")] = QStringLiteral("gibtEsNicht");
        setFirstLayer(json, layer);
        Instrument loaded;
        CHECK_FALSE(fromJson(json, loaded));
    }
    SUBCASE("this program no longer reads version 20 with `modal` and `hammerString` as a grand piano")
    {
        // since 34d the grand piano is the core `hammerString` (no backward maintenance, the program is unpublished);
        // an old layer becomes a string Classic, the bundled files are in version 21
        QJsonObject json = asJson(modelledGrand());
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
        const QJsonObject json = asJson(instrument);
        const QJsonObject layer = firstLayer(json);
        CHECK(layer.value(QStringLiteral("excitation")).toString() == QStringLiteral("pluck"));
        CHECK_FALSE(layer.contains(QStringLiteral("core")));
        CHECK_FALSE(layer.contains(QStringLiteral("coreParams")));
        CHECK_FALSE(json.contains(QStringLiteral("keyboard")));
        const Instrument loaded = back(instrument);
        CHECK_FALSE(isCoreLayer(loaded.layers[0]));
        CHECK(loaded.layers[0].stringModel == StringModel::Waveguide);
        CHECK_FALSE(loaded.keyboard.has_value());
        // Classic still writes only `damping`, as up to version 15
        Instrument classic;
        classic.layers[0].oscillation = Oscillation::String;
        const QJsonObject k = firstLayer(asJson(classic));
        CHECK_FALSE(k.contains(QStringLiteral("excitation")));
    }
    SUBCASE("the keyboard within its limits")
    {
        QJsonObject o = keyboardToJson(Keyboard{});
        o[QStringLiteral("range")] = QJsonArray{40, 30};  // up to version 23: is skipped when reading (KL4 a, the key
                                                          // range in the table)
        o[QStringLiteral("undampedFrom")] = 70;           // from version 20: is skipped when reading
        o[QStringLiteral("bassSustainBelow")] = 200;
        o[QStringLiteral("pedals")] = QJsonObject{{QStringLiteral("left"), QStringLiteral("sustain")},
                                                  {QStringLiteral("middle"), QStringLiteral("wurst")}};
        const Keyboard t = keyboardFromJson(o);
        CHECK(t.bassSustainTo == kKeyboardMax + 1);   // up to the highest key + 1
        CHECK_FALSE(keyboardToJson(t).contains(QStringLiteral("range")));
        CHECK(t.left == PedalKind::None);             // Sustain belongs on the right
        CHECK(t.center == PedalKind::None);             // unknown
        CHECK(t.right == PedalKind::Sustain);          // missing: the default
        CHECK_FALSE(keyboardToJson(t).contains(QStringLiteral("undampedFrom")));
        for (const PedalKind kind : {PedalKind::UnaCorda, PedalKind::Soft})
            CHECK(pedalAllowed(PedalSlot::Left, kind));
        CHECK_FALSE(pedalAllowed(PedalSlot::Center, PedalKind::UnaCorda));
        CHECK(pedalAllowed(PedalSlot::Right, PedalKind::None));
    }
    SUBCASE("the second plane and the impulse per string within their limits (P7 a; US4 a)")
    {
        // outside the limits: γ 0 … 90°, δ 0 … 20 cents, h 0 … 1, u 0 … 1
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
        QJsonObject json = asJson(modelledGrand());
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
    CHECK(velocityLevelOf(0.001) == kVelocityLevelMin);  // −60 dB: the quietest
    CHECK(velocityLevelOf(0.0) == kVelocityLevelMin);
    CHECK(velocityLevelOf(1.5) == 0);
    CHECK(hammerTempo(0) == doctest::Approx(5.0));
    CHECK(hammerTempo(-20) == doctest::Approx(0.5));
    CHECK(hammerTempo(kVelocityLevelMin) == doctest::Approx(0.05));
    // the remainder compensates exactly: velocity level times remainder is the volume of the note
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
        CHECK(toneSound(tone) == QStringLiteral("inst:grand_piano:60:500"));  // velocity level 0: no suffix
        tone.velocityLevel = -6;
        tone.part = TonePart::Own;
        tone.endMs = 800;
        const QString name = toneSound(tone);
        CHECK(name == QStringLiteral("inst:grand_piano:60:500:p2:a-6:e800"));
        ToneSpec splitSpec;
        REQUIRE(parseTone(name, splitSpec));
        CHECK(splitSpec == tone);
        // a path with a colon before it does not interfere
        tone.instrument = QStringLiteral("C:/a-1/fluegel.lvinst");
        REQUIRE(parseTone(toneSound(tone), splitSpec));
        CHECK(splitSpec == tone);
        // `:v` stays the contour of a chain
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
    CHECK_FALSE(isStringLayer(instrument.layers[0]));  // not a fretted string
    CHECK_FALSE(layerFollowsString(instrument.layers[0]));
    const Sound sound = renderTone(instrument, 60, 300.0, 48000);
    REQUIRE_FALSE(sound.data.empty());
    CHECK(std::any_of(sound.data.begin(), sound.data.end(), [](float w) { return w != 0.0f; }));
    Instrument out = instrument;
    out.layers[0].on = false;
    CHECK_FALSE(velocityLevelInName(out));
}
