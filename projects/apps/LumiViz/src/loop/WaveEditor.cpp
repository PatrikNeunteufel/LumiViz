/**
 * @file WaveEditor.cpp
 * @brief Loop: der Wave editor (Stufe 15d, Skizze SK15-1 a, S169)
 */

#include "loop/WaveEditor.hpp"

#include "loop/RecordingWindow.hpp"
#include "loop/Autotune.hpp"
#include "loop/Kit.hpp"  // klangDatei
#include "loop/PitchCache.hpp"
#include "loop/GridRow.hpp"
#include "loop/Sample.hpp"
#include "loop/SamplePrompt.hpp"
#include "UI/widgets/Achse.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <tuple>
#include <utility>

namespace lumi::loop
{

namespace
{

const char* const kGeometry = "loop/waveEditorGeometry";  ///< ein Pfad der Fensterlage: geht nie in einen Export
const char* const kFolder = "loop/waveEditorFolder";  ///< wo Browse... zuletzt war

bool& geometryRemembered()
{
    static bool an = true;
    return an;
}

/// So kurz darf der Ausschnitt hoechstens werden, in Sekunden der Datei.
constexpr double kExcerptMin = 0.01;
constexpr double kStepWidthMin = 0.25;
constexpr double kStepWidthMax = 80.0;
constexpr int kPointCatch = 5;

/// Rate und Kanaele aus dem Kopf einer WAV-Datei; 0, 0 = keine WAV.
std::pair<int, int> wavHeader(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {0, 0};
    const QByteArray header = f.read(64 * 1024);
    if (header.size() < 12 || !header.startsWith("RIFF") || header.mid(8, 4) != "WAVE") return {0, 0};
    const auto u16 = [&header](qsizetype i) {
        return static_cast<int>(static_cast<unsigned char>(header[i]) | (static_cast<unsigned char>(header[i + 1]) << 8));
    };
    const auto u32 = [&header](qsizetype i) {
        std::uint32_t value = 0;
        for (int b = 3; b >= 0; --b) value = (value << 8) | static_cast<unsigned char>(header[i + b]);
        return value;
    };
    for (qsizetype position = 12; position + 8 <= header.size();)
    {
        const QByteArray id = header.mid(position, 4);
        const std::uint32_t size = u32(position + 4);
        if (id == "fmt " && position + 16 <= header.size())
            return {static_cast<int>(u32(position + 12)), u16(position + 10)};
        position += 8 + static_cast<qsizetype>(size) + (size % 2);
    }
    return {0, 0};
}

/// Ein Wert der Spur Expression als Text — wie im Instrument-Editor (SK9 a).
QString expressionText(double value)
{
    return value <= 0.0 ? WaveCanvas::tr("%1 (silent)").arg(value, 0, 'f', 2)
                       : WaveCanvas::tr("%1 (%2 dB)").arg(value, 0, 'f', 2).arg(expressionDb(value), 0, 'f', 1);
}

/// Ein Wert einer Spur als Text: Expression wie oben, Pitch in Halbtoenen wie im Instrument-Editor.
QString laneText(ControlLane lane, double value)
{
    if (lane == ControlLane::Pitch)
        return WaveCanvas::tr("%1%2 semitones").arg(value > 0.0 ? QStringLiteral("+") : QString()).arg(value, 0, 'f', 2);
    return expressionText(value);
}

QString laneName(ControlLane lane)
{
    return lane == ControlLane::Pitch ? WaveCanvas::tr("Pitch") : WaveCanvas::tr("Expression");
}

constexpr std::array<ControlLane, 2> kCanvasLanes{ControlLane::Expression, ControlLane::Pitch};

/// Stufe 15i: in dieser Rate misst der Editor die Tonhoehe (die Zeiten haengen nicht an ihr).
constexpr int kPitchRate = 44100;
/// So kurz darf eine Zielnote hoechstens werden, in Sekunden der Datei.
constexpr double kNoteMin = 0.02;

const std::array<const char*, 12> kToneNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

/// Ein Ton als Name: „C4“ (MIDI 60), „A#3“.
QString toneName(int midi)
{
    return QString::fromLatin1(kToneNames[static_cast<std::size_t>(((midi % 12) + 12) % 12)]) + QString::number(midi / 12 - 1);
}

/// Eine Zielnote als Text: „C4 +12 ct · 80 %“.
QString noteText(const AutotuneSection& a)
{
    QString text = toneName(a.targetPitch);
    if (a.targetCent != 0) text += QStringLiteral(" %1%2 ct").arg(a.targetCent > 0 ? QStringLiteral("+") : QString()).arg(a.targetCent);
    return text + QStringLiteral(" · %1 %").arg(std::lround(a.strength * 100.0));
}

/// Gemessen, aber im Ausschnitt nichts gesungen (S170, nach dem ersten Versuch im Programm).
QString noSingingText()
{
    return WaveCanvas::tr("No sung pitch in this section — Autotune needs a single sung voice (not beatbox or speech)");
}

}  // namespace

WaveImage waveImageOf(const QString& file, const Decoder& decoder, double maxSeconds)
{
    WaveImage image;
    if (file.isEmpty() || !decoder || !QFileInfo(file).isFile()) return image;
    const std::vector<float> stereo = decoder(file, WaveImage::kImageRate, maxSeconds);
    const std::size_t frames = stereo.size() / 2;
    if (frames == 0) return image;
    image.seconds = static_cast<double>(frames) / WaveImage::kImageRate;
    image.peaks.reserve(frames / WaveImage::kPeakFrames + 1);
    for (std::size_t start = 0; start < frames; start += WaveImage::kPeakFrames)
    {
        float peak = 0.0f;
        const std::size_t end = std::min(frames, start + WaveImage::kPeakFrames);
        for (std::size_t i = start; i < end; ++i)
            peak = std::max({peak, std::abs(stereo[2 * i]), std::abs(stereo[2 * i + 1])});
        image.peaks.push_back(std::min(1.0f, peak));
    }
    std::tie(image.rate, image.channels) = wavHeader(file);
    return image;
}

float wavePeak(const WaveImage& image, double from, double to)
{
    if (image.peaks.empty() || to < 0.0 || from >= image.seconds) return 0.0f;
    const double perPeak = static_cast<double>(WaveImage::kPeakFrames) / WaveImage::kImageRate;
    const auto i0 = static_cast<std::size_t>(std::max(0.0, from / perPeak));
    const auto i1 = std::min(image.peaks.size(), static_cast<std::size_t>(std::max(0.0, to / perPeak)) + 1);
    float peak = 0.0f;
    for (std::size_t i = i0; i < i1; ++i) peak = std::max(peak, image.peaks[i]);
    return peak;
}

// --- die Flaeche ------------------------------------------------------------------------

WaveCanvas::WaveCanvas(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("waveArea"));
    setMouseTracking(true);
    setMinimumHeight(kRulerHeight + 2 * kLaneHeight + 120 + kAutotuneHeight);
    setFocusPolicy(Qt::ClickFocus);
}

void WaveCanvas::setPattern(const Pattern& pattern, const Loop& loop)
{
    m_pattern = pattern;
    // ein Schritt in ms — wie `waveKlangVon` ihn rechnet
    m_stepMs = loop.bpm > 0.0 && loop.stepsPerBeat > 0 ? 60000.0 / loop.bpm / loop.stepsPerBeat : 0.0;
    m_stepsPerBar = loop.stepsPerBar();
    m_tempo = waveTempoFactor(pattern.wave, loop.bpm);
    if (m_drag == Drag::None) m_before = pattern;
    if (m_note >= static_cast<int>(m_pattern.wave.autotune.sections.size())) selectNote(-1);
    computeToneRange();
    update();
}

void WaveCanvas::setImage(WaveImage image)
{
    m_image = std::move(image);
    computeToneRange();
    update();
}

void WaveCanvas::setContour(PitchContour contour)
{
    m_contour = std::move(contour);
    computeToneRange();
    update();
}

void WaveCanvas::selectNote(int note)
{
    const int fresh = note >= 0 && note < static_cast<int>(m_pattern.wave.autotune.sections.size()) ? note : -1;
    if (fresh == m_note) return;
    m_note = fresh;
    update();
    Q_EMIT noteSelected(m_note);
}

void WaveCanvas::computeToneRange()
{
    // die gesungenen Toene im Ausschnitt und die Zielnoten; sonst um C4
    double bottom = 1e9;
    double top = -1e9;
    const double from = m_pattern.wave.start;
    const double to = excerptEnd() > 0.0 ? excerptEnd() : 1e9;
    for (std::size_t k = 0; k < m_contour.hz.size(); ++k)
    {
        const double t = m_contour.timeS(k);
        if (m_contour.hz[k] <= 0.0f || t < from || t >= to) continue;
        const double midi = midiFromHz(m_contour.hz[k]);
        bottom = std::min(bottom, midi);
        top = std::max(top, midi);
    }
    for (const AutotuneSection& a : m_pattern.wave.autotune.sections)
    {
        bottom = std::min(bottom, static_cast<double>(a.targetPitch));
        top = std::max(top, static_cast<double>(a.targetPitch));
    }
    if (bottom > top)
    {
        bottom = 60.0 - kAutotuneToneMin / 2.0;
        top = 60.0 + kAutotuneToneMin / 2.0;
    }
    int u = static_cast<int>(std::floor(bottom)) - 1;
    int o = static_cast<int>(std::ceil(top)) + 1;
    while (o - u < kAutotuneToneMin)
    {
        --u;
        ++o;
    }
    m_lowestTone = std::clamp(u, 0, 127);
    m_highestTone = std::clamp(o, m_lowestTone + 1, 127);
}

double WaveCanvas::yOfMidi(double midi) const
{
    const double top = autotuneTop() + 4.0;
    const double bottom = autotuneTop() + kAutotuneHeight - 4.0;
    return bottom - (midi - m_lowestTone) / (m_highestTone - m_lowestTone) * (bottom - top);
}

double WaveCanvas::midiOfY(double y) const
{
    const double top = autotuneTop() + 4.0;
    const double bottom = autotuneTop() + kAutotuneHeight - 4.0;
    return m_lowestTone + (bottom - y) / (bottom - top) * (m_highestTone - m_lowestTone);
}

double WaveCanvas::fileOfX(double x) const
{
    return m_pattern.wave.start + (stepOfX(x) - m_pattern.wave.offset) * filePerStep();
}

bool WaveCanvas::sungInExcerpt() const
{
    return sungBetween(m_pattern.wave.start, excerptEnd() > 0.0 ? excerptEnd() : 1e9);
}

bool WaveCanvas::sungBetween(double from, double to) const
{
    for (std::size_t k = 0; k < m_contour.hz.size(); ++k)
    {
        const double t = m_contour.timeS(k);
        if (t >= from && t < to && m_contour.hz[k] > 0.0f) return true;
    }
    return false;
}

int WaveCanvas::noteAt(QPoint place) const
{
    int note = -1;
    (void)noteHandleAt(place, &note);
    return note;
}

WaveCanvas::Drag WaveCanvas::noteHandleAt(QPoint place, int* note) const
{
    *note = -1;
    if (place.y() < autotuneTop() || stepMs() <= 0.0) return Drag::None;
    const std::vector<AutotuneSection>& all = m_pattern.wave.autotune.sections;
    const double half = std::max(4.0, (yOfMidi(0.0) - yOfMidi(1.0)) / 2.0);
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const double left = xOfFile(all[i].start);
        const double right = xOfFile(all[i].end);
        const double y = yOfMidi(all[i].targetPitch + all[i].targetCent / 100.0);
        if (std::abs(place.y() - y) > half || place.x() < left - kHandleReach || place.x() > right + kHandleReach) continue;
        *note = static_cast<int>(i);
        // die Kanten nur, wo die Note breit genug ist, dass auch die Mitte bleibt
        if (right - left > 3 * kHandleReach && std::abs(place.x() - left) <= kHandleReach) return Drag::NoteStart;
        if (right - left > 3 * kHandleReach && std::abs(place.x() - right) <= kHandleReach) return Drag::NoteEnd;
        return Drag::Note;
    }
    return Drag::NewNote;
}

void WaveCanvas::setMarker(double step)
{
    if (step == m_marker) return;
    m_marker = step;
    update();
}

void WaveCanvas::setStepWidth(double pixel)
{
    const double fresh = std::clamp(pixel, kStepWidthMin, kStepWidthMax);
    if (fresh == m_stepWidth) return;
    m_stepWidth = fresh;
    update();
    Q_EMIT scaleChanged();
}

void WaveCanvas::fitTo()
{
    m_roll = 0.0;
    setStepWidth(width() > 0 && steps() > 0.0 ? (width() - 4.0) / steps() : 12.0);
    update();
    Q_EMIT scaleChanged();
}

void WaveCanvas::setRoll(double step)
{
    const double fresh = std::clamp(step, 0.0, std::max(0.0, steps() - width() / m_stepWidth));
    if (fresh == m_roll) return;
    m_roll = fresh;
    update();
}

double WaveCanvas::steps() const
{
    return static_cast<double>(m_pattern.bars) * m_stepsPerBar;
}

double WaveCanvas::xFromStep(double step) const
{
    return (step - m_roll) * m_stepWidth;
}

double WaveCanvas::stepOfX(double x) const
{
    return x / m_stepWidth + m_roll;
}

double WaveCanvas::stepOfFile(double seconds) const
{
    const double perStep = filePerStep();
    if (perStep <= 0.0) return m_pattern.wave.offset;
    return m_pattern.wave.offset + (seconds - m_pattern.wave.start) / perStep;
}

double WaveCanvas::excerptEnd() const
{
    if (m_pattern.wave.end > 0.0) return m_image.seconds > 0.0 ? std::min(m_pattern.wave.end, m_image.seconds) : m_pattern.wave.end;
    return m_image.seconds;
}

double WaveCanvas::laneBottom(ControlLane lane)
{
    return lane == ControlLane::Pitch ? -kPitchRange : 0.0;
}

double WaveCanvas::laneUpperLimit(ControlLane lane)
{
    return lane == ControlLane::Pitch ? kPitchRange : 1.0;
}

ControlLane WaveCanvas::laneAt(int y, bool* hit) const
{
    const bool inside = y >= laneTop(ControlLane::Expression) && y < waveTop();
    if (hit != nullptr) *hit = inside;
    return y >= laneTop(ControlLane::Pitch) ? ControlLane::Pitch : ControlLane::Expression;
}

double WaveCanvas::yOfValue(ControlLane lane, double value) const
{
    const double top = laneTop(lane) + 4.0;
    const double bottom = laneTop(lane) + kLaneHeight - 4.0;
    const double share = std::clamp((value - laneBottom(lane)) / (laneUpperLimit(lane) - laneBottom(lane)), 0.0, 1.0);
    return bottom - share * (bottom - top);
}

double WaveCanvas::laneValueOfY(int y, ControlLane lane, bool fine) const
{
    const double top = laneTop(lane) + 4.0;
    const double bottom = laneTop(lane) + kLaneHeight - 4.0;
    const double share = std::clamp(1.0 - (y - top) / (bottom - top), 0.0, 1.0);
    const double value = laneBottom(lane) + share * (laneUpperLimit(lane) - laneBottom(lane));
    // Pitch rastet auf ganze Halbtoene, mit Shift auf Hundertstel (von Claude gesetzt, 15f)
    if (lane == ControlLane::Pitch) return fine ? std::round(value * 100.0) / 100.0 : std::round(value);
    return value;
}

int WaveCanvas::lanePointAt(QPoint place, ControlLane lane) const
{
    const std::vector<LanePoint>& points = m_pattern.timeLanes.from(lane);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const double x = xFromStep(points[i].position);
        const double y = yOfValue(lane, points[i].value);
        if (std::abs(x - place.x()) <= kPointCatch && std::abs(y - place.y()) <= kPointCatch) return static_cast<int>(i);
    }
    return -1;
}

WaveCanvas::Drag WaveCanvas::handleAt(QPoint place) const
{
    if (place.y() < waveTop() || place.y() >= waveBottom() || m_pattern.wave.file.isEmpty()) return Drag::None;
    const double left = xFromStep(stepOfFile(m_pattern.wave.start));
    const double end = excerptEnd();
    const double right = end > 0.0 ? xFromStep(stepOfFile(end)) : left;
    if (std::abs(place.x() - left) <= kHandleReach) return Drag::Start;
    if (end > 0.0 && std::abs(place.x() - right) <= kHandleReach) return Drag::End;
    if (place.x() > left && (end <= 0.0 || place.x() < right)) return Drag::Placement;
    return Drag::None;
}

void WaveCanvas::showCursor(QPoint place)
{
    if (place.y() >= autotuneTop())
    {
        int note = -1;
        switch (m_drag != Drag::None ? m_drag : noteHandleAt(place, &note))
        {
            case Drag::NoteStart:
            case Drag::NoteEnd: setCursor(Qt::SizeHorCursor); return;
            case Drag::Note: setCursor(Qt::SizeAllCursor); return;
            case Drag::NewNote: setCursor(Qt::CrossCursor); return;
            default: unsetCursor(); return;
        }
    }
    switch (handleAt(place))
    {
        case Drag::Start:
        case Drag::End: setCursor(Qt::SizeHorCursor); return;
        case Drag::Placement: setCursor(m_drag == Drag::Placement ? Qt::ClosedHandCursor : Qt::OpenHandCursor); return;
        default: break;
    }
    bool inLane = false;
    const ControlLane lane = laneAt(place.y(), &inLane);
    if (inLane)
        setCursor(lanePointAt(place, lane) >= 0 ? Qt::SizeAllCursor : Qt::CrossCursor);
    else
        unsetCursor();
}

void WaveCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QPalette& colors = palette();
    p.fillRect(rect(), colors.base());
    const double all = steps();
    const int totalWidth = width();

    // --- das Taktlineal: Takte mit Nummer, Schlaege als kurze Striche
    p.fillRect(QRect(0, 0, totalWidth, kRulerHeight), colors.window());
    p.setPen(colors.color(QPalette::Mid));
    for (int s = static_cast<int>(std::floor(m_roll)); s <= static_cast<int>(all); ++s)
    {
        const double x = xFromStep(s);
        if (x > totalWidth) break;
        const bool bar = m_stepsPerBar > 0 && s % m_stepsPerBar == 0;
        if (!bar && m_stepWidth < 4.0) continue;
        p.drawLine(QPointF(x, bar ? 2.0 : kRulerHeight - 5.0), QPointF(x, kRulerHeight));
        if (bar && s < all)
        {
            p.setPen(colors.color(QPalette::WindowText));
            p.drawText(QPointF(x + 3.0, kRulerHeight - 5.0), QString::number(s / m_stepsPerBar + 1));
            p.setPen(colors.color(QPalette::Mid));
        }
    }

    // --- die Spuren Expression und Pitch (Pitch seit 15f)
    for (const ControlLane controller : kCanvasLanes)
    {
        const QRectF lane(0, laneTop(controller), totalWidth, kLaneHeight);
        p.fillRect(lane, colors.alternateBase());
        p.setPen(colors.color(QPalette::Midlight));
        p.drawLine(lane.bottomLeft(), lane.bottomRight());
        const std::vector<LanePoint>& points = m_pattern.timeLanes.from(controller);
        const auto yOf = [&](double value) { return yOfValue(controller, value); };
        // der Name unten links: dort liegt die Kurve nur bei sehr leiser Expression oder tiefem Pitch
        p.setPen(colors.color(QPalette::PlaceholderText));
        p.drawText(QPointF(4.0, laneTop(controller) + kLaneHeight - 4.0), laneName(controller));
        const double without = controller == ControlLane::Pitch ? 0.0 : 1.0;  // der Wert ohne Punkte
        if (points.empty())
        {
            QPen tick(colors.color(QPalette::Mid), 1.0, Qt::DashLine);
            p.setPen(tick);
            p.drawLine(QPointF(0, yOf(without)), QPointF(totalWidth, yOf(without)));
            continue;
        }
        if (controller == ControlLane::Pitch)
        {
            // die Null als feine Linie: darueber hoeher, darunter tiefer
            p.setPen(QPen(colors.color(QPalette::Mid), 1.0, Qt::DotLine));
            p.drawLine(QPointF(0, yOf(0.0)), QPointF(totalWidth, yOf(0.0)));
        }
        QPainterPath curve;
        curve.moveTo(xFromStep(0.0), yOf(points.front().value));
        for (const LanePoint& point : points) curve.lineTo(xFromStep(point.position), yOf(point.value));
        curve.lineTo(xFromStep(all), yOf(points.back().value));
        p.setPen(QPen(colors.color(QPalette::Highlight), 1.5));
        p.drawPath(curve);
        p.setBrush(colors.color(QPalette::Highlight));
        for (const LanePoint& point : points) p.drawEllipse(QPointF(xFromStep(point.position), yOf(point.value)), 3.0, 3.0);
        p.setBrush(Qt::NoBrush);
    }

    // --- die Welle
    const int waveTopY = waveTop();
    const int waveBottomY = waveBottom();
    const double center = (waveTopY + waveBottomY) / 2.0;
    const double half = (waveBottomY - waveTopY) / 2.0 - 4.0;
    p.setPen(colors.color(QPalette::Mid));
    p.drawLine(QPointF(0, center), QPointF(totalWidth, center));
    const double ms = stepMs();
    const double end = excerptEnd();
    if (!m_image.peaks.empty() && ms > 0.0)
    {
        const QColor bright = colors.color(QPalette::Highlight);
        // der Rest der Datei: deutlich zu sehen, aber matt — in hellem und dunklem Thema
        QColor gray = colors.color(QPalette::WindowText);
        gray.setAlpha(80);
        for (int x = 0; x < totalWidth; ++x)
        {
            // die Sekunden der Datei unter dieser Spalte
            const double s0 = stepOfX(x);
            const double s1 = stepOfX(x + 1);
            const double f0 = m_pattern.wave.start + (s0 - m_pattern.wave.offset) * filePerStep();
            const double f1 = m_pattern.wave.start + (s1 - m_pattern.wave.offset) * filePerStep();
            if (f1 < 0.0 || f0 >= m_image.seconds) continue;
            const float peak = wavePeak(m_image, f0, f1);
            const bool inExcerpt = f0 >= m_pattern.wave.start && f0 < end;
            const bool inPattern = s0 >= 0.0 && s0 < all;
            p.setPen(inExcerpt && inPattern ? bright : gray);
            p.drawLine(QPointF(x + 0.5, center - peak * half), QPointF(x + 0.5, center + peak * half));
        }
    }
    else if (!m_pattern.wave.file.isEmpty())
    {
        p.setPen(colors.color(QPalette::PlaceholderText));
        p.drawText(QRectF(0, waveTopY, totalWidth, waveBottomY - waveTopY), Qt::AlignCenter, tr("The file could not be read"));
    }
    else
    {
        p.setPen(colors.color(QPalette::PlaceholderText));
        p.drawText(QRectF(0, waveTopY, totalWidth, waveBottomY - waveTopY), Qt::AlignCenter, tr("No file — choose one with Browse..."));
    }
    // ausserhalb des Musters schraffiert: dort ist nichts zu hoeren
    const QBrush hatching(colors.color(QPalette::Mid), Qt::BDiagPattern);
    const double xStart = xFromStep(0.0);
    const double xEnd = xFromStep(all);
    if (xStart > 0.0) p.fillRect(QRectF(0, waveTopY, xStart, waveBottomY - waveTopY), hatching);
    if (xEnd < totalWidth) p.fillRect(QRectF(xEnd, waveTopY, totalWidth - xEnd, waveBottomY - waveTopY), hatching);
    // die Kanten des Ausschnitts mit ihren Griffen
    if (!m_pattern.wave.file.isEmpty() && ms > 0.0)
    {
        p.setPen(QPen(colors.color(QPalette::WindowText), 1.5));
        const auto edge = [&](double x) {
            p.drawLine(QPointF(x, waveTopY), QPointF(x, waveBottomY));
            p.fillRect(QRectF(x - 3.0, waveTopY, 6.0, 8.0), colors.color(QPalette::WindowText));
        };
        edge(xFromStep(stepOfFile(m_pattern.wave.start)));
        if (end > 0.0) edge(xFromStep(stepOfFile(end)));
    }

    // --- die Spur Autotune (Stufe 15i)
    drawAutotune(p, QRectF(0, waveBottomY, totalWidth, kAutotuneHeight));

    // --- die Abspielmarke
    if (m_marker >= 0.0)
    {
        const double x = xFromStep(m_marker);
        p.setPen(QPen(QColor(0xe0, 0x50, 0x50), 1.5));
        p.drawLine(QPointF(x, 0), QPointF(x, height()));
    }
}

void WaveCanvas::drawAutotune(QPainter& p, const QRectF& lane)
{
    const QPalette& colors = palette();
    p.save();
    p.setClipRect(lane);
    p.fillRect(lane, colors.alternateBase());
    p.setPen(colors.color(QPalette::Midlight));
    p.drawLine(lane.topLeft(), lane.topRight());
    const double totalWidth = lane.width();
    // die Halbtoene als feine Linien, je C mit Namen
    for (int tone = m_lowestTone; tone <= m_highestTone; ++tone)
    {
        const double y = yOfMidi(tone);
        QColor line = colors.color(QPalette::Mid);
        line.setAlpha(tone % 12 == 0 ? 160 : 50);
        p.setPen(line);
        p.drawLine(QPointF(0, y), QPointF(totalWidth, y));
        if (tone % 12 == 0)
        {
            p.setPen(colors.color(QPalette::PlaceholderText));
            p.drawText(QPointF(2.0, y - 2.0), toneName(tone));
        }
    }
    const double ms = stepMs();
    if (ms <= 0.0 || m_pattern.wave.file.isEmpty())
    {
        p.restore();
        return;
    }
    // die Zielnoten als Kaesten, einen Halbton hoch
    const double height = std::max(8.0, yOfMidi(0.0) - yOfMidi(1.0));
    const std::vector<AutotuneSection>& all = m_pattern.wave.autotune.sections;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const AutotuneSection& a = all[i];
        const QRectF box(QPointF(xOfFile(a.start), yOfMidi(a.targetPitch + a.targetCent / 100.0) - height / 2.0),
                            QPointF(xOfFile(a.end), yOfMidi(a.targetPitch + a.targetCent / 100.0) + height / 2.0));
        if (box.right() < 0.0 || box.left() > totalWidth) continue;
        // hell gefuellt, damit die Kurven darin zu sehen bleiben; die Staerke als Deckkraft
        const bool selected = static_cast<int>(i) == m_note;
        QColor fillColor = colors.color(QPalette::Highlight);
        fillColor.setAlpha((selected ? 90 : 35) + static_cast<int>(50 * a.strength));
        p.fillRect(box, fillColor);
        p.setPen(QPen(colors.color(selected ? QPalette::WindowText : QPalette::Highlight), selected ? 2.0 : 1.0));
        p.drawRect(box);
        // der Name ueber dem Kasten: im Kasten (ein Halbton hoch) waere er nicht zu lesen
        if (box.width() > 40.0)
        {
            p.setPen(colors.color(selected ? QPalette::WindowText : QPalette::PlaceholderText));
            p.drawText(QPointF(box.left() + 2.0, box.top() - 3.0), noteText(a));
        }
    }
    if (m_contour.hz.empty())
    {
        p.setPen(colors.color(QPalette::PlaceholderText));
        p.drawText(lane.adjusted(40, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   tr("Autotune — the sung pitch is not measured yet"));
        p.restore();
        return;
    }
    // gemessen, aber nichts gesungen: Zielnoten taeten nichts — das sagen, statt still zu bleiben
    if (!sungInExcerpt())
    {
        p.setPen(colors.color(QPalette::WindowText));
        p.drawText(lane.adjusted(40, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, noSingingText());
    }
    // die gesungene Tonhoehe gestrichelt, die korrigierte fein darueber
    const std::vector<double> correction = autotuneCorrection(all, m_contour);
    QPainterPath sung;
    QPainterPath corrected;
    bool open = false;
    bool correctedOpen = false;
    for (std::size_t k = 0; k < m_contour.hz.size(); ++k)
    {
        const double x = xOfFile(m_contour.timeS(k));
        if (m_contour.hz[k] <= 0.0f || x < -10.0 || x > totalWidth + 10.0)
        {
            open = correctedOpen = false;
            continue;
        }
        const double midi = midiFromHz(m_contour.hz[k]);
        const QPointF point(x, yOfMidi(midi));
        open ? sung.lineTo(point) : sung.moveTo(point);
        open = true;
        if (std::abs(correction[k]) > 1e-3)
        {
            const QPointF target(x, yOfMidi(midi + correction[k]));
            correctedOpen ? corrected.lineTo(target) : corrected.moveTo(target);
            correctedOpen = true;
        }
        else
            correctedOpen = false;
    }
    p.setPen(QPen(colors.color(QPalette::WindowText), 1.0, Qt::DashLine));
    p.drawPath(sung);
    p.setPen(QPen(QColor(0xe0, 0x90, 0x30), 1.5));
    p.drawPath(corrected);
    p.restore();
}

void WaveCanvas::mousePressEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    m_before = m_pattern;
    m_dragStep = stepOfX(place.x());
    if (place.y() >= autotuneTop())
    {
        // Stufe 15i: eine Zielnote waehlen, teilen, ziehen — oder eine neue aufziehen
        if (stepMs() <= 0.0 || m_pattern.wave.file.isEmpty()) return;
        int note = -1;
        m_drag = noteHandleAt(place, &note);
        m_dragSecond = fileOfX(place.x());
        m_dragMidi = midiOfY(place.y());
        Autotune& at = m_pattern.wave.autotune;
        if ((event->modifiers() & Qt::ControlModifier) != 0)
        {
            m_drag = Drag::None;
            if (note >= 0 && splitSection(at, m_dragSecond)) notify(tr("Split note"));
            return;
        }
        if (m_drag == Drag::NewNote)
        {
            const AutotuneSection fresh{m_dragSecond, m_dragSecond, std::clamp(static_cast<int>(std::lround(m_dragMidi)), 0, 127),
                                        0, at.strength, at.speedMs};
            const auto slot = std::lower_bound(at.sections.begin(), at.sections.end(), fresh.start,
                                                [](const AutotuneSection& a, double t) { return a.start < t; });
            note = static_cast<int>(at.sections.insert(slot, fresh) - at.sections.begin());
        }
        selectNote(note);
        showCursor(place);
        return;
    }
    if (place.y() < kRulerHeight)
    {
        const int step = std::clamp(static_cast<int>(std::floor(m_dragStep)), 0, std::max(0, static_cast<int>(steps()) - 1));
        Q_EMIT playheadSelected(step);
        return;
    }
    if (place.y() < waveTop())
    {
        // eine Spur: einen Punkt greifen — oder einen setzen und weiterziehen
        m_lane = laneAt(place.y());
        m_point = lanePointAt(place, m_lane);
        if (m_point < 0)
        {
            const bool free = (event->modifiers() & Qt::AltModifier) != 0;
            const bool fine = (event->modifiers() & Qt::ShiftModifier) != 0;
            double position = std::clamp(free ? m_dragStep : std::round(m_dragStep), 0.0, steps());
            std::vector<LanePoint>& points = m_pattern.timeLanes.from(m_lane);
            // je Stelle ein Punkt: der neue ersetzt den dort
            points.erase(std::remove_if(points.begin(), points.end(), [position](const LanePoint& p) { return p.position == position; }),
                         points.end());
            const auto slot = std::lower_bound(points.begin(), points.end(), position,
                                                [](const LanePoint& p, double s) { return p.position < s; });
            m_point = static_cast<int>(points.insert(slot, LanePoint{position, laneValueOfY(place.y(), m_lane, fine)}) - points.begin());
            update();
        }
        m_drag = Drag::Point;
        return;
    }
    m_drag = handleAt(place);
    showCursor(place);
}

void WaveCanvas::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (m_drag == Drag::None)
    {
        showCursor(place);
        return;
    }
    if (m_drag == Drag::Point)
        dragLanePoint(place, (event->modifiers() & Qt::AltModifier) != 0, (event->modifiers() & Qt::ShiftModifier) != 0);
    else if (m_drag == Drag::Note || m_drag == Drag::NoteStart || m_drag == Drag::NoteEnd || m_drag == Drag::NewNote)
        dragNote(place, (event->modifiers() & Qt::ShiftModifier) != 0);
    else
        dragWave(place, (event->modifiers() & Qt::ShiftModifier) != 0);
}

void WaveCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_drag == Drag::None) return QWidget::mouseReleaseEvent(event);
    const Drag wasFilling = m_drag;
    m_drag = Drag::None;
    m_point = -1;
    switch (wasFilling)
    {
        case Drag::Start: notify(tr("Trim wave start")); break;
        case Drag::End: notify(tr("Trim wave end")); break;
        case Drag::Placement: notify(tr("Move wave")); break;
        case Drag::Point: notify(m_lane == ControlLane::Pitch ? tr("Change pitch") : tr("Change expression")); break;
        case Drag::Note: notify(tr("Move note")); break;
        case Drag::NoteStart:
        case Drag::NoteEnd: notify(tr("Trim note")); break;
        case Drag::NewNote:
        {
            // ohne Laenge (ein Klick auf freie Flaeche): keine Note, keine Wahl
            std::vector<AutotuneSection>& all = m_pattern.wave.autotune.sections;
            if (m_note >= 0 && m_note < static_cast<int>(all.size()) &&
                all[static_cast<std::size_t>(m_note)].end - all[static_cast<std::size_t>(m_note)].start < kNoteMin)
            {
                all.erase(all.begin() + m_note);
                selectNote(-1);
            }
            notify(tr("Add note"));
            break;
        }
        case Drag::None: break;
    }
    showCursor(event->position().toPoint());
}

void WaveCanvas::dragNote(QPoint place, bool fine)
{
    std::vector<AutotuneSection>& all = m_pattern.wave.autotune.sections;
    const std::vector<AutotuneSection>& previous = m_before.wave.autotune.sections;
    if (m_note < 0 || m_note >= static_cast<int>(all.size())) return;
    AutotuneSection& a = all[static_cast<std::size_t>(m_note)];
    const double seconds = fileOfX(place.x());
    switch (m_drag)
    {
        case Drag::Note:
        {
            if (m_note >= static_cast<int>(previous.size())) return;
            const AutotuneSection& old = previous[static_cast<std::size_t>(m_note)];
            const double path = std::max(seconds - m_dragSecond, -old.start);
            a.start = old.start + path;
            a.end = old.end + path;
            const double tone = midiOfY(place.y()) - m_dragMidi;
            if (fine)
            {
                // in Cent: der Ton nimmt auf, was ueber einen halben Halbton hinausgeht
                const auto cent = old.targetPitch * 100 + old.targetCent + static_cast<int>(std::lround(tone * 100.0));
                a.targetPitch = static_cast<int>(std::lround(cent / 100.0));
                a.targetCent = cent - 100 * a.targetPitch;
            }
            else
            {
                a.targetPitch = old.targetPitch + static_cast<int>(std::lround(tone));
                a.targetCent = old.targetCent;
            }
            a.targetPitch = std::clamp(a.targetPitch, 0, 127);
            break;
        }
        case Drag::NoteStart: a.start = std::clamp(seconds, 0.0, a.end - kNoteMin); break;
        case Drag::NoteEnd: a.end = std::max(seconds, a.start + kNoteMin); break;
        case Drag::NewNote:
            a.start = std::max(0.0, std::min(m_dragSecond, seconds));
            a.end = std::max(m_dragSecond, seconds);
            break;
        default: break;
    }
    update();
}

void WaveCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QPoint place = event->position().toPoint();
    if (place.y() >= autotuneTop())
    {
        // Stufe 15i: ein Doppelklick auf eine Zielnote nimmt sie weg
        const int note = noteAt(place);
        if (note < 0) return QWidget::mouseDoubleClickEvent(event);
        m_drag = Drag::None;
        m_before = m_pattern;
        m_pattern.wave.autotune.sections.erase(m_pattern.wave.autotune.sections.begin() + note);
        selectNote(-1);
        notify(tr("Delete note"));
        return;
    }
    bool inLane = false;
    const ControlLane lane = laneAt(place.y(), &inLane);
    const int point = inLane ? lanePointAt(place, lane) : -1;
    if (point < 0) return QWidget::mouseDoubleClickEvent(event);
    m_drag = Drag::None;
    m_before = m_pattern;
    std::vector<LanePoint>& points = m_pattern.timeLanes.from(lane);
    // der erste Klick des Doppelklicks hat ihn gegriffen; der Doppelklick nimmt ihn weg
    points.erase(points.begin() + point);
    notify(tr("Delete point"));
}

void WaveCanvas::noteMenu(QContextMenuEvent* event)
{
    const QPoint place = event->pos();
    const int note = noteAt(place);
    if (note >= 0) selectNote(note);
    Autotune& at = m_pattern.wave.autotune;
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("waveAutotuneMenu"));
    QAction* splitAction = menu.addAction(tr("Split here"));
    splitAction->setEnabled(note >= 0);
    QAction* joinAction = menu.addAction(tr("Join with next"));
    joinAction->setEnabled(note >= 0 && note + 1 < static_cast<int>(at.sections.size()));
    QAction* path = menu.addAction(tr("Delete note"));
    path->setEnabled(note >= 0);
    menu.addSeparator();
    QAction* clearAction = menu.addAction(tr("Clear notes"));
    clearAction->setEnabled(!at.sections.empty());
    QAction* selected = lumi::ui::zeigeMenue(menu, event->globalPos());
    if (selected == nullptr) return;
    m_before = m_pattern;
    if (selected == splitAction)
    {
        if (splitSection(at, fileOfX(place.x()))) notify(tr("Split note"));
    }
    else if (selected == joinAction)
    {
        if (joinSections(at, static_cast<std::size_t>(note))) notify(tr("Join notes"));
    }
    else if (selected == path)
    {
        at.sections.erase(at.sections.begin() + note);
        selectNote(-1);
        notify(tr("Delete note"));
    }
    else if (selected == clearAction)
    {
        at.sections.clear();
        selectNote(-1);
        notify(tr("Clear notes"));
    }
}

void WaveCanvas::keyPressEvent(QKeyEvent* event)
{
    // Stufe 15i: Entf nimmt die gewaehlte Zielnote weg
    if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) && m_note >= 0)
    {
        m_before = m_pattern;
        m_pattern.wave.autotune.sections.erase(m_pattern.wave.autotune.sections.begin() + m_note);
        selectNote(-1);
        notify(tr("Delete note"));
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void WaveCanvas::contextMenuEvent(QContextMenuEvent* event)
{
    const QPoint place = event->pos();
    if (place.y() >= autotuneTop())
    {
        noteMenu(event);
        return;
    }
    bool inLane = false;
    const ControlLane lane = laneAt(place.y(), &inLane);
    if (!inLane) return;
    const int point = lanePointAt(place, lane);
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("waveLaneMenu"));
    QAction* path = menu.addAction(tr("Delete point"));
    path->setEnabled(point >= 0);
    QAction* clearAction = menu.addAction(tr("Clear lane"));
    clearAction->setEnabled(!m_pattern.timeLanes.from(lane).empty());
    QAction* selected = lumi::ui::zeigeMenue(menu, event->globalPos());
    if (selected == nullptr) return;
    m_before = m_pattern;
    std::vector<LanePoint>& points = m_pattern.timeLanes.from(lane);
    if (selected == path)
    {
        points.erase(points.begin() + point);
        notify(tr("Delete point"));
    }
    else if (selected == clearAction)
    {
        points.clear();
        notify(tr("Clear lane"));
    }
}

void WaveCanvas::wheelEvent(QWheelEvent* event)
{
    const double steps = event->angleDelta().y() / 120.0;
    if ((event->modifiers() & Qt::ControlModifier) != 0)
    {
        // Ctrl+Rad: die Zeit um die Stelle unter der Maus (wie in den anderen Editoren)
        const double below = stepOfX(event->position().x());
        setStepWidth(m_stepWidth * std::pow(1.25, steps));
        setRoll(below - event->position().x() / m_stepWidth);
        Q_EMIT scaleChanged();
        event->accept();
        return;
    }
    setRoll(m_roll - steps * 4.0 * std::max(1.0, 12.0 / m_stepWidth));
    Q_EMIT scaleChanged();
    event->accept();
}

bool WaveCanvas::event(QEvent* event)
{
    if (event->type() != QEvent::ToolTip) return QWidget::event(event);
    const auto* help = static_cast<QHelpEvent*>(event);
    const QPoint place = help->pos();
    QString text;
    if (place.y() < kRulerHeight)
        text = tr("Click: Play pattern starts here");
    else if (place.y() < waveTop())
    {
        const ControlLane lane = laneAt(place.y());
        const std::vector<LanePoint>& points = m_pattern.timeLanes.from(lane);
        const int point = lanePointAt(place, lane);
        if (point >= 0)
            text = tr("%1: %2 — drag to move, double-click to delete")
                       .arg(laneName(lane), laneText(lane, points[static_cast<std::size_t>(point)].value));
        else if (lane == ControlLane::Pitch)
            text = points.empty() ? tr("Pitch: as recorded — click to add a point in whole semitones (Shift: hundredths, "
                                       "Alt: off the grid)")
                                  : tr("Pitch: click to add a point in whole semitones (Shift: hundredths, Alt: off the "
                                       "grid), right-click: Clear lane");
        else
            text = points.empty() ? tr("Expression: 1 throughout — click to add a point on the step (Alt: off the grid)")
                                  : tr("Expression: click to add a point on the step (Alt: off the grid), right-click: Clear lane");
    }
    else if (place.y() < waveBottom())
    {
        switch (handleAt(place))
        {
            case Drag::Start: text = tr("Start of the section: %1 s in the file — drag; the sound stays where it is").arg(m_pattern.wave.start, 0, 'f', 3); break;
            case Drag::End: text = tr("End of the section: %1 s in the file — drag").arg(excerptEnd(), 0, 'f', 3); break;
            case Drag::Placement: text = tr("Drag to move the wave in steps (Shift: in fractions of a step)"); break;
            case Drag::None:
            case Drag::Point:  // griffBei liefert diese nie
            case Drag::Note:
            case Drag::NoteStart:
            case Drag::NoteEnd:
            case Drag::NewNote:
                text = tr("Grey: outside the section · hatched: outside the pattern — not heard");
                break;
        }
    }
    else
    {
        const int note = noteAt(place);
        if (note >= 0)
            text = tr("%1 — drag to move (Shift: in cents), drag an edge to trim, Ctrl+click to split, double-click "
                      "or Del to delete")
                       .arg(noteText(m_pattern.wave.autotune.sections[static_cast<std::size_t>(note)]));
        else
            text = tr("Autotune: dashed the sung pitch, orange the corrected — drag to add a target note, or use "
                      "Detect notes below");
    }
    QToolTip::showText(help->globalPos(), text, this);
    return true;
}

void WaveCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    setRoll(m_roll);
    Q_EMIT scaleChanged();
}

void WaveCanvas::dragWave(QPoint place, bool free)
{
    const double perStep = filePerStep();  // mit Follow tempo gedehnt (15j)
    if (perStep <= 0.0) return;
    const double step = stepOfX(place.x());
    WaveSpec& w = m_pattern.wave;
    const WaveSpec& old = m_before.wave;
    // die Sekunde der Datei unter der Maus, wie das Muster vor dem Zug lag
    const double seconds = old.start + (step - old.offset) * perStep;
    const double end = old.end > 0.0 ? old.end : (m_image.seconds > 0.0 ? m_image.seconds : 0.0);
    switch (m_drag)
    {
        case Drag::Start:
        {
            // der Ton bleibt, wo er ist: mit dem Anfang rueckt die Lage
            const double to = end > 0.0 ? end - kExcerptMin : seconds;
            const double fresh = std::clamp(seconds, 0.0, std::max(0.0, to));
            w.start = fresh;
            w.offset = old.offset + (fresh - old.start) / perStep;
            break;
        }
        case Drag::End:
        {
            double fresh = std::max(seconds, old.start + kExcerptMin);
            if (m_image.seconds > 0.0 && fresh >= m_image.seconds) fresh = 0.0;  // bis zum Ende der Datei
            w.end = fresh;
            break;
        }
        case Drag::Placement:
        {
            double fresh = old.offset + (step - m_dragStep);
            if (!free) fresh = std::round(fresh);  // rastet in Schritten, mit Shift Bruchteile
            w.offset = std::clamp(fresh, -steps(), steps());
            break;
        }
        default: break;
    }
    update();
}

void WaveCanvas::dragLanePoint(QPoint place, bool free, bool fine)
{
    std::vector<LanePoint>& points = m_pattern.timeLanes.from(m_lane);
    if (m_point < 0 || m_point >= static_cast<int>(points.size())) return;
    const auto i = static_cast<std::size_t>(m_point);
    // zwischen seinen Nachbarn, im Muster
    const double left = i > 0 ? points[i - 1].position : 0.0;
    const double right = i + 1 < points.size() ? points[i + 1].position : steps();
    const double raw = stepOfX(place.x());
    double position = free ? raw : std::round(raw);
    position = std::clamp(position, left, right);
    points[i] = LanePoint{position, laneValueOfY(place.y(), m_lane, fine)};
    update();
}

void WaveCanvas::notify(const QString& was)
{
    // je Stelle ein Punkt, in den Grenzen — wie `richte` es hielte
    for (const ControlLane lane : kCanvasLanes)
        sanitizePoints(m_pattern.timeLanes.from(lane), laneMin(lane), laneMax(lane), steps());
    // die Zielnoten gerichtet; die gewaehlte bleibt gewaehlt, auch wenn sie den Platz wechselt
    std::vector<AutotuneSection>& all = m_pattern.wave.autotune.sections;
    const std::optional<AutotuneSection> selected =
        m_note >= 0 && m_note < static_cast<int>(all.size()) ? std::optional(all[static_cast<std::size_t>(m_note)]) : std::nullopt;
    sanitizeAutotune(m_pattern.wave.autotune);
    if (selected)
    {
        int fresh = -1;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (all[i].targetPitch == selected->targetPitch && all[i].start < selected->end && all[i].end > selected->start)
            {
                fresh = static_cast<int>(i);
                break;
            }
        m_note = -2;  // erzwingt die Meldung, auch wenn der Platz gleich bleibt
        selectNote(fresh);
    }
    if (m_pattern == m_before) return;
    m_before = m_pattern;
    Q_EMIT changed(m_pattern, was);
}

// --- das Fenster ------------------------------------------------------------------------

/// Stufe 15i: der Thread schreibt `verlauf` und setzt danach `fertig`; gelesen wird erst nach
/// `join` (wie die Messung im Instrument-Creator, CR1 a).
struct WaveEditor::Measurement
{
    std::thread thread;
    std::atomic<bool> done{false};
    QString status;  ///< fuer welche Datei und welchen Stand
    std::optional<PitchContour> contour;
};

WaveEditor::WaveEditor(QWidget* parent) : QWidget(parent, Qt::Window)
{
    setObjectName(QStringLiteral("waveEditor"));
    setupUI();
}

WaveEditor::~WaveEditor()
{
    // eine Messung laesst sich nicht abbrechen; was sie misst, ist danach gemerkt
    if (m_measurement != nullptr && m_measurement->thread.joinable()) m_measurement->thread.join();
}

void WaveEditor::setGeometryRemembered(bool an)
{
    geometryRemembered() = an;
}

void WaveEditor::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    // --- Kopf
    auto* header = new QHBoxLayout;
    m_basisName = new QLabel(this);
    m_basisName->setObjectName(QStringLiteral("waveBase"));
    m_users = new QLabel(this);
    m_users->setObjectName(QStringLiteral("waveUsers"));
    m_users->setEnabled(false);
    m_bars = new QSpinBox(this);
    m_bars->setObjectName(QStringLiteral("waveBars"));
    m_bars->setRange(kBarsMin, kWaveBarsMax);
    m_bars->setKeyboardTracking(false);
    m_bars->setToolTip(tr("Length of the pattern in bars; every repeat starts the section anew"));
    m_play = new QPushButton(tr("Play pattern"), this);
    m_play->setObjectName(QStringLiteral("wavePlay"));
    m_play->setToolTip(tr("Play only this pattern, in a loop"));
    m_peak = new QLabel(QStringLiteral("–"), this);
    m_peak->setObjectName(QStringLiteral("wavePeak"));
    m_peak->setMinimumWidth(36);
    m_peak->setToolTip(tr("Peak of the mixed loop while it plays; above 1 it clips"));
    header->addWidget(new QLabel(tr("Base"), this));
    header->addWidget(m_basisName);
    header->addWidget(m_users);
    header->addStretch(1);
    auto* fit = new QPushButton(tr("Fit"), this);
    fit->setObjectName(QStringLiteral("waveFit"));
    fit->setToolTip(tr("The whole pattern in width") + QStringLiteral("\n") +
                    lumi::ui::Achse::zoomGesten().mid(0, 2).join(QLatin1Char('\n')));
    header->addWidget(fit);
    header->addSpacing(8);
    header->addWidget(new QLabel(tr("Bars"), this));
    header->addWidget(m_bars);
    header->addWidget(m_play);
    m_fx = new QPushButton(QStringLiteral("FX"), this);
    m_fx->setObjectName(QStringLiteral("waveFx"));
    m_fx->setCheckable(true);
    m_fx->setMaximumWidth(fontMetrics().horizontalAdvance(QStringLiteral("FX")) + 28);
    header->addWidget(m_fx);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    outer->addLayout(header);

    // --- Zeile Datei
    auto* file = new QHBoxLayout;
    m_file = new QLabel(this);
    m_file->setObjectName(QStringLiteral("waveFile"));
    m_file->setMinimumWidth(130);
    {
        QFont bold = m_file->font();
        bold.setBold(true);
        m_file->setFont(bold);
    }
    m_fileInfo = new QLabel(this);
    m_fileInfo->setObjectName(QStringLiteral("waveFileInfo"));
    m_fileInfo->setEnabled(false);
    m_browse = new QPushButton(tr("Browse..."), this);
    m_browse->setObjectName(QStringLiteral("waveBrowse"));
    m_browse->setToolTip(tr("Choose an audio file for this pattern (WAV, MP3, FLAC, OGG)"));
    m_record = new QPushButton(tr("Record..."), this);
    m_record->setObjectName(QStringLiteral("waveRecord"));
    m_record->setToolTip(tr("Record into this pattern while the loop plays — the take replaces the file"));
    connect(m_record, &QPushButton::clicked, this, &WaveEditor::recordingRequested);
    m_sampleEdit = new QPushButton(tr("Edit sample..."), this);
    m_sampleEdit->setObjectName(QStringLiteral("waveEditSample"));
    m_gain = new QDoubleSpinBox(this);
    m_gain->setObjectName(QStringLiteral("waveGain"));
    m_gain->setRange(kWaveGainMinDb, kWaveGainMaxDb);
    m_gain->setDecimals(1);
    m_gain->setSingleStep(0.5);
    m_gain->setSuffix(tr(" dB"));
    m_gain->setKeyboardTracking(false);
    m_gain->setToolTip(tr("Gain of the file in this pattern; at −60 dB it is silent"));
    m_fadeIn = new QSpinBox(this);
    m_fadeIn->setObjectName(QStringLiteral("waveFadeIn"));
    m_fadeOut = new QSpinBox(this);
    m_fadeOut->setObjectName(QStringLiteral("waveFadeOut"));
    for (QSpinBox* fade : {m_fadeIn, m_fadeOut})
    {
        fade->setRange(0, static_cast<int>(kWaveFadeMaxMs));
        fade->setSuffix(tr(" ms"));
        fade->setKeyboardTracking(false);
    }
    m_fadeIn->setToolTip(tr("Fade in at the start of what is heard — the start of the section or of the pattern"));
    m_fadeOut->setToolTip(tr("Fade out at the end of what is heard — the end of the section, the file or the pattern"));
    file->addWidget(new QLabel(tr("File"), this));
    if (const QIcon marker = lumi::ui::dateiArtIcon(QStringLiteral("wav")); !marker.isNull())
    {
        auto* icon = new QLabel(this);
        icon->setPixmap(marker.pixmap(18, 18));
        file->addWidget(icon);
    }
    file->addWidget(m_file);
    file->addWidget(m_fileInfo);
    file->addWidget(m_browse);
    file->addWidget(m_record);
    file->addWidget(m_sampleEdit);
    file->addSpacing(12);
    file->addWidget(new QLabel(tr("Gain"), this));
    file->addWidget(m_gain);
    file->addWidget(new QLabel(tr("Fade in"), this));
    file->addWidget(m_fadeIn);
    file->addWidget(new QLabel(tr("Fade out"), this));
    file->addWidget(m_fadeOut);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("waveHint"));
    m_hint->setEnabled(false);
    file->addSpacing(12);
    file->addWidget(m_hint);
    file->addStretch(1);
    outer->addLayout(file);

    // --- Zeile Tempo
    auto* tempo = new QHBoxLayout;
    m_reference = new QDoubleSpinBox(this);
    m_reference->setObjectName(QStringLiteral("waveReferenceTempo"));
    m_reference->setRange(kBpmMin, kBpmMax);
    m_reference->setDecimals(2);
    m_reference->setSuffix(tr(" BPM"));
    m_reference->setKeyboardTracking(false);
    m_reference->setToolTip(tr("The tempo the file was played in — Follow tempo stretches from it to the tempo of the loop"));
    m_referenceToLoop = new QPushButton(tr("Set to loop tempo"), this);
    m_referenceToLoop->setObjectName(QStringLiteral("waveSetToLoopTempo"));
    m_referenceToLoop->setToolTip(tr("The reference tempo becomes the tempo of the loop now"));
    m_follows = new QCheckBox(tr("Follow tempo"), this);
    m_follows->setObjectName(QStringLiteral("waveFollowTempo"));
    m_follows->setToolTip(tr("Stretch the file from the reference tempo to the tempo of the loop, without changing the "
                           "pitch — off: the file plays as recorded"));
    m_followsHint = new QLabel(this);
    m_followsHint->setObjectName(QStringLiteral("waveFollowHint"));
    m_followsHint->setEnabled(false);
    m_pitch = new QComboBox(this);
    m_pitch->setObjectName(QStringLiteral("wavePitchMethod"));
    m_pitch->addItem(tr("General"), static_cast<int>(PitchKind::General));
    m_pitch->addItem(tr("Voice"), static_cast<int>(PitchKind::Voice));
    m_pitch->setToolTip(tr("How tempo and pitch are changed: General for any material, Voice for a single voice.\n"
                              "Voice keeps the formants of a single voice when the pitch moves; for anything else "
                              "use General"));
    tempo->addWidget(new QLabel(tr("Reference tempo"), this));
    tempo->addWidget(m_reference);
    tempo->addWidget(m_referenceToLoop);
    tempo->addSpacing(12);
    tempo->addWidget(m_follows);
    tempo->addWidget(m_followsHint);
    tempo->addSpacing(12);
    tempo->addWidget(new QLabel(tr("Pitch method"), this));
    tempo->addWidget(m_pitch);
    tempo->addStretch(1);
    outer->addLayout(tempo);

    // --- Zeile Raster: das Raster des Loops, ohne Swing offset (RS1-1 a)
    m_gridRow = new GridRow(QStringLiteral("wave"), this, false);
    outer->addWidget(m_gridRow);

    // --- die Flaeche mit ihrem Rollbalken
    m_canvas = new WaveCanvas(this);
    m_rollX = new QScrollBar(Qt::Horizontal, this);
    m_rollX->setObjectName(QStringLiteral("waveScroll"));
    outer->addWidget(m_canvas, 1);
    outer->addWidget(m_rollX);

    // --- Zeile Autotune (Stufe 15i, SK15-1 a): unter der Flaeche
    auto* autotune = new QHBoxLayout;
    m_rootNote = new QComboBox(this);
    m_rootNote->setObjectName(QStringLiteral("waveKey"));
    for (int tone = 0; tone < 12; ++tone) m_rootNote->addItem(QString::fromLatin1(kToneNames[static_cast<std::size_t>(tone)]), tone);
    m_rootNote->setToolTip(tr("Key for Detect notes"));
    m_scale = new QComboBox(this);
    m_scale->setObjectName(QStringLiteral("waveScale"));
    m_scale->addItem(tr("Chromatic"), static_cast<int>(Scale::Chromatic));
    m_scale->addItem(tr("Major"), static_cast<int>(Scale::Dur));
    m_scale->addItem(tr("Minor"), static_cast<int>(Scale::Moll));
    m_scale->setToolTip(tr("Scale for Detect notes — Chromatic: every semitone is a target"));
    m_detect = new QPushButton(tr("Detect notes"), this);
    m_detect->setObjectName(QStringLiteral("waveDetectNotes"));
    m_detect->setToolTip(tr("Target notes from the sung pitch, on the notes of the key — replaces the notes in the "
                              "section (or, with Selected section only, under the selected note)"));
    m_strength = new QSpinBox(this);
    m_strength->setObjectName(QStringLiteral("waveStrength"));
    m_strength->setRange(0, 100);
    m_strength->setSuffix(tr(" %"));
    m_strength->setKeyboardTracking(false);
    m_strength->setToolTip(tr("How far the pitch is pulled to the target — of the selected note, without one for new "
                             "notes"));
    m_speed = new QSpinBox(this);
    m_speed->setObjectName(QStringLiteral("waveSpeed"));
    m_speed->setRange(0, static_cast<int>(kAutotuneSpeedMaxMs));
    m_speed->setSuffix(tr(" ms"));
    m_speed->setKeyboardTracking(false);
    m_speed->setToolTip(tr("How fast the pitch reaches the target — 0 jumps (the hard sound); of the selected note, "
                           "without one for new notes"));
    m_selectedOnly = new QCheckBox(tr("Selected section only"), this);
    m_selectedOnly->setObjectName(QStringLiteral("waveSelectedOnly"));
    m_selectedOnly->setToolTip(tr("Detect notes only under the selected note"));
    m_autotuneHint = new QLabel(this);
    m_autotuneHint->setObjectName(QStringLiteral("waveAutotuneHint"));
    m_autotuneHint->setEnabled(false);
    m_useVoice = new QPushButton(tr("Use Voice"), this);
    m_useVoice->setObjectName(QStringLiteral("waveUseVoice"));
    m_useVoice->setToolTip(tr("Detect notes found a single voice: Voice keeps its formants when the pitch moves"));
    m_useVoice->hide();
    autotune->addWidget(new QLabel(tr("Autotune"), this));
    autotune->addWidget(new QLabel(tr("Key"), this));
    autotune->addWidget(m_rootNote);
    autotune->addWidget(m_scale);
    autotune->addWidget(m_detect);
    autotune->addSpacing(12);
    autotune->addWidget(new QLabel(tr("Strength"), this));
    autotune->addWidget(m_strength);
    autotune->addWidget(new QLabel(tr("Speed"), this));
    autotune->addWidget(m_speed);
    autotune->addWidget(m_selectedOnly);
    autotune->addSpacing(12);
    autotune->addWidget(m_autotuneHint);
    autotune->addWidget(m_useVoice);
    autotune->addStretch(1);
    outer->addLayout(autotune);
    m_measurementDoneTimer = new QTimer(this);
    m_measurementDoneTimer->setInterval(100);
    connect(m_measurementDoneTimer, &QTimer::timeout, this, &WaveEditor::pollPitch);

    m_help = new QLabel(tr("Wave: drag an edge to trim the section · drag inside to move it in steps (Shift: fractions) · "
                            "Expression, Pitch: click to add a point (Alt: off the grid; Pitch in semitones, Shift: "
                            "hundredths), double-click deletes · "
                            "Autotune: drag to add a target note, drag a note to move it (Shift: cents), Ctrl+click "
                            "splits, Del deletes · "
                            "Ctrl+wheel: zoom · ruler: Play pattern starts there"),
                         this);
    m_help->setObjectName(QStringLiteral("waveHelp"));
    m_help->setEnabled(false);
    m_help->setWordWrap(true);
    outer->addWidget(m_help);

    connect(fit, &QPushButton::clicked, this, [this] { m_canvas->fitTo(); });
    connect(m_bars, &QSpinBox::valueChanged, this, [this](int bars) { setBars(bars); });
    connect(m_play, &QPushButton::clicked, this, [this] { Q_EMIT playRequested(!m_playing); });
    connect(m_fx, &QPushButton::clicked, this, [this](bool an) { (void)setEffectsOn(an); });
    connect(m_gain, &QDoubleSpinBox::valueChanged, this, [this](double db) { setGain(db); });
    connect(m_fadeIn, &QSpinBox::valueChanged, this, [this](int ms) { setFadeIn(ms); });
    connect(m_fadeOut, &QSpinBox::valueChanged, this, [this](int ms) { setFadeOut(ms); });
    connect(m_reference, &QDoubleSpinBox::valueChanged, this, [this](double bpm) { setReferenceBpm(bpm); });
    connect(m_referenceToLoop, &QPushButton::clicked, this, [this] { setReferenceToLoop(); });
    connect(m_follows, &QCheckBox::toggled, this, [this](bool an) { setFollowsTempo(an); });
    connect(m_pitch, &QComboBox::activated, this,
            [this](int index) { setPitchKind(static_cast<PitchKind>(m_pitch->itemData(index).toInt())); });
    connect(m_sampleEdit, &QPushButton::clicked, this, [this] {
        if (openSampleEdit()) return;
        QMessageBox::information(this, tr("Edit sample"),
                                 tr("This sample could not be opened. Edit sample... works on samples up to %1 s.")
                                     .arg(RecordingWindow::kMaxSeconds, 0, 'f', 0));
    });
    connect(m_browse, &QPushButton::clicked, this, [this] {
        QSettings settings;
        const QString filePath = QFileDialog::getOpenFileName(this, tr("Choose audio file"),
                                                          settings.value(QLatin1String(kFolder)).toString(),
                                                          tr("Audio (*.wav *.mp3 *.flac *.ogg);;All files (*)"));
        if (filePath.isEmpty()) return;
        settings.setValue(QLatin1String(kFolder), QFileInfo(filePath).absolutePath());
        // WV2 a: dieselbe Frage wie bei einer Sample-Schicht (S2 a), mit demselben Merker
        const SampleCopy choice = selectSampleCopy(this, filePath, tr("Without a copy the pattern names the file at"),
                                                   QStringLiteral("waveSampleCopyDialog"));
        if (choice == SampleCopy::Ask) return;
        if (!takeFile(filePath, choice == SampleCopy::Copy))
            QMessageBox::warning(this, tr("Wave"), tr("Could not copy %1 to My samples").arg(QDir::toNativeSeparators(filePath)));
    });
    connect(m_canvas, &WaveCanvas::changed, this, [this](const Pattern& fresh, const QString& was) {
        (void)change(was, [&fresh](Pattern& m) {
            const QString name = m.name;
            m = fresh;
            m.name = name;
        });
    });
    connect(m_canvas, &WaveCanvas::playheadSelected, this, &WaveEditor::playheadSelected);
    connect(m_canvas, &WaveCanvas::noteSelected, this, [this] { showAutotune(); });
    connect(m_rootNote, &QComboBox::activated, this, [this](int) {
        setMusicalKey(m_rootNote->currentData().toInt(), static_cast<Scale>(m_scale->currentData().toInt()));
    });
    connect(m_scale, &QComboBox::activated, this, [this](int) {
        setMusicalKey(m_rootNote->currentData().toInt(), static_cast<Scale>(m_scale->currentData().toInt()));
    });
    connect(m_detect, &QPushButton::clicked, this, [this] { (void)detectNotes(); });
    connect(m_strength, &QSpinBox::valueChanged, this, [this](int percent) { setStrength(percent / 100.0); });
    connect(m_speed, &QSpinBox::valueChanged, this, [this](int ms) { setSpeed(ms); });
    connect(m_useVoice, &QPushButton::clicked, this, [this] { setPitchKind(PitchKind::Voice); });
    connect(m_canvas, &WaveCanvas::scaleChanged, this, &WaveEditor::fitScrollBars);
    connect(m_rollX, &QScrollBar::valueChanged, this, [this](int value) {
        m_canvas->setRoll(value / 100.0);  // der Balken zaehlt in Hundertsteln eines Schritts
    });

    resize(1100, 600);
    if (geometryRemembered()) (void)restoreGeometry(QSettings().value(QLatin1String(kGeometry)).toByteArray());
}

void WaveEditor::setDecoder(Decoder decoder)
{
    m_decoder = std::move(decoder);
    m_imageSource.clear();
    m_contourSource.clear();
    loadImage();
    m_fileInfo->setText(fileInfoText());
}

void WaveEditor::setEngineProvider(std::function<IAudioEngine*()> provider)
{
    m_engineProvider = std::move(provider);
}

RecordingWindow* WaveEditor::recordingWindow() const
{
    return m_recording;
}

void WaveEditor::setHint(const QString& text)
{
    if (m_hint->text() != text) m_hint->setText(text);
}

bool WaveEditor::openSampleEdit(bool showWindow)
{
    const Pattern* m = basis();
    if (m == nullptr || !isOwnSound(m->wave.file) || !m_decoder) return false;
    if (m_canvas->image().seconds > RecordingWindow::kMaxSeconds) return false;
    std::vector<float> stereo =
        m_decoder(soundFile(m->wave.file), kSampleRate, RecordingWindow::kMaxSeconds + 1.0);
    if (stereo.empty()) return false;
    if (m_recording == nullptr)
    {
        m_recording = new RecordingWindow(this);
        connect(m_recording, &RecordingWindow::saved, this,
                [this](const QString& soundRef, double trimmedFrontMs) { takeEdited(soundRef, trimmedFrontMs); });
    }
    // die Engine, wie sie jetzt ist — sie kann seit dem letzten Mal eine andere sein
    m_recording->setEngine(m_engineProvider ? m_engineProvider() : nullptr);
    m_edited = m->wave.file;
    m_recording->edit(m_edited, std::move(stereo), kSampleRate);
    if (showWindow)
    {
        m_recording->show();
        m_recording->raise();
        m_recording->activateWindow();
    }
    return true;
}

void WaveEditor::takeEdited(const QString& soundRef, double trimmedFrontMs)
{
    const Pattern* m = basis();
    if (m == nullptr) return;
    // die Datei ist neu geschrieben: Bild und Klang neu
    m_imageSource.clear();
    if (soundRef != m->wave.file)
        setFile(soundRef);  // Save as...: das Muster nennt die neue Datei
    else if (trimmedFrontMs > 0.0 && soundRef == m_edited)
    {
        // vorn weggeschnitten: der Ausschnitt rueckt mit, der Ton bleibt, wo er ist
        const double path = trimmedFrontMs / 1000.0;
        (void)change(tr("Edit sample"), [path](Pattern& pattern) {
            pattern.wave.start = std::max(0.0, pattern.wave.start - path);
            if (pattern.wave.end > 0.0) pattern.wave.end = std::max(pattern.wave.start + 0.01, pattern.wave.end - path);
        });
    }
    showAll();
    Q_EMIT soundsChanged();
}

bool WaveEditor::showState(const Loop& loop, const QString& pattern)
{
    const Pattern* target = loop.findPattern(pattern);
    if (target == nullptr || target->art != PatternKind::Wave) return false;
    const bool other = pattern != m_pattern;
    m_loop = loop;
    m_pattern = pattern;
    showAll();
    if (other && m_shown) m_canvas->fitTo();
    return true;
}

void WaveEditor::setLoop(const Loop& loop)
{
    if (m_pattern.isEmpty()) return;
    const QString sequence = followBase(m_loop, m_pattern, loop);
    m_loop = loop;
    if (sequence.isEmpty())
    {
        m_pattern.clear();
        close();
        return;
    }
    m_pattern = sequence;
    showAll();
}

void WaveEditor::showAll()
{
    const Pattern* target = basis();
    if (target == nullptr) return;
    setWindowTitle(tr("Wave pattern: %1").arg(m_pattern));
    m_basisName->setText(m_pattern);
    m_users->setText(tr("· used by %1 clips").arg(baseUsers(m_loop, m_pattern)));
    const WaveSpec& w = target->wave;
    {
        const QSignalBlocker a(m_bars);
        const QSignalBlocker b(m_gain);
        const QSignalBlocker c(m_fadeIn);
        const QSignalBlocker d(m_fadeOut);
        const QSignalBlocker e(m_reference);
        const QSignalBlocker f(m_follows);
        const QSignalBlocker g(m_pitch);
        m_bars->setValue(target->bars);
        m_gain->setValue(w.gainDb);
        m_fadeIn->setValue(static_cast<int>(std::lround(w.fadeInMs)));
        m_fadeOut->setValue(static_cast<int>(std::lround(w.fadeOutMs)));
        m_reference->setValue(w.referenceBpm);
        m_follows->setChecked(w.followsTempo);
        m_pitch->setCurrentIndex(m_pitch->findData(static_cast<int>(w.pitchKind)));
    }
    m_file->setText(w.file.isEmpty() ? tr("(none)") : sampleTitle(w.file));
    m_file->setToolTip(QDir::toNativeSeparators(w.file));
    m_sampleEdit->setEnabled(isOwnSound(w.file));
    m_sampleEdit->setToolTip(isOwnSound(w.file)
                                       ? tr("Open this sample in the Record sample window (up to %1 s)")
                                             .arg(RecordingWindow::kMaxSeconds, 0, 'f', 0)
                                       : tr("Only one of My samples can be edited here"));
    m_followsHint->setText(tempoHint());
    m_gridRow->showState(m_loop, *target);
    loadImage();
    m_canvas->setPattern(*target, m_loop);
    m_fileInfo->setText(fileInfoText());
    showFx();
    showAutotune();
    fitScrollBars();
}

void WaveEditor::loadImage()
{
    const Pattern* target = basis();
    const QString file = target != nullptr ? soundFile(target->wave.file) : QString();
    const QFileInfo info(file);
    // je Datei und Stand einmal dekodiert
    const QString status = file.isEmpty() || !info.isFile()
                              ? file
                              : file + QLatin1Char('|') + QString::number(info.size()) + QLatin1Char('|') +
                                    QString::number(info.lastModified().toMSecsSinceEpoch());
    if (status == m_imageSource) return;
    m_imageSource = status;
    m_canvas->setImage(waveImageOf(file, m_decoder));
    startPitch(file, status);
}

void WaveEditor::startPitch(const QString& file, const QString& status)
{
    if (status == m_contourSource) return;
    m_contourSource = status;
    m_canvas->setContour({});
    m_voiceSuggestion = false;
    if (file.isEmpty() || !m_decoder || !QFileInfo(file).isFile())
    {
        showAutotune();
        return;
    }
    if (m_measurement != nullptr)
    {
        showAutotune();
        return;  // laeuft: danach sieht `sieheNachTonhoehe`, ob es noch die Datei ist
    }
    m_measurement = std::make_unique<Measurement>();
    Measurement* measurement = m_measurement.get();
    measurement->status = status;
    measurement->thread = std::thread([measurement, file, decoder = m_decoder] {
        measurement->contour = pitchContourOf(file, decoder, kPitchRate);
        measurement->done.store(true);
    });
    m_measurementDoneTimer->start();
    showAutotune();
}

void WaveEditor::pollPitch()
{
    if (m_measurement == nullptr || !m_measurement->done.load()) return;
    if (m_measurement->thread.joinable()) m_measurement->thread.join();
    const QString status = m_measurement->status;
    std::optional<PitchContour> contour = std::move(m_measurement->contour);
    m_measurement.reset();
    m_measurementDoneTimer->stop();
    if (status == m_contourSource)
    {
        if (contour) m_canvas->setContour(std::move(*contour));
        showAutotune();
        return;
    }
    // inzwischen eine andere Datei: die, wie sie jetzt ist
    const QString now = m_contourSource;
    m_contourSource.clear();
    const Pattern* target = basis();
    startPitch(target != nullptr ? soundFile(target->wave.file) : QString(), now);
}

bool WaveEditor::pitchReady() const
{
    return m_measurement == nullptr && !m_canvas->contour().hz.empty();
}

void WaveEditor::waitForPitch()
{
    while (m_measurement != nullptr)
    {
        if (m_measurement->thread.joinable()) m_measurement->thread.join();
        pollPitch();
    }
}

bool WaveEditor::voiceSuggested() const
{
    const Pattern* target = basis();
    return m_voiceSuggestion && target != nullptr && target->wave.pitchKind == PitchKind::General;
}

QString WaveEditor::autotuneHint() const
{
    return m_autotuneHint->text();
}

void WaveEditor::showAutotune()
{
    const Pattern* target = basis();
    if (target == nullptr) return;
    const Autotune& at = target->wave.autotune;
    const int note = m_canvas->selectedNote();
    const AutotuneSection* selected =
        note >= 0 && note < static_cast<int>(at.sections.size()) ? &at.sections[static_cast<std::size_t>(note)] : nullptr;
    {
        const QSignalBlocker a(m_rootNote);
        const QSignalBlocker b(m_scale);
        const QSignalBlocker c(m_strength);
        const QSignalBlocker d(m_speed);
        m_rootNote->setCurrentIndex(m_rootNote->findData(at.rootNote));
        m_scale->setCurrentIndex(m_scale->findData(static_cast<int>(at.scale)));
        m_strength->setValue(static_cast<int>(std::lround((selected != nullptr ? selected->strength : at.strength) * 100.0)));
        m_speed->setValue(static_cast<int>(std::lround(selected != nullptr ? selected->speedMs : at.speedMs)));
    }
    const bool measured = !m_canvas->contour().hz.empty();
    m_detect->setEnabled(measured);
    m_selectedOnly->setEnabled(selected != nullptr);
    QString hint;
    if (m_measurement != nullptr)
        hint = tr("Measuring pitch...");
    else if (!target->wave.file.isEmpty() && !measured)
        hint = tr("Pitch not measured");
    else if (!m_canvas->sungInExcerpt())
        hint = noSingingText();
    else if (selected != nullptr)
        hint = tr("Selected: %1").arg(noteText(*selected));
    else if (!at.sections.empty())
        hint = tr("%1 target notes").arg(at.sections.size());
    if (voiceSuggested()) hint = tr("One voice found — Voice keeps its formants");
    m_autotuneHint->setText(hint);
    m_useVoice->setVisible(voiceSuggested());
}

void WaveEditor::setMusicalKey(int rootNote, Scale scale)
{
    (void)change(tr("Change key"), [rootNote, scale](Pattern& m) {
        m.wave.autotune.rootNote = rootNote;
        m.wave.autotune.scale = scale;
    });
}

void WaveEditor::setStrength(double strength)
{
    const int note = m_canvas->selectedNote();
    (void)change(tr("Change strength"), [note, strength](Pattern& m) {
        std::vector<AutotuneSection>& all = m.wave.autotune.sections;
        if (note >= 0 && note < static_cast<int>(all.size()))
            all[static_cast<std::size_t>(note)].strength = strength;
        else
            m.wave.autotune.strength = strength;
    });
}

void WaveEditor::setSpeed(double ms)
{
    const int note = m_canvas->selectedNote();
    (void)change(tr("Change speed"), [note, ms](Pattern& m) {
        std::vector<AutotuneSection>& all = m.wave.autotune.sections;
        if (note >= 0 && note < static_cast<int>(all.size()))
            all[static_cast<std::size_t>(note)].speedMs = ms;
        else
            m.wave.autotune.speedMs = ms;
    });
}

void WaveEditor::setSelectedOnly(bool an)
{
    m_selectedOnly->setChecked(an);
}

bool WaveEditor::detectNotes()
{
    const Pattern* target = basis();
    const PitchContour& contour = m_canvas->contour();
    if (target == nullptr || contour.hz.empty()) return false;
    // der Bereich: der Ausschnitt — oder die Zeit der gewaehlten Note
    double from = target->wave.start;
    double to = m_canvas->excerptEnd() > 0.0 ? m_canvas->excerptEnd() : 1e9;
    const int note = m_canvas->selectedNote();
    const std::vector<AutotuneSection>& all = target->wave.autotune.sections;
    if (m_selectedOnly->isChecked() && note >= 0 && note < static_cast<int>(all.size()))
    {
        from = all[static_cast<std::size_t>(note)].start;
        to = all[static_cast<std::size_t>(note)].end;
    }
    const NoteDetection found = lumi::loop::detectNotes(contour, target->wave.autotune, from, to);
    if (found.sections.empty())
    {
        // nichts ersetzen, aber sagen, warum nichts geschieht
        m_autotuneHint->setText(m_canvas->sungBetween(from, to) ? tr("No notes found — the sung parts are too short")
                                                                         : tr("No notes found — nothing sung in this section"));
        return false;
    }
    m_voiceSuggestion = found.singleVoice;
    m_canvas->selectNote(-1);
    const bool changed = change(tr("Detect notes"), [&found, from, to](Pattern& m) {
        replaceSections(m.wave.autotune, found.sections, from, to);
    });
    showAutotune();
    return changed || !found.sections.empty();
}

QString WaveEditor::fileText() const
{
    return m_file->text();
}

QString WaveEditor::fileInfoText() const
{
    const Pattern* target = basis();
    if (target == nullptr || target->wave.file.isEmpty()) return {};
    const WaveImage& image = m_canvas->image();
    if (image.seconds <= 0.0)
        return QFileInfo(soundFile(target->wave.file)).isFile() ? tr("not read") : tr("not found");
    QStringList parts{tr("%1 s").arg(image.seconds, 0, 'f', 2)};
    if (image.rate > 0) parts << tr("%1 Hz").arg(image.rate);
    if (image.channels == 1) parts << tr("mono");
    else if (image.channels == 2) parts << tr("stereo");
    else if (image.channels > 2) parts << tr("%1 channels").arg(image.channels);
    return parts.join(QStringLiteral(" · "));
}

QString WaveEditor::tempoHint() const
{
    const Pattern* target = basis();
    if (target == nullptr || target->wave.referenceBpm <= 0.0) return {};
    const double factor = m_loop.bpm / target->wave.referenceBpm;
    if (std::abs(factor - 1.0) < 1e-9) return tr("plays as recorded when on — the tempos are the same");
    return tr("plays %1× as fast when on").arg(QString::number(factor, 'f', 2));
}

void WaveEditor::fitScrollBars()
{
    const double visible = m_canvas->stepWidth() > 0.0 ? m_canvas->width() / m_canvas->stepWidth() : 0.0;
    const double rest = std::max(0.0, m_canvas->steps() - visible);
    const QSignalBlocker blocker(m_rollX);
    m_rollX->setRange(0, static_cast<int>(std::ceil(rest * 100.0)));
    m_rollX->setPageStep(static_cast<int>(visible * 100.0));
    m_rollX->setValue(static_cast<int>(std::lround(m_canvas->roll() * 100.0)));
    m_rollX->setVisible(rest > 0.0);
}

void WaveEditor::setPlaying(bool isPlaying, double step)
{
    if (isPlaying != m_playing)
    {
        m_playing = isPlaying;
        m_play->setText(isPlaying ? tr("Stop") : tr("Play pattern"));
    }
    m_canvas->setMarker(isPlaying ? step : -1.0);
}

void WaveEditor::showMarker(double step)
{
    m_canvas->setMarker(step);
}

void WaveEditor::setPeak(double peak)
{
    const QString text = peak < 0.0 ? QStringLiteral("–") : QString::number(peak, 'f', 2);
    if (text == m_peak->text()) return;
    m_peak->setText(text);
    m_peak->setStyleSheet(peak > 1.0 ? QStringLiteral("color: #e05050; font-weight: bold;") : QString());
}

void WaveEditor::setMarkedClip(std::optional<ClipPlace> place)
{
    m_marked = place;
    showFx();
}

std::optional<ClipPlace> WaveEditor::referenceClip() const
{
    return lumi::loop::referenceClip(m_loop, m_pattern, m_marked);
}

bool WaveEditor::setEffectsOn(bool an)
{
    const std::optional<ClipPlace> place = referenceClip();
    Loop fresh = m_loop;
    if (!place || !lumi::loop::setEffectsOn(fresh, *place, an))
    {
        showFx();
        return false;
    }
    Q_EMIT edited(fresh, an ? tr("Effects on") : tr("Effects off"));
    return true;
}

void WaveEditor::showFx()
{
    const std::optional<ClipPlace> place = referenceClip();
    const int clip = place ? findClip(m_loop, *place) : -1;
    const LoopClip* reference =
        clip >= 0 ? &m_loop.channels[static_cast<std::size_t>(place->channel)].clips[static_cast<std::size_t>(clip)] : nullptr;
    const QSignalBlocker blocker(m_fx);
    const bool hasEffects = reference != nullptr && reference->effects.anyOn();
    m_fx->setEnabled(hasEffects);
    m_fx->setChecked(hasEffects && reference->effectsOn);
    if (reference == nullptr)
        m_fx->setToolTip(tr("Effects: this pattern has no clip in the loop yet"));
    else if (!hasEffects)
        m_fx->setToolTip(tr("Effects of the clip %1: none — set them with Clip effects in the Loop panel").arg(clipText(m_loop, *place)));
    else
        m_fx->setToolTip(tr("Effects of the clip %1: %2 — Play pattern plays them; the same switch as in the loop")
                             .arg(clipText(m_loop, *place), reference->effectsOn ? tr("on") : tr("off")));
}

bool WaveEditor::change(const QString& was, const std::function<void(Pattern&)>& modification)
{
    Loop fresh = m_loop;
    Pattern* target = patternIn(fresh, m_pattern);
    if (target == nullptr) return false;
    modification(*target);
    fresh.sanitize();
    if (fresh == m_loop)
    {
        showAll();  // die Felder stehen wieder, wie das Muster ist
        return false;
    }
    Q_EMIT edited(fresh, was);
    return true;
}

void WaveEditor::setBars(int bars)
{
    Loop fresh = m_loop;
    if (!setPatternBars(fresh, m_pattern, bars, false) || fresh == m_loop) return;
    Q_EMIT edited(fresh, tr("Change pattern length"));
}

void WaveEditor::setFile(const QString& soundRef)
{
    (void)change(tr("Change wave file"), [&soundRef](Pattern& m) { m.wave.file = soundRef; });
}

bool WaveEditor::takeFile(const QString& filePath, bool copy)
{
    const QString soundRef = copy ? addToOwn(filePath) : filePath;
    if (soundRef.isEmpty()) return false;
    setFile(soundRef);
    return true;
}

void WaveEditor::setGain(double db)
{
    (void)change(tr("Change gain"), [db](Pattern& m) { m.wave.gainDb = db; });
}

void WaveEditor::setFadeIn(double ms)
{
    (void)change(tr("Change fade in"), [ms](Pattern& m) { m.wave.fadeInMs = ms; });
}

void WaveEditor::setFadeOut(double ms)
{
    (void)change(tr("Change fade out"), [ms](Pattern& m) { m.wave.fadeOutMs = ms; });
}

void WaveEditor::setReferenceBpm(double bpm)
{
    (void)change(tr("Change reference tempo"), [bpm](Pattern& m) { m.wave.referenceBpm = bpm; });
}

void WaveEditor::setReferenceToLoop()
{
    const double bpm = m_loop.bpm;
    (void)change(tr("Set reference to loop tempo"), [bpm](Pattern& m) { m.wave.referenceBpm = bpm; });
}

void WaveEditor::setFollowsTempo(bool an)
{
    (void)change(an ? tr("Follow tempo") : tr("Play as recorded"), [an](Pattern& m) { m.wave.followsTempo = an; });
}

void WaveEditor::setPitchKind(PitchKind art)
{
    (void)change(tr("Change pitch method"), [art](Pattern& m) { m.wave.pitchKind = art; });
}

void WaveEditor::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_shown) return;
    m_shown = true;
    m_canvas->fitTo();  // beim ersten Zeigen: das ganze Muster
}

void WaveEditor::hideEvent(QHideEvent* event)
{
    if (geometryRemembered()) QSettings().setValue(QLatin1String(kGeometry), saveGeometry());
    QWidget::hideEvent(event);
}

}  // namespace lumi::loop
