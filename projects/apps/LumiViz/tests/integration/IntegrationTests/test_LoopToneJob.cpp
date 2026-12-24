/**
 ****************************************************************************************
 * @file   test_LoopTonauftrag.cpp
 * @brief  Loop: die Klaenge im Hintergrund laden (docs/audio/Spielweisen_Konzept.md
 *         §4.5, Stufe 29c; Entscheide H1 a, TV3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster. Der erste Fall laedt dieselben Namen einmal auf dem
 * rufenden Thread und einmal auf mehreren Threads — mit Instrumenten (eines mit
 * einer Sample-Schicht), doppelten Namen, einer Klangdatei, einem fehlenden
 * Instrument und einer fehlenden Datei, in einem Wegwerf-Ordner — und verlangt
 * dieselben Klaenge Bit fuer Bit und denselben Bericht. Der zweite haelt einen
 * Auftrag an, waehrend sein einziger Thread im Dekodierer wartet. Der dritte
 * dekodiert mit der BassEngine die mitgelieferten Samples auf mehreren Threads zugleich
 * und vergleicht mit dem Dekodieren nacheinander (TV3 a: die BASS-Hilfe sagt das
 * nicht ausdruecklich zu); ohne Ausgabegeraet meldet er das und prueft nichts.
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

struct AuftragApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    AuftragApp()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// Ein Sinus von 440 Hz, eine Sekunde, Stereo — was der Dekodierer aus Pappe aus jeder vorhandenen Datei macht.
std::vector<float> sinus(int rate)
{
    std::vector<float> werte;
    for (int i = 0; i < rate; ++i)
    {
        const auto x = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 440.0 * i / rate));
        werte.push_back(x);
        werte.push_back(x);
    }
    return werte;
}

bool schreibe(const QString& pfad, const QByteArray& inhalt)
{
    QFile datei(pfad);
    return datei.open(QIODevice::WriteOnly) && datei.write(inhalt) == inhalt.size();
}

bool gleich(const Sounds& a, const Sounds& b)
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

TEST_SUITE("Loop Tonauftrag")
{
    TEST_CASE("Loop Tonauftrag 29c: im Hintergrund wie auf einem Thread")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QDir d(ordner.path());
        const QString wav = d.filePath(QStringLiteral("klopf.wav"));
        REQUIRE(schreibe(wav, QByteArray(64, 'x')));

        // drei Instrumente: zwei gerechnet, eines aus der Aufnahme
        QStringList pfade;
        for (int i = 0; i < 2; ++i)
        {
            Instrument instrument;
            instrument.title = QStringLiteral("Probe %1").arg(i);
            instrument.loudness = 0.5 + 0.2 * i;
            pfade << d.filePath(QStringLiteral("p%1.lvinst").arg(i));
            REQUIRE(saveInstrument(instrument, pfade.back()));
        }
        Instrument mitSample;
        mitSample.title = QStringLiteral("Mit Sample");
        mitSample.layers[0].oscillation = Oscillation::Sample;
        mitSample.layers[0].sample = wav;
        mitSample.layers[0].rootNote = 69;
        pfade << d.filePath(QStringLiteral("s.lvinst"));
        REQUIRE(saveInstrument(mitSample, pfade.back()));

        QStringList namen;
        for (const QString& pfad : pfade)
            for (const int hoehe : {48, 55, 60, 67, 72})
                namen << toneSound(pfad, hoehe, 300);
        namen << toneSound(pfade[0], 60, 300) << wav << toneSound(pfade[1], 48, 300);  // der erste und der letzte doppelt
        namen << toneSound(d.filePath(QStringLiteral("fehlt.lvinst")), 60, 300) << d.filePath(QStringLiteral("fehlt.wav"));

        std::atomic<int> dekodiert{0};
        const Decoder dekodierer = [&dekodiert](const QString& datei, int rate, double) {
            ++dekodiert;
            return QFileInfo::exists(datei) ? sinus(rate) : std::vector<float>{};
        };

        // --- auf dem rufenden Thread
        toneCache().clear();
        forgetSampleData();
        ToneJob hier(namen, kRate, dekodierer);
        CHECK(hier.total() == namen.size() - 2);  // die zwei doppelten einmal
        hier.computeHere();
        CHECK(hier.done());
        const Sounds vorn = hier.sounds();
        const QStringList berichtVorn = hier.report();
        CHECK(berichtVorn == QStringList{QStringLiteral("Instrument not found: ") + QDir::toNativeSeparators(d.filePath(QStringLiteral("fehlt.lvinst"))),
                                         QStringLiteral("Sound not loaded: ") + QDir::toNativeSeparators(d.filePath(QStringLiteral("fehlt.wav")))});
        CHECK(dekodiert == 3);  // das Sample einmal, die Klangdatei, die fehlende Datei
        REQUIRE(vorn.size() == static_cast<std::size_t>(namen.size()));
        CHECK(vorn[15].get() == vorn[2].get());  // ein doppelter Name: derselbe Klang

        // --- im Hintergrund, ohne Speicher: alles neu gerechnet, auf vier Threads
        toneCache().clear();
        forgetSampleData();
        dekodiert = 0;
        ToneJob hinten(namen, kRate, dekodierer);
        hinten.start(4);
        hinten.wait();
        CHECK(hinten.done());
        CHECK_FALSE(hinten.cancelled());
        CHECK(hinten.doneCount() == hinten.total());
        CHECK(gleich(hinten.sounds(), vorn));
        CHECK(hinten.report() == berichtVorn);
        CHECK(dekodiert == 3);
        CHECK(toneCache().status().stored == static_cast<std::uint64_t>(hinten.total() - 2));  // ohne die zwei fehlenden
        toneCache().clear();
        forgetSampleData();
    }

    TEST_CASE("Loop Tonauftrag 29c: anhalten, waehrend der Thread dekodiert")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        QStringList namen;
        for (int i = 0; i < 5; ++i)
        {
            namen << QDir(ordner.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(schreibe(namen.back(), QByteArray(16 + i, 'x')));
        }
        std::atomic<bool> drin{false};
        std::atomic<bool> frei{false};
        const Decoder dekodierer = [&](const QString&, int rate, double) {
            drin = true;
            while (!frei) std::this_thread::yield();
            return sinus(rate);
        };
        toneCache().clear();
        ToneJob auftrag(namen, kRate, dekodierer);
        auftrag.start(1);
        while (!drin) std::this_thread::yield();
        CHECK(auftrag.doneCount() == 0);
        auftrag.abort();
        frei = true;
        auftrag.wait();
        CHECK(auftrag.cancelled());
        CHECK(auftrag.doneCount() == 1);
        CHECK_FALSE(auftrag.done());
        const Sounds klaenge = auftrag.sounds();
        CHECK(klaenge[0] != nullptr);
        for (std::size_t i = 1; i < klaenge.size(); ++i) CHECK(klaenge[i] == nullptr);

        // der Destruktor haelt an und wartet — auch, wenn niemand `warte` ruft
        {
            frei = false;
            drin = false;
            toneCache().clear();
            ToneJob weg(namen, kRate, dekodierer);
            weg.start(2);
            while (!drin) std::this_thread::yield();
            frei = true;
        }
        toneCache().clear();
    }

    TEST_CASE("Loop Tonauftrag 29c: BASS dekodiert auf mehreren Threads wie nacheinander")
    {
        AuftragApp app;
        BassEngine engine;
        if (!engine.initialize())
        {
            MESSAGE("kein Ausgabegeraet: nichts geprueft (" << engine.getLastError().toStdString() << ")");
            return;
        }
        // die mitgelieferten Samples: viele Dateien, viele Threads zugleich in BASS
        const QDir samples(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/samples")));
        QStringList namen;
        for (const QString& datei : samples.entryList({QStringLiteral("*.wav")}, QDir::Files, QDir::Name))
            namen << samples.filePath(datei);
        REQUIRE(namen.size() >= 8);
        const Decoder dekodierer = [&engine](const QString& datei, int rate, double maxSekunden) {
            return engine.decodeStereo(datei, rate, maxSekunden);
        };
        Sounds nacheinander;
        for (const QString& name : namen)
            nacheinander.push_back(std::make_shared<const Sound>(Sound{engine.decodeStereo(name, kRate, kSoundMaxSeconds)}));

        toneCache().clear();
        ToneJob auftrag(namen, kRate, dekodierer);
        auftrag.start(8);
        auftrag.wait();
        CHECK(auftrag.done());
        CHECK(auftrag.report().isEmpty());
        CHECK(gleich(auftrag.sounds(), nacheinander));
        MESSAGE(namen.size() << " Dateien auf 8 Threads dekodiert");
        toneCache().clear();
    }
}
