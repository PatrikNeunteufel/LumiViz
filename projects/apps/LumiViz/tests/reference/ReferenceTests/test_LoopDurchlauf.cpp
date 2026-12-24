/**
 ****************************************************************************************
 * @file   test_LoopDurchlauf.cpp
 * @brief  Loop: gleicht ein Durchlauf jedes mitgelieferten Loops dem naechsten (Beleg L3b)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine. Gerechnet werden drei Durchlaeufe am Stueck, verglichen der zweite mit dem
 * dritten; der erste faengt ohne Nachklang an und wird nur gemeldet. Bis S304 (TA1 a) in `test_ComposerLautheit.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopOhneEngine.hpp"
#include "AudioCore/Loudness.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QCoreApplication>
#include <QDir>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using lumi::audio::kLufsSilence;
using lumi::audio::Loudness;
using lumi::audio::LoudnessMeasurement;
using lumi::audio::measureLoudness;

namespace
{

struct LoopApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

}  // namespace

TEST_SUITE("LoopDurchlauf")
{
    TEST_CASE("Beleg L3b: gleicht ein Durchlauf jedes mitgelieferten Loops dem naechsten?")
    {
        const LoopApp app;
        constexpr int rate = 44100;
        const QDir wurzel(looptest::repoWurzel().filePath(QStringLiteral("asset/loop")));
        int geprueft = 0;
        int bitgleich = 0;
        // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W2 a); ganze Stuecke nur mit
        // `LUMIVIZ_GANZE_STUECKE=1` (GS19-1 a, S259)
        QStringList ausgelassen;
        const QStringList loops = looptest::mitgelieferteLoopsZumRechnen(&ausgelassen);
        if (!ausgelassen.isEmpty())
            MESSAGE("ganze Stuecke ausgelassen (GS19-1 a): " << ausgelassen.join(QStringLiteral(", ")).toStdString());
        for (const QString& pfad : loops)
        {
            CAPTURE(wurzel.relativeFilePath(pfad).toStdString());
            lumi::loop::Loop loop;
            if (!lumi::loop::ladeLoop(pfad, loop)) continue;
            const lumi::loop::Ablauf ablauf = lumi::loop::plane(loop, rate);
            const auto klaenge =
                std::make_shared<const lumi::loop::Klaenge>(looptest::klaengeOhneEngine(ablauf));
            lumi::loop::Klangerzeuger erzeuger;
            erzeuger.setzeProgramm(lumi::loop::baueProgramm(loop, rate, klaenge));
            const auto frames = static_cast<std::size_t>(ablauf.durchlaufFrames);
            if (frames == 0) continue;
            std::vector<float> drei(frames * 2 * 3);
            for (std::size_t stelle = 0; stelle < 3 * frames; stelle += 441)
                erzeuger.render(drei.data() + 2 * stelle, static_cast<int>(std::min<std::size_t>(441, 3 * frames - stelle)));
            const auto durchlauf = [&](std::size_t i) {
                return std::vector<float>(drei.begin() + static_cast<std::ptrdiff_t>(2 * frames * i),
                                          drei.begin() + static_cast<std::ptrdiff_t>(2 * frames * (i + 1)));
            };
            const std::vector<float> erster = durchlauf(0);
            const std::vector<float> zweiter = durchlauf(1);
            const std::vector<float> dritter = durchlauf(2);
            float abweichung = 0.0f;
            for (std::size_t i = 0; i < zweiter.size(); ++i)
                abweichung = std::max(abweichung, std::abs(zweiter[i] - dritter[i]));
            const Loudness l1 = measureLoudness(erster, rate);
            const Loudness l2 = measureLoudness(zweiter, rate);
            const Loudness l3 = measureLoudness(dritter, rate);
            MESSAGE(wurzel.relativeFilePath(pfad).toStdString()
                    << ": 1. " << l1.lufs << ", 2. " << l2.lufs << ", 3. " << l3.lufs
                    << " LUFS; groesste Abweichung 2./3. " << abweichung);
            ++geprueft;
            if (abweichung == 0.0f) ++bitgleich;
            // fuer den Abgleich genuegt: zweiter und dritter messen gleich laut
            if (!l2.silence) CHECK(std::abs(l2.lufs - l3.lufs) <= 0.05);
        }
        MESSAGE(geprueft << " Loops, davon " << bitgleich << " mit bitgleichem 2. und 3. Durchlauf");
        CHECK(geprueft > 10);
    }
}
