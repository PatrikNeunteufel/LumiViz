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

struct Wurzel
{
    explicit Wurzel(const QString& pfad) { muteprofile::setRootForTests(pfad); }
    ~Wurzel() { muteprofile::setRootForTests({}); }
    Wurzel(const Wurzel&) = delete;
    Wurzel& operator=(const Wurzel&) = delete;
};

QStringList namen()
{
    QStringList aus;
    for (const muteprofile::Entry& e : muteprofile::list())
        aus << (e.bundled ? QStringLiteral("[%1]").arg(e.name) : e.name);
    return aus;
}

}  // namespace

TEST_SUITE("ComposerMute")
{
    TEST_CASE("Der Verlauf: nach dem Profil hinunter auf den Zielpegel und wieder hinauf")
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

    TEST_CASE("Mitten in der Blende umgeschaltet: kein Sprung, der Rest dauert anteilig")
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

    TEST_CASE("Die Kurvenform bestimmt den Weg; ohne Dauer springt es; ein neues Profil gilt ab dem naechsten Umschalten")
    {
        MuteProfile weich;
        weich.fadeOutMs = 1000;
        weich.fadeInMs = 1000;
        weich.targetLevel = 0.0;
        weich.fadeOutShape = simpleFade(CurveShape::SCurve);
        weich.fadeInShape = simpleFade(CurveShape::EaseIn);
        MuteContour v;
        v.setProfile(weich);
        v.toggle(true, 0);
        // die S-Kurve: am Anfang langsamer als die Gerade, in der Mitte gleich, am Ende wieder langsamer
        CHECK(v.factorAt(100) > 0.9);
        CHECK(v.factorAt(500) == doctest::Approx(0.5));
        CHECK(v.factorAt(900) < 0.1);
        // die Ausblendung liest ihre Form rueckwaerts — wie am Clip
        CHECK(v.factorAt(250) == doctest::Approx(fadeLevel(weich.fadeOutShape, 0.25, true)));
        v.toggle(false, 5000);
        CHECK(v.factorAt(5250) == doctest::Approx(fadeLevel(weich.fadeInShape, 0.25, false)));
        CHECK(v.factorAt(5500) < 0.5);  // Ease in: kommt spaet

        // ein hartes Profil, mitten im Lauf gesetzt: die laufende Blende laeuft zu Ende
        MuteProfile hart;
        hart.fadeOutMs = 0;
        hart.fadeInMs = 0;
        hart.targetLevel = 0.0;
        v.setProfile(hart);
        CHECK(v.isFading(5500));
        CHECK(v.factorAt(6000) == doctest::Approx(1.0));
        // ab dem naechsten Umschalten gilt es: sofort unten, sofort oben
        v.toggle(true, 7000);
        CHECK(v.factorAt(7000) == doctest::Approx(0.0));
        CHECK_FALSE(v.isFading(7000));
        v.toggle(false, 7001);
        CHECK(v.factorAt(7001) == doctest::Approx(1.0));

        // „nur leiser": Zielpegel 100 % aendert nichts
        MuteProfile nichts;
        nichts.targetLevel = 1.0;
        v.setProfile(nichts);
        v.toggle(true, 8000);
        CHECK(v.factorAt(8100) == doctest::Approx(1.0));
        CHECK_FALSE(v.isFading(8100));
    }

    TEST_CASE("Das Profil: richten, als Datei und zurueck")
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
        MuteProfile gelesen;
        REQUIRE(profileFromJson(json, gelesen));
        CHECK(same(gelesen, p));
        CHECK(gelesen.fadeInMs == 2500);
        CHECK(gelesen.fadeInShape.points.front().form == CurveShape::Bezier);

        // etwas anderes ist kein Profil — das Ziel bleibt, wie es war
        QJsonObject fremd = json;
        fremd.insert(QStringLiteral("format"), QStringLiteral("lumiviz-curve"));
        MuteProfile unberuehrt = p;
        CHECK_FALSE(profileFromJson(fremd, unberuehrt));
        CHECK(same(unberuehrt, p));
        // ohne Formen: linear
        QJsonObject knapp;
        knapp.insert(QStringLiteral("format"), QStringLiteral("lumiviz-mute"));
        knapp.insert(QStringLiteral("level"), 0.5);
        REQUIRE(profileFromJson(knapp, gelesen));
        CHECK(same(gelesen.fadeOutShape, simpleFade()));
        CHECK(gelesen.fadeOutMs == 0);
    }

    TEST_CASE("Profile speichern, listen, laden, loeschen — eigene verdraengen mitgelieferte, die geschuetzt sind")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Wurzel wurzel(dir.path());
        CHECK(muteprofile::list().empty());

        MuteProfile p;
        p.targetLevel = 0.1;
        p.fadeOutMs = 250;
        QString pfad;
        REQUIRE(muteprofile::save(QStringLiteral("Meine Ansage"), p, &pfad));
        CHECK(pfad.endsWith(QStringLiteral("user/composer/mutes/Meine Ansage.lvmute")));
        CHECK(namen() == QStringList{QStringLiteral("Meine Ansage")});
        MuteProfile gelesen;
        REQUIRE(muteprofile::load(pfad, gelesen));
        CHECK(same(gelesen, p));
        CHECK_FALSE(muteprofile::save(QStringLiteral("   "), p));

        // ein mitgeliefertes, von Hand in den Asset-Ordner der Test-Wurzel
        const QString asset = muteprofile::assetFolder();
        REQUIRE(QDir().mkpath(asset));
        {
            MuteProfile hart;
            hart.fadeOutMs = 0;
            hart.fadeInMs = 0;
            QFile f(QDir(asset).filePath(QStringLiteral("meine ansage.lvmute")));
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(profileToJson(hart)).toJson());
            QFile g(QDir(asset).filePath(QStringLiteral("Hart.lvmute")));
            REQUIRE(g.open(QIODevice::WriteOnly));
            g.write(QJsonDocument(profileToJson(hart)).toJson());
        }
        // das eigene verdraengt das gleichnamige mitgelieferte
        CHECK(namen() == QStringList{QStringLiteral("[Hart]"), QStringLiteral("Meine Ansage")});
        const muteprofile::Entry hart = muteprofile::find(QStringLiteral("HART"));
        REQUIRE(hart.bundled);
        CHECK_FALSE(muteprofile::deleteKit(hart));
        CHECK(QFile::exists(hart.filePath));

        // unlesbar: abgelehnt
        QFile kaputt(QDir(asset).filePath(QStringLiteral("Kaputt.lvmute")));
        REQUIRE(kaputt.open(QIODevice::WriteOnly));
        kaputt.write("{ kein json");
        kaputt.close();
        CHECK_FALSE(muteprofile::load(kaputt.fileName(), gelesen));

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
        CHECK_FALSE(namen().contains(QStringLiteral("Meine Ansage")));
        CHECK(namen().contains(QStringLiteral("[meine ansage]")));
    }

    TEST_CASE("Der Schalter der App: setzt den Pegel am Player nach dem Profil — und sagt, was die Visuals sehen")
    {
        struct PegelPlayer : papp::PappPlayer
        {
            float p = 1.0f;
            int gesetzt = 0;
            [[nodiscard]] float level() const override { return p; }
            void setLevel(float neu) override
            {
                p = neu;
                ++gesetzt;
            }
        } player;
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Wurzel wurzel(dir.path());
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

            MuteProfile profil;
            profil.fadeOutMs = 400;
            profil.fadeInMs = 1000;
            profil.targetLevel = 0.2;
            REQUIRE(muteprofile::save(QStringLiteral("Ansage"), profil));
            muteprofile::setSelected(QStringLiteral("Ansage"));

            CHECK(MuteSwitch::present() == nullptr);
            CHECK(muteFactorForVisuals() == 1.0f);  // ohne Schalter: nichts wird angefasst
            MuteSwitch& schalter = MuteSwitch::instance();
            CHECK(MuteSwitch::present() == &schalter);
            std::int64_t zeit = 0;
            schalter.setClockForTests([&zeit] { return zeit; });
            schalter.loadProfile();
            schalter.setPlayer(&player);
            CHECK(player.p == doctest::Approx(1.0f));
            int gemeldet = 0;
            QObject::connect(&schalter, &MuteSwitch::toggled, &app, [&gemeldet](bool) { ++gemeldet; });

            // stumm: der Pegel des Players geht nach dem Profil hinunter
            schalter.toggle(true);
            CHECK(schalter.muted());
            CHECK(gemeldet == 1);
            zeit = 200;
            schalter.bar();
            CHECK(player.p == doctest::Approx(0.6f));
            zeit = 400;
            schalter.bar();
            CHECK(player.p == doctest::Approx(0.2f));
            // die Visuals sehen davon nichts (Vorgabe des Profils)
            CHECK(schalter.factorForVisuals() == 1.0);
            CHECK(muteFactorForVisuals() == 1.0f);
            schalter.toggle(true);  // derselbe Zustand: nichts geschieht
            CHECK(gemeldet == 1);

            // und wieder hinauf
            schalter.toggle(false);
            CHECK(gemeldet == 2);
            zeit = 900;
            schalter.bar();
            CHECK(player.p == doctest::Approx(0.6f));
            zeit = 1400;
            schalter.bar();
            CHECK(player.p == doctest::Approx(1.0f));

            // ein Profil mit „Visuals follow": Spektrum und Wellenform gehen mit —
            // die ganze Absenkung lang, auch waehrend der Ton zurueckkommt
            profil.visualsFollow = true;
            REQUIRE(muteprofile::save(QStringLiteral("Ansage"), profil));
            schalter.loadProfile();
            zeit = 5000;
            schalter.toggle(true);
            zeit = 5200;
            CHECK(schalter.factorForVisuals() == doctest::Approx(0.6));
            CHECK(muteFactorForVisuals() == doctest::Approx(0.6f));
            zeit = 6000;
            CHECK(schalter.factorForVisuals() == doctest::Approx(0.2));
            schalter.toggle(false);
            zeit = 6500;
            CHECK(schalter.factorForVisuals() == doctest::Approx(0.6));
            zeit = 7000;
            CHECK(schalter.factorForVisuals() == doctest::Approx(1.0));

            // ein Player, der spaeter dazukommt, bekommt den Pegel, der gerade gilt
            schalter.toggle(true);
            zeit = 9000;
            PegelPlayer spaeter;
            schalter.setPlayer(&spaeter);
            CHECK(spaeter.p == doctest::Approx(0.2f));
            schalter.setPlayer(nullptr);
            schalter.setClockForTests(nullptr);
            QSettings().clear();
        }
        // mit der QApplication geht auch der Schalter
        CHECK(MuteSwitch::present() == nullptr);
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }

    TEST_CASE("Jedes mitgelieferte Mute-Profil laedt")
    {
        const QString ordner = muteprofile::assetFolder();
        REQUIRE_MESSAGE(!ordner.isEmpty(), "asset/composer/mutes nicht gefunden");
        int mitgeliefert = 0;
        for (const muteprofile::Entry& e : muteprofile::list())
        {
            if (!e.bundled) continue;
            ++mitgeliefert;
            CAPTURE(e.name.toStdString());
            MuteProfile profil;
            REQUIRE(muteprofile::load(e.filePath, profil));
            CHECK(profil.targetLevel >= 0.0);
            CHECK(profil.targetLevel < 1.0);  // sonst taete der Knopf nichts
            CHECK(profil.fadeOutShape.value(1.0) == doctest::Approx(1.0));
            CHECK(profil.fadeInShape.value(1.0) == doctest::Approx(1.0));
        }
        CHECK(mitgeliefert == 3);
        // die drei, mit ihren Werten
        MuteProfile ansage;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Announcement")).filePath, ansage));
        CHECK(ansage.targetLevel == doctest::Approx(0.2));
        CHECK(ansage.fadeOutMs == 400);
        CHECK(ansage.fadeInMs == 1500);
        MuteProfile hart;
        REQUIRE(muteprofile::load(muteprofile::find(QStringLiteral("Hard mute")).filePath, hart));
        CHECK(hart.targetLevel == doctest::Approx(0.0));
        CHECK(hart.fadeOutMs == 0);
    }
}
