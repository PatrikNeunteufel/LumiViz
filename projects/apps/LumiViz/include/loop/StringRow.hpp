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
class ToneField : public QSpinBox
{
    Q_OBJECT

public:
    explicit ToneField(QWidget* parent = nullptr);
    /// Die Tonhoehe zu einem Namen („E2", „C#4", „Bb3", auch klein); -1 = keiner.
    [[nodiscard]] static int pitchFrom(const QString& text);

protected:
    [[nodiscard]] QString textFromValue(int value) const override;
    [[nodiscard]] int valueFromText(const QString& text) const override;
    [[nodiscard]] QValidator::State validate(QString& text, int& pos) const override;
};

class StringRow : public QWidget
{
    Q_OBJECT

public:
    explicit StringRow(QWidget* parent = nullptr);

    /// Diesen Saitensatz zeigen — ohne `geaendert`.
    void showState(const StringSet& strings);
    /// Seit 34k-8f (ZG2 a, Skizze gebilligt S240): der Satz kommt aus dem Kern `kern` (sein Titel; leer = nicht). Dann
    /// stehen Stimmung, Saiten, Scale, Frets und Fretless gesperrt da, mit dem Kern als Quelle; Capo und String choice
    /// bleiben frei, der Tremolo arm entfaellt. Die Setter der gesperrten Felder tun dann nichts.
    void setFromCore(const QString& core);
    [[nodiscard]] bool fromCore() const { return !m_fromCore.isEmpty(); }
    [[nodiscard]] const StringSet& strings() const { return m_strings; }

    /// Was die Auswahl Tuning zeigt: `kKeine` (None), `kEigene` (Custom) oder
    /// der Platz in `stimmungsvorlagen()`.
    static constexpr int kNone = -1;
    static constexpr int kOwn = -2;
    [[nodiscard]] int templateSlot() const;

    // --- was die Bedienelemente ausloesen (auch fuer Tests) -------------------
    /// Eine Vorlage waehlen: ihre Toene und ihre Mensur; Capo und String
    /// choice bleiben. `kKeine` = kein Saiteninstrument.
    void selectTemplate(int slot);
    /// Strings: so viele Saiten. Mehr = neue oben, je eine Quarte ueber der
    /// hoechsten bisher; weniger = die obersten fallen weg.
    void setCount(int count);
    /// Den Ton der leeren Saite `saite` (ab 0) setzen.
    void setTone(int stringIndex, int height);
    void setCapo(int capo);
    void setScaleLength(double mm);
    void setChoice(StringChoice choice);
    /// *Fretless* (Stufe 25c, S-L9 a).
    void setFretless(bool fretless);
    /// *Tremolo arm* (Stufe 28c-2a, SK11 a): an = die Vorgaben (2 nach unten, 1 nach oben),
    /// aus = beide 0. Die Grenzen je Richtung in Halbtoenen; sind beide 0, ist er aus.
    void setTremoloArm(bool an);
    void setTremoloArmDown(double ht);
    void setTremoloArmUp(double ht);

Q_SIGNALS:
    void changed(const StringSet& strings);

private:
    /// Die Felder nach `m_saiten` stellen, ohne Signale.
    void showFields();
    /// `m_saiten` in die Grenzen bringen, zeigen, melden.
    void notify();

    StringSet m_strings;
    QString m_fromCore;              ///< der Titel des Kerns, der den Satz gibt (34k-8f); leer = keiner
    QComboBox* m_template = nullptr;
    QLabel* m_coreField = nullptr;   ///< „From core: …“ statt der Auswahl Tuning (34k-8f)
    QLabel* m_countName = nullptr;
    QSpinBox* m_count = nullptr;
    std::vector<ToneField*> m_tones;  ///< `kSaitenMax` Felder; gezeigt so viele, wie es Saiten gibt
    QLabel* m_capoName = nullptr;
    QSpinBox* m_capo = nullptr;
    QLabel* m_scaleLengthName = nullptr;
    QDoubleSpinBox* m_scaleLength = nullptr;
    QLabel* m_choiceName = nullptr;
    QComboBox* m_selection = nullptr;
    QLabel* m_fretsName = nullptr;  ///< Frets: die Grenze des Instruments, nur angezeigt (34k-8f)
    QSpinBox* m_frets = nullptr;
    QCheckBox* m_fretless = nullptr;  ///< Fretless (Stufe 25c)
    QCheckBox* m_tremoloArm = nullptr;    ///< Tremolo arm (Stufe 28c-2a)
    QDoubleSpinBox* m_tremoloArmDown = nullptr;
    QDoubleSpinBox* m_tremoloArmUp = nullptr;
};

}  // namespace lumi::loop
