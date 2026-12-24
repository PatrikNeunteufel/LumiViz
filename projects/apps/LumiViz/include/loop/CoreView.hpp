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

class KernKurvenEditor;

/// Eine Kurve je Note als kleine Form: ueber den Tastenumfang, zwischen ihrem kleinsten und groessten Wert; eigene
/// Werte einzelner Tasten als Punkte.
class KernKurvenBild : public QWidget
{
    Q_OBJECT

public:
    explicit KernKurvenBild(QWidget* parent = nullptr);
    void setze(const core_models::Curve& kurve, core_models::Scale skala, int noteMin, int noteMax);
    /// Die Werte, wie gezeichnet: je Note des Umfangs einer (fuer Tests).
    [[nodiscard]] const std::vector<double>& werte() const { return m_werte; }
    /// Mit einem Rahmen: diese Kurve steht im Kurveneditor.
    void setzeGewaehlt(bool an);
    [[nodiscard]] QSize sizeHint() const override { return {120, 22}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<double> m_werte;
    std::vector<int> m_eigene;  ///< Plaetze in `m_werte` mit eigenem Wert
    bool m_gewaehlt = false;
};

class KernAnsicht : public QWidget
{
    Q_OBJECT

public:
    /// Welcher Kasten der Zeile *Signal path* gewaehlt ist.
    enum class Teil
    {
        Kern,     ///< *Core*: die Tafel
        Koerper,  ///< *Body*: der Koerper an der Schicht
    };

    explicit KernAnsicht(QWidget* parent = nullptr);

    /// Diese Schicht zeigen (eine Kern-Schicht; sonst bleibt die Ansicht leer).
    void zeige(const Schicht& schicht, Teil teil);

    /// Womit *Reset curve* und der Beleg verglichen werden (31g): die Schicht, wie geoeffnet oder zuletzt gespeichert;
    /// ohne sie die Vorgaben der Tafel.
    void setzeVorlage(std::optional<Schicht> vorlage);
    /// Der Kurveneditor mit Titel, Herkunft und *Reset curve*: steht unter der Ansicht, bis ihn der Creator rechts
    /// einbaut; er zeigt ihn, solange *Core* zu sehen ist (`kurveOffen`).
    [[nodiscard]] QWidget* kurvenFeld() const { return m_kurvenFeld; }
    [[nodiscard]] bool kurveOffen() const;
    /// *Retune* laeuft (der Knopf heisst *Cancel*), dazu eine Meldung; leer = die uebliche. Mit einer Meldung im Lauf ist der
    /// Knopf grau: *Cancel* ist gedrueckt.
    void setzeStimmung(bool laeuft, const QString& meldung = {});

    /// Der Schluessel, den ein von Hand gesetzter Wert statt seiner Quellen traegt (31g).
    static constexpr const char* kVonHand = "user";
    /// Einen Wert einer Kern-Schicht von Hand setzen: mit dem Beleg *Set by you* — oder, gleicht er dem der Vorlage, mit
    /// deren Beleg. Ein Umfang bleibt richtig herum.
    static void setzeVonHand(Schicht& schicht, const QString& name, core_models::Value wert, const Schicht* vorlage);

    /// Der Titel des Kerns (aus der Tafel; der Name, wenn es ihn nicht gibt).
    [[nodiscard]] static QString kernTitel(const Schicht& schicht);
    /// Wie eine Belegkraft in der Ansicht heisst: *Measured*, *Source*, *Computed*, *Open*.
    [[nodiscard]] static QString belegkraftTitel(core_models::EvidenceLevel belegkraft);
    /// Ob eine Kern-Schicht ungemessen ist (Z2 a, IK2-9): ein klangbestimmender Wert ohne *Measured*.
    [[nodiscard]] static bool ungemessen(const Schicht& schicht);

    // --- fuer Tests ----------------------------------------------------------
    /// Der Kopf, wie er dasteht („Core · Grand piano“).
    [[nodiscard]] QString kopf() const;
    /// Die Zeile darunter (Kern und Tasten; seit 34m-9 mit den spielbaren Tasten, NT1 a).
    [[nodiscard]] QString unterzeile() const;
    /// Je Zeile „<Gruppe> / <Titel>: <Wert> [<Belegkraft>]“ in der Reihenfolge der Ansicht.
    [[nodiscard]] const QStringList& zeilen() const { return m_zeilen; }
    /// Die Gruppen in ihrer Reihenfolge.
    [[nodiscard]] const QStringList& gruppen() const { return m_gruppenNamen; }
    /// Eine Gruppe ein- oder ausklappen (wie ein Klick auf ihre Ueberschrift).
    void setzeGruppeZu(const QString& gruppe, bool zu);
    [[nodiscard]] bool gruppeZu(const QString& gruppe) const { return m_zu.contains(gruppe); }
    /// Ist die Marke *Unmeasured* zu sehen?
    [[nodiscard]] bool markeUngemessen() const;
    /// Die Marke *Unmeasured* im Kopf der Ansicht zeigen (Vorgabe: ja). Der Creator schaltet sie ab — dort steht sie
    /// neben *Type* (§6a 2).
    void setzeMarkeHier(bool an);
    /// 34m-10h-4: der Regler eines einstellbaren Werts (0 … `kReglerSchritte`); `nullptr` = keiner.
    [[nodiscard]] QSlider* reglerVon(const QString& name) const;
    static constexpr int kReglerSchritte = 1000;
    /// 31g: die Kurve im Kurveneditor (ihr Name in der Tafel; leer = keine) und das Feld selbst.
    void waehleKurve(const QString& name);
    [[nodiscard]] const QString& gewaehlteKurve() const { return m_kurve; }
    /// CK2 a: eine zweite Kurve blass dahinter (Ctrl+Klick auf ihre Zeile; dieselbe noch einmal nimmt sie weg).
    void vergleicheKurve(const QString& name);
    [[nodiscard]] const QString& vergleichsKurve() const { return m_vergleich; }
    [[nodiscard]] KernKurvenEditor* kurvenEditor() const { return m_editor; }
    /// Der Hinweis zu den gestimmten Werten; leer = nichts zu sagen.
    [[nodiscard]] QString stimmHinweis() const;

Q_SIGNALS:
    /// Ein Bedienteil steht auf einem neuen Wert (von der Art der Tafel); *Defaults* meldet jeden Wert seiner Gruppe.
    void wertGeaendert(const QString& name, const lumi::core_models::Value& wert);
    /// Der Koerper ist gewaehlt: `lib:<name>` oder leer.
    void koerperGeaendert(const QString& verweis);
    /// *Retune* ist gedrueckt — oder, solange es laeuft, *Cancel*.
    void stimmenVerlangt();
    void stimmenAbbrechen();

protected:
    /// Das Mausrad rollt die Ansicht, es verstellt kein Bedienteil; ein Klick in eine Zeile mit Kurve waehlt sie, mit
    /// Ctrl kommt sie zum Vergleich dahinter.
    bool eventFilter(QObject* objekt, QEvent* ereignis) override;

private:
    void baue();
    /// Die Werte aller Zeilen, ohne neu zu bauen (ein Bedienteil, das gerade meldet, bleibt).
    void zeigeWerte();
    void zeigeKopf();
    void zeigeKoerper();
    void zeigeKurve();
    void zeigeStimmung();
    /// *Edit...* einer Liste: eine Tabelle, je Eintrag eine Zeile, je Feld eine Spalte.
    void bearbeiteListe(const core_models::ParameterSpec& angabe);
    /// Der Wert der Vorlage oder die Vorgabe der Tafel.
    [[nodiscard]] const core_models::Value* vorlageWert(const core_models::ParameterSpec& angabe) const;
    struct Stellwert
    {
        QSlider* schieber = nullptr;
        QSpinBox* zahl = nullptr;
        QComboBox* wahl = nullptr;
        QCheckBox* haken = nullptr;
        KernKurvenBild* bild = nullptr;
        QLabel* name = nullptr;
        QLabel* wert = nullptr;
        QLabel* marke = nullptr;
        qsizetype zeile = 0;  ///< in `m_zeilen`
    };
    QHash<QString, Stellwert> m_stellwerte;
    std::optional<Schicht> m_vorlage;
    QString m_kurve;          ///< die Kurve im Editor
    QString m_vergleich;      ///< die zweite, blass dahinter; leer = keine
    bool m_stimmtGerade = false;
    QString m_stimmMeldung;
    QSet<QString> m_gefaltet;  ///< Kerne, deren uebrige Gruppen schon einmal eingeklappt wurden

    bool m_markeHier = true;
    Schicht m_schicht;
    Teil m_teil = Teil::Kern;
    QSet<QString> m_zu;  ///< eingeklappte Gruppen (gilt fuer jede Schicht, solange das Fenster lebt)
    QStringList m_zeilen;
    QStringList m_gruppenNamen;

    QLabel* m_kopf = nullptr;
    QLabel* m_unterzeile = nullptr;
    QLabel* m_ungemessen = nullptr;
    QLabel* m_hinweis = nullptr;
    QWidget* m_stimmZeile = nullptr;
    QLabel* m_stimmText = nullptr;
    QPushButton* m_stimmKnopf = nullptr;
    QComboBox* m_koerperWahl = nullptr;
    QLabel* m_koerperOrte = nullptr;
    QWidget* m_kurvenFeld = nullptr;
    QLabel* m_kurvenTitel = nullptr;
    QLabel* m_kurvenHilfe = nullptr;
    QLabel* m_kurvenHerkunft = nullptr;
    QPushButton* m_kurveZurueck = nullptr;
    KernKurvenEditor* m_editor = nullptr;
    QScrollArea* m_rollen = nullptr;
    QWidget* m_inhalt = nullptr;
    QGridLayout* m_gitter = nullptr;
};

}  // namespace lumi::loop
