/**
 * @file MuteKnopf.hpp
 * @brief Composer: der Mute-Knopf und der Dialog der Mute-Profile
 *        (Vorgabe Patrik S101, Entscheid AM2: c; Konzept §4)
 *
 * **Der Knopf** schaltet den einen Mute der App (`MuteSchalter`) nach dem
 * gewaehlten Mute-Profil. Es gibt ihn zweimal — im Panel Player (Naht N18)
 * und im Panel Composer; beide zeigen denselben Zustand. Rechtsklick: das
 * Profil waehlen, den Dialog oeffnen.
 *
 * **Der Dialog** stellt ein Profil ein — Zielpegel, Dauer und Kurvenform des
 * Aus- und des Einblendens, „Visuals follow" — und speichert es unter einem
 * Namen. Die Kurvenformen sind die Blenden-Presets (`FormPresets`).
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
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
    /// `dienste`: daraus holt sich der Knopf beim Schalten den Player.
    explicit MuteButton(ServiceContainer& services, QWidget* parent = nullptr);

    /// Ein Profil waehlen (der Weg des Rechtsklicks); leer = die Vorgabe ohne
    /// Datei. Gilt ab dem naechsten Umschalten, fuer beide Knoepfe.
    static void selectProfile(const QString& name);
    /// Der Dialog der Profile (der Weg des Rechtsklicks).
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

    /// Was die Felder gerade zeigen.
    [[nodiscard]] MuteProfile profile() const;
    /// Die Felder auf dieses Profil stellen.
    void showState(const MuteProfile& profile);
    /// Die Felder als eigenes Profil speichern und waehlen (der Weg von
    /// „Save As..."). false = ungueltiger Name oder Schreibfehler.
    bool saveAs(const QString& name);

private:
    void fillList(const QString& select);
    void loadSelected();
    [[nodiscard]] static LevelShape shapeOf(const QComboBox* choice, const LevelShape& fallback);
    static void showShape(QComboBox* choice, const LevelShape& form);

    QComboBox* m_list = nullptr;
    QDoubleSpinBox* m_level = nullptr;
    QDoubleSpinBox* m_fadeOut = nullptr;
    QComboBox* m_fadeOutShape = nullptr;
    QDoubleSpinBox* m_fadeIn = nullptr;
    QComboBox* m_fadeInShape = nullptr;
    QCheckBox* m_visuals = nullptr;
    QPushButton* m_delete = nullptr;
    MuteProfile m_loaded;  ///< traegt die Formen, die kein Preset der Liste sind
};

}  // namespace lumi::composer
