/**
 * @file Bedienhilfe.hpp
 * @brief Menues und kleine Dialoge zeigen — so, dass ein Test sie abfragen kann
 *        (S125, Offene_Punkte §6 Loop: „Menüs, Dialoge … ohne Test")
 *
 * `QMenu::exec` und `QDialog::exec` zeigen ein Fenster und warten; ein Test kommt
 * dazwischen nicht an die Eintraege. Wer ueber diese Helfer zeigt, gibt einem
 * Test die Gelegenheit: ein gesetzter Beobachter bekommt das fertige Menue bzw.
 * den Dialog statt der Anzeige — er prueft Eintraege und Felder, waehlt eine
 * Aktion oder fuellt aus und gibt das Ergebnis zurueck. Ohne Beobachter
 * (im Programm) zeigen die Helfer wie `exec`.
 */
#pragma once

#include <QPoint>
#include <QString>

#include <functional>

class QAction;
class QDialog;
class QMenu;
class QWidget;

namespace lumi::ui
{

/// Bekommt das Menue; zurueck die Aktion, die gewaehlt wird (nullptr = keine).
using MenuObserver = std::function<QAction*(QMenu&)>;
/// Bekommt den Dialog; zurueck `QDialog::Accepted` oder `QDialog::Rejected`.
using DialogObserver = std::function<int(QDialog&)>;

/// Das Menue an `global` zeigen und die gewaehlte Aktion ausloesen (wie `exec`).
QAction* showMenu(QMenu& menu, const QPoint& global);
/// Den Dialog modal ausfuehren (wie `exec`).
int executeDialog(QDialog& dialog);
/// Wie `QInputDialog::getText` mit `QLineEdit::Normal`, ueber `fuehreDialogAus`;
/// der Dialog heisst `textQuestion`.
QString askText(QWidget* parent, const QString& title, const QString& prompt, const QString& defaultValue, bool* ok);

/// Nur fuer Tests; leer = wieder zeigen.
void setMenuObserverForTests(MenuObserver observer);
void setDialogObserverForTests(DialogObserver observer);

}  // namespace lumi::ui
