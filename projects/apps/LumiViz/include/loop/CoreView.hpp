/**
 * @file KernAnsicht.hpp
 * @brief Loop: eine Kern-Schicht im Creator ansehen und bearbeiten — Kasten *Core* und *Body* (Instrumente_IC_Konzept.md FU3 a, §6a
 *        CK1 a, CK2 a; Stufe 34d, Bearbeitung Stufe 31g)
 *
 * Kein Code je Kern: alles kommt aus der Parametertafel des Kerns (`kern::kerne().typ(name)->tafel`).
 * - **Core:** Kopf „Core · <Titel>“ mit dem Namen des Kerns und seinem Tastenumfang, die Marke *Unmeasured*
 *   (`kern::ungemessen`), darunter die **Gruppen der Tafel** in ihrer Reihenfolge, einklappbar. Je Wert eine Zeile:
 *   Titel, Wert mit Einheit (eine Kurve als kleine Form ueber den Tastenumfang mit kleinstem und groesstem Wert) und die
 *   Marke der Belegkraft (*Measured*, *Source*, *Computed*, *Open*); die Herkunft steht im Tooltip.
 * - **Body** (FU1 a): der Koerper an der Schicht, den die App mit der Kraft des Kerns faltet — oder „none“.
 *
 * **Bearbeiten** (Stufe 31g; UF12 a, §6a): je Art der Tafel ein Bedienteil — Zahl ein Regler, Ganzzahl ein Zahlenfeld, Wahl
 * eine Liste, Schalter ein Haken, eine Liste von Eintraegen (Choere, Felle) *Edit...* mit einer Tabelle; ein Klick auf eine
 * Kurve oeffnet sie im Kurveneditor (`kurvenFeld`, im Creator rechts).
 * Ein geaenderter Wert verliert seinen Beleg: er heisst *Set by you* und traegt statt der Quellen `kVonHand`, eine Kurve
 * dazu die Belegkraft *Open*; zurueck auf dem Wert der Vorlage (`setzeVorlage`) gilt deren Beleg wieder. Nur angezeigt
 * werden gestimmte Werte und der Bezug des Ausgangs: beide setzt *Retune*.
 * Passen gestimmte Werte nicht mehr zu ihren Eingaben, steht ueber den Gruppen, was sich geaendert hat, und *Retune*.
 *
 * Werte, die die Tafel als einstellbar nennt (`ParameterAngabe::einstellbar`, 34m-10h-4, XB2 a; am Blech *Bound notes*):
 * ihre Gruppe steht oben, dazu *Defaults*; ein Wert ohne Wirkung an diesem Instrument (`KernTyp::ohneWirkung`) steht grau
 * mit dem Grund. Hat ein Kern solche Werte, sind die uebrigen Gruppen zuerst eingeklappt.
 *
 * Kein Ton, keine Audio-Engine.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "loop/Instrument.hpp"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <optional>

class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QSlider;
class QSpinBox;

namespace lumi::loop
{

class CoreCurveEditor;

/// Eine Kurve je Note als kleine Form: ueber den Tastenumfang, zwischen ihrem kleinsten und groessten Wert; eigene
/// Werte einzelner Tasten als Punkte.
class CoreCurveImage : public QWidget
{
    Q_OBJECT

public:
    explicit CoreCurveImage(QWidget* parent = nullptr);
    void set(const core_models::Curve& curve, core_models::Scale scale, int noteMin, int noteMax);
    /// Die Werte, wie gezeichnet: je Note des Umfangs einer (fuer Tests).
    [[nodiscard]] const std::vector<double>& values() const { return m_values; }
    /// Mit einem Rahmen: diese Kurve steht im Kurveneditor.
    void setSelected(bool an);
    [[nodiscard]] QSize sizeHint() const override { return {120, 22}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> m_values;
    std::vector<int> m_own;  ///< Plaetze in `m_werte` mit eigenem Wert
    bool m_selected = false;
};

class CoreView : public QWidget
{
    Q_OBJECT

public:
    /// Welcher Kasten der Zeile *Signal path* gewaehlt ist.
    enum class Part
    {
        Core,     ///< *Core*: die Tafel
        Body,  ///< *Body*: der Koerper an der Schicht
    };

    explicit CoreView(QWidget* parent = nullptr);

    /// Diese Schicht zeigen (eine Kern-Schicht; sonst bleibt die Ansicht leer).
    void showState(const Layer& layer, Part part);

    /// Womit *Reset curve* und der Beleg verglichen werden (31g): die Schicht, wie geoeffnet oder zuletzt gespeichert;
    /// ohne sie die Vorgaben der Tafel.
    void setTemplate(std::optional<Layer> templateValue);
    /// Der Kurveneditor mit Titel, Herkunft und *Reset curve*: steht unter der Ansicht, bis ihn der Creator rechts
    /// einbaut; er zeigt ihn, solange *Core* zu sehen ist (`kurveOffen`).
    [[nodiscard]] QWidget* curveField() const { return m_curveField; }
    [[nodiscard]] bool curveOpen() const;
    /// *Retune* laeuft (der Knopf heisst *Cancel*), dazu eine Meldung; leer = die uebliche. Mit einer Meldung im Lauf ist der
    /// Knopf grau: *Cancel* ist gedrueckt.
    void setTuning(bool running, const QString& message = {});

    /// Der Schluessel, den ein von Hand gesetzter Wert statt seiner Quellen traegt (31g).
    static constexpr const char* kByHand = "user";
    /// Einen Wert einer Kern-Schicht von Hand setzen: mit dem Beleg *Set by you* — oder, gleicht er dem der Vorlage, mit
    /// deren Beleg. Ein Umfang bleibt richtig herum.
    static void setByHand(Layer& layer, const QString& name, core_models::Value value, const Layer* templateValue);

    /// Der Titel des Kerns (aus der Tafel; der Name, wenn es ihn nicht gibt).
    [[nodiscard]] static QString coreTitle(const Layer& layer);
    /// Wie eine Belegkraft in der Ansicht heisst: *Measured*, *Source*, *Computed*, *Open*.
    [[nodiscard]] static QString evidenceLevelTitle(core_models::EvidenceLevel evidenceLevel);
    /// Ob eine Kern-Schicht ungemessen ist (Z2 a, IK2-9): ein klangbestimmender Wert ohne *Measured*.
    [[nodiscard]] static bool isUnmeasured(const Layer& layer);

    // --- fuer Tests ----------------------------------------------------------
    /// Der Kopf, wie er dasteht („Core · Grand piano“).
    [[nodiscard]] QString header() const;
    /// Die Zeile darunter (Kern und Tasten; seit 34m-9 mit den spielbaren Tasten, NT1 a).
    [[nodiscard]] QString subtitle() const;
    /// Je Zeile „<Gruppe> / <Titel>: <Wert> [<Belegkraft>]“ in der Reihenfolge der Ansicht.
    [[nodiscard]] const QStringList& rows() const { return m_rows; }
    /// Die Gruppen in ihrer Reihenfolge.
    [[nodiscard]] const QStringList& groups() const { return m_groupNames; }
    /// Eine Gruppe ein- oder ausklappen (wie ein Klick auf ihre Ueberschrift).
    void setGroupClosed(const QString& group, bool zu);
    [[nodiscard]] bool groupClosed(const QString& group) const { return m_zu.contains(group); }
    /// Ist die Marke *Unmeasured* zu sehen?
    [[nodiscard]] bool unmeasuredMarker() const;
    /// Die Marke *Unmeasured* im Kopf der Ansicht zeigen (Vorgabe: ja). Der Creator schaltet sie ab — dort steht sie
    /// neben *Type* (§6a 2).
    void setMarkerHere(bool an);
    /// 34m-10h-4: der Regler eines einstellbaren Werts (0 … `kReglerSchritte`); `nullptr` = keiner.
    [[nodiscard]] QSlider* sliderOf(const QString& name) const;
    static constexpr int kSliderSteps = 1000;
    /// 31g: die Kurve im Kurveneditor (ihr Name in der Tafel; leer = keine) und das Feld selbst.
    void selectCurve(const QString& name);
    [[nodiscard]] const QString& selectedCurve() const { return m_curve; }
    /// CK2 a: eine zweite Kurve blass dahinter (Ctrl+Klick auf ihre Zeile; dieselbe noch einmal nimmt sie weg).
    void compareCurve(const QString& name);
    [[nodiscard]] const QString& comparisonCurve() const { return m_comparison; }
    [[nodiscard]] CoreCurveEditor* curveEditor() const { return m_editor; }
    /// Der Hinweis zu den gestimmten Werten; leer = nichts zu sagen.
    [[nodiscard]] QString tuningHint() const;

Q_SIGNALS:
    /// Ein Bedienteil steht auf einem neuen Wert (von der Art der Tafel); *Defaults* meldet jeden Wert seiner Gruppe.
    void valueChanged(const QString& name, const lumi::core_models::Value& value);
    /// Der Koerper ist gewaehlt: `lib:<name>` oder leer.
    void bodyChanged(const QString& link);
    /// *Retune* ist gedrueckt — oder, solange es laeuft, *Cancel*.
    void tuningRequested();
    void tuningCancelRequested();

protected:
    /// Das Mausrad rollt die Ansicht, es verstellt kein Bedienteil; ein Klick in eine Zeile mit Kurve waehlt sie, mit
    /// Ctrl kommt sie zum Vergleich dahinter.
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void build();
    /// Die Werte aller Zeilen, ohne neu zu bauen (ein Bedienteil, das gerade meldet, bleibt).
    void showValues();
    void showHeader();
    void showBody();
    void showCurve();
    void showTuning();
    /// *Edit...* einer Liste: eine Tabelle, je Eintrag eine Zeile, je Feld eine Spalte.
    void editList(const core_models::ParameterSpec& spec);
    /// Der Wert der Vorlage oder die Vorgabe der Tafel.
    [[nodiscard]] const core_models::Value* valueInTemplate(const core_models::ParameterSpec& spec) const;
    struct ControlValue
    {
        QSlider* slider = nullptr;
        QSpinBox* number = nullptr;
        QComboBox* choice = nullptr;
        QCheckBox* checkBox = nullptr;
        CoreCurveImage* image = nullptr;
        QLabel* name = nullptr;
        QLabel* value = nullptr;
        QLabel* marker = nullptr;
        qsizetype row = 0;  ///< in `m_zeilen`
    };
    QHash<QString, ControlValue> m_controlValues;
    std::optional<Layer> m_template;
    QString m_curve;          ///< die Kurve im Editor
    QString m_comparison;      ///< die zweite, blass dahinter; leer = keine
    bool m_isTuning = false;
    QString m_tuningMessage;
    QSet<QString> m_folded;  ///< Kerne, deren uebrige Gruppen schon einmal eingeklappt wurden

    bool m_markerHere = true;
    Layer m_layer;
    Part m_part = Part::Core;
    QSet<QString> m_zu;  ///< eingeklappte Gruppen (gilt fuer jede Schicht, solange das Fenster lebt)
    QStringList m_rows;
    QStringList m_groupNames;

    QLabel* m_headPitch = nullptr;
    QLabel* m_subtitle = nullptr;
    QLabel* m_unmeasured = nullptr;
    QLabel* m_hint = nullptr;
    QWidget* m_tuningRow = nullptr;
    QLabel* m_tuningText = nullptr;
    QPushButton* m_tuningButton = nullptr;
    QComboBox* m_bodySelection = nullptr;
    QLabel* m_bodyPlaces = nullptr;
    QWidget* m_curveField = nullptr;
    QLabel* m_curveTitle = nullptr;
    QLabel* m_curveHelp = nullptr;
    QLabel* m_curveOrigin = nullptr;
    QPushButton* m_curveReset = nullptr;
    CoreCurveEditor* m_editor = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QWidget* m_content = nullptr;
    QGridLayout* m_grid = nullptr;
};

}  // namespace lumi::loop
