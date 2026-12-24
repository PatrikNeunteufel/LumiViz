/**
 * @file OperationHelp.hpp
 * @brief Show menus and small dialogs — in such a way that a test can query them
 *        (S125, Offene_Punkte §6 Loop: "menus, dialogs … without a test")
 *
 * `QMenu::exec` and `QDialog::exec` show a window and wait; meanwhile a test cannot
 * get at the entries. Whoever shows via these helpers gives a
 * test the opportunity: an observer that has been set receives the finished menu or
 * the dialog instead of it being displayed — it checks entries and fields, selects an
 * action or fills in, and returns the result. Without an observer
 * (in the program) the helpers show it like `exec`.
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

/// Receives the menu; returns the action that is selected (nullptr = none).
using MenuObserver = std::function<QAction*(QMenu&)>;
/// Receives the dialog; returns `QDialog::Accepted` or `QDialog::Rejected`.
using DialogObserver = std::function<int(QDialog&)>;

/// Show the menu at `global` and trigger the selected action (like `exec`).
QAction* showMenu(QMenu& menu, const QPoint& global);
/// Execute the dialog modally (like `exec`).
int executeDialog(QDialog& dialog);
/// Like `QInputDialog::getText` with `QLineEdit::Normal`, via `executeDialog`;
/// the dialog is named `textQuestion`.
QString askText(QWidget* parent, const QString& title, const QString& prompt, const QString& defaultValue, bool* ok);

/// For tests only; empty = show again.
void setMenuObserverForTests(MenuObserver observer);
void setDialogObserverForTests(DialogObserver observer);

}  // namespace lumi::ui
