/**
 * @file StimmenZeile.cpp
 * @brief Loop: die Zeile **Voices** des Instrument-Editors (31g)
 */

#include "loop/VoiceRow.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // zeigeMenue: in Tests abfragbar
#include "loop/Voices.hpp"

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

constexpr int kLongName = 18;  ///< laengere Namen stehen gekuerzt da, ganz im Tooltip

QPixmap emptyImage(int side, qreal density)
{
    QPixmap image(QSize(side, side) * density);
    image.setDevicePixelRatio(density);
    image.fill(Qt::transparent);
    return image;
}

/// Das Farbfeld einer Stimme: gefuellt, ausgeblendet nur umrandet, ab der neunten mit Streifen.
QIcon colorField(int nr, bool visible, const QColor& strip, qreal density)
{
    QPixmap image = emptyImage(12, density);
    QPainter p(&image);
    p.setPen(voiceColor(nr));
    p.setBrush(visible ? QBrush(voiceColor(nr)) : QBrush(Qt::NoBrush));
    p.drawRect(0, 0, 11, 11);
    if (voiceWithStrip(nr)) p.fillRect(0, 0, 4, 12, strip);
    p.end();
    return QIcon(image);
}

/// Ein Auge; ausgeblendet durchgestrichen.
QIcon eyeImage(bool open, const QColor& color, qreal density)
{
    QPixmap image = emptyImage(16, density);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, 1.3));
    QPainterPath lid(QPointF(1.5, 8.0));
    lid.quadTo(QPointF(8.0, 0.5), QPointF(14.5, 8.0));
    lid.quadTo(QPointF(8.0, 15.5), QPointF(1.5, 8.0));
    p.drawPath(lid);
    p.drawEllipse(QPointF(8.0, 8.0), 2.2, 2.2);
    if (!open) p.drawLine(QPointF(2.5, 14.0), QPointF(13.5, 2.0));
    p.end();
    return QIcon(image);
}

}  // namespace

VoiceRow::VoiceRow(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("editorVoices"));
    m_row = new QHBoxLayout(this);
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->setSpacing(6);
    auto* title = new QLabel(tr("Voices"), this);
    title->setToolTip(tr("Which hand or part a note belongs to. Only for the eye and for editing — the sound stays the same"));
    m_row->addWidget(title);
    m_new = new QPushButton(tr("+ Voice"), this);
    m_new->setObjectName(QStringLiteral("editorVoiceAdd"));
    m_new->setToolTip(tr("Add a voice; new notes then go into it"));
    m_row->addWidget(m_new);
    m_row->addStretch(1);
    connect(m_new, &QPushButton::clicked, this, &VoiceRow::newRequested);
}

void VoiceRow::showState(const Pattern& pattern, const std::array<bool, kVoicesMax + 1>& visible, int active)
{
    const int number = voiceCount(pattern);
    std::vector<int> numbers;
    for (int nr = 1; nr <= number; ++nr) numbers.push_back(nr);
    // Noten ohne Stimme liessen sich sonst weder ausblenden noch markieren
    if (number > 0 && std::any_of(pattern.notes.begin(), pattern.notes.end(), [](const Note& n) { return n.voice == 0; }))
        numbers.push_back(0);
    // spaeter loeschen: der Klick, der hierher fuehrt, kann aus einem dieser Felder kommen
    while (m_fields.size() > numbers.size())
    {
        m_fields.back().frame->hide();
        m_fields.back().frame->deleteLater();
        m_fields.pop_back();
    }
    while (m_fields.size() < numbers.size())
    {
        const std::size_t slot = m_fields.size();
        Field field;
        field.frame = new QFrame(this);
        auto* inner = new QHBoxLayout(field.frame);
        inner->setContentsMargins(2, 1, 2, 1);
        inner->setSpacing(0);
        field.name = new QToolButton(field.frame);
        field.name->setAutoRaise(true);
        field.name->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        field.name->setIconSize(QSize(12, 12));
        field.name->setContextMenuPolicy(Qt::CustomContextMenu);
        field.eye = new QToolButton(field.frame);
        field.eye->setAutoRaise(true);
        field.eye->setIconSize(QSize(16, 16));
        inner->addWidget(field.name);
        inner->addWidget(field.eye);
        m_row->insertWidget(1 + static_cast<int>(slot), field.frame);
        connect(field.name, &QToolButton::clicked, this, [this, slot] { Q_EMIT selected(m_fields[slot].nr); });
        connect(field.eye, &QToolButton::clicked, this, [this, slot] {
            const Field& f = m_fields[slot];
            Q_EMIT visibleRequested(f.nr, !f.eye->property("offen").toBool());
        });
        connect(field.name, &QToolButton::customContextMenuRequested, this, [this, slot](QPoint place) {
            const Field& f = m_fields[slot];
            showMenu(f.nr, f.name->mapToGlobal(place));
        });
        m_fields.push_back(field);
    }
    const QColor text = palette().color(QPalette::WindowText);
    const bool brief = static_cast<int>(numbers.size()) >= kShortFrom;
    for (std::size_t i = 0; i < numbers.size(); ++i)
    {
        Field& field = m_fields[i];
        const int nr = numbers[i];
        field.nr = nr;
        const bool open = visible[static_cast<std::size_t>(nr)];
        const QString name = voiceName(pattern, nr);
        const auto notes =
            std::count_if(pattern.notes.begin(), pattern.notes.end(), [nr](const Note& n) { return n.voice == nr; });
        QString shown = name.size() > kLongName ? name.left(kLongName - 1) + QChar(0x2026) : name;
        shown.replace(QLatin1Char('&'), QStringLiteral("&&"));  // sonst ein Kuerzel
        field.name->setObjectName(QStringLiteral("editorVoice%1").arg(nr));
        field.eye->setObjectName(QStringLiteral("editorVoiceEye%1").arg(nr));
        field.frame->setObjectName(QStringLiteral("editorVoiceFrame%1").arg(nr));
        const QString withNumber = QString::number(nr) + QLatin1Char(' ');
        field.name->setText(nr == 0 ? shown : brief ? QString::number(nr) : withNumber + shown);
        field.name->setIcon(colorField(nr, open, text, devicePixelRatioF()));
        field.name->setToolTip(tr("%1 — %2 notes. Click: new notes get this voice; right-click: more")
                                  .arg(nr == 0 ? name : withNumber + name, QString::number(notes)));
        field.eye->setProperty("offen", open);
        field.eye->setIcon(eyeImage(open, text, devicePixelRatioF()));
        field.eye->setToolTip(open ? tr("Hide its notes — they still play") : tr("Show its notes"));
        field.name->setProperty("gewaehlt", nr == active);
        field.frame->setStyleSheet(QStringLiteral("QFrame#%1 { border: %2 solid %3; border-radius: 4px; }")
                                       .arg(field.frame->objectName(),
                                            nr == active ? QStringLiteral("2px") : QStringLiteral("1px"),
                                            nr == active ? text.name() : QStringLiteral("#5a5a5a")));
    }
    m_new->setEnabled(number < kVoicesMax);
}

std::vector<int> VoiceRow::numbers() const
{
    std::vector<int> all;
    for (const Field& field : m_fields) all.push_back(field.nr);
    return all;
}

QToolButton* VoiceRow::button(int nr) const
{
    for (const Field& field : m_fields)
        if (field.nr == nr) return field.name;
    return nullptr;
}

QToolButton* VoiceRow::eye(int nr) const
{
    for (const Field& field : m_fields)
        if (field.nr == nr) return field.eye;
    return nullptr;
}

void VoiceRow::showMenu(int nr, QPoint global)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("voiceMenu"));
    const auto entry = [&](const QString& text, Action action) {
        menu.addAction(text, this, [this, nr, action] { Q_EMIT actionRequested(nr, action); });
    };
    entry(tr("Select its notes"), Action::Mark);
    entry(nr == 0 ? tr("Show only these notes") : tr("Show only this voice"), Action::OnlyThis);
    entry(tr("Show all voices"), Action::ShowAll);
    if (nr > 0)
    {
        menu.addSeparator();
        entry(tr("Rename..."), Action::Rename);
        entry(tr("Remove voice (its notes stay)"), Action::Remove);
    }
    lumi::ui::zeigeMenue(menu, global);
}

}  // namespace lumi::loop
