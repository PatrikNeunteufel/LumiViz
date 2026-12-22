/**
 * @file StimmenZeile.cpp
 * @brief Loop: die Zeile **Voices** des Instrument-Editors (31g)
 */

#include "loop/StimmenZeile.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue: in Tests abfragbar
#include "loop/Stimmen.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QToolButton>

#include <algorithm>

namespace lumi::loop
{

namespace
{

constexpr int kNameLang = 18;  ///< laengere Namen stehen gekuerzt da, ganz im Tooltip

QPixmap leeresBild(int seite, qreal dichte)
{
    QPixmap bild(QSize(seite, seite) * dichte);
    bild.setDevicePixelRatio(dichte);
    bild.fill(Qt::transparent);
    return bild;
}

/// Das Farbfeld einer Stimme: gefuellt, ausgeblendet nur umrandet, ab der neunten mit Streifen.
QIcon farbfeld(int nr, bool sichtbar, const QColor& streifen, qreal dichte)
{
    QPixmap bild = leeresBild(12, dichte);
    QPainter p(&bild);
    p.setPen(stimmenFarbe(nr));
    p.setBrush(sichtbar ? QBrush(stimmenFarbe(nr)) : QBrush(Qt::NoBrush));
    p.drawRect(0, 0, 11, 11);
    if (stimmeMitStreifen(nr)) p.fillRect(0, 0, 4, 12, streifen);
    p.end();
    return QIcon(bild);
}

/// Ein Auge; ausgeblendet durchgestrichen.
QIcon augenbild(bool offen, const QColor& farbe, qreal dichte)
{
    QPixmap bild = leeresBild(16, dichte);
    QPainter p(&bild);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(farbe, 1.3));
    QPainterPath lid(QPointF(1.5, 8.0));
    lid.quadTo(QPointF(8.0, 0.5), QPointF(14.5, 8.0));
    lid.quadTo(QPointF(8.0, 15.5), QPointF(1.5, 8.0));
    p.drawPath(lid);
    p.drawEllipse(QPointF(8.0, 8.0), 2.2, 2.2);
    if (!offen) p.drawLine(QPointF(2.5, 14.0), QPointF(13.5, 2.0));
    p.end();
    return QIcon(bild);
}

}  // namespace

StimmenZeile::StimmenZeile(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("editorVoices"));
    m_reihe = new QHBoxLayout(this);
    m_reihe->setContentsMargins(0, 0, 0, 0);
    m_reihe->setSpacing(6);
    auto* titel = new QLabel(tr("Voices"), this);
    titel->setToolTip(tr("Which hand or part a note belongs to. Only for the eye and for editing — the sound stays the same"));
    m_reihe->addWidget(titel);
    m_neu = new QPushButton(tr("+ Voice"), this);
    m_neu->setObjectName(QStringLiteral("editorVoiceAdd"));
    m_neu->setToolTip(tr("Add a voice; new notes then go into it"));
    m_reihe->addWidget(m_neu);
    m_reihe->addStretch(1);
    connect(m_neu, &QPushButton::clicked, this, &StimmenZeile::neueVerlangt);
}

void StimmenZeile::zeige(const Muster& muster, const std::array<bool, kStimmenMax + 1>& sichtbar, int aktiv)
{
    const int zahl = stimmenZahl(muster);
    std::vector<int> nummern;
    for (int nr = 1; nr <= zahl; ++nr) nummern.push_back(nr);
    // Noten ohne Stimme liessen sich sonst weder ausblenden noch markieren
    if (zahl > 0 && std::any_of(muster.noten.begin(), muster.noten.end(), [](const Note& n) { return n.stimme == 0; }))
        nummern.push_back(0);
    // spaeter loeschen: der Klick, der hierher fuehrt, kann aus einem dieser Felder kommen
    while (m_felder.size() > nummern.size())
    {
        m_felder.back().rahmen->hide();
        m_felder.back().rahmen->deleteLater();
        m_felder.pop_back();
    }
    while (m_felder.size() < nummern.size())
    {
        const std::size_t platz = m_felder.size();
        Feld feld;
        feld.rahmen = new QFrame(this);
        auto* innen = new QHBoxLayout(feld.rahmen);
        innen->setContentsMargins(2, 1, 2, 1);
        innen->setSpacing(0);
        feld.name = new QToolButton(feld.rahmen);
        feld.name->setAutoRaise(true);
        feld.name->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        feld.name->setIconSize(QSize(12, 12));
        feld.name->setContextMenuPolicy(Qt::CustomContextMenu);
        feld.auge = new QToolButton(feld.rahmen);
        feld.auge->setAutoRaise(true);
        feld.auge->setIconSize(QSize(16, 16));
        innen->addWidget(feld.name);
        innen->addWidget(feld.auge);
        m_reihe->insertWidget(1 + static_cast<int>(platz), feld.rahmen);
        connect(feld.name, &QToolButton::clicked, this, [this, platz] { Q_EMIT gewaehlt(m_felder[platz].nr); });
        connect(feld.auge, &QToolButton::clicked, this, [this, platz] {
            const Feld& f = m_felder[platz];
            Q_EMIT sichtbarVerlangt(f.nr, !f.auge->property("offen").toBool());
        });
        connect(feld.name, &QToolButton::customContextMenuRequested, this, [this, platz](QPoint ort) {
            const Feld& f = m_felder[platz];
            zeigeMenue(f.nr, f.name->mapToGlobal(ort));
        });
        m_felder.push_back(feld);
    }
    const QColor text = palette().color(QPalette::WindowText);
    const bool kurz = static_cast<int>(nummern.size()) >= kKurzAb;
    for (std::size_t i = 0; i < nummern.size(); ++i)
    {
        Feld& feld = m_felder[i];
        const int nr = nummern[i];
        feld.nr = nr;
        const bool offen = sichtbar[static_cast<std::size_t>(nr)];
        const QString name = stimmenName(muster, nr);
        const auto noten =
            std::count_if(muster.noten.begin(), muster.noten.end(), [nr](const Note& n) { return n.stimme == nr; });
        QString gezeigt = name.size() > kNameLang ? name.left(kNameLang - 1) + QChar(0x2026) : name;
        gezeigt.replace(QLatin1Char('&'), QStringLiteral("&&"));  // sonst ein Kuerzel
        feld.name->setObjectName(QStringLiteral("editorVoice%1").arg(nr));
        feld.auge->setObjectName(QStringLiteral("editorVoiceEye%1").arg(nr));
        feld.rahmen->setObjectName(QStringLiteral("editorVoiceFrame%1").arg(nr));
        const QString mitNummer = QString::number(nr) + QLatin1Char(' ');
        feld.name->setText(nr == 0 ? gezeigt : kurz ? QString::number(nr) : mitNummer + gezeigt);
        feld.name->setIcon(farbfeld(nr, offen, text, devicePixelRatioF()));
        feld.name->setToolTip(tr("%1 — %2 notes. Click: new notes get this voice; right-click: more")
                                  .arg(nr == 0 ? name : mitNummer + name, QString::number(noten)));
        feld.auge->setProperty("offen", offen);
        feld.auge->setIcon(augenbild(offen, text, devicePixelRatioF()));
        feld.auge->setToolTip(offen ? tr("Hide its notes — they still play") : tr("Show its notes"));
        feld.name->setProperty("gewaehlt", nr == aktiv);
        feld.rahmen->setStyleSheet(QStringLiteral("QFrame#%1 { border: %2 solid %3; border-radius: 4px; }")
                                       .arg(feld.rahmen->objectName(),
                                            nr == aktiv ? QStringLiteral("2px") : QStringLiteral("1px"),
                                            nr == aktiv ? text.name() : QStringLiteral("#5a5a5a")));
    }
    m_neu->setEnabled(zahl < kStimmenMax);
}

std::vector<int> StimmenZeile::nummern() const
{
    std::vector<int> alle;
    for (const Feld& feld : m_felder) alle.push_back(feld.nr);
    return alle;
}

QToolButton* StimmenZeile::knopf(int nr) const
{
    for (const Feld& feld : m_felder)
        if (feld.nr == nr) return feld.name;
    return nullptr;
}

QToolButton* StimmenZeile::auge(int nr) const
{
    for (const Feld& feld : m_felder)
        if (feld.nr == nr) return feld.auge;
    return nullptr;
}

void StimmenZeile::zeigeMenue(int nr, QPoint global)
{
    QMenu menue(this);
    menue.setObjectName(QStringLiteral("voiceMenu"));
    const auto eintrag = [&](const QString& text, Aktion aktion) {
        menue.addAction(text, this, [this, nr, aktion] { Q_EMIT aktionVerlangt(nr, aktion); });
    };
    eintrag(tr("Select its notes"), Aktion::Markieren);
    eintrag(nr == 0 ? tr("Show only these notes") : tr("Show only this voice"), Aktion::NurDiese);
    eintrag(tr("Show all voices"), Aktion::AlleZeigen);
    if (nr > 0)
    {
        menue.addSeparator();
        eintrag(tr("Rename..."), Aktion::Umbenennen);
        eintrag(tr("Remove voice (its notes stay)"), Aktion::Entfernen);
    }
    lumi::ui::zeigeMenue(menue, global);
}

}  // namespace lumi::loop
