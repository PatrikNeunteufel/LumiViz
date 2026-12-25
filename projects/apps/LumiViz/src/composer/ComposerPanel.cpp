/**
 * @file ComposerPanel.cpp
 * @brief Composer: the panel for viewing (stage C2b)
 */

#include "composer/ComposerPanel.hpp"

#include "UI/panels/KaraokePanel.hpp"  // the one way to toggle the karaoke layer (S101)
#include "UI/widgets/AudioFiles.hpp"
#include "UI/widgets/OperationHelp.hpp"  // the right-click menu, testable (S130)
#include "UI/widgets/FileDrag.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"  // the file icon of the composition (S100)
#include "UI/widgets/VisualizerWidget.hpp"
#include "services/events/UIEvents.hpp"            // KaraokeEnabledChangedEvent (S101)
#include "visualizers/MultiEffectVisualizer.hpp"  // the switch of the karaoke layer (S101)
#include "audio/IAudioEngine.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Editing.hpp"
#include "composer/FormPresets.hpp"
#include "composer/CurveEditor.hpp"
#include "composer/LoudnessDialog.hpp"
#include "composer/Mixer.hpp"
#include "composer/MuteButton.hpp"
#include "composer/Session.hpp"
#include "loop/ExportWindow.hpp"  // Export audio... on the loop clip (stage 30c)
#include "loop/Loop.hpp"   // a loop as a clip in the audio channel (S109)
#include "loop/OpenLoops.hpp"
#include "services/ICommandBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "core/Language.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHelpEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QSettings>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>

using lumi::core::language::trTable;

namespace lumi::composer
{

namespace
{
const QString kButtonOn = QStringLiteral("QPushButton { background-color: #4a6fa5; border-radius: 4px; }");

/// A channel color (0xRRGGBB) for drawing — when off (channel off or Composer
/// off) the same hue, pale.
QColor drawColor(std::int32_t color, bool on)
{
    QColor f = QColor::fromRgb(static_cast<QRgb>(color) | 0xFF000000u);
    if (!on) f = QColor::fromHsv(std::max(0, f.hue()), std::min(f.saturation(), 40), 110);
    return f;
}

/// Color of the clips of a channel (S100, decision Patrik K1 b): the color the
/// channel carries — image channels cool, audio channels warm, each channel a
/// hue of its own, adjustable by right-click.
QColor channelColor(const Composition& in, int channel, bool on)
{
    return drawColor(in.colorOf(channel), on);
}

/// The store for copy / paste (S98): a clip with everything it carries, and its
/// kind. One for the whole program.
struct Store
{
    bool full = false;
    Clip clip;
    ChannelKind kind = ChannelKind::Visual;
};
Store g_store;

/// Setting: the height of the rows in the timeline, in percent (S102, ZO9).
const QLatin1String kRowPercent("composer/rowHeightPercent");

/// The resolution at which the envelope of a song is fetched (one value per 50 ms).
constexpr int kEnvelopeMs = 50;

/// Distance of the ticks in the ruler, in milliseconds: the smallest at which the
/// labels do not collide (64 pixels). Zoomed in down to tenths of a second
/// (S102).
std::int64_t tickMs(double msPerPixel)
{
    static constexpr std::array<std::int64_t, 15> kSteps = {100,    200,    500,    1000,    2000,
                                                             5000,   10000,  15000,  30000,   60000,
                                                             120000, 300000, 600000, 1800000, 3600000};
    if (msPerPixel <= 0.0) return 1000;
    for (const std::int64_t s : kSteps)
        if (static_cast<double>(s) / msPerPixel >= 64.0) return s;
    return kSteps.back();
}

/// One editing step for undo / redo: the version before and after. Valid only for
/// the load in which it was created — after Open or Close Composition it does
/// nothing any more.
class CompositionCommand : public ICommand
{
public:
    CompositionCommand(Session& session, Composition after, QString what)
        : m_session(&session),
          m_loadCount(session.loadCount()),
          m_before(session.composition()),
          m_after(std::move(after)),
          m_what(what.toStdString())
    {
    }

    bool execute() override
    {
        if (!valid() || same(m_before, m_after)) return false;
        m_session->applyComposition(m_after);
        return true;
    }
    void undo() override
    {
        if (valid()) m_session->applyComposition(m_before);
    }
    [[nodiscard]] std::string description() const override { return m_what; }

private:
    [[nodiscard]] bool valid() const { return m_session != nullptr && m_session->loadCount() == m_loadCount; }

    QPointer<Session> m_session;
    int m_loadCount;
    Composition m_before;
    Composition m_after;
    std::string m_what;
};
}  // namespace

// =============================================================================
// Timeline
// =============================================================================

Timeline::Timeline(QWidget* parent) : lumi::ui::Axis(kMasterRows, kFinestMsPerPixel, parent)
{
    setObjectName(QStringLiteral("composerZeitachse"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);  // it scrolls itself (S102)
    setFocusPolicy(Qt::StrongFocus);  // Del and Esc while editing
    setAcceptDrops(true);             // presets from the Effect Browser (C3b)
    setMouseTracking(true);           // the time under the cursor in the ruler; while editing, the cursor at the edges
}

void Timeline::setComposition(const Composition& composition, bool loaded)
{
    m_composition = composition;
    m_loaded = loaded;
    setLength(loaded ? displayLength(composition) : 0);
    m_channel = -1;
    m_clip = -1;
    m_markerChannel = -1;
    // a different composition begins at the start, at the top and with the whole
    // length across the width (decision Patrik ZO9: a)
    beginNew();
    updateGeometry();
    adjustScrolling();
    update();
    Q_EMIT selectionChanged();
}

void Timeline::setLoop(bool loop, std::int64_t secondMs)
{
    if (loop == m_loop && secondMs == m_secondMs) return;
    m_loop = loop;
    m_secondMs = secondMs;
    update();
}

void Timeline::setOn(bool on)
{
    if (on == m_on) return;
    m_on = on;
    update();
}

const VisualClip* Timeline::selection() const
{
    return clipIn(m_composition, m_channel, m_clip, m_total);
}

const Clip* Timeline::clipIn(const Composition& in, int channel, int clip, Clip& store)
{
    if (isMaster(channel))
    {
        // a curve of the whole composition (S100; S101: MASTER, VISUAL or
        // AUDIO): a clip across [0, length)
        if (clip != 0 || in.length() <= 0) return nullptr;
        store = in.curveAsClip(nullptr, masterKind(channel));
        return &store;
    }
    if (channel < 0 || channel >= static_cast<int>(in.channels.size())) return nullptr;
    const auto& clips = in.channels[static_cast<std::size_t>(channel)].clips;
    if (clip < 0 || clip >= static_cast<int>(clips.size())) return nullptr;
    return &clips[static_cast<std::size_t>(clip)];
}

void Timeline::writeClip(Composition& in, int channel, int clip, const Clip& fresh)
{
    if (isMaster(channel))
        in.setCurveFromClip(fresh, masterKind(channel));
    else
        in.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)] = fresh;
}

void Timeline::selectTotal()
{
    Clip store;
    if (!m_loaded || clipIn(m_composition, kMaster, 0, store) == nullptr) return;
    if (m_channel == kMaster && m_clip == 0) return;
    m_channel = kMaster;
    m_clip = 0;
    update();
    Q_EMIT selectionChanged();
}

std::int64_t Timeline::displayLength(const Composition& composition)
{
    // Room after the end: otherwise nothing could be dragged beyond the end or
    // dropped behind it. An empty composition shows 30 s.
    const std::int64_t length = composition.length();
    return std::max<std::int64_t>(30000, length + std::max<std::int64_t>(10000, length / 5));
}

int Timeline::channelOfRow(int row) const
{
    return row;  // CH1 at the top (decision Patrik S95) — in the stack it is at the bottom
}

QRect Timeline::clipRectangle(int row, const VisualClip& clip) const
{
    const int left = xOf(clip.startMs);
    const int right = xOf(clip.endMs);
    return {left, rowTop(row) + 3, std::max(2, right - left), rowHeight(row) - 6};
}

int Timeline::rowCount() const
{
    // while editing one more row: the area on which a new channel is created
    return std::max<int>(2, static_cast<int>(m_composition.channels.size()) + (m_edit ? 1 : 0));
}

QString Timeline::hiddenName(QPoint place) const
{
    if (!m_loaded) return {};
    const int row = rowAt(place.y());
    const int rows = static_cast<int>(m_composition.channels.size());
    if (row == kNoRow || row >= rows) return {};
    if (place.x() < kHeaderWidth)
    {
        if (nameFits(rowHeight(row))) return {};
        static const std::array<const char*, kMasterRows> kMasterNames = {"MASTER", "VISUAL", "AUDIO", "KARAOKE"};
        return row < 0 ? tr(kMasterNames[static_cast<std::size_t>(row + kMasterRows)])
                         : m_composition.channels[static_cast<std::size_t>(channelOfRow(row))].name;
    }
    if (row < 0) return {};  // the curves of the composition carry no file name
    for (const VisualClip& clip : m_composition.channels[static_cast<std::size_t>(channelOfRow(row))].clips)
    {
        const QRect r = clipRectangle(row, clip);
        if (r.contains(place)) return nameFits(r.height()) ? QString() : QFileInfo(clip.file).completeBaseName();
    }
    return {};
}

void Timeline::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));

    if (!m_loaded)
    {
        p.setPen(pal.color(QPalette::Disabled, QPalette::Text));
        p.drawText(rect(), Qt::AlignCenter,
                   tr("No composition loaded — File → Open Composition..."));
        return;
    }

    const QColor text = pal.color(QPalette::Text);
    QColor line = text;
    line.setAlpha(50);
    const int rows = static_cast<int>(m_composition.channels.size());
    // the bottom edge of the last row in the window (when scrolled it can lie above the border)
    const int bottom = std::max(kRulerHeight, rowTop(rows));

    // S102 (decision Patrik ZO4: a): the ruler stays put while scrolling, the
    // rows scroll below it. Drawing therefore happens in two passes with one clip
    // region each — first the rows, then the ruler. What runs vertically through
    // both (ticks, end, tint, markers) is in `drawBackdrop` and `drawTopLayer`
    // and is drawn in both passes; the clip region lets only its own part
    // through each time.
    const Areas excerpts = areas();
    const QRect& rulerArea = excerpts.ruler;
    const QRect& rowsArea = excerpts.rows;
    // S102, time zoom: the column of channel names stays put when scrolling
    // horizontally. Everything tied to a time is therefore drawn only to the
    // right of it (from its divider line — that is where the playhead is at zero).
    const QRect& rulerTime = excerpts.rulerTime;
    const QRect& rowsTime = excerpts.rowsTime;

    const std::int64_t stepMs = tickMs(msPerPixel());
    const std::int64_t endMs = m_composition.length();
    const int xEnd = xOf(endMs);
    const std::int64_t windowMs = m_loop ? m_composition.overlap() : 0;

    const auto drawBackdrop = [&] {
        // --- the ticks of the ruler, with their labels
        drawRulerTicks(p, stepMs, bottom, [stepMs](std::int64_t ms) {
            // below one second of distance, with the tenth of a second
            return stepMs < 1000 ? ComposerPanel::timeText(ms)
                                    : ComposerPanel::timeText(ms).section(QLatin1Char('.'), 0, 0);
        });
        // --- the end: if it follows the last clip, a thin line; if it is set to a
        //     fixed value, a marker of its own — and the empty stretch before it hatched
        if (m_composition.lengthMs > 0)
        {
            const QColor fixed(240, 170, 60);
            const int xClips = xOf(std::min(m_composition.clipEnd(), endMs));
            if (xEnd > xClips)
            {
                QColor tick = fixed;
                tick.setAlpha(90);
                p.fillRect(QRect(xClips, kRulerHeight, xEnd - xClips, bottom - kRulerHeight),
                           QBrush(tick, Qt::BDiagPattern));
            }
            p.setPen(QPen(fixed, 2.0));
            p.drawLine(xEnd, 0, xEnd, bottom);
            p.setBrush(fixed);
            p.drawPolygon(QPolygon({QPoint(xEnd - 6, 0), QPoint(xEnd + 6, 0), QPoint(xEnd, 9)}));
            p.setBrush(Qt::NoBrush);
        }
        else
        {
            p.setPen(line);
            p.drawLine(xEnd, 0, xEnd, bottom);
        }

        // (The fade of the whole composition was shown as a wedge in the ruler until S99;
        //  since S100 the MASTER row below shows the whole curve.)

        // --- the windows of the overlap (S99, decision Patrik): with loop on, the
        //     first and the last seconds are tinted — what runs in the front one runs
        //     at the same time as what is in the rear one. A line at each boundary.
        if (windowMs > 0)
        {
            QColor tint(90, 200, 170);
            tint.setAlpha(34);
            const int xFront = xOf(windowMs);
            const int xBack = xOf(m_composition.roundTripMs());
            const int xNull = xOf(0);
            p.fillRect(QRect(xNull, 0, xFront - xNull, bottom), tint);
            p.fillRect(QRect(xBack, 0, xEnd - xBack, bottom), tint);
        }
    };

    const auto drawTopLayer = [&] {
        // --- the boundaries of the windows, above the clips: there the front one ends and the rear one begins
        if (windowMs > 0)
        {
            p.setPen(QPen(QColor(90, 200, 170, 200), 1.0, Qt::DashLine));
            const int xFront = xOf(windowMs);
            const int xBack = xOf(m_composition.roundTripMs());
            p.drawLine(xFront, 0, xFront, bottom);
            p.drawLine(xBack, 0, xBack, bottom);
        }

        // --- playhead — and in the overlap window a second, paler one at the
        //     position of the end that runs at the same time
        if (m_secondMs >= 0)
        {
            QPen second(QColor(255, 90, 70, 120), 2.0);
            if (!m_on) second.setStyle(Qt::DashLine);
            p.setPen(second);
            const int xSecond = xOf(m_secondMs);
            p.drawLine(xSecond, 0, xSecond, bottom);
        }
        const int x = xOf(position());
        QPen marker(QColor(255, 90, 70), 2.0);
        if (!m_on) marker.setStyle(Qt::DashLine);
        p.setPen(marker);
        p.drawLine(x, 0, x, bottom);
    };

    // --- first pass: the rows, below the ruler
    p.setClipRect(rowsTime);
    drawBackdrop();

    // --- channels: in the order of the file, CH1 at the top
    p.setFont(font());
    // Row -1, below the ruler: the level curve of the whole composition (S100) as
    // one clip across the whole length — drawn and operated like a clip.
    // S101: below it VISUAL (only the image) and AUDIO (only the audio), likewise.
    Channel master[kMasterRows];
    master[0].name = tr("MASTER");
    master[1].name = tr("VISUAL");
    master[2].name = tr("AUDIO");
    master[3].name = tr("KARAOKE");  // decision Patrik KS1: a — the karaoke layer
    for (int m = 0; m < kMasterRows; ++m)
        if (Clip store; clipIn(m_composition, masterOfRow(m - kMasterRows), 0, store) != nullptr)
            master[m].clips.push_back(store);
    for (int row = -kMasterRows; row < rows; ++row)
    {
        const int k = row < 0 ? masterOfRow(row) : channelOfRow(row);
        const Channel& channel =
            row < 0 ? master[row + kMasterRows] : m_composition.channels[static_cast<std::size_t>(k)];
        const int top = rowTop(row);
        const int high = rowHeight(row);  // the MASTER row is lower (M17)
        if (top + high < kRulerHeight || top > height()) continue;  // scrolled out of the window
        p.setClipRect(rowsArea);
        p.setPen(line);
        p.drawLine(0, top + high, width(), top + high);

        QColor name = text;
        if (!channel.on) name.setAlpha(110);
        p.setPen(name);
        const QString title = channel.on ? channel.name : tr("%1 (off)").arg(channel.name);
        // if the name no longer fits into the row, it is left out (decision Patrik ZO3: a)
        if (nameFits(high))
            p.drawText(QRect(8, top, kHeaderWidth - 12, high), Qt::AlignLeft | Qt::AlignVCenter,
                       fontMetrics().elidedText(title, Qt::ElideRight, kHeaderWidth - 12));

        p.setClipRect(rowsTime);
        for (int c = 0; c < static_cast<int>(channel.clips.size()); ++c)
        {
            const VisualClip& clip = channel.clips[static_cast<std::size_t>(c)];
            const QRect r = clipRectangle(row, clip);
            if (r.right() < kHeaderWidth || r.left() > width()) continue;  // scrolled out of the window
            const bool selected = k == m_channel && c == m_clip;
            const bool tone = channel.kind == ChannelKind::Audio;
            // the master rows in gray — VISUAL with a cool, AUDIO with a warm
            // tinge, like the two color series of the channels (my own choice)
            // — KARAOKE with a greenish tinge
            const QColor masterColor = k == kMasterVisual      ? QColor(84, 100, 124)
                                       : k == kMasterAudio     ? QColor(120, 100, 84)
                                       : k == kMasterKaraoke ? QColor(88, 112, 96)
                                                             : QColor(96, 100, 112);
            const QColor color = isMaster(k) ? (m_on ? masterColor : masterColor.darker(130))
                                              : channelColor(m_composition, k, m_on && channel.on && clip.on);
            p.setPen(selected ? QPen(pal.color(QPalette::Highlight), 2.0) : QPen(color.darker(150), 1.0));
            p.setBrush(color);
            // zoomed in, a clip can be many thousands of pixels wide: only what lies
            // in the window is drawn (and a bit more, for the round corners)
            p.drawRoundedRect(r.intersected(QRect(kHeaderWidth - 12, r.top(), width() - kHeaderWidth + 24,
                                                  r.height())),
                              4, 4);

            // Audio (C5): the waveform of the song — as high as the level of the
            // clip lets it be; the fades are visible on it
            const auto envelope = tone ? m_envelopes.constFind(clip.file) : m_envelopes.constEnd();
            if (envelope != m_envelopes.constEnd() && !envelope->values.empty() && envelope->msPerValue > 0 &&
                r.width() > 8 && clip.durationMs() > 0)
            {
                const double duration = static_cast<double>(clip.durationMs());
                const double half = (r.height() - 6) / 2.0;
                const double center = r.center().y() + 0.5;
                const auto values = static_cast<std::int64_t>(envelope->values.size());
                const QColor waveform(255, 255, 255, 95);
                double level = -1.0;  // not computed yet
                for (int x = std::max(r.left() + 1, kHeaderWidth - 1); x < std::min(r.right(), width()); ++x)
                {
                    const double a0 = static_cast<double>(x - r.left()) / r.width();
                    const double a1 = static_cast<double>(x + 1 - r.left()) / r.width();
                    const auto inClip = static_cast<std::int64_t>(a0 * duration);
                    // recompute the level only every four pixels
                    if (level < 0.0 || (x - r.left()) % 4 == 1) level = clip.levelAt(inClip);
                    // the largest displacement in the piece of song this pixel shows
                    const std::int64_t from = clip.songPosition(inClip) / envelope->msPerValue;
                    const std::int64_t to = std::max(
                        from + 1, clip.songPosition(static_cast<std::int64_t>(a1 * duration)) / envelope->msPerValue);
                    float peak = 0.0f;
                    for (std::int64_t i = std::max<std::int64_t>(0, from); i < std::min(to, values); ++i)
                        peak = std::max(peak, envelope->values[static_cast<std::size_t>(i)]);
                    const double high = std::max(0.5, peak * level * half);
                    p.fillRect(QRectF(x, center - high, 1.0, 2.0 * high), waveform);
                }
            }

            // A loop (S109): instead of a waveform a dashed line at each position
            // where it starts over — only as long as the lines do not run
            // together
            if (tone && isLoop(clip.file) && r.width() > 8)
            {
                const std::int64_t pass = songLength(clip.file);
                if (pass > 0 && static_cast<double>(pass) / msPerPixel() >= 6.0)
                {
                    p.setPen(QPen(QColor(255, 255, 255, 150), 1.0, Qt::DashLine));
                    for (std::int64_t inClip = pass - clip.onsetMs % pass; inClip < clip.durationMs();
                         inClip += pass)
                    {
                        const int x = xOf(clip.startMs + inClip);
                        if (x >= kHeaderWidth && x <= width()) p.drawLine(x, r.top() + 2, x, r.bottom() - 1);
                    }
                }
            }

            // the level curve: height in the clip = level
            if (!clip.isFullLevel() && r.width() > 8 && clip.durationMs() > 0)
            {
                QPainterPath curve;
                // only the visible segment of the clip, so that the curve stays fine
                // when zoomed in too — fully in the window: from 0 to 1
                const int viewLeft = std::max(r.left(), kHeaderWidth - 4);
                const int viewRight = std::min(r.left() + r.width(), width() + 4);
                const double a0 = static_cast<double>(viewLeft - r.left()) / r.width();
                const double a1 = static_cast<double>(viewRight - r.left()) / r.width();
                const int samplePoints = std::clamp((viewRight - viewLeft) / 3, 8, 200);
                for (int i = 0; i <= samplePoints; ++i)
                {
                    const double share = a0 + (a1 - a0) * static_cast<double>(i) / samplePoints;
                    const double level = clip.levelAt(
                        static_cast<std::int64_t>(share * static_cast<double>(clip.durationMs())));
                    const QPointF point(r.left() + share * r.width(),
                                        r.bottom() - 1 - level * (r.height() - 3));
                    if (i == 0)
                        curve.moveTo(point);
                    else
                        curve.lineTo(point);
                }
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(255, 255, 255, 170), 1.2));
                p.drawPath(curve);
            }

            // the part the Curve Editor is attached to: a line at the bottom of the clip
            if (selected && hasPart(clip, m_part))
            {
                const Area range = rangeOf(clip, m_part);
                const int x0 = std::max(r.left() + 1, xOf(clip.startMs + range.fromMs));
                const int x1 = std::min(r.right() - 1, xOf(clip.startMs + range.toMs));
                if (x1 > x0) p.fillRect(QRect(x0, r.bottom() - 3, x1 - x0, 3), QColor(255, 220, 120));
            }

            p.setPen(Qt::white);
            // the name stays at the left border of the window when the start of
            // the clip is scrolled out (my own choice, S102)
            QRect nameField = r.adjusted(6, 0, -4, 0);
            nameField.setLeft(std::max(r.left(), kHeaderWidth) + 6);
            // the gain of an audio clip as a marker on the right in the clip (S126, G2 a) —
            // staying at the right border of the window when the end is scrolled out
            if (tone && clip.gainDb != 0.0 && nameFits(r.height()))
            {
                const QString gainMarker = ComposerPanel::gainText(clip.gainDb);
                const int totalWidth = fontMetrics().horizontalAdvance(gainMarker) + 10;
                const int right = std::min(r.right(), width()) - 4;
                const QRect marker(right - totalWidth, r.center().y() - fontMetrics().height() / 2 - 1, totalWidth,
                                  fontMetrics().height() + 2);
                if (marker.left() > nameField.left() + 24)
                {
                    p.setBrush(QColor(0, 0, 0, 70));
                    p.setPen(QPen(QColor(255, 255, 255, 170), 1.0));
                    p.drawRoundedRect(marker, 3, 3);
                    p.setPen(Qt::white);
                    p.drawText(marker, Qt::AlignCenter, gainMarker);
                    nameField.setRight(marker.left() - 6);
                }
            }
            if (nameFits(r.height()))
            {
                // switched off (S126, D1 c): pale text and "(off)", as on the channel
                const QString clipName = QFileInfo(clip.file).completeBaseName();
                if (!clip.on) p.setPen(QColor(255, 255, 255, 140));
                p.drawText(nameField, Qt::AlignLeft | Qt::AlignVCenter,
                           fontMetrics().elidedText(clip.on ? clipName : tr("%1 (off)").arg(clipName),
                                                    Qt::ElideRight, std::max(0, nameField.width())));
            }

            // Handles of the fades (C4), only while editing: at the top of the clip one
            // square each for the length; on the clicked clip the Bézier handles
            if (m_edit && curvePointsDraggable())
            {
                for (const bool fadeIn : {true, false})
                {
                    const QPoint grip = fadeHandle(k, c, fadeIn);
                    if (grip.x() < 0) continue;
                    p.setPen(QPen(QColor(30, 30, 30), 1.0));
                    p.setBrush(Qt::white);
                    p.drawRect(QRect(grip.x() - 3, grip.y() - 3, 7, 7));
                    if (!selected) continue;
                    const QPoint a1 = bezierHandle(k, c, fadeIn, 0);
                    const QPoint a2 = bezierHandle(k, c, fadeIn, 1);
                    if (a1.x() < 0) continue;
                    // the levers: from the foot of the fade (level zero) to the first handle,
                    // from its head (base level) to the second — the fade-out runs
                    // backward, its foot is on the right
                    QRect br;
                    int x0 = 0;
                    int x1 = 0;
                    Fades b;
                    if (!fadeRange(k, c, fadeIn, &br, &x0, &x1, &b)) continue;
                    const int bottom0 = r.bottom() - 1;
                    const int top0 =
                        r.bottom() - 1 - static_cast<int>(clip.baseLevel * (r.height() - 3) + 0.5);
                    p.setPen(QPen(QColor(255, 220, 120), 1.0));
                    p.drawLine(QPoint(fadeIn ? x0 : x1, bottom0), a1);
                    p.drawLine(QPoint(fadeIn ? x1 : x0, top0), a2);
                    p.setBrush(QColor(255, 220, 120));
                    p.drawEllipse(a1, 4, 4);
                    p.drawEllipse(a2, 4, 4);
                }
                // Handles of the segments: a diamond in the center (move), one line
                // each at the edges (extent)
                p.setPen(QPen(QColor(30, 30, 30), 1.0));
                p.setBrush(Qt::white);
                for (int s = 0; s < static_cast<int>(clip.pieces.size()); ++s)
                {
                    const QPoint center = segmentHandle(k, c, s, 0);
                    if (center.x() < 0) continue;
                    p.drawPolygon(QPolygon({QPoint(center.x(), center.y() - 4), QPoint(center.x() + 4, center.y()),
                                            QPoint(center.x(), center.y() + 4), QPoint(center.x() - 4, center.y())}));
                    for (const int side : {-1, 1})
                    {
                        const QPoint edge = segmentHandle(k, c, s, side);
                        if (edge.x() >= 0) p.drawRect(QRect(edge.x() - 1, edge.y() - 4, 3, 8));
                    }
                }
                p.setBrush(Qt::NoBrush);
            }
        }
    }
    p.setClipRect(rowsArea);
    p.setPen(line);
    p.drawLine(kHeaderWidth - 1, 0, kHeaderWidth - 1, bottom);

    // --- a drag from outside: the row it drops into, and the position
    if (m_dropPlace.x() >= 0 && rowAt(m_dropPlace.y()) >= 0)
    {
        const int k = channelAt(m_dropPlace.y());
        const int row = k >= 0 ? k : rows;  // below the last row: a new channel
        const QRect target(kHeaderWidth, rowTop(row), width() - kHeaderWidth, rowHeight(row));
        // The shadow (request Patrik S98): each clip where it would land —
        // with its start as a line. If nothing drops here (a row of the other
        // kind), the row stays dark.
        const std::vector<Shadow> shadow = dropShadows(m_dropPlace, m_dropFiles, m_dropModifiers);
        if (!shadow.empty())
        {
            QColor bright = pal.color(QPalette::Highlight);
            bright.setAlpha(40);
            p.fillRect(target, bright);
        }
        p.setClipRect(rowsTime);
        for (const Shadow& s : shadow)
        {
            VisualClip ghost;
            ghost.startMs = s.startMs;
            ghost.endMs = s.endMs;
            const QRect r = clipRectangle(s.channel, ghost);  // row = channel, also for the new one below the last
            // the color of the target channel — below the last row the one the new channel would get
            QColor color = s.channel < rows
                               ? channelColor(m_composition, s.channel, true)
                               : drawColor(m_composition.freeColor(m_dropAudio ? ChannelKind::Audio
                                                                                 : ChannelKind::Visual),
                                              true);
            color.setAlpha(120);
            p.setBrush(color);
            p.setPen(QPen(pal.color(QPalette::Highlight), 1.0, Qt::DashLine));
            p.drawRoundedRect(r, 4, 4);
            p.setBrush(Qt::NoBrush);
        }
        if (!shadow.empty())
        {
            const int xShadow = xOf(shadow.front().startMs);
            p.setPen(QPen(pal.color(QPalette::Highlight), 2.0));
            p.drawLine(xShadow, target.top(), xShadow, target.bottom());
        }
        p.setClipRect(rowsArea);
        if (k < 0 && !shadow.empty())
        {
            p.setPen(text);
            p.drawText(QRect(8, target.top(), kHeaderWidth - 12, target.height()),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       m_dropAudio ? tr("New audio channel") : tr("New channel"));
        }
    }

    // --- the insert marker (S98): its row slightly highlighted, a line with a
    //     triangle at its head — "Paste" places the start there
    if (m_edit && m_markerChannel >= 0 && m_markerChannel < rows)
    {
        const int top = rowTop(m_markerChannel);
        const int high = rowHeight(m_markerChannel);
        QColor row = pal.color(QPalette::Highlight);
        row.setAlpha(28);
        p.fillRect(QRect(0, top, width(), high), row);
        p.setClipRect(rowsTime);
        const int xMarker = xOf(m_markerMs);
        const QColor color = pal.color(QPalette::Highlight);
        p.setPen(QPen(color, 2.0));
        p.drawLine(xMarker, top, xMarker, top + high);
        p.setBrush(color);
        p.drawPolygon(QPolygon({QPoint(xMarker - 5, top), QPoint(xMarker + 5, top), QPoint(xMarker, top + 7)}));
        p.setBrush(Qt::NoBrush);
        p.setClipRect(rowsArea);
    }

    // --- a channel is being dragged by its name (S100): its row highlighted, a
    //     line at the edge of the row where it lands
    if (m_channelDrag >= 0 && m_channelTarget >= 0 && m_channelDrag < rows)
    {
        QColor bright = pal.color(QPalette::Highlight);
        bright.setAlpha(45);
        p.fillRect(QRect(0, rowTop(m_channelDrag), width(), rowHeight(m_channelDrag)), bright);
        if (m_channelTarget != m_channelDrag)
        {
            // dragged down it lands BELOW the target row, dragged up above it
            const int y = rowTop(m_channelTarget + (m_channelTarget > m_channelDrag ? 1 : 0));
            p.setPen(QPen(pal.color(QPalette::Highlight), 3.0));
            p.drawLine(0, y, width(), y);
        }
    }
    p.setClipRect(rowsTime);
    drawTopLayer();

    // --- second pass: the ruler, above everything that has scrolled below it
    p.setClipRect(rulerArea);
    p.fillRect(rulerArea, pal.color(QPalette::AlternateBase));
    p.setClipRect(rulerTime);
    drawBackdrop();
    p.setClipRect(rulerArea);
    p.setPen(line);
    p.drawLine(kHeaderWidth - 1, 0, kHeaderWidth - 1, bottom);
    p.setClipRect(rulerTime);
    drawTopLayer();
}

void Timeline::setEditing(bool on)
{
    if (on == m_edit) return;
    abortDrag();
    m_edit = on;
    if (!on) unsetCursor();
    if (!on) m_markerChannel = -1;  // the insert marker exists only while editing
    updateGeometry();
    adjustScrolling();
    update();
}

void Timeline::showEdited(const Composition& composition)
{
    m_handle = Handle::None;
    m_dragRunning = false;
    m_composition = composition;
    setLength(displayLength(composition));
    setPositionSilently(std::min(position(), composition.length()));
    if (selection() == nullptr)  // the clip no longer exists
    {
        m_channel = -1;
        m_clip = -1;
    }
    if (m_markerChannel >= static_cast<int>(composition.channels.size())) m_markerChannel = -1;
    updateGeometry();
    adjustScrolling();
    update();
    Q_EMIT selectionChanged();  // even with the same selection: the clip can have new times
}

std::int64_t Timeline::snap(std::int64_t timeMs, const Composition& in, int exceptChannel,
                              int exceptClip) const
{
    // eight pixels are this many milliseconds
    const std::int64_t isClose =
        length() > 0 ? static_cast<std::int64_t>(8.0 * msPerPixel())
                       : 0;
    std::int64_t best = -1;
    std::int64_t distance = isClose + 1;
    const auto check = [&](std::int64_t edge) {
        const std::int64_t a = edge > timeMs ? edge - timeMs : timeMs - edge;
        if (a < distance)
        {
            distance = a;
            best = edge;
        }
    };
    for (int k = 0; k < static_cast<int>(in.channels.size()); ++k)
    {
        const auto& clips = in.channels[static_cast<std::size_t>(k)].clips;
        for (int c = 0; c < static_cast<int>(clips.size()); ++c)
        {
            if (k == exceptChannel && c == exceptClip) continue;
            check(clips[static_cast<std::size_t>(c)].startMs);
            check(clips[static_cast<std::size_t>(c)].endMs);
        }
    }
    check(position());
    if (best >= 0) return best;
    const auto grid = static_cast<std::int64_t>(in.gridSeconds * 1000.0 + 0.5);
    if (grid <= 0) return timeMs;
    return (timeMs + grid / 2) / grid * grid;
}

QPoint Timeline::segmentHandle(int channel, int clip, int piece, int which) const
{
    Clip store;
    const Clip* pointer = clipIn(m_composition, channel, clip, store);
    if (pointer == nullptr) return {-1, -1};
    const VisualClip& c = *pointer;
    if (piece < 0 || piece >= static_cast<int>(c.pieces.size())) return {-1, -1};
    const QRect r = clipRectangle(rowOf(channel), c);  // row = channel (CH1 at the top)
    if (r.width() < 24) return {-1, -1};     // too narrow for handles
    // where the segment currently lies — compressed if there is not enough space
    const Area b = c.distribution().pieces[static_cast<std::size_t>(piece)];
    const int x0 = xOf(c.startMs + b.fromMs);
    const int x1 = xOf(c.startMs + b.toMs);
    if (which == 0) return {(x0 + x1) / 2, r.top() + 5};
    if (x1 - x0 < 28) return {-1, -1};  // the edges would lie on the diamond
    return {which < 0 ? x0 : x1, r.top() + 5};
}

Timeline::Handle Timeline::gripAt(QPoint place, int* channel, int* clip, int* piece) const
{
    *channel = -1;
    *clip = -1;
    if (piece != nullptr) *piece = -1;
    const int row = rowAt(place.y());
    if (row == kNoRow) return Handle::None;  // the ruler
    if (place.x() < kHeaderWidth) return Handle::None; // the column of channel names covers what scrolls below it
    // the row below the ruler: the curve of the whole composition (S100) — a
    // clip across the whole length, with the handles of the curve, without edges
    // (S101: four such rows — MASTER, VISUAL, AUDIO, KARAOKE)
    const bool total = row < 0;
    if (!total && row >= static_cast<int>(m_composition.channels.size())) return Handle::None;
    const int k = total ? masterOfRow(row) : channelOfRow(row);
    std::vector<Clip> one;
    if (Clip store; total && clipIn(m_composition, k, 0, store) != nullptr) one.push_back(store);
    const auto& clips = total ? one : m_composition.channels[static_cast<std::size_t>(k)].clips;
    for (int c = 0; c < static_cast<int>(clips.size()); ++c)
    {
        const QRect r = clipRectangle(row, clips[static_cast<std::size_t>(c)]);
        if (!r.contains(place)) continue;
        *channel = k;
        *clip = c;
        // Fades (C4): first the Bézier handles of the clicked clip, then the
        // handles at the top of the clip — they take priority over the edges
        const auto isClose = [&place](QPoint p) { return p.x() >= 0 && (place - p).manhattanLength() <= 8; };
        // in rows that are too low there are no curve points to grab (ZO3)
        const bool points = curvePointsDraggable();
        if (points && k == m_channel && c == m_clip)
        {
            if (isClose(bezierHandle(k, c, true, 0))) return Handle::BezierIn1;
            if (isClose(bezierHandle(k, c, true, 1))) return Handle::BezierIn2;
            if (isClose(bezierHandle(k, c, false, 0))) return Handle::BezierOut1;
            if (isClose(bezierHandle(k, c, false, 1))) return Handle::BezierOut2;
        }
        if (points && place.y() <= r.top() + 11)
        {
            // Segments (C4 part 2): the diamond in the center takes priority, then the
            // fades, last the edges of the segments
            const int pieces = static_cast<int>(clips[static_cast<std::size_t>(c)].pieces.size());
            const auto hits = [&](int which, Handle grip) {
                for (int s = 0; s < pieces; ++s)
                {
                    if (!isClose(segmentHandle(k, c, s, which))) continue;
                    if (piece != nullptr) *piece = s;
                    return grip;
                }
                return Handle::None;
            };
            if (hits(0, Handle::SegmentPlacement) != Handle::None) return Handle::SegmentPlacement;
            if (isClose(fadeHandle(k, c, true))) return Handle::FadeIn;
            if (isClose(fadeHandle(k, c, false))) return Handle::FadeOut;
            if (hits(-1, Handle::SegmentLeft) != Handle::None) return Handle::SegmentLeft;
            if (hits(1, Handle::SegmentRight) != Handle::None) return Handle::SegmentRight;
        }
        // The curve of the composition cannot be moved. Its right edge is the end of
        // the composition: if that is fixed (Fixed end), it can be dragged here
        // (request Patrik S100) — otherwise it follows the last clip. Only on the
        // MASTER row — VISUAL and AUDIO have no edge (S101).
        if (total)
            return k == kMaster && m_composition.lengthMs > 0 && r.right() - place.x() <= 6 ? Handle::EdgeRight
                                                                                         : Handle::None;
        // Edges: the outer six pixels — on narrow clips only on the right
        if (r.width() > 16 && place.x() - r.left() <= 6) return Handle::EdgeLeft;
        if (r.right() - place.x() <= 6) return Handle::EdgeRight;
        return Handle::Move;
    }
    return Handle::None;
}

bool Timeline::fadeRange(int channel, int clip, bool fadeIn, QRect* clipRect, int* x0, int* x1,
                               Fades* fades) const
{
    Clip store;
    const Clip* pointer = clipIn(m_composition, channel, clip, store);
    if (pointer == nullptr) return false;
    const VisualClip& c = *pointer;
    // The length can be dragged on every fade — also on one whose shape has points
    // of its own (then `fades` stays without a shape for this side).
    (void)readFades(c, *fades);
    *clipRect = clipRectangle(rowOf(channel), c);  // row = channel (CH1 at the top)
    if (clipRect->width() < 24) return false;  // too narrow for handles
    // where the fade currently lies — compressed if there is not enough space
    const Distribution v = c.distribution();
    const Area& range = fadeIn ? v.in : v.out;
    *x0 = xOf(c.startMs + range.fromMs);
    *x1 = xOf(c.startMs + range.toMs);
    return true;
}

QPoint Timeline::fadeHandle(int channel, int clip, bool fadeIn) const
{
    QRect r;
    int x0 = 0;
    int x1 = 0;
    Fades b;
    if (!fadeRange(channel, clip, fadeIn, &r, &x0, &x1, &b)) return {-1, -1};
    return {std::clamp(fadeIn ? x1 : x0, r.left() + 4, r.right() - 4), r.top() + 5};
}

QPoint Timeline::bezierHandle(int channel, int clip, bool fadeIn, int nr) const
{
    QRect r;
    int x0 = 0;
    int x1 = 0;
    Fades b;
    if (!fadeRange(channel, clip, fadeIn, &r, &x0, &x1, &b)) return {-1, -1};
    Clip store;
    const VisualClip& c = *clipIn(m_composition, channel, clip, store);  // it exists: `fadeRange`
    // Handles here only for a fade with ONE Bézier section; a shape with points
    // of its own belongs in the Curve Editor
    const ClipFade& fade = fadeIn ? c.in : c.out;
    if (fade.durationMs <= 0 || !simple(fade.shape) ||
        fade.shape.points.front().shape != CurveShape::Bezier || x1 - x0 < 8)
        return {-1, -1};
    const BezierHandles& g = fade.shape.points.front().bezier;
    const double bx = g[static_cast<std::size_t>(nr * 2)];
    const double by = g[static_cast<std::size_t>(nr * 2 + 1)];
    // the fade-out is the same shape, read backward (mirrored at the y axis)
    const double x = fadeIn ? bx : 1.0 - bx;
    const double level = by * c.baseLevel;
    return {x0 + static_cast<int>(x * (x1 - x0) + 0.5),
            r.bottom() - 1 - static_cast<int>(level * (r.height() - 3) + 0.5)};
}

void Timeline::setFadeShape(int channel, int clip, bool fadeIn, CurveShape shape)
{
    if (!m_edit || !m_loaded) return;
    QRect r;
    int x0 = 0;
    int x1 = 0;
    Fades b;
    if (!fadeRange(channel, clip, fadeIn, &r, &x0, &x1, &b)) return;
    Composition fresh = m_composition;
    Clip store;
    VisualClip c = *clipIn(fresh, channel, clip, store);  // it exists: `fadeRange`
    // only this side: the other keeps its shape, even one with points of its own
    ClipFade& fade = fadeIn ? c.in : c.out;
    const BezierHandles grips =
        simple(fade.shape) ? fade.shape.points.front().bezier : kDefaultBezier;
    fade.shape = simpleFade(shape, grips);
    if (fade.durationMs <= 0) fade.durationMs = std::min<std::int64_t>(2000, c.durationMs() / 4);
    writeClip(fresh, channel, clip, c);
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Change fade shape"));
}

void Timeline::setFadePreset(int channel, int clip, bool fadeIn, const QString& name)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    Clip store;
    const Clip* pointer = clipIn(fresh, channel, clip, store);
    if (pointer == nullptr) return;
    LevelShape shape;
    if (!formpresets::load(formpresets::find(ShapeKind::Fade, name).filePath, ShapeKind::Fade, shape)) return;
    VisualClip c = *pointer;
    ClipFade& fade = fadeIn ? c.in : c.out;
    fade.shape = shape;
    if (fade.durationMs <= 0) fade.durationMs = std::min<std::int64_t>(2000, c.durationMs() / 4);
    writeClip(fresh, channel, clip, c);
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Change fade shape"));
}

void Timeline::setSegmentPreset(int channel, int clip, int piece, const QString& name)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    Clip store;
    const Clip* pointer = clipIn(fresh, channel, clip, store);
    if (pointer == nullptr) return;
    VisualClip c = *pointer;
    if (piece < 0 || piece >= static_cast<int>(c.pieces.size())) return;
    LevelShape shape;
    if (!formpresets::load(formpresets::find(ShapeKind::Piece, name).filePath, ShapeKind::Piece, shape)) return;
    c.pieces[static_cast<std::size_t>(piece)].shape = shape;
    writeClip(fresh, channel, clip, c);
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Change shape curve"));
}

void Timeline::setPart(Part part)
{
    if (part == m_part) return;
    m_part = part;
    update();
}

void Timeline::openCurve(int channel, int clip, Part part)
{
    Clip store;
    const Clip* pointer = m_loaded ? clipIn(m_composition, channel, clip, store) : nullptr;
    if (pointer == nullptr) return;
    if (!hasPart(*pointer, part))
    {
        // a fade that does not exist yet is created here — otherwise there would be nothing to draw
        if (!m_edit || (part.kind != PartKind::In && part.kind != PartKind::Off)) return;
        Composition fresh = m_composition;
        VisualClip c = *pointer;
        (part.kind == PartKind::In ? c.in : c.out).durationMs = std::min<std::int64_t>(2000, c.durationMs() / 4);
        writeClip(fresh, channel, clip, c);
        apply(fresh, channel, clip);
        Q_EMIT edited(fresh, tr("Add fade"));
    }
    else if (channel != m_channel || clip != m_clip)
    {
        m_channel = channel;
        m_clip = clip;
        update();
        Q_EMIT selectionChanged();
    }
    Q_EMIT openCurveRequested(part);
}

void Timeline::addSegment(int channel, int clip, std::int64_t timeInClipMs)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    Clip store;
    const Clip* pointer = clipIn(fresh, channel, clip, store);
    if (pointer == nullptr) return;
    VisualClip c = *pointer;
    const int piece = insertSegment(c, timeInClipMs);
    writeClip(fresh, channel, clip, c);
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Add shape"));
    Q_EMIT openCurveRequested({PartKind::Segment, piece});
}

void Timeline::removeSegment(int channel, int clip, int piece)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    Clip store;
    const Clip* pointer = clipIn(fresh, channel, clip, store);
    if (pointer == nullptr) return;
    VisualClip c = *pointer;
    if (!deleteSegment(c, piece)) return;
    writeClip(fresh, channel, clip, c);
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Delete shape"));
}

void Timeline::resetGain(int channel, int clip)
{
    if (!m_edit || !m_loaded || isMaster(channel)) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    Channel& k = fresh.channels[static_cast<std::size_t>(channel)];
    if (k.kind != ChannelKind::Audio || clip < 0 || clip >= static_cast<int>(k.clips.size())) return;
    Clip& c = k.clips[static_cast<std::size_t>(clip)];
    if (c.gainDb == 0.0) return;
    c.gainDb = 0.0;
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Reset gain"));
}

void Timeline::toggleClip(int channel, int clip, bool on)
{
    if (!m_edit || !m_loaded || isMaster(channel)) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    Channel& k = fresh.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return;
    Clip& c = k.clips[static_cast<std::size_t>(clip)];
    if (c.on == on) return;
    c.on = on;
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, on ? tr("Enable clip") : tr("Disable clip"));
}

void Timeline::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!m_loaded || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    int channel = -1;
    int clip = -1;
    (void)gripAt(place, &channel, &clip);
    if (clip < 0) return;
    // the first click of the double-click has prepared a drag — it does not count
    abortDrag();
    Clip store;
    const VisualClip& c = *clipIn(m_composition, channel, clip, store);  // `gripAt` has found it
    const Part part = partAt(c, positionOf(place.x()) - c.startMs);
    if (part.kind != PartKind::None) openCurve(channel, clip, part);
}

void Timeline::mousePressEvent(QMouseEvent* event)
{
    rememberButton(true);  // for that long the excerpt does not follow (ZO6)
    // Panning (S102, decision Patrik ZO7: a): the middle mouse button drags the
    // excerpt — not in the middle of another drag
    if (m_loaded && event->button() == Qt::MiddleButton && m_handle == Handle::None && !m_isDragging &&
        m_channelDrag < 0)
    {
        beginPanning(event->position().toPoint());
        return;
    }
    if (!m_loaded || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    if (place.y() < kRulerHeight)
    {
        m_isDragging = true;
        // above the column of channel names: the first visible position
        Q_EMIT jump(positionOf(std::max(place.x(), kHeaderWidth)));
        return;
    }
    // By its name (left column) a channel can be dragged to another place (S100,
    // decision Patrik V1 a) — it is prepared here, dragged only once the mouse
    // moves.
    if (m_edit && place.x() < kHeaderWidth && channelAt(place.y()) >= 0)
    {
        m_channelDrag = channelAt(place.y());
        m_channelTarget = -1;
        m_channelDragStart = place;
    }
    int channel = -1;
    int clipIndex = -1;
    int piece = -1;
    const Handle grip = gripAt(place, &channel, &clipIndex, &piece);
    if (m_edit && grip != Handle::None)
    {
        m_handle = grip;
        m_dragSegment = piece;
        m_dragRunning = false;
        m_dragStart = place;
        m_dragChannel = channel;
        m_dragClip = clipIndex;
        m_beforeDrag = m_composition;
        Clip store;
        m_dragOffsetMs = positionOf(place.x()) - clipIn(m_composition, channel, clipIndex, store)->startMs;
    }
    // A free position in a channel row: from now on the insert marker is there
    // (decision Patrik S98) — snapped like a clip, Alt free.
    if (m_edit && grip == Handle::None && clipIndex < 0 && place.x() >= kHeaderWidth)
    {
        if (const int row = channelAt(place.y()); row >= 0)
        {
            std::int64_t position = positionOf(place.x());
            if (!(event->modifiers() & Qt::AltModifier)) position = snap(position, m_composition, -1, -1);
            m_markerChannel = row;
            m_markerMs = position;
            m_channel = -1;
            m_clip = -1;
            update();
            Q_EMIT selectionChanged();
            return;
        }
    }
    if (channel == m_channel && clipIndex == m_clip) return;
    m_channel = channel;
    m_clip = clipIndex;
    update();
    Q_EMIT selectionChanged();
}

void Timeline::dragTo(QPoint place, Qt::KeyboardModifiers keys)
{
    // decision Patrik S95: stop without a key, Ctrl shortens, Ctrl+Shift pushes
    const Collision impulse = !(keys & Qt::ControlModifier) ? Collision::Hold
                        : (keys & Qt::ShiftModifier)  ? Collision::Move
                                                        : Collision::Shorten;
    const bool free = (keys & Qt::AltModifier) != 0;
    const auto snapped = [&](std::int64_t time) {
        return free ? time : snap(time, m_beforeDrag, m_dragChannel, m_dragClip);
    };
    Clip store;
    const Clip* pointer = clipIn(m_beforeDrag, m_dragChannel, m_dragClip, store);
    if (pointer == nullptr) return;
    const VisualClip& old = *pointer;
    const std::int64_t mouse = positionOf(place.x());

    m_composition = m_beforeDrag;
    int slot = -1;
    int target = m_dragChannel;
    switch (m_handle)
    {
        case Handle::Move:
        {
            // the row under the mouse: the clip changes the channel — only to
            // one of its kind (image to image, audio to audio)
            const int rows = static_cast<int>(m_beforeDrag.channels.size());
            const int underMouse = rowAt(place.y());
            const int row = std::clamp(underMouse, 0, rows - 1);
            if (underMouse >= 0 &&
                m_beforeDrag.channels[static_cast<std::size_t>(channelOfRow(row))].kind ==
                    m_beforeDrag.channels[static_cast<std::size_t>(m_dragChannel)].kind)
                target = channelOfRow(row);
            // either the start or the end may snap — whichever is less far away
            const std::int64_t request = mouse - m_dragOffsetMs;
            const std::int64_t front = snapped(request);
            const std::int64_t back = snapped(request + old.durationMs()) - old.durationMs();
            const auto path = [request](std::int64_t s) { return s > request ? s - request : request - s; };
            slot = shiftClip(m_composition, m_dragChannel, m_dragClip, target,
                                 path(back) < path(front) ? back : front, impulse);
            break;
        }
        case Handle::EdgeLeft:
            slot = dragEdge(m_composition, m_dragChannel, m_dragClip, true, snapped(mouse), impulse);
            break;
        case Handle::EdgeRight:
            if (m_dragChannel == kMaster)
            {
                // the right edge of the MASTER row: the fixed end of the composition
                m_composition.lengthMs = std::max<std::int64_t>(100, snapped(mouse));
                slot = m_dragClip;
                break;
            }
            slot = dragEdge(m_composition, m_dragChannel, m_dragClip, false, snapped(mouse), impulse);
            break;
        case Handle::FadeIn:
        case Handle::FadeOut:
        case Handle::BezierIn1:
        case Handle::BezierIn2:
        case Handle::BezierOut1:
        case Handle::BezierOut2:
        {
            // Decision Patrik S96: changing a compressed part by hand means first
            // making the visible state permanent — after that only what is grabbed
            // moves
            VisualClip fixed = old;
            bakeLength(fixed);
            const std::int64_t duration = fixed.durationMs();
            // the length: only the duration changes, the shape stays — even one with points of its own
            if (m_handle == Handle::FadeIn)
                fixed.in.durationMs = std::clamp<std::int64_t>(
                    snapped(mouse) - old.startMs, 0, std::max<std::int64_t>(0, duration - fixed.out.durationMs));
            else if (m_handle == Handle::FadeOut)
                fixed.out.durationMs = std::clamp<std::int64_t>(
                    old.endMs - snapped(mouse), 0, std::max<std::int64_t>(0, duration - fixed.in.durationMs));
            else
            {
                // a Bézier handle: its position in the rectangle of the fade, 0…1 each
                const bool fadeIn = m_handle == Handle::BezierIn1 || m_handle == Handle::BezierIn2;
                const std::size_t nr = (m_handle == Handle::BezierIn2 || m_handle == Handle::BezierOut2) ? 1 : 0;
                const QRect r = clipRectangle(rowOf(m_dragChannel), old);
                const Distribution v = fixed.distribution();
                const Area& range = fadeIn ? v.in : v.out;
                const int x0 = xOf(old.startMs + range.fromMs);
                const int x1 = xOf(old.startMs + range.toMs);
                const double x = std::clamp(static_cast<double>(place.x() - x0) / std::max(1, x1 - x0), 0.0, 1.0);
                const double height = std::max(1.0, fixed.baseLevel * (r.height() - 3));
                const double level =
                    std::clamp(static_cast<double>(r.bottom() - 1 - place.y()) / height, 0.0, 1.0);
                LevelShape& shape = (fadeIn ? fixed.in : fixed.out).shape;
                if (!simple(shape)) return;
                BezierHandles& g = shape.points.front().bezier;
                g[nr * 2] = fadeIn ? x : 1.0 - x;  // the fade-out runs backward
                g[nr * 2 + 1] = level;
            }
            writeClip(m_composition, m_dragChannel, m_dragClip, fixed);
            slot = m_dragClip;
            break;
        }
        case Handle::SegmentPlacement:
        case Handle::SegmentLeft:
        case Handle::SegmentRight:
        {
            // Both first make the visible state permanent (decision Patrik S96) and
            // stop at the neighbors: a drag never leads into compression.
            VisualClip fixed = old;
            const std::int64_t inClip = snapped(mouse) - old.startMs;
            if (m_handle == Handle::SegmentPlacement)
            {
                if (!moveSegment(fixed, m_dragSegment, inClip)) return;
            }
            else
            {
                // the center stays: the distance of the mouse to the center is half the extent
                const Area now = rangeOf(old, {PartKind::Segment, m_dragSegment});
                const std::int64_t center = (now.fromMs + now.toMs) / 2;
                const std::int64_t half = inClip > center ? inClip - center : center - inClip;
                if (!setSegmentExtent(fixed, m_dragSegment, 2 * half)) return;
            }
            writeClip(m_composition, m_dragChannel, m_dragClip, fixed);
            slot = m_dragClip;
            break;
        }
        case Handle::None:
            return;
    }
    m_channel = target;
    m_clip = slot;
    // during a drag the length of the axis stays as it was: if the scale changed under the
    // mouse, the clip would run away from it. It is measured again on release.
    update();
}

void Timeline::abortDrag()
{
    m_channelDrag = -1;  // a channel that is currently being dragged by its name also stays where it was
    m_channelTarget = -1;
    if (m_handle == Handle::None) return;
    if (m_dragRunning)
    {
        m_composition = m_beforeDrag;
        m_channel = m_dragChannel;
        m_clip = m_dragClip;
        setLength(displayLength(m_composition));
        adjustScrolling();
    }
    m_handle = Handle::None;
    m_dragRunning = false;
    update();
}

void Timeline::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (isPanning())
    {
        panTo(place);
        return;
    }
    // the time under the cursor while it is in the ruler (request Patrik S98)
    if (m_loaded && place.y() < kRulerHeight && place.x() >= kHeaderWidth)
        QToolTip::showText(event->globalPosition().toPoint(), ComposerPanel::timeText(positionOf(place.x())), this,
                           QRect(place.x(), 0, 1, kRulerHeight));
    if (m_isDragging)
    {
        Q_EMIT jump(positionOf(std::max(place.x(), kHeaderWidth)));
        return;
    }
    if (m_channelDrag >= 0 && (event->buttons() & Qt::LeftButton))
    {
        // a channel is being dragged by its name: it would drop on the row under the mouse
        if (m_channelTarget < 0 && (place - m_channelDragStart).manhattanLength() < 4) return;
        const int rows = static_cast<int>(m_composition.channels.size());
        // above the first channel (master rows, ruler): to the first place
        m_channelTarget = std::clamp(rowAt(place.y()), 0, std::max(0, rows - 1));
        setCursor(Qt::ClosedHandCursor);
        update();
        return;
    }
    if (m_handle != Handle::None && (event->buttons() & Qt::LeftButton))
    {
        if (!m_dragRunning && (place - m_dragStart).manhattanLength() < 4) return;
        m_dragRunning = true;
        dragTo(place, event->modifiers());
        return;
    }
    if (m_edit && m_loaded)
    {
        int channel = -1;
        int clip = -1;
        const Handle grip = gripAt(place, &channel, &clip);
        if (place.x() < kHeaderWidth && channelAt(place.y()) >= 0)
            setCursor(Qt::OpenHandCursor);  // on the channel name: the channel can be moved
        else if (grip == Handle::EdgeLeft || grip == Handle::EdgeRight)
            setCursor(Qt::SizeHorCursor);
        else if (grip != Handle::None && grip != Handle::Move)
            setCursor(Qt::PointingHandCursor);  // a handle of the fade
        else
            unsetCursor();
    }
}

void Timeline::mouseReleaseEvent(QMouseEvent* event)
{
    rememberButton(event->buttons() != Qt::NoButton);
    if (isPanning())
    {
        if (event->button() != Qt::MiddleButton) return;  // a different button: the panning continues
        finishPanning();
        return;
    }
    m_isDragging = false;
    if (m_channelDrag >= 0)
    {
        // the channel drops into its new place — without movement it was just a click
        const int from = m_channelDrag;
        const int to = m_channelTarget;
        m_channelDrag = -1;
        m_channelTarget = -1;
        unsetCursor();
        update();
        if (to >= 0 && to != from) shiftChannel(from, to);
    }
    if (m_handle == Handle::None) return;
    const Handle grip = m_handle;
    const bool dragged = m_dragRunning;
    m_handle = Handle::None;
    m_dragRunning = false;
    if (!dragged) return;
    setLength(displayLength(m_composition));
    adjustScrolling();
    update();
    if (same(m_composition, m_beforeDrag)) return;
    Q_EMIT selectionChanged();  // the clip has new times
    QString what = tr("Change fade");
    switch (grip)
    {
        case Handle::Move: what = tr("Move clip"); break;
        case Handle::EdgeLeft:
        case Handle::EdgeRight: what = m_channel == kMaster ? tr("Change the end") : tr("Resize clip"); break;
        case Handle::SegmentPlacement: what = tr("Move shape"); break;
        case Handle::SegmentLeft:
        case Handle::SegmentRight: what = tr("Change shape width"); break;
        default: break;
    }
    Q_EMIT edited(m_composition, what);
}

void Timeline::keyPressEvent(QKeyEvent* event)
{
    if (m_edit && event->key() == Qt::Key_Escape && m_channelDrag >= 0)
    {
        // while dragging a channel: Esc leaves it where it was
        m_channelDrag = -1;
        m_channelTarget = -1;
        unsetCursor();
        update();
        return;
    }
    if (m_edit && event->key() == Qt::Key_Escape && m_handle != Handle::None)
    {
        abortDrag();
        return;
    }
    if (m_edit && m_handle == Handle::None && selection() != nullptr &&
        (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace))
    {
        deleteSelection();
        return;
    }
    // Ctrl+E: toggle the clicked clip on and off (S126, D1 c)
    if (m_edit && m_handle == Handle::None && selection() != nullptr && !isTotalSelected() &&
        event->key() == Qt::Key_E && event->modifiers() == Qt::ControlModifier)
    {
        toggleClip(m_channel, m_clip, !selection()->on);
        return;
    }
    if (m_loaded && m_handle == Handle::None)
    {
        if (event->matches(QKeySequence::Copy) && copy()) return;
        if (event->matches(QKeySequence::Cut) && cutOut()) return;
        if (event->matches(QKeySequence::Paste) && paste()) return;
    }
    QWidget::keyPressEvent(event);
}

void Timeline::deleteSelection()
{
    if (isMaster(m_channel)) return;  // a curve of the composition cannot be deleted
    Composition fresh = m_composition;
    if (!deleteClip(fresh, m_channel, m_clip)) return;
    apply(fresh, -1, -1);
    Q_EMIT edited(fresh, tr("Delete clip"));
}

void Timeline::apply(const Composition& fresh, int channel, int clip)
{
    m_composition = fresh;
    setLength(displayLength(fresh));
    m_channel = channel;
    m_clip = clip;
    if (m_markerChannel >= static_cast<int>(fresh.channels.size())) m_markerChannel = -1;
    updateGeometry();
    adjustScrolling();
    update();
    Q_EMIT selectionChanged();
}

// -----------------------------------------------------------------------------
// Insert marker, copy / cut / paste (S98)
// -----------------------------------------------------------------------------

void Timeline::setMarker(int channel, std::int64_t positionMs)
{
    if (!m_edit || !m_loaded || channel >= static_cast<int>(m_composition.channels.size())) channel = -1;
    m_markerChannel = channel;
    m_markerMs = std::max<std::int64_t>(0, positionMs);
    update();
    Q_EMIT selectionChanged();  // the clip row of the panel names the marker
}

bool Timeline::isStoreFull(bool* tone)
{
    if (tone != nullptr) *tone = g_store.kind == ChannelKind::Audio;
    return g_store.full;
}

void Timeline::clearStore()
{
    g_store = {};
}

bool Timeline::copy()
{
    const VisualClip* clip = selection();
    if (clip == nullptr || isMaster(m_channel)) return false;  // a curve of the composition is not a clip
    g_store.full = true;
    g_store.clip = *clip;
    g_store.kind = m_composition.channels[static_cast<std::size_t>(m_channel)].kind;
    return true;
}

bool Timeline::cutOut()
{
    if (!m_edit || m_handle != Handle::None || !copy()) return false;
    Composition fresh = m_composition;
    if (!deleteClip(fresh, m_channel, m_clip)) return false;
    apply(fresh, -1, -1);
    Q_EMIT edited(fresh, tr("Cut clip"));
    return true;
}

bool Timeline::paste()
{
    if (!m_edit || !m_loaded || !g_store.full || m_handle != Handle::None) return false;
    int channel = m_markerChannel;
    std::int64_t start = m_markerMs;
    if (channel < 0)
    {
        // Without a marker (my own choice, S98): after the clicked clip, in its
        // channel — copying and pasting right away duplicates it.
        const VisualClip* clip = selection();
        if (clip == nullptr || isMaster(m_channel)) return false;
        channel = m_channel;
        start = clip->endMs;
    }
    Composition fresh = m_composition;
    const int slot = insertCopy(fresh, channel, g_store.kind, g_store.clip, start);
    if (slot < 0) return false;  // a channel of the other kind
    // the marker moves behind the pasted clip: pasting once more appends
    if (m_markerChannel >= 0)
        m_markerMs = fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(slot)].endMs;
    apply(fresh, channel, slot);
    Q_EMIT edited(fresh, tr("Paste clip"));
    return true;
}

bool Timeline::event(QEvent* event)
{
    // Copy, cut and paste belong to the timeline here — even if the main window
    // uses the same keys as shortcuts.
    if (event->type() == QEvent::ShortcutOverride && m_loaded)
    {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->matches(QKeySequence::Copy) || key->matches(QKeySequence::Cut) ||
            key->matches(QKeySequence::Paste))
        {
            event->accept();
            return true;
        }
    }
    // a name that does not fit into its low row is in the tooltip (ZO3)
    if (event->type() == QEvent::ToolTip)
    {
        auto* help = static_cast<QHelpEvent*>(event);
        if (const QString name = hiddenName(help->pos()); !name.isEmpty())
        {
            QToolTip::showText(help->globalPos(), name, this);
            return true;
        }
    }
    return QWidget::event(event);
}

// -----------------------------------------------------------------------------
// Bringing in new things (C3b)
// -----------------------------------------------------------------------------

int Timeline::channelAt(int y) const
{
    const int row = rowAt(y);
    if (row < 0) return -1;  // ruler and the rows of the composition's curves
    return row < static_cast<int>(m_composition.channels.size()) ? channelOfRow(row) : -1;
}

std::int64_t Timeline::songLength(const QString& file) const
{
    // A loop the loop panel has open: its length changes while editing — it is
    // not remembered but queried there (S109).
    if (isLoop(file))
    {
        lumi::loop::Loop open;
        if (lumi::loop::getOpenLoop(file, open))
        {
            open.sanitize();
            return static_cast<std::int64_t>(std::llround(open.passMs()));
        }
    }
    if (!m_songLength) return 0;
    const auto remembered = m_songLengths.constFind(file);
    if (remembered != m_songLengths.constEnd()) return *remembered;
    const std::int64_t length = m_songLength(file);
    m_songLengths.insert(file, length);
    return length;
}

bool Timeline::dropFiles(QPoint place, const QStringList& files, Qt::KeyboardModifiers keys)
{
    Composition fresh = m_composition;
    int channel = -1;
    int slot = -1;
    QStringList fitting;
    if (!placeFiles(fresh, place, files, keys, &channel, &slot, &fitting, nullptr)) return false;
    const bool tone = fresh.channels[static_cast<std::size_t>(channel)].kind == ChannelKind::Audio;
    apply(fresh, channel, slot);
    Q_EMIT edited(fresh, tone ? (fitting.size() == 1 ? tr("Add song") : tr("Add songs"))
                               : (fitting.size() == 1 ? tr("Add clip") : tr("Add clips")));
    Q_EMIT filesDraggedIn(fitting);
    return true;
}

std::vector<Timeline::Shadow> Timeline::dropShadows(QPoint place, const QStringList& files,
                                                         Qt::KeyboardModifiers keys) const
{
    std::vector<Shadow> placed;
    Composition probe = m_composition;
    int channel = -1;
    int slot = -1;
    QStringList fitting;
    if (!placeFiles(probe, place, files, keys, &channel, &slot, &fitting, &placed)) placed.clear();
    return placed;
}

bool Timeline::placeFiles(Composition& fresh, QPoint place, const QStringList& files,
                            Qt::KeyboardModifiers keys, int* channelOut, int* slotOut,
                            QStringList* matchingOut, std::vector<Shadow>* placed) const
{
    if (!m_edit || !m_loaded || files.isEmpty() || m_handle != Handle::None) return false;
    if (rowAt(place.y()) < 0) return false;  // ruler and master rows
    int channel = channelAt(place.y());

    // Songs drop only into audio channels, presets only into visual channels (C5).
    // The row determines what drops; below the last row it is the first file.
    const auto isSong = [this](const QString& file) {
        return m_audioExtensions.contains(QFileInfo(file).suffix(), Qt::CaseInsensitive);
    };
    const bool tone = channel >= 0 ? fresh.channels[static_cast<std::size_t>(channel)].kind == ChannelKind::Audio
                                : isSong(files.first());
    QStringList fitting;
    for (const QString& file : files)
        if (isSong(file) == tone) fitting << file;
    if (fitting.isEmpty()) return false;
    // below the last row: a new channel of this kind
    if (channel < 0) channel = insertChannel(fresh, {}, tone ? ChannelKind::Audio : ChannelKind::Visual);

    const Collision impulse = !(keys & Qt::ControlModifier) ? Collision::Hold
                        : (keys & Qt::ShiftModifier)  ? Collision::Move
                                                        : Collision::Shorten;
    std::int64_t start = positionOf(std::max(place.x(), kHeaderWidth));
    if (!(keys & Qt::AltModifier)) start = snap(start, m_composition, -1, -1);
    int slot = -1;
    for (const QString& file : fitting)  // several files: one after another
    {
        // a song is as long as it is — without info, as long as a new image
        // clip; the length of that is in the settings (S98)
        slot = tone ? insertSong(fresh, channel, file, start, songLength(file), impulse)
                    : insertClip(fresh, channel, file, start, Session::newClipMs(), impulse);
        if (slot < 0) return false;
        const Clip& c = fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(slot)];
        if (placed != nullptr) placed->push_back(Shadow{channel, c.startMs, c.endMs});
        start = c.endMs;
    }
    *channelOut = channel;
    *slotOut = slot;
    *matchingOut = fitting;
    return true;
}

QStringList Timeline::dropFileList(const QMimeData* data) const
{
    return lumi::ui::presetFiles(data) + lumi::ui::filesWithExtension(data, m_audioExtensions);
}

void Timeline::setEnvelope(const QString& file, std::vector<float> envelope, int msPerValue)
{
    m_envelopes.insert(file, Envelope{std::move(envelope), msPerValue});
    update();
}

void Timeline::addChannel()
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    (void)insertChannel(fresh);
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, tr("Add channel"));
}

void Timeline::addAudioChannel()
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    (void)insertChannel(fresh, {}, ChannelKind::Audio);
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, tr("Add audio channel"));
}

void Timeline::removeChannel(int channel)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    if (!deleteChannel(fresh, channel)) return;
    apply(fresh, -1, -1);
    Q_EMIT edited(fresh, tr("Delete channel"));
}

void Timeline::renameChannel(int channel, const QString& name)
{
    if (!m_edit || !m_loaded || name.trimmed().isEmpty()) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    fresh.channels[static_cast<std::size_t>(channel)].name = name.trimmed();
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, tr("Rename channel"));
}

void Timeline::shiftChannel(int from, int to)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    if (!moveChannel(fresh, from, to)) return;
    // selection and insert marker stay with their channel (the curve of the composition stays what it is)
    if (m_markerChannel >= 0) m_markerChannel = slotAfterMove(m_markerChannel, from, to);
    apply(fresh, m_channel >= 0 ? slotAfterMove(m_channel, from, to) : m_channel, m_clip);
    Q_EMIT edited(fresh, tr("Move channel"));
}

void Timeline::sortChannels(bool visualFirst)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    const std::vector<int> slot = sortByKind(fresh, visualFirst);
    if (slot.empty()) return;  // already in this order
    const auto newSlot = [&slot](int channel) {
        return channel >= 0 && channel < static_cast<int>(slot.size()) ? slot[static_cast<std::size_t>(channel)]
                                                                    : channel;
    };
    m_markerChannel = newSlot(m_markerChannel);
    apply(fresh, newSlot(m_channel), m_clip);
    Q_EMIT edited(fresh, tr("Sort channels"));
}

void Timeline::colorChannel(int channel, std::int32_t color)
{
    if (!m_edit || !m_loaded) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    Channel& k = fresh.channels[static_cast<std::size_t>(channel)];
    // below zero: back to the series — the first color of its kind that no other channel carries
    k.color = -1;
    k.color = color >= 0 ? (color & 0xFFFFFF) : fresh.freeColor(k.kind);
    if (k.color == m_composition.colorOf(channel) &&
        m_composition.channels[static_cast<std::size_t>(channel)].color >= 0)
        return;  // the same color: no undo step
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, color >= 0 ? tr("Change channel color") : tr("Reset channel color"));
}

void Timeline::setChannelOn(int channel, bool on)
{
    if (!m_edit || !m_loaded) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    fresh.channels[static_cast<std::size_t>(channel)].on = on;
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, on ? tr("Enable channel") : tr("Disable channel"));
}

void Timeline::dragEnterEvent(QDragEnterEvent* event)
{
    if (m_edit && m_loaded && !dropFileList(event->mimeData()).isEmpty())
    {
        // only songs: below the last row an audio channel would be created
        m_dropAudio = lumi::ui::presetFiles(event->mimeData()).isEmpty();
        m_dropPlace = event->position().toPoint();
        m_dropFiles = dropFileList(event->mimeData());
        m_dropModifiers = event->modifiers();
        event->acceptProposedAction();
        update();
    }
}

void Timeline::dragMoveEvent(QDragMoveEvent* event)
{
    if (m_dropPlace.x() < 0) return;
    m_dropPlace = event->position().toPoint();
    m_dropModifiers = event->modifiers();
    // nothing drops into the ruler — and nothing into a row of the other kind
    if (rowAt(m_dropPlace.y()) < 0 || dropShadows(m_dropPlace, m_dropFiles, m_dropModifiers).empty())
        event->ignore();
    else
        event->acceptProposedAction();
    update();
}

void Timeline::dragLeaveEvent(QDragLeaveEvent*)
{
    m_dropPlace = QPoint(-1, -1);
    update();
}

void Timeline::dropEvent(QDropEvent* event)
{
    m_dropPlace = QPoint(-1, -1);
    update();
    if (dropFiles(event->position().toPoint(), dropFileList(event->mimeData()), event->modifiers()))
        event->acceptProposedAction();
}

void Timeline::contextMenuEvent(QContextMenuEvent* event)
{
    if (!m_loaded) return;
    const QPoint place = event->pos();
    int channel = -1;
    int clip = -1;
    (void)gripAt(place, &channel, &clip);
    // S130 (request Patrik): a loop clip can be opened in the Loop panel — even without Edit
    const auto loopEntry = [&](QMenu& m) {
        if (clip < 0 || isMaster(channel)) return;
        const Channel& k = m_composition.channels[static_cast<std::size_t>(channel)];
        if (k.kind != ChannelKind::Audio) return;
        const QString file = k.clips[static_cast<std::size_t>(clip)].file;
        if (!isLoop(file)) return;
        QAction* a = m.addAction(tr("Open in Loop panel"), this, [this, file] { Q_EMIT openLoopInPanel(file); });
        a->setObjectName(QStringLiteral("composerOpenInLoopPanel"));
        // stage 30c (WX6 a): the loop over offset and length of the clip as WAV
        QAction* e = m.addAction(tr("Export audio..."), this, [this, channel, clip] { Q_EMIT exportLoop(channel, clip); });
        e->setObjectName(QStringLiteral("composerExportLoopAudio"));
        m.addSeparator();
    };
    if (!m_edit)
    {
        // without Edit there is nothing to change — the zoom is not part of that (S102)
        QMenu zoomOnlyMenu(this);
        loopEntry(zoomOnlyMenu);
        fillZoomMenu(zoomOnlyMenu);
        (void)lumi::ui::showMenu(zoomOnlyMenu, event->globalPos());
        return;
    }
    const int row = channelAt(place.y());

    QMenu menu(this);
    if (clip >= 0)
    {
        if (channel != m_channel || clip != m_clip)
        {
            m_channel = channel;
            m_clip = clip;
            update();
            Q_EMIT selectionChanged();
        }
        // Fades (C4): the shape per side. A shape with points of its own carries no
        // check mark — a choice here replaces it with the simple shape.
        Clip store;  // carries the curve of the composition when its row is meant (S100)
        {
            const VisualClip& selected = *clipIn(m_composition, channel, clip, store);
            // The list is the fade presets — bundled ones and the user's own; the check
            // mark is on the one whose shape the fade currently has.
            const std::vector<formpresets::Entry> presets = formpresets::list(ShapeKind::Fade);
            for (const bool fadeIn : {true, false})
            {
                const ClipFade& fade = fadeIn ? selected.in : selected.out;
                const bool showing = fade.durationMs > 0 && simple(fade.shape);
                QMenu* shapes = menu.addMenu(fadeIn ? tr("Fade in") : tr("Fade out"));
                bool found = false;
                for (const formpresets::Entry& e : presets)
                {
                    QAction* a = shapes->addAction(e.name);
                    a->setCheckable(true);
                    LevelShape f;
                    if (!found && fade.durationMs > 0 && formpresets::load(e.filePath, ShapeKind::Fade, f) &&
                        same(f, fade.shape))
                    {
                        a->setChecked(true);
                        found = true;
                    }
                    connect(a, &QAction::triggered, this, [this, channel, clip, fadeIn, name = e.name] {
                        setFadePreset(channel, clip, fadeIn, name);
                    });
                }
                if (!presets.empty()) continue;
                // without a preset folder (the app does not find `asset/composer`): the seven fixed shapes
                for (int f = 0; f < kCurveShapes; ++f)
                {
                    const auto shape = static_cast<CurveShape>(f);
                    QAction* a = shapes->addAction(trTable(curveShapeName(shape)));
                    a->setCheckable(true);
                    a->setChecked(showing && fade.shape.points.front().shape == shape);
                    connect(a, &QAction::triggered, this, [this, channel, clip, fadeIn, shape] {
                        setFadeShape(channel, clip, fadeIn, shape);
                    });
                }
            }
            menu.addSeparator();
        }
        // the curves in the Curve Editor (C4 part 2) and the segments in the middle of the clip
        {
            const VisualClip& c = *clipIn(m_composition, channel, clip, store);
            const std::int64_t time = positionOf(place.x()) - c.startMs;
            const Part below = partAt(c, time);
            menu.addAction(tr("Edit fade in curve..."), this,
                           [this, channel, clip] { openCurve(channel, clip, {PartKind::In, -1}); });
            menu.addAction(tr("Edit fade out curve..."), this,
                           [this, channel, clip] { openCurve(channel, clip, {PartKind::Off, -1}); });
            if (below.kind == PartKind::Segment)
            {
                // the segment presets, as with the fades
                const ClipSegment& piece = c.pieces[static_cast<std::size_t>(below.piece)];
                QMenu* shapes = menu.addMenu(tr("Shape"));
                bool found = false;
                for (const formpresets::Entry& e : formpresets::list(ShapeKind::Piece))
                {
                    QAction* a = shapes->addAction(e.name);
                    a->setCheckable(true);
                    LevelShape f;
                    if (!found && formpresets::load(e.filePath, ShapeKind::Piece, f) && same(f, piece.shape))
                    {
                        a->setChecked(true);
                        found = true;
                    }
                    connect(a, &QAction::triggered, this, [this, channel, clip, below, name = e.name] {
                        setSegmentPreset(channel, clip, below.piece, name);
                    });
                }
                shapes->setEnabled(!shapes->isEmpty());
                menu.addAction(tr("Edit shape curve..."), this,
                               [this, channel, clip, below] { openCurve(channel, clip, below); });
                menu.addAction(tr("Delete shape"), this,
                               [this, channel, clip, below] { removeSegment(channel, clip, below.piece); });
            }
            menu.addAction(tr("Add shape here"), this,
                           [this, channel, clip, time] { addSegment(channel, clip, time); });
            menu.addSeparator();
        }
        if (!isMaster(channel))  // a curve of the composition is not a clip
        {
            const VisualClip& c = *clipIn(m_composition, channel, clip, store);
            // S126, D1 c: toggle the clip on and off, like the channel
            QAction* clipOn = menu.addAction(tr("Clip enabled"));
            clipOn->setObjectName(QStringLiteral("composerClipEnabled"));
            clipOn->setCheckable(true);
            clipOn->setChecked(c.on);
            clipOn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
            clipOn->setEnabled(m_edit);
            connect(clipOn, &QAction::triggered, this,
                    [this, channel, clip](bool fadeIn) { toggleClip(channel, clip, fadeIn); });
            if (m_composition.channels[static_cast<std::size_t>(channel)].kind == ChannelKind::Audio)
            {
                // S126, G2 a: only on an audio clip with gain
                if (c.gainDb != 0.0)
                {
                    QAction* back = menu.addAction(tr("Reset gain (%1)").arg(ComposerPanel::gainText(c.gainDb)),
                                                      this, [this, channel, clip] { resetGain(channel, clip); });
                    back->setObjectName(QStringLiteral("composerResetGain"));
                    back->setEnabled(m_edit);
                }
                // S127, G5-4 a: the Match loudness dialog with this clip as the target
                QAction* matchAction = menu.addAction(tr("Match loudness to this clip..."), this,
                                                   [this, channel, clip] { Q_EMIT matchLoudness(channel, clip); });
                matchAction->setObjectName(QStringLiteral("composerMatchToClip"));
                matchAction->setEnabled(m_edit);
                menu.addSeparator();
                loopEntry(menu);
            }
            menu.addAction(tr("Copy clip"), this, [this] { (void)copy(); })->setShortcut(QKeySequence::Copy);
            menu.addAction(tr("Cut clip"), this, [this] { (void)cutOut(); })->setShortcut(QKeySequence::Cut);
            menu.addAction(tr("Delete clip"), this, [this] { deleteSelection(); });
            menu.addSeparator();
        }
    }
    if (row >= 0)
    {
        const Channel& k = m_composition.channels[static_cast<std::size_t>(row)];
        // Paste (S98): at the position of the click — it becomes the insert marker
        if (clip < 0 && place.x() >= kHeaderWidth)
        {
            bool tone = false;
            const bool full = isStoreFull(&tone);
            QAction* here = menu.addAction(tr("Paste clip here"), this, [this, row, place] {
                setMarker(row, snap(positionOf(place.x()), m_composition, -1, -1));
                (void)paste();
            });
            here->setShortcut(QKeySequence::Paste);
            here->setEnabled(full && tone == (k.kind == ChannelKind::Audio));
            menu.addSeparator();
        }
        menu.addAction(tr("Rename channel..."), this, [this, row, old = k.name] {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("Rename Channel"), tr("Name:"),
                                                       QLineEdit::Normal, old, &ok);
            if (ok) renameChannel(row, name);
        });
        QAction* on = menu.addAction(tr("Channel enabled"));
        on->setCheckable(true);
        on->setChecked(k.on);
        connect(on, &QAction::triggered, this, [this, row](bool fadeIn) { setChannelOn(row, fadeIn); });
        // move the channel (S100, decision Patrik V1 a) — also by dragging its name
        const int last = static_cast<int>(m_composition.channels.size()) - 1;
        menu.addAction(tr("Move channel up"), this, [this, row] { shiftChannel(row, row - 1); })
            ->setEnabled(row > 0);
        menu.addAction(tr("Move channel down"), this, [this, row] { shiftChannel(row, row + 1); })
            ->setEnabled(row < last);
        // the color of the channel (S100, decision Patrik K1 b)
        menu.addAction(tr("Channel color..."), this, [this, row] {
            const QColor now = drawColor(m_composition.colorOf(row), true);
            const QColor selected = QColorDialog::getColor(now, this, tr("Channel Color"));
            if (selected.isValid()) colorChannel(row, static_cast<std::int32_t>(selected.rgb() & 0xFFFFFFu));
        });
        menu.addAction(tr("Reset channel color"), this, [this, row] { colorChannel(row, -1); });
        menu.addAction(tr("Delete channel"), this, [this, row] { removeChannel(row); });
        menu.addSeparator();
    }
    menu.addAction(tr("Add channel"), this, [this] { addChannel(); });
    menu.addAction(tr("Add audio channel"), this, [this] { addAudioChannel(); });
    // arrange by kind (S100, decision Patrik S1 a): within a kind the order stays —
    // the image does not change. Grayed out if already arranged that way.
    QMenu* sortMenu = menu.addMenu(tr("Sort channels"));
    sortMenu->addAction(tr("Visuals first"), this, [this] { sortChannels(true); })
        ->setEnabled(!isSortedByKind(m_composition, true));
    sortMenu->addAction(tr("Audio first"), this, [this] { sortChannels(false); })
        ->setEnabled(!isSortedByKind(m_composition, false));
    menu.addSeparator();
    fillZoomMenu(menu);
    (void)lumi::ui::showMenu(menu, event->globalPos());
}

// =============================================================================
// TimelineFrame
// =============================================================================

TimelineFrame::TimelineFrame(Timeline* axis, QWidget* parent) : lumi::ui::AxisFrame(axis, parent)
{
    setObjectName(QStringLiteral("composerZeitachsenRahmen"));
    verticalBar()->setObjectName(QStringLiteral("composerRollenSenkrecht"));
    horizontalBar()->setObjectName(QStringLiteral("composerRollenWaagrecht"));
}

// =============================================================================
// ComposerPanel
// =============================================================================

ComposerPanel::ComposerPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, "composer", tr("Composer"), parent)
{
    // Through this bus the session attaches Effect Chain to a clip (C3c).
    Session::setBus(eventBus());
    setupUI();
    showComposition();
}

ComposerPanel::~ComposerPanel()
{
    Session::setBus(nullptr);  // the bus belongs to the services of the panel
    // the thread fetching an envelope: cancel it and wait for it
    if (m_envelopeCancel) m_envelopeCancel->store(true);
    if (m_envelopeThread.joinable()) m_envelopeThread.join();
}

void ComposerPanel::loadEnvelopes()
{
    if (m_session == nullptr || !m_session->loaded()) return;
    for (const Channel& channel : m_timeline->composition().channels)
    {
        if (channel.kind != ChannelKind::Audio) continue;
        for (const Clip& clip : channel.clips)
            // a loop is not an audio file that could be decoded: it has no waveform
            if (!isLoop(clip.file) && !m_timeline->hasEnvelope(clip.file) && clip.file != m_envelopeRunning &&
                !m_envelopesPending.contains(clip.file))
                m_envelopesPending << clip.file;
    }
    startEnvelope();
}

void ComposerPanel::startEnvelope()
{
    if (!m_envelopeRunning.isEmpty() || m_envelopesPending.isEmpty()) return;
    auto* engine = services().tryResolve<IAudioEngine>();
    if (engine == nullptr)
    {
        m_envelopesPending.clear();  // no waveform without the engine
        return;
    }
    if (m_envelopeThread.joinable()) m_envelopeThread.join();  // the previous one is done
    m_envelopeRunning = m_envelopesPending.takeFirst();
    m_envelopeCancel = std::make_shared<std::atomic<bool>>(false);
    // Decoding the whole file takes noticeable time — in a thread of its own
    // (like Lyrics Sync); the result comes back through the event loop.
    const auto cancel = m_envelopeCancel;
    const QString file = m_envelopeRunning;
    const QPointer<ComposerPanel> panel(this);
    m_envelopeThread = std::thread([engine, file, cancel, panel]() {
        std::vector<float> envelope = engine->probePeaks(file, kEnvelopeMs, cancel.get());
        if (cancel->load()) return;
        QMetaObject::invokeMethod(
            qApp,
            [panel, file, cancel, envelope = std::move(envelope)]() mutable {
                if (!panel || cancel->load()) return;
                panel->m_timeline->setEnvelope(file, std::move(envelope), kEnvelopeMs);
                panel->m_envelopeRunning.clear();
                panel->startEnvelope();  // the next one
            },
            Qt::QueuedConnection);
    });
}

Session* ComposerPanel::session() const
{
    return m_session;
}

QString ComposerPanel::timeText(std::int64_t ms)
{
    ms = std::max<std::int64_t>(0, ms);
    const std::int64_t tenths = ms / 100;
    return QStringLiteral("%1:%2.%3")
        .arg(tenths / 600)
        .arg((tenths / 10) % 60, 2, 10, QLatin1Char('0'))
        .arg(tenths % 10);
}

QString ComposerPanel::gainText(double db)
{
    return QStringLiteral("%1%2 dB").arg(db > 0.0 ? QStringLiteral("+") : QString()).arg(db, 0, 'f', 1);
}

void ComposerPanel::setupUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    // --- header
    auto* header = new QHBoxLayout();
    m_on = new QCheckBox(tr("Composer on"), this);
    m_on->setObjectName(QStringLiteral("composerAn"));
    m_on->setToolTip(tr("On: the composition delivers the picture. Off: the effect chain does — "
                        "the composition stays loaded here and can be prepared."));
    header->addWidget(m_on);
    header->addSpacing(8);

    const auto button = [this, header](const char* name, QStyle::StandardPixmap image) {
        auto* k = new QPushButton(this);
        k->setObjectName(QLatin1String(name));
        k->setIcon(style()->standardIcon(image));
        k->setFixedSize(32, 32);
        header->addWidget(k);
        return k;
    };
    m_play = button("composerPlay", QStyle::SP_MediaPlay);
    m_stop = button("composerStop", QStyle::SP_MediaStop);
    m_stop->setToolTip(tr("Stop and return to the start"));
    m_loop = button("composerLoop", QStyle::SP_BrowserReload);
    m_loop->setCheckable(true);
    m_resume = button("composerResume", QStyle::SP_MediaSeekForward);
    m_resume->setCheckable(true);

    m_time = new QLabel(this);
    m_time->setObjectName(QStringLiteral("composerZeit"));
    header->addSpacing(8);
    header->addWidget(m_time);
    header->addSpacing(12);
    m_edit = new QCheckBox(tr("Edit"), this);
    m_edit->setObjectName(QStringLiteral("composerEdit"));
    m_edit->setToolTip(
        tr("On: clips can be changed.\n"
           "Drag a clip to move it, drag its left or right edge to change its length, "
           "Del removes the selected clip. Edit → Undo takes a step back.\n\n"
           "When the dragged clip meets a neighbour:\n"
           "no key — it stops there\n"
           "Ctrl — the neighbour is shortened\n"
           "Ctrl+Shift — the neighbours are pushed along\n\n"
           "Dragging snaps to the grid, to the edges of other clips and to the play "
           "position; hold Alt to drag freely. Esc cancels a drag.\n\n"
           "Off: the panel only shows and plays the composition."));
    header->addWidget(m_edit);
    m_sync = new QCheckBox(tr("Sync on Effect Chain"), this);
    m_sync->setObjectName(QStringLiteral("composerSync"));
    m_sync->setToolTip(
        tr("While a composition delivers the picture:\n\n"
           "On: the Effect Chain panel shows the chain of the clip selected here. Changes "
           "act at once, in the mixed picture.\n\n"
           "Off: the Effect Chain panel rests.\n\n"
           "With the Composer off, Effect Chain shows the chain of the app as always."));
    header->addWidget(m_sync);
    // Karaoke (S101, decision Patrik KS1: a): the same switch as "Karaoke on" in
    // the Karaoke panel, in the View menu and on Ctrl+K — here once more, because
    // the KARAOKE row only takes effect when the layer is on.
    m_karaoke = new QCheckBox(tr("Karaoke"), this);
    m_karaoke->setObjectName(QStringLiteral("composerKaraoke"));
    m_karaoke->setToolTip(
        tr("Switches the karaoke layer on and off — the same switch as \"Karaoke on\" in the Karaoke "
           "panel, View → Karaoke and Ctrl+K.\n\n"
           "On: the lyrics lie over the composition, as strongly as the KARAOKE row says.\n"
           "Off: no lyrics; the KARAOKE row has no effect."));
    m_karaoke->setChecked(MultiEffectVisualizer::karaokeLayer());
    connect(m_karaoke, &QCheckBox::clicked, this,
            [this](bool on) { KaraokePanel::setKaraokeOn(eventBus(), on); });
    if (IEventBus* bus = eventBus())
        m_eventSubscriptions.push_back(bus->subscribeScoped<KaraokeEnabledChangedEvent>(
            [this](const KaraokeEnabledChangedEvent& e) { m_karaoke->setChecked(e.enabled); }));
    header->addWidget(m_karaoke);
    // Mute for announcements (S101, decision Patrik AM2: c): the same button as in
    // the Player panel — both show the same state
    header->addWidget(new MuteButton(services(), this));
    // Scroll with playhead (S102, decision Patrik ZO6): when zoomed in, the excerpt
    // follows the running playhead. Not "Follow player" — that couples start and
    // stop to the player (concept §4).
    m_followPlayhead = new QCheckBox(tr("Scroll with playhead"), this);
    m_followPlayhead->setObjectName(QStringLiteral("composerScrollWithPlayhead"));
    m_followPlayhead->setToolTip(
        tr("Zoomed into the time, the timeline shows only a part of the composition.\n\n"
           "On: while the composition plays, the view follows the playhead — smoothly, with the "
           "playhead in the middle, or page by page (Settings → Panels → Scroll with playhead).\n"
           "Off: the view stays where you put it.\n\n"
           "While a mouse button is held down in the timeline, the view never moves by itself."));
    m_followPlayhead->setChecked(Session::followPlayheadOn());
    connect(m_followPlayhead, &QCheckBox::toggled, this, [](bool on) { Session::setFollowPlayheadOn(on); });
    // Fit (S102, decision Patrik ZO8: a): resets the zoom, its tooltip names the gestures
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("composerFit"));
    fit->setToolTip(tr("Shows the whole composition again: its full length on the width, the rows at "
                       "normal height (Ctrl+0).\n\nIn the timeline:\n%1")
                        .arg(Timeline::zoomGestures().join(QLatin1Char('\n'))));
    header->addStretch(1);
    root->addLayout(header);

    // --- File row (a row of its own: otherwise the header would be wider than a
    //     narrowly docked panel)
    header = new QHBoxLayout();
    m_new = new QPushButton(tr("New"), this);
    m_new->setObjectName(QStringLiteral("composerNew"));
    m_new->setToolTip(tr("Start a new, empty composition with one channel. Drag presets from "
                         "the Effect Browser into it."));
    header->addWidget(m_new);
    m_load = new QPushButton(tr("Load..."), this);
    m_load->setObjectName(QStringLiteral("composerLoad"));
    m_load->setToolTip(tr("Open a composition — the same as File → Open Composition..."));
    header->addWidget(m_load);
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("composerSave"));
    m_save->setToolTip(tr("Write the changes into the loaded file"));
    header->addWidget(m_save);
    m_saveAs = new QPushButton(tr("Save As..."), this);
    m_saveAs->setObjectName(QStringLiteral("composerSaveAs"));
    header->addWidget(m_saveAs);
    header->addSpacing(8);
    // the file icon of the composition before the name (S100, decision Patrik I1 a)
    m_fileIcon = new QLabel(this);
    m_fileIcon->setObjectName(QStringLiteral("composerDateiIcon"));
    if (!lumi::ui::presetIconDir().isEmpty())
        m_fileIcon->setPixmap(
            lumi::ui::presetTypeIcon(lumi::ui::PresetIconKind::Composition).pixmap(18, 18));
    m_fileIcon->setVisible(false);
    header->addWidget(m_fileIcon);
    m_file = new QLabel(this);
    m_file->setObjectName(QStringLiteral("composerDatei"));
    header->addWidget(m_file);
    header->addStretch(1);
    // Scroll with playhead and Fit (S102) are on the right in this row: in the first
    // one they would make the panel wider (the first one determines its minimum width)
    header->addWidget(m_followPlayhead);
    header->addWidget(fit);
    root->addLayout(header);

    // --- Timeline: with many channels it scrolls itself, the ruler stays put
    //     (S102, decision Patrik ZO4: a); the frame provides the scroll bar
    m_timeline = new Timeline(this);
    root->addWidget(new TimelineFrame(m_timeline, this), 1);
    // the app remembers the height of the rows — for every composition, across a
    // restart (decision Patrik ZO9: a); the time zoom is not remembered
    m_timeline->setRowPercent(QSettings().value(kRowPercent, 100).toInt());
    connect(m_timeline, &Timeline::rowPercentChanged, this,
            [](int percent) { QSettings().setValue(kRowPercent, percent); });
    // Fit and Ctrl+0 (specified by Patrik S100): the shortcut is valid while the focus
    // is anywhere in the panel
    connect(fit, &QPushButton::clicked, m_timeline, &Timeline::resetZoom);
    auto* fitShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_0), this);
    fitShortcut->setObjectName(QStringLiteral("composerFitShortcut"));
    fitShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(fitShortcut, &QShortcut::activated, m_timeline, &Timeline::resetZoom);

    // --- the clicked clip
    m_clipRow = new QLabel(this);
    m_clipRow->setObjectName(QStringLiteral("composerClip"));
    m_clipRow->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* foot = new QHBoxLayout();
    foot->addWidget(m_clipRow, 1);
    // The end of the composition: follows the last clip — or is fixed
    m_endFixed = new QCheckBox(tr("Fixed end"), this);
    m_endFixed->setObjectName(QStringLiteral("composerFixedEnd"));
    m_endFixed->setToolTip(
        tr("Off: the composition ends where its last clip ends — shorten or move the last clip "
           "and the end follows.\n\n"
           "On: the composition ends at the time on the right, even when no clip is left; the "
           "empty stretch is hatched and the end carries its own marker. Loop and the end "
           "setting act there. Can be changed while Edit is on."));
    foot->addWidget(m_endFixed);
    m_endTime = new QDoubleSpinBox(this);
    m_endTime->setObjectName(QStringLiteral("composerEndTime"));
    m_endTime->setDecimals(1);
    m_endTime->setSingleStep(1.0);
    m_endTime->setRange(0.1, 86400.0);
    m_endTime->setSuffix(tr(" s"));
    m_endTime->setKeyboardTracking(false);
    foot->addWidget(m_endTime);
    foot->addSpacing(12);
    connect(m_endFixed, &QCheckBox::clicked, this, [this](bool fixed) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.lengthMs = fixed ? fresh.length() : 0;
        applyEdit(fresh, fixed ? tr("Fix the end") : tr("Let the end follow the last clip"));
        showEnd();
    });
    connect(m_endTime, &QDoubleSpinBox::valueChanged, this, [this](double seconds) {
        if (m_session == nullptr || !m_session->loaded() || m_session->composition().lengthMs <= 0)
            return;
        Composition fresh = m_session->composition();
        fresh.lengthMs = static_cast<std::int64_t>(seconds * 1000.0 + 0.5);
        applyEdit(fresh, tr("Change the end"));
    });
    m_mixTitle = new QLabel(tr("Blend:"), this);
    foot->addWidget(m_mixTitle);
    m_mixMode = new QComboBox(this);
    m_mixMode->setObjectName(QStringLiteral("composerMischart"));
    for (int i = 0; i < kBlendModes; ++i)
        m_mixMode->addItem(trTable(mixModeName(static_cast<MixMode>(i))));
    m_mixMode->setToolTip(tr("How the selected clip is mixed with what lies below it. "
                              "Can be changed while Edit is on."));
    foot->addWidget(m_mixMode);
    // on an audio clip the gain is in the same place (S126, decision Patrik G2 a)
    m_gainTitle = new QLabel(tr("Gain:"), this);
    foot->addWidget(m_gainTitle);
    m_gain = new QDoubleSpinBox(this);
    m_gain->setObjectName(QStringLiteral("composerGain"));
    m_gain->setDecimals(1);
    m_gain->setSingleStep(0.5);
    m_gain->setRange(kGainMinDb, kGainMaxDb);
    m_gain->setSuffix(tr(" dB"));
    m_gain->setKeyboardTracking(false);
    m_gain->setToolTip(tr("How much louder or quieter the selected sound clip plays than its file, "
                          "-24 to +24 dB. The level curve (fades, shapes) stays 0 to 1 on top of it. "
                          "Can be changed while Edit is on; right-click the clip to reset it."));
    foot->addWidget(m_gain);
    // next to it the Match loudness dialog (S127, decision Patrik G5-4 a)
    m_matchingButton = new QPushButton(tr("Match loudness..."), this);
    m_matchingButton->setObjectName(QStringLiteral("composerMatchLoudness"));
    m_matchingButton->setToolTip(
        tr("Measure the loudness of every sound clip and suggest a gain for each, so that they play "
           "equally loud. You hear the dialog while the Composer plays; OK keeps it as one step. "
           "A selected sound clip is marked in the list. Can be opened while Edit is on and the "
           "composition has a sound clip."));
    foot->addWidget(m_matchingButton);
    connect(m_matchingButton, &QPushButton::clicked, this, [this] {
        (void)openMatching(m_timeline->selectedChannel(), m_timeline->selectedClip(), false);
    });
    m_gainTitle->hide();
    m_gain->hide();
    m_matchingButton->hide();
    root->addLayout(foot);

    // --- the loop of the composition (S99, decisions Patrik): the values belong
    //     to the composition and are in its file
    auto* loopRow = new QHBoxLayout();
    loopRow->addStretch(1);
    loopRow->addWidget(new QLabel(tr("Loop overlap:"), this));
    m_overlap = new QDoubleSpinBox(this);
    m_overlap->setObjectName(QStringLiteral("composerLoopOverlap"));
    m_overlap->setDecimals(1);
    m_overlap->setSingleStep(1.0);
    m_overlap->setRange(0.0, 3600.0);
    m_overlap->setSuffix(tr(" s"));
    m_overlap->setKeyboardTracking(false);
    m_overlap->setToolTip(
        tr("With Loop on, the composition starts again this long before its end: its last "
           "seconds and its first seconds play together, picture and sound. Nothing is faded "
           "for you — every clip keeps its own level curve, so shape the fades of the clips "
           "at both ends.\n\n"
           "The loop gets shorter by this time. On the very first run nothing plays into the "
           "beginning yet. The two windows are tinted in the timeline while Loop is on; at most "
           "half the length takes effect. 0 = the loop jumps from the end to the start.\n\n"
           "Saved with the composition. Can be changed while Edit is on."));
    loopRow->addWidget(m_overlap);
    loopRow->addSpacing(12);
    m_songsOverlap = new QCheckBox(tr("Songs overlap themselves"), this);
    m_songsOverlap->setObjectName(QStringLiteral("composerSongsTwice"));
    m_songsOverlap->setToolTip(
        tr("For a song that lies in both windows of the loop overlap (one song over the whole "
           "composition).\n\n"
           "On: it plays twice in the window — its end fades away while its beginning already "
           "plays.\n\n"
           "Off: it plays once — it finishes its end and then jumps back inside the song.\n\n"
           "Saved with the composition. Can be changed while Edit is on."));
    loopRow->addWidget(m_songsOverlap);
    m_visualsOverlap = new QCheckBox(tr("Visuals overlap themselves"), this);
    m_visualsOverlap->setObjectName(QStringLiteral("composerVisualsTwice"));
    m_visualsOverlap->setToolTip(
        tr("For a visual clip that lies in both windows of the loop overlap (one preset over "
           "the whole composition).\n\n"
           "Off: it runs once, without restarting — in the window the higher of its two levels "
           "counts.\n\n"
           "On: in the window it runs twice — the old one plays the end, a freshly started one "
           "is mixed over it for the beginning, each with its own level; after the window the "
           "fresh one carries on. This loads the preset a second time shortly before the loop "
           "turns over and needs twice the graphics memory for the length of the window. The "
           "clip Effect Chain is synced to always runs once.\n\n"
           "Saved with the composition. Can be changed while Edit is on."));
    loopRow->addSpacing(8);
    loopRow->addWidget(m_visualsOverlap);
    connect(m_visualsOverlap, &QCheckBox::clicked, this, [this](bool on) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.visualsOverlap = on;
        applyEdit(fresh, on ? tr("Let visuals overlap themselves") : tr("Run visuals once in the loop"));
    });
    // the limiter on the mixer (decision Patrik G4b a, S127): belongs to the
    // composition, on by default
    m_limiter = new QCheckBox(tr("Limiter"), this);
    m_limiter->setObjectName(QStringLiteral("composerLimiter"));
    m_limiter->setToolTip(
        tr("Keeps the sum of all sound clips below 0 dB while the Composer plays the sound.\n\n"
           "On: peaks above 0 dB — for example from a clip with Gain above 0 dB — are turned down "
           "smoothly instead of clipping. Everything below passes unchanged. The visuals see the "
           "sound behind the limiter.\n\n"
           "Off: the sum goes out as it is; peaks above 0 dB clip at the output.\n\n"
           "Saved with the composition. Can be changed while Edit is on."));
    loopRow->addSpacing(8);
    loopRow->addWidget(m_limiter);
    connect(m_limiter, &QCheckBox::clicked, this, [this](bool on) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.limiter = on;
        applyEdit(fresh, on ? tr("Turn on limiter") : tr("Turn off limiter"));
    });
    // Fade-in and fade-out of the whole composition (decision Patrik S99: separate
    // from the overlap, always applies)
    // — in a row of its own: together with the check boxes the panel would be too wide
    auto* fadeRow = new QHBoxLayout();
    fadeRow->addStretch(1);
    const auto fadeField = [this, fadeRow](const QString& title, const char* name,
                                                  const QString& hint) {
        QHBoxLayout* const loopRow = fadeRow;
        loopRow->addSpacing(12);
        loopRow->addWidget(new QLabel(title, this));
        auto* field = new QDoubleSpinBox(this);
        field->setObjectName(QString::fromLatin1(name));
        field->setDecimals(1);
        field->setSingleStep(1.0);
        field->setRange(0.0, 3600.0);
        field->setSuffix(tr(" s"));
        field->setKeyboardTracking(false);
        field->setToolTip(hint);
        loopRow->addWidget(field);
        return field;
    };
    m_fadeIn = fadeField(
        tr("Fade in:"), "composerFadeIn",
        tr("The whole composition fades in over this time — picture and sound, on top of the "
           "level curves of the clips. It applies always: on the first start, in every round of "
           "a loop, and without Loop. With a loop overlap, fade in and fade out together make a "
           "crossfade. The karaoke layer is not faded. 0 = no fade.\n\n"
           "Shown in the MASTER row below the ruler — there the fade has a handle, a shape "
           "(right-click) and the Curve Editor, like the fade of a clip. Saved with the "
           "composition. Can be changed while Edit is on."));
    m_fadeOut = fadeField(
        tr("Fade out:"), "composerFadeOut",
        tr("The whole composition fades out over this time before its end — picture and sound, "
           "on top of the level curves of the clips. It applies always, also without Loop. "
           "The karaoke layer is not faded. 0 = no fade.\n\n"
           "Shown in the MASTER row below the ruler — there the fade has a handle, a shape "
           "(right-click) and the Curve Editor, like the fade of a clip. Saved with the "
           "composition. Can be changed while Edit is on."));
    for (QDoubleSpinBox* field : {m_fadeIn, m_fadeOut})
    {
        connect(field, &QDoubleSpinBox::valueChanged, this, [this, field](double seconds) {
            if (m_session == nullptr || !m_session->loaded()) return;
            Composition fresh = m_session->composition();
            const bool fadeIn = field == m_fadeIn;
            std::int64_t& value = fadeIn ? fresh.fadeInMs : fresh.fadeOutMs;
            const std::int64_t previous = value;
            value = static_cast<std::int64_t>(seconds * 1000.0 + 0.5);
            if (value == previous) return;
            applyEdit(fresh, fadeIn ? tr("Change the fade in of the composition")
                               : tr("Change the fade out of the composition"));
        });
    }
    root->addLayout(loopRow);
    root->addLayout(fadeRow);
    connect(m_overlap, &QDoubleSpinBox::valueChanged, this, [this](double seconds) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.overlapMs = static_cast<std::int64_t>(seconds * 1000.0 + 0.5);
        if (fresh.overlapMs == m_session->composition().overlapMs) return;
        applyEdit(fresh, tr("Change the loop overlap"));
    });
    connect(m_songsOverlap, &QCheckBox::clicked, this, [this](bool on) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.songsOverlap = on;
        applyEdit(fresh, on ? tr("Let songs overlap themselves") : tr("Play songs once in the loop"));
    });

    connect(m_edit, &QCheckBox::toggled, this, [this](bool on) {
        m_timeline->setEditing(on);
        showClip();
        showEnd();
    });
    connect(m_sync, &QCheckBox::clicked, this, [this](bool on) {
        if (m_session != nullptr) m_session->setSync(on);
    });
    connect(m_timeline, &Timeline::edited, this,
            [this](const Composition& fresh, const QString& what) { applyEdit(fresh, what); });
    connect(m_mixMode, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        const VisualClip* clip = m_timeline->selection();
        if (clip == nullptr || m_session == nullptr || !m_timeline->edit()) return;
        if (m_timeline->isTotalSelected()) return;  // the curve of the composition has no blend mode
        Composition fresh = m_session->composition();
        fresh.channels[static_cast<std::size_t>(m_timeline->selectedChannel())]
            .clips[static_cast<std::size_t>(m_timeline->selectedClip())]
            .mixMode = static_cast<MixMode>(index);
        applyEdit(fresh, tr("Change blend mode"));
    });
    connect(m_gain, &QDoubleSpinBox::valueChanged, this, [this](double db) {
        const VisualClip* clip = m_timeline->selection();
        if (clip == nullptr || m_session == nullptr || !m_timeline->edit()) return;
        if (m_timeline->isTotalSelected() || std::abs(clip->gainDb - db) < 1e-9) return;
        Composition fresh = m_session->composition();
        Channel& channel = fresh.channels[static_cast<std::size_t>(m_timeline->selectedChannel())];
        if (channel.kind != ChannelKind::Audio) return;
        channel.clips[static_cast<std::size_t>(m_timeline->selectedClip())].gainDb = db;
        applyEdit(fresh, tr("Change gain"));
    });
    connect(m_save, &QPushButton::clicked, this, [this] {
        if (m_window != nullptr) (void)saveWithDialog(*m_window, this, false);
    });
    connect(m_saveAs, &QPushButton::clicked, this, [this] {
        if (m_window != nullptr) (void)saveWithDialog(*m_window, this, true);
    });
    connect(m_new, &QPushButton::clicked, this, [this] {
        findWindow();
        if (m_window == nullptr || !beginComposition(*m_window, this)) return;
        m_edit->setChecked(true);  // an empty composition wants to be edited
    });
    connect(m_load, &QPushButton::clicked, this, [this] {
        findWindow();
        if (m_window != nullptr) (void)openComposition(*m_window, this);
    });
    connect(m_timeline, &Timeline::filesDraggedIn, this, [this](const QStringList& files) {
        // Decision S88 (1a): a file with Host Switcher runs as a clip unchanged — when
        // adding it, the Composer says that two things will then be switching.
        QStringList with;
        for (const QString& file : files)
            if (hasHostSwitcher(file)) with << QFileInfo(file).fileName();
        if (with.isEmpty()) return;
        QMessageBox::information(
            this, tr("Add Clip"),
            tr("%1 contains a Host Switcher. It keeps switching inside its clip — so two "
               "things change the picture: the Composer and the switcher in the file.")
                .arg(with.join(QStringLiteral(", "))));
    });

    connect(m_on, &QCheckBox::toggled, this, [this](bool on) {
        if (m_session != nullptr) m_session->setOn(on);
        m_shown = -1;  // if it could not be toggled, the check mark jumps back
        showStatus();
    });
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_session == nullptr) return;
        if (m_session->running() || m_session->isWaitingForTones())  // while waiting: cancel (TV7 a)
            m_session->pause();
        else
            m_session->play();
    });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        if (m_session != nullptr) m_session->stop();
    });
    connect(m_loop, &QPushButton::clicked, this, [this](bool on) {
        if (m_session != nullptr) m_session->setLoop(on);
        showStatus();
    });
    connect(m_resume, &QPushButton::clicked, this, [this](bool on) {
        Session::setResume(on);
        showStatus();
    });
    connect(m_timeline, &Timeline::jump, this, [this](qint64 position) {
        if (m_session != nullptr) m_session->jumpTo(position);
    });
    connect(m_timeline, &Timeline::selectionChanged, this, [this] { showClip(); });
    connect(m_timeline, &Timeline::openCurveRequested, this, [this](Part part) { openCurve(part); });
    connect(m_timeline, &Timeline::matchLoudness, this,
            [this](int channel, int clip) { (void)openMatching(channel, clip, true); });
    // S130: through the bus, like the double-click in the Audio Browser — the Loop
    // panel asks about unsaved changes and comes to the front
    connect(m_timeline, &Timeline::openLoopInPanel, this, [this](const QString& file) {
        if (auto* bus = services().tryResolve<IEventBus>()) bus->publish(LoadLoopEvent{file.toStdString()});
    });
    connect(m_timeline, &Timeline::exportLoop, this,
            [this](int channel, int clip) { (void)openLoopExport(channel, clip); });

    // Audio channel (C5): what the timeline needs to know about songs comes from the audio engine
    // — plus the loops (S109, Loop_Konzept §4e): a `.lvloop` drops into an audio
    // channel like a song; its length is one pass, which the file knows.
    m_timeline->setAudioExtensions(lumi::ui::audioExtensions(services()) << QStringLiteral("lvloop"));
    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    m_timeline->setSongLength([engine](const QString& file) -> std::int64_t {
        if (isLoop(file))
        {
            lumi::loop::Loop loop;
            return lumi::loop::loadLoop(file, loop) ? static_cast<std::int64_t>(std::llround(loop.passMs()))
                                                     : 0;
        }
        return engine != nullptr ? static_cast<std::int64_t>(engine->probeDurationMs(file)) : 0;
    });
}

CurveWindow* ComposerPanel::curveWindow() const
{
    return m_curves;
}

bool ComposerPanel::openLoopExport(int channel, int clip)
{
    const Composition& k = m_timeline->composition();
    if (channel < 0 || channel >= static_cast<int>(k.channels.size())) return false;
    const Channel& target = k.channels[static_cast<std::size_t>(channel)];
    if (target.kind != ChannelKind::Audio || clip < 0 || clip >= static_cast<int>(target.clips.size())) return false;
    const Clip& c = target.clips[static_cast<std::size_t>(clip)];
    if (!isLoop(c.file)) return false;
    // the version the Loop panel has open (even unsaved, L7 a) — otherwise the file
    lumi::loop::Loop loop;
    if (!lumi::loop::getOpenLoop(c.file, loop) && !lumi::loop::loadLoop(c.file, loop)) return false;
    loop.sanitize();

    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    lumi::loop::ExportRequest templateValue;
    templateValue.kind = lumi::loop::ExportKind::Excerpt;
    templateValue.loop = std::move(loop);
    templateValue.offsetMs = static_cast<double>(c.onsetMs);
    templateValue.lengthMs = static_cast<double>(c.durationMs());
    templateValue.rate = engine != nullptr && engine->getSampleRate() > 0 ? engine->getSampleRate() : 44100;
    const QString name = QFileInfo(c.file).completeBaseName();
    const QString text = tr("%1 in %2, %3 – %4").arg(name, target.name, timeText(c.startMs), timeText(c.endMs));
    lumi::loop::Decoder decoder = [engine](const QString& file, int rate, double maxSeconds) {
        return engine != nullptr ? engine->decodeStereo(file, rate, maxSeconds) : std::vector<float>{};
    };
    lumi::loop::ExportWindow ownerWindow(std::move(templateValue), name, text, std::move(decoder), this);
    (void)lumi::ui::executeDialog(ownerWindow);
    return true;
}

void ComposerPanel::setEditing(bool on)
{
    m_edit->setChecked(on);
}

bool ComposerPanel::edit() const
{
    return m_edit->isChecked();
}

void ComposerPanel::openCurve(Part part)
{
    m_curvesPart = part;
    if (m_curves == nullptr)
    {
        // a window of the panel's own (decision Patrik S96) — not a seam
        m_curves = new CurveWindow(this);
        connect(m_curves, &CurveWindow::clipChanged, this, [this](const VisualClip& clip, const QString& what) {
            if (m_session == nullptr || !m_session->loaded() || !m_timeline->edit()) return;
            const int k = m_timeline->selectedChannel();
            const int c = m_timeline->selectedClip();
            Composition fresh = m_session->composition();
            if (m_timeline->isTotalSelected())
            {
                // a curve of the whole composition (S100; S101: MASTER, VISUAL
                // or AUDIO): the placement of the segments becomes a fixed time
                fresh.setCurveFromClip(clip, m_timeline->selectedMasterKind());
                applyEdit(fresh, what);
                return;
            }
            if (k < 0 || k >= static_cast<int>(fresh.channels.size())) return;
            auto& clips = fresh.channels[static_cast<std::size_t>(k)].clips;
            if (c < 0 || c >= static_cast<int>(clips.size())) return;
            // only the level curve: file, times and blend mode belong to the timeline
            VisualClip& target = clips[static_cast<std::size_t>(c)];
            target.baseLevel = clip.baseLevel;
            target.in = clip.in;
            target.out = clip.out;
            target.pieces = clip.pieces;
            applyEdit(fresh, what);
        });
    }
    m_curves->show();
    m_curves->raise();
    showCurve();
}

void ComposerPanel::showCurve()
{
    if (m_curves == nullptr) return;
    const VisualClip* clip = m_timeline->selection();
    m_curves->showState(clip, m_curvesPart,
                    clip == nullptr                 ? QString()
                    : !m_timeline->isTotalSelected() ? QFileInfo(clip->file).completeBaseName()
                    : m_timeline->selectedMasterKind() == MasterKind::Image ? tr("Visual master")
                    : m_timeline->selectedMasterKind() == MasterKind::Audio  ? tr("Audio master")
                    : m_timeline->selectedMasterKind() == MasterKind::Karaoke ? tr("Karaoke master")
                                                                              : tr("Composition"),
                    m_timeline->edit());
    m_timeline->setPart(m_curves->isVisible() && m_curves->hasCurve() ? m_curvesPart : Part{});
}

void ComposerPanel::setVisualizerWindow(VisualizerWidget* ownerWindow)
{
    if (ownerWindow == m_window) return;
    if (m_session != nullptr) disconnect(m_session, nullptr, this, nullptr);
    m_window = ownerWindow;
    m_session = ownerWindow != nullptr ? &Session::forWidget(*ownerWindow) : nullptr;
    if (m_session != nullptr)
    {
        connect(m_session, &Session::compositionChanged, this, [this] { showComposition(); });
        connect(m_session, &Session::compositionEdited, this, [this] {
            m_timeline->showEdited(m_session->composition());
            // (the Curve Editor follows through `selectionChanged` → `showClip`, also after undo)
            showEnd();
            showMatchingButton();  // the last audio clip may be gone
        });
        connect(m_session, &Session::changed, this, [this] {
            showStatus();
            showFile();
        });
        connect(m_session, &Session::bar, this, [this] { showStatus(); });
    }
    showComposition();
}

void ComposerPanel::findWindow()
{
    if (m_window != nullptr) return;
    VisualizerWidget* found = nullptr;
    if (QWidget* ownerWindow = window()) found = ownerWindow->findChild<VisualizerWidget*>();
    // when floating, the panel is its own window — then search through all of them
    if (found == nullptr)
    {
        const QWidgetList all = QApplication::topLevelWidgets();
        for (QWidget* w : all)
        {
            found = qobject_cast<VisualizerWidget*>(w);
            if (found == nullptr) found = w->findChild<VisualizerWidget*>();
            if (found != nullptr) break;
        }
    }
    if (found != nullptr) setVisualizerWindow(found);
}

void ComposerPanel::showEvent(QShowEvent* event)
{
    PanelBase::showEvent(event);
    findWindow();
    showStatus();
}

void ComposerPanel::showComposition()
{
    const bool loaded = m_session != nullptr && m_session->loaded();
    m_timeline->setComposition(loaded ? m_session->composition() : Composition{}, loaded);
    showFile();
    showStatus();
    showClip();
    showEnd();
}

void ComposerPanel::showEnd()
{
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool fixed = loaded && m_session->composition().lengthMs > 0;
    const bool edit = loaded && m_timeline->edit();
    m_endFixed->setChecked(fixed);
    m_endFixed->setEnabled(edit);
    m_endTime->setEnabled(edit && fixed);
    const QSignalBlocker rest(m_endTime);
    m_endTime->setValue(loaded ? static_cast<double>(m_session->lengthMs()) / 1000.0 : 0.1);
    // the loop of the composition (S99): the configured value, even if only part of it takes effect
    m_overlap->setEnabled(edit);
    m_songsOverlap->setEnabled(edit);
    const QSignalBlocker blockLoop(m_overlap);
    m_overlap->setValue(loaded ? static_cast<double>(m_session->composition().overlapMs) / 1000.0
                                     : 0.0);
    m_songsOverlap->setChecked(!loaded || m_session->composition().songsOverlap);
    m_visualsOverlap->setEnabled(edit);
    m_visualsOverlap->setChecked(loaded && m_session->composition().visualsOverlap);
    m_limiter->setEnabled(edit);
    m_limiter->setChecked(!loaded || m_session->composition().limiter);
    m_fadeIn->setEnabled(edit);
    m_fadeOut->setEnabled(edit);
    const QSignalBlocker blockFadeIn(m_fadeIn);
    const QSignalBlocker blockFadeOut(m_fadeOut);
    m_fadeIn->setValue(loaded ? static_cast<double>(m_session->composition().fadeInMs) / 1000.0 : 0.0);
    m_fadeOut->setValue(loaded ? static_cast<double>(m_session->composition().fadeOutMs) / 1000.0 : 0.0);
}

void ComposerPanel::showFile()
{
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool open = loaded && m_session->unsaved();
    const bool withoutFile = loaded && m_session->file().isEmpty();  // new, never saved
    // the asterisk as in the preset row: there are unsaved changes
    m_file->setText(loaded ? (withoutFile ? tr("untitled") : QFileInfo(m_session->file()).fileName()) +
                                   (open ? QStringLiteral(" *") : QString())
                             : QString());
    m_file->setToolTip(loaded && !withoutFile ? QDir::toNativeSeparators(m_session->file()) : QString());
    m_fileIcon->setVisible(loaded && !m_fileIcon->pixmap().isNull());
    m_save->setEnabled(open || withoutFile);
    m_saveAs->setEnabled(loaded);
    m_edit->setEnabled(loaded && m_matching == nullptr);  // grayed out while Match loudness is open (G5-2 a)
    if (!loaded && m_edit->isChecked()) m_edit->setChecked(false);
    m_sync->setEnabled(m_session != nullptr);
    m_sync->setChecked(m_session != nullptr && m_session->sync());
}

bool ComposerPanel::hasHostSwitcher(const QString& filePath)
{
    const QString extension = QFileInfo(filePath).suffix().toLower();
    if (extension != QLatin1String("lvfx") && extension != QLatin1String("lvfx2")) return false;
    lumi::multieffect::ChainNode root;
    QStringList report;
    if (!lumi::multieffect::loadChainFromFile(filePath, root, &report)) return false;
    const auto searches = [](const auto& self, const lumi::multieffect::ChainNode& nodes) -> bool {
        if (std::holds_alternative<lumi::multieffect::HostSwitcherParams>(nodes.params)) return true;
        for (const lumi::multieffect::ChainNode& kind : nodes.children)
            if (self(self, kind)) return true;
        return false;
    };
    return searches(searches, root);
}

LoudnessDialog* ComposerPanel::openMatching(int channel, int clip, bool asTarget)
{
    if (m_matching != nullptr)
    {
        if (asTarget)
            m_matching->setTargetClip(channel, clip);
        else
            m_matching->mark(channel, clip);
        m_matching->raise();
        m_matching->activateWindow();
        return m_matching;
    }
    if (m_session == nullptr || !m_session->loaded() || !m_timeline->edit()) return nullptr;
    auto* dialog = new LoudnessDialog(
        *m_session, services().tryResolve<IAudioEngine>(),
        [this](const Composition& fresh, const QString& what) { applyEdit(fresh, what); }, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_matching = dialog;
    // while it is open, editing is suspended: Edit grayed out, the check mark stays (G5-2 a)
    m_timeline->setEditing(false);
    showFile();
    showClip();
    showEnd();
    connect(dialog, &QDialog::finished, this, [this] {
        m_matching = nullptr;
        m_timeline->setEditing(m_edit->isChecked() && m_session != nullptr && m_session->loaded());
        showFile();
        showClip();
        showEnd();
    });
    if (asTarget)
        dialog->setTargetClip(channel, clip);
    else
        dialog->mark(channel, clip);
    dialog->show();
    return dialog;
}

LoudnessDialog* ComposerPanel::matchingDialog() const
{
    return m_matching;
}

void ComposerPanel::showMatchingButton()
{
    // S127, request Patrik after G5-4 a: always available once a composition is
    // loaded — the dialog applies to all audio clips, not to the clicked one
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool hasAudio = loaded && std::any_of(m_session->composition().channels.begin(),
                                               m_session->composition().channels.end(), [](const Channel& k) {
                                                   return k.kind == ChannelKind::Audio && !k.clips.empty();
                                               });
    m_matchingButton->setVisible(loaded);
    m_matchingButton->setEnabled(hasAudio && m_timeline->edit());
}

void ComposerPanel::applyEdit(const Composition& fresh, const QString& what)
{
    if (m_session == nullptr || !m_session->loaded()) return;
    if (auto* bus = services().tryResolve<ICommandBus>())
        (void)bus->execute(std::make_unique<CompositionCommand>(*m_session, fresh, what));
    else
        m_session->applyComposition(fresh);
}

void ComposerPanel::showStatus()
{
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool on = loaded && m_session->on();
    // while Play waits for the tones of the loop clips, the button already shows Pause (TV7 a A)
    const bool running = on && (m_session->running() || m_session->isWaitingForTones());
    const bool loop = m_session != nullptr ? m_session->loop() : false;

    // Touch switches and buttons only when something has changed — the timer tick
    // comes 30 times per second, and setting a stylesheet is expensive.
    const int state = (loaded ? 1 : 0) | (on ? 2 : 0) | (running ? 4 : 0) | (loop ? 8 : 0);
    if (state != m_shown)
    {
        m_shown = state;
        {
            const QSignalBlocker rest(m_on);
            m_on->setChecked(on);
        }
        m_on->setEnabled(loaded);
        m_play->setEnabled(loaded);
        m_stop->setEnabled(loaded);
        m_play->setIcon(
            style()->standardIcon(running ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
        m_play->setToolTip(running ? tr("Pause") : tr("Play"));
        m_loop->setChecked(loop);
        m_loop->setStyleSheet(loop ? kButtonOn : QString());
        m_loop->setToolTip(loop ? tr("Loop the whole composition (ON)")
                                        : tr("Loop the whole composition"));
        m_timeline->setOn(on);
    }
    const bool resume = Session::resumeOn();
    if ((resume ? 1 : 0) != m_resumeShown)
    {
        m_resumeShown = resume ? 1 : 0;
        m_resume->setChecked(resume);
        m_resume->setStyleSheet(resume ? kButtonOn : QString());
        m_resume->setToolTip(
            resume ? tr("Resume after restart (ON): closing LumiViz brings the composition back "
                        "the way it was — Composer on or off, same position, playing or paused")
                   : tr("Resume after restart (off: the composition comes back loaded, with "
                        "the Composer off)"));
    }

    // Follow playhead (S102): only while the composition is running — a jump
    // while stopped leaves the excerpt where it is. The session reads the kind
    // from the settings; it is asked only when there is something to follow.
    m_timeline->setFollowPlayhead(!running || !m_followPlayhead->isChecked() || m_timeline->showsWholeTime()
                                  ? Timeline::FollowPlayhead::Off
                                  : Session::followPlayheadPageWise() ? Timeline::FollowPlayhead::PageWise
                                                                    : Timeline::FollowPlayhead::Continuous);
    const std::int64_t position = loaded ? m_session->positionMs() : 0;
    // TV7 a (stage 29e): what is being computed is shown in the time field — A in its place, C and D after it
    QString time = loaded ? QStringLiteral("%1 / %2").arg(timeText(position), timeText(m_session->lengthMs())) : QString();
    QString color;
    if (loaded && m_session->isWaitingForTones())
    {
        time = tr("Preparing sounds… %1 / %2").arg(m_session->tonesPrepared()).arg(m_session->tonesToPrepare());
        color = QStringLiteral("color: palette(highlight);");
    }
    else if (const AudioRouting::Preparation v = m_session != nullptr ? m_session->audioPreparation() : AudioRouting::Preparation{};
             loaded && v.total > 0)
    {
        // D in the warning color: notes are silent; C in the accent color: the previous state is still sounding
        time += v.gaps ? tr(" · some notes silent, preparing %1 / %2").arg(v.doneCount).arg(v.total)
                          : tr(" · updating sounds %1 / %2").arg(v.doneCount).arg(v.total);
        // the warning color as in the Match loudness dialog (LoudnessDialog)
        color = v.gaps ? QStringLiteral("color: #d8b400;") : QStringLiteral("color: palette(highlight);");
    }
    if (m_time->text() != time) m_time->setText(time);
    if (m_time->styleSheet() != color) m_time->setStyleSheet(color);
    m_timeline->setPosition(position);
    m_timeline->setLoop(loop, loaded ? m_session->secondPositionMs() : -1);
}

void ComposerPanel::showClip()
{
    const VisualClip* clip = m_timeline->selection();
    showCurve();   // the Curve Editor follows the clicked clip
    loadEnvelopes();  // C5: fetch the waveform of new songs
    // the curve of the whole composition (S100) is clicked: not a clip of a channel
    const bool total = clip != nullptr && m_timeline->isTotalSelected();
    // the blend mode exists only for images
    const bool image = clip != nullptr && !total &&
                      m_timeline->composition().channels[static_cast<std::size_t>(m_timeline->selectedChannel())].kind ==
                          ChannelKind::Visual;
    m_mixMode->setEnabled(image && m_timeline->edit());
    // on an audio clip the gain instead of the blend mode (S126, G2 a)
    const bool tone = clip != nullptr && !total && !image;
    m_mixTitle->setVisible(!tone);
    m_mixMode->setVisible(!tone);
    m_gainTitle->setVisible(tone);
    m_gain->setVisible(tone);
    m_gain->setEnabled(tone && m_timeline->edit());
    showMatchingButton();
    if (tone)
    {
        const QSignalBlocker silent(m_gain);
        m_gain->setValue(clip->gainDb);
    }
    // Sync on Effect Chain (C3c) follows the clicked clip
    if (m_session != nullptr)
        m_session->selectClip(clip != nullptr && !total ? m_timeline->selectedChannel() : -1,
                              clip != nullptr && !total ? m_timeline->selectedClip() : -1);
    // S101: VISUAL and AUDIO — one curve each, only for the image and only for the audio
    if (total && m_session != nullptr && m_timeline->selectedMasterKind() == MasterKind::Karaoke)
    {
        // KARAOKE (decision Patrik KS1: a): how strongly the karaoke layer is applied
        m_clipRow->setText(tr("KARAOKE · level curve of the karaoke layer · 0:00.0 – %1")
                                 .arg(timeText(clip->endMs)));
        m_clipRow->setToolTip(
            tr("How strongly the karaoke layer lies over the picture — the lyrics fade with this curve. "
               "It stands for itself: MASTER and VISUAL do not fade the lyrics. The layer must be on "
               "(the Karaoke check box); with the layer off this row shows nothing. Right-click the "
               "KARAOKE row for fades, shapes and the Curve Editor."));
        return;
    }
    if (total && m_session != nullptr && m_timeline->selectedMasterKind() != MasterKind::Total)
    {
        const bool visualRow = m_timeline->selectedMasterKind() == MasterKind::Image;
        m_clipRow->setText((visualRow ? tr("VISUAL · level curve of the picture only · 0:00.0 – %1")
                                        : tr("AUDIO · level curve of the sound only · 0:00.0 – %1"))
                                 .arg(timeText(clip->endMs)));
        m_clipRow->setToolTip(
            visualRow ? tr("A level curve for the picture only, on top of MASTER and the level curves of the "
                           "clips. The sound is not affected. Right-click the VISUAL row for fades, shapes "
                           "and the Curve Editor.")
                      : tr("A level curve for the sound only, on top of MASTER and the level curves of the "
                           "clips. The picture is not affected — but the visuals see the quieter sound. "
                           "Right-click the AUDIO row for fades, shapes and the Curve Editor."));
        return;
    }
    if (total && m_session != nullptr)
    {
        m_clipRow->setText(tr("MASTER · level curve of the whole composition · 0:00.0 – %1")
                                 .arg(timeText(clip->endMs)));
        m_clipRow->setToolTip(tr("The level curve of the whole composition — picture and sound, on top of the "
                                   "level curves of the clips. Right-click the MASTER row for fades, shapes "
                                   "and the Curve Editor."));
        return;
    }
    if (clip == nullptr || m_session == nullptr)
    {
        QString row = m_session != nullptr && m_session->loaded() ? tr("No clip selected") : QString();
        // the insert marker (S98): where "Paste" places the start of a clip
        if (const int k = m_timeline->markerChannel(); k >= 0 && !row.isEmpty())
            row = tr("Insert mark: %1 at %2")
                        .arg(m_timeline->composition().channels[static_cast<std::size_t>(k)].name,
                             timeText(m_timeline->markerMs()));
        m_clipRow->setText(row);
        m_clipRow->setToolTip(QString());
        return;
    }
    m_mixMode->setCurrentIndex(static_cast<int>(clip->mixMode));
    // The channel from the TIMELINE's version: during a step it is a moment ahead of
    // the session (a channel that has just been created).
    const Channel& channel =
        m_timeline->composition().channels[static_cast<std::size_t>(m_timeline->selectedChannel())];
    // on an image clip the blend mode, on an audio clip the position in the song at which the clip starts
    m_clipRow->setText(QStringLiteral("%1 · %2 · %3 – %4 · %5")
                             .arg(channel.name, QFileInfo(clip->file).fileName(),
                                  timeText(clip->startMs), timeText(clip->endMs),
                                  image ? trTable(mixModeName(clip->mixMode))
                                       : tr("from %1 in the song").arg(timeText(clip->onsetMs))));
    m_clipRow->setToolTip(QDir::toNativeSeparators(clip->file));
}

}  // namespace lumi::composer
