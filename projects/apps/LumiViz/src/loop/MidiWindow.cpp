/**
 * @file MidiWindow.cpp
 * @brief Loop: the *Import MIDI* window (stage 35d)
 */

#include "loop/MidiWindow.hpp"

#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"
#include "core/Language.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

using lumi::core::language::trTable;

namespace lumi::loop
{

using namespace midi;

namespace
{

/// ▶ auditions this many bars.
constexpr int kAuditionBars = 4;
/// This many rows are visible without scrolling.
constexpr int kVisibleRows = 8;
/// The entry *Browse...* in the instrument selection (instead of a ref).
const char* const kBrowse = "browse:";

/// "1 note", "2 notes" — `tr` with `%n` does not insert plurals without a translation file.
QString number(int n, const QString& singular, const QString& plural)
{
    return QStringLiteral("%1 %2").arg(QLocale(QLocale::English).toString(n).replace(QLatin1Char(','), QLatin1Char(' ')), n == 1 ? singular : plural);
}

QString timeSignatureText(const MidiFile& file)
{
    if (file.timeSignatures.empty()) return QStringLiteral("4/4");
    return QStringLiteral("%1/%2").arg(file.timeSignatures.front().numerator).arg(file.timeSignatures.front().denominator);
}

QString bpmText(double bpm)
{
    return QString::number(std::round(bpm * 10.0) / 10.0);
}

/// A heading in the list: cannot be selected.
void addHeading(QComboBox& list, const QString& text)
{
    list.addItem(text);
    if (auto* model = qobject_cast<QStandardItemModel*>(list.model()))
        if (QStandardItem* entry = model->item(list.count() - 1)) entry->setEnabled(false);
}

/// What the voice brings along besides notes: "with Sustain, Expression".
QString withText(const MidiFile& file, const MidiVoice& voice)
{
    if (voice.channel == kDrumChannel) return MidiWindow::tr("channel 10");
    const MidiChannel* channel = file.findChannel(voice.port, voice.channel);
    if (channel == nullptr) return {};
    const auto has = [channel](int number, int below) {
        return std::any_of(channel->controllers.begin(), channel->controllers.end(),
                           [&](const MidiValue& w) { return w.number == number && w.value > 0 && w.value < below; });
    };
    QStringList with;
    if (has(64, 128)) with << MidiWindow::tr("Sustain");
    if (has(66, 128)) with << MidiWindow::tr("Sostenuto");
    if (has(11, 127)) with << MidiWindow::tr("Expression");  // always 127 = none
    if (std::any_of(channel->bend.begin(), channel->bend.end(), [](const MidiValue& w) { return w.value != 0; }))
        with << MidiWindow::tr("Pitch");
    return with.isEmpty() ? QString() : MidiWindow::tr("with %1").arg(with.join(QStringLiteral(", ")));
}

}  // namespace

std::optional<MidiFile> readMidiFile(const QString& filePath, QString* message)
{
    const QString name = QFileInfo(filePath).fileName();
    const auto say = [message](const QString& text) {
        if (message != nullptr) *message = text;
    };
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        say(MidiWindow::tr("Could not read %1").arg(QDir::toNativeSeparators(filePath)));
        return std::nullopt;
    }
    const QByteArray bytes = file.readAll();
    MidiError errorText = MidiError::None;
    std::optional<MidiFile> out =
        readMidi(std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())), &errorText);
    if (out) return out;
    switch (errorText)
    {
    case MidiError::Format2:
        say(MidiWindow::tr("%1 is a MIDI file of format 2 (independent sequences) — it cannot be imported.").arg(name));
        break;
    case MidiError::NoNotes: say(MidiWindow::tr("%1 has no notes.").arg(name)); break;
    default: say(MidiWindow::tr("%1 is not a MIDI file.").arg(name)); break;
    }
    return std::nullopt;
}

bool isMidiFile(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    return extension == QLatin1String("mid") || extension == QLatin1String("midi") || extension == QLatin1String("rmi");
}

QString midiFilter()
{
    return MidiWindow::tr("MIDI file (*.mid *.midi *.rmi)");
}

MidiWindow::MidiWindow(MidiFile file, const QString& filePath, const Loop* target, int bar, QWidget* parent)
    : QDialog(parent), m_file(std::move(file)), m_options(suggestion(m_file)), m_names(voiceNames(m_file)),
      m_fileName(QFileInfo(filePath).fileName()), m_title(QFileInfo(filePath).completeBaseName()), m_inLoop(target != nullptr)
{
    setObjectName(QStringLiteral("importMidi"));
    setWindowTitle(m_inLoop ? tr("Import MIDI tracks into this loop") : tr("Import MIDI as new loop"));
    // the header describes the file, even if the open loop has a different grid
    const QString header = headerText();
    if (target != nullptr)
    {
        m_options.beatsPerBar = target->beatsPerBar;
        m_options.stepsPerBeat = target->stepsPerBeat;
        m_targetBpm = target->bpm;
    }
    build(header);
    if (m_start != nullptr) m_start->setValue(std::max(0, bar) + 1);
    compute();
    resize(std::max(560, sizeHint().width()), sizeHint().height());
}

QString MidiWindow::headerText() const
{
    const Loop loop = asLoop(m_file, m_options).loop;
    const int bars = loop.passBars();
    const auto seconds = static_cast<int>(std::lround(loop.secondsOfBars(0, bars)));
    const double bpm = !m_file.tempo.empty() && m_file.tempo.front().tick == 0 ? m_file.tempo.front().bpm : 120.0;
    int changes = 0;
    double now = bpm;
    for (const MidiTempo& t : m_file.tempo)
        if (t.tick <= m_file.end && t.bpm != now)
        {
            ++changes;
            now = t.bpm;
        }
    QString text = tr("%1 (%2:%3), %4, %5 BPM")
                       .arg(number(bars, tr("bar"), tr("bars")))
                       .arg(seconds / 60)
                       .arg(seconds % 60, 2, 10, QLatin1Char('0'))
                       .arg(timeSignatureText(m_file), bpmText(bpm));
    if (changes > 0) text += tr(" with %1").arg(number(changes, tr("tempo change"), tr("tempo changes")));
    return text;
}

bool MidiWindow::isDrums(int voice) const
{
    return m_file.voices[static_cast<std::size_t>(voice)].channel == kDrumChannel;
}

void MidiWindow::fillInstruments(QComboBox& list) const
{
    for (const InstrumentKind& kind : instrumentKinds())
    {
        const QString key = QLatin1String(kind.key);
        bool header = false;
        for (const Instrument& i : instruments())
        {
            if (validKind(i.kind) != key) continue;
            if (!std::exchange(header, true)) addHeading(list, trTable(kindTitle(key)));
            list.addItem(shownTitle(i), i.name);
        }
    }
    const std::vector<Instrument> own = ownInstruments();
    if (!own.empty()) addHeading(list, tr("My files"));
    for (const Instrument& i : own) list.addItem(i.title, i.name);
    list.insertSeparator(list.count());
    list.addItem(tr("Browse..."), QLatin1String(kBrowse));
}

void MidiWindow::fillKits(QComboBox& list) const
{
    for (const DrumKit& kit : bundledKits()) list.addItem(tr("Kit: %1").arg(shownTitle(kit)), kit.name);
    for (const DrumKit& kit : ownKits()) list.addItem(tr("Kit: %1 (mine)").arg(kit.title), kit.name);
}

QWidget* MidiWindow::buildTracks()
{
    auto* area = new QWidget(this);
    auto* gridValue = new QGridLayout(area);
    gridValue->setContentsMargins(0, 0, 0, 0);
    gridValue->setHorizontalSpacing(8);
    // SK-MI1 a: the instrument selection takes about half the width and grows with the window
    gridValue->setColumnStretch(2, 40);
    gridValue->setColumnStretch(4, 60);
    int column = 2;
    for (const QString& text : {tr("MIDI track"), tr("Notes"), tr("Instrument")})
    {
        auto* header = new QLabel(text, area);
        header->setEnabled(false);
        gridValue->addWidget(header, 0, column++);
    }
    for (int i = 0; i < static_cast<int>(m_file.voices.size()); ++i)
    {
        const MidiVoice& voice = m_file.voices[static_cast<std::size_t>(i)];
        const QString nr = QString::number(i);
        Row z;
        z.on = new QCheckBox(area);
        z.on->setObjectName(QStringLiteral("midiTrackOn") + nr);
        z.on->setChecked(true);
        z.on->setToolTip(tr("Import this track"));
        z.performance = new QToolButton(area);
        z.performance->setObjectName(QStringLiteral("midiTrackPlay") + nr);
        z.performance->setText(QStringLiteral("▶"));
        z.performance->setAutoRaise(true);
        auto* names = new QWidget(area);
        auto* namesLayout = new QVBoxLayout(names);
        namesLayout->setContentsMargins(0, 2, 0, 2);
        namesLayout->setSpacing(0);
        z.name = new QLabel(m_names[i], names);
        z.name->setObjectName(QStringLiteral("midiTrackName") + nr);
        z.name->setTextFormat(Qt::PlainText);
        z.name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);  // a long name does not widen the window
        z.name->setToolTip(m_names[i].toHtmlEscaped());
        namesLayout->addWidget(z.name);
        if (const QString with = withText(m_file, voice); !with.isEmpty())
        {
            z.extra = new QLabel(with, names);
            z.extra->setObjectName(QStringLiteral("midiTrackExtra") + nr);
            z.extra->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            z.extra->setToolTip(with);
            QFont tiny = z.extra->font();
            tiny.setPointSizeF(tiny.pointSizeF() * 0.85);
            z.extra->setFont(tiny);
            z.extra->setForegroundRole(QPalette::PlaceholderText);  // `mid` is not readable on a dark background
            namesLayout->addWidget(z.extra);
        }
        z.notes = new QLabel(QLocale(QLocale::English).toString(static_cast<qlonglong>(voice.notes.size())).replace(QLatin1Char(','), QLatin1Char(' ')),
                             area);
        z.notes->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        z.sound = new QComboBox(area);
        z.sound->setObjectName(QStringLiteral("midiTrackSound") + nr);
        z.sound->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        z.sound->setMinimumContentsLength(20);
        z.sound->setMaxVisibleItems(24);
        z.sound->setFocusPolicy(Qt::StrongFocus);
        z.sound->installEventFilter(this);  // the mouse wheel scrolls the list instead of changing the instrument
        if (isDrums(i))
            fillKits(*z.sound);
        else
            fillInstruments(*z.sound);
        gridValue->addWidget(z.on, i + 1, 0);
        gridValue->addWidget(z.performance, i + 1, 1);
        gridValue->addWidget(names, i + 1, 2);
        gridValue->addWidget(z.notes, i + 1, 3);
        gridValue->addWidget(z.sound, i + 1, 4);
        m_rows.push_back(z);
        const MidiSelection& choice = m_options.voices[static_cast<std::size_t>(i)];
        z.sound->setCurrentIndex(z.sound->findData(isDrums(i) ? choice.kit : choice.instrument));

        connect(z.on, &QCheckBox::toggled, this, [this, i](bool on) {
            m_options.voices[static_cast<std::size_t>(i)].on = on;
            compute();
        });
        connect(z.performance, &QToolButton::clicked, this, [this, i] { audition(i); });
        connect(z.sound, &QComboBox::activated, this, [this, i] { soundSelected(i); });
    }
    gridValue->setRowStretch(static_cast<int>(m_file.voices.size()) + 1, 1);
    return area;
}

void MidiWindow::build(const QString& header)
{
    auto* outer = new QVBoxLayout(this);
    auto* name = new QLabel(m_fileName, this);
    name->setObjectName(QStringLiteral("midiFile"));
    name->setTextFormat(Qt::PlainText);
    QFont bold = name->font();
    bold.setBold(true);
    name->setFont(bold);
    outer->addWidget(name);
    auto* specs = new QLabel(header, this);
    specs->setObjectName(QStringLiteral("midiInfo"));
    outer->addWidget(specs);

    auto* role = new QScrollArea(this);
    role->setObjectName(QStringLiteral("midiTracks"));
    role->setWidgetResizable(true);
    role->setFrameShape(QFrame::NoFrame);
    role->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget* lanes = buildTracks();
    role->setWidget(lanes);
    const int rows = static_cast<int>(m_rows.size());
    const int height = lanes->sizeHint().height();
    role->setMinimumHeight(rows <= kVisibleRows ? height + 2 : height * kVisibleRows / rows);
    outer->addWidget(role, 1);

    auto* time = new QHBoxLayout;
    time->addWidget(new QLabel(tr("Timing"), this));
    m_exact = new QRadioButton(tr("As played"), this);
    m_exact->setObjectName(QStringLiteral("midiAsPlayed"));
    m_exact->setToolTip(tr("Every note keeps its exact time"));
    m_exact->setChecked(true);
    m_snap = new QRadioButton(tr("Snap to grid"), this);
    m_snap->setObjectName(QStringLiteral("midiSnap"));
    m_snap->setToolTip(tr("Every note moves to the nearest step"));
    auto* group = new QButtonGroup(this);
    group->addButton(m_exact);
    group->addButton(m_snap);
    m_steps = new QComboBox(this);
    m_steps->setObjectName(QStringLiteral("midiSteps"));
    for (int steps = 1; steps <= kGridMax; ++steps)
        if (steps == m_options.stepsPerBeat || steps == 3 || steps == 4 || steps == 6 || steps == 8 ||
            steps == 12 || steps == 16)
            m_steps->addItem(QString::number(steps), steps);
    m_steps->setCurrentIndex(m_steps->findData(m_options.stepsPerBeat));
    m_steps->setEnabled(!m_inLoop);
    m_steps->setToolTip(m_inLoop ? tr("The grid of the open loop") : tr("The grid of the new loop"));
    time->addWidget(m_exact);
    time->addWidget(m_snap);
    time->addSpacing(12);
    time->addWidget(new QLabel(tr("Steps per beat"), this));
    time->addWidget(m_steps);
    time->addStretch(1);
    outer->addLayout(time);
    m_grid = new QLabel(this);
    m_grid->setObjectName(QStringLiteral("midiGrid"));
    m_grid->setWordWrap(true);
    outer->addWidget(m_grid);

    if (m_inLoop)
    {
        auto* place = new QHBoxLayout;
        place->addWidget(new QLabel(tr("Start at bar"), this));
        m_start = new QSpinBox(this);
        m_start->setObjectName(QStringLiteral("midiStart"));
        m_start->setRange(1, 9999);
        place->addWidget(m_start);
        place->addSpacing(12);
        auto* tempo = new QLabel(tr("The tempo of the open loop stays: %1 BPM").arg(bpmText(m_targetBpm)), this);
        tempo->setObjectName(QStringLiteral("midiTempoStays"));
        place->addWidget(tempo);
        place->addStretch(1);
        outer->addLayout(place);
    }

    m_hints = new QLabel(this);
    m_hints->setObjectName(QStringLiteral("midiNotes"));
    m_hints->setTextFormat(Qt::PlainText);
    m_hints->setWordWrap(true);
    outer->addWidget(m_hints);

    auto* buttons = new QHBoxLayout;
    m_count = new QLabel(this);
    m_count->setObjectName(QStringLiteral("midiCount"));
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("midiCancel"));
    cancel->setAutoDefault(false);
    m_import = new QPushButton(tr("Import"), this);
    m_import->setObjectName(QStringLiteral("midiImport"));
    m_import->setDefault(true);
    buttons->addWidget(m_count);
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    buttons->addWidget(m_import);
    outer->addLayout(buttons);

    connect(m_snap, &QRadioButton::toggled, this, [this](bool on) {
        m_options.snap = on;
        compute();
    });
    connect(m_steps, &QComboBox::currentIndexChanged, this, [this] {
        m_options.stepsPerBeat = m_steps->currentData().toInt();
        compute();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_import, &QPushButton::clicked, this, &QDialog::accept);
    setAudition(false, QString());
}

int MidiWindow::startBar() const
{
    return m_start != nullptr ? m_start->value() - 1 : 0;
}

bool MidiWindow::setSound(int voice, const QString& soundRef)
{
    if (voice < 0 || voice >= static_cast<int>(m_rows.size())) return false;
    MidiSelection& choice = m_options.voices[static_cast<std::size_t>(voice)];
    QComboBox* list = m_rows[static_cast<std::size_t>(voice)].sound;
    if (isDrums(voice))
    {
        if (list->findData(soundRef) < 0) return false;
        choice.kit = soundRef;
    }
    else
    {
        Instrument instrument;
        if (!fetchInstrument(soundRef, instrument)) return false;
        if (list->findData(soundRef) < 0) list->insertItem(0, instrument.title, soundRef);  // just saved, or a path
        choice.instrument = soundRef;
    }
    const QSignalBlocker silent(list);
    list->setCurrentIndex(list->findData(soundRef));
    compute();
    return true;
}

void MidiWindow::soundSelected(int voice)
{
    QComboBox* list = m_rows[static_cast<std::size_t>(voice)].sound;
    const QString soundRef = list->currentData().toString();
    if (soundRef == QLatin1String(kBrowse))
    {
        // the selection keeps showing what applies — until *Use* sets something else
        list->setCurrentIndex(list->findData(m_options.voices[static_cast<std::size_t>(voice)].instrument));
        selectInstrument(voice);
        return;
    }
    (void)setSound(voice, soundRef);
}

void MidiWindow::selectInstrument(int voice, bool showWindow)
{
    if (voice < 0 || voice >= static_cast<int>(m_rows.size()) || isDrums(voice)) return;
    if (m_palette == nullptr)
    {
        m_palette = new InstrumentPalette(this);  // a child: the modal window does not block it
        connect(m_palette, &InstrumentPalette::useRequested, this,
                [this](const QString& soundRef) { (void)setSound(m_paletteFor, soundRef); });
        connect(m_palette, &InstrumentPalette::toneRequested, this, [this](const QString& soundRef, int height) {
            m_playing = -1;  // the tone replaces the excerpt
            Q_EMIT toneRequested(soundRef, height);
        });
    }
    m_paletteFor = voice;
    m_palette->setTarget(m_fileName, m_names[voice]);
    if (showWindow)
        m_palette->showInFront();
    else
        m_palette->reread();
    (void)m_palette->select(m_options.voices[static_cast<std::size_t>(voice)].instrument);
}

void MidiWindow::audition(int voice)
{
    if (m_playing == voice)
    {
        Q_EMIT stopRequested();
        return;
    }
    const MidiPreview v = preview(m_file, m_options, static_cast<std::size_t>(voice), kAuditionBars,
                                    m_inLoop ? std::optional<double>(m_targetBpm) : std::nullopt);
    if (v.loop.channels.empty()) return;
    m_playing = voice;  // before the request: the panel reports the status while it starts
    Q_EMIT auditionRequested(v.loop, v.startStep, static_cast<int>(std::lround(v.durationMs)));
}

void MidiWindow::setAudition(bool isPlaying, const QString& locked)
{
    if (!isPlaying) m_playing = -1;
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        QToolButton* button = m_rows[i].performance;
        const bool thisOne = static_cast<int>(i) == m_playing;
        const QString text = thisOne ? QStringLiteral("■") : QStringLiteral("▶");
        if (button->text() != text) button->setText(text);
        const QString help = !locked.isEmpty() ? locked : thisOne ? tr("Stop") : tr("Play the first bars of this track");
        if (button->toolTip() != help) button->setToolTip(help);
        button->setEnabled(locked.isEmpty());
    }
}

void MidiWindow::compute()
{
    m_conversion = asLoop(m_file, m_options, m_title);
    m_share = gridShare(m_file, m_options.stepsPerBeat, m_options.beatsPerBar);

    // rounded down: "100 %" only appears when it is all of them
    const bool all = m_share >= 1.0;
    const bool drumsOnly = std::all_of(m_file.voices.begin(), m_file.voices.end(),
                                           [](const MidiVoice& s) { return s.channel == kDrumChannel; });
    m_grid->setText(all ? tr("All notes lie on this grid.")
                           : tr("%1 % of the notes lie on this grid. %2")
                                 .arg(static_cast<int>(std::floor(100.0 * m_share)))
                                 .arg(m_options.snap || drumsOnly ? tr("The others move to the nearest step.")
                                                                            : tr("The others keep their exact time.")));
    int on = 0;
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        const bool selected = m_options.voices[i].on;
        if (selected) ++on;
        m_rows[i].name->setEnabled(selected);
        m_rows[i].notes->setEnabled(selected);
    }
    m_count->setText(tr("%1 of %2").arg(on).arg(number(static_cast<int>(m_rows.size()), tr("track"), tr("tracks"))));
    m_import->setEnabled(!m_conversion.loop.channels.empty());
    m_messages = messageTexts();
    QStringList points;
    for (const QString& text : m_messages) points << QStringLiteral("• ") + text;
    m_hints->setText(points.join(QLatin1Char('\n')));
    m_hints->setVisible(!points.isEmpty());
}

QStringList MidiWindow::messageTexts() const
{
    const MidiMessages& m = m_conversion.messages;
    const Loop& loop = m_conversion.loop;
    const auto notes = [](int n) { return number(n, tr("note"), tr("notes")); };
    const auto beats = [](int n) { return number(n, tr("drum hit"), tr("drum hits")); };
    QStringList texts;
    if (m_file.damaged) texts << tr("The file is damaged: only what could be read is imported");
    if (m_file.withoutEnd > 0) texts << tr("%1 without an end: held to the end of the track").arg(notes(m_file.withoutEnd));
    if (m.timeSignatureReplaced) texts << tr("The time signature %1 does not fit into a loop: bars of 4/4").arg(timeSignatureText(m_file));
    // if the open loop has different bars anyway, a sentence further down says so
    const bool differentBar = m_inLoop && suggestedBar() != loop.beatsPerBar;
    if (m.timeSignatureChanges > 0 && !differentBar)
    {
        const QString changes = number(m.timeSignatureChanges, tr("time signature change"), tr("time signature changes"));
        texts << (m_inLoop ? tr("%1: bar lines follow this loop").arg(changes)
                           : tr("%1: bar lines follow the first (%2)").arg(changes, timeSignatureText(m_file)));
    }
    if (m_inLoop)
    {
        if (differentBar)
            texts << tr("The file is in %1, this loop has %2 per bar: bar lines follow this loop")
                         .arg(timeSignatureText(m_file), number(loop.beatsPerBar, tr("beat"), tr("beats")));
        if (!loop.tempo.empty()) texts << tr("The tempo changes of the file are left out");
    }
    else if (m.tempoClamped)
        texts << tr("The tempo is limited to %1 to %2 BPM, and to %3 changes").arg(kBpmMin).arg(kBpmMax).arg(kTimeLanePointsMax / 2);
    if (m.outside > 0)
        texts << (m.outside == 1 ? tr("1 note outside A0 to C8 is left out") : tr("%1 outside A0 to C8 are left out").arg(notes(m.outside)));
    if (m.doubled > 0) texts << tr("%1 doubled at the same place: the louder one stays").arg(notes(m.doubled));
    if (m.shortened > 0) texts << tr("%1 cut where a long piece is split into patterns").arg(notes(m.shortened));
    if (m.programChanges > 0)
        texts << tr("%1 within a track: one instrument plays throughout")
                     .arg(number(m.programChanges, tr("instrument change"), tr("instrument changes")));
    if (m.strikesShifted > 0)
        texts << (m.strikesShifted == 1 ? tr("1 drum hit moves to the nearest step")
                                            : tr("%1 move to the nearest step").arg(beats(m.strikesShifted)));
    if (m.strikesMerged > 0) texts << tr("%1 fall together with another one").arg(beats(m.strikesMerged));
    if (m.strikesWithoutSound > 0) texts << tr("%1 without a sound in the kit: left out").arg(beats(m.strikesWithoutSound));
    if (!m.rolesReplaced.isEmpty())
        texts << tr("Not in the kit, played by another sound: %1").arg(m.rolesReplaced.join(QStringLiteral(", ")));
    if (m.softPedal > 0)
        texts << tr("Soft pedal, pressed %1, on an instrument without una corda: left out")
                     .arg(number(m.softPedal, tr("time"), tr("times")));
    if (m.modulation > 0) texts << tr("Modulation in %1: not imported").arg(number(m.modulation, tr("track"), tr("tracks")));
    return texts;
}

int MidiWindow::suggestedBar() const
{
    // a bar would have this many beats as a new loop
    MidiOptions empty;
    return asLoop(m_file, empty).loop.beatsPerBar;
}

bool MidiWindow::eventFilter(QObject* object, QEvent* event)
{
    if (event->type() == QEvent::Wheel && qobject_cast<QComboBox*>(object) != nullptr)
    {
        event->ignore();  // pass on to the scroll area
        return true;
    }
    return QDialog::eventFilter(object, event);
}

}  // namespace lumi::loop
