/**
 ****************************************************************************************
 * @file   test_LoopBausteine.cpp
 * @brief  Loop, Stufe 16a: Signal path — die Reihe von Bausteinen an der Schicht
 *         eines Instruments und am Clip, `.lvinst` Fassung 7, `.lvloop` Fassung 5
 *         (docs/audio/Loop_Konzept.md §4j; Entscheide Patrik S117: K1 a bis K4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Nur Modell und Dateien: ohne Ton, ohne Fenster, ohne Qt-Anwendung. Der Beleg
 * der Stufe: jede mitgelieferte `.lvinst` und `.lvloop` liest sich zu der
 * Reihe, die sie bis dahin fest hatte — Filter, Drive, Envelope an der
 * Schicht, Distortion, Echo, Reverb am Clip. Die Dateien liest der Test aus
 * dem Repo (`asset/loop`); wer eine dazulegt, braucht hier nichts zu aendern.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Effects.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include "LoopWithoutEngine.hpp"  // repoWurzel, mitgelieferteLoops

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

using namespace lumi::loop;

namespace
{

using looptest::bundledLoops;
using looptest::repoRoot;

QJsonObject readJson(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

template <class Art>
bool actual(const LayerEffectBlock& effectBlock)
{
    return std::holds_alternative<Art>(effectBlock);
}

/// Die Reihe, die eine Schicht bis Fassung 6 fest hatte: Filter (wenn Cutoff
/// ueber 0), Drive (wenn ueber 0), Envelope — aus den flachen Feldern.
std::vector<LayerEffectBlock> fixedChain(const QJsonObject& layer)
{
    std::vector<LayerEffectBlock> series;
    const double cutoff = layer.value(QStringLiteral("filterCutoff")).toDouble(0.0);
    if (cutoff > 0.0)
    {
        const QString art = layer.value(QStringLiteral("filterType")).toString();
        series.emplace_back(LayerFilter{art == QStringLiteral("highpass")   ? FilterArt::HighPass
                                         : art == QStringLiteral("bandpass") ? FilterArt::Bandpass
                                                                             : FilterArt::LowPass,
                                         cutoff, layer.value(QStringLiteral("filterEnvelope")).toDouble(0.0),
                                         layer.value(QStringLiteral("filterResonance")).toDouble(0.0)});
    }
    const double drive = layer.value(QStringLiteral("drive")).toDouble(0.0);
    if (drive > 0.0) series.emplace_back(LayerDrive{drive});
    series.emplace_back(LayerEnvelope{});
    return series;
}

EchoTime echoTime(const QString& name)
{
    if (name == QStringLiteral("1/16")) return EchoTime::Sixteenth;
    if (name == QStringLiteral("1/8")) return EchoTime::Eighth;
    if (name == QStringLiteral("1/4")) return EchoTime::Quarter;
    if (name == QStringLiteral("1/2")) return EchoTime::Half;
    return EchoTime::DottedEighth;
}

/// Die Reihe, die ein Clip bis Fassung 4 fest hatte: was in `effects` stand,
/// in der Folge Distortion, Echo, Reverb.
ClipEffects fixedEffects(const QJsonObject& effects)
{
    ClipEffects e;
    if (const QJsonValue value = effects.value(QStringLiteral("distortion")); value.isObject())
    {
        const QJsonObject v = value.toObject();
        ClipDistortion w;
        w.an = v.value(QStringLiteral("on")).toBool(false);
        w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
        w.tone = v.value(QStringLiteral("tone")).toDouble(w.tone);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    if (const QJsonValue value = effects.value(QStringLiteral("echo")); value.isObject())
    {
        const QJsonObject v = value.toObject();
        ClipEcho w;
        w.an = v.value(QStringLiteral("on")).toBool(false);
        if (v.contains(QStringLiteral("time"))) w.time = echoTime(v.value(QStringLiteral("time")).toString());
        w.feedback = v.value(QStringLiteral("feedback")).toDouble(w.feedback);
        w.damping = v.value(QStringLiteral("damping")).toDouble(w.damping);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    if (const QJsonValue value = effects.value(QStringLiteral("reverb")); value.isObject())
    {
        const QJsonObject v = value.toObject();
        ClipHall w;
        w.an = v.value(QStringLiteral("on")).toBool(false);
        w.size = v.value(QStringLiteral("size")).toDouble(w.size);
        w.seconds = v.value(QStringLiteral("decay")).toDouble(w.seconds);
        w.damping = v.value(QStringLiteral("damping")).toDouble(w.damping);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    return e;
}

/// Ein Loop mit einem Muster und einem Clip darin.
Loop oneClip()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("M");
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

QStringList kinds(const QJsonArray& series)
{
    QStringList names;
    for (const QJsonValue& effectBlock : series) names << effectBlock.toObject().value(QStringLiteral("type")).toString();
    return names;
}

}  // namespace

TEST_CASE("Loop Signal path: a layer carries a chain — new only Envelope; exactly one; at most eight effect blocks")
{
    // Entscheide Patrik S117: K2 a (Filter und Drive beliebig oft, Envelope genau einmal), K4 a (acht)
    CHECK(kEffectBlocksMax == 8);
    Layer fresh;
    REQUIRE(fresh.series.size() == 1);
    CHECK(actual<LayerEnvelope>(fresh.series[0]));
    CHECK(fresh.filter() == LayerFilter{});  // kein Filter: die Vorgabe, offen
    CHECK(fresh.filter().partial == 0.0);
    CHECK(fresh.drive().value == 0.0);
    CHECK(fresh.series.size() == 1);  // lesen legt nichts an

    // --- der erste Filter und der erste Drive kommen an ihren Platz der alten Folge
    fresh.holeDrive().value = 0.4;
    fresh.holeFilter().partial = 3.0;
    REQUIRE(fresh.series.size() == 3);
    CHECK(actual<LayerFilter>(fresh.series[0]));
    CHECK(actual<LayerDrive>(fresh.series[1]));
    CHECK(actual<LayerEnvelope>(fresh.series[2]));
    fresh.holeFilter().resonance = 0.2;  // noch einmal holen ist derselbe
    fresh.holeDrive().value = 0.5;
    CHECK(fresh.series.size() == 3);
    CHECK(fresh.filter() == LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.2});
    CHECK(fresh.drive().value == 0.5);

    // --- richten: mehr als acht fallen weg, die Envelope nie
    std::vector<LayerEffectBlock> many;
    for (int i = 0; i < 12; ++i) many.emplace_back(LayerDrive{0.05 * i});
    many.emplace_back(LayerEnvelope{});
    sanitizeChain(many);
    REQUIRE(many.size() == 8);
    CHECK(actual<LayerEnvelope>(many[7]));
    CHECK(std::count_if(many.begin(), many.end(), actual<LayerDrive>) == 7);
    CHECK(std::get<LayerDrive>(many[6]).value == doctest::Approx(0.3));  // die ersten sieben bleiben

    // --- von mehreren Envelopes bleibt die erste; fehlt sie, kommt sie ans Ende
    std::vector<LayerEffectBlock> doubled = {LayerEnvelope{}, LayerDrive{0.1}, LayerEnvelope{}, LayerFilter{}};
    sanitizeChain(doubled);
    REQUIRE(doubled.size() == 3);
    CHECK(actual<LayerEnvelope>(doubled[0]));
    CHECK(actual<LayerDrive>(doubled[1]));
    CHECK(actual<LayerFilter>(doubled[2]));
    std::vector<LayerEffectBlock> emptyLoop;
    sanitizeChain(emptyLoop);
    CHECK(emptyLoop == std::vector<LayerEffectBlock>{LayerEnvelope{}});

    // --- Werte in ihren Grenzen
    std::vector<LayerEffectBlock> wild = {LayerFilter{static_cast<FilterArt>(9), 999.0, -1.0, 5.0}, LayerDrive{7.0}};
    sanitizeChain(wild);
    REQUIRE(wild.size() == 3);
    CHECK(std::get<LayerFilter>(wild[0]) == LayerFilter{FilterArt::LowPass, 64.0, 0.0, 1.0});
    CHECK(std::get<LayerDrive>(wild[1]).value == 1.0);
}

TEST_CASE("Loop Signal path: .lvinst version 7 — the chain is in the file in any order")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument instrument;
    instrument.title = QStringLiteral("Path");
    // zwei Filter, Drive hinter der Envelope: was die feste Folge nicht konnte
    instrument.layers[0].series = {LayerFilter{FilterArt::HighPass, 2.5, 1.0, 0.3}, LayerEnvelope{}, LayerDrive{0.4},
                                     LayerFilter{FilterArt::Bandpass, 6.0, 0.0, 0.5}};
    instrument.layers.push_back(Layer{});  // eine neue Schicht: nur Envelope

    const QJsonObject json = alsJson(instrument);
    CHECK(kInstrumentFormatVersion >= 7);  // die Reihe gibt es seit Fassung 7; geschrieben wird die juengste (seit Stufe 18: 8)
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
    REQUIRE(layers.size() == 2);
    const QJsonObject first = layers.at(0).toObject();
    // die flachen Felder bis Fassung 6 gibt es nicht mehr; die Huellkurve bleibt an der Schicht
    for (const char* field : {"drive", "filterCutoff", "filterEnvelope", "filterType", "filterResonance"})
        CHECK_FALSE(first.contains(QLatin1String(field)));
    for (const char* field : {"attack", "decay", "sustain", "release"}) CHECK(first.contains(QLatin1String(field)));
    const QJsonArray path = first.value(QStringLiteral("path")).toArray();
    CHECK(kinds(path) == QStringList{QStringLiteral("filter"), QStringLiteral("envelope"), QStringLiteral("drive"),
                                    QStringLiteral("filter")});
    CHECK(path.at(0).toObject().value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
    CHECK(path.at(0).toObject().value(QStringLiteral("cutoff")).toDouble() == 2.5);
    CHECK(path.at(0).toObject().value(QStringLiteral("envelope")).toDouble() == 1.0);
    CHECK(path.at(0).toObject().value(QStringLiteral("resonance")).toDouble() == 0.3);
    CHECK(path.at(2).toObject().value(QStringLiteral("amount")).toDouble() == 0.4);
    CHECK(kinds(layers.at(1).toObject().value(QStringLiteral("path")).toArray()) == QStringList{QStringLiteral("envelope")});

    // --- hin und zurueck, als JSON und als Datei
    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == instrument);
    const QString filePath = folder.filePath(QStringLiteral("path.lvinst"));
    REQUIRE(saveInstrument(instrument, filePath));
    Instrument fromFile;
    REQUIRE(loadInstrument(filePath, fromFile));
    fromFile.name = instrument.name;
    CHECK(fromFile == instrument);

    // --- ein Baustein, den das Programm nicht kennt, faellt weg; der Rest bleibt
    const auto withChain = [&](const QJsonArray& series) {
        QJsonObject layer = first;
        layer[QStringLiteral("path")] = series;
        QJsonObject root = json;
        root[QStringLiteral("layers")] = QJsonArray{layer};
        Instrument fresh;
        REQUIRE(fromJson(root, fresh));
        return fresh.layers[0].series;
    };
    QJsonArray foreign = path;
    foreign.insert(1, QJsonObject{{QStringLiteral("type"), QStringLiteral("chorus")}});
    CHECK(withChain(foreign) == instrument.layers[0].series);
    // --- mehr als acht: nach dem achten abgeschnitten — die Envelope bleibt
    QJsonArray longLength;
    for (int i = 0; i < 10; ++i)
        longLength.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 0.1}});
    longLength.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}});
    const std::vector<LayerEffectBlock> shortened = withChain(longLength);
    REQUIRE(shortened.size() == 8);
    CHECK(actual<LayerEnvelope>(shortened[7]));
    // --- eine leere Reihe oder eine ohne Envelope bekommt sie
    CHECK(withChain(QJsonArray{}) == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // --- eine Fassung von morgen liest das Programm nicht
    QJsonObject tomorrow = json;
    tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool tooNew = false;
    CHECK_FALSE(fromJson(tomorrow, loaded, &tooNew));
    CHECK(tooNew);
}

TEST_CASE("Loop Signal path: a .lvinst up to version 6 reads as Filter; Drive; Envelope — every bundled one")
{
    // --- von Hand: die flachen Felder der Fassung 6
    QJsonObject layer{{QStringLiteral("waveform"), QStringLiteral("saw")},
                        {QStringLiteral("filterCutoff"), 4.0},
                        {QStringLiteral("filterEnvelope"), 2.0},
                        {QStringLiteral("filterType"), QStringLiteral("highpass")},
                        {QStringLiteral("filterResonance"), 0.25},
                        {QStringLiteral("drive"), 0.3}};
    QJsonObject root{{QStringLiteral("format"), QStringLiteral("lumiviz-instrument")},
                       {QStringLiteral("version"), 6},
                       {QStringLiteral("layers"), QJsonArray{layer}}};
    Instrument old;
    REQUIRE(fromJson(root, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterArt::HighPass, 4.0, 2.0, 0.25},
                                                                 LayerDrive{0.3}, LayerEnvelope{}});
    // ein Filter mit Cutoff 0 und ein Drive mit 0 taten nichts: sie werden kein Baustein (K2 a)
    layer[QStringLiteral("filterCutoff")] = 0.0;
    layer[QStringLiteral("drive")] = 0.0;
    root[QStringLiteral("layers")] = QJsonArray{layer};
    REQUIRE(fromJson(root, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // nur Drive
    layer[QStringLiteral("drive")] = 0.6;
    root[QStringLiteral("layers")] = QJsonArray{layer};
    REQUIRE(fromJson(root, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerDrive{0.6}, LayerEnvelope{}});
    // Fassung 1 ist flach: dieselben Felder an der Wurzel
    QJsonObject flat{{QStringLiteral("format"), QStringLiteral("lumiviz-instrument")},
                      {QStringLiteral("version"), 1},
                      {QStringLiteral("filterCutoff"), 3.0},
                      {QStringLiteral("drive"), 0.2}};
    REQUIRE(fromJson(flat, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0},
                                                                 LayerDrive{0.2}, LayerEnvelope{}});

    // --- jede mitgelieferte Datei: dieselbe Reihe, die sie bis Fassung 6 fest hatte
    const QDir folder(repoRoot().filePath(QStringLiteral("asset/loop/instruments")));
    const QStringList files = folder.entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE(files.size() >= 55);
    int layersChecked = 0;
    int withFilter = 0;
    int withDrive = 0;
    for (const QString& file : files)
    {
        CAPTURE(file.toStdString());
        const QJsonObject json = readJson(folder.filePath(file));
        REQUIRE(!json.isEmpty());
        Instrument instrument;
        REQUIRE(loadInstrument(folder.filePath(file), instrument));
        const int version = json.value(QStringLiteral("version")).toInt(1);
        QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
        if (version < 2) layers = QJsonArray{json};
        REQUIRE(static_cast<int>(instrument.layers.size()) == layers.size());
        for (int i = 0; i < layers.size(); ++i)
        {
            CAPTURE(i);
            const QJsonObject s = layers.at(i).toObject();
            const std::vector<LayerEffectBlock>& series = instrument.layers[static_cast<std::size_t>(i)].series;
            CHECK(std::count_if(series.begin(), series.end(), actual<LayerEnvelope>) == 1);
            if (s.contains(QStringLiteral("path"))) continue;  // schon Fassung 7: sie traegt ihre Reihe selbst
            CHECK(series == fixedChain(s));
            ++layersChecked;
            if (actual<LayerFilter>(series[0])) ++withFilter;
            if (std::any_of(series.begin(), series.end(), actual<LayerDrive>)) ++withDrive;
        }
        // schreiben und lesen ergeben dasselbe
        Instrument again;
        again.name = instrument.name;
        REQUIRE(fromJson(alsJson(instrument), again));
        CHECK(again == instrument);
    }
    MESSAGE(files.size() << " instruments, " << layersChecked << " layers up to version 6 checked, of these " << withFilter
                           << " with Filter, " << withDrive << " with Drive");
    CHECK(withFilter > 0);
    CHECK(withDrive > 0);
}

TEST_CASE("Loop Signal path: a clip carries a chain — .lvloop version 5 with the filter as the fourth effect block")
{
    // Entscheide Patrik S117: K3 a (Filter, Distortion, Echo, Reverb, beliebig oft, freie Folge), K4 a (acht)
    ClipEffects emptyLoop;
    CHECK(emptyLoop.series.empty());
    CHECK_FALSE(emptyLoop.anyOn());
    CHECK(emptyLoop.first<ClipHall>() == nullptr);
    CHECK(emptyLoop.value<ClipHall>() == ClipHall{});  // die Vorgabe, ausgeschaltet
    CHECK(emptyLoop.series.empty());                   // lesen legt nichts an

    // --- der erste je Art kommt an seinen Platz der alten Folge, der Filter davor
    ClipEffects fetched;
    fetched.hole<ClipHall>().an = true;
    fetched.hole<ClipDistortion>().drive = 0.8;
    fetched.hole<ClipFilter>().hz = 500.0;
    fetched.hole<ClipEcho>().mix = 0.1;
    fetched.hole<ClipHall>().mix = 0.5;  // noch einmal holen ist derselbe
    REQUIRE(fetched.series.size() == 4);
    CHECK(std::holds_alternative<ClipFilter>(fetched.series[0]));
    CHECK(std::holds_alternative<ClipDistortion>(fetched.series[1]));
    CHECK(std::holds_alternative<ClipEcho>(fetched.series[2]));
    CHECK(std::holds_alternative<ClipHall>(fetched.series[3]));
    CHECK(fetched.anyOn());  // nur der Hall ist an

    // --- die Datei: eine freie Folge, zwei Echos, ein ausgeschalteter Baustein
    Loop loop = oneClip();
    const ClipEffects series{{ClipEcho{true, EchoTime::Quarter, 0.5, 0.2, 0.4}, ClipFilter{true, FilterArt::HighPass, 300.0, 0.4},
                             ClipDistortion{false, 0.6, 0.5, 1.0}, ClipEcho{true, EchoTime::Eighth, 0.3, 0.1, 0.2},
                             ClipHall{true, 0.5, 2.0, 0.4, 0.3}}};
    loop.channels[0].clips[0].effects = series;
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // seit S144: frozen am Clip (13); seit S140: die Spuren ueber der Zeit (12); seit S139: der Fader je Kanal (11); seit S136: Legato, Slide, Bend (10); S134: Strum und Artikulationen (9); S132: die Saite einer Note (8); S124: Muster ab 1 Takt (6), fxOn am Clip (7)
    const auto clipIn = [](const QJsonObject& root) {
        return root.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("clips")).toArray().at(0).toObject();
    };
    CHECK_FALSE(clipIn(json).contains(QStringLiteral("effects")));
    const QJsonArray path = clipIn(json).value(QStringLiteral("path")).toArray();
    CHECK(kinds(path) == QStringList{QStringLiteral("echo"), QStringLiteral("filter"), QStringLiteral("distortion"),
                                    QStringLiteral("echo"), QStringLiteral("reverb")});
    CHECK(path.at(1).toObject().value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
    CHECK(path.at(1).toObject().value(QStringLiteral("cutoff")).toDouble() == 300.0);  // in Hertz
    CHECK(path.at(1).toObject().value(QStringLiteral("resonance")).toDouble() == 0.4);
    CHECK(path.at(2).toObject().value(QStringLiteral("on")).toBool(true) == false);
    Loop loaded;
    QStringList report;
    REQUIRE(fromJson(json, loaded, {}, &report));
    CHECK(report.isEmpty());
    CHECK(loaded == loop);
    CHECK(loaded.channels[0].clips[0].effects == series);
    // jeder Baustein, der nachklingt, zaehlt: zwei Echos und der Hall
    ClipEffects oneEcho = series;
    oneEcho.series.erase(oneEcho.series.begin() + 3);
    CHECK(tailSeconds(series, 120.0) > tailSeconds(oneEcho, 120.0));

    // --- ein Baustein, den das Programm nicht kennt, faellt weg und steht im Bericht
    const auto withChain = [&](const QJsonArray& newChain, QStringList* message = nullptr) {
        QJsonObject clip = clipIn(json);
        clip[QStringLiteral("path")] = newChain;
        QJsonObject channel = json.value(QStringLiteral("channels")).toArray().at(0).toObject();
        channel[QStringLiteral("clips")] = QJsonArray{clip};
        QJsonObject root = json;
        root[QStringLiteral("channels")] = QJsonArray{channel};
        Loop fresh;
        REQUIRE(fromJson(root, fresh, {}, message));
        return fresh.channels[0].clips[0].effects;
    };
    QJsonArray foreign = path;
    foreign.insert(2, QJsonObject{{QStringLiteral("type"), QStringLiteral("autotune")}});
    report.clear();
    CHECK(withChain(foreign, &report) == series);
    CHECK(report == QStringList{QStringLiteral("Unknown effect 'autotune'")});

    // --- mehr als acht: nach dem achten abgeschnitten; Werte in ihren Grenzen
    QJsonArray longLength;
    for (int i = 0; i < 11; ++i) longLength.append(path.at(i % path.size()));
    CHECK(withChain(longLength).series.size() == 8);
    QJsonObject low = path.at(1).toObject();
    low[QStringLiteral("cutoff")] = 5.0;
    low[QStringLiteral("resonance")] = 3.0;
    QJsonObject high = low;
    high[QStringLiteral("cutoff")] = 99999.0;
    high[QStringLiteral("filterType")] = QStringLiteral("notch");  // unbekannt: der Tiefpass
    const ClipEffects limits = withChain(QJsonArray{low, high});
    REQUIRE(limits.series.size() == 2);
    CHECK(std::get<ClipFilter>(limits.series[0]) == ClipFilter{true, FilterArt::HighPass, kClipFilterHzMin, 1.0});
    CHECK(std::get<ClipFilter>(limits.series[1]) == ClipFilter{true, FilterArt::LowPass, kClipFilterHzMax, 1.0});
    CHECK(kClipFilterHzMin == 40.0);
    CHECK(kClipFilterHzMax == 18000.0);
}

TEST_CASE("Loop Signal path: a .lvloop up to version 4 reads its effects as Distortion; Echo; Reverb — every bundled one")
{
    // --- von Hand: das Feld `effects` der Fassungen 3 und 4 trug nur, was von der Vorgabe abwich
    Loop loop = oneClip();
    QJsonObject json = alsJson(loop);
    json[QStringLiteral("version")] = 4;
    {
        QJsonObject channel = json.value(QStringLiteral("channels")).toArray().at(0).toObject();
        QJsonObject clip = channel.value(QStringLiteral("clips")).toArray().at(0).toObject();
        clip[QStringLiteral("effects")] =
            QJsonObject{{QStringLiteral("reverb"), QJsonObject{{QStringLiteral("on"), true}, {QStringLiteral("decay"), 3.0}}},
                        {QStringLiteral("distortion"), QJsonObject{{QStringLiteral("on"), false}, {QStringLiteral("drive"), 0.8}}}};
        channel[QStringLiteral("clips")] = QJsonArray{clip};
        json[QStringLiteral("channels")] = QJsonArray{channel};
    }
    Loop old;
    QStringList report;
    REQUIRE(fromJson(json, old, {}, &report));
    CHECK(report.isEmpty());
    ClipDistortion distortion;  // aus, aber eingestellt: er steht in der Reihe
    distortion.drive = 0.8;
    ClipHall hall;
    hall.an = true;
    hall.seconds = 3.0;
    // kein Echo in der Datei: kein Baustein
    CHECK(old.channels[0].clips[0].effects == ClipEffects{{distortion, hall}});

    // --- jede mitgelieferte Datei: dieselbe Reihe, die ihre Clips bis Fassung 4 fest hatten
    int files = 0;
    int clipsChecked = 0;
    int withEffects = 0;
    // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W2 a)
    for (const QString& filePath : bundledLoops())
    {
        CAPTURE(filePath.toStdString());
        const QJsonObject root = readJson(filePath);
        REQUIRE(!root.isEmpty());
        Loop loaded;
        REQUIRE(loadLoop(filePath, loaded));
        ++files;
        const QJsonArray channels = root.value(QStringLiteral("channels")).toArray();
        REQUIRE(static_cast<int>(loaded.channels.size()) == channels.size());
        for (int k = 0; k < channels.size(); ++k)
        {
            const std::vector<LoopClip>& clips = loaded.channels[static_cast<std::size_t>(k)].clips;
            for (const QJsonValue& entry : channels.at(k).toObject().value(QStringLiteral("clips")).toArray())
            {
                const QJsonObject c = entry.toObject();
                if (c.contains(QStringLiteral("path"))) continue;  // schon Fassung 5: er traegt seine Reihe selbst
                const QString pattern = c.value(QStringLiteral("pattern")).toString();
                const int start = c.value(QStringLiteral("start")).toInt(0);
                CAPTURE(k);
                CAPTURE(start);
                const auto clip = std::find_if(clips.begin(), clips.end(), [&](const LoopClip& single) {
                    return single.pattern == pattern && single.startBar == start;
                });
                REQUIRE(clip != clips.end());
                const ClipEffects expected = fixedEffects(c.value(QStringLiteral("effects")).toObject());
                CHECK(clip->effects == expected);
                ++clipsChecked;
                if (!expected.series.empty()) ++withEffects;
            }
        }
        // schreiben und lesen ergeben dasselbe
        const QString basis = QFileInfo(filePath).absolutePath();
        Loop again;
        REQUIRE(fromJson(alsJson(loaded, basis), again, basis));
        CHECK(again == loaded);
    }
    MESSAGE(files << " Loops, " << clipsChecked << " clips up to version 4 checked, of these " << withEffects << " with effects");
    CHECK(files >= 20);
    CHECK(withEffects >= 5);  // die fuenf aus effects_demo.lvloop
}

// =============================================================================
// Stufe 16b: der Klangerzeuger rechnet die Reihe
// =============================================================================
// Dass die Reihe Filter, Drive, Envelope (und Distortion, Echo, Reverb am
// Clip) Wert fuer Wert ergibt, was vorher fest gerechnet wurde, belegt
// test_LoopWerte.cpp an jeder mitgelieferten Datei. Hier steht das Neue.

namespace
{

constexpr int kRate = 44100;

/// Der groesste Betrag der linken Seite in einem Stueck des Tons.
double peakIn(const Sound& sound, double fromMs, double toMs)
{
    const auto from = static_cast<std::size_t>(fromMs * kRate / 1000.0);
    const auto to = std::min(static_cast<std::size_t>(toMs * kRate / 1000.0), sound.data.size() / 2);
    double largest = 0.0;
    for (std::size_t f = from; f < to; ++f) largest = std::max(largest, static_cast<double>(std::abs(sound.data[2 * f])));
    return largest;
}

double sumOfMagnitudes(const std::vector<float>& data)
{
    double sum = 0.0;
    for (const float value : data) sum += std::abs(value);
    return sum;
}

/// Ein Instrument mit einer Schicht und dieser Reihe.
Instrument withChain(Oscillation oscillation, std::vector<LayerEffectBlock> series)
{
    Instrument instrument;
    Layer& layer = instrument.layers[0];
    layer.oscillation = oscillation;
    layer.attackMs = 5.0;
    layer.decayMs = 60.0;
    layer.hold = 0.2;
    layer.releaseMs = 100.0;
    layer.series = std::move(series);
    return instrument;
}

/// Ein Sinus von `hz` auf beiden Seiten.
std::vector<float> sineTone(double hz, int frames, float peak = 0.5f)
{
    std::vector<float> values(2 * static_cast<std::size_t>(frames));
    for (int f = 0; f < frames; ++f)
    {
        const auto value = static_cast<float>(peak * std::sin(2.0 * 3.14159265358979323846 * hz * f / kRate));
        values[static_cast<std::size_t>(2 * f)] = value;
        values[static_cast<std::size_t>(2 * f + 1)] = value;
    }
    return values;
}

/// Eine Kette ueber einen Ton rechnen, in Bloecken von `block` Abtastwerten.
std::vector<float> throughChain(const ClipEffects& effects, std::vector<float> values, int block = 441)
{
    ClipEffectChain chain;
    chain.setUp(effects, kRate, 120.0);
    const int frames = static_cast<int>(values.size() / 2);
    for (int position = 0; position < frames; position += block)
        chain.compute(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(block, frames - position));
    return values;
}

/// Eine feste Rechenarbeit, gegen die sich eine Messung vergleichen laesst:
/// drosselt der Rechner, dauert auch sie laenger (S106).
double clockProbeMs()
{
    const auto start = std::chrono::steady_clock::now();
    volatile double sum = 0.0;
    for (int i = 1; i <= 4'000'000; ++i) sum = sum + std::sqrt(static_cast<double>(i));
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

TEST_CASE("Loop Signal path: the layer computes its chain — the order can be heard; two filters filter twice")
{
    // --- Drive vor oder hinter der Envelope (K2 a): hinter ihr verzerrt er den schon leisen
    //     Ton weniger hart, hebt ihn aber an — im gehaltenen Teil ist der Ton viel lauter
    const Instrument before = withChain(Oscillation::Sinus, {LayerDrive{0.8}, LayerEnvelope{}});
    const Instrument behind = withChain(Oscillation::Sinus, {LayerEnvelope{}, LayerDrive{0.8}});
    const Sound toneBefore = renderTone(before, 57, 600.0, kRate);
    const Sound toneAfter = renderTone(behind, 57, 600.0, kRate);
    REQUIRE(toneBefore.frames() == toneAfter.frames());
    // gehalten wird bei 0,2: davor 0,5 * 0,2 = 0,1; dahinter 0,5 * tanh(6,4 * 0,2) / tanh(6,4) = 0,43
    CHECK(peakIn(toneBefore, 400.0, 600.0) == doctest::Approx(0.1).epsilon(0.02));
    CHECK(peakIn(toneAfter, 400.0, 600.0) == doctest::Approx(0.428).epsilon(0.02));
    // der Ton endet, wo die Envelope auch steht: ihr letzter Wert ist winzig, Drive hebt ihn kaum
    CHECK(std::abs(toneAfter.data.back()) < 1.0e-5f);

    // --- ein offener Filter und ein Drive mit 0 tun nichts: dieselben Werte wie ohne sie
    const Instrument simple = withChain(Oscillation::Sawtooth, {LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0}, LayerEnvelope{}});
    const Instrument withNothing =
        withChain(Oscillation::Sawtooth, {LayerDrive{0.0}, LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0},
                                     LayerFilter{FilterArt::HighPass, 0.0, 5.0, 0.7}, LayerEnvelope{}, LayerDrive{0.0}});
    CHECK(renderTone(withNothing, 60, 300.0, kRate).data == renderTone(simple, 60, 300.0, kRate).data);

    // --- zwei Filter (der Clap aus §4h): Rauschen durch Hochpass und Tiefpass ist ein Band —
    //     weniger als durch einen der beiden allein, und zweimal derselbe filtert steiler
    const LayerFilter high{FilterArt::HighPass, 4.0, 0.0, 0.0};
    const LayerFilter low{FilterArt::LowPass, 8.0, 0.0, 0.0};
    const auto noise = [&](std::vector<LayerEffectBlock> series) {
        return sumOfMagnitudes(renderTone(withChain(Oscillation::WhiteNoise, std::move(series)), 69, 300.0, kRate).data);
    };
    const double highOnly = noise({high, LayerEnvelope{}});
    const double lowOnly = noise({low, LayerEnvelope{}});
    const double band = noise({high, low, LayerEnvelope{}});
    const double twiceLow = noise({low, low, LayerEnvelope{}});
    CHECK(band < highOnly * 0.9);
    CHECK(band < lowOnly * 0.9);
    CHECK(twiceLow < lowOnly * 0.95);
    CHECK(band > 0.0);

    // --- ein Filter hinter der Envelope schwingt nach: der Ton endet trotzdem bei null
    const Instrument filterLast =
        withChain(Oscillation::Sawtooth, {LayerEnvelope{}, LayerFilter{FilterArt::Bandpass, 2.0, 0.0, 0.9}});
    const Sound rear = renderTone(filterLast, 45, 200.0, kRate);
    CHECK(rear.data.back() == 0.0f);
    CHECK(rear.data[rear.data.size() - 2] == 0.0f);
    CHECK(peakIn(rear, 0.0, 200.0) > 0.01);
    const Instrument filterFirst =
        withChain(Oscillation::Sawtooth, {LayerFilter{FilterArt::Bandpass, 2.0, 0.0, 0.9}, LayerEnvelope{}});
    CHECK(renderTone(filterFirst, 45, 200.0, kRate).data != rear.data);

    // --- die Saite hatte nie einen Filter: sie ueberspringt die der Reihe weiter; Drive wirkt
    const Instrument stringIndex = withChain(Oscillation::String, {LayerEnvelope{}});
    const Instrument stringFilter = withChain(Oscillation::String, {LayerFilter{FilterArt::LowPass, 1.0, 0.0, 0.5}, LayerEnvelope{}});
    const Instrument stringDrive = withChain(Oscillation::String, {LayerDrive{0.6}, LayerEnvelope{}});
    CHECK(renderTone(stringFilter, 52, 300.0, kRate).data == renderTone(stringIndex, 52, 300.0, kRate).data);
    CHECK(renderTone(stringDrive, 52, 300.0, kRate).data != renderTone(stringIndex, 52, 300.0, kRate).data);

    // --- eine Aufnahme hat zwei Seiten: jeder Filter der Reihe fuehrt je Seite sein Gedaechtnis —
    //     das belegt test_LoopSample.cpp am Filter; hier nur: derselbe Aufruf, dieselben Werte
    const Instrument full = withChain(Oscillation::Square, {high, LayerDrive{0.5}, low, LayerEnvelope{}, LayerDrive{0.2},
                                                           LayerFilter{FilterArt::Bandpass, 3.0, 2.0, 0.4}, low, high});
    CHECK(full.layers[0].series.size() == static_cast<std::size_t>(kEffectBlocksMax));
    CHECK(renderTone(full, 60, 250.0, kRate).data == renderTone(full, 60, 250.0, kRate).data);
    CHECK(renderTone(full, 60, 250.0, kRate).data.back() == 0.0f);
}

TEST_CASE("Loop Signal path: the chain on the clip computes in free order — and the filter in hertz")
{
    const int frames = 2 * kRate;  // zwei Sekunden: bei 120 BPM vier Viertel
    std::vector<float> strike(2 * static_cast<std::size_t>(frames), 0.0f);
    for (int f = 0; f < 2000; ++f)  // ein kurzer Ton am Anfang, danach Stille
    {
        const auto value = static_cast<float>(0.4 * std::sin(2.0 * 3.14159265358979323846 * 330.0 * f / kRate));
        strike[static_cast<std::size_t>(2 * f)] = value;
        strike[static_cast<std::size_t>(2 * f + 1)] = value;
    }
    const ClipDistortion distortion{true, 0.8, 1.0, 1.0};
    const ClipEcho quarter{true, EchoTime::Quarter, 0.5, 0.0, 0.5};
    const ClipEcho sixteenth{true, EchoTime::Sixteenth, 0.4, 0.0, 0.5};

    // --- die Reihenfolge: Distortion vor dem Echo verzerrt nur den Schlag, dahinter auch jede
    //     Wiederholung — die leisen Wiederholungen werden dann angehoben
    const std::vector<float> distortionFirst = throughChain({{distortion, quarter}}, strike);
    const std::vector<float> echoFirst = throughChain({{quarter, distortion}}, strike);
    CHECK(distortionFirst != echoFirst);
    const auto late = [&](const std::vector<float>& values) {
        // ab der zweiten Wiederholung (sie liegt bei 1 s, die dritte bei 1,5 s)
        return sumOfMagnitudes(std::vector<float>(values.begin() + 2 * static_cast<std::ptrdiff_t>(0.9 * kRate), values.end()));
    };
    CHECK(late(echoFirst) > late(distortionFirst) * 1.5);

    // --- jeder Baustein beliebig oft: zwei Echos rechnen beide
    const std::vector<float> oneEcho = throughChain({{quarter}}, strike);
    const std::vector<float> twoEchoes = throughChain({{quarter, sixteenth}}, strike);
    CHECK(twoEchoes != oneEcho);
    // zwischen Schlag und erster Viertel-Wiederholung (0,5 s) ist mit einem Echo Stille, mit zweien nicht
    const auto gap = [&](const std::vector<float>& values) {
        return sumOfMagnitudes(std::vector<float>(values.begin() + 2 * static_cast<std::ptrdiff_t>(0.1 * kRate),
                                                values.begin() + 2 * static_cast<std::ptrdiff_t>(0.45 * kRate)));
    };
    CHECK(gap(oneEcho) == 0.0);
    CHECK(gap(twoEchoes) > 1.0);

    // --- ein ausgeschalteter Baustein steht in der Reihe und wird uebersprungen
    ClipDistortion out = distortion;
    out.an = false;
    ClipFilter filterOff{false, FilterArt::HighPass, 5000.0, 0.5};
    CHECK(throughChain({{out, quarter, filterOff}}, strike) == oneEcho);

    // --- der Filter: die Grenze in Hertz, gleich welche Note gespielt wird
    const std::vector<float> lowTone = sineTone(200.0, frames);
    const auto level = [&](const ClipFilter& filter, const std::vector<float>& tone) {
        const std::vector<float> out = throughChain({{filter}}, tone);
        // die zweite Haelfte: der Filter ist eingeschwungen
        return sumOfMagnitudes(std::vector<float>(out.begin() + frames, out.end())) /
               sumOfMagnitudes(std::vector<float>(tone.begin() + frames, tone.end()));
    };
    CHECK(level({true, FilterArt::HighPass, 2000.0, 0.0}, lowTone) < 0.02);  // 200 Hz unter 2 kHz: 40 dB weg
    CHECK(level({true, FilterArt::LowPass, 2000.0, 0.0}, lowTone) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(level({true, FilterArt::Bandpass, 200.0, 0.5}, lowTone) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(level({true, FilterArt::Bandpass, 4000.0, 0.5}, lowTone) < 0.05);
    CHECK(level({true, FilterArt::LowPass, 100.0, 0.0}, sineTone(1000.0, frames)) < 0.02);
    // Resonance betont die Grenze: ein Ton genau dort kommt mit ihr lauter heraus als ohne
    const std::vector<float> atLimit = sineTone(1000.0, frames, 0.2f);
    CHECK(level({true, FilterArt::LowPass, 1000.0, 0.8}, atLimit) > level({true, FilterArt::LowPass, 1000.0, 0.0}, atLimit) * 1.5);
    // gleich in welchen Bloecken gerechnet wird
    const ClipEffects all{{ClipFilter{true, FilterArt::Bandpass, 800.0, 0.6}, sixteenth, distortion,
                            ClipFilter{true, FilterArt::LowPass, 3000.0, 0.2}, ClipHall{true, 0.5, 1.0, 0.4, 0.3}}};
    CHECK(throughChain(all, strike, 441) == throughChain(all, strike, 64));
    CHECK(throughChain(all, strike, 441) == throughChain(all, strike, frames));

    // --- der Nachklang ueberlebt, wenn ein Baustein anderer Art dazukommt: der erste Echo hier
    //     gehoert zum ersten Echo dort
    ClipEffectChain old;
    old.setUp({{quarter}}, kRate, 120.0);
    std::vector<float> start(strike.begin(), strike.begin() + 2 * 4410);
    old.compute(start.data(), 4410);
    ClipEffectChain fresh;
    fresh.setUp({{filterOff, quarter}}, kRate, 120.0);
    fresh.apply(old);
    std::vector<float> silence(2 * static_cast<std::size_t>(frames), 0.0f);
    fresh.compute(silence.data(), frames);
    CHECK(sumOfMagnitudes(silence) > 1.0);  // das Echo des Schlags kommt noch
    ClipEffectChain emptyLoop;
    emptyLoop.setUp({{filterOff, quarter}}, kRate, 120.0);
    std::vector<float> nothing(2 * static_cast<std::size_t>(frames), 0.0f);
    emptyLoop.compute(nothing.data(), frames);
    CHECK(sumOfMagnitudes(nothing) < 1.0e-6);  // ohne uebernommenes Gedaechtnis: Stille (bis auf den Schutz vor Denormalen)

    // --- der Clip klingt mit einem Filter mit Resonanz etwas laenger nach
    CHECK(tailSeconds({{ClipFilter{true, FilterArt::LowPass, 40.0, 1.0}}}, 120.0) > 0.3);
    CHECK(tailSeconds({{ClipFilter{true, FilterArt::LowPass, 5000.0, 0.0}}}, 120.0) < 0.01);
    CHECK(tailSeconds({{filterOff}}, 120.0) == 0.0);
}

TEST_CASE("Loop Signal path measurement: eight effect blocks on the layer and on the clip — the compute time")
{
    // Drei Laeufe je Stellung, davor und danach die Taktprobe: dauert sie laenger als sonst,
    // hat der Rechner gedrosselt und die Zahl gilt nicht. Geprueft wird nur, dass es traegt.
    const LayerFilter filter{FilterArt::Bandpass, 3.0, 2.0, 0.4};
    Instrument one = withChain(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, LayerEnvelope{}});
    Instrument acht = withChain(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, filter, LayerDrive{0.3}, filter, LayerEnvelope{},
                                                   filter, LayerDrive{0.3}});
    for (Instrument* instrument : {&one, &acht})
    {
        instrument->layers[0].voices = 3;
        instrument->layers[0].releaseMs = 1000.0;
    }
    const auto measureTone = [&](const std::string& name, const Instrument& instrument) {
        double best = 1.0e30;
        for (int run = 1; run <= 3; ++run)
        {
            const double before = clockProbeMs();
            const auto start = std::chrono::steady_clock::now();
            const Sound sound = renderTone(instrument, 60, 1000.0, kRate);  // zwei Sekunden Ton
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            const double seconds = static_cast<double>(sound.frames()) / kRate;
            best = std::min(best, ms / seconds);
            MESSAGE(name << ", run " << run << ": " << ms << " ms for " << seconds << " s tone = " << ms / seconds
                         << " ms per second; clock probe before " << before << " ms, after " << after << " ms");
        }
        return best;
    };
    const double layerOne = measureTone("Schicht mit Filter, Drive, Envelope", one);
    const double layerEight = measureTone("Schicht mit acht Bausteinen (vier Filter, drei Drive)", acht);
    // ein Ton wird vorab gerechnet, nicht im Ton-Thread: er darf dauern, aber nicht ewig
    CHECK(layerEight < 1000.0);
    MESSAGE("Layer: eight effect blocks cost " << layerEight / layerOne << "x the old chain");

    const int seconds = 5;
    const int frames = seconds * kRate;
    std::vector<float> tone(2 * static_cast<std::size_t>(frames));
    std::uint32_t sequence = 12345u;
    for (float& value : tone)
    {
        sequence = sequence * 1664525u + 1013904223u;
        value = (static_cast<float>(sequence >> 8) / 8388608.0f - 1.0f) * 0.5f;
    }
    const ClipHall hall{true, 0.5, 1.8, 0.4, 0.25};
    const ClipEffects oldChain{{ClipDistortion{true, 0.3, 0.5, 1.0}, ClipEcho{true, EchoTime::DottedEighth, 0.4, 0.3, 0.35}, hall}};
    const ClipEffects achtHall{{hall, hall, hall, hall, hall, hall, hall, hall}};
    const ClipFilter clipFilter{true, FilterArt::LowPass, 2000.0, 0.3};
    const ClipEffects achtFilter{{clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter}};
    const auto measureChain = [&](const std::string& name, const ClipEffects& effects) {
        double best = 1.0e30;
        for (int run = 1; run <= 3; ++run)
        {
            ClipEffectChain chain;
            chain.setUp(effects, kRate, 120.0);
            std::vector<float> values = tone;
            const double before = clockProbeMs();
            const auto start = std::chrono::steady_clock::now();
            for (int position = 0; position < frames; position += 441)
                chain.compute(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(441, frames - position));
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            best = std::min(best, ms / seconds);
            MESSAGE(name << ", run " << run << ": " << ms / seconds << " ms per second of tone (" << ms / seconds / 10.0
                         << " % of a core); clock probe before " << before << " ms, after " << after << " ms");
        }
        return best;
    };
    const double old = measureChain("Clip mit Distortion, Echo, Reverb", oldChain);
    const double reverbs = measureChain("Clip mit acht Reverb", achtHall);
    const double filterChain = measureChain("Clip mit acht Filtern", achtFilter);
    // die Kette rechnet im Ton-Thread: sie muss schneller sein, als der Ton laeuft
    CHECK(old < 1000.0);
    CHECK(reverbs < 1000.0);
    CHECK(filterChain < 1000.0);
}

TEST_CASE("Loop instrument measurement: a tone with one; four; six and eight layers — compute time and peak")
{
    // Frage Patrik (S114, S120): kann ein Instrument mehr als vier Schichten tragen? `rendereTon`
    // rechnet, was im Instrument steht — die Grenze `kSchichtenMax` setzen die Datei und der
    // Creator. Jede Schicht hier ist eine teure: Saege, drei Stimmen, Filter, Drive, ein langer
    // Ausklang. Drei Laeufe je Zahl mit der Taktprobe; geprueft wird nur, dass es traegt.
    const LayerFilter filter{FilterArt::LowPass, 6.0, 2.0, 0.2};
    Instrument templateValue = withChain(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, LayerEnvelope{}});
    templateValue.layers[0].voices = 3;
    templateValue.layers[0].detuneCent = 8.0;
    templateValue.layers[0].releaseMs = 1000.0;
    const int offset[8] = {0, 12, 7, -12, 19, 4, 24, -5};
    double one = 0.0;
    for (const int number : {1, 4, 6, 8})
    {
        Instrument instrument = templateValue;
        instrument.layers.resize(static_cast<std::size_t>(number), templateValue.layers[0]);
        for (int i = 0; i < number; ++i) instrument.layers[static_cast<std::size_t>(i)].offsetSemitones = offset[i];
        double best = 1.0e30;
        float peak = 0.0f;
        for (int run = 1; run <= 3; ++run)
        {
            const double before = clockProbeMs();
            const auto start = std::chrono::steady_clock::now();
            const Sound sound = renderTone(instrument, 60, 1000.0, kRate);  // zwei Sekunden Ton
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            const double seconds = static_cast<double>(sound.frames()) / kRate;
            best = std::min(best, ms / seconds);
            for (const float value : sound.data) peak = std::max(peak, std::abs(value));
            MESSAGE(number << " layers, run " << run << ": " << ms << " ms for " << seconds << " s tone = " << ms / seconds
                         << " ms per second; clock probe before " << before << " ms, after " << after << " ms");
        }
        if (number == 1) one = best;
        // ein Ton wird vorab gerechnet, nicht im Ton-Thread: er darf dauern, aber nicht ewig
        CHECK(best < 1000.0);
        // die Schichten werden addiert: mit jeder waechst die Spitze, wenn keiner die Level zuruecknimmt
        MESSAGE(number << " layers: " << best << " ms per second of tone, that is " << best / one
                     << "x one layer; peak of the tone " << peak << " (every Level at 1)");
    }
}
