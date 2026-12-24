/**
 * @file MidiFenster.hpp
 * @brief Loop: das Fenster *Import MIDI* (docs/audio/Loop_Konzept.md §4r, Stufe 35d;
 *        Entscheide MI1 a bis MI4 a, Skizze SK-MI1 a, Patrik S300)
 *
 * Zwei Titel, ein Fenster (MI1 a): *Import MIDI as new loop* (ueber *Load...*) und
 * *Import MIDI tracks into this loop* (ueber die Taktachse) — dann steht das Raster des Loops fest, und *Start at bar*
 * sagt, wohin die Spuren kommen.
 *
 * Von oben nach unten: Dateiname, Takte, Laenge, Taktart, Tempo · je Stimme eine Zeile mit Haken, Anspielen, Name
 * (darunter, was sie mitbringt), Zahl der Noten und der Auswahl des Instruments (*Browse...* oeffnet *Instruments*; am
 * Schlagzeug ein Kit) · *Timing* · die Meldungen, bevor etwas geschieht · *Cancel*, *Import*.
 *
 * Das Fenster aendert keinen Loop und spielt nicht selbst: es bittet (`anspielenVerlangt`, `tonVerlangt`) und haelt
 * nach *Import* das Ergebnis bereit (`umsetzung`, `startTakt`).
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

/// Liest eine MIDI-Datei. nichts = nicht zu lesen; `meldung` sagt dann, warum (ein ganzer Satz mit dem Dateinamen).
[[nodiscard]] std::optional<midi::MidiFile> readMidiFile(const QString& filePath, QString* message = nullptr);
/// Ist das eine MIDI-Datei, nach ihrer Endung (`.mid`, `.midi`, `.rmi`)?
[[nodiscard]] bool isMidiFile(const QString& filePath);
/// Der Filter fuer die Dateiwahl.
[[nodiscard]] QString midiFilter();

class MidiWindow : public QDialog
{
    Q_OBJECT

public:
    /// `pfad` gibt den Namen und, traegt die Datei keinen, den Titel des Loops. `ziel` = der offene Loop, in den die Spuren
    /// kommen, ab `takt` (0 = der erste); nullptr = ein neuer Loop.
    MidiWindow(midi::MidiFile file, const QString& filePath, const Loop* target = nullptr, int bar = 0,
                QWidget* parent = nullptr);

    /// Was gerade gewaehlt ist, umgesetzt.
    [[nodiscard]] const midi::MidiConversion& conversion() const { return m_conversion; }
    [[nodiscard]] const midi::MidiOptions& options() const { return m_options; }
    /// Der Takt aus *Start at bar*, ab 0 gezaehlt; bei einem neuen Loop 0.
    [[nodiscard]] int startBar() const;
    /// Die Saetze unter *Timing*, wie das Fenster sie zeigt.
    [[nodiscard]] const QStringList& messages() const { return m_messages; }

    // --- was die Bedienelemente ausloesen (auch fuer Tests) ---
    /// Das Instrument (oder am Schlagzeug das Kit) einer Stimme setzen. false = es gibt die Stimme oder die Nennung nicht.
    bool setSound(int voice, const QString& soundRef);
    /// Das Fenster *Instruments* fuer eine Stimme oeffnen; `zeigen` false fuellt es nur (fuer Tests).
    void selectInstrument(int voice, bool showWindow = true);
    [[nodiscard]] InstrumentPalette* palette() const { return m_palette; }

    /// Der Stand des Anspielens, vom Panel gemeldet: `spielt` = der Ausschnitt oder ein Ton klingt (noch); `gesperrt` =
    /// warum gerade nichts anzuspielen ist (leer = es geht).
    void setAudition(bool isPlaying, const QString& locked);

Q_SIGNALS:
    /// Diesen Loop ab `startSchritt` so lange spielen (die ersten Takte einer Stimme).
    void auditionRequested(const lumi::loop::Loop& loop, int startStep, int durationMs);
    /// Das Anspielen beenden.
    void stopRequested();
    /// Einen Ton anspielen (aus dem Fenster *Instruments*).
    void toneRequested(const QString& soundRef, int height);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    struct Row
    {
        QCheckBox* an = nullptr;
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
    /// Neu umsetzen und Raster-Satz, Meldungen, Zahl der Spuren und *Import* zeigen.
    void compute();
    [[nodiscard]] QStringList messageTexts() const;
    [[nodiscard]] QString headerText() const;
    /// So viele Schlaege haette ein Takt, wuerde die Datei ein neuer Loop.
    [[nodiscard]] int suggestedBar() const;

    midi::MidiFile m_file;
    midi::MidiOptions m_options;
    midi::MidiConversion m_conversion;
    QStringList m_messages;
    QStringList m_names;     ///< je Stimme
    QString m_fileName;
    QString m_title;         ///< der Titel des Loops, wenn die Datei keinen traegt
    bool m_inLoop = false;   ///< in einen offenen Loop
    double m_targetBpm = 120.0;
    double m_share = 0.0;   ///< Anteil der Noten auf dem Raster
    int m_playing = -1;       ///< die Stimme, die angespielt wird; -1 = keine
    int m_paletteFor = -1;  ///< die Stimme, fuer die *Instruments* waehlt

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
