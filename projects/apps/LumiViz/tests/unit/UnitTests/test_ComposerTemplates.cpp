/**
 ****************************************************************************************
 * @file   test_ComposerVorlagen.cpp
 * @brief  Composer: die festen Vorlagen der Sichttests (die `.lvcomp` unter
 *         `asset/sichttest`) laden ohne Meldung und tragen, was die Sichttest-Listen zusagen (S103)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Die Sichttest-Listen nennen Zeiten und Kanaele der Vorlagen beim Wort („CH2
 * mit einem Clip von 0:10 bis 0:50"). Dieser Test haelt Liste und Vorlage
 * beisammen: aendert sich das Format oder eine Vorlage, faellt er um, bevor
 * ein Sichttest an falschem Material scheitert. Nur das Modell — kein Ton,
 * kein Fenster.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen;
 * der Ordner `asset/sichttest` geht mit.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Composition.hpp"
#include "loop/Loop.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

#include <cstdint>
#include <vector>

using namespace lumi::composer;

namespace
{

struct ClipGuarantee
{
    const char* file;  ///< Name ohne Ordner und Endung
    std::int64_t startMs;
    std::int64_t endMs;
};

struct ChannelGuarantee
{
    const char* name;
    ChannelKind art;
    std::vector<ClipGuarantee> clips;
};

struct TemplateGuarantee
{
    const char* file;
    std::int64_t lengthMs;
    std::vector<ChannelGuarantee> channels;
};

constexpr ChannelKind B = ChannelKind::Visual;
constexpr ChannelKind T = ChannelKind::Audio;

/// Was die Listen `.claude/handover/Sichttest_Composer_*.md` ueber die Vorlagen sagen.
std::vector<TemplateGuarantee> guarantees()
{
    return {
        {"composer_A_kurz.lvcomp", 60000,
         {{"CH1", B, {{"Stern", 0, 60000}}},
          {"CH2", B, {{"Sternenfeld", 10000, 50000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 50000}}}}},
        {"composer_A_master.lvcomp", 60000,
         {{"CH1", B, {{"Stern", 0, 60000}}},
          {"CH2", B, {{"Sternenfeld", 10000, 50000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 50000}}}}},
        {"composer_B_viele.lvcomp", 360000,
         {{"CH1", B, {{"Stern", 0, 180000}, {"Ring", 190000, 360000}}},
          {"CH2", B, {{"Sternenfeld", 0, 180000}}},
          {"A1", T,
           {{"14_amplituden_rampe_60s", 0, 60000},
            {"05_sweep_log_20-20k_60s", 60000, 120000},
            {"15_pseudo_musik_120bpm_60s", 120000, 180000},
            {"14_amplituden_rampe_60s", 180000, 240000},
            {"05_sweep_log_20-20k_60s", 240000, 300000},
            {"15_pseudo_musik_120bpm_60s", 300000, 360000}}},
          {"CH3", B, {{"Dreiecke", 30000, 90000}}},
          {"CH4", B, {{"Fontaene", 60000, 120000}}},
          {"CH5", B, {{"Punktgitter", 120000, 240000}}},
          {"CH6", B, {{"Teilchen", 240000, 300000}}},
          {"A2", T, {{"07_kick_60bpm_30s", 10000, 40000}}},
          {"A3", T, {{"08_kick_120bpm_30s", 60000, 90000}}},
          {"A4", T, {{"02_sinus440_mono_30s", 120000, 150000}}},
          {"A5", T, {{"13_rauschen_rosa_30s", 180000, 210000}}},
          {"A6", T, {{"07_kick_60bpm_30s", 300000, 330000}}}}},
        {"composer_C_songwechsel.lvcomp", 120000,
         {{"CH1", B, {{"Stern", 0, 120000}}},
          {"A1", T, {{"02_sinus440_mono_30s", 10000, 40000}, {"13_rauschen_rosa_30s", 70000, 100000}}},
          {"A2", T, {{"08_kick_120bpm_30s", 30000, 60000}}}}},
        {"composer_D_schleife.lvcomp", 30000,
         {{"CH1", B, {{"Fontaene", 0, 30000}}}, {"A1", T, {{"07_kick_60bpm_30s", 0, 30000}}}}},
        {"composer_E_karaoke.lvcomp", 60000,
         {{"CH1", B, {{"Sternenfeld", 0, 60000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 60000}}}}},
        {"composer_F_kurven.lvcomp", 60000,
         {{"CH1", B, {{"Stern", 0, 20000}, {"Ring", 30000, 50000}}},
          {"CH2", B, {{"Sternenfeld", 10000, 30000}, {"Dreiecke", 40000, 60000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 60000}}}}},
        {"composer_G_altformat.lvcomp", 50000,
         {{"CH1", B, {{"Stern", 0, 20000}, {"Sternenfeld", 30000, 50000}}},
          {"CH2", B, {{"Drehsterne", 15000, 35000}}}}},
        {"composer_H_dreimal.lvcomp", 60000,
         {{"CH1", B, {{"Stern", 0, 20000}, {"Stern", 30000, 50000}}},
          {"CH2", B, {{"Stern", 10000, 30000}, {"Ring", 40000, 60000}}}}},
        {"composer_I_luecke.lvcomp", 60000,
         {{"CH1", B, {{"Sternenfeld", 0, 20000}, {"Sternenfeld", 40000, 60000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 60000}}}}},
        {"composer_J_einrasten.lvcomp", 20500,
         {{"CH1", B, {{"Stern", 0, 20500}}}, {"CH2", B, {{"Ring", 5000, 15000}}}}},
        // S109, Liste `Sichttest_Composer_10_Loop.md`: ein Loop als Clip, daneben ein Song
        {"composer_K_loop.lvcomp", 60000,
         {{"CH1", B, {{"Ring", 0, 60000}}},
          {"A1", T, {{"beat_A", 0, 50000}}},
          {"A2", T, {{"15_pseudo_musik_120bpm_60s", 36000, 60000}}}}},
        // S127, Liste `Sichttest_Composer_11_Lautstaerke.md`: drei Quellen nacheinander
        {"composer_L_lautstaerke.lvcomp", 60000,
         {{"CH1", B, {{"Ring", 0, 60000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 20000}, {"02_sinus440_mono_30s", 40000, 60000}}},
          {"A2", T, {{"beat_A", 20000, 40000}}}}},
        // S143, Liste `Sichttest_ToeneVorab.md`: zwei Loops mit vielen gerechneten Toenen nacheinander
        {"composer_M_toene.lvcomp", 60000,
         {{"CH1", B, {{"Ring", 0, 60000}}},
          {"A1", T, {{"lanes_demo", 0, 30000}}},
          {"A2", T, {{"tabs_demo", 30000, 60000}}}}},
    };
}

QString templateFolder()
{
    return QDir::cleanPath(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath() +
                           QStringLiteral("/../../../../../../asset/sichttest"));
}

Composition load(const QString& name)
{
    Composition k;
    QStringList report;
    const QString filePath = QDir(templateFolder()).filePath(name);
    REQUIRE_MESSAGE(loadComposition(filePath, k, &report), filePath.toStdString());
    CHECK_MESSAGE(report.isEmpty(), report.join(QStringLiteral(" | ")).toStdString());
    return k;
}

}  // namespace

TEST_SUITE("ComposerTemplates")
{
    TEST_CASE("S103 Templates of the sichttests: load without a message and keep the guarantees of the lists")
    {
        const QDir folder(templateFolder());
        REQUIRE_MESSAGE(folder.exists(), "asset/sichttest not found");
        const std::vector<TemplateGuarantee> all = guarantees();

        SUBCASE("every template in the folder has a guarantee and every guarantee a template")
        {
            QStringList expected;
            for (const TemplateGuarantee& z : all) expected << QString::fromLatin1(z.file);
            expected.sort();
            // nur die Vorlagen: ein Sichttest darf daneben `test_*.lvcomp` ablegen
            QStringList present = folder.entryList({QStringLiteral("composer_*.lvcomp")}, QDir::Files);
            present.sort();
            CHECK(present == expected);
        }

        SUBCASE("length; channels and clips")
        {
            for (const TemplateGuarantee& z : all)
            {
                CAPTURE(z.file);
                const Composition k = load(QString::fromLatin1(z.file));
                CHECK(k.length() == z.lengthMs);
                CHECK(k.lengthMs == 0);  // kein festes Ende: es folgt dem letzten Clip
                REQUIRE(k.channels.size() == z.channels.size());
                for (std::size_t i = 0; i < z.channels.size(); ++i)
                {
                    const Channel& channel = k.channels[i];
                    const ChannelGuarantee& kz = z.channels[i];
                    CAPTURE(kz.name);
                    CHECK(channel.name == QString::fromLatin1(kz.name));
                    CHECK(channel.art == kz.art);
                    CHECK(channel.an);
                    CHECK(channel.color == -1);  // keine gespeicherte Farbe
                    REQUIRE(channel.clips.size() == kz.clips.size());
                    for (std::size_t c = 0; c < kz.clips.size(); ++c)
                    {
                        const Clip& clip = channel.clips[c];
                        CAPTURE(kz.clips[c].file);
                        CHECK(QFileInfo(clip.file).completeBaseName() == QString::fromLatin1(kz.clips[c].file));
                        CHECK(QFileInfo::exists(clip.file));
                        CHECK(clip.startMs == kz.clips[c].startMs);
                        CHECK(clip.endMs == kz.clips[c].endMs);
                    }
                }
            }
        }

        SUBCASE("K loop: the clip in A1 is a loop with tags and 32 s per pass; it fades out while the song fades in")
        {
            const Composition k = load(QStringLiteral("composer_K_loop.lvcomp"));
            const Clip& loopClip = k.channels[1].clips[0];
            CHECK(isLoop(loopClip.file));
            CHECK(loopClip.quellMs == 0);  // ein Loop hat kein Ende
            CHECK(loopClip.out.durationMs == 10000);
            CHECK(k.channels[2].clips[0].in.durationMs == 10000);
            CHECK_FALSE(isLoop(k.channels[2].clips[0].file));
            lumi::loop::Loop loop;
            QStringList report;
            REQUIRE(lumi::loop::loadLoop(loopClip.file, loop, &report));
            CHECK(report.isEmpty());
            CHECK(loop.tags.title == QStringLiteral("Sichttest Beat"));
            CHECK(loop.tags.artist == QStringLiteral("LumiViz"));
            CHECK(loop.passBars() == 16);
            CHECK(loop.passMs() == doctest::Approx(32000.0));
            // der Clip (50 s) laeuft ueber das Ende des Durchlaufs hinaus: er wiederholt sich
            CHECK(loopClip.durationMs() > static_cast<std::int64_t>(loop.passMs()));
        }

        SUBCASE("L volume: no gain; no fade; the limiter on; everything on — the sichttest starts at 0 dB")
        {
            const Composition k = load(QStringLiteral("composer_L_lautstaerke.lvcomp"));
            CHECK(k.limiter);
            for (const Channel& channel : k.channels)
                for (const Clip& clip : channel.clips)
                {
                    CHECK(clip.gainDb == 0.0);
                    CHECK(clip.an);
                    CHECK(clip.isFullLevel());
                }
            CHECK(isLoop(k.channels[2].clips[0].file));
        }

        SUBCASE("A short: only CH1 reaches the end; CH2 fades 5 s each; no master curve")
        {
            const Composition k = load(QStringLiteral("composer_A_kurz.lvcomp"));
            CHECK(k.channels[0].clips[0].isFullLevel());
            const Clip& ch2 = k.channels[1].clips[0];
            CHECK(ch2.in.durationMs == 5000);
            CHECK(ch2.out.durationMs == 5000);
            CHECK(ch2.mixMode == MixMode::Additive);
            for (const MasterArt art : {MasterArt::Total, MasterArt::Image, MasterArt::Audio, MasterArt::Karaoke})
                CHECK_FALSE(k.hasCurve(art));
        }

        SUBCASE("A master: one shape in the row MASTER; center 0:30; extent 10 s")
        {
            const Composition k = load(QStringLiteral("composer_A_master.lvcomp"));
            REQUIRE(k.totalSegments.size() == 1);
            CHECK(k.totalSegments[0].centerMs == 30000);
            CHECK(k.totalSegments[0].extentMs == 10000);
            CHECK_FALSE(k.totalSegments[0].flipped);
            CHECK(k.baseLevel == doctest::Approx(1.0));
            CHECK(k.fadeAt(20000) == doctest::Approx(1.0));
            CHECK(k.fadeAt(30000) == doctest::Approx(0.0).epsilon(0.01));
            CHECK(k.fadeAt(40000) == doctest::Approx(1.0));
            CHECK_FALSE(k.hasCurve(MasterArt::Image));
            CHECK_FALSE(k.hasCurve(MasterArt::Audio));
        }

        SUBCASE("B many: CH1 and CH2 overlap fully and the lower songs are softer")
        {
            const Composition k = load(QStringLiteral("composer_B_viele.lvcomp"));
            CHECK(k.channels[0].clips[0].mixMode == MixMode::Normal);
            CHECK(k.channels[1].clips[0].mixMode == MixMode::Normal);
            const Clip& ch3 = k.channels[3].clips[0];
            CHECK(ch3.in.durationMs == 10000);
            CHECK(ch3.out.durationMs == 10000);
            for (std::size_t i = 7; i < k.channels.size(); ++i)
                CHECK(k.channels[i].clips[0].baseLevel == doctest::Approx(0.3));
        }

        SUBCASE("C song change: overlap 0:30 to 0:40; crossing at 0:35; gap 1:00 to 1:10")
        {
            const Composition k = load(QStringLiteral("composer_C_songwechsel.lvcomp"));
            const Clip& sinus = k.channels[1].clips[0];
            const Clip& kick = k.channels[2].clips[0];
            CHECK(sinus.out.durationMs == 10000);
            CHECK(kick.in.durationMs == 10000);
            CHECK(k.audioClipsAt(35000).size() == 2);
            CHECK(sinus.levelAt(35000 - sinus.startMs) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(kick.levelAt(35000 - kick.startMs) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(k.channels[1].clips[1].in.durationMs == 10000);  // der dritte Song blendet allein ein
            CHECK(k.audioClipsAt(5000).empty());    // der erste Song beginnt bei 0:10
            CHECK(k.audioClipsAt(65000).empty());   // Luecke
            CHECK(k.audioClipsAt(110000).empty());  // Bild laeuft ueber den letzten Song hinaus
        }

        SUBCASE("D loop: Loop overlap 5 s; songs doubled but images not")
        {
            const Composition k = load(QStringLiteral("composer_D_schleife.lvcomp"));
            CHECK(k.overlapMs == 5000);
            CHECK(k.overlap() == 5000);
            CHECK(k.songsOverlap);
            CHECK_FALSE(k.visualsOverlap);
            CHECK(k.channels[0].clips[0].in.durationMs == 5000);
            CHECK(k.channels[0].clips[0].out.durationMs == 5000);
        }

        SUBCASE("F curves: clips of 20 s with and without fades")
        {
            const Composition k = load(QStringLiteral("composer_F_kurven.lvcomp"));
            const Clip& star = k.channels[0].clips[0];
            CHECK(star.in.durationMs == 5000);
            CHECK(star.out.durationMs == 5000);
            // Liste 8, B1: auf 6 s gekuerzt treffen sich die zwei Blenden bei 0:03
            Clip brief = star;
            brief.endMs = 6000;
            CHECK(brief.levelAt(3000) == doctest::Approx(1.0).epsilon(0.02));
            CHECK(brief.levelAt(1500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(brief.levelAt(4500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(k.channels[0].clips[1].isFullLevel());  // Ring: keine Blende, kein Stueck
            const Clip& field = k.channels[1].clips[0];
            CHECK(field.in.durationMs == 5000);
            CHECK(field.out.durationMs == 0);
            CHECK(k.channels[1].clips[1].isFullLevel());
        }

        SUBCASE("G old format: the point list becomes fades — 3 s / 5 s; 5 s / 3 s; 5 s / 5 s")
        {
            const Composition k = load(QStringLiteral("composer_G_altformat.lvcomp"));
            CHECK(k.channels[0].clips[0].in.durationMs == 3000);
            CHECK(k.channels[0].clips[0].out.durationMs == 5000);
            CHECK(k.channels[0].clips[1].in.durationMs == 5000);
            CHECK(k.channels[0].clips[1].out.durationMs == 3000);
            CHECK(k.channels[1].clips[0].in.durationMs == 5000);
            CHECK(k.channels[1].clips[0].out.durationMs == 5000);
            for (const Channel& channel : k.channels)
                for (const Clip& c : channel.clips) CHECK(c.pieces.empty());
        }

        SUBCASE("H three times: the same preset in three clips and another one in the fourth")
        {
            const Composition k = load(QStringLiteral("composer_H_dreimal.lvcomp"));
            const QString star = k.channels[0].clips[0].file;
            CHECK(k.channels[0].clips[1].file == star);
            CHECK(k.channels[1].clips[0].file == star);
            CHECK(k.channels[1].clips[1].file != star);
        }

        SUBCASE("the file with the missing preset reports exactly this one")
        {
            Composition k;
            QStringList report;
            REQUIRE(loadComposition(folder.filePath(QStringLiteral("fehlt_ein_preset.lvcomp")), k, &report));
            REQUIRE(report.size() == 1);
            CHECK(report.first().startsWith(QStringLiteral("File not found: ")));
            CHECK(report.first().contains(QStringLiteral("Gibt_es_nicht.lvfx")));
            CHECK(k.channels.size() == 2);
        }

        SUBCASE("E karaoke: the lyrics lie next to the song; eleven lines at a distance of 5 s")
        {
            const Composition k = load(QStringLiteral("composer_E_karaoke.lvcomp"));
            const QFileInfo song(k.channels[1].clips[0].file);
            QFile lrc(song.absolutePath() + QLatin1Char('/') + song.completeBaseName() + QStringLiteral(".lrc"));
            REQUIRE(lrc.open(QIODevice::ReadOnly | QIODevice::Text));
            const QStringList rows = QString::fromUtf8(lrc.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            REQUIRE(rows.size() == 11);
            CHECK(rows.first() == QStringLiteral("[00:05.00]Zeile 1 beginnt bei 0:05"));
            CHECK(rows.last() == QStringLiteral("[00:55.00]Zeile 11 beginnt bei 0:55"));
            CHECK_FALSE(k.hasCurve(MasterArt::Karaoke));
        }
    }
}
