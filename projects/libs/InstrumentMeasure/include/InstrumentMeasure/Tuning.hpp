/**
 * @file Stimmen.hpp
 * @brief Gestimmte Werte und der Bezug des Ausgangs als Werkzeug (Instrumente_IC_Konzept.md IK2-10 a, IK2-11 a;
 *        Stufe 34f-3, S177)
 *
 * **Gestimmte Werte** sind Kurven oder Listen, die ein Werkzeug aus anderen Werten rechnet — etwa f0 und die Fenster des
 * Drucks je Note einer Zunge (IC `ic_stimme_zunge`), die Tafel des Umlauf-Filters der gezupften Saite (ZK1 a, eine Liste). Sie sind Daten in der `.lvinst` mit Belegkraft *Rechnung* und dem Abdruck der
 * Eingaben, aus denen sie gestimmt wurden (`kern::eingabenAbdruck`). Gestimmt wird hier, in der Messung, weil das
 * Stimmen am gerechneten Ton misst (YIN, B2); ein Kern liefert dazu seinen `Stimmer`. Die eingebauten (`stimmer()`)
 * kommen mit ihren Klassen (34g: Klasse 4, 34j: Klasse 10, 34k: Klasse 2).
 *
 * **Der Bezug** (`Parametertafel::bezugWert`) ist eine Zahl der Tafel, die `kern::normiereNachTafel` neu rechnet: an
 * der mittleren Note bei Stufe 0 hat der Ton die Spitze 0,5. Er wird nach dem Stimmen gesetzt (er haengt an den
 * gestimmten Werten) und zaehlt deshalb nicht zu ihrem Abdruck.
 *
 * **Anhalten** (Stufe 31g): mit einem Signal bricht `stimmeUndNormiere` am naechsten Schritt ab (`Abbruch.hpp`: je Ton einer
 * Messung, je Schritt des Optimierers) und laesst die Werte, wie sie waren.
 *
 * Ohne Qt; die Datei liest und schreibt der Aufrufer (`InstrumentTuneTool`, seit 31g der Knopf *Retune* im Creator, IK2-13).
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneCore.hpp"

#include <atomic>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lumi::measure
{

/// Die gestimmten Werte, die ein Stimmer rechnet: je Name der neue Wert — eine Kurve oder (seit 0.6.0, ZK1 a) eine Liste.
using TunedValues = std::vector<std::pair<std::string, core_models::Value>>;

/// Wie ein Kern seine gestimmten Werte rechnet: aus den Werten (nach der Tafel gerichtet) die gestimmten Werte mit den
/// Namen `namen`, in der Reihenfolge der Tafel (KS2 a) — ein gestimmter Wert davor, der nicht in `namen` steht, gilt, wie
/// er in `werte` steht; einer in `namen` wird zuerst neu gestimmt, und die spaeteren nehmen ihn.
struct Tuner
{
    std::string core;
    std::function<TunedValues(const core_models::Factory& factory, const core_models::Values& values, const std::vector<std::string>& names)> tune;
};

/// Die eingebauten Stimmer (IK2-11 a: Klasse 4 `bar` seit 34g, `StabStimmen.hpp`; Klasse 10 in 34j, Klasse 2 in 34k).
[[nodiscard]] const std::vector<Tuner>& tuners();

/// Der Stimmer eines Kerns in `liste`, oder `nullptr`.
[[nodiscard]] const Tuner* tunerFor(const std::vector<Tuner>& list, std::string_view core);

/// Was `stimmeUndNormiere` getan hat.
struct TuningReport
{
    std::vector<std::string> tuned;  ///< die neu gestimmten Werte
    bool withReference = false;              ///< der Kern traegt einen Bezug
    double referenceBefore = 0.0, reference = 0.0;
    std::vector<std::string> errorText;
    bool cancelled = false;  ///< das Signal stand: `werte` sind unveraendert, die uebrigen Felder leer
    [[nodiscard]] bool changed() const { return !tuned.empty() || (withReference && reference != referenceBefore); }
};

/// Stimmt die gestimmten Werte von `werte` (die veralteten und die spaeteren, die von einem davon abhaengen — KS2 a;
/// mit `alle` jeden), merkt ihre Abdruecke und setzt
/// danach — mit `bezug` — den Bezug neu. Fehlt einem Kern mit gestimmten Werten sein Stimmer, steht das in `fehler`.
/// Steht waehrenddessen `*abbruch` (nullptr = keines), hoert die Rechnung am naechsten Schritt auf: `abgebrochen`, `werte`
/// wie vorher. Das Signal muss bis zur Rueckkehr leben; ohne es rechnet alles Bit fuer Bit gleich.
[[nodiscard]] TuningReport tuneAndNormalize(const core_models::Factory& factory, const std::vector<Tuner>& list, std::string_view core,
                                             core_models::Values& values, bool all, bool reference,
                                             const std::atomic<bool>* cancel = nullptr);

/// Was an `werte` veraltet ist, ohne zu rechnen: die gestimmten Werte mit fremdem Abdruck (IK2-11 a). Den Bezug prueft
/// `bezugVeraltet` (er muss einen Ton rechnen).
[[nodiscard]] std::vector<std::string> staleValues(const core_models::Factory& factory, std::string_view core, const core_models::Values& values);

/// Der Bezug in `werte` gegen den neu gerechneten: wahr, wenn er abweicht (relativ mehr als `toleranz`). Ein Kern ohne
/// Bezug ist nie veraltet; `neu` (wenn gegeben) bekommt den gerechneten.
[[nodiscard]] bool referenceStale(const core_models::Factory& factory, std::string_view core, const core_models::Values& values, double tolerance = 1e-12,
                                 double* fresh = nullptr);

}  // namespace lumi::messung
