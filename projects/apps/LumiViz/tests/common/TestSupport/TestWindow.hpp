/**
 * @file TestFenster.hpp
 * @brief Tests mit echtem Fenster: das Fenster auf den Bildschirm der
 *        Referenzlaeufe setzen (`LUMIVIZ_REF_BILDSCHIRM`, wie die Standalones —
 *        projects/exec/common/RefBildschirm.hpp)
 *
 * `LUMIVIZ_REF_BILDSCHIRM=DISPLAY2` (Geraetename, Gross-/Kleinschreibung egal)
 * oder eine Zahl (Index in `QGuiApplication::screens()`). Nicht gesetzt oder
 * kein passender Bildschirm: das Fenster bleibt, wo Qt es hinlegt — ein Test
 * scheitert nie an der Platzierung.
 *
 * Rueckbau (Composer, Konzept §12): geht mit den Testdateien des Composers.
 */
#pragma once

#include <QGuiApplication>
#include <QScreen>
#include <QString>
#include <QWidget>
#include <QWindow>

namespace testwindow
{

/// Der gewuenschte Bildschirm, nullptr = keine Vorgabe.
inline QScreen* screen()
{
    const QString request = qEnvironmentVariable("LUMIVIZ_REF_BILDSCHIRM").trimmed();
    if (request.isEmpty()) return nullptr;
    const QList<QScreen*> all = QGuiApplication::screens();
    for (QScreen* s : all)
        if (s->name().contains(request, Qt::CaseInsensitive)) return s;
    bool number = false;
    const int index = request.toInt(&number);
    if (number && index >= 0 && index < all.size()) return all[index];
    return nullptr;
}

/// Vor `show()` rufen: Fenster oben links auf den Bildschirm der Referenzlaeufe,
/// und ohne den Fokus zu nehmen (Entscheid Patrik S129, F1 a — ein Lauf soll die
/// Arbeit am anderen Bildschirm nicht stoeren). Ein Fenster der Tests nimmt
/// keine Tasten von Hand an; Tests schicken ihre Ereignisse direkt.
inline void placeWindow(QWindow& window)
{
    if (QScreen* s = screen())
    {
        window.setScreen(s);
        window.setPosition(s->geometry().topLeft());
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
    }
}

/// Wie oben; ein Widget erscheint nur ohne Aktivierung, ein Klick aktiviert es.
inline void placeWindow(QWidget& widget)
{
    if (QScreen* s = screen())
    {
        widget.setScreen(s);
        widget.move(s->geometry().topLeft());
        widget.setAttribute(Qt::WA_ShowWithoutActivating);
    }
}

}  // namespace testfenster
