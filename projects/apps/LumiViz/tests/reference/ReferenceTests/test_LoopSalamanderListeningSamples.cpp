/**
 ****************************************************************************************
 * @file   test_LoopSalamanderHoerproben.cpp
 * @brief  Loop, Stufe 31d-5: Hoerproben gegen Salamander, gleich laut nach EBU R128
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S151: UF4 a, UF7 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_31D_WAV=<Ordner>` zusammen mit `LUMIVIZ_SALAMANDER=<Ordner>` legt die Proben ab
 * (Patrik hoert sie gesammelt spaeter); ohne die beiden meldet der Fall das und prueft nichts.
 *
 * UF7 a: A0, C2, C4, C6, C8 bei mf und C4 bei pp und ff; je Ton hintereinander Salamander, das
 * Modell vor 31d (die Vorgabe vor 31d-4, hier ausgeschrieben) und das Modell nach 31d (die
 * Vorgabe); jede Fassung auf −23 LUFS integriert (`audio/Lautheit`); die Schicht von Salamander
 * ordnet die Messung zu (Pegel zu Beginn gegen v16 wie die Stufe gegen 0 dB am Modell); gehalten
 * so lang wie die Aufnahme vor ihrer Blende, dann geschnitten (50 ms ausgeblendet). UF4 a: an C4
 * benachbarte Ebenen von Salamander und Stufen des Modells mit 1, 2, 3 und 6 dB Abstand, je Paar
 * gleich laut — fuer den Stufenschritt nach Patriks Urteil. `liste.txt` mit Nennung CC BY 3.0.
 *
 * 31d-8 (S157, SP1 a, Schritt 8.5): `LUMIVIZ_31D8_WAV=<Ordner>` mit `LUMIVIZ_SALAMANDER` legt die
 * Proben fuer u (Stoss je Saite) an 33, 60, 84 bei mf und ff, γ und δ an 24 und 27 ab (Salamander
 * hat nur kleine Terzen; γ wirkt nur mit δ, δ nur an Tasten mit einer Saite) — je Datei Salamander
 * und vier Werte innerhalb SQ2 a; Patrik waehlt nach Gehoer (8.6).
 *
 * PV1 a (S164, ZZ1 a; gebaut S166): `LUMIVIZ_PV1_WAV=<Ordner>` mit `LUMIVIZ_SALAMANDER` legt je Taste 33, 60, 84 und
 * Ebene der Suche (v6, v10, v16) Salamander | Vorgabe | Suche 7.5.12 "ohne A4" ab (der Punkt aus
 * `proben/S165_suche2_probe_ohne_a4/ergebnis_1.txt`, nur Vorschlag fuer das Ohr), dazu in `liste.txt` je Taste die
 * Groessen des Ziels gegen beide Fassungen, nach Laenge, Nachklang und Schwebung — Patrik setzt u, γ, δ nach Gehoer.
 *
 * 31i-5 (S307, FW1 a): `LUMIVIZ_31I_WAV=<…\cmake\hoerproben\LumiViz\fluegel_31i>` mit `LUMIVIZ_31I_NEU=<grand_piano_31i.lvinst>` und
 * `LUMIVIZ_SALAMANDER` schreibt die blinde Liste fuer HoerTest_Helper: Vorgabe gegen den Satz der Suche an gemessenen Tasten,
 * an Tasten dazwischen, in Tonleitern und in Musik, dazu beide gegen die Aufnahme.
 * `LUMIVIZ_31I_SPRUENGE=<datei.tsv>` misst dieselben Fassungen chromatisch (Pegel, Laenge, Lautheit je Taste), mit
 * `LUMIVIZ_31I_OHNE_BODEN=1` ohne Resonanzboden, mit `LUMIVIZ_31I_KLAENGE=<ordner>` je Taste auch 3 s als WAV; Auswertung `proben/S307_suche30/spruenge.py`.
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
#include "HoerlisteStore.hpp"
#include "HoerlisteLevel.hpp"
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

/// Die Vorgabe vor 31d-4 (Stand 339d40a2): die Groessen, die 31d-4 gesetzt hat, wie sie vorher waren.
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

/// Der Pegel zu Beginn eines Stereotons (beide Kanaele zusammen), in dB.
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

/// Auf `frames` geschnitten, die letzten 50 ms ausgeblendet, auf `kZielLufs` gestellt; zurueck die Verstaerkung in dB.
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

/// Die Fassungen gemeinsam so weit leiser, dass die hoechste Spitze bei −1 dBFS liegt (untereinander bleiben
/// sie gleich laut); zurueck die Absenkung in dB (0, wenn keine noetig).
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

/// Teile hintereinander mit einer Sekunde Stille dazwischen.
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

/// Eine Ebene von Salamander als Stereo (48 kHz).
std::vector<float> readLayer(const std::filesystem::path& salamander, int midi, int layer)
{
    const std::filesystem::path file = salamanderFile(salamander, key(midi), layer);
    const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(file);
    REQUIRE_MESSAGE(wav.has_value(), file.string());
    REQUIRE(wav->rate == kRate);
    return wav->stereo;
}

/// Ein Ton des Modells, `halten` s gehalten, wie im Programm.
std::vector<float> compute(const lumi::loop::Instrument& instrument, int midi, int velocityLevel, double hold)
{
    lumi::loop::ToneSpec spec;
    spec.height = midi;
    spec.durationMs = static_cast<int>(1000.0 * hold);
    spec.velocityLevel = velocityLevel;
    return lumi::loop::renderTone(instrument, spec, kRate).data;
}

/// Die Ebene von Salamander zur Stufe des Modells: ihr Pegel zu Beginn liegt gegen v16 so wie die Stufe
/// gegen 0 dB am Modell `modell`; `abstand` bekommt die Abweichung in dB.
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

/// Wie lange Salamander an dieser Ebene klingt, bevor die Aufnahme ausblendet (Frames).
std::size_t framesBeforeFade(const std::vector<float>& stereo)
{
    std::vector<double> sum(stereo.size() / 2);
    for (std::size_t i = 0; i < sum.size(); ++i) sum[i] = static_cast<double>(stereo[2 * i]) + stereo[2 * i + 1];
    return endBeforeFade(sum, kRate);
}

/// Eine Kurve, an jeder Taste derselbe Wert.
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
/// Der Weg "ohne A4" der Suche 7.5.12 (S165): hoerbar getroffen 60 von 104 an den sechs Tasten (PV1 a).
const std::filesystem::path kSearchWithoutA4 = "projects/apps/LumiViz/docs/modellierung/hammer-saite/proben/S165_suche2_probe_ohne_a4";

std::string decimal(double value, int positions)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(positions) << value;
    return s.str();
}

/// Der Stoss an einer Stufe wie im Rechenkern (`HammerTon.cpp`, US2 a): leise und laut an ihren Stufen, dazwischen linear.
double impulseAt(const lumi::core_models::hammer::HammerString& s, int midi, int velocityLevel)
{
    const double interpolated = std::clamp(static_cast<double>(velocityLevel - lumi::core_models::hammer::kImpulseLevelSoft) /
                                           (lumi::core_models::hammer::kImpulseLevelLoud - lumi::core_models::hammer::kImpulseLevelSoft),
                                       0.0, 1.0);
    const double soft = std::clamp(lumi::core_models::valueAtNote(s.impulseSoft, midi, lumi::core_models::Scale::Linear), 0.0, 1.0);
    const double loudness = std::clamp(lumi::core_models::valueAtNote(s.impulseLoud, midi, lumi::core_models::Scale::Linear), 0.0, 1.0);
    return soft + interpolated * (loudness - soft);
}

/// Worauf eine Groesse des Ziels hoert: Laenge (Huelle vorwaerts), Nachklang (spaete Stufe, Knick) oder Schwebung.
const char* hearingGroupOf(const std::string& size)
{
    if (size.rfind("vorwaerts_t60", 0) == 0 || size.rfind("huelle_", 0) == 0) return "Laenge";
    if (size.rfind("t60_spaet", 0) == 0 || size.rfind("knick_tiefe", 0) == 0) return "Nachklang";
    if (size.rfind("schwebung", 0) == 0 || size.rfind("tiefe_db", 0) == 0) return "Schwebung";
    return "sonst";
}

/// Die Fragen des Hoertests PV1 (S166, Wunsch Patrik): je Klang auf 1–5, links und rechts die Pole. Sie zielen auf
/// das, was 8.6 und 31d-7 C brauchen — Klangfarbe und das hohle, sinusartige ("hoelele", Patrik S166), Laenge und
/// Nachklang (HW4 a), Schwebung (u, γ, δ).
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

/// Σ r² einer Taste aus dem Abschnitt "Je Taste und Groesse" einer Ergebnisdatei der Suche; ohne die Zeile −1.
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
    grandpianotest::setUndampedFrom(before.layers[0], 91);  // die Vorgabe vor D1 a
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

    // UF7 a: die Toene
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
        // die Schicht von Salamander: Pegel zu Beginn gegen v16 wie die Stufe gegen 0 dB am Modell (nach 31d)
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

    // UF4 a: benachbarte Stufen an C4, je Paar gleich laut, je 3 s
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
    // 31d-8, Schritt 8.5 (SP1 a): u, γ und δ hat keine Quelle gemessen (SQ2 a: nur Grenzen) — Patrik waehlt sie
    // nach Gehoer. Je Datei zuerst Salamander, dann das Modell mit vier Werten der einen Groesse, alles andere die
    // Vorgabe; jede Fassung auf −23 LUFS, gemeinsam unter −1 dBFS; gehalten wie Salamander, hoechstens 12 s.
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
        // γ wirkt nur mit δ (S157 gemessen: an 24, 33, 60, 84 mit δ = 0 sind alle vier Fassungen Bit fuer Bit
        // gleich) — δ ist nur an Tasten mit einer Saite gesetzt, also γ dort, mit δ = 3 Cent (Mitte nach Tan 2017)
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
    // HU1 a (S159): die Glieder des Rechenwegs einzeln ablegen, damit ein Skript daneben die Huellkurve vorwaerts
    // und die Teiltoene misst — je Taste die Kraft am Steg (ohne Boden), die Antwort des Bodens und der Ton wie im
    // Programm, in Fassungen der Hammer-Saite: Vorgabe, vor 31d, Late decay wie Salamander (Teilton 1, sonst 2,
    // sonst 3), dazu u = 0,25, dazu gamma 10 Grad / delta 3 Cent, dazu High decay wie Salamander. Stufe -12 (mf).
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
    const auto salamanderAn = [&](int midi) -> const KeyValues* {
        for (const KeyValues& w : salamander)
            if (w.midi == midi) return &w;
        return nullptr;
    };
    const auto lateFrom = [&](int midi, double fallback) {
        const KeyValues* w = salamanderAn(midi);
        if (w == nullptr) return fallback;
        if (w->t60Late.count > 0) return w->t60Late.value;
        for (const Value& v : w->t60LateK)
            if (v.count > 0) return v.value;
        return fallback;
    };
    const auto highOf = [&](int midi, double fallback) {
        const KeyValues* w = salamanderAn(midi);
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
        // die Antwort des Bodens an dieser Taste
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
            // die Kraft am Steg (ohne Boden)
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
            // der Ton wie im Programm, auf die gehaltene Laenge geschnitten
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
    // PV1 a (S164): die Probe 7.5.12 ist verfehlt, ZZ1 a gilt — Patrik setzt u, γ und δ nach Gehoer an 33, 60, 84. Je
    // Taste und Ebene der Suche (v6, v10, v16 an den Stufen −20, −12, 0; SG1 a, V1 a) hintereinander Salamander, die
    // Vorgabe und der Punkt der Suche "ohne A4" (Vorschlag fuer das Ohr, kein gesetzter Wert), wie in der Suche im
    // Fluegel `fluegelMit`; jede Fassung auf −23 LUFS, gemeinsam unter −1 dBFS, gehalten wie Salamander vor der Blende,
    // hoechstens 30 s. Die Liste stellt je Taste die Groessen des Ziels gegen beide Fassungen, gemessen wie in der Suche;
    // Σ r² der Suche muss die Ergebnisdatei wiedergeben, sonst ist der Raum falsch gebaut.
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

    // der Punkt der Suche und ihr Raum; ergebnis_1.txt traegt die Zeile `optionen` nicht (sie steht in
    // ergebnis_bester.txt, dort ist der beste je Taste Startpunkt 1 — derselbe Punkt)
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
    const std::vector<int> searchKeys{33, 48, 60, 66, 81, 84};  // die Tasten der Probe (ZF8 a), wie im Lauf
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
    // fuer den Hoertest (tools/hoertest): jede Fassung einzeln unter einzeln/, dazu hoertest.json mit den Paaren
    // Salamander–Vorgabe, Vorgabe–Suche, Salamander–Suche je Taste und Staerke und je Taste einem Kontrollpaar (zweimal
    // derselbe Klang)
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
                const int same = t.midi == 33 ? 1 : t.midi == 60 ? 2 : 0;  // Kontrolle an mf: A1 Vorgabe, C4 Suche, C6 Salamander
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

TEST_CASE("Loop Salamander 31i jumps from key to key (LUMIVIZ_31I_SPRUENGE)")
{
    const QString targetFile = qEnvironmentVariable("LUMIVIZ_31I_SPRUENGE");
    const QString newFile = qEnvironmentVariable("LUMIVIZ_31I_NEU");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (targetFile.isEmpty() || newFile.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_SPRUENGE=<datei.tsv> with LUMIVIZ_31I_NEU and LUMIVIZ_SALAMANDER writes level and length per key, chromatically");
        return;
    }
    lumi::loop::Instrument versions[2];
    REQUIRE(lumi::loop::loadInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), versions[0]));
    REQUIRE(lumi::loop::loadInstrument(newFile, versions[1]));
    // Gegenprobe: ohne Boden bleibt nur, was Saite und Hammer von Taste zu Taste aendern
    if (qEnvironmentVariable("LUMIVIZ_31I_OHNE_BODEN") == QStringLiteral("1"))
        for (lumi::loop::Instrument& f : versions) f.layers[0].bodyRef.clear();
    const auto measure = [](const std::vector<float>& stereo) {
        std::vector<double> mono(stereo.size() / 2);
        for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5 * (static_cast<double>(stereo[2 * i]) + stereo[2 * i + 1]);
        mono.resize(std::min(mono.size(), endBeforeFade(mono, kRate)));
        const std::array<double, 3> z = envelopeTimes(mono, kRate);
        // die erste Sekunde in LUFS, beide Kanaele fuer sich: der Pegel der Summe haengt an der Phase zwischen ihnen
        const std::vector<float> start(stereo.begin(), stereo.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(stereo.size(), 2 * kRate)));
        const double loudness = lumi::audio::measureLoudness(start, kRate).lufs;
        return std::array<double, 5>{level(stereo), z[0], z[1], z[2], loudness};
    };
    constexpr int kFrom = 24, kTo = 96, kStep = -12;
    const std::size_t n = kTo - kFrom + 1;
    std::vector<std::array<double, 5>> values(2 * n);
    // die ersten 3 s je Taste als WAV (`<fassung>_<taste>.wav`), fuer Rechnungen ausserhalb (31i-8)
    const QString soundFolder = qEnvironmentVariable("LUMIVIZ_31I_KLAENGE");
    if (!soundFolder.isEmpty()) REQUIRE(QDir().mkpath(soundFolder));
    std::atomic<int> written{0};
    modeltest::parallelJe(2 * n, [&](std::size_t i) {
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
    const QString newFile = qEnvironmentVariable("LUMIVIZ_31I_NEU");
    const QString salamanderFolder = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    if (folder.isEmpty() || newFile.isEmpty() || salamanderFolder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_WAV=<listening point> with LUMIVIZ_31I_NEU=<grand_piano_31i.lvinst> and LUMIVIZ_SALAMANDER=<folder> writes the list 31i-5");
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
        QString name;     ///< in der Liste
        QString soundRef;  ///< im Muster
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
    /// Auf `frames` geschnitten, die letzten 50 ms ausgeblendet.
    const auto cut = [](std::vector<float> stereo, std::size_t frames) {
        (void)normalizeLoudness(stereo, frames);  // der Pegel wird am Ende ueber die ganze Liste gestellt
        return stereo;
    };

    // (A) gemessene Tasten: Vorgabe gegen Suche, dazu beide gegen die Aufnahme; hoechstens 8 s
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
    // (B) Tasten zwischen den gemessenen: dort steht der Satz nur interpoliert
    for (const int midi : {31, 47, 59, 67, 79})
    {
        QString ids[2];
        for (int f = 0; f < 2; ++f)
            ids[f] = storeLine(QStringLiteral("k%1_a-12_").arg(midi) + versions[f].name,
                             cut(compute(versions[f].instrument, midi, -12, kToneS + 0.1), static_cast<std::size_t>(kToneS * kRate)), toneName(midi), QStringLiteral("a-12"),
                             versions[f].name);
        pair(ids[0], ids[1], "Welcher Ton klingt mehr nach einem echten Flügel?");
    }

    /// Die ersten `schritte` eines Loops, gerechnet wie im Programm.
    const auto render = [&](const Loop& loop, double steps) {
        const Procedure procedure = plane(loop, kRate, instrumentInfo());
        const Sounds tones = looptest::soundsWithoutEngine(procedure);
        const auto frames = static_cast<std::size_t>(std::llround(steps * 60.0 / loop.bpm / loop.stepsPerBeat * kRate));
        std::vector<float> out(2 * frames, 0.0f);
        lumi::loop::compute(procedure, tones, 0, static_cast<int>(frames), out.data());
        return cut(std::move(out), frames);
    };
    // (C) chromatisch ueber eine Oktave: Spruenge von Taste zu Taste
    for (const int from : {33, 45, 57, 72})
    {
        QString ids[2];
        for (int f = 0; f < 2; ++f)
        {
            Loop loop;
            loop.bpm = 120.0;  // ein Schritt = 125 ms
            Pattern m;
            m.name = QStringLiteral("Scale");
            m.art = PatternKind::Instrument;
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
    // (D) Musik: der Anfang dreier Stuecke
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
            // nur, was im Ausschnitt klingt — das ganze Stueck zu rechnen braucht Minuten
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
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_31I_WAV=<dieser Ordner> LUMIVIZ_31I_NEU=<grand_piano_31i.lvinst> "
                      "LUMIVIZ_SALAMANDER=<Ordner> LumiViz.ReferenceTests --test-case=\"Loop Salamander 31i Hoerliste*\"\n";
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
