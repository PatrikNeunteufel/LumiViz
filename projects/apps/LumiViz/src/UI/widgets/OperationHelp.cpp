/**
 * @file OperationHelp.cpp
 * @brief Show menus and small dialogs, can be queried in tests (S125)
 */
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QDialog>
#include <QInputDialog>
#include <QMenu>

namespace lumi::ui
{

namespace
{

MenuObserver& menuObserver()
{
    static MenuObserver observer;
    return observer;
}

DialogObserver& dialogObserver()
{
    static DialogObserver observer;
    return observer;
}

}  // namespace

QAction* showMenu(QMenu& menu, const QPoint& global)
{
    if (!menuObserver()) return menu.exec(global);
    QAction* selected = menuObserver()(menu);
    // like exec: a grayed-out or foreign action triggers nothing
    if (selected != nullptr && selected->isEnabled()) selected->trigger();
    return selected;
}

int executeDialog(QDialog& dialog)
{
    if (!dialogObserver()) return dialog.exec();
    return dialogObserver()(dialog);
}

QString askText(QWidget* parent, const QString& title, const QString& prompt, const QString& defaultValue, bool* ok)
{
    QInputDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("textQuestion"));
    dialog.setWindowTitle(title);
    dialog.setLabelText(prompt);
    dialog.setInputMode(QInputDialog::TextInput);
    dialog.setTextValue(defaultValue);
    const bool accepted = executeDialog(dialog) == QDialog::Accepted;
    if (ok != nullptr) *ok = accepted;
    return accepted ? dialog.textValue() : QString();
}

void setMenuObserverForTests(MenuObserver observer)
{
    menuObserver() = std::move(observer);
}

void setDialogObserverForTests(DialogObserver observer)
{
    dialogObserver() = std::move(observer);
}

}  // namespace lumi::ui
