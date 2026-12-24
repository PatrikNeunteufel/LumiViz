/**
 * @file KernKurvenEditor.cpp
 * @brief Loop: eine Kurve ueber die Tastatur bearbeiten (§6a Punkt 5, UF12 a; Stufe 31g)
 */

#include "loop/KernKurvenEditor.hpp"

#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/Instrument.hpp"  // tonName

#include <QAction>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumi::loop
{

namespace
{

constexpr double kLinks = 54.0;
constexpr double kRechts = 10.0;
constexpr double kOben = 8.0;
constexpr double kUnten = 20.0;

QString zahlKurz(double wert)
{
    const double betrag = std::abs(wert);
    if (betrag >= 1000.0 && betrag < 1e5) return QString::number(wert, 'f', 0);
    return QString::number(wert, 'g', 3);
}

/// Auf drei gueltige Stellen, wie er dasteht.
double gerundet3(double wert)
{
    return QString::number(wert, 'g', 3).toDouble();
}

std::vector<core_models::NoteValue>::iterator suche(std::vector<core_models::NoteValue>& liste, int note)
{
    return std::find_if(liste.begin(), liste.end(), [note](const core_models::NoteValue& p) { return p.note == note; });
}

void setzeSortiert(std::vector<core_models::NoteValue>& liste, int note, double wert)
{
    if (const auto ort = suche(liste, note); ort != liste.end())
    {
        ort->value = wert;
        return;
    }
    liste.insert(std::upper_bound(liste.begin(), liste.end(), note, [](int n, const core_models::NoteValue& p) { return n < p.note; }),
                 core_models::NoteValue{note, wert});
}

}  // namespace

KernKurvenEditor::KernKurvenEditor(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorCoreCurveEditor"));
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void KernKurvenEditor::setze(const core_models::Curve& kurve, const Angabe& angabe)
{
    if (m_zug.note >= 0) return;  // es wird gezogen: der Zug gilt
    m_kurve = kurve;
    m_angabe = angabe;
    messeBereich();
    setToolTip(angabe.bearbeitbar ? tr("Drag a point (Shift: value only) · double-click: new point · right-click a key: a value of its own")
                                  : tr("Tuned by the program from the other values — not edited by hand"));
    update();
}

void KernKurvenEditor::setzeVergleich(const core_models::Curve& kurve, core_models::Scale skala, const QString& titel)
{
    m_vergleich = kurve;
    m_vergleichSkala = skala;
    m_vergleichTitel = titel;
    update();
}

QRectF KernKurvenEditor::feld() const
{
    return QRectF(rect()).adjusted(kLinks, kOben, -kRechts, -kUnten);
}

void KernKurvenEditor::messeBereich()
{
    const Angabe& a = m_angabe;
    double klein = core_models::valueAtNote(m_kurve, a.noteMin, a.skala), gross = klein;
    for (int note = a.noteMin; note <= a.noteMax; ++note)
    {
        const double w = core_models::valueAtNote(m_kurve, note, a.skala);
        klein = std::min(klein, w);
        gross = std::max(gross, w);
    }
    if (a.skala == core_models::Scale::Logarithmic && klein > 0.0)
    {
        const double luft = std::max(std::pow(gross / klein, 0.3), 1.5);
        m_unten = klein / luft;
        m_oben = gross * luft;
    }
    else
    {
        double luft = 0.3 * (gross - klein);
        if (luft <= 0.0) luft = klein != 0.0 ? 0.5 * std::abs(klein) : 0.1 * (a.bis - a.von);
        m_unten = klein - luft;
        m_oben = gross + luft;
    }
    m_unten = std::max(m_unten, a.von);
    m_oben = std::min(m_oben, a.bis);
    if (!(m_oben > m_unten))
    {
        m_unten = a.von;
        m_oben = a.bis > a.von ? a.bis : a.von + 1.0;
    }
}

QPointF KernKurvenEditor::ortVon(int note, double wert) const
{
    const QRectF f = feld();
    const int spanne = std::max(1, m_angabe.noteMax - m_angabe.noteMin);
    const bool log = m_angabe.skala == core_models::Scale::Logarithmic && m_unten > 0.0 && wert > 0.0;
    const double u = log ? std::log(wert / m_unten) / std::log(m_oben / m_unten) : (wert - m_unten) / (m_oben - m_unten);
    return {f.left() + f.width() * (note - m_angabe.noteMin) / spanne, f.bottom() - u * f.height()};
}

int KernKurvenEditor::noteAn(double x) const
{
    const QRectF f = feld();
    const int spanne = std::max(1, m_angabe.noteMax - m_angabe.noteMin);
    const double u = f.width() > 0.0 ? (x - f.left()) / f.width() : 0.0;
    return std::clamp(m_angabe.noteMin + static_cast<int>(std::lround(u * spanne)), m_angabe.noteMin, m_angabe.noteMax);
}

double KernKurvenEditor::wertAnOrt(double y) const
{
    const QRectF f = feld();
    const double u = f.height() > 0.0 ? std::clamp((f.bottom() - y) / f.height(), 0.0, 1.0) : 0.0;
    const bool log = m_angabe.skala == core_models::Scale::Logarithmic && m_unten > 0.0;
    const double w = log ? m_unten * std::pow(m_oben / m_unten, u) : m_unten + u * (m_oben - m_unten);
    return std::clamp(gerundet3(w), m_angabe.von, m_angabe.bis);
}

KernKurvenEditor::Griff KernKurvenEditor::griffAn(QPointF wo) const
{
    Griff bester;
    double nah = kGriff;
    const auto pruefe = [&](const std::vector<core_models::NoteValue>& liste, bool eigener) {
        for (const core_models::NoteValue& p : liste)
        {
            if (p.note < m_angabe.noteMin || p.note > m_angabe.noteMax) continue;
            const QPointF d = ortVon(p.note, p.value) - wo;
            const double weit = std::hypot(d.x(), d.y());
            if (weit > nah || (weit == nah && bester.note >= 0)) continue;
            nah = weit;
            bester = Griff{eigener, p.note};
        }
    };
    pruefe(m_kurve.deviations, true);
    pruefe(m_kurve.points, false);
    return bester;
}

void KernKurvenEditor::melde()
{
    messeBereich();
    update();
    Q_EMIT kurveGeaendert(core_models::Curve(m_kurve));  // eine Kopie: der Empfaenger setzt die Kurve neu
}

bool KernKurvenEditor::fuegePunktEin(int note, double wert)
{
    if (!m_angabe.bearbeitbar) return false;
    setzeSortiert(m_kurve.points, std::clamp(note, m_angabe.noteMin, m_angabe.noteMax), std::clamp(wert, m_angabe.von, m_angabe.bis));
    melde();
    return true;
}

bool KernKurvenEditor::entfernePunkt(int note)
{
    const auto ort = suche(m_kurve.points, note);
    if (!m_angabe.bearbeitbar || ort == m_kurve.points.end() || m_kurve.points.size() < 2) return false;
    m_kurve.points.erase(ort);
    melde();
    return true;
}

bool KernKurvenEditor::setzeEigenen(int note, double wert)
{
    if (!m_angabe.bearbeitbar || note < m_angabe.noteMin || note > m_angabe.noteMax) return false;
    setzeSortiert(m_kurve.deviations, note, std::clamp(wert, m_angabe.von, m_angabe.bis));
    melde();
    return true;
}

bool KernKurvenEditor::entferneEigenen(int note)
{
    const auto ort = suche(m_kurve.deviations, note);
    if (!m_angabe.bearbeitbar || ort == m_kurve.deviations.end()) return false;
    m_kurve.deviations.erase(ort);
    melde();
    return true;
}

void KernKurvenEditor::frageWert(int note, bool eigener)
{
    const auto& liste = eigener ? m_kurve.deviations : m_kurve.points;
    const auto ort = std::find_if(liste.begin(), liste.end(), [note](const core_models::NoteValue& p) { return p.note == note; });
    if (ort == liste.end()) return;
    bool ok = false;
    const QString einheit = m_angabe.einheit.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(m_angabe.einheit);
    const QString text = lumi::ui::frageText(this, tr("Set value"),
                                             tr("Value at %1%2, %3 to %4:").arg(tonName(note), einheit, zahlKurz(m_angabe.von), zahlKurz(m_angabe.bis)),
                                             QString::number(ort->value, 'g', 6), &ok);
    if (!ok) return;
    const double wert = QString(text).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    if (!ok || !std::isfinite(wert)) return;
    if (eigener)
        (void)setzeEigenen(note, wert);
    else
        (void)fuegePunktEin(note, wert);
}

void KernKurvenEditor::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_angabe.bearbeitbar) return;
    m_zug = griffAn(event->position());
    m_bewegt = false;
    if (m_zug.note >= 0) setCursor(Qt::ClosedHandCursor);
    event->accept();
}

void KernKurvenEditor::mouseMoveEvent(QMouseEvent* event)
{
    m_zeiger = noteAn(event->position().x());
    if (m_zug.note < 0)
    {
        setCursor(m_angabe.bearbeitbar && griffAn(event->position()).note >= 0 ? Qt::OpenHandCursor
                                                                               : (m_angabe.bearbeitbar ? Qt::CrossCursor : Qt::ArrowCursor));
        update();
        return;
    }
    const double wert = wertAnOrt(event->position().y());
    std::vector<core_models::NoteValue>& liste = m_zug.eigener ? m_kurve.deviations : m_kurve.points;
    const auto ort = suche(liste, m_zug.note);
    if (ort == liste.end()) return;
    ort->value = wert;
    if (!m_zug.eigener && !(event->modifiers() & Qt::ShiftModifier))
    {
        // bis neben die Nachbarn: die Reihenfolge der Punkte bleibt
        const int von = ort == liste.begin() ? m_angabe.noteMin : std::max(m_angabe.noteMin, std::prev(ort)->note + 1);
        const int bis = std::next(ort) == liste.end() ? m_angabe.noteMax : std::min(m_angabe.noteMax, std::next(ort)->note - 1);
        if (von <= bis) ort->note = std::clamp(noteAn(event->position().x()), von, bis);
        m_zug.note = ort->note;
    }
    m_bewegt = true;
    update();
}

void KernKurvenEditor::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_zug.note < 0) return;
    m_zug = Griff{};
    setCursor(Qt::OpenHandCursor);
    if (m_bewegt) melde();
    m_bewegt = false;
}

void KernKurvenEditor::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_angabe.bearbeitbar) return;
    m_zug = Griff{};
    if (griffAn(event->position()).note >= 0) return;
    (void)fuegePunktEin(noteAn(event->position().x()), wertAnOrt(event->position().y()));
}

void KernKurvenEditor::contextMenuEvent(QContextMenuEvent* event)
{
    if (!m_angabe.bearbeitbar) return;
    const QPointF wo = event->pos();
    const Griff griff = griffAn(wo);
    const int note = griff.note >= 0 ? griff.note : noteAn(wo.x());
    const double wert = wertAnOrt(wo.y());
    const bool hatEigenen = suche(m_kurve.deviations, note) != m_kurve.deviations.end();
    QMenu menue(this);
    if (griff.note >= 0)
        connect(menue.addAction(tr("Set value...")), &QAction::triggered, this, [this, griff] { frageWert(griff.note, griff.eigener); });
    if (griff.note >= 0 && !griff.eigener)
    {
        QAction* weg = menue.addAction(tr("Remove point at %1").arg(tonName(note)));
        weg->setEnabled(m_kurve.points.size() > 1);
        connect(weg, &QAction::triggered, this, [this, note] { (void)entfernePunkt(note); });
    }
    if (hatEigenen)
        connect(menue.addAction(tr("Take back the own value of %1").arg(tonName(note))), &QAction::triggered, this,
                [this, note] { (void)entferneEigenen(note); });
    else
        connect(menue.addAction(tr("Give %1 its own value").arg(tonName(note))), &QAction::triggered, this,
                [this, note, wert] { (void)setzeEigenen(note, wert); });
    lumi::ui::zeigeMenue(menue, event->globalPos());
}

void KernKurvenEditor::leaveEvent(QEvent* /*event*/)
{
    m_zeiger = -1;
    update();
}

void KernKurvenEditor::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF f = feld();
    const QColor schwach = palette().color(QPalette::PlaceholderText);
    p.fillRect(f, palette().color(QPalette::Base));
    // --- je Oktave eine Linie am C, links drei Werte
    p.setFont(font());
    for (int note = m_angabe.noteMin; note <= m_angabe.noteMax; ++note)
    {
        if (note % 12 != 0) continue;
        const double x = ortVon(note, m_unten).x();
        p.setPen(QPen(palette().color(QPalette::Mid), 1.0));
        p.drawLine(QPointF(x, f.top()), QPointF(x, f.bottom()));
        p.setPen(schwach);
        p.drawText(QRectF(x - 20.0, f.bottom() + 2.0, 40.0, kUnten - 2.0), Qt::AlignHCenter | Qt::AlignTop, tonName(note));
    }
    for (const double u : {0.0, 0.5, 1.0})
    {
        const double y = f.bottom() - u * f.height();
        p.setPen(QPen(palette().color(QPalette::Mid), 1.0, Qt::DotLine));
        p.drawLine(QPointF(f.left(), y), QPointF(f.right(), y));
        p.setPen(schwach);
        p.drawText(QRectF(0.0, y - 8.0, kLinks - 5.0, 16.0), Qt::AlignRight | Qt::AlignVCenter, zahlKurz(wertAnOrt(y)));
    }
    // --- die zweite Kurve (CK2 a): blass, zwischen ihrem kleinsten und groessten Wert ueber acht Zehntel der Hoehe
    if (!m_vergleich.points.empty())
    {
        std::vector<double> werte;
        for (int note = m_angabe.noteMin; note <= m_angabe.noteMax; ++note)
        {
            const double w = core_models::valueAtNote(m_vergleich, note, m_vergleichSkala);
            werte.push_back(m_vergleichSkala == core_models::Scale::Logarithmic && w > 0.0 ? std::log(w) : w);
        }
        const auto [klein, gross] = std::minmax_element(werte.begin(), werte.end());
        const double unten = *klein, spanne = *gross - *klein;
        QPainterPath blass;
        for (std::size_t i = 0; i < werte.size(); ++i)
        {
            const double u = spanne > 0.0 ? 0.1 + 0.8 * (werte[i] - unten) / spanne : 0.5;
            const QPointF ort(ortVon(m_angabe.noteMin + static_cast<int>(i), m_unten).x(), f.bottom() - u * f.height());
            if (i == 0)
                blass.moveTo(ort);
            else
                blass.lineTo(ort);
        }
        p.setPen(QPen(schwach, 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawPath(blass);
        p.drawText(f.adjusted(6.0, 3.0, -6.0, 0.0), Qt::AlignLeft | Qt::AlignTop, tr("Dashed: %1 (own scale)").arg(m_vergleichTitel));
    }
    if (m_kurve.points.empty()) return;
    // --- die Kurve ohne die eigenen Werte, die Punkte, die eigenen Werte als Rauten
    core_models::Curve ohne = m_kurve;
    ohne.deviations.clear();
    QPainterPath weg;
    for (int note = m_angabe.noteMin; note <= m_angabe.noteMax; ++note)
    {
        const QPointF ort = ortVon(note, core_models::valueAtNote(ohne, note, m_angabe.skala));
        if (note == m_angabe.noteMin)
            weg.moveTo(ort);
        else
            weg.lineTo(ort);
    }
    p.save();
    p.setClipRect(f.adjusted(-6.0, -6.0, 6.0, 6.0));
    p.setPen(QPen(palette().color(QPalette::Highlight), 2.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(weg);
    p.setPen(QPen(palette().color(QPalette::WindowText), 1.5));
    p.setBrush(m_angabe.bearbeitbar ? palette().color(QPalette::Highlight) : palette().color(QPalette::Mid));
    for (const core_models::NoteValue& q : m_kurve.points)
        if (q.note >= m_angabe.noteMin && q.note <= m_angabe.noteMax) p.drawEllipse(ortVon(q.note, q.value), 4.5, 4.5);
    p.setBrush(QColor(240, 170, 60));
    for (const core_models::NoteValue& q : m_kurve.deviations)
    {
        if (q.note < m_angabe.noteMin || q.note > m_angabe.noteMax) continue;
        const QPointF o = ortVon(q.note, q.value);
        p.drawPolygon(QPolygonF({o + QPointF(0, -6), o + QPointF(6, 0), o + QPointF(0, 6), o + QPointF(-6, 0)}));
    }
    p.restore();
    // --- die Taste unter dem Zeiger mit ihrem Wert
    const int note = m_zug.note >= 0 ? m_zug.note : m_zeiger;
    if (note >= 0)
    {
        const double wert = core_models::valueAtNote(m_kurve, note, m_angabe.skala);
        const QString text = QStringLiteral("%1 (%2): %3%4").arg(tonName(note)).arg(note).arg(zahlKurz(wert), m_angabe.einheit.isEmpty() ? QString() : QLatin1Char(' ') + m_angabe.einheit);
        p.setPen(palette().color(QPalette::Text));
        p.drawText(f.adjusted(6.0, 3.0, -6.0, 0.0), Qt::AlignRight | Qt::AlignTop, text);
    }
}

}  // namespace lumi::loop
