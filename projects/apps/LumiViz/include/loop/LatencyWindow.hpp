/**
 * @file LatenzFenster.hpp
 * @brief Loop: das kleine Fenster **Measure latency** (docs/audio/Loop_Konzept.md §4p,
 *        Stufe 15k-1; Entscheide Patrik WV10-1 a, Skizze SK15k-1 a B)
 *
 * Spielt fuenf Klicks ueber einen eigenen Mixer der Engine (`KlickGeber`) und nimmt
 * zugleich vom gewaehlten Eingang auf, mit der Stelle des Klickgebers als Uhr. Danach steht
 * da, wie spaet die Klicks ankamen (Median, Streuung, wie viele gefunden). **Use** merkt
 * den Wert fuer das Paar aus Eingang und Ausgang und meldet ihn.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/RecordingClock.hpp"

#include <QString>
#include <QWidget>

#include <memory>

class QLabel;
class QPushButton;
class QTimer;

namespace lumi::loop
{

class LatencyWindow : public QWidget
{
    Q_OBJECT

public:
    explicit LatencyWindow(QWidget* parent = nullptr);
    ~LatencyWindow() override;

    /// Die Engine (nullptr = keine: Measure ist aus) und der Eingang, von dem gemessen
    /// wird; `ausgang` ist der Name des Ausgabegeraets — unter beiden wird der Wert gemerkt.
    void set(IAudioEngine* engine, int input, const QString& inputName, const QString& output);

    // --- was die Knoepfe ausloesen (auch fuer Tests) -------------------------------
    /// **Measure.** false = keine Engine, oder Mixer oder Eingang lassen sich nicht oeffnen.
    bool startMeasurement();
    [[nodiscard]] bool isMeasuring() const { return m_provider != nullptr; }
    /// Ein Takt: ist die Messung durch, wird sie ausgewertet.
    void bar();
    [[nodiscard]] const LatencyMeasurement& result() const { return m_result; }
    [[nodiscard]] QString resultText() const;
    /// **Use:** den Wert merken und melden, das Fenster schliesst. false = kein Ergebnis.
    bool take();
    /// Der Klickgeber der laufenden Messung (fuer Tests); nullptr = keine.
    [[nodiscard]] ClickProvider* provider() const { return m_provider.get(); }

Q_SIGNALS:
    void latencySelected(double ms);

private:
    void finish();
    void showState();

    IAudioEngine* m_engine = nullptr;
    int m_input = -1;
    QString m_inputName;
    QString m_output;
    std::unique_ptr<ClickProvider> m_provider;
    AudioStreamHandle m_mixer = INVALID_STREAM;
    AudioStreamHandle m_source = INVALID_STREAM;
    LatencyMeasurement m_result;
    QString m_message;

    QLabel* m_text = nullptr;
    QPushButton* m_measure = nullptr;
    QPushButton* m_take = nullptr;
    QTimer* m_tickTimer = nullptr;
};

}  // namespace lumi::loop
