/**
 ****************************************************************************************
 * @file   test_ComposerMute.cpp
 * @brief  Composer: Mute fuer spontane Durchsagen — das Mute-Profil, sein
 *         Verlauf ueber der Zeit und die Profile als Dateien
 *         (Vorgabe Patrik S101; docs/ui/Composer_Konzept.md §4)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Nur das Modell: kein Ton, kein Fenster. Die Zeit reicht der Test herein.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Mute.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>

using namespace lumi::composer;

namespace
{

struct Root
{
    explicit Root(const QString& filePath) { muteprofile::setRootForTests(filePath); }
    ~Root() { muteprofile::setRootForTests({}); }
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
};

QStringList names()
{
    QStringList out;
    for (const muteprofile::Entry& e : muteprofile::list())
        out << (e.bundled ? QStringLiteral("[%1]").arg(e.name) : e.name);
    return out;
}

}  // namespace

TEST_SUITE("ComposerMute")
{
    TEST_CASE("The contour: down to the target level by the profile and up again")
    {
        MuteProfile p;
        p.fadeOutMs = 400;
        p.fadeInMs = 1000;
        p.targetLevel = 0.2;
        MuteContour v;
        v.setProfile(p);

        // am Anfang: voll, nichts blendet
        CHECK_FALSE(v.muted());
        CHECK(v.factorAt(0) == doctest::Approx(1.0));
        CHECK_FALSE(v.isFading(0));

        // stumm: linear in 400 ms von 1 auf 0,2 — und dort bleibt es
        v.toggle(true, 10000);
        CHECK(v.muted());
        CHECK(v.factorAt(10000) == doctest::Approx(1.0));
        CHECK(v.factorAt(10100) == doctest::Approx(0.8));
        CHECK(v.factorAt(10200) == doctest::Approx(0.6));
        CHECK(v.isFading(10399));
        CHECK(v.factorAt(10400) == doctest::Approx(0.2));
        CHECK_FALSE(v.isFading(10400));
        CHECK(v.factorAt(99999) == doctest::Approx(0.2));

        // derselbe Zustand noch einmal: nichts beginnt neu
        v.toggle(true, 50000);
        CHECK(v.factorAt(50000) == doctest::Approx(0.2));

        // zurueck: in 1000 ms von 0,2 auf 1
        v.toggle(false, 60000);
        CHECK_FALSE(v.muted());
        CHECK(v.factorAt(60000) == doctest::Approx(0.2));
        CHECK(v.factorAt(60500) == doctest::Approx(0.6));
        CHECK(v.factorAt(61000) == doctest::Approx(1.0));
        CHECK(v.factorAt(70000) == doctest::Approx(1.0));
    }

    TEST_CASE("Switched in the middle of the fade: no jump and the rest lasts proportionally")
    {
        MuteProfile p;
        p.fadeOutMs = 400;
        p.fadeInMs = 1000;
        p.targetLevel = 0.0;
        MuteContour v;
        v.setProfile(p);

        v.toggle(true, 0);
        CHECK(v.factorAt(100) == doctest::Approx(0.75));
        // nach einem Viertel des Wegs wieder zurueck: von 0,75 aus, ein Viertel der Einblendzeit
        v.toggle(false, 100);
        CHECK(v.factorAt(100) == doctest::Approx(0.75));
        CHECK(v.factorAt(225) == doctest::Approx(0.875));
        CHECK(v.isFading(349));
        CHECK(v.factorAt(350) == doctest::Approx(1.0));
        CHECK_FALSE(v.isFading(350));

        // und umgekehrt: mitten im Einblenden wieder stumm
        v.toggle(true, 1000);
        v.toggle(false, 1400);  // ganz unten
        CHECK(v.factorAt(1900) == doctest::Approx(0.5));
        v.toggle(true, 1900);  // von 0,5 hinunter: die halbe Ausblendzeit
        CHECK(v.factorAt(1900) == doctest::Approx(0.5));
        CHECK(v.factorAt(2000) == doctest::Approx(0.25));
        CHECK(v.factorAt(2100) == doctest::Approx(0.0));
    }

    TEST_CASE("The curve shape determines the path; without duration it jumps; a new profile applies from the next switch on")
    {
        MuteProfile soft;
        soft.fadeOutMs = 1000;
        soft.fadeInMs = 1000;
        soft.targetLevel = 0.0;
        soft.fadeOutShape = simpleFade(CurveShape::SCurve);
        soft.fadeInShape = simpleFade(CurveShape::EaseIn);
        MuteContour v;
        v.setProfile(soft);
        v.toggle(true, 0);
        // die S-Kurve: am Anfang langsamer als die Gerade, in der Mitte gleich, am Ende wieder langsamer
        CHECK(v.factorAt(100) > 0.9);
        CHECK(v.factorAt(500) == doctest::Approx(0.5));
        CHECK(v.factorAt(900) < 0.1);
        // die Ausblendung liest ihre Form rueckwaerts — wie am Clip
        CHECK(v.factorAt(250) == doctest::Approx(fadeLevel(soft.fadeOutShape, 0.25, true)));
        v.toggle(false, 5000);
        CHECK(v.factorAt(5250) == doctest::Approx(fadeLevel(soft.fadeInShape, 0.25, false)));
        CHECK(v.factorAt(5500) < 0.5);  // Ease in: kommt spaet

        // ein hartes Profil, mitten im Lauf gesetzt: die laufende Blende laeuft zu Ende
        MuteProfile hard;
        hard.fadeOutMs = 0;
        hard.fadeInMs = 0;
        hard.targetLevel = 0.0;
        v.setProfile(hard);
        CHECK(v.isFading(5500));
        CHECK(v.factorAt(6000) == doctest::Approx(1.0));
        // ab dem naechsten Umschalten gilt es: sofort unten, sofort oben
        v.toggle(true, 7000);
        CHECK(v.factorAt(7000) == doctest::Approx(0.0));
        CHECK_FALSE(v.isFading(7000));
        v.toggle(false, 7001);
        CHECK(v.factorAt(7001) == doctest::Approx(1.0));

        // „nur leiser": Zielpegel 100 % aendert nichts
        MuteProfile nothing;
        nothing.targetLevel = 1.0;
        v.setProfile(nothing);
        v.toggle(true, 8000);
        CHECK(v.factorAt(8100) == doctest::Approx(1.0));
        CHECK_FALSE(v.isFading(8100));
    }

    TEST_CASE("The profile: sanitize; as a file and back")
    {
        MuteProfile p;
        p.fadeOutMs = -5;
        p.fadeInMs = 2500;
        p.targetLevel = 3.0;
        p.fadeInShape = simpleFade(CurveShape::Bezier, {0.2, 0.9, 0.5, 1.0});
        p.sanitize();
        CHECK(p.fadeOutMs == 0);
        CHECK(p.targetLevel == doctest::Approx(1.0));

        p.targetLevel = 0.35;
        p.fadeOutMs = 300;
        const QJsonObject json = profileToJson(p);
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-mute"));
        CHECK(json.value(QStringLiteral("level")).toDouble() == doctest::Approx(0.35));
        MuteProfile loaded;
        REQUIRE(profileFromJson(json, loaded));
        CHECK(same(loaded, p));
        CHECK(loaded.fadeInMs == 2500);
        CHECK(loaded.fadeInShape.points.front().form == CurveShape::Bezier);

        // etwas anderes ist kein Profil — das Ziel bleibt, wie es war
        QJsonObject foreign = json;
        foreign.insert(QStringLiteral("format"), QStringLiteral("lumiviz-curve"));
        MuteProfile untouched = p;
        CHECK_FALSE(profileFromJson(foreign, untouched));
        CHECK(same(untouched, p));
        // ohne Formen: linear
        QJsonObject tight;
        tight.insert(QStringLiteral("format"), QStringLiteral("lumiviz-mute"));
        tight.insert(QStringLiteral("level"), 0.5);
        REQUIRE(profileFromJson(tight, loaded));
        CHECK(same(loaded.fadeOutShape, simpleFade()));
        CHECK(loaded.fadeOutMs == 0);
    }

    TEST_CASE("Profiles: save; list; load; delete — own ones displace bundled ones and those are protected")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Root root(dir.path());
        CHECK(muteprofile::list().empty());

        MuteProfile p;
        p.targetLevel = 0.1;
        p.fadeOutMs = 250;
        QString filePath;
        REQUIRE(muteprofile::save(QStringLiteral("Meine Ansage"), p, &filePath));
        CHECK(filePath.endsWith(QStringLiteral("user/composer/mutes/Meine Ansage.lvmute")));
        CHECK(names() == QStringList{QStringLiteral("Meine Ansage")});
        MuteProfile loaded;
        REQUIRE(muteprofile::load(filePath, loaded));
        CHECK(same(loaded, p));
        CHECK_FALSE(muteprofile::save(QStringLiteral("   "), p));

        // ein mitgeliefertes, von Hand in den Asset-Ordner der Test-Wurzel
        const QString asset = muteprofile::assetFolder();
        REQUIRE(QDir().mkpath(asset));
        {
            MuteProfile hard;
            hard.fadeOutMs = 0;
            hard.fadeInMs = 0;
            QFile f(QDir(asset).filePath(QStringLiteral("meine ansage.lvmute")));
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(profileToJson(hard)).toJson());
            QFile g(QDir(asset).filePath(QStringLiteral("Hart.lvmute")));
            REQUIRE(g.open(QIODevice::WriteOnly));
            g.write(QJsonDocument(profileToJson(hard)).toJson());
        }
        // das eigene verdraengt das gleichnamige mitgelieferte
        CHECK(names() == QStringList{QStringLiteral("[Hart]"), QStringLiteral("Meine Ansage")});
        const muteprofile::Entry hard = muteprofile::find(QStringLiteral("HART"));
        REQUIRE(hard.bundled);
        CHECK_FALSE(muteprofile::deleteKit(hard));
        CHECK(QFile::exists(hard.filePath));

        // unlesbar: abgelehnt
        QFile broken(QDir(asset).filePath(QStringLiteral("Kaputt.lvmute")));
        REQUIRE(broken.open(QIODevice::WriteOnly));
        broken.write("{ kein json");
        broken.close();
        CHECK_FALSE(muteprofile::load(broken.fileName(), loaded));

        // das gewaehlte Profil ueber den Neustart: der Name; fehlt es, gilt die Vorgabe
        const QString org = QCoreApplication::organizationName();
        const QString app = QCoreApplication::applicationName();
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerMute"));
        QSettings().clear();
        CHECK(muteprofile::selected().isEmpty());
        CHECK(same(muteprofile::selectedProfile(), MuteProfile{}));
        muteprofile::setSelected(QStringLiteral("Meine Ansage"));
        CHECK(same(muteprofile::selectedProfile(), p));
        muteprofile::setSelected(QStringLiteral("Gibt es nicht"));
        CHECK(same(muteprofile::selectedProfile(), MuteProfile{}));
        muteprofile::setSelected(QString());
        CHECK(muteprofile::selected().isEmpty());
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(app);

        // loeschen
        CHECK(muteprofile::deleteKit(muteprofile::find(QStringLiteral("Meine Ansage"))));
        // das eigene ist weg, das mitgelieferte gleichen Namens wieder zu sehen
        CHECK_FALSE(names().contains(QStringLiteral("Meine Ansage")));
        CHECK(names().contains(QStringLiteral("[meine ansage]")));
    }

    TEST_CASE("The switch of the app: sets the level at the Player by the profile — and says what the visuals see")
    {
        struct LevelPlayer : fake::FakePlayer
        {
            float p = 1.0f;
            int isSet = 0;
            [[nodiscard]] float level() const override { return p; }
            void setLevel(float fresh) override
            {
                p = fresh;
                ++isSet;
            }
        } player;
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Root root(dir.path());
        const QString org = QCoreApplication::organizationName();
        const QString name = QCoreApplication::applicationName();
        {
            int argc = 1;
            char arg0[10] = "UnitTests";
            char* argv[2] = {arg0, nullptr};
            QCoreApplication app(argc, argv);
            QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
            QCoreApplication::setApplicationName(QStringLiteral("ComposerMute"));
            QSettings().clear();

            MuteProfile profile;
            profile.fadeOutMs = 400;
            profile.fadeInMs = 1000;
            profile.targetLevel = 0.2;
            REQUIRE(muteprofile::save(QStringLiteral("Ansage"), profile));
            muteprofile::setSelected(QStringLiteral("Ansage"));

            CHECK(MuteSwitch::present() == nullptr);
            CHECK(muteFactorForVisuals() == 1.0f);  // ohne Schalter: nichts wird angefasst
            MuteSwitch& switchControl = MuteSwitch::instance();
            CHECK(MuteSwitch::present() == &switchControl);
            std::int64_t time = 0;
            switchControl.setClockForTests([&time] { return time; });
            switchControl.loadProfile();
            switchControl.setPlayer(&player);
            CHECK(player.p == doctest::Approx(1.0f));
            int reported = 0;
            QObject::connect(&switchControl, &MuteSwitch::toggled, &app, [&reported](bool) { ++reported; });

            // stumm: der Pegel des Players geht nach dem Profil hinunter
            switchControl.toggle(true);
            CHECK(switchControl.muted());
            CHECK(reported == 1);
            time = 200;
            switchControl.bar();
            CHECK(player.p == doctest::Approx(0.6f));
            time = 400;
            switchControl.bar();
            CHECK(player.p == doctest::Approx(0.2f));
            // die Visuals sehen davon nichts (Vorgabe des Profils)
            CHECK(switchControl.factorForVisuals() == 1.0);
            CHECK(muteFactorForVisuals() == 1.0f);
            switchControl.toggle(true);  // derselbe Zustand: nichts geschieht
            CHECK(reported == 1);

            // und wieder hinauf
            switchControl.toggle(false);
            CHECK(reported == 2);
            time = 900;
            switchControl.bar();
            CHECK(player.p == doctest::Approx(0.6f));
            time = 1400;
            switchControl.bar();
            CHECK(player.p == doctest::Approx(1.0f));

            // ein Profil mit „Visuals follow": Spektrum und Wellenform gehen mit —
            // die ganze Absenkung lang, auch waehrend der Ton zurueckkommt
            profile.visualsFollow = true;
            REQUIRE(muteprofile::save(QStringLiteral("Ansage"), profile));
            switchControl.loadProfile();
            time = 5000;
            switchControl.toggle(true);
            time = 5200;
            CHECK(switchControl.factorForVisuals() == doctest::Approx(0.6));
            CHECK(muteFactorForVisuals() == doctest::Approx(0.6f));
            time = 6000;
            CHECK(switchControl.factorForVisuals() == doctest::Approx(0.2));
            switchControl.toggle(false);
            time = 6500;
            CHECK(switchControl.factorForVisuals() == doctest::Approx(0.6));
            time = 7000;
            CHECK(switchControl.factorForVisuals() == doctest::Approx(1.0));

            // ein Player, der spaeter dazukommt, bekommt den Pegel, der gerade gilt
            switchControl.toggle(true);
            time = 9000;
            LevelPlayer later;
            switchControl.setPlayer(&later);
            CHECK(later.p == doctest::Approx(0.2f));
            switchControl.setPlayer(nullptr);
            switchControl.setClockForTests(nullptr);
            QSettings().clear();
        }
        // mit der QApplication geht auch der Schalter
        CHECK(MuteSwitch::present() == nullptr);
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }

    TEST_CASE("Every bundled mute profile loads")
    {
        const QString folder = muteprofile::assetFolder();
        REQUIRE_MESSAGE(!folder.isEmpty(), "asset/composer/mutes not found");
        int bundled = 0;
        for (const muteprofile::Entry& e : muteprofile::list())
        {
            if (!e.bundled) continue;
            ++bundled;
            CAPTURE(e.name.toStdString());
            MuteProfile profile;
            REQUIRE(muteprofile::load(e.filePath, profile));
            CHECK(profile.targetLevel >= 0.0);
            CHECK(profile.targetLevel < 1.0);  // sonst taete der Knopf nichts
            CHECK(profile.fadeOutShape.value(1.0) == doctest::Approx(1.0));
            CHECK(profile.fadeInShape.value(1.0) == doctest::Approx(1.0));
        }
        CHECK(bundled == 3);
        // die drei, mit ihren Werten
        MuteProfile announcement;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Announcement")).filePath, announcement));
        CHECK(announcement.targetLevel == doctest::Approx(0.2));
        CHECK(announcement.fadeOutMs == 400);
        CHECK(announcement.fadeInMs == 1500);
        MuteProfile hard;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Hard mute")).filePath, hard));
        CHECK(hard.targetLevel == doctest::Approx(0.0));
        CHECK(hard.fadeOutMs == 0);
    }
}
