/**
 * @file test_LoopDeluxe.cpp
 * @brief Loop: the marker *Deluxe* (docs/audio/Spielweisen_Konzept.md UF16 a, stage 31h-2) and the two imagined
 *        glass grand pianos (UF14 a, 31h-1) — without sound, without a shown window.
 *
 * The first case reads the files from the working folder (project root). `LUMIVIZ_DELUXE_IMAGE=<file.png>` stores an image
 * of the window *Instruments*.
 *
 * Also the writer of the listening list of stage 31 (UF17 a): `LUMIVIZ_31H_WAV=<…\cmake\hoerproben\LumiViz\stufe_31h>`.
 */
#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "ListeningListStore.hpp"
#include "ListeningListLevel.hpp"
#include "LoopWithoutEngine.hpp"
#include "loop/Deluxe.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Keyboard.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QSettings>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

Instrument read(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString() << " not found — start from the project root");
    REQUIRE(fromJson(QJsonDocument::fromJson(f.readAll()).object(), i));
    i.name = name;
    return i;
}

/// The leaf of an instrument below its kind in the tree of the window.
QTreeWidgetItem* leafOf(const InstrumentPalette& window, const QString& title)
{
    const auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
    REQUIRE(tree != nullptr);
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
        for (int k = 0; k < tree->topLevelItem(i)->childCount(); ++k)
            if (tree->topLevelItem(i)->child(k)->text(0) == title) return tree->topLevelItem(i)->child(k);
    return nullptr;
}

}  // namespace

TEST_CASE("Loop deluxe 31h-1 the glass grand pianos: the grand piano with the glass soundboards; otherwise the same")
{
    const Instrument wood = read(QStringLiteral("grand_piano"));
    const std::pair<const char*, const char*> glassVariants[] = {{"grand_piano_glass", "lib:steinway_d_glass"},
                                                           {"grand_piano_glass_thin", "lib:steinway_d_glass_same_mass"}};
    for (const auto& [name, body] : glassVariants)
    {
        CAPTURE(name);
        Instrument glass = read(QLatin1String(name));
        CHECK(glass.description.startsWith(QStringLiteral("Imagined instrument")));
        REQUIRE(glass.layers.size() == 1);
        CHECK(glass.layers[0].bodyRef == QLatin1String(body));
        // strings, hammer, pedals: value for value those of the grand piano — if it changes, the glass grand pianos
        // have to be written anew
        glass.layers[0].bodyRef = wood.layers[0].bodyRef;
        CHECK_MESSAGE(glass.layers == wood.layers, "stale: take the layer from grand_piano.lvinst, measure the level again");
        CHECK(glass.keyboard == wood.keyboard);
    }
}

TEST_CASE("Loop deluxe 31h-2 derived from what the file computes")
{
    // DX1 a (S302): also the plucked strings with a body
    for (const char* name : {"grand_piano", "grand_piano_glass", "grand_piano_glass_thin", "concert_harp", "lute", "oud",
                             "classical_guitar", "classical_guitar_6d", "harpsichord"})
    {
        CAPTURE(name);
        CHECK(deluxeOf(read(QLatin1String(name))) != nullptr);
    }
    // a hammer string without a body, the simple piano, a different core
    for (const char* name : {"upright_piano", "electric_grand_piano", "piano", "marimba", "trumpet", "nylon_guitar", "harp"})
    {
        CAPTURE(name);
        CHECK(deluxeOf(read(QLatin1String(name))) == nullptr);
    }

    Instrument i = read(QStringLiteral("grand_piano"));
    i.layers[0].on = false;  // a muted layer computes nothing
    CHECK(deluxeOf(i) == nullptr);
    i.layers[0].on = true;
    i.layers[0].bodyRef.clear();
    CHECK(deluxeOf(i) == nullptr);

    // every method says what it computes and why it takes long
    REQUIRE_FALSE(deluxeMethods().empty());
    for (const DeluxeMethod& v : deluxeMethods())
    {
        CAPTURE(v.core.toStdString());
        CHECK_FALSE(v.what.isEmpty());
        CHECK_FALSE(v.time.isEmpty());
        const QString hint = deluxeHint(v);
        CHECK(hint.contains(v.what));
        CHECK(hint.contains(v.time));
        CHECK(hint.endsWith(QLatin1Char('.')));
    }
}

TEST_CASE("Loop deluxe 31h-2 the marker in the window Instruments")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    const QApplication app(argc, argv);
    const QString org = QCoreApplication::organizationName();
    const QString program = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopDeluxe"));
    QSettings().clear();
    const QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    {
        InstrumentPalette window;
        QTreeWidgetItem* grandPiano = leafOf(window, QStringLiteral("Grand Piano"));
        REQUIRE(grandPiano != nullptr);
        CHECK(grandPiano->text(1) == deluxeTitle());
        CHECK(grandPiano->toolTip(1) == deluxeHint(deluxeMethods().front()));
        QTreeWidgetItem* simple = leafOf(window, QStringLiteral("Piano"));
        REQUIRE(simple != nullptr);
        CHECK(simple->text(1).isEmpty());
        CHECK(simple->toolTip(1).isEmpty());

        // at the bottom after kind and genres, with the same hint
        const auto* title = window.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"));
        REQUIRE(title != nullptr);
        REQUIRE(window.select(QStringLiteral("grand_piano_glass")));
        CHECK(title->text().contains(deluxeTitle()));
        CHECK_FALSE(title->toolTip().isEmpty());
        if (const QString image = qEnvironmentVariable("LUMIVIZ_DELUXE_IMAGE"); !image.isEmpty())
        {
            window.resize(420, 620);
            CHECK(window.grab().save(image));
        }
        REQUIRE(window.select(QStringLiteral("piano")));
        CHECK_FALSE(title->text().contains(deluxeTitle()));
        CHECK(title->toolTip().isEmpty());

        // the search finds the marker
        window.setSearch(QStringLiteral("deluxe"));
        CHECK(window.below(QStringLiteral("Keys")).contains(QStringLiteral("grand_piano")));
        CHECK_FALSE(window.below(QStringLiteral("Keys")).contains(QStringLiteral("piano")));
    }
    QSettings().clear();
    setOwnInstrumentFolderForTests(QString());
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(program);
}

TEST_CASE("Loop stage 31h listening samples (LUMIVIZ_31H_WAV) - list for HoerTest_Helper: grand piano; glass grand piano; una corda; noises; stops of the harpsichord")
{
    // Tool (UF17 a, modeled on `Loop pluck 34k-10 listening samples`): writes the list to the listening folder
    // `…\cmake\hoerproben\LumiViz\stufe_31h` and places it in the repo (AU3-1 a). Each sound through planning and tone
    // core as in the program, at a common level (at most −23 LUFS, peak at most 0.89). Without the variable only a message.
    const QString folder = qEnvironmentVariable("LUMIVIZ_31H_WAV");
    if (folder.isEmpty())
    {
        MESSAGE("LUMIVIZ_31H_WAV not set — no listening samples");
        return;
    }
    const QDir dir(folder);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    const QTemporaryDir own;
    REQUIRE(own.isValid());
    setOwnInstrumentFolderForTests(own.path());
    {
        Instrument without = read(QStringLiteral("grand_piano"));
        REQUIRE(without.keyboard.has_value());
        REQUIRE(without.keyboard->noises == KeyNoises::GrandPiano);
        without.keyboard->noises = KeyNoises::None;
        REQUIRE(saveInstrument(without, QDir(own.path()).filePath(QStringLiteral("no_noises.lvinst"))));
    }

    /// An excerpt of a loop in steps, computed as in the program.
    const auto render = [&](const Loop& loop, double fromStep, double steps) {
        const Procedure procedure = plane(loop, kRate, instrumentInfo());
        const Sounds sounds = looptest::soundsWithoutEngine(procedure);
        const double perStep = 60.0 / loop.bpm / loop.stepsPerBeat * kRate;
        const auto from = static_cast<std::size_t>(std::llround(fromStep * perStep));
        const auto number = static_cast<std::size_t>(std::llround(steps * perStep));
        std::vector<float> all(2 * (from + number), 0.0f);
        compute(procedure, sounds, 0, static_cast<int>(from + number), all.data());
        std::vector<float> out(all.begin() + static_cast<std::ptrdiff_t>(2 * from), all.end());
        // fade out over 10 ms: otherwise an excerpt ends with a click
        const std::size_t ramp = std::min<std::size_t>(number, kRate / 100);
        for (std::size_t i = 0; i < ramp; ++i)
            for (std::size_t c = 0; c < 2; ++c) out[2 * (number - 1 - i) + c] *= static_cast<float>(i) / static_cast<float>(ramp);
        return out;
    };
    /// A note, held for 2 s, plus the tail (4 s in total).
    const auto note = [&](const QString& instrument, int key, int strengthDb, bool unaCorda) {
        Loop loop;
        loop.bpm = 120.0;  // one step = 125 ms
        Pattern m;
        m.name = QStringLiteral("Note");
        m.kind = PatternKind::Instrument;
        m.instrument = instrument;
        m.bars = 4;
        m.notes = {Note{0, 16, key, std::pow(10.0, strengthDb / 20.0)}};
        if (unaCorda) m.timeLanes.switchControl = {SwitchLane{QStringLiteral("unaCorda"), {{0.0, 1.0}}}};
        loop.pattern = {m};
        loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
        loop.sanitize();
        return render(loop, 0.0, 32.0);
    };

    QJsonArray sounds, measuredValues, points;
    QStringList ids;
    std::vector<hoerliste::Sound> computed;
    const auto storeLine = [&](const QString& id, std::vector<float> data, QJsonObject axes, const QString& version) {
        REQUIRE_MESSAGE(!ids.contains(id), "duplicate: " << id.toStdString());
        ids << id;
        const lumi::audio::Loudness previous = lumi::audio::measureLoudness(data, kRate);
        const QString file = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        computed.push_back(hoerliste::Sound{id, file, std::move(data)});
        sounds.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), file}, {QStringLiteral("fassung"), version},
                                   {QStringLiteral("achsen"), axes}});
        measuredValues.append(QJsonObject{{QStringLiteral("achsen"), axes},
                                     {QStringLiteral("fassung"), version},
                                     {QStringLiteral("werte"), QJsonArray{QJsonValue(QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), previous.silence ? -300.0 : std::round(previous.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}})}}});
        return id;
    };
    const auto pointId = [&] { return QStringLiteral("p%1").arg(points.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto single = [&](const QString& id, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), prompt},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    int pairs = 0;
    const auto pair = [&](const QString& a, const QString& b, const QString& prompt) {
        points.append(QJsonObject{{QStringLiteral("id"), pointId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), prompt}});
        ++pairs;
    };
    const auto axes = [](const QString& instrument, const QString& key, const QString& strength, const QString& articulation = {}) {
        QJsonObject a{{QStringLiteral("instrument"), instrument}, {QStringLiteral("ton"), key}, {QStringLiteral("staerke"), strength}};
        if (!articulation.isEmpty()) a[QStringLiteral("spielweise")] = articulation;
        return a;
    };
    const QString defaultValue = QStringLiteral("vorgabe");
    const QString wood = QStringLiteral("grand_piano");
    const std::pair<QString, QString> glassVariants[] = {{QStringLiteral("grand_piano_glass"), QStringLiteral("glas")},
                                                   {QStringLiteral("grand_piano_glass_thin"), QStringLiteral("glas_duenn")}};

    // (A) the grand piano in three registers and three strengths
    for (const int key : {33, 60, 84})
        for (const int db : {-24, -10, 0})
        {
            const QString strength = QStringLiteral("a%1").arg(db);
            single(storeLine(QStringLiteral("grand_piano_%1_%2").arg(key).arg(strength), note(wood, key, db, false),
                           axes(read(wood).title, toneName(key), strength), defaultValue),
                   QStringLiteral("Klingt es nach einem Fluegel? Farbe ueber die Staerke glaubhaft?"));
        }
    // (B) the glass grand pianos against it, tone by tone (UF14 a: it tips over to c if they are not presentable)
    for (const auto& [name, version] : glassVariants)
        for (const int key : {33, 60, 84})
            pair(storeLine(QStringLiteral("%1_%2_a-10").arg(name).arg(key), note(name, key, -10, false),
                         axes(read(name).title, toneName(key), QStringLiteral("a-10")), version),
                 QStringLiteral("grand_piano_%1_a-10").arg(key), QStringLiteral("Welcher Ton klingt mehr nach einem Fluegel?"));
    // (C) two bars of the example: wood, glass, thin glass, without noises of the mechanics
    Loop demo;
    REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/grand_piano_demo.lvloop"), demo));
    REQUIRE(demo.pattern.size() == 1);
    const auto example = [&](const QString& instrument) {
        Loop l = demo;
        l.pattern.front().instrument = instrument;
        l.sanitize();
        return render(l, 0.0, 2.0 * l.stepsPerBar());
    };
    const QString piece = QStringLiteral("Beispiel, Takte 1 und 2"), inLoop = QStringLiteral("loop");
    const QString demoWood = storeLine(QStringLiteral("demo_grand_piano"), example(wood), axes(read(wood).title, piece, inLoop), defaultValue);
    for (const auto& [name, version] : glassVariants)
    {
        const QString id = storeLine(QStringLiteral("demo_") + name, example(name), axes(read(name).title, piece, inLoop), version);
        single(id, QStringLiteral("Ein gedachter Fluegel mit Boden aus Glas: vorzeigbar als eigenes Instrument?"));
        pair(id, demoWood, QStringLiteral("Welcher klingt mehr nach einem Fluegel?"));
    }
    pair(demoWood,
         storeLine(QStringLiteral("demo_grand_piano_no_noises"), example(QStringLiteral("user:no_noises")), axes(read(wood).title, piece, inLoop),
                 QStringLiteral("ohne_geraeusche")),
         QStringLiteral("Welcher klingt natuerlicher (mit leisen Geraeuschen von Taste und Pedal)?"));
    // (D) Una corda, brought to equal loudness: what remains is the color and the longer tail
    for (const int key : {55, 72, 84})
    {
        const QString with = storeLine(QStringLiteral("grand_piano_%1_a-10_una_corda").arg(key), note(wood, key, -10, true),
                                    axes(read(wood).title, toneName(key), QStringLiteral("a-10"), QStringLiteral("una_corda")), QStringLiteral("una_corda"));
        const QString without = key == 84 ? QStringLiteral("grand_piano_84_a-10")
                                         : storeLine(QStringLiteral("grand_piano_%1_a-10").arg(key), note(wood, key, -10, false),
                                                   axes(read(wood).title, toneName(key), QStringLiteral("a-10")), defaultValue);
        pair(with, without, QStringLiteral("Welcher klingt nach getretenem linken Pedal (weicher, laenger singend)?"));
    }
    // (E) the registrations of the harpsichord from its loop, one triad each (RG1 a to RG3 a)
    {
        Loop harpsichord;
        REQUIRE(loadLoop(QStringLiteral("asset/loop/modelled_instruments/harpsichord.lvloop"), harpsichord));
        std::erase_if(harpsichord.pattern, [](const Pattern& m) { return m.name != QStringLiteral("Techniques"); });
        REQUIRE(harpsichord.pattern.size() == 1);
        harpsichord.channels = {{QStringLiteral("Techniques"), true, {{QStringLiteral("Techniques"), 0, 1}}}};
        harpsichord.sanitize();
        const std::vector<float> all = render(harpsichord, 0.0, 64.0);
        const std::size_t half = all.size() / 8;
        const std::pair<const char*, const char*> status[] = {
            {"8_back", "8' back: klingt es nach einem Cembalo?"},
            {"8_front", "8' front allein: klingt es nach dem anderen 8' desselben Cembalos (naeher am Sattel gezupft oder weiter weg)?"},
            {"8_8", "Beide 8': klingt es glaubhaft voller, ohne auseinanderzufallen?"},
            {"8_4", "8' und 4': steht das 4' (eine Oktave hoeher) richtig, nicht zu schwach und nicht zu laut?"},
            {"full", "Alle drei: klingt es nach dem vollen Werk?"},
            {"buff_stop", "Buff stop: klingt es nach Lautenzug (gedaempft, kurz)?"}};
        const QString title = read(QStringLiteral("harpsichord")).title;
        for (std::size_t i = 0; i < std::size(status); ++i)
        {
            const QString kind = QLatin1String(status[i].first);
            single(storeLine(QStringLiteral("harpsichord_") + kind,
                           std::vector<float>(all.begin() + static_cast<std::ptrdiff_t>(i * half), all.begin() + static_cast<std::ptrdiff_t>((i + 1) * half)),
                           axes(title, QStringLiteral("Dreiklang"), inLoop, kind), i == 0 ? defaultValue : QStringLiteral("register")),
                   QString::fromUtf8(status[i].second));
        }
        pair(QStringLiteral("harpsichord_8_back"), QStringLiteral("harpsichord_8_front"), QStringLiteral("Welches 8' klingt heller und naeselnder?"));
    }
    // (F) the half pedal at G3 (S306): held for 1 s, the pedal comes before the release
    {
        const auto withPedal = [&](double pedalPosition) {
            Loop loop;
            loop.bpm = 120.0;  // one step = 125 ms
            Pattern m;
            m.name = QStringLiteral("Note");
            m.kind = PatternKind::Instrument;
            m.instrument = wood;
            m.bars = 4;
            m.notes = {Note{0, 8, 55, std::pow(10.0, -10 / 20.0)}};
            if (pedalPosition > 0.0) m.timeLanes.from(ControlLane::Sustain) = {{0.0, pedalPosition}};
            loop.pattern = {m};
            loop.channels = {{m.name, true, {{m.name, 0, 1}}}};
            loop.sanitize();
            return render(loop, 0.0, 32.0);
        };
        const auto place = [&](const char* kind, double pedalPosition, const QString& version) {
            return storeLine(QStringLiteral("grand_piano_55_pedal_") + QLatin1String(kind), withPedal(pedalPosition),
                           axes(read(wood).title, toneName(55), QStringLiteral("a-10"), QStringLiteral("pedal_") + QLatin1String(kind)), version);
        };
        const QString without = place("ohne", 0.0, defaultValue), half = place("halb", 0.5, QStringLiteral("halbes_pedal")),
                      whole = place("ganz", 1.0, QStringLiteral("ganzes_pedal"));
        pair(half, without, QStringLiteral("Welcher klingt nach halb getretenem Pedal (der Ton wird beim Loslassen leiser und klingt kurz nach)?"));
        pair(half, whole, QStringLiteral("Welcher klingt nach halb getretenem Pedal (nicht frei weiter wie mit ganzem)?"));
        pair(whole, without, QStringLiteral("Welcher klingt nach ganz getretenem Pedal?"));
    }
    setOwnInstrumentFolderForTests(QString());

    const qsizetype pointsPlanned = points.size();
    const hoerliste::Cleaned cleaned = hoerliste::clean(sounds, measuredValues, points, computed, kRate);
    const hoerliste::Level level = hoerliste::match(computed, kRate, -23.0, 0.89);
    hoerliste::withoutSounds(sounds, measuredValues, points, level.muted);
    const QStringList sums = hoerliste::writeSounds(dir, computed, kRate);
    const QJsonObject list{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz Stufe 31: Fluegel, Glasfluegel, Una corda, Mechanik, Register des Cembalos")},
        {QStringLiteral("ziel"), QStringLiteral("Abschluss der Stufe 31 (UF17 a): der Fluegel nach Lage und Staerke, die zwei Glasfluegel gegen ihn, "
                                                "Geraeusche der Mechanik, Una corda, die Registrierungen des Cembalos, das halbe Pedal")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), level.target}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("instrument"))}},
        {QStringLiteral("fassungen"),
         QJsonObject{{defaultValue, QStringLiteral("die mitgelieferte Datei, gerechnet wie im Programm")},
                     {QStringLiteral("glas"), QStringLiteral("grand_piano_glass: derselbe Fluegel mit Boden aus Glas")},
                     {QStringLiteral("glas_duenn"), QStringLiteral("grand_piano_glass_thin: duennes Glas mit der Masse des Holzbodens")},
                     {QStringLiteral("ohne_geraeusche"), QStringLiteral("der Fluegel ohne Mechanical noises")},
                     {QStringLiteral("una_corda"), QStringLiteral("der Fluegel mit getretenem linken Pedal (Spur unaCorda)")},
                     {QStringLiteral("halbes_pedal"), QStringLiteral("der Fluegel mit halb getretenem Pedal (Sustain 0,5)")},
                     {QStringLiteral("ganzes_pedal"), QStringLiteral("der Fluegel mit ganz getretenem Pedal (Sustain 1)")},
                     {QStringLiteral("register"), QStringLiteral("das Cembalo mit einer anderen Registrierung")}}},
        {QStringLiteral("klaenge"), sounds},
        {QStringLiteral("messwerte"), measuredValues},
        {QStringLiteral("punkte"), points}};
    QFile out(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(out.write(QJsonDocument(list).toJson(QJsonDocument::Indented)) > 0);
    out.close();
    QFile checksumFile(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(checksumFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_31H_WAV=<dieser Ordner> LumiViz.IntegrationTests "
                      "--test-case=\"Loop stage 31h*\"\n";
    for (const QString& z : sums) text += z.toUtf8() + '\n';
    REQUIRE(checksumFile.write(text) > 0);
    checksumFile.close();
    hoerliste::storeInRepo(dir);
    MESSAGE(sounds.size() << " sounds, " << points.size() << " points (of these " << pairs << " pairs), " << level.target << " LUFS; still: "
                           << level.muted.join(QStringLiteral(", ")).toStdString() << "; without tone: " << cleaned.withoutTone.join(QStringLiteral(", ")).toStdString()
                           << "; sounding the same: " << cleaned.same.join(QStringLiteral(", ")).toStdString());
    CHECK(pairs == 6 + 3 + 3 + 1 + 3);
    CHECK(pointsPlanned == 9 + 6 + 5 + 3 + 7 + 3);
    CHECK(cleaned.withoutTone.isEmpty());
    CHECK(level.muted.isEmpty());
}
