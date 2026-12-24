/**
 ****************************************************************************************
 * @file   test_LoopWiedergabe.cpp
 * @brief  Loop, Stufe 5: Klangerzeuger, Kit und die Naht in der Audio-Engine
 *         (docs/audio/Loop_Konzept.md §5 und §6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - Der Klangerzeuger ohne Engine: `render` von Hand gerufen, die Werte gegen
 *   den Rechenkern gezaehlt.
 * - Das Kit: Ordner, Dateien, Dekodieren ueber die `BassEngine`.
 * - Der Klangerzeuger im spielenden Mixer der `BassEngine`.
 *
 * Die Faelle mit Engine brauchen ein Ausgabegeraet; ohne melden sie das und
 * pruefen nichts. Der letzte spielt etwa drei Sekunden sehr leisen Ton.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "audio/BassEngine.hpp"
#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneCache.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kSpielRate = 44100;
constexpr float kSpielLeise = 0.03f;  ///< Lautstaerke des Falls mit Ton

/// Qt-Anwendung fuer einen Fall (Programmordner fuer die Suche nach dem Kit
/// und fuer die Engine).
struct SpielApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    SpielApp()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// Ein Loop mit einem Kanal, einem Clip und einem Muster von vier Takten zu
/// je einem Schlag (16 Schritte, bei 120 BPM 88200 Abtastwerte), mit einer Spur.
Loop schlagLoop(std::vector<double> zeile, double bpm = 120.0)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.bpm = bpm;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("A"), QStringLiteral("a.wav"), 1.0, 0.0, false}};
    m.rows = {std::move(zeile)};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

std::shared_ptr<const Sounds> einKlang(int frames, float wert)
{
    Sound k;
    k.data.assign(static_cast<std::size_t>(frames) * 2, wert);
    return std::make_shared<const Sounds>(Sounds{std::make_shared<const Sound>(std::move(k))});
}

std::vector<float> rendere(SoundGenerator& erzeuger, int frames)
{
    std::vector<float> aus(static_cast<std::size_t>(frames) * 2, 9.0f);
    erzeuger.render(aus.data(), frames);
    return aus;
}

std::vector<float> sollWerte(const Program& p, std::int64_t von, int frames)
{
    std::vector<float> aus(static_cast<std::size_t>(frames) * 2, 9.0f);
    compute(p.procedure, *p.sounds, von, frames, aus.data());
    return aus;
}

bool gleich(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

/// Das Beispiel aus `asset/loop`.
bool ladeBeispiel(Loop& loop)
{
    const QString datei = QDir(kitFolder()).filePath(QStringLiteral("../drums_demo.lvloop"));
    return loadLoop(datei, loop);
}

}  // namespace

// =============================================================================
// Der Klangerzeuger, von Hand gerufen
// =============================================================================

TEST_CASE("Loop Klangerzeuger: rechnet sein Programm Block fuer Block und zaehlt die Stelle")
{
    const auto programm = buildProgram(schlagLoop({1, 0, 0.5, 1}), kSpielRate, einKlang(9000, 0.25f));
    REQUIRE(programm->procedure.passFrames == 88200);
    SoundGenerator erzeuger;
    erzeuger.setProgram(programm);
    CHECK(erzeuger.program() == programm);
    CHECK(erzeuger.position() == 0);

    std::int64_t stelle = 0;
    for (const int frames : {441, 220, 8167, 3, 30000, 60000})
    {
        CHECK(gleich(rendere(erzeuger, frames), sollWerte(*programm, stelle, frames)));
        stelle += frames;
        CHECK(erzeuger.position() == stelle);
    }
    // ueber den ersten Durchlauf hinaus
    CHECK(erzeuger.position() == 98831);
    CHECK(erzeuger.positionInPass() == 98831 - 88200);

    SUBCASE("die Stelle laesst sich setzen")
    {
        erzeuger.setPosition(5000);
        CHECK(gleich(rendere(erzeuger, 2000), sollWerte(*programm, 5000, 2000)));
        CHECK(erzeuger.position() == 7000);
        erzeuger.setPosition(-5);
        CHECK(erzeuger.position() == 0);
    }
    SUBCASE("ein neues Programm gilt ab dem naechsten Block, die Stelle laeuft weiter")
    {
        const auto anderes = buildProgram(schlagLoop({1, 1, 1, 1}), kSpielRate, einKlang(9000, 0.5f));
        erzeuger.setProgram(anderes);
        CHECK(erzeuger.position() == 98831);  // gleiches Tempo: nichts umgerechnet
        CHECK(gleich(rendere(erzeuger, 4000), sollWerte(*anderes, 98831, 4000)));
    }
}

TEST_CASE("Loop Klangerzeuger: ohne Programm Stille, die Stelle bleibt stehen")
{
    SoundGenerator erzeuger;
    const std::vector<float> block = rendere(erzeuger, 500);
    CHECK(std::all_of(block.begin(), block.end(), [](float w) { return w == 0.0f; }));
    CHECK(erzeuger.position() == 0);
    CHECK(erzeuger.positionInPass() == 0);

    const auto programm = buildProgram(schlagLoop({1, 0, 0, 0}), kSpielRate, einKlang(100, 1.0f));
    erzeuger.setProgram(programm);
    (void)rendere(erzeuger, 500);
    CHECK(erzeuger.position() == 500);
    erzeuger.setProgram(nullptr);
    const std::vector<float> still = rendere(erzeuger, 500);
    CHECK(std::all_of(still.begin(), still.end(), [](float w) { return w == 0.0f; }));
    CHECK(erzeuger.position() == 500);
}

TEST_CASE("Loop Klangerzeuger: ein anderes Tempo laesst die Stelle im Takt, nicht in der Zeit")
{
    const auto klaenge = einKlang(100, 1.0f);
    const auto bei120 = buildProgram(schlagLoop({1, 1, 1, 1}, 120.0), kSpielRate, klaenge);
    const auto bei60 = buildProgram(schlagLoop({1, 1, 1, 1}, 60.0), kSpielRate, klaenge);
    REQUIRE(bei120->procedure.stepFrames == doctest::Approx(5512.5));
    REQUIRE(bei60->procedure.stepFrames == doctest::Approx(11025.0));

    SoundGenerator erzeuger;
    erzeuger.setProgram(bei120);
    erzeuger.setPosition(3 * 88200 + 11025);  // vierter Durchlauf, auf dem dritten Schritt
    erzeuger.setProgram(bei60);
    CHECK(erzeuger.position() == 2 * (3 * 88200 + 11025));
    CHECK(erzeuger.positionInPass() == 22050);  // wieder der dritte Schritt
    erzeuger.setProgram(bei120);
    CHECK(erzeuger.position() == 3 * 88200 + 11025);
}

// =============================================================================
// Das Kit
// =============================================================================

TEST_CASE("Loop Kit: der Ordner wird gefunden, ein Klang wird zu seiner Datei")
{
    SpielApp app;
    const QString ordner = kitFolder();
    REQUIRE_MESSAGE(!ordner.isEmpty(), "asset/loop/kit vom Programmordner aufwaerts nicht gefunden");
    CHECK(ordner.endsWith(QStringLiteral("asset/loop/kit")));

    const QString kick = soundFile(QStringLiteral("kit:kick"));
    CHECK(kick == QDir(ordner).filePath(QStringLiteral("kick.wav")));
    CHECK(QFileInfo::exists(kick));
    // ein Kit-Name fuehrt nie aus dem Ordner hinaus
    CHECK(soundFile(QStringLiteral("kit:../drums_demo")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:Kick")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:")).isEmpty());
    // alles andere ist ein Pfad
    CHECK(soundFile(QStringLiteral("C:/x/clap.wav")) == QStringLiteral("C:/x/clap.wav"));
    CHECK(soundFile(QString()).isEmpty());
}

TEST_CASE("Loop Kit: die Engine dekodiert die Klaenge — Stereo, in der verlangten Abtastrate")
{
    SpielApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("kein Ausgabegeraet: nichts geprueft (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const QString kick = soundFile(QStringLiteral("kit:kick"));

    const std::vector<float> roh = engine.decodeStereo(kick, 44100, 30.0);
    float spitze = 0.0f;
    bool beideGleich = true;
    for (std::size_t i = 0; i + 1 < roh.size(); i += 2)
    {
        spitze = std::max(spitze, std::abs(roh[i]));
        if (roh[i] != roh[i + 1]) beideGleich = false;
    }
    MESSAGE("kick.wav bei 44100 Hz: " << roh.size() / 2 << " Abtastwerte, Spitze " << std::to_string(spitze));
    CHECK(roh.size() / 2 == 22050u);  // die Datei hat 22050
    CHECK(beideGleich);               // Mono auf beide Seiten
    CHECK(spitze == doctest::Approx(0.9f).epsilon(0.01));

    const std::vector<float> um = engine.decodeStereo(kick, 48000, 30.0);
    MESSAGE("kick.wav bei 48000 Hz: " << um.size() / 2 << " Abtastwerte");
    CHECK(um.size() / 2 > 23900u);
    CHECK(um.size() / 2 < 24100u);

    CHECK(engine.decodeStereo(kick, 44100, 0.1).size() / 2 == 4410u);
    CHECK(engine.decodeStereo(QStringLiteral("C:/gibts/nicht.wav"), 44100, 30.0).empty());
    CHECK(engine.decodeStereo(kick, 0, 30.0).empty());

    SUBCASE("ladeKlaenge: je Name ein Klang, was fehlt, steht im Bericht")
    {
        Loop loop;
        REQUIRE(ladeBeispiel(loop));
        QStringList namen = loop.soundNames();
        REQUIRE(namen.size() == 6);
        REQUIRE(namen[0] == QStringLiteral("kit:kick"));
        QStringList bericht;
        Sounds klaenge = loadSounds(namen, engine, 44100, &bericht);
        CHECK(bericht.isEmpty());
        REQUIRE(klaenge.size() == 6u);
        for (const auto& k : klaenge)
        {
            REQUIRE(k != nullptr);
            CHECK(k->frames() > 3000);
        }
        CHECK(klaenge[0]->frames() == 22050);

        namen[1] = QStringLiteral("kit:gibtsnicht");
        klaenge = loadSounds(namen, engine, 44100, &bericht);
        REQUIRE(bericht.size() == 1);
        CHECK(bericht[0] == QStringLiteral("Sound not loaded: kit:gibtsnicht"));
        CHECK(klaenge[1] == nullptr);
        REQUIRE(klaenge[2] != nullptr);
        CHECK(klaenge[2]->frames() > 3000);
    }
    SUBCASE("das Beispiel uebersteuert nicht: die Summe bleibt unter 1")
    {
        Loop loop;
        REQUIRE(ladeBeispiel(loop));
        const Procedure ablauf = plane(loop, 44100);
        const Sounds klaenge = loadSounds(ablauf.soundNames, engine, 44100);
        std::vector<float> alles(static_cast<std::size_t>(ablauf.passFrames) * 2);
        compute(ablauf, klaenge, 0, static_cast<int>(ablauf.passFrames), alles.data());
        float groesster = 0.0f;
        for (const float wert : alles) groesster = std::max(groesster, std::abs(wert));
        MESSAGE("drums_demo.lvloop: ein Durchlauf " << ablauf.passFrames << " Abtastwerte, groesster Betrag "
                                                    << std::to_string(groesster));
        CHECK(groesster > 0.3f);
        CHECK(groesster < 1.0f);
    }
}

// =============================================================================
// Der Klangerzeuger im spielenden Mixer
// =============================================================================

TEST_CASE("Loop Wiedergabe: der Klangerzeuger spielt das Beispiel im Mixer der BassEngine")
{
    SpielApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("kein Ausgabegeraet: nichts geprueft (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const int rate = engine.getSampleRate();
    Loop loop;
    REQUIRE(ladeBeispiel(loop));
    QStringList bericht;
    const auto klaenge =
        std::make_shared<const Sounds>(loadSounds(loop.soundNames(), engine, rate, &bericht));
    REQUIRE(bericht.isEmpty());

    SoundGenerator erzeuger;  // lebt laenger als seine Quelle im Mixer
    erzeuger.setProgram(buildProgram(loop, rate, klaenge));
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kSpielLeise);
    const AudioStreamHandle quelle = engine.mixerAddGenerator(mixer, &erzeuger);
    REQUIRE(quelle != INVALID_STREAM);
    REQUIRE(engine.play(mixer));

    // angehalten eingehaengt: der Mixer laeuft, holt bei ihr aber nichts
    QThread::msleep(200);
    CHECK(!engine.isSourcePlaying(quelle));
    CHECK(erzeuger.position() == 0);

    QElapsedTimer uhr;
    uhr.start();
    REQUIRE(engine.setSourcePaused(quelle, false));
    float groesster = 0.0f;
    while (uhr.elapsed() < 1200)
    {
        float links = 0.0f, rechts = 0.0f;
        engine.getChannelLevels(mixer, links, rechts);
        groesster = std::max(groesster, std::max(links, rechts));
        QThread::msleep(10);
    }
    const qint64 vergangenMs = uhr.elapsed();
    const double gespieltMs = 1000.0 * static_cast<double>(erzeuger.position()) / rate;
    MESSAGE("in " << vergangenMs << " ms steht der Klangerzeuger bei " << erzeuger.position() << " Abtastwerten = "
                  << std::to_string(gespieltMs) << " ms; groesster Pegel des Mixers " << std::to_string(groesster));
    CHECK(engine.isSourcePlaying(quelle));
    CHECK(gespieltMs > 0.6 * static_cast<double>(vergangenMs));
    CHECK(gespieltMs < 1.5 * static_cast<double>(vergangenMs));
    CHECK(groesster > 0.05f);

    // ein neues Programm im Lauf (doppeltes Tempo): es laeuft weiter
    Loop schneller = loop;
    schneller.bpm = 240.0;
    const std::int64_t vorWechsel = erzeuger.position();
    erzeuger.setProgram(buildProgram(schneller, rate, klaenge));
    QThread::msleep(400);
    CHECK(erzeuger.position() != vorWechsel);

    // anhalten: die Stelle bleibt stehen und laesst sich setzen
    REQUIRE(engine.setSourcePaused(quelle, true));
    QThread::msleep(150);
    const std::int64_t gehalten = erzeuger.position();
    QThread::msleep(200);
    CHECK(erzeuger.position() == gehalten);
    erzeuger.setPosition(0);
    CHECK(erzeuger.position() == 0);

    // weiter von vorn
    REQUIRE(engine.setSourcePaused(quelle, false));
    QThread::msleep(300);
    CHECK(erzeuger.position() > 0);
    CHECK(erzeuger.position() < rate);

    engine.mixerRemoveSource(quelle);
    const std::int64_t amEnde = erzeuger.position();
    QThread::msleep(100);
    CHECK(erzeuger.position() == amEnde);  // nach dem Entfernen ruft niemand mehr
    engine.freeStream(mixer);
}

// Stufe 7 (Loop_Konzept §7, Risiko „Nachsetzen der Tonfuehrung"): die Uhr des
// Composers ist die Wanduhr, der Klangerzeuger laeuft mit dem Takt der
// Ausgabe. Wie weit liegen die zwei auseinander, wie unruhig ist der Abstand
// von Takt zu Takt, und laufen sie auseinander? Der Fall meldet Zahlen und
// prueft nur grob. `LUMIVIZ_LOOP_MESSUNG_S=<Sekunden>` misst laenger (Vorgabe 6).
TEST_CASE("Loop Messung: der Klangerzeuger gegen die Wanduhr — Abstand, Unruhe, Drift")
{
    SpielApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("kein Ausgabegeraet: nichts gemessen (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const int rate = engine.getSampleRate();
    Loop loop;
    REQUIRE(ladeBeispiel(loop));
    const auto klaenge = std::make_shared<const Sounds>(loadSounds(loop.soundNames(), engine, rate));
    SoundGenerator erzeuger;
    erzeuger.setProgram(buildProgram(loop, rate, klaenge));
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kSpielLeise);
    const AudioStreamHandle quelle = engine.mixerAddGenerator(mixer, &erzeuger);
    REQUIRE(quelle != INVALID_STREAM);
    REQUIRE(engine.play(mixer));
    QThread::msleep(200);

    const int sekunden = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MESSUNG_S"), 0, 3600);
    const qint64 dauerMs = (sekunden > 0 ? sekunden : 6) * 1000;
    QElapsedTimer uhr;
    uhr.start();
    REQUIRE(engine.setSourcePaused(quelle, false));

    // je Takt des Composers (33 ms): gerechneter Ton minus Wanduhr, in Millisekunden
    struct Probe
    {
        double uhrMs;
        double abstandMs;
    };
    std::vector<Probe> proben;
    double groessterSchritt = 0.0;
    double groessteLuecke = 0.0;  // zwischen zwei Proben: so lange kam der Messfaden nicht dran
    while (uhr.elapsed() < dauerMs)
    {
        QThread::msleep(33);
        const double jetzt = static_cast<double>(uhr.nsecsElapsed()) / 1e6;
        const double tonMs = 1000.0 * static_cast<double>(erzeuger.position()) / rate;
        if (!proben.empty())
        {
            groessterSchritt = std::max(groessterSchritt, std::abs((tonMs - jetzt) - proben.back().abstandMs));
            groessteLuecke = std::max(groessteLuecke, jetzt - proben.back().uhrMs);
        }
        proben.push_back({jetzt, tonMs - jetzt});
    }
    engine.mixerRemoveSource(quelle);
    engine.freeStream(mixer);
    REQUIRE(proben.size() > 60);

    // die erste halbe Sekunde zaehlt nicht (wie die Schonfrist der Tonfuehrung)
    const auto mittel = [&proben](double vonMs, double bisMs) {
        double summe = 0.0;
        int zahl = 0;
        for (const Probe& p : proben)
            if (p.uhrMs >= vonMs && p.uhrMs < bisMs)
            {
                summe += p.abstandMs;
                ++zahl;
            }
        return zahl > 0 ? summe / zahl : 0.0;
    };
    const double ende = proben.back().uhrMs;
    const double grund = mittel(500.0, 1500.0);
    const double amEnde = mittel(ende - 1000.0, ende + 1.0);
    double kleinster = 1e9;
    double groesster = -1e9;
    int ueberToleranz = 0;
    for (const Probe& p : proben)
    {
        if (p.uhrMs < 500.0) continue;
        kleinster = std::min(kleinster, p.abstandMs);
        groesster = std::max(groesster, p.abstandMs);
        if (std::abs(p.abstandMs - grund) > 80.0) ++ueberToleranz;  // Tonfuehrung::kToleranzMs
    }
    const double driftPpm = (amEnde - grund) / std::max(1.0, ende - 1500.0) * 1e6;
    MESSAGE("Messung ueber " << std::to_string(ende / 1000.0) << " s, " << proben.size() << " Proben, Rate " << rate
                             << " Hz: Grundabstand (Ton vor der Uhr) " << std::to_string(grund) << " ms; am Ende "
                             << std::to_string(amEnde) << " ms; kleinster " << std::to_string(kleinster)
                             << ", groesster " << std::to_string(groesster) << " ms; groesster Schritt von Probe zu Probe "
                             << std::to_string(groessterSchritt) << " ms; Drift " << std::to_string(driftPpm)
                             << " ppm; Proben weiter als 80 ms vom Grundabstand: " << ueberToleranz
                             << "; laengste Luecke des Messfadens " << std::to_string(groessteLuecke) << " ms");
    // grob: der Ton laeuft mit der Uhr mit
    CHECK(std::abs(amEnde - grund) < 250.0);
}

// Stufe 7: der Loop als Clip im Composer, mit Ton — die Tonfuehrung taktet wie
// die Sitzung (33 ms, die Wanduhr als Uhr) ueber die BassEngine. Der Clip
// beginnt nach einer halben Sekunde. `LUMIVIZ_LOOP_MESSUNG_S=<Sekunden>` laeuft
// laenger (Vorgabe 3).
TEST_CASE("Loop im Composer, mit Ton: der Clip spielt im Mixer der BassEngine und bleibt an der Uhr")
{
    SpielApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("kein Ausgabegeraet: nichts geprueft (" << engine.getLastError().toStdString() << ")");
        return;
    }
    QDir wurzel = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) wurzel.cdUp();
    const QString beispiel = wurzel.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(beispiel));

    papp::PappPlayer player;
    player.laut = kSpielLeise;  // die Lautstaerke des Players gilt fuer den Mixer
    REQUIRE(player.volume() <= 0.05f);
    lumi::composer::Clip clip;
    clip.file = beispiel;
    clip.startMs = 500;
    clip.endMs = 3600000;
    lumi::composer::Channel kanal;
    kanal.art = lumi::composer::ChannelKind::Audio;
    kanal.clips = {clip};
    lumi::composer::Composition k;
    k.channels = {kanal};

    lumi::composer::AudioRouting fuehrung;
    REQUIRE(fuehrung.apply(engine, player));
    const int sekunden = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MESSUNG_S"), 0, 3600);
    const qint64 dauerMs = (sekunden > 0 ? sekunden : 3) * 1000;
    QElapsedTimer uhr;
    uhr.start();
    float groesster = 0.0f;
    bool gemeldet = false;
    TrackInfo song;
    int songDauer = 0;
    while (uhr.elapsed() < dauerMs)
    {
        const lumi::composer::AudioRouting::Result e = fuehrung.bar(k, uhr.elapsed(), true);
        if (e.songChanged)
        {
            gemeldet = true;
            song = e.song;
        }
        if (e.hasSong) songDauer = e.songDurationMs;
        float links = 0.0f, rechts = 0.0f;
        engine.getChannelLevels(fuehrung.mixer(), links, rechts);
        groesster = std::max(groesster, std::max(links, rechts));
        QThread::msleep(33);
    }
    MESSAGE("Loop-Clip ueber " << uhr.elapsed() << " ms: Quellen " << fuehrung.sources() << ", davon Loops "
                               << fuehrung.loops() << ", nachgesetzt " << fuehrung.repositionCount()
                               << " mal, groesster Pegel des Mixers " << std::to_string(groesster) << ", Song '"
                               << song.title.toStdString() << "' " << songDauer << " ms");
    CHECK(fuehrung.loops() == 1);
    CHECK(groesster > 0.0005f);  // es klingt (sehr leise)
    CHECK(gemeldet);
    CHECK(song.title == QStringLiteral("drums_demo"));  // das Beispiel traegt keine Tags: der Dateiname
    CHECK(songDauer == 32000);                          // 16 Takte bei 120 BPM
    // an der Uhr: in so kurzer Zeit laeuft er ihr nicht davon (Messung: Abstand unter 10 ms)
    CHECK(fuehrung.repositionCount() == 0);
    fuehrung.releaseHold();
}
