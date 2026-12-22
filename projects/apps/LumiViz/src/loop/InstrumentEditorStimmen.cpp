/**
 * @file InstrumentEditorStimmen.cpp
 * @brief Loop: die Stimmen im Raster des Instrument-Editors (31g; HD2 a, HD2-1 a)
 */

#include "loop/InstrumentEditor.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // frageText: in Tests abfragbar
#include "loop/Stimmen.hpp"

#include <QMenu>
#include <QPainter>

#include <algorithm>

namespace lumi::loop
{

void NotenRaster::beginneStimmen()
{
    m_stimmeSichtbar.fill(true);
    m_stimmenAn = stimmenZahl(m_muster) > 0;
    m_aktiveStimme = m_stimmenAn ? 1 : 0;
    stimmenAnsichtGeaendert();
}

void NotenRaster::stimmenAnsichtGeaendert()
{
    richteMarken();  // ausgeblendete Noten sind nicht markiert
    update();
    Q_EMIT stimmenGeaendert();
    Q_EMIT auswahlGeaendert();
}

void NotenRaster::setzeStimmenAn(bool an)
{
    if (an == m_stimmenAn) return;
    m_stimmenAn = an;
    stimmenAnsichtGeaendert();
}

bool NotenRaster::stimmenFarbig() const
{
    return m_stimmenAn && stimmenZahl(m_muster) > 0;
}

bool NotenRaster::verdeckt(const Note& note) const
{
    return m_stimmenAn && !m_stimmeSichtbar[static_cast<std::size_t>(std::clamp(note.stimme, 0, kStimmenMax))];
}

bool NotenRaster::verdeckteBleiben(const Muster& vorher, const Muster& neu) const
{
    for (const Note& note : vorher.noten)
    {
        if (!verdeckt(note)) continue;
        const int platz = findeNote(neu, {note.schritt, note.hoehe});
        if (platz < 0 || !(neu.noten[static_cast<std::size_t>(platz)] == note)) return false;
    }
    return true;
}

void NotenRaster::meldeVerdeckt()
{
    m_meldung = tr("A hidden note is in the way — show its voice first");
    Q_EMIT auswahlGeaendert();
}

void NotenRaster::setzeStimmeSichtbar(int nr, bool sichtbar)
{
    if (nr < 0 || nr > kStimmenMax || m_stimmeSichtbar[static_cast<std::size_t>(nr)] == sichtbar) return;
    m_stimmeSichtbar[static_cast<std::size_t>(nr)] = sichtbar;
    // in eine ausgeblendete Stimme kommt keine neue Note
    if (!sichtbar && nr == m_aktiveStimme) m_aktiveStimme = 0;
    stimmenAnsichtGeaendert();
}

void NotenRaster::zeigeNurStimme(int nr)
{
    if (nr < 0 || nr > kStimmenMax) return;
    m_stimmeSichtbar.fill(false);
    m_stimmeSichtbar[static_cast<std::size_t>(nr)] = true;
    m_aktiveStimme = nr;
    stimmenAnsichtGeaendert();
}

void NotenRaster::zeigeAlleStimmen()
{
    m_stimmeSichtbar.fill(true);
    stimmenAnsichtGeaendert();
}

void NotenRaster::setzeAktiveStimme(int nr)
{
    if (nr < 0 || nr > stimmenZahl(m_muster)) return;
    m_aktiveStimme = nr;
    m_stimmeSichtbar[static_cast<std::size_t>(nr)] = true;
    stimmenAnsichtGeaendert();
}

int NotenRaster::stimmeFuerNeue()
{
    if (!m_stimmenAn) return 0;
    // was man zeichnet, sieht man: auch „keine Stimme" kann ausgeblendet sein
    bool& sichtbar = m_stimmeSichtbar[static_cast<std::size_t>(m_aktiveStimme)];
    if (!sichtbar)
    {
        sichtbar = true;
        Q_EMIT stimmenGeaendert();
    }
    return m_aktiveStimme;
}

void NotenRaster::markiereStimme(int nr)
{
    if (nr < 0 || nr > kStimmenMax) return;
    m_stimmeSichtbar[static_cast<std::size_t>(nr)] = true;
    std::vector<NotenOrt> orte;
    for (const Note& note : m_muster.noten)
        if (note.stimme == nr) orte.push_back({note.schritt, note.hoehe});
    markiere(orte);
    stimmenAnsichtGeaendert();
}

void NotenRaster::uebernimmStimmen(const Muster& neu, const QString& was)
{
    if (neu == m_muster) return;
    m_muster = neu;
    m_aktiveStimme = std::min(m_aktiveStimme, stimmenZahl(m_muster));
    stimmenAnsichtGeaendert();
    Q_EMIT geaendert(m_muster, was);
}

bool NotenRaster::setzeStimme(int nr)
{
    if (m_marken.empty() || nr < 0 || nr > stimmenZahl(m_muster)) return false;
    Muster neu = m_muster;
    for (Note& note : neu.noten)
        if (istMarkiert(note)) note.stimme = nr;
    if (neu.noten == m_muster.noten) return false;
    m_stimmenAn = true;
    const QString was = nr == 0 ? tr("No voice") : tr("Voice: %1").arg(stimmenName(m_muster, nr));
    uebernimmStimmen(neu, was);
    return true;
}

int NotenRaster::neueStimme(const QString& name, bool mitMarkierten)
{
    Muster neu = m_muster;
    const int nr = legeStimmeAn(neu, name);
    if (nr == 0) return 0;
    if (mitMarkierten)
        for (Note& note : neu.noten)
            if (istMarkiert(note)) note.stimme = nr;
    m_stimmenAn = true;
    m_stimmeSichtbar[static_cast<std::size_t>(nr)] = true;
    m_aktiveStimme = nr;
    uebernimmStimmen(neu, tr("Add voice"));
    return nr;
}

bool NotenRaster::benenneStimme(int nr, const QString& name)
{
    Muster neu = m_muster;
    if (!lumi::loop::benenneStimme(neu, nr, name) || neu == m_muster) return false;
    uebernimmStimmen(neu, tr("Rename voice"));
    return true;
}

bool NotenRaster::entferneStimme(int nr)
{
    Muster neu = m_muster;
    if (!lumi::loop::entferneStimme(neu, nr)) return false;
    // die Ansicht rueckt mit den Nummern nach; was keine Stimme mehr traegt, ist zu sehen
    std::move(m_stimmeSichtbar.begin() + nr + 1, m_stimmeSichtbar.end(), m_stimmeSichtbar.begin() + nr);
    m_stimmeSichtbar.back() = true;
    m_stimmeSichtbar.front() = true;
    if (m_aktiveStimme == nr)
        m_aktiveStimme = 0;
    else if (m_aktiveStimme > nr)
        --m_aktiveStimme;
    uebernimmStimmen(neu, tr("Remove voice"));
    return true;
}

void NotenRaster::frageStimmenName(int nr, bool mitMarkierten)
{
    const bool neu = nr == 0;
    bool ok = false;
    const QString vorgabe = stimmenName(m_muster, neu ? stimmenZahl(m_muster) + 1 : nr);
    const QString name = lumi::ui::frageText(this, neu ? tr("New voice") : tr("Rename voice"),
                                             tr("Name of the voice:"), vorgabe, &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    if (neu)
        (void)neueStimme(name, mitMarkierten);
    else
        (void)benenneStimme(nr, name);
}

void NotenRaster::ergaenzeStimmenMenue(QMenu& menue)
{
    QMenu* stimme = menue.addMenu(tr("Voice"));
    stimme->setObjectName(QStringLiteral("instrumentVoiceMenu"));
    stimme->setEnabled(!m_marken.empty());
    // die gemeinsame Stimme der markierten; -1 = verschieden, -2 = nichts markiert
    int gemeinsam = -2;
    for (const Note& note : m_muster.noten)
        if (istMarkiert(note)) gemeinsam = gemeinsam == -2 || gemeinsam == note.stimme ? note.stimme : -1;
    const int zahl = stimmenZahl(m_muster);
    for (int nr = 0; nr <= zahl; ++nr)
    {
        QString text = nr == 0 ? tr("None") : QString::number(nr) + QLatin1Char(' ') + stimmenName(m_muster, nr);
        text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* wahl = stimme->addAction(text, this, [this, nr] { (void)setzeStimme(nr); });
        wahl->setCheckable(true);
        wahl->setChecked(gemeinsam == nr);
    }
    stimme->addSeparator();
    stimme->addAction(tr("New voice..."), this, [this] { frageStimmenName(0, true); })->setEnabled(zahl < kStimmenMax);
}

void NotenRaster::zeichneVerdeckte(QPainter& p)
{
    // gestrichelter Umriss in ihrer Farbe, unter allen anderen
    p.setBrush(Qt::NoBrush);
    for (const Note& note : m_muster.noten)
    {
        if (!verdeckt(note)) continue;
        QColor farbe = stimmenFarbe(note.stimme);
        farbe.setAlpha(140);
        p.setPen(QPen(farbe, 1.0, Qt::DashLine));
        const double x = xVonSchritt(note.schritt);
        p.drawRoundedRect(QRectF(x + 1, yVonHoehe(note.hoehe) + 1, std::max(1.0, note.laenge * schrittBreite() - 2.0),
                                 zeilenHoehe() - 3.0),
                          2, 2);
    }
}

}  // namespace lumi::loop
