/**
 ****************************************************************************************
 * @file   test_LoopMidiWindow.cpp
 * @brief  Loop, stage 35d: the window *Import MIDI*, through *Load...* and through the
 *         bar ruler (docs/audio/Loop_Konzept.md §4r; MI1 a to MI4 a, SK-MI1 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Through the panel as in the program: button or right click, file choice (replaced), the window
 * (through the dialog observer), undo through the CommandBus. Without sound, against a fake
 * engine; no window appears. `LUMIVIZ_MIDI_WINDOW_IMAGE=<datei.png>` stores two images
 * (the second with `_tracks`), `LUMIVIZ_MIDI_WINDOW_FILE=<datei.mid>` a third one (`_file`)
 * with that file.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/MidiWindow.hpp"
#include "loop/BarRuler.hpp"
#include "loop/ToneCache.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::loop;

namespace
{

// --- a file byte by byte ---------------------------------------------------------------

using MidiEvent = std::pair<int, std::string>;  ///< Tick, Bytes

std::string b(std::initializer_list<int> values)
{
    std::string out;
    for (const int value : values) out += static_cast<char>(value);
    return out;
}

std::string large(std::uint32_t value, int length)
{
    std::string out;
    for (int i = length - 1; i >= 0; --i) out += static_cast<char>((value >> (8 * i)) & 0xFF);
    return out;
}

std::string distance(int ticks)
{
    std::string out(1, static_cast<char>(ticks & 0x7F));
    for (ticks >>= 7; ticks > 0; ticks >>= 7) out.insert(out.begin(), static_cast<char>((ticks & 0x7F) | 0x80));
    return out;
}

std::string lane(const std::string& name, std::vector<MidiEvent> events)
{
    std::stable_sort(events.begin(), events.end(), [](const MidiEvent& x, const MidiEvent& y) { return x.first < y.first; });
    std::string content = b({0x00, 0xFF, 0x03, static_cast<int>(name.size())}) + name;
    int now = 0;
    for (const auto& [tick, bytes] : events)
    {
        content += distance(tick - now) + bytes;
        now = tick;
    }
    content += b({0x00, 0xFF, 0x2F, 0x00});
    return "MTrk" + large(static_cast<std::uint32_t>(content.size()), 4) + content;
}

void note(std::vector<MidiEvent>& target, int channel, int start, int end, int height, int strength = 100)
{
    target.emplace_back(start, b({0x90 | channel, height, strength}));
    target.emplace_back(end, b({0x80 | channel, height, 0}));
}

constexpr int kQuarter = 480;
constexpr int kBar = 4 * kQuarter;

/// Ten bars: *Lead* from bar 3 with pedal, *Bass* from bar 1 (one note too low), drums on channel 10 (one strike
/// off the grid); tempo 120, from bar 3 90; 4/4, from bar 9 3/4.
std::string band()
{
    std::vector<MidiEvent> conductor{{0, b({0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20})},
                                   {0, b({0xFF, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08})},
                                   {2 * kBar, b({0xFF, 0x51, 0x03, 0x0A, 0x2C, 0x2B})},
                                   {8 * kBar, b({0xFF, 0x58, 0x04, 0x03, 0x02, 0x18, 0x08})}};
    std::vector<MidiEvent> lead{{0, b({0xC0, 80})}, {2 * kBar, b({0xB0, 64, 127})}, {3 * kBar, b({0xB0, 64, 0})}};
    for (int i = 0; i < 32; ++i) note(lead, 0, 2 * kBar + i * kQuarter, 2 * kBar + i * kQuarter + 400, 60 + i % 12);
    std::vector<MidiEvent> bass{{0, b({0xC1, 33})}};
    note(bass, 1, 0, kQuarter, 10);
    for (int i = 0; i < 10; ++i) note(bass, 1, i * kBar, i * kBar + kQuarter, 36);
    std::vector<MidiEvent> drums;
    for (int i = 0; i < 40; ++i) note(drums, 9, i * kQuarter, i * kQuarter + 60, i % 2 == 0 ? 36 : 38);
    note(drums, 9, 50, 110, 42);
    return "MThd" + large(6, 4) + large(1, 2) + large(4, 2) + large(kQuarter, 2) + lane("Band", conductor) + lane("Lead", lead) +
           lane("Bass", bass) + lane("Drums", drums);
}

QString writeFile(const QTemporaryDir& folder, const QString& name, const std::string& content)
{
    const QString filePath = folder.filePath(name);
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content.data(), static_cast<qint64>(content.size()));
    return filePath;
}

// --- the fake program ------------------------------------------------------------------

class FakeMidiEngine : public fake::FakeMixEngine
{
public:
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator*) override
    {
        Stream s;
        s.file = QStringLiteral("<generator>");
        s.duration = INT_MAX;
        s.holds = true;
        m_streams.push_back(s);
        return last();
    }
    [[nodiscard]] std::vector<float> decodeStereo(const QString&, int, double) override { return std::vector<float>(200, 0.5f); }
};

/// Services, own settings, file choice, dialogs and menus as long as it lives.
struct Stage
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    ServiceContainer services;
    QString response;                             ///< what the file choice returns
    QString filter;                              ///< what it was asked with
    std::function<int(MidiWindow&)> inWindow;  ///< operates the window
    int window = 0;                             ///< how often it appeared
    QStringList messages;

    Stage()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopMidiFenster"));
        QSettings().clear();
        services.registerSingleton<IAudioEngine>([](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeMidiEngine); });
        services.registerSingleton<IAudioPlayer>([](ServiceContainer&) { return std::unique_ptr<IAudioPlayer>(new fake::FakePlayer); });
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        BarRuler::setFileChoiceForTests([this](bool, const QString&, const QString&, const QString& f) {
            filter = f;
            return response;
        });
        lumi::ui::setDialogObserverForTests([this](QDialog& dialog) {
            if (auto* box = qobject_cast<QMessageBox*>(&dialog)) messages << box->text();
            auto* f = qobject_cast<MidiWindow*>(&dialog);
            if (f == nullptr) return static_cast<int>(QDialog::Rejected);
            ++window;
            return inWindow ? inWindow(*f) : static_cast<int>(QDialog::Rejected);
        });
        lumi::ui::setMenuObserverForTests([](QMenu& menu) -> QAction* {
            for (QAction* a : menu.actions())
                if (a->objectName() == QLatin1String("loopImportMidi")) return a;
            return nullptr;
        });
    }
    ~Stage()
    {
        BarRuler::setFileChoiceForTests({});
        lumi::ui::setDialogObserverForTests({});
        lumi::ui::setMenuObserverForTests({});
        toneCache().clear();
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

template <typename T>
T& part(QWidget& in, const char* name)
{
    T* found = in.findChild<T*>(QString::fromLatin1(name));
    INFO(name);
    REQUIRE(found != nullptr);
    return *found;
}

/// Select an entry, like a click in the list.
void select(QComboBox& list, const QString& soundRef)
{
    const int index = list.findData(soundRef);
    INFO(soundRef.toStdString());
    REQUIRE(index >= 0);
    list.setCurrentIndex(index);
    Q_EMIT list.activated(index);
}

void writeFile(QWidget& window, const QString& extra)
{
    QString image = qEnvironmentVariable("LUMIVIZ_MIDI_WINDOW_IMAGE");
    if (image.isEmpty()) return;
    image.insert(image.lastIndexOf(QLatin1Char('.')), extra);
    CHECK(window.grab().save(image));
}

}  // namespace

TEST_CASE("Loop MIDI 35d: the excerpt for auditioning begins where the voice begins")
{
    const auto file = midi::readMidi(band());
    REQUIRE(file);
    REQUIRE(file->voices.size() == 3);
    midi::MidiOptions o = midi::suggestion(*file);
    CHECK(o.stepsPerBeat == 4);
    o.voices[0].on = false;  // one that is deselected can be listened to as well

    const midi::MidiPreview lead = midi::preview(*file, o, 0, 4);
    CHECK(lead.startStep == 2 * 16);
    CHECK(lead.durationMs == doctest::Approx(16 * 60000.0 / 90.0 + 600.0));  // in the tempo from bar 3 on
    REQUIRE(lead.loop.channels.size() == 2);
    const Pattern* pattern = lead.loop.findPattern(QStringLiteral("Lead"));
    REQUIRE(pattern != nullptr);
    CHECK(pattern->instrument == QStringLiteral("lead"));
    CHECK(pattern->notes.size() == 16);  // four bars of quarters
    CHECK(std::all_of(pattern->notes.begin(), pattern->notes.end(), [](const Note& n) { return n.step >= 32 && n.step < 96; }));
    CHECK(lead.loop.passBars() == 12);  // ten bars and two silent ones

    // in the open loop: its tempo, without a change
    const midi::MidiPreview slow = midi::preview(*file, o, 0, 4, 60.0);
    CHECK(slow.durationMs == doctest::Approx(16 * 1000.0 + 600.0));
    CHECK(slow.loop.tempo.empty());

    const midi::MidiPreview drums = midi::preview(*file, o, 2, 2);
    CHECK(drums.startStep == 0);
    const Pattern* strike = drums.loop.findPattern(QStringLiteral("Drums"));
    REQUIRE(strike != nullptr);
    int beats = 0;
    for (const std::vector<double>& row : strike->rows)
        for (std::size_t s = 0; s < row.size(); ++s)
            if (row[s] > 0.0)
            {
                ++beats;
                CHECK(s < 32);
            }
    CHECK(beats == 9);

    CHECK(midi::preview(*file, o, 7, 4).loop.channels.empty());
}

TEST_CASE("Loop MIDI 35e: the bundled example band_demo.mid")
{
    // from the working directory, like the other bundled files without a Qt application
    QString message;
    const auto file = readMidiFile(QStringLiteral("asset/loop/midi/band_demo.mid"), &message);
    INFO(message.toStdString());
    REQUIRE(file);
    CHECK_FALSE(file->damaged);
    CHECK(file->withoutEnd == 0);
    CHECK(midi::voiceNames(*file) == QStringList{QStringLiteral("E-Piano"), QStringLiteral("Bass"), QStringLiteral("Saxophone"),
                                                    QStringLiteral("Strings"), QStringLiteral("Drums")});
    const midi::MidiOptions o = midi::suggestion(*file);
    CHECK(o.stepsPerBeat == 4);
    CHECK(midi::gridShare(*file, 4) < 0.5);  // played, not notated
    CHECK(o.voices[0].instrument == QStringLiteral("tine_electric_piano"));
    CHECK(o.voices[1].instrument == QStringLiteral("finger_bass"));
    CHECK(o.voices[2].instrument == QStringLiteral("synth_sax"));  // 37-9: Tenor Sax, but up to G5, above the tenor saxophone
    CHECK(o.voices[3].instrument == QStringLiteral("violin_section"));  // 36-10c: every note from G3 on

    // what the import does not take over as it is: the last bar in 2/4 and two beats of the triplet, nothing else
    const auto [loop, m] = midi::asLoop(*file, o);
    midi::MidiMessages expected;
    expected.timeSignatureChanges = 1;
    expected.strikesShifted = 2;
    CHECK(m == expected);
    CHECK(loop.passBars() == 16);
    CHECK(loop.tempo.size() == 10);  // five jumps of the ritardando
    REQUIRE(loop.channels.size() == 5);
    CHECK(loop.channels[2].gainDb == 0.0);  // the melody comes first
    const Pattern* sax = loop.findPattern(QStringLiteral("Saxophone"));
    REQUIRE(sax != nullptr);
    CHECK_FALSE(sax->timeLanes.from(ControlLane::Pitch).empty());
    CHECK_FALSE(sax->timeLanes.from(ControlLane::Expression).empty());
    CHECK_FALSE(loop.findPattern(QStringLiteral("E-Piano"))->timeLanes.from(ControlLane::Sustain).empty());
}

TEST_CASE("Loop MIDI 35d: Load... makes a new loop from a .mid")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Stage stage;
    LoopPanel panel(stage.services);  // not shown
    CHECK_FALSE(panel.loaded());
    auto& loadButton = part<QPushButton>(panel, "loopLoad");

    // --- Cancel: everything stays as it was
    stage.response = writeFile(folder, QStringLiteral("band.mid"), band());
    loadButton.click();
    CHECK(stage.window == 1);
    CHECK(stage.filter.contains(QStringLiteral("*.mid")));
    CHECK_FALSE(panel.loaded());

    // --- the window, operated as if by hand
    stage.inWindow = [&](MidiWindow& f) {
        CHECK(f.windowTitle() == QStringLiteral("Import MIDI as new loop"));
        CHECK(part<QLabel>(f, "midiFile").text() == QStringLiteral("band.mid"));
        // two bars of 2 s, eight of 2.667 s
        CHECK(part<QLabel>(f, "midiInfo").text() == QStringLiteral("10 bars (0:25), 4/4, 120 BPM with 1 tempo change"));
        CHECK(part<QLabel>(f, "midiTrackName0").text() == QStringLiteral("Lead"));
        CHECK(part<QLabel>(f, "midiTrackExtra0").text() == QStringLiteral("with Sustain"));
        {
            // the small line must be readable: it stands out from the background
            auto& tiny = part<QLabel>(f, "midiTrackExtra0");
            const QColor textFont = tiny.palette().color(tiny.foregroundRole());
            const QColor reason = f.QWidget::palette().color(QPalette::Window);
            const double coverage = textFont.alphaF();
            CHECK(coverage * std::abs(textFont.lightnessF() - reason.lightnessF()) > 0.25);
        }
        CHECK(f.findChild<QLabel*>(QStringLiteral("midiTrackExtra1")) == nullptr);
        CHECK(part<QLabel>(f, "midiTrackExtra2").text() == QStringLiteral("channel 10"));
        CHECK(part<QComboBox>(f, "midiTrackSound0").currentData().toString() == QStringLiteral("lead"));
        CHECK(part<QComboBox>(f, "midiTrackSound1").currentData().toString() == QStringLiteral("finger_bass"));
        CHECK(part<QComboBox>(f, "midiTrackSound2").currentText().startsWith(QStringLiteral("Kit: ")));
        CHECK(part<QComboBox>(f, "midiSteps").currentText() == QStringLiteral("4"));
        CHECK(part<QLabel>(f, "midiGrid").text() == QStringLiteral("All notes lie on this grid."));
        CHECK(part<QLabel>(f, "midiCount").text() == QStringLiteral("3 of 3 tracks"));
        CHECK(f.findChild<QSpinBox*>(QStringLiteral("midiStart")) == nullptr);
        // the messages are there before the import
        INFO(f.messages().join(QLatin1Char('\n')).toStdString());
        CHECK(f.messages().contains(QStringLiteral("1 time signature change: bar lines follow the first (4/4)")));
        CHECK(f.messages().contains(QStringLiteral("1 note outside A0 to C8 is left out")));
        CHECK(f.messages().contains(QStringLiteral("1 drum hit moves to the nearest step")));
        CHECK(f.messages().size() == 3);
        writeFile(f, QString());

        // --- auditioning: ▶ becomes ■, the other voice takes over, ■ stops
        auto& leadPlay = part<QToolButton>(f, "midiTrackPlay0");
        auto& bassPlay = part<QToolButton>(f, "midiTrackPlay1");
        leadPlay.click();
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop().findPattern(QStringLiteral("Lead")) != nullptr);
        CHECK(leadPlay.text() == QStringLiteral("■"));
        bassPlay.click();
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop().findPattern(QStringLiteral("Bass")) != nullptr);
        CHECK(leadPlay.text() == QStringLiteral("▶"));
        CHECK(bassPlay.text() == QStringLiteral("■"));
        bassPlay.click();
        CHECK_FALSE(panel.isPreviewing());
        CHECK(bassPlay.text() == QStringLiteral("▶"));

        // --- the grid and the snapping apply at once
        part<QComboBox>(f, "midiSteps").setCurrentIndex(part<QComboBox>(f, "midiSteps").findData(3));
        CHECK(f.conversion().loop.stepsPerBeat == 3);
        part<QComboBox>(f, "midiSteps").setCurrentIndex(part<QComboBox>(f, "midiSteps").findData(4));
        part<QRadioButton>(f, "midiSnap").click();
        CHECK(f.options().snap);
        part<QRadioButton>(f, "midiAsPlayed").click();
        CHECK_FALSE(f.options().snap);

        // --- the instrument: from the list, through Browse... (Use), not with the mouse wheel
        auto& sound = part<QComboBox>(f, "midiTrackSound0");
        select(sound, QStringLiteral("synth_flute"));
        CHECK(f.options().voices[0].instrument == QStringLiteral("synth_flute"));
        QWheelEvent rad(QPointF(5, 5), QPointF(5, 5), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(&sound, &rad);
        CHECK(sound.currentData().toString() == QStringLiteral("synth_flute"));
        f.selectInstrument(0, false);
        REQUIRE(f.palette() != nullptr);
        CHECK(f.palette()->selected() == QStringLiteral("synth_flute"));
        REQUIRE(f.palette()->select(QStringLiteral("synth_violin")));
        REQUIRE(f.palette()->audition());  // a tone, even without a loaded loop
        CHECK(panel.isPreviewing());
        CHECK(leadPlay.text() == QStringLiteral("▶"));
        REQUIRE(f.palette()->useSelected());
        CHECK(sound.currentData().toString() == QStringLiteral("synth_violin"));
        CHECK_FALSE(f.setSound(0, QStringLiteral("gibt_es_nicht")));
        CHECK_FALSE(f.setSound(9, QStringLiteral("synth_violin")));

        // --- deselecting: no import without a track
        for (const char* name : {"midiTrackOn0", "midiTrackOn1", "midiTrackOn2"}) part<QCheckBox>(f, name).click();
        CHECK_FALSE(part<QPushButton>(f, "midiImport").isEnabled());
        CHECK(part<QLabel>(f, "midiCount").text() == QStringLiteral("0 of 3 tracks"));
        for (const char* name : {"midiTrackOn0", "midiTrackOn2"}) part<QCheckBox>(f, name).click();
        CHECK(part<QLabel>(f, "midiCount").text() == QStringLiteral("2 of 3 tracks"));
        part<QPushButton>(f, "midiImport").click();
        return f.result();
    };
    loadButton.click();
    CHECK(stage.window == 2);
    CHECK_FALSE(panel.isPreviewing());  // auditioning ends with the window
    REQUIRE(panel.loaded());
    CHECK(panel.file().isEmpty());
    CHECK(panel.unsaved());
    const Loop& loop = panel.loop();
    REQUIRE(loop.channels.size() == 2);
    CHECK(loop.channels[0].name == QStringLiteral("Lead"));
    CHECK(loop.channels[1].name == QStringLiteral("Drums"));
    CHECK(loop.findPattern(QStringLiteral("Lead"))->instrument == QStringLiteral("synth_violin"));
    CHECK(loop.bpm == 120.0);
    CHECK(loop.tempo.size() == 2);
    CHECK(loop.tags.title == QStringLiteral("Band"));
    CHECK(panel.barRuler()->loop() == loop);

    // --- not a MIDI file: a message, the loop stays
    const Loop previous = loop;
    CHECK_FALSE(panel.loadMidi(writeFile(folder, QStringLiteral("falsch.mid"), "kein MIDI")));
    CHECK(part<QLabel>(panel, "loopReport").text().contains(QStringLiteral("falsch.mid is not a MIDI file.")));
    CHECK(panel.loop() == previous);
    CHECK(stage.window == 2);

    if (const QString realFile = qEnvironmentVariable("LUMIVIZ_MIDI_WINDOW_FILE"); !realFile.isEmpty())
    {
        stage.inWindow = [&](MidiWindow& f) {
            writeFile(f, QStringLiteral("_file"));
            return static_cast<int>(QDialog::Rejected);
        };
        CHECK_FALSE(panel.loadMidi(realFile));
    }
}

TEST_CASE("Loop MIDI 35d: Import MIDI tracks... places tracks in the open loop; one step for Undo")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Stage stage;
    LoopPanel panel(stage.services);
    panel.fresh();
    Loop basis = panel.loop();
    basis.bpm = 100.0;
    basis.beatsPerBar = 3;
    basis.sanitize();
    panel.setLoop(basis);
    BarRuler* axis = panel.barRuler();
    axis->resize(1200, 300);
    ICommandBus* bus = stage.services.tryResolve<ICommandBus>();
    REQUIRE(bus != nullptr);

    const auto rightClickOnBar = [&](int bar) {
        const QPoint place(axis->xOfBar(bar) + 3, axis->height() - 5);  // below the channels
        QContextMenuEvent event(QContextMenuEvent::Mouse, place, axis->mapToGlobal(place));
        QCoreApplication::sendEvent(axis, &event);
    };

    // --- not a MIDI file: a message, no window
    stage.response = writeFile(folder, QStringLiteral("falsch.mid"), "kein MIDI");
    rightClickOnBar(2);
    CHECK(stage.messages == QStringList{QStringLiteral("falsch.mid is not a MIDI file.")});
    CHECK(stage.window == 0);

    stage.response = writeFile(folder, QStringLiteral("band.mid"), band());
    stage.inWindow = [&](MidiWindow& f) {
        CHECK(f.windowTitle() == QStringLiteral("Import MIDI tracks into this loop"));
        // the header describes the file, not the grid of the loop
        CHECK(part<QLabel>(f, "midiInfo").text().startsWith(QStringLiteral("10 bars (0:25), 4/4, 120 BPM")));
        CHECK_FALSE(part<QComboBox>(f, "midiSteps").isEnabled());
        CHECK(part<QSpinBox>(f, "midiStart").value() == 3);  // the bar under the mouse
        CHECK(part<QLabel>(f, "midiTempoStays").text().contains(QStringLiteral("100 BPM")));
        INFO(f.messages().join(QLatin1Char('\n')).toStdString());
        CHECK(f.messages().contains(QStringLiteral("The file is in 4/4, this loop has 3 beats per bar: bar lines follow this loop")));
        CHECK(f.messages().contains(QStringLiteral("The tempo changes of the file are left out")));
        CHECK(f.messages().size() == 4);  // the change of the time signature is not listed a second time
        writeFile(f, QStringLiteral("_tracks"));
        part<QToolButton>(f, "midiTrackPlay0").click();
        CHECK(panel.isPreviewing());
        CHECK(panel.loopPlayer().loop().bpm == 100.0);
        part<QCheckBox>(f, "midiTrackOn2").click();
        part<QSpinBox>(f, "midiStart").setValue(5);
        return static_cast<int>(QDialog::Accepted);
    };
    rightClickOnBar(2);
    CHECK(stage.window == 1);
    CHECK_FALSE(panel.isPreviewing());
    REQUIRE(panel.loop().channels.size() == basis.channels.size() + 2);
    CHECK(panel.loop().bpm == 100.0);
    CHECK(panel.loop().tempo.empty());
    CHECK(panel.loop().beatsPerBar == 3);
    const Channel& bass = panel.loop().channels.back();
    CHECK(bass.name == QStringLiteral("Bass"));
    REQUIRE(bass.clips.size() == 1);
    CHECK(bass.clips[0].startBar == 4);

    // --- one step for Undo, forward again too
    const Loop after = panel.loop();
    REQUIRE(bus->undo());
    CHECK(panel.loop() == basis);
    REQUIRE(bus->redo());
    CHECK(panel.loop() == after);
}
