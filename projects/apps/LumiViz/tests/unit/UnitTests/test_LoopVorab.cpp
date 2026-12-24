/**
 * @file test_LoopVorab.cpp
 * @brief Loop: frueher spielen, waehrend Toene rechnen (S253, Spielweisen_Konzept.md §4.2 — LS1 a, LS1-1 a, LS2 a, LS2-1 a)
 *
 * - `Tonstand`: der Anteil eines Tons und der Abbruch seines Auftrags am rechnenden Thread;
 * - `Tonauftrag`: die Folge nach dem ersten Einsatz, die Schaetzung waehrend des Rechnens (Anteil nach Rechenzeit, Ende je
 *   Name, Restzeit), die Klaenge, die schon fertig sind;
 * - `Klangerzeuger`: haelt an der Grenze des Programms an (still, die Stelle steht) und laeuft mit einem neuen Programm
 *   weiter.
 *
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung.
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

bool schreibe(const QString& pfad)
{
    QFile datei(pfad);
    return datei.open(QIODevice::WriteOnly) && datei.write(QByteArray(16, 'x')) == 16;
}

std::vector<float> stille(int rate)
{
    return std::vector<float>(static_cast<std::size_t>(2 * rate / 10), 0.25f);
}

}  // namespace

TEST_SUITE("Loop Vorab")
{
    TEST_CASE("Loop Vorab LS1 a: Tonstand am Thread")
    {
        // ohne Stand: ins Leere, nie abgebrochen
        reportToneShare(0.5);
        CHECK_FALSE(toneCancelled());

        std::atomic<bool> abbruch{false};
        ToneState stand;
        stand.cancel = &abbruch;
        {
            const ToneStateOnThread am(&stand);
            reportToneShare(0.4);
            CHECK(stand.share.load() == doctest::Approx(0.4));
            reportToneShare(1.7);
            CHECK(stand.share.load() == doctest::Approx(1.0));  // geklemmt
            CHECK_FALSE(toneCancelled());
            abbruch = true;
            CHECK(toneCancelled());
            // ein anderer Thread hat seinen eigenen Stand (keinen)
            bool drueben = true;
            std::thread([&] { drueben = toneCancelled(); }).join();
            CHECK_FALSE(drueben);
        }
        CHECK_FALSE(toneCancelled());  // abgehaengt
    }

    TEST_CASE("Loop Vorab LS2 a: Folge nach dem ersten Einsatz")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        QStringList namen;
        for (int i = 0; i < 5; ++i)
        {
            namen << QDir(ordner.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(schreibe(namen.back()));
        }
        namen << namen[3];  // doppelt: der kleinere Rang gilt
        std::mutex sperre;
        QStringList reihe;
        const Decoder dekodierer = [&](const QString& datei, int rate, double) {
            const std::lock_guard<std::mutex> halt(sperre);
            reihe << QFileInfo(datei).fileName();
            return stille(rate);
        };
        toneCache().clear();
        ToneJob auftrag(namen, kRate, dekodierer);
        auftrag.setSequence({4.0, 3.0, 2.0, 5.0, 0.0, 1.0});
        auftrag.computeHere();
        CHECK(reihe == QStringList{QStringLiteral("k4.wav"), QStringLiteral("k3.wav"), QStringLiteral("k2.wav"),
                                   QStringLiteral("k1.wav"), QStringLiteral("k0.wav")});
        // ohne Folge: die Reihenfolge der Namen
        toneCache().clear();
        reihe.clear();
        ToneJob ohne(namen, kRate, dekodierer);
        ohne.computeHere();
        CHECK(reihe.front() == QStringLiteral("k0.wav"));
        CHECK(reihe.back() == QStringLiteral("k4.wav"));
        toneCache().clear();
    }

    TEST_CASE("Loop Vorab LS1-1 a: Schaetzung waehrend des Rechnens")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        QStringList namen;
        for (int i = 0; i < 4; ++i)
        {
            namen << QDir(ordner.path()).filePath(QStringLiteral("k%1.wav").arg(i));
            REQUIRE(schreibe(namen.back()));
        }
        std::atomic<int> zaehler{0};
        std::atomic<bool> frei{false};
        std::atomic<bool> drin{false};
        const Decoder dekodierer = [&](const QString&, int rate, double) {
            if (zaehler++ == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(60));  // der erste: 60 ms
            else
            {
                drin = true;
                while (!frei) std::this_thread::yield();  // der zweite haelt
            }
            return stille(rate);
        };
        toneCache().clear();
        ToneJob auftrag(namen, kRate, dekodierer);
        {
            const ToneJob::Estimate vorher = auftrag.estimate();
            CHECK(vorher.share == doctest::Approx(0.0));
            CHECK_FALSE(vorher.restS.has_value());  // nichts zu schaetzen
            REQUIRE(vorher.endS.size() == 4);
            for (const auto& e : vorher.endS) CHECK_FALSE(e.has_value());
        }
        auftrag.start(1);
        while (!drin) std::this_thread::yield();
        {
            // der erste ist fertig (60 ms), der zweite rechnet, zwei warten — je wie der fertige derselben Art
            const ToneJob::Estimate s = auftrag.estimate();
            REQUIRE(s.endS.size() == 4);
            REQUIRE(s.endS[0].has_value());
            CHECK(*s.endS[0] == doctest::Approx(0.0));
            REQUIRE(s.endS[1].has_value());
            REQUIRE(s.endS[2].has_value());
            REQUIRE(s.endS[3].has_value());
            CHECK(*s.endS[2] > *s.endS[1]);  // ein Thread: nacheinander
            CHECK(*s.endS[3] > *s.endS[2]);
            CHECK(*s.endS[3] - *s.endS[2] == doctest::Approx(*s.endS[2] - *s.endS[1]).epsilon(1e-9));
            REQUIRE(s.restS.has_value());
            CHECK(*s.restS == doctest::Approx(*s.endS[3]));
            CHECK(s.share > 0.15);
            CHECK(s.share < 0.6);
            const Sounds bisher = auftrag.soundsSoFar();
            REQUIRE(bisher.size() == 4);
            CHECK(bisher[0] != nullptr);
            CHECK(bisher[1] == nullptr);
            CHECK(bisher[3] == nullptr);
        }
        {
            // S304: der zweite rechnet laengst ueber den Mittelwert — er ist trotzdem nicht fertig (0 s hiesse „da“)
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            const ToneJob::Estimate s = auftrag.estimate();
            REQUIRE(s.endS[1].has_value());
            CHECK(*s.endS[1] > 0.1);
            CHECK(auftrag.soundsSoFar()[1] == nullptr);
        }
        frei = true;
        auftrag.wait();
        const ToneJob::Estimate nachher = auftrag.estimate();
        CHECK(nachher.share == doctest::Approx(1.0));
        REQUIRE(nachher.restS.has_value());
        CHECK(*nachher.restS == doctest::Approx(0.0));
        for (const auto& e : nachher.endS) CHECK(e.value_or(-1.0) == doctest::Approx(0.0));
        for (const auto& k : auftrag.soundsSoFar()) CHECK(k != nullptr);
        toneCache().clear();
    }

    TEST_CASE("Loop Vorab LS2 a: der Klangerzeuger haelt an der Grenze an")
    {
        auto klang = std::make_shared<Sound>();
        klang->data.assign(2 * 2000, 0.5f);
        auto klaenge = std::make_shared<const Sounds>(Sounds{klang});
        Procedure ablauf;
        ablauf.rate = kRate;
        ablauf.stepFrames = 100.0;
        ablauf.passFrames = 1000;
        ablauf.soundNames = {QStringLiteral("probe")};
        Voice stimme;
        stimme.sound = 0;
        Strike schlag;
        schlag.frame = 0;
        schlag.left = schlag.right = 1.0f;
        stimme.strikes = {schlag};
        ablauf.voices = {stimme};

        const auto mit = [&](std::int64_t bereitBis) {
            auto p = std::make_shared<Program>();
            p->procedure = ablauf;
            p->sounds = klaenge;
            p->readyUntil = bereitBis;
            return std::shared_ptr<const Program>(std::move(p));
        };
        SoundGenerator erzeuger;
        erzeuger.setProgram(mit(100));
        std::vector<float> aus(2 * 256, -1.0f);
        erzeuger.render(aus.data(), 256);
        CHECK(aus[0] != 0.0f);
        CHECK(aus[2 * 99] != 0.0f);
        CHECK(aus[2 * 100] == 0.0f);  // ab der Grenze still
        CHECK(aus[2 * 255 + 1] == 0.0f);
        CHECK(erzeuger.position() == 100);  // die Stelle steht an der Grenze

        std::fill(aus.begin(), aus.end(), -1.0f);
        erzeuger.render(aus.data(), 256);
        for (const float w : aus) CHECK(w == 0.0f);
        CHECK(erzeuger.position() == 100);

        // ein neues Programm mit spaeterer Grenze: es geht dort weiter, wo es stand
        erzeuger.setProgram(mit(std::numeric_limits<std::int64_t>::max()));
        erzeuger.render(aus.data(), 256);
        CHECK(aus[0] == doctest::Approx(0.5f));  // der Klang an Frame 100
        CHECK(erzeuger.position() == 356);
    }
}
