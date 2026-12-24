/**
 * @file AppAktionen.hpp
 * @brief Sichttest-Steuerung: die Aktionen, die nicht dem Composer gehoeren —
 *        Panels, Karaoke-Ebene, Playlist und Player
 *        (docs/ui/Composer_Konzept.md §12.2 Naht N20)
 *
 * Jede Aktion ist eine Funktion, die sich auch ohne Tester rufen laesst.
 * Keine oeffnet einen Dialog.
 *
 * Threads: GUI-Thread.
 *
 * Rueckbau (Konzept §12): Teil von `include/sichttest` / `src/sichttest`.
 */
#pragma once

#include "sichttest/Connection.hpp"

#include <QJsonObject>
#include <QString>

class VisualizerWidget;

namespace lumi::sichttest
{

namespace appaction
{

/// `panel_zeigen name=<Kennung oder Titel>` — ein Panel oeffnen und nach vorn
/// holen (`composer`, `karaoke`, `player`, `playlist` … oder der Titel, wie er
/// im Programm steht, etwa „Effect Chain"). Gross und klein spielt keine Rolle.
[[nodiscard]] Result showPanel(const QJsonObject& arguments);
/// `preset_laden datei=<pfad>` — ein Preset (`.avs`, `.milk`, `.lvfx`,
/// `.lvfx2`) in die Effektkette laden, ueber den Ladeweg seiner Endung und
/// ohne Rueckfrage zur ungespeicherten Kette (Schalter `FragtNach`; Naht N24).
/// Die Aktion gibt den Auftrag ab: scheitert das Laden selbst, meldet LumiViz
/// das wie immer in einem eigenen Dialog — die Antwort an den Tester sagt es nicht.
[[nodiscard]] Result loadPreset(VisualizerWidget& window, const QString& root,
                                   const QJsonObject& arguments);
/// `karaoke an|aus` — der Schalter Karaoke on (derselbe wie im Panel Karaoke,
/// in View → Karaoke und auf Ctrl+K).
[[nodiscard]] Result karaoke(VisualizerWidget& window, const QJsonObject& arguments);
/// `karaoke_laden datei=<pfad>` — ein Karaoke-Preset (`.lvkar`) ohne Dialog in
/// die Karaoke-Ebene laden und sie einschalten. Ungespeichertes der Ebene geht
/// ohne Rueckfrage verloren (Schalter `FragtNach`).
[[nodiscard]] Result loadKaraoke(VisualizerWidget& window, const QString& root,
                                    const QJsonObject& arguments);
/// `titel_laden datei=<pfad> [spielen=ja]` — einen Titel in die Playlist
/// legen (steht er schon dort, bleibt es bei dem einen Eintrag) und auf
/// Wunsch abspielen.
[[nodiscard]] Result loadTitle(VisualizerWidget& window, const QString& root,
                                  const QJsonObject& arguments);
/// `player start|pause|stopp` — der Transport des Players. Fuehrt der
/// Composer den Ton, schweigt der Player dabei wie immer.
[[nodiscard]] Result player(VisualizerWidget& window, const QJsonObject& arguments);

}  // namespace appaktion

/// Die Aktionen der App bei der Sichttest-Steuerung anmelden. Vor
/// `Anbindung::verbinde()` rufen.
void registerAppActions(Connector& connector, VisualizerWidget& window);

}  // namespace lumi::sichttest
