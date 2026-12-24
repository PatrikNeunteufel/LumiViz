/**
 ****************************************************************************************
 * @file   test_LoopComposerQueries.cpp
 * @brief  Loop, S128: the loop does not depend on the composer — the three questions through
 *         `loop/ComposerAbfragen`, the color series in `UI/widgets/Farbreihen`
 *         (decision Patrik N1 b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without a Qt application, without sound, without a window. The last case reads the sources
 * of `loop/` from the repo and pins the direction: no `#include` from
 * `composer/`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"  // repoRoot
#include "UI/widgets/ColorSeries.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Composition.hpp"
#include "loop/ComposerQueries.hpp"

#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QStringList>

using namespace lumi;

TEST_CASE("Loop S128 N1 b: ComposerQueries — without registration the defaults; registered the answers; empty the defaults again")
{
    loop::setComposerQueries({});
    CHECK_FALSE(loop::composerLeadsAudio());
    CHECK(loop::composerLoopPositionMs(QStringLiteral("a.lvloop")) == -1.0);
    CHECK(loop::composerLoopPositionsMs(QStringLiteral("a.lvloop")).empty());
    CHECK_FALSE(loop::followPlayheadPageWise());

    bool isLeading = true;
    QString asked;
    loop::setComposerQueries({[&isLeading] { return isLeading; },
                                 [&asked](const QString& file) {
                                     asked = file;
                                     return std::vector<double>{1250.0, 300.0};  // the loudest first (S130, W8 a)
                                 },
                                 [] { return true; }});
    CHECK(loop::composerLeadsAudio());
    isLeading = false;
    CHECK_FALSE(loop::composerLeadsAudio());  // asked every time, not remembered once
    CHECK(loop::composerLoopPositionMs(QStringLiteral("beat.lvloop")) == 1250.0);
    CHECK(loop::composerLoopPositionsMs(QStringLiteral("beat.lvloop")) == std::vector<double>{1250.0, 300.0});
    CHECK(asked == QStringLiteral("beat.lvloop"));
    CHECK(loop::followPlayheadPageWise());

    // only one of the three registered: the others return the default
    loop::setComposerQueries({[] { return true; }, {}, {}});
    CHECK(loop::composerLeadsAudio());
    CHECK(loop::composerLoopPositionMs(QStringLiteral("beat.lvloop")) == -1.0);
    CHECK_FALSE(loop::followPlayheadPageWise());

    loop::setComposerQueries({});
    CHECK_FALSE(loop::composerLeadsAudio());
}

TEST_CASE("Loop S128 N1 b: the Composer registers — the loop gets the same answers as AppConnection")
{
    composer::registerLoopQueries();
    // without a loaded composition no session leads the sound
    CHECK(loop::composerLeadsAudio() == composer::leadsAudio());
    CHECK_FALSE(loop::composerLeadsAudio());
    CHECK(loop::composerLoopPositionsMs(QStringLiteral("beat.lvloop")) == composer::loopPositionsMs(QStringLiteral("beat.lvloop")));
    CHECK(loop::composerLoopPositionMs(QStringLiteral("beat.lvloop")) == -1.0);
    loop::setComposerQueries({});  // the other cases run without a registration
}

TEST_CASE("Loop S128 N1 b: the color series — cool and warm; they wrap around; the Composer takes the same ones")
{
    CHECK(ui::kSeriesColors == 6);
    CHECK(composer::kSeriesColors == ui::kSeriesColors);
    CHECK(ui::seriesColor(ui::ColorSeries::Cool, 0) == 0x5785A5);  // the blue that CH1 always had
    CHECK(ui::seriesColor(ui::ColorSeries::Warm, 0) == 0x967855);   // the orange of the audio clips until S99
    CHECK(ui::seriesColor(ui::ColorSeries::Cool, 6) == ui::seriesColor(ui::ColorSeries::Cool, 0));
    CHECK(ui::seriesColor(ui::ColorSeries::Warm, -1) == ui::seriesColor(ui::ColorSeries::Warm, 5));
    for (int nr = -3; nr < 9; ++nr)
    {
        CAPTURE(nr);
        CHECK(composer::seriesColor(composer::ChannelKind::Visual, nr) == ui::seriesColor(ui::ColorSeries::Cool, nr));
        CHECK(composer::seriesColor(composer::ChannelKind::Audio, nr) == ui::seriesColor(ui::ColorSeries::Warm, nr));
        CHECK(ui::seriesColor(ui::ColorSeries::Cool, nr) != ui::seriesColor(ui::ColorSeries::Warm, nr));
    }
}

TEST_CASE("Loop S128 N1 b: the direction — no file under loop/ includes anything from composer/")
{
    const QDir app(looptest::repoRoot().filePath(QStringLiteral("projects/apps/LumiViz")));
    const QRegularExpression includeLine(QStringLiteral(R"(^\s*#\s*include\s*[<"]composer/)"),
                                        QRegularExpression::MultilineOption);
    int loaded = 0;
    QStringList violations;
    for (const QString& folder : {QStringLiteral("include/loop"), QStringLiteral("src/loop")})
    {
        REQUIRE(app.exists(folder));
        QDirIterator run(app.filePath(folder), {QStringLiteral("*.hpp"), QStringLiteral("*.cpp")}, QDir::Files,
                          QDirIterator::Subdirectories);
        while (run.hasNext())
        {
            QFile file(run.next());
            REQUIRE(file.open(QIODevice::ReadOnly));
            ++loaded;
            if (includeLine.match(QString::fromUtf8(file.readAll())).hasMatch()) violations << app.relativeFilePath(file.fileName());
        }
    }
    CHECK(loaded > 40);
    CHECK_MESSAGE(violations.isEmpty(), violations.join(QStringLiteral(", ")).toStdString());
}
