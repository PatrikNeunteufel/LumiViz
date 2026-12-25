/**
 ****************************************************************************************
 * @file   test_LoopSoftStrike.cpp
 * @brief  Measurement case LV6 (a), S186: the soft strike in the high range — contact, force and tail per key and
 *         velocity level
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Finding LV-6 (`docs/modellierung/anbindung-ic/2026-11-10_S186_lv6_gleiche_klaenge.md` §4): at a-30 in the treble
 * (Upright G7, CP-70 H6) only a pulse comes, then zero; silent bar instruments in the high range (PN2 a). Here per core
 * (hammer string: grand piano, upright, honky-tonk, CP-70; bar: every preset with a mallet) and per key and velocity level:
 * velocity, contact time, largest force, period, level of the raw tone and **tail** — the energy from the end
 * of the contact plus 1 ms against the whole, in dB. Only with `LUMIVIZ_LV6A_MEASUREMENT=<datei.md>`; writes the table there.
 ****************************************************************************************
 */
#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "loop/Instrument.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentMeasure/GrandPianoMeasurement.hpp"  // measureChannel (brightness per strength as on Salamander)

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <map>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace
{

constexpr int kRate = 48000;

double hz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

struct Row
{
    double tempo = 0.0;   ///< m/s
    double contactS = 0.0;
    double forceN = 0.0;
    double levelDb = 0.0;      ///< Energy of the raw tone, dB (arbitrary reference, the same per core)
    double tailDb = 0.0;  ///< Energy from end of contact + 1 ms against the whole
    int contacts = 1;          ///< how often the mallet touches (bar; the hammer does not count)
};

Row evaluate(const std::vector<float>& mono, double contactS, int rate = kRate)
{
    Row z;
    const auto from = static_cast<std::size_t>(std::llround((contactS + 1e-3) * rate));
    double total = 0.0, after = 0.0;
    for (std::size_t i = 0; i < mono.size(); ++i)
    {
        const double e = static_cast<double>(mono[i]) * mono[i];
        total += e;
        if (i >= from) after += e;
    }
    z.levelDb = 10.0 * std::log10(total + 1e-300);
    z.tailDb = 10.0 * std::log10(after / std::max(total, 1e-300) + 1e-300);
    return z;
}

std::string row(const std::string& name, int key, int velocityLevel, const Row& z)
{
    std::ostringstream o;
    o << std::fixed << "| " << name << " | " << key << " | " << velocityLevel << " | " << std::setprecision(3) << z.tempo << " | "
      << std::setprecision(2) << z.contactS * 1e3 << " | " << 1e3 / hz(key) << " | " << std::setprecision(1)
      << z.contactS * hz(key) << " | " << std::setprecision(3) << z.forceN << " | " << std::setprecision(1) << z.levelDb
      << " | " << z.tailDb << " | " << z.contacts << " |\n";
    return o.str();
}

}  // namespace

TEST_CASE("Loop soft strike LV6 a (LUMIVIZ_LV6A_MEASUREMENT) — contact and tail per key and velocity level")
{
    const QString file = qEnvironmentVariable("LUMIVIZ_LV6A_MEASUREMENT");
    if (file.isEmpty())
    {
        MESSAGE("LUMIVIZ_LV6A_MEASUREMENT=<datei.md> measures contact and tail per key and velocity level");
        return;
    }
    namespace hammer = lumi::core_models::hammer;
    namespace tonebar = lumi::core_models::tonebar;
    const int steps[] = {-40, -36, -30, -24, -18, -12, -6, 0};
    std::ostringstream t;
    t << "| Instrument | Taste | Stufe | v m/s | Kontakt ms | Periode ms | Kontakt/Periode | Kraft N | Pegel dB | Nachklang dB | Kontakte |\n"
         "|---|---|---|---|---|---|---|---|---|---|---|\n";

    std::vector<std::pair<std::string, hammer::HammerString>> strings{{"grand (Vorgabe)", hammer::defaultHammerString()}};
    {
        // the shipped grand piano (fitted to Salamander), read from the working directory
        QFile f(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"));
        REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), "asset/loop/instruments/grand_piano.lvinst from the project root");
        lumi::loop::Instrument i;
        REQUIRE(lumi::loop::fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
        strings.emplace_back("grand_piano", grandpianotest::stringOf(i.layers[0]));
    }
    // Probe: the default grand piano with a fixed hysteresis ε (Stulov Eq. 9 shows "+ 8.8·10⁻⁵ n²" in the figure, the
    // core computes "−" since HU3-1 c) — does the hysteresis affect the tone in the treble?
    for (const double eps : {0.9, 0.99, 0.997})
    {
        hammer::HammerString s = hammer::defaultHammerString();
        for (auto& p : s.hammerHysteresis.points) p.value = eps;
        std::ostringstream n;
        n << "grand eps " << eps;
        strings.emplace_back(n.str(), s);
    }
    for (const hammer::Preset& v : hammer::templates()) strings.emplace_back(v.name, v.stringIndex);
    for (const auto& [name, stringIndex] : strings)
        for (const int key : {60, 72, 84, 90, 96, 100, 103, 106, 108})
            for (const int velocityLevel : steps)
            {
                hammer::HammerStrike a;
                a.key = key;
                a.hz = hz(key);
                a.velocityLevel = velocityLevel;
                a.hold = kRate;
                a.damped = false;
                a.rate = kRate;
                hammer::HammerMeasurement m;
                std::vector<float> mono;
                hammer::computeHammerTone(stringIndex, a, mono, kRate, &m);
                Row z = evaluate(mono, m.contactS);
                z.tempo = hammer::hammerTempo(velocityLevel);
                z.contactS = m.contactS;
                z.forceN = m.forcePeakN;
                t << row(name, key, velocityLevel, z);
            }

    for (const tonebar::Preset& v : tonebar::templates())
    {
        if (v.performance.excitation != tonebar::Excitation::Impulse || v.performance.bow) continue;
        for (const int key : {60, 72, 84, 91, 96, 103})
            for (const int velocityLevel : steps)
            {
                tonebar::ToneBarStroke a;
                a.note = key;
                a.hz = hz(key);
                a.velocityLevel = velocityLevel;
                tonebar::ToneBarMeasurement m;
                std::vector<float> mono;
                tonebar::computeToneBarTone(v.performance, a, mono, kRate, &m);
                Row z = evaluate(mono, m.contactS);
                z.tempo = v.performance.tempoMax * std::pow(10.0, std::clamp(velocityLevel, -40, 0) / 20.0);
                z.contactS = m.contactS;
                z.forceN = m.forcePeakN;
                z.contacts = m.contacts;
                t << row(v.name, key, velocityLevel, z);
            }
    }
    std::ofstream out(file.toStdString(), std::ios::binary);
    REQUIRE(out.good());
    out << t.str();
    MESSAGE("Table to " << file.toStdString());
}

namespace
{

namespace hammer = lumi::core_models::hammer;

/// A set of hammer values for HS-1: a name and what it changes in the default of the grand piano.
struct SoundSet
{
    std::string name;
    std::function<void(hammer::HammerString&)> set;
};

/// The tone after the contact (end of contact + 1 ms), dB, and the contact time — the contact `oversampling` times finer.
std::pair<double, double> toneAndContact(const hammer::HammerString& s, int key, double tempo, int oversampling)
{
    const int rate = kRate;
    hammer::HammerStrike a;
    a.oversampling = oversampling;
    a.key = key;
    a.hz = hz(key);
    a.velocityLevel = static_cast<int>(std::lround(20.0 * std::log10(tempo / hammer::kHammerTempoMax)));  // Impulse per string of the velocity level
    a.tempoFactor = tempo / hammer::hammerTempo(a.velocityLevel);                                          // exactly this velocity
    a.hold = rate;
    a.damped = false;
    a.rate = rate;
    hammer::HammerMeasurement m;
    std::vector<float> mono;
    hammer::computeHammerTone(s, a, mono, rate, &m);
    const Row z = evaluate(mono, m.contactS, rate);
    return {z.levelDb + z.tailDb, m.contactS};
}


/// HS-2 a: the tone measured like *Salamander* (`measureChannel`): level of the whole signal of the first 0.3 s and sum
/// of the partials 1 … 8 at the beginning, dB; −300 where nothing is detected.
std::pair<double, double> wholeAndPartials(const hammer::HammerString& s, int key, double tempo, int oversampling)
{
    hammer::HammerStrike a;
    a.oversampling = oversampling;
    a.key = key;
    a.hz = hz(key);
    a.velocityLevel = static_cast<int>(std::lround(20.0 * std::log10(tempo / hammer::kHammerTempoMax)));
    a.tempoFactor = tempo / hammer::hammerTempo(a.velocityLevel);
    a.hold = kRate;
    a.damped = false;
    a.rate = kRate;
    std::vector<float> mono;
    hammer::computeHammerTone(s, a, mono, kRate);
    const std::vector<double> d(mono.begin(), mono.end());
    const lumi::measure::ChannelMeasurement m = lumi::measure::measureChannel(d, kRate, hz(key), lumi::core_models::fft(), false);
    if (!m.detected) return {-300.0, -300.0};
    double sum = 0.0;
    for (const lumi::measure::PartialBrief& t : m.partials)
        if (t.k <= 8) sum += std::pow(10.0, t.startDb / 10.0);
    return {m.levelDb, sum > 0.0 ? 10.0 * std::log10(sum) : -300.0};
}

/// `werte/<name>` beside this file.
QString valuesFile(const char* name)
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/") + QLatin1String(name));
}

}  // namespace

TEST_CASE("Loop soft strike HS-1 sets (LUMIVIZ_HS1_MEASUREMENT) — hammer values against all target quantities")
{
    const QString file = qEnvironmentVariable("LUMIVIZ_HS1_MEASUREMENT");
    if (file.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS1_MEASUREMENT=<datei.md> computes the sets of hammer values against all target quantities");
        return;
    }
    // Target quantities (finding modellierung/hammer-saite/2026-11-10_S186_befund_leiser_anschlag_diskant.md §5):
    // (1) contact time pp / mf / ff at C6, C7, C8 against Askenfelt & Jansson 1990 Fig. 7 (read off ±0.1 ms; pp ≈ 0.63 m/s
    //     like DY2 a, mf 1.26, ff 5 m/s — the velocities of the figure are not stated)
    // (2) range of the tone ppp (0.45 m/s, DY2 a) → ff (5 m/s) per key against *Salamander* `levelRange` (v1 → v16)
    // (3) brightness per strength at C4 and C6 against *Salamander* (HU3-1, `test_LoopHammerTone`)
    // (4) spread over the key range (A0 … C8) — contained in (2)
    // (5) displacement per diameter against Chabassier, Joly & Chaigne 2013 Tab. IV
    std::map<int, double> rangeSal;
    std::map<int, std::array<double, 7>> brightSal;  // HS-2: brightness per strength at every measured key (0 = not
                                                     // measured)
    {
        std::ifstream f(valuesFile("salamander_c5.txt").toStdString());
        REQUIRE(f.good());
        std::string row;
        while (std::getline(f, row))
        {
            if (row.empty() || row[0] == '#') continue;
            std::istringstream z(row);
            int key = 0;
            std::string size;
            double value = 0.0;
            z >> key >> size >> value;
            if (size == "pegelumfang") rangeSal[key] = value;
            if (size.rfind("helligkeit_", 0) == 0)
            {
                const int n = std::stoi(size.substr(11));
                if (n >= 2 && n <= 8) brightSal[key][static_cast<std::size_t>(n - 2)] = value;
            }
        }
        REQUIRE(rangeSal.size() >= 20);
    }
    struct Contact
    {
        int key;
        double pp, mf, ff;
    };
    const Contact askenfelt[] = {{84, 2.5, 1.1, 0.85}, {96, 0.9, 0.65, 0.55}, {108, 1.2, 0.55, 0.45}};
    const std::array<double, 7> salC4{0.20, 0.25, 0.69, 0.98, 0.97, 1.65, 1.92};
    const std::array<double, 7> salC6{1.17, 0.73, 2.18, 1.48, 1.53, 1.81, 2.55};
    struct Adr
    {
        int key;
        double dMm, tempo, adr;
    };
    const Adr chabassier[] = {{27, 1.48, 0.5, 0.568}, {27, 1.48, 3.0, 3.59}, {36, 0.9502, 1.5, 2.01}, {53, 1.0525, 0.5, 0.337},
                              {53, 1.0525, 3.0, 2.10}, {73, 0.921, 4.5, 2.64},   {91, 0.794, 1.5, 0.443}};

    std::vector<SoundSet> sentences{
        // since HS-3 a (S187) the default is S2; the previous set (HU3-1 c) here by hand
        {"vor HS-3 (Stulov Gl. 9, eps mit Minus)", [](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.9894 - 8.8e-5 * (p.note - 20) * (p.note - 20);
             for (auto& p : s.hammerStiffness.points) p.value = 183.0 * std::exp(0.045 * (p.note - 20));
         }},
        {"Probe eps = 0,997 fest", [](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.997;
         }},
        // Kartofelev & Stulov 2014 (Acta Mechanica; dissertation Kartofelev 2014, p. 73, Eq. 4–7, read from the image
        // S186): γ = 0.9894 + 0.000088 N (0.9895 … 0.9972) — the n² in the print of 2009 is the misprint
        {"S1: eps = 0,9894 + 0,000088 n, Q0 nach 2009", [](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.9894 + 0.000088 * (p.note - 20);
         }},
        {"S2: eps linear, Q0 = F0·(1 − eps), F0 = 15500·e^(0,059 n)", [](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.9894 + 0.000088 * (p.note - 20);
             for (auto& p : s.hammerStiffness.points)
             {
                 const int n = p.note - 20;
                 p.value = 15500.0 * std::exp(0.059 * n) * (1.0 - (0.9894 + 0.000088 * n));
             }
         }},
    };
    // HS-2 (S187): for t >> τ0 the felt computes F ≈ Q0·(φ + α·dφ/dt), α = ε·τ0/(1 − ε) — S2 with smaller α shows
    // what the viscosity contributes to each target quantity. α via ε: ε' = kα/(τ0 + kα), Q0 and τ0 as in S2 (τ0 smaller
    // would not work: the fine step must stay below τ0, otherwise the viscosity vanishes in the recursion)
    for (const double factor : {0.3, 0.1, 0.03})
    {
        std::ostringstream name;
        name << "S2, alpha x " << factor << " (eps kleiner, Q0 und tau0 wie S2)";
        const auto s2 = sentences[3].set;
        sentences.push_back({name.str(), [s2, factor](hammer::HammerString& s) {
                              s2(s);
                              for (std::size_t i = 0; i < s.hammerHysteresis.points.size(); ++i)
                              {
                                  auto& p = s.hammerHysteresis.points[i];
                                  const double tau = hammer::stulovHammerRelaxationUs(p.note - 20);
                                  const double alpha = p.value * tau / (1.0 - p.value);
                                  p.value = factor * alpha / (tau + factor * alpha);
                              }
                          }});
    }
    // HS-4 (S187): steeper felt with equal viscosity — p higher by dp, Q0 such that the force at 0.5 mm compression
    // stays the same (Q0·0.5^p fixed)
    for (const double dp : {0.5, 1.0, -0.5})
    {
        std::ostringstream name;
        name << "S2, p " << (dp > 0 ? "+" : "") << dp << " (Q0 bei 0,5 mm gleich)";
        const auto s2 = sentences[3].set;
        sentences.push_back({name.str(), [s2, dp](hammer::HammerString& s) {
                              s2(s);
                              for (std::size_t i = 0; i < s.hammerExponent.points.size(); ++i)
                                  s.hammerExponent.points[i].value += dp;
                              for (auto& p : s.hammerStiffness.points) p.value *= std::pow(0.5, -dp);
                          }});
    }
    if (const QString only = qEnvironmentVariable("LUMIVIZ_HS1_ONLY"); !only.isEmpty())
        std::erase_if(sentences, [&](const SoundSet& s) { return s.name.find(only.toStdString()) == std::string::npos; });
    if (qEnvironmentVariableIsSet("LUMIVIZ_HS1_ONLY_S2"))
        sentences.erase(sentences.begin(), sentences.begin() + 3);

    std::ostringstream o;
    o << std::fixed;
    // the convergence: the contact 8 (as in the program), 32 and 128 times finer (τ0 ≈ 1.7 µs against 2.6 µs at 8);
    // `LUMIVIZ_HS1_FINE=<n>` computes only one step (HS-2: 32 times is converged for all quantities)
    std::vector<int> stepsFine{8, 32, 128};
    if (qEnvironmentVariableIsSet("LUMIVIZ_HS1_FINE")) stepsFine = {qEnvironmentVariableIntValue("LUMIVIZ_HS1_FINE")};
    for (const SoundSet& set : sentences)
        for (const int oversampling : stepsFine)
    {
        hammer::HammerString s = hammer::defaultHammerString();
        set.set(s);
        o << "\n## " << set.name << " — Kontakt " << oversampling << "-fach\n\n";
        // (1)
        o << "Kontaktzeit ms pp / mf / ff (Askenfelt & Jansson):";
        double error1 = 0.0;
        for (const Contact& k : askenfelt)
        {
            const double pp = toneAndContact(s, k.key, 0.63, oversampling).second * 1e3, mf = toneAndContact(s, k.key, 1.26, oversampling).second * 1e3,
                         ff = toneAndContact(s, k.key, 5.0, oversampling).second * 1e3;
            o << std::setprecision(2) << ' ' << k.key << ": " << pp << " / " << mf << " / " << ff << " (" << k.pp << " / " << k.mf
              << " / " << k.ff << ");";
            for (const auto& [m, g] : {std::pair{pp, k.pp}, std::pair{mf, k.mf}, std::pair{ff, k.ff}}) error1 += std::pow(std::log(m / g), 2);
        }
        o << std::setprecision(3) << " — RMS log-Fehler " << std::sqrt(error1 / 9.0) << "\n\n";
        // (2), (4)
        o << "Umfang des Tons ppp → ff, dB (Salamander):";
        double error2 = 0.0;
        int n2 = 0;
        for (const auto& [key, sal] : rangeSal)
        {
            const double u = toneAndContact(s, key, 5.0, oversampling).first - toneAndContact(s, key, 0.45, oversampling).first;
            o << std::setprecision(1) << ' ' << key << ": " << u << " (" << sal << ");";
            error2 += (u - sal) * (u - sal);
            ++n2;
        }
        o << " — RMS " << std::sqrt(error2 / n2) << " dB\n\n";
        // (2) HS-2 a: measured the same way on both sides (`measureChannel`) — whole signal 0.3 s and sum of the
        // partials, against the measurement `LUMIVIZ_HS2_SAL_RANGE` on *Salamander* (file `<…>.md.txt`: key, whole,
        // partials, partial 1)
        if (const QString salFile = qEnvironmentVariable("LUMIVIZ_HS1_SAL_PARTIALS"); !salFile.isEmpty())
        {
            std::map<int, std::pair<double, double>> sal;
            std::ifstream f(salFile.toStdString());
            REQUIRE(f.good());
            std::string row;
            while (std::getline(f, row))
            {
                if (row.empty() || row[0] == '#') continue;
                std::istringstream z(row);
                int key = 0;
                double whole = 0.0, parts = 0.0;
                z >> key >> whole >> parts;
                sal[key] = {whole, parts};
            }
            REQUIRE(sal.size() >= 20);
            double fWhole = 0.0, fParts = 0.0, fPartsHigh = 0.0;
            int nWhole = 0, nParts = 0, nPartsHigh = 0;
            o << "Umfang gleich gemessen, ganz 0,3 s / Teiltoene, dB (Salamander):";
            for (const auto& [key, target] : sal)
            {
                const auto soft = wholeAndPartials(s, key, 0.45, oversampling);
                const auto loudness = wholeAndPartials(s, key, 5.0, oversampling);
                const double uWhole = loudness.first - soft.first, uParts = loudness.second - soft.second;
                o << std::setprecision(1) << ' ' << key << ": " << uWhole << " (" << target.first << ") / " << uParts << " ("
                  << target.second << ");";
                if (soft.first > -299.0 && loudness.first > -299.0)
                {
                    fWhole += (uWhole - target.first) * (uWhole - target.first);
                    ++nWhole;
                }
                if (soft.second > -299.0 && loudness.second > -299.0 && target.second > -100.0 && target.second < 200.0)
                {
                    fParts += (uParts - target.second) * (uParts - target.second);
                    ++nParts;
                    if (key >= 87)
                    {
                        fPartsHigh += (uParts - target.second) * (uParts - target.second);
                        ++nPartsHigh;
                    }
                }
            }
            o << " — RMS ganz " << std::sqrt(fWhole / std::max(1, nWhole)) << " dB (" << nWhole << "), Teiltoene "
              << std::sqrt(fParts / std::max(1, nParts)) << " dB (" << nParts << "), Teiltoene ab 87 "
              << std::sqrt(fPartsHigh / std::max(1, nPartsHigh)) << " dB (" << nPartsHigh << ")\n\n";
        }
        // (3)
        const auto brightness = [&](int key) {
            std::array<std::vector<double>, 7> reason, rel;
            for (int velocityLevel = -30; velocityLevel <= 0; velocityLevel += 2)
            {
                hammer::HammerStrike a;
                a.key = key;
                a.hz = hz(key);
                a.velocityLevel = velocityLevel;
                a.hold = kRate;
                a.rate = kRate;
                a.oversampling = oversampling;
                std::vector<float> mono;
                hammer::computeHammerTone(s, a, mono, kRate);
                const std::vector<double> d(mono.begin(), mono.end());
                const lumi::measure::ChannelMeasurement m = lumi::measure::measureChannel(d, kRate, hz(key), lumi::core_models::fft(), false);
                const lumi::measure::PartialBrief* t1 = m.detected ? m.partial(1) : nullptr;
                if (t1 == nullptr) continue;
                // HS4-1 a: `LUMIVIZ_HS1_BRIGHT_SUM=1` measures per dB of the sum of partials 1 … 8 instead of per dB of
                // partial 1
                double x = t1->startDb;
                if (qEnvironmentVariableIsSet("LUMIVIZ_HS1_BRIGHT_SUM"))
                {
                    double sum = 0.0;
                    for (const lumi::measure::PartialBrief& t : m.partials)
                        if (t.k >= 1 && t.k <= 8) sum += std::pow(10.0, t.startDb / 10.0);
                    x = 10.0 * std::log10(sum);
                }
                for (int n = 2; n <= 8; ++n)
                    if (const lumi::measure::PartialBrief* tn = m.partial(n); tn != nullptr)
                    {
                        reason[static_cast<std::size_t>(n - 2)].push_back(x);
                        rel[static_cast<std::size_t>(n - 2)].push_back(tn->startDb - t1->startDb);
                    }
            }
            std::array<double, 7> w{};
            for (std::size_t j = 0; j < 7; ++j)
                w[j] = reason[j].size() >= 6 ? lumi::measure::detail::StraightLines(reason[j], rel[j]).fitOver(0, reason[j].size()).slope
                                            : std::nan("");
            return w;
        };
        for (const auto& [key, sal] : {std::pair{60, salC4}, std::pair{84, salC6}})
        {
            const std::array<double, 7> w = brightness(key);
            o << "Helligkeit je Staerke n = 2 … 8 an " << key << ":" << std::setprecision(2);
            double f = 0.0;
            for (std::size_t j = 0; j < 7; ++j)
            {
                o << ' ' << w[j] << " (" << sal[j] << ")";
                f += std::pow(w[j] - sal[j], 2);
            }
            o << " — RMS " << std::sqrt(f / 7.0) << "\n\n";
        }
        // (3) over the whole key range (HS-2): RMS per range over all measured partials
        if (!qEnvironmentVariableIsSet("LUMIVIZ_HS1_WITHOUT_RANGE_BRIGHT"))
        {
            struct Area
            {
                const char* name;
                int from, to;
                double f = 0.0;
                int n = 0;
            };
            std::array<Area, 3> areas{{{"Bass 21–45", 21, 45}, {"Mitte 48–69", 48, 69}, {"Diskant 72–105", 72, 105}}};
            o << "Helligkeit ueber den Umfang, Modell − Salamander je Taste (Mittel n = 2 … 8):" << std::setprecision(2);
            for (const auto& [key, sal] : brightSal)
            {
                const std::array<double, 7> w = brightness(key);
                double sum = 0.0;
                int number = 0;
                for (std::size_t j = 0; j < 7; ++j)
                    if (sal[j] != 0.0 && std::isfinite(w[j]))
                    {
                        const double d = w[j] - sal[j];
                        sum += d;
                        ++number;
                        for (Area& b : areas)
                            if (key >= b.from && key <= b.to)
                            {
                                b.f += d * d;
                                ++b.n;
                            }
                    }
                if (number > 0) o << ' ' << key << ": " << sum / number << ';';
            }
            o << " — RMS";
            for (const Area& b : areas) o << ' ' << b.name << ' ' << (b.n > 0 ? std::sqrt(b.f / b.n) : std::nan("")) << " (" << b.n << ')';
            o << "\n\n";
        }
        // (5)
        o << "Auslenkung je Durchmesser / Chabassier Tab. IV:";
        for (const Adr& z : chabassier)
        {
            hammer::HammerStrike a;
            a.key = z.key;
            a.hz = hz(z.key);
            a.velocityLevel = static_cast<int>(std::lround(20.0 * std::log10(z.tempo / hammer::kHammerTempoMax)));
            a.tempoFactor = z.tempo / hammer::hammerTempo(a.velocityLevel);
            a.hold = kRate;
            a.rate = kRate;
            a.oversampling = oversampling;
            hammer::HammerMeasurement m;
            std::vector<float> mono;
            hammer::computeHammerTone(s, a, mono, kRate / 10, &m);
            o << std::setprecision(2) << ' ' << z.key << '@' << z.tempo << ": " << m.displacementPeakM / (z.dMm * 1e-3) / z.adr << ';';
        }
        o << "\n";
    }
    std::ofstream out(file.toStdString(), std::ios::binary);
    REQUIRE(out.good());
    out << o.str();
    MESSAGE("Sets to " << file.toStdString());
}

namespace
{

/// Slope of the least-squares line y(x).
double slope(const std::vector<double>& x, const std::vector<double>& y)
{
    const auto n = static_cast<double>(x.size());
    if (x.size() < 3) return std::nan("");
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        sx += x[i];
        sy += y[i];
        sxx += x[i] * x[i];
        sxy += x[i] * y[i];
    }
    return (n * sxy - sx * sy) / (n * sxx - sx * sx);
}

/// Magnitude of the force pulse at `f` Hz (Fourier sum over the fine step), dB.
double pulseDb(const std::vector<double>& force, double dtFine, double f)
{
    double re = 0.0, im = 0.0;
    for (std::size_t i = 0; i < force.size(); ++i)
    {
        const double phase = 2.0 * std::numbers::pi * f * static_cast<double>(i) * dtFine;
        re += force[i] * std::cos(phase);
        im -= force[i] * std::sin(phase);
    }
    return 20.0 * std::log10(std::hypot(re, im) * dtFine + 1e-300);
}

}  // namespace

TEST_CASE("Loop soft strike HS-2 diagnosis (LUMIVIZ_HS2_MEASUREMENT) — brightness per strength at the tone and at the force pulse")
{
    const QString file = qEnvironmentVariable("LUMIVIZ_HS2_MEASUREMENT");
    if (file.isEmpty())
    {
        MESSAGE("LUMIVIZ_HS2_MEASUREMENT=<datei.md> splits the brightness per strength at C4/C6 (tone and force pulse per velocity level)");
        return;
    }
    // Finding S186 §5: with the sourced eps the hammer at C6 does not become brighter with the strength. Here per
    // velocity level: velocity, contact time, largest force, fundamental in the tone, partials 2 … 8 against the
    // fundamental in the tone and in the force pulse alone (without a string: shows whether the hammer itself does not
    // become brighter). Slopes over all velocity levels (-30 … 0, as in HS-1) and over the playable range -21 … 0 (0.45
    // … 5 m/s, DY2 a).
    const double epsN = 0.000088;
    struct Case
    {
        std::string name;
        std::function<void(hammer::HammerString&)> set;
    };
    const std::vector<Case> cases{
        {"vor HS-3 (eps mit Minus)", [](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.9894 - 8.8e-5 * (p.note - 20) * (p.note - 20);
             for (auto& p : s.hammerStiffness.points) p.value = 183.0 * std::exp(0.045 * (p.note - 20));
         }},
        {"S2 (Kartofelev & Stulov 2014)", [epsN](hammer::HammerString& s) {
             for (auto& p : s.hammerHysteresis.points) p.value = 0.9894 + epsN * (p.note - 20);
             for (auto& p : s.hammerStiffness.points)
             {
                 const int n = p.note - 20;
                 p.value = 15500.0 * std::exp(0.059 * n) * (1.0 - (0.9894 + epsN * n));
             }
         }},
    };
    std::vector<int> fine{32};
    if (qEnvironmentVariableIsSet("LUMIVIZ_HS2_FINE")) fine = {qEnvironmentVariableIntValue("LUMIVIZ_HS2_FINE")};
    std::ostringstream o;
    o << std::fixed;
    for (const Case& testCase : cases)
        for (const int oversampling : fine)
            for (const int key : {60, 84})
            {
                hammer::HammerString s = hammer::defaultHammerString();
                testCase.set(s);
                o << "\n## " << testCase.name << " — Taste " << key << ", Kontakt " << oversampling << "-fach\n\n";
                o << "| Stufe | m/s | Kontakt ms | Kraft N | Grund dB | Ton n=2 … 8 gegen Grund, dB | Puls Grund dB | Puls n=2 … 8 gegen Grund, dB |\n";
                o << "|---|---|---|---|---|---|---|---|\n";
                std::array<std::vector<double>, 7> xT, yT, xTs, yTs, xP, yP, xPs, yPs;
                std::vector<double> steps, fundamentalT;
                for (int velocityLevel = -30; velocityLevel <= 0; velocityLevel += 2)
                {
                    hammer::HammerStrike a;
                    a.key = key;
                    a.hz = hz(key);
                    a.velocityLevel = velocityLevel;
                    a.hold = kRate;
                    a.rate = kRate;
                    a.oversampling = oversampling;
                    hammer::HammerMeasurement m;
                    m.withForceContour = true;
                    std::vector<float> mono;
                    hammer::computeHammerTone(s, a, mono, kRate, &m);
                    const std::vector<double> d(mono.begin(), mono.end());
                    const lumi::measure::ChannelMeasurement km = lumi::measure::measureChannel(d, kRate, hz(key), lumi::core_models::fft(), false);
                    const lumi::measure::PartialBrief* t1 = km.detected ? km.partial(1) : nullptr;
                    const double dtFine = 1.0 / (static_cast<double>(kRate) * oversampling);
                    const double p1 = pulseDb(m.forceN, dtFine, hz(key));
                    o << "| " << velocityLevel << " | " << std::setprecision(2) << hammer::hammerTempo(velocityLevel) << " | " << m.contactS * 1e3
                      << " | " << std::setprecision(1) << m.forcePeakN << " | " << (t1 ? t1->startDb : std::nan("")) << " |";
                    for (int n = 2; n <= 8; ++n)
                    {
                        const lumi::measure::PartialBrief* tn = t1 ? km.partial(n) : nullptr;
                        if (tn != nullptr)
                        {
                            const double r = tn->startDb - t1->startDb;
                            o << ' ' << r;
                            xT[n - 2].push_back(t1->startDb);
                            yT[n - 2].push_back(r);
                            if (velocityLevel >= -21)
                            {
                                xTs[n - 2].push_back(t1->startDb);
                                yTs[n - 2].push_back(r);
                            }
                        }
                        else
                            o << " –";
                    }
                    o << " | " << p1 << " |";
                    for (int n = 2; n <= 8; ++n)
                    {
                        const double r = pulseDb(m.forceN, dtFine, n * hz(key)) - p1;
                        o << ' ' << r;
                        xP[n - 2].push_back(p1);
                        yP[n - 2].push_back(r);
                        if (velocityLevel >= -21)
                        {
                            xPs[n - 2].push_back(p1);
                            yPs[n - 2].push_back(r);
                        }
                    }
                    o << " |\n";
                    if (t1 != nullptr)
                    {
                        steps.push_back(velocityLevel);
                        fundamentalT.push_back(t1->startDb);
                    }
                }
                const auto series = [&](const char* name, const std::array<std::vector<double>, 7>& x,
                                       const std::array<std::vector<double>, 7>& y) {
                    o << name << ":" << std::setprecision(2);
                    for (std::size_t j = 0; j < 7; ++j) o << ' ' << slope(x[j], y[j]);
                    o << "\n\n";
                };
                o << "\nGrund am Ton je dB Stufe: " << std::setprecision(2) << slope(steps, fundamentalT) << "\n\n";
                series("Steigung Ton, alle Stufen (wie HS-1)", xT, yT);
                series("Steigung Ton, -21 … 0", xTs, yTs);
                series("Steigung Puls, alle Stufen", xP, yP);
                series("Steigung Puls, -21 … 0", xPs, yPs);
            }
    // Compute time of the contact: a tone of 1 s with S2, 8 against 32 times, five times each, the smallest (only the ratio
    // counts — the compute time against real time is suspended until the cooling is replaced)
    {
        hammer::HammerString s = hammer::defaultHammerString();
        cases[1].set(s);
        o << "\n## Rechenzeit 1 s Ton, S2, kleinstes von fuenf\n\n| Taste | Stufe | 8-fach ms | 32-fach ms | Verhaeltnis |\n|---|---|---|---|---|\n";
        for (const int key : {21, 48, 84, 108})
            for (const int velocityLevel : {-21, 0})
            {
                double ms[2] = {1e300, 1e300};
                for (int i = 0; i < 2; ++i)
                    for (int repetition = 0; repetition < 5; ++repetition)
                    {
                        hammer::HammerStrike a;
                        a.key = key;
                        a.hz = hz(key);
                        a.velocityLevel = velocityLevel;
                        a.hold = kRate;
                        a.rate = kRate;
                        a.oversampling = i == 0 ? 8 : 32;
                        std::vector<float> mono;
                        const auto t0 = std::chrono::steady_clock::now();
                        hammer::computeHammerTone(s, a, mono, kRate);
                        ms[i] = std::min(ms[i], std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                    }
                o << "| " << key << " | " << velocityLevel << " | " << std::setprecision(1) << ms[0] << " | " << ms[1] << " | "
                  << std::setprecision(2) << ms[1] / ms[0] << " |\n";
            }
    }
    std::ofstream out(file.toStdString(), std::ios::binary);
    REQUIRE(out.good());
    out << o.str();
    MESSAGE("Diagnosis to " << file.toStdString());
}
