/**
 * @file test_LoopAhead.cpp
 * @brief Loop: playing earlier while tones are being computed (S253, Spielweisen_Konzept.md §4.2 — LS1 a, LS1-1 a, LS2
 *        a, LS2-1 a)
 *
 * - `ToneState`: the share of a tone and the cancelling of its job on the computing thread;
 * - `ToneJob`: the order by first onset, the estimate during computing (share by compute time, end per
 *   name, remaining time), the sounds that are already done;
 * - `SoundGenerator`: stops at the limit of the program (silent, the position stays put) and continues with a new
 *   program.
 *
 * Without audio, without engine, without a Qt application.
 */

#include <doctest.h>

#include "loop/SoundGenerator.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"
#include "loop/ToneState.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

bool write(const QString& filePath)
{
    QFile file(filePath);
    return file.open(QIODevice::WriteOnly) && file.write(QByteArray(16, 'x')) == 16;
}

std::vector<float> silence(int rate)
{
    return std::vector<float>(static_cast<std::size_t>(2 * rate / 10), 0.25f);
}

}  // namespace

TEST_SUITE("Loop ahead")
{
    TEST_CASE("Loop ahead LS1 a: tone state on the thread")
    {
        // without a state: into the void, never cancelled
        reportToneShare(0.5);
        CHECK_FALSE(toneCancelled());

        std::atomic<bool> cancel{false};
        ToneState status;
        status.cancel = &cancel;
        {
            const ToneStateOnThread at(&status);
            reportToneShare(0.4);
            CHECK(status.share.load() == doctest::Approx(0.4));
            reportToneShare(1.7);
            CHECK(status.share.load() == doctest::Approx(1.0));  // clamped
            CHECK_FALSE(toneCancelled());
            cancel = true;
            CHECK(toneCancelled());
            // another thread has its own state (none)
            bool onOtherThread = true;
            std::thread([&] { onOtherThread = toneCancelled(); }).join();
            CHECK_FALSE(onOtherThread);
        }
        CHECK_FALSE(toneCancelled());  // detached
    }

    TEST_CASE("Loop ahead LS2 a: sequence by the first onset")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QStringList names;
        for (int i = 0; i < 5; ++i)
        {
            names << QDir(folder.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(write(names.back()));
        }
        names << names[3];  // duplicate: the smaller rank applies
        std::mutex lock;
        QStringList series;
        const Decoder decoder = [&](const QString& file, int rate, double) {
            const std::lock_guard<std::mutex> support(lock);
            series << QFileInfo(file).fileName();
            return silence(rate);
        };
        toneCache().clear();
        ToneJob job(names, kRate, decoder);
        job.setSequence({4.0, 3.0, 2.0, 5.0, 0.0, 1.0});
        job.computeHere();
        CHECK(series == QStringList{QStringLiteral("k4.wav"), QStringLiteral("k3.wav"), QStringLiteral("k2.wav"),
                                   QStringLiteral("k1.wav"), QStringLiteral("k0.wav")});
        // without a sequence: the order of the names
        toneCache().clear();
        series.clear();
        ToneJob without(names, kRate, decoder);
        without.computeHere();
        CHECK(series.front() == QStringLiteral("k0.wav"));
        CHECK(series.back() == QStringLiteral("k4.wav"));
        toneCache().clear();
    }

    TEST_CASE("Loop ahead LS1-1 a: estimate during computing")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QStringList names;
        for (int i = 0; i < 4; ++i)
        {
            names << QDir(folder.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(write(names.back()));
        }
        std::atomic<int> counter{0};
        std::atomic<bool> free{false};
        std::atomic<bool> inside{false};
        const Decoder decoder = [&](const QString&, int rate, double) {
            if (counter++ == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(60));  // the first one: 60 ms
            else
            {
                inside = true;
                while (!free) std::this_thread::yield();  // the second one holds
            }
            return silence(rate);
        };
        toneCache().clear();
        ToneJob job(names, kRate, decoder);
        {
            const ToneJob::Estimate previous = job.estimate();
            CHECK(previous.share == doctest::Approx(0.0));
            CHECK_FALSE(previous.restS.has_value());  // nothing to estimate
            REQUIRE(previous.endS.size() == 4);
            for (const auto& e : previous.endS) CHECK_FALSE(e.has_value());
        }
        job.start(1);
        while (!inside) std::this_thread::yield();
        {
            // the first is done (60 ms), the second is computing, two are waiting — each like the finished one of the
            // same kind
            const ToneJob::Estimate s = job.estimate();
            REQUIRE(s.endS.size() == 4);
            REQUIRE(s.endS[0].has_value());
            CHECK(*s.endS[0] == doctest::Approx(0.0));
            REQUIRE(s.endS[1].has_value());
            REQUIRE(s.endS[2].has_value());
            REQUIRE(s.endS[3].has_value());
            CHECK(*s.endS[2] > *s.endS[1]);  // one thread: one after the other
            CHECK(*s.endS[3] > *s.endS[2]);
            CHECK(*s.endS[3] - *s.endS[2] == doctest::Approx(*s.endS[2] - *s.endS[1]).epsilon(1e-9));
            REQUIRE(s.restS.has_value());
            CHECK(*s.restS == doctest::Approx(*s.endS[3]));
            CHECK(s.share > 0.15);
            CHECK(s.share < 0.6);
            const Sounds soFar = job.soundsSoFar();
            REQUIRE(soFar.size() == 4);
            CHECK(soFar[0] != nullptr);
            CHECK(soFar[1] == nullptr);
            CHECK(soFar[3] == nullptr);
        }
        {
            // S304: the second has long been computing beyond the mean — it is not done nevertheless (0 s would mean
            // "there")
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            const ToneJob::Estimate s = job.estimate();
            REQUIRE(s.endS[1].has_value());
            CHECK(*s.endS[1] > 0.1);
            CHECK(job.soundsSoFar()[1] == nullptr);
        }
        free = true;
        job.wait();
        const ToneJob::Estimate after = job.estimate();
        CHECK(after.share == doctest::Approx(1.0));
        REQUIRE(after.restS.has_value());
        CHECK(*after.restS == doctest::Approx(0.0));
        for (const auto& e : after.endS) CHECK(e.value_or(-1.0) == doctest::Approx(0.0));
        for (const auto& k : job.soundsSoFar()) CHECK(k != nullptr);
        toneCache().clear();
    }

    TEST_CASE("Loop ahead LS2 a: the sound generator stops at the limit")
    {
        auto sound = std::make_shared<Sound>();
        sound->data.assign(2 * 2000, 0.5f);
        auto sounds = std::make_shared<const Sounds>(Sounds{sound});
        Procedure procedure;
        procedure.rate = kRate;
        procedure.stepFrames = 100.0;
        procedure.passFrames = 1000;
        procedure.soundNames = {QStringLiteral("probe")};
        Voice voice;
        voice.sound = 0;
        Strike strike;
        strike.frame = 0;
        strike.left = strike.right = 1.0f;
        voice.strikes = {strike};
        procedure.voices = {voice};

        const auto with = [&](std::int64_t readyUntil) {
            auto p = std::make_shared<Program>();
            p->procedure = procedure;
            p->sounds = sounds;
            p->readyUntil = readyUntil;
            return std::shared_ptr<const Program>(std::move(p));
        };
        SoundGenerator generator;
        generator.setProgram(with(100));
        std::vector<float> out(2 * 256, -1.0f);
        generator.render(out.data(), 256);
        CHECK(out[0] != 0.0f);
        CHECK(out[2 * 99] != 0.0f);
        CHECK(out[2 * 100] == 0.0f);  // silent from the limit on
        CHECK(out[2 * 255 + 1] == 0.0f);
        CHECK(generator.position() == 100);  // the position stays at the limit

        std::fill(out.begin(), out.end(), -1.0f);
        generator.render(out.data(), 256);
        for (const float w : out) CHECK(w == 0.0f);
        CHECK(generator.position() == 100);

        // a new program with a later limit: it continues where it stopped
        generator.setProgram(with(std::numeric_limits<std::int64_t>::max()));
        generator.render(out.data(), 256);
        CHECK(out[0] == doctest::Approx(0.5f));  // the sound at frame 100
        CHECK(generator.position() == 356);
    }
}
