/**
 ****************************************************************************************
 * @file   test_LoopJetPipeListening.cpp
 * @brief  Tool of stage 38-9: the listening list of the flutes, the shakuhachi and the organ
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * Without its variables the case only reports.
 *
 * - `LUMIVIZ_38_9_WAV=<folder of the list at the listening place>` writes the list and places it in the repo (AU3-1 a): per
 *   instrument three registers and three strengths (the organ has one timbre, so four registers at one strength), the ways of playing
 *   (all of them on the flute, a choice on the others), `flutes_demo`.
 * - `LUMIVIZ_38_9_RECORDINGS=<folder>` is needed as well: the single notes that
 *   `docs/modellierung/luftstrahl-rohr/proben/2027-01-01_S331_aufnahmen_hoerliste.py` lays out — Iowa MIS (free for any use), VCSL (CC0)
 *   and the one note of the bundled sample `shakuhachi` (Lisa Lim, CC BY 3.0). The recordings of the TU Berlin (CC BY-NC-SA) and of the
 *   UNSW (no licence named) are not used.
 *
 * Every sound is computed as in the program (planning and compute core, bundled files). Starts from the project root.
 ****************************************************************************************
 */
#include <doctest.h>

#include "ListeningListWriter.hpp"
#include "loop/Articulation.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QStringList>

#include <vector>

using namespace lumi::loop;
using hoerliste::fadeOut;
using hoerliste::kRate;
using hoerliste::ListText;
using hoerliste::ListWriter;
using hoerliste::loudnessAt;
using hoerliste::play;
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

struct Player
{
    QString name, title, collection;  ///< the collection its recordings come from
    std::vector<int> registers;       ///< from low to high
    int way;                          ///< the key of the ways of playing
    bool all;                         ///< every way, otherwise the choice
    int noPpAt;                       ///< the register whose strength already ends above mf: pp differs from mf only in level
};

/// A note of the model at mf beside its recording where there is one, otherwise alone.
void registers(ListWriter& list, const Player& p, const std::vector<Strength>& strengths, const QDir& recordings)
{
    for (const int key : p.registers)
        for (const Strength& s : strengths)
        {
            if (key == p.noPpAt && s.level == kPp.level) continue;
            const QString strength = QLatin1String(s.name);
            const QString id = list.sound(QStringLiteral("%1_%2_%3").arg(p.name).arg(key).arg(strength),
                                          play(p.name, {Note{0, 20, key, loudnessAt(s.level)}}, {}, 3.0), p.title, key, strength, kNormal, kModel);
            const QString file = id + QStringLiteral(".wav");
            if (!recordings.exists(file))
            {
                list.single(id, QStringLiteral("Klingt es nach %1 im %2?").arg(p.title, strength));
                continue;
            }
            const double seconds = p.name == QStringLiteral("shakuhachi") ? 1.2 : 2.65;  // the sample is short
            const QString recording = list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, file, seconds, 0.2), p.title, key, strength, kNormal, p.collection);
            list.pair(id, recording, QStringLiteral("Welcher Klang ist im %2 mehr %1 (Klangfarbe, vom Raum abgesehen)?").arg(p.title, strength));
        }
}

void blownWays(ListWriter& list, const Player& p, const QDir& recordings)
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
    const auto add = [&](const char* way, std::vector<Note> notes, const TimeLanes& lanes, const char* prompt, bool choice) {
        if (!p.all && !choice) return;
        const QString w = QLatin1String(way);
        list.single(list.sound(p.name + QLatin1Char('_') + w, play(p.name, std::move(notes), lanes, 2.8), p.title, b, mf, w, kModel), QString::fromUtf8(prompt));
    };
    TimeLanes vibrato, breath, lip, meri, kari;
    vibrato.from(ControlLane::Vibrato) = {{0.0, 17.0}};
    breath.lines.push_back({QStringLiteral("breath"), {{0.0, 0.3}, {10.0, 1.6}, {16.0, 0.5}}});
    lip.lines.push_back({QStringLiteral("lip"), {{0.0, -1.0}, {12.0, 1.0}}});
    meri.lines.push_back({QStringLiteral("head"), {{0.0, -2.0}, {5.0, -2.0}, {9.0, 0.0}}});
    kari.lines.push_back({QStringLiteral("head"), {{0.0, 0.0}, {5.0, 0.0}, {9.0, 0.5}}});

    const QString file = QStringLiteral("%1_%2_vibrato.wav").arg(p.name).arg(b);
    if (recordings.exists(file))
    {
        const QString w = QStringLiteral("vibrato");
        const QString id = list.sound(p.name + QStringLiteral("_vibrato"), play(p.name, held(0), vibrato, 2.1), p.title, b, mf, w, kModel);
        list.pair(id, list.sound(id + QStringLiteral("_aufnahme"), recorded(recordings, file, 2.1, 0.05), p.title, b, mf, w, p.collection),
                  QStringLiteral("Welches Vibrato klingt mehr nach einer Spielerin oder einem Spieler?"));
    }
    else
        add("vibrato", held(0), vibrato, "Klingt das Vibrato nach einer Spielerin oder einem Spieler?", true);
    add("legato", {note(0, 5, b, 0), note(5, 5, b + 2, kLegato), note(10, 6, b + 4, kLegato)}, {}, "Klingen die drei Töne auf einem Atem gebunden?", true);
    add("sprung", {note(0, 8, b - 12 < p.registers.front() ? b : b - 12, 0), note(8, 8, b - 12 < p.registers.front() ? b + 7 : b, kLegato)}, {},
        "Klingt der gebundene Sprung nach oben sauber, ohne Zwischenton?", true);
    add("weiche_zunge", {note(0, 4, b, 0), note(4, 4, b, kSoft), note(8, 4, b, kSoft), note(12, 4, b, kSoft)}, {},
        "Klingen die vier Töne weich angestoßen, ohne Lücke?", false);
    add("staccato", {note(0, 3, b, kStaccato), note(4, 3, b, kStaccato), note(8, 3, b, kStaccato), note(12, 3, b, kStaccato)}, {},
        "Klingt es nach Staccato (die Zunge beendet den Ton)?", true);
    add("slide", {note(0, 6, b, 0), note(6, 10, b + 3, kSlide)}, {}, "Klingt das Gleiten zum zweiten Ton glaubhaft?", true);
    Note trill = note(0, 16, b, 0);
    trill.trill = {2, 6.0, 0.25};
    add("triller", {trill}, {}, "Klingt es nach einem Triller?", true);
    add("flatterzunge", held(kFlutterTongue), {}, "Klingt es nach Flatterzunge (gerolltes R)?", true);
    add("fall", held(kFall), {}, "Klingt es nach einem Fall (der Ton fällt am Ende ab)?", false);
    add("doit", held(kDoit), {}, "Klingt es nach einem Doit (der Ton steigt am Ende)?", false);
    add("atem", held(0), breath, "Klingt das An- und Abschwellen mit dem Atem natürlich?", true);
    add("lippe", held(0), lip, "Wird der Klang mit der Lippe von locker zu fest glaubhaft leiser und heller?", false);
    if (p.name != QStringLiteral("shakuhachi")) return;
    add("meri", held(0), meri, "Klingt es, als ob der Kopf erst gesenkt ist und sich dann hebt (meri: tiefer, leiser, dunkler)?", true);
    add("kari", held(0), kari, "Klingt es, als ob der Kopf sich am Ende hebt (kari: etwas höher)?", true);
}

void organWays(ListWriter& list, const Player& p)
{
    const QString strength = QStringLiteral("mf");
    const double v = loudnessAt(kMf.level);
    const std::vector<Note> chord = {Note{0, 18, 48, v}, Note{0, 18, 60, v}, Note{0, 18, 64, v}, Note{0, 18, 67, v}};
    TimeLanes swell, tremulant;
    swell.lines.push_back({QStringLiteral("swell"), {{0.0, 0.0}, {14.0, 1.0}}});
    tremulant.switchControl.push_back({QStringLiteral("tremulant"), {{0.0, 0.0}, {7.0, 1.0}}});
    const auto add = [&](const char* way, const TimeLanes& lanes, const char* prompt) {
        const QString w = QLatin1String(way);
        list.single(list.sound(p.name + QLatin1Char('_') + w, play(p.name, chord, lanes, 3.2), p.title, 60, strength, w, kModel), QString::fromUtf8(prompt));
    };
    add("akkord", {}, "Klingt der Akkord nach einem Register einer Pfeifenorgel?");
    add("schweller", swell, "Klingt es, als ob sich der Schwellkasten öffnet?");
    add("tremulant", tremulant, "Klingt es nach einem Tremulanten, der in der Mitte einsetzt?");
}

}  // namespace

TEST_CASE("Loop jet pipe 38-9: listening list of flutes, shakuhachi and organ (LUMIVIZ_38_9_WAV) - registers, strengths, ways, against recordings")
{
    const QString target = qEnvironmentVariable("LUMIVIZ_38_9_WAV"), source = qEnvironmentVariable("LUMIVIZ_38_9_RECORDINGS");
    if (target.isEmpty() || source.isEmpty())
    {
        MESSAGE("LUMIVIZ_38_9_WAV or LUMIVIZ_38_9_RECORDINGS not set — no listening samples");
        return;
    }
    int argc = 1;
    char arg0[] = "IntegrationTests";
    char* argv[] = {arg0, nullptr};
    const QCoreApplication app(argc, argv);
    const QDir recordings(source);
    REQUIRE(recordings.exists());

    const QString iowa = QStringLiteral("iowa"), vcsl = QStringLiteral("vcsl"), olpc = QStringLiteral("olpc");
    ListWriter list;
    for (const Player& p : {Player{QStringLiteral("flute"), QStringLiteral("Querflöte"), iowa, {64, 76, 90}, 76, true, 90},
                            Player{QStringLiteral("alto_flute"), QStringLiteral("Altflöte"), iowa, {57, 69, 81}, 69, false, 0},
                            Player{QStringLiteral("shakuhachi"), QStringLiteral("Shakuhachi"), olpc, {62, 69, 81}, 69, false, 62}})
    {
        registers(list, p, {kPp, kMf, kFf}, recordings);
        blownWays(list, p, recordings);
    }
    const Player organ{QStringLiteral("pipe_organ"), QStringLiteral("Pfeifenorgel"), vcsl, {36, 48, 60, 84}, 60, false, 0};
    registers(list, organ, {kMf}, recordings);
    organWays(list, organ);

    Loop demo;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/flutes_demo.lvloop"), demo));
    const Procedure procedure = plane(demo, kRate, instrumentInfo());
    std::vector<float> piece(static_cast<std::size_t>(2 * procedure.passFrames), 0.0f);
    compute(procedure, looptest::soundsWithoutEngine(procedure), 0, static_cast<int>(procedure.passFrames), piece.data());
    fadeOut(piece, 0.05);
    list.single(list.sound(QStringLiteral("flutes_demo"), std::move(piece), QStringLiteral("Beispiel flutes_demo"), 0, QStringLiteral("loop"), QStringLiteral("stueck"), kModel),
                QStringLiteral("Klingen Querflöte, Altflöte, Shakuhachi und Orgel nach ihren Instrumenten?"));
    const ListText text{
        QStringLiteral("LumiViz Stufe 38: Flöten, Shakuhachi und Orgel, Lagen, Stärken und Spielweisen"),
        QStringLiteral("Klingen Lagen, Stärken und Spielweisen nach dem Instrument, auch gegen Aufnahmen; Flatterzunge, Schweller und Tremulant stehen auf "
                       "angenommenen Werten, ebenso der leisere Klang bei meri"),
        QJsonObject{{QStringLiteral("modell"), QStringLiteral("LumiViz, Kern jetPipe, mitgeliefertes Instrument")},
                    {iowa, QStringLiteral("Aufnahme, University of Iowa MIS (frei verwendbar), geschnitten, ausgeblendet, Rate und Pegel angeglichen")},
                    {vcsl, QStringLiteral("Aufnahme, VCSL, Renaissance-Orgel 8 Fuß (CC0), gekürzt, ausgeblendet, Rate und Pegel angeglichen")},
                    {olpc, QStringLiteral("Aufnahme, Lisa Lim, OLPC (CC BY 3.0), gekürzt, ausgeblendet, Rate und Pegel angeglichen; Stärke nicht genannt")}},
        "LUMIVIZ_38_9_WAV=<Ordner> LUMIVIZ_38_9_RECORDINGS=<Ordner aus 2027-01-01_S331_aufnahmen_hoerliste.py> LumiViz.IntegrationTests "
        "--test-case=\"Loop jet pipe 38-9: listening list*\""};
    list.write(QDir(target), text, true);
}
