/**
 ****************************************************************************************
 * @file   test_LoopKoerperPruefstein.cpp
 * @brief  Loop, Stufe 31c-6 Teil 5: der Pruefstein des gerechneten Resonanzbodens —
 *         gegen MAESSTRO, gegen Messungen, gegen sich selbst mit hoeherer Ordnung
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S149/S150: PS1 a,
 *         KV1 a, EM1 a, PF1 a, PF2 a, BM7 a; S151 Stufe 31c-8: VA1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; liest Koerper vom Arbeitsordner aus (die Test-Exe aus
 * dem Projekt-Root starten). Die Mobilitaet nach MAESSTRO Gl. 10 aus den **gerechneten** Moden
 * (PS1 a; ohne den statistischen Teil — MAESSTRO rechnet seine Basis bis 5 kHz).
 *
 * - **PS1 a (1)**, der MAESSTRO-Prueffall (`koerper/maesstro_rp.lvinstbody`): je Stegpunkt C1–B7
 *   das Mittel nach Gl. 12 gegen die Kurve „Reference piano" aus Abb. 6 (`werte/maesstro_abb6_rp.txt`,
 *   abgelesen mit `asset/loop/instrument_bodies/maesstro_ablesen.py`) — **nur berichtet** (PS3 a, S150),
 *   je Taste, je Oktave, Versatz und Abstand Bass/Diskant, bis die Daten des Referenzfluegels vorliegen.
 *   Dazu die Modendichte nach Gl. 6 (gleitend ueber sechs Moden) gegen Abb. 5 — ebenfalls nur berichtet.
 * - **PS1 a (2)**, der Steinway D: Gl. 12 je Stegpunkt, Spanne und Abstand Bass/Diskant — **nur
 *   berichtet** (PS4 a, S150; die Grenzen stammen aus dem vereinfachten Fluegel von MAESSTRO).
 * - **PS1 a (3)**, der Steinway D gegen Messungen: je Terzband ab 500 Hz das Mittel ueber den Diskant
 *   in −72 … −58 dB re 1 s/kg und kein Anstieg oder Abfall ueber 6 dB; unter 500 Hz das Mittel von |Y|
 *   ueber 50–1000 Hz gegen Plath 2019 Fig. 6.9 (0,0007 s/kg, bis Faktor 2).
 * - **EM1 a**: die erste Mode in 35–65 Hz, die Dichte unter 500 Hz in 0,04–0,14 /Hz.
 * - **VA1 a** (S151, Stufe 31c-8): die Varianten MP1–MP3 (`koerper/maesstro_mp<n>.lvinstbody`) gegen RP in den
 *   Richtungen von MAESSTRO — Zahl der Moden MP1 < RP < MP2 < MP3 je Band bis 3 kHz und bis 5 kHz (Abb. 5),
 *   mittlere Mobilitaet bei MP3 am hoechsten und bei MP1 am niedrigsten, bei MP1 ein kleinerer Abstand Bass/Diskant
 *   (S. 8); die Zahlen gegen die Kurven nur berichtet.
 * - **KV1 a** nur mit `LUMIVIZ_KOERPER_K4=<datei.lvinstbody>` (der Steinway mit k = 4, nicht im
 *   Repo, 44 min zu rechnen): je Terzband 100 Hz – 5 kHz die Zahl der Moden bis zur oberen Grenze auf
 *   ±3 % und die Mobilitaet auf ±0,5 dB, die ersten 20 Moden je auf η/4 (KV2 a), Gl. 2 an den fuenf
 *   hoechsten Moden berichtet.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentBody/Body.hpp"
#include "InstrumentBody/Mobility.hpp"
#include "loop/Body.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace kp = lumi::body;

namespace
{

QString valuesFile(const char* name)
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/") + QLatin1String(name));
}

/// Zahlenpaare aus einer Bezugsdatei (Zeilen mit # ueberlesen).
std::map<double, double> readPairs(const QString& filePath)
{
    std::map<double, double> pairs;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return pairs;
    QTextStream in(&file);
    while (!in.atEnd())
    {
        const QString row = in.readLine().trimmed();
        if (row.isEmpty() || row.startsWith(QLatin1Char('#'))) continue;
        const QStringList parts = row.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (parts.size() >= 2) pairs[parts[0].toDouble()] = parts[1].toDouble();
    }
    return pairs;
}

kp::Body load(const QString& filePath)
{
    kp::Body body;
    REQUIRE_MESSAGE(lumi::loop::loadBody(filePath, body), "not read: ", filePath.toStdString(),
                    " (start the test exe from the project root)");
    return body;
}

/// MAESSTRO Gl. 6, gleitend ueber sechs Moden: (Frequenz, Dichte) je Mittel.
std::vector<std::pair<double, double>> densityEq6(const std::vector<kp::ModeInBody>& modes)
{
    std::vector<std::pair<double, double>> raw;
    for (std::size_t k = 0; k + 1 < modes.size(); ++k)
    {
        const double distance = modes[k + 1].frequencyHz - modes[k].frequencyHz;
        if (distance > 0.0) raw.push_back({0.5 * (modes[k].frequencyHz + modes[k + 1].frequencyHz), 1.0 / distance});
    }
    std::vector<std::pair<double, double>> smooth;
    for (std::size_t k = 0; k + 6 <= raw.size(); ++k)
    {
        double f = 0.0, n = 0.0;
        for (std::size_t j = k; j < k + 6; ++j)
        {
            f += raw[j].first;
            n += raw[j].second;
        }
        smooth.push_back({f / 6.0, n / 6.0});
    }
    return smooth;
}

double interpolated(const std::vector<std::pair<double, double>>& curve, double f)
{
    for (std::size_t k = 0; k + 1 < curve.size(); ++k)
        if (curve[k].first <= f && f <= curve[k + 1].first)
            return curve[k].second + (f - curve[k].first) / (curve[k + 1].first - curve[k].first) * (curve[k + 1].second - curve[k].second);
    return std::nan("");
}

std::vector<std::size_t> points(const kp::Body& body, bool trebleOnly)
{
    std::vector<std::size_t> p;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
        if (!trebleOnly || body.bridgeKeys[j] >= kp::kTrebleFrom) p.push_back(j);
    return p;
}

}  // namespace

TEST_CASE("Loop body 31c-6 benchmark MAESSTRO (PS1 a 1)")
{
    const kp::Body body = load(QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/maesstro_rp.lvinstbody"));
    const std::map<double, double> figure6 = readPairs(valuesFile("maesstro_abb6_rp.txt"));
    REQUIRE(figure6.size() == 84);

    // je Stegpunkt C1–B7 (Index 1–84 = MIDI 24–107) Gl. 12 gegen Abb. 6 — nur berichtet (PS3 a, S150):
    // MAESSTRO legt die Formen auf eine Sinus-Basis unbekannter Groesse und verschiebt die Stegpunkte
    // auf `ref_point` (Recherche docs/modellierung/hammer-saite/recherche/2026-10-24_S150_maesstro_quellcode.md);
    // geprueft wird erst mit den Daten des Referenzfluegels, gleich gegen gleich
    std::map<int, double> ours;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
    {
        const int key = body.bridgeKeys[j];
        if (figure6.count(key - 23)) ours[key] = kp::meanMobilityDb(body.modes, j);
    }
    REQUIRE(ours.size() == 84);
    double sum = 0.0;
    for (int start = 24; start < 108; start += 12)
    {
        double u = 0.0, a = 0.0;
        for (int key = start; key < start + 12; ++key)
        {
            u += ours.at(key);
            a += figure6.at(key - 23);
        }
        sum += u - a;
        MESSAGE("Octave ", start, "–", start + 11, ": ", u / 12.0, " dB, Abb. 6 ", a / 12.0, " dB (", (u - a) / 12.0, ")");
    }
    const auto mean = [&](int from, int to, bool fromFigure) {
        double s = 0.0;
        for (int key = from; key <= to; ++key) s += fromFigure ? figure6.at(key - 23) : ours.at(key);
        return s / (to - from + 1);
    };
    MESSAGE("Offset against Fig. 6 on average ", sum / 84.0, " dB; distance treble (42–101) to bass (24–38) ",
            mean(42, 101, false) - mean(24, 38, false), " dB, Abb. 6 ", mean(42, 101, true) - mean(24, 38, true), " dB");

    // die Modendichte gegen Abb. 5: berichtet (PF1 a, keine Toleranz)
    const std::map<double, double> figure5 = readPairs(valuesFile("maesstro_abb5_rp.txt"));
    REQUIRE(figure5.size() > 90);
    const auto gl6 = densityEq6(body.modes);
    for (const double f : {200.0, 500.0, 1000.0, 1500.0, 2000.0, 2500.0, 3000.0, 3500.0, 4000.0, 4500.0})
        MESSAGE("Density at ", f, " Hz: ", interpolated(gl6, f), " /Hz, Fig. 5 ", figure5.at(f), " /Hz (ratio ",
                interpolated(gl6, f) / figure5.at(f), ")");
    MESSAGE(body.modes.size(), " modes up to 5 kHz; first ", body.modes.front().frequencyHz, " Hz");
}

TEST_CASE("Loop body 31c-6 benchmark Steinway (PS1 a 2 and 3; EM1 a)")
{
    const kp::Body body = load(QStringLiteral("asset/loop/instrument_bodies/steinway_d.lvinstbody"));
    const std::vector<kp::ModeInBody>& modes = body.modes;

    // (2) Gl. 12 je Stegpunkt, Spanne und Abstand Bass/Diskant — nur berichtet (PS4 a, S150): die Grenzen von PS1 a
    // (−75 … −57 dB, Bass 5–15 dB unter dem Diskant) stammen aus dem vereinfachten Fluegel von MAESSTRO (Stege 60
    // und 20 mm, getrennt, eine Rippe mehr); der Steinway folgt RT-0425 (Steg 29–69 mm, verbunden wie bei Plath)
    double bass = 0.0, treble = 0.0, lo = 0.0, hi = -200.0;
    int nBass = 0, nTreble = 0, high = 0;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
    {
        const double db = kp::meanMobilityDb(modes, j);
        lo = std::min(lo, db);
        hi = std::max(hi, db);
        high += db > -57.0 ? 1 : 0;
        (body.bridgeKeys[j] < kp::kTrebleFrom ? bass : treble) += db;
        ++(body.bridgeKeys[j] < kp::kTrebleFrom ? nBass : nTreble);
    }
    MESSAGE("Eq. 12 at the Steinway: ", lo, " … ", hi, " dB (", high, " above −57 dB); bass ", bass / nBass, ", treble ",
            treble / nTreble, " dB, distance ", treble / nTreble - bass / nBass, " dB");

    // (3) je Terzband ab 500 Hz das Mittel ueber den Diskant in −72 … −58 dB, kein Anstieg oder Abfall
    // ueber 6 dB; die Baender ganz unter 5 kHz (das Band „5000 Hz" reicht bis 5623 Hz, nur halb gerechnet)
    const std::vector<std::size_t> inTreble = points(body, true);
    double bandLo = 0.0, bandHi = -200.0;
    for (const kp::ThirdOctaveBand& band : kp::thirdOctaveBands(500.0, 5000.0))
    {
        if (band.toHz > 5000.0) continue;
        const double db = kp::bandMobilityDb(modes, inTreble, band);
        MESSAGE("Terzband ", band.centerHz, " Hz: treble ", db, " dB, density ", kp::bandDensity(modes, band), " /Hz");
        CHECK_MESSAGE(db >= -72.0, band.centerHz, " Hz");
        CHECK_MESSAGE(db <= -58.0, band.centerHz, " Hz");
        bandLo = std::min(bandLo, db);
        bandHi = std::max(bandHi, db);
    }
    MESSAGE("Span of the third-octave bands 500 Hz – 4 kHz: ", bandHi - bandLo, " dB");
    CHECK(bandHi - bandLo <= 6.0);
    // unter 500 Hz: Plath Fig. 6.9, das Mittel von |Y| ueber 50–1000 Hz, 0,0007 s/kg bis Faktor 2
    double y = 0.0;
    int n = 0;
    for (std::size_t j = 0; j < body.bridgeKeys.size(); ++j)
        for (double f = 50.0; f <= 1000.0; f += 1.0, ++n) y += std::abs(kp::mobility(modes, j, f));
    MESSAGE("Mean magnitude of Y 50–1000 Hz over all bridge points: ", y / n, " s/kg (Plath 0,0007)");
    CHECK(y / n >= 0.00035);
    CHECK(y / n <= 0.0014);

    // EM1 a: die erste Mode in 35–65 Hz, die Dichte unter 500 Hz in 0,04–0,14 /Hz
    const double first = modes.front().frequencyHz;
    const auto below500 = std::count_if(modes.begin(), modes.end(), [](const kp::ModeInBody& m) { return m.frequencyHz < 500.0; });
    MESSAGE("first mode ", first, " Hz (Corradi stage 3: 43.1 Hz); ", below500, " modes below 500 Hz, ", below500 / 500.0, " /Hz");
    CHECK(first >= 35.0);
    CHECK(first <= 65.0);
    CHECK(below500 / 500.0 >= 0.04);
    CHECK(below500 / 500.0 <= 0.14);
}

TEST_CASE("Loop body 31c-8 directions MAESSTRO (VA1 a)")
{
    // die drei Varianten gegen RP in den Richtungen, die MAESSTRO S. 7–8 nennt und Abb. 5 und 6 zeigen — aus den
    // gerechneten Moden wie dort (PS1 a); Werte gegen die Kurven nur berichtet (PS3 a)
    const QString folder = QStringLiteral("projects/apps/LumiViz/tests/common/TestSupport/koerper/");
    const char* names[4] = {"maesstro_rp", "maesstro_mp1", "maesstro_mp2", "maesstro_mp3"};
    kp::Body k[4];
    for (int i = 0; i < 4; ++i) k[i] = load(folder + QLatin1String(names[i]) + QStringLiteral(".lvinstbody"));
    const kp::Body &rp = k[0], &mp1 = k[1], &mp2 = k[2], &mp3 = k[3];

    // Modendichte (Abb. 5): MP1 < RP < MP2 < MP3 — RP und MP2 kreuzen sich zwischen rund 3,3 und 4,5 kHz, deshalb je
    // Band bis 3 kHz und die Zahl der Moden bis 5 kHz. (Der Text S. 7 „RP should have a lower modal density than MP1“
    // widerspricht seinem eigenen Bild und dem Satz davor — verschrieben.)
    const auto count = [](const kp::Body& x, double from, double to) {
        return std::count_if(x.modes.begin(), x.modes.end(),
                             [=](const kp::ModeInBody& m) { return m.frequencyHz >= from && m.frequencyHz < to; });
    };
    for (const auto& [from, to] : {std::pair{100.0, 1000.0}, std::pair{1000.0, 2000.0}, std::pair{2000.0, 3000.0},
                                   std::pair{0.0, 5000.0}})
    {
        const auto n1 = count(mp1, from, to), n0 = count(rp, from, to), n2 = count(mp2, from, to), n3 = count(mp3, from, to);
        MESSAGE("Modes ", from, "–", to, " Hz: MP1 ", n1, ", RP ", n0, ", MP2 ", n2, ", MP3 ", n3);
        CHECK_MESSAGE(n1 < n0, from, "–", to, " Hz");
        CHECK_MESSAGE(n0 < n2, from, "–", to, " Hz");
        CHECK_MESSAGE(n2 < n3, from, "–", to, " Hz");
    }
    const std::map<double, double> figure5 = readPairs(valuesFile("maesstro_abb5_rp.txt"));
    for (const double f : {500.0, 1500.0, 2500.0, 3500.0, 4500.0})
        MESSAGE("Density at ", f, " Hz: MP1 ", interpolated(densityEq6(mp1.modes), f), ", RP ", interpolated(densityEq6(rp.modes), f),
                " (Abb. 5 ", figure5.at(f), "), MP2 ", interpolated(densityEq6(mp2.modes), f), ", MP3 ",
                interpolated(densityEq6(mp3.modes), f), " /Hz");

    // mittlere Mobilitaet (Abb. 6, S. 8): MP3 „has the largest mean mobility“, MP1 „the lowest“; Abstand Bass
    // (Index 1–15 = MIDI 24–38) zu Diskant (Index 19–78 = MIDI 42–101) rund 10 dB bei 8 mm, rund 5 dB bei MP1
    struct Mean
    {
        double all = 0.0, distance = 0.0, span = 0.0;
    };
    const auto mean = [](const kp::Body& x) {
        Mean m;
        double bass = 0.0, treble = 0.0, lo = 0.0, hi = -200.0;
        int nb = 0, nd = 0;
        for (std::size_t j = 0; j < x.bridgeKeys.size(); ++j)
        {
            const int key = x.bridgeKeys[j];
            const double db = kp::meanMobilityDb(x.modes, j);
            m.all += db / static_cast<double>(x.bridgeKeys.size());
            if (key >= 24 && key <= 38)
            {
                bass += db;
                ++nb;
            }
            if (key >= 42 && key <= 101)
            {
                treble += db;
                ++nd;
            }
            // „high-medium string range (index 40–60)“ = MIDI 63–83: MP2 schwankt um rund 6 dB, MP3 kaum
            if (key >= 63 && key <= 83)
            {
                lo = std::min(lo, db);
                hi = std::max(hi, db);
            }
        }
        m.distance = treble / nd - bass / nb;
        m.span = hi - lo;
        return m;
    };
    Mean m[4];
    for (int i = 0; i < 4; ++i)
    {
        m[i] = mean(k[i]);
        MESSAGE(std::string(names[i]), ": Eq. 12 on average ", m[i].all, " dB, distance treble to bass ", m[i].distance,
                " dB, span MIDI 63–83 ", m[i].span, " dB");
    }
    for (int i : {0, 2}) CHECK_MESSAGE(m[1].all < m[i].all, "MP1 lowest against ", std::string(names[i]));
    for (int i : {0, 2}) CHECK_MESSAGE(m[3].all > m[i].all, "MP3 highest against ", std::string(names[i]));
    CHECK(m[1].distance < m[0].distance);  // MP1 rund 5 dB, RP rund 10 dB
}

TEST_CASE("Loop body 31c-6 convergence k = 4 (KV1 a)")
{
    const QString pathK4 = qEnvironmentVariable("LUMIVIZ_KOERPER_K4");
    if (pathK4.isEmpty())
    {
        MESSAGE("LUMIVIZ_KOERPER_K4 not set — the convergence is not checked");
        return;
    }
    const kp::Body k3 = load(QStringLiteral("asset/loop/instrument_bodies/steinway_d.lvinstbody"));
    const kp::Body k4 = load(pathK4);
    REQUIRE(k3.calculation.order == 3);
    REQUIRE(k4.calculation.order == 4);
    REQUIRE(k3.bridgeKeys == k4.bridgeKeys);
    REQUIRE(k3.buildPlanFingerprint == k4.buildPlanFingerprint);
    MESSAGE("k = 3: ", k3.modes.size(), " modes, ", k3.calculation.freeQuantities, " unknowns; k = 4: ", k4.modes.size(), " modes, ",
            k4.calculation.freeQuantities, " unknowns");

    // (1) je Terzband 100 Hz – 5 kHz: die Zahl der Moden bis zur oberen Grenze ±3 % (KV2 a, S150: gezaehlt bis zur
    // Grenze statt je Band — bei rund 50 Moden je Band laegen 3 % unter der Zaehlaufloesung), die Mobilitaet ueber
    // alle Stegpunkte ±0,5 dB
    const std::vector<std::size_t> all = points(k3, false);
    const auto to = [](const std::vector<kp::ModeInBody>& m, double f) {
        return std::count_if(m.begin(), m.end(), [f](const kp::ModeInBody& x) { return x.frequencyHz < f; });
    };
    for (const kp::ThirdOctaveBand& band : kp::thirdOctaveBands(100.0, 5000.0))
    {
        if (band.toHz > 5000.0) continue;  // das Band „5000 Hz" ist nur halb gerechnet
        const auto n3 = to(k3.modes, band.toHz), n4 = to(k4.modes, band.toHz);
        const double y3 = kp::bandMobilityDb(k3.modes, all, band), y4 = kp::bandMobilityDb(k4.modes, all, band);
        MESSAGE("Terzband ", band.centerHz, " Hz: modes up to ", band.toHz, " Hz ", n3, " / ", n4, ", mobility ", y3, " / ", y4,
                " dB (", y3 - y4, ")");
        CHECK_MESSAGE(std::abs(static_cast<double>(n3 - n4)) <= 0.03 * static_cast<double>(n4), band.centerHz, " Hz: number of modes");
        CHECK_MESSAGE(std::abs(y3 - y4) <= 0.5, band.centerHz, " Hz: mobility");
    }
    // (2) die ersten 20 Moden einzeln gegen ein Viertel ihrer Halbwertsbreite: |Δf| / f <= η / 4 (KV2 a)
    REQUIRE(k3.modes.size() >= 20);
    REQUIRE(k4.modes.size() >= 20);
    double largest = 0.0;
    for (std::size_t i = 0; i < 20; ++i)
    {
        const double r = std::abs(k3.modes[i].frequencyHz - k4.modes[i].frequencyHz) / k4.modes[i].frequencyHz;
        const double limit = k4.modes[i].lossFactor / 4.0;
        largest = std::max(largest, r / limit);
        CHECK_MESSAGE(r <= limit, "Mode ", i + 1, ": ", k3.modes[i].frequencyHz, " / ", k4.modes[i].frequencyHz, " Hz, eta ",
                      k4.modes[i].lossFactor);
    }
    MESSAGE("first 20 modes: largest deviation ", largest, "x eta/4");
    // (3) MAESSTRO Gl. 2 an den fuenf hoechsten Moden, nach Rang zugeordnet — berichtet
    const std::size_t n = std::min(k3.modes.size(), k4.modes.size());
    double gl2 = 0.0;
    for (std::size_t i = n - 5; i < n; ++i) gl2 += std::abs(k4.modes[i].frequencyHz - k3.modes[i].frequencyHz) / k3.modes[i].frequencyHz;
    MESSAGE("MAESSTRO Eq. 2 (five highest by rank): ", gl2 / 5.0);
}
