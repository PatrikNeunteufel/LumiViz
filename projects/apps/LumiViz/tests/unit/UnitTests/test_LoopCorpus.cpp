/**
 ****************************************************************************************
 * @file   test_LoopKorpus.cpp
 * @brief  Saiteninstrumente: der Korpus — das gekoppelte Modell aus Decke, Boden und Luft
 *         nach Christensen/Vistisen; Parlor mit den Werten aus Hess (2013), Tab. 1,
 *         Classical guitar mit Wrights Satz TOP26 (1996, S. 138–140)
 *         (docs/audio/Saiten_Konzept.md; Entscheide Patrik S132: S-K4 a, S-K7 a, S-K8 a;
 *         S133: S-K10 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Der Beleg: das Modell hat seine beiden
 * gekoppelten Spitzen dort, wo Hess sie an der Gitarre gemessen hat (116 und 219 Hz,
 * S. 3) — eingegeben sind nur die entkoppelten Werte (Decke rund 211 Hz, Luft 130 Hz);
 * die Classical guitar hat ihre sieben Spitzen dort, wo Wright sie nennt (Abb. 7.1).
 * `LUMIVIZ_KORPUS_WAV=<Ordner>` legt Hoerproben ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Recording.hpp"  // schreibeWav
#include "loop/Instrument.hpp"
#include "loop/StringSets.hpp"

#include "StringMeasurement.hpp"  // betrag, spitze, db, teilton

#include <QDir>
#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <utility>
#include <vector>

using namespace lumi::loop;
using namespace stringtest;

namespace
{

constexpr int kRate = kStringRate;

/// Der Betrag der Impulsantwort bei `hz` (ueber die ganze Antwort, ohne Fenster).
double responseAt(const std::vector<double>& response, double hz)
{
    double re = 0.0;
    double im = 0.0;
    for (std::size_t n = 0; n < response.size(); ++n)
    {
        const double phase = 2.0 * kPi * hz * static_cast<double>(n) / kRate;
        re += response[n] * std::cos(phase);
        im -= response[n] * std::sin(phase);
    }
    return std::sqrt(re * re + im * im);
}

/// Eine Saite *Extended KS* (oder Waveguide), mit oder ohne Korpus.
template <class F>
Instrument stringWith(F position)
{
    Instrument instrument;
    Layer& s = instrument.layers[0];
    s.oscillation = Oscillation::String;
    s.stringModel = StringModel::ExtendedKs;
    s.attackMs = 1.0;
    s.releaseMs = 200.0;
    position(s);
    return instrument;
}

}  // namespace

TEST_CASE("Loop string body: Parlor — the coupled peaks lie where Hess measured them")
{
    CHECK(bodyImpulseResponse(BodyKind::None, kRate, 100).empty());
    const std::vector<double> response = bodyImpulseResponse(BodyKind::Parlor, kRate, 2 * kRate);
    REQUIRE(response.size() == static_cast<std::size_t>(2 * kRate));
    // die beiden groessten Spitzen zwischen 60 und 400 Hz, in Schritten von 0,5 Hz
    std::vector<double> hz;
    std::vector<double> value;
    for (double f = 60.0; f <= 400.0; f += 0.5)
    {
        hz.push_back(f);
        value.push_back(responseAt(response, f));
    }
    std::vector<std::pair<double, double>> peaks;  // (Betrag, Frequenz)
    for (std::size_t i = 1; i + 1 < value.size(); ++i)
        if (value[i] > value[i - 1] && value[i] >= value[i + 1]) peaks.emplace_back(value[i], hz[i]);
    REQUIRE(peaks.size() >= 2);
    std::sort(peaks.begin(), peaks.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    double low = std::min(peaks[0].second, peaks[1].second);
    double high = std::max(peaks[0].second, peaks[1].second);
    MESSAGE("Parlor: coupled peaks at " << low << " Hz and " << high << " Hz (Hess measured: 116 and 219 Hz)");
    CHECK(low == doctest::Approx(116.0).epsilon(0.05));
    CHECK(high == doctest::Approx(219.0).epsilon(0.05));
    // und die zweite Spitze ist die staerkere (Hess Abb. 1a: rund 86 gegen 79 dB/N)
    const double difference = db(responseAt(response, high) / responseAt(response, low));
    MESSAGE("Parlor: second against first peak " << difference << " dB (read from Hess Fig. 1a: about +7 dB)");
    CHECK(difference > 0.0);
}

TEST_CASE("Loop string body: Classical guitar — the coupled peaks lie where Wright names them for TOP26")
{
    // eine halbe Sekunde reicht: die langsamste Mode (Luft, Q 30 bei 133 Hz) ist nach 72 ms auf 1/e
    const std::vector<double> response = bodyImpulseResponse(BodyKind::Classical, kRate, kRate / 2);
    REQUIRE(response.size() == static_cast<std::size_t>(kRate / 2));
    // der Betrag bei hz nach Goertzel (eine Multiplikation je Abtastwert)
    const auto magnitudeAt = [&](double hz) {
        const double k = 2.0 * std::cos(2.0 * kPi * hz / kRate);
        double s1 = 0.0;
        double s2 = 0.0;
        for (const double x : response)
        {
            const double s = x + k * s1 - s2;
            s2 = s1;
            s1 = s;
        }
        return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - k * s1 * s2));
    };
    // die groesste Spitze im Fenster ±5 % um das Ziel, in Schritten von 0,25 Hz
    const auto peakAround = [&](double target) {
        std::vector<double> hz;
        std::vector<double> value;
        for (double f = 0.95 * target; f <= 1.05 * target; f += 0.25)
        {
            hz.push_back(f);
            value.push_back(magnitudeAt(f));
        }
        std::pair<double, double> best{0.0, 0.0};  // (Betrag, Frequenz)
        for (std::size_t i = 1; i + 1 < value.size(); ++i)
            if (value[i] > value[i - 1] && value[i] >= value[i + 1] && value[i] > best.first) best = {value[i], hz[i]};
        return best;
    };
    // Wright S. 139, Abb. 7.1: „T(1,1)1 112 Hz, T(1,1)2 195 Hz, T(1,1)3 215 Hz, T(1,2) 435 Hz,
    // T(3,1) 505 Hz, T(1,3) 674 Hz, T(5,1) 880 Hz“ — eingegeben sind nur die entkoppelten Werte
    constexpr std::array<double, 7> targets = {112.0, 195.0, 215.0, 435.0, 505.0, 674.0, 880.0};
    std::array<std::pair<double, double>, 7> found{};
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        found[i] = peakAround(targets[i]);
        CAPTURE(targets[i]);
        REQUIRE(found[i].first > 0.0);
        CHECK(found[i].second == doctest::Approx(targets[i]).epsilon(0.05));
    }
    std::ostringstream row;
    for (std::size_t i = 0; i < targets.size(); ++i)
        row << " " << found[i].second << " Hz (" << db(found[i].first / found[1].first) << " dB)";
    MESSAGE("Classical: peaks" << row.str() << " — Wright Fig. 7.1: 112 195 215 435 505 674 880 Hz");
    // die zweite des Tripletts ist die staerkste (Abb. 7.1: rund 85 dB, alle anderen darunter)
    for (std::size_t i = 0; i < targets.size(); ++i)
        if (i != 1) CHECK(found[i].first < found[1].first);
}

TEST_CASE("Loop string body: the file — Body and Body amount")
{
    Instrument with = stringWith([](Layer& s) {
        s.body = BodyKind::Parlor;
        s.bodyAmount = 0.8;
    });
    const QJsonObject json = alsJson(with);
    const QJsonObject layer = json.value(QStringLiteral("layers")).toArray().at(0).toObject();
    CHECK(layer.value(QStringLiteral("body")).toString() == QStringLiteral("parlor"));
    CHECK(layer.value(QStringLiteral("bodyAmount")).toDouble() == 0.8);
    Instrument loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == with);
    // Classical guitar
    Instrument classical = stringWith([](Layer& s) { s.body = BodyKind::Classical; });
    const QJsonObject jsonClassical = alsJson(classical);
    CHECK(jsonClassical.value(QStringLiteral("layers")).toArray().at(0).toObject().value(QStringLiteral("body")).toString() ==
          QStringLiteral("classical"));
    Instrument readClassical;
    REQUIRE(fromJson(jsonClassical, readClassical));
    CHECK(readClassical == classical);
    // ein Korpus, den das Programm nicht kennt: keiner
    QJsonObject foreign = layer;
    foreign[QStringLiteral("body")] = QStringLiteral("dreadnought");
    QJsonObject root = json;
    root[QStringLiteral("layers")] = QJsonArray{foreign};
    REQUIRE(fromJson(root, loaded));
    CHECK(loaded.layers[0].body == BodyKind::None);
}

TEST_CASE("Loop string body: in the tone — it raises what lies around its peaks; Body amount 0 and a pickup leave it out")
{
    // A2 (110 Hz) liegt nah an der ersten Spitze: mit Korpus steigt der Grundton gegen den fuenften Teilton
    const double f0 = toneHz(45);
    const auto ratio = [&](const Instrument& instrument) {
        const Sound tone = renderTone(instrument, 45, 1200.0, kRate);
        return db(partial(tone, f0, 1) / partial(tone, f0, 5));
    };
    const double without = ratio(stringWith([](Layer&) {}));
    const double with = ratio(stringWith([](Layer& s) {
        s.body = BodyKind::Parlor;
        s.bodyAmount = 1.0;
    }));
    MESSAGE("fundamental against partial 5: without body " << without << " dB, with Parlor " << with << " dB");
    CHECK(with > without + 3.0);

    // Body amount 0: die Saite allein, Bit fuer Bit
    const Sound alone = renderTone(stringWith([](Layer&) {}), 45, 600.0, kRate);
    CHECK(renderTone(stringWith([](Layer& s) {
                         s.body = BodyKind::Parlor;
                         s.bodyAmount = 0.0;
                     }),
                     45, 600.0, kRate)
              .data == alone.data);
    // ein magnetischer Tonabnehmer nimmt die Saite selbst ab: der Korpus wirkt nicht
    const auto waveguide = [](BodyKind body) {
        return stringWith([&](Layer& s) {
            s.stringModel = StringModel::Waveguide;
            s.pickupBridge = Pickup{PickupKind::SingleCoil, 41.0};
            s.body = body;
            s.bodyAmount = 1.0;
        });
    };
    CHECK(renderTone(waveguide(BodyKind::Parlor), 45, 600.0, kRate).data ==
          renderTone(waveguide(BodyKind::None), 45, 600.0, kRate).data);
}

TEST_CASE("Loop string body: every tone in the key range stays finite and within bounds")
{
    for (const int height : {kPitchMin, 40, 64, 88, kPitchMax})
        for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
            for (const BodyKind body : {BodyKind::Parlor, BodyKind::Classical})
        {
            CAPTURE(height);
            CAPTURE(static_cast<int>(model));
            CAPTURE(static_cast<int>(body));
            const Instrument instrument = stringWith([&](Layer& s) {
                s.stringModel = model;
                s.body = body;
                s.bodyAmount = 1.0;
            });
            const Sound tone = renderTone(instrument, height, 500.0, 48000);
            bool isFinite = true;
            float largest = 0.0f;
            for (const float x : tone.data)
            {
                if (!std::isfinite(x)) isFinite = false;
                largest = std::max(largest, std::abs(x));
            }
            CHECK(isFinite);
            CHECK(largest <= 0.9f);
            CHECK(largest > 0.0005f);
            CHECK(std::abs(tone.data[tone.data.size() - 2]) < 0.002f);
        }
}

TEST_CASE("Loop string body: listening samples (LUMIVIZ_KORPUS_WAV)")
{
    const QString folder = qEnvironmentVariable("LUMIVIZ_KORPUS_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_KORPUS_WAV=<folder> stores listening samples");
        return;
    }
    REQUIRE(QDir().mkpath(folder));
    const auto probe = [&](const char* name, const Instrument& instrument) {
        std::vector<float> sequence(static_cast<std::size_t>(2 * kRate * 5), 0.0f);
        int nr = 0;
        for (const int height : {40, 45, 52, 57, 64})
        {
            const Sound tone = renderTone(instrument, height, 2000.0, kRate);
            const auto ab = static_cast<std::size_t>(2 * nr * kRate / 2);
            for (std::size_t i = 0; i < tone.data.size() && ab + i < sequence.size(); ++i) sequence[ab + i] += tone.data[i] * 0.5f;
            ++nr;
        }
        REQUIRE(writeWav(QDir(folder).filePath(QString::fromLatin1(name) + QStringLiteral(".wav")), sequence, kRate));
    };
    for (const StringModel model : {StringModel::ExtendedKs, StringModel::Waveguide})
    {
        const bool wg = model == StringModel::Waveguide;
        probe(wg ? "wg_ohne_korpus" : "ks_ohne_korpus", stringWith([&](Layer& s) { s.stringModel = model; }));
        probe(wg ? "wg_parlor" : "ks_parlor", stringWith([&](Layer& s) {
                  s.stringModel = model;
                  s.body = BodyKind::Parlor;
              }));
        probe(wg ? "wg_classical" : "ks_classical", stringWith([&](Layer& s) {
                  s.stringModel = model;
                  s.body = BodyKind::Classical;
              }));
    }
    MESSAGE("6 listening samples in " << folder.toStdString());
}
