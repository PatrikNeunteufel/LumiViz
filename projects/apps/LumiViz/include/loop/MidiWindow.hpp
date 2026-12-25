/**
 * @file MidiWindow.hpp
 * @brief Loop: the *Import MIDI* window (docs/audio/Loop_Konzept.md §4r, stage 35d;
 *        decisions MI1 a to MI4 a, sketch SK-MI1 a, Patrik S300)
 *
 * Two titles, one window (MI1 a): *Import MIDI as new loop* (via *Load...*) and
 * *Import MIDI tracks into this loop* (via the bar ruler) — in that case the grid of the loop is fixed, and *Start at bar*
 * says where the tracks go.
 *
 * From top to bottom: file name, bars, length, time signature, tempo · one row per voice with check box, audition, name
 * (below it what it brings along), number of notes and the instrument selection (*Browse...* opens *Instruments*; for drums
 * a kit) · *Timing* · the messages, before anything happens · *Cancel*, *Import*.
 *
 * The window changes no loop and does not play itself: it requests (`auditionRequested`, `toneRequested`) and after
 * *Import* holds the result ready (`conversion`, `startBar`).
 */
#pragma once

#include "loop/MidiLoop.hpp"

#include <QDialog>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QToolButton;

namespace lumi::loop
{

class InstrumentPalette;

/// Reads a MIDI file. nothing = not readable; `message` then says why (a full sentence with the file name).
[[nodiscard]] std::optional<midi::MidiFile> readMidiFile(const QString& filePath, QString* message = nullptr);
/// Is this a MIDI file, judging by its extension (`.mid`, `.midi`, `.rmi`)?
[[nodiscard]] bool isMidiFile(const QString& filePath);
/// The filter for the file dialog.
[[nodiscard]] QString midiFilter();

class MidiWindow : public QDialog
{
    Q_OBJECT

public:
    /// `filePath` gives the name and, if the file has none, the title of the loop. `target` = the open loop the tracks
    /// go into, from `bar` on (0 = the first); nullptr = a new loop.
    MidiWindow(midi::MidiFile file, const QString& filePath, const Loop* target = nullptr, int bar = 0,
                QWidget* parent = nullptr);

    /// What is currently selected, converted.
    [[nodiscard]] const midi::MidiConversion& conversion() const { return m_conversion; }
    [[nodiscard]] const midi::MidiOptions& options() const { return m_options; }
    /// The bar from *Start at bar*, counted from 0; 0 for a new loop.
    [[nodiscard]] int startBar() const;
    /// The sentences below *Timing*, as the window shows them.
    [[nodiscard]] const QStringList& messages() const { return m_messages; }

    // --- what the controls trigger (also for tests) ---
    /// Set the instrument (or, for drums, the kit) of a voice. false = the voice or the ref does not exist.
    bool setSound(int voice, const QString& soundRef);
    /// Open the *Instruments* window for a voice; `showWindow` false only fills it (for tests).
    void selectInstrument(int voice, bool showWindow = true);
    [[nodiscard]] InstrumentPalette* palette() const { return m_palette; }

    /// The status of the audition, reported by the panel: `isPlaying` = the excerpt or a tone is (still) sounding;
    /// `locked` = why nothing can be auditioned right now (empty = it can).
    void setAudition(bool isPlaying, const QString& locked);

Q_SIGNALS:
    /// Play this loop from `startStep` for this long (the first bars of a voice).
    void auditionRequested(const lumi::loop::Loop& loop, int startStep, int durationMs);
    /// End the audition.
    void stopRequested();
    /// Audition a tone (from the *Instruments* window).
    void toneRequested(const QString& soundRef, int height);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    struct Row
    {
        QCheckBox* on = nullptr;
        QToolButton* performance = nullptr;
        QLabel* name = nullptr;
        QLabel* extra = nullptr;
        QLabel* notes = nullptr;
        QComboBox* sound = nullptr;
    };

    void build(const QString& header);
    [[nodiscard]] QWidget* buildTracks();
    void fillInstruments(QComboBox& list) const;
    void fillKits(QComboBox& list) const;
    [[nodiscard]] bool isDrums(int voice) const;
    void soundSelected(int voice);
    void audition(int voice);
    /// Convert anew and show the grid sentence, messages, number of tracks and *Import*.
    void compute();
    [[nodiscard]] QStringList messageTexts() const;
    [[nodiscard]] QString headerText() const;
    /// A bar would have this many beats if the file became a new loop.
    [[nodiscard]] int suggestedBar() const;

    midi::MidiFile m_file;
    midi::MidiOptions m_options;
    midi::MidiConversion m_conversion;
    QStringList m_messages;
    QStringList m_names;     ///< per voice
    QString m_fileName;
    QString m_title;         ///< the title of the loop if the file carries none
    bool m_inLoop = false;   ///< into an open loop
    double m_targetBpm = 120.0;
    double m_share = 0.0;   ///< share of the notes on the grid
    int m_playing = -1;       ///< the voice being auditioned; -1 = none
    int m_paletteFor = -1;  ///< the voice for which *Instruments* selects

    std::vector<Row> m_rows;
    QRadioButton* m_exact = nullptr;
    QRadioButton* m_snap = nullptr;
    QComboBox* m_steps = nullptr;
    QLabel* m_grid = nullptr;
    QSpinBox* m_start = nullptr;
    QLabel* m_hints = nullptr;
    QLabel* m_count = nullptr;
    QPushButton* m_import = nullptr;
    InstrumentPalette* m_palette = nullptr;
};

}  // namespace lumi::loop
