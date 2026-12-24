/**
 * @file ComposerPanel.cpp
 * @brief Composer: das Panel zum Ansehen (Stufe C2b)
 */

#include "composer/ComposerPanel.hpp"

#include "UI/panels/KaraokePanel.hpp"  // der eine Weg, die Karaoke-Ebene zu schalten (S101)
#include "UI/widgets/AudioFiles.hpp"
#include "UI/widgets/OperationHelp.hpp"  // das Menue des Rechtsklicks, testbar (S130)
#include "UI/widgets/FileDrag.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"  // das Datei-Icon der Komposition (S100)
#include "UI/widgets/VisualizerWidget.hpp"
#include "services/events/UIEvents.hpp"            // KaraokeEnabledChangedEvent (S101)
#include "visualizers/MultiEffectVisualizer.hpp"  // der Schalter der Karaoke-Ebene (S101)
#include "audio/IAudioEngine.hpp"
#include "composer/AppConnection.hpp"
#include "composer/Editing.hpp"
#include "composer/FormPresets.hpp"
#include "composer/CurveEditor.hpp"
#include "composer/LoudnessDialog.hpp"
#include "composer/Mixer.hpp"
#include "composer/MuteButton.hpp"
#include "composer/Session.hpp"
#include "loop/ExportWindow.hpp"  // Export audio... am Loop-Clip (Stufe 30c)
#include "loop/Loop.hpp"   // ein Loop als Clip im Audio-Kanal (S109)
#include "loop/OpenLoops.hpp"
#include "services/ICommandBus.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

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

namespace lumi::composer
{

namespace
{
const QString kButtonOn = QStringLiteral("QPushButton { background-color: #4a6fa5; border-radius: 4px; }");

/// Eine Kanalfarbe (0xRRGGBB) zum Zeichnen — aus (Kanal aus oder Composer
/// aus) derselbe Ton, blass.
QColor drawColor(std::int32_t color, bool an)
{
    QColor f = QColor::fromRgb(static_cast<QRgb>(color) | 0xFF000000u);
    if (!an) f = QColor::fromHsv(std::max(0, f.hue()), std::min(f.saturation(), 40), 110);
    return f;
}

/// Farbe der Clips eines Kanals (S100, Entscheid Patrik K1 b): die Farbe, die
/// der Kanal traegt — Bild-Kanaele kuehl, Audio-Kanaele warm, je Kanal ein
/// eigener Ton, einstellbar per Rechtsklick.
QColor channelColor(const Composition& in, int channel, bool an)
{
    return drawColor(in.colorOf(channel), an);
}

/// Die Ablage fuer Kopieren / Einfuegen (S98): ein Clip samt allem, was er
/// traegt, und seine Art. Eine fuer das ganze Programm.
struct Store
{
    bool full = false;
    Clip clip;
    ChannelKind art = ChannelKind::Visual;
};
Store g_store;

/// Einstellung: die Hoehe der Zeilen in der Zeitachse, in Prozent (S102, ZO9).
const QLatin1String kRowPercent("composer/rowHeightPercent");

/// So fein wird die Huellkurve eines Songs geholt (ein Wert je 50 ms).
constexpr int kEnvelopeMs = 50;

/// Abstand der Striche im Lineal, in Millisekunden: der kleinste, bei dem die
/// Beschriftungen nicht zusammenstossen (64 Pixel). Hineingezoomt bis auf
/// Zehntelsekunden (S102).
std::int64_t tickMs(double msJePixel)
{
    static constexpr std::array<std::int64_t, 15> kSteps = {100,    200,    500,    1000,    2000,
                                                             5000,   10000,  15000,  30000,   60000,
                                                             120000, 300000, 600000, 1800000, 3600000};
    if (msJePixel <= 0.0) return 1000;
    for (const std::int64_t s : kSteps)
        if (static_cast<double>(s) / msJePixel >= 64.0) return s;
    return kSteps.back();
}

/// Ein Schritt des Bearbeitens fuer Undo / Redo: die Fassung davor und danach.
/// Gilt nur fuer die Ladung, in der er entstand — nach Open oder Close
/// Composition tut er nichts mehr.
class CompositionCommand : public ICommand
{
public:
    CompositionCommand(Session& session, Composition after, QString was)
        : m_session(&session),
          m_loadCount(session.loadCount()),
          m_before(session.composition()),
          m_after(std::move(after)),
          m_was(was.toStdString())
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
    [[nodiscard]] std::string description() const override { return m_was; }

private:
    [[nodiscard]] bool valid() const { return m_session != nullptr && m_session->loadCount() == m_loadCount; }

    QPointer<Session> m_session;
    int m_loadCount;
    Composition m_before;
    Composition m_after;
    std::string m_was;
};
}  // namespace

// =============================================================================
// Zeitachse
// =============================================================================

Timeline::Timeline(QWidget* parent) : lumi::ui::Axis(kMasterRows, kFinestMsPerPixel, parent)
{
    setObjectName(QStringLiteral("composerZeitachse"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);  // sie rollt selbst (S102)
    setFocusPolicy(Qt::StrongFocus);  // Entf und Esc im Bearbeiten
    setAcceptDrops(true);             // Presets aus dem Effect Browser (C3b)
    setMouseTracking(true);           // die Zeit unter dem Zeiger im Lineal; im Bearbeiten der Zeiger an den Kanten
}

void Timeline::setComposition(const Composition& composition, bool loaded)
{
    m_composition = composition;
    m_loaded = loaded;
    setLength(loaded ? displayLength(composition) : 0);
    m_channel = -1;
    m_clip = -1;
    m_markerChannel = -1;
    // eine andere Komposition beginnt am Anfang, oben und mit der ganzen
    // Laenge auf der Breite (Entscheid Patrik ZO9: a)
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

void Timeline::setAn(bool an)
{
    if (an == m_an) return;
    m_an = an;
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
        // eine Kurve der ganzen Komposition (S100; S101: MASTER, VISUAL oder
        // AUDIO): ein Clip ueber [0, Laenge)
        if (clip != 0 || in.length() <= 0) return nullptr;
        store = in.curveAsClip(nullptr, masterArt(channel));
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
        in.setCurveFromClip(fresh, masterArt(channel));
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
    // Luft hinter dem Ende: sonst liesse sich nichts ueber das Ende hinaus
    // ziehen oder dahinter fallen lassen. Eine leere Komposition zeigt 30 s.
    const std::int64_t length = composition.length();
    return std::max<std::int64_t>(30000, length + std::max<std::int64_t>(10000, length / 5));
}

int Timeline::channelOfRow(int row) const
{
    return row;  // CH1 oben (Entscheid Patrik S95) — im Stapel liegt er zuunterst
}

QRect Timeline::clipRectangle(int row, const VisualClip& clip) const
{
    const int left = xOf(clip.startMs);
    const int right = xOf(clip.endMs);
    return {left, rowTop(row) + 3, std::max(2, right - left), rowHeight(row) - 6};
}

int Timeline::rowCount() const
{
    // im Bearbeiten eine Zeile mehr: die Flaeche, auf der ein neuer Kanal entsteht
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
    if (row < 0) return {};  // die Kurven der Komposition tragen keinen Dateinamen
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
    // die Unterkante der letzten Zeile im Fenster (gerollt kann sie ueber dem Rand liegen)
    const int bottom = std::max(kRulerHeight, rowTop(rows));

    // S102 (Entscheid Patrik ZO4: a): das Lineal bleibt beim Rollen stehen, die
    // Zeilen rollen darunter. Gezeichnet wird deshalb in zwei Gaengen mit je
    // einem Ausschnitt — erst die Zeilen, dann das Lineal. Was senkrecht durch
    // beide laeuft (Striche, Ende, Toenung, Marken), steht in `unterlage` und
    // `auflage` und wird in beiden Gaengen gezeichnet; der Ausschnitt laesst
    // jeweils nur seinen Teil durch.
    const Areas excerpts = areas();
    const QRect& rulerArea = excerpts.ruler;
    const QRect& rowsArea = excerpts.rows;
    // S102, Zeit-Zoom: die Spalte der Kanalnamen bleibt beim waagrechten Rollen
    // stehen. Alles, was an einer Zeit haengt, wird deshalb nur rechts von ihr
    // gezeichnet (ab ihrer Trennlinie — dort steht die Abspielmarke bei null).
    const QRect& rulerTime = excerpts.rulerTime;
    const QRect& rowsTime = excerpts.rowsTime;

    const std::int64_t stepMs = tickMs(msJePixel());
    const std::int64_t endMs = m_composition.length();
    const int xEnd = xOf(endMs);
    const std::int64_t windowMs = m_loop ? m_composition.overlap() : 0;

    const auto drawBackdrop = [&] {
        // --- die Striche des Lineals, mit ihrer Beschriftung
        drawRulerTicks(p, stepMs, bottom, [stepMs](std::int64_t ms) {
            // unter einer Sekunde Abstand mit der Zehntelsekunde
            return stepMs < 1000 ? ComposerPanel::timeText(ms)
                                    : ComposerPanel::timeText(ms).section(QLatin1Char('.'), 0, 0);
        });
        // --- das Ende: folgt es dem letzten Clip, eine duenne Linie; ist es fest
        //     gesetzt, eine eigene Marke — und die leere Strecke davor schraffiert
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

        // (Die Blende der ganzen Komposition stand bis S99 als Keil im Lineal; seit
        //  S100 zeigt die Zeile MASTER darunter die ganze Kurve.)

        // --- die Fenster der Ueberlappung (S99, Entscheid Patrik): bei Loop sind
        //     die ersten und die letzten Sekunden getoent — was im vorderen laeuft,
        //     laeuft zugleich mit dem im hinteren. Ein Strich an jeder Grenze.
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
        // --- die Grenzen der Fenster, ueber den Clips: dort endet das vordere und beginnt das hintere
        if (windowMs > 0)
        {
            p.setPen(QPen(QColor(90, 200, 170, 200), 1.0, Qt::DashLine));
            const int xFront = xOf(windowMs);
            const int xBack = xOf(m_composition.roundTripMs());
            p.drawLine(xFront, 0, xFront, bottom);
            p.drawLine(xBack, 0, xBack, bottom);
        }

        // --- Abspielmarke — und im Fenster der Ueberlappung eine zweite, blassere
        //     an der Stelle des Endes, die zugleich laeuft
        if (m_secondMs >= 0)
        {
            QPen second(QColor(255, 90, 70, 120), 2.0);
            if (!m_an) second.setStyle(Qt::DashLine);
            p.setPen(second);
            const int xSecond = xOf(m_secondMs);
            p.drawLine(xSecond, 0, xSecond, bottom);
        }
        const int x = xOf(position());
        QPen marker(QColor(255, 90, 70), 2.0);
        if (!m_an) marker.setStyle(Qt::DashLine);
        p.setPen(marker);
        p.drawLine(x, 0, x, bottom);
    };

    // --- erster Gang: die Zeilen, unter dem Lineal
    p.setClipRect(rowsTime);
    drawBackdrop();

    // --- Kanaele: in der Reihenfolge der Datei, CH1 oben
    p.setFont(font());
    // Zeile -1, unter dem Lineal: die Pegelkurve der ganzen Komposition (S100)
    // als ein Clip ueber die ganze Laenge — gezeichnet und bedient wie ein Clip.
    // S101: darunter VISUAL (nur das Bild) und AUDIO (nur der Ton), ebenso.
    Channel master[kMasterRows];
    master[0].name = tr("MASTER");
    master[1].name = tr("VISUAL");
    master[2].name = tr("AUDIO");
    master[3].name = tr("KARAOKE");  // Entscheid Patrik KS1: a — die Karaoke-Ebene
    for (int m = 0; m < kMasterRows; ++m)
        if (Clip store; clipIn(m_composition, masterOfRow(m - kMasterRows), 0, store) != nullptr)
            master[m].clips.push_back(store);
    for (int row = -kMasterRows; row < rows; ++row)
    {
        const int k = row < 0 ? masterOfRow(row) : channelOfRow(row);
        const Channel& channel =
            row < 0 ? master[row + kMasterRows] : m_composition.channels[static_cast<std::size_t>(k)];
        const int top = rowTop(row);
        const int high = rowHeight(row);  // die Zeile MASTER ist niedriger (M17)
        if (top + high < kRulerHeight || top > height()) continue;  // aus dem Fenster gerollt
        p.setClipRect(rowsArea);
        p.setPen(line);
        p.drawLine(0, top + high, width(), top + high);

        QColor name = text;
        if (!channel.an) name.setAlpha(110);
        p.setPen(name);
        const QString title = channel.an ? channel.name : tr("%1 (off)").arg(channel.name);
        // passt der Name nicht mehr in die Zeile, bleibt er weg (Entscheid Patrik ZO3: a)
        if (nameFits(high))
            p.drawText(QRect(8, top, kHeaderWidth - 12, high), Qt::AlignLeft | Qt::AlignVCenter,
                       fontMetrics().elidedText(title, Qt::ElideRight, kHeaderWidth - 12));

        p.setClipRect(rowsTime);
        for (int c = 0; c < static_cast<int>(channel.clips.size()); ++c)
        {
            const VisualClip& clip = channel.clips[static_cast<std::size_t>(c)];
            const QRect r = clipRectangle(row, clip);
            if (r.right() < kHeaderWidth || r.left() > width()) continue;  // aus dem Fenster gerollt
            const bool selected = k == m_channel && c == m_clip;
            const bool tone = channel.art == ChannelKind::Audio;
            // die Master-Zeilen in Grau — VISUAL mit kuehlem, AUDIO mit warmem
            // Stich, wie die zwei Farbreihen der Kanaele (von mir gesetzt)
            // — KARAOKE mit einem Stich ins Gruene
            const QColor masterColor = k == kMasterVisual      ? QColor(84, 100, 124)
                                       : k == kMasterAudio     ? QColor(120, 100, 84)
                                       : k == kMasterKaraoke ? QColor(88, 112, 96)
                                                             : QColor(96, 100, 112);
            const QColor color = isMaster(k) ? (m_an ? masterColor : masterColor.darker(130))
                                              : channelColor(m_composition, k, m_an && channel.an && clip.an);
            p.setPen(selected ? QPen(pal.color(QPalette::Highlight), 2.0) : QPen(color.darker(150), 1.0));
            p.setBrush(color);
            // hineingezoomt kann ein Clip viele tausend Pixel breit sein: gezeichnet
            // wird nur, was im Fenster liegt (und etwas mehr, fuer die runden Ecken)
            p.drawRoundedRect(r.intersected(QRect(kHeaderWidth - 12, r.top(), width() - kHeaderWidth + 24,
                                                  r.height())),
                              4, 4);

            // Ton (C5): die Wellenform des Songs — so hoch, wie der Pegel des
            // Clips sie laesst; man sieht die Blenden an ihr
            const auto envelope = tone ? m_envelopes.constFind(clip.file) : m_envelopes.constEnd();
            if (envelope != m_envelopes.constEnd() && !envelope->values.empty() && envelope->msPerValue > 0 &&
                r.width() > 8 && clip.durationMs() > 0)
            {
                const double duration = static_cast<double>(clip.durationMs());
                const double half = (r.height() - 6) / 2.0;
                const double center = r.center().y() + 0.5;
                const auto values = static_cast<std::int64_t>(envelope->values.size());
                const QColor waveform(255, 255, 255, 95);
                double level = -1.0;  // noch nicht gerechnet
                for (int x = std::max(r.left() + 1, kHeaderWidth - 1); x < std::min(r.right(), width()); ++x)
                {
                    const double a0 = static_cast<double>(x - r.left()) / r.width();
                    const double a1 = static_cast<double>(x + 1 - r.left()) / r.width();
                    const auto imClip = static_cast<std::int64_t>(a0 * duration);
                    // den Pegel nur alle vier Pixel neu rechnen
                    if (level < 0.0 || (x - r.left()) % 4 == 1) level = clip.levelAt(imClip);
                    // der groesste Ausschlag in dem Stueck Song, das dieses Pixel zeigt
                    const std::int64_t from = clip.songPosition(imClip) / envelope->msPerValue;
                    const std::int64_t to = std::max(
                        from + 1, clip.songPosition(static_cast<std::int64_t>(a1 * duration)) / envelope->msPerValue);
                    float peak = 0.0f;
                    for (std::int64_t i = std::max<std::int64_t>(0, from); i < std::min(to, values); ++i)
                        peak = std::max(peak, envelope->values[static_cast<std::size_t>(i)]);
                    const double high = std::max(0.5, peak * level * half);
                    p.fillRect(QRectF(x, center - high, 1.0, 2.0 * high), waveform);
                }
            }

            // Ein Loop (S109): statt einer Wellenform ein gestrichelter Strich an
            // jeder Stelle, an der er von vorn beginnt — nur, solange die
            // Striche nicht zusammenlaufen
            if (tone && isLoop(clip.file) && r.width() > 8)
            {
                const std::int64_t pass = songLength(clip.file);
                if (pass > 0 && static_cast<double>(pass) / msJePixel() >= 6.0)
                {
                    p.setPen(QPen(QColor(255, 255, 255, 150), 1.0, Qt::DashLine));
                    for (std::int64_t imClip = pass - clip.onsetMs % pass; imClip < clip.durationMs();
                         imClip += pass)
                    {
                        const int x = xOf(clip.startMs + imClip);
                        if (x >= kHeaderWidth && x <= width()) p.drawLine(x, r.top() + 2, x, r.bottom() - 1);
                    }
                }
            }

            // die Pegelkurve: Hoehe im Clip = Pegel
            if (!clip.isFullLevel() && r.width() > 8 && clip.durationMs() > 0)
            {
                QPainterPath curve;
                // nur das sichtbare Stueck des Clips, damit die Kurve auch
                // hineingezoomt fein bleibt — ganz im Fenster: von 0 bis 1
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

            // das Teil, an dem der Curve Editor haengt: ein Strich unten im Clip
            if (selected && hasPart(clip, m_part))
            {
                const Area range = rangeOf(clip, m_part);
                const int x0 = std::max(r.left() + 1, xOf(clip.startMs + range.fromMs));
                const int x1 = std::min(r.right() - 1, xOf(clip.startMs + range.toMs));
                if (x1 > x0) p.fillRect(QRect(x0, r.bottom() - 3, x1 - x0, 3), QColor(255, 220, 120));
            }

            p.setPen(Qt::white);
            // der Name bleibt am linken Rand des Fensters stehen, wenn der
            // Anfang des Clips hinausgerollt ist (von mir gesetzt, S102)
            QRect nameField = r.adjusted(6, 0, -4, 0);
            nameField.setLeft(std::max(r.left(), kHeaderWidth) + 6);
            // das Gain eines Ton-Clips als Marke rechts im Clip (S126, G2 a) —
            // am rechten Rand des Fensters stehend, wenn das Ende hinausgerollt ist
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
                // ausgeschaltet (S126, D1 c): blasse Schrift und „(off)", wie am Kanal
                const QString clipName = QFileInfo(clip.file).completeBaseName();
                if (!clip.an) p.setPen(QColor(255, 255, 255, 140));
                p.drawText(nameField, Qt::AlignLeft | Qt::AlignVCenter,
                           fontMetrics().elidedText(clip.an ? clipName : tr("%1 (off)").arg(clipName),
                                                    Qt::ElideRight, std::max(0, nameField.width())));
            }

            // Griffe der Blenden (C4), nur im Bearbeiten: oben im Clip je ein
            // Quadrat fuer die Laenge; am angeklickten Clip die Bézier-Anfasser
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
                    // die Hebel: vom Fuss der Blende (Pegel null) zum ersten, von
                    // ihrem Kopf (Grundpegel) zum zweiten Anfasser — die
                    // Ausblendung laeuft rueckwaerts, ihr Fuss liegt rechts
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
                // Griffe der Stuecke: eine Raute in der Mitte (verschieben), je
                // ein Strich an den Kanten (Weite)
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

    // --- ein Drag von aussen: die Zeile, in die er faellt, und die Stelle
    if (m_dropPlace.x() >= 0 && rowAt(m_dropPlace.y()) >= 0)
    {
        const int k = channelAt(m_dropPlace.y());
        const int row = k >= 0 ? k : rows;  // unter der letzten Zeile: ein neuer Kanal
        const QRect target(kHeaderWidth, rowTop(row), width() - kHeaderWidth, rowHeight(row));
        // Der Schatten (Wunsch Patrik S98): jeder Clip dort, wo er landen
        // wuerde — mit seinem Anfang als Strich. Faellt hier nichts (eine
        // Zeile der anderen Art), bleibt die Zeile dunkel.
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
            const QRect r = clipRectangle(s.channel, ghost);  // Zeile = Kanal, auch fuer den neuen unter der letzten
            // die Farbe des Zielkanals — unter der letzten Zeile die, die der neue Kanal bekaeme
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
            const int xFall = xOf(shadow.front().startMs);
            p.setPen(QPen(pal.color(QPalette::Highlight), 2.0));
            p.drawLine(xFall, target.top(), xFall, target.bottom());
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

    // --- die Einfuegemarke (S98): ihre Zeile leicht hervorgehoben, ein Strich
    //     mit einem Dreieck am Kopf — dorthin legt „Einfuegen" den Anfang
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

    // --- ein Kanal wird am Namen gezogen (S100): seine Zeile hervorgehoben, ein
    //     Strich an der Kante der Zeile, an der er landet
    if (m_channelDrag >= 0 && m_channelTarget >= 0 && m_channelDrag < rows)
    {
        QColor bright = pal.color(QPalette::Highlight);
        bright.setAlpha(45);
        p.fillRect(QRect(0, rowTop(m_channelDrag), width(), rowHeight(m_channelDrag)), bright);
        if (m_channelTarget != m_channelDrag)
        {
            // nach unten gezogen landet er UNTER der Zielzeile, nach oben ueber ihr
            const int y = rowTop(m_channelTarget + (m_channelTarget > m_channelDrag ? 1 : 0));
            p.setPen(QPen(pal.color(QPalette::Highlight), 3.0));
            p.drawLine(0, y, width(), y);
        }
    }
    p.setClipRect(rowsTime);
    drawTopLayer();

    // --- zweiter Gang: das Lineal, ueber allem, was darunter gerollt ist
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

void Timeline::setEditing(bool an)
{
    if (an == m_edit) return;
    abortDrag();
    m_edit = an;
    if (!an) unsetCursor();
    if (!an) m_markerChannel = -1;  // die Einfuegemarke gibt es nur im Bearbeiten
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
    if (selection() == nullptr)  // den Clip gibt es nicht mehr
    {
        m_channel = -1;
        m_clip = -1;
    }
    if (m_markerChannel >= static_cast<int>(composition.channels.size())) m_markerChannel = -1;
    updateGeometry();
    adjustScrolling();
    update();
    Q_EMIT selectionChanged();  // auch bei gleicher Auswahl: der Clip kann neue Zeiten haben
}

std::int64_t Timeline::snap(std::int64_t timeMs, const Composition& in, int exceptChannel,
                              int exceptClip) const
{
    // so viele Millisekunden sind acht Pixel
    const std::int64_t isClose =
        length() > 0 ? static_cast<std::int64_t>(8.0 * msJePixel())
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
    const QRect r = clipRectangle(rowOf(channel), c);  // Zeile = Kanal (CH1 oben)
    if (r.width() < 24) return {-1, -1};     // zu schmal fuer Griffe
    // wo das Stueck gerade liegt — gestaucht, wenn der Platz nicht reicht
    const Area b = c.distribution().pieces[static_cast<std::size_t>(piece)];
    const int x0 = xOf(c.startMs + b.fromMs);
    const int x1 = xOf(c.startMs + b.toMs);
    if (which == 0) return {(x0 + x1) / 2, r.top() + 5};
    if (x1 - x0 < 28) return {-1, -1};  // die Kanten laegen auf der Raute
    return {which < 0 ? x0 : x1, r.top() + 5};
}

Timeline::Handle Timeline::gripAt(QPoint place, int* channel, int* clip, int* piece) const
{
    *channel = -1;
    *clip = -1;
    if (piece != nullptr) *piece = -1;
    const int row = rowAt(place.y());
    if (row == kNoRow) return Handle::None;  // das Lineal
    if (place.x() < kHeaderWidth) return Handle::None; // die Spalte der Kanalnamen deckt, was darunter rollt
    // die Zeile unter dem Lineal: die Kurve der ganzen Komposition (S100) — ein
    // Clip ueber die ganze Laenge, mit den Griffen der Kurve, ohne Kanten
    // (S101: vier solche Zeilen — MASTER, VISUAL, AUDIO, KARAOKE)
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
        // Blenden (C4): zuerst die Bézier-Anfasser des angeklickten Clips,
        // dann die Griffe oben im Clip — sie gehen den Kanten vor
        const auto isClose = [&place](QPoint p) { return p.x() >= 0 && (place - p).manhattanLength() <= 8; };
        // in zu niedrigen Zeilen gibt es keine Punkte der Kurve zu greifen (ZO3)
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
            // Stuecke (C4 Teil 2): die Raute in der Mitte geht vor, dann die
            // Blenden, zuletzt die Kanten der Stuecke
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
        // Die Kurve der Komposition laesst sich nicht verschieben. Ihre rechte
        // Kante ist das Ende der Komposition: steht es fest (Fixed end), laesst
        // es sich hier ziehen (Wunsch Patrik S100) — sonst folgt es dem letzten Clip.
        // Nur an der Zeile MASTER — VISUAL und AUDIO haben keine Kante (S101).
        if (total)
            return k == kMaster && m_composition.lengthMs > 0 && r.right() - place.x() <= 6 ? Handle::EdgeRight
                                                                                         : Handle::None;
        // Kanten: die aeusseren sechs Pixel — bei schmalen Clips nur rechts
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
    // Die Laenge laesst sich an jeder Blende ziehen — auch an einer, deren Form
    // eigene Punkte hat (dann bleibt `blenden` fuer diese Seite ohne Form).
    (void)readFades(c, *fades);
    *clipRect = clipRectangle(rowOf(channel), c);  // Zeile = Kanal (CH1 oben)
    if (clipRect->width() < 24) return false;  // zu schmal fuer Griffe
    // wo die Blende gerade liegt — gestaucht, wenn der Platz nicht reicht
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
    const VisualClip& c = *clipIn(m_composition, channel, clip, store);  // es gibt ihn: `blendenBereich`
    // Anfasser hier nur fuer eine Blende mit EINEM Bézier-Abschnitt; eine Form
    // mit eigenen Punkten gehoert in den Curve Editor
    const ClipFade& fade = fadeIn ? c.in : c.out;
    if (fade.durationMs <= 0 || !simple(fade.form) ||
        fade.form.points.front().form != CurveShape::Bezier || x1 - x0 < 8)
        return {-1, -1};
    const BezierHandles& g = fade.form.points.front().bezier;
    const double bx = g[static_cast<std::size_t>(nr * 2)];
    const double by = g[static_cast<std::size_t>(nr * 2 + 1)];
    // die Ausblendung ist dieselbe Form, rueckwaerts gelesen (an der y-Achse gespiegelt)
    const double x = fadeIn ? bx : 1.0 - bx;
    const double level = by * c.baseLevel;
    return {x0 + static_cast<int>(x * (x1 - x0) + 0.5),
            r.bottom() - 1 - static_cast<int>(level * (r.height() - 3) + 0.5)};
}

void Timeline::setFadeShape(int channel, int clip, bool fadeIn, CurveShape form)
{
    if (!m_edit || !m_loaded) return;
    QRect r;
    int x0 = 0;
    int x1 = 0;
    Fades b;
    if (!fadeRange(channel, clip, fadeIn, &r, &x0, &x1, &b)) return;
    Composition fresh = m_composition;
    Clip store;
    VisualClip c = *clipIn(fresh, channel, clip, store);  // es gibt ihn: `blendenBereich`
    // nur diese Seite: die andere behaelt ihre Form, auch eine mit eigenen Punkten
    ClipFade& fade = fadeIn ? c.in : c.out;
    const BezierHandles grips =
        simple(fade.form) ? fade.form.points.front().bezier : kDefaultBezier;
    fade.form = simpleFade(form, grips);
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
    LevelShape form;
    if (!formpresets::load(formpresets::find(FormArt::Fade, name).filePath, FormArt::Fade, form)) return;
    VisualClip c = *pointer;
    ClipFade& fade = fadeIn ? c.in : c.out;
    fade.form = form;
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
    LevelShape form;
    if (!formpresets::load(formpresets::find(FormArt::Piece, name).filePath, FormArt::Piece, form)) return;
    c.pieces[static_cast<std::size_t>(piece)].form = form;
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
        // eine Blende, die es noch nicht gibt, entsteht hier — sonst gaebe es nichts zu zeichnen
        if (!m_edit || (part.art != PartKind::In && part.art != PartKind::Off)) return;
        Composition fresh = m_composition;
        VisualClip c = *pointer;
        (part.art == PartKind::In ? c.in : c.out).durationMs = std::min<std::int64_t>(2000, c.durationMs() / 4);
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
    if (k.art != ChannelKind::Audio || clip < 0 || clip >= static_cast<int>(k.clips.size())) return;
    Clip& c = k.clips[static_cast<std::size_t>(clip)];
    if (c.gainDb == 0.0) return;
    c.gainDb = 0.0;
    apply(fresh, channel, clip);
    Q_EMIT edited(fresh, tr("Reset gain"));
}

void Timeline::toggleClip(int channel, int clip, bool an)
{
    if (!m_edit || !m_loaded || isMaster(channel)) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    Channel& k = fresh.channels[static_cast<std::size_t>(channel)];
    if (clip < 0 || clip >= static_cast<int>(k.clips.size())) return;
    Clip& c = k.clips[static_cast<std::size_t>(clip)];
    if (c.an == an) return;
    c.an = an;
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, an ? tr("Enable clip") : tr("Disable clip"));
}

void Timeline::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!m_loaded || event->button() != Qt::LeftButton) return;
    const QPoint place = event->position().toPoint();
    int channel = -1;
    int clip = -1;
    (void)gripAt(place, &channel, &clip);
    if (clip < 0) return;
    // der erste Klick des Doppelklicks hat einen Zug vorbereitet — er gilt nicht
    abortDrag();
    Clip store;
    const VisualClip& c = *clipIn(m_composition, channel, clip, store);  // `griffBei` hat ihn gefunden
    const Part part = partAt(c, positionOf(place.x()) - c.startMs);
    if (part.art != PartKind::None) openCurve(channel, clip, part);
}

void Timeline::mousePressEvent(QMouseEvent* event)
{
    rememberButton(true);  // so lange laeuft der Ausschnitt nicht mit (ZO6)
    // Schwenken (S102, Entscheid Patrik ZO7: a): die mittlere Maustaste zieht
    // den Ausschnitt — nicht mitten in einem anderen Zug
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
        // ueber der Spalte der Kanalnamen: die erste sichtbare Stelle
        Q_EMIT jump(positionOf(std::max(place.x(), kHeaderWidth)));
        return;
    }
    // Am Kanalnamen (linke Spalte) laesst sich der Kanal an einen anderen Platz
    // ziehen (S100, Entscheid Patrik V1 a) — vorbereitet wird es hier, gezogen
    // erst, wenn die Maus sich bewegt.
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
    // Eine freie Stelle in einer Kanalzeile: dort steht ab jetzt die
    // Einfuegemarke (Entscheid Patrik S98) — eingerastet wie ein Clip, Alt frei.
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
    // Entscheid Patrik S95: ohne Taste anhalten, Ctrl kuerzen, Ctrl+Shift schieben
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
            // die Zeile unter der Maus: der Clip wechselt den Kanal — nur in
            // einen seiner Art (Bild zu Bild, Ton zu Ton)
            const int rows = static_cast<int>(m_beforeDrag.channels.size());
            const int underMouse = rowAt(place.y());
            const int row = std::clamp(underMouse, 0, rows - 1);
            if (underMouse >= 0 &&
                m_beforeDrag.channels[static_cast<std::size_t>(channelOfRow(row))].art ==
                    m_beforeDrag.channels[static_cast<std::size_t>(m_dragChannel)].art)
                target = channelOfRow(row);
            // einrasten darf der Anfang oder das Ende — was weniger weit weg liegt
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
                // die rechte Kante der Zeile MASTER: das feste Ende der Komposition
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
            // Entscheid Patrik S96: ein gestauchtes Teil von Hand aendern heisst,
            // erst den sichtbaren Stand festschreiben — danach bewegt sich nur,
            // was angefasst wird
            VisualClip fixed = old;
            bakeLength(fixed);
            const std::int64_t duration = fixed.durationMs();
            // die Laenge: nur die Dauer aendert sich, die Form bleibt — auch eine mit eigenen Punkten
            if (m_handle == Handle::FadeIn)
                fixed.in.durationMs = std::clamp<std::int64_t>(
                    snapped(mouse) - old.startMs, 0, std::max<std::int64_t>(0, duration - fixed.out.durationMs));
            else if (m_handle == Handle::FadeOut)
                fixed.out.durationMs = std::clamp<std::int64_t>(
                    old.endMs - snapped(mouse), 0, std::max<std::int64_t>(0, duration - fixed.in.durationMs));
            else
            {
                // ein Bézier-Anfasser: seine Lage im Rechteck der Blende, je 0…1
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
                LevelShape& form = (fadeIn ? fixed.in : fixed.out).form;
                if (!simple(form)) return;
                BezierHandles& g = form.points.front().bezier;
                g[nr * 2] = fadeIn ? x : 1.0 - x;  // die Ausblendung laeuft rueckwaerts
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
            // Beide schreiben zuerst den sichtbaren Stand fest (Entscheid Patrik
            // S96) und halten an den Nachbarn an: gezogen wird nie ins Stauchen.
            VisualClip fixed = old;
            const std::int64_t imClip = snapped(mouse) - old.startMs;
            if (m_handle == Handle::SegmentPlacement)
            {
                if (!moveSegment(fixed, m_dragSegment, imClip)) return;
            }
            else
            {
                // die Mitte bleibt: der Abstand der Maus zur Mitte ist die halbe Weite
                const Area now = rangeOf(old, {PartKind::Segment, m_dragSegment});
                const std::int64_t center = (now.fromMs + now.toMs) / 2;
                const std::int64_t half = imClip > center ? imClip - center : center - imClip;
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
    // die Laenge der Achse bleibt im Zug, wie sie war: aenderte sich der Massstab unter
    // der Maus, liefe der Clip ihr davon. Neu gemessen wird beim Loslassen.
    update();
}

void Timeline::abortDrag()
{
    m_channelDrag = -1;  // auch ein Kanal, der gerade am Namen gezogen wird, bleibt, wo er war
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
    // die Zeit unter dem Zeiger, solange er im Lineal steht (Wunsch Patrik S98)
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
        // ein Kanal wird am Namen gezogen: er fiele auf die Zeile unter der Maus
        if (m_channelTarget < 0 && (place - m_channelDragStart).manhattanLength() < 4) return;
        const int rows = static_cast<int>(m_composition.channels.size());
        // ueber dem ersten Kanal (Master-Zeilen, Lineal): an den ersten Platz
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
            setCursor(Qt::OpenHandCursor);  // am Kanalnamen: der Kanal laesst sich verschieben
        else if (grip == Handle::EdgeLeft || grip == Handle::EdgeRight)
            setCursor(Qt::SizeHorCursor);
        else if (grip != Handle::None && grip != Handle::Move)
            setCursor(Qt::PointingHandCursor);  // ein Griff der Blende
        else
            unsetCursor();
    }
}

void Timeline::mouseReleaseEvent(QMouseEvent* event)
{
    rememberButton(event->buttons() != Qt::NoButton);
    if (isPanning())
    {
        if (event->button() != Qt::MiddleButton) return;  // eine andere Taste: das Schwenken laeuft weiter
        finishPanning();
        return;
    }
    m_isDragging = false;
    if (m_channelDrag >= 0)
    {
        // der Kanal faellt auf seinen neuen Platz — ohne Bewegung war es nur ein Klick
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
    Q_EMIT selectionChanged();  // der Clip hat neue Zeiten
    QString was = tr("Change fade");
    switch (grip)
    {
        case Handle::Move: was = tr("Move clip"); break;
        case Handle::EdgeLeft:
        case Handle::EdgeRight: was = m_channel == kMaster ? tr("Change the end") : tr("Resize clip"); break;
        case Handle::SegmentPlacement: was = tr("Move shape"); break;
        case Handle::SegmentLeft:
        case Handle::SegmentRight: was = tr("Change shape width"); break;
        default: break;
    }
    Q_EMIT edited(m_composition, was);
}

void Timeline::keyPressEvent(QKeyEvent* event)
{
    if (m_edit && event->key() == Qt::Key_Escape && m_channelDrag >= 0)
    {
        // einen Kanal gezogen: Esc laesst ihn, wo er war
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
    // Ctrl+E: den angeklickten Clip ein- und ausschalten (S126, D1 c)
    if (m_edit && m_handle == Handle::None && selection() != nullptr && !isTotalSelected() &&
        event->key() == Qt::Key_E && event->modifiers() == Qt::ControlModifier)
    {
        toggleClip(m_channel, m_clip, !selection()->an);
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
    if (isMaster(m_channel)) return;  // eine Kurve der Komposition laesst sich nicht loeschen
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
// Einfuegemarke, Kopieren / Ausschneiden / Einfuegen (S98)
// -----------------------------------------------------------------------------

void Timeline::setMarker(int channel, std::int64_t positionMs)
{
    if (!m_edit || !m_loaded || channel >= static_cast<int>(m_composition.channels.size())) channel = -1;
    m_markerChannel = channel;
    m_markerMs = std::max<std::int64_t>(0, positionMs);
    update();
    Q_EMIT selectionChanged();  // die Clip-Zeile des Panels nennt die Marke
}

bool Timeline::isStoreFull(bool* tone)
{
    if (tone != nullptr) *tone = g_store.art == ChannelKind::Audio;
    return g_store.full;
}

void Timeline::clearStore()
{
    g_store = {};
}

bool Timeline::copy()
{
    const VisualClip* clip = selection();
    if (clip == nullptr || isMaster(m_channel)) return false;  // eine Kurve der Komposition ist kein Clip
    g_store.full = true;
    g_store.clip = *clip;
    g_store.art = m_composition.channels[static_cast<std::size_t>(m_channel)].art;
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
        // Ohne Marke (von mir gesetzt, S98): hinter den angeklickten Clip, in
        // dessen Kanal — Kopieren und gleich Einfuegen verdoppelt ihn.
        const VisualClip* clip = selection();
        if (clip == nullptr || isMaster(m_channel)) return false;
        channel = m_channel;
        start = clip->endMs;
    }
    Composition fresh = m_composition;
    const int slot = insertCopy(fresh, channel, g_store.art, g_store.clip, start);
    if (slot < 0) return false;  // ein Kanal der anderen Art
    // die Marke rueckt hinter den eingefuegten Clip: noch einmal Einfuegen haengt an
    if (m_markerChannel >= 0)
        m_markerMs = fresh.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(slot)].endMs;
    apply(fresh, channel, slot);
    Q_EMIT edited(fresh, tr("Paste clip"));
    return true;
}

bool Timeline::event(QEvent* event)
{
    // Kopieren, Ausschneiden, Einfuegen gehoeren hier der Zeitachse — auch wenn
    // das Hauptfenster dieselben Tasten als Kuerzel fuehrt.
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
    // ein Name, der in seine niedrige Zeile nicht passt, steht im Tooltip (ZO3)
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
// Neues hinein (C3b)
// -----------------------------------------------------------------------------

int Timeline::channelAt(int y) const
{
    const int row = rowAt(y);
    if (row < 0) return -1;  // Lineal und die Zeilen der Kurven der Komposition
    return row < static_cast<int>(m_composition.channels.size()) ? channelOfRow(row) : -1;
}

std::int64_t Timeline::songLength(const QString& file) const
{
    // Ein Loop, den das Loop-Panel offen hat: seine Laenge aendert sich beim
    // Bearbeiten — sie wird nicht gemerkt, sondern dort erfragt (S109).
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
    const bool tone = fresh.channels[static_cast<std::size_t>(channel)].art == ChannelKind::Audio;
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
    if (rowAt(place.y()) < 0) return false;  // Lineal und Master-Zeilen
    int channel = channelAt(place.y());

    // Songs fallen nur in Audio-Kanaele, Presets nur in Visual-Kanaele (C5).
    // Die Zeile bestimmt, was faellt; unter der letzten Zeile die erste Datei.
    const auto isSong = [this](const QString& file) {
        return m_audioExtensions.contains(QFileInfo(file).suffix(), Qt::CaseInsensitive);
    };
    const bool tone = channel >= 0 ? fresh.channels[static_cast<std::size_t>(channel)].art == ChannelKind::Audio
                                : isSong(files.first());
    QStringList fitting;
    for (const QString& file : files)
        if (isSong(file) == tone) fitting << file;
    if (fitting.isEmpty()) return false;
    // unter der letzten Zeile: ein neuer Kanal dieser Art
    if (channel < 0) channel = insertChannel(fresh, {}, tone ? ChannelKind::Audio : ChannelKind::Visual);

    const Collision impulse = !(keys & Qt::ControlModifier) ? Collision::Hold
                        : (keys & Qt::ShiftModifier)  ? Collision::Move
                                                        : Collision::Shorten;
    std::int64_t start = positionOf(std::max(place.x(), kHeaderWidth));
    if (!(keys & Qt::AltModifier)) start = snap(start, m_composition, -1, -1);
    int slot = -1;
    for (const QString& file : fitting)  // mehrere Dateien: hintereinander
    {
        // ein Song ist so lang, wie er ist — ohne Auskunft so lang wie ein
        // neuer Bild-Clip; dessen Laenge steht in den Settings (S98)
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
    // Auswahl und Einfuegemarke bleiben bei ihrem Kanal (die Kurve der Komposition bleibt, was sie ist)
    if (m_markerChannel >= 0) m_markerChannel = slotAfterMove(m_markerChannel, from, to);
    apply(fresh, m_channel >= 0 ? slotAfterMove(m_channel, from, to) : m_channel, m_clip);
    Q_EMIT edited(fresh, tr("Move channel"));
}

void Timeline::sortChannels(bool visualFirst)
{
    if (!m_edit || !m_loaded) return;
    Composition fresh = m_composition;
    const std::vector<int> slot = sortByKind(fresh, visualFirst);
    if (slot.empty()) return;  // lag schon so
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
    // unter null: zurueck auf die Reihe — die erste Farbe seiner Art, die kein anderer traegt
    k.color = -1;
    k.color = color >= 0 ? (color & 0xFFFFFF) : fresh.freeColor(k.art);
    if (k.color == m_composition.colorOf(channel) &&
        m_composition.channels[static_cast<std::size_t>(channel)].color >= 0)
        return;  // dieselbe Farbe: kein Schritt fuer Undo
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, color >= 0 ? tr("Change channel color") : tr("Reset channel color"));
}

void Timeline::setChannelOn(int channel, bool an)
{
    if (!m_edit || !m_loaded) return;
    if (channel < 0 || channel >= static_cast<int>(m_composition.channels.size())) return;
    Composition fresh = m_composition;
    fresh.channels[static_cast<std::size_t>(channel)].an = an;
    apply(fresh, m_channel, m_clip);
    Q_EMIT edited(fresh, an ? tr("Enable channel") : tr("Disable channel"));
}

void Timeline::dragEnterEvent(QDragEnterEvent* event)
{
    if (m_edit && m_loaded && !dropFileList(event->mimeData()).isEmpty())
    {
        // nur Songs: unter der letzten Zeile entstuende ein Audio-Kanal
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
    // im Lineal faellt nichts — und nichts in eine Zeile der anderen Art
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
    // S130 (Wunsch Patrik): ein Loop-Clip laesst sich im Panel Loop oeffnen — auch ohne Edit
    const auto loopEntry = [&](QMenu& m) {
        if (clip < 0 || isMaster(channel)) return;
        const Channel& k = m_composition.channels[static_cast<std::size_t>(channel)];
        if (k.art != ChannelKind::Audio) return;
        const QString file = k.clips[static_cast<std::size_t>(clip)].file;
        if (!isLoop(file)) return;
        QAction* a = m.addAction(tr("Open in Loop panel"), this, [this, file] { Q_EMIT openLoopInPanel(file); });
        a->setObjectName(QStringLiteral("composerOpenInLoopPanel"));
        // Stufe 30c (WX6 a): der Loop ueber Versatz und Laenge des Clips als WAV
        QAction* e = m.addAction(tr("Export audio..."), this, [this, channel, clip] { Q_EMIT exportLoop(channel, clip); });
        e->setObjectName(QStringLiteral("composerExportLoopAudio"));
        m.addSeparator();
    };
    if (!m_edit)
    {
        // ohne Edit gibt es nichts zu aendern — der Zoom gehoert nicht dazu (S102)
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
        // Blenden (C4): die Form je Seite. Eine Form mit eigenen Punkten traegt
        // keinen Haken — eine Wahl hier ersetzt sie durch die einfache Form.
        Clip store;  // traegt die Kurve der Komposition, wenn ihre Zeile gemeint ist (S100)
        {
            const VisualClip& selected = *clipIn(m_composition, channel, clip, store);
            // Die Liste sind die Blenden-Presets — mitgelieferte und eigene; der
            // Haken sitzt an dem, dessen Form die Blende gerade traegt.
            const std::vector<formpresets::Entry> presets = formpresets::list(FormArt::Fade);
            for (const bool fadeIn : {true, false})
            {
                const ClipFade& fade = fadeIn ? selected.in : selected.out;
                const bool showing = fade.durationMs > 0 && simple(fade.form);
                QMenu* shapes = menu.addMenu(fadeIn ? tr("Fade in") : tr("Fade out"));
                bool found = false;
                for (const formpresets::Entry& e : presets)
                {
                    QAction* a = shapes->addAction(e.name);
                    a->setCheckable(true);
                    LevelShape f;
                    if (!found && fade.durationMs > 0 && formpresets::load(e.filePath, FormArt::Fade, f) &&
                        same(f, fade.form))
                    {
                        a->setChecked(true);
                        found = true;
                    }
                    connect(a, &QAction::triggered, this, [this, channel, clip, fadeIn, name = e.name] {
                        setFadePreset(channel, clip, fadeIn, name);
                    });
                }
                if (!presets.empty()) continue;
                // ohne Preset-Ordner (die App findet `asset/composer` nicht): die sieben festen Formen
                for (int f = 0; f < kCurveShapes; ++f)
                {
                    const auto form = static_cast<CurveShape>(f);
                    QAction* a = shapes->addAction(QString::fromLatin1(curveShapeName(form)));
                    a->setCheckable(true);
                    a->setChecked(showing && fade.form.points.front().form == form);
                    connect(a, &QAction::triggered, this, [this, channel, clip, fadeIn, form] {
                        setFadeShape(channel, clip, fadeIn, form);
                    });
                }
            }
            menu.addSeparator();
        }
        // die Kurven im Curve Editor (C4 Teil 2) und die Stuecke mitten im Clip
        {
            const VisualClip& c = *clipIn(m_composition, channel, clip, store);
            const std::int64_t time = positionOf(place.x()) - c.startMs;
            const Part below = partAt(c, time);
            menu.addAction(tr("Edit fade in curve..."), this,
                           [this, channel, clip] { openCurve(channel, clip, {PartKind::In, -1}); });
            menu.addAction(tr("Edit fade out curve..."), this,
                           [this, channel, clip] { openCurve(channel, clip, {PartKind::Off, -1}); });
            if (below.art == PartKind::Segment)
            {
                // die Stueck-Presets, wie bei den Blenden
                const ClipSegment& piece = c.pieces[static_cast<std::size_t>(below.piece)];
                QMenu* shapes = menu.addMenu(tr("Shape"));
                bool found = false;
                for (const formpresets::Entry& e : formpresets::list(FormArt::Piece))
                {
                    QAction* a = shapes->addAction(e.name);
                    a->setCheckable(true);
                    LevelShape f;
                    if (!found && formpresets::load(e.filePath, FormArt::Piece, f) && same(f, piece.form))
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
        if (!isMaster(channel))  // eine Kurve der Komposition ist kein Clip
        {
            const VisualClip& c = *clipIn(m_composition, channel, clip, store);
            // S126, D1 c: den Clip ein- und ausschalten, wie den Kanal
            QAction* clipAn = menu.addAction(tr("Clip enabled"));
            clipAn->setObjectName(QStringLiteral("composerClipEnabled"));
            clipAn->setCheckable(true);
            clipAn->setChecked(c.an);
            clipAn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
            clipAn->setEnabled(m_edit);
            connect(clipAn, &QAction::triggered, this,
                    [this, channel, clip](bool fadeIn) { toggleClip(channel, clip, fadeIn); });
            if (m_composition.channels[static_cast<std::size_t>(channel)].art == ChannelKind::Audio)
            {
                // S126, G2 a: nur an einem Ton-Clip mit Gain
                if (c.gainDb != 0.0)
                {
                    QAction* back = menu.addAction(tr("Reset gain (%1)").arg(ComposerPanel::gainText(c.gainDb)),
                                                      this, [this, channel, clip] { resetGain(channel, clip); });
                    back->setObjectName(QStringLiteral("composerResetGain"));
                    back->setEnabled(m_edit);
                }
                // S127, G5-4 a: der Dialog Match loudness mit diesem Clip als Ziel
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
        // Einfuegen (S98): an der Stelle des Klicks — sie wird zur Einfuegemarke
        if (clip < 0 && place.x() >= kHeaderWidth)
        {
            bool tone = false;
            const bool full = isStoreFull(&tone);
            QAction* here = menu.addAction(tr("Paste clip here"), this, [this, row, place] {
                setMarker(row, snap(positionOf(place.x()), m_composition, -1, -1));
                (void)paste();
            });
            here->setShortcut(QKeySequence::Paste);
            here->setEnabled(full && tone == (k.art == ChannelKind::Audio));
            menu.addSeparator();
        }
        menu.addAction(tr("Rename channel..."), this, [this, row, old = k.name] {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("Rename Channel"), tr("Name:"),
                                                       QLineEdit::Normal, old, &ok);
            if (ok) renameChannel(row, name);
        });
        QAction* an = menu.addAction(tr("Channel enabled"));
        an->setCheckable(true);
        an->setChecked(k.an);
        connect(an, &QAction::triggered, this, [this, row](bool fadeIn) { setChannelOn(row, fadeIn); });
        // den Kanal verschieben (S100, Entscheid Patrik V1 a) — auch durch Ziehen am Namen
        const int last = static_cast<int>(m_composition.channels.size()) - 1;
        menu.addAction(tr("Move channel up"), this, [this, row] { shiftChannel(row, row - 1); })
            ->setEnabled(row > 0);
        menu.addAction(tr("Move channel down"), this, [this, row] { shiftChannel(row, row + 1); })
            ->setEnabled(row < last);
        // die Farbe des Kanals (S100, Entscheid Patrik K1 b)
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
    // nach Art ordnen (S100, Entscheid Patrik S1 a): innerhalb der Art bleibt die
    // Reihenfolge — das Bild aendert sich nicht. Grau, was schon so liegt.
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
// ZeitachsenRahmen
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
    // Ueber diesen Bus haengt die Sitzung Effect Chain an einen Clip (C3c).
    Session::setBus(eventBus());
    setupUI();
    showComposition();
}

ComposerPanel::~ComposerPanel()
{
    Session::setBus(nullptr);  // der Bus gehoert den Diensten des Panels
    // der Thread, der eine Huellkurve holt: abbrechen und auf ihn warten
    if (m_envelopeCancel) m_envelopeCancel->store(true);
    if (m_envelopeThread.joinable()) m_envelopeThread.join();
}

void ComposerPanel::loadEnvelopes()
{
    if (m_session == nullptr || !m_session->loaded()) return;
    for (const Channel& channel : m_timeline->composition().channels)
    {
        if (channel.art != ChannelKind::Audio) continue;
        for (const Clip& clip : channel.clips)
            // ein Loop ist keine Tondatei, die sich dekodieren liesse: er hat keine Wellenform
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
        m_envelopesPending.clear();  // ohne Engine keine Wellenform
        return;
    }
    if (m_envelopeThread.joinable()) m_envelopeThread.join();  // der vorige ist fertig
    m_envelopeRunning = m_envelopesPending.takeFirst();
    m_envelopeCancel = std::make_shared<std::atomic<bool>>(false);
    // Die ganze Datei zu dekodieren dauert spuerbar — in einem eigenen Thread
    // (wie Lyrics Sync); das Ergebnis kommt ueber die Ereignisschleife zurueck.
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
                panel->startEnvelope();  // der naechste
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

    // --- Kopf
    auto* header = new QHBoxLayout();
    m_an = new QCheckBox(tr("Composer on"), this);
    m_an->setObjectName(QStringLiteral("composerAn"));
    m_an->setToolTip(tr("On: the composition delivers the picture. Off: the effect chain does — "
                        "the composition stays loaded here and can be prepared."));
    header->addWidget(m_an);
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
    // Karaoke (S101, Entscheid Patrik KS1: a): derselbe Schalter wie „Karaoke
    // on" im Panel Karaoke, im Menue View und auf Ctrl+K — hier noch einmal,
    // weil die Zeile KARAOKE nur wirkt, wenn die Ebene an ist.
    m_karaoke = new QCheckBox(tr("Karaoke"), this);
    m_karaoke->setObjectName(QStringLiteral("composerKaraoke"));
    m_karaoke->setToolTip(
        tr("Switches the karaoke layer on and off — the same switch as \"Karaoke on\" in the Karaoke "
           "panel, View → Karaoke and Ctrl+K.\n\n"
           "On: the lyrics lie over the composition, as strongly as the KARAOKE row says.\n"
           "Off: no lyrics; the KARAOKE row has no effect."));
    m_karaoke->setChecked(MultiEffectVisualizer::karaokeEbene());
    connect(m_karaoke, &QCheckBox::clicked, this,
            [this](bool an) { KaraokePanel::setKaraokeOn(eventBus(), an); });
    if (IEventBus* bus = eventBus())
        m_eventSubscriptions.push_back(bus->subscribeScoped<KaraokeEnabledChangedEvent>(
            [this](const KaraokeEnabledChangedEvent& e) { m_karaoke->setChecked(e.enabled); }));
    header->addWidget(m_karaoke);
    // Mute fuer Durchsagen (S101, Entscheid Patrik AM2: c): derselbe Knopf wie
    // im Panel Player — beide zeigen denselben Zustand
    header->addWidget(new MuteButton(services(), this));
    // Scroll with playhead (S102, Entscheid Patrik ZO6): hineingezoomt folgt der
    // Ausschnitt der laufenden Abspielmarke. Nicht „Follow player" — der koppelt
    // Start und Stopp mit dem Player (Konzept §4).
    m_followPlayhead = new QCheckBox(tr("Scroll with playhead"), this);
    m_followPlayhead->setObjectName(QStringLiteral("composerScrollWithPlayhead"));
    m_followPlayhead->setToolTip(
        tr("Zoomed into the time, the timeline shows only a part of the composition.\n\n"
           "On: while the composition plays, the view follows the playhead — smoothly, with the "
           "playhead in the middle, or page by page (Settings → Panels → Scroll with playhead).\n"
           "Off: the view stays where you put it.\n\n"
           "While a mouse button is held down in the timeline, the view never moves by itself."));
    m_followPlayhead->setChecked(Session::followPlayheadOn());
    connect(m_followPlayhead, &QCheckBox::toggled, this, [](bool an) { Session::setFollowPlayheadOn(an); });
    // Fit (S102, Entscheid Patrik ZO8: a): setzt den Zoom zurueck, sein Tooltip nennt die Gesten
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("composerFit"));
    fit->setToolTip(tr("Shows the whole composition again: its full length on the width, the rows at "
                       "normal height (Ctrl+0).\n\nIn the timeline:\n%1")
                        .arg(Timeline::zoomGestures().join(QLatin1Char('\n'))));
    header->addStretch(1);
    root->addLayout(header);

    // --- Datei-Zeile (eine eigene Zeile: der Kopf waere sonst breiter als ein
    //     schmal angedocktes Panel)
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
    // das Datei-Icon der Komposition vor dem Namen (S100, Entscheid Patrik I1 a)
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
    // Scroll with playhead und Fit (S102) stehen rechts in dieser Zeile: in der
    // ersten machten sie das Panel breiter (seine schmalste Breite bestimmt die erste)
    header->addWidget(m_followPlayhead);
    header->addWidget(fit);
    root->addLayout(header);

    // --- Zeitachse: sie rollt bei vielen Kanaelen selbst, das Lineal bleibt
    //     stehen (S102, Entscheid Patrik ZO4: a); der Rahmen stellt den Rollbalken
    m_timeline = new Timeline(this);
    root->addWidget(new TimelineFrame(m_timeline, this), 1);
    // die Hoehe der Zeilen merkt die App — fuer jede Komposition, ueber den
    // Neustart (Entscheid Patrik ZO9: a); der Zeit-Zoom wird nicht gemerkt
    m_timeline->setRowPercent(QSettings().value(kRowPercent, 100).toInt());
    connect(m_timeline, &Timeline::rowPercentChanged, this,
            [](int percent) { QSettings().setValue(kRowPercent, percent); });
    // Fit und Ctrl+0 (Vorgabe Patrik S100): das Kuerzel gilt, solange der
    // Fokus irgendwo im Panel sitzt
    connect(fit, &QPushButton::clicked, m_timeline, &Timeline::resetZoom);
    auto* fitShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_0), this);
    fitShortcut->setObjectName(QStringLiteral("composerFitShortcut"));
    fitShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(fitShortcut, &QShortcut::activated, m_timeline, &Timeline::resetZoom);

    // --- der angeklickte Clip
    m_clipRow = new QLabel(this);
    m_clipRow->setObjectName(QStringLiteral("composerClip"));
    m_clipRow->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* foot = new QHBoxLayout();
    foot->addWidget(m_clipRow, 1);
    // Das Ende der Komposition: folgt dem letzten Clip — oder steht fest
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
        m_mixMode->addItem(QString::fromLatin1(mixModeName(static_cast<MixMode>(i))));
    m_mixMode->setToolTip(tr("How the selected clip is mixed with what lies below it. "
                              "Can be changed while Edit is on."));
    foot->addWidget(m_mixMode);
    // am Ton-Clip steht an derselben Stelle das Gain (S126, Entscheid Patrik G2 a)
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
    // daneben der Dialog Match loudness (S127, Entscheid Patrik G5-4 a)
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

    // --- die Schleife der Komposition (S99, Entscheide Patrik): die Werte
    //     gehoeren zur Komposition und stehen in ihrer Datei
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
    connect(m_visualsOverlap, &QCheckBox::clicked, this, [this](bool an) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.visualsOverlap = an;
        applyEdit(fresh, an ? tr("Let visuals overlap themselves") : tr("Run visuals once in the loop"));
    });
    // der Limiter am Mixer (Entscheid Patrik G4b a, S127): gehoert zur
    // Komposition, Vorgabe an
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
    connect(m_limiter, &QCheckBox::clicked, this, [this](bool an) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.limiter = an;
        applyEdit(fresh, an ? tr("Turn on limiter") : tr("Turn off limiter"));
    });
    // Ein- und Ausblenden der ganzen Komposition (Entscheid Patrik S99: getrennt
    // von der Ueberlappung, gilt immer)
    // — in einer eigenen Zeile: zusammen mit den Haken waere das Panel zu breit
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
    connect(m_songsOverlap, &QCheckBox::clicked, this, [this](bool an) {
        if (m_session == nullptr || !m_session->loaded()) return;
        Composition fresh = m_session->composition();
        fresh.songsOverlap = an;
        applyEdit(fresh, an ? tr("Let songs overlap themselves") : tr("Play songs once in the loop"));
    });

    connect(m_edit, &QCheckBox::toggled, this, [this](bool an) {
        m_timeline->setEditing(an);
        showClip();
        showEnd();
    });
    connect(m_sync, &QCheckBox::clicked, this, [this](bool an) {
        if (m_session != nullptr) m_session->setSync(an);
    });
    connect(m_timeline, &Timeline::edited, this,
            [this](const Composition& fresh, const QString& was) { applyEdit(fresh, was); });
    connect(m_mixMode, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
        const VisualClip* clip = m_timeline->selection();
        if (clip == nullptr || m_session == nullptr || !m_timeline->edit()) return;
        if (m_timeline->isTotalSelected()) return;  // die Kurve der Komposition hat keine Mischart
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
        if (channel.art != ChannelKind::Audio) return;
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
        m_edit->setChecked(true);  // eine leere Komposition will bearbeitet werden
    });
    connect(m_load, &QPushButton::clicked, this, [this] {
        findWindow();
        if (m_window != nullptr) (void)openComposition(*m_window, this);
    });
    connect(m_timeline, &Timeline::filesDraggedIn, this, [this](const QStringList& files) {
        // Entscheid S88 (1a): eine Datei mit Host Switcher laeuft als Clip
        // unveraendert — der Composer sagt beim Hinzufuegen, dass dann zwei wechseln.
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

    connect(m_an, &QCheckBox::toggled, this, [this](bool an) {
        if (m_session != nullptr) m_session->setAn(an);
        m_shown = -1;  // liess es sich nicht schalten, springt der Haken zurueck
        showStatus();
    });
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_session == nullptr) return;
        if (m_session->running() || m_session->isWaitingForTones())  // waehrend des Wartens: abbrechen (TV7 a)
            m_session->pause();
        else
            m_session->play();
    });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        if (m_session != nullptr) m_session->stop();
    });
    connect(m_loop, &QPushButton::clicked, this, [this](bool an) {
        if (m_session != nullptr) m_session->setLoop(an);
        showStatus();
    });
    connect(m_resume, &QPushButton::clicked, this, [this](bool an) {
        Session::setResume(an);
        showStatus();
    });
    connect(m_timeline, &Timeline::jump, this, [this](qint64 position) {
        if (m_session != nullptr) m_session->jumpTo(position);
    });
    connect(m_timeline, &Timeline::selectionChanged, this, [this] { showClip(); });
    connect(m_timeline, &Timeline::openCurveRequested, this, [this](Part part) { openCurve(part); });
    connect(m_timeline, &Timeline::matchLoudness, this,
            [this](int channel, int clip) { (void)openMatching(channel, clip, true); });
    // S130: ueber den Bus, wie der Doppelklick im Audio Browser — das Panel Loop
    // fragt nach Ungespeichertem und kommt nach vorn
    connect(m_timeline, &Timeline::openLoopInPanel, this, [this](const QString& file) {
        if (auto* bus = services().tryResolve<IEventBus>()) bus->publish(LoadLoopEvent{file.toStdString()});
    });
    connect(m_timeline, &Timeline::exportLoop, this,
            [this](int channel, int clip) { (void)openLoopExport(channel, clip); });

    // Audiokanal (C5): was die Zeitachse ueber Songs wissen muss, kommt von der Audio-Engine
    // — dazu die Loops (S109, Loop_Konzept §4e): eine `.lvloop` faellt in einen
    // Audio-Kanal wie ein Song; ihre Laenge ist ein Durchlauf, die kennt die Datei.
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
    if (target.art != ChannelKind::Audio || clip < 0 || clip >= static_cast<int>(target.clips.size())) return false;
    const Clip& c = target.clips[static_cast<std::size_t>(clip)];
    if (!isLoop(c.file)) return false;
    // die Fassung, die das Panel Loop offen hat (auch ungespeichert, L7 a) — sonst die Datei
    lumi::loop::Loop loop;
    if (!lumi::loop::getOpenLoop(c.file, loop) && !lumi::loop::loadLoop(c.file, loop)) return false;
    loop.sanitize();

    IAudioEngine* engine = services().tryResolve<IAudioEngine>();
    lumi::loop::ExportRequest templateValue;
    templateValue.art = lumi::loop::ExportArt::Excerpt;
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

void ComposerPanel::setEditing(bool an)
{
    m_edit->setChecked(an);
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
        // ein eigenes Fenster des Panels (Entscheid Patrik S96) — keine Naht
        m_curves = new CurveWindow(this);
        connect(m_curves, &CurveWindow::clipChanged, this, [this](const VisualClip& clip, const QString& was) {
            if (m_session == nullptr || !m_session->loaded() || !m_timeline->edit()) return;
            const int k = m_timeline->selectedChannel();
            const int c = m_timeline->selectedClip();
            Composition fresh = m_session->composition();
            if (m_timeline->isTotalSelected())
            {
                // eine Kurve der ganzen Komposition (S100; S101: MASTER, VISUAL
                // oder AUDIO): die Lage der Stuecke wird zur festen Zeit
                fresh.setCurveFromClip(clip, m_timeline->selectedMasterKind());
                applyEdit(fresh, was);
                return;
            }
            if (k < 0 || k >= static_cast<int>(fresh.channels.size())) return;
            auto& clips = fresh.channels[static_cast<std::size_t>(k)].clips;
            if (c < 0 || c >= static_cast<int>(clips.size())) return;
            // nur die Pegelkurve: Datei, Zeiten und Mischart gehoeren der Zeitachse
            VisualClip& target = clips[static_cast<std::size_t>(c)];
            target.baseLevel = clip.baseLevel;
            target.in = clip.in;
            target.out = clip.out;
            target.pieces = clip.pieces;
            applyEdit(fresh, was);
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
                    : m_timeline->selectedMasterKind() == MasterArt::Image ? tr("Visual master")
                    : m_timeline->selectedMasterKind() == MasterArt::Audio  ? tr("Audio master")
                    : m_timeline->selectedMasterKind() == MasterArt::Karaoke ? tr("Karaoke master")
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
            // (der Curve Editor folgt ueber `auswahlGeaendert` → `zeigeClip`, auch nach Undo)
            showEnd();
            showMatchingButton();  // der letzte Ton-Clip kann gegangen sein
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
    // abgedockt ist das Panel sein eigenes Fenster — dann ueber alle suchen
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
    // die Schleife der Komposition (S99): der eingestellte Wert, auch wenn nur ein Teil wirkt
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
    const bool withoutFile = loaded && m_session->file().isEmpty();  // neu, noch nie gespeichert
    // der Stern wie in der Preset-Zeile: es gibt Ungespeichertes
    m_file->setText(loaded ? (withoutFile ? tr("untitled") : QFileInfo(m_session->file()).fileName()) +
                                   (open ? QStringLiteral(" *") : QString())
                             : QString());
    m_file->setToolTip(loaded && !withoutFile ? QDir::toNativeSeparators(m_session->file()) : QString());
    m_fileIcon->setVisible(loaded && !m_fileIcon->pixmap().isNull());
    m_save->setEnabled(open || withoutFile);
    m_saveAs->setEnabled(loaded);
    m_edit->setEnabled(loaded && m_matching == nullptr);  // grau, solange Match loudness offen ist (G5-2 a)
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
        [this](const Composition& fresh, const QString& was) { applyEdit(fresh, was); }, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_matching = dialog;
    // solange er offen ist, ruht das Bearbeiten: Edit grau, der Haken bleibt (G5-2 a)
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
    // S127, Wunsch Patrik nach G5-4 a: immer da, sobald eine Komposition
    // geladen ist — der Dialog gilt allen Ton-Clips, nicht dem angeklickten
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool hasAudio = loaded && std::any_of(m_session->composition().channels.begin(),
                                               m_session->composition().channels.end(), [](const Channel& k) {
                                                   return k.art == ChannelKind::Audio && !k.clips.empty();
                                               });
    m_matchingButton->setVisible(loaded);
    m_matchingButton->setEnabled(hasAudio && m_timeline->edit());
}

void ComposerPanel::applyEdit(const Composition& fresh, const QString& was)
{
    if (m_session == nullptr || !m_session->loaded()) return;
    if (auto* bus = services().tryResolve<ICommandBus>())
        (void)bus->execute(std::make_unique<CompositionCommand>(*m_session, fresh, was));
    else
        m_session->applyComposition(fresh);
}

void ComposerPanel::showStatus()
{
    const bool loaded = m_session != nullptr && m_session->loaded();
    const bool an = loaded && m_session->an();
    // wartet Play auf die Toene der Loop-Clips, zeigt der Knopf schon Pause (TV7 a A)
    const bool running = an && (m_session->running() || m_session->isWaitingForTones());
    const bool loop = m_session != nullptr ? m_session->loop() : false;

    // Schalter und Knoepfe nur anfassen, wenn sich etwas geaendert hat — der
    // Takt kommt 30-mal je Sekunde, und ein Stylesheet zu setzen ist teuer.
    const int state = (loaded ? 1 : 0) | (an ? 2 : 0) | (running ? 4 : 0) | (loop ? 8 : 0);
    if (state != m_shown)
    {
        m_shown = state;
        {
            const QSignalBlocker rest(m_an);
            m_an->setChecked(an);
        }
        m_an->setEnabled(loaded);
        m_play->setEnabled(loaded);
        m_stop->setEnabled(loaded);
        m_play->setIcon(
            style()->standardIcon(running ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
        m_play->setToolTip(running ? tr("Pause") : tr("Play"));
        m_loop->setChecked(loop);
        m_loop->setStyleSheet(loop ? kButtonOn : QString());
        m_loop->setToolTip(loop ? tr("Loop the whole composition (ON)")
                                        : tr("Loop the whole composition"));
        m_timeline->setAn(an);
    }
    const bool resume = Session::resumeAn();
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

    // Mitlaufen (S102): nur, solange die Komposition laeuft — ein Sprung im
    // Stand laesst den Ausschnitt, wo er ist. Die Art liest die Sitzung aus den
    // Einstellungen; gefragt wird nur, wenn es etwas zu folgen gibt.
    m_timeline->setFollowPlayhead(!running || !m_followPlayhead->isChecked() || m_timeline->showsWholeTime()
                                  ? Timeline::FollowPlayhead::Off
                                  : Session::followPlayheadPageWise() ? Timeline::FollowPlayhead::PageWise
                                                                    : Timeline::FollowPlayhead::Continuous);
    const std::int64_t position = loaded ? m_session->positionMs() : 0;
    // TV7 a (Stufe 29e): was gerechnet wird, steht im Feld Zeit — A an seiner Stelle, C und D dahinter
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
        // D in Warnfarbe: Noten schweigen; C in Akzentfarbe: es klingt noch der bisherige Stand
        time += v.gaps ? tr(" · some notes silent, preparing %1 / %2").arg(v.doneCount).arg(v.total)
                          : tr(" · updating sounds %1 / %2").arg(v.doneCount).arg(v.total);
        // die Warnfarbe wie im Dialog Match loudness (LautheitsDialog)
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
    showCurve();   // der Curve Editor folgt dem angeklickten Clip
    loadEnvelopes();  // C5: die Wellenform neuer Songs holen
    // die Kurve der ganzen Komposition (S100) ist angeklickt: kein Clip eines Kanals
    const bool total = clip != nullptr && m_timeline->isTotalSelected();
    // die Mischart gibt es nur am Bild
    const bool image = clip != nullptr && !total &&
                      m_timeline->composition().channels[static_cast<std::size_t>(m_timeline->selectedChannel())].art ==
                          ChannelKind::Visual;
    m_mixMode->setEnabled(image && m_timeline->edit());
    // am Ton-Clip statt der Mischart das Gain (S126, G2 a)
    const bool tone = clip != nullptr && !total && !image;
    m_mixTitle->setVisible(!tone);
    m_mixMode->setVisible(!tone);
    m_gainTitle->setVisible(tone);
    m_gain->setVisible(tone);
    m_gain->setEnabled(tone && m_timeline->edit());
    showMatchingButton();
    if (tone)
    {
        const QSignalBlocker still(m_gain);
        m_gain->setValue(clip->gainDb);
    }
    // Sync on Effect Chain (C3c) folgt dem angeklickten Clip
    if (m_session != nullptr)
        m_session->selectClip(clip != nullptr && !total ? m_timeline->selectedChannel() : -1,
                              clip != nullptr && !total ? m_timeline->selectedClip() : -1);
    // S101: VISUAL und AUDIO — je eine eigene Kurve nur fuer das Bild bzw. den Ton
    if (total && m_session != nullptr && m_timeline->selectedMasterKind() == MasterArt::Karaoke)
    {
        // KARAOKE (Entscheid Patrik KS1: a): wie stark die Karaoke-Ebene aufliegt
        m_clipRow->setText(tr("KARAOKE · level curve of the karaoke layer · 0:00.0 – %1")
                                 .arg(timeText(clip->endMs)));
        m_clipRow->setToolTip(
            tr("How strongly the karaoke layer lies over the picture — the lyrics fade with this curve. "
               "It stands for itself: MASTER and VISUAL do not fade the lyrics. The layer must be on "
               "(the Karaoke check box); with the layer off this row shows nothing. Right-click the "
               "KARAOKE row for fades, shapes and the Curve Editor."));
        return;
    }
    if (total && m_session != nullptr && m_timeline->selectedMasterKind() != MasterArt::Total)
    {
        const bool visualRow = m_timeline->selectedMasterKind() == MasterArt::Image;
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
        // die Einfuegemarke (S98): wohin „Einfuegen" den Anfang eines Clips legt
        if (const int k = m_timeline->markerChannel(); k >= 0 && !row.isEmpty())
            row = tr("Insert mark: %1 at %2")
                        .arg(m_timeline->composition().channels[static_cast<std::size_t>(k)].name,
                             timeText(m_timeline->markerMs()));
        m_clipRow->setText(row);
        m_clipRow->setToolTip(QString());
        return;
    }
    m_mixMode->setCurrentIndex(static_cast<int>(clip->mixMode));
    // Der Kanal aus der Fassung der ZEITACHSE: waehrend eines Schritts ist sie
    // der Sitzung einen Augenblick voraus (ein eben entstandener Kanal).
    const Channel& channel =
        m_timeline->composition().channels[static_cast<std::size_t>(m_timeline->selectedChannel())];
    // am Bild die Mischart, am Ton die Stelle im Song, an der der Clip einsetzt
    m_clipRow->setText(QStringLiteral("%1 · %2 · %3 – %4 · %5")
                             .arg(channel.name, QFileInfo(clip->file).fileName(),
                                  timeText(clip->startMs), timeText(clip->endMs),
                                  image ? QString::fromLatin1(mixModeName(clip->mixMode))
                                       : tr("from %1 in the song").arg(timeText(clip->onsetMs))));
    m_clipRow->setToolTip(QDir::toNativeSeparators(clip->file));
}

}  // namespace lumi::composer
