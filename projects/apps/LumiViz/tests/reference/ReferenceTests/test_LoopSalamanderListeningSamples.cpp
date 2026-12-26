/**
 ****************************************************************************************
 * @file   test_LoopSalamanderListeningSamples.cpp
 * @brief  Loop, stage 31d-5: listening samples against Salamander, equally loud after EBU R128
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S151: UF4 a, UF7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_31D_WAV=<folder>` together with `LUMIVIZ_SALAMANDER=<folder>` stores the samples
 * (Patrik listens to them together later); without the two the case reports that and checks nothing.
 *
 * UF7 a: A0, C2, C4, C6, C8 at mf and C4 at pp and ff; per tone one after the other Salamander, the
 * model before 31d (the default before 31d-4, written out here) and the model after 31d (the
 * default); every version at −23 LUFS integrated (`AudioCore/Loudness`); the layer of Salamander
 * is assigned by the measurement (level at the beginning against v16 like the velocity level against 0 dB in the
 * model); held as long as the recording before its fade, then cut (50 ms fade-out). UF4 a: at C4
 * adjacent layers of Salamander and velocity levels of the model 1, 2, 3 and 6 dB apart, equally
 * loud per pair — for the step of the velocity levels by Patrik's verdict. `liste.txt` with attribution CC BY 3.0.
 *
 * 31d-8 (S157, SP1 a, step 8.5): `LUMIVIZ_31D8_WAV=<folder>` with `LUMIVIZ_SALAMANDER` stores the
 * samples for u (impulse per string) at 33, 60, 84 at mf and ff, γ and δ at 24 and 27 (Salamander
 * has only minor thirds; γ acts only with δ, δ only at keys with one string) — per file Salamander
 * and four values within SQ2 a; Patrik chooses by ear (8.6).
 *
 * PV1 a (S164, ZZ1 a; built S166): `LUMIVIZ_PV1_WAV=<folder>` with `LUMIVIZ_SALAMANDER` stores per key 33, 60, 84 and
 * layer of the search (v6, v10, v16) Salamander | default | search 7.5.12 "without A4" (the point from
 * `proben/S165_suche2_probe_ohne_a4/ergebnis_1.txt`, only a suggestion for the ear), plus in `liste.txt` per key the
 * quantities of the target against both versions, by length, tail and beating — Patrik sets u, γ, δ by ear.
 *
 * 31i-5 (S307, FW1 a): `LUMIVIZ_31I_WAV=<…\cmake\hoerproben\LumiViz\fluegel_31i>` with
 * `LUMIVIZ_31I_NEW=<grand_piano_31i.lvinst>` and `LUMIVIZ_SALAMANDER` writes the blind list for HoerTest_Helper:
 * default against the set of the search at measured keys, at keys in between, in scales and in music, plus both against
 * the recording. `LUMIVIZ_31I_JUMPS=<file.tsv>` measures the same versions chromatically (level, length, loudness
 * per key), with `LUMIVIZ_31I_WITHOUT_SOUNDBOARD=1` without the soundboard, with `LUMIVIZ_31I_SOUNDS=<folder>` per key also 3
 * s as WAV; evaluation `proben/S307_suche30/spruenge.py`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/HearingThresholds.hpp"
#include "ModelMeasurement.hpp"
#include "ModelTone.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Search.hpp"
#include "SearchCurves.hpp"
#include "InstrumentMeasure/TargetSum.hpp"

#include "AudioCore/Loudness.hpp"
#include "audio/WavFile.hpp"
#include "AudioCore/WavFormat.hpp"
#include "GrandPianoLayer.hpp"
#include "ListeningListStore.hpp"
#include "ListeningListLevel.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneCache.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTemporaryDir>
#include <QtGlobal>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::measure;

namespace
{

constexpr double kTargetLufs = -23.0;
constexpr int kRate = modeltest::kRate;

/// The default before 31d-4 (state 339d40a2): the quantities that 31d-4 set, as they were before.
lumi::core_models::hammer::HammerString defaultsBefore31d()
{
    lumi::core_models::hammer::HammerString s = lumi::core_models::hammer::defaultHammerString();
    s.inharmonicity.points.clear();
    for (const int m : {21, 33, 45, 57, 69, 81, 93, 105, 108})
        s.inharmonicity.points.push_back({m, lumi::core_models::hammer::rigaudB(m, lumi::core_models::hammer::kRigaudBassSlope, lumi::core_models::hammer::kRigaudBassIntercept)});
    s.bridgeAngleDegrees = {{{21, 2.0}, {108, 2.0}}, {}};
    s.decayS = {{{21, 25.0}, {33, 20.0}, {45, 15.0}, {57, 10.0}, {69, 6.0}, {81, 3.0}, {93, 1.5}, {105, 0.7}, {108, 0.5}}, {}};
    s.decayLateS = {{{21, 75.0}, {33, 60.0}, {45, 45.0}, {57, 30.0}, {69, 18.0}, {81, 9.0}, {93, 4.5}, {105, 2.1}, {108, 1.5}}, {}};
    s.decayHigh = {{{21, 0.2}, {108, 0.2}}, {}};
    s.detuneCent = {{{21, 1.0}, {108, 1.0}}, {}};
    return s;
}

/// The level at the beginning of a stereo tone (both channels together), in dB.
double level(const std::vector<float>& stereo)
{
    auto [l, r] = separate(stereo);
    for (std::size_t i = 0; i < l.size(); ++i) l[i] = 0.5 * (l[i] + r[i]);
    double peak = 0.0;
    for (const double x : l) peak = std::max(peak, std::abs(x));
    std::size_t onset = 0;
    while (onset < l.size() && std::abs(l[onset]) <= 0.01 * peak) ++onset;
    return levelAtStart(l, kRate, static_cast<double>(onset) / kRate);
}

/// Cut to `frames`, the last 50 ms faded out, set to `kTargetLufs`; returns the gain in dB.
double normalizeLoudness(std::vector<float>& stereo, std::size_t frames)
{
    stereo.resize(2 * std::min(frames, stereo.size() / 2));
    const std::size_t fade = std::min<std::size_t>(stereo.size() / 2, kRate / 20);
    for (std::size_t f = 0; f < fade; ++f)
    {
        const auto factor = static_cast<float>(static_cast<double>(f) / static_cast<double>(fade));
        const std::size_t i = stereo.size() / 2 - 1 - f;
        stereo[2 * i] *= factor;
        stereo[2 * i + 1] *= factor;
    }
    const double lufs = lumi::audio::measureLoudness(stereo, kRate).lufs;
    const double db = kTargetLufs - lufs;
    const auto factor = static_cast<float>(std::pow(10.0, db / 20.0));
    for (float& v : stereo) v *= factor;
    return db;
}

double peakDb(const std::vector<float>& stereo)
{
    float s = 0.0f;
    for (const float v : stereo) s = std::max(s, std::abs(v));
    return 20.0 * std::log10(std::max(s, 1e-9f));
}

/// The versions together softer until the highest peak lies at −1 dBFS (among each other they stay
/// equally loud); returns the reduction in dB (0 if none is needed).
double belowPeak(std::vector<std::vector<float>*> versions)
{
    double peak = -300.0;
    for (const std::vector<float>* f : versions) peak = std::max(peak, peakDb(*f));
    if (peak <= -1.0) return 0.0;
    const auto factor = static_cast<float>(std::pow(10.0, (-1.0 - peak) / 20.0));
    for (std::vector<float>* f : versions)
        for (float& v : *f) v *= factor;
    return peak + 1.0;
}

/// Parts one after the other with one second of silence in between.
std::vector<float> sequence(const std::vector<std::vector<float>>& parts)
{
    std::vector<float> f;
    for (std::size_t i = 0; i < parts.size(); ++i)
    {
        if (i > 0) f.insert(f.end(), 2 * static_cast<std::size_t>(kRate), 0.0f);
        f.insert(f.end(), parts[i].begin(), parts[i].end());
    }
    return f;
}

SalamanderKey key(int midi)
{
    for (const SalamanderKey& t : salamanderKeys())
        if (t.midi == midi) return t;
    return SalamanderKey{};
}

/// A layer of Salamander as stereo (48 kHz).
std::vector<float> readLayer(const std::filesystem::path& salamander, int midi, int layer)
{
    const std::filesystem::path file = salamanderFile(salamander, key(midi), layer);
    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(file);
    REQUIRE_MESSAGE(wav.has_value(), file.string());
    REQUIRE(wav->rate == kRate);
    return wav->stereo;
}

/// A tone of the model, held `hold` s, as in the program.
std::vector<float> compute(const lumi::loop::Instrument& instrument, int midi, int velocityLevel, double hold)
{
    lumi::loop::ToneSpec spec;
    spec.height = midi;
    spec.durationMs = static_cast<int>(1000.0 * hold);
    spec.velocityLevel = velocityLevel;
    return lumi::loop::renderTone(instrument, spec, kRate).data;
}

/// The layer of Salamander for the velocity level of the model: its level at the beginning lies against v16 as the
/// velocity level lies against 0 dB in the model `model`; `distance` receives the deviation in dB.
int matchingLayer(const std::filesystem::path& salamander, const lumi::loop::Instrument& model, int midi, int velocityLevel,
                  double& distance)
{
    const double modelDistance = level(compute(model, midi, velocityLevel, 1.0)) - level(compute(model, midi, 0, 1.0));
    const double loudness = level(readLayer(salamander, midi, kLayers));
    int layer = kLayers;
    distance = 1e9;
    for (int e = 1; e <= kLayers; ++e)
    {
        const double d = std::abs(level(readLayer(salamander, midi, e)) - loudness - modelDistance);
        if (d < distance)
        {
            distance = d;
            layer = e;
        }
    }
    return layer;
}

/// How long Salamander sounds at this layer before the recording fades out (frames).
std::size_t framesBeforeFade(const std::vector<float>& stereo)
{
    std::vector<double> sum(stereo.size() / 2);
    for (std::size_t i = 0; i < sum.size(); ++i) sum[i] = static_cast<double>(stereo[2 * i]) + stereo[2 * i + 1];
    return endBeforeFade(sum, kRate);
}

/// A curve, the same value at every key.
lumi::core_models::Curve everywhere(double value)
{
    return {{{21, value}, {108, value}}, {}};
}

std::string number(int nr)
{
    return (nr < 10 ? "0" : "") + std::to_string(nr);
}

const std::filesystem::path kStructureFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt";
const std::filesystem::path kTargetFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_ziel.txt";
const std::filesystem::path kHearingThresholdsFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/hoerschwellen.txt";
/// The way "without A4" of the search 7.5.12 (S165): audibly hit 60 of 104 at the six keys (PV1 a).
const std::filesystem::path kSearchWithoutA4 = "projects/apps/LumiViz/docs/modellierung/hammer-saite/proben/S165_suche2_probe_ohne_a4";

std::string decimal(double value, int positions)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(positions) << value;
    return s.str();
}

/// The impulse at a velocity level as in the compute core (`HammerTone.cpp`, US2 a): soft and loud at their velocity
/// levels, linear in between.
double impulseAt(const lumi::core_models::hammer::HammerString& s, int midi, int velocityLevel)
{
    const double interpolated = std::clamp(static_cast<double>(velocityLevel - lumi::core_models::hammer::kImpulseLevelSoft) /
                                           (lumi::core_models::hammer::kImpulseLevelLoud - lumi::core_models::hammer::kImpulseLevelSoft),
                                       0.0, 1.0);
    const double soft = std::clamp(lumi::core_models::valueAtNote(s.impulseSoft, midi, lumi::core_models::Scale::Linear), 0.0, 1.0);
    const double loudness = std::clamp(lumi::core_models::valueAtNote(s.impulseLoud, midi, lumi::core_models::Scale::Linear), 0.0, 1.0);
    return soft + interpolated * (loudness - soft);
}

/// What a quantity of the target listens to: length (envelope forward), tail (late stage, kink) or beating.
const char* hearingGroupOf(const std::string& size)
{
    if (size.rfind("vorwaerts_t60", 0) == 0 || size.rfind("huelle_", 0) == 0) return "Laenge";
    if (size.rfind("t60_spaet", 0) == 0 || size.rfind("knick_tiefe", 0) == 0) return "Nachklang";
    if (size.rfind("schwebung", 0) == 0 || size.rfind("tiefe_db", 0) == 0) return "Schwebung";
    return "sonst";
}

/// The questions of the listening test PV1 (S166, request Patrik): per sound on 1–5, the poles left and right. They aim at
/// what 8.6 and 31d-7 C need — timbre and the hollow, sine-like quality ("hoelele", Patrik S166), length and
/// tail (HW4 a), beating (u, γ, δ).
QJsonArray hoertestQuestions()
{
    const auto prompt = [](const char* id, const char* text, const char* left, const char* right) {
        return QJsonObject{{QStringLiteral("id"), QString::fromUtf8(id)},
                           {QStringLiteral("text"), QString::fromUtf8(text)},
                           {QStringLiteral("links"), QString::fromUtf8(left)},
                           {QStringLiteral("rechts"), QString::fromUtf8(right)}};
    };
    return QJsonArray{prompt("gesamt", "Klingt wie ein echter Flügel", "gar nicht", "ganz"),
                      prompt("farbe", "Klangfarbe", "dumpf", "hell, farbig"),
                      prompt("hohl", "Hohl, ein einzelner Sinus hörbar", "gar nicht", "stark"),
                      prompt("laenge", "Länge: wie lange man den Ton hört", "kurz", "lang"),
                      prompt("nachklang", "Nachklang: leiser Rest nach dem ersten Abklingen", "keiner", "deutlich"),
                      prompt("schwebung", "Schwebung: Wabern, Pulsieren", "ruhig", "stark")};
}

/// Σ r² of a key from the section "Je Taste und Groesse" of a result file of the search; −1 without the line.
double sumFromFile(const std::string& text, int midi)
{
    const std::size_t section = text.find("## Je Taste und Groesse");
    if (section == std::string::npos) return -1.0;
    const std::string header = "\n" + std::to_string(midi) + " | ";
    const std::size_t row = text.find(header, section);
    if (row == std::string::npos) return -1.0;
    return std::stod(text.substr(row + header.size()));
}

}  // namespace

TEST_CASE("Loop Salamander 31d-5 listening samples (LUMIVIZ_31D_WAV)")
{
    const QString targetVariable = qEnvironmentVariable("LUMIVIZ_31D_WAV");
    const QString salamanderVariable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (targetVariable.isEmpty() || salamanderVariable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D_WAV=<folder> with LUMIVIZ_SALAMANDER=<folder> stores the listening samples 31d");
        return;
    }
    const std::filesystem::path target = targetVariable.toStdU16String();
    const std::filesystem::path salamander = salamanderVariable.toStdU16String();
    std::filesystem::create_directories(target);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();

    const lumi::core_models::hammer::HammerString beforeString = defaultsBefore31d();
    lumi::loop::Instrument before = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &beforeString);
    grandpianotest::setUndampedFrom(before.layers[0], 91);  // the default before D1 a
    const lumi::loop::Instrument to = modeltest::grandPiano(QStringLiteral("lib:steinway_d"));
    const auto readLayer = [&](int midi, int layer) { return ::readLayer(salamander, midi, layer); };

    std::ostringstream list;
    list << std::fixed << std::setprecision(1)
          << "Hoerproben 31d (UF7 a, UF4 a), gleich laut auf " << kTargetLufs << " LUFS integriert (EBU R128).\n"
          << "Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0 (http://creativecommons.org/licenses/by/3.0/),\n"
          << "Fassung 48 kHz/24 bit von archive.org; hier geschnitten und im Pegel angeglichen.\n"
          << "Modell: Hammer-Saite mit dem Boden des Steinway D (lib:steinway_d), wie im Programm.\n\n"
          << "Je Datei hintereinander, mit einer Sekunde Stille: Salamander | Modell vor 31d | Modell nach 31d-4\n"
          << "(nach der Nacharbeit 31d-6 kommt eine vierte Fassung dazu).\n\n";

    // UF7 a: the tones
    const struct
    {
        int midi;
        const char* name;
        const char* strength;
        int velocityLevel;
    } tones[] = {{21, "a0", "mf", -12}, {36, "c2", "mf", -12}, {60, "c4", "mf", -12}, {84, "c6", "mf", -12},
                 {108, "c8", "mf", -12}, {60, "c4", "pp", -26}, {60, "c4", "ff", 0}};
    int nr = 1;
    for (const auto& t : tones)
    {
        CAPTURE(t.midi);
        // the layer of Salamander: level at the beginning against v16 like the velocity level against 0 dB in the model
        // (after 31d)
        double best = 0.0;
        const int layer = matchingLayer(salamander, to, t.midi, t.velocityLevel, best);
        std::vector<float> sal = readLayer(t.midi, layer);
        const std::size_t frames = framesBeforeFade(sal);
        const double holdS = static_cast<double>(frames) / kRate;
        std::vector<float> v = compute(before, t.midi, t.velocityLevel, holdS);
        std::vector<float> n = compute(to, t.midi, t.velocityLevel, holdS);
        const double gs = normalizeLoudness(sal, frames);
        const double gv = normalizeLoudness(v, frames);
        const double gn = normalizeLoudness(n, frames);
        const double softer = belowPeak({&sal, &v, &n});
        const std::string file = (nr < 10 ? "0" : "") + std::to_string(nr) + "_" + t.name + "_" + t.strength + ".wav";
        const std::vector<float> f = sequence({sal, v, n});
        REQUIRE(lumi::audio::writeWav(QString::fromStdU16String((target / file).u16string()), f, kRate, lumi::audio::WavDepth::Float32)
                    .written);
        list << file << ": " << t.name << ' ' << t.strength << " (Stufe " << t.velocityLevel << " dB; Salamander v" << layer
              << ", Abstand zu v16 wie die Stufe zu 0 dB auf " << best << " dB), je " << holdS << " s; Verstaerkung Salamander "
              << gs << " dB, vor " << gv << " dB, nach " << gn << " dB" << (softer > 0.0 ? "; alle drei gemeinsam " : "")
              << (softer > 0.0 ? std::to_string(softer).substr(0, 4) + " dB leiser (Spitze −1 dBFS), also " +
                                     std::to_string(kTargetLufs - softer).substr(0, 5) + " LUFS"
                               : std::string())
              << "; Spitzen " << peakDb(sal) << " / " << peakDb(v) << " / " << peakDb(n) << " dBFS\n";
        ++nr;
    }

    // UF4 a: adjacent velocity levels at C4, equally loud per pair, 3 s each
    const auto frames3 = static_cast<std::size_t>(3 * kRate);
    std::vector<std::vector<float>> salPairs;
    list << "\n" << (nr < 10 ? "0" : "") << nr << "_c4_stufen_salamander.wav: Paare benachbarter Ebenen, je Paar gleich laut, A und B mit 1 s Stille, ebenso zwischen den Paaren:";
    for (const int e : {4, 8, 12})
    {
        std::vector<float> a = readLayer(60, e);
        std::vector<float> b = readLayer(60, e + 1);
        normalizeLoudness(a, frames3);
        normalizeLoudness(b, frames3);
        belowPeak({&a, &b});
        salPairs.push_back(sequence({a, b}));
        list << " v" << e << "/v" << e + 1;
    }
    REQUIRE(lumi::audio::writeWav(QString::fromStdU16String(
                                         (target / ((nr < 10 ? "0" : "") + std::to_string(nr) + "_c4_stufen_salamander.wav")).u16string()),
                                     sequence(salPairs), kRate, lumi::audio::WavDepth::Float32)
                .written);
    ++nr;
    std::vector<std::vector<float>> modelPairs;
    list << "\n" << (nr < 10 ? "0" : "") << nr << "_c4_stufen_modell.wav: Modell nach 31d, Stufe −12 dB gegen −12 + d, je Paar gleich laut:";
    for (const int d : {1, 2, 3, 6})
    {
        std::vector<float> a = compute(to, 60, -12, 3.0);
        std::vector<float> b = compute(to, 60, -12 + d, 3.0);
        normalizeLoudness(a, frames3);
        normalizeLoudness(b, frames3);
        belowPeak({&a, &b});
        modelPairs.push_back(sequence({a, b}));
        list << " d = " << d << " dB";
    }
    REQUIRE(lumi::audio::writeWav(QString::fromStdU16String(
                                         (target / ((nr < 10 ? "0" : "") + std::to_string(nr) + "_c4_stufen_modell.wav")).u16string()),
                                     sequence(modelPairs), kRate, lumi::audio::WavDepth::Float32)
                .written);
    list << "\n\nFrage zum Stufenschritt (UF4 a, HT6 a): bei welchem Abstand unterscheidet man die Klangfarbe nicht mehr?\n";
    std::ofstream(target / "liste.txt", std::ios::binary) << list.str();
    MESSAGE(list.str());
}

TEST_CASE("Loop Salamander 31d-8 listening samples u; gamma; delta (LUMIVIZ_31D8_WAV)")
{
    // 31d-8, step 8.5 (SP1 a): no source has measured u, γ and δ (SQ2 a: only limits) — Patrik chooses them
    // by ear. Per file first Salamander, then the model with four values of the one quantity, everything else the
    // default; every version at −23 LUFS, together below −1 dBFS; held like Salamander, at most 12 s.
    const QString targetVariable = qEnvironmentVariable("LUMIVIZ_31D8_WAV");
    const QString salamanderVariable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (targetVariable.isEmpty() || salamanderVariable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D8_WAV=<folder> with LUMIVIZ_SALAMANDER=<folder> stores the listening samples 31d-8 (u, gamma, delta)");
        return;
    }
    const std::filesystem::path target = targetVariable.toStdU16String();
    const std::filesystem::path salamander = salamanderVariable.toStdU16String();
    std::filesystem::create_directories(target);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();

    const lumi::core_models::hammer::HammerString basis = lumi::core_models::hammer::defaultHammerString();
    const lumi::loop::Instrument defaultValue = modeltest::grandPiano(QStringLiteral("lib:steinway_d"));
    enum class Quantity
    {
        Impulse,
        Angle,
        Planes
    };
    const struct
    {
        Quantity size;
        int midi;
        const char* name;
        const char* strength;
        int velocityLevel;
        std::array<double, 4> values;
    } probes[] = {
        {Quantity::Impulse, 33, "a1", "mf", -12, {0.0, 0.15, 0.3, 0.5}},  {Quantity::Impulse, 33, "a1", "ff", 0, {0.0, 0.15, 0.3, 0.5}},
        {Quantity::Impulse, 60, "c4", "mf", -12, {0.0, 0.15, 0.3, 0.5}},  {Quantity::Impulse, 60, "c4", "ff", 0, {0.0, 0.15, 0.3, 0.5}},
        {Quantity::Impulse, 84, "c6", "mf", -12, {0.0, 0.15, 0.3, 0.5}},  {Quantity::Impulse, 84, "c6", "ff", 0, {0.0, 0.15, 0.3, 0.5}},
        // γ acts only with δ (measured S157: at 24, 33, 60, 84 with δ = 0 all four versions are bit for bit
        // the same) — δ is set only at keys with one string, so γ there, with δ = 3 cents (middle after Tan 2017)
        {Quantity::Angle, 24, "c1", "mf", -12, {0.0, 5.0, 10.0, 20.0}}, {Quantity::Angle, 27, "ds1", "mf", -12, {0.0, 5.0, 10.0, 20.0}},
        {Quantity::Planes, 24, "c1", "mf", -12, {0.0, 2.0, 4.0, 6.0}},   {Quantity::Planes, 27, "ds1", "mf", -12, {0.0, 2.0, 4.0, 6.0}},
    };

    std::ostringstream list;
    list << std::fixed << std::setprecision(1) << "Hoerproben 31d-8 (SP1 a, Schritt 8.5), gleich laut auf " << kTargetLufs
          << " LUFS integriert (EBU R128).\n"
          << "Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0 (http://creativecommons.org/licenses/by/3.0/),\n"
          << "Fassung 48 kHz/24 bit von archive.org; hier geschnitten und im Pegel angeglichen.\n"
          << "Modell: Hammer-Saite mit dem Boden des Steinway D (lib:steinway_d), wie im Programm; alles ausser der\n"
          << "einen Groesse ist die Vorgabe nach 31d-4. Gehalten wie Salamander vor der Blende, hoechstens 12 s.\n\n"
          << "Je Datei hintereinander, mit einer Sekunde Stille: Salamander | Modell Wert 1 | Wert 2 | Wert 3 | Wert 4.\n"
          << "u = ungleicher Stoss der Saiten im Chor (leise = laut); gamma = Winkel der zweiten Schwingungsebene\n"
          << "(delta dabei 3 Cent); delta = ihre Verstimmung (gamma dabei 10 Grad). gamma und delta wirken nur zusammen\n"
          << "und nur an Tasten mit einer Saite (A0-F#1); im Chor traegt die Verstimmung der Saiten die Schwebung.\n\n";
    int nr = 1;
    for (const auto& p : probes)
    {
        CAPTURE(p.midi);
        double distance = 0.0;
        const int layer = matchingLayer(salamander, defaultValue, p.midi, p.velocityLevel, distance);
        std::vector<float> sal = readLayer(salamander, p.midi, layer);
        const std::size_t frames = std::min(framesBeforeFade(sal), static_cast<std::size_t>(12 * kRate));
        const double holdS = static_cast<double>(frames) / kRate;
        std::vector<std::vector<float>> parts;
        parts.push_back(std::move(sal));
        for (const double w : p.values)
        {
            lumi::core_models::hammer::HammerString stringIndex = basis;
            if (p.size == Quantity::Impulse)
            {
                stringIndex.impulseSoft = everywhere(w);
                stringIndex.impulseLoud = everywhere(w);
            }
            else if (p.size == Quantity::Angle)
            {
                stringIndex.polarizationAngleDegrees = everywhere(w);
                stringIndex.polarizationCent = everywhere(3.0);
            }
            else
            {
                stringIndex.polarizationAngleDegrees = everywhere(10.0);
                stringIndex.polarizationCent = everywhere(w);
            }
            const lumi::loop::Instrument model = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            parts.push_back(compute(model, p.midi, p.velocityLevel, holdS));
        }
        std::vector<std::vector<float>*> pointer;
        for (std::vector<float>& t : parts)
        {
            normalizeLoudness(t, frames);
            pointer.push_back(&t);
        }
        const double softer = belowPeak(pointer);
        const char* size = p.size == Quantity::Impulse ? "u" : p.size == Quantity::Angle ? "gamma" : "delta";
        const char* unit = p.size == Quantity::Impulse ? "" : p.size == Quantity::Angle ? " Grad" : " Cent";
        const std::string file = number(nr) + "_" + size + "_" + p.name + "_" + p.strength + ".wav";
        REQUIRE(lumi::audio::writeWav(QString::fromStdU16String((target / file).u16string()), sequence(parts), kRate,
                                         lumi::audio::WavDepth::Float32)
                    .written);
        list << file << ": " << size << " an " << p.name << " (MIDI " << p.midi << ") " << p.strength << " (Stufe " << p.velocityLevel
              << " dB; Salamander v" << layer << ", auf " << distance << " dB), je " << holdS << " s; Modell mit " << size << " =";
        for (const double w : p.values) list << ' ' << std::setprecision(2) << w << unit;
        list << std::setprecision(1) << (softer > 0.0 ? "; gemeinsam " + std::to_string(softer).substr(0, 4) + " dB leiser" : std::string())
              << "\n   Frage: welcher Wert klingt Salamander am naechsten (1-4, \"zwischen 2 und 3\", oder \"kein Unterschied\")?\n";
        ++nr;
    }
    list << "\nDie Wahl je Datei kommt nach Schritt 8.6 als Vorgabe in baueVorgabe() (Konzept §4.1, Teilplan 31d-8).\n";
    std::ofstream(target / "liste.txt", std::ios::binary) << list.str();
    MESSAGE(list.str());
}

TEST_CASE("Loop Salamander HU1 diagnosis (LUMIVIZ_HU1_WAV)")
{
    // HU1 a (S159): store the links of the computation path individually, so that a script beside it can measure the
    // envelope forward and the partials — per key the force at the bridge (without soundboard), the response of the
    // soundboard and the tone as in the program, in versions of the hammer string: default, before 31d, Late decay like
    // Salamander (partial 1, else 2, else 3), plus u = 0.25, plus gamma 10 degrees / delta 3 cents, plus High decay
    // like Salamander. Velocity level -12 (mf).
    const QString targetVariable = qEnvironmentVariable("LUMIVIZ_HU1_WAV");
    if (targetVariable.isEmpty())
    {
        MESSAGE("LUMIVIZ_HU1_WAV=<folder> stores force, soundboard response and tone per key in versions (HU1 a)");
        return;
    }
    const std::filesystem::path target = targetVariable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::shared_ptr<const lumi::loop::SoundboardInSound> noiseFloor = lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d"));
    REQUIRE_MESSAGE(noiseFloor, "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();
    const std::optional<SalamanderValues> loaded = readValues("projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt");
    REQUIRE(loaded.has_value());
    const std::vector<KeyValues> salamander = keyValuesFrom(*loaded);
    const auto salamanderAt = [&](int midi) -> const KeyValues* {
        for (const KeyValues& w : salamander)
            if (w.midi == midi) return &w;
        return nullptr;
    };
    const auto lateFrom = [&](int midi, double fallback) {
        const KeyValues* w = salamanderAt(midi);
        if (w == nullptr) return fallback;
        if (w->t60Late.count > 0) return w->t60Late.value;
        for (const Value& v : w->t60LateK)
            if (v.count > 0) return v.value;
        return fallback;
    };
    const auto highOf = [&](int midi, double fallback) {
        const KeyValues* w = salamanderAt(midi);
        return w != nullptr && w->highDecay.count > 0 ? w->highDecay.value : fallback;
    };
    const auto write = [&](const std::string& name, std::span<const float> stereo) {
        REQUIRE(lumi::audio::writeWav(QString::fromStdU16String((target / name).u16string()), stereo, kRate,
                                         lumi::audio::WavDepth::Float32)
                    .written);
    };
    const lumi::core_models::hammer::HammerString defaultValue = lumi::core_models::hammer::defaultHammerString();
    constexpr int kStep = -12;
    std::ostringstream list;
    list << std::fixed << std::setprecision(3) << "HU1 a: je Taste k<midi>_<fassung>.wav (Ton wie im Programm, Stereo, Pa in Einheiten von "
          << lumi::core_models::hammer::kSoundPressureReference << " Pa), k<midi>_<fassung>_kraft.wav (Kraft am Steg ohne Boden, in Einheiten von "
          << lumi::core_models::hammer::kHammerForceReference << " N, beide Kanaele gleich), k<midi>_boden.wav (Antwort des Bodens, Pa/N). Stufe " << kStep
          << ".\n";
    for (const int midi : {21, 36, 60, 84, 108})
    {
        CAPTURE(midi);
        const double holdS = midi <= 36 ? 18.0 : midi <= 60 ? 12.0 : midi <= 84 ? 6.0 : 3.0;
        const auto frames = static_cast<std::size_t>(holdS * kRate);
        const double decayDefault = lumi::core_models::valueAtNote(defaultValue.decayS, midi, lumi::core_models::Scale::Logarithmic);
        const double lateS = lateFrom(midi, 7.0 * decayDefault);
        const double highSal = highOf(midi, 0.0);
        const auto constantValue = [](double value) { return lumi::core_models::Curve{{{21, value}, {108, value}}, {}}; };
        std::vector<std::pair<std::string, lumi::core_models::hammer::HammerString>> versions;
        versions.emplace_back("vorgabe", defaultValue);
        versions.emplace_back("vor31d", defaultsBefore31d());
        lumi::core_models::hammer::HammerString late = defaultValue;
        late.decayLateS.deviations = {{midi, lateS}};
        versions.emplace_back("spaet_sal", late);
        lumi::core_models::hammer::HammerString impulse = late;
        impulse.impulseSoft = constantValue(0.25);
        impulse.impulseLoud = constantValue(0.25);
        versions.emplace_back("spaet_sal_u25", impulse);
        lumi::core_models::hammer::HammerString pol = late;
        pol.polarizationAngleDegrees = constantValue(10.0);
        pol.polarizationCent = constantValue(3.0);
        versions.emplace_back("spaet_sal_pol", pol);
        if (highSal > 0.0)
        {
            lumi::core_models::hammer::HammerString high = late;
            high.decayHigh.deviations = {{midi, highSal}};
            versions.emplace_back("spaet_sal_hoch", high);
        }
        // the response of the soundboard at this key
        const std::shared_ptr<const lumi::loop::Sound> response = lumi::loop::soundboardResponseFor(*noiseFloor, midi, kRate);
        REQUIRE(response);
        write("k" + std::to_string(midi) + "_boden.wav", response->data);
        list << "MIDI " << midi << ": gehalten " << holdS << " s; Vorgabe decay " << decayDefault << " s, lateDecay "
              << lumi::core_models::valueAtNote(defaultValue.decayLateS, midi, lumi::core_models::Scale::Logarithmic) << " s, highDecay "
              << lumi::core_models::valueAtNote(defaultValue.decayHigh, midi, lumi::core_models::Scale::Logarithmic) << ", detune "
              << lumi::core_models::valueAtNote(defaultValue.detuneCent, midi, lumi::core_models::Scale::Linear) << " Cent, Saiten "
              << lumi::core_models::hammer::courseAt(defaultValue, midi) << "; Salamander lateDecay " << lateS << " s, highDecay " << highSal
              << "; Antwort des Bodens " << response->frames() << " Frames\n";
        for (const auto& [name, stringIndex] : versions)
        {
            // the force at the bridge (without soundboard)
            lumi::core_models::hammer::HammerStrike a;
            a.key = midi;
            a.hz = keyFrequency(midi);
            a.velocityLevel = kStep;
            a.hold = static_cast<std::int64_t>(frames);
            a.damped = midi < lumi::core_models::hammer::kDefaultUndampedFrom;
            a.rate = kRate;
            std::vector<float> mono;
            lumi::core_models::hammer::computeHammerTone(stringIndex, a, mono, static_cast<std::int64_t>(frames));
            std::vector<float> force(2 * mono.size());
            for (std::size_t i = 0; i < mono.size(); ++i) force[2 * i] = force[2 * i + 1] = mono[i];
            write("k" + std::to_string(midi) + "_" + name + "_kraft.wav", force);
            // the tone as in the program, cut to the held length
            const lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            std::vector<float> tone = compute(instrument, midi, kStep, holdS);
            tone.resize(2 * std::min(frames, tone.size() / 2));
            write("k" + std::to_string(midi) + "_" + name + ".wav", tone);
        }
    }
    std::ofstream(target / "liste.txt", std::ios::binary) << list.str();
    MESSAGE(list.str());
}

TEST_CASE("Loop Salamander PV1 listening samples default and search (LUMIVIZ_PV1_WAV)")
{
    // PV1 a (S164): the probe 7.5.12 has missed, ZZ1 a applies — Patrik sets u, γ and δ by ear at 33, 60, 84. Per
    // key and layer of the search (v6, v10, v16 at velocity levels −20, −12, 0; SG1 a, V1 a) one after the other
    // Salamander, the default and the point of the search "without A4" (suggestion for the ear, not a set value), as in
    // the search in the grand piano `grandPianoWith`; every version at −23 LUFS, together below −1 dBFS, held like
    // Salamander before the fade, at most 30 s. The list compares per key the quantities of the target against both
    // versions, measured as in the search; Σ r² of the search must reproduce the result file, otherwise the space is
    // built wrongly.
    const QString targetVariable = qEnvironmentVariable("LUMIVIZ_PV1_WAV");
    const QString salamanderVariable = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (targetVariable.isEmpty() || salamanderVariable.isEmpty())
    {
        MESSAGE("LUMIVIZ_PV1_WAV=<folder> with LUMIVIZ_SALAMANDER=<folder> stores the listening samples PV1 a (default and search without A4)");
        return;
    }
    const std::filesystem::path target = targetVariable.toStdU16String();
    const std::filesystem::path salamander = salamanderVariable.toStdU16String();
    std::filesystem::create_directories(target);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();

    // the point of the search and its space; ergebnis_1.txt does not carry the line `options` (it is in
    // ergebnis_bester.txt, there the best per key is starting point 1 — the same point)
    const std::filesystem::path result = kSearchWithoutA4 / "ergebnis_1.txt";
    const std::filesystem::path best = kSearchWithoutA4 / "ergebnis_bester.txt";
    const std::vector<double> x = modeltest::readX(result);
    REQUIRE_MESSAGE(!x.empty(), result.string());
    std::optional<modeltest::SearchOptions> options = modeltest::readSearchOptions(result);
    if (!options)
    {
        REQUIRE(modeltest::readX(best) == x);
        options = modeltest::readSearchOptions(best);
    }
    REQUIRE(options.has_value());
    const std::optional<Structures> structures = readStructure(kStructureFile);
    const std::optional<Targets> targets = readTargets(kTargetFile);
    const LoadedHearingThresholds thresholds = readHearingThresholds(kHearingThresholdsFile);
    REQUIRE(structures.has_value());
    REQUIRE(targets.has_value());
    REQUIRE_MESSAGE(thresholds.values.has_value(), thresholds.errorText);
    const std::vector<int> searchKeys{33, 48, 60, 66, 81, 84};  // the keys of the probe (ZF8 a), as in the run
    modeltest::SearchSpace space = modeltest::searchSpace(lumi::core_models::hammer::defaultHammerString(), searchKeys, *structures, *options);
    (void)modeltest::setDetuneFrom(result, space);
    (void)modeltest::setFixedFrom(result, space, "delta");
    REQUIRE(x.size() == space.number());
    std::ostringstream loaded;
    loaded << std::ifstream(result, std::ios::binary).rdbuf();
    const std::string text = loaded.str();
    REQUIRE_MESSAGE(text.find(modeltest::curveText(space, x)) != std::string::npos, "the curves deviate from the section Kurven of the file");

    const lumi::core_models::hammer::HammerString& defaultString = lumi::core_models::hammer::defaultHammerString();
    const lumi::core_models::hammer::HammerString searchString = modeltest::stringFrom(space, x);
    const lumi::loop::Instrument defaultValue = modeltest::grandPianoWith(defaultString);
    const lumi::loop::Instrument search = modeltest::grandPianoWith(searchString);

    std::ostringstream list;
    list << "Hoerproben PV1 a (31d-8, Schritt 8.5 nach ZZ1 a), gleich laut auf " << decimal(kTargetLufs, 1) << " LUFS integriert (EBU R128).\n"
          << "Salamander Grand Piano V3 (Yamaha C5), Alexander Holm 2011, CC BY 3.0 (http://creativecommons.org/licenses/by/3.0/),\n"
          << "Fassung 48 kHz/24 bit von archive.org; hier geschnitten und im Pegel angeglichen.\n"
          << "Modell: Hammer-Saite mit dem Boden des Steinway D (lib:steinway_d), ungedaempft ab 89, wie in der Suche.\n\n"
          << "Je Datei hintereinander, mit einer Sekunde Stille:\n"
          << "  1 Salamander | 2 Vorgabe (31d-4, heute im Programm) | 3 Suche 7.5.12 ohne A4 (nur Vorschlag fuer das Ohr)\n"
          << "Punkt: Zeile x aus " << result.generic_string() << "; " << modeltest::optionsLine(*options) << ".\n"
          << "Je Taste drei Staerken an den Ebenen der Suche: p = v6 (Stufe -20 dB), mf = v10 (-12), ff = v16 (0).\n"
          << "Jede Fassung fuer sich gleich laut: die Staerke hoert man an der Klangfarbe, nicht am Pegel.\n"
          << "Gehalten wie Salamander vor der Blende der Aufnahme, hoechstens 30 s.\n\n"
          << "Je Taste die Groessen des Ziels (Salamander) gegen beide Fassungen, gemessen wie in der Suche (alle drei Ebenen\n"
          << "zusammen); (h) = hoerbar getroffen nach HW2 a. Laenge = Huelle vorwaerts (wie lange man den Ton hoert),\n"
          << "Nachklang = spaete Stufe und Knick, Schwebung = Schwebung und Einbrueche je Teilton (_1 bis _3 = Teilton).\n";

    const struct
    {
        int midi;
        const char* name;
    } keys[] = {{33, "a1"}, {60, "c4"}, {84, "c6"}};
    const struct
    {
        int layer;
        const char* strength;
    } layers[] = {{modeltest::kSearchLayers[0], "p"}, {modeltest::kSearchLayers[1], "mf"}, {modeltest::kSearchLayers[2], "ff"}};
    // for the listening test (tools/hoertest): every version individually under einzeln/, plus hoertest.json with the pairs
    // Salamander–default, default–search, Salamander–search per key and strength and per key one control pair (twice
    // the same sound)
    std::filesystem::create_directories(target / "einzeln");
    QJsonArray sounds;
    QJsonArray pairs;
    const char* versions[] = {"salamander", "vorgabe", "suche"};
    int nr = 1;
    for (const auto& t : keys)
    {
        CAPTURE(t.midi);
        const KeySum v = compare(t.midi, targets->at(t.midi), modeltest::modelAt(defaultString, t.midi, structures->at(t.midi)));
        const KeySum s = compare(t.midi, targets->at(t.midi), modeltest::modelAt(searchString, t.midi, structures->at(t.midi)));
        CHECK(s.sum == doctest::Approx(sumFromFile(text, t.midi)).epsilon(2e-4));
        REQUIRE(v.quantities.size() == s.quantities.size());

        list << "\n== " << t.name << " (MIDI " << t.midi << ", " << lumi::core_models::hammer::courseAt(defaultString, t.midi) << " Saiten) ==\n"
              << "Kurven an der Taste, Vorgabe -> Suche:";
        for (const modeltest::SearchCurve& k : space.curves)
            list << ' ' << k.name << ' ' << decimal(lumi::core_models::valueAtNote(defaultString.*k.field, t.midi, k.scale()), 3) << " -> "
                  << decimal(lumi::core_models::valueAtNote(searchString.*k.field, t.midi, k.scale()), 3) << ';';
        list << "\nSumme r^2 Vorgabe " << decimal(v.sum, 1) << ", Suche " << decimal(s.sum, 1) << '\n';
        for (const char* hearingGroup : {"Laenge", "Nachklang", "Schwebung", "sonst"})
        {
            int quantityCount = 0;
            int hitsV = 0;
            int hitsS = 0;
            std::ostringstream rows;
            for (std::size_t i = 0; i < v.quantities.size(); ++i)
            {
                const Deviation& a = v.quantities[i];
                const Deviation& b = s.quantities[i];
                REQUIRE(a.size == b.size);
                if (std::string(hearingGroupOf(a.size)) != hearingGroup) continue;
                const bool hv = audiblyHit(*thresholds.values, a);
                const bool hs = audiblyHit(*thresholds.values, b);
                ++quantityCount;
                hitsV += hv ? 1 : 0;
                hitsS += hs ? 1 : 0;
                const char* unit = a.scale == Scale::Factor ? " s" : a.scale == Scale::Cent ? " Cent" : " dB";
                const auto value = [&](const Deviation& w, bool h) {
                    return w.missing ? std::string("fehlt") : decimal(w.model, 2) + unit + (h ? " (h)" : "");
                };
                rows << "    " << std::left << std::setw(18) << a.size << std::right << " Salamander " << decimal(a.target, 2) << unit
                       << " | Vorgabe " << value(a, hv) << " | Suche " << value(b, hs) << '\n';
            }
            if (quantityCount == 0) continue;
            list << "  " << hearingGroup << ": hoerbar getroffen Vorgabe " << hitsV << " von " << quantityCount << ", Suche " << hitsS << " von "
                  << quantityCount << '\n'
                  << rows.str();
        }

        for (const auto& e : layers)
        {
            const int velocityLevel = modeltest::velocityLevelOfLayer(e.layer);
            std::vector<float> sal = readLayer(salamander, t.midi, e.layer);
            const std::size_t frames = std::min(framesBeforeFade(sal), static_cast<std::size_t>(30 * kRate));
            const double holdS = static_cast<double>(frames) / kRate;
            std::vector<float> tv = compute(defaultValue, t.midi, velocityLevel, holdS);
            std::vector<float> ts = compute(search, t.midi, velocityLevel, holdS);
            const double gs = normalizeLoudness(sal, frames);
            const double gv = normalizeLoudness(tv, frames);
            const double gx = normalizeLoudness(ts, frames);
            const double softer = belowPeak({&sal, &tv, &ts});
            const std::string file = number(nr) + "_" + t.name + "_" + e.strength + ".wav";
            REQUIRE(lumi::audio::writeWav(QString::fromStdU16String((target / file).u16string()), sequence({sal, tv, ts}), kRate,
                                             lumi::audio::WavDepth::Float32)
                        .written);
            list << file << ": " << t.name << ' ' << e.strength << " (Salamander v" << e.layer << ", Stufe " << velocityLevel << " dB), je "
                  << decimal(holdS, 1) << " s; u an der Stufe Vorgabe " << decimal(impulseAt(defaultString, t.midi, velocityLevel), 3) << ", Suche "
                  << decimal(impulseAt(searchString, t.midi, velocityLevel), 3) << "; Verstaerkung " << decimal(gs, 1) << " / " << decimal(gv, 1) << " / "
                  << decimal(gx, 1) << " dB" << (softer > 0.0 ? "; gemeinsam " + decimal(softer, 1) + " dB leiser" : std::string()) << '\n';
            const std::string naturalNote = "k" + std::to_string(t.midi) + "_" + e.strength;
            const std::vector<float>* parts[] = {&sal, &tv, &ts};
            for (int f = 0; f < 3; ++f)
            {
                const std::string single = "einzeln/" + naturalNote + "_" + versions[f] + ".wav";
                REQUIRE(lumi::audio::writeWav(QString::fromStdU16String((target / single).u16string()), *parts[f], kRate,
                                                 lumi::audio::WavDepth::Float32)
                            .written);
                sounds.append(QJsonObject{{QStringLiteral("id"), QString::fromStdString(naturalNote + "_" + versions[f])},
                                           {QStringLiteral("datei"), QString::fromStdString(single)},
                                           {QStringLiteral("taste"), t.midi},
                                           {QStringLiteral("name"), QString::fromUtf8(t.name)},
                                           {QStringLiteral("staerke"), QString::fromUtf8(e.strength)},
                                           {QStringLiteral("fassung"), QString::fromUtf8(versions[f])},
                                           {QStringLiteral("sekunden"), holdS}});
            }
            const auto pair = [&](int a, int b, bool control) {
                pairs.append(QJsonObject{{QStringLiteral("id"), QString::fromStdString(naturalNote + "_" + versions[a] + "_" + versions[b])},
                                              {QStringLiteral("a"), QString::fromStdString(naturalNote + "_" + versions[a])},
                                              {QStringLiteral("b"), QString::fromStdString(naturalNote + "_" + versions[b])},
                                              {QStringLiteral("kontrolle"), control}});
            };
            pair(0, 1, false);
            pair(1, 2, false);
            pair(0, 2, false);
            if (std::string(e.strength) == "mf")
            {
                const int same = t.midi == 33 ? 1 : t.midi == 60 ? 2 : 0;  // Control at mf: A1 default, C4 search, C6
                                                                           // Salamander
                pair(same, same, true);
            }
            ++nr;
        }
        list << "  Frage: je Datei Laenge, Nachklang, Schwebung — ist 2 oder 3 naeher an 1? Wo 3 naeher ist: die Schwebung der\n"
              << "  Suche (u, gamma, delta) als Wert nehmen, oder zu stark / zu schwach / metallisch / passt?\n";
    }
    list << "\nDie Wahl je Taste kommt in Schritt 8.6 als Stuetzpunkte von u, gamma, delta in baueVorgabe() (Konzept §4.1,\n"
          << "Teilplan 31d-8, PV1 a); zwischen 33, 60, 84 interpoliert, innerhalb SQ2 a.\n"
          << "\nBlind vergleichen: python -X utf8 -I tools/hoertest/hoertest.py " << target.generic_string()
          << " (einzeln/ und hoertest.json; die Antworten landen in antworten.jsonl daneben).\n";
    std::ofstream(target / "liste.txt", std::ios::binary) << list.str();
    QFile test(QString::fromStdU16String((target / "hoertest.json").u16string()));
    REQUIRE(test.open(QIODevice::WriteOnly | QIODevice::Truncate));
    test.write(QJsonDocument(QJsonObject{{QStringLiteral("titel"), QStringLiteral("PV1 a: Salamander, Vorgabe, Suche ohne A4")},
                                         {QStringLiteral("fragen"), hoertestQuestions()},
                                         {QStringLiteral("klaenge"), sounds},
                                         {QStringLiteral("vergleiche"), pairs}})
                   .toJson());
    test.close();
    CHECK(pairs.size() == 30);
    MESSAGE(list.str());
}

TEST_CASE("Loop Salamander 31i-7 loudness from key to key")
{
    // The permanent test after 31i: the first second of every key (24-96, middle strength) in LUFS, against the mean of its two
    // neighbours (the measure of LT2 a: largest 14.3 LU before the soundboard carried the load of the strings, 6.89 with
    // the curves of 31d-4, 5.25 since S310) and directly from key to key (11.1 with 31d-4, 7.70 since S310).
    lumi::loop::Instrument piano;
    REQUIRE(lumi::loop::loadInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), piano));
    constexpr int kFrom = 24, kTo = 96;
    std::vector<double> lufs(kTo - kFrom + 1);
    modeltest::parallelPer(lufs.size(), [&](std::size_t i) {
        std::vector<float> stereo = compute(piano, kFrom + static_cast<int>(i), -12, 1.5);
        stereo.resize(std::min<std::size_t>(stereo.size(), 2 * kRate));
        lufs[i] = lumi::audio::measureLoudness(stereo, kRate).lufs;
    });
    std::vector<double> neighbours, direct;
    std::ostringstream large;
    for (std::size_t i = 1; i < lufs.size(); ++i)
    {
        REQUIRE(std::isfinite(lufs[i]));
        direct.push_back(std::abs(lufs[i] - lufs[i - 1]));
        if (direct.back() > 4.0) large << ' ' << kFrom + static_cast<int>(i) << " (" << direct.back() << ')';
        if (i + 1 < lufs.size()) neighbours.push_back(std::abs(lufs[i] - 0.5 * (lufs[i - 1] + lufs[i + 1])));
    }
    std::sort(neighbours.begin(), neighbours.end());
    std::sort(direct.begin(), direct.end());
    MESSAGE("Against the neighbours: median " << neighbours[neighbours.size() / 2] << " LU, largest " << neighbours.back() << " LU; from key to key: median "
                                              << direct[direct.size() / 2] << " LU, largest " << direct.back() << " LU, above 4 LU at" << large.str());
    CHECK(neighbours[neighbours.size() / 2] <= 1.6);
    CHECK(neighbours.back() <= 6.0);
    CHECK(direct.back() <= 8.5);
}

TEST_CASE("Loop Salamander 31i jumps from key to key (LUMIVIZ_31I_JUMPS)")
{
    const QString targetFile = qEnvironmentVariable("LUMIVIZ_31I_JUMPS");
    const QString newFile = qEnvironmentVariable("LUMIVIZ_31I_NEW");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (targetFile.isEmpty() || newFile.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_JUMPS=<datei.tsv> with LUMIVIZ_31I_NEW and LUMIVIZ_SALAMANDER writes level and length per key, chromatically");
        return;
    }
    lumi::loop::Instrument versions[2];
    REQUIRE(lumi::loop::loadInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), versions[0]));
    REQUIRE(lumi::loop::loadInstrument(newFile, versions[1]));
    // Cross-check: without the soundboard only what string and hammer change from key to key remains
    if (qEnvironmentVariable("LUMIVIZ_31I_WITHOUT_SOUNDBOARD") == QStringLiteral("1"))
        for (lumi::loop::Instrument& f : versions) f.layers[0].bodyRef.clear();
    const auto measure = [](const std::vector<float>& stereo) {
        std::vector<double> mono(stereo.size() / 2);
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5 * (static_cast<double>(stereo[2 * i]) + stereo[2 * i + 1]);
        mono.resize(std::min(mono.size(), endBeforeFade(mono, kRate)));
        const std::array<double, 3> z = envelopeTimes(mono, kRate);
        // the first second in LUFS, both channels on their own: the level of the sum depends on the phase between them
        const std::vector<float> start(stereo.begin(), stereo.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(stereo.size(), 2 * kRate)));
        const double loudness = lumi::audio::measureLoudness(start, kRate).lufs;
        return std::array<double, 5>{level(stereo), z[0], z[1], z[2], loudness};
    };
    constexpr int kFrom = 24, kTo = 96, kStep = -12;
    const std::size_t n = kTo - kFrom + 1;
    std::vector<std::array<double, 5>> values(2 * n);
    // the first 3 s per key as WAV (`<version>_<key>.wav`), for calculations outside (31i-8)
    const QString soundFolder = qEnvironmentVariable("LUMIVIZ_31I_SOUNDS");
    if (!soundFolder.isEmpty()) REQUIRE(QDir().mkpath(soundFolder));
    std::atomic<int> written{0};
    modeltest::parallelPer(2 * n, [&](std::size_t i) {
        const int midi = kFrom + static_cast<int>(i % n);
        std::vector<float> tone = compute(versions[i / n], midi, kStep, 20.0);
        values[i] = measure(tone);
        if (soundFolder.isEmpty()) return;
        tone.resize(std::min<std::size_t>(tone.size(), 6 * kRate));
        const QString filePath = QDir(soundFolder).filePath((i < n ? QStringLiteral("heute_%1.wav") : QStringLiteral("suche_%1.wav")).arg(midi));
        if (lumi::audio::writeWav(filePath, tone, kRate, lumi::audio::WavDepth::Float32).written) ++written;
    });
    CHECK(written == (soundFolder.isEmpty() ? 0 : static_cast<int>(2 * n)));
    std::ofstream out(std::filesystem::path(targetFile.toStdU16String()), std::ios::binary);
    const auto row = [&out](const char* name, int midi, const std::array<double, 5>& w) {
        out << name << '|' << midi << '|' << w[0] << '|' << w[1] << '|' << w[2] << '|' << w[3] << '|' << w[4] << '\n';
    };
    for (std::size_t i = 0; i < 2 * n; ++i) row(i < n ? "heute" : "suche", kFrom + static_cast<int>(i % n), values[i]);
    for (int midi = kFrom; midi <= kTo; midi += 3) row("salamander", midi, measure(readLayer(salamanderFolder.toStdU16String(), midi, 10)));
    REQUIRE(static_cast<bool>(out));
}

TEST_CASE("Loop Salamander 31i listening list (LUMIVIZ_31I_WAV) - default against the set of the search; blind")
{
    using namespace lumi::loop;
    const QString folder = qEnvironmentVariable("LUMIVIZ_31I_WAV");
    const QString newFile = qEnvironmentVariable("LUMIVIZ_31I_NEW");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (folder.isEmpty() || newFile.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_WAV=<listening point> with LUMIVIZ_31I_NEW=<grand_piano_31i.lvinst> and LUMIVIZ_SALAMANDER=<folder> writes the list 31i-5");
        return;
    }
    const std::filesystem::path salamander = salamanderFolder.toStdU16String();
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    const QTemporaryDir own;
    REQUIRE(own.isValid());
    REQUIRE(QFile::copy(newFile, QDir(own.path()).filePath(QStringLiteral("grand_piano_31i.lvinst"))));
    setOwnInstrumentFolderForTests(own.path());
    toneCache().clear();

    struct Version
    {
        QString name;     ///< in the list
        QString soundRef;  ///< in the pattern
        Instrument instrument;
    };
    Version versions[] = {{QStringLiteral("vorgabe"), QStringLiteral("grand_piano"), {}}, {QStringLiteral("suche"), QStringLiteral("user:grand_piano_31i"), {}}};
    REQUIRE(loadInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), versions[0].instrument));
    REQUIRE(loadInstrument(newFile, versions[1].instrument));

    QJsonArray sounds, measuredValues, points;
    std::vector<hoerliste::Sound> computed;
    const auto storeLine = [&](const QString& id, std::vector<float> data, const QString& tone, const QString& strength, const QString& version) {
        const QJsonObject axes{{QStringLiteral("instrument"), QStringLiteral("Grand Piano")}, {QStringLiteral("ton"), tone}, {QStringLiteral("staerke"), strength}};
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version}, {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonValue(QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}})}}});
        return id;
    };
    const auto pair = [&](const QString& a, const QString& b, const char* prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0'))},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), QString::fromUtf8(prompt)}});
    };
    /// Cut to `frames`, the last 50 ms faded out.
    const auto cut = [](std::vector<float> stereo, std::size_t frames) {
        (void)normalizeLoudness(stereo, frames);  // the level is set at the end over the whole list
        return stereo;
    };

    // (A) measured keys: default against search, plus both against the recording; at most 8 s
    constexpr double kToneS = 8.0;
    const struct
    {
        int midi;
        std::vector<int> layers;
    } measured[] = {{24, {10}}, {33, {6, 10, 16}}, {45, {10}}, {54, {10}}, {60, {6, 10, 16}}, {72, {10}}, {84, {6, 10, 16}}, {93, {10}}};
    for (const auto& t : measured)
        for (const int layer : t.layers)
        {
            CAPTURE(t.midi);
            const int velocityLevel = modeltest::velocityLevelOfLayer(layer);
            std::vector<float> recording = readLayer(salamander, t.midi, layer);
            const std::size_t frames = std::min(framesBeforeFade(recording), static_cast<std::size_t>(kToneS * kRate));
            const QString strength = QStringLiteral("a%1").arg(velocityLevel);
            const QString naturalNote = QStringLiteral("k%1_%2_").arg(t.midi).arg(strength);
            QString ids[2];
            for (int f = 0; f < 2; ++f)
                ids[f] = storeLine(naturalNote + versions[f].name, cut(compute(versions[f].instrument, t.midi, velocityLevel, static_cast<double>(frames) / kRate + 0.1), frames),
                                 toneName(t.midi), strength, versions[f].name);
            pair(ids[0], ids[1], "Welcher Ton klingt mehr nach einem echten Flügel?");
            if (layer != 10) continue;
            const QString real = storeLine(naturalNote + QStringLiteral("salamander"), cut(std::move(recording), frames), toneName(t.midi), strength, QStringLiteral("salamander"));
            for (const QString& id : ids) pair(real, id, "Welcher ist die Aufnahme eines echten Flügels?");
        }
    // (B) keys between the measured ones: there the set is only interpolated
    for (const int midi : {31, 47, 59, 67, 79})
    {
        QString ids[2];
        for (int f = 0; f < 2; ++f)
            ids[f] = storeLine(QStringLiteral("k%1_a-12_").arg(midi) + versions[f].name,
                             cut(compute(versions[f].instrument, midi, -12, kToneS + 0.1), static_cast<std::size_t>(kToneS * kRate)), toneName(midi), QStringLiteral("a-12"),
                             versions[f].name);
        pair(ids[0], ids[1], "Welcher Ton klingt mehr nach einem echten Flügel?");
    }

    /// The first `steps` of a loop, computed as in the program.
    const auto render = [&](const Loop& loop, double steps) {
        const Procedure procedure = plane(loop, kRate, instrumentInfo());
        const Sounds tones = looptest::soundsWithoutEngine(procedure);
        const auto frames = static_cast<std::size_t>(std::llround(steps * 60.0 / loop.bpm / loop.stepsPerBeat * kRate));
        std::vector<float> out(2 * frames, 0.0f);
        lumi::loop::compute(procedure, tones, 0, static_cast<int>(frames), out.data());
        return cut(std::move(out), frames);
    };
    // (C) chromatically over one octave: jumps from key to key
    for (const int from : {33, 45, 57, 72})
    {
        QString ids[2];
        for (int f = 0; f < 2; ++f)
        {
            Loop loop;
            loop.bpm = 120.0;  // one step = 125 ms
            Pattern m;
            m.name = QStringLiteral("Scale");
            m.kind = PatternKind::Instrument;
            m.instrument = versions[f].soundRef;
            m.bars = 4;
            for (int i = 0; i <= 12; ++i) m.notes.push_back(Note{4 * i, 4, from + i, std::pow(10.0, -10 / 20.0)});
            loop.pattern = {m};
            loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
            loop.sanitize();
            ids[f] = storeLine(QStringLiteral("leiter_%1_").arg(from) + versions[f].name, render(loop, 56.0),
                             QStringLiteral("chromatisch ab ") + toneName(from), QStringLiteral("a-10"), versions[f].name);
        }
        pair(ids[0], ids[1], "Welche Tonleiter klingt gleichmäßiger, ohne dass einzelne Tasten herausfallen?");
    }
    // (D) music: the beginning of three pieces
    const struct
    {
        const char* file;
        const char* name;
        int bars;
    } pieces[] = {{"asset/loop/modelled_instruments/grand_piano_demo.lvloop", "demo", 3},
                   {"asset/loop/modelled_instruments/full/nocturne_demo.lvloop", "nocturne", 3},
                   {"asset/loop/modelled_instruments/full/prelude_op28_4_demo.lvloop", "prelude_e_moll", 3}};
    for (const auto& piece : pieces)
    {
        QString ids[2];
        for (int f = 0; f < 2; ++f)
        {
            Loop loop;
            REQUIRE_MESSAGE(loadLoop(QString::fromUtf8(piece.file), loop), piece.file);
            REQUIRE(loop.pattern.size() == 1);
            const double end = static_cast<double>(piece.bars) * loop.stepsPerBar();
            Pattern& m = loop.pattern.front();
            m.instrument = versions[f].soundRef;
            // only what sounds in the excerpt — computing the whole piece takes minutes
            std::erase_if(m.notes, [end](const Note& n) { return n.step >= end; });
            loop.sanitize();
            ids[f] = storeLine(QString::fromUtf8(piece.name) + QLatin1Char('_') + versions[f].name, render(loop, end), QString::fromUtf8(piece.name), QStringLiteral("loop"),
                             versions[f].name);
        }
        pair(ids[0], ids[1], "Welche Fassung klingt mehr nach einem echten Flügel?");
    }
    setOwnInstrumentFolderForTests(QString());

    const qsizetype planned = points.size();
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, -23.0, 0.89);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 31i: der Fluegel heute gegen den Satz der Suche")},
        {QStringLiteral("ziel"), QStringLiteral("FW1 a: der Satz aus neun Kurven je Taste wird nur eingetragen, wo er besser klingt als die Vorgabe. "
                                                "Aufnahme: Salamander Grand Piano V3, Alexander Holm, CC BY 3.0")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("ton"))}},
        {QStringLiteral("fassungen"), QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("grand_piano, wie heute mitgeliefert")},
                                                  {QStringLiteral("suche"), QStringLiteral("grand_piano mit dem Satz der Suche an 30 Tasten (31i-1) und dem Winkel aus 31i-2")},
                                                  {QStringLiteral("salamander"), QStringLiteral("Aufnahme eines Yamaha C5 (Salamander V3)")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_31I_WAV=<dieser Ordner> LUMIVIZ_31I_NEW=<grand_piano_31i.lvinst> "
                      "LUMIVIZ_SALAMANDER=<Ordner> LumiViz.ReferenceTests --test-case=\"Loop Salamander 31i listening*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);
    MESSAGE(sounds.size() << " sounds, " << points.size() << " pairs, " << level.target << " LUFS; still: " << level.muted.join(QStringLiteral(", ")).toStdString()
                           << "; without a tone: " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                           << "; sounding the same: " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(planned == 14 + 16 + 5 + 4 + 3);
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(level.muted.isEmpty());
}
