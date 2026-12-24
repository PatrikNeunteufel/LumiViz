/**
 * @file Parametertafel.hpp
 * @brief InstrumentCore: die Parametertafel eines Kerns und seine Werte — reine Daten, ohne Qt
 *        (Instrumente_IC_Konzept.md IK2-4 a, IK2-9, IK2-11 a, §6a CK1 a)
 *
 * Jeder Kern meldet ueber die Fabrik eine **Tafel**: je Wert Name, Titel, **Gruppe**, Reihenfolge (die der Tafel),
 * **Art** (Zahl, Ganzzahl, Wahl aus Namen, Schalter, Kurve je Note, Liste von Eintraegen), **Darstellung** (Regler,
 * Auswahl, Haken, Kurve, Dialog), Einheit, Grenzen, Vorgabe, Skala der Kurve, Belegkraft und Herkunft der Vorgabe;
 * je Kern Tastenumfang, Fassung der Rechnung und die gestimmten Werte mit ihren Abhaengigkeiten. Die App liest und
 * schreibt die Werte allgemein nach der Tafel (`coreParams` in der `.lvinst`, Fassung 21, 34d) — kein Code je Klasse.
 *
 * **Werte** sind eine geordnete Liste aus Name und `Wert`. `richteWerte` bringt sie in die Grenzen der Tafel und meldet
 * alles, was fehlt oder nicht passt — ein fehlender Wert ist ein Fehler, kein stiller Ersatz (IK2-11 a: „Fehlt ein
 * gestimmter Wert, meldet das Laden einen Fehler“; alle Werte werden immer geschrieben, IK2-4 a).
 *
 * **Gestimmte Werte** (IK2-11 a) sind Kurven mit Belegkraft *Rechnung*; zu jedem merken die Werte den Abdruck der
 * Eingaben, aus denen er gestimmt wurde (`gestimmtAus`). `veralteteGestimmte` vergleicht ihn mit dem heutigen, ohne
 * zu rechnen. Ein gestimmter Wert darf von gestimmten Werten abhaengen, die vor ihm in der Tafel stehen (KS2 a, 34g-2:
 * die Fenster des Bogens haengen am gestimmten Pegel des Resonators); gestimmt wird in der Reihenfolge der Tafel.
 *
 * **Tastenumfang** (KS1 a, 34g-2): ein Kern kann vielen Instrumenten dienen; nennt die Tafel `umfangVon`/`umfangBis`,
 * traegt jedes Instrument seinen Umfang als zwei Ganzzahl-Werte (`tastenumfang`).
 *
 * **Ungemessen** (IK2-9, Folgerung S173): ein Instrument ist ungemessen, solange ein klangbestimmender Wert keine
 * Belegkraft *Gemessen* traegt (`ungemessen`) — nicht von Hand gesetzt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace lumi::core_models
{

struct Values;

/// Eine Liste von Eintraegen (Choere, Felle, Stegmoden …), jeder mit den Feldern seiner Angabe.
struct List
{
    std::vector<Values> entries;

    [[nodiscard]] bool operator==(const List& o) const;
};

/// Ein Wert: Zahl, Ganzzahl, Schalter, Wahl (Name), Kurve je Note, Liste.
using Value = std::variant<double, std::int64_t, bool, std::string, Curve, List>;

/// Je Name eines Werts die Schluessel seiner Quellen im Register (`asset/loop/instrument_quellen.json`, QM1 a).
using SourcesPerValue = std::vector<std::pair<std::string, std::vector<std::string>>>;

/// Die Werte eines Instruments (oder eines Eintrags einer Liste), in der Reihenfolge, in der sie gesetzt wurden.
struct Values
{
    std::vector<std::pair<std::string, Value>> fields;
    /// je gestimmtem Wert der Abdruck der Eingaben, aus denen er gestimmt wurde (IK2-11 a)
    std::vector<std::pair<std::string, std::string>> tunedFrom;
    /// QM1 a (34h, S180): die Quellen je Wert, der keine Kurve ist (Zahl, Ganzzahl, Schalter, Wahl, Liste als Ganzes) —
    /// eine Kurve traegt ihre eigenen (`Kurve::quellen`). Nur an den Werten eines Instruments, nicht an den Eintraegen
    /// einer Liste. Zaehlt nicht zum Vergleich und nicht zum Abdruck (wie die Herkunft einer Kurve).
    SourcesPerValue sources;

    [[nodiscard]] const Value* find(std::string_view name) const;
    [[nodiscard]] Value* find(std::string_view name);
    /// setzt oder ersetzt
    void set(std::string name, Value value);

    /// Lesen mit Art; fehlt der Name oder hat er eine andere Art: `std::out_of_range`.
    [[nodiscard]] double number(std::string_view name) const;
    [[nodiscard]] std::int64_t integer(std::string_view name) const;
    [[nodiscard]] bool switchValue(std::string_view name) const;
    [[nodiscard]] const std::string& choice(std::string_view name) const;
    [[nodiscard]] const Curve& curve(std::string_view name) const;
    [[nodiscard]] const List& list(std::string_view name) const;

    /// der gemerkte Abdruck eines gestimmten Werts, leer = keiner
    [[nodiscard]] std::string fingerprintOf(std::string_view tuned) const;
    void rememberFingerprint(std::string tuned, std::string fingerprint);

    /// die Quellen eines Werts, `nullptr` = keine genannt
    [[nodiscard]] const std::vector<std::string>* sourcesOf(std::string_view name) const;
    /// setzt oder ersetzt
    void setSources(std::string name, std::vector<std::string> sourceKeys);

    /// gleich heisst: dieselben Namen mit denselben Werten in derselben Reihenfolge und dieselben Abdruecke (die
    /// Quellen zaehlen nicht, wie die Herkunft einer Kurve, `Kurve::operator==`)
    [[nodiscard]] bool operator==(const Values& o) const;
};

/// Was fuer ein Wert.
enum class ValueKind : int
{
    Number = 0,
    Integer = 1,
    Switch = 2,
    Choice = 3,
    Curve = 4,
    List = 5,
};

/// Wie der Creator einen Wert zeigt (§6a, CK1 a).
enum class Rendering : int
{
    Control = 0,   ///< Zahl, Ganzzahl
    Selection = 1,  ///< Wahl; auch eine Ganzzahl mit wenigen Stufen
    CheckBox = 2,    ///< Schalter (Ausstattung)
    Curve = 3,    ///< Kurve je Note: Zeile mit kleiner Form und Marke der Belegkraft
    Dialog = 4,   ///< Liste: Zeile mit Kurzform und *Edit...*
};

/// Die Darstellung, die zu einer Art gehoert, wenn die Tafel keine andere nennt.
[[nodiscard]] Rendering renderingFor(ValueKind art);

/// Ein Wert der Tafel.
struct ParameterSpec
{
    std::string name;    ///< Schluessel in `coreParams` (camelCase wie die `.lvinst`)
    std::string title;   ///< Beschriftung im Creator (Englisch wie die Oberflaeche)
    std::string group;  ///< eine der `Parametertafel::gruppen`
    ValueKind art = ValueKind::Number;
    Rendering rendering = Rendering::Control;
    std::string unit;
    /// Grenzen: Zahl und Ganzzahl der Wert, Kurve die Werte der Punkte
    double from = 0.0;
    double to = 1.0;
    /// Skala einer Kurve zwischen den Punkten (auch die Skala eines Reglers)
    Scale scale = Scale::Linear;
    /// die Wahlen einer Wahl
    std::vector<std::string> choices;
    /// die Felder je Eintrag einer Liste und ihre Zahl
    std::vector<ParameterSpec> fields;
    std::size_t entriesMin = 0;
    std::size_t entriesMax = 64;
    Value defaultValue = 0.0;
    /// Beleg der Vorgabe (eine Kurve traegt ihren eigenen; hier der fuer Zahl, Wahl, Schalter, Liste)
    EvidenceLevel evidenceLevel = EvidenceLevel::Open;
    std::string origin;
    /// die Schluessel der Quellen der Vorgabe im Register (WZ1 a; eine Kurve traegt ihre eigenen)
    std::vector<std::string> sources;
    /// zaehlt fuer „ungemessen“ (eine Ausstattung oder ein Bezug wie `ausgangBezug` nicht)
    bool definesSound = true;
    /// gestimmt (IK2-11 a): eine Kurve oder (seit 0.8.0, ZK1 a) eine Liste, die ein Werkzeug aus anderen Werten rechnet;
    /// die Vorgabe darf leer sein, ein leerer Wert ist beim Richten ein Fehler; in den Feldern einer Liste ist nichts gestimmt
    bool tuned = false;
    /// woraus ein gestimmter Wert gestimmt wird (Namen der Tafel); leer = aus allen nicht gestimmten und den gestimmten,
    /// die vor ihm in der Tafel stehen (KS2 a: gestimmt wird in der Reihenfolge der Tafel)
    std::vector<std::string> dependsOn;
    /// Seit 0.17.0 (34m-10d-1): geht in den Abdruck gestimmter Werte ein (`eingabenAbdruck`). false fuer Werte, mit denen der
    /// Kern nicht stimmt — die Werte des Zufalls, die nur mit einer Saat wirken (`Tonauftrag::saat`); ihre Aenderung laesst
    /// nichts Gestimmtes veralten
    bool inFingerprint = true;
    /// Seit 0.24.0 (34m-10h-4, XB2 a): der Creator laesst diese Zahl stellen (Regler von `von` bis `bis` auf `skala`); sonst
    /// zeigt er sie nur. Nur fuer Werte, die nichts Gestimmtes veralten lassen (`imAbdruck` false)
    bool adjustable = false;
};

/// Die Tafel eines Kerns.
struct ParameterTable
{
    std::string core;    ///< Name in der Fabrik, `"core"` in der `.lvinst`
    std::string title;   ///< Name im Creator („Core · <Titel>“)
    /// die Fassung der Rechnung des Kerns: geht in den Abdruck gestimmter Werte ein
    int algorithmVersion = 1;
    /// der Tastenumfang (MIDI)
    int noteMin = kNoteMin;
    int noteMax = kNoteMax;
    /// die Gruppen in ihrer Reihenfolge (einklappbar im Creator, nach den Abschnitten der IC-Koepfe)
    std::vector<std::string> groups;
    /// die Werte in ihrer Reihenfolge
    std::vector<ParameterSpec> values;
    /// der Bezug des Ausgangs (IK2-10 a, 34f-3): der Name des Werts (Zahl), den `normiere` setzt — leer, wenn der Kern
    /// keinen traegt (der Fluegel rechnet in `kHammerKraftBezug`). Er zaehlt nicht zum Abdruck gestimmter Werte: er wird
    /// nach dem Stimmen gesetzt und haengt an ihnen
    std::string referenceValue;
    /// so oft rechnet `normiere` (zwei, wenn Teile des Klangs am Bezug haengen, wie die Rauschanteile der Membran)
    int referenceRounds = 1;
    /// der Tastenumfang je Instrument (KS1 a, 34g-2): die Namen zweier Ganzzahl-Werte der Tafel, die den Umfang des
    /// Instruments tragen (ein Kern, viele Instrumente: Marimba 36–96, Glockenspiel 79–108). Leer, wenn der Umfang der
    /// Tafel gilt; sonst sind `noteMin`/`noteMax` der moegliche Umfang, und das Spiel, die Probe des Bezugs und die
    /// Ansicht im Creator folgen dem des Instruments (`tastenumfang`). Die Kurven richten sich nur nach dem der Tafel
    /// (KL4-1 a): ein kleinerer Umfang aendert keinen Klang darin.
    std::string keyRangeFrom;
    std::string keyRangeTo;
};

/// Der Tastenumfang eines Instruments (KS1 a): aus den Werten `umfangVon`/`umfangBis`, auf den Umfang der Tafel
/// geklemmt; der der Tafel, wenn sie keine Namen nennt, ein Wert fehlt oder der Umfang verkehrt ist.
[[nodiscard]] std::pair<int, int> keyRangeOf(const ParameterTable& table, const Values& values);

/// Die Angabe mit diesem Namen, oder `nullptr`.
[[nodiscard]] const ParameterSpec* findSpec(const ParameterTable& table, std::string_view name);

/// Was an einer Tafel nicht stimmt (leer = gut): Name leer oder doppelt, Gruppe nicht gelistet, Vorgabe von anderer
/// Art, Grenzen verkehrt, Vorgabe ausserhalb, Wahl nicht unter den Wahlen, Darstellung passt nicht zur Art, ein
/// gestimmter Wert ist keine Kurve, eine Abhaengigkeit fehlt oder ist ein gestimmter Wert, der nicht vor ihm steht
/// (KS2 a), Tastenumfang verkehrt, die Namen des Umfangs je Instrument sind keine Ganzzahlen der Tafel oder ihre Vorgaben
/// liegen ausserhalb (KS1 a).
[[nodiscard]] std::vector<std::string> checkTable(const ParameterTable& table);

/// Die Werte der Vorgaben (jede Angabe in der Reihenfolge der Tafel), mit den Quellen der Angaben (QM1 a).
[[nodiscard]] Values defaults(const ParameterTable& table);

/// Die Werte in die Tafel richten: in die Reihenfolge der Tafel, Zahlen und Ganzzahlen auf die Grenzen, Kurven mit
/// `richteKurve` auf Grenzen und den Tastenumfang der Tafel (KL4-1 a: der Umfang des Instruments verschiebt keine
/// Stuetzpunkte; eine leere bekommt die Vorgabe — ausser einer gestimmten; ein verkehrter Umfang ist ein Fehler), Listen je
/// Eintrag nach den Feldern. Die Quellen (QM1 a) in die Reihenfolge der Tafel, je Wert ohne Kurve; fehlen sie zu einem
/// Wert, die der Angabe (`ParameterAngabe::quellen`); Quellen zu Kurven, zu unbekannten Namen und an Eintraegen einer
/// Liste fallen weg. Zurueck kommt, was nicht stimmt: ein Wert fehlt, ist unbekannt oder von anderer Art,
/// eine Wahl ist unbekannt, eine Liste hat zu wenige oder zu viele Eintraege, ein gestimmter Wert ist leer. Leer =
/// gut. Ein fehlender Wert wird nicht ersetzt.
[[nodiscard]] std::vector<std::string> sanitizeValues(const ParameterTable& table, Values& values);

/// Ein Wert als Text, Bit fuer Bit eindeutig (Zahlen als hex ihrer 64 Bit) — fuer Abdruecke.
[[nodiscard]] std::string valueAsText(const Value& value);

/// Der Abdruck der Eingaben eines gestimmten Werts (IK2-11 a): SHA-256 ueber Kern, Fassung der Rechnung und die Werte,
/// aus denen er gestimmt wird (`abhaengigVon`, sonst alle nicht gestimmten ausser dem Bezug `bezugWert` und die gestimmten
/// vor ihm, KS2 a — aendert sich ein vorgelagerter gestimmter Wert, veraltet er mit). Leer, wenn `gestimmt` kein
/// gestimmter Wert der Tafel ist.
[[nodiscard]] std::string inputsFingerprint(const ParameterTable& table, const Values& values, std::string_view tuned);

/// Die gestimmten Werte, deren gemerkter Abdruck nicht zum heutigen passt (oder fehlt), in der Reihenfolge der Tafel.
[[nodiscard]] std::vector<std::string> staleTunedValues(const ParameterTable& table, const Values& values);

/// Ungemessen (IK2-9): ein klangbestimmender Wert traegt keine Belegkraft *Gemessen* — eine Kurve ihre eigene, jeder
/// andere die Belegkraft seiner Angabe.
[[nodiscard]] bool isUnmeasured(const ParameterTable& table, const Values& values);

/// Der Name einer Belegkraft, wie sie in der Datei steht (`measured`, `source`, `computed`, `open`), und zurueck.
[[nodiscard]] std::string_view evidenceLevelName(EvidenceLevel evidenceLevel);
[[nodiscard]] bool evidenceLevelFromName(std::string_view name, EvidenceLevel& evidenceLevel);

}  // namespace lumi::kern
