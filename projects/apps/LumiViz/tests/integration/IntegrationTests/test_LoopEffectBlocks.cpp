/**
 ****************************************************************************************
 * @file   test_LoopEffectBlocks.cpp
 * @brief  Loop, stage 16a: Signal path — the chain of effect blocks at the layer
 *         of an instrument and at the clip, `.lvinst` version 7, `.lvloop` version 5
 *         (docs/audio/Loop_Konzept.md §4j; decisions Patrik S117: K1 a to K4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Only model and files: without sound, without a window, without a Qt application. The
 * evidence of the stage: every bundled `.lvinst` and `.lvloop` reads as the
 * chain it had fixed until then — Filter, Drive, Envelope at the
 * layer, Distortion, Echo, Reverb at the clip. The test reads the files from
 * the repo (`asset/loop`); whoever adds one does not need to change anything here.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Effects.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include "LoopWithoutEngine.hpp"  // repoRoot, bundledLoops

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

template <class Kind>
bool actual(const LayerEffectBlock& effectBlock)
{
    return std::holds_alternative<Kind>(effectBlock);
}

/// The chain a layer had fixed up to version 6: Filter (if Cutoff is
/// above 0), Drive (if above 0), Envelope — from the flat fields.
std::vector<LayerEffectBlock> fixedChain(const QJsonObject& layer)
{
    std::vector<LayerEffectBlock> series;
    const double cutoff = layer.value(QStringLiteral("filterCutoff")).toDouble(0.0);
    if (cutoff > 0.0)
    {
        const QString kind = layer.value(QStringLiteral("filterType")).toString();
        series.emplace_back(LayerFilter{kind == QStringLiteral("highpass")   ? FilterKind::HighPass
                                         : kind == QStringLiteral("bandpass") ? FilterKind::Bandpass
                                                                             : FilterKind::LowPass,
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

/// The chain a clip had fixed up to version 4: what stood in `effects`,
/// in the order Distortion, Echo, Reverb.
ClipEffects fixedEffects(const QJsonObject& effects)
{
    ClipEffects e;
    if (const QJsonValue value = effects.value(QStringLiteral("distortion")); value.isObject())
    {
        const QJsonObject v = value.toObject();
        ClipDistortion w;
        w.on = v.value(QStringLiteral("on")).toBool(false);
        w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
        w.tone = v.value(QStringLiteral("tone")).toDouble(w.tone);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    if (const QJsonValue value = effects.value(QStringLiteral("echo")); value.isObject())
    {
        const QJsonObject v = value.toObject();
        ClipEcho w;
        w.on = v.value(QStringLiteral("on")).toBool(false);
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
        w.on = v.value(QStringLiteral("on")).toBool(false);
        w.size = v.value(QStringLiteral("size")).toDouble(w.size);
        w.seconds = v.value(QStringLiteral("decay")).toDouble(w.seconds);
        w.damping = v.value(QStringLiteral("damping")).toDouble(w.damping);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    return e;
}

/// A loop with one pattern and one clip in it.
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
    // Decisions Patrik S117: K2 a (Filter and Drive any number of times, Envelope exactly once), K4 a (eight)
    CHECK(kEffectBlocksMax == 8);
    Layer fresh;
    REQUIRE(fresh.series.size() == 1);
    CHECK(actual<LayerEnvelope>(fresh.series[0]));
    CHECK(fresh.filter() == LayerFilter{});  // no filter: the default, open
    CHECK(fresh.filter().partial == 0.0);
    CHECK(fresh.drive().value == 0.0);
    CHECK(fresh.series.size() == 1);  // reading creates nothing

    // --- the first Filter and the first Drive go to their place in the old order
    fresh.fetchDrive().value = 0.4;
    fresh.fetchFilter().partial = 3.0;
    REQUIRE(fresh.series.size() == 3);
    CHECK(actual<LayerFilter>(fresh.series[0]));
    CHECK(actual<LayerDrive>(fresh.series[1]));
    CHECK(actual<LayerEnvelope>(fresh.series[2]));
    fresh.fetchFilter().resonance = 0.2;  // getting it once more is the same one
    fresh.fetchDrive().value = 0.5;
    CHECK(fresh.series.size() == 3);
    CHECK(fresh.filter() == LayerFilter{FilterKind::LowPass, 3.0, 0.0, 0.2});
    CHECK(fresh.drive().value == 0.5);

    // --- sanitizing: more than eight are dropped, the Envelope never
    std::vector<LayerEffectBlock> many;
    for (int i = 0; i < 12; ++i) many.emplace_back(LayerDrive{0.05 * i});
    many.emplace_back(LayerEnvelope{});
    sanitizeChain(many);
    REQUIRE(many.size() == 8);
    CHECK(actual<LayerEnvelope>(many[7]));
    CHECK(std::count_if(many.begin(), many.end(), actual<LayerDrive>) == 7);
    CHECK(std::get<LayerDrive>(many[6]).value == doctest::Approx(0.3));  // the first seven stay

    // --- of several Envelopes the first one stays; if it is missing, it goes to the end
    std::vector<LayerEffectBlock> doubled = {LayerEnvelope{}, LayerDrive{0.1}, LayerEnvelope{}, LayerFilter{}};
    sanitizeChain(doubled);
    REQUIRE(doubled.size() == 3);
    CHECK(actual<LayerEnvelope>(doubled[0]));
    CHECK(actual<LayerDrive>(doubled[1]));
    CHECK(actual<LayerFilter>(doubled[2]));
    std::vector<LayerEffectBlock> emptyLoop;
    sanitizeChain(emptyLoop);
    CHECK(emptyLoop == std::vector<LayerEffectBlock>{LayerEnvelope{}});

    // --- values within their limits
    std::vector<LayerEffectBlock> wild = {LayerFilter{static_cast<FilterKind>(9), 999.0, -1.0, 5.0}, LayerDrive{7.0}};
    sanitizeChain(wild);
    REQUIRE(wild.size() == 3);
    CHECK(std::get<LayerFilter>(wild[0]) == LayerFilter{FilterKind::LowPass, 64.0, 0.0, 1.0});
    CHECK(std::get<LayerDrive>(wild[1]).value == 1.0);
}

TEST_CASE("Loop Signal path: .lvinst version 7 — the chain is in the file in any order")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Instrument instrument;
    instrument.title = QStringLiteral("Path");
    // two Filters, Drive behind the Envelope: what the fixed order could not do
    instrument.layers[0].series = {LayerFilter{FilterKind::HighPass, 2.5, 1.0, 0.3}, LayerEnvelope{}, LayerDrive{0.4},
                                     LayerFilter{FilterKind::Bandpass, 6.0, 0.0, 0.5}};
    instrument.layers.push_back(Layer{});  // a new layer: only Envelope

    const QJsonObject json = asJson(instrument);
    CHECK(kInstrumentFormatVersion >= 7);  // the chain exists since version 7; the latest one is written (since stage
                                           // 18: 8)
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonArray layers = json.value(QStringLiteral("layers")).toArray();
    REQUIRE(layers.size() == 2);
    const QJsonObject first = layers.at(0).toObject();
    // the flat fields up to version 6 no longer exist; the envelope stays at the layer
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

    // --- there and back, as JSON and as a file
    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == instrument);
    const QString filePath = folder.filePath(QStringLiteral("path.lvinst"));
    REQUIRE(saveInstrument(instrument, filePath));
    Instrument fromFile;
    REQUIRE(loadInstrument(filePath, fromFile));
    fromFile.name = instrument.name;
    CHECK(fromFile == instrument);

    // --- an effect block the program does not know is dropped; the rest stays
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
    // --- more than eight: cut off after the eighth — the Envelope stays
    QJsonArray longLength;
    for (int i = 0; i < 10; ++i)
        longLength.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 0.1}});
    longLength.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}});
    const std::vector<LayerEffectBlock> shortened = withChain(longLength);
    REQUIRE(shortened.size() == 8);
    CHECK(actual<LayerEnvelope>(shortened[7]));
    // --- an empty chain or one without an Envelope gets it
    CHECK(withChain(QJsonArray{}) == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // --- the program does not read a version from tomorrow
    QJsonObject tomorrow = json;
    tomorrow[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool tooNew = false;
    CHECK_FALSE(fromJson(tomorrow, loaded, &tooNew));
    CHECK(tooNew);
}

TEST_CASE("Loop Signal path: a .lvinst up to version 6 reads as Filter; Drive; Envelope — every bundled one")
{
    // --- by hand: the flat fields of version 6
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
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterKind::HighPass, 4.0, 2.0, 0.25},
                                                                 LayerDrive{0.3}, LayerEnvelope{}});
    // a Filter with Cutoff 0 and a Drive with 0 did nothing: they do not become an effect block (K2 a)
    layer[QStringLiteral("filterCutoff")] = 0.0;
    layer[QStringLiteral("drive")] = 0.0;
    root[QStringLiteral("layers")] = QJsonArray{layer};
    REQUIRE(fromJson(root, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // only Drive
    layer[QStringLiteral("drive")] = 0.6;
    root[QStringLiteral("layers")] = QJsonArray{layer};
    REQUIRE(fromJson(root, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerDrive{0.6}, LayerEnvelope{}});
    // version 1 is flat: the same fields at the root
    QJsonObject flat{{QStringLiteral("format"), QStringLiteral("lumiviz-instrument")},
                      {QStringLiteral("version"), 1},
                      {QStringLiteral("filterCutoff"), 3.0},
                      {QStringLiteral("drive"), 0.2}};
    REQUIRE(fromJson(flat, old));
    CHECK(old.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterKind::LowPass, 3.0, 0.0, 0.0},
                                                                 LayerDrive{0.2}, LayerEnvelope{}});

    // --- every bundled file: the same chain it had fixed up to version 6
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
            if (s.contains(QStringLiteral("path"))) continue;  // already version 7: it carries its chain itself
            CHECK(series == fixedChain(s));
            ++layersChecked;
            if (actual<LayerFilter>(series[0])) ++withFilter;
            if (std::any_of(series.begin(), series.end(), actual<LayerDrive>)) ++withDrive;
        }
        // writing and reading yield the same
        Instrument again;
        again.name = instrument.name;
        REQUIRE(fromJson(asJson(instrument), again));
        CHECK(again == instrument);
    }
    MESSAGE(files.size() << " instruments, " << layersChecked << " layers up to version 6 checked, of these " << withFilter
                           << " with Filter, " << withDrive << " with Drive");
    CHECK(withFilter > 0);
    CHECK(withDrive > 0);
}

TEST_CASE("Loop Signal path: a clip carries a chain — .lvloop version 5 with the filter as the fourth effect block")
{
    // Decisions Patrik S117: K3 a (Filter, Distortion, Echo, Reverb, any number of times, free order), K4 a (eight)
    ClipEffects emptyLoop;
    CHECK(emptyLoop.series.empty());
    CHECK_FALSE(emptyLoop.anyOn());
    CHECK(emptyLoop.first<ClipHall>() == nullptr);
    CHECK(emptyLoop.value<ClipHall>() == ClipHall{});  // the default, switched off
    CHECK(emptyLoop.series.empty());                   // reading creates nothing

    // --- the first of each kind goes to its place in the old order, the Filter before it
    ClipEffects fetched;
    fetched.fetch<ClipHall>().on = true;
    fetched.fetch<ClipDistortion>().drive = 0.8;
    fetched.fetch<ClipFilter>().hz = 500.0;
    fetched.fetch<ClipEcho>().mix = 0.1;
    fetched.fetch<ClipHall>().mix = 0.5;  // getting it once more is the same one
    REQUIRE(fetched.series.size() == 4);
    CHECK(std::holds_alternative<ClipFilter>(fetched.series[0]));
    CHECK(std::holds_alternative<ClipDistortion>(fetched.series[1]));
    CHECK(std::holds_alternative<ClipEcho>(fetched.series[2]));
    CHECK(std::holds_alternative<ClipHall>(fetched.series[3]));
    CHECK(fetched.anyOn());  // only the reverb is on

    // --- the file: a free order, two echoes, one effect block switched off
    Loop loop = oneClip();
    const ClipEffects series{{ClipEcho{true, EchoTime::Quarter, 0.5, 0.2, 0.4}, ClipFilter{true, FilterKind::HighPass, 300.0, 0.4},
                             ClipDistortion{false, 0.6, 0.5, 1.0}, ClipEcho{true, EchoTime::Eighth, 0.3, 0.1, 0.2},
                             ClipHall{true, 0.5, 2.0, 0.4, 0.3}}};
    loop.channels[0].clips[0].effects = series;
    const QJsonObject json = asJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // since S144: frozen at the clip (13);
                                                                                 // since S140: the lanes over time (12);
                                                                                 // since S139: the fader per channel (11);
                                                                                 // since S136: legato, slide, bend (10);
                                                                                 // S134: strum and articulations (9); S132:
                                                                                 // the string of a note (8); S124: patterns
                                                                                 // from 1 bar (6), fxOn at the clip (7)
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
    // every effect block with a tail counts: two echoes and the reverb
    ClipEffects oneEcho = series;
    oneEcho.series.erase(oneEcho.series.begin() + 3);
    CHECK(tailSeconds(series, 120.0) > tailSeconds(oneEcho, 120.0));

    // --- an effect block the program does not know is dropped and is listed in the report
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

    // --- more than eight: cut off after the eighth; values within their limits
    QJsonArray longLength;
    for (int i = 0; i < 11; ++i) longLength.append(path.at(i % path.size()));
    CHECK(withChain(longLength).series.size() == 8);
    QJsonObject low = path.at(1).toObject();
    low[QStringLiteral("cutoff")] = 5.0;
    low[QStringLiteral("resonance")] = 3.0;
    QJsonObject high = low;
    high[QStringLiteral("cutoff")] = 99999.0;
    high[QStringLiteral("filterType")] = QStringLiteral("notch");  // unknown: the low-pass
    const ClipEffects limits = withChain(QJsonArray{low, high});
    REQUIRE(limits.series.size() == 2);
    CHECK(std::get<ClipFilter>(limits.series[0]) == ClipFilter{true, FilterKind::HighPass, kClipFilterHzMin, 1.0});
    CHECK(std::get<ClipFilter>(limits.series[1]) == ClipFilter{true, FilterKind::LowPass, kClipFilterHzMax, 1.0});
    CHECK(kClipFilterHzMin == 40.0);
    CHECK(kClipFilterHzMax == 18000.0);
}

TEST_CASE("Loop Signal path: a .lvloop up to version 4 reads its effects as Distortion; Echo; Reverb — every bundled one")
{
    // --- by hand: the field `effects` of versions 3 and 4 carried only what differed from the default
    Loop loop = oneClip();
    QJsonObject json = asJson(loop);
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
    ClipDistortion distortion;  // off, but adjusted: it is in the chain
    distortion.drive = 0.8;
    ClipHall hall;
    hall.on = true;
    hall.seconds = 3.0;
    // no echo in the file: no effect block
    CHECK(old.channels[0].clips[0].effects == ClipEffects{{distortion, hall}});

    // --- every bundled file: the same chain its clips had fixed up to version 4
    int files = 0;
    int clipsChecked = 0;
    int withEffects = 0;
    // only the bundled ones (asset/Asset.cmake), no working files (S129, W2 a)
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
                if (c.contains(QStringLiteral("path"))) continue;  // already version 5: it carries its chain itself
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
        // writing and reading yield the same
        const QString basis = QFileInfo(filePath).absolutePath();
        Loop again;
        REQUIRE(fromJson(asJson(loaded, basis), again, basis));
        CHECK(again == loaded);
    }
    MESSAGE(files << " Loops, " << clipsChecked << " clips up to version 4 checked, of these " << withEffects << " with effects");
    CHECK(files >= 20);
    CHECK(withEffects >= 5);  // the five from effects_demo.lvloop
}

// =============================================================================
// Stage 16b: the sound generator computes the chain
// =============================================================================
// That the chain Filter, Drive, Envelope (and Distortion, Echo, Reverb at the
// clip) yields value for value what was computed in a fixed way before is shown by
// test_LoopValues.cpp on every bundled file. Here is what is new.

namespace
{

constexpr int kRate = 44100;

/// The largest magnitude of the left side in a section of the tone.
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

/// An instrument with one layer and this chain.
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

/// A sine of `hz` on both sides.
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

/// Compute a chain over a tone, in blocks of `block` samples.
std::vector<float> throughChain(const ClipEffects& effects, std::vector<float> values, int block = 441)
{
    ClipEffectChain chain;
    chain.setUp(effects, kRate, 120.0);
    const int frames = static_cast<int>(values.size() / 2);
    for (int position = 0; position < frames; position += block)
        chain.compute(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(block, frames - position));
    return values;
}

/// A fixed amount of computing against which a measurement can be compared:
/// if the computer throttles, it takes longer as well (S106).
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
    // --- Drive before or behind the Envelope (K2 a): behind it, it distorts the already soft
    //     tone less hard, but raises it — in the held part the tone is much louder
    const Instrument before = withChain(Oscillation::Sine, {LayerDrive{0.8}, LayerEnvelope{}});
    const Instrument behind = withChain(Oscillation::Sine, {LayerEnvelope{}, LayerDrive{0.8}});
    const Sound toneBefore = renderTone(before, 57, 600.0, kRate);
    const Sound toneAfter = renderTone(behind, 57, 600.0, kRate);
    REQUIRE(toneBefore.frames() == toneAfter.frames());
    // it is held at 0.2: before it 0.5 * 0.2 = 0.1; behind it 0.5 * tanh(6.4 * 0.2) / tanh(6.4) = 0.43
    CHECK(peakIn(toneBefore, 400.0, 600.0) == doctest::Approx(0.1).epsilon(0.02));
    CHECK(peakIn(toneAfter, 400.0, 600.0) == doctest::Approx(0.428).epsilon(0.02));
    // the tone ends wherever the Envelope is placed: its last value is tiny, Drive hardly raises it
    CHECK(std::abs(toneAfter.data.back()) < 1.0e-5f);

    // --- an open Filter and a Drive with 0 do nothing: the same values as without them
    const Instrument simple = withChain(Oscillation::Sawtooth, {LayerFilter{FilterKind::LowPass, 3.0, 0.0, 0.0}, LayerEnvelope{}});
    const Instrument withNothing =
        withChain(Oscillation::Sawtooth, {LayerDrive{0.0}, LayerFilter{FilterKind::LowPass, 3.0, 0.0, 0.0},
                                     LayerFilter{FilterKind::HighPass, 0.0, 5.0, 0.7}, LayerEnvelope{}, LayerDrive{0.0}});
    CHECK(renderTone(withNothing, 60, 300.0, kRate).data == renderTone(simple, 60, 300.0, kRate).data);

    // --- two Filters (the clap from §4h): noise through high-pass and low-pass is a band —
    //     less than through either of them alone, and the same one twice filters more steeply
    const LayerFilter high{FilterKind::HighPass, 4.0, 0.0, 0.0};
    const LayerFilter low{FilterKind::LowPass, 8.0, 0.0, 0.0};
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

    // --- a Filter behind the Envelope rings on: the tone still ends at zero
    const Instrument filterLast =
        withChain(Oscillation::Sawtooth, {LayerEnvelope{}, LayerFilter{FilterKind::Bandpass, 2.0, 0.0, 0.9}});
    const Sound rear = renderTone(filterLast, 45, 200.0, kRate);
    CHECK(rear.data.back() == 0.0f);
    CHECK(rear.data[rear.data.size() - 2] == 0.0f);
    CHECK(peakIn(rear, 0.0, 200.0) > 0.01);
    const Instrument filterFirst =
        withChain(Oscillation::Sawtooth, {LayerFilter{FilterKind::Bandpass, 2.0, 0.0, 0.9}, LayerEnvelope{}});
    CHECK(renderTone(filterFirst, 45, 200.0, kRate).data != rear.data);

    // --- the string never had a Filter: it still skips those of the chain; Drive takes effect
    const Instrument stringIndex = withChain(Oscillation::String, {LayerEnvelope{}});
    const Instrument stringFilter = withChain(Oscillation::String, {LayerFilter{FilterKind::LowPass, 1.0, 0.0, 0.5}, LayerEnvelope{}});
    const Instrument stringDrive = withChain(Oscillation::String, {LayerDrive{0.6}, LayerEnvelope{}});
    CHECK(renderTone(stringFilter, 52, 300.0, kRate).data == renderTone(stringIndex, 52, 300.0, kRate).data);
    CHECK(renderTone(stringDrive, 52, 300.0, kRate).data != renderTone(stringIndex, 52, 300.0, kRate).data);

    // --- a recording has two sides: each Filter of the chain keeps its memory per side —
    //     test_LoopSample.cpp shows that on the Filter; here only: the same call, the same values
    const Instrument full = withChain(Oscillation::Square, {high, LayerDrive{0.5}, low, LayerEnvelope{}, LayerDrive{0.2},
                                                           LayerFilter{FilterKind::Bandpass, 3.0, 2.0, 0.4}, low, high});
    CHECK(full.layers[0].series.size() == static_cast<std::size_t>(kEffectBlocksMax));
    CHECK(renderTone(full, 60, 250.0, kRate).data == renderTone(full, 60, 250.0, kRate).data);
    CHECK(renderTone(full, 60, 250.0, kRate).data.back() == 0.0f);
}

TEST_CASE("Loop Signal path: the chain on the clip computes in free order — and the filter in hertz")
{
    const int frames = 2 * kRate;  // two seconds: four quarters at 120 BPM
    std::vector<float> strike(2 * static_cast<std::size_t>(frames), 0.0f);
    for (int f = 0; f < 2000; ++f)  // a short tone at the start, silence after that
    {
        const auto value = static_cast<float>(0.4 * std::sin(2.0 * 3.14159265358979323846 * 330.0 * f / kRate));
        strike[static_cast<std::size_t>(2 * f)] = value;
        strike[static_cast<std::size_t>(2 * f + 1)] = value;
    }
    const ClipDistortion distortion{true, 0.8, 1.0, 1.0};
    const ClipEcho quarter{true, EchoTime::Quarter, 0.5, 0.0, 0.5};
    const ClipEcho sixteenth{true, EchoTime::Sixteenth, 0.4, 0.0, 0.5};

    // --- the order: Distortion before the Echo distorts only the hit, behind it every
    //     repeat as well — the soft repeats are then raised
    const std::vector<float> distortionFirst = throughChain({{distortion, quarter}}, strike);
    const std::vector<float> echoFirst = throughChain({{quarter, distortion}}, strike);
    CHECK(distortionFirst != echoFirst);
    const auto late = [&](const std::vector<float>& values) {
        // from the second repeat on (it lies at 1 s, the third at 1.5 s)
        return sumOfMagnitudes(std::vector<float>(values.begin() + 2 * static_cast<std::ptrdiff_t>(0.9 * kRate), values.end()));
    };
    CHECK(late(echoFirst) > late(distortionFirst) * 1.5);

    // --- each effect block any number of times: two echoes both compute
    const std::vector<float> oneEcho = throughChain({{quarter}}, strike);
    const std::vector<float> twoEchoes = throughChain({{quarter, sixteenth}}, strike);
    CHECK(twoEchoes != oneEcho);
    // between the hit and the first quarter repeat (0.5 s) there is silence with one echo, but not with two
    const auto gap = [&](const std::vector<float>& values) {
        return sumOfMagnitudes(std::vector<float>(values.begin() + 2 * static_cast<std::ptrdiff_t>(0.1 * kRate),
                                                values.begin() + 2 * static_cast<std::ptrdiff_t>(0.45 * kRate)));
    };
    CHECK(gap(oneEcho) == 0.0);
    CHECK(gap(twoEchoes) > 1.0);

    // --- an effect block that is switched off is in the chain and is skipped
    ClipDistortion out = distortion;
    out.on = false;
    ClipFilter filterOff{false, FilterKind::HighPass, 5000.0, 0.5};
    CHECK(throughChain({{out, quarter, filterOff}}, strike) == oneEcho);

    // --- the Filter: the cutoff in hertz, no matter which note is played
    const std::vector<float> lowTone = sineTone(200.0, frames);
    const auto level = [&](const ClipFilter& filter, const std::vector<float>& tone) {
        const std::vector<float> out = throughChain({{filter}}, tone);
        // the second half: the Filter has settled
        return sumOfMagnitudes(std::vector<float>(out.begin() + frames, out.end())) /
               sumOfMagnitudes(std::vector<float>(tone.begin() + frames, tone.end()));
    };
    CHECK(level({true, FilterKind::HighPass, 2000.0, 0.0}, lowTone) < 0.02);  // 200 Hz below 2 kHz: 40 dB gone
    CHECK(level({true, FilterKind::LowPass, 2000.0, 0.0}, lowTone) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(level({true, FilterKind::Bandpass, 200.0, 0.5}, lowTone) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(level({true, FilterKind::Bandpass, 4000.0, 0.5}, lowTone) < 0.05);
    CHECK(level({true, FilterKind::LowPass, 100.0, 0.0}, sineTone(1000.0, frames)) < 0.02);
    // Resonance emphasizes the cutoff: a tone exactly there comes out louder with it than without
    const std::vector<float> atLimit = sineTone(1000.0, frames, 0.2f);
    CHECK(level({true, FilterKind::LowPass, 1000.0, 0.8}, atLimit) > level({true, FilterKind::LowPass, 1000.0, 0.0}, atLimit) * 1.5);
    // no matter in which blocks it is computed
    const ClipEffects all{{ClipFilter{true, FilterKind::Bandpass, 800.0, 0.6}, sixteenth, distortion,
                            ClipFilter{true, FilterKind::LowPass, 3000.0, 0.2}, ClipHall{true, 0.5, 1.0, 0.4, 0.3}}};
    CHECK(throughChain(all, strike, 441) == throughChain(all, strike, 64));
    CHECK(throughChain(all, strike, 441) == throughChain(all, strike, frames));

    // --- the tail survives when an effect block of another kind is added: the first Echo here
    //     belongs to the first Echo there
    ClipEffectChain old;
    old.setUp({{quarter}}, kRate, 120.0);
    std::vector<float> start(strike.begin(), strike.begin() + 2 * 4410);
    old.compute(start.data(), 4410);
    ClipEffectChain fresh;
    fresh.setUp({{filterOff, quarter}}, kRate, 120.0);
    fresh.apply(old);
    std::vector<float> silence(2 * static_cast<std::size_t>(frames), 0.0f);
    fresh.compute(silence.data(), frames);
    CHECK(sumOfMagnitudes(silence) > 1.0);  // the echo of the hit is still to come
    ClipEffectChain emptyLoop;
    emptyLoop.setUp({{filterOff, quarter}}, kRate, 120.0);
    std::vector<float> nothing(2 * static_cast<std::size_t>(frames), 0.0f);
    emptyLoop.compute(nothing.data(), frames);
    CHECK(sumOfMagnitudes(nothing) < 1.0e-6);  // without the memory taken over: silence (except for the protection
                                               // against denormals)

    // --- with a Filter with Resonance the clip rings on a little longer
    CHECK(tailSeconds({{ClipFilter{true, FilterKind::LowPass, 40.0, 1.0}}}, 120.0) > 0.3);
    CHECK(tailSeconds({{ClipFilter{true, FilterKind::LowPass, 5000.0, 0.0}}}, 120.0) < 0.01);
    CHECK(tailSeconds({{filterOff}}, 120.0) == 0.0);
}

TEST_CASE("Loop Signal path measurement: eight effect blocks on the layer and on the clip — the compute time")
{
    // Three runs per setting, with the clock probe before and after: if it takes longer than usual,
    // the computer has throttled and the number does not count. Only checked: that it is sustainable.
    const LayerFilter filter{FilterKind::Bandpass, 3.0, 2.0, 0.4};
    Instrument one = withChain(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, LayerEnvelope{}});
    Instrument eight = withChain(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, filter, LayerDrive{0.3}, filter, LayerEnvelope{},
                                                   filter, LayerDrive{0.3}});
    for (Instrument* instrument : {&one, &eight})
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
            const Sound sound = renderTone(instrument, 60, 1000.0, kRate);  // two seconds of tone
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
    const double layerEight = measureTone("Schicht mit acht Bausteinen (vier Filter, drei Drive)", eight);
    // a tone is computed ahead, not in the audio thread: it may take time, but not forever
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
    const ClipEffects eightReverbs{{hall, hall, hall, hall, hall, hall, hall, hall}};
    const ClipFilter clipFilter{true, FilterKind::LowPass, 2000.0, 0.3};
    const ClipEffects eightFilters{{clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter}};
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
    const double reverbs = measureChain("Clip mit acht Reverb", eightReverbs);
    const double filterChain = measureChain("Clip mit acht Filtern", eightFilters);
    // the chain computes in the audio thread: it must be faster than the tone plays
    CHECK(old < 1000.0);
    CHECK(reverbs < 1000.0);
    CHECK(filterChain < 1000.0);
}

TEST_CASE("Loop instrument measurement: a tone with one; four; six and eight layers — compute time and peak")
{
    // Patrik's question (S114, S120): can an instrument carry more than four layers? `renderTone`
    // computes what is in the instrument — the limit `kLayersMax` is set by the file and the
    // Creator. Each layer here is an expensive one: sawtooth, three voices, Filter, Drive, a long
    // release tail. Three runs per number with the clock probe; only checked: that it is sustainable.
    const LayerFilter filter{FilterKind::LowPass, 6.0, 2.0, 0.2};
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
            const Sound sound = renderTone(instrument, 60, 1000.0, kRate);  // two seconds of tone
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            const double seconds = static_cast<double>(sound.frames()) / kRate;
            best = std::min(best, ms / seconds);
            for (const float value : sound.data) peak = std::max(peak, std::abs(value));
            MESSAGE(number << " layers, run " << run << ": " << ms << " ms for " << seconds << " s tone = " << ms / seconds
                         << " ms per second; clock probe before " << before << " ms, after " << after << " ms");
        }
        if (number == 1) one = best;
        // a tone is computed ahead, not in the audio thread: it may take time, but not forever
        CHECK(best < 1000.0);
        // the layers are added: the peak grows with each one if nobody reduces the levels
        MESSAGE(number << " layers: " << best << " ms per second of tone, that is " << best / one
                     << "x one layer; peak of the tone " << peak << " (every Level at 1)");
    }
}
