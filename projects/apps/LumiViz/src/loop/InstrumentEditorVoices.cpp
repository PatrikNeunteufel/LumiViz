/**
 * @file InstrumentEditorStimmen.cpp
 * @brief Loop: die Stimmen im Raster des Instrument-Editors (31g; HD2 a, HD2-1 a)
 */

#include "loop/InstrumentEditor.hpp"

#include "UI/widgets/Bedienhilfe.hpp"  // frageText: in Tests abfragbar
#include "loop/Voices.hpp"

#include <QMenu>
#include <QPainter>

#include <algorithm>

namespace lumi::loop
{

void NoteGrid::beginVoices()
{
    m_voiceVisible.fill(true);
    m_voicesOn = voiceCount(m_pattern) > 0;
    m_activeVoice = m_voicesOn ? 1 : 0;
    voiceViewChanged();
}

void NoteGrid::voiceViewChanged()
{
    alignMarkers();  // ausgeblendete Noten sind nicht markiert
    update();
    Q_EMIT voicesChanged();
    Q_EMIT selectionChanged();
}

void NoteGrid::setVoicesOn(bool an)
{
    if (an == m_voicesOn) return;
    m_voicesOn = an;
    voiceViewChanged();
}

bool NoteGrid::voicesColored() const
{
    return m_voicesOn && voiceCount(m_pattern) > 0;
}

bool NoteGrid::covered(const Note& note) const
{
    return m_voicesOn && !m_voiceVisible[static_cast<std::size_t>(std::clamp(note.voice, 0, kVoicesMax))];
}

bool NoteGrid::hiddenStay(const Pattern& previous, const Pattern& fresh) const
{
    for (const Note& note : previous.notes)
    {
        if (!covered(note)) continue;
        const int slot = findNote(fresh, {note.step, note.height});
        if (slot < 0 || !(fresh.notes[static_cast<std::size_t>(slot)] == note)) return false;
    }
    return true;
}

void NoteGrid::reportHidden()
{
    m_message = tr("A hidden note is in the way — show its voice first");
    Q_EMIT selectionChanged();
}

void NoteGrid::setVoiceVisible(int nr, bool visible)
{
    if (nr < 0 || nr > kVoicesMax || m_voiceVisible[static_cast<std::size_t>(nr)] == visible) return;
    m_voiceVisible[static_cast<std::size_t>(nr)] = visible;
    // in eine ausgeblendete Stimme kommt keine neue Note
    if (!visible && nr == m_activeVoice) m_activeVoice = 0;
    voiceViewChanged();
}

void NoteGrid::showOnlyVoice(int nr)
{
    if (nr < 0 || nr > kVoicesMax) return;
    m_voiceVisible.fill(false);
    m_voiceVisible[static_cast<std::size_t>(nr)] = true;
    m_activeVoice = nr;
    voiceViewChanged();
}

void NoteGrid::showAllVoices()
{
    m_voiceVisible.fill(true);
    voiceViewChanged();
}

void NoteGrid::setActiveVoice(int nr)
{
    if (nr < 0 || nr > voiceCount(m_pattern)) return;
    m_activeVoice = nr;
    m_voiceVisible[static_cast<std::size_t>(nr)] = true;
    voiceViewChanged();
}

int NoteGrid::voiceForNew()
{
    if (!m_voicesOn) return 0;
    // was man zeichnet, sieht man: auch „keine Stimme" kann ausgeblendet sein
    bool& visible = m_voiceVisible[static_cast<std::size_t>(m_activeVoice)];
    if (!visible)
    {
        visible = true;
        Q_EMIT voicesChanged();
    }
    return m_activeVoice;
}

void NoteGrid::markVoice(int nr)
{
    if (nr < 0 || nr > kVoicesMax) return;
    m_voiceVisible[static_cast<std::size_t>(nr)] = true;
    std::vector<NotePlace> places;
    for (const Note& note : m_pattern.notes)
        if (note.voice == nr) places.push_back({note.step, note.height});
    mark(places);
    voiceViewChanged();
}

void NoteGrid::applyVoices(const Pattern& fresh, const QString& was)
{
    if (fresh == m_pattern) return;
    m_pattern = fresh;
    m_activeVoice = std::min(m_activeVoice, voiceCount(m_pattern));
    voiceViewChanged();
    Q_EMIT changed(m_pattern, was);
}

bool NoteGrid::setVoice(int nr)
{
    if (m_markers.empty() || nr < 0 || nr > voiceCount(m_pattern)) return false;
    Pattern fresh = m_pattern;
    for (Note& note : fresh.notes)
        if (isMarked(note)) note.voice = nr;
    if (fresh.notes == m_pattern.notes) return false;
    m_voicesOn = true;
    const QString was = nr == 0 ? tr("No voice") : tr("Voice: %1").arg(voiceName(m_pattern, nr));
    applyVoices(fresh, was);
    return true;
}

int NoteGrid::newVoice(const QString& name, bool withMarked)
{
    Pattern fresh = m_pattern;
    const int nr = createVoice(fresh, name);
    if (nr == 0) return 0;
    if (withMarked)
        for (Note& note : fresh.notes)
            if (isMarked(note)) note.voice = nr;
    m_voicesOn = true;
    m_voiceVisible[static_cast<std::size_t>(nr)] = true;
    m_activeVoice = nr;
    applyVoices(fresh, tr("Add voice"));
    return nr;
}

bool NoteGrid::renameVoice(int nr, const QString& name)
{
    Pattern fresh = m_pattern;
    if (!lumi::loop::renameVoice(fresh, nr, name) || fresh == m_pattern) return false;
    applyVoices(fresh, tr("Rename voice"));
    return true;
}

bool NoteGrid::removeVoice(int nr)
{
    Pattern fresh = m_pattern;
    if (!lumi::loop::removeVoice(fresh, nr)) return false;
    // die Ansicht rueckt mit den Nummern nach; was keine Stimme mehr traegt, ist zu sehen
    std::move(m_voiceVisible.begin() + nr + 1, m_voiceVisible.end(), m_voiceVisible.begin() + nr);
    m_voiceVisible.back() = true;
    m_voiceVisible.front() = true;
    if (m_activeVoice == nr)
        m_activeVoice = 0;
    else if (m_activeVoice > nr)
        --m_activeVoice;
    applyVoices(fresh, tr("Remove voice"));
    return true;
}

void NoteGrid::askVoiceName(int nr, bool withMarked)
{
    const bool fresh = nr == 0;
    bool ok = false;
    const QString defaultValue = voiceName(m_pattern, fresh ? voiceCount(m_pattern) + 1 : nr);
    const QString name = lumi::ui::frageText(this, fresh ? tr("New voice") : tr("Rename voice"),
                                             tr("Name of the voice:"), defaultValue, &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    if (fresh)
        (void)newVoice(name, withMarked);
    else
        (void)renameVoice(nr, name);
}

void NoteGrid::addVoiceMenu(QMenu& menu)
{
    QMenu* voice = menu.addMenu(tr("Voice"));
    voice->setObjectName(QStringLiteral("instrumentVoiceMenu"));
    voice->setEnabled(!m_markers.empty());
    // die gemeinsame Stimme der markierten; -1 = verschieden, -2 = nichts markiert
    int shared = -2;
    for (const Note& note : m_pattern.notes)
        if (isMarked(note)) shared = shared == -2 || shared == note.voice ? note.voice : -1;
    const int number = voiceCount(m_pattern);
    for (int nr = 0; nr <= number; ++nr)
    {
        QString text = nr == 0 ? tr("None") : QString::number(nr) + QLatin1Char(' ') + voiceName(m_pattern, nr);
        text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* choice = voice->addAction(text, this, [this, nr] { (void)setVoice(nr); });
        choice->setCheckable(true);
        choice->setChecked(shared == nr);
    }
    voice->addSeparator();
    voice->addAction(tr("New voice..."), this, [this] { askVoiceName(0, true); })->setEnabled(number < kVoicesMax);
}

void NoteGrid::drawHidden(QPainter& p)
{
    // gestrichelter Umriss in ihrer Farbe, unter allen anderen
    p.setBrush(Qt::NoBrush);
    for (const Note& note : m_pattern.notes)
    {
        if (!covered(note)) continue;
        QColor color = voiceColor(note.voice);
        color.setAlpha(140);
        p.setPen(QPen(color, 1.0, Qt::DashLine));
        const double x = xFromStep(note.step);
        p.drawRoundedRect(QRectF(x + 1, yOfPitch(note.height) + 1, std::max(1.0, note.length * stepWidth() - 2.0),
                                 rowHeight() - 3.0),
                          2, 2);
    }
}

}  // namespace lumi::loop
