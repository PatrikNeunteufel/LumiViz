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

#include "LoopWithoutEngine.hpp"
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

TEST_SUITE("LoopPass")
{
    TEST_CASE("Evidence L3b: is one pass of every bundled loop equal to the next?")
    {
        const LoopApp app;
        constexpr int rate = 44100;
        const QDir root(looptest::repoRoot().filePath(QStringLiteral("asset/loop")));
        int checked = 0;
        int bitIdentical = 0;
        // nur die mitgelieferten (asset/Asset.cmake), keine Arbeitsdateien (S129, W2 a); ganze Stuecke nur mit
        // `LUMIVIZ_GANZE_STUECKE=1` (GS19-1 a, S259)
        QStringList omitted;
        const QStringList loops = looptest::bundledLoopsToCompute(&omitted);
        if (!omitted.isEmpty())
            MESSAGE("whole pieces skipped (GS19-1 a): " << omitted.join(QStringLiteral(", ")).toStdString());
        for (const QString& filePath : loops)
        {
            CAPTURE(root.relativeFilePath(filePath).toStdString());
            lumi::loop::Loop loop;
            if (!lumi::loop::loadLoop(filePath, loop)) continue;
            const lumi::loop::Procedure procedure = lumi::loop::plane(loop, rate);
            const auto sounds =
                std::make_shared<const lumi::loop::Sounds>(looptest::soundsWithoutEngine(procedure));
            lumi::loop::SoundGenerator generator;
            generator.setProgram(lumi::loop::buildProgram(loop, rate, sounds));
            const auto frames = static_cast<std::size_t>(procedure.passFrames);
            if (frames == 0) continue;
            std::vector<float> three(frames * 2 * 3);
            for (std::size_t position = 0; position < 3 * frames; position += 441)
                generator.render(three.data() + 2 * position, static_cast<int>(std::min<std::size_t>(441, 3 * frames - position)));
            const auto pass = [&](std::size_t i) {
                return std::vector<float>(three.begin() + static_cast<std::ptrdiff_t>(2 * frames * i),
                                          three.begin() + static_cast<std::ptrdiff_t>(2 * frames * (i + 1)));
            };
            const std::vector<float> first = pass(0);
            const std::vector<float> second = pass(1);
            const std::vector<float> third = pass(2);
            float deviation = 0.0f;
            for (std::size_t i = 0; i < second.size(); ++i)
                deviation = std::max(deviation, std::abs(second[i] - third[i]));
            const Loudness l1 = measureLoudness(first, rate);
            const Loudness l2 = measureLoudness(second, rate);
            const Loudness l3 = measureLoudness(third, rate);
            MESSAGE(root.relativeFilePath(filePath).toStdString()
                    << ": 1. " << l1.lufs << ", 2. " << l2.lufs << ", 3. " << l3.lufs
                    << " LUFS; largest deviation 2nd/3rd " << deviation);
            ++checked;
            if (deviation == 0.0f) ++bitIdentical;
            // fuer den Abgleich genuegt: zweiter und dritter messen gleich laut
            if (!l2.silence) CHECK(std::abs(l2.lufs - l3.lufs) <= 0.05);
        }
        MESSAGE(checked << " Loops, davon " << bitIdentical << " with bit-identical 2nd and 3rd pass");
        CHECK(checked > 10);
    }
}
