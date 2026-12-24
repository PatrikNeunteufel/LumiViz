/**
 * @file test_LoopKits.cpp
 * @brief Loop, stage 21a: kits as a unit of their own: roles, the file `.lvkit`,
 *        the store, the kit change, the bundled kits and their level
 *        (docs/audio/Loop_Konzept.md §4l; decisions K1 a to K9 a, Patrik S123)
 *
 * Without sound, without a window. Own kits are in a throwaway folder
 * (`setOwnKitFolderForTests`); the test reads the bundled ones from the
 * working directory: start the test exe from the project root.
 * `LUMIVIZ_KIT_LEVEL_FILE=<datei.tsv>` stores the level of each sound according to EBU R128
 * (since stage 27d), for `make_kits.py --measurement`.
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/Level.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <map>

using namespace lumi::loop;

namespace
{

struct KitApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Own kits in a throwaway folder.
struct KitFolder
{
    QTemporaryDir tmp;
    QString folder;
    KitFolder()
    {
        REQUIRE(tmp.isValid());
        folder = QDir(tmp.path()).filePath(QStringLiteral("kits"));
        setOwnKitFolderForTests(folder);
    }
    ~KitFolder() { setOwnKitFolderForTests(QString()); }
};

Track lane(const QString& name, const QString& sound, const QString& instrument = {})
{
    Track s(name, sound);
    s.instrument = instrument;
    return s;
}

KitSound kk(const QString& role, const QString& sound, double loudness = 1.0, double pan = 0.0)
{
    KitSound k;
    k.role = role;
    k.sound = sound;
    k.loudness = loudness;
    k.pan = pan;
    return k;
}

}  // namespace

TEST_SUITE("Loop Kits")
{
    TEST_CASE("Loop Kits: roles — read; write; numbered (K5 a)")
    {
        CHECK(roleKinds().size() == 11);
        CHECK(readRole(QStringLiteral("kick")) == Role{QStringLiteral("kick"), 1});
        CHECK(readRole(QStringLiteral("  Open Hat ")) == Role{QStringLiteral("open hat"), 1});
        CHECK(readRole(QStringLiteral("tom 3")) == Role{QStringLiteral("tom"), 3});
        CHECK(readRole(QStringLiteral("tom")) == Role{QStringLiteral("tom"), 1});
        CHECK(readRole(QStringLiteral("crash 2")) == Role{QStringLiteral("crash"), 2});
        CHECK_FALSE(readRole(QStringLiteral("cowbell")).has_value());
        CHECK_FALSE(readRole(QStringLiteral("tom 0")).has_value());
        CHECK_FALSE(readRole(QStringLiteral("2")).has_value());
        CHECK_FALSE(readRole(QString()).has_value());
        CHECK(roleText({QStringLiteral("tom"), 1}) == QStringLiteral("tom 1"));
        CHECK(roleText({QStringLiteral("perc"), 2}) == QStringLiteral("perc 2"));
        CHECK(roleText({QStringLiteral("kick"), 1}) == QStringLiteral("kick"));
        CHECK(roleText({QStringLiteral("kick"), 2}) == QStringLiteral("kick 2"));
    }

    TEST_CASE("Loop Kits: guess roles — from instrument; sound; name; toms from low to high (K1 a)")
    {
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("kit:kick"))) == QStringLiteral("kick"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("lib:hat_707_open"))) == QStringLiteral("open hat"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("lib:hat_808_closed"))) == QStringLiteral("hat"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("kit:snare"), QStringLiteral("drum_ride"))) ==
              QStringLiteral("ride"));  // the instrument counts before the sound
        CHECK(guessRoleKind(lane(QStringLiteral("Hi-Hat"), QString())) == QStringLiteral("hat"));
        CHECK(guessRoleKind(lane(QStringLiteral("Open Hat"), QString())) == QStringLiteral("open hat"));
        CHECK(guessRoleKind(lane(QStringLiteral("Shaker"), QString())) == QStringLiteral("perc"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("lib:snap"))) == QStringLiteral("clap"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("lib:voice_male_hey"))) == QStringLiteral("fx"));
        CHECK(guessRoleKind(lane(QStringLiteral("X"), QStringLiteral("C:/samples/My Kick 2.wav"))) == QStringLiteral("kick"));
        CHECK(guessRoleKind(lane(QStringLiteral("Bottom"), QStringLiteral("user:bloop"))).isEmpty());

        Pattern m;
        m.lanes = {lane(QStringLiteral("Tom High"), QStringLiteral("kit:tom")), lane(QStringLiteral("Kick"), QStringLiteral("kit:kick")),
                    lane(QStringLiteral("Tom Low"), QStringLiteral("kit:tom")), lane(QStringLiteral("Perc"), QStringLiteral("lib:conga_high")),
                    lane(QStringLiteral("Perc 2"), QStringLiteral("lib:darbuka_tak")), lane(QStringLiteral("Bloop"), QStringLiteral("user:bloop"))};
        m.lanes[4].role = QStringLiteral("perc 1");  // already set: stays
        guessRoles(m);
        CHECK(m.lanes[0].role == QStringLiteral("tom 2"));
        CHECK(m.lanes[1].role == QStringLiteral("kick"));
        CHECK(m.lanes[2].role == QStringLiteral("tom 1"));  // low before high
        CHECK(m.lanes[3].role == QStringLiteral("perc 2"));  // perc 1 was taken
        CHECK(m.lanes[4].role == QStringLiteral("perc 1"));
        CHECK(m.lanes[5].role.isEmpty());  // cannot be guessed
    }

    TEST_CASE("Loop Kits: the file .lvkit — there and back; paths relative; unknown content is dropped; version of tomorrow")
    {
        const KitFolder u;
        DrumKit kit;
        kit.title = QStringLiteral("Mein Kit");
        kit.description = QStringLiteral("Ein Test.");
        kit.sounds = {kk(QStringLiteral("kick"), QStringLiteral("lib:kick_909"), 0.9),
                       kk(QStringLiteral("hat"), QDir(u.tmp.path()).filePath(QStringLiteral("kits/klang/hat.wav")), 0.5, 0.2)};
        KitSound tom = kk(QStringLiteral("tom 2"), QStringLiteral("kit:tom"));
        tom.instrument = QStringLiteral("drum_tom_high");
        tom.height = 38;
        tom.durationMs = 300;
        kit.sounds.push_back(tom);

        const QString file = ownKitFile(QStringLiteral("mein_kit"));
        REQUIRE_FALSE(file.isEmpty());
        REQUIRE(saveKit(file, kit));
        QFile f(file);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject json = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-kit"));
        CHECK(json.value(QStringLiteral("version")).toInt() == kKitFormatVersion);
        const QJsonArray roles = json.value(QStringLiteral("roles")).toArray();
        REQUIRE(roles.size() == 3);
        CHECK(roles.at(1).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("klang/hat.wav"));  // relative
        CHECK_FALSE(roles.at(0).toObject().contains(QStringLiteral("instrument")));
        CHECK(roles.at(2).toObject().value(QStringLiteral("note")).toInt() == 38);

        DrumKit loaded;
        REQUIRE(fetchKit(QStringLiteral("user:mein_kit"), loaded));
        CHECK(loaded.name == QStringLiteral("user:mein_kit"));
        loaded.name = kit.name;
        CHECK(loaded == kit);
        REQUIRE(ownKits().size() == 1);
        CHECK(ownKits()[0].name == QStringLiteral("user:mein_kit"));
        CHECK(fetchKit(file, loaded));  // for the path too
        CHECK_FALSE(fetchKit(QStringLiteral("user:gibt_es_nicht"), loaded));
        CHECK(ownKitFile(QStringLiteral("Mein Kit")).isEmpty());  // not a valid name

        // --- unknown and duplicate roles are dropped, values within limits
        QJsonObject wild = asJson(kit);
        QJsonArray r = wild.value(QStringLiteral("roles")).toArray();
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("cowbell")}, {QStringLiteral("sound"), QStringLiteral("kit:clap")}});
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("KICK")}, {QStringLiteral("sound"), QStringLiteral("kit:kick")}});
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("perc")}, {QStringLiteral("sound"), QStringLiteral("lib:rim")},
                             {QStringLiteral("volume"), 7.0}, {QStringLiteral("pan"), -3.0}});
        wild[QStringLiteral("roles")] = r;
        DrumKit cleaned;
        REQUIRE(fromJson(wild, cleaned));
        REQUIRE(cleaned.sounds.size() == 4);
        CHECK(cleaned.sounds[0].sound == QStringLiteral("lib:kick_909"));  // the first kick counts
        CHECK(cleaned.sounds[3].role == QStringLiteral("perc 1"));
        CHECK(cleaned.sounds[3].loudness == 1.0);
        CHECK(cleaned.sounds[3].pan == -1.0);

        // --- a version from tomorrow
        wild[QStringLiteral("version")] = kKitFormatVersion + 1;
        bool tooNew = false;
        CHECK_FALSE(fromJson(wild, cleaned, {}, &tooNew));
        CHECK(tooNew);
        wild[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(wild, cleaned));
    }

    TEST_CASE("Loop Kits: the kit change — role meets role; the highest number; without counterpart; missing; changed (K2 a; K4 a; K5 a)")
    {
        DrumKit kit;
        kit.name = QStringLiteral("probe");
        kit.sounds = {kk(QStringLiteral("kick"), QStringLiteral("lib:kick_909"), 0.9),
                       kk(QStringLiteral("hat"), QStringLiteral("lib:hat_808_closed"), 0.5, 0.2),
                       kk(QStringLiteral("tom 1"), QStringLiteral("kit:tom"), 0.7, -0.25),
                       kk(QStringLiteral("tom 2"), QStringLiteral("kit:tom"), 0.7, 0.25),
                       kk(QStringLiteral("crash"), QString(), 0.6)};
        kit.sounds[4].instrument = QStringLiteral("drum_crash");

        Pattern m;
        m.lanes = {lane(QStringLiteral("Kick"), QStringLiteral("kit:kick")), lane(QStringLiteral("Snare"), QStringLiteral("kit:snare")),
                    lane(QStringLiteral("Tom 1"), QStringLiteral("kit:tom")), lane(QStringLiteral("Tom 2"), QStringLiteral("kit:tom")),
                    lane(QStringLiteral("Tom 3"), QStringLiteral("kit:tom")), lane(QStringLiteral("Bloop"), QStringLiteral("user:bloop"))};
        m.rows = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}, {1, 1, 0, 0}, {0, 0, 1, 1}};
        const auto steps = m.rows;

        const KitChange w = applyKit(m, kit);
        CHECK(m.rows == steps);  // the steps stay
        CHECK(m.kit == QStringLiteral("probe"));
        CHECK(w.hit == 4);
        CHECK(m.lanes[0].sound == QStringLiteral("lib:kick_909"));
        CHECK(m.lanes[0].loudness == 0.9);
        CHECK(m.lanes[1].sound == QStringLiteral("kit:snare"));  // the kit has no snare: it stays
        CHECK(w.withoutCounterpart == QStringList{QStringLiteral("snare")});
        CHECK(m.lanes[4].role == QStringLiteral("tom 3"));
        CHECK(m.lanes[4].pan == 0.25);  // tom 3 takes the highest one, tom 2
        CHECK(m.lanes[5].sound == QStringLiteral("user:bloop"));  // without a role: stays
        CHECK(w.missing == QStringList{QStringLiteral("hat"), QStringLiteral("crash")});
        CHECK_FALSE(deviates(m, kit));

        m.lanes[0].loudness = 0.5;
        CHECK(deviates(m, kit));  // „(changed)"
        applyKit(m, kit);
        CHECK_FALSE(deviates(m, kit));

        // --- an instrument from the kit, and back to a sample
        Pattern withCrash;
        withCrash.lanes = {lane(QStringLiteral("Crash"), QStringLiteral("kit:hat_open"))};
        CHECK(guessRoleKind(withCrash.lanes[0]) == QStringLiteral("open hat"));  // the sound counts before the name
        withCrash.lanes[0].role = QStringLiteral("crash");                     // set by hand (click on the label)
        applyKit(withCrash, kit);
        CHECK(withCrash.lanes[0].instrument == QStringLiteral("drum_crash"));
        CHECK(withCrash.lanes[0].sound == QStringLiteral("kit:hat_open"));  // stays for an older program
        CHECK(withCrash.lanes[0].height == 36);
        DrumKit otherOne;
        otherOne.name = QStringLiteral("anderes");
        otherOne.sounds = {kk(QStringLiteral("crash"), QStringLiteral("lib:hat_707_open"))};
        applyKit(withCrash, otherOne);
        CHECK(withCrash.lanes[0].instrument.isEmpty());
        CHECK(withCrash.lanes[0].sound == QStringLiteral("lib:hat_707_open"));

        // --- Save as kit...: from the tracks, the first one per role
        const DrumKit saved = kitFromPattern(m, QStringLiteral("Aus dem Muster"));
        CHECK(saved.title == QStringLiteral("Aus dem Muster"));
        REQUIRE(saved.sounds.size() == 5);  // kick, snare, tom 1, tom 2, tom 3; bloop has no role
        CHECK(saved.sounds[0].role == QStringLiteral("kick"));
        CHECK(saved.sounds[0].loudness == 0.9);
    }

    TEST_CASE("Loop Kits: role and kit in the .lvloop — optional; without a new version (K1 a; K4 a)")
    {
        Loop loop;
        Pattern m;
        m.name = QStringLiteral("Beat");
        m.lanes = {lane(QStringLiteral("Kick"), QStringLiteral("kit:kick")), lane(QStringLiteral("Hat"), QStringLiteral("kit:hat_closed"))};
        m.lanes[0].role = QStringLiteral("kick");
        m.kit = QStringLiteral("808");
        loop.pattern.push_back(m);
        loop.sanitize();
        const QJsonObject json = asJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // role and kit need no new version; 7
                                                                                     // since E1 a, 8 since S132, 9 since S134,
                                                                                     // 10 since S136, 11 since S139, 12 since
                                                                                     // S140, 13 since S144
        const QJsonObject pattern = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
        CHECK(pattern.value(QStringLiteral("kit")).toString() == QStringLiteral("808"));
        const QJsonArray lanes = pattern.value(QStringLiteral("tracks")).toArray();
        CHECK(lanes.at(0).toObject().value(QStringLiteral("role")).toString() == QStringLiteral("kick"));
        CHECK_FALSE(lanes.at(1).toObject().contains(QStringLiteral("role")));  // no field without a role
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == loop);

        // a kit as a file is stored relative to the loop
        const QTemporaryDir tmp;
        loop.pattern[0].kit = QDir(tmp.path()).filePath(QStringLiteral("kits/mein.lvkit"));
        const QJsonObject relative = asJson(loop, tmp.path());
        CHECK(relative.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("kit")).toString() ==
              QStringLiteral("kits/mein.lvkit"));
        REQUIRE(fromJson(relative, loaded, tmp.path()));
        CHECK(loaded.pattern[0].kit == QDir::cleanPath(loop.pattern[0].kit));
    }

    TEST_CASE("Loop Kits: the bundled ones — fifteen; every sound present; every role valid (K6 a; K6b a; K6c a; TM3 a)")
    {
        const KitApp app;
        REQUIRE_FALSE(bundledKitFolder().isEmpty());
        const std::vector<DrumKit>& all = bundledKits();
        // whoever adds a kit enters it in asset/loop/kits/make_kits.py and adjusts the number
        // (S179, 34h-6, TM3 a: modelled_drums from the core membrane)
        REQUIRE(all.size() == 15);
        QStringList names;
        for (const DrumKit& kit : all) names << kit.name;
        names.sort();
        CHECK(names == QStringList{QStringLiteral("808"), QStringLiteral("909_house"), QStringLiteral("beatbox"),
                                   QStringLiteral("classic"), QStringLiteral("electro"), QStringLiteral("hand_drums"),
                                   QStringLiteral("hardrock"), QStringLiteral("heavy_metal"), QStringLiteral("jazz_brushes"),
                                   QStringLiteral("lo_fi"), QStringLiteral("modelled_drums"), QStringLiteral("reggae"),
                                   QStringLiteral("reggaeton"), QStringLiteral("rock_n_roll"), QStringLiteral("strange")});
        // TM2 a, TM3 a: the role rim of the Modelled drums is the snare with a cross-stick, snare 2 with a rimshot
        const auto modelled = std::find_if(all.begin(), all.end(), [](const DrumKit& k) { return k.name == QStringLiteral("modelled_drums"); });
        REQUIRE(modelled != all.end());
        const KitSound* rim = modelled->findFor({QStringLiteral("rim"), 1});
        REQUIRE(rim != nullptr);
        CHECK(rim->instrument == QStringLiteral("snare_drum"));
        CHECK(rim->coreTracks == std::vector<CoreLaneValue>{{QStringLiteral("stroke"), 4.0}});
        const KitSound* rimshot = modelled->findFor({QStringLiteral("snare"), 2});
        REQUIRE(rimshot != nullptr);
        CHECK(rimshot->coreTracks == std::vector<CoreLaneValue>{{QStringLiteral("stroke"), 3.0}});
        for (std::size_t i = 1; i < all.size(); ++i)
            CHECK(all[i - 1].title.compare(all[i].title, Qt::CaseInsensitive) <= 0);
        for (const DrumKit& kit : all)
        {
            CAPTURE(kit.name.toStdString());
            CHECK_FALSE(kit.title.isEmpty());
            CHECK(kit.description.endsWith(QLatin1Char('.')));
            REQUIRE(kit.findFor({QStringLiteral("kick"), 1}) != nullptr);  // every kit has a kick
            DrumKit fetched;
            REQUIRE(fetchKit(kit.name, fetched));
            CHECK(fetched == kit);
            for (const KitSound& sound : kit.sounds)
            {
                CAPTURE(sound.role.toStdString());
                CHECK(readRole(sound.role).has_value());
                if (!sound.instrument.isEmpty())
                    CHECK(findInstrument(sound.instrument) != nullptr);
                else
                    CHECK(QFileInfo::exists(soundFile(sound.sound)));
                CHECK(sound.loudness > 0.0);
                CHECK(sound.loudness <= 1.0);
            }
        }
    }

    // Decision K10 a (S124): the two check boxes: create missing roles, remove empty foreign tracks
    TEST_CASE("Loop Kits: kit change with check marks — create roles; remove empty foreign tracks (K10 a)")
    {
        DrumKit kit;
        kit.name = QStringLiteral("probe");
        kit.title = QStringLiteral("Probe");
        for (const char* role : {"kick", "snare", "hat", "tom 1"})
        {
            KitSound sound;
            sound.role = QString::fromLatin1(role);
            sound.sound = QStringLiteral("kit:") + QString::fromLatin1(role).remove(QLatin1Char(' '));
            sound.loudness = 0.7;
            sound.pan = role[0] == 'h' ? 0.2 : 0.0;
            kit.sounds.push_back(sound);
        }
        kit.sounds[3].instrument = QStringLiteral("drum_tom_low");  // a role with an instrument
        kit.sounds[3].height = 38;
        kit.sounds[3].durationMs = 300;
        const KitOptions both{true, true};

        // --- an empty pattern: all roles as tracks, in the order of the kit, with empty steps
        Loop loop;
        Pattern empty;
        empty.name = QStringLiteral("P");
        empty.bars = 2;
        loop.pattern = {empty};
        KitChange changes = applyKit(loop, QStringLiteral("P"), kit, both);
        const Pattern* p = loop.findPattern(QStringLiteral("P"));
        REQUIRE(p != nullptr);
        CHECK(changes.created == QStringList{QStringLiteral("kick"), QStringLiteral("snare"), QStringLiteral("hat"),
                                             QStringLiteral("tom 1")});
        CHECK(changes.missing.isEmpty());
        CHECK(changes.hit == 0);
        REQUIRE(p->lanes.size() == 4);
        REQUIRE(p->rows.size() == 4);
        CHECK(p->lanes[0].name == QStringLiteral("Kick"));
        CHECK(p->lanes[2].name == QStringLiteral("Hat"));
        CHECK(p->lanes[3].name == QStringLiteral("Tom 1"));
        CHECK(p->lanes[3].instrument == QStringLiteral("drum_tom_low"));
        CHECK(p->lanes[3].height == 38);
        CHECK(p->lanes[3].durationMs == 300);
        CHECK(p->lanes[2].pan == doctest::Approx(0.2));
        CHECK(p->lanes[1].role == QStringLiteral("snare"));
        for (const auto& row : p->rows) CHECK(row == std::vector<double>(static_cast<std::size_t>(2 * loop.stepsPerBar()), 0.0));
        CHECK(p->kit == QStringLiteral("probe"));
        CHECK_FALSE(deviates(*p, kit));

        // --- a pattern with tracks: Kick (steps), Rim (empty), Perc (steps), a track without a role (empty)
        Pattern full;
        full.name = QStringLiteral("Q");
        full.bars = 1;
        full.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                       {QStringLiteral("Rim"), QStringLiteral("lib:rim"), 1.0, 0.0, false},
                       {QStringLiteral("Perc"), QStringLiteral("lib:tambourine"), 1.0, 0.0, false},
                       {QStringLiteral("Thing"), QStringLiteral("C:/irgendwo/ding.wav"), 1.0, 0.0, false}};
        full.rows = {std::vector<double>(16, 0.0), std::vector<double>(16, 0.0), std::vector<double>(16, 0.0),
                       std::vector<double>(16, 0.0)};
        full.rows[0][0] = 1.0;
        full.rows[2][4] = 0.5;
        loop.pattern = {full};
        Loop without = loop;  // the same check without the check boxes: as before (K2 a)
        changes = applyKit(loop, QStringLiteral("Q"), kit, both);
        const Pattern* q = loop.findPattern(QStringLiteral("Q"));
        REQUIRE(q != nullptr);
        CHECK(changes.removed == QStringList{QStringLiteral("Rim")});                // empty, not in the kit
        CHECK(changes.withoutCounterpart == QStringList{QStringLiteral("perc 1")});      // carries steps: stays
        CHECK(changes.created == QStringList{QStringLiteral("snare"), QStringLiteral("hat"), QStringLiteral("tom 1")});
        QStringList names;
        for (const Track& s : q->lanes) names << s.name;
        // the new ones at their place in the kit: before the first track the kit does not know
        CHECK(names == QStringList{QStringLiteral("Kick"), QStringLiteral("Snare"), QStringLiteral("Hat"), QStringLiteral("Tom 1"),
                                   QStringLiteral("Perc"), QStringLiteral("Thing")});
        REQUIRE(q->rows.size() == 6);
        CHECK(q->rows[0][0] == 1.0);   // Kick keeps its steps
        CHECK(q->rows[4][4] == 0.5);   // Perc too; the rows moved with the tracks
        CHECK(q->rows[1] == std::vector<double>(16, 0.0));
        CHECK(q->lanes[5].role.isEmpty());  // without a role: stays, even when empty

        // --- without the check boxes: nothing created, nothing removed
        changes = applyKit(without, QStringLiteral("Q"), kit, KitOptions{});
        CHECK(without.findPattern(QStringLiteral("Q"))->lanes.size() == 4);
        CHECK(changes.created.isEmpty());
        CHECK(changes.removed.isEmpty());
        CHECK(changes.missing == QStringList{QStringLiteral("snare"), QStringLiteral("hat"), QStringLiteral("tom 1")});
        // a name is taken: the new track gets the next one
        Pattern two;
        two.lanes = {{QStringLiteral("Snare"), QString(), 1.0, 0.0, false}};
        CHECK(freeTrackName(two, QStringLiteral("snare")) == QStringLiteral("Snare (2)"));
        CHECK(applyKit(without, QStringLiteral("gibt es nicht"), kit, both).created.isEmpty());
    }

    // Stage 27d (decisions Patrik S139, LL4 a, LL9 a, LL10 a, LL11 a): measured according to EBU R128: the
    // kick with the drum probe (short-term maximum, like the instruments), every role as a single strike
    // (momentary maximum) against the kick of its kit. `LUMIVIZ_KIT_LEVEL_FILE=<datei.tsv>` stores the
    // measurement at volume 1 for `make_kits.py --measurement`.
    TEST_CASE("Loop Kits: levels — the kick of every kit at the drum anchor; every role at its distance (R128; stage 27d)")
    {
        const KitApp app;
        constexpr int kRate = 44100;
        struct Row
        {
            QString kit;
            QString role;
            QString what;
            double loudness;
            double strike;  // momentary maximum of a strike at volume 1
            double probe;   // short-term maximum of the drum probe at volume 1
        };
        std::vector<Row> rows;
        for (const DrumKit& kit : bundledKits())
            for (const KitSound& sound : kit.sounds)
            {
                // S179 (34h-5, TM2 a): a role with an articulation is a sound of its own: `snare_drum:kstroke=4` as in
                // make_kits.py (the suffix `:k` of the tone name)
                QString what = sound.instrument.isEmpty() ? sound.sound : sound.instrument;
                if (!sound.instrument.isEmpty() && !sound.coreTracks.empty())
                {
                    ToneSpec t;
                    t.instrument = QStringLiteral("x");
                    t.height = 1;
                    t.durationMs = 1;
                    t.coreTracks = sound.coreTracks;
                    what += toneSound(t).mid(toneSound(t).indexOf(QStringLiteral(":k")));
                }
                Sound tone;
                if (!sound.instrument.isEmpty())
                {
                    const Instrument* instrument = findInstrument(sound.instrument);
                    REQUIRE(instrument != nullptr);
                    looptest::rememberSamplesWithoutEngine(*instrument);
                    if (sound.coreTracks.empty())
                        tone = renderTone(*instrument, sound.height, sound.durationMs, kRate);
                    else
                    {
                        ToneSpec t;
                        t.instrument = sound.instrument;
                        t.height = sound.height;
                        t.durationMs = sound.durationMs;
                        t.coreTracks = sound.coreTracks;
                        tone = renderTone(*instrument, t, kRate);
                    }
                }
                else
                    tone = looptest::readWav(looptest::bundledWav(sound.sound));
                CAPTURE(what.toStdString());
                REQUIRE_FALSE(tone.data.empty());
                rows.push_back({kit.name, sound.role, what, sound.loudness, measureStrike(tone, kRate).momentaryMaxLufs,
                                  measureDrumProbe(tone, kRate).shortTermMaxLufs});
            }
        REQUIRE_FALSE(rows.empty());
        if (const QString file = qEnvironmentVariable("LUMIVIZ_KIT_LEVEL_FILE"); !file.isEmpty())
        {
            QFile f(file);
            REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QTextStream out(&f);
            out << "# Loop Kits: Pegel (test_LoopKits.cpp, Stufe 27d): Kit <Tab> Rolle <Tab> Klang <Tab> Volume <Tab> "
                   "Schlag M max <Tab> Probe S max (beide bei Volume 1, LUFS)\n";
            for (const Row& z : rows)
                out << z.kit << '\t' << z.role << '\t' << z.what << '\t' << z.loudness << '\t' << QString::number(z.strike, 'f', 3)
                    << '\t' << QString::number(z.probe, 'f', 3) << '\n';
            MESSAGE("stored: " << file.toStdString());
        }

        const auto median = [](std::vector<double> w) {
            std::sort(w.begin(), w.end());
            return w.size() % 2 == 1 ? w[w.size() / 2] : (w[w.size() / 2 - 1] + w[w.size() / 2]) / 2.0;
        };
        const auto db = [](double loudness) { return 20.0 * std::log10(loudness); };
        // the kicks: with their volume close together on the drum probe (±1 LU around their median, the anchor)
        std::map<QString, const Row*> kickOf;
        std::vector<double> kicks;
        for (const Row& z : rows)
            if (z.role == QLatin1String("kick"))
            {
                kickOf[z.kit] = &z;
                kicks.push_back(z.probe + db(z.loudness));
            }
        REQUIRE(kickOf.size() == bundledKits().size());
        const double anchor = median(kicks);
        MESSAGE("Drum anchor (kick on the drum probe, S max): " << anchor << " LUFS; the reference of the instruments lies "
                                                                 << (kInstrumentReferenceLufs - anchor) << " LU above it");
        for (const auto& [kit, kick] : kickOf)
        {
            CAPTURE(kit.toStdString());
            const bool truncated = kick->loudness >= 0.999 && kick->probe < anchor - 1.0;
            if (!truncated) CHECK(std::abs(kick->probe + db(kick->loudness) - anchor) <= 1.0);
        }
        // every other role: as a strike against the kick of its kit, ±1 LU around the median per kind, except
        // a truncated one (volume 1 and still below, LL11 a: the report names it)
        std::map<QString, std::vector<std::pair<const Row*, double>>> perKind;
        for (const Row& z : rows)
        {
            if (z.role == QLatin1String("kick")) continue;
            const Row* kick = kickOf[z.kit];
            perKind[readRole(z.role)->kind].push_back({&z, z.strike + db(z.loudness) - (kick->strike + db(kick->loudness))});
        }
        int truncatedRoles = 0;
        for (const auto& [kind, values] : perKind)
        {
            std::vector<double> only;
            for (const auto& w : values) only.push_back(w.second);
            const double m = median(only);
            MESSAGE(kind.toStdString() << ": " << values.size() << " roles, distance to the kick in the median " << m << " LU");
            for (const auto& [z, distance] : values)
            {
                CAPTURE(z->kit.toStdString());
                CAPTURE(z->role.toStdString());
                if (z->loudness >= 0.999 && distance < m - 1.0)
                {
                    ++truncatedRoles;
                    MESSAGE("truncated: " << z->kit.toStdString() << ", " << z->role.toStdString() << " ("
                                        << z->what.toStdString() << ") missing " << (m - distance) << " LU");
                    continue;
                }
                CHECK(std::abs(distance - m) <= 1.0);
            }
        }
        MESSAGE(truncatedRoles << " roles truncated");
    }

}
