/**
 * @file InstrumentCreator.cpp
 * @brief Loop: der Instrument-Creator (Stufe 10b)
 */

#include "loop/InstrumentCreator.hpp"

#include "UI/dialogs/PaketDialoge.hpp"
#include "audio/IAudioEngine.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/ShapeWindow.hpp"
#include "InstrumentCore/Strike.hpp"  // Play at: die Anschlagstufe (31g)
#include "InstrumentMeasure/Tuning.hpp"  // Retune (31g, IK2-13 a)
#include "InstrumentModels/Cores.hpp"  // die Auskunft des Kerns: Koerper an der Schicht (34g)
#include "loop/CoreView.hpp"  // eine Kern-Schicht ansehen (34d, FU3 a)
#include "loop/Kit.hpp"  // bibliotheksKlaenge
#include "loop/Level.hpp"  // Match level (27f)
#include "UI/widgets/Bedienhilfe.hpp"  // fuehreDialogAus: die Rueckfrage in Tests abfragbar
#include "loop/SamplePrompt.hpp"
#include "loop/StringImage.hpp"
#include "loop/StringRow.hpp"
#include "loop/StrumRow.hpp"
#include "loop/SignalPath.hpp"
#include "loop/ToneCache.hpp"  // instrumentAbdruck: misst die Messung noch das Instrument (CR1 a)?

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QColorDialog>
#include <QCompleter>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHelpEvent>
#include <QToolTip>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStringListModel>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <utility>

namespace lumi::loop
{

namespace
{

const char* const kLastFolder = "loop/lastInstrumentDir";
const char* const kLastSampleFolder = "loop/lastSampleDir";
const char* const kLastShapeFolder = "loop/lastShapeDir";
const char* const kGroupCollapsed = "loop/creatorFolded/";  ///< dahinter der Schluessel der Gruppe

/// Eine Kern-Schicht mit dem Koerper an der Schicht (FU1 a; der Fluegel; die gezupfte Saite am Steg, GZ7 a)? Sonst rechnet der Kern ihn selbst, und die
/// Zeile hat keinen Kasten *Body* (CK1 a, §6a 1; 34g).
bool withBody(const Layer& s)
{
    if (!isCoreLayer(s)) return false;
    const core_models::CoreType* type = core_models::cores().type(s.coreName.toStdString());
    return type != nullptr && (type->info.bodyOnLayer || type->info.bridgeInJob);  // 34k-7e
}

/// Wird die Stellung der Gruppen gelesen und gemerkt? (Tests schalten es ab.)
bool& groupsRemembered()
{
    static bool an = true;
    return an;
}

const QColor kHandleRed(216, 90, 48);    ///< Sample start
const QColor kHandleBlue(55, 138, 221);  ///< Sustain loop

/// Vorschlaege fuer das Feld Genres: es traegt mehrere, mit Kommas getrennt —
/// vorgeschlagen wird fuer das Stueck hinter dem letzten Komma, und die Wahl
/// ersetzt nur dieses Stueck.
class GenreSuggestion : public QCompleter
{
public:
    explicit GenreSuggestion(QLineEdit* field) : QCompleter(field), m_field(field)
    {
        setModel(new QStringListModel(knownGenres(), this));
        setCaseSensitivity(Qt::CaseInsensitive);
    }
    void reread() { static_cast<QStringListModel*>(model())->setStringList(knownGenres()); }

protected:
    [[nodiscard]] QStringList splitPath(const QString& path) const override
    {
        return {path.mid(path.lastIndexOf(QLatin1Char(',')) + 1).trimmed()};
    }
    [[nodiscard]] QString pathFromIndex(const QModelIndex& index) const override
    {
        const QString text = m_field->text();
        const int comma = text.lastIndexOf(QLatin1Char(','));
        return (comma < 0 ? QString() : text.left(comma + 1) + QLatin1Char(' ')) + QCompleter::pathFromIndex(index);
    }

private:
    QLineEdit* m_field;
};
constexpr int kImageRate = 44100;
constexpr int kOvertoneControls = 8;         ///< der 2. bis 9. Teilton als Regler
constexpr double kDampingFrom = 0.98;    ///< der Regler Damping reicht von hier …
constexpr double kDampingTo = 0.9999;  ///< … bis hier

// Der Regler des ganzen Instruments in Zehntel-dB (Stufe 27c): ganz links still
constexpr int kTotalMinTenths = -600;
constexpr int kTotalMaxTenths = 240;

double loudnessFromTenths(int tenths)
{
    if (tenths <= kTotalMinTenths) return 0.0;
    return std::min(kInstrumentLoudnessMax, std::pow(10.0, tenths / 200.0));
}

int tenthsFromLoudness(double loudness)
{
    if (loudness <= 0.0) return kTotalMinTenths;
    return std::clamp(static_cast<int>(std::lround(200.0 * std::log10(loudness))), kTotalMinTenths, kTotalMaxTenths);
}

int rounded(double value)
{
    return static_cast<int>(std::lround(value));
}

/// Pan als Text: „C" in der Mitte, sonst „L 20" oder „R 100" (in Hundertsteln).
QString panText(double pan)
{
    const int value = rounded(pan * 100.0);
    if (value == 0) return QStringLiteral("C");
    return QStringLiteral("%1 %2").arg(value < 0 ? QStringLiteral("L") : QStringLiteral("R")).arg(std::abs(value));
}

bool black(int totalHeight)
{
    const int velocityLevel = ((totalHeight % 12) + 12) % 12;
    return velocityLevel == 1 || velocityLevel == 3 || velocityLevel == 6 || velocityLevel == 8 || velocityLevel == 10;
}

}  // namespace

// =============================================================================
// KurvenBild
// =============================================================================

CurveImage::CurveImage(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(80);
}

void CurveImage::setValues(std::vector<float> values, bool topOnly, double marker, const QString& markerText)
{
    m_values = std::move(values);
    m_topOnly = topOnly;
    m_marker = marker;
    m_markerText = markerText;
    update();
}

void CurveImage::setSecond(std::vector<float> values)
{
    m_second = std::move(values);
    update();
}

QPolygonF CurveImage::line(const std::vector<float>& values) const
{
    const int rim = 6;
    const double totalWidth = width() - 2.0 * rim;
    const double high = height() - 2.0 * rim;
    const double null = m_topOnly ? rim + high : rim + high / 2.0;
    QPolygonF points;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const double x = rim + totalWidth * static_cast<double>(i) / static_cast<double>(values.size() - 1);
        const double value = std::clamp(static_cast<double>(values[i]), -1.0, 1.0);
        points << QPointF(x, m_topOnly ? null - value * high : null - value * high / 2.0);
    }
    return points;
}

void CurveImage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(90);
    p.setPen(soft);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    const int rim = 6;
    const double totalWidth = width() - 2.0 * rim;
    const double high = height() - 2.0 * rim;
    const double null = m_topOnly ? rim + high : rim + high / 2.0;
    p.drawLine(QPointF(rim, null), QPointF(rim + totalWidth, null));
    if (m_marker >= 0.0 && m_marker <= 1.0)
    {
        const double x = rim + m_marker * totalWidth;
        p.setPen(QPen(soft, 1.0, Qt::DashLine));
        p.drawLine(QPointF(x, rim), QPointF(x, rim + high));
        p.setPen(soft);
        p.drawText(QRectF(x + 4, rim, 120, 16), Qt::AlignLeft | Qt::AlignVCenter, m_markerText);
    }
    if (m_second.size() >= 2)
    {
        // die gewaehlte Schicht: gestrichelt, unter der Summe
        QColor second = pal.color(QPalette::Text);
        second.setAlpha(170);
        p.setPen(QPen(second, 1.2, Qt::DashLine));
        p.drawPolyline(line(m_second));
    }
    // der Bereich liegt unter der Kurve, die Griffe darueber
    const bool range = m_handles[HandleFrom] >= 0.0 && m_handles[HandleTo] > m_handles[HandleFrom];
    if (range && !m_outsideGray)
    {
        QColor area = kHandleBlue;
        area.setAlpha(46);
        p.fillRect(QRectF(QPointF(xOf(m_handles[HandleFrom]), rim), QPointF(xOf(m_handles[HandleTo]), rim + high)), area);
    }
    if (m_values.size() >= 2 && m_mirrored)
    {
        // eine Aufnahme: die Betraege als Flaeche um die Nulllinie
        QPolygonF area = line(m_values);
        for (qsizetype i = area.size() - 1; i >= 0; --i) area << QPointF(area[i].x(), 2.0 * null - area[i].y());
        QColor color = pal.color(QPalette::Highlight);
        color.setAlpha(190);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(area);
        p.setBrush(Qt::NoBrush);
    }
    else if (m_values.size() >= 2)
    {
        p.setPen(QPen(pal.color(QPalette::Highlight), 1.8));
        p.drawPolyline(line(m_values));
    }
    const auto drawHandle = [&](Handle which, const QColor& color) {
        if (m_handles[which] < 0.0) return;
        const double x = xOf(m_handles[which]);
        p.setPen(QPen(color, 2.0));
        p.drawLine(QPointF(x, rim), QPointF(x, rim + high));
        // eine Fahne oben: daran sieht man, dass sich der Strich greifen laesst
        p.fillRect(QRectF(x - 5.0, 1.0, 10.0, 8.0), color);
    };
    if (range && m_outsideGray)
    {
        // ein Zuschnitt: was ausserhalb liegt, faellt weg — grau ueber der Kurve
        QColor gray = pal.color(QPalette::Base);
        gray.setAlpha(175);
        p.fillRect(QRectF(QPointF(rim, rim), QPointF(xOf(m_handles[HandleFrom]), rim + high)), gray);
        p.fillRect(QRectF(QPointF(xOf(m_handles[HandleTo]), rim), QPointF(rim + totalWidth, rim + high)), gray);
    }
    if (m_cursor >= 0.0 && m_cursor <= 1.0)
    {
        p.setPen(QPen(kHandleBlue, 1.2));
        p.drawLine(QPointF(xOf(m_cursor), rim), QPointF(xOf(m_cursor), rim + high));
    }
    if (range)
    {
        drawHandle(HandleFrom, m_outsideGray ? kHandleRed : kHandleBlue);
        drawHandle(HandleTo, m_outsideGray ? kHandleRed : kHandleBlue);
    }
    drawHandle(HandleStart, kHandleRed);
}

void CurveImage::setOutsideGray(bool an)
{
    if (m_outsideGray == an) return;
    m_outsideGray = an;
    update();
}

void CurveImage::setPositionCursor(double position)
{
    if (m_cursor == position) return;
    m_cursor = position;
    update();
}

void CurveImage::setMirrored(bool an)
{
    if (m_mirrored == an) return;
    m_mirrored = an;
    update();
}

void CurveImage::setHandles(double start, double from, double to)
{
    m_handles[HandleStart] = start;
    m_handles[HandleFrom] = from;
    m_handles[HandleTo] = to;
    // die Maus zeigt, wo sich greifen laesst — auch ohne gedrueckte Taste
    setMouseTracking(start >= 0.0 || from >= 0.0);
    if (start < 0.0 && from < 0.0) unsetCursor();
    update();
}

double CurveImage::grip(Handle which) const
{
    return which >= HandleStart && which <= HandleTo ? m_handles[which] : -1.0;
}

double CurveImage::positionAt(int x) const
{
    const int rim = 6;
    const double totalWidth = std::max(1.0, width() - 2.0 * rim);
    return std::clamp((x - rim) / totalWidth, 0.0, 1.0);
}

int CurveImage::xOf(double position) const
{
    const int rim = 6;
    return rounded(rim + std::clamp(position, 0.0, 1.0) * (width() - 2.0 * rim));
}

CurveImage::Handle CurveImage::handleAt(int x) const
{
    Handle next = NoHandle;
    int distance = kHandleReach + 1;
    const bool range = m_handles[HandleFrom] >= 0.0 && m_handles[HandleTo] > m_handles[HandleFrom];
    for (const Handle which : {HandleStart, HandleFrom, HandleTo})
    {
        if (m_handles[which] < 0.0 || (which != HandleStart && !range)) continue;
        const int distanceHere = std::abs(x - xOf(m_handles[which]));
        if (distanceHere < distance)  // bei gleichem Abstand gilt der Anfang
        {
            distance = distanceHere;
            next = which;
        }
    }
    return next;
}

void CurveImage::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    m_dragged = handleAt(event->position().toPoint().x());
}

void CurveImage::mouseMoveEvent(QMouseEvent* event)
{
    const int x = event->position().toPoint().x();
    if (m_dragged == NoHandle)
    {
        if (handleAt(x) != NoHandle)
            setCursor(Qt::SizeHorCursor);
        else
            unsetCursor();
        return;
    }
    Q_EMIT handleDragged(m_dragged, positionAt(x));
}

void CurveImage::mouseReleaseEvent(QMouseEvent*)
{
    m_dragged = NoHandle;
}

// =============================================================================
// Tastenleiste
// =============================================================================

KeyStrip::KeyStrip(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorKeys"));
    setMinimumHeight(44);
    setCursor(Qt::PointingHandCursor);
}

QRect KeyStrip::keyRect(int totalHeight) const
{
    // 15 weisse Tasten nebeneinander; eine schwarze sitzt auf der Kante davor
    int whiteKeys = 0;
    for (int h = kLow; h < totalHeight; ++h)
        if (!black(h)) ++whiteKeys;
    const double totalWidth = width() / 15.0;
    if (black(totalHeight))
    {
        const double b = totalWidth * 0.6;
        return QRect(rounded(whiteKeys * totalWidth - b / 2.0), 0, rounded(b), rounded(height() * 0.6));
    }
    return QRect(rounded(whiteKeys * totalWidth), 0, rounded(totalWidth) - 1, height() - 1);
}

int KeyStrip::pitchAt(QPoint place) const
{
    for (int h = kLow; h <= kHigh; ++h)
        if (black(h) && keyRect(h).contains(place)) return h;
    for (int h = kLow; h <= kHigh; ++h)
        if (!black(h) && keyRect(h).contains(place)) return h;
    return -1;
}

QPoint KeyStrip::placeOf(int totalHeight) const
{
    const QRect r = keyRect(totalHeight);
    // eine weisse Taste unten greifen: oben liegen die schwarzen darueber
    return black(totalHeight) ? r.center() : QPoint(r.center().x(), r.bottom() - 4);
}

void KeyStrip::setPlayable(std::vector<core_models::PlayableKey> keys)
{
    if (keys == m_playable) return;
    m_playable = std::move(keys);
    update();
}

bool KeyStrip::isPlaying(int totalHeight) const
{
    return keyIsSounding(m_playable, totalHeight);
}

int KeyStrip::naturalToneOf(int totalHeight) const
{
    for (const core_models::PlayableKey& t : m_playable)
        if (t.note == totalHeight) return t.naturalTone;
    return 0;
}

QString KeyStrip::hintOf(int totalHeight) const
{
    if (totalHeight < 0 || isPlaying(totalHeight)) return {};
    // NT1 a: am Alphorn (der Kern nennt Naturtoene) eigens, sonst allgemein
    const bool natural = std::any_of(m_playable.begin(), m_playable.end(), [](const core_models::PlayableKey& t) { return t.naturalTone > 0; });
    return natural ? tr("Not a natural tone of this instrument — this key stays silent")
                 : tr("The core does not play this key — it stays silent");
}

bool KeyStrip::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip)
    {
        auto* help = static_cast<QHelpEvent*>(event);
        const QString text = hintOf(pitchAt(help->pos()));
        if (text.isEmpty()) QToolTip::hideText();
        else QToolTip::showText(help->globalPos(), text, this);
        return true;
    }
    return QWidget::event(event);
}

void KeyStrip::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QColor an = palette().color(QPalette::Highlight);
    QFont tiny = font();
    tiny.setPointSizeF(std::max(6.5, tiny.pointSizeF() - 1.0));
    p.setFont(tiny);
    // NT1 a (Skizze S273): stumme Tasten schraffiert
    const QBrush hatching(QColor(120, 120, 120), Qt::BDiagPattern);
    for (int h = kLow; h <= kHigh; ++h)
    {
        if (black(h)) continue;
        const QRect r = keyRect(h);
        p.setPen(QColor(120, 120, 120));
        // gedrueckt: die Farbe der Auswahl; hervorgehoben (Repeat note): dieselbe, heller
        p.setBrush(h == m_pressed ? an : h == m_selected ? an.lighter(150) : isPlaying(h) ? QColor(232, 232, 228) : QColor(150, 150, 148));
        p.drawRect(r);
        if (!isPlaying(h))
        {
            p.setBrush(hatching);
            p.drawRect(r);
        }
        p.setPen(QColor(40, 40, 44));
        if (h % 12 == 0) p.drawText(r.adjusted(2, 0, 0, -2), Qt::AlignLeft | Qt::AlignBottom, toneName(h));
        if (const int n = naturalToneOf(h); n > 0)
            p.drawText(r.adjusted(0, 0, 0, -2 - p.fontMetrics().height()), Qt::AlignHCenter | Qt::AlignBottom, QString::number(n));
    }
    for (int h = kLow; h <= kHigh; ++h)
    {
        if (!black(h)) continue;
        const QRect r = keyRect(h);
        p.setPen(Qt::NoPen);
        p.setBrush(h == m_pressed ? an : h == m_selected ? an.lighter(150) : isPlaying(h) ? QColor(40, 40, 44) : QColor(105, 105, 108));
        p.drawRect(r);
        if (!isPlaying(h))
        {
            p.setBrush(QBrush(QColor(60, 60, 64), Qt::BDiagPattern));
            p.drawRect(r);
        }
        if (const int n = naturalToneOf(h); n > 0)
        {
            p.setPen(QColor(232, 232, 228));
            p.drawText(r.adjusted(0, 0, 0, -2), Qt::AlignHCenter | Qt::AlignBottom, QString::number(n));
        }
    }
}

void KeyStrip::setSelected(int totalHeight)
{
    const int fresh = totalHeight >= kLow && totalHeight <= kHigh ? totalHeight : -1;
    if (fresh == m_selected) return;
    m_selected = fresh;
    update();
}

void KeyStrip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return;
    const int totalHeight = pitchAt(event->position().toPoint());
    if (totalHeight < 0 || !isPlaying(totalHeight)) return;  // NT1 a: eine stumme Taste gibt keinen Ton
    m_pressed = totalHeight;
    update();
    Q_EMIT key(totalHeight);
}

void KeyStrip::mouseReleaseEvent(QMouseEvent*)
{
    if (m_pressed < 0) return;
    m_pressed = -1;
    update();
}

// =============================================================================
// InstrumentCreator
// =============================================================================

/// CR1 a: der Thread schreibt `ergebnis` und setzt danach `fertig`; gelesen wird erst nach `join`.
struct InstrumentCreator::Measurement
{
    std::thread thread;
    std::atomic<bool> done{false};
    QByteArray fingerprint;  ///< des gemessenen Instruments
    std::optional<double> result;
};

/// *Retune* auf seinem Faden (31g). Ein Stimmer rechnet an einem Zupfinstrument ueber eine Stunde: `abbruch` haelt ihn am
/// naechsten Schritt an (`stimmeUndNormiere`), damit das Fenster beim Schliessen auf ihn warten kann.
struct InstrumentCreator::Tuning
{
    std::thread thread;
    std::atomic<bool> cancel{false};
    std::atomic<bool> done{false};
    bool cancelled = false;
    std::string core;
    core_models::Values previous;   ///< woraus gestimmt wird
    core_models::Values after;
    std::vector<std::string> errorText;
};

InstrumentCreator::InstrumentCreator(QWidget* parent) : QWidget(parent, Qt::Tool)
{
    setObjectName(QStringLiteral("loopInstrumentCreator"));
    setupUI();
}

InstrumentCreator::~InstrumentCreator()
{
    // eine Messung laesst sich nicht abbrechen (die Standardprobe rechnet am Stueck); was sie misst, ist danach gemerkt
    finishTuning();
    if (m_measurement != nullptr && m_measurement->thread.joinable()) m_measurement->thread.join();
}

QString InstrumentCreator::previewFile()
{
    return QDir::temp().filePath(QStringLiteral("lumiviz_instrument_preview.lvinst"));
}

InstrumentCreator::Control& InstrumentCreator::control(QGridLayout* gridLayout, const QString& name, const char* id,
                                                     int from, int to, std::function<int(const Layer&)> read,
                                                     std::function<void(Layer&, int)> write,
                                                     std::function<QString(const Layer&)> text)
{
    Control r;
    r.name = new QLabel(name, this);
    r.slider = new QSlider(Qt::Horizontal, this);
    r.slider->setObjectName(QLatin1String(id));
    r.slider->setRange(from, to);
    r.value = new QLabel(this);
    r.value->setMinimumWidth(58);
    r.value->setEnabled(false);  // grau: eine Auskunft
    r.read = std::move(read);
    r.text = std::move(text);
    const int row = gridLayout->rowCount();
    gridLayout->addWidget(r.name, row, 0);
    gridLayout->addWidget(r.slider, row, 1);
    gridLayout->addWidget(r.value, row, 2);
    connect(r.slider, &QSlider::valueChanged, this, [this, write = std::move(write)](int value) {
        changeLayer([&](Layer& s) { write(s, value); });
    });
    m_controls.push_back(std::move(r));
    return m_controls.back();
}

void InstrumentCreator::setupUI()
{
    auto* outer = new QVBoxLayout(this);

    auto* header = new QHBoxLayout;
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("creatorName"));
    m_title->setMaximumWidth(200);
    m_originRow = new QLabel(this);
    m_originRow->setObjectName(QStringLiteral("creatorBasedOn"));
    m_originRow->setEnabled(false);
    m_undoStack = new QPushButton(tr("Reset"), this);
    m_undoStack->setObjectName(QStringLiteral("creatorReset"));
    m_undoStack->setToolTip(tr("Back to the instrument as it was opened or last saved"));
    m_save = new QPushButton(tr("Save"), this);
    m_save->setObjectName(QStringLiteral("creatorSave"));
    m_saveAs = new QPushButton(tr("Save as..."), this);
    m_saveAs->setObjectName(QStringLiteral("creatorSaveAs"));
    m_saveAs->setToolTip(tr("Save a copy to My files under a new name"));
    m_publish = new QPushButton(tr("Publish..."), this);
    m_publish->setObjectName(QStringLiteral("creatorPublish"));
    m_publish->setToolTip(tr("Pass the instrument on as one file, with the samples and shapes of your own it uses"));
    m_peak = new QLabel(this);
    m_peak->setObjectName(QStringLiteral("creatorPeak"));
    m_peak->setToolTip(tr("Peak of one note (C4) with these settings"));
    header->addWidget(new QLabel(tr("Name"), this));
    header->addWidget(m_title);
    header->addWidget(m_originRow);
    header->addStretch(1);
    header->addWidget(m_undoStack);
    header->addWidget(m_save);
    header->addWidget(m_saveAs);
    header->addWidget(m_publish);
    m_total = new QSlider(Qt::Horizontal, this);
    m_total->setObjectName(QStringLiteral("creatorMasterLevel"));
    // in Zehntel-dB (Stufe 27c, LL6 a): ganz links −∞, rechts +24 dB
    m_total->setRange(kTotalMinTenths, kTotalMaxTenths);
    m_total->setFixedWidth(90);
    m_total->setToolTip(tr("Level of the whole instrument, up to +24 dB"));
    m_totalValue = new QLabel(this);
    m_totalValue->setMinimumWidth(40);
    m_totalValue->setEnabled(false);
    header->addWidget(new QLabel(tr("Level"), this));
    header->addWidget(m_total);
    header->addWidget(m_totalValue);
    // Match (27f, LL14 a): Level so, dass das Instrument so laut ist wie die anderen
    m_match = new QPushButton(tr("Match"), this);
    m_match->setObjectName(QStringLiteral("creatorMatch"));
    m_match->setToolTip(tr("Set Level so that this instrument is as loud as the other instruments "
                                "(a scale and a chord, measured as EBU R128 short-term loudness)"));
    header->addWidget(m_match);
    header->addWidget(new QLabel(tr("Peak"), this));
    header->addWidget(m_peak);
    outer->addLayout(header);
    // wie weit es von den anderen liegt: rechts in der Zeile Tuning (dort ist Platz, es kostet keine Hoehe)
    m_distanceRow = new QLabel(this);
    m_distanceRow->setObjectName(QStringLiteral("creatorLoudness"));
    m_measurementTimer = new QTimer(this);
    m_measurementTimer->setSingleShot(true);
    m_measurementTimer->setInterval(300);
    connect(m_measurementTimer, &QTimer::timeout, this, &InstrumentCreator::startMeasurement);
    m_measurementDoneTimer = new QTimer(this);
    m_measurementDoneTimer->setInterval(100);
    connect(m_measurementDoneTimer, &QTimer::timeout, this, &InstrumentCreator::checkMeasurement);

    // --- die zweite Zeile (Stufe 14b; Skizze gebilligt, Patrik S114): was das
    // Fenster „Instruments" von einem Instrument zeigt und wonach es filtert
    auto* specs = new QHBoxLayout;
    m_art = new QComboBox(this);
    m_art->setObjectName(QStringLiteral("creatorType"));
    m_art->setToolTip(tr("Where the instrument is listed in the Instruments window"));
    for (const InstrumentArt& art : instrumentKinds())
        m_art->addItem(QLatin1String(art.title), QLatin1String(art.key));
    m_genres = new QLineEdit(this);
    m_genres->setObjectName(QStringLiteral("creatorGenres"));
    m_genres->setMinimumWidth(150);
    m_genres->setPlaceholderText(tr("Funk, Disco"));
    m_genres->setToolTip(tr("Genres, separated by commas — the Instruments window filters by them"));
    m_genres->setCompleter(new GenreSuggestion(m_genres));
    m_description = new QLineEdit(this);
    m_description->setObjectName(QStringLiteral("creatorDescription"));
    m_description->setPlaceholderText(tr("One sentence about the instrument"));
    m_description->setMaxLength(200);
    specs->addWidget(new QLabel(tr("Type"), this));
    specs->addWidget(m_art);
    // Stufe 34d (FU3 a, Z2 a): die Marke Unmeasured, solange eine Kern-Schicht ungemessen ist
    m_unmeasured = new QLabel(tr("Unmeasured"), this);
    m_unmeasured->setObjectName(QStringLiteral("creatorUnmeasured"));
    m_unmeasured->setToolTip(tr("A core of this instrument carries values that have not been measured on a recording yet"));
    m_unmeasured->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); border-radius: 3px; padding: 0 4px; }"));
    m_unmeasured->setVisible(false);
    specs->addWidget(m_unmeasured);
    specs->addWidget(new QLabel(tr("Genres"), this));
    specs->addWidget(m_genres);
    specs->addWidget(new QLabel(tr("Description"), this));
    specs->addWidget(m_description, 1);
    outer->addLayout(specs);

    // --- die Zeile Tuning (Stufe 23e; Skizze gebilligt, Patrik S132, S-U1 a): die
    // Saiten gehoeren dem Instrument (S-M1 a), nicht einer Schicht
    m_stringRow = new StringRow(this);
    connect(m_stringRow, &StringRow::changed, this,
            [this](const StringSet& strings) { change([&strings](Instrument& i) { i.strings = strings; }); });
    {
        auto* series = new QHBoxLayout;
        series->addWidget(m_stringRow, 1);
        series->addWidget(m_distanceRow, 0, Qt::AlignRight | Qt::AlignTop);  // Match level (27f)
        outer->addLayout(series);
    }
    // --- N: die Zeile Strum (Stufe 24d; Skizze gebilligt, Patrik S134, S-W8 a): die Vorgabe
    // des Instruments fuer neue Muster (S-W2 a) — dasselbe Element wie H im Instrument-Editor
    m_strumRow = new StrumRow(QStringLiteral("creatorStrum"), this);
    m_strumRow->setHint(tr("default for new patterns"));
    connect(m_strumRow, &StrumRow::changed, this,
            [this](const Strum& strum) { change([&strum](Instrument& i) { i.strings.strum = strum; }); });
    outer->addWidget(m_strumRow);
    // S303 (GR2 a, UF12 a): die Ausstattung der Tastatur — die Geraeusche der Mechanik als Haken
    m_noises = new QCheckBox(tr("Mechanical noises"), this);
    m_noises->setObjectName(QStringLiteral("creatorNoises"));
    m_noises->setToolTip(tr("Play the release of each key and the sustain pedal, recorded on a grand piano.\n"
                                "They are very quiet and heard in the loop, not when you try a key here."));
    connect(m_noises, &QCheckBox::toggled, this, [this](bool an) {
        change([an](Instrument& i) {
            if (i.keyboard) i.keyboard->noises = an ? KeyNoises::GrandPiano : KeyNoises::None;
        });
    });
    outer->addWidget(m_noises);

    auto* body = new QHBoxLayout;

    // --- links: die Schichten
    auto* left = new QVBoxLayout;
    {
        auto* row = new QLabel(tr("Layers"), this);
        QFont bold = row->font();
        bold.setBold(true);
        row->setFont(bold);
        left->addWidget(row);
    }
    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("creatorLayers"));
    m_list->setToolTip(tr("Click a layer to edit it; the check mark mutes it; click the colour dot to choose its colour"));
    // der Farbpunkt (Stufe 20d): ein Klick darauf oder ein Rechtsklick auf die Schicht oeffnet die Farbwahl
    m_list->viewport()->installEventFilter(this);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this](QPoint wo) {
        if (QListWidgetItem* entry = m_list->itemAt(wo)) showColorMenu(m_list->row(entry), m_list->viewport()->mapToGlobal(wo));
    });
    left->addWidget(m_list, 1);
    const auto button = [this](const QString& text, const char* id, const QString& help) {
        auto* k = new QPushButton(text, this);
        k->setObjectName(QLatin1String(id));
        k->setToolTip(help);
        return k;
    };
    m_new = button(tr("Add layer"), "creatorAddLayer", tr("A new layer: sine, one voice (up to %1 layers)").arg(kLayersMax));
    m_newFrom = button(tr("Add layer from instrument..."), "creatorAddLayerFrom",
                     tr("Copy the layers of another instrument into this one"));
    m_duplicate = button(tr("Duplicate"), "creatorDuplicateLayer", tr("The selected layer once more"));
    m_removeButton = button(tr("Remove"), "creatorRemoveLayer", tr("Remove the selected layer"));
    m_up = button(QStringLiteral("▲"), "creatorLayerUp", tr("Move the selected layer up"));
    m_down = button(QStringLiteral("▼"), "creatorLayerDown", tr("Move the selected layer down"));
    m_up->setFixedWidth(30);
    m_down->setFixedWidth(30);
    left->addWidget(m_new);
    left->addWidget(m_newFrom);
    {
        auto* row = new QHBoxLayout;
        row->addWidget(m_duplicate);
        row->addWidget(m_removeButton);
        row->addWidget(m_up);
        row->addWidget(m_down);
        left->addLayout(row);
    }
    body->addLayout(left, 3);

    auto* gridLayout = new QGridLayout;
    m_grid = gridLayout;
    gridLayout->setColumnStretch(1, 1);
    // Die Ueberschrift einer Gruppe ist ein Knopf: ein Klick klappt ihre Zeilen ein und aus
    // (Wunsch Patrik S116 — das Fenster ist mit jeder Stufe hoeher geworden). Zur Gruppe
    // gehoert, was im Gitter zwischen ihr und der naechsten Ueberschrift steht.
    const auto title = [&](const QString& text, const char* key) {
        auto* header = new QToolButton(this);
        header->setObjectName(QStringLiteral("creatorGroup_") + QLatin1String(key));
        header->setText(text);
        header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->setArrowType(Qt::DownArrow);
        header->setAutoRaise(true);
        header->setCursor(Qt::PointingHandCursor);
        header->setToolTip(tr("Click to fold or unfold this group"));
        QFont bold = header->font();
        bold.setBold(true);
        header->setFont(bold);
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(header, row, 0, 1, 3, Qt::AlignLeft);
        const QString name = QLatin1String(key);
        const bool zu = groupsRemembered() && QSettings().value(QLatin1String(kGroupCollapsed) + name, false).toBool();
        m_groups.push_back(Group{name, header, row, zu});
        connect(header, &QToolButton::clicked, this, [this, name] { setGroupClosed(name, !groupClosed(name)); });
        return header;
    };
    const auto ms = [](double value) { return QStringLiteral("%1 ms").arg(rounded(value)); };

    // --- die gewaehlte Schicht: was nur sie betrifft
    // Seit Stufe 16c (Skizze gebilligt, Patrik S118, S1 a) steht ueber den Reglern die Zeile
    // Signal path; das Gitter darunter zeigt nur, was zum gewaehlten Kasten gehoert.
    auto* center = new QVBoxLayout;
    m_layerHeader = new QLabel(this);
    m_layerHeader->setObjectName(QStringLiteral("creatorLayerTitle"));
    {
        QFont bold = m_layerHeader->font();
        bold.setBold(true);
        m_layerHeader->setFont(bold);
        m_layerName = new QLineEdit(this);
        m_layerName->setObjectName(QStringLiteral("creatorLayerName"));
        auto* row = new QHBoxLayout;
        row->addWidget(m_layerHeader);
        row->addSpacing(8);
        row->addWidget(new QLabel(tr("Name"), this));
        row->addWidget(m_layerName, 1);
        center->addLayout(row);
    }
    m_pathTitle = new QLabel(this);
    m_pathTitle->setObjectName(QStringLiteral("creatorPathTitle"));
    {
        QFont bold = m_pathTitle->font();
        bold.setBold(true);
        m_pathTitle->setFont(bold);
    }
    {
        // sonst findet niemand, dass sich die Kaesten anklicken und ziehen lassen — neben dem
        // Titel, nicht darunter: jede Zeile hier macht das Fenster hoeher
        auto* hint = new QLabel(tr("click a block · drag to move it"), this);
        hint->setObjectName(QStringLiteral("creatorPathHint"));
        hint->setEnabled(false);
        auto* row = new QHBoxLayout;
        row->addWidget(m_pathTitle);
        row->addStretch(1);
        row->addWidget(hint);
        center->addLayout(row);
    }
    m_path = new SignalPath(this);
    m_path->setObjectName(QStringLiteral("creatorPath"));
    center->addWidget(m_path);
    {
        auto* row = new QHBoxLayout;
        m_positionTitle = new QLabel(this);
        m_positionTitle->setObjectName(QStringLiteral("creatorBlockTitle"));
        QFont bold = m_positionTitle->font();
        bold.setBold(true);
        m_positionTitle->setFont(bold);
        m_moveEffectBlockLeft = button(QString::fromUtf8("← Move"), "creatorBlockLeft", tr("Move the selected block one place towards Source"));
        m_moveEffectBlockRight = button(QString::fromUtf8("Move →"), "creatorBlockRight", tr("Move the selected block one place towards Level"));
        m_removeEffectBlock = button(tr("Remove"), "creatorBlockRemove", QString());
        row->addWidget(m_positionTitle, 1);
        row->addWidget(m_moveEffectBlockLeft);
        row->addWidget(m_moveEffectBlockRight);
        row->addWidget(m_removeEffectBlock);
        center->addLayout(row);
    }
    connect(m_path, &SignalPath::selectedChanged, this, [this](int slot) {
        const int last = static_cast<int>(m_path->boxes().size()) - 1;
        // eine Kern-Schicht (34d): Core, Body, Level — ohne Body, wo der Kern ihn selbst rechnet (34g)
        const int center = isCoreLayer(layer()) ? (withBody(layer()) ? kPositionBody : kPositionLevel) : slot - 1;
        selectPosition(slot <= 0 ? kPositionSource : slot >= last ? kPositionLevel : center);
    });
    // die Plaetze der Zeile zaehlen Source mit: der erste Baustein steht dort auf Platz 1; eine Kern-Schicht hat keine
    connect(m_path, &SignalPath::shifted, this, [this](int from, int to) {
        if (!isCoreLayer(layer())) (void)moveEffectBlock(from - 1, to - 1);
    });
    connect(m_path, &SignalPath::addRequested, this, &InstrumentCreator::showAddMenu);
    connect(m_moveEffectBlockLeft, &QPushButton::clicked, this, [this] { (void)shiftEffectBlock(-1); });
    connect(m_moveEffectBlockRight, &QPushButton::clicked, this, [this] { (void)shiftEffectBlock(1); });
    connect(m_removeEffectBlock, &QPushButton::clicked, this, [this] { (void)removeEffectBlock(); });

    // --- Level: der feste Kasten am Ende der Zeile
    m_levelRows.from = gridLayout->rowCount();
    control(gridLayout, tr("Level"), "creatorLevel", 0, 100, [](const Layer& i) { return rounded(i.loudness * 100.0); },
           [](Layer& i, int w) { i.loudness = w / 100.0; },
           [](const Layer& i) { return QStringLiteral("%1 %").arg(rounded(i.loudness * 100.0)); });
    // Pan je Schicht (Stufe 18, Entscheid Z3 a; Skizze gebilligt S120): fuer jede Waveform
    control(gridLayout, tr("Pan"), "creatorPan", -100, 100, [](const Layer& i) { return rounded(i.pan * 100.0); },
           [](Layer& i, int w) { i.pan = w / 100.0; }, [](const Layer& i) { return panText(i.pan); })
        .slider->setToolTip(tr("Where this layer sits between left and right. Towards one side, the other side gets quieter"));
    // --- Source: der feste Kasten am Anfang — Transpose, Start offset, Oscillator, Vibrato
    m_levelRows.to = m_sourceRows.from = gridLayout->rowCount();
    control(gridLayout, tr("Transpose"), "creatorTranspose", -24, 24, [](const Layer& i) { return i.offsetSemitones; },
           [](Layer& i, int w) { i.offsetSemitones = w; },
           [](const Layer& i) {
               return QStringLiteral("%1%2 st").arg(i.offsetSemitones > 0 ? QStringLiteral("+") : QString()).arg(i.offsetSemitones);
           })
        .slider->setToolTip(tr("The layer sounds this many semitones above or below the note"));
    control(gridLayout, tr("Start offset"), "creatorStartOffset", 0, 200, [](const Layer& i) { return rounded(i.onsetMs / 5.0); },
           [](Layer& i, int w) { i.onsetMs = w * 5.0; }, [ms](const Layer& i) { return ms(i.onsetMs); })
        .slider->setToolTip(tr("The layer starts this long after the note begins (not an echo)"));
    // In a legato (Stufe 25c-4; Skizze gebilligt, Patrik S137, S-L13 a): nur mit Tuning zu sehen
    {
        const int row = gridLayout->rowCount();
        auto* name = new QLabel(tr("In a legato"), this);
        m_legatoSelection = new QComboBox(this);
        m_legatoSelection->setObjectName(QStringLiteral("creatorInALegato"));
        m_legatoSelection->addItem(tr("Own note"), false);
        m_legatoSelection->addItem(tr("Follow string"), true);
        m_legatoSelection->setToolTip(tr("What this layer does when notes are joined on a string — hammer-on, pull-off, slide —\n"
                                    "and when a note is bent.\n"
                                    "Own note: every joined note plays this layer anew; a bend leaves it as it is.\n"
                                    "Follow string: the layer goes with the string as one tone — it jumps, glides and bends."));
        m_legatoHint = new QLabel(this);
        m_legatoHint->setObjectName(QStringLiteral("creatorInALegatoHint"));
        m_legatoHint->setEnabled(false);
        m_legatoHint->setWordWrap(true);
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_legatoSelection, row, 1, 1, 2);
        gridLayout->addWidget(m_legatoHint, row + 1, 1, 1, 2);
        m_legatoRows = {name, m_legatoSelection, m_legatoHint};
        connect(m_legatoSelection, &QComboBox::activated, this, [this](int slot) {
            if (slot < 0 || isStringLayer(layer())) return;
            const bool follows = m_legatoSelection->itemData(slot).toBool();
            changeLayer([follows](Layer& s) { s.followsString = follows; });
        });
    }

    // --- Oscillator
    title(tr("Oscillator"), "oscillator");
    m_waveform = new QComboBox(this);
    m_waveform->setObjectName(QStringLiteral("creatorWaveform"));
    m_waveform->addItem(tr("Sine"), static_cast<int>(Oscillation::Sinus));
    m_waveform->addItem(tr("Triangle"), static_cast<int>(Oscillation::Triangle));
    m_waveform->addItem(tr("Saw"), static_cast<int>(Oscillation::Sawtooth));
    m_waveform->addItem(tr("Square"), static_cast<int>(Oscillation::Square));
    m_waveform->addItem(tr("Noise"), static_cast<int>(Oscillation::WhiteNoise));  // Stufe 11d
    m_waveform->addItem(tr("Plucked string"), static_cast<int>(Oscillation::String));
    m_waveform->addItem(tr("Sample"), static_cast<int>(Oscillation::Sample));
    m_waveform->addItem(tr("Shape"), static_cast<int>(Oscillation::Form));  // Stufe 19e
    {
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(new QLabel(tr("Waveform"), this), row, 0);
        gridLayout->addWidget(m_waveform, row, 1, 1, 2);
    }
    // --- Model, nur Plucked string (Stufe 23e; Skizze gebilligt, Patrik S132, S-U1 a)
    m_stringModel = new QComboBox(this);
    m_stringModel->setObjectName(QStringLiteral("creatorStringModel"));
    m_stringModel->addItem(tr("Classic"), static_cast<int>(StringModel::Classic));
    m_stringModel->addItem(tr("Extended KS"), static_cast<int>(StringModel::ExtendedKs));
    m_stringModel->addItem(tr("Waveguide"), static_cast<int>(StringModel::Waveguide));
    m_stringModel->setToolTip(tr("How the string is computed.\n"
                                  "Classic: the plucked string as before, with Damping.\n"
                                  "Extended KS: pluck position, ring time, stiffness, body.\n"
                                  "Waveguide: the same, and pickups along the string."));
    {
        const int row = gridLayout->rowCount();
        auto* name = new QLabel(tr("Model"), this);
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_stringModel, row, 1, 1, 2);
        m_modelRow = {name, m_stringModel};
    }
    connect(m_stringModel, &QComboBox::activated, this, [this](int index) {
        const auto model = static_cast<StringModel>(m_stringModel->itemData(index).toInt());
        changeLayer([model](Layer& s) { s.stringModel = model; });
    });
    connect(m_waveform, &QComboBox::activated, this, [this](int index) {
        const auto waveform = static_cast<Oscillation>(m_waveform->itemData(index).toInt());
        changeLayer([waveform](Layer& s) {
            // zum ersten Mal eine Aufnahme: sie klingt, wie sie ist — voll gehalten
            if (waveform == Oscillation::Sample && s.oscillation != Oscillation::Sample && s.sample.isEmpty()) s.hold = 1.0;
            // zum ersten Mal eine Form: eine mitgelieferte, damit gleich etwas klingt
            if (waveform == Oscillation::Form && s.form.isEmpty()) s.form = QStringLiteral("heart");
            s.oscillation = waveform;
        });
    });

    // --- nur Shape (Stufe 19e; Skizze gebilligt, Patrik S120)
    {
        auto* name = new QLabel(tr("Shape"), this);
        m_formName = new QLabel(this);
        m_formName->setObjectName(QStringLiteral("creatorShapeName"));
        m_formName->setEnabled(false);  // grau: eine Auskunft
        m_shapeSelection = new QPushButton(tr("Browse..."), this);
        m_shapeSelection->setObjectName(QStringLiteral("creatorShapeBrowse"));
        m_shapeSelection->setToolTip(tr("Choose the shape: a built-in one, one of your own, or a shape file"));
        // Edit... (Stufe 20a): die Form im Fenster Edit shape
        m_shapeEdit = new QPushButton(tr("Edit..."), this);
        m_shapeEdit->setObjectName(QStringLiteral("creatorShapeEdit"));
        auto* shapeButtons = new QWidget(this);
        auto* shapeRow = new QHBoxLayout(shapeButtons);
        shapeRow->setContentsMargins(0, 0, 0, 0);
        shapeRow->addWidget(m_shapeSelection);
        shapeRow->addWidget(m_shapeEdit);
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_formName, row, 1);
        gridLayout->addWidget(shapeButtons, row, 2);
        auto* contour = new QLabel(tr("Contour"), this);
        m_shapeContour = new QComboBox(this);
        m_shapeContour->setObjectName(QStringLiteral("creatorShapeContour"));
        m_shapeContour->setToolTip(tr("What this layer plays: one contour of the shape, or all ticked contours one after "
                                    "the other in one round of the pen"));
        const int second = gridLayout->rowCount();
        gridLayout->addWidget(contour, second, 0);
        gridLayout->addWidget(m_shapeContour, second, 1, 1, 2);
        m_shapeRows = {name, m_formName, shapeButtons, m_shapeSelection, m_shapeEdit, contour, m_shapeContour};
        connect(m_shapeSelection, &QPushButton::clicked, this, &InstrumentCreator::showShapeSelection);
        connect(m_shapeEdit, &QPushButton::clicked, this, [this] { (void)openShapeEditing(true); });
        connect(m_shapeContour, &QComboBox::activated, this, [this](int index) {
            const int id = m_shapeContour->itemData(index).toInt();
            changeLayer([id](Layer& s) { s.shapeContour = id; });
        });
    }
    // Harmonics: der Regler laeuft in gleichen Verhaeltnissen (40 Schritte je Verdopplung) — unten,
    // wo sich der Klang am staerksten aendert, stellt er fein
    control(gridLayout, tr("Harmonics"), "creatorShapeHarmonics", 0, 360,
           [](const Layer& i) { return rounded(40.0 * std::log2(std::clamp(i.harmonics, 1.0, kShapeHarmonicsMax))); },
           [](Layer& i, int w) { i.harmonics = std::clamp(std::exp2(w / 40.0), 1.0, kShapeHarmonicsMax); },
           [](const Layer& i) { return i.harmonics < 10.0 ? QString::number(i.harmonics, 'f', 1) : QString::number(rounded(i.harmonics)); })
        .slider->setToolTip(tr("How many partials draw the shape: 1 is an ellipse and sounds like a sine, more follow "
                                 "the drawing more closely and sound brighter. High notes get fewer by themselves"));
    m_shapeOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Harmonics envelope"), "creatorShapeHarmonicsEnvelope", -static_cast<int>(kShapeEnvelopeMax),
           static_cast<int>(kShapeEnvelopeMax), [](const Layer& i) { return rounded(i.harmonicsEnvelope); },
           [](Layer& i, int w) { i.harmonicsEnvelope = w; },
           [](const Layer& i) {
               const int w = rounded(i.harmonicsEnvelope);
               return w == 0 ? tr("off") : QStringLiteral("%1%2").arg(w > 0 ? QStringLiteral("+ ") : QString::fromUtf8("− ")).arg(std::abs(w));
           })
        .slider->setToolTip(tr("The envelope of the layer adds this many partials on top of Harmonics (or takes them "
                                 "away): to the right a note starts bright and gets rounder, to the left it starts round"));
    m_shapeOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Angle"), "creatorShapeAngle", 0, 360, [](const Layer& i) { return rounded(i.angleDegrees); },
           [](Layer& i, int w) { i.angleDegrees = w; },
           [](const Layer& i) { return QString::fromUtf8("%1°").arg(rounded(i.angleDegrees)); })
        .slider->setToolTip(tr("Turns the shape before the tone is taken from it: 0° is the sideways movement of the "
                                 "pen, 90° its up-and-down movement. Changes the sound; with Stereo XY it turns the picture"));
    m_shapeOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Start"), "creatorShapeStart", 0, 100, [](const Layer& i) { return rounded(i.shapeStartPercent); },
           [](Layer& i, int w) { i.shapeStartPercent = w; },
           [](const Layer& i) { return QStringLiteral("%1 %").arg(rounded(i.shapeStartPercent)); })
        .slider->setToolTip(tr("Where on the round of the pen every note begins. On its own you hardly hear it — it "
                                 "matters behind a Drive, next to a second layer with the same shape, and in a scope"));
    m_shapeOnly.push_back(m_controls.size() - 1);
    {
        m_formStereo = new QCheckBox(tr("Stereo XY"), this);
        m_formStereo->setObjectName(QStringLiteral("creatorShapeStereoXY"));
        m_formStereo->setToolTip(tr("Left plays the sideways movement of the pen, right its up-and-down movement — an "
                                    "XY scope then draws the shape"));
        m_shapeBackward = new QCheckBox(tr("Reverse"), this);
        m_shapeBackward->setObjectName(QStringLiteral("creatorShapeReverse"));
        m_shapeBackward->setToolTip(tr("The pen runs the other way round. On its own you hardly hear it — it matters "
                                         "behind a Drive, next to a second layer with the same shape, and in a scope"));
        auto* checkBox = new QWidget(this);
        auto* series = new QHBoxLayout(checkBox);
        series->setContentsMargins(0, 0, 0, 0);
        series->addWidget(m_formStereo);
        series->addWidget(m_shapeBackward);
        series->addStretch(1);
        gridLayout->addWidget(checkBox, gridLayout->rowCount(), 1, 1, 2);
        m_shapeRows.push_back(checkBox);
        m_shapeRows.push_back(m_formStereo);
        m_shapeRows.push_back(m_shapeBackward);
        connect(m_formStereo, &QCheckBox::toggled, this, [this](bool an) { changeLayer([an](Layer& s) { s.stereoXY = an; }); });
        connect(m_shapeBackward, &QCheckBox::toggled, this,
                [this](bool an) { changeLayer([an](Layer& s) { s.backward = an; }); });
    }

    // --- nur Sample (Stufe 11a; Skizze gebilligt, Patrik S115)
    {
        auto* name = new QLabel(tr("File"), this);
        m_sampleName = new QLabel(this);
        m_sampleName->setObjectName(QStringLiteral("creatorSampleFile"));
        m_sampleName->setEnabled(false);  // grau: eine Auskunft
        m_sampleSelection = new QPushButton(tr("File..."), this);
        m_sampleSelection->setObjectName(QStringLiteral("creatorSampleBrowse"));
        m_sampleSelection->setToolTip(tr("Choose the recording: one of your samples, or a sound file"));
        // Record... (Stufe 11b): eine Aufnahme statt einer Datei
        m_sampleRecording = new QPushButton(tr("Record..."), this);
        m_sampleRecording->setObjectName(QStringLiteral("creatorSampleRecord"));
        m_sampleRecording->setToolTip(tr("Record a sample, trim it and use it for this layer"));
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_sampleName, row, 1, 1, 2);
        auto* buttons = new QWidget(this);
        auto* series = new QHBoxLayout(buttons);
        series->setContentsMargins(0, 0, 0, 0);
        series->addWidget(m_sampleSelection);
        series->addWidget(m_sampleRecording);
        // Edit... (Stufe 17b; Entscheide M1 a und M4 a, Patrik S119): was die Schicht spielt, zuschneiden
        m_sampleEdit = new QPushButton(tr("Edit..."), this);
        m_sampleEdit->setObjectName(QStringLiteral("creatorSampleEdit"));
        m_sampleEdit->setToolTip(tr("Trim the sample this layer plays and save it"));
        series->addWidget(m_sampleEdit);
        series->addStretch(1);
        gridLayout->addWidget(buttons, gridLayout->rowCount(), 1, 1, 2);
        // auch die Knoepfe selbst: wer nach ihnen fragt, soll sehen, dass sie weg sind
        m_sampleRows = {name, m_sampleName, buttons, m_sampleSelection, m_sampleRecording, m_sampleEdit};
        connect(m_sampleSelection, &QPushButton::clicked, this, &InstrumentCreator::showSampleSelection);
        connect(m_sampleRecording, &QPushButton::clicked, this, [this] { (void)openRecording(true); });
        connect(m_sampleEdit, &QPushButton::clicked, this, [this] {
            if (openEditing(true)) return;
            // der Knopf ist nur an, wenn es ein Sample gibt: dann ist es zu lang
            if (const QString reason = editObstacle(); !reason.isEmpty()) QMessageBox::information(this, tr("Edit sample"), reason);
        });

        auto* rootNote = new QLabel(tr("Root note"), this);
        m_rootNote = new QComboBox(this);
        m_rootNote->setObjectName(QStringLiteral("creatorRootNote"));
        m_rootNote->setToolTip(tr("The note the recording plays — at this note it sounds as recorded"));
        m_rootNote->setMaxVisibleItems(24);
        for (int totalHeight = 0; totalHeight <= 127; ++totalHeight) m_rootNote->addItem(toneName(totalHeight), totalHeight);
        const int second = gridLayout->rowCount();
        gridLayout->addWidget(rootNote, second, 0);
        gridLayout->addWidget(m_rootNote, second, 1);
        m_sampleRows.push_back(rootNote);
        m_sampleRows.push_back(m_rootNote);
        // Detect (Schritt 3): messen, vorschlagen — uebernommen wird erst mit Apply
        m_detect = new QPushButton(tr("Detect"), this);
        m_detect->setObjectName(QStringLiteral("creatorDetect"));
        m_detect->setToolTip(tr("Measure the pitch of the recording, from Sample start on, and suggest Root note and Fine tune"));
        gridLayout->addWidget(m_detect, second, 2);
        m_sampleRows.push_back(m_detect);
        m_detectText = new QLabel(this);
        m_detectText->setObjectName(QStringLiteral("creatorDetected"));
        m_detectText->setEnabled(false);  // grau: eine Auskunft
        m_detectApply = new QPushButton(tr("Apply"), this);
        m_detectApply->setObjectName(QStringLiteral("creatorDetectApply"));
        m_detectApply->setToolTip(tr("Set Root note and Fine tune to the measured pitch"));
        const int third = gridLayout->rowCount();
        gridLayout->addWidget(m_detectText, third, 1);
        gridLayout->addWidget(m_detectApply, third, 2);
        connect(m_detect, &QPushButton::clicked, this, [this] { (void)measure(); });
        connect(m_detectApply, &QPushButton::clicked, this, [this] { (void)applyMeasured(); });
        connect(m_rootNote, &QComboBox::activated, this, [this](int index) {
            const int totalHeight = m_rootNote->itemData(index).toInt();
            changeLayer([totalHeight](Layer& s) { s.rootNote = totalHeight; });
        });
    }
    control(gridLayout, tr("Fine tune"), "creatorFineTune", -100, 100, [](const Layer& i) { return rounded(i.fineCent); },
           [](Layer& i, int w) { i.fineCent = w; },
           [](const Layer& i) {
               return QStringLiteral("%1%2 ct").arg(i.fineCent > 0.0 ? QStringLiteral("+") : QString()).arg(rounded(i.fineCent));
           })
        .slider->setToolTip(tr("How far the recording lies above (+) or below the root note"));
    m_sampleOnly.push_back(m_controls.size() - 1);
    // die drei Stellen in der Aufnahme: ihr Bereich ist die Laenge der Aufnahme (`zeigeAlles`)
    control(gridLayout, tr("Sample start"), "creatorSampleStart", 0, 1, [](const Layer& i) { return rounded(i.sampleStartMs); },
           [](Layer& i, int w) { i.sampleStartMs = w; }, [ms](const Layer& i) { return ms(i.sampleStartMs); })
        .slider->setToolTip(tr("A note starts this far into the recording — the red marker in the picture"));
    m_controlStart = m_controls.size() - 1;
    m_sampleOnly.push_back(m_controlStart);
    {
        auto* name = new QLabel(tr("Sustain loop"), this);
        m_loopCheckBox = new QCheckBox(tr("repeat a part while the note is held"), this);
        m_loopCheckBox->setObjectName(QStringLiteral("creatorSustainLoop"));
        m_loopCheckBox->setToolTip(tr("A recording gets shorter at higher notes. With a sustain loop the part between "
                                  "Loop from and Loop to repeats as long as the note lasts — the blue range in the picture"));
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_loopCheckBox, row, 1, 1, 2);
        m_sampleRows.push_back(name);
        m_sampleRows.push_back(m_loopCheckBox);
        connect(m_loopCheckBox, &QCheckBox::toggled, this, &InstrumentCreator::setLoop);
    }
    const auto seconds = [](double valueMs) { return QStringLiteral("%1 s").arg(valueMs / 1000.0, 0, 'f', 2); };
    control(gridLayout, tr("Loop from"), "creatorLoopFrom", 0, 1, [](const Layer& i) { return rounded(i.loopFromMs); },
           [](Layer& i, int w) { i.loopFromMs = std::min<double>(w, std::max(0.0, i.loopToMs - 1.0)); },
           [seconds](const Layer& i) { return seconds(i.loopFromMs); });
    m_controlFrom = m_controls.size() - 1;
    m_sampleOnly.push_back(m_controlFrom);
    control(gridLayout, tr("Loop to"), "creatorLoopTo", 0, 1, [](const Layer& i) { return rounded(i.loopToMs); },
           [](Layer& i, int w) { i.loopToMs = std::max<double>(w, i.loopFromMs + 1.0); },
           [seconds](const Layer& i) { return seconds(i.loopToMs); });
    m_controlTo = m_controls.size() - 1;
    m_sampleOnly.push_back(m_controlTo);

    control(gridLayout, tr("Voices"), "creatorVoices", 1, 3, [](const Layer& i) { return i.voices; },
           [](Layer& i, int w) { i.voices = w; }, [](const Layer& i) { return QString::number(i.voices); });
    m_notString.push_back(m_controls.size() - 1);
    m_notSample.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Detune"), "creatorDetune", 0, 50, [](const Layer& i) { return rounded(i.detuneCent); },
           [](Layer& i, int w) { i.detuneCent = w; },
           [](const Layer& i) { return QStringLiteral("%1 ct").arg(rounded(i.detuneCent)); });
    m_notString.push_back(m_controls.size() - 1);
    m_notSample.push_back(m_controls.size() - 1);
    // --- Pitch sweep (Stufe 11d; Skizze gebilligt, Entscheide N1 und N2, Patrik S116): jede Note
    //     beginnt neben ihrer Tonhoehe und kommt auf sie — darueber faellt sie, darunter steigt sie
    control(gridLayout, tr("Pitch sweep"), "creatorPitchSweep", static_cast<int>(kPitchStartMin), static_cast<int>(kPitchStartMax),
           [](const Layer& i) { return rounded(i.pitchStartHt); }, [](Layer& i, int w) { i.pitchStartHt = w; },
           [](const Layer& i) {
               // ein Pfeil sagt die Richtung — die Worte dazu waren fuer die Spalte zu breit
               const int st = rounded(i.pitchStartHt);
               return st > 0   ? QString::fromUtf8("↓ %1 st").arg(st)
                      : st < 0 ? QString::fromUtf8("↑ %1 st").arg(-st)
                               : tr("off");
           })
        .slider->setToolTip(tr("Every note starts this many semitones away from its pitch and glides onto it: to the "
                                 "right it starts above and falls (↓ — a kick, a tom), to the left it starts below and "
                                 "rises (↑)"));
    m_pitchSweepOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Sweep time"), "creatorSweepTime", 0, 100, [](const Layer& i) { return rounded(i.pitchTimeMs / 5.0); },
           [](Layer& i, int w) { i.pitchTimeMs = w * 5.0; }, [ms](const Layer& i) { return ms(i.pitchTimeMs); })
        .slider->setToolTip(tr("After this time the note has reached its pitch"));
    m_controlSweepTime = m_controls.size() - 1;
    m_pitchSweepOnly.push_back(m_controlSweepTime);
    for (int k = 0; k < kOvertoneControls; ++k)
    {
        const auto slot = static_cast<std::size_t>(k);
        const auto share = [slot](const Layer& i) { return slot < i.overtones.size() ? i.overtones[slot] : 0.0; };
        const QByteArray id = QByteArrayLiteral("creatorHarmonic") + QByteArray::number(k + 2);
        control(gridLayout, tr("Harmonic %1").arg(k + 2), id.constData(), 0, 100,
               [share](const Layer& i) { return rounded(share(i) * 100.0); },
               [slot](Layer& i, int w) {
                   if (i.overtones.size() <= slot) i.overtones.resize(slot + 1, 0.0);
                   i.overtones[slot] = w / 100.0;
               },
               [share](const Layer& i) { return QStringLiteral("%1 %").arg(rounded(share(i) * 100.0)); });
        m_sineOnly.push_back(m_controls.size() - 1);
    }
    control(gridLayout, tr("Damping"), "creatorDamping", 0, 100,
           [](const Layer& i) {
               return rounded((i.stringDamping - kDampingFrom) / (kDampingTo - kDampingFrom) * 100.0);
           },
           [](Layer& i, int w) { i.stringDamping = kDampingFrom + (kDampingTo - kDampingFrom) * w / 100.0; },
           [](const Layer& i) { return QString::number(i.stringDamping, 'f', 4); });
    m_damping = m_controls.size() - 1;

    // --- String: die Regler nach der Physik, bei Extended KS und Waveguide (Stufe 23e; S-K3 a,
    // Skizze gebilligt, Patrik S132)
    m_stringTitle = title(tr("String"), "string");
    // zuerst das Saitenbild: Sattel, Steg, die Marken pluck und (bei Waveguide) neck, bridge
    m_stringImage = new StringImage(this);
    gridLayout->addWidget(m_stringImage, gridLayout->rowCount(), 0, 1, 3);
    connect(m_stringImage, &StringImage::strokeDragged, this,
            [this](double share) { changeLayer([share](Layer& s) { s.pluckPosition = share; }); });
    connect(m_stringImage, &StringImage::pickupDragged, this, [this](int slot, double mm) {
        changeLayer([slot, mm](Layer& s) { (slot == 0 ? s.pickupNeck : s.pickupBridge).mmFromBridge = mm; });
    });
    const auto percent = [](double value) { return QStringLiteral("%1 %").arg(rounded(value * 100.0)); };
    control(gridLayout, tr("Pluck position"), "creatorPluckPosition", rounded(kPluckPositionMin * 100.0), rounded(kPluckPositionMax * 100.0),
           [](const Layer& i) { return rounded(i.pluckPosition * 100.0); }, [](Layer& i, int w) { i.pluckPosition = w / 100.0; },
           [percent](const Layer& i) { return percent(i.pluckPosition); })
        .slider->setToolTip(tr("Where the string is plucked, from the bridge. At 1/n the n-th harmonic is missing"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Pluck"), "creatorPluck", 0, 100, [](const Layer& i) { return rounded(i.pluckHardness * 100.0); },
           [](Layer& i, int w) { i.pluckHardness = w / 100.0; }, [percent](const Layer& i) { return percent(i.pluckHardness); })
        .slider->setToolTip(tr("How the string is plucked: soft like a finger (0 %) or hard like a pick (100 %)"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    // Ring time logarithmisch: 0,1 s bis 30 s ueber 1000 Schritte
    const double ringSpan = std::log(kRingSecondsMax / kRingSecondsMin);
    control(gridLayout, tr("Ring time"), "creatorRingTime", 0, 1000,
           [ringSpan](const Layer& i) { return rounded(1000.0 * std::log(i.ringSeconds / kRingSecondsMin) / ringSpan); },
           [ringSpan](Layer& i, int w) { i.ringSeconds = kRingSecondsMin * std::exp(ringSpan * w / 1000.0); },
           [](const Layer& i) {
               return QStringLiteral("%1 s").arg(i.ringSeconds, 0, 'f', i.ringSeconds < 1.0 ? 2 : 1);
           })
        .slider->setToolTip(tr("How long until the fundamental has faded by 60 dB — the same for every note"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("High damping"), "creatorHighDamping", 0, 100, [](const Layer& i) { return rounded(i.highDamping * 100.0); },
           [](Layer& i, int w) { i.highDamping = w / 100.0; }, [percent](const Layer& i) { return percent(i.highDamping); })
        .slider->setToolTip(tr("How much faster the high harmonics fade than the fundamental"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Stiffness"), "creatorStiffness", 0, 100, [](const Layer& i) { return rounded(i.stiffness * 100.0); },
           [](Layer& i, int w) { i.stiffness = w / 100.0; }, [percent](const Layer& i) { return percent(i.stiffness); })
        .slider->setToolTip(tr("How stiff the string is: the harmonics lie a little higher than whole multiples, like a piano"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("String variation"), "creatorStringVariation", 0, 100,
           [](const Layer& i) { return rounded(i.stringVariation * 100.0); }, [](Layer& i, int w) { i.stringVariation = w / 100.0; },
           [percent](const Layer& i) { return percent(i.stringVariation); })
        .slider->setToolTip(tr("How much the strings of the instrument differ: a lower string is thicker — darker and stiffer.\n"
                                 "Works only when the instrument has a Tuning"));
    m_physicsOnly.push_back(m_controls.size() - 1);

    // --- Body: der Korpus hinter dem Steg (S-K8 a, S-K10 a)
    m_bodyTitle = title(tr("Body"), "body");
    m_body = new QComboBox(this);
    m_body->setObjectName(QStringLiteral("creatorBody"));
    m_body->addItem(tr("None"), static_cast<int>(BodyKind::None));
    m_body->addItem(tr("Acoustic guitar (Parlor)"), static_cast<int>(BodyKind::Parlor));
    m_body->addItem(tr("Classical guitar"), static_cast<int>(BodyKind::Classical));
    m_body->setToolTip(tr("The body behind the bridge: top, back and air resonate with the string.\n"
                            "It works on the sound taken at the bridge — a pickup takes the string itself"));
    {
        const int row = gridLayout->rowCount();
        auto* name = new QLabel(tr("Body"), this);
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(m_body, row, 1, 1, 2);
        m_bodyRow = {name, m_body};
    }
    connect(m_body, &QComboBox::activated, this, [this](int index) {
        const auto body = static_cast<BodyKind>(m_body->itemData(index).toInt());
        changeLayer([body](Layer& s) { s.body = body; });
    });
    control(gridLayout, tr("Body amount"), "creatorBodyAmount", 0, 100, [](const Layer& i) { return rounded(i.bodyAmount * 100.0); },
           [](Layer& i, int w) { i.bodyAmount = w / 100.0; }, [percent](const Layer& i) { return percent(i.bodyAmount); })
        .slider->setToolTip(tr("How much of the sound comes through the body; the rest is the string alone"));
    m_physicsOnly.push_back(m_controls.size() - 1);
    m_controlBodyAmount = m_controls.size() - 1;

    // --- Pickups, nur bei Waveguide (Stufe 23e; Nachtrag S-U3 a, Skizze gebilligt, Patrik S132)
    m_pickupTitle = title(tr("Pickups"), "pickups");
    {
        const int row = gridLayout->rowCount();
        auto* name = new QLabel(tr("Pickup select"), this);
        auto* series = new QWidget(this);
        auto* placement = new QHBoxLayout(series);
        placement->setContentsMargins(0, 0, 0, 0);
        m_pickupSelection = new QButtonGroup(this);
        m_pickupSelection->setExclusive(true);
        const std::array<std::pair<PickupSelection, const char*>, 3> choices = {
            {{PickupSelection::Neck, "Neck"}, {PickupSelection::Both, "Both"}, {PickupSelection::Bridge, "Bridge"}}};
        for (const auto& [choice, text] : choices)
        {
            auto* k = new QPushButton(tr(text), series);
            k->setObjectName(QStringLiteral("creatorPickup") + QLatin1String(text));
            k->setCheckable(true);
            placement->addWidget(k);
            m_pickupSelection->addButton(k, static_cast<int>(choice));
        }
        placement->addStretch(1);
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(series, row, 1, 1, 2);
        m_pickupRows.push_back(name);
        m_pickupRows.push_back(series);
        connect(m_pickupSelection, &QButtonGroup::idClicked, this, [this](int id) {
            changeLayer([id](Layer& s) { s.pickupSelection = static_cast<PickupSelection>(id); });
        });
    }
    // je Platz: Type und Position (mm vom Steg; bei Piezo und None grau)
    for (int slot = 0; slot < 2; ++slot)
    {
        const int row = gridLayout->rowCount();
        const QString word = slot == 0 ? QStringLiteral("Neck") : QStringLiteral("Bridge");
        auto* name = new QLabel(slot == 0 ? tr("Neck") : tr("Bridge"), this);
        auto* series = new QWidget(this);
        auto* placement = new QHBoxLayout(series);
        placement->setContentsMargins(0, 0, 0, 0);
        auto* art = new QComboBox(series);
        art->setObjectName(QStringLiteral("creator%1Type").arg(word));
        art->addItem(tr("None (acoustic)"), static_cast<int>(PickupKind::None));
        art->addItem(tr("Single coil"), static_cast<int>(PickupKind::SingleCoil));
        art->addItem(tr("Humbucker"), static_cast<int>(PickupKind::Humbucker));
        art->addItem(tr("Piezo"), static_cast<int>(PickupKind::Piezo));
        art->setToolTip(tr("Single coil and humbucker sense the string where they sit; a piezo sits under the bridge"));
        auto* place = new QDoubleSpinBox(series);
        place->setObjectName(QStringLiteral("creator%1Position").arg(word));
        place->setDecimals(0);
        place->setSuffix(tr(" mm"));
        place->setRange(0.0, kScaleLengthMaxMm);
        place->setToolTip(tr("Position: how far from the bridge — or drag its mark in the string picture"));
        placement->addWidget(art);
        placement->addWidget(new QLabel(tr("Position"), series));
        placement->addWidget(place);
        placement->addStretch(1);
        gridLayout->addWidget(name, row, 0);
        gridLayout->addWidget(series, row, 1, 1, 2);
        m_pickupRows.push_back(name);
        m_pickupRows.push_back(series);
        m_pickupKind[static_cast<std::size_t>(slot)] = art;
        m_pickupPlacement[static_cast<std::size_t>(slot)] = place;
        connect(art, &QComboBox::activated, this, [this, art, slot](int index) {
            const auto fresh = static_cast<PickupKind>(art->itemData(index).toInt());
            changeLayer([slot, fresh](Layer& s) { (slot == 0 ? s.pickupNeck : s.pickupBridge).art = fresh; });
        });
        connect(place, &QDoubleSpinBox::valueChanged, this, [this, slot](double mm) {
            changeLayer([slot, mm](Layer& s) { (slot == 0 ? s.pickupNeck : s.pickupBridge).mmFromBridge = mm; });
        });
    }
    control(gridLayout, tr("Cable"), "creatorCable", rounded(kCableMinPf), rounded(kCableMaxPf),
           [](const Layer& i) { return rounded(i.cablePf); }, [](Layer& i, int w) { i.cablePf = w; },
           [](const Layer& i) { return QStringLiteral("%1 pF").arg(rounded(i.cablePf)); })
        .slider->setToolTip(tr("The capacitance of cable and amp input: more makes the pickup resonance lower and darker"));
    m_waveguideOnly.push_back(m_controls.size() - 1);
    {
        // daneben die Resonanz, die daraus mit der Bauart folgt
        m_resonanceText = new QLabel(this);
        m_resonanceText->setObjectName(QStringLiteral("creatorPickupResonance"));
        m_resonanceText->setEnabled(false);
        gridLayout->addWidget(m_resonanceText, gridLayout->rowCount(), 1, 1, 2);
        m_pickupRows.push_back(m_resonanceText);
    }

    // --- O: Playing (Stufe 24d; Skizze gebilligt, Patrik S134, S-W8 a): je Spielweise ein
    // Regler, jeder verstellt genau eine Groesse (S-W6 a); daneben in Klartext, was er bewirkt
    m_playTitle = title(tr("Playing"), "playing");
    control(gridLayout, tr("Up level"), "creatorUpLevel", 0, 100, [](const Layer& i) { return rounded(i.upstrokeLevel * 100.0); },
           [](Layer& i, int w) { i.upstrokeLevel = w / 100.0; },
           [percent](const Layer& i) { return tr("%1 · starts from the other side").arg(percent(i.upstrokeLevel)); })
        .slider->setToolTip(tr("Up stroke: how loud the hand strikes upwards compared with downwards.\n"
                                 "The stroke comes from the other side of the string"));
    m_playOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Mute"), "creatorMute", 0, 100, [](const Layer& i) { return rounded(i.handDamping * 100.0); },
           [](Layer& i, int w) { i.handDamping = w / 100.0; },
           [this, percent](const Layer& i) {
               // die Klingdauer bei 220 Hz auf der leeren Saite: der Daempfer 40 mm vor dem Steg, rho = Mute²
               const double m = std::clamp(i.handDamping, 0.0, 1.0);
               const double scaleLength = scaleLengthOf(m_instrument.strings);
               const double sinus = std::sin(3.14159265358979323846 * 40.0 / scaleLength);
               const double isPlaying = 6.91 / (6.91 / i.ringSeconds + 2.0 * 220.0 * m * m * sinus * sinus);
               return tr("%1 · rings %2 s at 220 Hz").arg(percent(i.handDamping)).arg(isPlaying, 0, 'f', isPlaying < 1.0 ? 2 : 1);
           })
        .slider->setToolTip(tr("Palm mute: how firmly the side of the hand rests on the strings, about 40 mm\n"
                                 "from the bridge. The high harmonics go first, the attack stays"));
    m_playOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Tap level"), "creatorTapLevel", 0, 100, [](const Layer& i) { return rounded(i.tappingLevel * 100.0); },
           [](Layer& i, int w) { i.tappingLevel = w / 100.0; },
           [percent](const Layer& i) { return tr("%1 · at the fret, at 220 Hz").arg(percent(i.tappingLevel)); })
        .slider->setToolTip(tr("Tapping: how loud a note is that a finger hammers onto the fret — soft, without a pick.\n"
                                 "The level holds at 220 Hz; a lower tapped note is louder, a higher one softer, as with a\n"
                                 "real finger — up to one and a half times as loud"));
    m_playOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Touch"), "creatorTouch", 0, 100, [](const Layer& i) { return rounded(i.nodePressure * 100.0); },
           [](Layer& i, int w) { i.nodePressure = w / 100.0; },
           [percent](const Layer& i) { return tr("%1 · finger on the node").arg(percent(i.nodePressure)); })
        .slider->setToolTip(tr("Harmonic: how firmly the finger touches the string at the node. Harmonics without\n"
                                 "a node there fade; how loud the harmonic is follows from the string"));
    m_playOnly.push_back(m_controls.size() - 1);
    // Stufe 25c (S-L10 a, S-L11 a): was zwei Noten auf einer Saite verbindet
    control(gridLayout, tr("Slide time"), "creatorSlideTime", static_cast<int>(kGlideMsMin), static_cast<int>(kGlideMsMax),
           [](const Layer& i) { return rounded(i.glideMsPerSemitone); }, [](Layer& i, int w) { i.glideMsPerSemitone = w; },
           [](const Layer& i) { return tr("%1 ms per semitone").arg(rounded(i.glideMsPerSemitone)); })
        .slider->setToolTip(tr("Slide: how long the finger takes per semitone. The slide ends on the step of the target\n"
                                 "note, so it starts this much earlier"));
    m_playOnly.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Legato level"), "creatorLegatoLevel", 0, 100, [](const Layer& i) { return rounded(i.legatoLevel * 100.0); },
           [](Layer& i, int w) { i.legatoLevel = w / 100.0; },
           [percent](const Layer& i) { return tr("%1 · hammer-on, pull-off").arg(percent(i.legatoLevel)); })
        .slider->setToolTip(tr("Hammer-on and pull-off: how firmly the finger hits the fret, or plucks as it leaves.\n"
                                 "The string keeps ringing — this only adds the new onset"));
    m_playOnly.push_back(m_controls.size() - 1);
    {
        auto* hint = new QLabel(tr("Let ring needs no setting · Classic has no Playing"), this);
        hint->setObjectName(QStringLiteral("creatorPlayingHint"));
        hint->setEnabled(false);
        gridLayout->addWidget(hint, gridLayout->rowCount(), 1, 1, 2);
        m_playHints.push_back(hint);
    }

    // --- Vibrato: gehoert zu Source und steht deshalb vor den Bausteinen
    m_vibratoTitle = title(tr("Vibrato"), "vibrato");
    control(gridLayout, tr("Rate"), "creatorVibratoRate", 0, 120, [](const Layer& i) { return rounded(i.vibratoHz * 10.0); },
           [](Layer& i, int w) { i.vibratoHz = w / 10.0; },
           [](const Layer& i) {
               // SK10 a: ohne eigene Rate nimmt die Spur Vibrato die Vorgabe
               return i.vibratoHz > 0.0 ? QStringLiteral("%1 Hz").arg(i.vibratoHz, 0, 'f', 1)
                                        : tr("off · %1 Hz with the Vibrato lane").arg(kVibratoHzDefault, 0, 'f', 1);
           });
    m_notString.push_back(m_controls.size() - 1);
    m_notSample.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Depth"), "creatorVibratoDepth", 0, 50, [](const Layer& i) { return rounded(i.vibratoCent); },
           [](Layer& i, int w) { i.vibratoCent = w; },
           [](const Layer& i) { return QStringLiteral("%1 ct").arg(rounded(i.vibratoCent)); });
    m_notString.push_back(m_controls.size() - 1);
    m_notSample.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Delay"), "creatorVibratoDelay", 0, 100,
           [](const Layer& i) { return rounded(i.vibratoOnsetMs / 10.0); },
           [](Layer& i, int w) { i.vibratoOnsetMs = w * 10.0; },
           [ms](const Layer& i) { return ms(i.vibratoOnsetMs); });
    m_notString.push_back(m_controls.size() - 1);
    m_notSample.push_back(m_controls.size() - 1);
    // Stufe 28c-1b (SK3 a): so weit folgt die Schicht der Spur Pitch
    control(gridLayout, tr("Pitch range"), "creatorPitchRange", 0, static_cast<int>(kPitchRangeMax),
           [](const Layer& i) { return rounded(i.pitchRangeHt); }, [](Layer& i, int w) { i.pitchRangeHt = w; },
           [](const Layer& i) { return tr("±%1 semitones · Pitch lane").arg(rounded(i.pitchRangeHt)); })
        .slider->setToolTip(tr("How far this layer follows the Pitch lane of a pattern, up and down.\n"
                                 "Points beyond it are kept, but the layer stops there"));
    m_notString.push_back(m_controls.size() - 1);
    m_groups.back().end = gridLayout->rowCount();
    m_sourceRows.to = gridLayout->rowCount();

    // --- Envelope: seit Stufe 16c ein Baustein der Zeile, ohne eigene Ueberschrift
    m_envelopeRows.from = gridLayout->rowCount();
    control(gridLayout, tr("Attack"), "creatorAttack", 0, 1000, [](const Layer& i) { return rounded(i.attackMs); },
           [](Layer& i, int w) { i.attackMs = w; }, [ms](const Layer& i) { return ms(i.attackMs); });
    control(gridLayout, tr("Decay"), "creatorDecay", 0, 500, [](const Layer& i) { return rounded(i.decayMs / 10.0); },
           [](Layer& i, int w) { i.decayMs = w * 10.0; }, [ms](const Layer& i) { return ms(i.decayMs); });
    m_notString.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Sustain"), "creatorSustain", 0, 100, [](const Layer& i) { return rounded(i.hold * 100.0); },
           [](Layer& i, int w) { i.hold = w / 100.0; },
           [](const Layer& i) { return QStringLiteral("%1 %").arg(rounded(i.hold * 100.0)); });
    m_notString.push_back(m_controls.size() - 1);
    control(gridLayout, tr("Release"), "creatorRelease", 0, 300, [](const Layer& i) { return rounded(i.releaseMs / 10.0); },
           [](Layer& i, int w) { i.releaseMs = w * 10.0; }, [ms](const Layer& i) { return ms(i.releaseMs); });

    // --- Filter: der Baustein Filter — die Regler stellen den, der in der Zeile gewaehlt ist
    m_envelopeRows.to = m_filterRows.from = gridLayout->rowCount();
    const auto filterValue = [this](const Layer& s) {
        const LayerFilter* filter = selectedFilter(s);
        return filter != nullptr ? *filter : LayerFilter{};
    };
    const auto driveValue = [this](const Layer& s) {
        const LayerDrive* drive = selectedDrive(s);
        return drive != nullptr ? drive->value : 0.0;
    };
    // --- Type (Stufe 11e; Skizze gebilligt, Patrik S116): Low-pass ist der Filter von frueher
    {
        m_filterArtName = new QLabel(tr("Type"), this);
        m_filterArt = new QComboBox(this);
        m_filterArt->setObjectName(QStringLiteral("creatorFilterType"));
        m_filterArt->addItem(tr("Low-pass"), static_cast<int>(FilterArt::LowPass));
        m_filterArt->addItem(tr("High-pass"), static_cast<int>(FilterArt::HighPass));
        m_filterArt->addItem(tr("Band-pass"), static_cast<int>(FilterArt::Bandpass));
        m_filterArt->setToolTip(tr("Low-pass keeps what lies below Cutoff, High-pass what lies above it, Band-pass what "
                                   "lies around it. With Cutoff at \"open\" there is no filter"));
        const int row = gridLayout->rowCount();
        gridLayout->addWidget(m_filterArtName, row, 0);
        gridLayout->addWidget(m_filterArt, row, 1, 1, 2);
        connect(m_filterArt, &QComboBox::activated, this, [this](int index) {
            const auto art = static_cast<FilterArt>(m_filterArt->itemData(index).toInt());
            changeLayer([this, art](Layer& s) {
                if (LayerFilter* filter = selectedFilter(s)) filter->art = art;
            });
        });
    }
    control(gridLayout, tr("Cutoff"), "creatorCutoff", 0, 320, [filterValue](const Layer& i) { return rounded(filterValue(i).partial * 10.0); },
           [this](Layer& i, int w) {
               if (LayerFilter* filter = selectedFilter(i)) filter->partial = w / 10.0;
           },
           [filterValue](const Layer& i) {
               return filterValue(i).partial <= 0.0 ? tr("open") : QStringLiteral("× %1").arg(filterValue(i).partial, 0, 'f', 1);
           });
    m_notString.push_back(m_controls.size() - 1);
    // Resonance (Entscheid H1 b): an allen drei Arten
    control(gridLayout, tr("Resonance"), "creatorResonance", 0, 100, [filterValue](const Layer& i) { return rounded(filterValue(i).resonance * 100.0); },
           [this](Layer& i, int w) {
               if (LayerFilter* filter = selectedFilter(i)) filter->resonance = w / 100.0;
           },
           [filterValue](const Layer& i) { return QStringLiteral("%1 %").arg(rounded(filterValue(i).resonance * 100.0)); })
        .slider->setToolTip(tr("Emphasis at Cutoff: further right the filter rings at its edge. With Band-pass it sets "
                                 "the width — further right the band gets narrower"));
    m_controlResonance = m_controls.size() - 1;
    m_notString.push_back(m_controlResonance);
    control(gridLayout, tr("Filter envelope"), "creatorFilterEnvelope", 0, 320,
           [filterValue](const Layer& i) { return rounded(filterValue(i).envelope * 10.0); },
           [this](Layer& i, int w) {
               if (LayerFilter* filter = selectedFilter(i)) filter->envelope = w / 10.0;
           },
           [filterValue](const Layer& i) { return QStringLiteral("+ %1").arg(filterValue(i).envelope, 0, 'f', 1); })
        .slider->setToolTip(tr("The envelope of the layer opens the filter by this much on top of Cutoff"));
    m_notString.push_back(m_controls.size() - 1);

    // --- Drive: der Baustein Drive
    m_filterRows.to = m_driveRows.from = gridLayout->rowCount();
    control(gridLayout, tr("Drive"), "creatorDrive", 0, 100, [driveValue](const Layer& i) { return rounded(driveValue(i) * 100.0); },
           [this](Layer& i, int w) {
               if (LayerDrive* drive = selectedDrive(i)) drive->value = w / 100.0;
           },
           [driveValue](const Layer& i) {
               return driveValue(i) <= 0.0 ? tr("off") : QStringLiteral("%1 %").arg(rounded(driveValue(i) * 100.0));
           })
        .slider->setToolTip(tr("Distortion at this place of the path"));
    m_driveRows.to = gridLayout->rowCount();
    gridLayout->setRowStretch(gridLayout->rowCount(), 1);
    // Die Regler der Schicht stehen in einem Feld, das rollt (Befund Patrik S116: mit jeder
    // aufgeklappten Gruppe wuchs das Fenster, bis ueber die Hoehe des Bildschirms). So bestimmt
    // die Spalte die Hoehe des Fensters nicht mehr; was nicht hineinpasst, erreicht der Rollbalken.
    {
        auto* content = new QWidget;
        content->setObjectName(QStringLiteral("creatorLayerControls"));
        gridLayout->setContentsMargins(0, 0, 6, 0);  // etwas Luft vor dem Rollbalken
        content->setLayout(gridLayout);
        m_scrollArea = new QScrollArea(this);
        m_scrollArea->setObjectName(QStringLiteral("creatorLayerScroll"));
        m_scrollArea->setFrameShape(QFrame::NoFrame);
        m_scrollArea->setWidgetResizable(true);
        m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        m_scrollArea->setWidget(content);
        m_scrollArea->setMinimumWidth(380);  // Name, Regler und Wert einer Zeile
        // wie das Fenster, nicht wie ein Eingabefeld
        m_scrollArea->viewport()->setAutoFillBackground(false);
        content->setAutoFillBackground(false);
        center->addWidget(m_scrollArea, 1);
        // Stufe 34d (FU3 a): eine Kern-Schicht zeigt bei Core und Body die Ansicht statt der Regler
        m_coreView = new CoreView(this);
        m_coreView->setMarkerHere(false);  // Unmeasured steht neben Type (§6a 2)
        m_coreView->setVisible(false);
        // 34m-10h-4 (XB2 a), 31g (UF12 a): die Werte des Kerns und der Koerper
        connect(m_coreView, &CoreView::valueChanged, this, [this](const QString& name, const core_models::Value& value) {
            m_coreView->setTuning(isTuning());  // eine Meldung vom letzten Retune ist ueberholt
            const auto slot = static_cast<std::size_t>(m_selected);
            const Layer* templateValue = slot < m_preset.layers.size() ? &m_preset.layers[slot] : nullptr;
            changeLayer([&](Layer& s) { CoreView::setByHand(s, name, value, templateValue); });
        });
        connect(m_coreView, &CoreView::bodyChanged, this,
                [this](const QString& link) { changeLayer([&link](Layer& s) { s.bodyRef = link; }); });
        connect(m_coreView, &CoreView::tuningRequested, this, [this] { (void)retune(); });
        connect(m_coreView, &CoreView::tuningCancelRequested, this, &InstrumentCreator::cancelTuning);
        m_tuningDoneTimer = new QTimer(this);
        m_tuningDoneTimer->setInterval(200);
        connect(m_tuningDoneTimer, &QTimer::timeout, this, &InstrumentCreator::checkTuning);
        center->addWidget(m_coreView, 1);
        body->addLayout(center, 5);
        // das Mausrad rollt das Feld — es verstellt keinen Regler und keine Auswahl, ueber die
        // der Zeiger gerade faehrt (`eventFilter`)
        for (QSlider* slider : content->findChildren<QSlider*>()) slider->installEventFilter(this);
        for (QComboBox* selection : content->findChildren<QComboBox*>()) selection->installEventFilter(this);
    }

    // --- rechts: die Bilder und die Klaviatur
    auto* right = new QVBoxLayout;
    m_coreView->layout()->removeWidget(m_coreView->curveField());
    right->addWidget(m_coreView->curveField(), 3);  // §6a 5: der Kurveneditor einer Kern-Schicht
    m_waveTitle = new QLabel(tr("One cycle"), this);
    m_waveTitle->setObjectName(QStringLiteral("creatorCycleTitle"));
    right->addWidget(m_waveTitle);
    m_waveImage = new CurveImage(this);
    m_waveImage->setObjectName(QStringLiteral("creatorCycle"));
    right->addWidget(m_waveImage, 1);
    // nur bei einer Sample-Schicht: sonst findet niemand, dass sich die Marken ziehen lassen
    m_imageHint = new QLabel(tr("Red: sample start · blue: sustain loop — drag them"), this);
    m_imageHint->setObjectName(QStringLiteral("creatorSampleHint"));
    m_imageHint->setEnabled(false);
    right->addWidget(m_imageHint);
    // nur bei einer Shape-Schicht (Stufe 19e): die Zeichnung, die Form, wie sie spielt, und Angle
    m_shapeImageTitle = new QLabel(tr("Shape, as it plays"), this);
    m_shapeImageTitle->setObjectName(QStringLiteral("creatorShapeTitle"));
    right->addWidget(m_shapeImageTitle);
    m_shapeImage = new ShapeImage(this);
    m_shapeImage->setObjectName(QStringLiteral("creatorShapePicture"));
    right->addWidget(m_shapeImage, 2);
    m_shapeLegend = new QLabel(this);
    m_shapeLegend->setObjectName(QStringLiteral("creatorShapeLegend"));
    m_shapeLegend->setEnabled(false);
    right->addWidget(m_shapeLegend);
    connect(m_waveImage, &CurveImage::handleDragged, this, [this](int which, double position) {
        const double length = sampleLengthMs();
        if (length <= 0.0 || layer().oscillation != Oscillation::Sample) return;
        const double place = std::round(position * length);
        changeLayer([which, place](Layer& s) {
            if (which == CurveImage::HandleStart) s.sampleStartMs = place;
            if (which == CurveImage::HandleFrom) s.loopFromMs = std::min(place, std::max(0.0, s.loopToMs - 1.0));
            if (which == CurveImage::HandleTo) s.loopToMs = std::max(place, s.loopFromMs + 1.0);
        });
    });
    right->addWidget(new QLabel(tr("Envelope of a note"), this));
    m_envelopeImage = new CurveImage(this);
    m_envelopeImage->setObjectName(QStringLiteral("creatorEnvelope"));
    right->addWidget(m_envelopeImage, 1);
    m_legend = new QLabel(tr("Solid: all layers · dashed: selected layer"), this);
    m_legend->setObjectName(QStringLiteral("creatorLegend"));
    m_legend->setEnabled(false);
    right->addWidget(m_legend);
    right->addWidget(new QLabel(tr("Click a key to hear it"), this));
    m_keys = new KeyStrip(this);
    right->addWidget(m_keys);
    // --- P: Play as (Stufe 24d; Skizze gebilligt, Patrik S134, S-W8 a): wie ein Tastenklick
    // spielt — nicht gespeichert, nur mit Tuning
    {
        m_playAsRow = new QWidget(this);
        auto* series = new QHBoxLayout(m_playAsRow);
        series->setContentsMargins(0, 0, 0, 0);
        series->addWidget(new QLabel(tr("Play as"), m_playAsRow));
        m_playAsSelection = new QComboBox(m_playAsRow);
        m_playAsSelection->setObjectName(QStringLiteral("creatorPlayAs"));
        m_playAsSelection->addItem(tr("Normal"), static_cast<int>(PlayAs::Normal));
        m_playAsSelection->addItem(tr("Up stroke"), static_cast<int>(PlayAs::Up));
        m_playAsSelection->addItem(tr("Palm mute"), static_cast<int>(PlayAs::PalmMute));
        m_playAsSelection->addItem(tr("Tapping"), static_cast<int>(PlayAs::Tapping));
        m_playAsSelection->addItem(tr("Harmonic"), static_cast<int>(PlayAs::Harmonic));
        m_playAsSelection->addItem(tr("Strum chord"), static_cast<int>(PlayAs::Chord));
        m_playAsSelection->addItem(tr("Hammer-on"), static_cast<int>(PlayAs::HammerOn));
        m_playAsSelection->addItem(tr("Slide"), static_cast<int>(PlayAs::Slide));
        m_playAsSelection->addItem(tr("Bend"), static_cast<int>(PlayAs::Bend));
        m_playAsSelection->setToolTip(tr("How a click on a key plays: as an up stroke, muted, tapped, as a harmonic —\n"
                                      "or Strum chord: the open strings, strummed like the Strum row says.\n"
                                      "Hammer-on, Slide, Bend arrive on the clicked note from a whole tone below"));
        series->addWidget(m_playAsSelection);
        series->addStretch(1);
        right->addWidget(m_playAsRow);
        connect(m_playAsSelection, &QComboBox::activated, this,
                [this](int slot) { setPlayAs(static_cast<PlayAs>(m_playAsSelection->itemData(slot).toInt())); });
    }
    // --- Play at (31g, §6a 7): die Anschlagstufe eines Tastenklicks, nur mit einer Kern-Schicht
    {
        m_velocityLevelRow = new QWidget(this);
        auto* series = new QHBoxLayout(m_velocityLevelRow);
        series->setContentsMargins(0, 0, 0, 0);
        m_velocityLevelSlider = new QSlider(Qt::Horizontal, m_velocityLevelRow);
        m_velocityLevelSlider->setObjectName(QStringLiteral("creatorPlayAt"));
        m_velocityLevelSlider->setRange(core_models::kVelocityLevelMin, 0);
        m_velocityLevelSlider->setPageStep(6);
        m_velocityLevelSlider->setToolTip(tr("How hard a click on a key plays, from pp (-40 dB) to ff (0 dB)"));
        m_stepsValue = new QLabel(m_velocityLevelRow);
        m_stepsValue->setMinimumWidth(m_stepsValue->fontMetrics().horizontalAdvance(QStringLiteral("-40 dB")));
        series->addWidget(new QLabel(tr("Play at"), m_velocityLevelRow));
        series->addWidget(new QLabel(tr("pp"), m_velocityLevelRow));
        series->addWidget(m_velocityLevelSlider, 1);
        series->addWidget(new QLabel(tr("ff"), m_velocityLevelRow));
        series->addWidget(m_stepsValue);
        right->addWidget(m_velocityLevelRow);
        connect(m_velocityLevelSlider, &QSlider::valueChanged, this, &InstrumentCreator::setPlayVelocityLevel);
        setPlayVelocityLevel(0);
    }
    // Repeat note (Wunsch Patrik S116): der angeklickte Ton spielt immer wieder
    m_repeat = new QCheckBox(tr("Repeat note"), this);
    m_repeat->setObjectName(QStringLiteral("creatorRepeat"));
    m_repeat->setToolTip(tr("Plays the note again and again while you turn the controls. Click a key to choose "
                                 "the note — it stays highlighted while this is on"));
    // every n beats: so weit liegen die Toene auseinander — und so lang darf einer klingen
    m_repeatInterval = new QComboBox(this);
    m_repeatInterval->setObjectName(QStringLiteral("creatorRepeatEvery"));
    for (const int beats : {1, 2, 4, 8, 16})
        m_repeatInterval->addItem(beats == 1 ? tr("every beat") : tr("every %1 beats").arg(beats), beats);
    m_repeatInterval->setCurrentIndex(m_repeatInterval->findData(m_repeatBeats));
    m_repeatInterval->setToolTip(tr("How far apart the repeated notes are, in beats of the loop. Each note may ring "
                                      "until the next one — choose more beats to hear a long release to its end"));
    {
        auto* series = new QHBoxLayout;
        series->addWidget(m_repeat);
        series->addWidget(m_repeatInterval);
        series->addStretch(1);
        right->addLayout(series);
    }
    connect(m_repeatInterval, &QComboBox::activated, this,
            [this](int index) { setRepeatBeats(m_repeatInterval->itemData(index).toInt()); });
    m_repeatTimer = new QTimer(this);
    connect(m_repeatTimer, &QTimer::timeout, this, [this] { (void)audition(m_repeatPitch); });
    connect(m_repeat, &QCheckBox::toggled, this, &InstrumentCreator::setRepeat);
    m_selectionOnly = new QCheckBox(tr("Selected layer only"), this);
    m_selectionOnly->setObjectName(QStringLiteral("creatorSelectedOnly"));
    m_selectionOnly->setToolTip(tr("The keys play the selected layer alone, even if it is muted"));
    right->addWidget(m_selectionOnly);
    // nur bei einer Sample-Schicht (Schritt 3): zum Stimmen nach Gehoer
    m_reference = new QCheckBox(tr("Reference tone"), this);
    m_reference->setObjectName(QStringLiteral("creatorReferenceTone"));
    m_reference->setToolTip(tr("The keys play the selected sample layer alone, and a sine of the same note next to it — "
                              "tune Root note and Fine tune until both sound as one"));
    right->addWidget(m_reference);
    right->addStretch(1);
    body->addLayout(right, 4);
    outer->addLayout(body, 1);

    connect(m_title, &QLineEdit::editingFinished, this, [this] {
        const QString title = m_title->text().trimmed();
        if (!title.isEmpty() && title != m_instrument.title) change([&title](Instrument& i) { i.title = title; });
    });
    connect(m_art, &QComboBox::activated, this, [this](int index) {
        const QString art = m_art->itemData(index).toString();
        if (art != validKind(m_instrument.art)) change([&art](Instrument& i) { i.art = art; });
    });
    connect(m_genres, &QLineEdit::editingFinished, this, [this] {
        const QStringList genres = genresFrom(m_genres->text());
        if (genres != m_instrument.genres) change([&genres](Instrument& i) { i.genres = genres; });
    });
    connect(m_description, &QLineEdit::editingFinished, this, [this] {
        const QString text = m_description->text().trimmed();
        if (text != m_instrument.description) change([&text](Instrument& i) { i.description = text; });
    });
    connect(m_undoStack, &QPushButton::clicked, this, &InstrumentCreator::reset);
    connect(m_match, &QPushButton::clicked, this, [this] { (void)match(); });
    connect(m_save, &QPushButton::clicked, this, [this] {
        if (!askForLevel()) return;  // 27f: weicht es ab, zuerst fragen
        // ein mitgeliefertes oder neues: eine eigene Kopie unter einem Namen
        if (m_file.isEmpty())
        {
            (void)askForName();
            return;
        }
        if (!save())
            QMessageBox::warning(this, tr("Instrument"), tr("Could not write %1").arg(QDir::toNativeSeparators(m_file)));
    });
    // Save as...: immer eine Kopie unter neuem Namen in den Benutzerordner — kein Dateidialog (Entscheid E1 a, S117)
    connect(m_saveAs, &QPushButton::clicked, this, [this] {
        if (askForLevel()) (void)askForName();
    });
    // Publish (Publish_Konzept.md P2 a): die gespeicherte Datei; ein mitgeliefertes hat keine
    connect(m_publish, &QPushButton::clicked, this, [this] {
        lumi::ui::veroeffentlicheAusFenster(this, lumi::package::Art::Instrument, m_file, changed());
    });
    connect(m_keys, &KeyStrip::key, this, [this](int totalHeight) {
        m_repeatPitch = totalHeight;  // auch ohne Repeat: mit ihm beginnt es spaeter
        (void)audition(totalHeight);
        if (!isRepeating()) return;
        // mit Repeat: die Taste ist die neue Tonhoehe, und der Takt beginnt mit ihr von vorn
        m_keys->setSelected(totalHeight);
        m_repeatTimer->start(repeatMs());
    });
    connect(m_total, &QSlider::valueChanged, this, [this](int value) {
        change([value](Instrument& i) { i.loudness = loudnessFromTenths(value); });
    });
    connect(m_layerName, &QLineEdit::editingFinished, this, [this] {
        const QString name = m_layerName->text().trimmed();
        if (name != layer().name) changeLayer([&name](Layer& s) { s.name = name; });
    });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) { select(row); });
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem* entry) {
        // der Haken: die Schicht an oder stumm
        const int row = m_list->row(entry);
        const bool an = entry->checkState() == Qt::Checked;
        change([row, an](Instrument& i) {
            if (row >= 0 && row < static_cast<int>(i.layers.size())) i.layers[static_cast<std::size_t>(row)].an = an;
        });
    });
    connect(m_new, &QPushButton::clicked, this, [this] { (void)newLayer(); });
    connect(m_newFrom, &QPushButton::clicked, this, &InstrumentCreator::showSources);
    connect(m_duplicate, &QPushButton::clicked, this, [this] { (void)duplicate(); });
    connect(m_removeButton, &QPushButton::clicked, this, [this] { (void)remove(); });
    connect(m_up, &QPushButton::clicked, this, [this] { (void)slide(-1); });
    connect(m_down, &QPushButton::clicked, this, [this] { (void)slide(1); });
    connect(m_selectionOnly, &QCheckBox::toggled, this, [this](bool an) { m_selectedOnly = an; });
    connect(m_reference, &QCheckBox::toggled, this, [this](bool an) { m_referenceTone = an; });
    resize(1000, 680);
}

// =============================================================================
// Die Schichten
// =============================================================================

QString InstrumentCreator::layerTitle(const Layer& layer, int slot)
{
    return layer.name.isEmpty() ? tr("Layer %1").arg(slot + 1) : QStringLiteral("%1 %2").arg(slot + 1).arg(layer.name);
}

void InstrumentCreator::select(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(m_instrument.layers.size()) || slot == m_selected) return;
    m_selected = slot;
    showAll();
}

void InstrumentCreator::changeLayer(const std::function<void(Layer&)>& tu)
{
    const auto slot = static_cast<std::size_t>(m_selected);
    change([&tu, slot](Instrument& i) { tu(i.layers[slot]); });
}

bool InstrumentCreator::newLayer()
{
    if (m_instrument.layers.size() >= static_cast<std::size_t>(kLayersMax)) return false;
    m_selected = static_cast<int>(m_instrument.layers.size());
    change([](Instrument& i) { i.layers.push_back(Layer{}); });
    return true;
}

int InstrumentCreator::layersFrom(const Instrument& source)
{
    const std::size_t previous = m_instrument.layers.size();
    const std::size_t free = static_cast<std::size_t>(kLayersMax) - std::min(previous, static_cast<std::size_t>(kLayersMax));
    const std::size_t number = std::min(free, source.layers.size());
    if (number == 0) return 0;
    m_selected = static_cast<int>(previous);
    change([&source, number](Instrument& i) {
        for (std::size_t s = 0; s < number; ++s)
        {
            Layer fresh = source.layers[s];
            if (fresh.name.isEmpty()) fresh.name = source.title;
            // die Lautstaerke des ganzen Instruments wandert in die Schicht
            fresh.loudness = std::clamp(fresh.loudness * source.loudness, 0.0, 1.0);
            i.layers.push_back(std::move(fresh));
        }
    });
    return static_cast<int>(number);
}

bool InstrumentCreator::duplicate()
{
    if (m_instrument.layers.size() >= static_cast<std::size_t>(kLayersMax)) return false;
    const int slot = m_selected;
    m_selected = slot + 1;
    change([slot](Instrument& i) { i.layers.insert(i.layers.begin() + slot + 1, i.layers[static_cast<std::size_t>(slot)]); });
    return true;
}

bool InstrumentCreator::remove()
{
    if (m_instrument.layers.size() <= 1) return false;
    const int slot = m_selected;
    m_selected = std::min(slot, static_cast<int>(m_instrument.layers.size()) - 2);
    change([slot](Instrument& i) { i.layers.erase(i.layers.begin() + slot); });
    return true;
}

bool InstrumentCreator::slide(int direction)
{
    const int slot = m_selected;
    const int target = slot + (direction < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(m_instrument.layers.size())) return false;
    m_selected = target;
    change([slot, target](Instrument& i) {
        std::swap(i.layers[static_cast<std::size_t>(slot)], i.layers[static_cast<std::size_t>(target)]);
    });
    if (m_selected == target) showAll();  // zwei gleiche Schichten getauscht: nur die Wahl wandert
    return true;
}

void InstrumentCreator::setSelectedOnly(bool an)
{
    m_selectionOnly->setChecked(an);
    m_selectedOnly = an;
}

void InstrumentCreator::showSources()
{
    QMenu menu(this);
    for (const Instrument& source : instruments())
        connect(menu.addAction(source.title), &QAction::triggered, this, [this, name = source.name] {
            if (const Instrument* found = findInstrument(name)) (void)layersFrom(*found);
        });
    menu.addSeparator();
    connect(menu.addAction(tr("From file...")), &QAction::triggered, this, [this] {
        QSettings settings;
        const QString filePath = QFileDialog::getOpenFileName(this, tr("Add layer from instrument"),
                                                          settings.value(QLatin1String(kLastFolder)).toString(),
                                                          tr("Instrument (*.lvinst)"));
        if (filePath.isEmpty()) return;
        Instrument source;
        if (!loadInstrument(filePath, source))
        {
            QMessageBox::warning(this, tr("Instrument"), tr("Could not read %1").arg(QDir::toNativeSeparators(filePath)));
            return;
        }
        settings.setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
        (void)layersFrom(source);
    });
    lumi::ui::zeigeMenue(menu, m_newFrom->mapToGlobal(QPoint(0, m_newFrom->height())));
}

void InstrumentCreator::openInstrument(const Instrument& instrument)
{
    m_instrument = instrument;
    if (m_instrument.layers.empty()) m_instrument.layers.push_back(Layer{});
    adoptCoreStrings(m_instrument);  // 34k-8f: wie beim Laden (ein Instrument aus dem Programm kann ihn noch nicht tragen)
    m_preset = m_instrument;
    m_selected = 0;
    finishTuning();
    m_coreView->setTuning(false);  // Lauf und Meldung galten dem vorigen Instrument
    m_position = kPositionSource;
    m_positionFor = 0;
    m_ownName.clear();
    // die Vorschlaege fuer Genres: auch was seit dem letzten Oeffnen dazukam
    static_cast<GenreSuggestion*>(m_genres->completer())->reread();
    if (isOwnInstrument(instrument.name))
    {
        // ein eigenes aus dem Benutzerordner: Save schreibt an seinen Platz
        m_ownName = instrument.name.mid(static_cast<int>(qstrlen(kOwnPrefix)));
        m_file = ownFile(m_ownName);
        m_origin = tr("My files: %1").arg(QFileInfo(m_file).fileName());
    }
    else if (isInstrumentFile(instrument.name))
    {
        m_file = instrument.name;
        m_origin = QFileInfo(m_file).fileName();
    }
    else
    {
        // ein mitgeliefertes: es bleibt, wie es ist — gespeichert wird eine eigene Kopie
        m_file.clear();
        m_origin = tr("based on %1").arg(instrument.title);
    }
    showAll();
}

QString InstrumentCreator::soundRef() const
{
    if (!m_ownName.isEmpty()) return QLatin1String(kOwnPrefix) + m_ownName;
    return m_file;
}

QStringList InstrumentCreator::genresFrom(const QString& text)
{
    QStringList genres;
    for (const QString& piece : text.split(QLatin1Char(',')))
    {
        const QString genre = piece.trimmed();
        if (!genre.isEmpty() && !genres.contains(genre, Qt::CaseInsensitive)) genres << genre;
    }
    return genres;
}

QString InstrumentCreator::suggestedTitle() const
{
    const QString title = m_instrument.title.trimmed();
    // schon umbenannt — oder ein neues ohne Vorlage (aus „Edit sound..." im Drum-Editor) — und
    // der Name ist frei: so heisst es
    if ((title != m_preset.title || m_preset.name.isEmpty()) && !QFileInfo::exists(ownFile(ownName(title))))
        return title;
    for (int number = 2;; ++number)
    {
        const QString attempt = QStringLiteral("%1 %2").arg(title).arg(number);
        if (!QFileInfo::exists(ownFile(ownName(attempt)))) return attempt;
    }
}

bool InstrumentCreator::changed() const
{
    return !(m_instrument == m_preset);
}

void InstrumentCreator::change(const std::function<void(Instrument&)>& tu)
{
    Instrument fresh = m_instrument;
    tu(fresh);
    if (fresh.layers.empty()) fresh.layers.push_back(Layer{});
    adoptCoreStrings(fresh);  // 34k-8f (ZG2 a): der Satz eines Kerns geht vor, ohne Kern faellt die Grenze weg
    if (fresh == m_instrument) return;
    m_instrument = std::move(fresh);
    showAll();
}

void InstrumentCreator::reset()
{
    if (!changed()) return;
    m_instrument = m_preset;
    m_selected = std::min(m_selected, static_cast<int>(m_instrument.layers.size()) - 1);
    showAll();
}

bool InstrumentCreator::save()
{
    if (m_file.isEmpty()) return false;
    // ein eigenes bleibt ein eigenes: es heisst weiter `user:<name>`, nicht wie sein Pfad
    if (!m_ownName.isEmpty())
    {
        if (!saveOwn(m_instrument, m_ownName)) return false;
        m_preset = m_instrument;
        showAll();
        Q_EMIT saved(soundRef());
        return true;
    }
    return saveAs(m_file);
}

bool InstrumentCreator::saveAs(const QString& filePath)
{
    if (filePath.isEmpty() || !saveInstrument(m_instrument, filePath)) return false;
    m_file = filePath;
    m_ownName.clear();
    m_instrument.name = filePath;  // es heisst jetzt wie seine Datei
    m_preset = m_instrument;
    m_origin = QFileInfo(filePath).fileName();
    showAll();
    Q_EMIT saved(filePath);
    return true;
}

bool InstrumentCreator::saveAsOwn(const QString& title)
{
    const QString clean = title.trimmed();
    const QString name = ownName(clean);
    if (name.isEmpty()) return false;
    Instrument copy = m_instrument;
    copy.title = clean;
    if (!saveOwn(copy, name)) return false;
    m_instrument = std::move(copy);  // heisst jetzt `user:<name>`
    m_ownName = name;
    m_file = ownFile(name);
    m_preset = m_instrument;
    m_origin = tr("My files: %1").arg(QFileInfo(m_file).fileName());
    showAll();
    Q_EMIT saved(soundRef());
    return true;
}

QString InstrumentCreator::copySentence() const
{
    // ein neues ohne Vorlage (aus „Edit sound..." im Drum-Editor)
    if (m_preset.name.isEmpty()) return tr("Your instrument is saved to My files and used by this pattern.");
    // schon eine eigene Datei — im Benutzerordner oder an freiem Ort: Save as... legt eine Kopie daneben
    if (!m_file.isEmpty())
        return tr("A copy is saved to My files under this name and used by this pattern; %1 stays as it is.")
            .arg(QFileInfo(m_file).fileName());
    // ein mitgeliefertes: nur der Hinweis — ersetzen laesst es sich nicht (Entscheid E1b c, S117)
    return tr("%1 is an original LumiViz instrument. Originals are not overwritten: your copy is saved to "
              "My files and used by this pattern. Keep the suggested name or type your own.")
        .arg(m_preset.title);
}

bool InstrumentCreator::askForName()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("creatorSaveDialog"));
    dialog.setWindowTitle(tr("Save instrument"));
    auto* outer = new QVBoxLayout(&dialog);
    auto* set = new QLabel(copySentence(), &dialog);
    set->setWordWrap(true);
    set->setEnabled(false);
    outer->addWidget(set);
    auto* name = new QLineEdit(suggestedTitle(), &dialog);
    name->setObjectName(QStringLiteral("creatorSaveName"));
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Name"), &dialog));
    row->addWidget(name, 1);
    outer->addLayout(row);
    auto* file = new QLabel(&dialog);
    file->setObjectName(QStringLiteral("creatorSaveFile"));
    file->setEnabled(false);
    outer->addWidget(file);
    auto* cancel = new QPushButton(tr("Cancel"), &dialog);
    auto* save = new QPushButton(tr("Save"), &dialog);
    save->setDefault(true);
    auto* foot = new QHBoxLayout;
    foot->addStretch(1);
    foot->addWidget(cancel);
    foot->addWidget(save);
    outer->addLayout(foot);
    const auto showState = [name, file, save] {
        const QString brief = ownName(name->text());
        file->setText(brief.isEmpty() ? tr("Type a name with letters or digits")
                                      : tr("File: %1.lvinst%2")
                                            .arg(brief, QFileInfo::exists(ownFile(brief)) ? tr(" — replaces the one in My files")
                                                                                         : QString()));
        save->setEnabled(!brief.isEmpty());
    };
    connect(name, &QLineEdit::textChanged, &dialog, showState);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dialog, &QDialog::accept);
    showState();
    dialog.resize(420, dialog.sizeHint().height());
    if (dialog.exec() != QDialog::Accepted) return false;

    const QString title = name->text().trimmed();
    if (QFileInfo::exists(ownFile(ownName(title))) &&
        QMessageBox::question(this, tr("Save instrument"),
                              tr("My files already holds %1.lvinst.\nReplace it?").arg(ownName(title))) !=
            QMessageBox::Yes)
        return false;
    if (!saveAsOwn(title))
    {
        QMessageBox::warning(this, tr("Instrument"),
                             tr("Could not write %1").arg(QDir::toNativeSeparators(ownFile(ownName(title)))));
        return false;
    }
    return true;
}


bool InstrumentCreator::audition(int totalHeight)
{
    // die Kopie, wie sie gerade steht — auch ungespeichert — in die Vorhoer-Datei
    const QString file = previewFile();
    Instrument toHear = m_instrument;
    // Reference tone gilt nur fuer eine Sample-Schicht: sie allein, dazu ein Sinus derselben Note
    const bool reference = m_referenceTone && layer().oscillation == Oscillation::Sample;
    if (m_selectedOnly || reference)
    {
        // die gewaehlte Schicht allein — auch wenn sie in der Liste stumm ist
        toHear.layers = {layer()};
        toHear.layers[0].an = true;
    }
    if (reference)
    {
        Layer tone;
        tone.name = QStringLiteral("Reference tone");
        tone.offsetSemitones = layer().offsetSemitones;  // die Note, die die Schicht spielen soll
        tone.hold = 1.0;
        tone.loudness = 0.5;
        toHear.layers.push_back(tone);
    }
    if (!saveInstrument(toHear, file)) return false;
    // mit Repeat note darf der Ton bis zum naechsten klingen
    Q_EMIT previewRequested(file, previewNotes(totalHeight), isRepeating() ? repeatMs() : 0);
    return true;
}

void InstrumentCreator::setPlayAs(PlayAs as)
{
    m_playAs = as;
    const QSignalBlocker rest(m_playAsSelection);
    m_playAsSelection->setCurrentIndex(m_playAsSelection->findData(static_cast<int>(as)));
}

void InstrumentCreator::setPlayVelocityLevel(int velocityLevel)
{
    m_playVelocityLevel = std::clamp(velocityLevel, core_models::kVelocityLevelMin, 0);
    const QSignalBlocker rest(m_velocityLevelSlider);
    m_velocityLevelSlider->setValue(m_playVelocityLevel);
    m_stepsValue->setText(tr("%1 dB").arg(m_playVelocityLevel));
}

bool InstrumentCreator::retune()
{
    if (m_tuning != nullptr || !isCoreLayer(layer())) return false;
    m_tuning = std::make_unique<Tuning>();
    m_tuning->core = layer().coreName.toStdString();
    m_tuning->previous = layer().coreValues;
    m_tuning->thread = std::thread([tuning = m_tuning.get()] {
        try
        {
            core_models::Values values = tuning->previous;
            measure::TuningReport report =
                measure::tuneAndNormalize(core_models::cores(), measure::tuners(), tuning->core, values, false, true, &tuning->cancel);
            tuning->after = std::move(values);
            tuning->cancelled = report.cancelled;
            tuning->errorText = std::move(report.errorText);
        }
        catch (const std::exception& e)
        {
            tuning->errorText.push_back(e.what());
        }
        tuning->done.store(true);
    });
    m_coreView->setTuning(true);
    m_tuningDoneTimer->start();
    return true;
}

void InstrumentCreator::checkTuning()
{
    if (m_tuning == nullptr || !m_tuning->done.load()) return;
    if (m_tuning->thread.joinable()) m_tuning->thread.join();
    const std::unique_ptr<Tuning> done = std::move(m_tuning);
    m_tuningDoneTimer->stop();
    if (done->cancelled)
    {
        m_coreView->setTuning(false, tr("Retune cancelled"));
        return;
    }
    if (!done->errorText.empty())
    {
        m_coreView->setTuning(false, tr("Retune failed: %1").arg(QString::fromStdString(done->errorText.front())));
        return;
    }
    // die Schicht, aus der gestimmt wurde — sie kann inzwischen woanders stehen oder andere Werte tragen
    bool found = false;
    change([&](Instrument& i) {
        for (Layer& s : i.layers)
        {
            if (!isCoreLayer(s) || s.coreName.toStdString() != done->core || !(s.coreValues == done->previous)) continue;
            s.coreValues = done->after;
            found = true;
        }
    });
    m_coreView->setTuning(false, found ? tr("Tuned values fit") : tr("The values changed while retuning — the result was dropped"));
}

void InstrumentCreator::cancelTuning()
{
    if (m_tuning == nullptr) return;
    m_tuning->cancel.store(true);
    m_coreView->setTuning(true, tr("Cancelling..."));
}

void InstrumentCreator::finishTuning()
{
    if (m_tuning == nullptr) return;
    m_tuning->cancel.store(true);
    if (m_tuning->thread.joinable()) m_tuning->thread.join();
    m_tuning.reset();
    m_tuningDoneTimer->stop();
}

void InstrumentCreator::waitForTuning()
{
    while (m_tuning != nullptr)
    {
        if (!m_tuning->done.load()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        checkTuning();
    }
}

Pattern InstrumentCreator::previewNotes(int totalHeight) const
{
    // Play at (31g): die Stufe als Lautstaerke der Noten — nur mit einer Kern-Schicht, wie der Regler
    const bool withCore = std::any_of(m_instrument.layers.begin(), m_instrument.layers.end(), isCoreLayer);
    const double loudness = withCore ? core_models::velocityFactor(m_playVelocityLevel) : 1.0;
    Pattern notes;
    notes.art = PatternKind::Instrument;
    const StringSet& strings = m_instrument.strings;
    applyDefaults(notes, strings);  // Strum und String choice, wie ein neues Muster dieses Instruments
    Note note{0, 1, totalHeight, loudness};
    const PlayAs as = strings.isStringInstrument() ? m_playAs : PlayAs::Normal;
    switch (as)
    {
    case PlayAs::Chord:
        // die leeren Saiten, jede auf ihrer
        for (int s = 0; s < strings.count(); ++s)
            notes.notes.push_back(Note{0, 1, strings.openNote[static_cast<std::size_t>(s)] + strings.capo, loudness, s});
        return notes;
    case PlayAs::Up:
        notes.strokes.push_back(Stroke{0, StrokeKind::Up});
        break;
    case PlayAs::PalmMute:
        note.articulations = kPalmMute;
        break;
    case PlayAs::Tapping:
        note.articulations = kTapping;
        break;
    case PlayAs::Harmonic:
        note.articulations = kHarmonic;
        break;
    case PlayAs::HammerOn:
    case PlayAs::Slide:
        // ein Ganzton darunter angeschlagen, nach einem Achtel der Ton — auf derselben Saite (25b)
        if (totalHeight - 2 < kPitchMin) break;
        notes.notes.push_back(Note{0, 2, totalHeight - 2, loudness});
        note = Note{2, 4, totalHeight, loudness};
        note.articulations = as == PlayAs::HammerOn ? kLegato : kSlide;
        break;
    case PlayAs::Bend:
        // ein Ganzton darunter angeschlagen und hinauf gebogen: die Kurve *Bend*, full
        if (totalHeight - 2 < kPitchMin) break;
        note = Note{0, 4, totalHeight - 2, loudness};
        note.bend = bendTemplate(BendTemplate::Bend, 2.0);
        break;
    case PlayAs::Normal:
        break;
    }
    notes.notes.push_back(note);
    return notes;
}

void InstrumentCreator::closeEvent(QCloseEvent* event)
{
    if (changed())
    {
        const QMessageBox::StandardButton choice = QMessageBox::question(
            this, tr("Instrument"), tr("The instrument '%1' has unsaved changes.").arg(m_instrument.title),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel)
        {
            event->ignore();
            return;
        }
        if (choice == QMessageBox::Save)
        {
            if (m_file.isEmpty())
                (void)askForName();  // eine eigene Kopie unter einem Namen (Stufe 14b)
            else
                (void)save();
            if (changed())  // abgebrochen oder nicht geschrieben: das Fenster bleibt
            {
                event->ignore();
                return;
            }
        }
        else
        {
            m_instrument = m_preset;
            m_selected = std::min(m_selected, static_cast<int>(m_instrument.layers.size()) - 1);
        }
    }
    if (isTuning())
    {
        finishTuning();
        m_coreView->setTuning(false);
    }
    QWidget::closeEvent(event);
}

void InstrumentCreator::showList()
{
    // die Zeilen an Ort und Stelle nachziehen: die Liste meldet gerade
    // vielleicht selbst einen Haken, ihre Eintraege muessen bleiben
    const QSignalBlocker rest(m_list);
    const int number = static_cast<int>(m_instrument.layers.size());
    while (m_list->count() > number) delete m_list->takeItem(m_list->count() - 1);
    while (m_list->count() < number)
    {
        auto* entry = new QListWidgetItem(m_list);
        entry->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    }
    for (int slot = 0; slot < number; ++slot)
    {
        const Layer& s = m_instrument.layers[static_cast<std::size_t>(slot)];
        QListWidgetItem* entry = m_list->item(slot);
        // „~“ (S-L13 a): die Schicht folgt in einem Legato der Saite
        const bool follows = m_instrument.strings.isStringInstrument() && layerFollowsString(s);
        // eine Kern-Schicht (34d) nennt ihren Kern: „1 Hammer string · Core Grand piano“
        const QString was = isCoreLayer(s) ? tr("Core %1").arg(CoreView::coreTitle(s))
                                              : m_waveform->itemText(m_waveform->findData(static_cast<int>(s.oscillation)));
        entry->setText(tr("%1 · %2%3\nLevel %4 % · %5%6 st")
                             .arg(layerTitle(s, slot), was, follows ? QStringLiteral(" ~") : QString())
                             .arg(rounded(s.loudness * 100.0))
                             .arg(s.offsetSemitones > 0 ? QStringLiteral("+") : QString())
                             .arg(s.offsetSemitones));
        // ohne eigenen Tooltip zeigt die Liste ihren
        entry->setToolTip(follows ? m_list->toolTip() + QLatin1Char('\n') + tr("~ follows the string in a legato and a bend") : QString());
        entry->setCheckState(s.an ? Qt::Checked : Qt::Unchecked);
        // die Farbe der Schicht (F1 a): ihre eigene oder die abgeleitete
        const QColor color = layerColor(m_instrument, slot);
        QPixmap point(12, 12);
        point.fill(Qt::transparent);
        {
            QPainter p(&point);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(QRectF(1.0, 1.0, 10.0, 10.0));
        }
        entry->setIcon(QIcon(point));
        entry->setData(Qt::UserRole, color.name(QColor::HexRgb));
    }
    m_list->setCurrentRow(m_selected);
    const bool slotFree = number < kLayersMax;
    m_new->setEnabled(slotFree);
    m_newFrom->setEnabled(slotFree);
    m_duplicate->setEnabled(slotFree);
    m_removeButton->setEnabled(number > 1);
    m_up->setEnabled(m_selected > 0);
    m_down->setEnabled(m_selected < number - 1);
}

Instrument InstrumentCreator::forImage(bool selectedOnly) const
{
    Instrument image = m_instrument;
    if (selectedOnly)
    {
        image.layers = {layer()};
        image.layers[0].an = true;
    }
    for (Layer& s : image.layers)
    {
        s.voices = 1;
        s.vibratoCent = 0.0;
        s.pitchStartHt = 0.0;  // ohne Pitch sweep: das Bild zeigt den Ton, auf dem die Note ankommt
    }
    return image;
}

void InstrumentCreator::measureDistance()
{
    m_measurementTimer->stop();
    showDistance(rememberedDistanceToReference(m_instrument, kLevelRate));
}

void InstrumentCreator::startMeasurement()
{
    m_measurementTimer->stop();
    // Gemerktes sofort; was nicht messbar ist, ist nie gemerkt und braucht keinen Thread
    if (const auto remembered = rememberedDistance(m_instrument, kLevelRate))
    {
        showDistance(*remembered);
        return;
    }
    if (!levelMeasurable(m_instrument))
    {
        showDistance(std::nullopt);
        return;
    }
    if (m_measurement != nullptr) return;  // laeuft: danach sieht `sieheNachMessung`, ob das Instrument noch so ist
    m_distance.reset();
    m_match->setEnabled(false);
    m_distanceRow->setText(tr("Measuring loudness..."));
    m_distanceRow->setStyleSheet(QString());
    m_distanceRow->setEnabled(false);
    m_measurement = std::make_unique<Measurement>();
    Measurement* measurement = m_measurement.get();
    measurement->fingerprint = instrumentFingerprint(m_instrument);
    measurement->thread = std::thread([measurement, instrument = m_instrument] {
        measurement->result = rememberedDistanceToReference(instrument, kLevelRate);
        measurement->done.store(true);
    });
    m_measurementDoneTimer->start();
}

void InstrumentCreator::checkMeasurement()
{
    if (m_measurement == nullptr || !m_measurement->done.load()) return;
    if (m_measurement->thread.joinable()) m_measurement->thread.join();
    const bool unchanged = m_measurement->fingerprint == instrumentFingerprint(m_instrument);
    const std::optional<double> result = m_measurement->result;
    m_measurement.reset();
    m_measurementDoneTimer->stop();
    if (unchanged)
        showDistance(result);
    else
        startMeasurement();  // inzwischen geaendert: das Instrument, wie es jetzt ist
}

void InstrumentCreator::waitForDistance()
{
    while (m_measurement != nullptr)
    {
        if (m_measurement->thread.joinable()) m_measurement->thread.join();
        checkMeasurement();
    }
}

void InstrumentCreator::showDistance(const std::optional<double>& distance)
{
    m_distance = distance;
    m_match->setEnabled(m_distance.has_value() && std::abs(*m_distance) > 0.05);
    if (!m_distance)
    {
        m_distanceRow->setText(m_instrument.art == QLatin1String("drums")
                                    ? tr("Drums follow the kits")
                                    : tr("Loudness not measured — a sample is not loaded"));
        m_distanceRow->setStyleSheet(QString());
        m_distanceRow->setEnabled(true);
        return;
    }
    const double a = *m_distance;
    if (std::abs(a) <= kReferenceToleranceDb)
    {
        m_distanceRow->setText(tr("as loud as the other instruments"));
        m_distanceRow->setStyleSheet(QString());
        m_distanceRow->setEnabled(false);
        return;
    }
    m_distanceRow->setEnabled(true);
    m_distanceRow->setText(a > 0.0 ? tr("%1 dB louder than the other instruments").arg(a, 0, 'f', 1)
                                    : tr("%1 dB quieter than the other instruments").arg(-a, 0, 'f', 1));
    m_distanceRow->setStyleSheet(QStringLiteral("color: #d9a43a;"));
}

bool InstrumentCreator::match()
{
    const std::optional<double> loudness = volumeAtReference(m_instrument, kLevelRate);
    if (!loudness || std::abs(*loudness - m_instrument.loudness) < 1e-9) return false;
    change([&loudness](Instrument& i) { i.loudness = *loudness; });
    measureDistance();
    return true;
}

bool InstrumentCreator::askForLevel()
{
    measureDistance();
    if (!m_distance || std::abs(*m_distance) <= kReferenceToleranceDb) return true;
    QMessageBox prompt(this);
    prompt.setObjectName(QStringLiteral("creatorLevelQuestion"));
    prompt.setWindowTitle(tr("Save instrument"));
    prompt.setIcon(QMessageBox::Question);
    prompt.setText(*m_distance > 0.0
                      ? tr("%1 is %2 dB louder than the other instruments. Match its level before saving?")
                            .arg(m_instrument.title)
                            .arg(*m_distance, 0, 'f', 1)
                      : tr("%1 is %2 dB quieter than the other instruments. Match its level before saving?")
                            .arg(m_instrument.title)
                            .arg(-*m_distance, 0, 'f', 1));
    QPushButton* matchAction = prompt.addButton(tr("Match and save"), QMessageBox::AcceptRole);
    matchAction->setObjectName(QStringLiteral("creatorLevelMatchSave"));
    QPushButton* keep = prompt.addButton(tr("Save as it is"), QMessageBox::DestructiveRole);
    keep->setObjectName(QStringLiteral("creatorLevelKeep"));
    QPushButton* cancel = prompt.addButton(QMessageBox::Cancel);
    prompt.setDefaultButton(matchAction);
    (void)lumi::ui::fuehreDialogAus(prompt);
    const QAbstractButton* selected = prompt.clickedButton();
    if (selected == nullptr || selected == cancel) return false;
    if (selected == matchAction) (void)match();
    return true;
}

void InstrumentCreator::showAll()
{
    if (m_measurementTimer != nullptr) m_measurementTimer->start();  // 27f: kurz nach der letzten Aenderung messen
    setWindowTitle(tr("Instrument: %1").arg(m_instrument.title) + (changed() ? QStringLiteral(" *") : QString()));
    if (!m_title->hasFocus() || m_title->text().trimmed().isEmpty()) m_title->setText(m_instrument.title);
    m_originRow->setText(m_origin);
    m_originRow->setToolTip(m_file.isEmpty() ? QString() : QDir::toNativeSeparators(m_file));
    m_undoStack->setEnabled(changed());
    m_keys->setPlayable(corePlayableKeys(m_instrument));  // NT1 a: stumme Tasten des Kerns schraffiert
    // Save ist waehlbar, sobald etwas geaendert ist (Stufe 14b): bei einem
    // mitgelieferten fragt es nach dem Namen der eigenen Kopie
    m_save->setEnabled(changed());
    m_save->setToolTip(m_file.isEmpty()
                                ? tr("Save your copy to My files under a name — the built-in instrument stays as it is")
                                : QDir::toNativeSeparators(m_file));
    {
        const QSignalBlocker rest(m_art);
        m_art->setCurrentIndex(m_art->findData(validKind(m_instrument.art)));
    }
    if (!m_genres->hasFocus()) m_genres->setText(m_instrument.genres.join(QStringLiteral(", ")));
    if (!m_description->hasFocus()) m_description->setText(m_instrument.description);
    // 34k-8f (Skizze gebilligt S240): spielt ein Kern die Saiten, nennt die Zeile Tuning ihn und sperrt seinen Satz
    {
        QString core;
        if (stringsFromCore(m_instrument))
            for (const Layer& s : m_instrument.layers)
                if (corePlaysStrings(s))
                {
                    core = CoreView::coreTitle(s);
                    break;
                }
        m_stringRow->setFromCore(core);
    }
    m_stringRow->showState(m_instrument.strings);
    m_strumRow->showState(m_instrument.strings.strum);
    m_strumRow->setVisible(m_instrument.strings.isStringInstrument());
    {
        const QSignalBlocker rest(m_noises);
        m_noises->setChecked(m_instrument.keyboard && m_instrument.keyboard->noises != KeyNoises::None);
        m_noises->setVisible(m_instrument.keyboard && m_instrument.keyboard->right == PedalArt::Sustain);
    }
    m_playAsRow->setVisible(m_instrument.strings.isStringInstrument());
    m_selected = std::clamp(m_selected, 0, static_cast<int>(m_instrument.layers.size()) - 1);
    const Layer& selected = layer();
    // eine andere Schicht beginnt bei Source; einen Baustein, den es nicht mehr gibt, auch
    // eine Kern-Schicht (34d) hat Core, Body, Level — keine Bausteine
    const bool core = isCoreLayer(selected);
    if (m_selected != m_positionFor || m_position >= static_cast<int>(selected.series.size()) || (core && m_position >= 0) ||
        (m_position < 0 && m_position != kPositionLevel && !(withBody(selected) && m_position == kPositionBody)))
        m_position = kPositionSource;
    m_positionFor = m_selected;
    {
        const QSignalBlocker rest(m_total);
        const int tenths = tenthsFromLoudness(m_instrument.loudness);
        m_total->setValue(tenths);
        m_totalValue->setText(tenths <= kTotalMinTenths ? QStringLiteral("−∞ dB")
                                                           : QStringLiteral("%1%2 dB")
                                                                 .arg(tenths > 0 ? QStringLiteral("+") : QString())
                                                                 .arg(tenths / 10.0, 0, 'f', 1));
    }
    showList();
    m_layerHeader->setText(tr("Layer %1").arg(m_selected + 1));
    if (!m_layerName->hasFocus()) m_layerName->setText(selected.name);
    m_layerName->setPlaceholderText(tr("Layer %1").arg(m_selected + 1));
    m_legend->setVisible(m_instrument.layers.size() > 1);
    m_selectionOnly->setEnabled(m_instrument.layers.size() > 1);
    {
        const QSignalBlocker rest(m_waveform);
        m_waveform->setCurrentIndex(m_waveform->findData(static_cast<int>(selected.oscillation)));
    }
    // --- nur Sample: die Datei, der Grundton, und die drei Stellen reichen so weit wie die Aufnahme
    const bool sample = selected.oscillation == Oscillation::Sample;
    if (sample)
    {
        const double lengthMs = sampleLengthMs();
        const QString file = sampleFile(selected.sample);
        QString text = tr("(none)");
        if (!selected.sample.isEmpty())
        {
            if (file.isEmpty() || !QFileInfo::exists(file))
                text = tr("%1 (not found)").arg(sampleTitle(selected.sample));
            else
            {
                text = QFileInfo(file).fileName();
                if (lengthMs > 0.0) text += QStringLiteral(" · %1 s").arg(lengthMs / 1000.0, 0, 'f', 1);
                if (isOwnSample(selected.sample)) text += tr(" · My samples");
                if (isBundledSound(selected.sample)) text += tr(" · built-in");
            }
        }
        m_sampleName->setText(text);
        m_sampleName->setToolTip(file.isEmpty() ? QString() : QDir::toNativeSeparators(file));
        // Edit... (Stufe 17b): nur, wenn es etwas zu oeffnen gibt
        m_sampleEdit->setEnabled(lengthMs > 0.0);
        {
            const QSignalBlocker rest(m_rootNote);
            m_rootNote->setCurrentIndex(m_rootNote->findData(std::clamp(selected.rootNote, 0, 127)));
        }
        {
            const QSignalBlocker rest(m_loopCheckBox);
            m_loopCheckBox->setChecked(selected.loop);
            m_loopCheckBox->setEnabled(lengthMs > 0.0);
        }
        const int to = std::max(1, rounded(lengthMs));
        for (const std::size_t slot : {m_controlStart, m_controlFrom, m_controlTo})
        {
            const QSignalBlocker rest(m_controls[slot].slider);
            m_controls[slot].slider->setRange(0, to);
            m_controls[slot].slider->setEnabled(lengthMs > 0.0 && (slot == m_controlStart || selected.loop));
        }
    }
    for (Control& r : m_controls)
    {
        // den Regler nur setzen, wenn er etwas anderes zeigt, als der Wert verlangt —
        // ein Wert zwischen zwei Stellungen bleibt, bis jemand am Regler zieht
        const QSignalBlocker rest(r.slider);
        r.slider->setValue(std::clamp(r.read(selected), r.slider->minimum(), r.slider->maximum()));
        r.value->setText(r.text(selected));
    }
    // erst alles in den Gruppen zeigen — dann blendet aus, was die Schwingung nicht kennt,
    // und zuletzt, was eingeklappt ist (`klappeGruppen`)
    for (int i = 0; i < m_grid->count() && !m_groups.empty(); ++i)
    {
        int row = 0;
        int column = 0;
        int high = 0;
        int maxWidth = 0;
        m_grid->getItemPosition(i, &row, &column, &high, &maxWidth);
        if (QWidget* part = m_grid->itemAt(i)->widget(); part != nullptr && row >= m_groups.front().row)
            part->setVisible(true);
    }
    // was die Schwingung nicht kennt, bleibt weg
    const bool stringIndex = selected.oscillation == Oscillation::String;
    const bool sinus = selected.oscillation == Oscillation::Sinus;
    const auto showState = [this](std::size_t slot, bool an) {
        Control& r = m_controls[slot];
        r.name->setVisible(an);
        r.slider->setVisible(an);
        r.value->setVisible(an);
    };
    // Rauschen (Stufe 11d) hat keine Tonhoehe: Voices, Detune, Vibrato und Pitch sweep fehlen
    const bool whiteNoise = selected.oscillation == Oscillation::WhiteNoise;
    for (const std::size_t slot : m_notString) showState(slot, !stringIndex);
    for (const std::size_t slot : m_notSample) showState(slot, !stringIndex && !sample && !whiteNoise);
    for (const std::size_t slot : m_sineOnly) showState(slot, sinus);
    for (const std::size_t slot : m_sampleOnly) showState(slot, sample);
    for (const std::size_t slot : m_pitchSweepOnly) showState(slot, !stringIndex && !whiteNoise);
    // --- nur Shape (Stufe 19e): die Form, ihre Konturen, die vier Regler und die zwei Haken
    const bool form = selected.oscillation == Oscillation::Form;
    for (const std::size_t slot : m_shapeOnly) showState(slot, form);
    for (QWidget* part : m_shapeRows) part->setVisible(form);
    if (form)
    {
        readShape(selected.form);
        m_formName->setText(selected.form.isEmpty() ? tr("(none)")
                            : !m_shapeFound        ? tr("%1 (not found)").arg(selected.form)
                                                     : m_shapeDrawing.title);
        m_formName->setToolTip(shape::isContourFile(selected.form) ? QDir::toNativeSeparators(selected.form) : selected.form);
        m_shapeEdit->setEnabled(m_shapeFound);
        m_shapeEdit->setToolTip(m_shapeFound ? tr("Draw, move and order the contours of this shape and save it")
                                                    : tr("The shape of this layer is not found — choose one with Browse..."));
        const QSignalBlocker rest(m_shapeContour);
        m_shapeContour->clear();
        m_shapeContour->addItem(tr("All, one path"), 0);
        for (std::size_t n = 0; n < m_shapeDrawing.contours.size(); ++n)
        {
            const shape::Contour& k = m_shapeDrawing.contours[n];
            m_shapeContour->addItem(QStringLiteral("%1 %2").arg(n + 1).arg(k.name.isEmpty() ? tr("Contour") : k.name), k.id);
        }
        int slot = m_shapeContour->findData(selected.shapeContour);
        if (slot < 0)
        {
            // die Kontur gibt es in dieser Form nicht (mehr): die Schicht schweigt, das steht da
            m_shapeContour->addItem(tr("Contour %1 (missing)").arg(selected.shapeContour), selected.shapeContour);
            slot = m_shapeContour->count() - 1;
        }
        m_shapeContour->setCurrentIndex(slot);
        const QSignalBlocker stereoBlocker(m_formStereo);
        const QSignalBlocker reverseBlocker(m_shapeBackward);
        m_formStereo->setChecked(selected.stereoXY);
        m_shapeBackward->setChecked(selected.backward);
    }
    // ohne Weg gibt es keine Zeit zu stellen
    m_controls[m_controlSweepTime].slider->setEnabled(rounded(selected.pitchStartHt) != 0);
    // der gewaehlte Filter (Stufe 11e, 16c): die Saite hat keinen; steht Cutoff auf „open", ist nichts zu stellen
    const LayerFilter* const filter = selectedFilter(selected);
    {
        const QSignalBlocker rest(m_filterArt);
        m_filterArt->setCurrentIndex(m_filterArt->findData(static_cast<int>(filter != nullptr ? filter->art : FilterArt::LowPass)));
    }
    m_filterArtName->setVisible(!stringIndex);
    m_filterArt->setVisible(!stringIndex);
    m_filterArt->setEnabled(filter != nullptr && filter->partial > 0.0);
    m_controls[m_controlResonance].slider->setEnabled(filter != nullptr && filter->partial > 0.0);
    for (QWidget* part : m_sampleRows) part->setVisible(sample);
    {
        // Detect: das Ergebnis gilt fuer die Schicht und die Aufnahme, an der gemessen wurde
        const bool hasMeasurement = sample && !m_measuredFor.isEmpty() && m_measuredFor == measurementKey();
        m_detect->setEnabled(sample && sampleLengthMs() > 0.0);
        m_detectText->setVisible(hasMeasurement);
        m_detectApply->setVisible(hasMeasurement && m_measured.found);
        if (hasMeasurement)
            m_detectText->setText(m_measured.found ? tr("Detected: %1").arg(fundamentalText(m_measured))
                                                      : tr("No clear pitch found"));
        m_reference->setVisible(sample);
    }
    m_vibratoTitle->setVisible(!stringIndex && !sample && !whiteNoise);  // eine Ueberschrift ohne Regler darunter bleibt weg
    // --- die Saite (Stufe 23e): Model bei jeder Saite; bei Classic nur Damping, sonst die
    // Gruppen String und Body
    const bool physics = stringIndex && selected.stringModel != StringModel::Classic;
    for (QWidget* part : m_modelRow) part->setVisible(stringIndex);
    {
        const QSignalBlocker rest(m_stringModel);
        m_stringModel->setCurrentIndex(m_stringModel->findData(static_cast<int>(selected.stringModel)));
    }
    showState(m_damping, stringIndex && !physics);
    m_stringTitle->setVisible(physics);
    m_bodyTitle->setVisible(physics);
    m_stringImage->setVisible(physics);
    m_stringImage->set(selected.pluckPosition, scaleLengthOf(m_instrument.strings), {selected.pickupNeck, selected.pickupBridge},
                        selected.stringModel == StringModel::Waveguide);
    for (const std::size_t slot : m_physicsOnly) showState(slot, physics);
    for (QWidget* part : m_bodyRow) part->setVisible(physics);
    {
        const QSignalBlocker rest(m_body);
        m_body->setCurrentIndex(m_body->findData(static_cast<int>(selected.body)));
    }
    // ohne Korpus gibt es nichts zu mischen
    m_controls[m_controlBodyAmount].slider->setEnabled(selected.body != BodyKind::None);
    // --- In a legato (Stufe 25c-4, S-L13 a): die Saite folgt immer, die Zeile zeigt es grau
    {
        const QSignalBlocker rest(m_legatoSelection);
        m_legatoSelection->setItemText(1, physics ? tr("Follow string (always)") : tr("Follow string"));
        m_legatoSelection->setCurrentIndex(physics || selected.followsString ? 1 : 0);
        m_legatoSelection->setEnabled(!physics);
        m_legatoHint->setText(physics                  ? tr("The string itself carries the legato")
                                 : selected.followsString ? tr("Goes with the string as one tone: jumps, glides and bends with it")
                                                        : tr("Each joined note plays this layer anew; a bend leaves it as it is"));
    }
    // --- Playing (Stufe 24d): bei Extended KS und Waveguide, und nur mit Tuning (S-W5 a)
    const bool play = physics && m_instrument.strings.isStringInstrument();
    m_playTitle->setVisible(play);
    for (const std::size_t slot : m_playOnly) showState(slot, play);
    for (QWidget* part : m_playHints) part->setVisible(play);
    // --- Pickups, nur bei Waveguide (Nachtrag S-U3 a)
    const bool waveguide = stringIndex && selected.stringModel == StringModel::Waveguide;
    m_pickupTitle->setVisible(waveguide);
    for (QWidget* part : m_pickupRows) part->setVisible(waveguide);
    for (const std::size_t slot : m_waveguideOnly) showState(slot, waveguide);
    if (waveguide)
    {
        const std::array<const Pickup*, 2> pickup = {&selected.pickupNeck, &selected.pickupBridge};
        const auto magnetic = [](PickupKind art) { return art == PickupKind::SingleCoil || art == PickupKind::Humbucker; };
        QStringList resonances;
        for (std::size_t slot = 0; slot < 2; ++slot)
        {
            const Pickup& a = *pickup[slot];
            {
                const QSignalBlocker rest(m_pickupKind[slot]);
                m_pickupKind[slot]->setCurrentIndex(m_pickupKind[slot]->findData(static_cast<int>(a.art)));
            }
            {
                const QSignalBlocker rest(m_pickupPlacement[slot]);
                m_pickupPlacement[slot]->setMaximum(scaleLengthOf(m_instrument.strings));
                m_pickupPlacement[slot]->setValue(a.mmFromBridge);
            }
            // ein Piezo sitzt unter dem Steg, None hat keine Lage: die Position ist grau
            m_pickupPlacement[slot]->setEnabled(magnetic(a.art));
            if (magnetic(a.art))
                resonances << tr("%1 ≈ %2 kHz")
                                  .arg(slot == 0 ? tr("neck") : tr("bridge"))
                                  .arg(pickupResonance(a.art, selected.cablePf).hz / 1000.0, 0, 'f', 1);
        }
        // steht ein Platz auf None, klingt der andere — dann gibt es nichts zu waehlen
        const bool both = selected.pickupNeck.art != PickupKind::None && selected.pickupBridge.art != PickupKind::None;
        for (QAbstractButton* button : m_pickupSelection->buttons())
        {
            button->setEnabled(both);
            button->setToolTip(both ? tr("Which pickup sounds: neck, both (half each) or bridge")
                                    : tr("Only one place has a pickup — it sounds on its own"));
        }
        if (QAbstractButton* button = m_pickupSelection->button(static_cast<int>(selected.pickupSelection)))
        {
            const QSignalBlocker rest(m_pickupSelection);
            button->setChecked(true);
        }
        m_controls[m_waveguideOnly.front()].slider->setEnabled(!resonances.isEmpty());
        m_resonanceText->setText(resonances.isEmpty() ? tr("Cable works only with a single coil or humbucker")
                                                     : tr("Resonance: %1").arg(resonances.join(QStringLiteral(" · "))));
    }
    showPath();
    foldGroups();
    // --- eine Kern-Schicht (34d, FU3 a): Core und Body zeigen die Ansicht, Level die Regler wie jede Schicht
    const bool view = core && m_position != kPositionLevel;
    m_scrollArea->setVisible(!view);
    m_coreView->setVisible(view);
    m_velocityLevelRow->setVisible(std::any_of(m_instrument.layers.begin(), m_instrument.layers.end(), isCoreLayer));
    m_positionTitle->setVisible(!view);  // die Ansicht traegt ihren eigenen Kopf („Core · Hammer string“)
    if (view)
    {
        const auto slot = static_cast<std::size_t>(m_selected);
        m_coreView->setTemplate(slot < m_preset.layers.size() ? std::optional<Layer>(m_preset.layers[slot]) : std::nullopt);
        m_coreView->showState(selected, m_position == kPositionBody ? CoreView::Part::Body : CoreView::Part::Core);
    }
    m_coreView->curveField()->setVisible(view && m_coreView->curveOpen());
    m_unmeasured->setVisible(std::any_of(m_instrument.layers.begin(), m_instrument.layers.end(),
                                         [](const Layer& s) { return CoreView::isUnmeasured(s); }));
    showImages();
}

// --- Repeat note (Wunsch Patrik S116) ---------------------------------------------

void InstrumentCreator::setRepeat(bool an)
{
    {
        const QSignalBlocker rest(m_repeat);
        m_repeat->setChecked(an);
    }
    if (an == m_repeatTimer->isActive()) return;
    if (!an)
    {
        m_repeatTimer->stop();
        m_keys->setSelected(-1);  // hervorgehoben ist die Taste nur, solange es laeuft
        return;
    }
    m_keys->setSelected(m_repeatPitch);
    m_repeatTimer->start(repeatMs());
    (void)audition(m_repeatPitch);  // gleich, nicht erst nach dem ersten Abstand
}

bool InstrumentCreator::isRepeating() const
{
    return m_repeatTimer->isActive();
}

void InstrumentCreator::setBeatMs(double ms)
{
    if (!std::isfinite(ms) || ms <= 0.0) return;
    m_beatMs = ms;
    if (isRepeating()) m_repeatTimer->setInterval(repeatMs());
}

void InstrumentCreator::setRepeatBeats(int beats)
{
    const int index = m_repeatInterval->findData(beats);
    if (index < 0) return;  // nur, was die Auswahl nennt
    m_repeatBeats = beats;
    {
        const QSignalBlocker rest(m_repeatInterval);
        m_repeatInterval->setCurrentIndex(index);
    }
    if (isRepeating()) m_repeatTimer->setInterval(repeatMs());
}

int InstrumentCreator::repeatMs() const
{
    return std::max(250, rounded(m_repeatBeats * m_beatMs));
}

void InstrumentCreator::hideEvent(QHideEvent* event)
{
    setRepeat(false);
    QWidget::hideEvent(event);
}

bool InstrumentCreator::eventFilter(QObject* object, QEvent* event)
{
    // ein Klick auf den Farbpunkt einer Schicht: die Farbwahl
    if (m_list != nullptr && object == m_list->viewport() && event->type() == QEvent::MouseButtonPress)
    {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (QListWidgetItem* entry = m_list->itemAt(mouse->position().toPoint());
            entry != nullptr && mouse->button() == Qt::LeftButton && colorDotRect(m_list->row(entry)).contains(mouse->position().toPoint()))
        {
            showColorMenu(m_list->row(entry), m_list->viewport()->mapToGlobal(mouse->position().toPoint()));
            return true;
        }
    }
    // im rollenden Feld gehoert das Mausrad dem Rollen: der Regler nimmt es nicht, das Ereignis
    // geht an das Feld weiter
    if (event->type() == QEvent::Wheel && m_scrollArea != nullptr)
        if (const auto* part = qobject_cast<QWidget*>(object); part != nullptr && m_scrollArea->widget()->isAncestorOf(part))
        {
            event->ignore();
            return true;
        }
    return QWidget::eventFilter(object, event);
}

// --- Gruppen ein- und ausklappen (Wunsch Patrik S116) ---------------------------

void InstrumentCreator::foldGroups()
{
    for (std::size_t g = 0; g < m_groups.size(); ++g)
    {
        const Group& group = m_groups[g];
        group.header->setArrowType(group.zu ? Qt::RightArrow : Qt::DownArrow);
        if (!group.zu) continue;
        // ihre Zeilen: bis zur naechsten Ueberschrift, die letzte bis ans Ende des Gitters
        const int to = group.end >= 0 ? group.end : g + 1 < m_groups.size() ? m_groups[g + 1].row : m_grid->rowCount();
        for (int i = 0; i < m_grid->count(); ++i)
        {
            int row = 0;
            int column = 0;
            int high = 0;
            int maxWidth = 0;
            m_grid->getItemPosition(i, &row, &column, &high, &maxWidth);
            if (QWidget* part = m_grid->itemAt(i)->widget(); part != nullptr && row > group.row && row < to)
                part->setVisible(false);
        }
    }
    showPosition();
    // Das rollende Feld behaelt die Hoehe, die seine Zeilen brauchen: sonst drueckte das Fenster
    // sie zusammen, bevor der Rollbalken kaeme (im Bild aus dem Test gesehen).
    if (m_scrollArea != nullptr)
    {
        m_grid->invalidate();
        m_scrollArea->widget()->setMinimumHeight(m_grid->sizeHint().height());
    }
}

bool InstrumentCreator::groupClosed(const QString& key) const
{
    for (const Group& group : m_groups)
        if (group.key == key) return group.zu;
    return false;
}

void InstrumentCreator::setGroupClosed(const QString& key, bool zu)
{
    for (Group& group : m_groups)
    {
        if (group.key != key || group.zu == zu) continue;
        group.zu = zu;
        if (groupsRemembered()) QSettings().setValue(QLatin1String(kGroupCollapsed) + key, zu);
        showAll();
        return;
    }
}

void InstrumentCreator::setRememberGroups(bool an)
{
    groupsRemembered() = an;
}

// =============================================================================
// Signal path (Stufe 16c; Skizze gebilligt, Patrik S118, Entscheid S1 a)
// =============================================================================

const LayerFilter* InstrumentCreator::selectedFilter(const Layer& layer) const
{
    if (m_position < 0 || m_position >= static_cast<int>(layer.series.size())) return nullptr;
    return std::get_if<LayerFilter>(&layer.series[static_cast<std::size_t>(m_position)]);
}

LayerFilter* InstrumentCreator::selectedFilter(Layer& layer) const
{
    if (m_position < 0 || m_position >= static_cast<int>(layer.series.size())) return nullptr;
    return std::get_if<LayerFilter>(&layer.series[static_cast<std::size_t>(m_position)]);
}

const LayerDrive* InstrumentCreator::selectedDrive(const Layer& layer) const
{
    if (m_position < 0 || m_position >= static_cast<int>(layer.series.size())) return nullptr;
    return std::get_if<LayerDrive>(&layer.series[static_cast<std::size_t>(m_position)]);
}

LayerDrive* InstrumentCreator::selectedDrive(Layer& layer) const
{
    if (m_position < 0 || m_position >= static_cast<int>(layer.series.size())) return nullptr;
    return std::get_if<LayerDrive>(&layer.series[static_cast<std::size_t>(m_position)]);
}

const InstrumentCreator::Section& InstrumentCreator::selectedSection() const
{
    if (m_position == kPositionLevel) return m_levelRows;
    // eine Kern-Schicht (34d): Core und Body haben keine Regler im Gitter, sie zeigt die Ansicht
    static const Section kNone{};
    if (isCoreLayer(layer())) return kNone;
    const std::vector<LayerEffectBlock>& series = layer().series;
    if (m_position < 0 || m_position >= static_cast<int>(series.size())) return m_sourceRows;
    const LayerEffectBlock& effectBlock = series[static_cast<std::size_t>(m_position)];
    if (std::holds_alternative<LayerFilter>(effectBlock)) return m_filterRows;
    if (std::holds_alternative<LayerDrive>(effectBlock)) return m_driveRows;
    return m_envelopeRows;
}

void InstrumentCreator::selectPosition(int position)
{
    const int number = static_cast<int>(layer().series.size());
    const bool core = isCoreLayer(layer());
    const bool exists = position == kPositionLevel || (core ? position == kPositionBody && withBody(layer()) : position >= 0 && position < number);
    const int fresh = exists ? position : kPositionSource;
    if (fresh == m_position) return;
    m_position = fresh;
    showAll();
}

bool InstrumentCreator::paste(const LayerEffectBlock& effectBlock)
{
    const int number = static_cast<int>(layer().series.size());
    if (number >= kEffectBlocksMax) return false;
    if (isCoreLayer(layer())) return false;  // der Kern rechnet den ganzen Ton (34d): keine Bausteine
    // hinter dem gewaehlten: bei Source vorn, bei Level hinten
    const int slot = m_position == kPositionLevel ? number : m_position < 0 ? 0 : std::min(m_position + 1, number);
    m_position = slot;  // vor dem Aendern: die Anzeige soll schon den neuen zeigen
    changeLayer([&effectBlock, slot](Layer& s) { s.series.insert(s.series.begin() + slot, effectBlock); });
    return true;
}

bool InstrumentCreator::insertFilter()
{
    // ein neuer Filter soll zu hoeren sein: nicht offen
    return paste(LayerFilter{FilterArt::LowPass, 4.0, 0.0, 0.0});
}

bool InstrumentCreator::insertDrive()
{
    return paste(LayerDrive{0.3});
}

bool InstrumentCreator::moveEffectBlock(int from, int to)
{
    const int number = static_cast<int>(layer().series.size());
    if (from < 0 || from >= number || to < 0 || to >= number || isCoreLayer(layer())) return false;
    m_position = to;
    if (from == to)
    {
        showAll();
        return true;
    }
    const Instrument previous = m_instrument;
    changeLayer([from, to](Layer& s) {
        const LayerEffectBlock effectBlock = s.series[static_cast<std::size_t>(from)];
        s.series.erase(s.series.begin() + from);
        s.series.insert(s.series.begin() + to, effectBlock);
    });
    if (m_instrument == previous) showAll();  // zwei gleiche Bausteine getauscht: nur die Wahl wandert
    return true;
}

bool InstrumentCreator::shiftEffectBlock(int direction)
{
    if (m_position < 0) return false;
    const int target = m_position + (direction < 0 ? -1 : 1);
    if (target < 0 || target >= static_cast<int>(layer().series.size())) return false;
    return moveEffectBlock(m_position, target);
}

bool InstrumentCreator::removeEffectBlock()
{
    const std::vector<LayerEffectBlock>& series = layer().series;
    if (m_position < 0 || m_position >= static_cast<int>(series.size())) return false;
    if (std::holds_alternative<LayerEnvelope>(series[static_cast<std::size_t>(m_position)])) return false;
    const int slot = m_position;
    // danach ist gewaehlt, was an seinen Platz rueckt — oder der davor
    m_position = std::min(slot, static_cast<int>(series.size()) - 2);
    changeLayer([slot](Layer& s) { s.series.erase(s.series.begin() + slot); });
    return true;
}

void InstrumentCreator::showAddMenu(QPoint bottom)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("creatorAddBlockMenu"));
    connect(menu.addAction(tr("Filter")), &QAction::triggered, this, [this] { (void)insertFilter(); });
    connect(menu.addAction(tr("Drive")), &QAction::triggered, this, [this] { (void)insertDrive(); });
    // jede Schicht hat genau eine Envelope: sie steht da, laesst sich aber nicht noch einmal holen
    menu.addAction(tr("Envelope — already in the path"))->setEnabled(false);
    lumi::ui::zeigeMenue(menu, m_path->mapToGlobal(bottom));
}

void InstrumentCreator::showPath()
{
    const Layer& s = layer();
    // der Kasten nennt Pan nur neben der Mitte: „80 % · Pan L 20"
    const auto levelText = [&s] {
        QString level = QStringLiteral("%1 %").arg(rounded(s.loudness * 100.0));
        if (rounded(s.pan * 100.0) != 0) level += tr(" · Pan %1").arg(panText(s.pan));
        return level;
    };
    QString title = tr("Signal path — Layer %1").arg(m_selected + 1);
    if (!s.name.isEmpty()) title += QStringLiteral(" \"%1\"").arg(s.name);
    m_pathTitle->setText(title);
    if (isCoreLayer(s))
    {
        // Stufe 34d (FU3 a, §6a 1): Core statt Source, kein Envelope (der Kern rechnet den ganzen Ton), Body (FU1 a),
        // Level; + Add bleibt grau — eine Kern-Schicht traegt keine Bausteine
        std::vector<PathBox> boxes;
        boxes.push_back(PathBox{tr("Core"), CoreView::coreTitle(s), false, false,
                                    tr("The core computes the whole tone of this layer — its values, view only")});
        // Body nur, wo der Koerper ausserhalb des Kerns liegt (CK1 a; 34g: die Klassen 4 und 5 rechnen ihn selbst)
        const bool body = withBody(s);
        if (body)
            boxes.push_back(PathBox{tr("Body"), s.bodyRef.isEmpty() ? tr("none") : s.bodyRef.section(QLatin1Char(':'), -1),
                                        false, s.bodyRef.isEmpty(), tr("The resonance body the force of the core sounds through")});
        boxes.push_back(PathBox{tr("Level"), levelText(), false, false, tr("The level and the pan of this layer")});
        const int selected = m_position == kPositionLevel ? (body ? 2 : 1) : m_position == kPositionBody && body ? 1 : 0;
        m_path->setBoxes(std::move(boxes), selected, false, tr("+ Add"));
        m_positionTitle->setText(m_path->boxes()[static_cast<std::size_t>(selected)].title);
        m_moveEffectBlockLeft->setVisible(false);
        m_moveEffectBlockRight->setVisible(false);
        m_removeEffectBlock->setVisible(false);
        return;
    }
    const bool stringIndex = s.oscillation == Oscillation::String;
    const int number = static_cast<int>(s.series.size());
    std::vector<PathBox> boxes;
    // --- Source: die Schwingung, und ob die Note faellt oder steigt
    QString source = m_waveform->itemText(m_waveform->findData(static_cast<int>(s.oscillation)));
    if (const int st = rounded(s.pitchStartHt);
        st != 0 && s.pitchTimeMs > 0.0 && !stringIndex && s.oscillation != Oscillation::WhiteNoise)
        source += st > 0 ? QString::fromUtf8(" ↓ %1 st").arg(st) : QString::fromUtf8(" ↑ %1 st").arg(-st);
    // eine Saite nennt ihr Verfahren: „Plucked string · Waveguide" (Stufe 23e, §4)
    if (stringIndex) source += QString::fromUtf8(" · %1").arg(m_stringModel->itemText(m_stringModel->findData(static_cast<int>(s.stringModel))));
    // eine Shape-Schicht nennt ihre Form: „Shape · Heart"
    if (s.oscillation == Oscillation::Form && !s.form.isEmpty())
        source += QString::fromUtf8(" · %1").arg(m_shapeRead == s.form && m_shapeFound ? m_shapeDrawing.title : s.form);
    boxes.push_back(PathBox{tr("Source"), source, false, false, tr("What makes the tone: waveform, transpose, pitch sweep, vibrato")});
    for (const LayerEffectBlock& effectBlock : s.series)
    {
        if (const auto* filter = std::get_if<LayerFilter>(&effectBlock))
        {
            const QString art = m_filterArt->itemText(m_filterArt->findData(static_cast<int>(filter->art)));
            const bool open = filter->partial <= 0.0;
            boxes.push_back(PathBox{tr("Filter"),
                                        stringIndex   ? tr("skipped")
                                        : open ? tr("open")
                                                : QString::fromUtf8("%1 ×%2").arg(art).arg(filter->partial, 0, 'f', 1),
                                        false, stringIndex || open,
                                        stringIndex ? tr("A plucked string has no filter — this block is skipped") : QString()});
        }
        else if (const auto* drive = std::get_if<LayerDrive>(&effectBlock))
            boxes.push_back(PathBox{tr("Drive"),
                                        drive->value <= 0.0 ? tr("off") : QStringLiteral("%1 %").arg(rounded(drive->value * 100.0)),
                                        false, drive->value <= 0.0, QString()});
        else
            boxes.push_back(PathBox{tr("Envelope"), tr("Decay %1 ms").arg(rounded(s.decayMs)), true, false,
                                        tr("Where the envelope shapes the tone — every layer has exactly one. Drag it to move it")});
    }
    boxes.push_back(PathBox{tr("Level"), levelText(), false, false, tr("The level and the pan of this layer")});
    const bool full = number >= kEffectBlocksMax;
    const int selected = m_position == kPositionLevel ? number + 1 : m_position < 0 ? 0 : m_position + 1;
    m_path->setBoxes(std::move(boxes), selected, !full,
                      full ? tr("%1 of %1").arg(kEffectBlocksMax) : tr("+ Add"));

    // --- ueber den Reglern: wie der gewaehlte Kasten heisst, und was sich mit ihm tun laesst
    const bool effectBlock = m_position >= 0;
    const bool envelope = effectBlock && std::holds_alternative<LayerEnvelope>(s.series[static_cast<std::size_t>(m_position)]);
    m_positionTitle->setText(m_path->boxes()[static_cast<std::size_t>(selected)].title);
    m_moveEffectBlockLeft->setVisible(effectBlock);
    m_moveEffectBlockRight->setVisible(effectBlock);
    m_removeEffectBlock->setVisible(effectBlock);
    m_moveEffectBlockLeft->setEnabled(effectBlock && m_position > 0);
    m_moveEffectBlockRight->setEnabled(effectBlock && m_position + 1 < number);
    m_removeEffectBlock->setEnabled(effectBlock && !envelope);
    m_removeEffectBlock->setToolTip(envelope ? tr("The envelope stays in the path — every layer has exactly one")
                                     : tr("Remove the selected block from the path"));
}

void InstrumentCreator::showPosition()
{
    // im Gitter nur, was zum gewaehlten Kasten gehoert; was davor schon ausgeblendet wurde
    // (die Schwingung kennt es nicht, die Gruppe ist eingeklappt), bleibt weg
    const Section& selected = selectedSection();
    const int firstGroup = m_groups.empty() ? 0 : m_groups.front().row;
    for (int i = 0; i < m_grid->count(); ++i)
    {
        int row = 0;
        int column = 0;
        int high = 0;
        int maxWidth = 0;
        m_grid->getItemPosition(i, &row, &column, &high, &maxWidth);
        QWidget* part = m_grid->itemAt(i)->widget();
        if (part == nullptr) continue;
        const bool included = row >= selected.from && row < selected.to;
        if (!included)
            part->setVisible(false);
        else if (row < firstGroup)
            part->setVisible(true);  // vor der ersten Gruppe blendet sonst niemand ein
    }
    // In a legato wirkt nur auf Saiten (S-L13 a): ohne Tuning weg, auch im Kasten Source
    if (!m_instrument.strings.isStringInstrument())
        for (QWidget* part : m_legatoRows) part->setVisible(false);
}

// =============================================================================
// Die Aufnahme einer Sample-Schicht (Stufe 11a)
// =============================================================================

std::shared_ptr<const SampleData> InstrumentCreator::holeSample(const QString& soundRef)
{
    if (soundRef.isEmpty()) return nullptr;
    std::shared_ptr<const SampleData> data = sampleData(soundRef);
    if (data == nullptr && soundRef != m_sampleAttempted)
    {
        // wer eine Audio-Engine hat, dekodiert und merkt — noch im Signal
        m_sampleAttempted = soundRef;
        Q_EMIT sampleRequested(soundRef);
        data = sampleData(soundRef);
    }
    if (data != nullptr && soundRef == m_sampleAttempted) m_sampleAttempted.clear();
    return data;
}

double InstrumentCreator::sampleLengthMs()
{
    if (layer().oscillation != Oscillation::Sample) return 0.0;
    const std::shared_ptr<const SampleData> data = holeSample(layer().sample);
    return data != nullptr && data->rate > 0 ? 1000.0 * static_cast<double>(data->sound.frames()) / data->rate : 0.0;
}

void InstrumentCreator::setEngineProvider(std::function<IAudioEngine*()> provider)
{
    m_engineProvider = std::move(provider);
}

void InstrumentCreator::setUpRecording()
{
    if (m_recording == nullptr)
    {
        m_recording = new RecordingWindow(this);
        // Save und Save as...: das Sample ist das der Schicht, die jetzt gewaehlt ist
        connect(m_recording, &RecordingWindow::saved, this, [this](const QString& soundRef, double trimmedFrontMs) {
            if (layer().oscillation == Oscillation::Sample) applySample(soundRef, trimmedFrontMs);
        });
    }
    // die Engine, wie sie jetzt ist — sie kann seit dem letzten Mal eine andere sein
    m_recording->setEngine(m_engineProvider ? m_engineProvider() : nullptr);
}

void InstrumentCreator::showRecording()
{
    m_recording->show();
    m_recording->raise();
    m_recording->activateWindow();
}

bool InstrumentCreator::openRecording(bool showWindow)
{
    if (layer().oscillation != Oscillation::Sample) return false;
    setUpRecording();
    m_edited.clear();
    m_recording->begin();
    if (showWindow) showRecording();
    return true;
}

QString InstrumentCreator::editObstacle()
{
    if (layer().oscillation != Oscillation::Sample || layer().sample.isEmpty()) return {};
    if (sampleLengthMs() <= 1000.0 * RecordingWindow::kMaxSeconds) return {};
    return tr("This sample is longer than %1 s. Edit... works on samples up to %1 s.").arg(RecordingWindow::kMaxSeconds, 0, 'f', 0);
}

bool InstrumentCreator::openEditing(bool showWindow)
{
    if (layer().oscillation != Oscillation::Sample) return false;
    const QString soundRef = layer().sample;
    const std::shared_ptr<const SampleData> data = holeSample(soundRef);
    if (data == nullptr || data->rate <= 0 || data->sound.frames() <= 0) return false;
    if (!editObstacle().isEmpty()) return false;
    setUpRecording();
    m_edited = soundRef;
    m_recording->edit(soundRef, data->sound.data, data->rate);
    if (showWindow) showRecording();
    return true;
}

void InstrumentCreator::applySample(const QString& soundRef, double trimmedFrontMs)
{
    // zugeschnitten ist, was diese Schicht spielte, als Edit... gedrueckt wurde — sonst ist es ein anderer Klang
    const bool trimmed = trimmedFrontMs >= 0.0 && !m_edited.isEmpty() && layer().sample == m_edited;
    m_edited.clear();
    if (!trimmed)
    {
        const bool sameName = layer().sample == soundRef;
        setSample(soundRef);
        // unter demselben Namen neu aufgenommen: auch das beginnt von vorn
        if (sameName)
            changeLayer([](Layer& s) {
                s.sampleStartMs = 0.0;
                s.loop = false;
                s.loopFromMs = 0.0;
                s.loopToMs = 0.0;
            });
        return;
    }
    m_sampleAttempted.clear();
    m_measuredFor.clear();
    changeLayer([&soundRef, trimmedFrontMs](Layer& s) {
        s.sample = soundRef;
        // was vorn weg ist, fehlt jeder Stelle im Sample: der Einsatz und die Schleife ruecken mit (M3 a)
        s.sampleStartMs = std::max(0.0, s.sampleStartMs - trimmedFrontMs);
        s.loopFromMs = std::max(0.0, s.loopFromMs - trimmedFrontMs);
        s.loopToMs = std::max(0.0, s.loopToMs - trimmedFrontMs);
        if (s.loopToMs <= s.loopFromMs) s.loop = false;
    });
    showAll();
}

void InstrumentCreator::setSample(const QString& soundRef)
{
    m_sampleAttempted.clear();  // ein neuer Versuch, auch mit derselben Nennung
    m_measuredFor.clear();    // was gemessen wurde, galt der Aufnahme davor — auch unter demselben Namen
    changeLayer([&soundRef](Layer& s) {
        if (s.sample == soundRef) return;
        s.sample = soundRef;
        // eine andere Aufnahme beginnt von vorn
        s.sampleStartMs = 0.0;
        s.loop = false;
        s.loopFromMs = 0.0;
        s.loopToMs = 0.0;
    });
    showAll();  // dieselbe Nennung, aber vielleicht jetzt zu laden
}

bool InstrumentCreator::takeSampleFile(const QString& filePath, bool copy)
{
    const QString soundRef = copy ? addToOwn(filePath) : filePath;
    if (soundRef.isEmpty()) return false;
    setSample(soundRef);
    return true;
}

QString InstrumentCreator::measurementKey() const
{
    return QStringLiteral("%1|%2").arg(m_selected).arg(layer().sample);
}

bool InstrumentCreator::measure()
{
    if (layer().oscillation != Oscillation::Sample) return false;
    const std::shared_ptr<const SampleData> data = holeSample(layer().sample);
    if (data == nullptr) return false;
    const auto ab = static_cast<std::int64_t>(std::max(0.0, layer().sampleStartMs) * data->rate / 1000.0);
    m_measured = measureFundamental(data->sound.data, data->rate, ab);
    m_measuredFor = measurementKey();
    showAll();
    return m_measured.found;
}

Fundamental InstrumentCreator::measured() const
{
    return !m_measuredFor.isEmpty() && m_measuredFor == measurementKey() ? m_measured : Fundamental{};
}

bool InstrumentCreator::applyMeasured()
{
    const Fundamental tone = measured();
    if (!tone.found) return false;
    changeLayer([&tone](Layer& s) {
        s.rootNote = std::clamp(tone.height, 0, 127);
        s.fineCent = std::round(tone.cent);
    });
    return true;
}

void InstrumentCreator::setReferenceTone(bool an)
{
    m_reference->setChecked(an);
    m_referenceTone = an;
}

void InstrumentCreator::setLoop(bool an)
{
    const double length = sampleLengthMs();
    changeLayer([an, length](Layer& s) {
        s.loop = an;
        // zum ersten Mal an: der mittlere Teil der Aufnahme
        if (an && s.loopToMs <= s.loopFromMs && length > 0.0)
        {
            s.loopFromMs = std::round(length * 0.25);
            s.loopToMs = std::round(length * 0.75);
        }
    });
}

// =============================================================================
// Die Form einer Shape-Schicht (Stufe 19e)
// =============================================================================

void InstrumentCreator::readShape(const QString& soundRef)
{
    // eine geschriebene Form (Edit shape) ist neu zu lesen, auch bei gleicher Nennung
    if (m_shapeReadPresent && m_shapeRead == soundRef && m_shapeVersion == shape::drawingVersion()) return;
    m_shapeRead = soundRef;
    m_shapeReadPresent = true;
    m_shapeVersion = shape::drawingVersion();
    m_shapeDrawing = shape::Drawing{};
    m_shapeFound = !soundRef.isEmpty() && shape::getDrawing(soundRef, m_shapeDrawing);
    if (!m_shapeFound) m_shapeDrawing = shape::Drawing{};
}

void InstrumentCreator::setShape(const QString& soundRef)
{
    m_shapeReadPresent = false;  // auch dieselbe Nennung noch einmal lesen: die Datei kann eine andere sein
    changeLayer([&soundRef](Layer& s) {
        s.form = soundRef;
        s.shapeContour = 0;  // eine andere Form hat andere Konturen
    });
}

void InstrumentCreator::showShapeSelection()
{
    QMenu menu(this);
    menu.addSection(tr("Built-in shapes"));
    for (const shape::Drawing& z : shape::drawings())
        connect(menu.addAction(z.title), &QAction::triggered, this, [this, soundRef = z.name] { setShape(soundRef); });
    const std::vector<shape::Drawing> own = shape::ownDrawings();
    if (!own.empty())
    {
        menu.addSection(tr("My shapes"));
        for (const shape::Drawing& z : own)
            connect(menu.addAction(z.title), &QAction::triggered, this, [this, soundRef = z.name] { setShape(soundRef); });
    }
    menu.addSeparator();
    connect(menu.addAction(tr("From file...")), &QAction::triggered, this, [this] {
        QSettings settings;
        const QString filePath = QFileDialog::getOpenFileName(this, tr("Choose a shape"),
                                                          settings.value(QLatin1String(kLastShapeFolder)).toString(),
                                                          tr("LumiViz shapes (*%1)").arg(QLatin1String(shape::kContourExtension)));
        if (filePath.isEmpty()) return;
        settings.setValue(QLatin1String(kLastShapeFolder), QFileInfo(filePath).absolutePath());
        setShape(filePath);  // die Schicht nennt den Pfad, die Datei bleibt, wo sie ist
    });
    menu.addSeparator();
    connect(menu.addAction(tr("New shape...")), &QAction::triggered, this, [this] { (void)openNewShape(true); });
    lumi::ui::zeigeMenue(menu, m_shapeSelection->mapToGlobal(QPoint(0, m_shapeSelection->height())));
}

void InstrumentCreator::setUpShapeWindow()
{
    if (m_shapeWindow == nullptr)
    {
        m_shapeWindow = new ShapeWindow(this);
        // Save und Save as...: die Form ist die der Schicht, die jetzt gewaehlt ist
        connect(m_shapeWindow, &ShapeWindow::saved, this, &InstrumentCreator::applyShape);
    }
    // die Engine, wie sie jetzt ist — sie kann seit dem letzten Mal eine andere sein
    m_shapeWindow->setEngine(m_engineProvider ? m_engineProvider() : nullptr);
}

bool InstrumentCreator::openShapeEditing(bool showWindow)
{
    if (layer().oscillation != Oscillation::Form) return false;
    setUpShapeWindow();
    if (!m_shapeWindow->edit(layer().form)) return false;
    if (showWindow)
    {
        m_shapeWindow->show();
        m_shapeWindow->raise();
        m_shapeWindow->activateWindow();
    }
    return true;
}

bool InstrumentCreator::openNewShape(bool showWindow)
{
    if (layer().oscillation != Oscillation::Form) return false;
    setUpShapeWindow();
    m_shapeWindow->beginNew();
    if (showWindow)
    {
        m_shapeWindow->show();
        m_shapeWindow->raise();
        m_shapeWindow->activateWindow();
    }
    return true;
}

void InstrumentCreator::applyShape(const QString& soundRef)
{
    if (layer().oscillation != Oscillation::Form) return;
    m_shapeReadPresent = false;  // auch dieselbe Nennung neu lesen
    m_shapeMessage.clear();
    shape::Drawing drawing;
    std::vector<int> checked;
    if (shape::getDrawing(soundRef, drawing))
        for (const shape::Contour& k : drawing.contours)
            if (k.selected) checked.push_back(k.id);

    // One path (G1 a) — oder keine Kontur mit Haken: die offene Schicht spielt alle als einen Pfad
    if (checked.empty() || drawing.usage == shape::Usage::OnePath)
    {
        changeLayer([&soundRef](Layer& s) {
            s.form = soundRef;
            s.shapeContour = 0;
        });
        showAll();
        return;
    }

    // Layers (L1 a): die offene Schicht spielt eine angehakte Kontur — ihre bisherige, wenn sie noch einen
    // Haken hat, sonst die erste, die keine Schicht spielt —, jede weitere angehakte bekommt dahinter
    // eine Kopie der offenen Schicht; eine Kontur, die schon eine Schicht mit dieser Form spielt, keine zweite
    const int slot = m_selected;
    const Layer templateValue = layer();
    int missing = 0;
    change([&](Instrument& instrument) {
        const auto isPlaying = [&instrument, &soundRef](int contour, int except) {
            for (std::size_t i = 0; i < instrument.layers.size(); ++i)
            {
                const Layer& s = instrument.layers[i];
                if (static_cast<int>(i) != except && s.oscillation == Oscillation::Form && s.form == soundRef && s.shapeContour == contour)
                    return true;
            }
            return false;
        };
        Layer& open = instrument.layers[static_cast<std::size_t>(slot)];
        const bool keeps = open.form == soundRef && std::find(checked.begin(), checked.end(), open.shapeContour) != checked.end();
        if (!keeps)
        {
            int own = checked.front();
            for (const int k : checked)
                if (!isPlaying(k, slot))
                {
                    own = k;
                    break;
                }
            open.form = soundRef;
            open.shapeContour = own;
        }
        Layer copy = open;
        copy.color.clear();  // jede Kopie traegt die Farbe ihrer Kontur
        const QString who = templateValue.name.isEmpty() ? tr("Layer %1").arg(slot + 1) : templateValue.name;
        int behind = slot;
        for (const int k : checked)
        {
            if (isPlaying(k, -1)) continue;
            if (instrument.layers.size() >= static_cast<std::size_t>(kLayersMax))
            {
                ++missing;
                continue;
            }
            const shape::Contour* contour = drawing.find(k);
            copy.shapeContour = k;
            copy.name = QStringLiteral("%1 · %2").arg(who, contour != nullptr && !contour->name.isEmpty() ? contour->name : tr("Contour"));
            instrument.layers.insert(instrument.layers.begin() + (++behind), copy);
        }
    });
    if (missing > 0)
    {
        m_shapeMessage = (missing == 1 ? tr("1 ticked contour did not fit — an instrument holds %1 layers").arg(kLayersMax)
                                     : tr("%1 ticked contours did not fit — an instrument holds %2 layers").arg(missing).arg(kLayersMax));
        if (isVisible()) QMessageBox::information(this, tr("Edit shape"), m_shapeMessage);
    }
    showAll();
}

void InstrumentCreator::setLayerColor(int slot, const QString& color)
{
    if (slot < 0 || slot >= static_cast<int>(m_instrument.layers.size())) return;
    const QColor loaded(color);
    const QString fresh = color.isEmpty() || !loaded.isValid() ? QString() : loaded.name(QColor::HexRgb);
    change([slot, &fresh](Instrument& i) { i.layers[static_cast<std::size_t>(slot)].color = fresh; });
}

void InstrumentCreator::showColorMenu(int slot, QPoint wo)
{
    if (slot < 0 || slot >= static_cast<int>(m_instrument.layers.size())) return;
    QMenu menu(this);
    connect(menu.addAction(tr("Colour...")), &QAction::triggered, this, [this, slot] {
        const QColor selected = QColorDialog::getColor(layerColor(m_instrument, slot), this, tr("Layer colour"));
        if (selected.isValid()) setLayerColor(slot, selected.name(QColor::HexRgb));
    });
    QAction* automatic = menu.addAction(tr("Automatic"));
    automatic->setCheckable(true);
    automatic->setChecked(m_instrument.layers[static_cast<std::size_t>(slot)].color.isEmpty());
    automatic->setToolTip(tr("The colour of its waveform family — a Shape layer takes the colour of its contour"));
    connect(automatic, &QAction::triggered, this, [this, slot] { setLayerColor(slot, QString()); });
    lumi::ui::zeigeMenue(menu, wo);
}

QRect InstrumentCreator::colorDotRect(int slot) const
{
    QListWidgetItem* entry = m_list->item(slot);
    if (entry == nullptr) return {};
    QStyleOptionViewItem option;
    option.initFrom(m_list);
    option.rect = m_list->visualItemRect(entry);
    option.features = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDecoration | QStyleOptionViewItem::HasDisplay;
    option.decorationSize = m_list->iconSize().isValid() ? m_list->iconSize() : QSize(16, 16);
    option.icon = entry->icon();
    option.text = entry->text();
    option.checkState = entry->checkState();
    return m_list->style()->subElementRect(QStyle::SE_ItemViewItemDecoration, &option, m_list).adjusted(-2, -2, 2, 2);
}

// =============================================================================
// FormBild — „Shape, as it plays"
// =============================================================================

ShapeImage::ShapeImage(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(120);
}

void ShapeImage::setForm(const std::shared_ptr<const shape::ToneShape>& form, double harmonics, double angleDegrees)
{
    m_drawing.clear();
    m_outline.clear();
    m_angleDegrees = angleDegrees;
    if (form != nullptr && !form->empty())
    {
        // ein Umlauf des Stifts — bei mehreren Konturen mit den Spruengen dazwischen
        constexpr int kPoints = 720;
        for (int n = 0; n <= kPoints; ++n)
        {
            const double roundTrip = static_cast<double>(n % kPoints) / kPoints;
            const shape::Point drawn = shape::toneValue(*form, roundTrip, shape::kHarmonicsMax);
            const shape::Point played = shape::toneValue(*form, roundTrip, harmonics);
            m_drawing << QPointF(drawn.real(), drawn.imag());
            m_outline << QPointF(played.real(), played.imag());
        }
    }
    update();
}

void ShapeImage::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPalette pal = palette();
    p.fillRect(rect(), pal.color(QPalette::Base));
    QColor soft = pal.color(QPalette::Text);
    soft.setAlpha(90);
    p.setPen(soft);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    if (m_outline.size() < 2) return;
    // die Form fuellt mit etwas Rand ein Quadrat in der Mitte; y zeigt in der Form nach oben
    const double rim = 12.0;
    const double half = std::max(1.0, std::min(width(), height()) / 2.0 - rim);
    const QPointF center(width() / 2.0, height() / 2.0);
    const auto inImage = [&](const QPolygonF& tension) {
        QPolygonF image;
        image.reserve(tension.size());
        for (const QPointF& point : tension) image << QPointF(center.x() + point.x() * half, center.y() - point.y() * half);
        return image;
    };
    QColor dashed = pal.color(QPalette::Text);
    dashed.setAlpha(150);
    p.setPen(QPen(dashed, 1.0, Qt::DashLine));
    p.drawPolyline(inImage(m_drawing));
    p.setPen(QPen(pal.color(QPalette::Highlight), 1.8));
    p.drawPolyline(inImage(m_outline));
    // der Pfeil fuer Angle: aus dieser Richtung wird der Ton abgenommen (0° nach rechts, 90° nach oben)
    const double angle = m_angleDegrees * 3.14159265358979323846 / 180.0;
    const QPointF direction(std::cos(angle), -std::sin(angle));
    const QPointF peak = center + direction * (half + rim - 3.0);
    p.setPen(QPen(kHandleRed, 1.6));
    p.drawLine(center, peak);
    const QPointF transverse(-direction.y(), direction.x());
    p.setBrush(kHandleRed);
    p.drawPolygon(QPolygonF{peak, peak - direction * 9.0 + transverse * 4.0, peak - direction * 9.0 - transverse * 4.0});
}

void InstrumentCreator::showSampleSelection()
{
    const QStringList own = ownSamples();
    const QStringList library = librarySounds();  // die mitgelieferten (`lib:`, S123)
    if (own.isEmpty() && library.isEmpty())
    {
        askForSampleFile();
        return;
    }
    QMenu menu(this);
    const auto group = [this, &menu](const QString& title, const QStringList& soundRefs) {
        if (soundRefs.isEmpty()) return;
        menu.addSection(title);
        for (const QString& soundRef : soundRefs)
            connect(menu.addAction(sampleTitle(soundRef)), &QAction::triggered, this, [this, soundRef] { setSample(soundRef); });
    };
    group(tr("Samples"), library);
    group(tr("My samples"), own);
    menu.addSeparator();
    connect(menu.addAction(tr("From file...")), &QAction::triggered, this, &InstrumentCreator::askForSampleFile);
    lumi::ui::zeigeMenue(menu, m_sampleSelection->mapToGlobal(QPoint(0, m_sampleSelection->height())));
}

void InstrumentCreator::askForSampleFile()
{
    QSettings settings;
    QStringList pattern;
    for (const QString& extension : sampleExtensions()) pattern << QStringLiteral("*.") + extension;
    const QString filePath = QFileDialog::getOpenFileName(this, tr("Choose a sample"),
                                                      settings.value(QLatin1String(kLastSampleFolder)).toString(),
                                                      tr("Sound files (%1)").arg(pattern.join(QLatin1Char(' '))));
    if (filePath.isEmpty()) return;
    settings.setValue(QLatin1String(kLastSampleFolder), QFileInfo(filePath).absolutePath());

    // Entscheid S2 a: kopieren oder am Ort lassen — gefragt wird, bis die Wahl gemerkt ist
    // (dieselbe Frage stellt der Drum-Editor, `SampleFrage.hpp`)
    const SampleCopy choice = selectSampleCopy(this, filePath, tr("Without a copy the instrument names the file at"),
                                               QStringLiteral("creatorSampleCopyDialog"));
    if (choice == SampleCopy::Ask) return;  // abgebrochen
    if (!takeSampleFile(filePath, choice == SampleCopy::Copy))
        QMessageBox::warning(this, tr("Sample"), tr("Could not copy %1 to My samples").arg(QDir::toNativeSeparators(filePath)));
}

void InstrumentCreator::showImages()
{
    // Die Bilder zeigen eine Stimme ohne Vibrato: mehrere verstimmte Stimmen
    // schweben, und im Bild saehe man die Schwebung statt Wellenzug und Huellkurve.
    // Die Linie ist die Summe aller eingeschalteten Schichten; bei mehreren
    // kommt die gewaehlte Schicht gestrichelt dazu, im selben Massstab.
    const Instrument image = forImage(false);
    const bool withSelected = m_instrument.layers.size() > 1;
    const Instrument single = withSelected ? forImage(true) : Instrument{};
    const auto parts = [](std::vector<float>& values, float divisor) {
        if (divisor > 0.0f)
            for (float& value : values) value /= divisor;
    };
    // --- eine Sample-Schicht ist gewaehlt: oben die Aufnahme selbst, mit den Griffen fuer
    //     Sample start (rot) und den Sustain loop (blau)
    const Layer& selected = layer();
    const bool sample = selected.oscillation == Oscillation::Sample;
    m_imageHint->setVisible(sample);
    // --- eine Shape-Schicht ist gewaehlt: unter One cycle die Zeichnung, die Form und Angle
    const bool form = selected.oscillation == Oscillation::Form;
    m_shapeImageTitle->setVisible(form);
    m_shapeImage->setVisible(form);
    m_shapeLegend->setVisible(form);
    if (form)
    {
        const double partials = std::clamp(selected.harmonics, 1.0, kShapeHarmonicsMax);
        m_shapeImage->setForm(shape::toneShapeFor(selected.form, selected.shapeContour), partials, selected.angleDegrees);
        m_shapeLegend->setText(tr("Dashed: the drawing · solid: with %1 harmonics · arrow: Angle")
                                   .arg(partials < 10.0 ? QString::number(partials, 'f', 1) : QString::number(rounded(partials))));
    }
    if (sample)
    {
        const std::shared_ptr<const SampleData> data = holeSample(selected.sample);
        std::vector<float> values;
        double start = -1.0;
        double from = -1.0;
        double to = -1.0;
        if (data != nullptr && data->sound.frames() > 1)
        {
            // je Stueck der groesste Betrag beider Seiten
            constexpr std::int64_t kPieces = 400;
            const std::int64_t frames = data->sound.frames();
            values.assign(static_cast<std::size_t>(kPieces), 0.0f);
            float largest = 0.0f;
            for (std::int64_t f = 0; f < frames; ++f)
            {
                const auto piece = static_cast<std::size_t>(f * kPieces / frames);
                const float value = std::max(std::abs(data->sound.data[static_cast<std::size_t>(2 * f)]),
                                            std::abs(data->sound.data[static_cast<std::size_t>(2 * f + 1)]));
                values[piece] = std::max(values[piece], value);
                largest = std::max(largest, value);
            }
            parts(values, largest);
            const double lengthMs = 1000.0 * static_cast<double>(frames) / data->rate;
            start = std::clamp(selected.sampleStartMs / lengthMs, 0.0, 1.0);
            if (selected.loop && selected.loopToMs > selected.loopFromMs)
            {
                from = std::clamp(selected.loopFromMs / lengthMs, 0.0, 1.0);
                to = std::clamp(selected.loopToMs / lengthMs, 0.0, 1.0);
            }
        }
        m_waveTitle->setText(data != nullptr           ? tr("The sample")
                               : selected.sample.isEmpty() ? tr("The sample — choose a file")
                                                            : tr("The sample (not found)"));
        m_waveImage->setMirrored(true);
        m_waveImage->setValues(std::move(values), false);
        m_waveImage->setSecond({});
        m_waveImage->setHandles(start, from, to);
    }
    else
    {
        // Rauschen hat keine Schwingung, die sich wiederholt: das Bild zeigt ein kurzes Stueck davon
        m_waveTitle->setText(selected.oscillation == Oscillation::WhiteNoise ? tr("Noise") : tr("One cycle"));
        m_waveImage->setMirrored(false);
        m_waveImage->setHandles(-1.0, -1.0, -1.0);
    }
    // --- eine Schwingung: aus einem gerechneten Ton (C3), nach dem Einsatz
    if (!sample)
    {
        const int totalHeight = 48;
        const Sound tone = renderTone(image, totalHeight, 400.0, kImageRate);
        const auto period = static_cast<std::int64_t>(std::lround(kImageRate / toneHz(totalHeight)));
        // hinter Einsatz und Anstieg der spaetesten Schicht, aber noch in der Note
        double behindMs = 0.0;
        for (const Layer& s : m_instrument.layers)
            if (s.an) behindMs = std::max(behindMs, s.onsetMs + std::min(s.attackMs, 250.0));
        const std::int64_t ab = std::min<std::int64_t>(static_cast<std::int64_t>((behindMs + 20.0) * kImageRate / 1000.0),
                                                       std::max<std::int64_t>(0, tone.frames() - period - 1));
        const auto excerpt = [ab, period](const Sound& sound) {
            std::vector<float> values;
            for (std::int64_t f = ab; f < ab + period; ++f)
                values.push_back(f < sound.frames() ? sound.data[static_cast<std::size_t>(2 * f)] : 0.0f);
            return values;
        };
        std::vector<float> values = excerpt(tone);
        float largest = 0.0f;
        for (const float value : values) largest = std::max(largest, std::abs(value));
        std::vector<float> second;
        if (withSelected)
        {
            second = excerpt(renderTone(single, totalHeight, 400.0, kImageRate));
            for (const float value : second) largest = std::max(largest, std::abs(value));
            parts(second, largest);
        }
        parts(values, largest);
        m_waveImage->setValues(std::move(values), false);
        m_waveImage->setSecond(std::move(second));
    }
    // --- die Huellkurve einer Note (C4, 600 ms): der groesste Betrag je Stueck
    {
        const double durationMs = 600.0;
        const Sound tone = renderTone(image, 60, durationMs, kImageRate);
        constexpr int kPieces = 160;
        const std::int64_t frames = tone.frames();
        const auto pieces = [frames](const Sound& sound) {
            std::vector<float> values(kPieces, 0.0f);
            for (std::int64_t f = 0; f < sound.frames() && f < frames; ++f)
            {
                const auto piece = static_cast<std::size_t>(f * kPieces / std::max<std::int64_t>(1, frames));
                values[piece] = std::max(values[piece], std::abs(sound.data[static_cast<std::size_t>(2 * f)]));
            }
            return values;
        };
        std::vector<float> values = pieces(tone);
        float largest = 0.0f;
        for (const float value : values) largest = std::max(largest, value);
        std::vector<float> second;
        if (withSelected)
        {
            second = pieces(renderTone(single, 60, durationMs, kImageRate));
            for (const float value : second) largest = std::max(largest, value);
            parts(second, largest);
        }
        // Peak dagegen gilt fuer den Ton, wie er klingt — mit allen Stimmen
        float peak = 0.0f;
        for (const float value : renderTone(m_instrument, 60, durationMs, kImageRate).data)
            peak = std::max(peak, std::abs(value));
        m_peak->setText(QString::number(peak, 'f', 2));
        parts(values, largest);
        const double end = frames > 0 ? durationMs * kImageRate / 1000.0 / static_cast<double>(frames) : -1.0;
        m_envelopeImage->setValues(std::move(values), true, end, tr("note ends"));
        m_envelopeImage->setSecond(std::move(second));
    }
}

}  // namespace lumi::loop
