/**
 ****************************************************************************************
 * @file   test_LoopWellenform.cpp
 * @brief  Loop: ein Clip als Wellenform (docs/audio/Spielweisen_Konzept.md §4.4,
 *         Stufe 30a; Entscheide F3 a, WX3 a, WX4 a, WX5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine; die mitgelieferten Instrumente
 * brauchen eine `QCoreApplication`. Gerechnet an den Beispielen `effects_demo`
 * (Clips mit Echo, Hall und Drive, ein Fader +4,5 dB, Lautstaerke 0,3) und
 * `tabs_demo` (Saiten). Geprueft: ein Clip gleicht Bit fuer Bit dem, was der
 * Klangerzeuger live an derselben Stelle rechnet; Fader und Lautstaerke des
 * Loops wirken nach den Effekten und lassen sich danach wieder dazugeben
 * (WX5 a); der Nachklang klingt aus, ohne zum Anfang umzuspringen, und endet in
 * Stille; ein Loop-Clip des Composers wiederholt den Durchlauf wie die
 * Tonfuehrung; Fortschritt und Abbruch. Der letzte Fall meldet nur die
 * Rechenzeit.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Articulation.hpp"
#include "loop/Waveform.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct WellenApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

Loop beispiel(const char* datei)
{
    Loop loop;
    REQUIRE(loadLoop(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/") + QLatin1String(datei)), loop));
    return loop;
}

std::shared_ptr<const Sounds> klaengeFuer(const Loop& loop, const InstrumentLookup& saiten)
{
    return std::make_shared<const Sounds>(looptest::klaengeOhneEngine(plane(loop, kRate, saiten)));
}

/// `frames` Abtastwerte ab `stelle` durch den Klangerzeuger, in Bloecken wie im Mixer.
std::vector<float> live(const Loop& loop, const InstrumentLookup& saiten, std::int64_t stelle, std::int64_t frames)
{
    SoundGenerator erzeuger;
    erzeuger.setProgram(buildProgram(loop, kRate, klaengeFuer(loop, saiten), saiten));
    erzeuger.setPosition(stelle);
    std::vector<float> daten(2 * static_cast<std::size_t>(frames));
    for (std::int64_t ab = 0; ab < frames; ab += kEffectFrames)
        erzeuger.render(daten.data() + 2 * ab, static_cast<int>(std::min<std::int64_t>(kEffectFrames, frames - ab)));
    return daten;
}

/// Der Loop, wie er live nur diesen Clip spielt: die anderen Kanaele aus, im Kanal nur er.
Loop nurDieser(const Loop& loop, ClipPlace ort, bool mitFaderUndLaut)
{
    Loop allein = loop;
    for (std::size_t k = 0; k < allein.channels.size(); ++k)
        if (static_cast<int>(k) != ort.channel) allein.channels[k].an = false;
    Channel& kanal = allein.channels[static_cast<std::size_t>(ort.channel)];
    std::erase_if(kanal.clips, [&](const LoopClip& c) { return c.startBar != ort.startBar; });
    if (!mitFaderUndLaut)
    {
        kanal.gainDb = 0.0;
        allein.loudness = 1.0;
    }
    return allein;
}

std::int64_t anfangVon(const Loop& loop, ClipPlace ort)
{
    return std::llround(ort.startBar * loop.stepsPerBar() * plane(loop, kRate).stepFrames);
}

double groessterBetrag(const std::vector<float>& daten, std::size_t vonFrame, std::size_t bisFrame)
{
    double spitze = 0.0;
    for (std::size_t i = 2 * vonFrame; i < std::min(daten.size(), 2 * bisFrame); ++i)
        spitze = std::max(spitze, static_cast<double>(std::abs(daten[i])));
    return spitze;
}

}  // namespace

TEST_SUITE("Loop Wellenform")
{
    TEST_CASE("Loop Wellenform 30a: ein Clip allein — Bit fuer Bit wie live, der Nachklang klingt aus und endet in Stille")
    {
        WellenApp app;
        const Loop loop = beispiel("effects_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        const ClipPlace echo{2, 4};  // Keys, Piano stabs mit Echo
        REQUIRE(findClip(loop, echo) >= 0);
        REQUIRE(loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))].effectsActive());

        const std::optional<Loop> fassung = clipVersion(loop, echo, saiten);
        REQUIRE(fassung.has_value());
        CHECK(fassung->loudness == 1.0);
        CHECK(fassung->channels.front().gainDb == 0.0);
        CHECK(fassung->channels.front().clips.size() == 1);
        CHECK(fassung->pattern.size() == 2);  // sein Muster und das leere dahinter
        // der Durchlauf reicht ueber den laengsten Nachklang hinter dem Ende des Clips hinaus
        const double msJeTakt = loop.passMs() / loop.passBars();
        const LoopClip& echoClip = loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))];
        CHECK(fassung->passMs() > (echo.startBar + loop.clipBars(echoClip)) * msJeTakt + kTailMaxMs);

        const std::optional<Waveform> welle =
            computeClip(loop, echo, kRate, klaengeFuer(*fassung, saiten), saiten);
        REQUIRE(welle.has_value());
        CHECK(welle->rate == kRate);
        const LoopClip& clip = loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))];
        const double schritt = plane(loop, kRate).stepFrames;
        CHECK(welle->clipFrames ==
              std::llround((echo.startBar + loop.clipBars(clip)) * loop.stepsPerBar() * schritt) -
                  anfangVon(loop, echo));

        // --- Bit fuer Bit, was live nur dieser Clip spielt (Fader 0 dB, Lautstaerke 1)
        const std::vector<float> vergleich = live(nurDieser(loop, echo, false), saiten, anfangVon(loop, echo), welle->clipFrames);
        REQUIRE(welle->sound.frames() >= welle->clipFrames);
        CHECK(std::equal(vergleich.begin(), vergleich.end(), welle->sound.data.begin()));
        CHECK(groessterBetrag(vergleich, 0, static_cast<std::size_t>(welle->clipFrames)) > 0.01);

        // --- der Nachklang: das Echo klingt hinter dem Ende weiter, dann ist es still
        CHECK_FALSE(welle->tailTruncated);
        CHECK(welle->sound.frames() > welle->clipFrames + kRate / 10);
        CHECK(welle->sound.frames() < welle->clipFrames + std::int64_t{kTailMaxMs} * kRate / 1000);
        const auto clipEnde = static_cast<std::size_t>(welle->clipFrames);
        CHECK(groessterBetrag(welle->sound.data, clipEnde, clipEnde + kRate / 20) > 1e-3);
        // dieselbe Fassung live in einem Zug eine Sekunde weiter: bis zum Ende gleich, dahinter
        // kommt nichts mehr ueber die Grenze
        const std::int64_t weiter = welle->sound.frames() + kRate;
        const std::vector<float> durch = live(*fassung, saiten, anfangVon(loop, echo), weiter);
        CHECK(std::equal(welle->sound.data.begin(), welle->sound.data.end(), durch.begin()));
        CHECK(groessterBetrag(durch, static_cast<std::size_t>(welle->sound.frames()), static_cast<std::size_t>(weiter)) <
              std::pow(10.0, kTailSilenceDb / 20.0));

        // --- den Clip gibt es nicht
        CHECK_FALSE(clipVersion(loop, ClipPlace{2, 5}, saiten).has_value());
        CHECK_FALSE(computeClip(loop, ClipPlace{9, 0}, kRate, klaengeFuer(*fassung, saiten), saiten).has_value());
    }

    TEST_CASE("Loop Wellenform 30a, WX5 a: Fader und Lautstaerke des Loops wirken nach dem Drive — live = Welle mal beide")
    {
        WellenApp app;
        const Loop loop = beispiel("effects_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        const ClipPlace acid{1, 16};  // Bass, Acid mit Drive; der Kanal +4,5 dB, der Loop 0,3
        REQUIRE(findClip(loop, acid) >= 0);
        REQUIRE(loop.channels[1].gainDb != 0.0);
        REQUIRE(loop.loudness < 1.0);
        const std::optional<Loop> fassung = clipVersion(loop, acid, saiten);
        REQUIRE(fassung.has_value());
        const std::optional<Waveform> welle = computeClip(loop, acid, kRate, klaengeFuer(*fassung, saiten), saiten);
        REQUIRE(welle.has_value());

        // live mit Fader und Lautstaerke: genau der Bus mal (Fader mal Lautstaerke)
        const std::vector<float> mit = live(nurDieser(loop, acid, true), saiten, anfangVon(loop, acid), welle->clipFrames);
        const auto faktor = static_cast<float>(loop.channels[1].gainFactor() * loop.loudness);
        std::size_t anders = 0;
        for (std::size_t i = 0; i < mit.size(); ++i)
            if (mit[i] != welle->sound.data[i] * faktor) ++anders;
        CHECK(anders == 0);
        // und der Drive hat zu tun: die Welle ist nicht bloss das Signal, kleiner gemacht
        CHECK(groessterBetrag(welle->sound.data, 0, static_cast<std::size_t>(welle->clipFrames)) > 0.05);
    }

    TEST_CASE("Loop Wellenform FZ8 a: Saiten — der Clip allein spielt die Toene, die er im Loop spielt")
    {
        WellenApp app;
        Loop loop = beispiel("tabs_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        // Let ring an jeder Note: ein Ton klingt, bis die naechste Note auf seiner Saite
        // beginnt — ohne die gaebe es hinter dem Ende nichts (jede Note endet mit sich)
        for (Pattern& m : loop.pattern)
            for (Note& n : m.notes) n.articulations |= kLetRing;
        // der erste Clip, dessen Muster ein Instrument mit Saiten spielt
        std::optional<ClipPlace> mitSaiten;
        for (std::size_t k = 0; k < loop.channels.size() && !mitSaiten; ++k)
        {
            const std::vector<ClipTones> toene = tonesInChannel(loop, k, saiten);
            for (std::size_t c = 0; c < toene.size(); ++c)
                if (!toene[c].empty())
                {
                    mitSaiten = ClipPlace{static_cast<int>(k), loop.channels[k].clips[c].startBar};
                    break;
                }
        }
        REQUIRE(mitSaiten.has_value());
        const std::optional<Loop> fassung = clipVersion(loop, *mitSaiten, saiten);
        REQUIRE(fassung.has_value());
        const std::optional<Waveform> welle =
            computeClip(loop, *mitSaiten, kRate, klaengeFuer(*fassung, saiten), saiten);
        REQUIRE(welle.has_value());
        CHECK(welle->sound.frames() >= welle->clipFrames);
        // FZ8 a (S259, ersetzt den Durchlauf mit Platz aus 30a fuer die Saiten): jeder Ton traegt sein Ende aus dem ganzen
        // Loop (`:e<ms>`) — die letzten Toene daempft die erste Note der naechsten Runde wie live; im Clip allein ohne
        // diese Toene klaengen sie ueber die Naht (Gegenprobe ohne Auskunft beim Fassen)
        const QStringList imLoop = loop.soundNames(saiten);
        const QStringList allein = fassung->soundNames(saiten);
        int fremd = 0;
        for (const QString& name : allein)
            if (!imLoop.contains(name)) ++fremd;
        CHECK(fremd == 0);
        const std::optional<Loop> ohne = clipVersion(loop, *mitSaiten, {});
        REQUIRE(ohne.has_value());
        int fremdOhne = 0;
        for (const QString& name : ohne->soundNames(saiten))
            if (!imLoop.contains(name)) ++fremdOhne;
        CHECK(fremdOhne > 0);
        MESSAGE("tabs_demo, Kanal " << mitSaiten->channel << " Takt " << mitSaiten->startBar << ": Clip "
                                    << welle->clipFrames << " Frames, Nachklang "
                                    << (welle->sound.frames() - welle->clipFrames) * 1000 / kRate << " ms; ohne FZ8 a "
                                    << fremdOhne << " Toene mit anderem Ende");
    }

    TEST_CASE("Loop Wellenform 30a, WX3 a: ein Loop-Clip des Composers — Versatz, Laenge, der Durchlauf wiederholt sich")
    {
        WellenApp app;
        const Loop loop = beispiel("effects_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        const auto klaenge = klaengeFuer(loop, saiten);
        const std::int64_t durchlauf = plane(loop, kRate, saiten).passFrames;
        REQUIRE(durchlauf > 0);
        const double durchlaufMs = 1000.0 * static_cast<double>(durchlauf) / kRate;

        // anderthalb Durchlaeufe ab dem Anfang: Bit fuer Bit, was der Klangerzeuger dort spielt
        const std::optional<Waveform> vorn = computeExcerpt(loop, 0.0, durchlaufMs * 1.5, kRate, klaenge, saiten);
        REQUIRE(vorn.has_value());
        CHECK(vorn->sound.frames() == std::llround(durchlaufMs * 1.5 * kRate / 1000.0));
        CHECK(vorn->clipFrames == vorn->sound.frames());
        const std::vector<float> vergleich = live(loop, saiten, 0, vorn->sound.frames());
        CHECK(vorn->sound.data == vergleich);

        // ein Versatz von einem Durchlauf und einer Sekunde ist derselbe wie von einer Sekunde
        const std::optional<Waveform> eine = computeExcerpt(loop, 1000.0, 2000.0, kRate, klaenge, saiten);
        const std::optional<Waveform> runde =
            computeExcerpt(loop, durchlaufMs + 1000.0, 2000.0, kRate, klaenge, saiten);
        REQUIRE(eine.has_value());
        REQUIRE(runde.has_value());
        CHECK(eine->sound.data == runde->sound.data);
        CHECK(eine->sound.data == live(loop, saiten, kRate, eine->sound.frames()));

        CHECK_FALSE(computeExcerpt(loop, 0.0, 0.0, kRate, klaenge, saiten).has_value());
    }

    TEST_CASE("Loop Wellenform 30a: Fortschritt bis 1, Abbruch gibt nichts")
    {
        WellenApp app;
        const Loop loop = beispiel("effects_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        const ClipPlace echo{2, 4};
        const auto klaenge = klaengeFuer(*clipVersion(loop, echo, saiten), saiten);

        std::vector<double> stand;
        REQUIRE(computeClip(loop, echo, kRate, klaenge, saiten, [&](double s) {
                    stand.push_back(s);
                    return true;
                }).has_value());
        REQUIRE(stand.size() > 2);
        CHECK(std::is_sorted(stand.begin(), stand.end()));
        CHECK(stand.back() == 1.0);

        int gefragt = 0;
        CHECK_FALSE(computeClip(loop, echo, kRate, klaenge, saiten, [&](double) { return ++gefragt < 3; }).has_value());
        CHECK(gefragt == 3);
        CHECK_FALSE(computeExcerpt(loop, 0.0, 5000.0, kRate, klaengeFuer(loop, saiten), saiten,
                                     [](double) { return false; })
                        .has_value());
    }

    TEST_CASE("Loop Wellenform 30a Messung: Rechenzeit eines Clips und eines Loop-Clips (meldet nur Zahlen)")
    {
        WellenApp app;
        const Loop loop = beispiel("tabs_demo.lvloop");
        const InstrumentLookup saiten = instrumentInfo();
        const auto klaenge = klaengeFuer(loop, saiten);
        const double durchlaufMs = loop.passMs();
        QElapsedTimer uhr;
        uhr.start();
        const std::optional<Waveform> ganz = computeExcerpt(loop, 0.0, durchlaufMs, kRate, klaenge, saiten);
        const qint64 msGanz = uhr.elapsed();
        REQUIRE(ganz.has_value());
        MESSAGE("tabs_demo, ein Durchlauf " << std::llround(durchlaufMs) << " ms Ton in " << msGanz
                                            << " ms gerechnet (ohne die Toene selbst)");
    }
}
