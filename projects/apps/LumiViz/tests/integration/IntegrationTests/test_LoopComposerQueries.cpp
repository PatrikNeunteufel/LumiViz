/**
 ****************************************************************************************
 * @file   test_LoopComposerAbfragen.cpp
 * @brief  Loop, S128: der Loop haengt nicht am Composer — die drei Fragen ueber
 *         `loop/ComposerAbfragen`, die Farbreihen in `UI/widgets/Farbreihen`
 *         (Entscheid Patrik N1 b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Fenster. Der letzte Fall liest die Quellen
 * von `loop/` aus dem Repo und haelt die Richtung fest: kein `#include` aus
 * `composer/`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"  // repoWurzel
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
                                     return std::vector<double>{1250.0, 300.0};  // der lauteste zuerst (S130, W8 a)
                                 },
                                 [] { return true; }});
    CHECK(loop::composerLeadsAudio());
    isLeading = false;
    CHECK_FALSE(loop::composerLeadsAudio());  // gefragt wird jedes Mal, nicht einmal gemerkt
    CHECK(loop::composerLoopPositionMs(QStringLiteral("beat.lvloop")) == 1250.0);
    CHECK(loop::composerLoopPositionsMs(QStringLiteral("beat.lvloop")) == std::vector<double>{1250.0, 300.0});
    CHECK(asked == QStringLiteral("beat.lvloop"));
    CHECK(loop::followPlayheadPageWise());

    // nur eine der drei angemeldet: die anderen geben die Vorgabe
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
    // ohne geladene Komposition fuehrt keine Sitzung den Ton
    CHECK(loop::composerLeadsAudio() == composer::leadsAudio());
    CHECK_FALSE(loop::composerLeadsAudio());
    CHECK(loop::composerLoopPositionsMs(QStringLiteral("beat.lvloop")) == composer::loopPositionsMs(QStringLiteral("beat.lvloop")));
    CHECK(loop::composerLoopPositionMs(QStringLiteral("beat.lvloop")) == -1.0);
    loop::setComposerQueries({});  // die anderen Faelle laufen ohne Anmeldung
}

TEST_CASE("Loop S128 N1 b: the color series — cool and warm; they wrap around; the Composer takes the same ones")
{
    CHECK(ui::kSeriesColors == 6);
    CHECK(composer::kSeriesColors == ui::kSeriesColors);
    CHECK(ui::seriesColor(ui::ColorSeries::Cool, 0) == 0x5785A5);  // das Blau, das CH1 schon immer hatte
    CHECK(ui::seriesColor(ui::ColorSeries::Warm, 0) == 0x967855);   // das Orange der Audio-Clips bis S99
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
