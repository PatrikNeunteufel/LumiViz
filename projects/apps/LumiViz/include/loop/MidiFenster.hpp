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
[[nodiscard]] std::optional<midi::MidiDatei> liesMidiDatei(const QString& pfad, QString* meldung = nullptr);
/// Ist das eine MIDI-Datei, nach ihrer Endung (`.mid`, `.midi`, `.rmi`)?
[[nodiscard]] bool istMidiDatei(const QString& pfad);
/// Der Filter fuer die Dateiwahl.
[[nodiscard]] QString midiFilter();

class MidiFenster : public QDialog
{
    Q_OBJECT

public:
    /// `pfad` gibt den Namen und, traegt die Datei keinen, den Titel des Loops. `ziel` = der offene Loop, in den die Spuren
    /// kommen, ab `takt` (0 = der erste); nullptr = ein neuer Loop.
    MidiFenster(midi::MidiDatei datei, const QString& pfad, const Loop* ziel = nullptr, int takt = 0,
                QWidget* parent = nullptr);

    /// Was gerade gewaehlt ist, umgesetzt.
    [[nodiscard]] const midi::MidiUmsetzung& umsetzung() const { return m_umsetzung; }
    [[nodiscard]] const midi::MidiOptionen& optionen() const { return m_optionen; }
    /// Der Takt aus *Start at bar*, ab 0 gezaehlt; bei einem neuen Loop 0.
    [[nodiscard]] int startTakt() const;
    /// Die Saetze unter *Timing*, wie das Fenster sie zeigt.
    [[nodiscard]] const QStringList& meldungen() const { return m_meldungen; }

    // --- was die Bedienelemente ausloesen (auch fuer Tests) ---
    /// Das Instrument (oder am Schlagzeug das Kit) einer Stimme setzen. false = es gibt die Stimme oder die Nennung nicht.
    bool setzeKlang(int stimme, const QString& nennung);
    /// Das Fenster *Instruments* fuer eine Stimme oeffnen; `zeigen` false fuellt es nur (fuer Tests).
    void waehleInstrument(int stimme, bool zeigen = true);
    [[nodiscard]] InstrumentPalette* palette() const { return m_palette; }

    /// Der Stand des Anspielens, vom Panel gemeldet: `spielt` = der Ausschnitt oder ein Ton klingt (noch); `gesperrt` =
    /// warum gerade nichts anzuspielen ist (leer = es geht).
    void setzeAnspielen(bool spielt, const QString& gesperrt);

Q_SIGNALS:
    /// Diesen Loop ab `startSchritt` so lange spielen (die ersten Takte einer Stimme).
    void anspielenVerlangt(const lumi::loop::Loop& loop, int startSchritt, int dauerMs);
    /// Das Anspielen beenden.
    void haltVerlangt();
    /// Einen Ton anspielen (aus dem Fenster *Instruments*).
    void tonVerlangt(const QString& nennung, int hoehe);

protected:
    bool eventFilter(QObject* objekt, QEvent* ereignis) override;

private:
    struct Zeile
    {
        QCheckBox* an = nullptr;
        QToolButton* spiel = nullptr;
        QLabel* name = nullptr;
        QLabel* zusatz = nullptr;
        QLabel* noten = nullptr;
        QComboBox* klang = nullptr;
    };

    void baue(const QString& kopf);
    [[nodiscard]] QWidget* baueSpuren();
    void fuelleInstrumente(QComboBox& liste) const;
    void fuelleKits(QComboBox& liste) const;
    [[nodiscard]] bool istSchlagzeug(int stimme) const;
    void klangGewaehlt(int stimme);
    void spieleAn(int stimme);
    /// Neu umsetzen und Raster-Satz, Meldungen, Zahl der Spuren und *Import* zeigen.
    void rechne();
    [[nodiscard]] QStringList meldungsTexte() const;
    [[nodiscard]] QString kopfText() const;
    /// So viele Schlaege haette ein Takt, wuerde die Datei ein neuer Loop.
    [[nodiscard]] int vorschlagTakt() const;

    midi::MidiDatei m_datei;
    midi::MidiOptionen m_optionen;
    midi::MidiUmsetzung m_umsetzung;
    QStringList m_meldungen;
    QStringList m_namen;     ///< je Stimme
    QString m_dateiName;
    QString m_titel;         ///< der Titel des Loops, wenn die Datei keinen traegt
    bool m_inLoop = false;   ///< in einen offenen Loop
    double m_zielBpm = 120.0;
    double m_anteil = 0.0;   ///< Anteil der Noten auf dem Raster
    int m_spielt = -1;       ///< die Stimme, die angespielt wird; -1 = keine
    int m_paletteFuer = -1;  ///< die Stimme, fuer die *Instruments* waehlt

    std::vector<Zeile> m_zeilen;
    QRadioButton* m_genau = nullptr;
    QRadioButton* m_einrasten = nullptr;
    QComboBox* m_schritte = nullptr;
    QLabel* m_raster = nullptr;
    QSpinBox* m_start = nullptr;
    QLabel* m_hinweise = nullptr;
    QLabel* m_zahl = nullptr;
    QPushButton* m_import = nullptr;
    InstrumentPalette* m_palette = nullptr;
};

}  // namespace lumi::loop
