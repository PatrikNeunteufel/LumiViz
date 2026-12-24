/**
 ****************************************************************************************
 * @file   test_LoopToneJob.cpp
 * @brief  Loop: loading the sounds in the background (docs/audio/Spielweisen_Konzept.md
 *         §4.5, stage 29c; decisions H1 a, TV3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a window. The first case loads the same names once on the
 * calling thread and once on several threads (with instruments, one of them with
 * a sample layer, duplicate names, a sound file, a missing
 * instrument and a missing file, in a throwaway folder) and requires
 * the same sounds bit for bit and the same report. The second one stops a
 * job while its only thread is waiting in the decoder. The third one
 * decodes the bundled samples with the BassEngine on several threads at once
 * and compares with decoding one after the other (TV3 a: the BASS help does not
 * guarantee that explicitly); without an output device it reports so and checks nothing.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "audio/BassEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Sample.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <atomic>
#include <cmath>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct JobApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    JobApp()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// A sine of 440 Hz, one second, stereo: what the fake decoder makes of every existing file.
std::vector<float> sinus(int rate)
{
    std::vector<float> values;
    for (int i = 0; i < rate; ++i)
    {
        const auto x = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 440.0 * i / rate));
        values.push_back(x);
        values.push_back(x);
    }
    return values;
}

bool write(const QString& filePath, const QByteArray& content)
{
    QFile file(filePath);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

bool same(const Sounds& a, const Sounds& b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if ((a[i] == nullptr) != (b[i] == nullptr)) return false;
        if (a[i] != nullptr && a[i]->data != b[i]->data) return false;
    }
    return true;
}

}  // namespace

TEST_SUITE("Loop tone job")
{
    TEST_CASE("Loop tone job 29c: in the background as on one thread")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QDir d(folder.path());
        const QString wav = d.filePath(QStringLiteral("klopf.wav"));
        REQUIRE(write(wav, QByteArray(64, 'x')));

        // three instruments: two computed, one from the recording
        QStringList paths;
        for (int i = 0; i < 2; ++i)
        {
            Instrument instrument;
            instrument.title = QStringLiteral("Probe %1").arg(i);
            instrument.loudness = 0.5 + 0.2 * i;
            paths << d.filePath(QStringLiteral("p%1.lvinst").arg(i));
            REQUIRE(saveInstrument(instrument, paths.back()));
        }
        Instrument withSample;
        withSample.title = QStringLiteral("Mit Sample");
        withSample.layers[0].oscillation = Oscillation::Sample;
        withSample.layers[0].sample = wav;
        withSample.layers[0].rootNote = 69;
        paths << d.filePath(QStringLiteral("s.lvinst"));
        REQUIRE(saveInstrument(withSample, paths.back()));

        QStringList names;
        for (const QString& filePath : paths)
            for (const int height : {48, 55, 60, 67, 72})
                names << toneSound(filePath, height, 300);
        names << toneSound(paths[0], 60, 300) << wav << toneSound(paths[1], 48, 300);  // the first and the last twice
        names << toneSound(d.filePath(QStringLiteral("fehlt.lvinst")), 60, 300) << d.filePath(QStringLiteral("fehlt.wav"));

        std::atomic<int> decoded{0};
        const Decoder decoder = [&decoded](const QString& file, int rate, double) {
            ++decoded;
            return QFileInfo::exists(file) ? sinus(rate) : std::vector<float>{};
        };

        // --- on the calling thread
        toneCache().clear();
        forgetSampleData();
        ToneJob here(names, kRate, decoder);
        CHECK(here.total() == names.size() - 2);  // the two duplicates once
        here.computeHere();
        CHECK(here.done());
        const Sounds front = here.sounds();
        const QStringList frontReport = here.report();
        CHECK(frontReport == QStringList{QStringLiteral("Instrument not found: ") + QDir::toNativeSeparators(d.filePath(QStringLiteral("fehlt.lvinst"))),
                                         QStringLiteral("Sound not loaded: ") + QDir::toNativeSeparators(d.filePath(QStringLiteral("fehlt.wav")))});
        CHECK(decoded == 3);  // the sample once, the sound file, the missing file
        REQUIRE(front.size() == static_cast<std::size_t>(names.size()));
        CHECK(front[15].get() == front[2].get());  // a duplicate name: the same sound

        // --- in the background, without the cache: everything computed anew, on four threads
        toneCache().clear();
        forgetSampleData();
        decoded = 0;
        ToneJob back(names, kRate, decoder);
        back.start(4);
        back.wait();
        CHECK(back.done());
        CHECK_FALSE(back.cancelled());
        CHECK(back.doneCount() == back.total());
        CHECK(same(back.sounds(), front));
        CHECK(back.report() == frontReport);
        CHECK(decoded == 3);
        CHECK(toneCache().status().stored == static_cast<std::uint64_t>(back.total() - 2));  // without the two missing ones
        toneCache().clear();
        forgetSampleData();
    }

    TEST_CASE("Loop tone job 29c: stop while the thread is decoding")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        QStringList names;
        for (int i = 0; i < 5; ++i)
        {
            names << QDir(folder.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(write(names.back(), QByteArray(16 + i, 'x')));
        }
        std::atomic<bool> inside{false};
        std::atomic<bool> free{false};
        const Decoder decoder = [&](const QString&, int rate, double) {
            inside = true;
            while (!free) std::this_thread::yield();
            return sinus(rate);
        };
        toneCache().clear();
        ToneJob job(names, kRate, decoder);
        job.start(1);
        while (!inside) std::this_thread::yield();
        CHECK(job.doneCount() == 0);
        job.abort();
        free = true;
        job.wait();
        CHECK(job.cancelled());
        CHECK(job.doneCount() == 1);
        CHECK_FALSE(job.done());
        const Sounds sounds = job.sounds();
        CHECK(sounds[0] != nullptr);
        for (std::size_t i = 1; i < sounds.size(); ++i) CHECK(sounds[i] == nullptr);

        // the destructor stops and waits, even if nobody calls `wait`
        {
            free = false;
            inside = false;
            toneCache().clear();
            ToneJob path(names, kRate, decoder);
            path.start(2);
            while (!inside) std::this_thread::yield();
            free = true;
        }
        toneCache().clear();
    }

    TEST_CASE("Loop tone job 29c: BASS decodes on several threads as one after the other")
    {
        JobApp app;
        BassEngine engine;
        if (!engine.initialize())
        {
            MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
            return;
        }
        // the bundled samples: many files, many threads in BASS at once
        const QDir samples(looptest::repoRoot().filePath(QStringLiteral("asset/loop/samples")));
        QStringList names;
        for (const QString& file : samples.entryList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name))
            names << samples.filePath(file);
        REQUIRE(names.size() >= 8);
        const Decoder decoder = [&engine](const QString& file, int rate, double maxSeconds) {
            return engine.decodeStereo(file, rate, maxSeconds);
        };
        Sounds oneAfterAnother;
        for (const QString& name : names)
            oneAfterAnother.push_back(std::make_shared<const Sound>(Sound{engine.decodeStereo(name, kRate, kSoundMaxSeconds)}));

        toneCache().clear();
        ToneJob job(names, kRate, decoder);
        job.start(8);
        job.wait();
        CHECK(job.done());
        CHECK(job.report().isEmpty());
        CHECK(same(job.sounds(), oneAfterAnother));
        MESSAGE(names.size() << " files decoded on 8 threads");
        toneCache().clear();
    }
}
