/**
 * @file LoopPanel.cpp
 * @brief Loop: das Panel — das Arrangement eines Loops (Stufe 6a)
 */

#include "loop/LoopPanel.hpp"

#include "UI/dialogs/PaketDialoge.hpp"
#include "UI/widgets/Achse.hpp"
#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue, frageText: in Tests abfragbar
#include "UI/widgets/PresetTypeIcons.hpp"
#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "loop/Editing.hpp"
#include "loop/ClipEffectWindow.hpp"
#include "loop/ComposerQueries.hpp"  // der Composer steht ueber dem Loop (S128, N1 b)
#include "loop/DrumEditor.hpp"
#include "loop/DrumKit.hpp"  // merkeGeoeffnetenLoop
#include "loop/ExportWindow.hpp"
#include "loop/Instrument.hpp"  // zaehleInstrumentFassung
#include "loop/InstrumentEditor.hpp"
#include "loop/Kit.hpp"
#include "loop/MidiExport.hpp"     // Stufe 35f
#include "loop/MidiWindow.hpp"    // Stufe 35d
#include "loop/MidiWriter.hpp"  // Stufe 35f
#include "loop/OpenLoops.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "loop/RecordingWindow.hpp"  // Stufe 15k-1
#include "loop/Recording.hpp"        // speichereAufnahme (Stufe 15k-2)
#include "loop/Exchange.hpp"       // clipDatei
#include "loop/Bounce.hpp"
#include "loop/ToneCache.hpp"
#include "loop/WaveEditor.hpp"
#include "shape/Contour.hpp"  // zaehleZeichnungFassung
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"  // notifyPlayPosition, notifyPlayState (7a)

#include <DockWidget.h>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

namespace lumi::loop
{

namespace
{

const char* const kLastFolder = "loop/lastDir";
const char* const kLastFile = "loop/lastFile";
const char* const kLastMidiFolder = "loop/lastMidiDir";
/// Stufe 35f (ME1 a): der Ordner des letzten MIDI-Exports; ohne ihn der des letzten MIDI-Imports
const char* const kLastMidiExportFolder = "loop/lastMidiExportDir";

/// Ein Name als Teil eines Dateinamens: Zeichen, die Windows im Namen nicht nimmt, werden `_`.
QString toFileName(QString name)
{
    for (QChar& character : name)
        if (QStringLiteral("\\/:*?\"<>|").contains(character) || character.unicode() < 0x20) character = QLatin1Char('_');
    return name.trimmed();
}

/// Einstellung: die Hoehe der Zeilen in der Achse, in Prozent.
const char* const kRowPercent = "loop/rowHeightPercent";
constexpr int kIntervalMs = 33;
/// Einstellung: Scroll with playhead (S127, W3 a), Vorgabe an.
const char* const kFollowPlayhead = "loop/scrollWithPlayhead";

void setLabelText(QLabel* label, const QString& text)
{
    if (label->text() != text) label->setText(text);
}

/// Ein Schritt des Bearbeitens fuer Undo / Redo: die Fassung davor und danach.
/// Gilt nur fuer die Ladung, in der er entstand — nach New oder Load tut er
/// nichts mehr.
class LoopCommand : public ICommand
{
public:
    LoopCommand(LoopPanel& panel, Loop after, const QString& was)
        : m_panel(&panel),
          m_loadCount(panel.loadCount()),
          m_before(panel.loop()),
          m_after(std::move(after)),
          m_was(was.toStdString())
    {
    }

    bool execute() override
    {
        if (!valid() || m_before == m_after) return false;
        m_panel->setLoop(m_after);
        return true;
    }
    void undo() override
    {
        if (valid()) m_panel->setLoop(m_before);
    }
    [[nodiscard]] std::string description() const override { return m_was; }

private:
    [[nodiscard]] bool valid() const { return m_panel != nullptr && m_panel->loadCount() == m_loadCount; }

    QPointer<LoopPanel> m_panel;
    int m_loadCount;
    Loop m_before;
    Loop m_after;
    std::string m_was;
};

}  // namespace

LoopPanel::LoopPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, "loop", tr("Loop"), parent),
      // Rangfolge (Entscheid Patrik S108, L4): der Composer steht ueber dem Loop
      m_loopPlayer([] { return composerLeadsAudio(); })
{
    setupUI();
    // der zuletzt geladene Loop steht wieder im Panel (gespielt wird nicht von selbst)
    const QString last = QSettings().value(QLatin1String(kLastFile)).toString();
    if (!last.isEmpty() && QFileInfo::exists(last)) load(last);
    showFile();
    showClip();
    showStatus();

    if (auto* bus = eventBus())
        m_loadSubscription = bus->subscribeScoped<LoadLoopEvent>(
            [this](const LoadLoopEvent& e) { (void)openFile(QString::fromStdString(e.path)); });
    // nach Import data oder Import package (S125): eigene Dateien koennen ersetzt sein —
    // gerechnete Toene, Samples und Formen vergessen, offene Listen neu lesen
    if (auto* bus = eventBus())
        m_importSubscription = bus->subscribeScoped<UserDataImportedEvent>([this](const UserDataImportedEvent&) {
            countInstrumentRevision();
            forgetSampleData();
            toneCache().clear();  // wie die Samples: ein Archiv kann Dateien mit altem Stand ersetzen
            lumi::shape::incrementDrawingVersion();
            if (m_editor) m_editor->rereadOwn();
            if (m_instrumentEditor) m_instrumentEditor->rereadOwn();
            if (m_preview == 0) m_loopPlayer.setLoop(playVersion());
            reportStatus();
        });
    // ▶ im Dialog Import package (Publish, S125): ein Sample einen Schlag lang, ein Instrument C4
    if (auto* bus = eventBus())
        m_previewSubscription = bus->subscribeScoped<PreviewSoundFileEvent>([this](const PreviewSoundFileEvent& e) {
            const QString filePath = QString::fromStdString(e.path);
            if (e.instrument)
                (void)playInstrumentTone(filePath, 60);
            else
                (void)playStrikes({Track(QString(), filePath)});
        });
    // vor dem Beenden der App fragt das Hauptfenster hier nach (MainWindow::closeEvent)
    registerQuitPrompt(this, [this](const QString& title) { return mayReplace(title); });

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &LoopPanel::onTick);
    m_tickTimer->start();
}

LoopPanel::~LoopPanel()
{
    // die Audio-Engine lebt laenger als die Panels: hier noch freigeben
    m_loopPlayer.stop(false);
    m_freeze.reset();  // Stufe 30g: sein Dekodierer nutzt die Engine (Bootstrap_Integration.md §6.7)
    m_bounce.reset();  // Stufe 15k-2: ebenso
    if (m_reportsSong) reportRunningLoop(nullptr);
    forgetQuitPrompt(this);
    reportOpen({}, {});  // niemand hat mehr einen Loop offen
}

void LoopPanel::reportStatus()
{
    // Wer dieselbe Datei spielt — ein Clip im Composer —, hoert die Fassung
    // des Panels, auch die ungespeicherte (Entscheid Patrik S108, L7 a). Ein
    // Loop ohne Datei kann nirgends als Clip liegen.
    reportOpen(m_loaded ? m_file : QString(), m_loop);
}

void LoopPanel::setTags(const LoopTags& tags)
{
    if (!m_loaded) return;
    Loop newLoop = m_loop;
    newLoop.tags = tags;
    edit(newLoop, tr("Edit tags"));
}

void LoopPanel::setGrid(int beatsPerBar, int stepsPerBeat)
{
    if (!m_loaded) return;
    Loop newLoop = m_loop;
    if (!lumi::loop::setGrid(newLoop, beatsPerBar, stepsPerBeat)) return;
    edit(newLoop, tr("Change grid"));
}

void LoopPanel::setSwing(double swing)
{
    if (!m_loaded || !std::isfinite(swing)) return;
    Loop newLoop = m_loop;
    newLoop.swing = std::clamp(swing, 0.0, 1.0);
    if (newLoop == m_loop) return;
    edit(newLoop, tr("Change swing"));
}

void LoopPanel::askForTags()
{
    if (!m_loaded) return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Loop tags"));
    dialog.setObjectName(QStringLiteral("loopTagsDialog"));
    auto* formLayout = new QFormLayout(&dialog);
    const auto field = [&](const QString& name, const QString& value) {
        auto* input = new QLineEdit(value, &dialog);
        formLayout->addRow(name, input);
        return input;
    };
    QLineEdit* title = field(tr("Title"), m_loop.tags.title);
    title->setPlaceholderText(m_file.isEmpty() ? QString() : QFileInfo(m_file).completeBaseName());
    QLineEdit* artist = field(tr("Artist"), m_loop.tags.artist);
    QLineEdit* album = field(tr("Album"), m_loop.tags.album);
    QLineEdit* year = field(tr("Year"), m_loop.tags.year);
    QLineEdit* genre = field(tr("Genre"), m_loop.tags.genre);
    QLineEdit* number = field(tr("Track"), m_loop.tags.trackNumber);
    auto* text = new QPlainTextEdit(m_loop.tags.text, &dialog);
    text->setPlaceholderText(tr("Lyrics — plain text or LRC with time tags"));
    formLayout->addRow(tr("Lyrics"), text);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    formLayout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    LoopTags tags;
    tags.title = title->text().trimmed();
    tags.artist = artist->text().trimmed();
    tags.album = album->text().trimmed();
    tags.year = year->text().trimmed();
    tags.genre = genre->text().trimmed();
    tags.trackNumber = number->text().trimmed();
    tags.text = text->toPlainText();
    setTags(tags);
}

void LoopPanel::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    auto* fileLayout = new QHBoxLayout;
    // das Datei-Icon der Loops vor dem Namen, wie im Panel Composer (S120,
    // Entscheid Patrik A2 a); zu sehen, solange ein Loop geladen ist
    m_fileIcon = new QLabel(this);
    m_fileIcon->setObjectName(QStringLiteral("loopFileIcon"));
    if (const QIcon marker = lumi::ui::dateiArtIcon(QStringLiteral("lvloop")); !marker.isNull())
        m_fileIcon->setPixmap(marker.pixmap(18, 18));
    m_fileIcon->setVisible(false);
    m_fileRow = new QLabel(this);
    m_fileRow->setObjectName(QStringLiteral("loopFile"));
    m_fileRow->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_new = new QPushButton(tr("New"), this);
    m_new->setObjectName(QStringLiteral("loopNew"));
    m_new->setToolTip(tr("Start an empty loop"));
    m_load = new QPushButton(tr("Load..."), this);
    m_load->setObjectName(QStringLiteral("loopLoad"));
    m_load->setToolTip(tr("Load a loop file (.lvloop), or import a MIDI file (.mid) as a new loop"));
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("loopSave"));
    m_saveAs = new QPushButton(tr("Save As..."), this);
    m_saveAs->setObjectName(QStringLiteral("loopSaveAs"));
    m_publish = new QPushButton(tr("Publish..."), this);
    m_publish->setObjectName(QStringLiteral("loopPublish"));
    m_publish->setToolTip(tr("Pass the loop on as one file, with the instruments, kits, shapes and samples "
                             "of your own it uses"));
    // Stufe 30c (WX8 a): der ganze Loop als WAV, zwischen Save As... und Publish...
    m_export = new QPushButton(tr("Export audio..."), this);
    m_export->setObjectName(QStringLiteral("loopExportAudio"));
    m_export->setToolTip(tr("Write the whole loop as you hear it here — with faders, loop volume and limiter — "
                                 "into a WAV file"));
    // Stufe 35f (ME1 a): der ganze Loop als MIDI-Datei, neben Export audio...
    m_exportMidi = new QPushButton(tr("Export MIDI..."), this);
    m_exportMidi->setObjectName(QStringLiteral("loopExportMidi"));
    m_exportMidi->setToolTip(tr("Write the notes of the loop into a MIDI file (.mid) — with tempo, pedals, expression "
                                "and pitch, one track per channel"));
    m_tags = new QPushButton(tr("Tags..."), this);
    m_tags->setObjectName(QStringLiteral("loopTags"));
    m_tags->setToolTip(tr("Title, artist and the other tags of the loop — what the player shows "
                          "while the loop runs as a clip in the Composer"));
    fileLayout->addWidget(m_fileIcon);
    fileLayout->addWidget(m_fileRow, 1);
    fileLayout->addWidget(m_tags);
    fileLayout->addWidget(m_new);
    fileLayout->addWidget(m_load);
    fileLayout->addWidget(m_save);
    fileLayout->addWidget(m_saveAs);
    fileLayout->addWidget(m_export);
    fileLayout->addWidget(m_exportMidi);
    fileLayout->addWidget(m_publish);
    outer->addLayout(fileLayout);

    auto* playLayout = new QHBoxLayout;
    m_play = new QPushButton(tr("Play"), this);
    m_play->setObjectName(QStringLiteral("loopPlay"));
    auto* bpmName = new QLabel(tr("BPM"), this);
    m_bpm = new QDoubleSpinBox(this);
    m_bpm->setObjectName(QStringLiteral("loopBpm"));
    m_bpm->setRange(kBpmMin, kBpmMax);
    m_bpm->setDecimals(1);
    m_bpm->setKeyboardTracking(false);  // erst die fertige Zahl gilt — nicht jede Ziffer ein Schritt fuer Undo
    m_bpm->setToolTip(tr("Tempo of the whole loop, in beats per minute"));
    // Stufe 15a (RS1 a, SK15a-1 a): das Raster und der Swing des ganzen Loops — bis S168 nur im
    // Drum-Editor, obwohl sie fuer jedes Muster gelten
    m_beats = new QSpinBox(this);
    m_beats->setObjectName(QStringLiteral("loopBeats"));
    m_beats->setRange(1, kGridMax);
    m_beats->setKeyboardTracking(false);
    m_beats->setToolTip(tr("Beats per bar, for every pattern of the loop"));
    m_perBeat = new QSpinBox(this);
    m_perBeat->setObjectName(QStringLiteral("loopStepsPerBeat"));
    m_perBeat->setRange(1, kGridMax);
    m_perBeat->setKeyboardTracking(false);
    m_perBeat->setToolTip(tr("Steps per beat: the grid of the drum and instrument editors"));
    m_swing = new QDoubleSpinBox(this);
    m_swing->setObjectName(QStringLiteral("loopSwing"));
    m_swing->setRange(0.0, 100.0);
    m_swing->setDecimals(0);
    m_swing->setSuffix(QStringLiteral(" %"));
    m_swing->setKeyboardTracking(false);
    m_swing->setToolTip(tr("Delays every second step of a beat; at 100 % by half a step.\n"
                           "Applies to every drum and instrument pattern; a pattern can differ by its swing offset"));
    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("loopInfo"));
    m_position = new QLabel(this);
    m_position->setObjectName(QStringLiteral("loopPosition"));
    m_fit = new QPushButton(tr("Fit"), this);
    m_fit->setObjectName(QStringLiteral("loopFit"));
    m_fit->setToolTip(tr("Show the whole loop, rows in normal height (Ctrl+0)") + QLatin1Char('\n') +
                      lumi::ui::Achse::zoomGesten().join(QLatin1Char('\n')));
    playLayout->addWidget(m_play);
    playLayout->addWidget(bpmName);
    playLayout->addWidget(m_bpm);
    playLayout->addWidget(new QLabel(tr("Beats per bar"), this));
    playLayout->addWidget(m_beats);
    playLayout->addWidget(new QLabel(tr("Steps per beat"), this));
    playLayout->addWidget(m_perBeat);
    playLayout->addWidget(new QLabel(tr("Swing"), this));
    playLayout->addWidget(m_swing);
    playLayout->addWidget(m_info, 1);
    // LS1 a (S253): solange Toene rechnen, ein Balken nach der geschaetzten Rechenzeit (nicht nach der Zahl der Toene)
    m_toneProgress = new QProgressBar(this);
    m_toneProgress->setObjectName(QStringLiteral("loopSoundProgress"));
    m_toneProgress->setRange(0, 1000);
    m_toneProgress->setTextVisible(false);
    m_toneProgress->setFixedWidth(120);
    m_toneProgress->setMaximumHeight(10);
    m_toneProgress->setToolTip(tr("Sounds being computed, weighted by their estimated computing time"));
    m_toneProgress->hide();
    playLayout->addWidget(m_toneProgress);
    playLayout->addWidget(m_position);
    // Mitlaufen (S127, Entscheid Patrik W3 a): wie im Composer, Vorgabe an
    m_followPlayhead = new QCheckBox(tr("Scroll with playhead"), this);
    m_followPlayhead->setObjectName(QStringLiteral("loopScrollWithPlayhead"));
    m_followPlayhead->setChecked(QSettings().value(QLatin1String(kFollowPlayhead), true).toBool());
    m_followPlayhead->setToolTip(
        tr("While something plays — Play here, Play pattern or the Composer — the arrangement and the "
           "pattern editors follow the playhead when they are zoomed in or longer than the window. "
           "Continuous or page by page as set for the Composer (Settings). While you drag a scroll "
           "bar, nothing moves."));
    connect(m_followPlayhead, &QCheckBox::toggled, this, [](bool an) { QSettings().setValue(QLatin1String(kFollowPlayhead), an); });
    // der Begrenzer am Ausgang (27e-3, Entscheide Patrik LL7 a, LL13 a): gehoert zum Loop, Vorgabe an
    m_limiter = new QCheckBox(tr("Limiter"), this);
    m_limiter->setObjectName(QStringLiteral("loopLimiter"));
    m_limiter->setChecked(true);
    m_limiter->setToolTip(
        tr("Keeps the sum of all channels below 0 dB while this panel plays the loop.\n\n"
           "On: peaks above 0 dB — for example from a channel fader above 0 dB — are turned down "
           "smoothly instead of clipping. Everything below passes unchanged.\n\n"
           "Off: the sum goes out as it is; peaks above 0 dB clip at the output.\n\n"
           "In the Composer the limiter of the composition applies instead. Saved with the loop."));
    connect(m_limiter, &QCheckBox::clicked, this, [this](bool an) {
        if (!m_loaded) return;
        Loop newLoop = m_loop;
        newLoop.limiter = an;
        edit(newLoop, an ? tr("Turn on limiter") : tr("Turn off limiter"));
    });
    playLayout->addWidget(m_limiter);
    playLayout->addWidget(m_followPlayhead);
    playLayout->addWidget(m_fit);
    outer->addLayout(playLayout);

    m_barRuler = new BarRuler(this);
    m_barRuler->setZeilenProzent(QSettings().value(QLatin1String(kRowPercent), 100).toInt());
    // Stufe 15e: Wave-Dateien liest die Taktachse ueber die Engine, wie sie beim Lesen ist
    m_barRuler->setDecoder([this](const QString& file, int rate, double maxSeconds) {
        IAudioEngine* engine = services().tryResolve<IAudioEngine>();
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    });
    outer->addWidget(new lumi::ui::AchsenRahmen(m_barRuler, this), 1);

    m_clipRow = new QLabel(this);
    m_clipRow->setObjectName(QStringLiteral("loopClip"));
    outer->addWidget(m_clipRow);

    m_hint = new QLabel(tr("The Composer plays the audio — start it in the Composer panel"), this);
    m_hint->setObjectName(QStringLiteral("loopHint"));
    m_hint->setWordWrap(true);
    m_hint->hide();
    outer->addWidget(m_hint);

    m_report = new QLabel(this);
    m_report->setObjectName(QStringLiteral("loopReport"));
    m_report->setWordWrap(true);
    m_report->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_report->hide();
    outer->addWidget(m_report);

    connect(m_new, &QPushButton::clicked, this, [this] {
        if (mayReplace(tr("New Loop"))) fresh();
    });
    connect(m_load, &QPushButton::clicked, this, &LoopPanel::askForFilePath);
    connect(m_tags, &QPushButton::clicked, this, &LoopPanel::askForTags);
    connect(m_save, &QPushButton::clicked, this, [this] { (void)saveWithDialog(false); });
    connect(m_saveAs, &QPushButton::clicked, this, [this] { (void)saveWithDialog(true); });
    // Publish (Publish_Konzept.md P2 a): die gespeicherte Datei; ungespeichert bietet es Speichern an
    connect(m_publish, &QPushButton::clicked, this, [this] {
        lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Loop, m_file, m_file.isEmpty() || unsaved(),
                                            [this] { return saveWithDialog(m_file.isEmpty()) ? m_file : QString(); },
                                            lumi::ui::freezeTonVon(services().tryResolve<IAudioEngine>()));
    });
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_loopPlayer.isPlaying() && !isPreviewing())
            stop();
        else
            play();
    });
    connect(m_bpm, &QDoubleSpinBox::valueChanged, this, [this](double bpm) {
        if (!m_loaded) return;
        Loop newLoop = m_loop;
        newLoop.bpm = bpm;
        edit(newLoop, tr("Change tempo"));
    });
    connect(m_beats, &QSpinBox::valueChanged, this, [this](int beats) { setGrid(beats, m_perBeat->value()); });
    connect(m_perBeat, &QSpinBox::valueChanged, this, [this](int perBeat) { setGrid(m_beats->value(), perBeat); });
    connect(m_swing, &QDoubleSpinBox::valueChanged, this, [this](double percent) { setSwing(percent / 100.0); });
    connect(m_fit, &QPushButton::clicked, m_barRuler, &BarRuler::setzeZoomZurueck);
    auto* fitShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_0), this);
    fitShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(fitShortcut, &QShortcut::activated, m_barRuler, &BarRuler::setzeZoomZurueck);

    connect(m_barRuler, &BarRuler::edited, this, &LoopPanel::edit);
    connect(m_barRuler, &BarRuler::selectionChanged, this, &LoopPanel::showClip);
    // am Fader (27e-2): die Zeile unter der Achse nennt die Gesten; ohne Hinweis wieder den Clip
    connect(m_barRuler, &BarRuler::hint, this, [this](const QString& text) {
        if (text.isEmpty())
            showClip();
        else
            m_clipRow->setText(text);
    });
    connect(m_barRuler, &BarRuler::editorRequested, this, [this](const QString& pattern) { (void)openEditor(pattern); });
    // Stufe 15k-1: am laufenden Loop in einen Wave-Clip aufnehmen
    connect(m_barRuler, &BarRuler::waveRecordingRequested, this, [this](int channel, int bar) { (void)recordWaveClip(channel, bar); });
    // Stufe 35d (MI1 a): Spuren einer MIDI-Datei in den offenen Loop
    connect(m_barRuler, &BarRuler::midiRequested, this, [this](int bar) { (void)importMidiTracks(bar); });
    connect(m_barRuler, &BarRuler::effectsRequested, this, [this] { (void)openEffects(); });
    // Stufe 30c (WX6 a, WX8 a): ein Clip oder der ganze Loop als WAV
    connect(m_barRuler, &BarRuler::exportRequested, this,
            [this](int channel, int startBar) { (void)openExport(ClipPlace{channel, startBar}); });
    connect(m_export, &QPushButton::clicked, this, [this] { (void)openExport(); });
    // Stufe 35f (ME1 a): der ganze Loop oder ein Kanal als MIDI-Datei
    connect(m_exportMidi, &QPushButton::clicked, this, [this] { (void)exportMidi(); });
    connect(m_barRuler, &BarRuler::midiExportRequested, this, [this](int channel) { (void)exportMidi(channel); });
    // Stufe 30g (FZ4 a B): Freeze clip / Unfreeze clip
    connect(m_barRuler, &BarRuler::freezeRequested, this, [this](bool shouldFreeze) { (void)freeze(shouldFreeze); });
    connect(m_barRuler, &BarRuler::bounceRequested, this, [this](int channel, int start, bool again) {
        (void)(again ? bounceAgain(ClipPlace{channel, start}) : bounce(ClipPlace{channel, start}));
    });
    connect(m_barRuler, &BarRuler::sourceRequested, this, [this](int channel, int start) { (void)restoreSourceOf(ClipPlace{channel, start}); });
    // B4 (S124): ein Klick ins Lineal — dorthin springen, oder dort beginnen
    connect(m_barRuler, &BarRuler::positionSelected, this, &LoopPanel::setStartPosition);
    connect(m_barRuler, &BarRuler::zeilenProzentGeaendert, this,
            [](int percent) { QSettings().setValue(QLatin1String(kRowPercent), percent); });
}

bool LoopPanel::mayReplace(const QString& title, const std::function<Confirmation()>& prompt)
{
    if (!unsaved()) return true;
    Confirmation choice = Confirmation::Stay;
    if (prompt)
        choice = prompt();
    else
    {
        // dieselbe Frage wie im Composer (`composer::darfKompositionErsetzen`)
        const QString name = m_file.isEmpty() ? tr("untitled") : QFileInfo(m_file).fileName();
        const QMessageBox::StandardButton button =
            QMessageBox::question(this, title, tr("The loop '%1' has unsaved changes.").arg(name),
                                  QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (button == QMessageBox::Save) choice = Confirmation::Save;
        else if (button == QMessageBox::Discard) choice = Confirmation::Discard;
    }
    if (choice == Confirmation::Stay) return false;
    if (choice == Confirmation::Discard) return true;
    return saveWithDialog(false);
}

void LoopPanel::askForFilePath()
{
    if (!mayReplace(tr("Load Loop"))) return;
    QSettings settings;
    QString folder = settings.value(QLatin1String(kLastFolder)).toString();
    // beim ersten Mal: der Ordner mit dem mitgelieferten Beispiel
    if (folder.isEmpty() && !kitFolder().isEmpty()) folder = QDir::cleanPath(kitFolder() + QStringLiteral("/.."));
    const QString filePath =
        BarRuler::askForFilePath(this, false, tr("Load loop"), folder,
                                  tr("Loop or MIDI file (*.lvloop *.mid *.midi *.rmi);;Loop (*.lvloop);;%1;;All files (*)").arg(midiFilter()));
    if (filePath.isEmpty()) return;
    settings.setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
    if (isMidiFile(filePath))
    {
        (void)loadMidi(filePath);
        return;
    }
    if (!load(filePath))
    {
        // was geladen war, bleibt; die Meldung steht, bis wieder etwas geladen wird
        m_loadReport = {tr("Not a loop file: %1").arg(QDir::toNativeSeparators(filePath))};
        showStatus();
    }
}

bool LoopPanel::saveWithDialog(bool saveAs)
{
    if (!m_loaded) return false;
    QString filePath = m_file;
    if (saveAs || filePath.isEmpty())
    {
        QSettings settings;
        QString suggestion = m_file.isEmpty() ? settings.value(QLatin1String(kLastFolder)).toString() : m_file;
        // ME5 a: aus einer MIDI-Datei ihr Name, im letzten Ordner der Loops
        if (m_file.isEmpty() && !m_midiFile.isEmpty())
            suggestion = QDir(suggestion).filePath(toFileName(QFileInfo(m_midiFile).completeBaseName()) + QStringLiteral(".lvloop"));
        filePath = BarRuler::askForFilePath(this, true, tr("Save loop"), suggestion, tr("Loop (*.lvloop)"));
        if (filePath.isEmpty()) return false;
        if (QFileInfo(filePath).suffix().isEmpty()) filePath += QStringLiteral(".lvloop");
        settings.setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
    }
    if (save(filePath)) return true;
    QMessageBox::warning(this, tr("Loop"), tr("Could not write %1").arg(QDir::toNativeSeparators(filePath)));
    return false;
}

void LoopPanel::fresh()
{
    Loop empty;
    (void)addChannel(empty);
    showNew(empty, empty);
}

bool LoopPanel::loadMidi(const QString& filePath)
{
    QString message;
    std::optional<midi::MidiFile> file = readMidiFile(filePath, &message);
    if (!file)
    {
        // was geladen war, bleibt; die Meldung steht, bis wieder etwas geladen wird
        m_loadReport = {message};
        showStatus();
        return false;
    }
    MidiWindow window(std::move(*file), filePath, nullptr, 0, this);
    if (!executeMidi(window)) return false;
    showNew(window.conversion().loop, Loop{});  // steht in keiner Datei: ungespeichert
    m_midiFile = filePath;                             // ME5 a: Save schlaegt ihren Namen vor
    setStartPosition(0);
    // H1 a: die Toene schon jetzt im Hintergrund rechnen, wie beim Laden
    if (IAudioEngine* engine = services().tryResolve<IAudioEngine>()) m_loopPlayer.preload(*engine);
    return true;
}

bool LoopPanel::importMidiTracks(int bar)
{
    if (!m_loaded) return false;
    const QString title = tr("Import MIDI tracks");
    QSettings settings;
    const QString filePath = BarRuler::askForFilePath(this, false, title, settings.value(QLatin1String(kLastMidiFolder)).toString(),
                                                   midiFilter() + tr(";;All files (*)"));
    if (filePath.isEmpty()) return false;
    settings.setValue(QLatin1String(kLastMidiFolder), QFileInfo(filePath).absolutePath());
    QString message;
    std::optional<midi::MidiFile> file = readMidiFile(filePath, &message);
    if (!file)
    {
        QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::Ok, this);
        lumi::ui::fuehreDialogAus(box);
        return false;
    }
    MidiWindow window(std::move(*file), filePath, &m_loop, bar, this);
    if (!executeMidi(window)) return false;
    Loop newLoop = m_loop;
    if (midi::insertTracks(newLoop, window.conversion().loop, window.startBar()) == 0) return false;
    edit(newLoop, title);
    return true;
}

bool LoopPanel::executeMidi(MidiWindow& window)
{
    // spielt der Loop, weicht er dem Anspielen: das Fenster ist modal, Stop waere nicht zu erreichen
    const auto giveWay = [this] {
        if (m_loopPlayer.isPlaying() && !isPreviewing()) stop();
    };
    connect(&window, &MidiWindow::auditionRequested, this, [this, giveWay](const Loop& loop, int startStep, int durationMs) {
        giveWay();
        if (!playAlone(loop, startStep, durationMs)) showStatus();
    });
    connect(&window, &MidiWindow::stopRequested, this, [this] { finishPreview(); });
    connect(&window, &MidiWindow::toneRequested, this, [this, giveWay](const QString& soundRef, int height) {
        giveWay();
        Pattern tone;
        tone.art = PatternKind::Instrument;
        tone.instrument = soundRef;
        (void)playPreview(tone, height);  // auch, wenn noch kein Loop geladen ist
    });
    m_midi = &window;
    showStatus();
    const bool imported = lumi::ui::fuehreDialogAus(window) == QDialog::Accepted;
    m_midi = nullptr;
    finishPreview();
    return imported;
}

void LoopPanel::showNew(const Loop& loop, const Loop& saved)
{
    finishPreview();
    m_loop = loop;
    m_saved = saved;
    m_file.clear();
    m_midiFile.clear();
    m_loaded = true;
    ++m_loadCount;
    m_loadReport.clear();
    m_solo.clear();
    m_loopPlayer.setLoop(m_loop);
    m_barRuler->setLoop(m_loop, true);
    if (m_editor != nullptr) m_editor->setLoop(m_loop);  // seine Basis gibt es nicht mehr: er schliesst sich
    if (m_instrumentEditor != nullptr) m_instrumentEditor->setLoop(m_loop);
    if (m_waveEditor != nullptr) m_waveEditor->setLoop(m_loop);
    determineFreeze();
    showFile();
    showClip();
    showStatus();
}

bool LoopPanel::load(const QString& filePath)
{
    Loop loop;
    QStringList report;
    if (!loadLoop(filePath, loop, &report)) return false;
    finishPreview();
    m_loop = loop;
    m_saved = loop;
    m_file = filePath;
    m_midiFile.clear();
    m_loaded = true;
    ++m_loadCount;
    m_loadReport = report;
    m_solo.clear();
    m_loopPlayer.setLoop(m_loop);
    m_barRuler->setLoop(m_loop, true);
    if (m_editor != nullptr) m_editor->setLoop(m_loop);  // gibt es seine Basis hier nicht, schliesst er sich
    if (m_instrumentEditor != nullptr) m_instrumentEditor->setLoop(m_loop);
    if (m_waveEditor != nullptr) m_waveEditor->setLoop(m_loop);
    // H1 a: die Toene schon jetzt im Hintergrund rechnen — Play findet sie dann im Speicher
    if (IAudioEngine* engine = services().tryResolve<IAudioEngine>()) m_loopPlayer.preload(*engine);
    QSettings().setValue(QLatin1String(kLastFile), filePath);
    rememberOpenedLoop(filePath);  // fuer „Used by" im Fenster Kits
    setStartPosition(0);         // ein anderer Loop beginnt wieder vorn
    determineFreeze();            // Stufe 30g: fehlt eine Wellenform, wird sie gerechnet (F5 a)
    showFile();
    showClip();
    showStatus();
    return true;
}

bool LoopPanel::openFile(const QString& filePath)
{
    if (!mayReplace(tr("Load Loop"))) return false;
    const bool loaded = load(filePath);
    if (!loaded)
    {
        // was geladen war, bleibt; die Meldung steht, bis wieder etwas geladen wird
        m_loadReport = {tr("Not a loop file: %1").arg(QDir::toNativeSeparators(filePath))};
        showStatus();
    }
    else
        QSettings().setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
    // das Dock, in dem das Panel sitzt (auch unter einer Rollflaeche): nach vorn
    for (QWidget* w = this; w != nullptr; w = w->parentWidget())
        if (auto* dock = qobject_cast<ads::CDockWidget*>(w))
        {
            dock->toggleView(true);
            dock->raise();
            break;
        }
    return loaded;
}

bool LoopPanel::save(const QString& filePath)
{
    if (!m_loaded || filePath.isEmpty()) return false;
    // F2 a: eingefrorene Clips gelten mit dem Stand, der jetzt gespeichert wird — ihre Marken
    // bekommen den jetzigen Abdruck, was fehlt, rechnet danach im Hintergrund
    Loop saved = m_loop;
    const std::vector<ClipPlace> toCompute = refreshFrozenMarkers(saved, freezeRate(), instrumentInfo());
    if (!saveLoop(saved, filePath)) return false;
    if (!(saved == m_loop))
    {
        m_loop = saved;
        m_barRuler->showEdited(m_loop);
    }
    startFreeze(toCompute);
    determineFreeze();
    m_file = filePath;
    m_midiFile.clear();  // ME5 a: nach dem ersten Speichern gilt die Datei
    m_saved = m_loop;
    QSettings().setValue(QLatin1String(kLastFile), filePath);
    rememberOpenedLoop(filePath);
    showFile();
    return true;
}

void LoopPanel::edit(const Loop& fresh, const QString& was)
{
    if (!m_loaded) return;
    if (auto* bus = services().tryResolve<ICommandBus>())
        (void)bus->execute(std::make_unique<LoopCommand>(*this, fresh, was));
    else
        setLoop(fresh);
}

void LoopPanel::setLoop(const Loop& loop)
{
    finishPreview();  // sonst spielte statt des angespielten Tons ploetzlich der Loop
    m_loop = loop;
    m_loopPlayer.setLoop(playVersion());  // spielt er, gilt die Fassung ab dem naechsten Block
    m_peak = 0.0f;                      // die Spitze der Fassung davor sagt nichts mehr
    m_barRuler->showEdited(m_loop);
    if (m_editor != nullptr) m_editor->setLoop(m_loop);
    if (m_instrumentEditor != nullptr) m_instrumentEditor->setLoop(m_loop);
    if (m_waveEditor != nullptr) m_waveEditor->setLoop(m_loop);
    determineFreeze();  // Stufe 30g: veraendert, oder (nach Undo) wieder eingefroren
    showFile();
    showClip();
    showStatus();
}

Loop LoopPanel::playVersion()
{
    const Pattern* solo = m_solo.isEmpty() ? nullptr : m_loop.findPattern(m_solo);
    if (solo == nullptr)
    {
        m_solo.clear();  // das Muster gibt es nicht mehr: wieder der ganze Loop
        return m_loop;
    }
    // E1 a (S124): mit den Effekten des Bezugsclips — der markierte, sonst der erste der Basis
    return soloVersion(m_loop, m_solo, markedClip());
}

bool LoopPanel::play()
{
    if (!m_loaded) return false;
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    IAudioPlayer* player = services().tryResolve<IAudioPlayer>();
    if (engine == nullptr || player == nullptr) return false;
    m_preview = 0;  // ein angespielter Ton weicht: sein Zeitgeber haelt nichts mehr an
    m_solo.clear();
    m_loopPlayer.setLoop(m_loop);
    m_peak = 0.0f;
    const bool isPlaying = m_loopPlayer.start(*engine, *player);
    if (isPlaying && m_startStep > 0) (void)m_loopPlayer.jumpTo(m_startStep);  // B4: dort beginnen
    showStatus();
    return isPlaying;
}

void LoopPanel::setStartPosition(int step)
{
    m_startStep = std::max(0, step);
    m_barRuler->setStartMarker(m_startStep);
    // spielt der ganze Loop, springt er; ein Muster allein gehoert seinem Editor
    if (m_loopPlayer.isPlaying() && m_solo.isEmpty() && m_preview == 0) (void)m_loopPlayer.jumpTo(m_startStep);
}

bool LoopPanel::playPattern(const QString& pattern)
{
    if (!m_loaded || m_loop.findPattern(pattern) == nullptr) return false;
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    IAudioPlayer* player = services().tryResolve<IAudioPlayer>();
    if (engine == nullptr || player == nullptr) return false;
    m_preview = 0;
    m_solo = pattern;
    m_loopPlayer.setLoop(playVersion());
    m_peak = 0.0f;
    const bool isPlaying = m_loopPlayer.start(*engine, *player);
    if (!isPlaying)
    {
        m_solo.clear();
        m_loopPlayer.setLoop(m_loop);
    }
    showStatus();
    return isPlaying;
}

void LoopPanel::stop()
{
    m_loopPlayer.stop(true);
    if (!m_solo.isEmpty() || m_preview != 0)
    {
        m_solo.clear();
        m_preview = 0;
        m_loopPlayer.setLoop(m_loop);
    }
    showStatus();
}

DrumEditor* LoopPanel::editor() const
{
    return m_editor;
}

InstrumentEditor* LoopPanel::instrumentEditor() const
{
    return m_instrumentEditor;
}

WaveEditor* LoopPanel::waveEditor() const
{
    return m_waveEditor;
}

// --- Stufe 15k-1: Aufnahme in einen Wave-Clip (SK15k-1 a) --------------------------------

RecordingWindow* LoopPanel::waveRecording() const
{
    return m_waveRecording;
}

bool LoopPanel::recordWaveClip(int channel, int bar, const QString& pattern, bool showWindow)
{
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    if (!m_loaded || engine == nullptr) return false;
    if (m_waveRecording == nullptr)
    {
        m_waveRecording = new RecordingWindow(this);
        connect(m_waveRecording, &RecordingWindow::waveTakeKept, this, &LoopPanel::applyTake);
    }
    m_recordingChannel = channel;
    m_recordingPattern = pattern;
    RecordingWindow::WaveRecording job;
    job.loop = m_loop;
    job.plan.startBar = std::max(0, bar);
    if (const Pattern* basis = pattern.isEmpty() ? nullptr : m_loop.findPattern(pattern))
    {
        // Record... im Wave editor: ab dem ersten Clip des Musters, so lang wie das Muster
        if (const std::optional<ClipPlace> reference = referenceClip(m_loop, pattern, markedClip())) job.plan.startBar = reference->startBar;
        job.plan.bars = basis->bars;
    }
    const std::vector<AudioDeviceInfo> outputs = engine->getDevices();
    const int now = engine->getCurrentDevice();
    for (const AudioDeviceInfo& a : outputs)
        if (a.id == now) job.output = a.name;
    job.rate = engine->getSampleRate();
    job.play = [this](const Loop& version, int playbackBar) { return playRecording(version, playbackBar); };
    job.ready = [this] { return m_loopPlayer.isPlaying() && !m_loopPlayer.isWaiting(); };
    job.stop = [this] { holdRecording(); };
    job.clock = [this] { return m_loopPlayer.clock(); };
    m_waveRecording->setEngine(engine);
    m_waveRecording->beginWaveClip(std::move(job));
    if (showWindow)
    {
        m_waveRecording->show();
        m_waveRecording->raise();
        m_waveRecording->activateWindow();
    }
    return true;
}

bool LoopPanel::playRecording(const Loop& version, int playbackBar)
{
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    IAudioPlayer* player = services().tryResolve<IAudioPlayer>();
    if (engine == nullptr || player == nullptr) return false;
    finishPreview();
    m_solo.clear();
    // die Fassung zum Aufnehmen: mit Einzaehlen und Klick, ab dem Einzaehltakt (wartet der Spieler
    // auf seine Klaenge, beginnt er dort)
    m_loopPlayer.setLoop(version);
    m_peak = 0.0f;
    if (!m_loopPlayer.start(*engine, *player))
    {
        m_loopPlayer.setLoop(m_loop);
        return false;
    }
    (void)m_loopPlayer.jumpTo(static_cast<double>(playbackBar) * version.stepsPerBar());
    showStatus();
    return true;
}

void LoopPanel::holdRecording()
{
    m_loopPlayer.stop(true);
    m_loopPlayer.setLoop(playVersion());
    showStatus();
}

void LoopPanel::applyTake(const QString& soundRef, int startBar, int bars)
{
    Loop fresh = m_loop;
    if (!m_recordingPattern.isEmpty())
    {
        // Record... im Wave editor: der Take ist die neue Datei des Musters, von seinem Anfang an
        Pattern* target = patternIn(fresh, m_recordingPattern);
        if (target == nullptr) return;
        target->wave.file = soundRef;
        target->wave.start = 0.0;
        target->wave.end = 0.0;
        target->wave.offset = 0.0;
        target->wave.referenceBpm = fresh.bpm;
        fresh.sanitize();
        edit(fresh, tr("Record into wave pattern"));
        return;
    }
    const std::optional<ClipPlace> place =
        newWaveClip(fresh, m_recordingChannel, startBar, soundRef, sampleTitle(soundRef), fresh.secondsOfBars(startBar, bars));
    if (!place) return;
    edit(fresh, tr("Record wave clip"));
    m_barRuler->select(place->channel, findClip(m_loop, *place));
}

ClipEffectWindow* LoopPanel::effectWindow() const
{
    return m_effects;
}

bool LoopPanel::openExport(std::optional<ClipPlace> clip)
{
    if (!m_loaded) return false;
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    ExportRequest templateValue;
    templateValue.art = clip ? ExportArt::Clip : ExportArt::Loop;
    templateValue.loop = m_loop;
    templateValue.loop.sanitize();
    if (clip) templateValue.clip = *clip;
    templateValue.rate = engine != nullptr && engine->getSampleRate() > 0 ? engine->getSampleRate() : 44100;
    const QString name = !m_file.isEmpty()          ? QFileInfo(m_file).completeBaseName()
                         : !m_loop.tags.title.isEmpty() ? m_loop.tags.title
                                                        : tr("untitled");
    QString text = name;
    if (clip)
    {
        const int nr = findClip(templateValue.loop, *clip);
        if (nr < 0) return false;
        const Channel& channel = templateValue.loop.channels[static_cast<std::size_t>(clip->channel)];
        const LoopClip& c = channel.clips[static_cast<std::size_t>(nr)];
        text = tr("%1 · %2, bars %3–%4").arg(channel.name, c.pattern).arg(c.startBar + 1).arg(c.startBar + templateValue.loop.clipBars(c));
    }
    // dekodiert wird ueber die Engine (TV3 a); ohne Engine bleiben Samples still
    Decoder decoder = [engine](const QString& file, int rate, double maxSeconds) {
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    };
    ExportWindow window(std::move(templateValue), name, text, std::move(decoder), this);
    (void)lumi::ui::fuehreDialogAus(window);
    return true;
}

QString LoopPanel::suggestedName() const
{
    if (!m_file.isEmpty()) return QFileInfo(m_file).completeBaseName();
    if (!m_loop.tags.title.isEmpty()) return m_loop.tags.title;
    if (!m_midiFile.isEmpty()) return QFileInfo(m_midiFile).completeBaseName();
    return tr("untitled");
}

bool LoopPanel::exportMidi(std::optional<int> channel)
{
    if (!m_loaded) return false;
    if (channel && (*channel < 0 || *channel >= static_cast<int>(m_loop.channels.size()))) return false;
    const QString title = channel ? tr("Export track as MIDI") : tr("Export MIDI");
    const auto notify = [this, &title](QMessageBox::Icon art, const QString& text) {
        QMessageBox box(art, title, text, QMessageBox::Ok, this);
        lumi::ui::fuehreDialogAus(box);
    };
    Loop loop = m_loop;
    loop.sanitize();
    // ME5 a: der Name des Loops (fuer einen Kanal mit dessen Namen), als Titel in Spur 0, wenn die Tags keinen tragen
    const QString name = suggestedName();
    const midi::MidiExport result = midi::alsMidi(loop, name, channel);
    if (result.file.voices.empty())
    {
        notify(QMessageBox::Information, channel ? tr("This channel has no notes to write.") : tr("The loop has no notes to write."));
        return false;
    }
    QSettings settings;
    QString folder = settings.value(QLatin1String(kLastMidiExportFolder)).toString();
    if (folder.isEmpty()) folder = settings.value(QLatin1String(kLastMidiFolder)).toString();
    const QString file =
        toFileName(channel ? QStringLiteral("%1 - %2").arg(name, m_loop.channels[static_cast<std::size_t>(*channel)].name) : name);
    QString filePath = BarRuler::askForFilePath(this, true, title, QDir(folder).filePath(file + QStringLiteral(".mid")),
                                             tr("MIDI file (*.mid)"));
    if (filePath.isEmpty()) return false;
    if (QFileInfo(filePath).suffix().isEmpty()) filePath += QStringLiteral(".mid");
    settings.setValue(QLatin1String(kLastMidiExportFolder), QFileInfo(filePath).absolutePath());
    const std::string bytes = midi::writeMidi(result.file);
    QFile target(filePath);
    if (!target.open(QIODevice::WriteOnly) || target.write(bytes.data(), static_cast<qint64>(bytes.size())) != static_cast<qint64>(bytes.size()))
    {
        notify(QMessageBox::Warning, tr("Could not write %1").arg(QDir::toNativeSeparators(filePath)));
        return false;
    }
    target.close();
    // ME3 a: was MIDI nicht traegt, steht danach da
    if (const QStringList texts = midi::exportTexts(result.messages); !texts.isEmpty())
        notify(QMessageBox::Information, tr("Written to %1. Not in the file:\n• %2")
                                            .arg(QFileInfo(filePath).fileName(), texts.join(QStringLiteral("\n• "))));
    return true;
}

bool LoopPanel::openEffects(bool showWindow)
{
    if (!m_loaded) return false;
    if (m_effects == nullptr)
    {
        m_effects = new ClipEffectWindow(this);
        connect(m_effects, &ClipEffectWindow::edited, this, &LoopPanel::edit);
    }
    m_effects->showState(m_barRuler->loop(), m_barRuler->marked());
    if (showWindow)
    {
        m_effects->show();
        m_effects->raise();
        m_effects->activateWindow();
    }
    showStatus();
    return true;
}

bool LoopPanel::playTone(const QString& pattern, int height)
{
    const Pattern* basis = m_loaded ? m_loop.findPattern(pattern) : nullptr;
    if (basis == nullptr || basis->art != PatternKind::Instrument) return false;
    // mit Lautstaerke und Panorama des Musters
    return playPreview(*basis, height);
}

bool LoopPanel::playInstrumentTone(const QString& soundRef, int height, int soundingMs)
{
    if (!m_loaded || soundRef.isEmpty()) return false;
    Pattern tone;
    tone.art = PatternKind::Instrument;
    tone.instrument = soundRef;
    return playPreview(tone, height, soundingMs);
}

bool LoopPanel::playInstrumentNotes(const QString& soundRef, const Pattern& notes, int soundingMs)
{
    if (!m_loaded || soundRef.isEmpty() || notes.notes.empty()) return false;
    Pattern tone = notes;
    tone.art = PatternKind::Instrument;
    tone.instrument = soundRef;
    return playPreviewNotes(tone, soundingMs);
}

bool LoopPanel::previewChord(const QString& soundRef, const Pattern& notes)
{
    if (!m_loaded || soundRef.isEmpty() || notes.notes.empty()) return false;
    Pattern tone = notes;
    tone.art = PatternKind::Instrument;
    tone.instrument = soundRef;
    tone.muted = false;
    int end = 0;  // in Schritten: wo die letzte Note aufhoert
    for (const Note& note : tone.notes)
    {
        if (note.height < kPitchMin || note.height > kPitchMax || note.step < 0) return false;
        end = std::max(end, note.step + std::max(1, note.length));
    }
    const double stepMs = 60000.0 / m_loop.bpm / std::max(1, m_loop.stepsPerBeat);
    const int durationMs = static_cast<int>(std::lround(end * stepMs)) + 600;
    const double barMs = 60000.0 / m_loop.bpm * m_loop.beatsPerBar;
    tone.bars = std::clamp(static_cast<int>(std::ceil(durationMs / barMs)) + 1, kBarsMin, kBarsMax);
    return playAlone(tone, durationMs);
}

bool LoopPanel::playCreatorNotes(const QString& soundRef, const Pattern& notes, int soundingMs)
{
    const bool sequence = std::any_of(notes.notes.begin(), notes.notes.end(),
                                   [&](const Note& n) { return n.step != notes.notes.front().step; });
    return sequence ? previewChord(soundRef, notes) : playInstrumentNotes(soundRef, notes, soundingMs);
}

bool LoopPanel::playPreview(const Pattern& templateValue, int height, int soundingMs)
{
    if (height < kPitchMin || height > kPitchMax) return false;
    Pattern tone = templateValue;
    tone.notes = {{0, 1, height, 1.0}};
    tone.strokes.clear();  // die Abweichungen der Akkorde des Musters gelten fuer diesen einen Ton nicht
    return playPreviewNotes(tone, soundingMs);
}

bool LoopPanel::playPreviewNotes(const Pattern& templateValue, int soundingMs)
{
    // die Noten des Musters, jede an Schritt 0 und einen Schlag lang (ein Akkord bleibt einer)
    Pattern tone = templateValue;
    tone.muted = false;
    for (Note& note : tone.notes)
    {
        if (note.height < kPitchMin || note.height > kPitchMax) return false;
        note.step = 0;
        note.length = m_loop.stepsPerBeat;
    }
    for (Stroke& stroke : tone.strokes) stroke.step = 0;
    if (tone.notes.empty()) return false;
    // der Ton und sein Ausklang — oder so lang, wie „Repeat note" ihn klingen laesst
    const int durationMs = soundingMs > 0 ? soundingMs : m_loop.noteMs(tone.notes.front()) + 600;
    // so viele Takte, dass das Muster nicht von vorn beginnt, bevor die Zeit um ist
    const double barMs = 60000.0 / m_loop.bpm * m_loop.beatsPerBar;
    tone.bars = std::clamp(static_cast<int>(std::ceil(durationMs / barMs)) + 1, kBarsMin, kBarsMax);
    return playAlone(tone, durationMs);
}

bool LoopPanel::playTrack(const QString& pattern, int lane)
{
    const Pattern* basis = m_loaded ? m_loop.findPattern(pattern) : nullptr;
    if (basis == nullptr || basis->art != PatternKind::Drumkit || lane < 0 || lane >= static_cast<int>(basis->lanes.size()))
        return false;
    return playStrikes({basis->lanes[static_cast<std::size_t>(lane)]});
}

bool LoopPanel::playStrikes(const std::vector<Track>& tracks)
{
    if (!m_loaded) return false;
    std::vector<Track> play;
    for (const Track& lane : tracks)
        if (!lane.isPlaying().isEmpty()) play.push_back(lane);
    if (play.empty()) return false;
    for (Track& lane : play) lane.muted = false;
    // ein Instrument klingt Length lang und klingt dann aus; ein Klang ist so lang wie seine Datei —
    // angespielt werden davon hoechstens zwei Sekunden; der letzte Schlag kommt nach den anderen
    const double beatMs = 60000.0 / m_loop.bpm;
    const Track& last = play.back();
    const int durationMs = static_cast<int>(std::ceil(beatMs * static_cast<double>(play.size() - 1))) +
                        (last.instrument.isEmpty() ? 2000 : last.durationMs) + 600;
    // ein Muster mit diesen Spuren, je Spur ein Schlag, einen Schlag nach dem anderen — so lang,
    // dass es nicht von vorn beginnt, bevor der letzte verklungen ist
    const double barMs = beatMs * m_loop.beatsPerBar;
    Pattern strike;
    strike.art = PatternKind::Drumkit;
    strike.bars = std::clamp(static_cast<int>(std::ceil(durationMs / barMs)) + 1, kBarsMin, kBarsMax);
    const int steps = strike.bars * m_loop.stepsPerBar();
    // mehr Schlaege, als das laengste Muster fasst, faellt weg
    while (static_cast<int>(play.size() - 1) * m_loop.stepsPerBeat >= steps) play.pop_back();
    strike.lanes = play;
    strike.rows.assign(play.size(), std::vector<double>(static_cast<std::size_t>(steps), 0.0));
    for (std::size_t s = 0; s < play.size(); ++s)
        strike.rows[s][s * static_cast<std::size_t>(m_loop.stepsPerBeat)] = 1.0;
    return playAlone(strike, durationMs);
}

bool LoopPanel::playAlone(const Pattern& pattern, int durationMs)
{
    Pattern tone = pattern;
    tone.name = QStringLiteral("Preview");
    Loop alone = m_loop;
    alone.tempo.clear();  // SPT-3: Anspielen im Tempo des BPM-Felds — die Dauern oben rechnen damit
    alone.pattern = {tone};
    alone.channels = {Channel{QStringLiteral("Preview"), true, {LoopClip{tone.name, 0, 1}}}};
    return playAlone(alone, 0, durationMs);
}

bool LoopPanel::playAlone(const Loop& alone, int startStep, int durationMs)
{
    // spielt der Loop oder ein Muster, hoert man es schon — das Anspielen wuerde es unterbrechen
    if (m_loopPlayer.isPlaying() && m_preview == 0) return false;
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    IAudioPlayer* player = services().tryResolve<IAudioPlayer>();
    if (engine == nullptr || player == nullptr) return false;
    m_solo.clear();
    m_loopPlayer.setLoop(alone);
    m_peak = 0.0f;
    if (!m_loopPlayer.start(*engine, *player))
    {
        m_preview = 0;
        m_loopPlayer.setLoop(m_loop);
        showStatus();
        return false;
    }
    if (startStep > 0) (void)m_loopPlayer.jumpTo(startStep);
    const int number = ++m_previewNumber;
    m_preview = number;
    // wird sein Klang noch gerechnet (TV6 a), laeuft die Zeit erst, wenn er da ist
    m_previewDurationMs = 0;
    if (m_loopPlayer.isWaiting())
        m_previewDurationMs = std::max(1, durationMs);
    else
        finishPreviewAfter(durationMs);
    showStatus();
    return true;
}

void LoopPanel::finishPreviewAfter(int durationMs)
{
    // nach dem Ton und seinem Ausklang haelt der Spieler wieder — ausser ein neuerer Ton laeuft
    const int number = m_preview;
    QTimer::singleShot(durationMs, this, [this, number] {
        if (m_preview == number) finishPreview();
    });
}

void LoopPanel::finishPreview()
{
    if (m_preview == 0) return;
    m_preview = 0;
    m_loopPlayer.stop(true);
    m_loopPlayer.setLoop(m_loop);
    showStatus();
}

bool LoopPanel::openEditor(const QString& pattern, bool showWindow)
{
    const Pattern* basis = m_loaded ? m_loop.findPattern(pattern) : nullptr;
    if (basis == nullptr) return false;
    // Stufe 15e: ein Wave-Muster oeffnet den Wave editor (15d)
    if (basis->art == PatternKind::Wave)
    {
        if (m_waveEditor == nullptr)
        {
            m_waveEditor = new WaveEditor(this);
            connect(m_waveEditor, &WaveEditor::edited, this, &LoopPanel::edit);
            connect(m_waveEditor, &WaveEditor::playRequested, this, [this](bool play) {
                if (play && m_waveEditor != nullptr)
                    (void)playPattern(m_waveEditor->pattern());
                else
                    stop();
            });
            connect(m_waveEditor, &WaveEditor::playheadSelected, this, [this](int step) {
                if (m_waveEditor != nullptr && m_loopPlayer.isPlaying() && m_solo == m_waveEditor->pattern())
                    (void)m_loopPlayer.jumpTo(step);
            });
            // Edit sample... hat die Datei neu geschrieben: der Klang wird neu geladen
            connect(m_waveEditor, &WaveEditor::soundsChanged, this, [this] {
                if (m_preview == 0) m_loopPlayer.setLoop(playVersion());
                m_barRuler->update();
                reportStatus();
            });
            m_waveEditor->setEngineProvider([this] { return services().tryResolve<IAudioEngine>(); });
            // Stufe 15k-1: Record... — in dieses Muster aufnehmen
            connect(m_waveEditor, &WaveEditor::recordingRequested, this, [this] {
                if (m_waveEditor != nullptr) (void)recordWaveClip(-1, 0, m_waveEditor->pattern());
            });
            m_waveEditor->setDecoder([this](const QString& file, int rate, double maxSeconds) {
                IAudioEngine* engine = services().tryResolve<IAudioEngine>();
                return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
            });
        }
        m_waveEditor->setMarkedClip(markedClip());
        if (!m_waveEditor->showState(m_loop, pattern)) return false;
        if (showWindow)
        {
            m_waveEditor->show();
            m_waveEditor->raise();
            m_waveEditor->activateWindow();
        }
        showStatus();
        return true;
    }
    // die Art der Basis bestimmt den Editor (Stufe 9b): je Art ein Fenster
    if (basis->art == PatternKind::Instrument)
    {
        if (m_instrumentEditor == nullptr)
        {
            m_instrumentEditor = new InstrumentEditor(this);
            connect(m_instrumentEditor, &InstrumentEditor::edited, this, &LoopPanel::edit);
            connect(m_instrumentEditor, &InstrumentEditor::playRequested, this, [this](bool play) {
                if (play && m_instrumentEditor != nullptr)
                {
                    // B4 b: Play pattern beginnt an der Abspielstelle des Editors
                    if (playPattern(m_instrumentEditor->pattern()))
                        (void)m_loopPlayer.jumpTo(m_instrumentEditor->grid()->playhead());
                }
                else
                    stop();
            });
            connect(m_instrumentEditor, &InstrumentEditor::playheadSelected, this, [this](int step) {
                if (m_instrumentEditor != nullptr && m_loopPlayer.isPlaying() && m_solo == m_instrumentEditor->pattern())
                    (void)m_loopPlayer.jumpTo(step);
            });
            connect(m_instrumentEditor, &InstrumentEditor::toneRequested, this, [this](int height) {
                if (m_instrumentEditor != nullptr) (void)playTone(m_instrumentEditor->pattern(), height);
            });
            // der Instrument-Creator (Stufe 10b): er spielt sein Instrument an, auch ungespeichert
            connect(m_instrumentEditor, &InstrumentEditor::instrumentToneRequested, this,
                    [this](const QString& soundRef, int height) { (void)playInstrumentTone(soundRef, height); });
            // der Creator mit den Noten nach Play as (Stufe 24d); mit „Repeat note" bis zum naechsten
            connect(m_instrumentEditor, &InstrumentEditor::instrumentPreviewRequested, this,
                    [this](const QString& soundRef, const Pattern& notes, int soundingMs) {
                        (void)playCreatorNotes(soundRef, notes, soundingMs);
                    });
            // das Fenster Chords spielt ein Griffbild an (Stufe 26e-2)
            connect(m_instrumentEditor, &InstrumentEditor::chordPreviewRequested, this,
                    [this](const QString& soundRef, const Pattern& notes) { (void)previewChord(soundRef, notes); });
            // eine Instrument-Datei ist neu geschrieben: wer sie spielt, rechnet ihre Toene neu
            connect(m_instrumentEditor, &InstrumentEditor::instrumentSaved, this, [this] {
                if (m_preview == 0) m_loopPlayer.setLoop(playVersion());
                reportStatus();  // auch ein Clip im Composer, der diesen Loop spielt
            });
            // der Creator zeigt die Aufnahme einer Sample-Schicht (Stufe 11a): hier wird sie dekodiert
            connect(m_instrumentEditor, &InstrumentEditor::sampleRequested, this, [this](const QString& soundRef) {
                IAudioEngine* engine = services().tryResolve<IAudioEngine>();
                const QString file = sampleFile(soundRef);
                if (engine != nullptr && !file.isEmpty())
                    rememberSampleData(soundRef, kSampleRate, engine->decodeStereo(file, kSampleRate, kSoundMaxSeconds));
            });
            // „Record..." im Creator (Stufe 11b): die Engine, wie sie beim Oeffnen des Fensters ist
            m_instrumentEditor->setEngineProvider([this] { return services().tryResolve<IAudioEngine>(); });
            // Ctrl+Z / Ctrl+Y im Fenster „Instruments" (Z1 a, S115): derselbe Undo wie Edit → Undo
            connect(m_instrumentEditor, &InstrumentEditor::undoRequested, this, [this](bool repeat) {
                if (auto* bus = services().tryResolve<ICommandBus>())
                    (void)(repeat ? bus->redo() : bus->undo());
            });
        }
        m_instrumentEditor->setMarkedClip(markedClip());
        if (!m_instrumentEditor->showState(m_loop, pattern)) return false;
        if (showWindow)
        {
            m_instrumentEditor->show();
            m_instrumentEditor->raise();
            m_instrumentEditor->activateWindow();
        }
        showStatus();
        return true;
    }
    if (m_editor == nullptr)
    {
        m_editor = new DrumEditor(this);
        m_editor->setKitSounds(kitSounds());
        connect(m_editor, &DrumEditor::edited, this, &LoopPanel::edit);
        connect(m_editor, &DrumEditor::playRequested, this, [this](bool play) {
            if (play && m_editor != nullptr)
            {
                // B4 b: Play pattern beginnt an der Abspielstelle des Editors
                if (playPattern(m_editor->pattern())) (void)m_loopPlayer.jumpTo(m_editor->grid()->playhead());
            }
            else
                stop();
        });
        // B4 b: ein Klick in die Taktzeile — spielt das Muster allein, springt es
        connect(m_editor, &DrumEditor::playheadSelected, this, [this](int step) {
            if (m_editor != nullptr && m_loopPlayer.isPlaying() && m_solo == m_editor->pattern()) (void)m_loopPlayer.jumpTo(step);
        });
        // der Klang einer Spur (Stufe 11c, Schritt 2): Play im Feld hinter „…", das Fenster
        // Instruments, der Creator und „Record sample" — dieselben Wege wie beim Instrument-Editor
        connect(m_editor, &DrumEditor::trackToneRequested, this,
                [this](const QString& basisName, int lane) { (void)playTrack(basisName, lane); });
        // ▶ und Play all im Fenster Kits (Stufe 21c)
        connect(m_editor, &DrumEditor::kitAuditionRequested, this,
                [this](const std::vector<Track>& tracks) { (void)playStrikes(tracks); });
        connect(m_editor, &DrumEditor::instrumentToneRequested, this,
                [this](const QString& soundRef, int height) { (void)playInstrumentTone(soundRef, height); });
        connect(m_editor, &DrumEditor::instrumentPreviewRequested, this,
                [this](const QString& soundRef, const Pattern& notes, int soundingMs) {
                    (void)playCreatorNotes(soundRef, notes, soundingMs);
                });
        connect(m_editor, &DrumEditor::soundsChanged, this, [this] {
            if (m_preview == 0) m_loopPlayer.setLoop(playVersion());
            reportStatus();
        });
        connect(m_editor, &DrumEditor::sampleRequested, this, [this](const QString& soundRef) {
            IAudioEngine* engine = services().tryResolve<IAudioEngine>();
            const QString file = sampleFile(soundRef);
            if (engine != nullptr && !file.isEmpty())
                rememberSampleData(soundRef, kSampleRate, engine->decodeStereo(file, kSampleRate, kSoundMaxSeconds));
        });
        m_editor->setEngineProvider([this] { return services().tryResolve<IAudioEngine>(); });
        connect(m_editor, &DrumEditor::undoRequested, this, [this](bool repeat) {
            if (auto* bus = services().tryResolve<ICommandBus>()) (void)(repeat ? bus->redo() : bus->undo());
        });
    }
    m_editor->setMarkedClip(markedClip());
    if (!m_editor->showPattern(m_loop, pattern)) return false;
    if (showWindow)
    {
        m_editor->show();
        m_editor->raise();
        m_editor->activateWindow();
    }
    showStatus();
    return true;
}

void LoopPanel::reportSong()
{
    IEventBus* bus = eventBus();
    // ein Loop ohne Datei (noch nie gespeichert) meldet sich nicht: ein Song ohne
    // Datei heisst fuer Player-Panel und Tag View „kein Titel“
    const bool reports =
        m_loaded && !m_file.isEmpty() && m_loopPlayer.isPlaying() && m_solo.isEmpty() && m_preview == 0;
    if (reports)
    {
        const IAudioEngine* engine = services().tryResolve<IAudioEngine>();
        const TrackInfo song = loopAlsSong(m_loop, m_file, engine != nullptr ? engine->getSampleRate() : 0);
        // ein neuer Song: zum ersten Mal, oder Tags, Datei oder Laenge haben sich geaendert
        const bool fresh = !m_reportsSong || song.filePath != m_reported.filePath || song.title != m_reported.title ||
                         song.artist != m_reported.artist || song.album != m_reported.album ||
                         song.lyricsPlain != m_reported.lyricsPlain || song.durationMs != m_reported.durationMs;
        if (fresh)
        {
            const bool wasAlready = m_reportsSong;
            m_reportsSong = true;
            m_reported = song;
            reportRunningLoop(&m_reported);
            if (bus != nullptr)
            {
                TrackChangedEvent event;
                event.track = song;
                bus->publish(event);
                if (!wasAlready)
                {
                    PlaybackStateEvent state;
                    state.state = PlaybackState::Playing;
                    state.previousState = PlaybackState::Paused;
                    bus->publish(state);
                }
            }
            MultiEffectVisualizer::notifyPlayState(true);
            m_reportedPosition = -1;
        }
        // die Stelle im Durchlauf: an den Renderer in jedem Takt, an den Bus etwa
        // zehnmal je Sekunde und nach einem Sprung — wie der Composer
        const double msPerStep =
            m_loop.passSteps() > 0 ? m_loop.passMs() / m_loop.passSteps() : 0.0;
        const int position = static_cast<int>(std::lround(m_loopPlayer.positionSteps() * msPerStep));
        MultiEffectVisualizer::notifyPlayPosition(position);
        ++m_positionTicks;
        if (bus != nullptr && (m_reportedPosition < 0 || m_positionTicks >= 3 || std::abs(position - m_reportedPosition) > 500))
        {
            m_positionTicks = 0;
            m_reportedPosition = position;
            PlaybackPositionEvent place;
            place.positionMs = position;
            place.durationMs = song.durationMs;
            place.progress = song.durationMs > 0 ? static_cast<float>(position) / static_cast<float>(song.durationMs) : 0.0f;
            bus->publish(place);
        }
        return;
    }
    if (!m_reportsSong) return;
    m_reportsSong = false;
    reportRunningLoop(nullptr);
    // hat der Composer den Ton uebernommen, meldet er seinen Song selbst
    if (composerLeadsAudio()) return;
    // sonst gilt wieder der Song des Players — wie nach dem Composer (Sitzung::gibTonFrei)
    IAudioPlayer* player = services().tryResolve<IAudioPlayer>();
    const bool isPlaying = player != nullptr && player->isPlaying();
    if (bus != nullptr)
    {
        if (player != nullptr && player->hasTrack())
        {
            TrackChangedEvent event;
            event.track = player->currentTrack();
            event.playlistIndex = player->playlistIndex();
            bus->publish(event);
            PlaybackPositionEvent place;
            place.positionMs = player->positionMs();
            place.durationMs = player->durationMs();
            place.progress = player->positionFraction();
            bus->publish(place);
        }
        else
            bus->publish(TrackChangedEvent{});  // kein Titel: das Player-Panel ruht
        PlaybackStateEvent state;
        state.state = isPlaying ? PlaybackState::Playing : PlaybackState::Paused;
        state.previousState = PlaybackState::Playing;
        bus->publish(state);
    }
    if (player != nullptr && player->hasTrack()) MultiEffectVisualizer::notifyPlayPosition(player->positionMs());
    MultiEffectVisualizer::notifyPlayState(isPlaying);
}

void LoopPanel::onTick()
{
    m_loopPlayer.bar();
    // ein angespielter Ton, dessen Klang gerade fertig wurde: jetzt laeuft seine Zeit (TV6 a)
    if (m_preview != 0 && m_previewDurationMs > 0 && !m_loopPlayer.isWaiting())
    {
        finishPreviewAfter(m_previewDurationMs);
        m_previewDurationMs = 0;
    }
    reportSong();
    // der Composer kann den Ton uebernommen haben: dann spielt auch kein Muster mehr allein
    if (!m_loopPlayer.isPlaying() && (!m_solo.isEmpty() || m_preview != 0))
    {
        m_solo.clear();
        m_preview = 0;
        m_loopPlayer.setLoop(m_loop);
    }
    m_peak = std::max(m_peak, m_loopPlayer.takePeak());
    checkFreeze();  // Stufe 30g
    checkBounce();  // Stufe 15k-2
    // Stufe 30h: neue Toene im Speicher — neu messen; die Settings etwa jede Sekunde. FZ9 a: hoechstens etwa jede Sekunde
    // (das Messen geht alle Klaenge des Clips durch — am ganzen Faure 3000, waehrend sie gerechnet werden)
    ++m_timeTicks;
    if (toneCache().status().stored != m_placedSeen && m_timeTicks >= 30)
    {
        determineTimes();
        showFreezeMarkers();
    }
    else if (++m_hintTicks >= 30)
    {
        m_hintTicks = 0;
        showFreezeMarkers();
    }
    if (isVisible() || (m_editor != nullptr && m_editor->isVisible()) ||
        (m_instrumentEditor != nullptr && m_instrumentEditor->isVisible()) ||
        (m_waveEditor != nullptr && m_waveEditor->isVisible()) || (m_effects != nullptr && m_effects->isVisible()) ||
        m_midi != nullptr)
        showStatus();
}

void LoopPanel::showFile()
{
    m_save->setEnabled(m_loaded && (unsaved() || m_file.isEmpty()));
    m_saveAs->setEnabled(m_loaded);
    m_tags->setEnabled(m_loaded);
    m_bpm->setEnabled(m_loaded);
    m_beats->setEnabled(m_loaded);
    m_perBeat->setEnabled(m_loaded);
    m_swing->setEnabled(m_loaded);
    reportStatus();  // jede Aenderung an Loop oder Datei kommt hier vorbei
    m_fileIcon->setVisible(m_loaded && !m_fileIcon->pixmap().isNull());
    if (!m_loaded)
    {
        m_fileRow->setText(tr("No loop loaded"));
        m_fileRow->setToolTip({});
        m_info->clear();
        return;
    }
    // der Stern wie im Composer: es gibt Ungespeichertes
    m_fileRow->setText((m_file.isEmpty() ? tr("untitled") : QFileInfo(m_file).fileName()) +
                          (unsaved() ? QStringLiteral(" *") : QString()));
    m_fileRow->setToolTip(m_file.isEmpty() ? QString() : QDir::toNativeSeparators(m_file));
    {
        const QSignalBlocker rest(m_bpm);
        const QSignalBlocker a(m_beats);
        const QSignalBlocker b(m_perBeat);
        const QSignalBlocker c(m_swing);
        m_bpm->setValue(m_loop.bpm);
        m_beats->setValue(m_loop.beatsPerBar);
        m_perBeat->setValue(m_loop.stepsPerBeat);
        m_swing->setValue(m_loop.swing * 100.0);
    }
    {
        const QSignalBlocker rest(m_limiter);
        m_limiter->setChecked(m_loop.limiter);
    }
    m_info->setText(tr("%1 BPM · channels: %2 · bars: %3 · %4 s")
                        .arg(m_loop.bpm, 0, 'f', m_loop.bpm == std::floor(m_loop.bpm) ? 0 : 1)
                        .arg(m_loop.channels.size())
                        .arg(m_loop.passBars())
                        .arg(m_loop.passMs() / 1000.0, 0, 'f', 1));
}

std::optional<ClipPlace> LoopPanel::markedClip() const
{
    const int channel = m_barRuler->selectedChannel();
    const LoopClip* clip = m_barRuler->selection();
    if (channel < 0 || clip == nullptr) return std::nullopt;
    return ClipPlace{channel, clip->startBar};
}

void LoopPanel::showClip()
{
    // E1 a: der markierte Clip ist der Bezugsclip der Editoren — sie zeigen seinen Schalter,
    // und ein Muster, das allein spielt, spielt mit seinen Effekten
    if (m_editor != nullptr) m_editor->setMarkedClip(markedClip());
    if (m_instrumentEditor != nullptr) m_instrumentEditor->setMarkedClip(markedClip());
    if (m_waveEditor != nullptr) m_waveEditor->setMarkedClip(markedClip());
    if (!m_solo.isEmpty() && m_preview == 0) m_loopPlayer.setLoop(playVersion());
    // das Fenster der Effekte folgt den Marken — und jeder neuen Fassung
    if (m_effects != nullptr) m_effects->showState(m_barRuler->loop(), m_barRuler->marked());
    const LoopClip* clip = m_barRuler->selection();
    if (clip == nullptr)
    {
        // sagt auch, wie man mehrere markiert — sonst findet es niemand
        m_clipRow->setText(m_loaded ? tr("Right-click a channel to add a clip · Ctrl+click or drag a frame on "
                                            "empty space to select several clips")
                                       : QString());
        return;
    }
    if (const auto number = m_barRuler->marked().size(); number > 1)
    {
        int withEffect = 0;
        for (const ClipPlace& place : m_barRuler->marked())
        {
            const int slot = findClip(m_barRuler->loop(), place);
            if (slot >= 0 && m_barRuler->loop().channels[static_cast<std::size_t>(place.channel)]
                                  .clips[static_cast<std::size_t>(slot)]
                                  .effects.anyOn())
                ++withEffect;
        }
        m_clipRow->setText(tr("%1 clips selected · %2 with effects · drag moves them together, Del deletes, "
                                "Ctrl+D duplicates")
                                 .arg(number)
                                 .arg(withEffect));
        return;
    }
    const Loop& shown = m_barRuler->loop();
    const Pattern* basis = shown.findPattern(clip->pattern);
    const int bars = basis != nullptr ? basis->bars : 0;
    m_clipRow->setText(tr("Clip: %1 · bars %2 to %3 · %4 × %5 bars · base used by %6 clips")
                             .arg(clip->pattern)
                             .arg(clip->startBar + 1)
                             .arg(clip->startBar + shown.clipBars(*clip))
                             .arg(clip->repeats)
                             .arg(bars)
                             .arg(baseUsers(shown, clip->pattern)));
}

void LoopPanel::showStatus()
{
    // ein angespielter Ton zaehlt nicht als Spielen: Play bleibt Play, keine Marke laeuft
    const bool isPlaying = m_loopPlayer.isPlaying() && m_preview == 0;
    const bool may = m_loopPlayer.mayPlay();
    // die Stelle im Arrangement (Schritte), -1 = keine: das eigene Play — oder der
    // Composer, der diesen Loop gerade spielt (S127, Entscheide Patrik W1 a, W2 a)
    double arrangement = -1.0;
    // spielt der Composer diesen Loop mehrfach zugleich, die Stellen der leiseren Clips
    // (S130, Entscheid Patrik W8 a) — blassere Marken; der lauteste fuehrt
    std::vector<double> beside;
    if (isPlaying && m_solo.isEmpty())
        arrangement = m_loopPlayer.positionSteps();
    else if (!isPlaying && m_loaded && !m_file.isEmpty())
    {
        const std::vector<double> positions = composerLoopPositionsMs(m_file);
        if (!positions.empty()) arrangement = m_loop.stepsFromMs(positions.front());
        for (std::size_t i = 1; i < positions.size(); ++i) beside.push_back(m_loop.stepsFromMs(positions[i]));
    }
    // TV5 a: was gerechnet wird, steht an der Stelle von „Bar · Step"
    const bool isPreparing = isPlaying && m_solo.isEmpty() && m_loopPlayer.isWaiting();
    // LS1 a (S253): der Anteil nach der geschaetzten Rechenzeit, dazu die Restzeit, sobald sie zu schaetzen ist
    const bool isComputing = isPlaying && m_loopPlayer.isPreparing();
    const double share = isComputing ? m_loopPlayer.preparationShare() : 1.0;
    const std::optional<double> restS = isComputing ? m_loopPlayer.preparationRemainingS() : std::nullopt;
    const QString prepared =
        restS ? tr("%1 % · about %2 s left").arg(std::lround(100.0 * share)).arg(std::max<long>(1, std::lround(*restS)))
              : tr("%1 %").arg(std::lround(100.0 * share));
    m_toneProgress->setVisible(isComputing);
    if (isComputing) m_toneProgress->setValue(static_cast<int>(std::lround(1000.0 * share)));
    // Stufe 30g (FZ4 a D): was gerade eingefroren wird; Stufe 15k-2: was gebounct wird
    QString freezeText = freezeHint();
    if (m_bounce != nullptr)
    {
        const QString bounceText = tr("Bouncing %1 … %2 %")
                                       .arg(clipText(m_bounce->loop(), m_bounce->place()))
                                       .arg(static_cast<int>(std::lround(100.0 * m_bounce->share())));
        freezeText = freezeText.isEmpty() ? bounceText : freezeText + QStringLiteral(" · ") + bounceText;
    }
    setLabelText(m_position, [&]() -> QString {
        if (isPreparing) return tr("Preparing sounds… %1").arg(prepared);
        if (arrangement < 0.0) return freezeText;
        const int step = static_cast<int>(arrangement);
        const QString position =
            tr("Bar %1 · Step %2").arg(step / m_loop.stepsPerBar() + 1).arg(step % m_loop.stepsPerBar() + 1);
        // LS2 a: spielt er vorab, rechnet er noch; steht er an einem fehlenden Ton, wartet er still
        const QString withTones = !isComputing                  ? position
                                  : m_loopPlayer.isHalted()     ? position + tr(" · waiting for sounds %1").arg(prepared)
                                  : m_loopPlayer.isPlayingAhead() ? position + tr(" · computing sounds %1").arg(prepared)
                                                            : position + tr(" · updating sounds %1").arg(prepared);
        return freezeText.isEmpty() ? withTones : withTones + QStringLiteral(" · ") + freezeText;
    }());
    const bool accent = isPreparing || (isPlaying && m_loopPlayer.isPreparing()) || !freezeText.isEmpty();
    if (m_position->property("akzent").toBool() != accent)
    {
        m_position->setProperty("akzent", accent);
        m_position->setStyleSheet(accent ? QStringLiteral("color: palette(highlight);") : QString());
    }
    const QString button = isPlaying ? tr("Stop") : tr("Play");
    if (m_play->text() != button) m_play->setText(button);
    m_play->setEnabled(m_loaded && may);
    m_play->setToolTip(may ? tr("Play the loop from the start; the player pauses meanwhile")
                            : tr("The Composer plays the audio — start it in the Composer panel"));
    m_hint->setVisible(!may);
    m_fit->setEnabled(m_barRuler->zoomVerstellt());

    // die Abspielmarke; mit Scroll with playhead folgt ihr der Ausschnitt (W3 a), in
    // der Art, die fuer den Composer eingestellt ist
    using FollowPlayhead = lumi::ui::Achse::Mitlaufen;
    const FollowPlayhead art = !m_followPlayhead->isChecked()                  ? FollowPlayhead::Aus
                          : followPlayheadPageWise()                 ? FollowPlayhead::Seitenweise
                                                                   : FollowPlayhead::Stetig;
    // spielt ein Muster allein, laeuft die Marke im Editor — im Arrangement gibt es dafuer keine Stelle
    m_barRuler->setMitlaufen(arrangement >= 0.0 ? art : FollowPlayhead::Aus);
    m_barRuler->setPlaying(arrangement >= 0.0);
    if (arrangement >= 0.0) m_barRuler->setPositionSteps(arrangement);
    m_barRuler->setSecondaryPositionSteps(beside);
    // die Kaskade in die Editoren: allein gespielt die Stelle im Muster, sonst die
    // Stelle des Arrangements in einem Clip dieses Musters (W1 a, Zusatz Patrik) —
    // liegt das Muster dort mehrfach, die des zuletzt begonnenen Clips (W8-2 a)
    const auto inPattern = [&](const QString& pattern, bool alone) {
        if (alone) return m_loopPlayer.positionSteps();
        return arrangement >= 0.0 ? m_loop.positionInPattern(arrangement, pattern) : -1.0;
    };
    // ... und blasser die uebrigen: die frueher begonnenen Clips dieses Musters an derselben
    // Stelle (W8-2 a) und alle Clips dieses Musters an den Stellen der leiseren Composer-Clips (W8 a)
    const auto besideInPattern = [&](const QString& pattern, bool alone) {
        std::vector<double> imClip;
        if (alone) return imClip;
        if (arrangement >= 0.0)
        {
            const std::vector<double> here = m_loop.positionsInPattern(arrangement, pattern);
            if (here.size() > 1) imClip.insert(imClip.end(), here.begin() + 1, here.end());
        }
        for (const double n : beside)
        {
            const std::vector<double> there = m_loop.positionsInPattern(n, pattern);
            imClip.insert(imClip.end(), there.begin(), there.end());
        }
        return imClip;
    };
    if (m_effects != nullptr) m_effects->setPeak(isPlaying ? static_cast<double>(m_peak) : -1.0);
    if (m_editor != nullptr)
    {
        const bool alone = isPlaying && !m_solo.isEmpty() && m_solo == m_editor->pattern();
        m_editor->setPlaying(alone, m_loopPlayer.positionSteps());
        m_editor->showMarker(inPattern(m_editor->pattern(), alone), art, besideInPattern(m_editor->pattern(), alone));
        m_editor->setPeak(isPlaying ? static_cast<double>(m_peak) : -1.0);
        // warum Play pattern still ist — oder noch (TV5 a, D; Patrik S142: wie im Instrument-Editor)
        const bool toneIsWaiting = m_loopPlayer.isWaiting() && m_preview != 0;
        const bool patternIsWaiting = m_loopPlayer.isWaiting() && m_solo == m_editor->pattern();
        m_editor->setHint(!may          ? tr("The Composer plays the audio — Play pattern is silent")
                             : toneIsWaiting    ? tr("Preparing sound…")
                             : patternIsWaiting ? tr("Preparing sounds… %1").arg(prepared)
                             : alone && m_loopPlayer.isPreparing() ? tr("Updating sounds %1").arg(prepared)
                                                              : QString());
    }
    if (m_instrumentEditor != nullptr)
    {
        const bool alone = isPlaying && !m_solo.isEmpty() && m_solo == m_instrumentEditor->pattern();
        m_instrumentEditor->setPlaying(alone, m_loopPlayer.positionSteps());
        m_instrumentEditor->showMarker(inPattern(m_instrumentEditor->pattern(), alone), art,
                                       besideInPattern(m_instrumentEditor->pattern(), alone));
        m_instrumentEditor->setPeak(isPlaying ? static_cast<double>(m_peak) : -1.0);
        // warum ein Klick auf eine Taste gerade nichts hoeren laesst — oder noch nicht (TV5 a, D; TV6 a)
        const bool toneIsWaiting = m_loopPlayer.isWaiting() && m_preview != 0;
        const bool patternIsWaiting = m_loopPlayer.isWaiting() && m_solo == m_instrumentEditor->pattern();
        m_instrumentEditor->setHint(!may          ? tr("The Composer plays the audio — keys and Play pattern are silent")
                                       : toneIsWaiting    ? tr("Preparing sound…")
                                       : patternIsWaiting ? tr("Preparing sounds… %1").arg(prepared)
                                       : alone && m_loopPlayer.isPreparing() ? tr("Updating sounds %1").arg(prepared)
                                       : isPlaying       ? tr("Keys are silent while the loop plays")
                                                      : QString());
    }
    if (m_midi != nullptr)
        m_midi->setAudition(m_preview != 0, may ? QString() : tr("The Composer plays the audio — the preview is silent"));
    if (m_waveEditor != nullptr)
    {
        // Stufe 15e: wie die anderen Editoren — Marke, Spitze, warum Play pattern still ist
        const bool alone = isPlaying && !m_solo.isEmpty() && m_solo == m_waveEditor->pattern();
        m_waveEditor->setPlaying(alone, m_loopPlayer.positionSteps());
        if (!alone) m_waveEditor->showMarker(inPattern(m_waveEditor->pattern(), false));
        m_waveEditor->setPeak(isPlaying ? static_cast<double>(m_peak) : -1.0);
        const bool patternIsWaiting = m_loopPlayer.isWaiting() && m_solo == m_waveEditor->pattern();
        m_waveEditor->setHint(!may          ? tr("The Composer plays the audio — Play pattern is silent")
                                 : patternIsWaiting ? tr("Preparing sounds… %1").arg(prepared)
                                 : alone && m_loopPlayer.isPreparing() ? tr("Updating sounds %1").arg(prepared)
                                                                  : QString());
    }

    QStringList rows = m_loadReport;
    rows << m_loopPlayer.report();
    rows << m_freezeReport;
    rows << m_bounceReport;  // 15k-2: was beim Bounce nicht ging (fehlte bis S171 in der Zeile)
    const QString text = rows.join(QLatin1Char('\n'));
    setLabelText(m_report, text);
    m_report->setVisible(!text.isEmpty());
}

// --- Freeze (Stufe 30g) -------------------------------------------------------

int LoopPanel::freezeRate()
{
    const IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    return engine != nullptr && engine->getSampleRate() > 0 ? engine->getSampleRate() : 44100;
}

bool LoopPanel::freeze(bool shouldFreeze)
{
    if (!m_loaded) return false;
    const std::vector<ClipPlace> places = m_barRuler->marked();
    if (places.empty()) return false;
    Loop fresh = m_loop;
    std::vector<ClipPlace> toCompute;
    if (shouldFreeze)
        toCompute = setFrozenMarkers(fresh, places, freezeRate(), instrumentInfo());
    else
        removeFrozenMarkers(fresh, places);
    if (fresh == m_loop) return false;
    const bool several = places.size() > 1;
    edit(fresh, shouldFreeze ? (several ? tr("Freeze clips") : tr("Freeze clip"))
                              : (several ? tr("Unfreeze clips") : tr("Unfreeze clip")));
    startFreeze(std::move(toCompute));  // FZ4 a C: gleich, nicht erst beim Speichern
    showFreezeMarkers();
    return true;
}

void LoopPanel::startFreeze(std::vector<ClipPlace> places)
{
    if (places.empty()) return;
    if (m_freeze != nullptr)
    {
        for (const ClipPlace& place : places)
            if (std::find(m_freezeQueue.begin(), m_freezeQueue.end(), place) == m_freezeQueue.end())
                m_freezeQueue.push_back(place);
        return;
    }
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    // dekodiert wird ueber die Engine (TV3 a); ohne Engine bleiben Samples still
    Decoder decoder = [engine](const QString& file, int rate, double maxSeconds) {
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    };
    Loop sanitized = m_loop;
    sanitized.sanitize();
    m_freezeReport.clear();
    m_freeze = std::make_unique<FreezeJob>(std::move(sanitized), std::move(places), freezeRate(), std::move(decoder));
}

void LoopPanel::checkFreeze()
{
    if (m_freeze == nullptr) return;
    if (!m_freeze->finished())
    {
        showFreezeMarkers();  // „computing… n %"
        return;
    }
    if (const std::optional<FreezeResult> result = m_freeze->result())
    {
        for (const QString& row : result->report)
            if (!m_freezeReport.contains(row)) m_freezeReport << row;
        m_freezeFailed.insert(m_freezeFailed.end(), result->failed.begin(),
                                  result->failed.end());
    }
    m_freeze.reset();
    // der Spieler plant von selbst neu (`frozenFassung`), der Composer ebenso
    std::vector<ClipPlace> next;
    next.swap(m_freezeQueue);
    startFreeze(std::move(next));
    determineFreeze(false);
    showStatus();
}

// --- Bounce (Stufe 15k-2) ------------------------------------------------------------------

bool LoopPanel::bounce(ClipPlace place)
{
    if (!m_loaded || m_bounce != nullptr) return false;
    Loop calculation = m_loop;
    calculation.sanitize();
    if (!bouncePossible(calculation, place)) return false;
    startBounce(std::move(calculation), place, {});
    return true;
}

bool LoopPanel::bounceAgain(ClipPlace place)
{
    if (!m_loaded || m_bounce != nullptr) return false;
    Loop calculation = m_loop;
    calculation.sanitize();
    const int clip = findClip(calculation, place);
    if (clip < 0) return false;
    const QString wave = calculation.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)].pattern;
    // gerechnet wird der Ursprungsclip mit dem jetzigen Muster, an der Stelle des Wave-Clips
    if (!restoreSource(calculation, place)) return false;
    startBounce(std::move(calculation), place, wave);
    return true;
}

bool LoopPanel::restoreSourceOf(ClipPlace place)
{
    if (!m_loaded) return false;
    Loop fresh = m_loop;
    if (!restoreSource(fresh, place)) return false;
    edit(fresh, tr("Revert to source"));
    return true;
}

void LoopPanel::startBounce(Loop calculation, ClipPlace place, QString wave)
{
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    Decoder decoder = [engine](const QString& file, int rate, double maxSeconds) {
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    };
    m_bounceReport.clear();
    m_bounceWave = std::move(wave);
    m_bounceBefore = clipFile(calculation, place.channel, findClip(calculation, place));
    m_bounce = std::make_unique<BounceJob>(std::move(calculation), place, freezeRate(), std::move(decoder));
    showStatus();
}

void LoopPanel::checkBounce()
{
    if (m_bounce == nullptr || !m_bounce->finished()) return;
    const std::unique_ptr<BounceJob> done = std::move(m_bounce);
    const ClipPlace place = done->place();
    m_bounceReport = done->report();
    const std::optional<Waveform> waveform = done->waveform();
    // der Clip, wie er jetzt ist — hat er sich seit dem Start geaendert, gilt die Rechnung nicht
    Loop now = m_loop;
    now.sanitize();
    const bool again = !m_bounceWave.isEmpty();
    const bool wasReset = !again || restoreSource(now, place);
    const int clip = findClip(now, place);
    const bool same = wasReset && clip >= 0 && clipFile(now, place.channel, clip) == m_bounceBefore;
    if (!waveform || waveform->sound.frames() == 0 || !same)
    {
        if (!same) m_bounceReport << tr("The clip changed while bouncing — nothing was replaced");
        else m_bounceReport << tr("Could not bounce %1").arg(clipText(done->loop(), place));
        showStatus();
        return;
    }
    // die Datei: ein eigenes Sample (WV2 a), benannt nach dem Muster, nie ueber ein vorhandenes
    const LoopClip& source = done->loop().channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(findClip(done->loop(), place))];
    QString title = source.pattern + QStringLiteral(" bounce");
    if (!ownSampleFile(ownName(title)).isEmpty()) title = suggestCopyTitle(title);
    const QString soundRef = saveRecording(waveform->sound.data, waveform->rate, title);
    if (soundRef.isEmpty())
    {
        m_bounceReport << tr("Could not write the bounced file to My samples");
        showStatus();
        return;
    }
    Loop fresh = m_loop;
    if (again)
    {
        if (renewBounce(fresh, m_bounceWave, done->loop(), place, soundRef, *waveform)) edit(fresh, tr("Bounce again"));
    }
    else if (!insertBounce(fresh, place, soundRef, *waveform).isEmpty())
        edit(fresh, tr("Bounce to wave clip"));
    showStatus();
}

void LoopPanel::waitForBounce()
{
    while (m_bounce != nullptr)
    {
        m_bounce->wait();
        checkBounce();
    }
}

void LoopPanel::waitForFreeze()
{
    while (m_freeze != nullptr)
    {
        m_freeze->wait();
        checkFreeze();
    }
}

QString LoopPanel::freezeHint() const
{
    if (m_freeze == nullptr) return {};
    const FreezeStatus status = m_freeze->status();
    return tr("Freezing clip %1 of %2 … %3 %")
        .arg(std::min(status.clip + 1, status.clips))
        .arg(status.clips)
        .arg(std::lround(100.0 * status.share));
}

void LoopPanel::determineFreeze(bool afterChange)
{
    if (afterChange) m_freezeFailed.clear();
    m_freezeState.clear();
    std::vector<ClipPlace> missing;
    if (m_loaded)
    {
        const int rate = freezeRate();
        const InstrumentLookup strings = instrumentInfo();
        for (std::size_t k = 0; k < m_loop.channels.size(); ++k)
            for (const LoopClip& clip : m_loop.channels[k].clips)
            {
                if (clip.frozen.isEmpty()) continue;
                const ClipPlace place{static_cast<int>(k), clip.startBar};
                const FrozenState state = frozenState(m_loop, place, rate, strings);
                m_freezeState[{place.channel, place.startBar}] = state;
                if (state == FrozenState::Missing) missing.push_back(place);
            }
    }
    determineTimes();
    // F5 a: unveraendert, aber die Datei fehlt — neu rechnen (nicht, was schon dran ist,
    // und nicht, was gerade misslang)
    std::erase_if(missing, [this](const ClipPlace& place) {
        return std::find(m_freezeFailed.begin(), m_freezeFailed.end(), place) != m_freezeFailed.end();
    });
    if (m_freeze != nullptr)
        std::erase_if(missing, [this](const ClipPlace& place) {
            const std::vector<ClipPlace>& running = m_freeze->places();
            return std::find(running.begin(), running.end(), place) != running.end();
        });
    startFreeze(std::move(missing));
    showFreezeMarkers();
}

void LoopPanel::determineTimes()
{
    m_freezeTime.clear();
    m_placedSeen = toneCache().status().stored;
    m_timeTicks = 0;
    if (!m_loaded) return;
    const int rate = freezeRate();
    const InstrumentLookup strings = instrumentInfo();
    for (std::size_t k = 0; k < m_loop.channels.size(); ++k)
        for (const LoopClip& clip : m_loop.channels[k].clips)
        {
            if (!clip.frozen.isEmpty()) continue;  // eingefroren: keine Sanduhr (FZ5 a A)
            const ClipPlace place{static_cast<int>(k), clip.startBar};
            // FZ9 a: auch geschaetzt, solange nicht jeder Klang gemessen ist
            if (const std::optional<ClipComputeTime> time = clipComputeTime(m_loop, place, rate, strings))
                m_freezeTime[{place.channel, place.startBar}] = *time;
        }
}

void LoopPanel::showFreezeMarkers()
{
    std::map<std::pair<int, int>, FreezeMarker> markers;
    for (const auto& [place, state] : m_freezeState) markers[place].state = state;
    // die Sanduhren (Stufe 30h): ueber der Schwelle, in der Art aus den Settings (FZ7 a)
    const double threshold = rememberedFreezeHintS();
    const bool waiting = rememberedFreezeHintKind() == FreezeHintKind::Waiting;
    const int threads = ToneJob::computeThreads();
    for (const auto& [place, time] : m_freezeTime)
    {
        if (m_freezeState.contains(place)) continue;
        FreezeMarker marker;
        marker.workMs = time.ms;
        marker.estimated = time.estimated;
        marker.threads = threads;
        marker.waiting = waiting;
        marker.showTime = marker.shownS() >= threshold;
        if (marker.showTime) markers[place] = marker;
    }
    if (m_freeze != nullptr)
    {
        const FreezeStatus status = m_freeze->status();
        const std::vector<ClipPlace>& places = m_freeze->places();
        for (std::size_t i = 0; i < places.size(); ++i)
        {
            if (static_cast<int>(i) < status.clip) continue;  // schon fertig
            const auto place = markers.find({places[i].channel, places[i].startBar});
            if (place == markers.end()) continue;  // inzwischen geloest
            place->second.isComputing = true;
            place->second.share = static_cast<int>(i) == status.clip ? status.share : 0.0;
        }
    }
    m_barRuler->setFreezeMarkers(std::move(markers));
}

}  // namespace lumi::loop
