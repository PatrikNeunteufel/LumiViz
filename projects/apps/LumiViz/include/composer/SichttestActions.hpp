/**
 * @file SichttestAktionen.hpp
 * @brief Composer: die Aktionen, die der Tester `Sichttest.exe` im Composer
 *        ausloest (docs/ui/Composer_Konzept.md §12.2 Naht N21)
 *
 * Die Sichttest-Listen beginnen jeden Abschnitt mit „Vorbereiten": Load...
 * einer Vorlage, Composer on, Edit, Fit. Diese Handgriffe gibt es hier als
 * Aktionen — jede eine Funktion, die sich auch ohne Tester rufen laesst (so
 * prueft sie `test_ComposerSichttestStart.cpp`).
 *
 * Threads: GUI-Thread. Keine Aktion oeffnet einen Dialog.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`; der
 * Aufruf im Hauptfenster ist Naht N21.
 */
#pragma once

#include "sichttest/Connection.hpp"

#include <QJsonObject>
#include <QString>

class VisualizerWidget;

namespace lumi::composer
{

class ComposerPanel;

namespace sichttestaction
{

/// `komposition_laden datei=<pfad>` — eine `.lvcomp` ohne Dialog laden; eine
/// relative Datei gilt ab `root`. Danach ist der Composer aus, die Stelle
/// steht am Anfang, nichts laeuft (Entscheid Patrik L1: a) — ausser die
/// Einstellung `Sitzung::sichttestSpieltNachLaden` ist an: dann Composer on
/// und Abspielen. Ungespeichertes geht ohne Rueckfrage verloren (der Tester
/// fragt vorher, Schalter `FragtNach`). Bemerkungen des Ladens (ein fehlendes
/// Preset) kommen als Text der Antwort.
[[nodiscard]] lumi::sichttest::Result loadCompositionAction(VisualizerWidget& window,
                                                         const QString& root,
                                                         const QJsonObject& arguments);
/// `composer an|aus` — der Schalter Composer on. Ohne geladene Komposition
/// laesst er sich nicht einschalten.
[[nodiscard]] lumi::sichttest::Result composer(VisualizerWidget& window,
                                                 const QJsonObject& arguments);
/// `edit an|aus` — der Schalter Edit des Panels Composer.
[[nodiscard]] lumi::sichttest::Result edit(VisualizerWidget& window, const QJsonObject& arguments);
/// `fit` — wie der Knopf Fit: die ganze Laenge auf der Breite, die Zeilen in Normalhoehe.
[[nodiscard]] lumi::sichttest::Result fit(VisualizerWidget& window);

/// `komposition_schliessen` — Composer aus und die Komposition aus dem Panel,
/// ohne Rueckfrage (Schalter `FragtNach` und `NurErstlauf`). Ist nichts
/// geladen, ist das erledigt.
[[nodiscard]] lumi::sichttest::Result closeCompositionAction(VisualizerWidget& window);
/// `abspielmarke zeit=<m:ss>` — an eine Stelle springen (auf die Laenge
/// begrenzt); ob die Komposition laeuft, bleibt.
[[nodiscard]] lumi::sichttest::Result playheadAction(VisualizerWidget& window,
                                                     const QJsonObject& arguments);
/// `wiedergabe start|pause|stopp` — der Transport des Composers. `start`
/// schaltet den Composer ein, wenn er aus ist; `stopp` haelt an und springt
/// an den Anfang.
[[nodiscard]] lumi::sichttest::Result playback(VisualizerWidget& window,
                                                   const QJsonObject& arguments);
/// `schleife an|aus` — Loop des Composers (bleibt ueber den Neustart).
[[nodiscard]] lumi::sichttest::Result loop(VisualizerWidget& window,
                                                 const QJsonObject& arguments);
/// `sync_kette an|aus` — Sync on Effect Chain (bleibt ueber den Neustart).
[[nodiscard]] lumi::sichttest::Result syncChain(VisualizerWidget& window,
                                                  const QJsonObject& arguments);

/// Das Panel Composer zu diesem Fenster — im selben Fenster oder abgedockt.
/// nullptr = es gibt keines.
[[nodiscard]] ComposerPanel* panelFor(VisualizerWidget& window);

}  // namespace sichttestaktion

/// Die Aktionen des Composers bei der Sichttest-Steuerung anmelden. Vor
/// `Anbindung::verbinde()` rufen.
void registerSichttestActions(lumi::sichttest::Connector& connector, VisualizerWidget& window);

}  // namespace lumi::composer
