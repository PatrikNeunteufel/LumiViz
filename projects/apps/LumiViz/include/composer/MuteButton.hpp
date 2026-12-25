/**
 * @file MuteButton.hpp
 * @brief Composer: the mute button and the dialog of the mute profiles
 *        (specified by Patrik S101, decision AM2: c; concept §4)
 *
 * **The button** toggles the one mute of the app (`MuteSwitch`) according to the
 * selected mute profile. It exists twice — in the Player panel (seam N18) and
 * in the Composer panel; both show the same state. Right-click: select the
 * profile, open the dialog.
 *
 * **The dialog** configures a profile — target level, duration and curve shape of
 * the fade-out and the fade-in, "Visuals follow" — and saves it under a name.
 * The curve shapes are the fade presets (`FormPresets`).
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Mute.hpp"

#include <QDialog>
#include <QPushButton>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class ServiceContainer;

namespace lumi::composer
{

class MuteButton : public QPushButton
{
    Q_OBJECT

public:
    /// `services`: this is where the button gets the player from when toggling.
    explicit MuteButton(ServiceContainer& services, QWidget* parent = nullptr);

    /// Select a profile (the right-click path); empty = the default without a
    /// file. Applies from the next toggle on, for both buttons.
    static void selectProfile(const QString& name);
    /// The dialog of the profiles (the right-click path).
    void openProfiles();

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void toggleMute(bool muted);
    void showStatus();

    ServiceContainer& m_services;
};

class MuteProfileDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MuteProfileDialog(QWidget* parent = nullptr);

    /// What the fields currently show.
    [[nodiscard]] MuteProfile profile() const;
    /// Set the fields to this profile.
    void showState(const MuteProfile& profile);
    /// Save the fields as a user profile and select it (the "Save As..." path).
    /// false = invalid name or write error.
    bool saveAs(const QString& name);

private:
    void fillList(const QString& select);
    void loadSelected();
    [[nodiscard]] static LevelShape shapeOf(const QComboBox* choice, const LevelShape& fallback);
    static void showShape(QComboBox* choice, const LevelShape& shape);

    QComboBox* m_list = nullptr;
    QDoubleSpinBox* m_level = nullptr;
    QDoubleSpinBox* m_fadeOut = nullptr;
    QComboBox* m_fadeOutShape = nullptr;
    QDoubleSpinBox* m_fadeIn = nullptr;
    QComboBox* m_fadeInShape = nullptr;
    QCheckBox* m_visuals = nullptr;
    QPushButton* m_delete = nullptr;
    MuteProfile m_loaded;  ///< carries the shapes that are not a preset in the list
};

}  // namespace lumi::composer
