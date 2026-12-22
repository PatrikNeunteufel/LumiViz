/**
 * @file KernAnsicht.cpp
 * @brief Loop: eine Kern-Schicht im Creator ansehen und bearbeiten (FU3 a, Stufe 34d; UF12 a, Stufe 31g)
 */

#include "loop/KernAnsicht.hpp"

#include "InstrumentModels/Kerne.hpp"
#include "UI/widgets/Bedienhilfe.hpp"
#include "loop/Boden.hpp"
#include "loop/KernKurvenEditor.hpp"
#include "loop/KoerperBauplan.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFont>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <variant>

namespace lumi::loop
{

namespace
{

const kern::KernTyp* typVon(const Schicht& schicht)
{
    return istKernSchicht(schicht) ? kern::kerne().typ(schicht.kernName.toStdString()) : nullptr;
}

QString qs(const std::string& text)
{
    return QString::fromStdString(text);
}

/// Eine Zahl kurz: drei gueltige Stellen, ohne Exponent zwischen 0,001 und 99 999.
QString zahlText(double wert)
{
    const double betrag = std::abs(wert);
    if (betrag != 0.0 && (betrag < 1e-3 || betrag >= 1e5)) return QString::number(wert, 'g', 3);
    if (betrag >= 1000.0) return QString::number(wert, 'f', 0);  // 9600, nicht 9599.69 und nicht 9.6e+03
    return QString::number(wert, 'g', 3);
}

QString mitEinheit(const QString& wert, const std::string& einheit)
{
    return einheit.empty() ? wert : wert + QLatin1Char(' ') + qs(einheit);
}

/// Die Farbe einer Marke der Belegkraft: gemessen gruen, Quelle blau, Rechnung grau, offen bernstein.
QColor belegFarbe(kern::Belegkraft b, const QPalette& farben)
{
    const bool dunkel = farben.color(QPalette::Window).lightness() < 128;
    switch (b)
    {
    case kern::Belegkraft::Gemessen: return dunkel ? QColor(110, 200, 120) : QColor(30, 130, 50);
    case kern::Belegkraft::Quelle: return dunkel ? QColor(120, 170, 240) : QColor(30, 90, 190);
    case kern::Belegkraft::Rechnung: return farben.color(QPalette::PlaceholderText);
    case kern::Belegkraft::Offen: return dunkel ? QColor(240, 180, 80) : QColor(170, 100, 0);
    }
    return farben.color(QPalette::WindowText);
}

/// Ein Layout leeren: seine Widgets und die verschachtelter Layouts loeschen.
void leere(QLayout* layout)
{
    while (QLayoutItem* teil = layout->takeAt(0))
    {
        if (QLayout* innen = teil->layout()) leere(innen);
        delete teil->widget();
        delete teil;
    }
}

/// Der Wert eines Reglers als Text (34m-10h-4): ein Anteil 0 … 1 in Prozent, Zeiten in ms, sonst mit der Einheit der Tafel.
QString stellText(double wert, const kern::ParameterAngabe& a)
{
    if (a.einheit.empty() && a.von == 0.0 && a.bis == 1.0) return QStringLiteral("%1 %").arg(std::lround(100.0 * wert));
    if (a.einheit == "s") return QStringLiteral("%1 ms").arg(std::lround(1000.0 * wert));
    return mitEinheit(zahlText(wert), a.einheit);
}

/// Die Stelle eines Werts auf seinem Regler und zurueck, auf der Skala der Tafel.
int stelleVon(double wert, const kern::ParameterAngabe& a)
{
    const double w = std::clamp(wert, a.von, a.bis);
    const double u = a.skala == kern::Skala::Logarithmisch && a.von > 0.0 ? std::log(w / a.von) / std::log(a.bis / a.von) : (w - a.von) / (a.bis - a.von);
    return static_cast<int>(std::lround(u * KernAnsicht::kReglerSchritte));
}

double wertAnStelle(int stelle, const kern::ParameterAngabe& a)
{
    const double u = static_cast<double>(stelle) / KernAnsicht::kReglerSchritte;
    const double w = a.skala == kern::Skala::Logarithmisch && a.von > 0.0 ? a.von * std::pow(a.bis / a.von, u) : a.von + u * (a.bis - a.von);
    // auf drei gueltige Stellen, wie er dasteht
    return std::clamp(QString::number(w, 'g', 3).toDouble(), a.von, a.bis);
}

double zahlVon(const kern::Wert* w, double sonst)
{
    const auto* d = w != nullptr ? std::get_if<double>(w) : nullptr;
    return d != nullptr ? *d : sonst;
}

bool hatEinstellbare(const kern::Parametertafel& tafel, const std::string& gruppe)
{
    return std::any_of(tafel.werte.begin(), tafel.werte.end(), [&](const kern::ParameterAngabe& a) { return a.einstellbar && a.gruppe == gruppe; });
}

QString tastenText(int note)
{
    return QStringLiteral("%1 (%2)").arg(tonName(note)).arg(note);
}

/// Ein Zahlenfeld fuer eine Taste: „F6 (89)“, getippt wird die Nummer.
class TastenZahl final : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;

protected:
    QString textFromValue(int wert) const override { return tastenText(wert); }
    int valueFromText(const QString& text) const override
    {
        const qsizetype klammer = text.indexOf(QLatin1Char('('));
        return (klammer < 0 ? text : text.mid(klammer + 1).chopped(text.endsWith(QLatin1Char(')')) ? 1 : 0)).trimmed().toInt();
    }
    QValidator::State validate(QString& /*text*/, int& /*ort*/) const override { return QValidator::Acceptable; }
};

/// Setzt diesen Wert ein Mensch? Nicht die gestimmten und den Bezug (beide setzt *Retune*).
bool vonHandSetzbar(const kern::Parametertafel& tafel, const kern::ParameterAngabe& a)
{
    return !a.gestimmt && a.name != tafel.bezugWert;
}

/// Traegt er schon den Schluessel von Hand?
bool istVonHand(const kern::Werte& werte, const kern::ParameterAngabe& a)
{
    const auto traegt = [](const std::vector<std::string>& q) { return std::find(q.begin(), q.end(), KernAnsicht::kVonHand) != q.end(); };
    const kern::Wert* w = werte.finde(a.name);
    if (w == nullptr) return false;
    if (const auto* k = std::get_if<kern::Kurve>(w)) return traegt(k->quellen);
    if (a.einstellbar) return *w != a.vorgabe;  // XB2 a: an der Vorgabe gemessen
    const std::vector<std::string>* q = werte.quellenVon(a.name);
    return q != nullptr && traegt(*q);
}

/// Ein Feld eines Eintrags als Zelle der Tabelle: Schalter ein Haken, Wahl eine Liste, Zahlen als Text; was sich so nicht
/// schreiben laesst (eine Kurve, eine Liste im Eintrag), nur als Kurzform.
void setzeZelle(QTableWidget& tabelle, int zeile, int spalte, const kern::Wert& wert, const kern::ParameterAngabe& feld)
{
    auto* zelle = new QTableWidgetItem;
    tabelle.setItem(zeile, spalte, zelle);
    if (const auto* d = std::get_if<double>(&wert))
        zelle->setText(QString::number(*d, 'g', 12));
    else if (const auto* g = std::get_if<std::int64_t>(&wert))
        zelle->setText(QString::number(*g));
    else if (const auto* b = std::get_if<bool>(&wert))
    {
        zelle->setFlags((zelle->flags() | Qt::ItemIsUserCheckable) & ~Qt::ItemIsEditable);
        zelle->setCheckState(*b ? Qt::Checked : Qt::Unchecked);
    }
    else if (const auto* t = std::get_if<std::string>(&wert))
    {
        auto* wahl = new QComboBox(&tabelle);
        for (const std::string& w : feld.wahlen) wahl->addItem(qs(w));
        wahl->setCurrentIndex(wahl->findText(qs(*t)));
        tabelle.setCellWidget(zeile, spalte, wahl);
    }
    else
    {
        const auto* l = std::get_if<kern::Liste>(&wert);
        zelle->setText(l != nullptr ? KernAnsicht::tr("%1 entries").arg(l->eintraege.size()) : KernAnsicht::tr("curve"));
        zelle->setFlags(zelle->flags() & ~Qt::ItemIsEditable);
    }
}

/// Die Zelle zurueck in den Wert (`wert` traegt den alten und seine Art); was keine Zahl ist, laesst ihn stehen. Eine Zahl
/// kommt in die Grenzen des Felds — unveraenderter Text laesst sie Bit fuer Bit.
void liesZelle(const QTableWidget& tabelle, int zeile, int spalte, kern::Wert& wert, const kern::ParameterAngabe& feld)
{
    const QTableWidgetItem* zelle = tabelle.item(zeile, spalte);
    if (zelle == nullptr) return;
    bool ok = false;
    const double zahl = QString(zelle->text()).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    ok = ok && std::isfinite(zahl);
    if (auto* d = std::get_if<double>(&wert))
    {
        if (ok && zelle->text() != QString::number(*d, 'g', 12)) *d = std::clamp(zahl, feld.von, feld.bis);
    }
    else if (auto* g = std::get_if<std::int64_t>(&wert))
    {
        if (ok) *g = std::llround(std::clamp(zahl, feld.von, feld.bis));
    }
    else if (auto* b = std::get_if<bool>(&wert))
        *b = zelle->checkState() == Qt::Checked;
    else if (auto* t = std::get_if<std::string>(&wert))
    {
        if (const auto* wahl = qobject_cast<const QComboBox*>(tabelle.cellWidget(zeile, spalte)); wahl != nullptr && wahl->currentIndex() >= 0)
            *t = wahl->currentText().toStdString();
    }
}

constexpr const char* kKurvenName = "kernKurve";  ///< Eigenschaft der Teile einer Zeile mit Kurve: ihr Name

}  // namespace

// =============================================================================
// KernKurvenBild
// =============================================================================

KernKurvenBild::KernKurvenBild(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(90, 18);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void KernKurvenBild::setze(const kern::Kurve& kurve, kern::Skala skala, int noteMin, int noteMax)
{
    m_werte.clear();
    m_eigene.clear();
    for (int note = noteMin; note <= noteMax; ++note)
    {
        m_werte.push_back(kern::wertAn(kurve, note, skala));
        if (std::any_of(kurve.abweichungen.begin(), kurve.abweichungen.end(), [note](const kern::NotenWert& a) { return a.note == note; }))
            m_eigene.push_back(note - noteMin);
    }
    update();
}

void KernKurvenBild::setzeGewaehlt(bool an)
{
    if (an == m_gewaehlt) return;
    m_gewaehlt = an;
    update();
}

void KernKurvenBild::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    if (m_gewaehlt)
    {
        QColor grund = palette().color(QPalette::Highlight);
        grund.setAlpha(50);
        p.fillRect(rect(), grund);
    }
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF feld = QRectF(rect()).adjusted(1.5, 2.5, -1.5, -2.5);
    p.setPen(QPen(palette().color(QPalette::Mid), 1.0));
    p.drawLine(feld.bottomLeft(), feld.bottomRight());
    if (m_werte.size() < 2) return;
    const auto [klein, gross] = std::minmax_element(m_werte.begin(), m_werte.end());
    const double spanne = *gross - *klein;
    const auto punkt = [&](std::size_t i) {
        const double x = feld.left() + feld.width() * static_cast<double>(i) / static_cast<double>(m_werte.size() - 1);
        const double anteil = spanne > 0.0 ? (m_werte[i] - *klein) / spanne : 0.5;
        return QPointF(x, feld.bottom() - anteil * feld.height());
    };
    QPainterPath weg(punkt(0));
    for (std::size_t i = 1; i < m_werte.size(); ++i) weg.lineTo(punkt(i));
    p.setPen(QPen(palette().color(QPalette::Highlight), 1.4));
    p.drawPath(weg);
    p.setPen(Qt::NoPen);
    p.setBrush(palette().color(QPalette::WindowText));
    for (const int i : m_eigene) p.drawEllipse(punkt(static_cast<std::size_t>(i)), 2.0, 2.0);
}

// =============================================================================
// KernAnsicht
// =============================================================================

KernAnsicht::KernAnsicht(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("creatorCoreView"));
    auto* aussen = new QVBoxLayout(this);
    aussen->setContentsMargins(0, 0, 0, 0);
    auto* kopfZeile = new QHBoxLayout;
    m_kopf = new QLabel(this);
    m_kopf->setObjectName(QStringLiteral("creatorCoreTitle"));
    QFont fett = m_kopf->font();
    fett.setBold(true);
    m_kopf->setFont(fett);
    m_ungemessen = new QLabel(tr("Unmeasured"), this);
    m_ungemessen->setObjectName(QStringLiteral("creatorCoreUnmeasured"));
    m_ungemessen->setToolTip(tr("At least one value that shapes the sound has not been measured on a recording yet — "
                                "it comes from a source, a calculation, or is open"));
    m_ungemessen->setStyleSheet(QStringLiteral("QLabel { border: 1px solid palette(mid); border-radius: 3px; padding: 0 4px; }"));
    kopfZeile->addWidget(m_kopf);
    kopfZeile->addWidget(m_ungemessen);
    kopfZeile->addStretch(1);
    aussen->addLayout(kopfZeile);
    m_unterzeile = new QLabel(this);
    m_unterzeile->setObjectName(QStringLiteral("creatorCoreInfo"));
    m_unterzeile->setEnabled(false);
    m_unterzeile->setWordWrap(true);
    aussen->addWidget(m_unterzeile);
    m_hinweis = new QLabel(tr("Click a curve to edit it. A value you change is marked \"Set by you\""), this);
    m_hinweis->setObjectName(QStringLiteral("creatorCoreHint"));
    m_hinweis->setEnabled(false);
    m_hinweis->setWordWrap(true);
    aussen->addWidget(m_hinweis);
    // §6a 6: passen gestimmte Werte nicht mehr, was sich geaendert hat, und Retune
    m_stimmZeile = new QWidget(this);
    auto* stimmReihe = new QHBoxLayout(m_stimmZeile);
    stimmReihe->setContentsMargins(0, 0, 0, 0);
    m_stimmText = new QLabel(m_stimmZeile);
    m_stimmText->setObjectName(QStringLiteral("creatorCoreTuned"));
    m_stimmText->setWordWrap(true);
    m_stimmKnopf = new QPushButton(tr("Retune"), m_stimmZeile);
    m_stimmKnopf->setObjectName(QStringLiteral("creatorCoreRetune"));
    m_stimmKnopf->setToolTip(tr("Calculate the tuned values and the output reference again from the values as they are now.\n"
                                "Runs in the background: seconds for a bar, minutes for a reed or a brass instrument,\n"
                                "up to more than an hour for a plucked instrument"));
    connect(m_stimmKnopf, &QPushButton::clicked, this, [this] {
        if (m_stimmtGerade)
            Q_EMIT stimmenAbbrechen();
        else
            Q_EMIT stimmenVerlangt();
    });
    stimmReihe->addWidget(m_stimmText, 1);
    stimmReihe->addWidget(m_stimmKnopf);
    m_stimmZeile->setVisible(false);
    aussen->addWidget(m_stimmZeile);

    m_inhalt = new QWidget;
    m_inhalt->setObjectName(QStringLiteral("creatorCoreValues"));
    m_gitter = new QGridLayout(m_inhalt);
    m_gitter->setContentsMargins(0, 0, 6, 0);
    m_gitter->setColumnStretch(1, 1);
    m_rollen = new QScrollArea(this);
    m_rollen->setObjectName(QStringLiteral("creatorCoreScroll"));
    m_rollen->setFrameShape(QFrame::NoFrame);
    m_rollen->setWidgetResizable(true);
    m_rollen->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rollen->setWidget(m_inhalt);
    m_rollen->viewport()->setAutoFillBackground(false);
    m_inhalt->setAutoFillBackground(false);
    aussen->addWidget(m_rollen, 1);

    // --- der Kurveneditor (§6a 5): eine Kurve, die gewaehlte
    m_kurvenFeld = new QWidget(this);
    m_kurvenFeld->setObjectName(QStringLiteral("creatorCoreCurveField"));
    auto* feld = new QVBoxLayout(m_kurvenFeld);
    feld->setContentsMargins(0, 0, 0, 0);
    auto* titelReihe = new QHBoxLayout;
    m_kurvenTitel = new QLabel(m_kurvenFeld);
    m_kurvenTitel->setObjectName(QStringLiteral("creatorCoreCurveTitle"));
    m_kurvenTitel->setFont(fett);
    m_kurveZurueck = new QPushButton(tr("Reset curve"), m_kurvenFeld);
    m_kurveZurueck->setObjectName(QStringLiteral("creatorCoreCurveReset"));
    m_kurveZurueck->setToolTip(tr("Back to the curve as the instrument was opened or last saved"));
    titelReihe->addWidget(m_kurvenTitel, 1);
    titelReihe->addWidget(m_kurveZurueck);
    feld->addLayout(titelReihe);
    m_editor = new KernKurvenEditor(m_kurvenFeld);
    feld->addWidget(m_editor, 1);
    m_kurvenHilfe = new QLabel(m_kurvenFeld);
    m_kurvenHilfe->setObjectName(QStringLiteral("creatorCoreCurveHint"));
    m_kurvenHilfe->setEnabled(false);
    m_kurvenHilfe->setWordWrap(true);
    feld->addWidget(m_kurvenHilfe);
    m_kurvenHerkunft = new QLabel(m_kurvenFeld);
    m_kurvenHerkunft->setObjectName(QStringLiteral("creatorCoreCurveOrigin"));
    m_kurvenHerkunft->setWordWrap(true);
    m_kurvenHerkunft->setTextInteractionFlags(Qt::TextSelectableByMouse);
    feld->addWidget(m_kurvenHerkunft);
    m_kurvenFeld->setVisible(false);
    aussen->addWidget(m_kurvenFeld);
    connect(m_editor, &KernKurvenEditor::kurveGeaendert, this, [this](const kern::Kurve& kurve) {
        if (!m_kurve.isEmpty()) Q_EMIT wertGeaendert(QString(m_kurve), kern::Wert(kurve));
    });
    connect(m_kurveZurueck, &QPushButton::clicked, this, [this] {
        const kern::KernTyp* typ = typVon(m_schicht);
        const kern::ParameterAngabe* a = typ != nullptr ? kern::findeAngabe(typ->tafel, m_kurve.toStdString()) : nullptr;
        if (a == nullptr) return;
        if (const kern::Wert* w = vorlageWert(*a)) Q_EMIT wertGeaendert(QString(m_kurve), kern::Wert(*w));
    });
}

QString KernAnsicht::kernTitel(const Schicht& schicht)
{
    if (const kern::KernTyp* typ = typVon(schicht)) return qs(typ->tafel.titel);
    return schicht.kernName;
}

QString KernAnsicht::belegkraftTitel(kern::Belegkraft belegkraft)
{
    switch (belegkraft)
    {
    case kern::Belegkraft::Gemessen: return tr("Measured");
    case kern::Belegkraft::Quelle: return tr("Source");
    case kern::Belegkraft::Rechnung: return tr("Computed");
    case kern::Belegkraft::Offen: return tr("Open");
    }
    return tr("Open");
}

bool KernAnsicht::ungemessen(const Schicht& schicht)
{
    const kern::KernTyp* typ = typVon(schicht);
    return typ != nullptr && kern::ungemessen(typ->tafel, schicht.kernWerte);
}

QString KernAnsicht::kopf() const
{
    return m_kopf->text();
}

QString KernAnsicht::unterzeile() const
{
    return m_unterzeile->text();
}

bool KernAnsicht::markeUngemessen() const
{
    return !m_ungemessen->isHidden();
}

void KernAnsicht::setzeMarkeHier(bool an)
{
    m_markeHier = an;
    baue();
}

void KernAnsicht::setzeGruppeZu(const QString& gruppe, bool zu)
{
    if (zu)
        m_zu.insert(gruppe);
    else
        m_zu.remove(gruppe);
    baue();
}

QSlider* KernAnsicht::reglerVon(const QString& name) const
{
    return m_stellwerte.value(name).schieber;
}

bool KernAnsicht::eventFilter(QObject* objekt, QEvent* ereignis)
{
    if (ereignis->type() == QEvent::Wheel && !objekt->property(kKurvenName).isValid())
    {
        ereignis->ignore();  // weiter an das Feld, das rollt
        return true;
    }
    if (ereignis->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent*>(ereignis)->button() == Qt::LeftButton)
    {
        if (const QVariant name = objekt->property(kKurvenName); name.isValid())
        {
            if (static_cast<QMouseEvent*>(ereignis)->modifiers() & Qt::ControlModifier)
                vergleicheKurve(name.toString());
            else
                waehleKurve(name.toString());
            return true;
        }
    }
    return QWidget::eventFilter(objekt, ereignis);
}

void KernAnsicht::waehleKurve(const QString& name)
{
    m_kurve = name;
    if (m_vergleich == name) m_vergleich.clear();
    for (auto it = m_stellwerte.cbegin(); it != m_stellwerte.cend(); ++it)
        if (it->bild != nullptr) it->bild->setzeGewaehlt(it.key() == m_kurve);
    zeigeKurve();
}

void KernAnsicht::vergleicheKurve(const QString& name)
{
    m_vergleich = name == m_vergleich || name == m_kurve ? QString() : name;
    zeigeKurve();
}

bool KernAnsicht::kurveOffen() const
{
    return m_teil == Teil::Kern && typVon(m_schicht) != nullptr;
}

void KernAnsicht::setzeVorlage(std::optional<Schicht> vorlage)
{
    m_vorlage = std::move(vorlage);
}

const kern::Wert* KernAnsicht::vorlageWert(const kern::ParameterAngabe& angabe) const
{
    if (m_vorlage && m_vorlage->kernName == m_schicht.kernName)
        if (const kern::Wert* w = m_vorlage->kernWerte.finde(angabe.name)) return w;
    return &angabe.vorgabe;
}

void KernAnsicht::setzeVonHand(Schicht& schicht, const QString& name, kern::Wert wert, const Schicht* vorlage)
{
    const kern::KernTyp* typ = typVon(schicht);
    const std::string schluessel = name.toStdString();
    const kern::ParameterAngabe* a = typ != nullptr ? kern::findeAngabe(typ->tafel, schluessel) : nullptr;
    if (a == nullptr) return;
    // ein Umfang bleibt richtig herum: ein Ende schiebt das andere nicht, es haelt vor ihm an
    if (auto* g = std::get_if<std::int64_t>(&wert))
    {
        const auto anderes = [&](const std::string& n) { return std::get_if<std::int64_t>(schicht.kernWerte.finde(n)); };
        if (schluessel == typ->tafel.umfangVon)
            if (const auto* bis = anderes(typ->tafel.umfangBis)) *g = std::min(*g, *bis);
        if (schluessel == typ->tafel.umfangBis)
            if (const auto* von = anderes(typ->tafel.umfangVon)) *g = std::max(*g, *von);
    }
    const kern::Wert* alt = vorlage != nullptr && vorlage->kernName == schicht.kernName ? vorlage->kernWerte.finde(schluessel) : nullptr;
    if (alt != nullptr && *alt == wert)
    {
        // wieder wie in der Vorlage: samt ihrem Beleg
        schicht.kernWerte.setze(schluessel, *alt);
        if (const std::vector<std::string>* q = vorlage->kernWerte.quellenVon(schluessel)) schicht.kernWerte.setzeQuellen(schluessel, *q);
        return;
    }
    if (auto* k = std::get_if<kern::Kurve>(&wert))
    {
        k->belegkraft = kern::Belegkraft::Offen;
        k->herkunft = "set by hand in the Instrument Creator";
        k->quellen = {kVonHand};
        schicht.kernWerte.setze(schluessel, std::move(wert));
        return;
    }
    schicht.kernWerte.setze(schluessel, std::move(wert));
    if (!a->einstellbar) schicht.kernWerte.setzeQuellen(schluessel, {kVonHand});
}

void KernAnsicht::setzeStimmung(bool laeuft, const QString& meldung)
{
    m_stimmtGerade = laeuft;
    m_stimmMeldung = meldung;
    zeigeStimmung();
}

QString KernAnsicht::stimmHinweis() const
{
    return m_stimmZeile->isHidden() ? QString() : m_stimmText->text();
}

void KernAnsicht::zeigeStimmung()
{
    const kern::KernTyp* typ = typVon(m_schicht);
    if (typ == nullptr || m_teil != Teil::Kern)
    {
        m_stimmZeile->setVisible(false);
        return;
    }
    QStringList veraltet;
    for (const std::string& n : kern::veralteteGestimmte(typ->tafel, m_schicht.kernWerte))
        if (const kern::ParameterAngabe* a = kern::findeAngabe(typ->tafel, n)) veraltet << qs(a->titel);
    QString text = m_stimmMeldung;
    if (m_stimmtGerade)
    {
        if (text.isEmpty()) text = tr("Retuning in the background — closing the window cancels it");
    }
    else if (!veraltet.isEmpty())
    {
        QStringList geaendert;
        for (const kern::ParameterAngabe& a : typ->tafel.werte)
        {
            if (a.gestimmt || !a.imAbdruck || a.name == typ->tafel.bezugWert) continue;
            const kern::Wert* w = m_schicht.kernWerte.finde(a.name);
            const kern::Wert* v = vorlageWert(a);
            if (w != nullptr && v != nullptr && *w != *v) geaendert << qs(a.titel);
        }
        text = geaendert.isEmpty() ? tr("The tuned values no longer fit: %1").arg(veraltet.join(QStringLiteral(", ")))
                                   : tr("%1 changed — the tuned values no longer fit: %2").arg(geaendert.join(QStringLiteral(", ")), veraltet.join(QStringLiteral(", ")));
        if (!m_stimmMeldung.isEmpty()) text = m_stimmMeldung + QLatin1Char('\n') + text;
    }
    m_stimmText->setText(text);
    m_stimmKnopf->setVisible(m_stimmtGerade || !veraltet.isEmpty());
    m_stimmKnopf->setText(m_stimmtGerade ? tr("Cancel") : tr("Retune"));
    m_stimmKnopf->setEnabled(!m_stimmtGerade || m_stimmMeldung.isEmpty());
    m_stimmZeile->setVisible(!text.isEmpty());
}

void KernAnsicht::bearbeiteListe(const kern::ParameterAngabe& angabe)
{
    const kern::Wert* w = m_schicht.kernWerte.finde(angabe.name);
    const auto* liste = w != nullptr ? std::get_if<kern::Liste>(w) : nullptr;
    if (liste == nullptr) return;
    kern::Liste neu = *liste;

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("creatorCoreListDialog"));
    dialog.setWindowTitle(tr("Edit %1").arg(qs(angabe.titel)));
    auto* aufbau = new QVBoxLayout(&dialog);
    auto* tabelle = new QTableWidget(&dialog);
    tabelle->setObjectName(QStringLiteral("creatorCoreListTable"));
    tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    const int spalten = static_cast<int>(angabe.felder.size());
    tabelle->setColumnCount(spalten);
    for (int s = 0; s < spalten; ++s)
    {
        const kern::ParameterAngabe& feld = angabe.felder[static_cast<std::size_t>(s)];
        auto* kopf = new QTableWidgetItem(feld.einheit.empty() ? qs(feld.titel) : QStringLiteral("%1 (%2)").arg(qs(feld.titel), qs(feld.einheit)));
        if (feld.art == kern::WertArt::Zahl || feld.art == kern::WertArt::Ganzzahl)
            kopf->setToolTip(tr("%1 to %2").arg(zahlText(feld.von), zahlText(feld.bis)));
        tabelle->setHorizontalHeaderItem(s, kopf);
    }
    const auto fuelle = [&] {
        tabelle->setRowCount(0);
        tabelle->setRowCount(static_cast<int>(neu.eintraege.size()));
        for (int z = 0; z < tabelle->rowCount(); ++z)
            for (int s = 0; s < spalten; ++s)
                if (const kern::ParameterAngabe& feld = angabe.felder[static_cast<std::size_t>(s)]; const kern::Wert* v = neu.eintraege[static_cast<std::size_t>(z)].finde(feld.name))
                    setzeZelle(*tabelle, z, s, *v, feld);
    };
    const auto lies = [&] {
        for (int z = 0; z < tabelle->rowCount(); ++z)
            for (int s = 0; s < spalten; ++s)
                if (const kern::ParameterAngabe& feld = angabe.felder[static_cast<std::size_t>(s)]; kern::Wert* v = neu.eintraege[static_cast<std::size_t>(z)].finde(feld.name))
                    liesZelle(*tabelle, z, s, *v, feld);
    };
    fuelle();
    aufbau->addWidget(tabelle, 1);

    auto* reihe = new QHBoxLayout;
    auto* dazu = new QPushButton(tr("Add"), &dialog);
    dazu->setObjectName(QStringLiteral("creatorCoreListAdd"));
    dazu->setToolTip(tr("A copy of the selected entry, behind it"));
    auto* weg = new QPushButton(tr("Remove"), &dialog);
    weg->setObjectName(QStringLiteral("creatorCoreListRemove"));
    const auto knoepfe = [&] {
        dazu->setEnabled(neu.eintraege.size() < angabe.eintraegeMax);
        weg->setEnabled(neu.eintraege.size() > angabe.eintraegeMin);
    };
    const auto gewaehlt = [&] { return tabelle->currentRow() >= 0 ? tabelle->currentRow() : tabelle->rowCount() - 1; };
    connect(dazu, &QPushButton::clicked, &dialog, [&] {
        lies();
        const int z = gewaehlt();
        kern::Werte eintrag;
        if (z >= 0)
            eintrag = neu.eintraege[static_cast<std::size_t>(z)];
        else
            for (const kern::ParameterAngabe& feld : angabe.felder) eintrag.setze(feld.name, feld.vorgabe);
        neu.eintraege.insert(neu.eintraege.begin() + (z + 1), std::move(eintrag));
        fuelle();
        tabelle->setCurrentCell(z + 1, 0);
        knoepfe();
    });
    connect(weg, &QPushButton::clicked, &dialog, [&] {
        const int z = gewaehlt();
        if (z < 0) return;
        lies();
        neu.eintraege.erase(neu.eintraege.begin() + z);
        fuelle();
        knoepfe();
    });
    knoepfe();
    reihe->addWidget(dazu);
    reihe->addWidget(weg);
    reihe->addStretch(1);
    auto* fertig = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(fertig, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(fertig, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    reihe->addWidget(fertig);
    aufbau->addLayout(reihe);
    tabelle->resizeColumnsToContents();
    dialog.resize(std::clamp(tabelle->horizontalHeader()->length() + 80, 420, 1100), 360);

    if (lumi::ui::fuehreDialogAus(dialog) != QDialog::Accepted) return;
    lies();
    if (!(neu == *liste)) Q_EMIT wertGeaendert(qs(angabe.name), kern::Wert(std::move(neu)));
}

void KernAnsicht::zeigeKurve()
{
    const kern::KernTyp* typ = typVon(m_schicht);
    if (typ == nullptr || m_teil != Teil::Kern) return;
    const kern::ParameterAngabe* a = kern::findeAngabe(typ->tafel, m_kurve.toStdString());
    const kern::Wert* w = a != nullptr ? m_schicht.kernWerte.finde(a->name) : nullptr;
    const auto* k = w != nullptr ? std::get_if<kern::Kurve>(w) : nullptr;
    m_editor->setVisible(k != nullptr);
    m_kurveZurueck->setVisible(k != nullptr);
    m_kurvenHilfe->setVisible(k != nullptr);
    m_kurvenHerkunft->setVisible(k != nullptr);
    if (k == nullptr)
    {
        m_kurvenTitel->setText(tr("One sound for the whole instrument"));
        return;
    }
    const bool frei = vonHandSetzbar(typ->tafel, *a);
    const auto [von, bis] = kern::tastenumfang(typ->tafel, m_schicht.kernWerte);
    m_kurvenTitel->setText(a->einheit.empty() ? qs(a->titel) : QStringLiteral("%1 (%2)").arg(qs(a->titel), qs(a->einheit)));
    m_editor->setze(*k, KernKurvenEditor::Angabe{qs(a->einheit), a->von, a->bis, a->skala, von, bis, frei});
    const kern::ParameterAngabe* zweite = m_vergleich.isEmpty() ? nullptr : kern::findeAngabe(typ->tafel, m_vergleich.toStdString());
    const kern::Wert* z = zweite != nullptr ? m_schicht.kernWerte.finde(zweite->name) : nullptr;
    const auto* zk = z != nullptr ? std::get_if<kern::Kurve>(z) : nullptr;
    m_editor->setzeVergleich(zk != nullptr ? *zk : kern::Kurve{}, zweite != nullptr ? zweite->skala : kern::Skala::Linear,
                             zweite != nullptr ? qs(zweite->titel) : QString());
    m_kurvenHilfe->setText(frei ? tr("Drag a point · double-click adds one · right-click a key to give it its own value · Ctrl+click another curve to compare")
                                : tr("Tuned by the program — Retune calculates it from the other values · Ctrl+click another curve to compare"));
    const kern::Wert* v = vorlageWert(*a);
    m_kurveZurueck->setEnabled(frei && v != nullptr && *v != *w && !std::get<kern::Kurve>(*v).punkte.empty());
    const QString beleg = belegkraftTitel(k->belegkraft);
    m_kurvenHerkunft->setText(k->herkunft.empty() ? beleg : beleg + QStringLiteral(": ") + qs(k->herkunft));
}

void KernAnsicht::zeigeWerte()
{
    const kern::KernTyp* typ = typVon(m_schicht);
    if (typ == nullptr) return;
    const auto [noteMin, noteMax] = kern::tastenumfang(typ->tafel, m_schicht.kernWerte);
    for (const kern::ParameterAngabe& a : typ->tafel.werte)
    {
        const auto ort = m_stellwerte.constFind(qs(a.name));
        if (ort == m_stellwerte.constEnd()) continue;
        const Stellwert& stell = *ort;
        const kern::Wert* w = m_schicht.kernWerte.finde(a.name);
        const std::string grund = a.einstellbar && typ->ohneWirkung ? typ->ohneWirkung(m_schicht.kernWerte, a.name) : std::string();
        const bool eigen = istVonHand(m_schicht.kernWerte, a);
        QString text = tr("missing");
        kern::Belegkraft beleg = a.belegkraft;
        QString herkunft = qs(a.herkunft);
        if (a.einstellbar)
        {
            const double wert = zahlVon(w, zahlVon(&a.vorgabe, a.von));
            text = grund.empty() ? stellText(wert, a) : qs(grund);
            if (stell.schieber != nullptr)
            {
                const QSignalBlocker ruhe(stell.schieber);
                if (!stell.schieber->isSliderDown()) stell.schieber->setValue(stelleVon(wert, a));
                stell.schieber->setEnabled(grund.empty());
                stell.wert->setEnabled(grund.empty());
            }
        }
        else if (w != nullptr)
        {
            if (const auto* k = std::get_if<kern::Kurve>(w))
            {
                beleg = k->belegkraft;
                herkunft = qs(k->herkunft);
                double klein = 0.0;
                double gross = 0.0;
                for (int note = noteMin; note <= noteMax; ++note)
                {
                    const double v = kern::wertAn(*k, note, a.skala);
                    klein = note == noteMin ? v : std::min(klein, v);
                    gross = note == noteMin ? v : std::max(gross, v);
                }
                text = klein == gross ? mitEinheit(zahlText(klein), a.einheit)
                                      : mitEinheit(QStringLiteral("%1 … %2").arg(zahlText(klein), zahlText(gross)), a.einheit);
                if (!k->abweichungen.empty()) text += tr(" · %1 own").arg(k->abweichungen.size());
                if (stell.bild != nullptr) stell.bild->setze(*k, a.skala, noteMin, noteMax);
            }
            else if (const auto* d = std::get_if<double>(w))
            {
                text = mitEinheit(zahlText(*d), a.einheit);
                if (stell.schieber != nullptr && !stell.schieber->isSliderDown())
                {
                    const QSignalBlocker ruhe(stell.schieber);
                    stell.schieber->setValue(stelleVon(*d, a));
                }
            }
            else if (const auto* g = std::get_if<std::int64_t>(w))
            {
                text = a.einheit == "MIDI" ? tastenText(static_cast<int>(*g)) : mitEinheit(QString::number(*g), a.einheit);
                if (stell.zahl != nullptr)
                {
                    const QSignalBlocker ruhe(stell.zahl);
                    stell.zahl->setValue(static_cast<int>(*g));
                }
            }
            else if (const auto* b = std::get_if<bool>(w))
            {
                text = *b ? tr("on") : tr("off");
                if (stell.haken != nullptr)
                {
                    const QSignalBlocker ruhe(stell.haken);
                    stell.haken->setChecked(*b);
                }
            }
            else if (const auto* t = std::get_if<std::string>(w))
            {
                text = qs(*t);
                if (stell.wahl != nullptr)
                {
                    const QSignalBlocker ruhe(stell.wahl);
                    stell.wahl->setCurrentIndex(stell.wahl->findText(text));
                }
            }
            else if (const auto* l = std::get_if<kern::Liste>(w))
                text = tr("%1 entries").arg(l->eintraege.size());
        }
        const QString belegText = !grund.empty() ? QString() : eigen ? tr("Set by you") : belegkraftTitel(beleg);
        // der Tooltip einer von Hand gesetzten Zahl nennt weiter, woher ihre Vorgabe kommt
        const QString hilfe = herkunft.isEmpty() ? belegkraftTitel(beleg) : belegkraftTitel(beleg) + QStringLiteral(": ") + herkunft;
        if (stell.wert != nullptr) stell.wert->setText(text);
        if (stell.marke != nullptr)
        {
            stell.marke->setText(belegText);
            QPalette farben = stell.marke->palette();
            farben.setColor(QPalette::WindowText, eigen ? palette().color(QPalette::WindowText) : belegFarbe(beleg, palette()));
            stell.marke->setPalette(farben);
            for (QLabel* teil : {stell.name, stell.wert, stell.marke})
                if (teil != nullptr) teil->setToolTip(hilfe);
        }
        if (stell.zeile < m_zeilen.size())
            m_zeilen[stell.zeile] = QStringLiteral("%1 / %2: %3 [%4]").arg(qs(a.gruppe), qs(a.titel), text, belegText);
    }
}

void KernAnsicht::zeige(const Schicht& schicht, Teil teil)
{
    // derselbe Kern und derselbe Kasten: nichts neu bauen, nur nachfuehren — ein Bedienteil meldet vielleicht gerade selbst
    if (typVon(schicht) != nullptr && teil == m_teil && m_schicht.kernName == schicht.kernName &&
        (teil == Teil::Koerper ? m_koerperWahl != nullptr : !m_stellwerte.isEmpty()))
    {
        m_schicht = schicht;
        zeigeKopf();
        if (teil == Teil::Koerper)
        {
            zeigeKoerper();
            return;
        }
        zeigeWerte();
        zeigeKurve();
        zeigeStimmung();
        return;
    }
    if (m_schicht.kernName != schicht.kernName) m_stimmMeldung.clear();
    // hat der Kern Werte zum Stellen, stehen sie oben, und die uebrigen Gruppen sind zuerst zu
    if (const kern::KernTyp* typ = typVon(schicht); typ != nullptr && !m_gefaltet.contains(schicht.kernName) &&
                                                    std::any_of(typ->tafel.gruppen.begin(), typ->tafel.gruppen.end(),
                                                                [&](const std::string& g) { return hatEinstellbare(typ->tafel, g); }))
    {
        m_gefaltet.insert(schicht.kernName);
        for (const std::string& g : typ->tafel.gruppen)
            if (!hatEinstellbare(typ->tafel, g)) m_zu.insert(qs(g));
    }
    m_schicht = schicht;
    m_teil = teil;
    baue();
}

void KernAnsicht::zeigeKoerper()
{
    const QString& verweis = m_schicht.koerper;
    const std::shared_ptr<const BodenImKlang> boden = verweis.isEmpty() ? nullptr : bodenVon(verweis);
    QString wert = tr("none — the force at the bridge, both sides alike");
    if (!verweis.isEmpty()) wert = boden ? verweis : tr("%1 (not found)").arg(verweis);
    m_zeilen = QStringList{QStringLiteral("Body: %1").arg(wert)};
    if (m_koerperWahl == nullptr) return;
    const QSignalBlocker ruhe(m_koerperWahl);
    int platz = m_koerperWahl->findData(verweis);
    if (platz < 0)
    {
        m_koerperWahl->addItem(boden ? verweis : wert, verweis);
        platz = m_koerperWahl->count() - 1;
    }
    m_koerperWahl->setCurrentIndex(platz);
    if (boden == nullptr)
    {
        m_koerperOrte->setText(tr("—"));
        return;
    }
    const std::vector<std::string>& orte = boden->koerper.hoerorte;
    const auto ort = [&orte](int i) { return i >= 0 && i < static_cast<int>(orte.size()) ? qs(orte[static_cast<std::size_t>(i)]) : QString(); };
    m_koerperOrte->setText(boden->links == boden->rechts ? ort(boden->links) : tr("%1 · %2").arg(ort(boden->links), ort(boden->rechts)));
}

void KernAnsicht::zeigeKopf()
{
    const kern::KernTyp* typ = typVon(m_schicht);
    if (typ == nullptr) return;
    const kern::Parametertafel& tafel = typ->tafel;
    // die Marke steht im Creator neben Type (§6a 2); hier nur, wo die Ansicht allein steht
    m_ungemessen->setVisible(m_markeHier && m_teil == Teil::Kern && kern::ungemessen(tafel, m_schicht.kernWerte));
    if (m_teil == Teil::Koerper)
    {
        // FU1 a: der Koerper an der Schicht — die App faltet die Kraft des Kerns mit seiner Antwort
        m_kopf->setText(tr("Body"));
        m_unterzeile->setText(tr("The resonance body the force of the core sounds through, heard at two places above it"));
        return;
    }
    m_kopf->setText(tr("Core · %1").arg(qs(tafel.titel)));
    // KS1 a: der Umfang des Instruments, wo der Kern vielen dient (sonst der der Tafel)
    const auto [noteMin, noteMax] = kern::tastenumfang(tafel, m_schicht.kernWerte);
    // NT1 a (Skizze S273): nennt der Kern seine Tasten, die Zahl der spielbaren, am Alphorn mit den Naturtoenen
    const std::vector<kern::SpielbareTaste> spielbar = kern::spielbareTasten(*typ, m_schicht.kernWerte);
    const bool luecken = static_cast<int>(spielbar.size()) != noteMax - noteMin + 1;
    if (!luecken)
        m_unterzeile->setText(tr("Core %1 · keys %2 to %3").arg(qs(tafel.kern), tastenText(noteMin), tastenText(noteMax)));
    else if (!spielbar.empty() && spielbar.front().naturton > 0 && spielbar.back().naturton > 0)
        m_unterzeile->setText(tr("Core %1 · natural tones %2–%3 on keys %4 to %5 · %6 playable keys")
                                  .arg(qs(tafel.kern))
                                  .arg(spielbar.front().naturton)
                                  .arg(spielbar.back().naturton)
                                  .arg(tastenText(noteMin), tastenText(noteMax))
                                  .arg(static_cast<int>(spielbar.size())));
    else
        m_unterzeile->setText(tr("Core %1 · keys %2 to %3 · %4 playable keys")
                                  .arg(qs(tafel.kern), tastenText(noteMin), tastenText(noteMax))
                                  .arg(static_cast<int>(spielbar.size())));
}

void KernAnsicht::baue()
{
    // das Gitter von vorn: eine Tafel hat wenige Dutzend Zeilen (eine Zeile mit Kurve ist ein eigenes Layout)
    leere(m_gitter);
    m_zeilen.clear();
    m_gruppenNamen.clear();
    m_stellwerte.clear();
    m_koerperWahl = nullptr;
    m_koerperOrte = nullptr;
    const kern::KernTyp* typ = typVon(m_schicht);
    const Schicht& s = m_schicht;

    if (typ == nullptr)
    {
        m_kopf->setText(tr("Core · %1").arg(s.kernName));
        m_unterzeile->setText(tr("This program does not know the core \"%1\"").arg(s.kernName));
        m_ungemessen->setVisible(false);
        m_hinweis->setVisible(false);
        m_stimmZeile->setVisible(false);
        return;
    }
    const kern::Parametertafel& tafel = typ->tafel;
    zeigeKopf();
    m_hinweis->setVisible(m_teil == Teil::Kern);
    // 34m-10h-4 (XB2 a): die Gruppen zum Stellen zuerst
    std::vector<std::string> gruppen = tafel.gruppen;
    std::stable_partition(gruppen.begin(), gruppen.end(), [&](const std::string& g) { return hatEinstellbare(tafel, g); });

    if (m_teil == Teil::Koerper)
    {
        // UF12 a: der Koerper aus der Liste der mitgelieferten oder „none“; der Hoerort gehoert zu ihm und wird nur genannt
        m_koerperWahl = new QComboBox(m_inhalt);
        m_koerperWahl->setObjectName(QStringLiteral("creatorCoreBody"));
        m_koerperWahl->setToolTip(tr("The bodies that come with the program. A key without a point on the bridge of the body plays without it"));
        m_koerperWahl->installEventFilter(this);
        m_koerperWahl->addItem(tr("none"), QString());
        for (const QString& datei : QDir(mitgelieferterKoerperOrdner()).entryList({QStringLiteral("*.lvinstbody")}, QDir::Files, QDir::Name))
        {
            const QString name = datei.chopped(static_cast<qsizetype>(std::string_view(".lvinstbody").size()));
            m_koerperWahl->addItem(name, QStringLiteral("lib:") + name);
        }
        m_koerperOrte = new QLabel(m_inhalt);
        m_koerperOrte->setObjectName(QStringLiteral("creatorCoreBodyPlaces"));
        m_koerperOrte->setToolTip(tr("Where the body is heard, left and right — part of the body, not a setting"));
        connect(m_koerperWahl, &QComboBox::currentIndexChanged, this,
                [this](int platz) { Q_EMIT koerperGeaendert(m_koerperWahl->itemData(platz).toString()); });
        m_gitter->addWidget(new QLabel(tr("Body"), m_inhalt), 0, 0);
        m_gitter->addWidget(m_koerperWahl, 0, 1);
        m_gitter->addWidget(new QLabel(tr("Heard at"), m_inhalt), 1, 0);
        m_gitter->addWidget(m_koerperOrte, 1, 1, 1, 2);
        m_gitter->setRowStretch(2, 1);
        m_stimmZeile->setVisible(false);
        zeigeKoerper();
        return;
    }
    // eine Kurve steht immer im Editor: die gewaehlte, sonst die erste, die sich aendern laesst
    if (const kern::ParameterAngabe* a = kern::findeAngabe(tafel, m_kurve.toStdString()); a == nullptr || a->art != kern::WertArt::Kurve)
    {
        m_kurve.clear();
        for (const kern::ParameterAngabe& w : tafel.werte)
            if (w.art == kern::WertArt::Kurve && (m_kurve.isEmpty() || (vonHandSetzbar(tafel, w) && !vonHandSetzbar(tafel, *kern::findeAngabe(tafel, m_kurve.toStdString())))))
                m_kurve = qs(w.name);
    }

    int zeile = 0;
    for (const std::string& gruppeStd : gruppen)
    {
        const QString gruppe = qs(gruppeStd);
        m_gruppenNamen << gruppe;
        const bool zu = m_zu.contains(gruppe);
        auto* kopf = new QToolButton(m_inhalt);
        kopf->setObjectName(QStringLiteral("creatorCoreGroup_") + gruppe);
        kopf->setText(gruppe);
        kopf->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        kopf->setArrowType(zu ? Qt::RightArrow : Qt::DownArrow);
        kopf->setAutoRaise(true);
        kopf->setCursor(Qt::PointingHandCursor);
        kopf->setToolTip(tr("Click to fold or unfold this group"));
        QFont fett = kopf->font();
        fett.setBold(true);
        kopf->setFont(fett);
        // verzoegert: das Neubauen loescht den Knopf, der gerade meldet
        connect(kopf, &QToolButton::clicked, this, [this, gruppe] { setzeGruppeZu(gruppe, !gruppeZu(gruppe)); }, Qt::QueuedConnection);
        m_gitter->addWidget(kopf, zeile, 0, 1, 2, Qt::AlignLeft);
        if (hatEinstellbare(tafel, gruppeStd) && !zu)
        {
            auto* vorgaben = new QPushButton(tr("Defaults"), m_inhalt);
            vorgaben->setObjectName(QStringLiteral("creatorCoreDefaults"));
            vorgaben->setToolTip(tr("Set the values of this group back to those of the core"));
            connect(vorgaben, &QPushButton::clicked, this, [this, gruppeStd, typ] {
                for (const kern::ParameterAngabe& a : typ->tafel.werte)
                    if (a.einstellbar && a.gruppe == gruppeStd) Q_EMIT wertGeaendert(qs(a.name), kern::Wert(zahlVon(&a.vorgabe, a.von)));
            });
            m_gitter->addWidget(vorgaben, zeile, 2, Qt::AlignRight);
        }
        ++zeile;
        for (const kern::ParameterAngabe& a : tafel.werte)
        {
            if (a.gruppe != gruppeStd) continue;
            // Text, Marke und Stellung setzt `zeigeWerte`
            Stellwert stell;
            stell.zeile = m_zeilen.size();
            m_zeilen << QString();
            if (zu)
            {
                m_stellwerte.insert(qs(a.name), stell);
                continue;
            }
            const std::string& name = a.name;
            stell.name = new QLabel(qs(a.titel), m_inhalt);
            stell.wert = new QLabel(m_inhalt);
            stell.wert->setObjectName(QStringLiteral("creatorCoreValue_") + qs(name));
            stell.marke = new QLabel(m_inhalt);
            stell.marke->setObjectName(QStringLiteral("creatorCoreEvidence_") + qs(name));
            QWidget* teil = nullptr;  // was sich bedienen laesst
            if (a.art == kern::WertArt::Kurve)
            {
                stell.bild = new KernKurvenBild(m_inhalt);
                stell.bild->setObjectName(QStringLiteral("creatorCoreCurve_") + qs(name));
                stell.bild->setzeGewaehlt(qs(name) == m_kurve);
                for (QWidget* w : {static_cast<QWidget*>(stell.name), static_cast<QWidget*>(stell.bild), static_cast<QWidget*>(stell.wert)})
                {
                    w->setProperty(kKurvenName, qs(name));
                    w->setCursor(Qt::PointingHandCursor);
                    w->installEventFilter(this);
                }
                teil = stell.bild;
            }
            else if (!vonHandSetzbar(tafel, a))
            {
                // nur Text: der Bezug des Ausgangs, gestimmte Listen
            }
            else if (a.art == kern::WertArt::Liste)
            {
                auto* knopf = new QPushButton(tr("Edit..."), m_inhalt);
                knopf->setObjectName(QStringLiteral("creatorCoreList_") + qs(name));
                connect(knopf, &QPushButton::clicked, this, [this, angabe = &a] { bearbeiteListe(*angabe); });
                teil = knopf;
            }
            else if (a.art == kern::WertArt::Zahl)
            {
                stell.schieber = new QSlider(Qt::Horizontal, m_inhalt);
                stell.schieber->setObjectName(QStringLiteral("creatorCoreSlider_") + qs(name));
                stell.schieber->setRange(0, kReglerSchritte);
                stell.schieber->setPageStep(kReglerSchritte / 20);
                stell.schieber->setMinimumWidth(120);
                stell.schieber->setToolTip(a.herkunft.empty() ? belegkraftTitel(a.belegkraft) : belegkraftTitel(a.belegkraft) + QStringLiteral(": ") + qs(a.herkunft));
                // klangbestimmende Werte rechnen Bilder und Pegel neu: gemeldet beim Loslassen, der Text laeuft mit
                stell.schieber->setTracking(a.einstellbar);
                connect(stell.schieber, &QSlider::sliderMoved, this, [this, angabe = &a](int stelle) {
                    if (QLabel* text = m_stellwerte.value(qs(angabe->name)).wert) text->setText(stellText(wertAnStelle(stelle, *angabe), *angabe));
                });
                connect(stell.schieber, &QSlider::valueChanged, this,
                        [this, angabe = &a](int stelle) { Q_EMIT wertGeaendert(qs(angabe->name), kern::Wert(wertAnStelle(stelle, *angabe))); });
                stell.wert->setMinimumWidth(stell.wert->fontMetrics().horizontalAdvance(QStringLiteral("0000 m/s²")));
                teil = stell.schieber;
            }
            else if (a.art == kern::WertArt::Ganzzahl)
            {
                stell.zahl = a.einheit == "MIDI" ? new TastenZahl(m_inhalt) : new QSpinBox(m_inhalt);
                stell.zahl->setObjectName(QStringLiteral("creatorCoreNumber_") + qs(name));
                stell.zahl->setRange(static_cast<int>(a.von), static_cast<int>(a.bis));
                stell.zahl->setKeyboardTracking(false);
                if (a.einheit != "MIDI" && !a.einheit.empty()) stell.zahl->setSuffix(QLatin1Char(' ') + qs(a.einheit));
                connect(stell.zahl, &QSpinBox::valueChanged, this, [this, angabe = &a](int wert) {
                    Q_EMIT wertGeaendert(qs(angabe->name), kern::Wert(static_cast<std::int64_t>(wert)));
                    zeigeWerte();  // hielt ein Umfang vor seinem anderen Ende an, steht das Feld sonst daneben
                });
                teil = stell.zahl;
            }
            else if (a.art == kern::WertArt::Schalter)
            {
                stell.haken = new QCheckBox(m_inhalt);
                stell.haken->setObjectName(QStringLiteral("creatorCoreCheck_") + qs(name));
                connect(stell.haken, &QCheckBox::toggled, this, [this, angabe = &a](bool an) { Q_EMIT wertGeaendert(qs(angabe->name), kern::Wert(an)); });
                teil = stell.haken;
            }
            else
            {
                stell.wahl = new QComboBox(m_inhalt);
                stell.wahl->setObjectName(QStringLiteral("creatorCoreChoice_") + qs(name));
                for (const std::string& w : a.wahlen) stell.wahl->addItem(qs(w));
                connect(stell.wahl, &QComboBox::currentIndexChanged, this, [this, angabe = &a](int platz) {
                    if (platz >= 0 && platz < static_cast<int>(angabe->wahlen.size()))
                        Q_EMIT wertGeaendert(qs(angabe->name), kern::Wert(angabe->wahlen[static_cast<std::size_t>(platz)]));
                });
                teil = stell.wahl;
            }
            if (teil != nullptr && stell.bild == nullptr) teil->installEventFilter(this);
            m_gitter->addWidget(stell.name, zeile, 0);
            if (teil != nullptr)
            {
                auto* spalte = new QHBoxLayout;
                // Zahlenfeld, Haken und Auswahl zeigen ihren Wert selbst
                const bool nennt = stell.schieber != nullptr || stell.bild != nullptr || a.art == kern::WertArt::Liste;
                spalte->addWidget(teil, stell.schieber != nullptr || stell.bild != nullptr ? 1 : 0);
                spalte->addWidget(stell.wert);
                if (!nennt)
                {
                    stell.wert->setVisible(false);
                    spalte->addStretch(1);
                }
                m_gitter->addLayout(spalte, zeile, 1);
            }
            else
                m_gitter->addWidget(stell.wert, zeile, 1);
            m_gitter->addWidget(stell.marke, zeile, 2);
            m_stellwerte.insert(qs(name), stell);
            ++zeile;
        }
    }
    m_gitter->setRowStretch(zeile, 1);
    zeigeWerte();
    zeigeKurve();
    zeigeStimmung();
}

}  // namespace lumi::loop
