# Sichttest — Sprachwahl

> **Datum:** 2026-12-24  
> **Typ:** Liste für Patrik, am Bildschirm zu prüfen  
> **Bezug:** [Auftrag](../core-services/Englische_Codebasis_Auftrag.md) §6, [Plan](../core-services/Englische_Codebasis_Plan.md) §4  
> **Sprache:** Deutsch

Geprüft sind die Texte selbst (vorhanden, Platzhalter, Kürzel, Breite) und die ganze Oberfläche ohne Bildschirm in beiden Sprachen. Nicht
geprüft ist, wie sie aussieht. Je Punkt: *Vorbereiten*, *Tun*, *Erwartet*.

## 1. Sprache wechseln

1. **Erster Start**
   - *Vorbereiten:* In den Einstellungen des Programms den Eintrag `ui/language` löschen (Registrierung,
     `HKEY_CURRENT_USER\Software\` und der Name der Organisation), LumiViz beenden.
   - *Tun:* LumiViz starten.
   - *Erwartet:* Menüs, Fenstertitel und Panels sind deutsch, auch Reiter und Knöpfe der Andock-Leisten.
2. **Auf Englisch**
   - *Vorbereiten:* LumiViz läuft deutsch, nichts Ungespeichertes offen.
   - *Tun:* *Einstellungen → Sprache* auf „English“ stellen, in der Rückfrage *Jetzt neu starten*.
   - *Erwartet:* Das Programm endet und startet einmal neu. Alles ist englisch wie vor der Umstellung, die Anordnung der Panels bleibt.
3. **Später**
   - *Vorbereiten:* LumiViz läuft englisch.
   - *Tun:* *Settings → Language* auf „Deutsch“ stellen, in der Rückfrage *Later*. Weiterarbeiten, dann beenden und starten.
   - *Erwartet:* Bis zum Beenden bleibt alles englisch, danach ist es deutsch.
4. **Hin und zurück**
   - *Vorbereiten:* LumiViz läuft deutsch.
   - *Tun:* Auf „English“ stellen, *Später*, sofort wieder auf „Deutsch“.
   - *Erwartet:* Beim zweiten Mal kommt keine Rückfrage. Der nächste Start ist deutsch.
5. **Neustart mit Ungespeichertem**
   - *Vorbereiten:* Einen Loop ändern, nicht speichern.
   - *Tun:* Sprache wechseln, *Jetzt neu starten*, in der Frage nach dem Speichern *Abbrechen*.
   - *Erwartet:* Zu beurteilen. Der Neustart arbeitet wie der bei der Wahl der Grafikkarte: Das neue Programm startet zuerst, das alte fragt
     danach. Beim Abbrechen laufen vermutlich zwei.

## 2. Fenster auf Deutsch

Für jeden Punkt: *Vorbereiten:* LumiViz läuft deutsch, übliche Fenstergröße. *Erwartet:* Kein Text ist abgeschnitten oder überdeckt einen anderen,
kein Panel ist deutlich breiter als auf Englisch, kein Text ist englisch, ausgenommen Fachwörter, Namen von Effekten und Presets.

1. *Tun:* Jedes Menü der Menüleiste öffnen, auch die Untermenüs.
2. *Tun:* Alle Reiter der Einstellungen ansehen.
3. *Tun:* Player, Playlist, Audio-Browser, Effekt-Browser und Shadertoy-Browser öffnen, je einmal rechts klicken.
4. *Tun:* Im Panel *Effektkette* je ein SuperScope, Set Render Mode, Milkdrop, GPU Particles und Shadertoy einfügen und die Eigenschaften
   durchsehen; an einem Feld mit Skript die Hilfeseite öffnen.
5. *Tun:* Im Loop-Panel ein Muster mit Instrument und eines mit Schlagzeug öffnen; Spuren, Pedale und Rechtsklick-Menüs ansehen.
6. *Tun:* Instrument-Creator mit Flügel, Harfe, Posaune und Akkordeon öffnen; die Ansicht des Kerns und seine Tooltips ansehen.
7. *Tun:* Kits, Instrumente, Sample-Editor, Akkorde, MIDI-Import, Export und Aufnahme öffnen.
8. *Tun:* Composer öffnen, je einen Clip in VISUAL, AUDIO und KARAOKE legen; Kurven-Editor und Lautheit öffnen.
9. *Tun:* Karaoke-Panel, Songtext-Abgleich und Songtext-Alternativen öffnen.
10. *Tun:* *Eigene Daten exportieren* und *importieren* öffnen.

## 3. Was in beiden Sprachen gleich arbeiten muss

1. **Tastenkürzel**
   - *Vorbereiten:* LumiViz läuft deutsch.
   - *Tun:* Leertaste, Strg+S, Strg+Z, F11 und im Loop-Panel E drücken; ein Menü mit Alt und dem unterstrichenen Buchstaben öffnen.
   - *Erwartet:* Dieselbe Wirkung wie auf Englisch; jeder unterstrichene Buchstabe öffnet genau einen Eintrag.
2. **Dateien**
   - *Vorbereiten:* Auf Englisch eine Effektkette, einen Loop, ein Instrument, ein Kit und eine Komposition speichern.
   - *Tun:* Auf Deutsch öffnen, ohne Änderung unter neuem Namen speichern.
   - *Erwartet:* Alles klingt und sieht aus wie zuvor; die Dateien unterscheiden sich nicht durch deutsche Wörter.
3. **Eigene Namen**
   - *Vorbereiten:* Ein eigenes Preset und eine eigene Spur „Drums“ nennen.
   - *Tun:* Sprache wechseln und neu starten.
   - *Erwartet:* Beide heißen weiter „Drums“.
4. **Dialoge des Systems**
   - *Vorbereiten:* LumiViz läuft deutsch.
   - *Tun:* Eine Datei öffnen, eine Farbe wählen, eine Rückfrage mit Ja und Nein auslösen.
   - *Erwartet:* Knöpfe von Qt sind deutsch („Abbrechen“). Der Dateidialog von Windows folgt der Sprache von Windows.
