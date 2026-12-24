/**
 * @file TestWindow.hpp
 * @brief Tests with a real window: puts the window on the screen of the
 *        reference runs (`LUMIVIZ_REF_BILDSCHIRM`, like the standalones —
 *        projects/exec/common/RefScreen.hpp)
 *
 * `LUMIVIZ_REF_BILDSCHIRM=DISPLAY2` (device name, case-insensitive)
 * or a number (index into `QGuiApplication::screens()`). Not set or
 * no matching screen: the window stays where Qt puts it — a test
 * never fails because of the placement.
 *
 * Removal (Composer, concept §12): goes with the test files of the Composer.
 */
#pragma once

#include <QGuiApplication>
#include <QScreen>
#include <QString>
#include <QWidget>
#include <QWindow>

namespace testwindow
{

/// The requested screen, nullptr = no preference.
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

/// Call before `show()`: window at the top left of the screen of the reference runs,
/// and without taking the focus (decision Patrik S129, F1 a — a run must not disturb
/// the work on the other screen). A window of the tests accepts
/// no keys typed by hand; tests send their events directly.
inline void placeWindow(QWindow& window)
{
    if (QScreen* s = screen())
    {
        window.setScreen(s);
        window.setPosition(s->geometry().topLeft());
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
    }
}

/// As above; a widget merely appears without activation, a click activates it.
inline void placeWindow(QWidget& widget)
{
    if (QScreen* s = screen())
    {
        widget.setScreen(s);
        widget.move(s->geometry().topLeft());
        widget.setAttribute(Qt::WA_ShowWithoutActivating);
    }
}

}  // namespace testwindow
