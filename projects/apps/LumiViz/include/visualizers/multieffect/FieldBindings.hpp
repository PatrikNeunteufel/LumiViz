/**
 ****************************************************************************************
 * @file   FieldBindings.hpp
 * @brief  Feldtabelle: jedes skalare Knotenfeld mit Skriptname, Art, Bereich, Klasse
 *
 * @details
 * Block F, Stufe F1 (docs/visuals/Feldsteuerung_Konzept.md): die EINE
 * Adressierung der skalaren Felder (Zahl, Schalter, Aufzaehlung, Farbe) aller
 * `…Params`-Structs — Grundlage fuer den generischen Skript-Laeufer (F2), die
 * Modulation ohne Formel (F4), Referenz/Highlighter (F5) und spaeter MIDI/OSC.
 *
 * Die Tabelle wird **erzeugt** (`FieldBindings.cpp`), nicht von Hand gepflegt:
 *
 * @code
 * python asset/calibration/fields/harvest_field_docs.py
 * @endcode
 *
 * Quelle sind Inventar (welche Felder), Panel (Art, Bereich) und eine kleine
 * Klassen-/Alias-Liste im Ernter. Jeder Eintrag greift ueber
 * `std::get<XParams>(p).feld` zu — ein umbenanntes oder geloeschtes Feld ist
 * damit ein **Compilerfehler**, kein stilles Loch.
 *
 * Namen (Entscheid E2a): `name` = JSON-Feldname klein (wie in den
 * Preset-Dateien); Farben als `<name>_r/_g/_b` (0..1, der Laeufer zerlegt).
 * Bisherige abweichende Skriptnamen (`cx`, `rot`, `n`, `life` …) bleiben als
 * `alias` gueltig — mit eigener Skala, wo der alte Name anders skaliert war
 * (`alphain` = `inAdjustAlpha / 255`).
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include <vector>

namespace lumi::multieffect::fieldtable
{

/// Art des Feldes — bestimmt die Typpflege beim Zurueckschreiben (F2).
enum class Art : std::uint8_t
{
    Integer,     ///< gerundet
    Decimal,
    Switch,     ///< >= 0.5 = an
    Enumeration,  ///< gerundet, geklemmt auf lo..hi
    Color         ///< 0x00RRGGBB; im Skript als <name>_r/_g/_b
};

/// Wie teuer eine Aenderung ist (Entscheid E3a, S84 um den Beat-Slot erweitert).
enum class FieldClass : std::uint8_t
{
    Live,      ///< jeden Frame lesbar, keine Folgekosten
    Structure,  ///< Aenderung baut neu auf (Puffer, Mesh, Raster) — nicht aus dem Frame-Slot
    State    ///< Aenderung setzt Laufzeitzustand neu (Startwert) — billig, aber sichtbar
};

/// Wer das Parameter-Skript des Knotens heute faehrt.
enum class Carrier : std::uint8_t
{
    ParamScript,  ///< `runParamScript` im Renderer (Strang D) — F2 uebernimmt
    OwnHost,  ///< eigener Skript-Host (Fraktale, 3D …) — Stufe F2b
    None        ///< kein Parameter-Skript
};

struct Field
{
    std::string_view field;   ///< JSON-Feldname (wie im Inventar/Preset)
    std::string_view name;   ///< Skriptname (klein)
    std::string_view alias;  ///< bisheriger abweichender Skriptname, "" = keiner
    double aliasScale;       ///< Skriptwert unter `alias` = Feldwert * aliasSkala
    Art art;
    FieldClass fieldClass;
    double lo;               ///< Bereich aus dem Panel; NaN = keiner bekannt
    double hi;
    double (*read)(const EffectParams&);
    void (*write)(EffectParams&, double);
};

struct Type
{
    std::string_view typeKey;  ///< wie `effectTypeKey()`
    Carrier carrier;
    std::vector<Field> fields;
};

/// Tabelle des Knotentyps mit Varianten-Index `index`; nullptr = kein Eintrag.
[[nodiscard]] const Type* type(std::size_t index);

/// Tabelle des Typs, den `p` gerade traegt; nullptr = kein Eintrag.
[[nodiscard]] inline const Type* type(const EffectParams& p) { return type(p.index()); }

/// Alle Typen mit Eintraegen (fuer Tests, Referenz).
[[nodiscard]] const std::vector<const Type*>& all();

/// Block F (F2b, S85): Skriptnamen eines Tabellenfelds, die in einem EIGENEN
/// Skript-Host dem Renderer gehoeren — Punkt-Ausgaben, die wie ein Feld
/// heissen (SuperScope 3D `size` je Punkt), oder Eingaben, die der Renderer
/// vor dem Skript festlegt (Terrain 3D `res`/`resolution`: Raster und
/// megabuf-Spiegel entstehen vor dem Lauf). Die Tabelle speist sie nicht ein,
/// liest sie nicht zurueck, und die Referenz fuehrt sie nicht als Feld.
[[nodiscard]] inline bool rendererOwned(std::string_view typeKey, std::string_view name)
{
    // dynamicMovement (S86): das Gitter steht vor dem Skript (`xres`/`yres`),
    // und `blend` fuehren 18 Presets der Sammlung als eigene Variable.
    return (typeKey == "superScope3d" && name == "size") ||
           (typeKey == "terrain3d" && (name == "res" || name == "resolution")) ||
           (typeKey == "dynamicMovement" &&
            (name == "xres" || name == "yres" || name == "blend"));
}

/// Block F, F4c (S86, Entscheid 1c a): Typen OHNE Skripttraeger, deren Renderer
/// trotzdem auf der Frame-Kopie laeuft — je Typ einzeln geoeffnet, sobald der
/// Bildvergleich ohne Modulation bitgleich ist. Zu bleiben hostSwitcher
/// (laeuft vor dem Frame in `runHostSwitchers`, nicht ueber `renderNode`) und
/// renderScale (`divisor` wird vor dem Frame aus der Kette gelesen und baut
/// die Puffer um); movement hat kein Live-Zahlfeld.
[[nodiscard]] inline bool modulationWithoutCarrier(std::string_view typeKey)
{
    // SuperScope, Effect List, Dynamic Movement, Host-Gruppe, Host Switcher,
    // Text und AVI tragen seit S86 einen Skripttraeger und brauchen diese
    // Ausnahme nicht mehr.
    return typeKey == "debugBars";
}

/// Block F, F4 (S85, Entscheid 1a/1b): modulierbar sind die Live-Zahlfelder
/// (Kommazahl, Ganzzahl) der Typen mit Parameter-Skript oder eigenem Host,
/// seit F4c auch der geoeffneten Typen ohne Traeger (`modulationOhneTraeger`) —
/// seit F4b (S86) auch die Live-Farbfelder (Helligkeit, Farbton oder ein
/// Kanal, `ModZiel`) — keine Schalter, Aufzaehlungen, Strukturfelder, keine
/// Renderer-eigenen Namen. SSOT fuer Laufzeit, „~"-Knopf und Tests.
[[nodiscard]] inline bool canModulate(const Type& t, const Field& f)
{
    return (t.carrier != Carrier::None || modulationWithoutCarrier(t.typeKey)) &&
           f.fieldClass == FieldClass::Live &&
           (f.art == Art::Decimal || f.art == Art::Integer || f.art == Art::Color) &&
           !rendererOwned(t.typeKey, f.name);
}

/// Feld eines Typs nach seinem JSON-Namen (wie in der Datei); nullptr = keins.
[[nodiscard]] inline const Field* fieldByJson(const Type& t, std::string_view json)
{
    for (const Field& f : t.fields)
        if (f.field == json) return &f;
    return nullptr;
}

// --- Typpflege: Feldwert <-> double ------------------------------------------

template <typename F>
[[nodiscard]] double read(const F& x)
{
    if constexpr (std::is_enum_v<F>)
        return static_cast<double>(static_cast<std::underlying_type_t<F>>(x));
    else
        return static_cast<double>(x);
}

/// Ganzzahl aus einem Skriptwert: ABGESCHNITTEN Richtung 0, wie `(int)` in
/// EEL/AVS und wie die Renderer vor der F2-Migration (Entscheid Patrik S85).
/// Nicht-endliche Werte lassen das Feld stehen; zu grosse werden begrenzt.
template <typename I>
[[nodiscard]] bool integer(double v, I& out)
{
    if (!std::isfinite(v)) return false;
    const double lo = static_cast<double>(std::numeric_limits<I>::lowest());
    const double hi = static_cast<double>(std::numeric_limits<I>::max());
    out = static_cast<I>(std::clamp(std::trunc(v), lo, hi));
    return true;
}

template <typename F>
void set(F& x, double v)
{
    if constexpr (std::is_same_v<F, bool>)
    {
        x = v >= 0.5;
    }
    else if constexpr (std::is_enum_v<F>)
    {
        std::underlying_type_t<F> u{};
        if (integer(v, u)) x = static_cast<F>(u);
    }
    else if constexpr (std::is_integral_v<F>)
    {
        F u{};
        if (integer(v, u)) x = u;
    }
    else
    {
        x = static_cast<F>(v);
    }
}

}  // namespace lumi::multieffect::feldtabelle
