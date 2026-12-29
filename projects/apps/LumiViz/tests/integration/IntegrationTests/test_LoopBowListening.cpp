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

#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Resampler.hpp"
#include "InstrumentCore/Strike.hpp"
#include "ListeningListLevel.hpp"
#include "ListeningListStore.hpp"
#include "LoopWithoutEngine.hpp"
#include "audio/WavFile.hpp"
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

namespace
{

constexpr int kRate = 48000;
constexpr double kBefore = 0.15;  ///< silence in front of every note, s
constexpr double kStepS = 0.125;  ///< a step at 120 bpm

struct Strength
{
    const char* name;
    int level;           ///< dB
    double vibratoCent;  ///< as in the recordings (6 to 15 cents, rising with the strength)
};
constexpr Strength kPp{"pp", -18, 8.0}, kMf{"mf", -9, 10.0}, kFf{"ff", 0, 14.0};

/// The loudness of a note whose velocity level is `level`.
double loudnessAt(int level)
{
    double best = 1.0;
    int distance = 1000;
    for (int i = 1; i <= 1000; ++i)
        if (const int d = std::abs(lumi::core_models::velocityLevelOf(i / 1000.0) - level); d < distance)
        {
            distance = d;
            best = i / 1000.0;
        }
    REQUIRE(distance == 0);
    return best;
}

void fadeOut(std::vector<float>& data, double seconds)
{
    const std::size_t frames = data.size() / 2, ramp = std::min(frames, static_cast<std::size_t>(seconds * kRate));
    for (std::size_t i = 0; i < ramp; ++i)
        for (std::size_t c = 0; c < 2; ++c) data[2 * (frames - 1 - i) + c] *= static_cast<float>(i) / static_cast<float>(ramp);
}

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

/// `seconds` of a recording: the onset (2 % of the peak) at `kBefore`, faded out like the note of the model.
std::vector<float> recorded(const QDir& folder, const QString& file, double seconds, double fade)
{
    CAPTURE(file.toStdString());
    const auto wav = lumi::audio::readWav(folder.filePath(file));
    REQUIRE(wav.has_value());
    const std::vector<float> data = lumi::core_models::resample(wav->stereo, 2, wav->rate, kRate);
    const float threshold = 0.02f * hoerliste::peakOf(data);
    std::size_t onset = 0;
    while (onset < data.size() && std::abs(data[onset]) <= threshold) ++onset;
    onset /= 2;
    const auto before = static_cast<std::size_t>(kBefore * kRate), number = static_cast<std::size_t>(std::llround(seconds * kRate));
    std::vector<float> out(2 * number, 0.0f);
    for (std::size_t i = 0; i < number; ++i)
    {
        if (i + onset < before) continue;
        const std::size_t q = i + onset - before;
        if (2 * q + 1 >= data.size()) break;
        out[2 * i] = data[2 * q];
        out[2 * i + 1] = data[2 * q + 1];
    }
    fadeOut(out, fade);
    return out;
}

/// The list being written: sounds, measured values and points in the format of HoerTest_Helper.
class ListWriter
{
public:
    QString sound(const QString& id, std::vector<float> data, const QString& instrument, int key, const QString& strength, const QString& way, const QString& version)
    {
        REQUIRE_MESSAGE(!m_ids.contains(id), "duplicate: " << id.toStdString());
        m_ids << id;
        QJsonObject axes{{QStringLiteral("instrument"), instrument}, {QStringLiteral("staerke"), strength}, {QStringLiteral("spielweise"), way}};
        if (key > 0) axes[QStringLiteral("ton")] = toneName(key);
        const lumi::audio::Loudness before = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        m_computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        m_sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version}, {QStringLiteral("achsen"), axes}});
        const QJsonObject value{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                {QStringLiteral("wert"), before.silence ? -300.0 : std::round(before.lufs * 100.0) / 100.0},
                                {QStringLiteral("einheit"), QStringLiteral("LUFS")}};
        m_measured.append(QJsonObject{{QStringLiteral("achsen"), axes}, {QStringLiteral("fassung"), version}, {QStringLiteral("werte"), QJsonArray{QJsonValue(value)}}});
        return id;
    }
    void single(const QString& id, const QString& prompt)
    {
        m_points.append(QJsonObject{{QStringLiteral("id"), pointId()}, {QStringLiteral("art"), QStringLiteral("einzel")}, {QStringLiteral("klang"), id},
                                    {QStringLiteral("frage"), prompt}, {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    }
    void pair(const QString& a, const QString& b, const QString& prompt)
    {
        m_points.append(QJsonObject{{QStringLiteral("id"), pointId()}, {QStringLiteral("art"), QStringLiteral("paar")},
                                    {QStringLiteral("klaenge"), QJsonArray{a, b}}, {QStringLiteral("vorzug"), prompt}});
    }
    /// Matches the levels and writes the folder; `inRepo` places the list in the repo as well.
    void write(const QDir& dir, const QString& title, bool inRepo)
    {
        REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
        const hoerliste::Cleaned cleaned = hoerliste::clean(m_sounds, m_measured, m_points, m_computed, kRate);
        const hoerliste::Level level = hoerliste::match(m_computed, kRate, -23.0, 0.89);
        hoerliste::withoutSounds(m_sounds, m_measured, m_points, level.muted);
        const QStringList sums = hoerliste::writeSounds(dir, m_computed, kRate);
        const QJsonObject list{
            {QStringLiteral("schema"), 1},
            {QStringLiteral("titel"), title},
            {QStringLiteral("ziel"), QStringLiteral("Klingen Lagen, Staerken und Spielweisen nach dem Instrument, auch gegen Aufnahmen; Col legno (ohne Quelle fuer die Lautstaerke)")},
            {QStringLiteral("katalog"), QJsonValue::Null},
            {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
            {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
            {QStringLiteral("dauer_s"), QJsonValue::Null},
            {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("instrument"))}},
            {QStringLiteral("fassungen"),
             QJsonObject{{QStringLiteral("modell"), QStringLiteral("LumiViz, Kern bowedString, mitgeliefertes Instrument")},
                         {QStringLiteral("tinysol"), QStringLiteral("Aufnahme, TinySOL 6.0 (Cella, Ghisi, Lostanlen, Levy, Fineberg, Maresz; CC BY 4.0, "
                                                                    "DOI 10.5281/zenodo.3685367), gekuerzt, ausgeblendet, Rate und Pegel angeglichen")},
                         {QStringLiteral("vsco"), QStringLiteral("Aufnahme, VSCO 2 CE (CC0), gekuerzt, ausgeblendet, Rate und Pegel angeglichen")}}},
            {QStringLiteral("klaenge"), m_sounds},
            {QStringLiteral("messwerte"), m_measured},
            {QStringLiteral("punkte"), m_points}};
        QFile out(dir.filePath(QStringLiteral("liste.json")));
        REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
        out.close();
        QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
        REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_36_10F_WAV=<Ordner> "
                          "LUMIVIZ_36_10F_RECORDINGS=<Klasse 3 - Bogen-Saite> LumiViz.IntegrationTests --test-case=\"Loop bow 36-10f*\"\n";
        for (const QString& z : sums) text += z.toUtf8() + '\n';
        REQUIRE(checksumFile.write(text) > 0);
        checksumFile.close();
        if (inRepo) hoerliste::storeInRepo(dir);
        MESSAGE(dir.dirName().toStdString() << ": " << m_sounds.size() << " sounds, " << m_points.size() << " points, " << level.target << " LUFS; still: "
                                            << level.muted.join(QStringLiteral(", ")).toStdString()
                                            << "; sounding the same: " << cleaned.same.join(QStringLiteral(", ")).toStdString());
        CHECK(cleaned.withoutTone.isEmpty());
        CHECK(cleaned.same.isEmpty());
        CHECK(level.muted.isEmpty());
    }

private:
    [[nodiscard]] QString pointId() const { return QStringLiteral("p%1").arg(m_points.size() + 1, 3, 10, QLatin1Char('0')); }

    QStringList m_ids;
    QJsonArray m_sounds, m_measured, m_points;
    std::vector<hoerliste::Sound> m_computed;
};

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
    list.write(QDir(target), QStringLiteral("LumiViz Stufe 36: Streichinstrumente, Lagen, Staerken und Spielweisen"), true);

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
    bass.write(QDir(QDir(target).absolutePath() + QStringLiteral("_kontrabass")), QStringLiteral("LumiViz Stufe 36: Kontrabass (nur auf diesem Rechner)"), false);
}
