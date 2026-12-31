/**
 ****************************************************************************************
 * @file   test_LoopBowListening.cpp
 * @brief  Tool of stage 36-10f: the listening list of the bowed instruments
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without its variables the case only reports.
 *
 * - `LUMIVIZ_36_10F_WAV=<folder of the list at the listening place>` writes the list and places it in the repo (AU3-1 a): per
 *   instrument three registers and three strengths, the ways of the bow, the sections, `bowed_strings_demo`.
 * - `LUMIVIZ_36_10F_RECORDINGS=<folder of the recordings of class 3>` is needed as well: single notes from TinySOL (CC BY 4.0,
 *   DOI 10.5281/zenodo.3685367) and from VSCO 2 CE (CC0). TU-Note is not used, its licence (CC BY-ND) allows no changes.
 *   The octaves of the file names were measured (VSCO counts most of them one octave lower than MIDI 60 = C4).
 * - With `LUMIVIZ_LOCAL_INSTRUMENTS=1` a second list for the double bass is written next to it. It is **not** placed in the repo:
 *   nothing of the double bass goes there until the licence of its body is settled (BO16 a, 36-10d).
 *
 * Every sound is computed as in the program (planning and compute core, bundled files). Starts from the project root.
 ****************************************************************************************
 */
#include <doctest.h>

#include "ListeningListWriter.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace lumi::loop;
using hoerliste::fadeOut;
using hoerliste::kBefore;
using hoerliste::kRate;
using hoerliste::ListText;
using hoerliste::ListWriter;
using hoerliste::loudnessAt;
using hoerliste::recorded;

namespace
{

struct Strength
{
    const char* name;
    int level;           ///< dB
    double vibratoCent;  ///< as in the recordings (6 to 15 cents, rising with the strength)
};
constexpr Strength kPp{"pp", -18, 8.0}, kMf{"mf", -9, 10.0}, kFf{"ff", 0, 14.0};

struct Lanes
{
    double vibratoCent = 0.0;
    double contact = 1.0;  ///< 0 tasto, 1 ordinary, 2 ponticello
    bool mute = false;
};

/// `seconds` of the notes as in the program; the first step lies `kBefore` after the start.
std::vector<float> play(const QString& instrument, std::vector<Note> notes, const Lanes& lanes, double seconds)
{
    Loop loop;
    loop.bpm = 120.0;
    Pattern m;
    m.name = QStringLiteral("Note");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 4;
    m.notes = std::move(notes);
    if (lanes.vibratoCent > 0.0) m.timeLanes.from(ControlLane::Vibrato) = {{0.0, lanes.vibratoCent}};
    if (lanes.contact != 1.0) m.timeLanes.switchControl.push_back({QStringLiteral("contact"), {{0.0, lanes.contact}}});
    if (lanes.mute) m.timeLanes.switchControl.push_back({QStringLiteral("mute"), {{0.0, 1.0}}});
    loop.pattern = {m};
    loop.channels = {{m.name, true, {{m.name, 1, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kRate, instrumentInfo());
    REQUIRE_FALSE(procedure.voices.empty());
    const Sounds sounds = looptest::soundsWithoutEngine(procedure);
    for (const auto& s : sounds) REQUIRE(s != nullptr);
    const auto from = static_cast<std::size_t>(std::llround((2.0 - kBefore) * kRate));  // one bar = 2 s
    const auto number = static_cast<std::size_t>(std::llround(seconds * kRate));
    std::vector<float> all(2 * (from + number), 0.0f);
    compute(procedure, sounds, 0, static_cast<int>(from + number), all.data());
    std::vector<float> out(all.begin() + static_cast<std::ptrdiff_t>(2 * from), all.end());
    fadeOut(out, 0.05);
    return out;
}

/// What the lists say about themselves.
ListText listText(const QString& title)
{
    return {title,
            QStringLiteral("Klingen Lagen, Staerken und Spielweisen nach dem Instrument, auch gegen Aufnahmen; Col legno (ohne Quelle fuer die Lautstaerke)"),
            QJsonObject{{QStringLiteral("modell"), QStringLiteral("LumiViz, Kern bowedString, mitgeliefertes Instrument")},
                         {QStringLiteral("tinysol"), QStringLiteral("Aufnahme, TinySOL 6.0 (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz; CC BY 4.0, "
                                                                    "DOI 10.5281/zenodo.3685367), gekuerzt, ausgeblendet, Rate und Pegel angeglichen")},
                         {QStringLiteral("vsco"), QStringLiteral("Aufnahme, VSCO 2 CE (CC0), gekuerzt, ausgeblendet, Rate und Pegel angeglichen")}},
            "LUMIVIZ_36_10F_WAV=<Ordner> LUMIVIZ_36_10F_RECORDINGS=<Klasse 3 - Bogen-Saite> LumiViz.IntegrationTests --test-case=\"Loop bow 36-10f*\""};
}

struct Register
{
    int key;
    const char* file;  ///< TinySOL, `%1` = the strength
};

struct Player
{
    QString name, title;
    std::vector<Register> registers;  ///< low, middle, high; no open strings
    int way;                          ///< the key of the ways of the bow, as in the loop of nuances
    std::vector<int> together;        ///< what sounds with it in the double stop or divided chord
    QString pizzicato, spiccato, tremolo;  ///< VSCO at the key `way`; empty = no recording
};

const QString kArco = QStringLiteral("arco");
const QString kModel = QStringLiteral("modell");

/// Registers and strengths: in the middle at every strength and outside at mf against the recording, otherwise alone.
void registers(ListWriter& list, const Player& p, const QDir& recordings)
{
    for (std::size_t i = 0; i < p.registers.size(); ++i)
        for (const Strength& s : {kPp, kMf, kFf})
        {
            const Register& r = p.registers[i];
            const QString strength = QLatin1String(s.name);
            const QString id = list.sound(QStringLiteral("%1_%2_%3").arg(p.name).arg(r.key).arg(strength),
                                          play(p.name, {Note{0, 20, r.key, loudnessAt(s.level)}}, Lanes{s.vibratoCent}, 3.2), p.title, r.key, strength, kArco, kModel);
            if (i != 1 && s.level != kMf.level)
            {
                list.single(id, QStringLiteral("Klingt es nach %1 im %2?").arg(p.title, strength));
                continue;
            }
            const QString recording =
                list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, QStringLiteral("TinySOL_Strings/") + QString::fromLatin1(r.file).arg(strength), 2.8, 0.3),
                           p.title, r.key, strength, kArco, QStringLiteral("tinysol"));
            list.pair(id, recording, QStringLiteral("Welcher Klang ist die bessere %1 im %2 (Klangfarbe, vom Raum abgesehen)?").arg(p.title, strength));
        }
}

void ways(ListWriter& list, const Player& p, const QDir& recordings, bool section)
{
    const double v = loudnessAt(kMf.level);
    const int b = p.way;
    const QString mf = QLatin1String(kMf.name);
    const auto model = [&](const QString& way, std::vector<Note> notes, const Lanes& lanes, double seconds) {
        return list.sound(p.name + QLatin1Char('_') + way, play(p.name, std::move(notes), lanes, seconds), p.title, b, mf, way, kModel);
    };
    const auto single = [&](const QString& way, std::vector<Note> notes, const Lanes& lanes, const QString& prompt) {
        list.single(model(way, std::move(notes), lanes, 3.2), prompt);
    };
    const auto note = [&](int step, int length, int key, int articulations) {
        Note n{step, length, key, v};
        n.articulations = articulations;
        return n;
    };
    const auto four = [&](int articulation) {
        std::vector<Note> n;
        for (const int step : {0, 4, 8, 12}) n.push_back(note(step, 2, b, articulation));
        return n;
    };
    const Lanes vibrato{kMf.vibratoCent};
    // the three with recordings: one stroke against one stroke
    const auto against = [&](const QString& way, const QString& file, int length, int articulation, double seconds, const QString& alone) {
        if (file.isEmpty())
        {
            single(way, length > 4 ? std::vector<Note>{note(0, length, b, articulation)} : four(articulation), Lanes{}, alone);
            return;
        }
        const QString id = model(way, {note(0, length, b, articulation)}, Lanes{}, seconds);
        const QString recording = list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, QStringLiteral("VSCO-2-CE_Strings/") + file, seconds, 0.05), p.title, b, mf,
                                             way, QStringLiteral("vsco"));
        list.pair(id, recording, QStringLiteral("Welcher Klang ist das bessere %1 (vom Raum abgesehen)?").arg(way));
    };
    against(QStringLiteral("pizzicato"), p.pizzicato, 2, kPizzicato, 1.2, QStringLiteral("Klingt es nach Pizzicato (gezupft, rund, kurz)?"));
    against(QStringLiteral("spiccato"), p.spiccato, 1, kSpiccato, 1.2, QStringLiteral("Klingt es nach Spiccato (springender Bogen)?"));
    against(QStringLiteral("tremolo"), p.tremolo, 20, kTremolo, 2.8, QStringLiteral("Klingt es nach Tremolo (schnelle kurze Striche)?"));

    single(QStringLiteral("legato"), {note(0, 6, b, 0), note(6, 6, b + 2, kLegato), note(12, 8, b + 4, kLegato)}, vibrato,
           QStringLiteral("Klingen die drei Toene auf einem Bogen gebunden?"));
    single(QStringLiteral("ponticello"), {note(0, 20, b, 0)}, Lanes{0.0, 2.0}, QStringLiteral("Klingt es nach sul ponticello (am Steg, glasig, viele Obertoene)?"));
    single(QStringLiteral("daempfer"), {note(0, 20, b, 0)}, Lanes{kMf.vibratoCent, 1.0, true}, QStringLiteral("Klingt es nach einem Daempfer auf dem Steg (verschleiert, ohne Schaerfe)?"));
    std::vector<Note> chord{note(0, 20, b, 0)};
    for (const int key : p.together) chord.push_back(note(0, 20, key, 0));
    single(section ? QStringLiteral("geteilt") : QStringLiteral("doppelgriff"), chord, vibrato,
           section ? QStringLiteral("Klingt es nach einer Gruppe, die sich den Akkord teilt?") : QStringLiteral("Klingt es nach einem Doppelgriff auf einem Instrument?"));
    if (section) return;
    single(QStringLiteral("slide"), {note(0, 8, b, 0), note(8, 12, b + 4, kSlide)}, Lanes{}, QStringLiteral("Klingt der Rutscher der linken Hand glaubhaft?"));
    single(QStringLiteral("tasto"), {note(0, 20, b, 0)}, Lanes{0.0, 0.0}, QStringLiteral("Klingt es nach sul tasto (ueber dem Griffbrett, weich, hauchig)?"));
    single(QStringLiteral("col_legno"), four(kColLegno), Lanes{}, QStringLiteral("Klingt es nach col legno (die Bogenstange schlaegt auf die Saite)?"));
    single(QStringLiteral("vibrato"), {note(0, 20, b, 0)}, Lanes{30.0}, QStringLiteral("Klingt das starke Vibrato nach einer Spielerin oder einem Spieler?"));
}

/// A section: soft and loud in the middle (mf and the size are in `ensemble_36`), then its ways.
void sectionOf(ListWriter& list, const Player& p, const QDir& recordings)
{
    for (const Strength& s : {kPp, kFf})
    {
        const QString strength = QLatin1String(s.name);
        list.single(list.sound(QStringLiteral("%1_%2_%3").arg(p.name).arg(p.way).arg(strength),
                               play(p.name, {Note{0, 20, p.way, loudnessAt(s.level)}}, Lanes{s.vibratoCent}, 3.2), p.title, p.way, strength, kArco, kModel),
                    QStringLiteral("Klingt es nach einer Gruppe von Streichern im %1?").arg(strength));
    }
    ways(list, p, recordings, true);
}

}  // namespace

TEST_CASE("Loop bow 36-10f: listening list of the bowed instruments (LUMIVIZ_36_10F_WAV) - registers, strengths, ways, sections, against recordings")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_36_10F_WAV"), source = qEnvironmentVariable("LUMIVIZ_36_10F_RECORDINGS");
    if (target.isEmpty() || source.isEmpty())
    {
        MESSAGE("LUMIVIZ_36_10F_WAV or LUMIVIZ_36_10F_RECORDINGS not set — no listening samples");
        return;
    }
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    const QCoreApplication app(argc, argv);
    const QDir recordings(source);
    REQUIRE(recordings.exists());

    ListWriter list;
    for (const Player& p :
         {Player{QStringLiteral("violin"), QStringLiteral("Violine"),
                 {{57, "Violin/ordinario/Vn-ord-A3-%1-4c-N.wav"}, {72, "Violin/ordinario/Vn-ord-C5-%1-2c-N.wav"}, {81, "Violin/ordinario/Vn-ord-A5-%1-1c-N.wav"}}, 72, {64},
                 QStringLiteral("Solo Violin/Pizz/LLVln_Pizz_C5_f_RR1.wav"), QStringLiteral("Solo Violin/spic/LLVln_spic_C4_v2_rr1.wav"),
                 QStringLiteral("Solo Violin/Trem/LLVln_trem_C4_v2_rr1.wav")},
          Player{QStringLiteral("viola"), QStringLiteral("Viola"),
                 {{50, "Viola/ordinario/Va-ord-D3-%1-4c-N.wav"}, {67, "Viola/ordinario/Va-ord-G4-%1-2c-N.wav"}, {74, "Viola/ordinario/Va-ord-D5-%1-1c-N.wav"}}, 65, {57}, {}, {}, {}},
          Player{QStringLiteral("cello"), QStringLiteral("Cello"),
                 {{38, "Violoncello/ordinario/Vc-ord-D2-%1-4c-N.wav"}, {55, "Violoncello/ordinario/Vc-ord-G3-%1-2c-N.wav"}, {62, "Violoncello/ordinario/Vc-ord-D4-%1-1c-N.wav"}},
                 53, {45}, {}, {}, {}}})
    {
        registers(list, p, recordings);
        ways(list, p, recordings, false);
    }
    for (const Player& p :
         {Player{QStringLiteral("violin_section"), QStringLiteral("Violinen"), {}, 72, {64, 79}, QStringLiteral("Violin Section/Pizz/VlnEns_Pizz_C4_v2_rr1.wav"),
                 QStringLiteral("Violin Section/Spic/VlnEns_Spic_C4_v2_rr1.wav"), QStringLiteral("Violin Section/Trem/VlnEns_Trem_C4_v2.wav")},
          Player{QStringLiteral("viola_section"), QStringLiteral("Violen"), {}, 72, {64, 57}, QStringLiteral("Viola Section/pizz/ViolaEns_pizz_C4_v2_rr1.wav"),
                 QStringLiteral("Viola Section/spic/Violas_spic_C4_v2_rr1.wav"), QStringLiteral("Viola Section/trem/Violas_trem_C4_v2_rr1.wav")},
          Player{QStringLiteral("cello_section"), QStringLiteral("Celli"), {}, 60, {52, 45}, QStringLiteral("Cello Section/pizzT/pizzT_C3_v2_RR1.wav"),
                 QStringLiteral("Cello Section/spic/spic_C3_v2_RR1.wav"), QStringLiteral("Cello Section/trem/trem_C3_v2_1.wav")}})
        sectionOf(list, p, recordings);

    Loop demo;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/bowed_strings_demo.lvloop"), demo));
    const Procedure procedure = plane(demo, kRate, instrumentInfo());
    std::vector<float> piece(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, looptest::soundsWithoutEngine(procedure), 0, static_cast<int>(procedure.passFrames), piece.data());
    fadeOut(piece, 0.05);
    list.single(list.sound(QStringLiteral("bowed_strings_demo"), std::move(piece), QStringLiteral("Beispiel bowed_strings_demo"), 0, QStringLiteral("loop"), QStringLiteral("stueck"), kModel),
                QStringLiteral("Klingen erst die Solisten und dann die Gruppen nach Streichern?"));
    list.write(QDir(target), listText(QStringLiteral("LumiViz Stufe 36: Streichinstrumente, Lagen, Staerken und Spielweisen")), true);

    if (!localInstruments())
    {
        MESSAGE("LUMIVIZ_LOCAL_INSTRUMENTS not set — no list of the double bass");
        return;
    }
    ListWriter bass;
    const Player solo{QStringLiteral("double_bass"), QStringLiteral("Kontrabass"),
                      {{29, "Contrabass/ordinario/Cb-ord-F1-%1-4c-N.wav"}, {36, "Contrabass/ordinario/Cb-ord-C2-%1-3c-N.wav"}, {48, "Contrabass/ordinario/Cb-ord-C3-%1-1c-N.wav"}}, 36, {40},
                      QStringLiteral("Solo Contrabass/Pizz/BKCtbss_Pizz_C1_v3_rr1.wav"), {}, QStringLiteral("Solo Contrabass/Trem/BKCtbss_Trem_C1_v2_rr1.wav")};
    registers(bass, solo, recordings);
    ways(bass, solo, recordings, false);
    sectionOf(bass, Player{QStringLiteral("double_bass_section"), QStringLiteral("Kontrabaesse"), {}, 36, {40, 45}, {}, {}, {}}, recordings);
    bass.write(QDir(QDir(target).absolutePath() + QStringLiteral("_kontrabass")), listText(QStringLiteral("LumiViz Stufe 36: Kontrabass (nur auf diesem Rechner)")), false);
}
