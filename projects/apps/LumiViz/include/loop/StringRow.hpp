/**
 * @file StringRow.hpp
 * @brief Loop: the **Tuning** row of the Instrument Creator — the strings of a
 *        string instrument (docs/audio/Saiten_Konzept.md §4, stage 23e;
 *        sketch approved, Patrik S132: S-U1 a, addendum S-U3 a)
 *
 * From the left: **Tuning** (the template: None, the tunings from
 * `tuningTemplates()`, Custom), **Strings** (1 … `kStringsMax`), per string a
 * field with the tone of the open string, starting with the lowest, **Capo**, **Scale**
 * (the scale length in mm) and **String choice** (the default for new patterns).
 * *None* = no string instrument: the row then shows only the selection.
 * *Custom* cannot be selected — it appears when the tones match no template
 * (the template follows from the tones, `templateOf`). If the row
 * does not fit the width, it wraps.
 *
 * The row holds a copy of the string set; it reports every change with
 * `changed`. No tone, no file.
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

/// A field for a pitch (MIDI 0 … 127) that shows the name: "E2", "C#4".
/// What is typed is a name ("Eb3", "g4") or a number.
class ToneField : public QSpinBox
{
    Q_OBJECT

public:
    explicit ToneField(QWidget* parent = nullptr);
    /// The pitch for a name ("E2", "C#4", "Bb3", lower case too); -1 = none.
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

    /// Show this string set — without `changed`.
    void showState(const StringSet& strings);
    /// Since 34k-8f (ZG2 a, sketch approved S240): the set comes from the core `core` (its title; empty = it does not).
    /// Then tuning, strings, Scale, Frets and Fretless are shown locked, with the core as their source; capo and String
    /// choice stay free, the Tremolo arm is dropped. The setters of the locked fields then do nothing.
    void setFromCore(const QString& core);
    [[nodiscard]] bool fromCore() const { return !m_fromCore.isEmpty(); }
    [[nodiscard]] const StringSet& strings() const { return m_strings; }

    /// What the Tuning selection shows: `kNone` (None), `kOwn` (Custom) or
    /// the slot in `tuningTemplates()`.
    static constexpr int kNone = -1;
    static constexpr int kOwn = -2;
    [[nodiscard]] int templateSlot() const;

    // --- what the controls trigger (also for tests) -------------------
    /// Select a template: its tones and its scale length; capo and String
    /// choice stay. `kNone` = no string instrument.
    void selectTemplate(int slot);
    /// Strings: this many strings. More = new ones at the top, each a fourth above the
    /// highest so far; fewer = the topmost are dropped.
    void setCount(int count);
    /// Set the tone of the open string `stringIndex` (from 0).
    void setTone(int stringIndex, int height);
    void setCapo(int capo);
    void setScaleLength(double mm);
    void setChoice(StringChoice choice);
    /// *Fretless* (stage 25c, S-L9 a).
    void setFretless(bool fretless);
    /// *Tremolo arm* (stage 28c-2a, SK11 a): on = the defaults (2 down, 1 up),
    /// off = both 0. The limits per direction in semitones; if both are 0, it is off.
    void setTremoloArm(bool on);
    void setTremoloArmDown(double ht);
    void setTremoloArmUp(double ht);

Q_SIGNALS:
    void changed(const StringSet& strings);

private:
    /// Set the fields from `m_strings`, without signals.
    void showFields();
    /// Clamp `m_strings` to the limits, show it, report it.
    void notify();

    StringSet m_strings;
    QString m_fromCore;              ///< the title of the core that provides the set (34k-8f); empty = none
    QComboBox* m_template = nullptr;
    QLabel* m_coreField = nullptr;   ///< "From core: …" instead of the Tuning selection (34k-8f)
    QLabel* m_countName = nullptr;
    QSpinBox* m_count = nullptr;
    std::vector<ToneField*> m_tones;  ///< `kStringsMax` fields; as many are shown as there are strings
    QLabel* m_capoName = nullptr;
    QSpinBox* m_capo = nullptr;
    QLabel* m_scaleLengthName = nullptr;
    QDoubleSpinBox* m_scaleLength = nullptr;
    QLabel* m_choiceName = nullptr;
    QComboBox* m_selection = nullptr;
    QLabel* m_fretsName = nullptr;  ///< Frets: the limit of the instrument, display only (34k-8f)
    QSpinBox* m_frets = nullptr;
    QCheckBox* m_fretless = nullptr;  ///< Fretless (stage 25c)
    QCheckBox* m_tremoloArm = nullptr;    ///< Tremolo arm (stage 28c-2a)
    QDoubleSpinBox* m_tremoloArmDown = nullptr;
    QDoubleSpinBox* m_tremoloArmUp = nullptr;
};

}  // namespace lumi::loop
