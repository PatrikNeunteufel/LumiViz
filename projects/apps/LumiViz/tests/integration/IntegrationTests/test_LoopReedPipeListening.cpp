/**
 ****************************************************************************************
 * @file   test_LoopReedPipeListening.cpp
 * @brief  Tool of stage 37-9: the listening list of the reed instruments with a tube
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without its variables the case only reports.
 *
 * - `LUMIVIZ_37_9_WAV=<folder of the list at the listening place>` writes the list and places it in the repo (AU3-1 a): per
 *   instrument three registers and three strengths, the ways of playing (all of them on clarinet and alto saxophone, a choice on
 *   the others), `woodwinds_demo`.
 * - `LUMIVIZ_37_9_RECORDINGS=<folder>` is needed as well: the single notes that
 *   `docs/modellierung/rohrblatt-rohr/proben/2026-12-31_S326_aufnahmen_hoerliste.py` lays out — TinySOL (CC BY 4.0,
 *   DOI 10.5281/zenodo.3685367), Iowa MIS (free for any use), VCSL (CC0). The recordings of the TU Berlin (CC BY-NC-SA) are not used.
 *
 * Every sound is computed as in the program (planning and compute core, bundled files). Starts from the project root.
 ****************************************************************************************
 */
#include <doctest.h>

#include "ListeningListWriter.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/Articulation.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QStringList>

#include <functional>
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
    int level;  ///< dB
};
constexpr Strength kPp{"pp", -18}, kMf{"mf", -9}, kFf{"ff", 0};

const QString kNormal = QStringLiteral("normal");
const QString kModel = QStringLiteral("modell");

/// `seconds` of the notes as in the program, without vibrato; the first step lies `kBefore` after the start. `lanes` in steps from there.
std::vector<float> play(const QString& instrument, std::vector<Note> notes, const TimeLanes& lanes, double seconds)
{
    Loop loop;
    loop.bpm = 120.0;
    Pattern m;
    m.name = QStringLiteral("Note");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = 4;
    m.notes = std::move(notes);
    m.timeLanes = lanes;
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

struct Player
{
    QString name, title, collection;  ///< the collection its recordings come from
    std::vector<int> registers;       ///< low, middle, high
    int way;                          ///< the key of the ways of playing
    bool all;                         ///< every way, otherwise the choice
};

/// Registers and strengths: in the middle at every strength and outside at mf against the recording, otherwise alone.
void registers(ListWriter& list, const Player& p, const QDir& recordings)
{
    for (std::size_t i = 0; i < p.registers.size(); ++i)
        for (const Strength& s : {kPp, kMf, kFf})
        {
            const int key = p.registers[i];
            const QString strength = QLatin1String(s.name);
            const QString id = list.sound(QStringLiteral("%1_%2_%3").arg(p.name).arg(key).arg(strength),
                                          play(p.name, {Note{0, 20, key, loudnessAt(s.level)}}, {}, 3.0), p.title, key, strength, kNormal, kModel);
            const QString file = id + QStringLiteral(".wav");
            if ((i != 1 && s.level != kMf.level) || !recordings.exists(file))  // the tenor saxophone has no pp
            {
                list.single(id, QStringLiteral("Klingt es nach %1 im %2?").arg(p.title, strength));
                continue;
            }
            const QString recording = list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, file, 2.65, 0.2), p.title, key, strength, kNormal, p.collection);
            list.pair(id, recording, QStringLiteral("Welcher Klang ist im %2 mehr %1 (Klangfarbe, vom Raum abgesehen)?").arg(p.title, strength));
        }
}

void ways(ListWriter& list, const Player& p, const QDir& recordings)
{
    const double v = loudnessAt(kMf.level);
    const int b = p.way;
    const QString mf = QLatin1String(kMf.name);
    const auto note = [&](int step, int length, int key, int articulations) {
        Note n{step, length, key, v};
        n.articulations = articulations;
        return n;
    };
    const auto held = [&](int articulation) { return std::vector<Note>{note(0, 16, b, articulation)}; };
    const auto four = [&](int articulation) {
        std::vector<Note> n;
        for (const int step : {0, 4, 8, 12}) n.push_back(note(step, 3, b, articulation));
        return n;
    };
    const auto add = [&](const char* way, std::vector<Note> notes, const TimeLanes& lanes, const char* prompt, bool choice) {
        if (!p.all && !choice) return;
        const QString w = QLatin1String(way);
        list.single(list.sound(p.name + QLatin1Char('_') + w, play(p.name, std::move(notes), lanes, 2.8), p.title, b, mf, w, kModel), QString::fromUtf8(prompt));
    };
    const auto against = [&](const char* way, std::vector<Note> notes, const TimeLanes& lanes, double seconds, const char* prompt) {
        const QString w = QLatin1String(way), file = QStringLiteral("%1_%2_%3.wav").arg(p.name).arg(b).arg(w);
        if (!recordings.exists(file)) return false;
        const QString id = list.sound(p.name + QLatin1Char('_') + w, play(p.name, std::move(notes), lanes, seconds), p.title, b, mf, w, kModel);
        list.pair(id, list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, file, seconds, 0.05), p.title, b, mf, w, p.collection), QString::fromUtf8(prompt));
        return true;
    };
    TimeLanes vibrato, soft, breath, lip;
    vibrato.from(ControlLane::Vibrato) = {{0.0, 20.0}};
    soft.switchControl.push_back({QStringLiteral("softAttack"), {{0.0, 1.0}}});
    breath.lines.push_back({QStringLiteral("breath"), {{0.0, 0.3}, {10.0, 1.6}, {16.0, 0.5}}});
    lip.lines.push_back({QStringLiteral("lip"), {{0.0, -1.0}, {12.0, 1.0}}});

    if (!against("staccato", {note(0, 2, b, kStaccato)}, {}, 0.7, "Welcher Klang ist das bessere Staccato (vom Raum abgesehen)?"))
        add("staccato", four(kStaccato), {}, "Klingt es nach Staccato (die Zunge beendet den Ton)?", true);
    if (!against("vibrato", held(0), vibrato, 2.1, "Welches Vibrato klingt mehr nach einer Spielerin oder einem Spieler?"))
        add("vibrato", held(0), vibrato, "Klingt das Vibrato nach einer Spielerin oder einem Spieler?", true);
    add("legato", {note(0, 5, b, 0), note(5, 5, b + 2, kLegato), note(10, 6, b + 4, kLegato)}, {}, "Klingen die drei Töne auf einem Atem gebunden?", true);
    add("weiche_zunge", {note(0, 4, b, 0), note(4, 4, b, kSoft), note(8, 4, b, kSoft), note(12, 4, b, kSoft)}, {},
        "Klingen die vier Töne weich angestoßen, ohne Lücke?", false);
    add("slide", {note(0, 6, b, 0), note(6, 10, b + 3, kSlide)}, {}, "Klingt das Gleiten zum zweiten Ton glaubhaft?", true);
    Note trill = note(0, 16, b, 0);
    trill.trill = {2, 6.0, 0.25};
    add("triller", {trill}, {}, "Klingt es nach einem Triller?", true);
    add("weicher_ansatz", held(0), soft, "Klingt der Beginn weich, ohne dass der Ton hörbar hineingleitet?", true);  // the oboe glides (37-7c)
    add("slap", four(kSlap), {}, "Klingt es nach Slap (das Blatt schnalzt)?", false);
    add("flatterzunge", held(kFlutterTongue), {}, "Klingt es nach Flatterzunge (gerolltes R)?", false);
    add("growl", held(kGrowl), {}, "Klingt es nach Growl (in den Ton gesungen)?", false);
    add("subtone", held(kSubtone), {}, "Klingt es nach Subtone (leise, dunkel, hauchig)?", false);
    add("fall", held(kFall), {}, "Klingt es nach einem Fall (der Ton fällt am Ende ab)?", false);
    add("doit", held(kDoit), {}, "Klingt es nach einem Doit (der Ton steigt am Ende)?", false);
    add("atem", held(0), breath, "Klingt das An- und Abschwellen mit dem Atem natürlich?", true);
    add("lippe", held(0), lip, "Wird der Klang mit der Lippe von locker zu fest glaubhaft heller?", false);
}

}  // namespace

TEST_CASE("Loop reed pipe 37-9: listening list of the reed instruments (LUMIVIZ_37_9_WAV) - registers, strengths, ways, against recordings")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_37_9_WAV"), source = qEnvironmentVariable("LUMIVIZ_37_9_RECORDINGS");
    if (target.isEmpty() || source.isEmpty())
    {
        MESSAGE("LUMIVIZ_37_9_WAV or LUMIVIZ_37_9_RECORDINGS not set — no listening samples");
        return;
    }
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    const QCoreApplication app(argc, argv);
    const QDir recordings(source);
    REQUIRE(recordings.exists());

    const QString tinysol = QStringLiteral("tinysol"), iowa = QStringLiteral("iowa"), vcsl = QStringLiteral("vcsl");
    ListWriter list;
    for (const Player& p : {Player{QStringLiteral("clarinet"), QStringLiteral("Klarinette"), tinysol, {53, 67, 79}, 67, true},
                            Player{QStringLiteral("soprano_saxophone"), QStringLiteral("Sopransaxophon"), iowa, {60, 72, 82}, 72, false},
                            Player{QStringLiteral("alto_saxophone"), QStringLiteral("Altsaxophon"), tinysol, {52, 64, 76}, 64, true},
                            Player{QStringLiteral("tenor_saxophone"), QStringLiteral("Tenorsaxophon"), vcsl, {52, 62, 72}, 64, false},
                            Player{QStringLiteral("oboe"), QStringLiteral("Oboe"), tinysol, {62, 71, 82}, 70, false},
                            Player{QStringLiteral("bassoon"), QStringLiteral("Fagott"), tinysol, {38, 50, 62}, 50, false}})
    {
        registers(list, p, recordings);
        ways(list, p, recordings);
    }
    Loop demo;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/woodwinds_demo.lvloop"), demo));
    const Procedure procedure = plane(demo, kRate, instrumentInfo());
    std::vector<float> piece(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, looptest::soundsWithoutEngine(procedure), 0, static_cast<int>(procedure.passFrames), piece.data());
    fadeOut(piece, 0.05);
    list.single(list.sound(QStringLiteral("woodwinds_demo"), std::move(piece), QStringLiteral("Beispiel woodwinds_demo"), 0, QStringLiteral("loop"), QStringLiteral("stueck"), kModel),
                QStringLiteral("Klingen erst Oboe, Klarinette und Fagott und dann die Saxophone nach ihren Instrumenten?"));
    const ListText text{
        QStringLiteral("LumiViz Stufe 37: Rohrblattinstrumente, Lagen, Staerken und Spielweisen"),
        QStringLiteral("Klingen Lagen, Staerken und Spielweisen nach dem Instrument, auch gegen Aufnahmen; Slap, Flatterzunge, Growl und Subtone stehen auf "
                       "angenommenen Werten"),
        QJsonObject{{QStringLiteral("modell"), QStringLiteral("LumiViz, Kern reedPipe, mitgeliefertes Instrument")},
                    {tinysol, QStringLiteral("Aufnahme, TinySOL 6.0 (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz; CC BY 4.0, DOI 10.5281/zenodo.3685367), "
                                             "gekuerzt, ausgeblendet, Rate und Pegel angeglichen")},
                    {iowa, QStringLiteral("Aufnahme, University of Iowa MIS (frei verwendbar), geschnitten, ausgeblendet, Rate und Pegel angeglichen")},
                    {vcsl, QStringLiteral("Aufnahme, VCSL (CC0), gekuerzt, ausgeblendet, Rate und Pegel angeglichen; Staerke von der Sammlung nicht genannt")}},
        "LUMIVIZ_37_9_WAV=<Ordner> LUMIVIZ_37_9_RECORDINGS=<Ordner aus 2026-12-31_S326_aufnahmen_hoerliste.py> LumiViz.IntegrationTests "
        "--test-case=\"Loop reed pipe 37-9: listening list*\""};
    list.write(QDir(target), text, true);
}
