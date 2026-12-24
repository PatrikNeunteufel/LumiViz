/**
 ****************************************************************************************
 * @file   test_ComposerTemplates.cpp
 * @brief  Composer: the fixed templates of the visual tests (the `.lvcomp` under
 *         `asset/sichttest`) load without a message and carry what the visual test lists promise (S103)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The visual test lists name times and channels of the templates literally ("CH2
 * with a clip from 0:10 to 0:50"). This test keeps list and template
 * together: if the format or a template changes, it fails before
 * a visual test fails on wrong material. Only the model — no sound,
 * no window.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake;
 * the folder `asset/sichttest` goes with it.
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
    const char* file;  ///< name without folder and extension
    std::int64_t startMs;
    std::int64_t endMs;
};

struct ChannelGuarantee
{
    const char* name;
    ChannelKind kind;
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

/// What the lists `.claude/handover/Sichttest_Composer_*.md` say about the templates.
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
        // S109, list `Sichttest_Composer_10_Loop.md`: a loop as a clip, next to it a song
        {"composer_K_loop.lvcomp", 60000,
         {{"CH1", B, {{"Ring", 0, 60000}}},
          {"A1", T, {{"beat_A", 0, 50000}}},
          {"A2", T, {{"15_pseudo_musik_120bpm_60s", 36000, 60000}}}}},
        // S127, list `Sichttest_Composer_11_Lautstaerke.md`: three sources one after the other
        {"composer_L_lautstaerke.lvcomp", 60000,
         {{"CH1", B, {{"Ring", 0, 60000}}},
          {"A1", T, {{"15_pseudo_musik_120bpm_60s", 0, 20000}, {"02_sinus440_mono_30s", 40000, 60000}}},
          {"A2", T, {{"beat_A", 20000, 40000}}}}},
        // S143, list `Sichttest_ToeneVorab.md`: two loops with many computed tones one after the other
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
            // only the templates: a visual test may store `test_*.lvcomp` next to them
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
                CHECK(k.lengthMs == 0);  // no fixed end: it follows the last clip
                REQUIRE(k.channels.size() == z.channels.size());
                for (std::size_t i = 0; i < z.channels.size(); ++i)
                {
                    const Channel& channel = k.channels[i];
                    const ChannelGuarantee& kz = z.channels[i];
                    CAPTURE(kz.name);
                    CHECK(channel.name == QString::fromLatin1(kz.name));
                    CHECK(channel.kind == kz.kind);
                    CHECK(channel.on);
                    CHECK(channel.color == -1);  // no stored color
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
            CHECK(loopClip.quellMs == 0);  // a loop has no end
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
            // the clip (50 s) runs beyond the end of the pass: it repeats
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
                    CHECK(clip.on);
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
            for (const MasterKind kind : {MasterKind::Total, MasterKind::Image, MasterKind::Audio, MasterKind::Karaoke})
                CHECK_FALSE(k.hasCurve(kind));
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
            CHECK_FALSE(k.hasCurve(MasterKind::Image));
            CHECK_FALSE(k.hasCurve(MasterKind::Audio));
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
            CHECK(k.channels[1].clips[1].in.durationMs == 10000);  // the third song fades in alone
            CHECK(k.audioClipsAt(5000).empty());    // the first song starts at 0:10
            CHECK(k.audioClipsAt(65000).empty());   // gap
            CHECK(k.audioClipsAt(110000).empty());  // the image runs beyond the last song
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
            // list 8, B1: shortened to 6 s, the two fades meet at 0:03
            Clip brief = star;
            brief.endMs = 6000;
            CHECK(brief.levelAt(3000) == doctest::Approx(1.0).epsilon(0.02));
            CHECK(brief.levelAt(1500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(brief.levelAt(4500) == doctest::Approx(0.5).epsilon(0.02));
            CHECK(k.channels[0].clips[1].isFullLevel());  // ring: no fade, no segment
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
            CHECK_FALSE(k.hasCurve(MasterKind::Karaoke));
        }
    }
}
