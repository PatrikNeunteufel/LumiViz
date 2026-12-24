/**
 * @file LautheitsDialog.hpp
 * @brief Composer: der Dialog Match loudness (Composer_Konzept §9g,
 *        Entscheide Patrik L3 a, L4 a, G5-1 a bis G5-4 a)
 *
 * Nicht modal: der Composer spielt weiter, was im Dialog steht, hoert man
 * sofort (G5-1 a) — ueber die Komposition der Sitzung, ohne Undo-Schritt.
 * *OK* schreibt EINEN Schritt „Match loudness" (G5-2 a), *Cancel* und das
 * Schliessen stellen die Gains von vorher wieder her. Gemessen wird beim
 * Oeffnen, Clip fuer Clip in einem eigenen Thread (G5-3 a); Songs merkt
 * `SongLautheiten`, Loops werden immer neu gemessen.
 */
#pragma once

#include "composer/Matching.hpp"
#include "composer/ClipLoudness.hpp"

#include <QDialog>
#include <QPointer>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

class IAudioEngine;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTableWidget;

namespace lumi::composer
{

class Session;

class LoudnessDialog : public QDialog
{
    Q_OBJECT

public:
    /// Wie das Panel einen Undo-Schritt ausfuehrt (`ComposerPanel::bearbeite`).
    using Edit = std::function<void(const Composition& fresh, const QString& was)>;

    /// `engine` darf fehlen — dann misst der Dialog nichts (alle Zeilen „not readable").
    LoudnessDialog(Session& session, IAudioEngine* engine, Edit edit, QWidget* parent = nullptr);
    ~LoudnessDialog() override;

    /// Rechtsklick „Match loudness to this clip..." (G5-4 a): dieser Clip ist das Ziel.
    void setTargetClip(int channel, int clip);
    /// Knopf neben Gain (G5-4 a): die Zeile dieses Clips markieren, das Ziel bleibt.
    void mark(int channel, int clip);

    // --- fuer Tests und die Knoepfe -------------------------------------------
    [[nodiscard]] const Matching& matching() const { return m_matching; }
    /// Laeuft noch eine Messung oder wartet eine?
    [[nodiscard]] bool isMeasuring() const;
    /// Die markierte Zeile, -1 = keine.
    [[nodiscard]] int marked() const { return m_marked; }
    /// Das Gain einer Zeile im Dialog setzen (wie der Schieber).
    void setGain(int row, double db);
    /// Use suggestions.
    void takeSuggestions();
    /// Listen A/B: `vorher` = die Gains von vor dem Dialog hoeren (A).
    void listenBefore(bool previous);
    [[nodiscard]] bool isListeningBefore() const { return m_before; }
    /// ▶ einer Zeile: die Mitte des gespielten Ausschnitts, Composer spielt.
    void playRow(int row);
    /// Measure again.
    void remeasure();
    /// Der Text der Warnungen unter der Tabelle (leer = keine).
    [[nodiscard]] QString warnText() const;

    /// Die letzte Wahl des Ziels (L3 a) steht in den Einstellungen unter
    /// `composer/matchLoudness/…`: Fixed level mit seinem Wert, sonst der lauteste Clip.
    static constexpr const char* kSettingFixed = "composer/matchLoudness/fixedLevel";
    static constexpr const char* kSettingLufs = "composer/matchLoudness/fixedLufs";

Q_SIGNALS:
    /// Alle Zeilen sind gemessen (oder nicht lesbar).
    void measurementDone();

public Q_SLOTS:
    void accept() override;
    void reject() override;

private:
    void buildTable();
    void showRow(int row);
    void showAll();
    void fillTarget();
    void showPreview();
    /// Eine Fassung in die Sitzung geben, als Dialog (nicht „von aussen").
    void set(const Composition& fresh);
    void whenCompositionEdited();
    void whenCompositionChanged();
    void redo();
    /// Die naechste wartende Zeile messen (aus dem Speicher, sonst im Thread).
    void measureNext();
    void takeResult(const MatchingRow& was, std::optional<audio::Loudness> result);
    void haltMeasurement();
    void rememberTargetChoice() const;

    QPointer<Session> m_session;
    IAudioEngine* m_engine = nullptr;
    Edit m_edit;
    Matching m_matching;
    SongLoudnesses m_remembered;
    Composition m_applied;          ///< was der Dialog zuletzt in die Sitzung gab
    bool m_settingItself = false;     ///< der Dialog gibt gerade selbst eine Fassung in die Sitzung
    bool m_before = false;          ///< Listen A/B: A (vorher)
    bool m_targetByHand = false;     ///< der Benutzer hat ein Ziel gewaehlt — nicht mehr „der lauteste"
    bool m_done = false;          ///< OK oder Cancel ist durch
    int m_marked = -1;
    int m_rate = 44100;

    // --- Messen ---------------------------------------------------------------
    std::vector<MatchingRow> m_waiting;  ///< was noch gemessen wird (als Clip, nicht als Zeile)
    bool m_running = false;
    int m_runId = 0;  ///< zaehlt die Messungen — ein Ergebnis einer abgebrochenen gilt nicht
    std::thread m_thread;
    std::shared_ptr<std::atomic<bool>> m_cancel;
    std::shared_ptr<std::atomic<int>> m_percent;  ///< Fortschritt der laufenden Messung
    MatchingRow m_inProgress;

    // --- Oberflaeche ----------------------------------------------------------
    QComboBox* m_target = nullptr;
    QDoubleSpinBox* m_fixedLufs = nullptr;
    QPushButton* m_remeasure = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_warning = nullptr;
    QPushButton* m_suggestions = nullptr;
    QPushButton* m_ab = nullptr;
    QPushButton* m_ok = nullptr;
    bool m_filling = false;  ///< die Oberflaeche wird gerade gefuellt — keine Rueckmeldung
};

}  // namespace lumi::composer
