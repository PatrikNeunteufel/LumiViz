/**
 * @file LatencyWindow.hpp
 * @brief Loop: the small **Measure latency** window (docs/audio/Loop_Konzept.md §4p,
 *        stage 15k-1; decisions Patrik WV10-1 a, sketch SK15k-1 a B)
 *
 * Plays five clicks through a mixer of its own in the engine (`ClickProvider`) and at the same
 * time records from the selected input, with the position of the click provider as the clock.
 * Afterwards it shows how late the clicks arrived (median, spread, how many were found). **Use**
 * remembers the value for the pair of input and output and reports it.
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

    /// The engine (nullptr = none: Measure is off) and the input to measure
    /// from; `output` is the name of the output device — the value is remembered under both.
    void set(IAudioEngine* engine, int input, const QString& inputName, const QString& output);

    // --- what the buttons trigger (also for tests) -------------------------------
    /// **Measure.** false = no engine, or mixer or input cannot be opened.
    bool startMeasurement();
    [[nodiscard]] bool isMeasuring() const { return m_provider != nullptr; }
    /// One timer tick: if the measurement is through, it is evaluated.
    void bar();
    [[nodiscard]] const LatencyMeasurement& result() const { return m_result; }
    [[nodiscard]] QString resultText() const;
    /// **Use:** remember and report the value, the window closes. false = no result.
    bool take();
    /// The click provider of the running measurement (for tests); nullptr = none.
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
