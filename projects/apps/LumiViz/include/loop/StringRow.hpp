/**
 * @file SaitenZeile.hpp
 * @brief Loop: die Zeile **Tuning** des Instrument-Creators — die Saiten eines
 *        Saiteninstruments (docs/audio/Saiten_Konzept.md §4, Stufe 23e;
 *        Skizze gebilligt, Patrik S132: S-U1 a, Nachtrag S-U3 a)
 *
 * Von links: **Tuning** (die Vorlage: None, die Stimmungen aus
 * `stimmungsvorlagen()`, Custom), **Strings** (1 … `kSaitenMax`), je Saite ein
 * Feld mit dem Ton der leeren Saite, von der tiefsten an, **Capo**, **Scale**
 * (die Mensur in mm) und **String choice** (die Vorgabe fuer neue Muster).
 * *None* = kein Saiteninstrument: die Zeile zeigt dann nur die Auswahl.
 * *Custom* waehlt man nicht — es steht da, wenn die Toene zu keiner Vorlage
 * passen (die Vorlage folgt aus den Toenen, `vorlageVon`). Passt die Zeile
 * nicht in die Breite, bricht sie um.
 *
 * Die Zeile haelt eine Kopie des Saitensatzes; jede Aenderung meldet sie mit
 * `geaendert`. Kein Ton, keine Datei.
 */
#pragma once

#include "loop/StringSets.hpp"

#include <QSpinBox>
#include <QWidget>

#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;

namespace lumi::loop
{

/// Ein Feld fuer eine Tonhoehe (MIDI 0 … 127), das den Namen zeigt: „E2", „C#4".
/// Getippt wird ein Name („Eb3", „g4") oder eine Zahl.
class TonFeld : public QSpinBox
{
    Q_OBJECT

public:
    explicit TonFeld(QWidget* parent = nullptr);
    /// Die Tonhoehe zu einem Namen („E2", „C#4", „Bb3", auch klein); -1 = keiner.
    [[nodiscard]] static int hoeheAus(const QString& text);

protected:
    [[nodiscard]] QString textFromValue(int wert) const override;
    [[nodiscard]] int valueFromText(const QString& text) const override;
    [[nodiscard]] QValidator::State validate(QString& text, int& pos) const override;
};

class SaitenZeile : public QWidget
{
    Q_OBJECT

public:
    explicit SaitenZeile(QWidget* parent = nullptr);

    /// Diesen Saitensatz zeigen — ohne `geaendert`.
    void zeige(const Saitensatz& saiten);
    /// Seit 34k-8f (ZG2 a, Skizze gebilligt S240): der Satz kommt aus dem Kern `kern` (sein Titel; leer = nicht). Dann
    /// stehen Stimmung, Saiten, Scale, Frets und Fretless gesperrt da, mit dem Kern als Quelle; Capo und String choice
    /// bleiben frei, der Tremolo arm entfaellt. Die Setter der gesperrten Felder tun dann nichts.
    void setzeVomKern(const QString& kern);
    [[nodiscard]] bool vomKern() const { return !m_vomKern.isEmpty(); }
    [[nodiscard]] const Saitensatz& saiten() const { return m_saiten; }

    /// Was die Auswahl Tuning zeigt: `kKeine` (None), `kEigene` (Custom) oder
    /// der Platz in `stimmungsvorlagen()`.
    static constexpr int kKeine = -1;
    static constexpr int kEigene = -2;
    [[nodiscard]] int vorlagePlatz() const;

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    /// Eine Vorlage waehlen: ihre Toene und ihre Mensur; Capo und String
    /// choice bleiben. `kKeine` = kein Saiteninstrument.
    void waehleVorlage(int platz);
    /// Strings: so viele Saiten. Mehr = neue oben, je eine Quarte ueber der
    /// hoechsten bisher; weniger = die obersten fallen weg.
    void setzeAnzahl(int anzahl);
    /// Den Ton der leeren Saite `saite` (ab 0) setzen.
    void setzeTon(int saite, int hoehe);
    void setzeCapo(int capo);
    void setzeMensur(double mm);
    void setzeWahl(Saitenwahl wahl);
    /// *Fretless* (Stufe 25c, S-L9 a).
    void setzeBundlos(bool bundlos);
    /// *Tremolo arm* (Stufe 28c-2a, SK11 a): an = die Vorgaben (2 nach unten, 1 nach oben),
    /// aus = beide 0. Die Grenzen je Richtung in Halbtoenen; sind beide 0, ist er aus.
    void setzeHebel(bool an);
    void setzeHebelRunter(double ht);
    void setzeHebelHoch(double ht);

Q_SIGNALS:
    void geaendert(const Saitensatz& saiten);

private:
    /// Die Felder nach `m_saiten` stellen, ohne Signale.
    void zeigeFelder();
    /// `m_saiten` in die Grenzen bringen, zeigen, melden.
    void melde();

    Saitensatz m_saiten;
    QString m_vomKern;              ///< der Titel des Kerns, der den Satz gibt (34k-8f); leer = keiner
    QComboBox* m_vorlage = nullptr;
    QLabel* m_kernFeld = nullptr;   ///< „From core: …“ statt der Auswahl Tuning (34k-8f)
    QLabel* m_anzahlName = nullptr;
    QSpinBox* m_anzahl = nullptr;
    std::vector<TonFeld*> m_toene;  ///< `kSaitenMax` Felder; gezeigt so viele, wie es Saiten gibt
    QLabel* m_capoName = nullptr;
    QSpinBox* m_capo = nullptr;
    QLabel* m_mensurName = nullptr;
    QDoubleSpinBox* m_mensur = nullptr;
    QLabel* m_wahlName = nullptr;
    QComboBox* m_wahl = nullptr;
    QLabel* m_buendeName = nullptr;  ///< Frets: die Grenze des Instruments, nur angezeigt (34k-8f)
    QSpinBox* m_buende = nullptr;
    QCheckBox* m_bundlos = nullptr;  ///< Fretless (Stufe 25c)
    QCheckBox* m_hebel = nullptr;    ///< Tremolo arm (Stufe 28c-2a)
    QDoubleSpinBox* m_hebelRunter = nullptr;
    QDoubleSpinBox* m_hebelHoch = nullptr;
};

}  // namespace lumi::loop
