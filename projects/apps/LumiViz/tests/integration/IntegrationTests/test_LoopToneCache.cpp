/**
 ****************************************************************************************
 * @file   test_LoopTonspeicher.cpp
 * @brief  Loop: der Speicher je Ton (docs/audio/Spielweisen_Konzept.md §4.5,
 *         Stufe 29b; Entscheide H1 a, H3 a, TV2 a, TV4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster; die ersten zwei ohne Qt-Anwendung. Der erste Fall prueft den Speicher
 * allein (Grenze, der am laengsten nicht gebrauchte Ton geht zuerst, Zaehler);
 * der zweite `ladeKlaenge` mit Instrumenten und einer Klangdatei in einem
 * Wegwerf-Ordner und einer Engine aus Pappe, die mitschreibt, was sie dekodiert:
 * ein zweites Laden rechnet nichts, ein geaendertes Instrument rechnet nur seine
 * Toene neu, eine geaenderte Datei wird neu dekodiert, und jeder Ton gleicht
 * Bit fuer Bit dem, den `rendereTon` direkt rechnet. Der dritte (Stufe 29f, TS1 a)
 * prueft die Zeile Loop Sound Memory im Settings-Panel, in eigenen Einstellungen
 * (`LumiVizTest` / `LoopTonspeicher`): Grenze, Stand, Clear.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"
#include "services/ServiceContainer.hpp"
#include "UI/panels/SettingsPanel.hpp"

#include <QApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Ein Klang aus `frames` gleichen Werten (Stereo): `frames * 8` Bytes.
std::shared_ptr<const Sound> soundFrom(int frames, float value)
{
    Sound k;
    k.data.assign(static_cast<std::size_t>(frames) * 2, value);
    return std::make_shared<const Sound>(std::move(k));
}

/// Die Engine aus Pappe dekodiert: je vorhandener Datei so viele Werte, wie die Datei Bytes hat, und sie merkt,
/// wonach gefragt wurde.
class DecodeEngine : public fake::FakeMixEngine
{
public:
    QStringList asked;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int, double) override
    {
        asked << filePath;
        const QFileInfo info(filePath);
        return info.exists() ? std::vector<float>(static_cast<std::size_t>(2 * info.size()), 0.25f) : std::vector<float>{};
    }
};

/// Eigene Einstellungen (`LumiVizTest` / `LoopTonspeicher`), leer zu Beginn und am Ende.
struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopTonspeicher"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

bool write(const QString& filePath, const QByteArray& content)
{
    QFile file(filePath);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

Instrument simpleInstrument(double loudness)
{
    Instrument instrument;
    instrument.title = QStringLiteral("Probe");
    instrument.loudness = loudness;
    return instrument;
}

}  // namespace

TEST_SUITE("Loop tone cache")
{
    TEST_CASE("Loop tone cache 29b: limit; the oldest goes first; counter")
    {
        ToneCache cache;
        CHECK(cache.limit() == kToneCacheDefaultBytes);
        cache.setLimit(3 * 1000 * 8);  // drei Klaenge zu 1000 Frames

        cache.store(QStringLiteral("a"), soundFrom(1000, 0.1f), 1.5);
        cache.store(QStringLiteral("b"), soundFrom(1000, 0.2f), 2.5);
        cache.store(QStringLiteral("c"), soundFrom(1000, 0.3f), 3.5);
        CHECK(cache.status().tones == 3);
        CHECK(cache.status().bytes == 3 * 1000 * 8);
        CHECK(cache.computeTimeMs(QStringLiteral("b")) == doctest::Approx(2.5));
        CHECK_FALSE(cache.computeTimeMs(QStringLiteral("x")).has_value());

        // a wird gebraucht — damit ist b der am laengsten nicht gebrauchte
        REQUIRE(cache.hole(QStringLiteral("a")) != nullptr);
        CHECK(cache.hole(QStringLiteral("x")) == nullptr);
        const std::shared_ptr<const Sound> held = cache.hole(QStringLiteral("b"));
        REQUIRE(held != nullptr);
        (void)cache.hole(QStringLiteral("a"));
        (void)cache.hole(QStringLiteral("c"));
        cache.store(QStringLiteral("d"), soundFrom(1000, 0.4f), 0.0);
        CHECK(cache.status().tones == 3);
        CHECK(cache.status().discarded == 1);
        // wer einen verworfenen Ton haelt, behaelt ihn — und `hole` findet ihn dort (FZ9 a), ohne ihn
        // zurueckzulegen; seine Zeit bleibt
        CHECK(cache.hole(QStringLiteral("b")) == held);
        CHECK(cache.status().tones == 3);
        CHECK(cache.computeTimeMs(QStringLiteral("b")) == doctest::Approx(2.5));
        CHECK(cache.hole(QStringLiteral("a")) != nullptr);
        CHECK(held->data.front() == 0.2f);

        // derselbe Schluessel ersetzt, zaehlt die Bytes nicht doppelt
        cache.store(QStringLiteral("d"), soundFrom(500, 0.5f), 0.0);
        CHECK(cache.status().tones == 3);
        CHECK(cache.status().bytes == (2 * 1000 + 500) * 8);
        CHECK(cache.hole(QStringLiteral("d"))->data.front() == 0.5f);

        // ein Ton allein ueber der Grenze bleibt nicht — wer ihn gelegt hat, haelt ihn (und `hole`
        // findet ihn, solange er gehalten wird, FZ9 a); losgelassen ist er weg
        std::shared_ptr<const Sound> large = soundFrom(4000, 0.6f);
        cache.store(QStringLiteral("gross"), large, 0.0);
        CHECK(cache.hole(QStringLiteral("gross")) == large);
        CHECK(large->frames() == 4000);
        large.reset();
        CHECK(cache.hole(QStringLiteral("gross")) == nullptr);

        // der grosse hat alle anderen mitgenommen, bevor er selbst ging
        const ToneCacheStatus status = cache.status();
        CHECK(status.tones == 0);
        CHECK(status.stored == 6);
        CHECK(status.matches == 8);
        CHECK(status.discarded == 5);

        // eine kleinere Grenze gilt sofort; leere vergisst alles
        cache.setLimit(0);
        CHECK(cache.status().tones == 0);
        CHECK(cache.status().bytes == 0);
        cache.clear();
        CHECK(cache.status().stored == 0);
        CHECK(cache.status().discarded == 0);
    }

    TEST_CASE("Loop tone cache 29b: loadSounds computes and decodes only what is new")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString pathA = QDir(folder.path()).filePath(QStringLiteral("a.lvinst"));
        const QString pathB = QDir(folder.path()).filePath(QStringLiteral("b.lvinst"));
        const QString wav = QDir(folder.path()).filePath(QStringLiteral("klopf.wav"));
        REQUIRE(saveInstrument(simpleInstrument(0.8), pathA));
        REQUIRE(saveInstrument(simpleInstrument(0.6), pathB));
        REQUIRE(write(wav, QByteArray(300, 'x')));

        toneCache().clear();
        DecodeEngine engine;
        const QStringList names = {toneSound(pathA, 60, 250), toneSound(pathA, 62, 250), toneSound(pathB, 60, 250), wav};
        QStringList report;

        // --- zum ersten Mal: alles gerechnet und dekodiert, Bit fuer Bit wie direkt gerechnet
        const Sounds first = loadSounds(names, engine, kRate, &report);
        CHECK(report.isEmpty());
        REQUIRE(first.size() == 4);
        for (const auto& sound : first) REQUIRE(sound != nullptr);
        CHECK(toneCache().status().stored == 4);
        CHECK(toneCache().status().matches == 0);
        CHECK(engine.asked.size() == 1);
        Instrument a;
        REQUIRE(holeInstrument(pathA, a));
        CHECK(first[1]->data == renderTone(a, 62, 250.0, kRate).data);
        CHECK(first[3]->frames() == 300);
        const QString key = toneKey(names[0], kRate, instrumentFingerprint(a));
        CHECK(toneCache().computeTimeMs(key).has_value());

        // --- noch einmal: nichts gerechnet, nichts dekodiert — dieselben Toene, nicht Kopien
        const Sounds second = loadSounds(names, engine, kRate, &report);
        CHECK(toneCache().status().stored == 4);
        CHECK(toneCache().status().matches == 4);
        CHECK(engine.asked.size() == 1);
        for (std::size_t i = 0; i < names.size(); ++i) CHECK(second[i].get() == first[i].get());

        // --- ein Instrument geaendert: nur seine Toene neu
        REQUIRE(saveInstrument(simpleInstrument(0.4), pathA));
        const Sounds third = loadSounds(names, engine, kRate, &report);
        CHECK(toneCache().status().stored == 6);
        CHECK(third[0].get() != first[0].get());
        CHECK(third[0]->data != first[0]->data);
        CHECK(third[2].get() == first[2].get());
        CHECK(third[3].get() == first[3].get());
        Instrument newA;
        REQUIRE(holeInstrument(pathA, newA));
        CHECK(third[0]->data == renderTone(newA, 60, 250.0, kRate).data);

        // --- die Datei geaendert: neu dekodiert
        REQUIRE(write(wav, QByteArray(500, 'y')));
        const Sounds fourth = loadSounds(names, engine, kRate, &report);
        CHECK(engine.asked.size() == 2);
        CHECK(fourth[3]->frames() == 500);
        CHECK(fourth[2].get() == first[2].get());

        // --- eine andere Rate ist ein anderer Ton
        (void)loadSounds({names[2]}, engine, 48000, &report);
        CHECK(toneCache().status().stored == 8);
        toneCache().clear();
    }

    TEST_CASE("Loop tone cache 29f: Loop Sound Memory in the settings — limit; status; Clear")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings storedSettings;
        toneCache().clear();
        const std::size_t previous = toneCache().limit();

        // --- ohne Eintrag die Vorgabe; was nicht einstellbar ist, wird geklemmt
        CHECK(rememberedToneCacheLimitMb() == 1024);
        QSettings().setValue(QStringLiteral("loop/soundMemoryMB"), 10);
        CHECK(rememberedToneCacheLimitMb() == kToneCacheMinMb);
        QSettings().setValue(QStringLiteral("loop/soundMemoryMB"), 1 << 20);
        CHECK(rememberedToneCacheLimitMb() == kToneCacheMaxMb);
        rememberToneCacheLimitMb(1024);  // die Vorgabe steht nicht in den Settings
        CHECK_FALSE(QSettings().contains(QStringLiteral("loop/soundMemoryMB")));

        ServiceContainer services;
        {
            SettingsPanel settings(services);
            auto* limit = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopSoundMemoryLimit"));
            auto* occupied = settings.findChild<QLabel*>(QStringLiteral("loopSoundMemoryInUse"));
            auto* clearAction = settings.findChild<QPushButton*>(QStringLiteral("loopSoundMemoryClear"));
            REQUIRE(limit != nullptr);
            REQUIRE(occupied != nullptr);
            REQUIRE(clearAction != nullptr);
            CHECK(limit->value() == doctest::Approx(1.0));
            CHECK(limit->minimum() == doctest::Approx(0.25));
            CHECK(limit->maximum() == doctest::Approx(64.0));
            CHECK_FALSE(limit->keyboardTracking());  // eine halb getippte Zahl verwirft nichts
            CHECK(occupied->text() == QStringLiteral("in use: 0 MB · 0 sounds"));

            // --- die Grenze gilt sofort und wird gemerkt
            limit->setValue(2.5);
            CHECK(toneCache().limit() == std::size_t{2560} << 20);
            CHECK(QSettings().value(QStringLiteral("loop/soundMemoryMB")).toInt() == 2560);

            // --- der Stand zeigt, was der Speicher haelt (die Uhr schreibt jede Sekunde nach)
            toneCache().store(QStringLiteral("a"), soundFrom(1 << 17, 0.1f), 0.0);  // 1 MB
            toneCache().store(QStringLiteral("b"), soundFrom(1 << 17, 0.2f), 0.0);
            QElapsedTimer since;
            since.start();
            while (occupied->text() != QStringLiteral("in use: 2 MB · 2 sounds") && since.elapsed() < 3000)
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            CHECK(occupied->text() == QStringLiteral("in use: 2 MB · 2 sounds"));

            // --- Clear vergisst alles; wer einen Ton haelt, behaelt ihn
            const std::shared_ptr<const Sound> held = toneCache().hole(QStringLiteral("a"));
            clearAction->click();
            CHECK(toneCache().status().tones == 0);
            CHECK(occupied->text() == QStringLiteral("in use: 0 MB · 0 sounds"));
            REQUIRE(held != nullptr);
            CHECK(held->data.front() == 0.1f);

            // --- eine kleinere Grenze verwirft sofort die am laengsten nicht gebrauchten
            for (int i = 0; i < 3; ++i)
                toneCache().store(QStringLiteral("t%1").arg(i), soundFrom(100 << 17, 0.3f), 0.0);  // je 100 MB
            limit->setValue(0.25);
            CHECK(toneCache().status().tones == 2);
            CHECK(toneCache().hole(QStringLiteral("t0")) == nullptr);
        }
        {
            // ein neu geoeffnetes Settings-Panel zeigt die gemerkte Grenze
            SettingsPanel settings(services);
            auto* limit = settings.findChild<QDoubleSpinBox*>(QStringLiteral("loopSoundMemoryLimit"));
            REQUIRE(limit != nullptr);
            CHECK(limit->value() == doctest::Approx(0.25));
        }
        toneCache().clear();
        toneCache().setLimit(previous);
    }
}
