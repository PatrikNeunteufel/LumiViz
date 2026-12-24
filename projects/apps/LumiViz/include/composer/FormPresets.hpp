/**
 * @file FormPresets.hpp
 * @brief Composer: Kurvenformen als Presets — Blenden und Stuecke, je in
 *        eigenem Ordner (docs/ui/Composer_Konzept.md §9, Stufe C4 Teil 2)
 *
 * Ein Preset ist **eine Pegelform**, ohne Zeit: dieselbe Form passt auf jede
 * Dauer oder Weite, eine Blende auf beide Seiten des Clips (Vorgabe Patrik
 * S95 / S96). Die beiden Arten sind nicht austauschbar und liegen getrennt:
 *
 * | Art | Endung | mitgeliefert | eigene |
 * |---|---|---|---|
 * | Blende | `.lvfade` | `asset/composer/fades/` | `<AppData>/composer/fades/` |
 * | Stueck | `.lvshape` | `asset/composer/shapes/` | `<AppData>/composer/shapes/` |
 *
 * Ablage wie bei den Knoten-Voreinstellungen und den Trail-Presets (Entscheid
 * Patrik S96: a): Aufwaertssuche ab dem Programmordner, Anker `README.md`; bei
 * gleichem Namen gewinnt der Benutzerordner; mitgelieferte Dateien lassen sich
 * in der App nicht ueberschreiben oder loeschen.
 *
 * Kein Widget, kein GL.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`; dazu
 * der Ordner `asset/composer`.
 */
#pragma once

#include "composer/LevelShape.hpp"

#include <QString>

#include <vector>

namespace lumi::composer::formpresets
{

struct Entry
{
    QString name;               ///< Anzeigename (= Dateiname ohne Endung)
    QString filePath;               ///< absolut; leer = gibt es nicht
    bool bundled = false;  ///< aus `asset/` — nicht ueberschreibbar
};

/// Endung der Presets dieser Art, mit Punkt.
[[nodiscard]] const char* extension(FormArt art);

/// Alle Presets der Art: erst die mitgelieferten, dann die eigenen, je nach
/// Namen sortiert. Ein eigenes mit dem Namen eines mitgelieferten verdraengt es.
[[nodiscard]] std::vector<Entry> list(FormArt art);

/// Eintrag mit diesem Namen (ohne Gross/Klein); leerer Pfad = gibt es nicht.
[[nodiscard]] Entry find(FormArt art, const QString& name);

/// Ein Preset lesen. false = unlesbar, kein Kurven-Preset oder eines der
/// anderen Art — `form` bleibt dann, wie sie war.
[[nodiscard]] bool load(const QString& filePath, FormArt art, LevelShape& form);

/// `form` als eigenes Preset ihrer Art speichern (der Name wird bereinigt,
/// eine gleichnamige eigene Datei ueberschrieben). false = ungueltiger Name
/// oder Schreibfehler.
[[nodiscard]] bool save(const QString& name, const LevelShape& form, QString* filePath = nullptr);

/// Ein eigenes Preset loeschen. Mitgelieferte werden NICHT geloescht.
[[nodiscard]] bool deleteEntry(FormArt art, const Entry& entry);

[[nodiscard]] QString userFolder(FormArt art);  ///< wird nicht angelegt
[[nodiscard]] QString assetFolder(FormArt art);     ///< leer, wenn nicht gefunden

/// Test-Haken: Unterordner `user/` und `asset/` unter `wurzel`; leer =
/// normales Verhalten.
void setRootForTests(const QString& root);

}  // namespace lumi::composer::formpresets
