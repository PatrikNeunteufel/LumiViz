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

namespace lumi::messung
{

/// Die gestimmten Werte, die ein Stimmer rechnet: je Name der neue Wert — eine Kurve oder (seit 0.6.0, ZK1 a) eine Liste.
using GestimmteWerte = std::vector<std::pair<std::string, core_models::Value>>;

/// Wie ein Kern seine gestimmten Werte rechnet: aus den Werten (nach der Tafel gerichtet) die gestimmten Werte mit den
/// Namen `namen`, in der Reihenfolge der Tafel (KS2 a) — ein gestimmter Wert davor, der nicht in `namen` steht, gilt, wie
/// er in `werte` steht; einer in `namen` wird zuerst neu gestimmt, und die spaeteren nehmen ihn.
struct Stimmer
{
    std::string kern;
    std::function<GestimmteWerte(const core_models::Factory& fabrik, const core_models::Values& werte, const std::vector<std::string>& namen)> stimme;
};

/// Die eingebauten Stimmer (IK2-11 a: Klasse 4 `bar` seit 34g, `StabStimmen.hpp`; Klasse 10 in 34j, Klasse 2 in 34k).
[[nodiscard]] const std::vector<Stimmer>& stimmer();

/// Der Stimmer eines Kerns in `liste`, oder `nullptr`.
[[nodiscard]] const Stimmer* stimmerFuer(const std::vector<Stimmer>& liste, std::string_view kern);

/// Was `stimmeUndNormiere` getan hat.
struct StimmBericht
{
    std::vector<std::string> gestimmt;  ///< die neu gestimmten Werte
    bool mitBezug = false;              ///< der Kern traegt einen Bezug
    double bezugVorher = 0.0, bezug = 0.0;
    std::vector<std::string> fehler;
    bool abgebrochen = false;  ///< das Signal stand: `werte` sind unveraendert, die uebrigen Felder leer
    [[nodiscard]] bool geaendert() const { return !gestimmt.empty() || (mitBezug && bezug != bezugVorher); }
};

/// Stimmt die gestimmten Werte von `werte` (die veralteten und die spaeteren, die von einem davon abhaengen — KS2 a;
/// mit `alle` jeden), merkt ihre Abdruecke und setzt
/// danach — mit `bezug` — den Bezug neu. Fehlt einem Kern mit gestimmten Werten sein Stimmer, steht das in `fehler`.
/// Steht waehrenddessen `*abbruch` (nullptr = keines), hoert die Rechnung am naechsten Schritt auf: `abgebrochen`, `werte`
/// wie vorher. Das Signal muss bis zur Rueckkehr leben; ohne es rechnet alles Bit fuer Bit gleich.
[[nodiscard]] StimmBericht stimmeUndNormiere(const core_models::Factory& fabrik, const std::vector<Stimmer>& liste, std::string_view kern,
                                             core_models::Values& werte, bool alle, bool bezug,
                                             const std::atomic<bool>* abbruch = nullptr);

/// Was an `werte` veraltet ist, ohne zu rechnen: die gestimmten Werte mit fremdem Abdruck (IK2-11 a). Den Bezug prueft
/// `bezugVeraltet` (er muss einen Ton rechnen).
[[nodiscard]] std::vector<std::string> veralteteWerte(const core_models::Factory& fabrik, std::string_view kern, const core_models::Values& werte);

/// Der Bezug in `werte` gegen den neu gerechneten: wahr, wenn er abweicht (relativ mehr als `toleranz`). Ein Kern ohne
/// Bezug ist nie veraltet; `neu` (wenn gegeben) bekommt den gerechneten.
[[nodiscard]] bool bezugVeraltet(const core_models::Factory& fabrik, std::string_view kern, const core_models::Values& werte, double toleranz = 1e-12,
                                 double* neu = nullptr);

}  // namespace lumi::messung
