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

using looptest::mitgelieferteLoops;
using looptest::repoWurzel;

QJsonObject liesJson(const QString& pfad)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(datei.readAll()).object();
}

template <class Art>
bool ist(const LayerEffectBlock& baustein)
{
    return std::holds_alternative<Art>(baustein);
}

/// Die Reihe, die eine Schicht bis Fassung 6 fest hatte: Filter (wenn Cutoff
/// ueber 0), Drive (wenn ueber 0), Envelope — aus den flachen Feldern.
std::vector<LayerEffectBlock> festeReihe(const QJsonObject& schicht)
{
    std::vector<LayerEffectBlock> reihe;
    const double cutoff = schicht.value(QStringLiteral("filterCutoff")).toDouble(0.0);
    if (cutoff > 0.0)
    {
        const QString art = schicht.value(QStringLiteral("filterType")).toString();
        reihe.emplace_back(LayerFilter{art == QStringLiteral("highpass")   ? FilterArt::HighPass
                                         : art == QStringLiteral("bandpass") ? FilterArt::Bandpass
                                                                             : FilterArt::LowPass,
                                         cutoff, schicht.value(QStringLiteral("filterEnvelope")).toDouble(0.0),
                                         schicht.value(QStringLiteral("filterResonance")).toDouble(0.0)});
    }
    const double drive = schicht.value(QStringLiteral("drive")).toDouble(0.0);
    if (drive > 0.0) reihe.emplace_back(LayerDrive{drive});
    reihe.emplace_back(LayerEnvelope{});
    return reihe;
}

EchoTime echoZeit(const QString& name)
{
    if (name == QStringLiteral("1/16")) return EchoTime::Sixteenth;
    if (name == QStringLiteral("1/8")) return EchoTime::Eighth;
    if (name == QStringLiteral("1/4")) return EchoTime::Quarter;
    if (name == QStringLiteral("1/2")) return EchoTime::Half;
    return EchoTime::DottedEighth;
}

/// Die Reihe, die ein Clip bis Fassung 4 fest hatte: was in `effects` stand,
/// in der Folge Distortion, Echo, Reverb.
ClipEffects festeEffekte(const QJsonObject& effekte)
{
    ClipEffects e;
    if (const QJsonValue wert = effekte.value(QStringLiteral("distortion")); wert.isObject())
    {
        const QJsonObject v = wert.toObject();
        ClipDistortion w;
        w.an = v.value(QStringLiteral("on")).toBool(false);
        w.drive = v.value(QStringLiteral("drive")).toDouble(w.drive);
        w.tone = v.value(QStringLiteral("tone")).toDouble(w.tone);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    if (const QJsonValue wert = effekte.value(QStringLiteral("echo")); wert.isObject())
    {
        const QJsonObject v = wert.toObject();
        ClipEcho w;
        w.an = v.value(QStringLiteral("on")).toBool(false);
        if (v.contains(QStringLiteral("time"))) w.time = echoZeit(v.value(QStringLiteral("time")).toString());
        w.feedback = v.value(QStringLiteral("feedback")).toDouble(w.feedback);
        w.damping = v.value(QStringLiteral("damping")).toDouble(w.damping);
        w.mix = v.value(QStringLiteral("mix")).toDouble(w.mix);
        e.series.emplace_back(w);
    }
    if (const QJsonValue wert = effekte.value(QStringLiteral("reverb")); wert.isObject())
    {
        const QJsonObject v = wert.toObject();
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
Loop einClip()
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("M");
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

QStringList arten(const QJsonArray& reihe)
{
    QStringList namen;
    for (const QJsonValue& baustein : reihe) namen << baustein.toObject().value(QStringLiteral("type")).toString();
    return namen;
}

}  // namespace

TEST_CASE("Loop Signal path: eine Schicht traegt eine Reihe — neu nur Envelope, genau eine, hoechstens acht Bausteine")
{
    // Entscheide Patrik S117: K2 a (Filter und Drive beliebig oft, Envelope genau einmal), K4 a (acht)
    CHECK(kEffectBlocksMax == 8);
    Layer neu;
    REQUIRE(neu.series.size() == 1);
    CHECK(ist<LayerEnvelope>(neu.series[0]));
    CHECK(neu.filter() == LayerFilter{});  // kein Filter: die Vorgabe, offen
    CHECK(neu.filter().partial == 0.0);
    CHECK(neu.drive().value == 0.0);
    CHECK(neu.series.size() == 1);  // lesen legt nichts an

    // --- der erste Filter und der erste Drive kommen an ihren Platz der alten Folge
    neu.holeDrive().value = 0.4;
    neu.holeFilter().partial = 3.0;
    REQUIRE(neu.series.size() == 3);
    CHECK(ist<LayerFilter>(neu.series[0]));
    CHECK(ist<LayerDrive>(neu.series[1]));
    CHECK(ist<LayerEnvelope>(neu.series[2]));
    neu.holeFilter().resonance = 0.2;  // noch einmal holen ist derselbe
    neu.holeDrive().value = 0.5;
    CHECK(neu.series.size() == 3);
    CHECK(neu.filter() == LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.2});
    CHECK(neu.drive().value == 0.5);

    // --- richten: mehr als acht fallen weg, die Envelope nie
    std::vector<LayerEffectBlock> viele;
    for (int i = 0; i < 12; ++i) viele.emplace_back(LayerDrive{0.05 * i});
    viele.emplace_back(LayerEnvelope{});
    sanitizeChain(viele);
    REQUIRE(viele.size() == 8);
    CHECK(ist<LayerEnvelope>(viele[7]));
    CHECK(std::count_if(viele.begin(), viele.end(), ist<LayerDrive>) == 7);
    CHECK(std::get<LayerDrive>(viele[6]).value == doctest::Approx(0.3));  // die ersten sieben bleiben

    // --- von mehreren Envelopes bleibt die erste; fehlt sie, kommt sie ans Ende
    std::vector<LayerEffectBlock> doppelt = {LayerEnvelope{}, LayerDrive{0.1}, LayerEnvelope{}, LayerFilter{}};
    sanitizeChain(doppelt);
    REQUIRE(doppelt.size() == 3);
    CHECK(ist<LayerEnvelope>(doppelt[0]));
    CHECK(ist<LayerDrive>(doppelt[1]));
    CHECK(ist<LayerFilter>(doppelt[2]));
    std::vector<LayerEffectBlock> leer;
    sanitizeChain(leer);
    CHECK(leer == std::vector<LayerEffectBlock>{LayerEnvelope{}});

    // --- Werte in ihren Grenzen
    std::vector<LayerEffectBlock> wild = {LayerFilter{static_cast<FilterArt>(9), 999.0, -1.0, 5.0}, LayerDrive{7.0}};
    sanitizeChain(wild);
    REQUIRE(wild.size() == 3);
    CHECK(std::get<LayerFilter>(wild[0]) == LayerFilter{FilterArt::LowPass, 64.0, 0.0, 1.0});
    CHECK(std::get<LayerDrive>(wild[1]).value == 1.0);
}

TEST_CASE("Loop Signal path: .lvinst Fassung 7 — die Reihe steht in der Datei, in jeder Reihenfolge")
{
    QTemporaryDir ordner;
    REQUIRE(ordner.isValid());
    Instrument instrument;
    instrument.title = QStringLiteral("Path");
    // zwei Filter, Drive hinter der Envelope: was die feste Folge nicht konnte
    instrument.layers[0].series = {LayerFilter{FilterArt::HighPass, 2.5, 1.0, 0.3}, LayerEnvelope{}, LayerDrive{0.4},
                                     LayerFilter{FilterArt::Bandpass, 6.0, 0.0, 0.5}};
    instrument.layers.push_back(Layer{});  // eine neue Schicht: nur Envelope

    const QJsonObject json = alsJson(instrument);
    CHECK(kInstrumentFormatVersion >= 7);  // die Reihe gibt es seit Fassung 7; geschrieben wird die juengste (seit Stufe 18: 8)
    CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);
    const QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
    REQUIRE(schichten.size() == 2);
    const QJsonObject erste = schichten.at(0).toObject();
    // die flachen Felder bis Fassung 6 gibt es nicht mehr; die Huellkurve bleibt an der Schicht
    for (const char* feld : {"drive", "filterCutoff", "filterEnvelope", "filterType", "filterResonance"})
        CHECK_FALSE(erste.contains(QLatin1String(feld)));
    for (const char* feld : {"attack", "decay", "sustain", "release"}) CHECK(erste.contains(QLatin1String(feld)));
    const QJsonArray weg = erste.value(QStringLiteral("path")).toArray();
    CHECK(arten(weg) == QStringList{QStringLiteral("filter"), QStringLiteral("envelope"), QStringLiteral("drive"),
                                    QStringLiteral("filter")});
    CHECK(weg.at(0).toObject().value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
    CHECK(weg.at(0).toObject().value(QStringLiteral("cutoff")).toDouble() == 2.5);
    CHECK(weg.at(0).toObject().value(QStringLiteral("envelope")).toDouble() == 1.0);
    CHECK(weg.at(0).toObject().value(QStringLiteral("resonance")).toDouble() == 0.3);
    CHECK(weg.at(2).toObject().value(QStringLiteral("amount")).toDouble() == 0.4);
    CHECK(arten(schichten.at(1).toObject().value(QStringLiteral("path")).toArray()) == QStringList{QStringLiteral("envelope")});

    // --- hin und zurueck, als JSON und als Datei
    Instrument gelesen;
    REQUIRE(fromJson(json, gelesen));
    CHECK(gelesen == instrument);
    const QString pfad = ordner.filePath(QStringLiteral("path.lvinst"));
    REQUIRE(saveInstrument(instrument, pfad));
    Instrument ausDatei;
    REQUIRE(loadInstrument(pfad, ausDatei));
    ausDatei.name = instrument.name;
    CHECK(ausDatei == instrument);

    // --- ein Baustein, den das Programm nicht kennt, faellt weg; der Rest bleibt
    const auto mitReihe = [&](const QJsonArray& reihe) {
        QJsonObject schicht = erste;
        schicht[QStringLiteral("path")] = reihe;
        QJsonObject wurzel = json;
        wurzel[QStringLiteral("layers")] = QJsonArray{schicht};
        Instrument neu;
        REQUIRE(fromJson(wurzel, neu));
        return neu.layers[0].series;
    };
    QJsonArray fremd = weg;
    fremd.insert(1, QJsonObject{{QStringLiteral("type"), QStringLiteral("chorus")}});
    CHECK(mitReihe(fremd) == instrument.layers[0].series);
    // --- mehr als acht: nach dem achten abgeschnitten — die Envelope bleibt
    QJsonArray lang;
    for (int i = 0; i < 10; ++i)
        lang.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("drive")}, {QStringLiteral("amount"), 0.1}});
    lang.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("envelope")}});
    const std::vector<LayerEffectBlock> gekuerzt = mitReihe(lang);
    REQUIRE(gekuerzt.size() == 8);
    CHECK(ist<LayerEnvelope>(gekuerzt[7]));
    // --- eine leere Reihe oder eine ohne Envelope bekommt sie
    CHECK(mitReihe(QJsonArray{}) == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // --- eine Fassung von morgen liest das Programm nicht
    QJsonObject morgen = json;
    morgen[QStringLiteral("version")] = kInstrumentFormatVersion + 1;
    bool zuNeu = false;
    CHECK_FALSE(fromJson(morgen, gelesen, &zuNeu));
    CHECK(zuNeu);
}

TEST_CASE("Loop Signal path: eine .lvinst bis Fassung 6 liest sich als Filter, Drive, Envelope — jede mitgelieferte")
{
    // --- von Hand: die flachen Felder der Fassung 6
    QJsonObject schicht{{QStringLiteral("waveform"), QStringLiteral("saw")},
                        {QStringLiteral("filterCutoff"), 4.0},
                        {QStringLiteral("filterEnvelope"), 2.0},
                        {QStringLiteral("filterType"), QStringLiteral("highpass")},
                        {QStringLiteral("filterResonance"), 0.25},
                        {QStringLiteral("drive"), 0.3}};
    QJsonObject wurzel{{QStringLiteral("format"), QStringLiteral("lumiviz-instrument")},
                       {QStringLiteral("version"), 6},
                       {QStringLiteral("layers"), QJsonArray{schicht}}};
    Instrument alt;
    REQUIRE(fromJson(wurzel, alt));
    CHECK(alt.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterArt::HighPass, 4.0, 2.0, 0.25},
                                                                 LayerDrive{0.3}, LayerEnvelope{}});
    // ein Filter mit Cutoff 0 und ein Drive mit 0 taten nichts: sie werden kein Baustein (K2 a)
    schicht[QStringLiteral("filterCutoff")] = 0.0;
    schicht[QStringLiteral("drive")] = 0.0;
    wurzel[QStringLiteral("layers")] = QJsonArray{schicht};
    REQUIRE(fromJson(wurzel, alt));
    CHECK(alt.layers[0].series == std::vector<LayerEffectBlock>{LayerEnvelope{}});
    // nur Drive
    schicht[QStringLiteral("drive")] = 0.6;
    wurzel[QStringLiteral("layers")] = QJsonArray{schicht};
    REQUIRE(fromJson(wurzel, alt));
    CHECK(alt.layers[0].series == std::vector<LayerEffectBlock>{LayerDrive{0.6}, LayerEnvelope{}});
    // Fassung 1 ist flach: dieselben Felder an der Wurzel
    QJsonObject flach{{QStringLiteral("format"), QStringLiteral("lumiviz-instrument")},
                      {QStringLiteral("version"), 1},
                      {QStringLiteral("filterCutoff"), 3.0},
                      {QStringLiteral("drive"), 0.2}};
    REQUIRE(fromJson(flach, alt));
    CHECK(alt.layers[0].series == std::vector<LayerEffectBlock>{LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0},
                                                                 LayerDrive{0.2}, LayerEnvelope{}});

    // --- jede mitgelieferte Datei: dieselbe Reihe, die sie bis Fassung 6 fest hatte
    const QDir ordner(repoWurzel().filePath(QStringLiteral("asset/loop/instruments")));
    const QStringList dateien = ordner.entryList({QStringLiteral("*.lvinst")}, QDir::Files, QDir::Name);
    REQUIRE(dateien.size() >= 55);
    int schichtenGeprueft = 0;
    int mitFilter = 0;
    int mitDrive = 0;
    for (const QString& datei : dateien)
    {
        CAPTURE(datei.toStdString());
        const QJsonObject json = liesJson(ordner.filePath(datei));
        REQUIRE(!json.isEmpty());
        Instrument instrument;
        REQUIRE(loadInstrument(ordner.filePath(datei), instrument));
        const int fassung = json.value(QStringLiteral("version")).toInt(1);
        QJsonArray schichten = json.value(QStringLiteral("layers")).toArray();
        if (fassung < 2) schichten = QJsonArray{json};
        REQUIRE(static_cast<int>(instrument.layers.size()) == schichten.size());
        for (int i = 0; i < schichten.size(); ++i)
        {
            CAPTURE(i);
            const QJsonObject s = schichten.at(i).toObject();
            const std::vector<LayerEffectBlock>& reihe = instrument.layers[static_cast<std::size_t>(i)].series;
            CHECK(std::count_if(reihe.begin(), reihe.end(), ist<LayerEnvelope>) == 1);
            if (s.contains(QStringLiteral("path"))) continue;  // schon Fassung 7: sie traegt ihre Reihe selbst
            CHECK(reihe == festeReihe(s));
            ++schichtenGeprueft;
            if (ist<LayerFilter>(reihe[0])) ++mitFilter;
            if (std::any_of(reihe.begin(), reihe.end(), ist<LayerDrive>)) ++mitDrive;
        }
        // schreiben und lesen ergeben dasselbe
        Instrument nochmal;
        nochmal.name = instrument.name;
        REQUIRE(fromJson(alsJson(instrument), nochmal));
        CHECK(nochmal == instrument);
    }
    MESSAGE(dateien.size() << " Instrumente, " << schichtenGeprueft << " Schichten bis Fassung 6 geprueft, davon " << mitFilter
                           << " mit Filter, " << mitDrive << " mit Drive");
    CHECK(mitFilter > 0);
    CHECK(mitDrive > 0);
}

TEST_CASE("Loop Signal path: ein Clip traegt eine Reihe — .lvloop Fassung 5 mit dem Filter als viertem Baustein")
{
    // Entscheide Patrik S117: K3 a (Filter, Distortion, Echo, Reverb, beliebig oft, freie Folge), K4 a (acht)
    ClipEffects leer;
    CHECK(leer.series.empty());
    CHECK_FALSE(leer.anyOn());
    CHECK(leer.first<ClipHall>() == nullptr);
    CHECK(leer.value<ClipHall>() == ClipHall{});  // die Vorgabe, ausgeschaltet
    CHECK(leer.series.empty());                   // lesen legt nichts an

    // --- der erste je Art kommt an seinen Platz der alten Folge, der Filter davor
    ClipEffects geholt;
    geholt.hole<ClipHall>().an = true;
    geholt.hole<ClipDistortion>().drive = 0.8;
    geholt.hole<ClipFilter>().hz = 500.0;
    geholt.hole<ClipEcho>().mix = 0.1;
    geholt.hole<ClipHall>().mix = 0.5;  // noch einmal holen ist derselbe
    REQUIRE(geholt.series.size() == 4);
    CHECK(std::holds_alternative<ClipFilter>(geholt.series[0]));
    CHECK(std::holds_alternative<ClipDistortion>(geholt.series[1]));
    CHECK(std::holds_alternative<ClipEcho>(geholt.series[2]));
    CHECK(std::holds_alternative<ClipHall>(geholt.series[3]));
    CHECK(geholt.anyOn());  // nur der Hall ist an

    // --- die Datei: eine freie Folge, zwei Echos, ein ausgeschalteter Baustein
    Loop loop = einClip();
    const ClipEffects reihe{{ClipEcho{true, EchoTime::Quarter, 0.5, 0.2, 0.4}, ClipFilter{true, FilterArt::HighPass, 300.0, 0.4},
                             ClipDistortion{false, 0.6, 0.5, 1.0}, ClipEcho{true, EchoTime::Eighth, 0.3, 0.1, 0.2},
                             ClipHall{true, 0.5, 2.0, 0.4, 0.3}}};
    loop.channels[0].clips[0].effects = reihe;
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // seit S144: frozen am Clip (13); seit S140: die Spuren ueber der Zeit (12); seit S139: der Fader je Kanal (11); seit S136: Legato, Slide, Bend (10); S134: Strum und Artikulationen (9); S132: die Saite einer Note (8); S124: Muster ab 1 Takt (6), fxOn am Clip (7)
    const auto clipIn = [](const QJsonObject& wurzel) {
        return wurzel.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("clips")).toArray().at(0).toObject();
    };
    CHECK_FALSE(clipIn(json).contains(QStringLiteral("effects")));
    const QJsonArray weg = clipIn(json).value(QStringLiteral("path")).toArray();
    CHECK(arten(weg) == QStringList{QStringLiteral("echo"), QStringLiteral("filter"), QStringLiteral("distortion"),
                                    QStringLiteral("echo"), QStringLiteral("reverb")});
    CHECK(weg.at(1).toObject().value(QStringLiteral("filterType")).toString() == QStringLiteral("highpass"));
    CHECK(weg.at(1).toObject().value(QStringLiteral("cutoff")).toDouble() == 300.0);  // in Hertz
    CHECK(weg.at(1).toObject().value(QStringLiteral("resonance")).toDouble() == 0.4);
    CHECK(weg.at(2).toObject().value(QStringLiteral("on")).toBool(true) == false);
    Loop gelesen;
    QStringList bericht;
    REQUIRE(fromJson(json, gelesen, {}, &bericht));
    CHECK(bericht.isEmpty());
    CHECK(gelesen == loop);
    CHECK(gelesen.channels[0].clips[0].effects == reihe);
    // jeder Baustein, der nachklingt, zaehlt: zwei Echos und der Hall
    ClipEffects einEcho = reihe;
    einEcho.series.erase(einEcho.series.begin() + 3);
    CHECK(tailSeconds(reihe, 120.0) > tailSeconds(einEcho, 120.0));

    // --- ein Baustein, den das Programm nicht kennt, faellt weg und steht im Bericht
    const auto mitReihe = [&](const QJsonArray& neueReihe, QStringList* meldung = nullptr) {
        QJsonObject clip = clipIn(json);
        clip[QStringLiteral("path")] = neueReihe;
        QJsonObject kanal = json.value(QStringLiteral("channels")).toArray().at(0).toObject();
        kanal[QStringLiteral("clips")] = QJsonArray{clip};
        QJsonObject wurzel = json;
        wurzel[QStringLiteral("channels")] = QJsonArray{kanal};
        Loop neu;
        REQUIRE(fromJson(wurzel, neu, {}, meldung));
        return neu.channels[0].clips[0].effects;
    };
    QJsonArray fremd = weg;
    fremd.insert(2, QJsonObject{{QStringLiteral("type"), QStringLiteral("autotune")}});
    bericht.clear();
    CHECK(mitReihe(fremd, &bericht) == reihe);
    CHECK(bericht == QStringList{QStringLiteral("Unknown effect 'autotune'")});

    // --- mehr als acht: nach dem achten abgeschnitten; Werte in ihren Grenzen
    QJsonArray lang;
    for (int i = 0; i < 11; ++i) lang.append(weg.at(i % weg.size()));
    CHECK(mitReihe(lang).series.size() == 8);
    QJsonObject tief = weg.at(1).toObject();
    tief[QStringLiteral("cutoff")] = 5.0;
    tief[QStringLiteral("resonance")] = 3.0;
    QJsonObject hoch = tief;
    hoch[QStringLiteral("cutoff")] = 99999.0;
    hoch[QStringLiteral("filterType")] = QStringLiteral("notch");  // unbekannt: der Tiefpass
    const ClipEffects grenzen = mitReihe(QJsonArray{tief, hoch});
    REQUIRE(grenzen.series.size() == 2);
    CHECK(std::get<ClipFilter>(grenzen.series[0]) == ClipFilter{true, FilterArt::HighPass, kClipFilterHzMin, 1.0});
    CHECK(std::get<ClipFilter>(grenzen.series[1]) == ClipFilter{true, FilterArt::LowPass, kClipFilterHzMax, 1.0});
    CHECK(kClipFilterHzMin == 40.0);
    CHECK(kClipFilterHzMax == 18000.0);
}

TEST_CASE("Loop Signal path: eine .lvloop bis Fassung 4 liest ihre Effekte als Distortion, Echo, Reverb — jede mitgelieferte")
{
    // --- von Hand: das Feld `effects` der Fassungen 3 und 4 trug nur, was von der Vorgabe abwich
    Loop loop = einClip();
    QJsonObject json = alsJson(loop);
    json[QStringLiteral("version")] = 4;
    {
        QJsonObject kanal = json.value(QStringLiteral("channels")).toArray().at(0).toObject();
        QJsonObject clip = kanal.value(QStringLiteral("clips")).toArray().at(0).toObject();
        clip[QStringLiteral("effects")] =
            QJsonObject{{QStringLiteral("reverb"), QJsonObject{{QStringLiteral("on"), true}, {QStringLiteral("decay"), 3.0}}},
                        {QStringLiteral("distortion"), QJsonObject{{QStringLiteral("on"), false}, {QStringLiteral("drive"), 0.8}}}};
        kanal[QStringLiteral("clips")] = QJsonArray{clip};
        json[QStringLiteral("channels")] = QJsonArray{kanal};
    }
    Loop alt;
    QStringList bericht;
    REQUIRE(fromJson(json, alt, {}, &bericht));
    CHECK(bericht.isEmpty());
    ClipDistortion verzerrung;  // aus, aber eingestellt: er steht in der Reihe
    verzerrung.drive = 0.8;
    ClipHall hall;
    hall.an = true;
    hall.seconds = 3.0;
    // kein Echo in der Datei: kein Baustein
    CHECK(alt.channels[0].clips[0].effects == ClipEffects{{verzerrung, hall}});

    // --- jede mitgelieferte Datei: dieselbe Reihe, die ihre Clips bis Fassung 4 fest hatten
    int dateien = 0;
    int clipsGeprueft = 0;
    int mitEffekten = 0;
    // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W2 a)
    for (const QString& pfad : mitgelieferteLoops())
    {
        CAPTURE(pfad.toStdString());
        const QJsonObject wurzel = liesJson(pfad);
        REQUIRE(!wurzel.isEmpty());
        Loop geladen;
        REQUIRE(loadLoop(pfad, geladen));
        ++dateien;
        const QJsonArray kanaele = wurzel.value(QStringLiteral("channels")).toArray();
        REQUIRE(static_cast<int>(geladen.channels.size()) == kanaele.size());
        for (int k = 0; k < kanaele.size(); ++k)
        {
            const std::vector<LoopClip>& clips = geladen.channels[static_cast<std::size_t>(k)].clips;
            for (const QJsonValue& eintrag : kanaele.at(k).toObject().value(QStringLiteral("clips")).toArray())
            {
                const QJsonObject c = eintrag.toObject();
                if (c.contains(QStringLiteral("path"))) continue;  // schon Fassung 5: er traegt seine Reihe selbst
                const QString muster = c.value(QStringLiteral("pattern")).toString();
                const int start = c.value(QStringLiteral("start")).toInt(0);
                CAPTURE(k);
                CAPTURE(start);
                const auto clip = std::find_if(clips.begin(), clips.end(), [&](const LoopClip& einer) {
                    return einer.pattern == muster && einer.startBar == start;
                });
                REQUIRE(clip != clips.end());
                const ClipEffects erwartet = festeEffekte(c.value(QStringLiteral("effects")).toObject());
                CHECK(clip->effects == erwartet);
                ++clipsGeprueft;
                if (!erwartet.series.empty()) ++mitEffekten;
            }
        }
        // schreiben und lesen ergeben dasselbe
        const QString basis = QFileInfo(pfad).absolutePath();
        Loop nochmal;
        REQUIRE(fromJson(alsJson(geladen, basis), nochmal, basis));
        CHECK(nochmal == geladen);
    }
    MESSAGE(dateien << " Loops, " << clipsGeprueft << " Clips bis Fassung 4 geprueft, davon " << mitEffekten << " mit Effekten");
    CHECK(dateien >= 20);
    CHECK(mitEffekten >= 5);  // die fuenf aus effects_demo.lvloop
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
double spitzeIn(const Sound& klang, double vonMs, double bisMs)
{
    const auto von = static_cast<std::size_t>(vonMs * kRate / 1000.0);
    const auto bis = std::min(static_cast<std::size_t>(bisMs * kRate / 1000.0), klang.data.size() / 2);
    double groesster = 0.0;
    for (std::size_t f = von; f < bis; ++f) groesster = std::max(groesster, static_cast<double>(std::abs(klang.data[2 * f])));
    return groesster;
}

double summeBetraege(const std::vector<float>& daten)
{
    double summe = 0.0;
    for (const float wert : daten) summe += std::abs(wert);
    return summe;
}

/// Ein Instrument mit einer Schicht und dieser Reihe.
Instrument mitReihe(Oscillation schwingung, std::vector<LayerEffectBlock> reihe)
{
    Instrument instrument;
    Layer& schicht = instrument.layers[0];
    schicht.oscillation = schwingung;
    schicht.attackMs = 5.0;
    schicht.decayMs = 60.0;
    schicht.hold = 0.2;
    schicht.releaseMs = 100.0;
    schicht.series = std::move(reihe);
    return instrument;
}

/// Ein Sinus von `hz` auf beiden Seiten.
std::vector<float> sinusTon(double hz, int frames, float spitze = 0.5f)
{
    std::vector<float> werte(2 * static_cast<std::size_t>(frames));
    for (int f = 0; f < frames; ++f)
    {
        const auto wert = static_cast<float>(spitze * std::sin(2.0 * 3.14159265358979323846 * hz * f / kRate));
        werte[static_cast<std::size_t>(2 * f)] = wert;
        werte[static_cast<std::size_t>(2 * f + 1)] = wert;
    }
    return werte;
}

/// Eine Kette ueber einen Ton rechnen, in Bloecken von `block` Abtastwerten.
std::vector<float> durchKette(const ClipEffects& effekte, std::vector<float> werte, int block = 441)
{
    ClipEffectChain kette;
    kette.setUp(effekte, kRate, 120.0);
    const int frames = static_cast<int>(werte.size() / 2);
    for (int stelle = 0; stelle < frames; stelle += block)
        kette.compute(werte.data() + 2 * static_cast<std::ptrdiff_t>(stelle), std::min(block, frames - stelle));
    return werte;
}

/// Eine feste Rechenarbeit, gegen die sich eine Messung vergleichen laesst:
/// drosselt der Rechner, dauert auch sie laenger (S106).
double taktprobeMs()
{
    const auto start = std::chrono::steady_clock::now();
    volatile double summe = 0.0;
    for (int i = 1; i <= 4'000'000; ++i) summe = summe + std::sqrt(static_cast<double>(i));
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

TEST_CASE("Loop Signal path: die Schicht rechnet ihre Reihe — die Reihenfolge ist zu hoeren, zwei Filter filtern zweimal")
{
    // --- Drive vor oder hinter der Envelope (K2 a): hinter ihr verzerrt er den schon leisen
    //     Ton weniger hart, hebt ihn aber an — im gehaltenen Teil ist der Ton viel lauter
    const Instrument davor = mitReihe(Oscillation::Sinus, {LayerDrive{0.8}, LayerEnvelope{}});
    const Instrument dahinter = mitReihe(Oscillation::Sinus, {LayerEnvelope{}, LayerDrive{0.8}});
    const Sound tonDavor = renderTone(davor, 57, 600.0, kRate);
    const Sound tonDahinter = renderTone(dahinter, 57, 600.0, kRate);
    REQUIRE(tonDavor.frames() == tonDahinter.frames());
    // gehalten wird bei 0,2: davor 0,5 * 0,2 = 0,1; dahinter 0,5 * tanh(6,4 * 0,2) / tanh(6,4) = 0,43
    CHECK(spitzeIn(tonDavor, 400.0, 600.0) == doctest::Approx(0.1).epsilon(0.02));
    CHECK(spitzeIn(tonDahinter, 400.0, 600.0) == doctest::Approx(0.428).epsilon(0.02));
    // der Ton endet, wo die Envelope auch steht: ihr letzter Wert ist winzig, Drive hebt ihn kaum
    CHECK(std::abs(tonDahinter.data.back()) < 1.0e-5f);

    // --- ein offener Filter und ein Drive mit 0 tun nichts: dieselben Werte wie ohne sie
    const Instrument schlicht = mitReihe(Oscillation::Sawtooth, {LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0}, LayerEnvelope{}});
    const Instrument mitNichts =
        mitReihe(Oscillation::Sawtooth, {LayerDrive{0.0}, LayerFilter{FilterArt::LowPass, 3.0, 0.0, 0.0},
                                     LayerFilter{FilterArt::HighPass, 0.0, 5.0, 0.7}, LayerEnvelope{}, LayerDrive{0.0}});
    CHECK(renderTone(mitNichts, 60, 300.0, kRate).data == renderTone(schlicht, 60, 300.0, kRate).data);

    // --- zwei Filter (der Clap aus §4h): Rauschen durch Hochpass und Tiefpass ist ein Band —
    //     weniger als durch einen der beiden allein, und zweimal derselbe filtert steiler
    const LayerFilter hoch{FilterArt::HighPass, 4.0, 0.0, 0.0};
    const LayerFilter tief{FilterArt::LowPass, 8.0, 0.0, 0.0};
    const auto rausch = [&](std::vector<LayerEffectBlock> reihe) {
        return summeBetraege(renderTone(mitReihe(Oscillation::WhiteNoise, std::move(reihe)), 69, 300.0, kRate).data);
    };
    const double nurHoch = rausch({hoch, LayerEnvelope{}});
    const double nurTief = rausch({tief, LayerEnvelope{}});
    const double band = rausch({hoch, tief, LayerEnvelope{}});
    const double zweimalTief = rausch({tief, tief, LayerEnvelope{}});
    CHECK(band < nurHoch * 0.9);
    CHECK(band < nurTief * 0.9);
    CHECK(zweimalTief < nurTief * 0.95);
    CHECK(band > 0.0);

    // --- ein Filter hinter der Envelope schwingt nach: der Ton endet trotzdem bei null
    const Instrument filterHinten =
        mitReihe(Oscillation::Sawtooth, {LayerEnvelope{}, LayerFilter{FilterArt::Bandpass, 2.0, 0.0, 0.9}});
    const Sound hinten = renderTone(filterHinten, 45, 200.0, kRate);
    CHECK(hinten.data.back() == 0.0f);
    CHECK(hinten.data[hinten.data.size() - 2] == 0.0f);
    CHECK(spitzeIn(hinten, 0.0, 200.0) > 0.01);
    const Instrument filterVorn =
        mitReihe(Oscillation::Sawtooth, {LayerFilter{FilterArt::Bandpass, 2.0, 0.0, 0.9}, LayerEnvelope{}});
    CHECK(renderTone(filterVorn, 45, 200.0, kRate).data != hinten.data);

    // --- die Saite hatte nie einen Filter: sie ueberspringt die der Reihe weiter; Drive wirkt
    const Instrument saite = mitReihe(Oscillation::String, {LayerEnvelope{}});
    const Instrument saiteFilter = mitReihe(Oscillation::String, {LayerFilter{FilterArt::LowPass, 1.0, 0.0, 0.5}, LayerEnvelope{}});
    const Instrument saiteDrive = mitReihe(Oscillation::String, {LayerDrive{0.6}, LayerEnvelope{}});
    CHECK(renderTone(saiteFilter, 52, 300.0, kRate).data == renderTone(saite, 52, 300.0, kRate).data);
    CHECK(renderTone(saiteDrive, 52, 300.0, kRate).data != renderTone(saite, 52, 300.0, kRate).data);

    // --- eine Aufnahme hat zwei Seiten: jeder Filter der Reihe fuehrt je Seite sein Gedaechtnis —
    //     das belegt test_LoopSample.cpp am Filter; hier nur: derselbe Aufruf, dieselben Werte
    const Instrument voll = mitReihe(Oscillation::Square, {hoch, LayerDrive{0.5}, tief, LayerEnvelope{}, LayerDrive{0.2},
                                                           LayerFilter{FilterArt::Bandpass, 3.0, 2.0, 0.4}, tief, hoch});
    CHECK(voll.layers[0].series.size() == static_cast<std::size_t>(kEffectBlocksMax));
    CHECK(renderTone(voll, 60, 250.0, kRate).data == renderTone(voll, 60, 250.0, kRate).data);
    CHECK(renderTone(voll, 60, 250.0, kRate).data.back() == 0.0f);
}

TEST_CASE("Loop Signal path: die Kette am Clip rechnet in freier Reihenfolge — und den Filter in Hertz")
{
    const int frames = 2 * kRate;  // zwei Sekunden: bei 120 BPM vier Viertel
    std::vector<float> schlag(2 * static_cast<std::size_t>(frames), 0.0f);
    for (int f = 0; f < 2000; ++f)  // ein kurzer Ton am Anfang, danach Stille
    {
        const auto wert = static_cast<float>(0.4 * std::sin(2.0 * 3.14159265358979323846 * 330.0 * f / kRate));
        schlag[static_cast<std::size_t>(2 * f)] = wert;
        schlag[static_cast<std::size_t>(2 * f + 1)] = wert;
    }
    const ClipDistortion verzerrung{true, 0.8, 1.0, 1.0};
    const ClipEcho viertel{true, EchoTime::Quarter, 0.5, 0.0, 0.5};
    const ClipEcho sechzehntel{true, EchoTime::Sixteenth, 0.4, 0.0, 0.5};

    // --- die Reihenfolge: Distortion vor dem Echo verzerrt nur den Schlag, dahinter auch jede
    //     Wiederholung — die leisen Wiederholungen werden dann angehoben
    const std::vector<float> erstVerzerrt = durchKette({{verzerrung, viertel}}, schlag);
    const std::vector<float> erstEcho = durchKette({{viertel, verzerrung}}, schlag);
    CHECK(erstVerzerrt != erstEcho);
    const auto spaet = [&](const std::vector<float>& werte) {
        // ab der zweiten Wiederholung (sie liegt bei 1 s, die dritte bei 1,5 s)
        return summeBetraege(std::vector<float>(werte.begin() + 2 * static_cast<std::ptrdiff_t>(0.9 * kRate), werte.end()));
    };
    CHECK(spaet(erstEcho) > spaet(erstVerzerrt) * 1.5);

    // --- jeder Baustein beliebig oft: zwei Echos rechnen beide
    const std::vector<float> einEcho = durchKette({{viertel}}, schlag);
    const std::vector<float> zweiEchos = durchKette({{viertel, sechzehntel}}, schlag);
    CHECK(zweiEchos != einEcho);
    // zwischen Schlag und erster Viertel-Wiederholung (0,5 s) ist mit einem Echo Stille, mit zweien nicht
    const auto luecke = [&](const std::vector<float>& werte) {
        return summeBetraege(std::vector<float>(werte.begin() + 2 * static_cast<std::ptrdiff_t>(0.1 * kRate),
                                                werte.begin() + 2 * static_cast<std::ptrdiff_t>(0.45 * kRate)));
    };
    CHECK(luecke(einEcho) == 0.0);
    CHECK(luecke(zweiEchos) > 1.0);

    // --- ein ausgeschalteter Baustein steht in der Reihe und wird uebersprungen
    ClipDistortion aus = verzerrung;
    aus.an = false;
    ClipFilter filterAus{false, FilterArt::HighPass, 5000.0, 0.5};
    CHECK(durchKette({{aus, viertel, filterAus}}, schlag) == einEcho);

    // --- der Filter: die Grenze in Hertz, gleich welche Note gespielt wird
    const std::vector<float> tiefTon = sinusTon(200.0, frames);
    const auto pegel = [&](const ClipFilter& filter, const std::vector<float>& ton) {
        const std::vector<float> aus = durchKette({{filter}}, ton);
        // die zweite Haelfte: der Filter ist eingeschwungen
        return summeBetraege(std::vector<float>(aus.begin() + frames, aus.end())) /
               summeBetraege(std::vector<float>(ton.begin() + frames, ton.end()));
    };
    CHECK(pegel({true, FilterArt::HighPass, 2000.0, 0.0}, tiefTon) < 0.02);  // 200 Hz unter 2 kHz: 40 dB weg
    CHECK(pegel({true, FilterArt::LowPass, 2000.0, 0.0}, tiefTon) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(pegel({true, FilterArt::Bandpass, 200.0, 0.5}, tiefTon) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(pegel({true, FilterArt::Bandpass, 4000.0, 0.5}, tiefTon) < 0.05);
    CHECK(pegel({true, FilterArt::LowPass, 100.0, 0.0}, sinusTon(1000.0, frames)) < 0.02);
    // Resonance betont die Grenze: ein Ton genau dort kommt mit ihr lauter heraus als ohne
    const std::vector<float> anDerGrenze = sinusTon(1000.0, frames, 0.2f);
    CHECK(pegel({true, FilterArt::LowPass, 1000.0, 0.8}, anDerGrenze) > pegel({true, FilterArt::LowPass, 1000.0, 0.0}, anDerGrenze) * 1.5);
    // gleich in welchen Bloecken gerechnet wird
    const ClipEffects alle{{ClipFilter{true, FilterArt::Bandpass, 800.0, 0.6}, sechzehntel, verzerrung,
                            ClipFilter{true, FilterArt::LowPass, 3000.0, 0.2}, ClipHall{true, 0.5, 1.0, 0.4, 0.3}}};
    CHECK(durchKette(alle, schlag, 441) == durchKette(alle, schlag, 64));
    CHECK(durchKette(alle, schlag, 441) == durchKette(alle, schlag, frames));

    // --- der Nachklang ueberlebt, wenn ein Baustein anderer Art dazukommt: der erste Echo hier
    //     gehoert zum ersten Echo dort
    ClipEffectChain alt;
    alt.setUp({{viertel}}, kRate, 120.0);
    std::vector<float> anfang(schlag.begin(), schlag.begin() + 2 * 4410);
    alt.compute(anfang.data(), 4410);
    ClipEffectChain neu;
    neu.setUp({{filterAus, viertel}}, kRate, 120.0);
    neu.apply(alt);
    std::vector<float> stille(2 * static_cast<std::size_t>(frames), 0.0f);
    neu.compute(stille.data(), frames);
    CHECK(summeBetraege(stille) > 1.0);  // das Echo des Schlags kommt noch
    ClipEffectChain leer;
    leer.setUp({{filterAus, viertel}}, kRate, 120.0);
    std::vector<float> nichts(2 * static_cast<std::size_t>(frames), 0.0f);
    leer.compute(nichts.data(), frames);
    CHECK(summeBetraege(nichts) < 1.0e-6);  // ohne uebernommenes Gedaechtnis: Stille (bis auf den Schutz vor Denormalen)

    // --- der Clip klingt mit einem Filter mit Resonanz etwas laenger nach
    CHECK(tailSeconds({{ClipFilter{true, FilterArt::LowPass, 40.0, 1.0}}}, 120.0) > 0.3);
    CHECK(tailSeconds({{ClipFilter{true, FilterArt::LowPass, 5000.0, 0.0}}}, 120.0) < 0.01);
    CHECK(tailSeconds({{filterAus}}, 120.0) == 0.0);
}

TEST_CASE("Loop Signal path Messung: acht Bausteine an der Schicht und am Clip — die Rechenzeit")
{
    // Drei Laeufe je Stellung, davor und danach die Taktprobe: dauert sie laenger als sonst,
    // hat der Rechner gedrosselt und die Zahl gilt nicht. Geprueft wird nur, dass es traegt.
    const LayerFilter filter{FilterArt::Bandpass, 3.0, 2.0, 0.4};
    Instrument eins = mitReihe(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, LayerEnvelope{}});
    Instrument acht = mitReihe(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, filter, LayerDrive{0.3}, filter, LayerEnvelope{},
                                                   filter, LayerDrive{0.3}});
    for (Instrument* instrument : {&eins, &acht})
    {
        instrument->layers[0].voices = 3;
        instrument->layers[0].releaseMs = 1000.0;
    }
    const auto messeTon = [&](const std::string& name, const Instrument& instrument) {
        double bester = 1.0e30;
        for (int lauf = 1; lauf <= 3; ++lauf)
        {
            const double davor = taktprobeMs();
            const auto start = std::chrono::steady_clock::now();
            const Sound klang = renderTone(instrument, 60, 1000.0, kRate);  // zwei Sekunden Ton
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double danach = taktprobeMs();
            const double sekunden = static_cast<double>(klang.frames()) / kRate;
            bester = std::min(bester, ms / sekunden);
            MESSAGE(name << ", Lauf " << lauf << ": " << ms << " ms fuer " << sekunden << " s Ton = " << ms / sekunden
                         << " ms je Sekunde; Taktprobe davor " << davor << " ms, danach " << danach << " ms");
        }
        return bester;
    };
    const double schichtEins = messeTon("Schicht mit Filter, Drive, Envelope", eins);
    const double schichtAcht = messeTon("Schicht mit acht Bausteinen (vier Filter, drei Drive)", acht);
    // ein Ton wird vorab gerechnet, nicht im Ton-Thread: er darf dauern, aber nicht ewig
    CHECK(schichtAcht < 1000.0);
    MESSAGE("Schicht: acht Bausteine kosten das " << schichtAcht / schichtEins << "-fache der alten Reihe");

    const int sekunden = 5;
    const int frames = sekunden * kRate;
    std::vector<float> ton(2 * static_cast<std::size_t>(frames));
    std::uint32_t folge = 12345u;
    for (float& wert : ton)
    {
        folge = folge * 1664525u + 1013904223u;
        wert = (static_cast<float>(folge >> 8) / 8388608.0f - 1.0f) * 0.5f;
    }
    const ClipHall hall{true, 0.5, 1.8, 0.4, 0.25};
    const ClipEffects alteReihe{{ClipDistortion{true, 0.3, 0.5, 1.0}, ClipEcho{true, EchoTime::DottedEighth, 0.4, 0.3, 0.35}, hall}};
    const ClipEffects achtHall{{hall, hall, hall, hall, hall, hall, hall, hall}};
    const ClipFilter clipFilter{true, FilterArt::LowPass, 2000.0, 0.3};
    const ClipEffects achtFilter{{clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter, clipFilter}};
    const auto messeKette = [&](const std::string& name, const ClipEffects& effekte) {
        double bester = 1.0e30;
        for (int lauf = 1; lauf <= 3; ++lauf)
        {
            ClipEffectChain kette;
            kette.setUp(effekte, kRate, 120.0);
            std::vector<float> werte = ton;
            const double davor = taktprobeMs();
            const auto start = std::chrono::steady_clock::now();
            for (int stelle = 0; stelle < frames; stelle += 441)
                kette.compute(werte.data() + 2 * static_cast<std::ptrdiff_t>(stelle), std::min(441, frames - stelle));
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double danach = taktprobeMs();
            bester = std::min(bester, ms / sekunden);
            MESSAGE(name << ", Lauf " << lauf << ": " << ms / sekunden << " ms je Sekunde Ton (" << ms / sekunden / 10.0
                         << " % eines Kerns); Taktprobe davor " << davor << " ms, danach " << danach << " ms");
        }
        return bester;
    };
    const double alt = messeKette("Clip mit Distortion, Echo, Reverb", alteReihe);
    const double halle = messeKette("Clip mit acht Reverb", achtHall);
    const double filterKette = messeKette("Clip mit acht Filtern", achtFilter);
    // die Kette rechnet im Ton-Thread: sie muss schneller sein, als der Ton laeuft
    CHECK(alt < 1000.0);
    CHECK(halle < 1000.0);
    CHECK(filterKette < 1000.0);
}

TEST_CASE("Loop Instrument Messung: ein Ton mit einer, vier, sechs und acht Schichten — Rechenzeit und Spitze")
{
    // Frage Patrik (S114, S120): kann ein Instrument mehr als vier Schichten tragen? `rendereTon`
    // rechnet, was im Instrument steht — die Grenze `kSchichtenMax` setzen die Datei und der
    // Creator. Jede Schicht hier ist eine teure: Saege, drei Stimmen, Filter, Drive, ein langer
    // Ausklang. Drei Laeufe je Zahl mit der Taktprobe; geprueft wird nur, dass es traegt.
    const LayerFilter filter{FilterArt::LowPass, 6.0, 2.0, 0.2};
    Instrument vorlage = mitReihe(Oscillation::Sawtooth, {filter, LayerDrive{0.3}, LayerEnvelope{}});
    vorlage.layers[0].voices = 3;
    vorlage.layers[0].detuneCent = 8.0;
    vorlage.layers[0].releaseMs = 1000.0;
    const int versatz[8] = {0, 12, 7, -12, 19, 4, 24, -5};
    double eine = 0.0;
    for (const int zahl : {1, 4, 6, 8})
    {
        Instrument instrument = vorlage;
        instrument.layers.resize(static_cast<std::size_t>(zahl), vorlage.layers[0]);
        for (int i = 0; i < zahl; ++i) instrument.layers[static_cast<std::size_t>(i)].offsetSemitones = versatz[i];
        double bester = 1.0e30;
        float spitze = 0.0f;
        for (int lauf = 1; lauf <= 3; ++lauf)
        {
            const double davor = taktprobeMs();
            const auto start = std::chrono::steady_clock::now();
            const Sound klang = renderTone(instrument, 60, 1000.0, kRate);  // zwei Sekunden Ton
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double danach = taktprobeMs();
            const double sekunden = static_cast<double>(klang.frames()) / kRate;
            bester = std::min(bester, ms / sekunden);
            for (const float wert : klang.data) spitze = std::max(spitze, std::abs(wert));
            MESSAGE(zahl << " Schichten, Lauf " << lauf << ": " << ms << " ms fuer " << sekunden << " s Ton = " << ms / sekunden
                         << " ms je Sekunde; Taktprobe davor " << davor << " ms, danach " << danach << " ms");
        }
        if (zahl == 1) eine = bester;
        // ein Ton wird vorab gerechnet, nicht im Ton-Thread: er darf dauern, aber nicht ewig
        CHECK(bester < 1000.0);
        // die Schichten werden addiert: mit jeder waechst die Spitze, wenn keiner die Level zuruecknimmt
        MESSAGE(zahl << " Schichten: " << bester << " ms je Sekunde Ton, das " << bester / eine
                     << "-fache einer Schicht; Spitze des Tons " << spitze << " (alle Level auf 1)");
    }
}
