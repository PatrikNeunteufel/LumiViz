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

#include "loop/Klangerzeuger.hpp"
#include "loop/Tonauftrag.hpp"
#include "loop/Tonspeicher.hpp"
#include "loop/Tonstand.hpp"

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
        meldeTonAnteil(0.5);
        CHECK_FALSE(tonAbgebrochen());

        std::atomic<bool> abbruch{false};
        Tonstand stand;
        stand.abbruch = &abbruch;
        {
            const TonstandAmThread am(&stand);
            meldeTonAnteil(0.4);
            CHECK(stand.anteil.load() == doctest::Approx(0.4));
            meldeTonAnteil(1.7);
            CHECK(stand.anteil.load() == doctest::Approx(1.0));  // geklemmt
            CHECK_FALSE(tonAbgebrochen());
            abbruch = true;
            CHECK(tonAbgebrochen());
            // ein anderer Thread hat seinen eigenen Stand (keinen)
            bool drueben = true;
            std::thread([&] { drueben = tonAbgebrochen(); }).join();
            CHECK_FALSE(drueben);
        }
        CHECK_FALSE(tonAbgebrochen());  // abgehaengt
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
        const Dekodierer dekodierer = [&](const QString& datei, int rate, double) {
            const std::lock_guard<std::mutex> halt(sperre);
            reihe << QFileInfo(datei).fileName();
            return stille(rate);
        };
        tonspeicher().leere();
        Tonauftrag auftrag(namen, kRate, dekodierer);
        auftrag.setzeFolge({4.0, 3.0, 2.0, 5.0, 0.0, 1.0});
        auftrag.rechneHier();
        CHECK(reihe == QStringList{QStringLiteral("k4.wav"), QStringLiteral("k3.wav"), QStringLiteral("k2.wav"),
                                   QStringLiteral("k1.wav"), QStringLiteral("k0.wav")});
        // ohne Folge: die Reihenfolge der Namen
        tonspeicher().leere();
        reihe.clear();
        Tonauftrag ohne(namen, kRate, dekodierer);
        ohne.rechneHier();
        CHECK(reihe.front() == QStringLiteral("k0.wav"));
        CHECK(reihe.back() == QStringLiteral("k4.wav"));
        tonspeicher().leere();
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
        const Dekodierer dekodierer = [&](const QString&, int rate, double) {
            if (zaehler++ == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(60));  // der erste: 60 ms
            else
            {
                drin = true;
                while (!frei) std::this_thread::yield();  // der zweite haelt
            }
            return stille(rate);
        };
        tonspeicher().leere();
        Tonauftrag auftrag(namen, kRate, dekodierer);
        {
            const Tonauftrag::Schaetzung vorher = auftrag.schaetze();
            CHECK(vorher.anteil == doctest::Approx(0.0));
            CHECK_FALSE(vorher.restS.has_value());  // nichts zu schaetzen
            REQUIRE(vorher.endeS.size() == 4);
            for (const auto& e : vorher.endeS) CHECK_FALSE(e.has_value());
        }
        auftrag.starte(1);
        while (!drin) std::this_thread::yield();
        {
            // der erste ist fertig (60 ms), der zweite rechnet, zwei warten — je wie der fertige derselben Art
            const Tonauftrag::Schaetzung s = auftrag.schaetze();
            REQUIRE(s.endeS.size() == 4);
            REQUIRE(s.endeS[0].has_value());
            CHECK(*s.endeS[0] == doctest::Approx(0.0));
            REQUIRE(s.endeS[1].has_value());
            REQUIRE(s.endeS[2].has_value());
            REQUIRE(s.endeS[3].has_value());
            CHECK(*s.endeS[2] > *s.endeS[1]);  // ein Thread: nacheinander
            CHECK(*s.endeS[3] > *s.endeS[2]);
            CHECK(*s.endeS[3] - *s.endeS[2] == doctest::Approx(*s.endeS[2] - *s.endeS[1]).epsilon(1e-9));
            REQUIRE(s.restS.has_value());
            CHECK(*s.restS == doctest::Approx(*s.endeS[3]));
            CHECK(s.anteil > 0.15);
            CHECK(s.anteil < 0.6);
            const Klaenge bisher = auftrag.klaengeBisher();
            REQUIRE(bisher.size() == 4);
            CHECK(bisher[0] != nullptr);
            CHECK(bisher[1] == nullptr);
            CHECK(bisher[3] == nullptr);
        }
        {
            // S304: der zweite rechnet laengst ueber den Mittelwert — er ist trotzdem nicht fertig (0 s hiesse „da“)
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            const Tonauftrag::Schaetzung s = auftrag.schaetze();
            REQUIRE(s.endeS[1].has_value());
            CHECK(*s.endeS[1] > 0.1);
            CHECK(auftrag.klaengeBisher()[1] == nullptr);
        }
        frei = true;
        auftrag.warte();
        const Tonauftrag::Schaetzung nachher = auftrag.schaetze();
        CHECK(nachher.anteil == doctest::Approx(1.0));
        REQUIRE(nachher.restS.has_value());
        CHECK(*nachher.restS == doctest::Approx(0.0));
        for (const auto& e : nachher.endeS) CHECK(e.value_or(-1.0) == doctest::Approx(0.0));
        for (const auto& k : auftrag.klaengeBisher()) CHECK(k != nullptr);
        tonspeicher().leere();
    }

    TEST_CASE("Loop Vorab LS2 a: der Klangerzeuger haelt an der Grenze an")
    {
        auto klang = std::make_shared<Klang>();
        klang->daten.assign(2 * 2000, 0.5f);
        auto klaenge = std::make_shared<const Klaenge>(Klaenge{klang});
        Ablauf ablauf;
        ablauf.rate = kRate;
        ablauf.schrittFrames = 100.0;
        ablauf.durchlaufFrames = 1000;
        ablauf.klangNamen = {QStringLiteral("probe")};
        Stimme stimme;
        stimme.klang = 0;
        Schlag schlag;
        schlag.frame = 0;
        schlag.links = schlag.rechts = 1.0f;
        stimme.schlaege = {schlag};
        ablauf.stimmen = {stimme};

        const auto mit = [&](std::int64_t bereitBis) {
            auto p = std::make_shared<Programm>();
            p->ablauf = ablauf;
            p->klaenge = klaenge;
            p->bereitBis = bereitBis;
            return std::shared_ptr<const Programm>(std::move(p));
        };
        Klangerzeuger erzeuger;
        erzeuger.setzeProgramm(mit(100));
        std::vector<float> aus(2 * 256, -1.0f);
        erzeuger.render(aus.data(), 256);
        CHECK(aus[0] != 0.0f);
        CHECK(aus[2 * 99] != 0.0f);
        CHECK(aus[2 * 100] == 0.0f);  // ab der Grenze still
        CHECK(aus[2 * 255 + 1] == 0.0f);
        CHECK(erzeuger.stelle() == 100);  // die Stelle steht an der Grenze

        std::fill(aus.begin(), aus.end(), -1.0f);
        erzeuger.render(aus.data(), 256);
        for (const float w : aus) CHECK(w == 0.0f);
        CHECK(erzeuger.stelle() == 100);

        // ein neues Programm mit spaeterer Grenze: es geht dort weiter, wo es stand
        erzeuger.setzeProgramm(mit(std::numeric_limits<std::int64_t>::max()));
        erzeuger.render(aus.data(), 256);
        CHECK(aus[0] == doctest::Approx(0.5f));  // der Klang an Frame 100
        CHECK(erzeuger.stelle() == 356);
    }
}
