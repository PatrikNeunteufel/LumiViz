/**
 ****************************************************************************************
 * @file   ShadertoyBrowserPanel.hpp
 * @brief  Shadertoy browser: API search with preview images, double-click = load
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * Dock panel in the ImportBrowserPanel pattern (strand S3, browser extension):
 * - Search field + sorting (Popular/New/Hot/Love) query the official
 *   query API (`api/v1/shaders/query`, ONLY at the push of a button) — visible is
 *   only what authors have released as "public+api".
 * - Results as a thumbnail grid (official preview images
 *   `media/shaders/<id>.jpg`, retrievable without a key, loaded purely at runtime).
 * - Double-click: fetch the shader via the API (ShadertoyImport), save it as a one-node
 *   chain under AppData/shadertoy/<id>.lvfx (contents stay LOCAL —
 *   license reservation CC BY-NC-SA, plan §S3) and load it as the active visual via
 *   LoadEffectChainEvent — the same orchestration as the Import Browser.
 * - API key: shared QSettings key `shadertoy/apiKey` (identical to
 *   the field in the node editor; never in the preset/repo).
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include <QString>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QNetworkAccessManager;
class QPushButton;
class QToolButton;

/**
 * @class ShadertoyBrowserPanel
 * @brief Shadertoy API search with a thumbnail grid; double-click loads the shader
 */
class ShadertoyBrowserPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit ShadertoyBrowserPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~ShadertoyBrowserPanel() override = default;

    [[nodiscard]] int preferredArea() const override;

private Q_SLOTS:
    void onSearchClicked();
    void onItemDoubleClicked(QListWidgetItem* item);

private:
    void setupUI();
    void setStatus(const QString& text);
    /// Load the preview image of a result item afterwards (runtime, no cache in the repo)
    void fetchThumbnail(const QString& id, int generation, QListWidgetItem* item);
    /// Fetch a shader, save it as .lvfx (AppData/shadertoy), have it loaded
    void importShader(const QString& id);
    [[nodiscard]] QString apiKey() const;

    QLineEdit* m_searchEdit = nullptr;
    QComboBox* m_sortCombo = nullptr;
    QPushButton* m_searchButton = nullptr;
    QToolButton* m_openButton = nullptr;
    QLineEdit* m_keyEdit = nullptr;
    QListWidget* m_results = nullptr;
    QLabel* m_status = nullptr;

    QNetworkAccessManager* m_net = nullptr;  ///< lazy; GETs only on user action
    /// Search run counter: thumbnail responses of older runs are discarded
    /// (the items no longer exist after clear())
    int m_generation = 0;
};
