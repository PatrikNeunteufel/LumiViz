/**
 * @file test_LoopKits.cpp
 * @brief Loop, Stufe 21a: Kits als eigene Einheit — Rollen, die Datei `.lvkit`,
 *        die Ablage, der Kitwechsel, die mitgelieferten Kits und ihr Pegel
 *        (docs/audio/Loop_Konzept.md §4l; Entscheide K1 a bis K9 a, Patrik S123)
 *
 * Ohne Ton, ohne Fenster. Eigene Kits liegen in einem Wegwerf-Ordner
 * (`setzeEigenenKitOrdnerFuerTests`); die mitgelieferten liest der Test vom
 * Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 * `LUMIVIZ_KIT_PEGEL_DATEI=<datei.tsv>` legt den Pegel je Klang nach EBU R128 ab
 * (seit Stufe 27d) — fuer `make_kits.py --messung`.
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

/// Eigene Kits in einem Wegwerf-Ordner.
struct KitOrdner
{
    QTemporaryDir tmp;
    QString ordner;
    KitOrdner()
    {
        REQUIRE(tmp.isValid());
        ordner = QDir(tmp.path()).filePath(QStringLiteral("kits"));
        setOwnKitFolderForTests(ordner);
    }
    ~KitOrdner() { setOwnKitFolderForTests(QString()); }
};

Track spur(const QString& name, const QString& klang, const QString& instrument = {})
{
    Track s(name, klang);
    s.instrument = instrument;
    return s;
}

KitSound kk(const QString& rolle, const QString& klang, double laut = 1.0, double pan = 0.0)
{
    KitSound k;
    k.role = rolle;
    k.sound = klang;
    k.loudness = laut;
    k.pan = pan;
    return k;
}

}  // namespace

TEST_SUITE("Loop Kits")
{
    TEST_CASE("Loop Kits: Rollen — lesen, schreiben, nummeriert (K5 a)")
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

    TEST_CASE("Loop Kits: Rollen raten — aus Instrument, Klang, Name; Toms von tief nach hoch (K1 a)")
    {
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("kit:kick"))) == QStringLiteral("kick"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("lib:hat_707_open"))) == QStringLiteral("open hat"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("lib:hat_808_closed"))) == QStringLiteral("hat"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("kit:snare"), QStringLiteral("drum_ride"))) ==
              QStringLiteral("ride"));  // das Instrument zaehlt vor dem Klang
        CHECK(guessRoleKind(spur(QStringLiteral("Hi-Hat"), QString())) == QStringLiteral("hat"));
        CHECK(guessRoleKind(spur(QStringLiteral("Open Hat"), QString())) == QStringLiteral("open hat"));
        CHECK(guessRoleKind(spur(QStringLiteral("Shaker"), QString())) == QStringLiteral("perc"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("lib:snap"))) == QStringLiteral("clap"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("lib:voice_male_hey"))) == QStringLiteral("fx"));
        CHECK(guessRoleKind(spur(QStringLiteral("X"), QStringLiteral("C:/samples/My Kick 2.wav"))) == QStringLiteral("kick"));
        CHECK(guessRoleKind(spur(QStringLiteral("Bottom"), QStringLiteral("user:bloop"))).isEmpty());

        Pattern m;
        m.lanes = {spur(QStringLiteral("Tom High"), QStringLiteral("kit:tom")), spur(QStringLiteral("Kick"), QStringLiteral("kit:kick")),
                    spur(QStringLiteral("Tom Low"), QStringLiteral("kit:tom")), spur(QStringLiteral("Perc"), QStringLiteral("lib:conga_high")),
                    spur(QStringLiteral("Perc 2"), QStringLiteral("lib:darbuka_tak")), spur(QStringLiteral("Bloop"), QStringLiteral("user:bloop"))};
        m.lanes[4].role = QStringLiteral("perc 1");  // schon gesetzt: bleibt
        guessRoles(m);
        CHECK(m.lanes[0].role == QStringLiteral("tom 2"));
        CHECK(m.lanes[1].role == QStringLiteral("kick"));
        CHECK(m.lanes[2].role == QStringLiteral("tom 1"));  // low vor high
        CHECK(m.lanes[3].role == QStringLiteral("perc 2"));  // perc 1 war vergeben
        CHECK(m.lanes[4].role == QStringLiteral("perc 1"));
        CHECK(m.lanes[5].role.isEmpty());  // nicht zu erraten
    }

    TEST_CASE("Loop Kits: die Datei .lvkit — hin und zurueck, Pfade relativ, Unbekanntes faellt weg, Fassung von morgen")
    {
        const KitOrdner u;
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

        const QString datei = ownKitFile(QStringLiteral("mein_kit"));
        REQUIRE_FALSE(datei.isEmpty());
        REQUIRE(saveKit(datei, kit));
        QFile f(datei);
        REQUIRE(f.open(QIODevice::ReadOnly));
        const QJsonObject json = QJsonDocument::fromJson(f.readAll()).object();
        CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-kit"));
        CHECK(json.value(QStringLiteral("version")).toInt() == kKitFormatVersion);
        const QJsonArray rollen = json.value(QStringLiteral("roles")).toArray();
        REQUIRE(rollen.size() == 3);
        CHECK(rollen.at(1).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("klang/hat.wav"));  // relativ
        CHECK_FALSE(rollen.at(0).toObject().contains(QStringLiteral("instrument")));
        CHECK(rollen.at(2).toObject().value(QStringLiteral("note")).toInt() == 38);

        DrumKit gelesen;
        REQUIRE(holeKit(QStringLiteral("user:mein_kit"), gelesen));
        CHECK(gelesen.name == QStringLiteral("user:mein_kit"));
        gelesen.name = kit.name;
        CHECK(gelesen == kit);
        REQUIRE(ownKits().size() == 1);
        CHECK(ownKits()[0].name == QStringLiteral("user:mein_kit"));
        CHECK(holeKit(datei, gelesen));  // auch beim Pfad
        CHECK_FALSE(holeKit(QStringLiteral("user:gibt_es_nicht"), gelesen));
        CHECK(ownKitFile(QStringLiteral("Mein Kit")).isEmpty());  // kein gueltiger Name

        // --- unbekannte und doppelte Rollen fallen weg, Werte in Grenzen
        QJsonObject wild = alsJson(kit);
        QJsonArray r = wild.value(QStringLiteral("roles")).toArray();
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("cowbell")}, {QStringLiteral("sound"), QStringLiteral("kit:clap")}});
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("KICK")}, {QStringLiteral("sound"), QStringLiteral("kit:kick")}});
        r.append(QJsonObject{{QStringLiteral("role"), QStringLiteral("perc")}, {QStringLiteral("sound"), QStringLiteral("lib:rim")},
                             {QStringLiteral("volume"), 7.0}, {QStringLiteral("pan"), -3.0}});
        wild[QStringLiteral("roles")] = r;
        DrumKit bereinigt;
        REQUIRE(fromJson(wild, bereinigt));
        REQUIRE(bereinigt.sounds.size() == 4);
        CHECK(bereinigt.sounds[0].sound == QStringLiteral("lib:kick_909"));  // die erste kick gilt
        CHECK(bereinigt.sounds[3].role == QStringLiteral("perc 1"));
        CHECK(bereinigt.sounds[3].loudness == 1.0);
        CHECK(bereinigt.sounds[3].pan == -1.0);

        // --- eine Fassung von morgen
        wild[QStringLiteral("version")] = kKitFormatVersion + 1;
        bool zuNeu = false;
        CHECK_FALSE(fromJson(wild, bereinigt, {}, &zuNeu));
        CHECK(zuNeu);
        wild[QStringLiteral("format")] = QStringLiteral("lumiviz-loop");
        CHECK_FALSE(fromJson(wild, bereinigt));
    }

    TEST_CASE("Loop Kits: der Kitwechsel — Rolle trifft Rolle, die hoechste Nummer, ohne Gegenstueck, fehlend, changed (K2 a, K4 a, K5 a)")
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
        m.lanes = {spur(QStringLiteral("Kick"), QStringLiteral("kit:kick")), spur(QStringLiteral("Snare"), QStringLiteral("kit:snare")),
                    spur(QStringLiteral("Tom 1"), QStringLiteral("kit:tom")), spur(QStringLiteral("Tom 2"), QStringLiteral("kit:tom")),
                    spur(QStringLiteral("Tom 3"), QStringLiteral("kit:tom")), spur(QStringLiteral("Bloop"), QStringLiteral("user:bloop"))};
        m.rows = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}, {1, 1, 0, 0}, {0, 0, 1, 1}};
        const auto schritte = m.rows;

        const KitChange w = applyKit(m, kit);
        CHECK(m.rows == schritte);  // die Schritte bleiben
        CHECK(m.kit == QStringLiteral("probe"));
        CHECK(w.hit == 4);
        CHECK(m.lanes[0].sound == QStringLiteral("lib:kick_909"));
        CHECK(m.lanes[0].loudness == 0.9);
        CHECK(m.lanes[1].sound == QStringLiteral("kit:snare"));  // das Kit hat keine Snare: sie bleibt
        CHECK(w.withoutCounterpart == QStringList{QStringLiteral("snare")});
        CHECK(m.lanes[4].role == QStringLiteral("tom 3"));
        CHECK(m.lanes[4].pan == 0.25);  // tom 3 nimmt die hoechste, tom 2
        CHECK(m.lanes[5].sound == QStringLiteral("user:bloop"));  // ohne Rolle: bleibt
        CHECK(w.missing == QStringList{QStringLiteral("hat"), QStringLiteral("crash")});
        CHECK_FALSE(deviates(m, kit));

        m.lanes[0].loudness = 0.5;
        CHECK(deviates(m, kit));  // „(changed)"
        applyKit(m, kit);
        CHECK_FALSE(deviates(m, kit));

        // --- ein Instrument aus dem Kit, und zurueck zu einem Sample
        Pattern mitCrash;
        mitCrash.lanes = {spur(QStringLiteral("Crash"), QStringLiteral("kit:hat_open"))};
        CHECK(guessRoleKind(mitCrash.lanes[0]) == QStringLiteral("open hat"));  // der Klang zaehlt vor dem Namen
        mitCrash.lanes[0].role = QStringLiteral("crash");                     // von Hand gesetzt (Klick aufs Etikett)
        applyKit(mitCrash, kit);
        CHECK(mitCrash.lanes[0].instrument == QStringLiteral("drum_crash"));
        CHECK(mitCrash.lanes[0].sound == QStringLiteral("kit:hat_open"));  // bleibt fuer ein aelteres Programm stehen
        CHECK(mitCrash.lanes[0].height == 36);
        DrumKit anderes;
        anderes.name = QStringLiteral("anderes");
        anderes.sounds = {kk(QStringLiteral("crash"), QStringLiteral("lib:hat_707_open"))};
        applyKit(mitCrash, anderes);
        CHECK(mitCrash.lanes[0].instrument.isEmpty());
        CHECK(mitCrash.lanes[0].sound == QStringLiteral("lib:hat_707_open"));

        // --- Save as kit...: aus den Spuren, je Rolle der erste
        const DrumKit gespeichert = kitFromPattern(m, QStringLiteral("Aus dem Muster"));
        CHECK(gespeichert.title == QStringLiteral("Aus dem Muster"));
        REQUIRE(gespeichert.sounds.size() == 5);  // kick, snare, tom 1, tom 2, tom 3 — bloop hat keine Rolle
        CHECK(gespeichert.sounds[0].role == QStringLiteral("kick"));
        CHECK(gespeichert.sounds[0].loudness == 0.9);
    }

    TEST_CASE("Loop Kits: role und kit in der .lvloop — freiwillig, ohne neue Fassung (K1 a, K4 a)")
    {
        Loop loop;
        Pattern m;
        m.name = QStringLiteral("Beat");
        m.lanes = {spur(QStringLiteral("Kick"), QStringLiteral("kit:kick")), spur(QStringLiteral("Hat"), QStringLiteral("kit:hat_closed"))};
        m.lanes[0].role = QStringLiteral("kick");
        m.kit = QStringLiteral("808");
        loop.pattern.push_back(m);
        loop.sanitize();
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // role und kit brauchen keine neue Fassung; 7 seit E1 a, 8 seit S132, 9 seit S134, 10 seit S136, 11 seit S139, 12 seit S140, 13 seit S144
        const QJsonObject muster = json.value(QStringLiteral("patterns")).toArray().at(0).toObject();
        CHECK(muster.value(QStringLiteral("kit")).toString() == QStringLiteral("808"));
        const QJsonArray spuren = muster.value(QStringLiteral("tracks")).toArray();
        CHECK(spuren.at(0).toObject().value(QStringLiteral("role")).toString() == QStringLiteral("kick"));
        CHECK_FALSE(spuren.at(1).toObject().contains(QStringLiteral("role")));  // ohne Rolle kein Feld
        Loop gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == loop);

        // ein Kit als Datei steht relativ zum Loop
        const QTemporaryDir tmp;
        loop.pattern[0].kit = QDir(tmp.path()).filePath(QStringLiteral("kits/mein.lvkit"));
        const QJsonObject relativ = alsJson(loop, tmp.path());
        CHECK(relativ.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("kit")).toString() ==
              QStringLiteral("kits/mein.lvkit"));
        REQUIRE(fromJson(relativ, gelesen, tmp.path()));
        CHECK(gelesen.pattern[0].kit == QDir::cleanPath(loop.pattern[0].kit));
    }

    TEST_CASE("Loop Kits: die mitgelieferten — fuenfzehn, jeder Klang da, jede Rolle gueltig (K6 a, K6b a, K6c a, TM3 a)")
    {
        const KitApp app;
        REQUIRE_FALSE(bundledKitFolder().isEmpty());
        const std::vector<DrumKit>& alle = bundledKits();
        // wer ein Kit dazulegt, traegt es in asset/loop/kits/make_kits.py ein und stellt die Zahl nach
        // (S179, 34h-6, TM3 a: modelled_drums aus dem Kern membrane)
        REQUIRE(alle.size() == 15);
        QStringList namen;
        for (const DrumKit& kit : alle) namen << kit.name;
        namen.sort();
        CHECK(namen == QStringList{QStringLiteral("808"), QStringLiteral("909_house"), QStringLiteral("beatbox"),
                                   QStringLiteral("classic"), QStringLiteral("electro"), QStringLiteral("hand_drums"),
                                   QStringLiteral("hardrock"), QStringLiteral("heavy_metal"), QStringLiteral("jazz_brushes"),
                                   QStringLiteral("lo_fi"), QStringLiteral("modelled_drums"), QStringLiteral("reggae"),
                                   QStringLiteral("reggaeton"), QStringLiteral("rock_n_roll"), QStringLiteral("strange")});
        // TM2 a, TM3 a: die Rolle rim der Modelled drums ist die Snare mit Cross-Stick, snare 2 mit Randschlag
        const auto modelliert = std::find_if(alle.begin(), alle.end(), [](const DrumKit& k) { return k.name == QStringLiteral("modelled_drums"); });
        REQUIRE(modelliert != alle.end());
        const KitSound* rim = modelliert->findFor({QStringLiteral("rim"), 1});
        REQUIRE(rim != nullptr);
        CHECK(rim->instrument == QStringLiteral("snare_drum"));
        CHECK(rim->coreTracks == std::vector<CoreLaneValue>{{QStringLiteral("stroke"), 4.0}});
        const KitSound* randschlag = modelliert->findFor({QStringLiteral("snare"), 2});
        REQUIRE(randschlag != nullptr);
        CHECK(randschlag->coreTracks == std::vector<CoreLaneValue>{{QStringLiteral("stroke"), 3.0}});
        for (std::size_t i = 1; i < alle.size(); ++i)
            CHECK(alle[i - 1].title.compare(alle[i].title, Qt::CaseInsensitive) <= 0);
        for (const DrumKit& kit : alle)
        {
            CAPTURE(kit.name.toStdString());
            CHECK_FALSE(kit.title.isEmpty());
            CHECK(kit.description.endsWith(QLatin1Char('.')));
            REQUIRE(kit.findFor({QStringLiteral("kick"), 1}) != nullptr);  // jedes Kit hat eine Kick
            DrumKit geholt;
            REQUIRE(holeKit(kit.name, geholt));
            CHECK(geholt == kit);
            for (const KitSound& klang : kit.sounds)
            {
                CAPTURE(klang.role.toStdString());
                CHECK(readRole(klang.role).has_value());
                if (!klang.instrument.isEmpty())
                    CHECK(findInstrument(klang.instrument) != nullptr);
                else
                    CHECK(QFileInfo::exists(soundFile(klang.sound)));
                CHECK(klang.loudness > 0.0);
                CHECK(klang.loudness <= 1.0);
            }
        }
    }

    // Entscheid K10 a (S124): die beiden Haken — fehlende Rollen anlegen, leere fremde Spuren entfernen
    TEST_CASE("Loop Kits: Kitwechsel mit Haken — Rollen anlegen, leere fremde Spuren entfernen (K10 a)")
    {
        DrumKit kit;
        kit.name = QStringLiteral("probe");
        kit.title = QStringLiteral("Probe");
        for (const char* rolle : {"kick", "snare", "hat", "tom 1"})
        {
            KitSound klang;
            klang.role = QString::fromLatin1(rolle);
            klang.sound = QStringLiteral("kit:") + QString::fromLatin1(rolle).remove(QLatin1Char(' '));
            klang.loudness = 0.7;
            klang.pan = rolle[0] == 'h' ? 0.2 : 0.0;
            kit.sounds.push_back(klang);
        }
        kit.sounds[3].instrument = QStringLiteral("drum_tom_low");  // eine Rolle mit Instrument
        kit.sounds[3].height = 38;
        kit.sounds[3].durationMs = 300;
        const KitOptions beide{true, true};

        // --- ein leeres Muster: alle Rollen als Spuren, in der Reihenfolge des Kits, mit leeren Schritten
        Loop loop;
        Pattern leer;
        leer.name = QStringLiteral("P");
        leer.bars = 2;
        loop.pattern = {leer};
        KitChange wechsel = applyKit(loop, QStringLiteral("P"), kit, beide);
        const Pattern* p = loop.findPattern(QStringLiteral("P"));
        REQUIRE(p != nullptr);
        CHECK(wechsel.created == QStringList{QStringLiteral("kick"), QStringLiteral("snare"), QStringLiteral("hat"),
                                             QStringLiteral("tom 1")});
        CHECK(wechsel.missing.isEmpty());
        CHECK(wechsel.hit == 0);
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
        for (const auto& zeile : p->rows) CHECK(zeile == std::vector<double>(static_cast<std::size_t>(2 * loop.stepsPerBar()), 0.0));
        CHECK(p->kit == QStringLiteral("probe"));
        CHECK_FALSE(deviates(*p, kit));

        // --- ein Muster mit Spuren: Kick (Schritte), Rim (leer), Perc (Schritte), eine Spur ohne Rolle (leer)
        Pattern voll;
        voll.name = QStringLiteral("Q");
        voll.bars = 1;
        voll.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                       {QStringLiteral("Rim"), QStringLiteral("lib:rim"), 1.0, 0.0, false},
                       {QStringLiteral("Perc"), QStringLiteral("lib:tambourine"), 1.0, 0.0, false},
                       {QStringLiteral("Thing"), QStringLiteral("C:/irgendwo/ding.wav"), 1.0, 0.0, false}};
        voll.rows = {std::vector<double>(16, 0.0), std::vector<double>(16, 0.0), std::vector<double>(16, 0.0),
                       std::vector<double>(16, 0.0)};
        voll.rows[0][0] = 1.0;
        voll.rows[2][4] = 0.5;
        loop.pattern = {voll};
        Loop ohne = loop;  // dieselbe Probe ohne Haken: wie bisher (K2 a)
        wechsel = applyKit(loop, QStringLiteral("Q"), kit, beide);
        const Pattern* q = loop.findPattern(QStringLiteral("Q"));
        REQUIRE(q != nullptr);
        CHECK(wechsel.removed == QStringList{QStringLiteral("Rim")});                // leer, nicht im Kit
        CHECK(wechsel.withoutCounterpart == QStringList{QStringLiteral("perc 1")});      // traegt Schritte: bleibt
        CHECK(wechsel.created == QStringList{QStringLiteral("snare"), QStringLiteral("hat"), QStringLiteral("tom 1")});
        QStringList namen;
        for (const Track& s : q->lanes) namen << s.name;
        // die neuen an ihrem Platz im Kit: vor der ersten Spur, die das Kit nicht kennt
        CHECK(namen == QStringList{QStringLiteral("Kick"), QStringLiteral("Snare"), QStringLiteral("Hat"), QStringLiteral("Tom 1"),
                                   QStringLiteral("Perc"), QStringLiteral("Thing")});
        REQUIRE(q->rows.size() == 6);
        CHECK(q->rows[0][0] == 1.0);   // Kick behaelt seine Schritte
        CHECK(q->rows[4][4] == 0.5);   // Perc auch — die Zeilen sind mit den Spuren gewandert
        CHECK(q->rows[1] == std::vector<double>(16, 0.0));
        CHECK(q->lanes[5].role.isEmpty());  // ohne Rolle: bleibt, auch leer

        // --- ohne Haken: nichts angelegt, nichts entfernt
        wechsel = applyKit(ohne, QStringLiteral("Q"), kit, KitOptions{});
        CHECK(ohne.findPattern(QStringLiteral("Q"))->lanes.size() == 4);
        CHECK(wechsel.created.isEmpty());
        CHECK(wechsel.removed.isEmpty());
        CHECK(wechsel.missing == QStringList{QStringLiteral("snare"), QStringLiteral("hat"), QStringLiteral("tom 1")});
        // ein Name ist vergeben: die neue Spur heisst weiter
        Pattern zwei;
        zwei.lanes = {{QStringLiteral("Snare"), QString(), 1.0, 0.0, false}};
        CHECK(freeTrackName(zwei, QStringLiteral("snare")) == QStringLiteral("Snare (2)"));
        CHECK(applyKit(ohne, QStringLiteral("gibt es nicht"), kit, beide).created.isEmpty());
    }

    // Stufe 27d (Entscheide Patrik S139, LL4 a, LL9 a, LL10 a, LL11 a): gemessen nach EBU R128 — die
    // Kick mit der Drum-Probe (Short-term-Maximum, wie die Instrumente), jede Rolle als Schlag
    // (Momentary-Maximum) gegen die Kick ihres Kits. `LUMIVIZ_KIT_PEGEL_DATEI=<datei.tsv>` legt die
    // Messung bei Volume 1 fuer `make_kits.py --messung` ab.
    TEST_CASE("Loop Kits: Pegel — die Kick jedes Kits auf dem Drum-Anker, jede Rolle auf ihrem Abstand (R128, Stufe 27d)")
    {
        const KitApp app;
        constexpr int kRate = 44100;
        struct Zeile
        {
            QString kit;
            QString rolle;
            QString was;
            double laut;
            double schlag;  // Momentary-Maximum eines Schlags bei Volume 1
            double probe;   // Short-term-Maximum der Drum-Probe bei Volume 1
        };
        std::vector<Zeile> zeilen;
        for (const DrumKit& kit : bundledKits())
            for (const KitSound& klang : kit.sounds)
            {
                // S179 (34h-5, TM2 a): eine Rolle mit Spielweise ist ein eigener Klang — `snare_drum:kstroke=4` wie in
                // make_kits.py (der Zusatz `:k` des Tonnamens)
                QString was = klang.instrument.isEmpty() ? klang.sound : klang.instrument;
                if (!klang.instrument.isEmpty() && !klang.coreTracks.empty())
                {
                    ToneSpec t;
                    t.instrument = QStringLiteral("x");
                    t.height = 1;
                    t.durationMs = 1;
                    t.coreTracks = klang.coreTracks;
                    was += toneSound(t).mid(toneSound(t).indexOf(QStringLiteral(":k")));
                }
                Sound ton;
                if (!klang.instrument.isEmpty())
                {
                    const Instrument* instrument = findInstrument(klang.instrument);
                    REQUIRE(instrument != nullptr);
                    looptest::merkeSamplesOhneEngine(*instrument);
                    if (klang.coreTracks.empty())
                        ton = renderTone(*instrument, klang.height, klang.durationMs, kRate);
                    else
                    {
                        ToneSpec t;
                        t.instrument = klang.instrument;
                        t.height = klang.height;
                        t.durationMs = klang.durationMs;
                        t.coreTracks = klang.coreTracks;
                        ton = renderTone(*instrument, t, kRate);
                    }
                }
                else
                    ton = looptest::liesWav(looptest::mitgelieferteWav(klang.sound));
                CAPTURE(was.toStdString());
                REQUIRE_FALSE(ton.data.empty());
                zeilen.push_back({kit.name, klang.role, was, klang.loudness, measureStrike(ton, kRate).momentaryMaxLufs,
                                  measureDrumProbe(ton, kRate).shortTermMaxLufs});
            }
        REQUIRE_FALSE(zeilen.empty());
        if (const QString datei = qEnvironmentVariable("LUMIVIZ_KIT_PEGEL_DATEI"); !datei.isEmpty())
        {
            QFile f(datei);
            REQUIRE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QTextStream aus(&f);
            aus << "# Loop Kits: Pegel (test_LoopKits.cpp, Stufe 27d): Kit <Tab> Rolle <Tab> Klang <Tab> Volume <Tab> "
                   "Schlag M max <Tab> Probe S max (beide bei Volume 1, LUFS)\n";
            for (const Zeile& z : zeilen)
                aus << z.kit << '\t' << z.rolle << '\t' << z.was << '\t' << z.laut << '\t' << QString::number(z.schlag, 'f', 3)
                    << '\t' << QString::number(z.probe, 'f', 3) << '\n';
            MESSAGE("abgelegt: " << datei.toStdString());
        }

        const auto median = [](std::vector<double> w) {
            std::sort(w.begin(), w.end());
            return w.size() % 2 == 1 ? w[w.size() / 2] : (w[w.size() / 2 - 1] + w[w.size() / 2]) / 2.0;
        };
        const auto db = [](double laut) { return 20.0 * std::log10(laut); };
        // die Kicks: mit ihrem Volume auf der Drum-Probe beieinander (±1 LU um ihren Median, den Anker)
        std::map<QString, const Zeile*> kickVon;
        std::vector<double> kicks;
        for (const Zeile& z : zeilen)
            if (z.rolle == QLatin1String("kick"))
            {
                kickVon[z.kit] = &z;
                kicks.push_back(z.probe + db(z.laut));
            }
        REQUIRE(kickVon.size() == bundledKits().size());
        const double anker = median(kicks);
        MESSAGE("Drum-Anker (Kick auf der Drum-Probe, S max): " << anker << " LUFS; der Bezug der Instrumente liegt "
                                                                 << (kInstrumentReferenceLufs - anker) << " LU darueber");
        for (const auto& [kit, kick] : kickVon)
        {
            CAPTURE(kit.toStdString());
            const bool gekappt = kick->laut >= 0.999 && kick->probe < anker - 1.0;
            if (!gekappt) CHECK(std::abs(kick->probe + db(kick->laut) - anker) <= 1.0);
        }
        // jede andere Rolle: als Schlag gegen die Kick ihres Kits, je Art ±1 LU um den Median — ausser
        // eine gekappte (Volume 1 und doch darunter, LL11 a: der Bericht nennt sie)
        std::map<QString, std::vector<std::pair<const Zeile*, double>>> jeArt;
        for (const Zeile& z : zeilen)
        {
            if (z.rolle == QLatin1String("kick")) continue;
            const Zeile* kick = kickVon[z.kit];
            jeArt[readRole(z.rolle)->art].push_back({&z, z.schlag + db(z.laut) - (kick->schlag + db(kick->laut))});
        }
        int gekappteRollen = 0;
        for (const auto& [art, werte] : jeArt)
        {
            std::vector<double> nur;
            for (const auto& w : werte) nur.push_back(w.second);
            const double m = median(nur);
            MESSAGE(art.toStdString() << ": " << werte.size() << " Rollen, Abstand zur Kick im Median " << m << " LU");
            for (const auto& [z, abstand] : werte)
            {
                CAPTURE(z->kit.toStdString());
                CAPTURE(z->rolle.toStdString());
                if (z->laut >= 0.999 && abstand < m - 1.0)
                {
                    ++gekappteRollen;
                    MESSAGE("gekappt: " << z->kit.toStdString() << ", " << z->rolle.toStdString() << " ("
                                        << z->was.toStdString() << ") fehlen " << (m - abstand) << " LU");
                    continue;
                }
                CHECK(std::abs(abstand - m) <= 1.0);
            }
        }
        MESSAGE(gekappteRollen << " Rollen gekappt");
    }

}
