/**
 ****************************************************************************************
 * @file   test_LoopInstrumentToene.cpp
 * @brief  Loop: jeder Ton der mitgelieferten Instrumente hat seine Tonhoehe und seine Laenge
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine: die Toene werden gerechnet und nachgezaehlt.
 * Bis S304 (TA1 a) in `test_LoopInstrument.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "LoopOhneEngine.hpp"
#include "PappTon.hpp"
#include "loop/Editing.hpp"
#include "loop/Soundboard.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <map>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Qt-Anwendung fuer einen Fall: der Programmordner, von dem aus das Programm
/// `asset/loop` sucht (das Kit und die mitgelieferten Instrumente).
struct InstrumentApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

using looptest::klaengeOhneEngine;
using looptest::liesWav;
using looptest::repoWurzel;

/// Ein Loop mit einem Instrument-Muster von vier Takten (64 Schritte) in einem Kanal.
Loop notenLoop(std::vector<Note> noten, const QString& instrument = QStringLiteral("organ"))
{
    Loop loop;
    loop.laut = 1.0;
    Muster m;
    m.name = QStringLiteral("M");
    m.art = MusterArt::Instrument;
    m.instrument = instrument;
    m.noten = std::move(noten);
    loop.muster = {m};
    loop.kanaele = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.richte();
    return loop;
}

float spitze(const std::vector<float>& daten)
{
    float groesster = 0.0f;
    for (const float wert : daten) groesster = std::max(groesster, std::abs(wert));
    return groesster;
}

/// Die Periode eines Tons in Abtastwerten, aus der Autokorrelation eines
/// Ausschnitts — die Verschiebung mit der groessten Uebereinstimmung.
int periode(const Klang& klang, int ab, int laenge, int von, int bis)
{
    int beste = von;
    double bestWert = -1e30;
    for (int lag = von; lag <= bis; ++lag)
    {
        double summe = 0.0;
        for (int i = 0; i < laenge; ++i)
            summe += static_cast<double>(klang.daten[static_cast<std::size_t>(2 * (ab + i))]) *
                     klang.daten[static_cast<std::size_t>(2 * (ab + i + lag))];
        if (summe > bestWert)
        {
            bestWert = summe;
            beste = lag;
        }
    }
    return beste;
}

/// Stereo-Werte als WAV mit 16 Bit schreiben (fuer die Hoerproben).
bool schreibeWav(const QString& pfad, const std::vector<float>& daten, int rate)
{
    QFile datei(pfad);
    if (!datei.open(QIODevice::WriteOnly)) return false;
    const auto bytes = static_cast<std::uint32_t>(daten.size() * 2);
    const auto u32 = [&datei](std::uint32_t wert) { datei.write(reinterpret_cast<const char*>(&wert), 4); };
    const auto u16 = [&datei](std::uint16_t wert) { datei.write(reinterpret_cast<const char*>(&wert), 2); };
    datei.write("RIFF");
    u32(36 + bytes);
    datei.write("WAVEfmt ");
    u32(16);
    u16(1);
    u16(2);
    u32(static_cast<std::uint32_t>(rate));
    u32(static_cast<std::uint32_t>(rate) * 4);
    u16(4);
    u16(16);
    datei.write("data");
    u32(bytes);
    for (const float wert : daten)
    {
        const auto ganz = static_cast<std::int16_t>(std::lround(std::clamp(wert, -1.0f, 1.0f) * 32767.0f));
        datei.write(reinterpret_cast<const char*>(&ganz), 2);
    }
    return true;
}

}  // namespace

TEST_SUITE("LoopInstrumentToene")
{
    TEST_CASE("Loop Instrument: jeder gerechnete Ton hat seine Tonhoehe und seine Laenge und endet bei null")
    {
        CHECK(tonHz(69) == doctest::Approx(440.0));
        CHECK(tonHz(57) == doctest::Approx(220.0));
        CHECK(tonName(60) == QStringLiteral("C4"));
        CHECK(tonName(61) == QStringLiteral("C#4"));
        CHECK(tonName(kHoeheMin) == QStringLiteral("A0"));  // seit S132 (S-T1 a) der Umfang eines Klaviers; bis dahin C1
        CHECK(tonName(kHoeheMax) == QStringLiteral("C8"));  // bis dahin C7

        // die mitgelieferten Instrumente: die Dateien unter asset/loop/instruments, nach Titel sortiert
        const InstrumentApp app;  // der Programmordner fuer die Suche nach dem Ordner
        CHECK(QDir(instrumentOrdner()).dirName() == QStringLiteral("instruments"));
        const std::vector<Instrument>& alle = instrumente();
        // sieben allgemeine und sieben fuer House (Wunsch Patrik S110), dazu sechzehn aus
        // Schichten, sieben davon ungewoehnlich, und neunzehn fuer die Genre-Beispiele
        // (Wunsch Patrik S111), sechs gerechnete Drums (Stufe 11f, S117); S123: elf aus Formen,
        // dreizehn aus mitgelieferten Samples, elf Drums mehr (sechs gerechnet, fuenf aus Samples)
        // und drei Besen (S124, Stufe 21d)
        // S178 (34g, KS4 a): neun aus dem Kern `bar`; die Nachbildungen marimba, vibraphone, kalimba heissen synth_<name>
        // S179 (34h, TM4 a): sieben aus dem Kern `membrane`; die Nachbildung conga heisst synth_conga
        REQUIRE(alle.size() == 143);  // S302 (31h-1): grand_piano_glass, grand_piano_glass_thin; S274 (34m-9): alphorn; S273 (34m-9): trombone, trumpet; S262 (GS-4): classical_guitar_6d; S243 (34k-9): harpsichord, concert_harp, classical_guitar, lute, oud; S192 (34j-8): accordion, harmonium, melodica, harmonica; S181 (34i): upright_piano, honky_tonk_piano, electric_grand_piano, clavinet_modal; S157 (31d-8): grand_piano; S133 (Stufe 23g): acht alte als <name>_old, sechs neue (S-G3 a)
        for (std::size_t i = 1; i < alle.size(); ++i)
            CHECK(alle[i - 1].titel.compare(alle[i].titel, Qt::CaseInsensitive) <= 0);
        CHECK(alle.front().titel == QStringLiteral("808 Bass"));  // Ziffern stehen vor Buchstaben
        CHECK(alle.back().titel == QStringLiteral("Xylophone"));
        for (const char* name : {"bass", "guitar", "lead", "organ", "piano", "strings", "violin", "acid_bass",
                                 "chord_stab", "house_organ", "house_piano", "pluck", "sub_bass", "warm_pad",
                                 "bell", "tine_piano", "brass", "flute", "super_saw", "fifth_pad", "overdrive_guitar",
                                 "synth_kalimba", "synth_marimba", "cascade", "siren", "alien_choir", "broken_radio", "ghost",
                                 "growl_bass", "reverse_swell",
                                 "trance_lead", "trance_pluck", "rolling_bass", "hoover", "clavinet", "slap_bass",
                                 "clean_guitar", "muted_guitar", "round_bass", "bass_808", "reese_bass", "upright_bass",
                                 "nylon_guitar", "sax", "synth_vibraphone", "steel_drum", "cowbell", "synth_conga", "clave",
                                 "drum_kick", "drum_tom", "drum_snare", "drum_clap", "drum_hat_closed", "drum_hat_open",
                                 "shape_heart_pad", "shape_rings_choir", "shape_infinity_drone", "shape_gear_bass",
                                 "shape_moon_bass", "shape_star_lead", "shape_bolt_pluck", "shape_flower_flute",
                                 "shape_smiley_keys", "shape_atom_bell", "shape_cat",
                                 "female_choir", "hum_pad", "vocal_lead", "vocal_chop", "harp", "koto",
                                 "dulcimer", "thumb_piano", "shakuhachi", "alto_sax", "alto_flute", "angel_harp",
                                 "wind_voices", "drum_kick_808", "drum_tom_low", "drum_tom_high", "drum_shaker",
                                 "drum_ride", "drum_crash", "drum_kick_punch", "drum_snare_fat", "drum_clap_stack",
                                 "drum_hat_shake", "drum_beatbox_kick", "drum_brush_tap", "drum_brush_slap",
                                 "drum_brush_sweep", "grand_piano", "grand_piano_glass", "grand_piano_glass_thin", "marimba", "xylophone", "vibraphone", "glockenspiel",
                                 "tubular_bells", "celesta", "kalimba", "tine_electric_piano", "reed_electric_piano",
                                 "low_tom", "timpani", "bass_drum", "snare_drum", "tabla", "conga", "bongo", "synth_conga"})
        {
            CAPTURE(name);
            const Instrument* gefunden = findeInstrument(QString::fromLatin1(name));
            REQUIRE(gefunden != nullptr);
            CHECK(gefunden->name == QString::fromLatin1(name));  // ein mitgeliefertes heisst wie seine Datei
            CHECK_FALSE(gefunden->titel.isEmpty());
        }
        CHECK(findeInstrument(QStringLiteral("house_piano"))->titel == QStringLiteral("House Piano"));
        CHECK(findeInstrument(QStringLiteral("tuba")) == nullptr);
        CHECK(findeInstrument(instrumentVorgabe()) != nullptr);  // das Instrument eines neuen Musters gibt es
        CHECK(findeInstrument(QStringLiteral("guitar"))->schichten[0].schwingung == Schwingung::Saite);
        CHECK(findeInstrument(QStringLiteral("strings"))->schichten[0].stimmen == 3);

        for (const Instrument& instrument : alle)
        {
            CAPTURE(instrument.name.toStdString());
            CHECK(findeInstrument(instrument.name) == &instrument);
            // eine bis vier Schichten, alle an; die erste liegt auf der Note und setzt gleich ein
            REQUIRE_FALSE(instrument.schichten.empty());
            CHECK(instrument.schichten.size() <= static_cast<std::size_t>(kSchichtenMax));
            // (die sechs Drums aus Stufe 11f nicht: sie sind fuer die Note C2 gebaut und tragen, wohin
            // der Schlag gehoert, als Transpose — ihre Tonhoehe prueft der Fall „Loop Instrument 11f")
            // (S128, Entscheide Patrik C2 a und C2-G a: Cowbell und Clave sind Aufnahmen, ihr Grundton liegt auf der
            // Note der Loops — 81 und 84 —, nicht auf der Tonhoehe des Schlags; die Werte haelt test_LoopWerte fest)
            const bool schlag = instrument.art == QStringLiteral("drums") || instrument.name == QStringLiteral("cowbell") ||
                                instrument.name == QStringLiteral("clave");
            if (!schlag) CHECK(instrument.schichten[0].versatzHalbtoene == 0);
            CHECK(instrument.schichten[0].einsatzMs == 0.0);
            double laengsterAusklang = 0.0;
            double vibrato = 0.0;
            for (const Schicht& schicht : instrument.schichten)
            {
                CHECK(schicht.an);
                laengsterAusklang = std::max(laengsterAusklang, schicht.ausklangMs);
                vibrato = std::max(vibrato, schicht.vibratoCent);
            }
            // A4, eine halbe Sekunde gehalten: so lang wie die Note und der laengste Ausklang;
            // Sample-Schichten (S123) bekommen ihre Aufnahme vorher aus der WAV-Datei
            looptest::merkeSamplesOhneEngine(instrument);
            // S274 (NT1 a): klingt A4 auf dem Instrument nicht (das Alphorn spielt nur seine Naturtoene), schweigt die Taste,
            // und gerechnet wird die naechste spielbare; ihre Tonhoehe (n · Fis1) prueft test_InstrumentModelsBlech
            const auto spielbar = kernSpielbareTasten(instrument);
            const bool nurNaturtoene = !tasteKlingt(spielbar, 69);
            int probe = 69;
            if (nurNaturtoene)
            {
                for (const auto& t : spielbar)
                    if (std::abs(t.note - 69) < std::abs(probe - 69) || probe == 69) probe = t.note;
                CHECK(spitze(rendereTon(instrument, 69, 500.0, kRate).daten) == 0.0f);
            }
            const Klang ton = rendereTon(instrument, probe, 500.0, kRate);
            const std::int64_t ausklang = std::llround(std::max(5.0, laengsterAusklang) * kRate / 1000.0);
            // die Hammer-Saite (S157, 31d-8: grand_piano) rechnet ihre Laenge selbst — gehalten, dann der
            // Nachklang unter dem Daempfer und die Antwort des Bodens (geprueft in test_LoopHammerTon.cpp)
            const bool hammer = istKernSchicht(instrument.schichten[0]);
            if (hammer)
                CHECK(ton.frames() > 22050);
            else
                CHECK(ton.frames() == 22050 + ausklang);
            const float groesster = spitze(ton.daten);
            MESSAGE(instrument.titel.toStdString() << ": A4, " << ton.frames() << " Abtastwerte, Spitze "
                                                   << std::to_string(groesster));
            CHECK(groesster > 0.05f);
            // Seit Stufe 27c steht das Volume der Instrumente auf dem Bezug (LL2 a; die Lautheit haelt
            // test_LoopPegel.cpp fest), der Schutz vor Uebersteuern sitzt am Ausgang (LL7 a) — eine
            // Spitze ueber 0,75 ist dort kein Fehler mehr. Die Drums bleiben bis Stufe 27d, wie sie sind.
            // S179 (34h-6): die Kit-Trommeln des Kerns `membrane` stehen wie jedes Kern-Instrument auf dem Bezug (Spitze um
            // 2 bei ff); leiser macht sie das Volume ihres Kits (modelled_drums: Bassdrum 0,42) — die Grenze gilt ihnen nicht
            const bool drum = instrument.art == QLatin1String("drums") &&
                              !(istKernSchicht(instrument.schichten[0]) && instrument.schichten[0].kernName == QStringLiteral("membrane"));
            if (drum) CHECK(groesster <= 0.75f);
            bool endlich = true;
            bool beideGleich = true;
            for (std::size_t i = 0; i + 1 < ton.daten.size(); i += 2)
            {
                if (!std::isfinite(ton.daten[i])) endlich = false;
                if (ton.daten[i] != ton.daten[i + 1]) beideGleich = false;
            }
            CHECK(endlich);
            // beide Seiten gleich — ausser eine Schicht steht mit Pan zur Seite oder spielt Stereo XY
            // (S123: Instrumente aus Formen, etwa Rings Choir und Atom Bell), oder die Hammer-Saite klingt
            // durch einen Koerper mit Hoerorten links und rechts (31c-7; S244: Harfe, Cembalo, Laute, Oud haben einen
            // Hoerort und klingen auf beiden Seiten gleich — die Zahl der Hoerorte steht im Koerper, nicht im Test)
            const bool stereo = std::any_of(instrument.schichten.begin(), instrument.schichten.end(), [](const Schicht& s) {
                if (s.pan != 0.0 || s.stereoXY) return true;
                if (!istKernSchicht(s) || s.koerper.isEmpty()) return false;
                const std::shared_ptr<const BodenImKlang> boden = bodenVon(s.koerper);
                return boden && boden->links != boden->rechts;
            });
            CHECK(beideGleich == !stereo);
            // der Klang endet bei null: kein Knacken am Ende
            CHECK(std::abs(ton.daten[ton.daten.size() - 2]) < 0.002f);
            // die Tonhoehe: 440 Hz sind 100,2 Abtastwerte je Schwingung — mit Vibrato schwankt
            // sie um so viele Cent, wie das Instrument angibt (die Sirene: 100)
            const double schwankung = std::exp2(std::max(vibrato, 20.0) / 1200.0);
            // S178 (34g): die Stabspiele des Kerns `bar` sind unharmonisch (Glockenspiel und Celesta 1 : 2,76 : 5,40), die
            // Roehrenglocken klingen eine Oktave unter Mode 4 (IC) — die Periode passt dort nicht; geprueft wird am Ton,
            // dass die erste Mode liegt, wo der Kern sie hinlegt (f_1 = f_Note · fundamentalRatio), eine Oktave tiefer halb so hoch
            const bool stabspiel = istKernSchicht(instrument.schichten[0]) && instrument.schichten[0].kernName == QStringLiteral("bar");
            if (stabspiel)
            {
                const lumi::core_models::tonebar::ToneBarPerformance spiel = lumi::core_models::tonebar::performanceFrom(instrument.schichten[0].kernWerte);
                const auto ersteMode = [&](const Klang& k, int note) {
                    const double f1 = 440.0 * std::exp2((note - 69) / 12.0) *
                                      lumi::core_models::valueAtNote(spiel.fundamentalPerNote, std::clamp(note, spiel.noteMin, spiel.noteMax), lumi::core_models::Scale::Linear);
                    double besteF = f1, besterBetrag = -1.0;
                    const std::size_t ab = 2400, n = 16384;
                    for (double f = 0.95 * f1; f <= 1.05 * f1; f *= 1.0005)
                    {
                        std::complex<double> s(0.0, 0.0);
                        for (std::size_t i = 0; i < n && 2 * (ab + i) < k.daten.size(); ++i)
                        {
                            const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n));
                            s += w * k.daten[2 * (ab + i)] * std::polar(1.0, -2.0 * std::numbers::pi * f * static_cast<double>(ab + i) / kRate);
                        }
                        if (std::abs(s) > besterBetrag)
                        {
                            besterBetrag = std::abs(s);
                            besteF = f;
                        }
                    }
                    return 1200.0 * std::log2(besteF / f1);
                };
                CHECK(std::abs(ersteMode(ton, 69)) < 15.0);
                CHECK(std::abs(ersteMode(rendereTon(instrument, 57, 500.0, kRate), 57)) < 15.0);
            }
            // S179 (34h): die Trommeln des Kerns `membrane` spielen einen Ton fuer die ganze Rolle (die Note waehlt nichts) —
            // die Pauke legt ihre (1,1) auf die Note in ihrem Umfang C3–G3; beides prueft test_InstrumentModelsMembran am Kern
            // (A4 und A3 liegen ausserhalb, die Periode passt dort nicht)
            const bool trommel = istKernSchicht(instrument.schichten[0]) && instrument.schichten[0].kernName == QStringLiteral("membrane");
            if (!schlag && !trommel && !nurNaturtoene &&
                !(stabspiel && (instrument.name == QStringLiteral("glockenspiel") || instrument.name == QStringLiteral("celesta") ||
                                instrument.name == QStringLiteral("tubular_bells"))))
            {
                const int p = periode(ton, 6000, 4000, 80, 125);
                CHECK(p >= std::floor(100.2 / schwankung) - 1);
                CHECK(p <= std::ceil(100.2 * schwankung) + 1);
                // eine Oktave tiefer die doppelte Periode
                const Klang tief = rendereTon(instrument, 57, 500.0, kRate);
                const int pTief = periode(tief, 6000, 4000, 160, 250);
                CHECK(pTief >= std::floor(200.5 / schwankung) - 1);
                CHECK(pTief <= std::ceil(200.5 * schwankung) + 1);
            }
            // derselbe Aufruf ergibt dieselben Werte
            CHECK(rendereTon(instrument, probe, 500.0, kRate).daten == ton.daten);
            // die Raender des Umfangs und eine andere Abtastrate rechnen ohne Unsinn
            for (const int hoehe : {kHoeheMin, kHoeheMax})
            {
                const Klang rand = rendereTon(instrument, hoehe, 200.0, 48000);
                CHECK(rand.frames() > 9600);
                bool randEndlich = true;
                for (const float wert : rand.daten)
                    if (!std::isfinite(wert)) randEndlich = false;
                CHECK(randEndlich);
                if (drum) CHECK(spitze(rand.daten) <= 0.9f);
            }
        }
        // eine laengere Note ist ein laengerer Klang; ohne Dauer oder Rate gibt es keinen
        CHECK(rendereTon(alle[0], 60, 1000.0, kRate).frames() > rendereTon(alle[0], 60, 500.0, kRate).frames());
        CHECK(rendereTon(alle[0], 60, 0.0, kRate).frames() == 0);
        CHECK(rendereTon(alle[0], 60, 500.0, 0).frames() == 0);
        // hoechstens `kTonMaxSekunden`
        CHECK(rendereTon(*findeInstrument(QStringLiteral("organ")), 60, 60000.0, 8000).frames() ==
              static_cast<std::int64_t>(kTonMaxSekunden * 8000));
    }
}
