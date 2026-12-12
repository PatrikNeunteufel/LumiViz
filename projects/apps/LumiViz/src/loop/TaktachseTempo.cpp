/**
 * @file TaktachseTempo.cpp
 * @brief Loop: die Tempo-Zeile der Taktachse (Loop_Konzept §4q; Spielweisen_Konzept SPT-5;
 *        Entscheide Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * Die Kopfzeile unter dem Lineal. Gezeichnet: die Vorgabe (Feld BPM) grau gestrichelt bis
 * zum ersten Punkt, die Rampen als Kurve nach der Tempoachse, ein Sprung als senkrechter
 * Strich, nach dem letzten Punkt sein Tempo gepunktet, an jedem Punkt die Zahl. Bedient wie
 * die Spuren im Instrument-Editor (SPT-2); das q einer Rampe im Menue.
 */
#include "loop/Taktachse.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue, fuehreDialogAus: in Tests abfragbar

#include <QActionGroup>
#include <QContextMenuEvent>
#include <QInputDialog>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

#include <algorithm>
#include <array>
#include <cmath>

namespace lumi::loop
{

namespace
{

constexpr int kTempoFang = 5;      ///< so weit daneben greift die Maus einen Punkt
constexpr int kTempoLuft = 4;      ///< frei oben und unten in der Zeile
const QColor kTempoFarbe(150, 95, 225);  ///< violett (Skizze SK-T1 a)

/// Die Zahl eines Tempos: ganz ohne Nachkomma, sonst eine Stelle.
QString tempoZahl(double bpm)
{
    return bpm == std::round(bpm) ? QString::number(bpm, 'f', 0) : QString::number(bpm, 'f', 1);
}

}  // namespace

QRect Taktachse::tempoRechteck() const
{
    return {kopfBreite(), zeileOben(-1), std::max(0, width() - kopfBreite()), zeileHoch(-1)};
}

TempoBereich Taktachse::tempoBereichJetzt() const
{
    return tempoBereich(m_loop.bpm, m_loop.tempo);
}

int Taktachse::yVonTempo(double bpm) const
{
    const QRect r = tempoRechteck();
    const TempoBereich b = tempoBereichJetzt();
    const double anteil = b.oben > b.unten ? std::clamp((bpm - b.unten) / (b.oben - b.unten), 0.0, 1.0) : 0.5;
    return r.top() + r.height() - kTempoLuft - static_cast<int>(std::lround(anteil * (r.height() - 2 * kTempoLuft)));
}

double Taktachse::tempoBeiY(int y) const
{
    const QRect r = tempoRechteck();
    const TempoBereich b = tempoBereichJetzt();
    const int spanne = std::max(1, r.height() - 2 * kTempoLuft);
    const double anteil = std::clamp(static_cast<double>(r.top() + r.height() - kTempoLuft - y) / spanne, 0.0, 1.0);
    return std::clamp(std::round(b.unten + anteil * (b.oben - b.unten)), b.unten, b.oben);
}

double Taktachse::tempoStelleBei(int x, bool frei) const
{
    const int jeTakt = std::max(1, m_loop.schritteJeTakt());
    const double stelle = static_cast<double>(stelleVon(x)) * jeTakt / static_cast<double>(kTicksJeTakt);
    return std::max(0.0, frei ? std::round(stelle * 100.0) / 100.0 : std::round(stelle));
}

int Taktachse::xVonTempoStelle(double schritt) const
{
    const int jeTakt = std::max(1, m_loop.schritteJeTakt());
    return xVon(std::llround(schritt / jeTakt * static_cast<double>(kTicksJeTakt)));
}

int Taktachse::tempoPunktBei(QPoint ort) const
{
    if (!m_geladen || zeileBei(ort.y()) != -1 || ort.x() < kopfBreite()) return -1;
    int bester = -1;
    int abstand = kTempoFang + 1;
    for (int i = 0; i < static_cast<int>(m_loop.tempo.size()); ++i)
    {
        const TempoPunkt& p = m_loop.tempo[static_cast<std::size_t>(i)];
        const int d = std::max(std::abs(ort.x() - xVonTempoStelle(p.stelle)), std::abs(ort.y() - yVonTempo(p.bpm)));
        if (d < abstand)
        {
            abstand = d;
            bester = i;
        }
    }
    return bester;
}

int Taktachse::tempoStrichBei(QPoint ort) const
{
    if (!m_geladen || zeileBei(ort.y()) != -1 || ort.x() < kopfBreite()) return -1;
    const std::vector<TempoPunkt>& punkte = m_loop.tempo;
    for (std::size_t i = 0; i + 1 < punkte.size(); ++i)
    {
        if (punkte[i + 1].stelle != punkte[i].stelle) continue;
        // der senkrechte Strich zwischen den Griffen, ohne die Griffe selbst
        const int a = yVonTempo(punkte[i].bpm);
        const int b = yVonTempo(punkte[i + 1].bpm);
        if (std::abs(ort.x() - xVonTempoStelle(punkte[i].stelle)) <= 3 && ort.y() >= std::min(a, b) + 4 &&
            ort.y() <= std::max(a, b) - 4)
            return static_cast<int>(i);
    }
    return -1;
}

QString Taktachse::tempoGeste(QPoint ort) const
{
    if (!m_geladen || zeileBei(ort.y()) != -1 || ort.x() < kopfBreite()) return {};
    if (const int punkt = tempoPunktBei(ort); punkt >= 0)
    {
        const TempoPunkt& p = m_loop.tempo[static_cast<std::size_t>(punkt)];
        return imTempoSprung(m_loop.tempo, static_cast<std::size_t>(punkt))
                   ? tr("Tempo %1 BPM — drag up or down: this side of the jump · Double-click: type it · Right-click: delete")
                         .arg(tempoZahl(p.bpm))
                   : tr("Tempo %1 BPM — drag: move the point · Shift+click: make it a jump · Double-click: type the tempo · "
                        "Right-click: delete, ramp shape")
                         .arg(tempoZahl(p.bpm));
    }
    if (tempoStrichBei(ort) >= 0) return tr("Drag sideways: move the jump");
    return tr("Click: add a tempo point here (Alt: off the grid) · Right-click: Clear tempo");
}

bool Taktachse::meldeTempo(Loop neu, const QString& was)
{
    richteTempo(neu.tempo, kBpmMin, kBpmMax);
    if (neu.tempo == m_loop.tempo) return false;
    uebernimm(neu, m_kanal, m_clip, was);
    return true;
}

bool Taktachse::setzeTempoPunkt(TempoPunkt punkt)
{
    Loop neu = m_loop;
    if (legeTempoPunkt(neu.tempo, punkt) < 0) return false;
    return meldeTempo(std::move(neu), tr("Add tempo point"));
}

bool Taktachse::setzeTempoSprung(int index, double bpm)
{
    Loop neu = m_loop;
    const int zweiter = legeTempoSprung(neu.tempo, index);
    if (zweiter < 0) return false;
    neu.tempo[static_cast<std::size_t>(zweiter)].bpm = bpm;
    return meldeTempo(std::move(neu), tr("Add tempo jump"));
}

bool Taktachse::setzeTempoWert(int index, double bpm)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    Loop neu = m_loop;
    neu.tempo[static_cast<std::size_t>(index)].bpm = bpm;
    return meldeTempo(std::move(neu), tr("Change tempo point"));
}

bool Taktachse::setzeTempoForm(int index, int q)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    Loop neu = m_loop;
    neu.tempo[static_cast<std::size_t>(index)].q = std::clamp(q, kTempoQMin, kTempoQMax);
    return meldeTempo(std::move(neu), tr("Change ramp shape"));
}

bool Taktachse::loescheTempoPunkt(int index)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return false;
    // an einem Sprung nur diese Seite: der andere Punkt bleibt, dort laeuft die Spur wieder als Linie
    Loop neu = m_loop;
    neu.tempo.erase(neu.tempo.begin() + index);
    return meldeTempo(std::move(neu), tr("Delete tempo point"));
}

bool Taktachse::leereTempo()
{
    if (m_loop.tempo.empty()) return false;
    Loop neu = m_loop;
    neu.tempo.clear();
    return meldeTempo(std::move(neu), tr("Clear tempo"));
}

void Taktachse::drueckeTempo(QPoint ort, Qt::KeyboardModifiers tasten)
{
    m_vorZug = m_loop;
    std::vector<TempoPunkt>& punkte = m_loop.tempo;
    m_tempoNeu = false;
    m_tempoSprungNeu = false;
    Griff griff = Griff::Tempo;
    int index = tempoPunktBei(ort);
    if (index >= 0)
    {
        const bool sprung = imTempoSprung(punkte, static_cast<std::size_t>(index));
        if ((tasten & Qt::ShiftModifier) != 0 && !sprung)
        {
            // Shift+Klick (§4q): zwei Punkte an derselben Stelle; gezogen wird der zweite, nur senkrecht
            index = legeTempoSprung(punkte, index);
            m_tempoSprungNeu = index >= 0;
            griff = Griff::TempoGriff;
        }
        else if (sprung)
            griff = Griff::TempoGriff;
    }
    else if (const int strich = tempoStrichBei(ort); strich >= 0)
    {
        index = strich;
        griff = Griff::TempoStrich;
    }
    else
    {
        // ein neuer Punkt mit dem Tempo der Linie an dieser Stelle, sofort ziehbar (§4q)
        const double stelle = tempoStelleBei(ort.x(), (tasten & Qt::AltModifier) != 0);
        index = legeTempoPunkt(punkte, TempoPunkt{stelle, m_loop.zeitachse().bpmBei(stelle), kTempoQVorgabe});
        m_tempoNeu = true;
    }
    if (index < 0)
    {
        m_loop = m_vorZug;
        return;
    }
    m_griff = griff;
    m_tempoIndex = index;
    m_zugLaeuft = false;
    m_zugStart = ort;
    setCursor(griff == Griff::TempoStrich ? Qt::SizeHorCursor : Qt::ClosedHandCursor);
    update();
}

void Taktachse::zieheTempo(QPoint ort, bool frei)
{
    std::vector<TempoPunkt>& punkte = m_loop.tempo;
    if (m_tempoIndex < 0 || m_tempoIndex >= static_cast<int>(punkte.size())) return;
    const auto i = static_cast<std::size_t>(m_tempoIndex);
    // ein Griff eines Sprungs nur senkrecht; der Strich beide Punkte waagrecht; sonst Stelle und
    // Tempo — zwischen den Nachbarn, die Reihenfolge bleibt
    const bool strich = m_griff == Griff::TempoStrich && i + 1 < punkte.size();
    const std::size_t letzter = strich ? i + 1 : i;
    if (m_griff != Griff::TempoGriff)
    {
        const double davor = i > 0 ? punkte[i - 1].stelle : -1.0;
        const double danach = letzter + 1 < punkte.size()
                                  ? punkte[letzter + 1].stelle
                                  : static_cast<double>(anzeigeTakte(m_loop)) * std::max(1, m_loop.schritteJeTakt());
        const double stelle = tempoStelleBei(ort.x(), frei);
        if (stelle > davor && stelle < danach)
            for (std::size_t k = i; k <= letzter; ++k) punkte[k].stelle = stelle;
    }
    if (!strich) punkte[i].bpm = tempoBeiY(ort.y());
    m_zugLaeuft = true;
    update();
    Q_EMIT hinweis(tr("Tempo %1 BPM").arg(tempoZahl(punkte[i].bpm)));
}

void Taktachse::frageTempoWert(int index)
{
    if (index < 0 || index >= static_cast<int>(m_loop.tempo.size())) return;
    QInputDialog dialog(this);
    dialog.setObjectName(QStringLiteral("loopTempoValueDialog"));
    dialog.setWindowTitle(tr("Tempo"));
    dialog.setLabelText(tr("Tempo in BPM"));
    dialog.setInputMode(QInputDialog::DoubleInput);
    dialog.setDoubleRange(kBpmMin, kBpmMax);
    dialog.setDoubleDecimals(1);
    dialog.setDoubleValue(m_loop.tempo[static_cast<std::size_t>(index)].bpm);
    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    (void)setzeTempoWert(index, dialog.doubleValue());
}

bool Taktachse::tempoMenue(const QContextMenuEvent& event)
{
    const QPoint ort = event.pos();
    if (!m_geladen || zeileBei(ort.y()) != -1) return false;
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("loopTempoMenu"));
    const int punkt = ort.x() >= kopfBreite() ? tempoPunktBei(ort) : -1;
    if (punkt >= 0)
    {
        menu.addAction(tr("Delete point"), this, [this, punkt] { (void)loescheTempoPunkt(punkt); });
        // TP1-1 a: die Kruemmung der Rampe, die hier beginnt — 1, 2, 3, Vorgabe 3
        QMenu* form = menu.addMenu(tr("Ramp shape"));
        form->setObjectName(QStringLiteral("loopTempoShapeMenu"));
        auto* gruppe = new QActionGroup(form);
        const int jetzt = m_loop.tempo[static_cast<std::size_t>(punkt)].q;
        const std::array<QString, 3> namen = {tr("1 — even over the steps"), tr("2 — even in time"),
                                              tr("3 — as players do (default)")};
        for (int q = kTempoQMin; q <= kTempoQMax; ++q)
        {
            QAction* a = form->addAction(namen[static_cast<std::size_t>(q - kTempoQMin)]);
            a->setCheckable(true);
            a->setChecked(q == jetzt);
            gruppe->addAction(a);
            connect(a, &QAction::triggered, this, [this, punkt, q] { (void)setzeTempoForm(punkt, q); });
        }
        form->setEnabled(beginntTempoRampe(m_loop.tempo, static_cast<std::size_t>(punkt)));
        menu.addSeparator();
    }
    QAction* leeren = menu.addAction(tr("Clear tempo"), this, [this] { (void)leereTempo(); });
    leeren->setEnabled(!m_loop.tempo.empty());
    lumi::ui::zeigeMenue(menu, event.globalPos());
    return true;
}

void Taktachse::zeichneTempo(QPainter& p)
{
    const int oben = zeileOben(-1);
    const int hoch = zeileHoch(-1);
    if (oben + hoch < kLinealHoehe || oben > height()) return;  // aus dem Fenster gerollt
    const QPalette pal = palette();
    const QColor text = pal.color(QPalette::Text);
    QColor leise = text;
    leise.setAlpha(130);
    QColor linie = text;
    linie.setAlpha(50);
    const Flaechen ausschnitte = flaechen();
    const QRect zeile(0, oben, width(), hoch);

    // --- die Zeile und ihr Kopf: „Tempo“, der Wertebereich, die Vorgabe aus dem Feld
    p.setClipRect(ausschnitte.zeilen.intersected(zeile));
    QColor grund = kTempoFarbe;  // ein Hauch der Farbe der Spur, auf hellem wie dunklem Grund
    grund.setAlpha(22);
    p.fillRect(zeile, grund);
    p.setPen(linie);
    p.drawLine(0, oben + hoch, width(), oben + hoch);
    const TempoBereich bereich = tempoBereichJetzt();
    QFont klein = font();
    klein.setPointSizeF(std::max(6.5, klein.pointSizeF() - 1.0));
    const QFontMetrics masse(klein);
    const int zeilenHoch = masse.height();
    const QRect kopf(8, oben + 2, kopfBreite() - 12, hoch - 4);
    QFont fett = font();
    fett.setBold(true);
    p.setFont(fett);
    p.setPen(text);
    if (namePasst(hoch)) p.drawText(kopf, Qt::AlignLeft | Qt::AlignTop, tr("Tempo"));
    p.setFont(klein);
    p.setPen(leise);
    if (hoch >= 3 * zeilenHoch + 4)
    {
        p.drawText(kopf.adjusted(0, zeilenHoch + 2, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                   tr("%1 – %2 BPM").arg(tempoZahl(std::round(bereich.unten))).arg(tempoZahl(std::round(bereich.oben))));
        p.drawText(kopf.adjusted(0, 2 * zeilenHoch + 2, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                   tr("♩ = %1 from BPM").arg(tempoZahl(m_loop.bpm)));
    }

    // --- die Spur rechts der Namensspalte
    const QRect r = tempoRechteck();
    p.setClipRect(ausschnitte.zeilenZeit.intersected(zeile));
    const int links = std::max(r.left(), xVon(0));
    const int rechts = std::min(width(), xVonTakt(anzeigeTakte(m_loop)));
    const std::vector<TempoPunkt>& punkte = m_loop.tempo;
    // die Vorgabe grau gestrichelt bis zum ersten Punkt, beschriftet (§4q)
    {
        const int y = yVonTempo(m_loop.bpm);
        const int bis = punkte.empty() ? rechts : xVonTempoStelle(punkte.front().stelle);
        QPen strich(leise, 1.2);
        strich.setStyle(Qt::DashLine);
        p.setPen(strich);
        p.drawLine(xVon(0), y, bis, y);
        if (punkte.empty() || bis - links > 70)
        {
            p.setPen(leise);
            const QRect feld(links + 4, y <= oben + hoch / 2 ? y + 1 : y - zeilenHoch - 1, 220, zeilenHoch);
            p.drawText(feld, Qt::AlignLeft | Qt::AlignVCenter, tr("%1 (BPM)").arg(tempoZahl(m_loop.bpm)));
        }
    }
    if (!punkte.empty())
    {
        const Tempoachse achse = m_loop.zeitachse();
        const int jeTakt = std::max(1, m_loop.schritteJeTakt());
        const auto stelleVonX = [&](int x) {
            return static_cast<double>(stelleVon(x)) * jeTakt / static_cast<double>(kTicksJeTakt);
        };
        // die Kurve mit Bruchteilen eines Pixels — auf ganze Pixel gerundet wird eine flache Rampe treppig
        const QRect rz = tempoRechteck();
        const TempoBereich b = tempoBereichJetzt();
        const auto yFein = [&](double bpm) {
            const double anteil = b.oben > b.unten ? std::clamp((bpm - b.unten) / (b.oben - b.unten), 0.0, 1.0) : 0.5;
            return rz.top() + rz.height() - kTempoLuft - anteil * (rz.height() - 2 * kTempoLuft);
        };
        // die Rampen als Kurve nach der Tempoachse, ein Sprung als senkrechter Strich
        for (std::size_t i = 0; i + 1 < punkte.size(); ++i)
        {
            const int xa = xVonTempoStelle(punkte[i].stelle);
            const int xb = xVonTempoStelle(punkte[i + 1].stelle);
            if (punkte[i + 1].stelle == punkte[i].stelle)
            {
                p.setPen(QPen(kTempoFarbe, 2.5));
                p.drawLine(xa, yVonTempo(punkte[i].bpm), xa, yVonTempo(punkte[i + 1].bpm));
                continue;
            }
            if (xb < r.left() || xa > width()) continue;
            QPainterPath pfad;
            pfad.moveTo(xa, yFein(punkte[i].bpm));
            for (int x = std::max(xa + 2, r.left()); x < std::min(xb, width() + 2); x += 2)
                pfad.lineTo(x, yFein(achse.bpmBei(std::clamp(stelleVonX(x), punkte[i].stelle, punkte[i + 1].stelle))));
            pfad.lineTo(xb, yFein(punkte[i + 1].bpm));
            p.setPen(QPen(kTempoFarbe, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawPath(pfad);
        }
        // nach dem letzten Punkt sein Tempo bis zum Ende, gepunktet
        QPen ende(kTempoFarbe, 1.5);
        ende.setStyle(Qt::DotLine);
        p.setPen(ende);
        const int yEnde = yVonTempo(punkte.back().bpm);
        p.drawLine(xVonTempoStelle(punkte.back().stelle), yEnde, rechts, yEnde);
        // die Punkte mit ihrer Zahl; der gezogene hell
        const bool zieht = m_griff == Griff::Tempo || m_griff == Griff::TempoGriff || m_griff == Griff::TempoStrich;
        p.setFont(klein);
        for (int i = 0; i < static_cast<int>(punkte.size()); ++i)
        {
            const TempoPunkt& punkt = punkte[static_cast<std::size_t>(i)];
            const int x = xVonTempoStelle(punkt.stelle);
            const int y = yVonTempo(punkt.bpm);
            const bool gezogen =
                zieht && (m_tempoIndex == i || (m_griff == Griff::TempoStrich && m_tempoIndex + 1 == i));
            p.setPen(kTempoFarbe);
            p.setBrush(gezogen ? QBrush(text) : QBrush(kTempoFarbe));
            p.drawEllipse(QPoint(x, y), 3, 3);
            p.setBrush(Qt::NoBrush);
            // die Zahl einmal je Hoehe: hat der Punkt davor dasselbe Tempo, steht sie dort schon
            if (i > 0 && punkte[static_cast<std::size_t>(i - 1)].bpm == punkt.bpm && !gezogen) continue;
            // an einem Sprung die Zahl rechts des zweiten, links des ersten
            const bool sprung = imTempoSprung(punkte, static_cast<std::size_t>(i));
            const bool zweiter = sprung && i > 0 && punkte[static_cast<std::size_t>(i - 1)].stelle == punkt.stelle;
            const QString zahl = tempoZahl(punkt.bpm);
            const int breit = masse.horizontalAdvance(zahl) + 2;
            const int zx = sprung ? (zweiter ? x + 5 : x - 5 - breit) : x - breit / 2;
            const int zy = sprung ? y - zeilenHoch / 2 : (y - zeilenHoch - 4 >= oben ? y - zeilenHoch - 4 : y + 5);
            p.setPen(text);
            p.drawText(QRect(zx, zy, breit, zeilenHoch), Qt::AlignCenter, zahl);
        }
    }
    p.setFont(font());
    p.setClipping(false);
}

}  // namespace lumi::loop
