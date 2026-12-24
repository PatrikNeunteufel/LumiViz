/**
 * @file GriffbildBild.cpp
 * @brief Loop: ein Griffbild zeichnen (Stufe 26e, S138)
 */

#include "loop/ChordDiagramImage.hpp"

#include "loop/Instrument.hpp"  // tonName

#include <QFont>
#include <QPainter>
#include <QPalette>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

ChordDiagramWindow chordDiagramWindow(const Chord& chord)
{
    int low = kFretsMax + 1;
    int high = 0;
    for (const int fret : chord.frets)
        if (fret > 0)
        {
            low = std::min(low, fret);
            high = std::max(high, fret);
        }
    if (high <= 4) return {1, 4};  // passt an den Sattel (auch: nichts gegriffen)
    return {low, std::max(4, high - low + 1)};
}

ChordDiagramPlacement::ChordDiagramPlacement(const QRectF& field, int strings, ChordDiagramWindow fretWindow)
    : m_brett(field), m_strings(std::max(1, strings)), m_window(fretWindow)
{
    m_window.count = std::max(1, m_window.count);
    m_window.first = std::max(1, m_window.first);
    m_topHeight = std::max(6.0, field.height() / (m_window.count + 1.6) * 0.8);
}

double ChordDiagramPlacement::xOfString(int stringIndex) const
{
    if (m_strings < 2) return m_brett.center().x();
    return m_brett.left() + stringIndex * m_brett.width() / (m_strings - 1);
}

double ChordDiagramPlacement::yOfLine(int fret) const
{
    return m_brett.top() + (fret - (m_window.first - 1)) * m_brett.height() / m_window.count;
}

QPointF ChordDiagramPlacement::point(int stringIndex, int fret) const
{
    return {xOfString(stringIndex), (yOfLine(fret - 1) + yOfLine(fret)) / 2.0};
}

QPointF ChordDiagramPlacement::top(int stringIndex) const
{
    return {xOfString(stringIndex), m_brett.top() - m_topHeight / 2.0};
}

std::optional<ChordDiagramPlacement::Match> ChordDiagramPlacement::hits(QPointF place) const
{
    const double distance = m_strings < 2 ? m_brett.width() + 20.0 : m_brett.width() / (m_strings - 1);
    const int stringIndex = m_strings < 2 ? 0 : static_cast<int>(std::lround((place.x() - m_brett.left()) / distance));
    if (stringIndex < 0 || stringIndex >= m_strings || std::abs(place.x() - xOfString(stringIndex)) > distance / 2.0) return std::nullopt;
    if (place.y() < m_brett.top() - m_topHeight || place.y() > m_brett.bottom()) return std::nullopt;
    if (place.y() < m_brett.top()) return Match{stringIndex, 0};
    const double height = m_brett.height() / m_window.count;
    const int inner = std::clamp(static_cast<int>(std::floor((place.y() - m_brett.top()) / height)), 0, m_window.count - 1);
    return Match{stringIndex, m_window.first + inner};
}

double ChordDiagramPlacement::radius() const
{
    const double fretboardWidth = m_strings < 2 ? m_brett.width() : m_brett.width() / (m_strings - 1);
    return std::max(1.5, std::min(fretboardWidth, m_brett.height() / m_window.count) * 0.36);
}

ChordDiagramPlacement chordDiagramPlacementIn(const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                              std::optional<ChordDiagramWindow> fretWindow)
{
    const ChordDiagramWindow f = fretWindow ? *fretWindow : chordDiagramWindow(chord);
    const int strings = std::max(1, static_cast<int>(chord.emptyStrings.size()));
    // Raender (von Claude gesetzt): links Platz fuer die Bundzahl, oben fuer × / ○
    const double left = outer.width() * (size == ChordDiagramSize::Small ? 0.22 : 0.2);
    const double right = outer.width() * 0.08;
    const double top = outer.height() * (size == ChordDiagramSize::Small ? 0.16 : 0.12);
    const double bottom = outer.height() * 0.04;
    const QRectF brett(outer.left() + left, outer.top() + top, outer.width() - left - right,
                       outer.height() - top - bottom);
    return ChordDiagramPlacement(brett, strings, f);
}

void drawChordDiagram(QPainter& p, const QRectF& outer, const Chord& chord, ChordDiagramSize size,
                      const QPalette& palette, std::optional<ChordDiagramWindow> fretWindow)
{
    if (!chord.isChordDiagram()) return;
    const ChordDiagramPlacement placement = chordDiagramPlacementIn(outer, chord, size, fretWindow);
    const ChordDiagramWindow& f = placement.fretWindow();
    const QRectF& brett = placement.fretboard();
    const int strings = static_cast<int>(chord.emptyStrings.size());
    const bool large = size == ChordDiagramSize::Large;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QColor line = palette.color(QPalette::Text);
    line.setAlpha(150);
    const QColor point = palette.color(QPalette::Highlight);
    const QColor onPoint = palette.color(QPalette::HighlightedText);

    // Saiten und Buende; am Sattel die erste Linie dick
    p.setPen(QPen(line, 1.0));
    for (int s = 0; s < strings; ++s) p.drawLine(QPointF(placement.xOfString(s), brett.top()), QPointF(placement.xOfString(s), brett.bottom()));
    for (int b = f.first; b <= f.first - 1 + f.count; ++b)
        p.drawLine(QPointF(brett.left(), placement.yOfLine(b)), QPointF(brett.right(), placement.yOfLine(b)));
    if (f.atNut())
    {
        p.setPen(QPen(palette.color(QPalette::Text), large ? 4.0 : 2.5, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(brett.left(), brett.top()), QPointF(brett.right(), brett.top()));
    }
    else
    {
        p.setPen(QPen(line, 1.0));
        p.drawLine(QPointF(brett.left(), brett.top()), QPointF(brett.right(), brett.top()));
        QFont textFont = p.font();
        textFont.setPixelSize(std::max(8, static_cast<int>(brett.height() / f.count * (large ? 0.42 : 0.6))));
        p.setFont(textFont);
        p.setPen(palette.color(QPalette::Text));
        const double y = placement.point(0, f.first).y();
        // links vom Punkt (und vom Balken eines Barres), nicht darunter
        const double rim = brett.left() - placement.radius() - 2.0;
        p.drawText(QRectF(outer.left(), y - brett.height(), std::max(1.0, rim - outer.left()), 2 * brett.height()),
                   Qt::AlignRight | Qt::AlignVCenter, QString::number(f.first));
    }

    // ueber dem Sattel: × nicht gespielt, ○ leer
    const double character = std::max(2.0, placement.radius() * 0.75);
    p.setPen(QPen(palette.color(QPalette::Text), large ? 1.4 : 1.0));
    p.setBrush(Qt::NoBrush);
    for (int s = 0; s < strings && s < static_cast<int>(chord.frets.size()); ++s)
    {
        const QPointF o = placement.top(s);
        if (chord.frets[static_cast<std::size_t>(s)] < 0)
        {
            p.drawLine(o + QPointF(-character, -character), o + QPointF(character, character));
            p.drawLine(o + QPointF(-character, character), o + QPointF(character, -character));
        }
        else if (chord.frets[static_cast<std::size_t>(s)] == 0)
            p.drawEllipse(o, character, character);
    }

    // Barres als Balken von der ersten bis zur letzten Saite auf diesem Bund
    const double r = placement.radius();
    p.setPen(Qt::NoPen);
    p.setBrush(point);
    std::vector<std::pair<int, int>> inBarre;   // (Saite, Bund), vom Balken gezeichnet
    std::vector<std::pair<int, int>> barreStart;  // dort steht der Finger des Balkens
    for (const int fret : chord.barre)
    {
        if (fret < f.first || fret > f.first - 1 + f.count) continue;
        int from = -1;
        int to = -1;
        for (int s = 0; s < static_cast<int>(chord.frets.size()); ++s)
            if (chord.frets[static_cast<std::size_t>(s)] == fret)
            {
                if (from < 0) from = s;
                to = s;
            }
        if (from < 0 || to == from) continue;
        const double y = placement.point(from, fret).y();
        p.drawRoundedRect(QRectF(placement.xOfString(from) - r, y - r, placement.xOfString(to) - placement.xOfString(from) + 2 * r, 2 * r), r, r);
        barreStart.emplace_back(from, fret);
        for (int s = from; s <= to; ++s)
            if (chord.frets[static_cast<std::size_t>(s)] == fret) inBarre.emplace_back(s, fret);
    }

    // die Punkte, gross mit dem Finger
    QFont textFont = p.font();
    textFont.setPixelSize(std::max(8, static_cast<int>(r * 1.3)));
    p.setFont(textFont);
    for (int s = 0; s < static_cast<int>(chord.frets.size()); ++s)
    {
        const int fret = chord.frets[static_cast<std::size_t>(s)];
        if (fret <= 0 || fret < f.first || fret > f.first - 1 + f.count) continue;
        const bool beam = std::find(inBarre.begin(), inBarre.end(), std::make_pair(s, fret)) != inBarre.end();
        const QPointF center = placement.point(s, fret);
        if (!beam)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(point);
            p.drawEllipse(center, r, r);
        }
        const int finger = s < static_cast<int>(chord.finger.size()) ? chord.finger[static_cast<std::size_t>(s)] : 0;
        const bool start = std::find(barreStart.begin(), barreStart.end(), std::make_pair(s, fret)) != barreStart.end();
        if (large && finger > 0 && (!beam || start))
        {
            p.setPen(onPoint);
            p.drawText(QRectF(center.x() - r, center.y() - r, 2 * r, 2 * r), Qt::AlignCenter, QString::number(finger));
        }
    }
    p.restore();
}

// --- Voicings: eine Klaviatur ---------------------------------------------------

namespace
{

/// Die Stelle einer weissen Taste in der Oktave (C = 0 … B = 6); −1 = eine schwarze.
int whiteSlot(int pitchClass)
{
    static constexpr int kSlot[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    return kSlot[((pitchClass % 12) + 12) % 12];
}

/// Wo die Klaviatur in einem Bild liegt: in der Mitte, so hoch wie es ihr steht.
QRectF keyboardField(const QRectF& outer, ChordDiagramSize size)
{
    const double rim = size == ChordDiagramSize::Small ? 2.0 : 6.0;
    const double width = outer.width() - 2 * rim;
    const double height = std::min(outer.height() - 2 * rim, width * (size == ChordDiagramSize::Small ? 0.5 : 0.42));
    return {outer.left() + rim, outer.center().y() - height / 2.0, width, height};
}

}  // namespace

KeyboardPlacement::KeyboardPlacement(const QRectF& field, int from, int to) : m_field(field), m_from(from), m_to(std::max(from, to))
{
    int whiteKeys = 0;
    for (int t = m_from; t <= m_to; ++t) whiteKeys += black(t) ? 0 : 1;
    m_whiteWidth = field.width() / std::max(1, whiteKeys);
}

bool KeyboardPlacement::black(int tone)
{
    return whiteSlot(tone) < 0;
}

QRectF KeyboardPlacement::key(int tone) const
{
    if (tone < m_from || tone > m_to) return {};
    // die weissen Tasten vor diesem Ton: eine weisse beginnt dort, eine schwarze sitzt auf der Kante
    int whiteBefore = 0;
    for (int t = m_from; t < tone; ++t) whiteBefore += black(t) ? 0 : 1;
    if (!black(tone)) return {m_field.left() + whiteBefore * m_whiteWidth, m_field.top(), m_whiteWidth, m_field.height()};
    const double fretboardWidth = m_whiteWidth * 0.6;
    return {m_field.left() + whiteBefore * m_whiteWidth - fretboardWidth / 2.0, m_field.top(), fretboardWidth, m_field.height() * 0.62};
}

QPointF KeyboardPlacement::point(int tone) const
{
    const QRectF r = key(tone);
    return {r.center().x(), black(tone) ? r.top() + r.height() * 0.72 : r.top() + r.height() * 0.84};
}

std::optional<int> KeyboardPlacement::toneAt(QPointF place) const
{
    for (int t = m_from; t <= m_to; ++t)
        if (black(t) && key(t).contains(place)) return t;
    for (int t = m_from; t <= m_to; ++t)
        if (!black(t) && key(t).contains(place)) return t;
    return std::nullopt;
}

std::pair<int, int> keyboardRange(const std::vector<int>& tones, int octaves, int withoutTones)
{
    const int low = tones.empty() ? withoutTones : *std::min_element(tones.begin(), tones.end());
    const int high = tones.empty() ? withoutTones : *std::max_element(tones.begin(), tones.end());
    const int from = std::max(0, low - low % 12);
    return {from, std::max(from + 12 * std::max(1, octaves) - 1, high - high % 12 + 11)};
}

void drawKeyboard(QPainter& p, const QRectF& field, int from, int to, const std::vector<int>& tones,
                      ChordDiagramSize size, const QPalette& palette)
{
    const KeyboardPlacement placement(field, from, to);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // die Tasten in ihren eigenen Farben, gleich in hellem und dunklem Design — sonst
    // kehrt ein dunkles Design Weiss und Schwarz um (von Claude gesetzt, S138)
    const QColor line(0x88, 0x87, 0x80);
    const QColor blackKey(0x2C, 0x2C, 0x2A);
    p.setPen(QPen(line, 0.8));
    p.setBrush(QColor(0xF7, 0xF6, 0xF2));
    for (int t = from; t <= to; ++t)
        if (!KeyboardPlacement::black(t)) p.drawRect(placement.key(t));
    p.setPen(Qt::NoPen);
    p.setBrush(blackKey);
    for (int t = from; t <= to; ++t)
        if (KeyboardPlacement::black(t)) p.drawRect(placement.key(t));
    // die Punkte; gross mit einem Ring um das C, damit man die Oktave findet
    const double r = std::max(1.5, std::min(placement.key(from).width() * 0.32, field.height() * 0.12));
    p.setBrush(palette.color(QPalette::Highlight));
    for (const int t : tones)
        if (t >= from && t <= to) p.drawEllipse(placement.point(t), r, r);
    if (size == ChordDiagramSize::Large)
    {
        QFont textFont = p.font();
        textFont.setPixelSize(std::max(8, static_cast<int>(placement.key(from).width() * 0.42)));
        p.setFont(textFont);
        p.setPen(palette.color(QPalette::Text));
        for (int t = from; t <= to; t += 12)
        {
            const QRectF r2 = placement.key(t);
            p.drawText(QRectF(r2.left(), r2.bottom() + 1, r2.width() * 2, textFont.pixelSize() + 4), Qt::AlignLeft | Qt::AlignTop,
                       toneName(t));
        }
    }
    p.restore();
}

void drawChordImage(QPainter& p, const QRectF& outer, const Chord& chord, int lowest, ChordDiagramSize size,
                       const QPalette& palette)
{
    if (chord.isChordDiagram())
    {
        drawChordDiagram(p, outer, chord, size, palette);
        return;
    }
    std::vector<int> tones;
    if (const auto t = tonesOfVoicing(chord, lowest))
        for (const ChordTone& tone : *t) tones.push_back(tone.pitch);
    const auto [from, to] = keyboardRange(tones, size == ChordDiagramSize::Small ? 2 : 3, lowest);
    drawKeyboard(p, keyboardField(outer, size), from, to, tones, size, palette);
}

ChordDiagramField::ChordDiagramField(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("chordDiagram"));
}

void ChordDiagramField::setChord(const Chord& chord, int lowest)
{
    m_chord = chord;
    m_lowest = lowest;
    update();
}

std::vector<int> ChordDiagramField::tones() const
{
    std::vector<int> tones;
    if (const auto t = tonesOfVoicing(m_chord, m_lowest))
        for (const ChordTone& tone : *t) tones.push_back(tone.pitch);
    return tones;
}

void ChordDiagramField::setKeyboard(std::optional<std::pair<int, int>> range)
{
    m_keyboard = range;
    update();
}

KeyboardPlacement ChordDiagramField::keyboardPlacement() const
{
    const auto [from, to] = m_keyboard ? *m_keyboard : keyboardRange(tones(), 3, m_lowest);
    return KeyboardPlacement(keyboardField(QRectF(rect()), ChordDiagramSize::Large), from, to);
}

void ChordDiagramField::setDiagramWindow(std::optional<ChordDiagramWindow> fretWindow)
{
    m_window = fretWindow;
    update();
}

ChordDiagramPlacement ChordDiagramField::placement() const
{
    return chordDiagramPlacementIn(QRectF(rect()), m_chord, ChordDiagramSize::Large, m_window);
}

void ChordDiagramField::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), palette().color(QPalette::Base));
    if (m_chord.isChordDiagram())
    {
        drawChordDiagram(p, QRectF(rect()), m_chord, ChordDiagramSize::Large, palette(), m_window);
        return;
    }
    if (m_chord.intervals.empty() && !m_keyboard && m_chord.title.isEmpty() && m_chord.art.isEmpty()) return;  // nichts gewaehlt
    const KeyboardPlacement placement = keyboardPlacement();
    drawKeyboard(p, keyboardField(QRectF(rect()), ChordDiagramSize::Large), placement.from(), placement.to(), tones(),
                     ChordDiagramSize::Large, palette());
}

}  // namespace lumi::loop
