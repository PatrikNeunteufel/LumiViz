/**
 ****************************************************************************************
 * @file   ShortcutManager.hpp
 * @brief  Hotkey layer: key -> action -> event (concept:
 *         docs/ui/Hotkey_Konzept.md)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * The assignment comes from `lumi::services::shortcutActions()` (SSOT), deviations
 * from `QSettings` under `shortcuts/<id>`. Only deviations are saved —
 * a missing setting means "default", so that a changed
 * default in a new version automatically takes effect for everyone who has
 * never touched the key.
 *
 * ## Event filter instead of QShortcut (concept §5)
 *
 * `QShortcut` takes effect BEFORE the focus widget and swallows the key even if
 * the handler does nothing — a `PageDown` in the EEL editor would then change the preset
 * instead of paging. This manager is therefore attached as a filter to
 * `qApp` and lets the event through untouched as soon as the focus widget
 * accepts text input (and the sequence is unmodified).
 *
 * Threading: pure UI layer, runs in the GUI thread.
 ****************************************************************************************
 */

#pragma once

#include "services/ShortcutRegistry.hpp"

#include <QHash>
#include <QKeySequence>
#include <QObject>
#include <QString>

class ServiceContainer;
class QWidget;

/**
 * @class ShortcutManager
 * @brief Translates key presses into action events
 */
class ShortcutManager : public QObject
{
    Q_OBJECT

public:
    ShortcutManager(ServiceContainer& services, QObject* parent = nullptr);
    ~ShortcutManager() override;

    /// @brief Current sequence of an action (override or default).
    [[nodiscard]] QKeySequence sequenceFor(const QString& actionId) const;

    /// @brief Default of an action.
    [[nodiscard]] static QKeySequence defaultSequenceFor(const QString& actionId);

    /**
     * @brief Set the sequence of an action (empty = no key).
     * @return empty string on success, otherwise the reason for the rejection.
     *
     * A sequence is rejected if ANOTHER action already holds it
     * (collision) or if the reservation rule assigns it to a foreign
     * category (§2) — no silent overwriting.
     */
    QString setSequence(const QString& actionId, const QKeySequence& sequence);

    /// @brief Reset an action to its default.
    void resetToDefault(const QString& actionId);

    /// @brief Reset all actions to their defaults.
    void resetAllToDefaults();

    /// @brief Action that holds this sequence (empty if none).
    [[nodiscard]] QString actionForSequence(const QKeySequence& sequence) const;

    /**
     * @brief Does this widget accept text input?
     *
     * Free and static so that the rule stays testable: line/multi-line
     * editors (not read-only), number fields, editable combos and
     * the key capture field itself.
     */
    [[nodiscard]] static bool acceptsTextInput(const QWidget* widget);

    /**
     * @brief The rule for when a key in a text field belongs to the field.
     *
     * Free and static (testable): unmodified keys (also with Shift)
     * belong to the text; an action with `notWhileTyping` rests there even as a
     * Ctrl combination (S92). `captureField` = the key capture field of the
     * editor, which always swallows everything.
     */
    [[nodiscard]] static bool belongsToTextField(const QKeySequence& sequence,
                                                 bool notWhileTyping, bool captureField);

Q_SIGNALS:
    /// The key of an action has changed (set or reset) —
    /// for displays such as the menu, which only show it (§9.5, S129).
    void sequenceChanged(const QString& actionId);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void loadOverrides();
    [[nodiscard]] bool shouldIgnoreWhileTyping(const QKeySequence& sequence,
                                               bool notWhileTyping) const;
    void dispatch(const QString& actionId);

    ServiceContainer& m_services;
    /// Action identifier -> current sequence (empty = no key)
    QHash<QString, QKeySequence> m_sequences;
};
