# LumiViz — Benutzerhandbuch

> **Version:** 1.236.0  
> **Datum:** 2027-01-02  
> **Typ:** Benutzerhandbuch  
> **Status:** Aktiv  
> **Zielgruppe:** Anwender  
> **Sprache:** Deutsch

LumiViz ist ein Audio-Player mit Echtzeit-Visualisierung: Musik abspielen,
zuschauen, und jede Stufe der Visualisierung live verstellen. Dieses Handbuch
beschreibt die Bedienung der App als Ganzes; die Detail-Bedienung des
Konfigurations-Panels steht im
[ConfigPanel-Guide §2](ui/ConfigPanel_Guide.md#2-bedienung).

---

## Inhaltsverzeichnis

1. [Der erste Blick](#1-der-erste-blick)
2. [Musik abspielen (Player)](#2-musik-abspielen-player)
3. [Playlist verwalten](#3-playlist-verwalten)
4. [Visualizer auswählen](#4-visualizer-auswählen)
5. [Visualizer konfigurieren](#5-visualizer-konfigurieren)
6. [Vollbild](#6-vollbild)
7. [Fenster-Layout (Docking)](#7-fenster-layout-docking)
8. [Einstellungen & Frame-Modus](#8-einstellungen--frame-modus)
9. [Tastenkürzel](#9-tastenkürzel)
10. [Automatisch gemerkt / Bekanntes](#10-automatisch-gemerkt--bekanntes)
11. [Effektketten, Milkdrop & Host-Gruppen](#11-effektketten-milkdrop--host-gruppen)
12. [Shadertoy](#12-shadertoy)
13. [Video & Kamera als Quelle](#13-video--kamera-als-quelle)
14. [Stilfilter (Pixel Filter)](#14-stilfilter-pixel-filter)
15. [Composer](#15-composer)
16. [Loop](#16-loop)
17. [Dateitypen und ihre Icons](#17-dateitypen-und-ihre-icons)
18. [Mit einer Datei starten — und immer nur ein LumiViz](#18-mit-einer-datei-starten--und-immer-nur-ein-lumiviz)

---

## 1. Der erste Blick

```
┌───────────────────────────────────────────────┬──────────────┐
│ Menü: File · Edit · View · Settings · Help    │              │
├───────────────────────────────────────────────┤  Seitentabs  │
│                                               │  (Auto-Hide) │
│         Visualizer (zentrale Ansicht)         │  Visualizer  │
│                                               │  Config      │
│                                               │  Playlist    │
├───────────────────────────────────────────────┤  Visualizers │
│ Player (Dock unten)                           │              │
├───────────────────────────────────────────────┴──────────────┤
│ Statusleiste: Meldungen · FPS-Anzeige (rechts)                │
└───────────────────────────────────────────────────────────────┘
```

Die Panels sind **andockbare Fenster** (siehe §7): am Rand als schmale
Seitentabs geparkt, per Klick ausklappbar, frei verschieb- und abdockbar.
Die FPS-Anzeige rechts unten zeigt die Bildrate des Haupt-Visualizers.

## 2. Musik abspielen (Player)

Das **Player-Panel** steuert die Wiedergabe:

| Element | Funktion |
|---|---|
| ⏮ / ⏭ | Voriger / nächster Track der Playlist |
| ▶ / ⏸ | Wiedergabe starten / pausieren |
| ⏹ | Stopp (zurück an den Trackanfang) |
| Loop-Taste | **Aktuellen Track** wiederholen (leuchtet bei aktiv) |
| Resume-Taste (⏩) | **Wiedergabe fortsetzen**: nach dem Neustart dort weiterspielen (leuchtet bei aktiv) |
| Fortschrittsbalken | Anfassen und ziehen = Spulen (Seek) |
| 🔇 + Lautstärkeregler | Stummschalten / Lautstärke |
| **Mute** | Den Ton für eine Durchsage absenken und zurückholen — nach einem Mute-Profil (siehe unten) |

Musik kommt über die Playlist (§3) in die App — Titel dort doppelklicken
startet die Wiedergabe.

**Mute für Durchsagen:** Der Knopf **Mute** rechts neben dem Lautstärkeregler
senkt den Ton weich ab; noch einmal gedrückt, kommt er weich zurück. Solange
abgesenkt ist, leuchtet der Knopf. Es gibt ihn zweimal — hier und im Panel
Composer (§15) —, beide zeigen denselben Zustand, und er wirkt auf alles, was
zu hören ist: auf die Playlist ebenso wie auf eine laufende Komposition. Der
Lautsprecher-Knopf (🔇) daneben bleibt das einfache, sofortige Stummschalten.

Wie der Ton weggeht und wiederkommt, bestimmt das **Mute-Profil**:

- **Pegel bei Mute** — worauf abgesenkt wird, 0 bis 100 %. 0 % ist stumm;
  20 % lässt die Musik leise unter der Stimme weiterlaufen.
- **Ausblenden** und **Einblenden** — je die Dauer und die Kurvenform (dieselben
  Formen wie die Blenden im Composer). 0 s = sofort.
- **Visuals folgen** — aus (Vorgabe): das Bild reagiert weiter auf die volle
  Musik. An: es beruhigt sich mit dem Ton.

**Rechtsklick auf den Knopf** wählt das Profil; mitgeliefert sind
*Announcement* (auf 20 %), *Soft mute* (weich auf 0 %) und *Hard mute*
(sofort). *Mute-Profile bearbeiten...* öffnet den Dialog: Profil wählen, Werte
einstellen, mit **Speichern unter...** als eigenes Profil speichern (es ist danach
gewählt), eigene mit **Löschen** löschen. Ohne gewähltes Profil gilt die
Vorgabe: in 0,4 s auf 0 %, in 0,8 s zurück. Ein gewechseltes Profil gilt ab
dem nächsten Drücken. Wird mitten im Absenken wieder gedrückt, geht es ohne
Sprung zurück.

Der Mute wird nicht gespeichert: nach einem Neustart ist der Ton voll da. Für
eine Absenkung an einer **festen Stelle** einer Komposition ist die Zeile
AUDIO des Composers da (§15).

**Wiedergabe fortsetzen** (auch unter **Einstellungen → Audio**): Beendest du LumiViz,
**während ein Titel läuft**, spielt der nächste Start denselben Titel an
derselben Stelle weiter. Warst du beim Beenden auf Pause oder Stopp, bleibt es
still. Steht der Titel noch in der Playlist, läuft er von dort (und danach
normal weiter zum nächsten); fehlt die Datei inzwischen, passiert nichts.
Festgehalten wird der Stand beim geordneten Beenden — nach einem Absturz gilt
der vom letzten Beenden davor.

**Ziehen zum Abspielen** (seit Session 84): Zieh eine Audiodatei (aus dem
Audio-Browser oder dem Explorer) oder einen **Playlist-Eintrag** auf das
Player-Panel **oder auf das Bild der Visualisierung**. Ein Playlist-Eintrag
wird direkt angesprungen; eine Datei, die schon in der Playlist steht, ebenso
— sonst wird sie angehängt und gespielt. Der Eintrag bleibt dabei in der
Playlist (es wird nie verschoben).

## 3. Playlist verwalten

Das **Playlist-Panel** führt die Titelliste:

- **Dateien hinzufügen** — Audiodateien hinzufügen (Mehrfachauswahl möglich).
- **Doppelklick** auf einen Titel — abspielen.
- **Auswahl entfernen / Leeren** — Auswahl entfernen bzw. Liste leeren.
- **Speichern / Laden** — Playlist als Datei sichern/laden
  (**M3U/M3U8**, PLS, JSON).
- **Zufallsmodus** — nächster Titel wird zufällig gewählt (mischt die Liste
  nicht um).
- **Playlist wiederholen** — nach dem letzten Titel geht es vorn weiter.
- **Ziehen** (seit Session 84): Titel in der Liste verschieben (auch
  mehrere), Audiodateien aus dem **Audio-Browser** oder dem Explorer an eine
  bestimmte Stelle fallen lassen, Titel hinaus auf Player oder Visualisierung
  ziehen (§2). *Behoben:* Verschieben änderte früher nur die Anzeige — danach
  spielte ein Doppelklick den falschen Titel.

### Tag View

**Ansicht → Panels → Tag View** zeigt, was LumiViz aus dem laufenden Titel liest:
**Titel**, **Künstler**, **Album**, **Jahr**, **Genre**, **Nummer**, dazu **Datei**
und **Format** (Dauer) — und darüber das **Cover** in größerer Vorschau
(eingebettet, sonst das Ordnerbild). Ein fehlender Tag steht als „—" da. Die
Werte lassen sich markieren und kopieren. Es sind dieselben, die der
Text-Knoten in seine Vorlagen einsetzt (`{title}`, `{artist}` …) — das Panel
zeigt also auch, warum eine Vorlage leer bleibt. Ändern lassen sich die Tags
hier nicht.

Darunter steht der **Songtext** des laufenden Titels, so wie ihn der
Lyrics-Knoten führt: die Zeile **Songtext** nennt Quelle, *synchron* oder *nicht
synchron* und die Zeilenzahl, das Feld darunter den Text ohne Zeitmarken (nur
lesen, markieren und kopieren). Ein online geholter oder über
**Alternativen…** gewählter Text erscheint von selbst, sobald er da ist. Ohne
Text steht dort *Kein Songtext für diesen Titel*.

### Audio-Browser

**Ansicht → Panels → Audio-Browser** zeigt einen Ordner mit Musik, wie der
Effekt-Browser die Presets: Unterordner zum Hineingehen, darunter alle Dateien,
die die Audio-Engine abspielen kann (samt den Formaten der geladenen
BASS-Plugins). Als Icon steht das **Albumcover**: zuerst das in der Datei
eingebettete (MP3/ID3, FLAC, M4A — bei mehreren Bildern das Frontcover),
sonst ein Cover-Bild im Ordner (`cover`, `folder`, `front`, `albumart…` als
`.jpg`/`.png`), sonst ein Icon der Formatfamilie (MP3, WAV/AIFF, FLAC u. ä.,
OGG/Opus, M4A/AAC, sonstige). Die Cover erscheinen nach und nach — ein großer
Ordner bleibt dabei bedienbar. Ogg/Opus-Cover werden noch nicht gelesen.

- **Doppelklick** — an die Playlist hängen und abspielen (steht der Titel
  schon drin: dorthin springen).
- **Ziehen** — in die Playlist (an die Stelle), auf Player oder
  Visualisierung (abspielen). Mehrfachauswahl geht.
- **Loops** (`.lvloop`, §16) stehen hinter den Songs, mit einem Kreispfeil als
  Icon. Ein **Doppelklick** lädt den Loop ins Panel **Loop** und holt es nach
  vorn — in die Playlist kommt er nicht, er ist kein Song. **Ziehen** lässt er
  sich in einen Audio-Kanal des Composers (§15); Playlist, Player und
  Visualisierung nehmen ihn nicht an.
- Der zuletzt geöffnete Ordner wird gemerkt; beim ersten Mal öffnet der
  Musik-Ordner von Windows.
- **Der laufende Titel** ist markiert, wenn der Browser seinen Ordner zeigt.
  Der Browser wechselt nie von selbst den Ordner; der Knopf **◎** neben der
  Ordnerwahl springt in den Ordner des laufenden Titels und markiert ihn (ein
  Suchtext, der ihn verdeckt, wird dabei gelöscht) — wie im Effekt-Browser.

**Session-Playlist:** Beim Beenden wird die aktuelle Playlist automatisch
gespeichert und beim nächsten Start wiederhergestellt (inklusive Position in
der Liste, ohne Autostart). Es gibt nichts zu tun — einfach schließen.

## 4. Visualizer auswählen

Im **Visualizer-Panel** stehen die verfügbaren Visualisierungen
(Pulsieren, Equalizer, Wellenform, Oszilloskop, Superscope), gruppiert nach
Kategorie und mit Kurzbeschreibung. Auswahl markieren → **Anwenden** — die
zentrale Ansicht wechselt sofort.

**Mehrere Visualizer gleichzeitig:** *Ansicht → Neuer Visualizer* (Ctrl+N) öffnet
ein weiteres Visualizer-Fenster als Tab bzw. Dock — jedes rendert unabhängig
mit eigener Bildrate; frei anordnen wie in §7 beschrieben.

## 5. Visualizer konfigurieren

Das Panel **Visualizer-Konfiguration** zeigt alle Parameter des aktiven Visualizers,
gegliedert nach den Pipeline-Stufen (1 Audio/Analyse → 6 Post). Die
vollständige Bedienungsanleitung — Parametergruppen, Presets speichern/laden,
Farbverlaufs-Editor, Stufen-Vorschauen (Auge-Symbol im Gruppenkopf) — steht im
**[ConfigPanel-Guide §2](ui/ConfigPanel_Guide.md#2-bedienung)**.

Das Wichtigste in Kürze:

- Jede Änderung wirkt **sofort** im Bild.
- **Undo/Redo:** *Bearbeiten → Rückgängig/Wiederholen* (Ctrl+Z / Ctrl+Y) — Slider-Züge werden
  zu einem Schritt zusammengefasst.
- **Presets:** oben im Panel je Visualizer speichern/laden; „Standard“ setzt
  auf die Werkseinstellung zurück.
- **Live-Vorschauen** je Stufe über das Auge-Symbol einblenden (standardmäßig
  aus, kosten nichts solange ausgeblendet).

## 6. Vollbild

- **Rein:** Doppelklick auf die Visualizer-Fläche — oder *Ansicht → Vollbild*
  (F11). Es erscheint NUR das Bild, randlos ohne Menü/Tabs/Panels.
- **Raus:** **Esc** oder erneuter Doppelklick.
- Bei mehreren Visualizern geht genau der **doppelt geklickte** in den
  Vollbildmodus (F11/Menü nehmen den Haupt-Visualizer).

## 7. Fenster-Layout (Docking)

Alle Panels und Visualizer-Fenster sind frei andockbar:

- **Verschieben:** Titelleiste ziehen — beim Ziehen erscheinen
  Andock-Zonen; loslassen dockt an, außerhalb entsteht ein
  **schwebendes Fenster**.
- **Tabs:** Zwei Docks übereinander ziehen stapelt sie als Tabs.
- **Auto-Hide:** Pin-Symbol in der Dock-Titelleiste parkt das Panel als
  Seitentab am Rand; Klick auf den Tab klappt es temporär aus.
- **Panels ein-/ausblenden:** *Ansicht → Panels*.
- **Perspektiven:** *Ansicht → Perspektiven* — benannte Layouts speichern und
  umschalten; *Layout zurücksetzen* stellt das Standard-Layout wieder her,
  *Layout als Standard speichern* macht das aktuelle Layout zum Standard.
- Das Layout wird beim Beenden **automatisch gespeichert** und beim
  nächsten Start wiederhergestellt.

## 8. Einstellungen & Frame-Modus

**Einstellungen-Panel** (Seitentab) mit sechs Reitern:

- **Audio:** Ausgabegerät wählen; Puffergröße (kleiner = weniger Latenz,
  größer = stabiler) und Samplerate.
- **Leistung:** Frame-Modus und Ziel-FPS · **Grafikkarte** — welche
  Grafikkarte LumiViz rendert (Automatisch (Windows entscheidet) / Hohe Leistung / Energie sparen).
  Der Wert landet in der Windows-Grafikeinstellung und greift erst beim
  Prozessstart, deshalb **startet die App bei einer Änderung sofort neu**.
  Darunter zeigt *Aktive GPU* die tatsächlich benutzte Karte.
- **Panels:** **Effekt-Browser: Startordner zurücksetzen** — er springt danach in
  den **Programmordner**, wo der mitgelieferte Ordner `presets/` liegt (daneben liegt der Ordner
  `asset/` mit dem, was das Programm selbst liest: mitgelieferte Voreinstellungen, Shader-Vorlagen,
  Blenden, das Kit und die Instrumente des Loops, die Beispiel-Loops unter `asset/loop/` und die
  Datei-Icons — beide Ordner gehören zur App, eigene Dateien legt man dort nicht ab) · Render-Scale-Divisor
  für AVS-Importe · **Suchordner für Bilder und Texturen** — eine
  Liste von Ordnern mit **Hinzufügen...**, **Entfernen** und **▲ ▼**. Sie werden durchsucht, wenn die Bilder
  eines AVS-Presets (Picture, Texer, Texer II, AVI) oder die Texturen und Sprites eines
  MilkDrop-Presets nicht beim Preset und nicht in den Ordnern darüber liegen — von oben nach unten,
  bei MilkDrop in jedem Ordner auch unter `textures` und `sprites`. So findet ein Preset aus einer
  kleinen Auswahl die Bilder einer großen Sammlung an anderem Ort (meldet der Import „Texer II:
  image not found", fehlt hier der Ordner der Sammlung). Was beim Preset liegt, gilt immer zuerst.
  Eine Änderung wirkt beim nächsten Laden eines Presets. Ein Ordner, den es gerade nicht gibt, steht
  grau mit „(nicht gefunden)“ da. Der erste Ordner ist auch der Startordner der Bildauswahl in der
  Effektkette · **Benutzerdaten: Ordner öffnen** — dort liegen
  deine eigenen Knoten-Voreinstellungen (`nodepresets/<typ>/`); der Ordner wird
  beim ersten Öffnen angelegt · daneben **Exportieren...** und **Importieren...**: deine eigenen Daten
  in **eine Datei** (`.lvdata`) schreiben und wieder einlesen — zum Sichern oder für einen
  anderen Rechner. *Eigene Daten exportieren* zeigt die Bereiche mit der Zahl deiner Dateien
  (Visualizer-Presets, Verläufe, Modul-Presets, Shader-Vorlagen, Karaoke-Presets und
  Trails, Blenden, Formen, Mutes des Composers, Shadertoy-Importe, Instrumente, Kits, Akkorde, Muster,
  Spuren und Clips, Samples, Formen, Heruntergeladene Songtexte — *Formen* seit 1.154.0: eigene Formen, wie
  sie das Fenster **Form bearbeiten** anlegt (§16); *Muster* und *Spuren und Clips* seit 1.204.0
  (§16, „Muster, Clips und Spuren als Dateien“)); abgesetzt
  darunter und anfangs aus stehen *Einstellungen* (Tastenkürzel, Favoriten, Optionen — nie die
  Fensterlage, gemerkte Ordner oder der Shadertoy-Schlüssel) und *Heruntergeladene Songtexte* (die
  geladenen Songtexte mit deinen Versätzen). *Daten importieren* zeigt nur, was in der Datei
  steckt, und wie viele Namen es bei dir schon gibt; darunter wählst du, was dann geschieht:
  **Eigene behalten** (Vorgabe), **Eigene ersetzen**, **Beide behalten** (die importierte Datei bekommt
  eine Zahl an den Namen: aus `bass` wird `bass_2`) oder **Für jede Datei einzeln entscheiden** — eine Liste mit beiden
  Dateien je Name, Datum und Größe, in der du anhakst, was bleibt. Eine importierte Datei,
  die deiner Byte für Byte gleicht, zählt nicht. Importierte *Einstellungen* ersetzen deine und
  gelten nach einem Neustart. Nicht im Export: Loops, Kompositionen und Ketten, die du
  selbst irgendwo gespeichert hast, und die Testaufnahmen der Kamera. Die Datei ist ein
  Zip — umbenannt in `.zip` lässt sie sich mit jedem Werkzeug ansehen. Ein **Paket** aus
  Eine Datei von **Weitergeben** (§16, „Dinge weitergeben“) öffnet hier den Dialog *Paket importieren* · **Gewählte
  Sample-Dateien** — was mit einer Tondatei geschieht, die du im Instrument-Creator über Datei...
  wählst: *Jedes Mal fragen* (Vorgabe), *In Eigene Samples kopieren* oder *Dort verwenden, wo sie liegt*
  (§16, Instrument-Creator) · **Speicher für Loop-Töne** — wie viel Arbeitsspeicher die Töne
  des Loops belegen dürfen, die schon gerechnet oder dekodiert sind (0,25 bis 64 GB, Vorgabe
  1 GB; §16, „Die Töne werden vorbereitet“). Daneben steht, was gerade belegt ist („belegt:
  312 MB · 85 Töne“), und **Leeren** vergisst alle Töne — sie werden neu gerechnet, sobald
  man sie braucht; ein Loop, der gerade spielt, klingt weiter. Eine kleinere Grenze gilt
  sofort: dann gehen die Töne, die am längsten nicht gebraucht wurden. Ein getippter Wert
  gilt mit Enter oder beim Verlassen des Felds · **Eingefrorene Clips** — gleich darunter, gebaut
  wie die Zeile darüber: wie viel Platz eingefrorene Clips auf der Platte belegen dürfen (0,25
  bis 256 GB, Vorgabe 2 GB), was dort liegt („auf der Platte: 0 MB · 0 Clips“), und **Eingefrorene
  Clips leeren** (mit Rückfrage). Die Dateien liegen im Benutzerordner unter `frozen`, lassen sich
  jederzeit neu rechnen und gehen nicht in *Exportieren...* der eigenen Daten; ist die Grenze
  erreicht, gehen die am längsten nicht gespielten (§16, „Clips einfrieren: Freeze“) ·
  **Hinweis zum Einfrieren** — gleich darunter: ab welcher Rechenzeit ein Clip im Panel Loop die Sanduhr
  trägt („ab 1.0 s von Rechenarbeit“; 0,1 bis 60 s). *Rechenarbeit* (Vorgabe) ist die
  Arbeit aller Töne nacheinander auf einem Kern, *Wartezeit* dieselbe geteilt durch die
  Threads, die rechnen — etwa so lange wartet man beim Öffnen · **MilkDrop-Presetwechsel** +
  **MilkDrop-Mischanteil** — der App-Standard dafür, was beim MilkDrop-Preset-Wechsel mit dem
  geerbten Bild passiert (Details und die Regeln je Node: §11,
  „Preset-Wechsel: das geerbte Bild").
- **Editor:** wie **Formatieren** im großen Code-Editor formatiert —
  *Einzug beim Formatieren*, *Leerzeichen um Operatoren* (nur EEL) und
  *Max. Leerzeilen* (so viele Leerzeilen hintereinander bleiben stehen).
- **Kamera:** Kamera-Clips aufnehmen und verwalten (Gerät, Dauer,
  *● Kamera-Clip aufnehmen*, Liste der *Kamera-Clips*) — Details in §13.
- **Tastenkürzel:** Tastenbelegung je Aktion (siehe §9).

Der **Frame-Modus** (auch über *Einstellungen → Bildraten-Modus* im Menü) bestimmt die
Bildrate der Visualizer:

| Modus | Verhalten |
|---|---|
| **Begrenzt (60 FPS)** | feste Zielrate, Standard — sparsam und gleichmäßig |
| **Unbegrenzt** | so schnell wie möglich (Benchmark/Test) |
| **VSync** | synchron zur Bildwiederholrate des Monitors (z. B. 240 Hz) |

Die Oberfläche bleibt in allen Modi flüssig — das Rendering läuft von der
Bedienung entkoppelt.

### Sprache der Oberfläche

*Einstellungen → Sprache* stellt Menüs, Fenster und Beschreibungen auf **Deutsch** oder **English**. Die Wahl
gilt ab dem nächsten Start; LumiViz fragt, ob es gleich neu starten soll (**Jetzt neu starten** oder **Später**).

Dieses Handbuch nennt die deutschen Namen. In beiden Sprachen gleich bleiben die Namen der Effekte
(SuperScope, Set Render Mode …), der Presets, Farbverläufe und Vorlagen, die Namen in Skripten und alles,
was du selbst benannt hast. Dateien sind unabhängig von der Sprache.

## 9. Tastenkürzel

| Kürzel | Aktion |
|---|---|
| Ctrl+N | Neues Visualizer-Fenster |
| F11 | *Vollbild* ein/aus (Haupt-Visualizer) — wirkt auch im Vollbild selbst; umbelegbar unter *Einstellungen → Tastenkürzel*, das Menü **Ansicht** zeigt die aktuelle Taste |
| Esc | Vollbild verlassen |
| Ctrl+Z / Ctrl+Y | Parameter-Änderung rückgängig / wiederherstellen |
| Ctrl+O | *Audio öffnen…* (derzeit ohne Funktion, siehe §10) |
| Ctrl+Shift+N | *Datei → Neue Effektkette* — leere Kette als Ausgangspunkt für ein neues Preset |
| Ctrl+S | *Datei → Effektkette speichern* — speichert in die laufende eigene Datei, ohne nachzufragen (sonst wie „Speichern unter“, s. u.) |
| Ctrl+Shift+S | *Datei → Effektkette speichern unter…* — fragt immer nach Ort und Namen |
| F1 | *Über LumiViz* |
| Alt+F4 | Beenden |
| Ctrl+K | *Karaoke an / aus* — Songtext über jedem Preset ein- und ausschalten (umbelegbar; auch **Ansicht → Karaoke** und der Haken im Karaoke-Panel). Ruht, solange der Cursor in einem Textfeld oder im Skript-Editor steht — auch nach dem Umbelegen |

### Speichern und ungespeicherte Änderungen

**Speichern** schreibt ohne Dialog, wenn die Kette aus einer eigenen `.lvfx` oder
`.lvfx2` geladen oder dorthin gespeichert wurde. In allen anderen Fällen
öffnet auch „Speichern“ den Dialog von **Speichern unter…**: bei einer neuen Kette, bei
einem importierten `.avs` oder `.milk`, bei einem mitgelieferten Preset aus
dem Programmordner, und wenn sich die Endung ändern muss (eine Kette mit
Host-Gruppe ist `.lvfx2`, eine ohne `.lvfx`). Nach dem Speichern gilt die
gespeicherte Datei als laufendes Preset.

Hat die Kette **ungespeicherte Änderungen**, fragt LumiViz nach, bevor sie
ersetzt wird — bei *Neue Effektkette*, beim Laden und Importieren über das
Menü, beim Doppelklick im Effekt-Browser, beim Blättern mit Bild ab/Bild auf,
beim Wechsel auf einen anderen Visualizer (Panel *Visualizer*) und beim
Beenden: **Speichern** (speichern, dann weiter), **Verwerfen** (weiter ohne
Speichern), **Abbrechen** (zurück). Als Änderung zählt nur, was auch gespeichert
würde — ein Feld hin und zurück gestellt ist keine, ein frisch geladenes oder
importiertes Preset auch nicht. Im **Vollbild** verlässt LumiViz dafür erst
das Vollbild und fragt dann. Knoten-Voreinstellungen fragen nie nach: sie zu
laden und zu verändern ist eine Änderung an der Kette wie jede andere.

### Die Preset-Zeile

Die Panels **Effektkette** und **Karaoke** tragen oben dieselbe Zeile:

- **Dropdown:** ganz oben das laufende Preset — mit einem `*` dahinter,
  solange es ungespeicherte Änderungen hat —, darunter deine **Favoriten**
  und die **zehn zuletzt benutzten**. Es zeigt nicht alle Dateien eines
  Ordners; dafür ist der Effekt-Browser da. Eine Auswahl **lädt sofort**
  (mit der Rückfrage oben, falls etwas ungespeichert ist). Das Mausrad über
  dem Dropdown wechselt nichts. Ein Eintrag, dessen Datei es nicht mehr gibt,
  steht grau da und fällt beim Anklicken aus der Liste.
- **+ Neue leere Effektkette** (nur im Panel Effektkette) steht immer direkt
  unter dem laufenden Preset: eine leere Kette für ein neues Preset — dasselbe
  wie **Datei → Neue Effektkette** (Ctrl+Shift+N), mit derselben Rückfrage.
- **★** macht das laufende Preset zum Favoriten bzw. nimmt es wieder heraus.
- **Laden…**, **Speichern**, **Speichern unter…** tun dasselbe wie die Einträge im Menü
  Datei. **Laden…** im Panel Effektkette bietet dabei jedes Preset an —
  `.lvfx`, `.lvfx2`, `.avs` und `.milk` in einem Dialog; eine `.avs` oder
  `.milk` geht von dort an den passenden Import. Im Panel Effektkette landet in „zuletzt" alles, was als Visual
  geladen oder gespeichert wurde (`.avs`, `.milk`, `.lvfx`, `.lvfx2`) — egal
  ob über Menü, Effekt-Browser oder die Zeile selbst. Das Karaoke-Panel führt
  eigene Listen für `.lvkar`.

**Favoriten im Effekt-Browser.** Dieselben Favoriten zeigt und setzt auch der
Effekt-Browser:

- Ein Favorit trägt in der Dateiliste ein **★** vor dem Namen.
- **Rechtsklick** auf ein Preset → **Zu den Favoriten hinzufügen** bzw. **Aus den
  Favoriten entfernen** — ohne es zu laden. So lässt sich eine Sammlung durchsehen und
  nebenbei merken, was gefällt.
- In der Filter-Auswahl steht neben AVS, MilkDrop, LumiViz und „Alle“ der Eintrag
  **★ Favoriten**: er zeigt **alle Favoriten aus allen Ordnern** als eine
  Liste, nach Name geordnet (der Ordner steht im Tooltip), Karaoke-Presets
  eingeschlossen. Pfadzeile, „Einen Ordner nach oben“ und die Ordnerwahl ruhen in dieser Ansicht;
  ein anderer Filter bringt den Ordner von vorher zurück. Ein Favorit, dessen
  Datei es nicht mehr gibt, steht grau da und fällt beim Öffnen aus der Liste.

### Presets durchblättern

| Kürzel | Aktion |
|---|---|
| Bild ab | *Nächstes Preset* im **aktiven Ordner des Effekt-Browsers** |
| Bild auf | *Voriges Preset* |

`Image ab` geht in der Liste nach unten, also **vorwärts**.

Geblättert wird über die Presets des Ordners, der im Effekt-Browser offen ist —
Unterordner werden übersprungen. Am Ende des Ordners geht es von vorn weiter
(nach dem letzten Preset das erste, rückwärts vor dem ersten das letzte); die
Statuszeile des Browsers sagt dann *Zurück zum ersten Preset* bzw. *Zurück zum
letzten Preset*. Liegt im Ordner nur das eine Preset, das schon läuft, geschieht
nichts. Steht der
Effekt-Browser auf **★ Favoriten**, blättern die Tasten stattdessen durch die
Favoriten (Karaoke-Presets werden übersprungen). Das Panel muss
dafür **nicht** sichtbar oder fokussiert sein. Während in einem Textfeld oder
Skript-Editor getippt wird, blättern die Tasten nicht, sondern verhalten sich
normal.

**Was läuft, und wo der Browser steht.** Der Effekt-Browser bleibt in dem
Ordner, in den du ihn gestellt hast — auch über den Neustart, und auch wenn
das laufende Preset von woanders kommt (Preset-Zeile, **Datei → Laden**). Zeigt
er den Ordner des laufenden Presets, ist es in der Liste markiert. Der Knopf
**◎** neben der Ordnerwahl springt in den Ordner des laufenden Presets und
markiert es; verdeckt ein Typfilter, die Suche oder die Ansicht **★ Favoriten**
es, löst der Knopf das. Geblättert wird immer in der Liste, die der Browser
zeigt.

**Beim Start** lädt LumiViz das Preset, das zuletzt lief — gleich, über
welchen Weg es geladen oder gespeichert wurde. Lief zuletzt eine neue Kette
ohne Namen, ist es das davor benannte; gibt es die Datei nicht mehr, das
mitgelieferte Start-Preset.

### Musikwiedergabe

In der Hotkey-Liste stehen diese Aktionen unter der Kategorie *Wiedergabe*, Vollbild
und Screenshot unter *Ansicht*.

| Kürzel | Aktion |
|---|---|
| Leertaste | *Wiedergabe / Pause* |
| Ctrl+→ / Ctrl+← | *Nächster Song* / *Voriger Song* |
| Ctrl+↑ / Ctrl+↓ | *Lauter* / *Leiser* (5 % je Anschlag) |

Diese Tasten wirken wie die Knöpfe des Player-Panels und funktionieren auch, wenn
das Panel nicht sichtbar ist.

### Screenshot des Visuals

`Druck` legt ein Bild **des Visuals** (ohne Panels) ab — in einem Ordner je
Programmlauf, benannt nach dem Startzeitpunkt:

```
…\asset\calibration\screenshot\2026-07-27_11-47-57\
    Alien Alloy_avs.png     das Bild
    Alien Alloy_avs.txt     der vollständige Pfad des Presets
```

Dieselbe Aufnahme mehrfach ergibt `_2`, `_3` — es wird nie überschrieben. Der
Zielordner lässt sich über den Einstellungsschlüssel `screenshot/baseDir`
verlegen; ohne Eintrag sucht die App den Projekt-Ordner `asset/calibration`.

> Öffnet `Druck` bei Dir das Windows-Snipping-Tool, ist das eine
> Windows-Einstellung. Dann in *Einstellungen → Tastenkürzel* eine andere Taste
> vergeben.

**Im Vollbild** erscheint bei einem Fehler **kein** Meldungsfenster mehr:
stattdessen wird automatisch ein Screenshot aufgenommen und die Meldung an
`fehler.log` im selben Ordner angehängt. Im Fenster kommt weiterhin der Dialog.

### Eigene Belegung

*Einstellungen → Tastenkürzel*: jede Aktion hat ein Aufnahmefeld, ein
*Standard*-Knopf je Zeile und *Alle auf Standard* für die ganze Liste. Eine
Taste, die schon vergeben ist, wird **abgelehnt** statt still umgehängt — erst
die andere Zuweisung freimachen. Die Transporttasten (Leertaste, Ctrl+Pfeile)
sind für die Musikwiedergabe reserviert und lassen sich nicht an Preset-Aktionen
vergeben.

## 10. Automatisch gemerkt / Bekanntes

**Automatisch gespeichert** (keine Aktion nötig):

- Fenster-Layout (Panels, Docks, Perspektiven)
- Session-Playlist inkl. aktueller Position
- Eingeblendete Stufen-Vorschauen je Visualizer

**Bekannte Einschränkungen:**

- *Datei → Audio öffnen…* (Ctrl+O) ist noch ohne Funktion — Dateien über die
  Playlist (**Dateien hinzufügen**) hinzufügen.
- Im Preset-Dropdown des Config-Panels kann „Standard“ bei einzelnen
  Visualizern von der Start-Optik abweichen (bekannt beim Farbverlauf von Pulsieren).

---

## 11. Effektketten, Milkdrop & Host-Gruppen

Der Visualizer **„Multi Effect"** rendert eine frei editierbare Effektkette.
Bearbeitet wird sie im Panel **Ansicht → Panels → Effektkette**; Presets lädt
der **Effekt-Browser** (Panel rechts, bis Session 82 „Import Browser") per
Doppelklick — `.avs`, `.milk`, `.lvfx` und `.lvfx2`. Geladene `.avs`/`.milk`
werden beim Speichern zur `.lvfx`. Ein Preset aus dem Browser in den Baum
**gezogen** wird dort ein Presetverweis (s. Host-Gruppen).

### Ketten-Editor

- **Baum** = die Kette; das **Auge** (Spalte 2) blendet einen Effekt aus/ein.
- **Toolbar:** Typ im Dropdown wählen, **+** fügt in die selektierte
  Liste/Gruppe ein (sonst ans Ende), **−** entfernt, **⧉** klont,
  **↑/↓** sortiert; Drag & Drop verschiebt (auf eine Gruppe fallen lassen =
  hinein).
- Unter dem Baum: der **Eigenschafts-Editor** des selektierten Eintrags.
- **Datei → Neue Effektkette** (`Ctrl+Shift+N`) beginnt mit einer leeren Kette —
  der Ausgangspunkt für ein eigenes Preset. Es wird vorher gefragt.

### Voreinstellungen je Knoten

Ganz oben im Eigenschafts-Editor steht die Zeile **Preset**. Sie gilt für
**jeden** Knotentyp — auch für Effect List, Movement oder eine Host-Gruppe.

- **Auswählen** lädt einen benannten Parametersatz. Mitgeliefertes steht ohne
  Zusatz in der Liste, Selbstgespeichertes mit `*`. Der Name **bleibt stehen**,
  solange du nichts änderst; ohne geladene Voreinstellung steht dort
  **(keine)**.
- Sobald du danach etwas änderst (Regler, Formel, Farbe), zeigt die Zeile
  **(ungespeichert) – Name**: der Stand stammt von dieser Voreinstellung, ist aber
  nicht mehr derselbe. Name und Beschreibung des Knotens zählen nicht — sie
  gehören nicht zur Voreinstellung.
- **Speichern unter…** fragt nach einem Namen und zeigt **jedes Feld des Knotens mit
  einem Häkchen**. Was du abwählst, kommt nicht in die Datei — und bleibt beim
  Laden unangetastet. So speicherst du „nur die Formeln, nicht die Farbe".
- **🗑** löscht eine eigene Voreinstellung — die gewählte oder, bei
  „(ungespeichert)“, die, von der der Stand stammt. Mitgelieferte lassen sich nicht
  löschen.
- **Milkdrop-Elemente** haben seit Session 83 eine eigene Zeile: Markiere im
  Baum eine einzelne **Custom Wave**, **Custom Shape** oder ein **Sprite** —
  oben im Editor steht dann *Preset* für genau dieses Element. Mitgeliefert
  sind z. B. *Oscilloscope Line*, *Spectrum Circle* (Waves) und *Pulse With
  Bass*, *Slow Fade* (Shapes). Nummer und An/Aus des Elements bleiben beim
  Laden, wie sie sind.
- Auch die Milkdrop-Sektionen **Code** und **Parameter** tragen eine eigene
  Zeile. *Code*: kleine per_frame-/per_pixel-Bausteine (*Slow Rotation*,
  *Beat Zoom*, *Ripple (per pixel)* …) — ein Baustein setzt nur die Felder,
  die er braucht. *Parameter*: Stellungen der Basiswerte, der Gruppe *Gestaltung* und
  der „bisher"-Schalter, z. B. **Original** (*Gestaltung* aus, alle drei
  „bisher"-Schalter auf Original), **Old LumiViz Look (pre-S80)** (weicher Sog
  nach oben links samt *Weichzeichnen* und die drei „bisher"-Stellungen — der
  Look bis Session 80 in einem Zug), *Soft Pull Up-Left*, *Radial Swirl*,
  *Mirror Echo*, *Modern Rules (IEEE)*.
- **Namen** der mitgelieferten Presets und Vorlagen sind englisch, auch in der
  deutschen Oberfläche.
- Die früheren **Template**-Listen bei **SuperScope 3D** und **3D Camera**
  sind jetzt ebenfalls Voreinstellungen dieser Zeile (gleiche Namen, z. B.
  *Spiral Galaxy*, *Orbit*) — und damit um eigene erweiterbar.
- Die **SuperScope-Figuren** (Spiral, Butterfly, Hypocycloid …) sind seit
  Session 53 solche Voreinstellungen — das frühere Dropdown „Figure" ist
  entfallen. Da sie nur die Formeln enthalten, behältst du beim Laden deine
  Farbtafel und Linienbreite.
- Seit Session 60/61 liefert die App einen **Grundkatalog von 125
  Voreinstellungen für 39 Knotentypen** mit: Bewegungs-Klassiker (u. a. die
  acht originalen AVS-Movement-Formeln wie *Big Swirl Out* und *6-way
  Kaleida*), Faltungskerne (*Blur*, *Sharpen*, *Edges*, *Emboss*),
  Farbverläufe (*Fire*, *Ocean*, *Neon*), Wasser-, Gitter-, Zoom-, Spiegel- und
  Beat-Vorlagen, die **Fraktal-Familie** (Mandelbrot-Ausschnitte, Mandelbulb,
  Plasma, Attraktoren, Reaktions-Diffusion), **Bloom** (inkl. der
  Lights-Referenzwerte) sowie sechs aus der Preset-Sammlung **geerntete
  Dynamic-Movement-Warps** (Quelle je Vorlage im Katalog genannt). Alles
  Teil-Presets: sie setzen nur die Felder, die den Charakter ausmachen. Der
  vollständige Katalog mit Erklärung je Vorlage steht in
  `asset/nodepresets/README.md`.

Eigene Voreinstellungen liegen im Benutzerdaten-Ordner (*Einstellungen →
Panels → Benutzerdaten: Ordner öffnen*), mitgelieferte unter
`asset/nodepresets/`. Wer eine eigene weitergeben will, kopiert die Datei
dorthin.

### Werte per Formel steuern

Fast jeder Knoten hat unten drei EEL-Felder: **Init** (einmal), **Frame** (jedes
Bild) und **Beat** (bei jedem Beat). Darin lassen sich die Regler desselben
Knotens berechnen — etwa bei Rotating Stars:

```
Frame:  points = 5 + bass*8
```

Die schreibbaren Namen sind englisch, die **ⓘ**-Seite des Skripts nennt sie alle; dazu gibt
es `b` (Beat), `w`/`h` (Bildmaße) und den Audio-Satz (`bass`, `mid`, `treb`,
`vol` …). Eigene Variablen darfst du frei benennen — sie gelten innerhalb
**eines** Knotens über alle Slots hinweg. Zwischen Knoten wandern nur
`reg00..reg99`, `q1..q64` und `gmegabuf`.

Ein leeres Feld kostet nichts: ohne Formel läuft kein Skript.

Seit Session 85 lässt sich **jedes Zahl-, Schalter- und Auswahlfeld** eines
Knotens so steuern — auch bei Fraktalen, 3D-Knoten, Glow Orbs, Texer II &
Co. (dort etwa `type`, `smooth`, `blend`). Die ⓘ-Seite listet alle Namen.
Bewegst du einen Regler, während ein Skript läuft, **gilt ab da der Regler**
und das Skript rechnet von diesem Wert weiter — sein Zustand (Zähler, Phasen)
bleibt erhalten; früher begann das Skript bei jeder Reglerbewegung von vorn.

Seit Session 86 gilt das auch für **SuperScope** und **Effect List**:

- **SuperScope** — in Init, Frame und Beat sind `linewidth`, `dotsize`,
  `rendermode`, `lineblend`, `audiochannel`, `spectrumsource`,
  `colorcycleframes` und `pointcount` schreibbar. Die AVS-Namen behalten
  Vorrang: `n` bestimmt die Punktzahl (ein Schreiben auf `pointcount` wird an
  `n` weitergereicht), `linesize` und `drawmode` schlagen `linewidth` und
  `rendermode`. `colorcycleframes` wirkt ab dem nächsten Bild.
- **Effect List** — im Listen-Code (mit **Listencode verwenden**) sind `blendin`,
  `blendout`, `bufferin`, `bufferout`, `bufferininvert`, `bufferoutinvert`,
  `cleareveryframe`, `onbeatrender`, `onbeatframes` sowie `inadjustalpha` und
  `outadjustalpha` (0..255) schreibbar. `alphain`/`alphaout` (0..1) bleiben wie
  in AVS und gewinnen, wenn das Skript beide Schreibweisen benutzt.
- **Dynamic Movement** — in Init, Frame und Beat sind `wrap`, `nomove`,
  `subpixel`, `rectcoords` und `buffern` schreibbar. **Nicht** `blend` (viele
  AVS-Presets benutzen den Namen als eigene Variable) und nicht die
  Gittergröße `xres`/`yres`.
- **Host-Gruppe** — im Parameter-Skript der Gruppe zusätzlich zu
  `outadjustalpha` jetzt `blendout`, `curvein`, `curveout` und
  `crossfadeseconds` (wirkt ab dem nächsten Bild).
- **Host Switcher** — `intervalseconds`, `order` und `nextonsongchange`;
  **Umschalten nach (s)** lässt sich auch mit dem **~**-Knopf modulieren.

- **Text** und **AVI** — haben jetzt eigene Felder **Init**, **Frame** und
  **Beat** (und Song). Text: `normspeed`, `onbeatspeed`, `onbeat`, `blend`,
  `randomword`, `insertblank` wirken sofort; Schrift, Farbe (`color_r/_g/_b`),
  Lage (`xshift`, `yshift`, `halign`, `valign`) und Kontur lassen den Text neu
  zeichnen und folgen dem Skript deshalb nur aus Init, Song und Beat. AVI:
  `blend`, `adapt`, `persist`, `speedms`.

Ohne Formelfelder und deshalb nicht per Skript steuerbar bleiben Movement
(nur die Bewegungsformel), Render Scale und Debug Bars.

**Text: Schrift wählen.** Das Feld **Schrift** ist eine Auswahlliste aller
installierten Schriften; ein Name lässt sich weiterhin eintippen (importierte
Presets nennen Schriften, die nicht installiert sein müssen — dann nimmt das
System die nächstliegende). Leer = Standardschrift. Das Häkchen **Fett** setzt
**Strichstärke** auf 700 (aus: 400); gezeichnet wird fett ab Strichstärke 600.

**Text: Titel und Interpret anzeigen.** Im Textfeld stehen Platzhalter für die
Tags des laufenden Titels — der Knopf **Tag einfügen** fügt sie an der
Schreibmarke ein:

| Platzhalter | Inhalt |
|---|---|
| `{title}` | Titel (ohne Tag: der Dateiname) |
| `{artist}` `{album}` `{year}` `{genre}` `{track}` | Interpret, Album, Jahr, Genre, Tracknummer |
| `{file}` | Dateiname ohne Pfad und Endung |

Eckige Klammern machen einen Teil **wahlfrei**: er verschwindet, wenn ein Tag
darin leer ist. `[{artist} – ]{title}[ ({year})]` ergibt „New Order – Blue
Monday (1983)", ohne Jahr „New Order – Blue Monday", ohne Interpret „Blue
Monday". Das `;` trennt weiterhin die Wörter: `{title};{artist};{album}` zeigt
die drei nacheinander. Gelesen werden ID3v2/ID3v1 (MP3), Vorbis-Kommentare
(Ogg, FLAC), APE und MP4. Ist kein Titel geladen, zeichnet eine reine
Tag-Vorlage nichts. Die Voreinstellung **Now Playing** bringt eine fertige
Zeile unten im Bild mit.

**Lyrics: Songtext zum laufenden Titel.** Der Knoten **Lyrics** (Effektpalette
→ Bilder) zeigt den Text des laufenden Titels. Den Text sucht LumiViz beim
Titelwechsel, in dieser Reihenfolge — synchron vor unsynchron, nah am Song vor
fern:

1. eingebetteter **synchroner** Text (ID3 `SYLT`, oder ein eingebetteter Text
   mit Zeitmarken)
2. `<Song>.lrc` neben dem Song
3. `<Interpret> - <Titel>.lrc` im Benutzerordner
   (`%APPDATA%\LumiViz Project\LumiViz\lyrics`)
4. eingebetteter unsynchroner Text (ID3 `USLT`, Vorbis `LYRICS`)
5. `<Song>.txt` neben dem Song
6. `<Interpret> - <Titel>.txt` im Benutzerordner

Synchron ist ein Text, sobald er Zeitmarken trägt (`[01:23.45]`) — die Endung
entscheidet nicht. Oben im Editor steht laufend als kleine Tabelle, was
gefunden wurde:

| Zeile | Inhalt |
|---|---|
| **Status** | *Songtext geladen*, *Kein Songtext gefunden …* oder, solange ein Online-Abruf läuft, *…wird geladen…* |
| **Quelle** | woher der Text stammt (eingebettet, Datei neben dem Song, Benutzerordner, LRCLIB) |
| **Zeitmarken** | *synchron* oder *nicht synchron* |
| **Zeilen** | Zeilenzahl |
| **Herkunft** | Herkunftsvermerk eines aus dem Netz geholten Texts |
| **Datei** | Name der gelesenen Datei (voller Pfad im Tooltip); **Ordner öffnen** öffnet ihren Ordner — bei eingebettetem Text gibt es keinen |

| Feld | Bedeutung |
|---|---|
| **Vorschauzeilen** | So viele kommende Zeilen stehen unter der laufenden (0–4), in **Farbe kommender Zeilen**. |
| **Vorschaugröße (%)** | Schriftgröße der Vorschau-Zeilen in Prozent der laufenden Zeile (10–400); ihre Zeilenhöhe geht mit. |
| **Strichstärke der Vorschau (0 = wie Zeile)** | Gewicht der Vorschau-Zeilen: 0 = wie die laufende Zeile, sonst 400 normal oder 700 fett. |
| **X-Verschiebung / Y-Verschiebung der Vorschau (%)** | Versatz der Vorschau-Zeilen gegen ihren gewohnten Platz, in Prozent von Breite und Höhe (negativ = nach links bzw. oben). Die laufende Zeile bleibt stehen. |
| **Zeilenabstand (%)** | Zeilenabstand in Prozent der Schrifthöhe (50–400); 115 ist der Abstand bis Version 1.54. |
| **Wortskalierung (%)** | Größe des Worts, das gerade gesungen wird, in Prozent der Zeile (50–400); 100 = aus. Wirkt nur bei Songtext **mit Wort-Zeiten** (`<mm:ss.xx>` im Text) — ohne sie gibt es kein laufendes Wort. |
| **Eigene Wortfarbe** / **Wortfarbe** | Das laufende Wort in eigener Farbe statt in der Farbe der Stimme. Schon Gesungenes behält die Stimmfarbe, noch nicht Gesungenes **Farbe kommender Zeilen**. |
| **Wortanordnung** | Wie das größere Wort in der Zeile sitzt: **Neu umbrechen** — die Nachbarn rücken zur Seite; **Überlagern** — die Zeile bleibt stehen, das Wort wächst um seine Mitte und liegt über den Nachbarn (ruhiger, mit Lyrics Trail die bessere Wahl). |
| **Wortfluss (ms)** | Zeit, in der die Wortgröße gleitet (0–2000): das neue Wort wächst, während das vorige schrumpft — die Zeile gleitet, statt zu springen. 0 = harter Wechsel. |
| **Wortabstand (%)** | Abstand zwischen den Worten in Prozent des Leerzeichens der Schrift (50–400, 100 = wie die Schrift ihn setzt). Gilt für jede Zeile, die laufende wie die Vorschau, mit und ohne Wort-Zeiten. Ein weiterer Abstand gibt dem vergrößerten Wort Luft zu seinen Nachbarn — vor allem mit **Wortanordnung** Überlagern, wo es sonst über ihnen liegt. Die Zeile wird damit breiter; passt die längste Zeile des Songs nicht mehr, wird die Schrift für den ganzen Song kleiner. Im Skript: `wordspacing` |
| **Farbe (Stimme 1)**, **Farbe Stimme 2**, **Farbe beide Stimmen** | Farbe der laufenden Zeile; bei Duetten je Stimme. Stimm-Marken am Zeilenanfang: `v1:`, `v2:`, `v1+v2:` (auch `M:`, `F:`, `D:`); eine Marke gilt bis zur nächsten. |
| **Mischung** | Wie sich der Text mit dem Bild mischt: **Ersetzen**, **Additiv**, **50/50**, **Subtrahieren**, **Umkehren** (weißer Text kehrt die Farbe darunter um), **XOR**, **Multiplizieren**, **Maximum**, **Minimum** — dieselben Arten wie bei der Karaoke-Ebene (unten). Ab **Subtrahieren** mischt nur die Füllung der Buchstaben, die Kontur bleibt normal; bei Ersetzen, Additiv und 50/50 mischt die Kontur wie bisher mit. Der **Lyrics Trail** hat dasselbe Feld. |
| **Zeitversatz (ms)** | Verschiebt synchronen Text für **alle** Titel: positiv = früher, negativ = später. Eine `[offset:…]`-Zeile in der Datei wirkt zusätzlich. |
| **Versatz für diesen Titel** (eigene Zeile unter der Tabelle) | Derselbe Versatz, aber **nur für den laufenden Titel**. LumiViz merkt ihn sich je Titel (Interpret, Titel, Album, Dauer) in `offsets.json` im Benutzerordner der Songtexte; die Songtext-Datei wird dafür nicht angefasst, und er gilt auch für eingebetteten Text. Er zählt zu **Zeitversatz (ms)** und zu `[offset:…]` dazu. Dasselbe Feld steht als **Titelversatz** im Panel Lyrics Sync. |
| **Nicht synchron: Beats je Zeile** | Unsynchroner Text steht als Block; mit einem Wert > 0 rückt er alle N Beats eine Zeile weiter. |
| **Nicht synchronen Songtext kennzeichnen** | Schreibt „(not synced)" über einen unsynchronen Text — er läuft nicht zum Gesang. |

Synchroner Text läuft an der **Abspielposition** des Players, auch nach dem
Springen im Titel. Trägt die Datei Wort-Zeiten (`<01:23.80>` im Text), füllt
sich die laufende Zeile **Wort für Wort**. **Eine Schriftgröße je Song:**
passt die längste Zeile des Songtexts nicht in die Breite, wird die Schrift
für **alle** Zeilen so weit kleiner gesetzt, dass sie passt (höchstens auf die
Hälfte; was dann noch zu lang ist, wird einzeln weiter verkleinert). Der
Zeilenabstand geht mit, und die Zeilen stehen über den ganzen Song an
derselben Stelle. Schrift, Lage, Kontur und Formelfelder wie beim
Text-Knoten — dazu das Feld **Zeile**: es läuft **einmal bei jedem
Zeilenwechsel** (nach Song, vor Frame) und ist die Stelle für alles, was mit
der Zeile wechseln soll. Es liest
`line` (Nummer der laufenden Zeile, 0 = vor der ersten) und `linecount`; beide
stehen auch in den anderen Feldern bereit. Beispiele: `yshift = -6 - rand(8);`
(jede Zeile etwas anders hoch), `halign = line % 3;` (links, Mitte, rechts im
Wechsel). Auch Zurückspulen und ein neuer Titel gelten als Zeilenwechsel.
Das Feld **Wort** läuft **einmal bei jedem Wortwechsel** (nach „Zeile“, vor
Frame) — nur bei Songtext mit Wort-Zeiten — und liest `word` (Nummer des
Worts, das gerade gesungen wird, 1 = erstes; 0 = keins oder keine
Wort-Zeiten) und `wordcount` (Worte der laufenden Zeile, ohne Wort-Zeiten am
Leerraum gezählt); auch sie stehen in allen Feldern bereit. Beispiel:
`yshift = -6 - word;` (die Zeile steigt mit jedem Wort).

**Unsynchronen Text per Skript weiterrücken.** Zwei Variablen rücken den
stehenden Block: `linetrigger = 1;` eine Zeile weiter, `wordtrigger = 1;` ein
Wort weiter (negativ: zurück). Beide gelten nur für den Frame, in dem sie
gesetzt werden — `linetrigger = b;` im Frame-Feld rückt also auf jeden Beat
eine Zeile. Für einen Text ist das zu schnell; eine Zeile auf jeden vierten
Beat: Init `n = 0;`, Frame
`n = n + b; linetrigger = if(b, equal(n % 4, 0), 0);`. Soll der Text nur in
einem festen Takt weitergehen, reicht **Nicht synchron: Beats je Zeile** ganz ohne
Skript — `linetrigger` ist für alles, was das Feld nicht kann (rückwärts, nur
unter einer Bedingung, im Wechsel mit `wordtrigger`). Der erste `wordtrigger` eines Titels schaltet den Wort-Stand ein:
Gesungenes in der Stimmfarbe, das laufende Wort nach **Wortskalierung** und
**Wortfarbe**, der Rest in **Farbe kommender Zeilen**; `word` und das Feld „Wort“
laufen dann mit. Nach dem letzten Wort einer Zeile beginnt die nächste Zeile
mit ihrem ersten Wort — `wordtrigger = b;` allein führt durch den ganzen
Text. Wer am Zeilenende halten will: `wordtrigger = if(below(word,
wordcount), b, 0);`. **Nicht synchron: Beats je Zeile** wirkt zusätzlich (auf 0
stellen, wenn das Skript rückt); am Textende bleibt der Block stehen. Bei
synchronem Text bestimmt die Abspielposition, die Auslöser wirken dort nicht.

**Was dem Skript wann folgt.** Lage, Größe und Farben — der laufenden Zeile
wie der Vorschau — folgen dem Skript aus **jedem** Feld, auch aus Frame: ein
Knoten mit Skript (oder Modulation) setzt seine Zeilen auf der Grafikkarte aus
einmal gezeichneten Worten zusammen, und Größe, Lage und Farbe kosten dabei
kein neues Zeichnen. Beispiel für einen Puls auf den Beat: Init
`ref = fontheight; p = 0;`, Frame
`p = if(b, 1, p * 0.93); fontheight = ref * (1 + p);`. Die Zahl bestimmt, wie
schnell der Puls abklingt: näher an 1 klingt er länger nach (0.85 ist nach
wenigen Bildern weg, 0.97 steht bei schneller Musik fast dauernd). Sie gilt je
Bild — bei höherer Bildrate klingt derselbe Wert schneller ab. Die Kontur
wächst dabei mit der Schrift. Nur fünf Felder lassen die Worte neu zeichnen und folgen dem Skript
deshalb allein aus Init, Song, Beat, „Zeile“ und „Wort“: **Strichstärke**, **Kursiv**,
**Umrissgröße**, **Strichstärke der Vorschau** und **Wortabstand**. Ein Knoten ohne Skript wird wie bisher
gezeichnet; an den Kanten der Buchstaben können sich beide Wege um Bruchteile
eines Pixels unterscheiden.
Die Karaoke-Ebene hat beide Felder im Reiter *Songtext*. Voreinstellungen: feste Lagen (**Karaoke Bottom**, **Karaoke
Top**, **Karaoke Classic**, **Karaoke Neon**, **Big Centre**, **Three Lines
Left**, **Side Right**, **Subtitle Small**, **Verse Sheet**) und bewegte
Karaoke-Varianten, die per Skript arbeiten: **Karaoke Beat Colours** (neue
Farbe je Beat), **Karaoke Song Colours** (eine Farbe je Song), **Karaoke
Bounce** (Sprung je Beat, Weite im Init) und **Karaoke Flip** (wechselt alle
`flip_beats` Beats zwischen unten und oben). Eine Lyrics-Voreinstellung
ersetzt auch die Skriptfelder des Knotens.

**Songtexte aus dem Netz** (aus, bis du es einschaltest): **Einstellungen → Audio →
Songtexte online suchen**. Findet LumiViz lokal keinen Text, fragt es dann den
Dienst lrclib.net — dabei gehen **Interpret, Titel, Album und Dauer** des
laufenden Titels an diesen Dienst. Gefragt wird nur, wenn Titel und Interpret
bekannt sind; ein Treffer verlangt, dass die Dauer auf zwei Sekunden passt.
Der Dienst ist oft beschäftigt und bittet dann um einen neuen Versuch: LumiViz
fragt für den laufenden Titel von selbst wieder (nach 2, 5, 10, 20 und 40
Sekunden) — so lange steht in der Tabelle *…wird geladen…*, der Text erscheint,
sobald er da ist. Ein
Fund wird gespeichert, damit beim nächsten Mal nichts mehr hinausgeht:
**Geholte Songtexte speichern** wählt den Ort — **Benutzerordner**
(`%APPDATA%\LumiViz Project\LumiViz\lyrics`, Vorgabe) oder **Neben dem Song** (gleicher Name
wie der Song, `.lrc` für synchronen, `.txt` für unsynchronen Text; ist der
Ordner schreibgeschützt, landet der Fund im Benutzerordner). Die Rechte an den
Texten liegen bei Dritten; sie sind für den eigenen Gebrauch gedacht.

**Falscher Text?** Unter der Tabelle im Editor stehen die Knöpfe in zwei
Reihen — oben **Alternativen…** und **Falscher Text**, darunter
**Songtextdatei…** und **Ordner öffnen** (öffnet den Ordner der gezeigten Datei):

- **Alternativen…** sucht bei lrclib.net nach anderen Fassungen. Titel und
  Interpret sind aus den Tags vorbelegt und lassen sich ändern — nützlich bei
  Zusätzen wie „(Feat. …)" oder „(album version)". Die Liste zeigt Album,
  Dauer (mit Abweichung zur Datei), ob der Text synchron ist und die
  Zeilenzahl; die Fassung mit der passendsten Dauer steht oben, die gerade
  gezeigte ist **fett** und trägt den Vermerk *jetzt gezeigt*. Darunter steht der
  Text mit seinen Zeitmarken (farbig abgesetzt). Markierst du bis zu **drei**
  Einträge (Ctrl oder Shift), stehen sie nebeneinander. Läuft der Titel,
  zeigt ein Balken in jeder Spalte, wo der Song gerade ist (**Wiedergabe
  folgen** hält die Stelle im Blick) — so siehst du, welche Fassung zum
  Gesang passt. Der Griff zwischen Liste und Texten teilt die Höhe.
  Ganz oben stehen Titel, **Länge** der Datei und die laufende Spielzeit —
  die Länge ist der Maßstab für die Spalte Dauer. Wechselt der Song,
  bleibt das Fenster beim bisherigen Titel, sagt aber, was jetzt läuft, und
  bietet **Zum laufenden Titel wechseln** an.
  **Diesen Songtext verwenden** über einer Spalte ersetzt die gespeicherte Fassung;
  die bisherige wird dabei nicht gesperrt, das Fenster bleibt offen. Die
  Suche sendet die beiden Suchbegriffe an den Dienst, auch wenn die
  selbsttätige Online-Suche aus ist.
- **Falscher Text** verwirft den gezeigten Text: die geholte Datei wird
  gelöscht und der Eintrag **gesperrt**, er wird nicht wieder geholt. Danach
  öffnen sich die Alternativen. Der Knopf gilt nur für online geholte Texte;
  eine selbst angelegte Datei wird nie gelöscht.

- **Songtextdatei…** weist dem laufenden Titel eine vorhandene `.lrc`- oder
  `.txt`-Datei zu. Sie wird **unverändert kopiert** — in den Benutzerordner
  der Songtexte, unter `<Interpret> - <Titel>` (mit `.lrc`, wenn sie
  Zeitmarken trägt, sonst `.txt`); das Original bleibt, wo es ist. Eine dort
  schon liegende Datei dieses Namens wird ersetzt. Der Text erscheint sofort.
  Die Suchreihenfolge gilt weiter: hat der Titel einen eingebetteten
  synchronen Text oder liegt eine `.lrc` neben dem Song, gewinnt diese —
  LumiViz sagt dir dann, welche Quelle stattdessen gezeigt wird.

Die Sperrliste steht unter **Einstellungen → Audio → Gesperrte Songtexte** (**Anzeigen…**);
**Freigeben** gibt einen Eintrag wieder frei. Sie liegt als `blocked.json` im
Benutzerordner der Songtexte.

**Kein Text beim Dienst?** Hat lrclib.net zu einem Titel nichts — unbekannt,
ohne Text eingetragen oder keine Fassung mit passender Dauer —, merkt sich
LumiViz das und fragt für diesen Titel **7 Tage** nicht wieder (bei als
instrumental eingetragenen Titeln **30 Tage**). In der Tabelle steht dann
gleich *Kein Songtext gefunden — auch online nicht.*, ohne dass etwas hinausgeht.
Danach wird von selbst wieder gefragt, denn der Dienst trägt fehlende Titel
nach. Sofort wieder fragen: **Einstellungen → Audio → Songtexte nicht
gefunden → Erneut nachfragen** vergisst alle gemerkten Titel; dasselbe geschieht, wenn du in der
Sperrliste einen Eintrag freigibst. **Alternativen…** sucht immer, unabhängig
davon. War der Dienst nur beschäftigt oder das Netz weg, wird nichts gemerkt.
Die Merker liegen als `notfound.json` im Benutzerordner der Songtexte.

**Nachsynchronisieren: Panel „Lyrics Sync"** (Ansicht → Panels). Macht aus einem
unsynchronen Text einen synchronen, oder stellt einen synchronen nach. Das
Panel zeigt den Text des laufenden Titels als Liste mit den Spalten **Zeit**,
**Stimme** und **Text**; die Zeile an der Abspielposition steht fett. Darüber läuft die
**Spielzeit** mit, und eine **Wellenform** zeigt vier Sekunden vor und nach
der Abspielposition (rote Marke in der Mitte). Die senkrechten Striche darin
sind die Zeiten der Zeilen, die markierte ist hervorgehoben — so siehst du, ob
ein Strich auf dem Einsatz sitzt. Unter der Wellenform liegt die
**Sprungleiste**: sie reicht über den ganzen Titel und läuft mit.

| Bedienung | Wirkung |
|---|---|
| **Klopfen** (oder Enter bzw. T) | gibt der markierten Zeile die Abspielposition und rückt zur nächsten Textzeile. Enter und T gelten im ganzen Panel — auch nach einem Klick in den Wort-Streifen, auf einen Schalter oder einen Schieber —, nur nicht in den Eingabefeldern (**Titelversatz**, **Vorlauf**, Zeit per F2) |
| **−100 ms** / **+100 ms** | verschiebt die markierten Zeilen |
| **Ab hier −** / **Ab hier +** | verschiebt alle Zeilen ab der ersten markierten |
| **Zeit löschen** | nimmt den markierten Zeilen die Zeit |
| F2 in der Spalte **Zeit** | Zeit von Hand eintragen (`mm:ss.xx`) |
| Doppelklick auf eine Zeile | springt im Titel vor die Zeile (Vorhören) — um die Zeit im Feld **Vorlauf** |
| **Vorlauf** (0–10 s, Vorgabe 1,5 s) | wie weit vor der Zeile der Doppelklick ansetzt; 0 = genau auf der Zeile. Wird über den Neustart gemerkt und steht auch im Kontextmenü der Liste |
| **Sprungleiste** (unter der Wellenform) | Klicken oder Ziehen springt an diese Stelle des Titels — auch dorthin, wo noch keine Zeile eine Zeit hat. Pfeiltasten: eine Sekunde, Bild auf / Bild ab: fünf |
| Rechtsklick auf eine Zeile | Kontextmenü, das sich nach der Zeile richtet: mit Zeit **Zur Zeile springen**, **… s vor die Zeile springen**, Verschieben und **Zeit löschen**; ohne Zeit **Zur letzten Zeile mit Zeit davor springen** (dorthin, wo das Klopfen weitergeht); bei Textzeilen **Zeile klopfen** (mit **Wörter**: **Wort tippen: …**) und **Stimme**; mit Wort-Zeiten **Wortzeiten löschen**. Immer da: **Vorlauf**, **Wörter**, **Wiedergabe folgen**, und **Rückgängig** / **Wiederholen**, sobald es etwas zurückzunehmen gibt. Was für die Zeile nicht geht, steht gar nicht erst im Menü |
| Rechtsklick auf ein Wort im Streifen | **Zum Wort springen**, **… s vor das Wort springen**, **Wort klopfen**, **Wort −100 ms** / **+100 ms**, **Wortzeiten der Zeile löschen** — wieder nur, was für das Wort geht |
| **▶** in der Spalte **Springen** | springt genau auf die Zeit der Zeile |
| Klick in die Wellenform | springt an diese Stelle |
| **Neu laden** | nimmt den Text des laufenden Titels neu — ungespeicherte Zeiten gehen dabei verloren |
| **Speichern** | schreibt eine `.lrc` neben die Textdatei (gleicher Name); bei eingebettetem Text dorthin, wo geholte Texte landen |
| **Rückgängig** / **Wiederholen** (Ctrl+Z / Ctrl+Y in der Liste) | nimmt den letzten Schritt an den Zeiten zurück (Klopfen, Verschieben, Zeit löschen, Zeit von Hand) bzw. stellt ihn wieder her. Nach **Rückgängig** ist wieder die Zeile markiert, an der der Schritt begann — ein verklopfter Einsatz lässt sich gleich neu klopfen. **Speichern** und **Neu laden** leeren die Geschichte |
| **Stimme 1** / **2** / **Beide** (oder 1, 2, 3 in der Liste) | Duett: legt fest, wer die markierten Zeilen singt. Die Spalte **Stimme** zeigt es (1, 2, 1+2), der Lyrics-Knoten färbt danach (**Farbe (Stimme 1)**, **Farbe Stimme 2**, **Farbe beide Stimmen**). Gespeichert wird die Stimme als Marke am Zeilenanfang (`v1:`, `v2:`, `v1+v2:`). Sobald eine Zeile eine Stimme trägt, zählen Zeilen ohne Angabe als Stimme 1; ein Text ganz ohne Stimmen bleibt ohne Marken |
| **Wörter** | Wort-Zeiten klopfen: unter der Liste erscheint ein Streifen mit den Worten der markierten Zeile und ihren Zeiten. **Klopfen** gibt dann dem gewählten Wort die Abspielposition und rückt zum nächsten; nach dem letzten Wort geht es mit dem ersten Wort der nächsten Zeile weiter. Das erste Wort trägt die Zeit der Zeile. Ein Klick auf ein Wort wählt es zum Neu-Klopfen; **−100 ms** / **+100 ms** verschieben mit **Wörter** das gewählte Wort. In der Wellenform stehen die Wort-Zeiten der markierten Zeile als zusätzliche Striche |
| **Wörter leeren** (nur mit **Wörter**) | nimmt den markierten Zeilen die Wort-Zeiten; die Zeit der Zeile bleibt |
| **Titelversatz** | verschiebt den **ganzen** Text dieses Titels (positiv = früher), ohne die Zeiten der Zeilen zu ändern; wirkt sofort und wird je Titel gemerkt — **Speichern** ist dafür nicht nötig. Sitzt ein fertiger Text gleichmäßig daneben, ist das der kürzeste Weg |
| **Tempo** (Schieber, 50–100 %) | spielt den Titel langsamer ab, damit sich Zeilen und vor allem Worte in Ruhe klopfen lassen. Der Ton wird dabei tiefer (bei 50 % eine Oktave). Die geklopften Zeiten bleiben Zeiten im Titel — sie passen bei normalem Tempo, umrechnen musst du nichts. Das Tempo gilt nur, **solange das Panel sichtbar ist**: liegt es hinter einem anderen Reiter oder ist es geschlossen, läuft der Titel mit 100 %; der Schieber behält seinen Wert und gilt wieder, sobald das Panel zu sehen ist. Ein Titelwechsel ändert das Tempo nicht |

Jede Änderung geht sofort an den Lyrics-Knoten — du siehst im Bild, was du
klopfst. Gespeichert wird erst mit **Speichern**, und nur, wenn jede Textzeile eine
Zeit hat (Leerzeilen brauchen keine). **Wort-Zeiten** werden je Zeile nur
gespeichert, wenn **alle** ihre Worte eine haben — eine halb geklopfte Zeile
geht als gewöhnliche Zeile in die Datei, ihre Wort-Zeiten sind danach weg;
die Statuszeile nennt vorher, wie viele Zeilen das betrifft. Verschiebst du
eine Zeile, gehen ihre Wort-Zeiten mit. Die bisherige `.txt` bleibt liegen; die
Suche nimmt ab dann die `.lrc`. Wechselt der Titel, während ungespeicherte
Zeiten da sind, bleibt deine Arbeit im Panel stehen, bis du speicherst oder
**Neu laden** drückst.

**Lyrics Trail: die alte Zeile verwehen lassen.** Der Knoten **Lyrics Trail**
(Effektpalette → Bilder) zeichnet die Zeile, die eben zu Ende ging, noch
einmal — an seiner eigenen Stelle der Kette. Er hat keinen eigenen Text und
keine eigene Schrift: beides leiht er sich vom Lyrics-Knoten. Was in der Kette
*nach* ihm kommt, lässt die Zeile verschwinden. Das Muster:

```
Effect List            (Clear every frame aus, Input: Ignore, Output: Additive)
├─ Blitter Feedback    scale 35 — zieht das Bild der Liste zur Mitte, „nach hinten"
├─ Fadeout             4 — lässt es verblassen
└─ Lyrics Trail        zeichnet die alte Zeile frisch hinein
Lyrics                 die laufende Zeile, wie gewohnt
```

| Feld | Bedeutung |
|---|---|
| **Lyrics-Knoten** | Name des Lyrics-Knotens, dem der Trail folgt; leer = der erste der Kette |
| **Haltezeit (ms)** | so lange wird die alte Zeile gezeichnet; danach tragen die Effekte sie weg |
| **X-Verschiebung / Y-Verschiebung (%)** | Versatz gegen die Stelle, an der die Zeile stand (negativ = nach oben) |
| **Eigene Farbe** / **Farbe** | eigene Farbe statt der, die die Zeile hatte — die Zeile wird dafür einfarbig neu gezeichnet |
| **Mischung** | wie beim Lyrics-Knoten |
| Skriptfelder **Init**, **Frame**, **Beat**, **Zeile** | alle Felder des Knotens sind Variablen. **Zeile** läuft **einmal je gegangener Zeile** (vor Frame) — der Ort, um jede Zeile anders loszuschicken |

Im Feld **Zeile** — und danach in allen Feldern des Trails — stehen `line` (die
Nummer der Zeile, die **eben ging**, also die, die der Trail zeichnet) und
`linecount` bereit. Am Lyrics-Knoten meint `line` dagegen die **laufende**
Zeile: jeder Knoten nennt die, die er zeichnet. Beispiel:
`xshift = rand(21) - 10; yshift = -6 - rand(8);` lässt jede Zeile in eine
andere Richtung wehen; `blendstrength = if(line % 2, 100, 50);` jede zweite
schwächer. Auf eine Pause-Zeile läuft „Zeile“ nicht noch einmal. Ein Feld „Wort“
hat der Trail nicht.

Der Trail zeigt **das Bild, das stand**: der Lyrics-Knoten hebt das Bild der
laufenden Zeile auf und gibt es beim Zeilenwechsel an den Trail weiter. Was
die Zeile im Augenblick des Wechsels zeigte, weht also weg — Wort für Wort
Gesungenes in seinen zwei Farben, eine verkleinerte lange Zeile, und die
Stelle, an der sie stand, auch wenn ein Skript sie bewegt (etwa die
Voreinstellungen *Karaoke Bounce* und *Flip*). Hat der Lyrics-Knoten die
Zeile nicht selbst gezeichnet (er ist ausgeschaltet, oder du bist im Titel
gesprungen), zeichnet der Trail sie aus dem Text neu, ganz in der Farbe der
Zeile; mit **Eigene Farbe** tut er das immer. Auf eine **Pause-Zeile** (Zeit
ohne Text) folgt kein zweiter Trail: die Zeile davor weht einmal weg, wenn
die Pause beginnt. Bei **unsynchronem Text** gibt es keine Zeiten; dort
zeichnet der Trail die Zeile, die der Lyrics-Knoten eben verlassen hat, wenn
dieser mit **Nicht synchron: Beats je Zeile** weiterrückt. Dafür muss der
Lyrics-Knoten eingeschaltet sein (bei synchronem Text genügt es, dass es ihn
gibt). Eine zu langsame Drift (Blitter
Feedback **Skalierung** 33) lässt die Zeile zu einem Strich schrumpfen, statt sie
wegzutragen — 35 und mehr wirkt. Ein fertiges Beispiel steht in
`asset/effectchain/20261001.mix.lvfx2` (Liste „Lyrics Trail List").

**Karaoke-Ebene: Songtext über jedem Preset.** Mit **Karaoke an** im Panel
**Karaoke** (Ansicht → Panels) zeigt LumiViz den Songtext des laufenden Titels über **allem**,
was als Kette läuft — auch über importierten AVS- und MilkDrop-Presets, ohne
dass die Kette einen Lyrics-Knoten braucht. Die Ebene liegt über dem fertigen
Bild: sie wird von den Effekten des Presets nicht mitgezogen oder verwischt.
Sie zeichnet die laufende Zeile unten mittig mit einer Vorschau-Zeile, dazu
den Trail (die eben beendete Zeile weht nach hinten weg). Hat das laufende
Preset selbst einen **eingeschalteten** Lyrics-Knoten, **gewinnt das Preset**:
es zeigt den Text auf seine Art, und die Ebene tritt zurück — der Text steht
nie doppelt da. Das Panel zeigt dann neben dem Schalter **Preset zeigt eigenen
Songtext** — so ist erklärt, warum der Schalter gerade nichts zu ändern scheint.
In Screenshots aus der App ist die Ebene enthalten. Ein- und ausschalten
lässt sich die Ebene auch über **Ansicht → Karaoke** und mit **Ctrl+K**; alle
drei zeigen denselben Zustand.

Das **Aussehen der Zeile** stellst du im Karaoke-Panel im Reiter **Songtext**
ein — dieselben Felder wie am Lyrics-Knoten einer Kette (Schrift, Farben,
Lage, Vorschau-Zeilen, Kontur, Skripte, die Zeile **Preset** mit den
Lyrics-Voreinstellungen und die Songtext-Tabelle). Jede Änderung gilt sofort
und bleibt über den Neustart erhalten. Den Stand der ganzen Ebene (Zeile und
Trail) hältst du als **Karaoke-Preset** (`.lvkar`) fest — über die
**Preset-Zeile** oben im Panel, dieselbe wie im Panel *Effektkette* (siehe
§9 „Die Preset-Zeile"): **Speichern unter…** legt ihn an einem Ort deiner Wahl ab,
**Speichern** schreibt in das laufende Karaoke-Preset, **Laden…** und das Dropdown
holen einen Stand zurück, **Standard** stellt das mitgelieferte Aussehen wieder
her. Hat die Ebene ungespeicherte Änderungen, fragt LumiViz vor dem Laden und
vor „Standard“ nach. Beim Beenden fragt es nicht: die laufende Ebene bleibt
ohnehin erhalten. Im **Effekt-Browser** erscheinen sie mit einem
eigenen Icon (Mikrofon im Kreis); ein **Doppelklick** lädt das Karaoke-Preset
in die Ebene — die Effektkette bleibt, wie sie ist, und das Karaoke-Panel
zeigt den neuen Stand. Ist die Ebene aus, schaltet der Doppelklick sie dabei
**ein** (wer ein Karaoke-Preset öffnet, will es sehen); das Laden im
Karaoke-Panel selbst (Dropdown, **Laden…**) lässt den Schalter, wie er ist.
Die laufende Ebene (`current.lvkar` im Benutzerordner) zeigt der Effekt-Browser
nicht — sie ist kein Preset, sondern der Stand, der sich bei jeder
Änderung selbst schreibt.

Der **Trail** hat seinen eigenen Reiter **Lyrics Trail**: oben **Trail an**
(aus = die Zeile steht ohne Nachwehen da), darunter eine kurze Liste von
Modulen, die nur auf dem Bild des Trails arbeiten — mitgeliefert Blitter
Feedback (lässt die alte Zeile nach hinten wegziehen) und Fadeout (lässt sie
verblassen). Mit **+** öffnet sich die Palette; sie zeigt hier nur Module, die
ein Bild **umformen** oder **färben** — was selbst zeichnet oder steuert,
gehört nicht in den Trail und lässt sich auch nicht hineinziehen. Am Ende der
Liste steht fest der **Lyrics Trail**: er lässt sich nicht entfernen und
bleibt immer das Letzte. An ihm stellst du Haltezeit, Versatz, eigene Farbe
und mit **Mischung** / **Mischstärke (%)** ein, wie sich der Trail mit dem
Bild mischt.

**Trail-Presets.** Die Zeile **Trail-Preset** unter **Trail an** hält die
Trail-Liste als Ganzes fest — alle Module samt dem Lyrics Trail am Ende. Eine
Auswahl im Dropdown **ersetzt nur den Trail**: Schrift, Farben und Lage der
Zeile bleiben, **Trail an** ebenso. Oben stehen die mitgelieferten Presets,
unter dem Strich deine eigenen:

| Preset | Was es tut |
|---|---|
| **Drift Up** | das mitgelieferte Aussehen: die alte Zeile zieht nach hinten, steigt und verblasst |
| **Fall Back** | schrumpft schnell zur Mitte, kurzer Nachzug |
| **Zoom Burst** | wächst dem Betrachter entgegen und löst sich auf |
| **Swirl** | dreht sich beim Verwehen um die Bildmitte |
| **Smoke** | weich, steigt langsam und schlängelt sich dabei |
| **Echo** | keine Bewegung: ein versetztes Nachbild, das lange steht und langsam verblasst |
| **Wave** | wellige Verformung, die zur Mitte zieht |
| **Melt** | läuft nach unten weg |

Änderst du etwas an der Liste, steht oben im Dropdown **(ungespeichert) – Name**;
passt die Liste zu keinem Preset, **(eigenes)**. **Speichern unter…** speichert die
Liste unter einem Namen als eigenes Trail-Preset (Benutzerordner
`karaoke/trails`, Endung `.lvtrail`); ein eigenes Preset mit dem Namen eines
mitgelieferten verdrängt es. **Löschen** löscht das gewählte eigene Preset —
mitgelieferte lassen sich nicht löschen. Wählst du ein Preset, während die
Liste zu keinem passt, fragt LumiViz vorher nach. Ein Karaoke-Preset
(`.lvkar`) trägt weiterhin die ganze Ebene samt Trail; ein Trail-Preset ist
der Weg, nur den Trail zu tauschen.

**Trail-Presets und die Effektkette.** Dieselben Presets gehen auch in eine
Kette und kommen aus ihr heraus — per Rechtsklick im Baum des Panels
**Effektkette**:

- **Trail-Preset hinzufügen ▸ Name** fügt das Preset als **Effect List** ein: an
  einer Liste hinein (ans Ende), an einem anderen Knoten direkt darunter, auf
  der freien Fläche ans Ende der Kette. Die Liste heißt wie das Preset und
  mischt **Additiv** ins Bild. Ihr Lyrics Trail folgt dem ersten
  Lyrics-Knoten der Kette — ohne einen solchen zeigt sie nichts, und sie
  gehört **vor** ihn (wie im Muster oben).
- **Als Trail-Preset speichern…** (nur an einer Effect List) speichert die Liste
  mit allem, was darin steht, als eigenes Trail-Preset; es erscheint danach
  im Karaoke-Panel. Hat die Liste keinen Lyrics Trail, bekommt das Preset
  einen ans Ende. Für die Ebene zählt nur der Inhalt: wie die Liste in der
  Kette hieß und mischte, geht nicht mit.

Eine Effect List, die einen Lyrics Trail enthält, erkennt der Baum als
**Trail-Liste**: in der Spalte **Typ** trägt sie das Icon der Trail-Presets
(das LumiViz-Icon mit einem Kometen im Kreis) statt des gewöhnlichen — egal,
ob sie aus einem Trail-Preset stammt oder von Hand gebaut ist.

Rechnet ein Preset mit **Render Scale** in kleinerer
Auflösung, bleibt die Zeile der Ebene trotzdem scharf — sie wird in der
Auflösung des Fensters gezeichnet; nur der Trail folgt der Auflösung des
Presets.

Wie sich die Zeile mit dem Bild dahinter **mischt**, stellst du im Reiter
**Songtext** ein: Feld **Mischung** und daneben **Mischstärke (%)** von 0–100.
Die Stärke nimmt nur die Füllung der Buchstaben zurück, die Kontur bleibt
stehen. Beide Felder gibt es genauso am Lyrics-Knoten und am Lyrics Trail
einer Kette. Für den Trail der Ebene stehen dieselben beiden Felder am Lyrics
Trail im Reiter *Lyrics Trail* (Vorgabe: Additiv, 100 %). (Bis Version 1.45 standen
Mischart und Stärke der Ebene unter Einstellungen → Audio — die dort gewählten
Werte werden beim ersten Start übernommen.)

| Mischart | Wirkung |
|---|---|
| **Normal** | deckend über dem Bild (Vorgabe der Zeile) |
| **Additiv** | hellt auf (Vorgabe des Trails) |
| **50/50** | halb Text, halb Bild |
| **Subtrahieren** | dunkelt ab |
| **Umkehren** | weißer Text kehrt die Farbe darunter um; mit weniger Stärke nur teilweise — bei 50 % wird aus jeder Farbe Mittelgrau |
| **XOR** | bitweises Exklusiv-Oder wie in AVS; bei weißem Text wie Umkehren, bei farbigem bunt |
| **Multiplizieren** · **Maximum** · **Minimum** | wie bei den Effect Lists; mit weißem Text bleiben von Multiplizieren und Minimum nur die Konturen |

Bei jeder Mischart außer Normal mischt nur die **Füllung** der Buchstaben —
die Kontur bleibt normal gezeichnet, damit der Text lesbar bleibt. Über
mittelgrauem Bild geben Umkehren und XOR wenig Kontrast; dort trägt die Kontur.

**Zwei Fassungen desselben Songs.** Im Benutzerordner heißt die Datei
`<Interpret> - <Titel>`. Geholte Texte tragen dazu die Dauer des Titels
(`[length:…]`); passt sie nicht zum laufenden Titel (mehr als 2,5 s
Unterschied), gilt die Datei für ihn nicht, und sein Text liegt unter
`<Interpret> - <Titel> [m-ss]`. So überschreiben sich Album- und
Single-Fassung nicht mehr. Dateien ohne Dauerangabe gelten für jede Fassung.

**Wiederholte Zeilen.** Folgt dieselbe Zeile mehrmals hintereinander, blendet
sie kurz vor jeder Wiederholung zur Vorschau-Farbe und ist mit dem Einsatz
wieder da — so sieht man, wann die Wiederholung beginnt.

Jede so gespeicherte Datei trägt oben ihren **Herkunftsvermerk** — Dienst,
Kennung des Eintrags und Datum:

```
[re:LumiViz]
[source:LRCLIB id 3396226, fetched 2026-10-01]
```

Die beiden Kopfzeilen erscheinen nicht im Bild. Die Tabelle im Editor des
Lyrics-Knotens zeigt den Vermerk in der Zeile **Herkunft**, auch nach einem
Neustart. Dateien, die du selbst anlegst, bekommen keinen Vermerk.

**Fenstergröße ändern.** Das Bild der Effektkette und jeder Effect List bzw.
Host-Gruppe wird beim Größenwechsel in die neue Größe übernommen (wie in AVS
„reuse image on window resize"). Nachzüge — Blur, Fadeout, Trails — laufen beim
Ziehen am Fensterrand weiter, statt abzubrechen und sich neu aufzubauen.

**Skript aktiv** — gleich unter Name und Beschreibung, bei jedem Knoten mit
Formelfeldern: ausgeschaltet läuft der Knoten, **als stünden seine Felder
leer** (Init, Frame, Beat, Punkt, Song). Der Code bleibt gespeichert — zum
Vergleichen mit und ohne Skript, ohne etwas zu löschen. Shader (GLSL/HLSL)
sind davon nicht betroffen. Die Effect List hat dafür wie bisher ihr eigenes
„Listencode verwenden“, Milkdrop-Nodes haben ihre Skripte im Preset. Ein Host
Switcher mit abgeschaltetem Skript wechselt weiter nach Zeit und Songwechsel.

**Song** — ganz unten im Editor jedes Knotens mit Frame-Feld: läuft **einmal
bei jedem Songwechsel**, direkt vor dem Frame-Feld, und sieht dieselben
Variablen wie die anderen Felder des Knotens. Damit reagiert ein Preset auf
einen neuen Titel — etwa eine neue Farbe würfeln oder einen Zähler
zurücksetzen:

```
Song:   farbe = rand(6); zaehler = 0;
```

Bei der Effect List wirkt das Song-Feld nur mit eingeschaltetem Listen-Code
(wie Init und Frame). Movement und Milkdrop-Nodes haben (noch) keins.

> **Movement ist die Ausnahme.** Es baut eine *statische* Tabelle — sein
> Punkt-Code läuft nur, wenn sich Größe oder Text ändern. Ein Wert, der sich
> über die Zeit ändert (ein Beat-Zähler etwa), kann das Bild dort nicht bewegen.
> Für Zeitabhängiges ist **Dynamic Movement** der richtige Knoten; der Editor
> weist darauf hin.

### Shape: eine Form aus Kreisen zeichnen

Der Knoten **Shape** (Effekt-Palette → Bilder) zeichnet die Konturen einer
Form-Datei (`.lvcontour`) als Linien. Er zeichnet sie nicht einfach nach: jede
Kontur wird aus einer Reihe von Kreisbewegungen zusammengesetzt, und der
Regler **Teiltöne** sagt, wie viele davon mitspielen. Mit einem Teilton ist
jede Form eine Ellipse, mit wenigen eine runde Ahnung der Zeichnung, mit vielen
die Zeichnung selbst. Der Knoten hört nicht auf den Ton — er zeichnet auch zu
einem Song —, aber seine Skriptfelder können ihn auf den Ton antworten lassen.

Sechs Formen kommen mit: Kreis, Quadrat, Dreieck, Stern, Herz sowie Herz und
Stern (zwei Konturen). Eigene Formen liegen im Benutzerordner unter `contours`
und stehen in der Liste mit „(eigene)"; gezeichnet werden sie im Fenster **Form
bearbeiten** (§16, Instrument-Creator). Wird dort eine Form gespeichert, die ein
Knoten zeigt, zeichnet er gleich die neue Fassung.

| Feld | Bedeutung |
|---|---|
| **Form** | die Form: eine mitgelieferte, eine eigene, oder mit **Durchsuchen...** eine `.lvcontour` von irgendwo (der Knoten merkt sich den Pfad, die Datei bleibt, wo sie ist). Fehlt die Datei, wird nichts gezeichnet, und das Panel sagt es |
| **Kontur** | **Alle angehakten** — jede Kontur, die in der Form einen Haken trägt — oder eine einzelne beim Namen |
| **Teiltöne** | 1 bis 512, auch Zwischenwerte: bei 3,5 spielt der vierte Teilton halb mit, die Form wächst also weich |
| **Punkte** | Punkte der Linie je Kontur (16 bis 4096). Mehr Punkte zeichnen feiner; so oft läuft auch das Feld Punkt |
| **Linienbreite** | Strichbreite in Pixeln |
| **X-Verschiebung / Y-Verschiebung (%)** | Lage gegen die Bildmitte, in Prozent der Breite und Höhe (negativ = nach oben) |
| **Größe (%)** | 100 = die ganze Form füllt die kürzere Seite des Bilds. Bei mehreren Konturen steht jede an ihrer Stelle in der Form — eine einzelne ist dann kleiner |
| **Drehung (°)** | Drehung gegen den Uhrzeigersinn |
| **Eigene Farbe verwenden** / **Farbe** | eine Farbe für alles statt der Farben der Konturen |
| **Linienmischung** | wie sich die Linie mit dem Bild mischt — dieselben zehn Arten wie bei SuperScope. Ein **Set Render Mode** davor gewinnt, bei Mischart und Breite |
| **Kreise zeigen** | zeigt die Kreise und Arme, aus denen die Form entsteht: jeder Kreis sitzt auf dem Rand des vorigen, die Spitze des letzten Arms fährt die Form ab. So viele Kreispaare wie *Teiltöne* |
| **Tempo (Umläufe/s)** | wie schnell die Spitze umläuft (nur mit „Kreise zeigen") |
| Skriptfelder **Init**, **Frame**, **Beat**, **Punkt** | siehe unten; dazu **Song** wie an jedem Knoten |

**Die Skriptfelder.** In **Init**, **Frame**, **Beat** und **Song** ist jeder
Regler eine Variable: `harmonics`, `points`, `linewidth`, `xshift`, `yshift`,
`size`, `rotation`, `contour`, `lineblend`, `showcircles`, `speed`,
`useowncolor` und `color_r`, `color_g`, `color_b`. `contour` nimmt die Nummer
einer Kontur (0 = alle mit Haken); `rotation` darf über 360 hinauslaufen.
Beispiel: Beat `harmonics = 3;` und Frame
`harmonics = harmonics + (64 - harmonics) * 0.06;` lassen die Form bei jedem
Beat zu einem runden Klecks zusammenfallen und wieder scharf werden.

**Punkt** läuft einmal je Punkt der Linie und darf den Punkt versetzen und
färben:

| Variable | |
|---|---|
| `i` | die Stelle im Umlauf der Kontur, 0 bis 1 |
| `x`, `y` | der Punkt der Form, vor Lage, Größe und Drehung; `y` zeigt nach unten wie bei SuperScope. Lesen und setzen |
| `v` | die Wellenform des Tons an dieser Stelle, −1 bis 1 |
| `contour` | die Nummer der Kontur, die gerade gezeichnet wird |
| `red`, `green`, `blue` | die Farbe des Punkts, mit der Farbe der Linie vorbelegt |
| `skip` | über 0,5: die Linie in diesen Punkt entfällt |

Beispiel: `r = 1 + v * 0.35; x = x * r; y = y * r;` schiebt jeden Punkt mit
der Wellenform nach außen — die Form zittert im Ton. `skip = above(i, 0.5);`
zeichnet nur die erste Hälfte des Umlaufs. Die Kreise von „Kreise zeigen"
zeichnen weiter die unverformte Form.

Neun **Voreinstellungen** zeigen, was geht: *Heart* (die Form allein),
*Epicycles* (Kreise zeigen), *Harmonics Sweep* (Teiltöne läuft auf und ab),
*Beat Harmonics*, *Beat Pulse* (Größe springt im Beat), *Bass Spin* (Drehung
folgt dem Bass), *Wave Outline* und *Rainbow Outline* (Punkt), *Contour
Switch* (im Beat die nächste Kontur). Jede bringt Form, Größe, Teiltöne und
alle vier Skriptfelder mit; Strichbreite, Farbe und Mischart bleiben, wie du
sie hast.

Ein Nachleuchten hat der Knoten nicht von sich aus. Es entsteht wie bei
SuperScope: in einer Effect List ohne *Jeden Frame leeren*, mit einem
**Fadeout** davor.

### XY Scope: links gegen rechts

Der Knoten **XY Scope** (Effekt-Palette → Scopes & Quellen) zeichnet den Ton als Bild:
jeder Abtastwert ist ein Punkt, die linke Seite gibt seine Lage waagrecht, die
rechte senkrecht (ein positiver Wert rechts liegt oben). Ein Mono-Ton — beide
Seiten gleich — ist eine schräge Linie, ein breites Stereobild eine Wolke, und
ein Ton, dessen Seiten zwei verschiedene Schwingungen tragen, zeichnet eine
Figur. Der Knoten liest die Werte genauer als die Skriptfunktion `getosc`,
die auf 256 Stufen rundet.

| Feld | Bedeutung |
|---|---|
| **Gain** | Verstärkung beider Seiten (0,1 bis 16). Bei 1 füllt ein Ton mit vollem Pegel die eingestellte Größe |
| **Zeichnen** | **Linien** — ein Zug durch alle Werte — oder **Punkte** — ein Punkt je Wert. Bei lautem, dichtem Material zeigen Punkte die Form oft besser |
| **Linienbreite** | Strichbreite in Pixeln; bei Punkten der Durchmesser |
| **45° drehen** | dreht das Bild um 45 Grad: ein Mono-Ton steht dann senkrecht, wie bei einem Goniometer |
| **X-Verschiebung / Y-Verschiebung (%)** | Lage gegen die Bildmitte (negativ = nach oben) |
| **Größe (%)** | 100 = voller Pegel füllt die kürzere Seite des Bilds |
| **Farbe aus** | **Tabelle** — die ganze Linie in einer Farbe, die von Bild zu Bild durch **Farben** wandert — oder **Verlauf** — der gewählte Verlauf läuft entlang der Linie, vom ersten Wert zum letzten |
| **Linienmischung** | wie bei Shape und SuperScope; ein **Set Render Mode** davor gewinnt |
| Skriptfelder **Init**, **Frame**, **Beat**, **Punkt** | wie bei Shape; dazu **Song** |

In Init, Frame, Beat und Song sind die Regler Variablen: `gain`, `drawmode`
(0 Linien, 1 Punkte), `linewidth`, `rotate45`, `xshift`, `yshift`, `size`,
`colorsource`, `lineblend`. Beispiel: Beat `gain = 2.5;` und Frame
`gain = gain + (1 - gain) * 0.12;` blasen das Bild bei jedem Beat auf.

**Punkt** läuft einmal je Abtastwert: `i` ist die Stelle im Block (0 bis 1),
`x` der linke und `y` der rechte Wert (nach Gain, vor Drehung, Größe und Verschiebung;
anders als bei SuperScope und Shape zeigt `y` hier nach oben, weil es die
rechte Seite ist), dazu `red`, `green`, `blue` und `skip`. Beispiel:
`y = x; x = i * 2 - 1;` macht aus dem Scope ein Oszilloskop der linken Seite.

Ein Bild bekommt 512 Werte je Seite, das sind knapp 12 Millisekunden Ton. Ein
Ton unter rund 86 Hz zeigt darin keinen ganzen Umlauf — die Figur bleibt offen.
Ein Nachleuchten schließt die Lücke: der Knoten in einer Effect List ohne
*Jeden Frame leeren*, mit einem **Fadeout** davor. Das Scope zeichnet die Summe
dessen, was spielt; eine einzelne Figur steht nur, wenn eine Schicht allein
und ohne Echo und Hall klingt.

Sechs **Voreinstellungen**: *Goniometer* (45° drehen, Punkte), *Lissajous*
(Linien mit Verlauf), *Beat Zoom*, *Slow Spin* (Punkt dreht das Bild langsam),
*Rainbow Trace* (Punkt färbt entlang der Linie), *Corner Meter* (klein in der
Ecke oben rechts, als Messgerät über einem anderen Bild).

### Werte ohne Formel bewegen (Modulation)

Neben vielen Zahlfeldern steht ein kleiner **~**-Knopf. Er lässt das Feld um
seinen Reglerwert schwingen oder pumpen — ganz ohne Formel:

| Einstellung | Bedeutung |
|---|---|
| **Quelle** | **Bass**, **Mitten**, **Höhen**, **Pegel** (Lautstärke) und **Beat-Hüllkurve** (springt beim Beat hoch und klingt ab) bewegen das Feld nur in eine Richtung (0..1). Die **LFOs** (Sinus, Dreieck, Sägezahn, Rechteck, Zufall) schwingen nach oben und unten (−1..1). |
| **Tiefe** | Wie weit: 1 = der ganze Bereich des Felds, 0,1 = ein Zehntel. Negativ kehrt die Richtung um. Felder ohne festen Bereich bewegen sich um den entsprechenden Anteil ihres Reglerwerts. Der Wert bleibt immer im erlaubten Bereich. |
| **Rate** | Nur LFOs: Schwingungen pro Sekunde (Hz). |
| **Beat-Sync** | Nur LFOs: schwingt **im Takt der Musik** statt frei. Der Wert ist die Länge einer Schwingung in Beats — 4 = ein Takt, 1 = je Beat, 0,5 = zweimal je Beat. Die Schwingung beginnt auf dem Beat; alle Takt-LFOs laufen gleich. **aus** = es gilt **Rate**. Das Tempo misst LumiViz aus den erkannten Beats; fällt ein Beat aus, läuft der LFO im letzten Tempo weiter. |
| **Glättung** / **Decay** | Audio-Quellen: wie stark geglättet wird (Sekunden). Beat-Hüllkurve: wie schnell sie nach einem Beat abklingt. |
| **Aktiv** | Diese eine Modulation ein/aus. |

Ist eine Modulation gesetzt, ist der **~**-Knopf hervorgehoben, und daneben
steht der aktuelle Wert (**→ 0.73**). **Entfernen** im Dialog löscht sie.
Sobald ein Knoten Modulationen trägt, erscheint oben der Schalter
**Modulation aktiv** — aus, und alle Felder stehen auf ihrem Reglerwert.

Die Reihenfolge je Bild: **Regler → Modulation → Formel.** Eine Formel sieht
den modulierten Wert und darf ihn überschreiben. Modulationen wirken auch bei
ausgeschaltetem *Skript aktiv*. Sie werden mit der Kette gespeichert.

Modulierbar sind die Zahlfelder der Knoten mit Formelfeldern, dazu
**SuperScope** (Punktzahl, Linienbreite, Punktgröße, Zyklus-Frames), **Effect
List** (Alpha Eingang/Ausgang, Puffer Eingang/Ausgang, Beat-Frames), **Host-Gruppe** (Alpha
Ausgang, Dauer der Überblendung), **Dynamic Movement** (Quellpuffer), **Host
Switcher** (Umschalten nach), **Text**
(Wortdauer, Beat-Haltezeit), **AVI** (Nachwirkung, Frame-Dauer) und Debug Bars (Bahntempo).
Zwei Besonderheiten:

- **SuperScope, Punktzahl:** jede Änderung des modulierten Werts setzt `n`
  im Skript neu — wie eine Reglerbewegung. Ein Skript, das `n` selbst setzt,
  gewinnt nur in den Slots, die danach laufen.
- **Effect List mit Listen-Code:** `alphain` und `alphaout` stehen zu Beginn
  jedes Bilds auf dem Reglerwert bzw. dem modulierten Wert (wie in AVS). Der
  Frame-Code sieht ihn und darf ihn überschreiben; er schreibt ihn aber nicht
  von Bild zu Bild fort.

**Farbfelder** tragen den **~**-Knopf ebenfalls. Dort wählt **Ziel**, was
sich bewegt: **Helligkeit**, **Farbton** (Tiefe 1 ist ein
voller Umlauf im Farbkreis; bei Grau ohne Wirkung) oder ein einzelner Kanal
**Rot**, **Grün**, **Blau**. Tiefe 1 ist jeweils der ganze Bereich. Der
laufende Wert steht als `#RRGGBB` daneben. Je Farbfeld gibt es eine
Modulation; Farbtafeln (etwa die Farbliste des SuperScope) und Farben, die
den Knoten neu aufbauen (Text), sind nicht modulierbar.

Noch **nicht** modulierbar: Schalter und Auswahlfelder, sowie Render Scale.

### Bilder in Picture, Picture II und Texer

Die Bild-Knoten zeigen in der Zeile **Bild**, ob ein Bild eingebettet ist.
**Wählen…** wählt eine Datei und bettet sie in die Kette ein — ein gespeichertes
Preset bleibt damit für sich allein lauffähig. **Leeren** wirft das Bild wieder
raus.

Findet der Import das Bild eines AVS-Presets nicht neben der Datei, sucht er bis
zu drei Ordner aufwärts und zuletzt im **Bilder-Suchordner** aus den
Einstellungen (§8).

### Milkdrop-Presets bearbeiten

Ein geladenes `.milk` erscheint als **Milkdrop-Node** mit sechs Sektionen im
Baum: **Code** (Init/Frame/Point-EEL) · **Wellen** · **Formen** · **Shader**
(Warp/Comp-HLSL) · **Sprites** · **Parameter (Grundwerte)** (alle numerischen Basiswerte:
Decay, Gamma, Echo, fShader-Farbschleier, Grundwelle, Bewegung, Rahmen,
Bewegungsvektoren, Blur).

- **Welle/Form/Sprite anlegen:** im Toolbar-Dropdown „Custom Wave", „Custom
  Shape" oder „Sprite" wählen und **+** drücken (Milkdrop-Node oder eine
  seiner Sektionen muss selektiert sein). **Entfernen/Klonen:** das Element
  im Baum markieren, dann **−**/**⧉**. Ein Element anklicken zeigt seinen
  Voll-Editor (numerische Startwerte + Code).
- **Schneller per Rechtsklick:** auf dem Milkdrop-Node, einer seiner
  Sektionen oder einem Element stehen im Kontextmenü **Eigene Welle hinzufügen**,
  **Eigene Form hinzufügen** und **Sprite hinzufügen…**. Das Neue ist danach markiert.
  **Sprite hinzufügen…** fragt zuerst nach der Bilddatei (PNG, JPG, BMP); wer
  abbricht, legt nichts an.
- **Sprite-Bild:** das Feld **Bild** hat einen Knopf **…**, der die Datei
  auswählt und ihren vollen Pfad einträgt. Von Hand geht weiter ein
  Dateiname relativ zum Texturordner des Presets. Eine `.lvfx2` nimmt das
  Bild beim Speichern mit.
- **Form · Frame (je Instanz):** der Frame-Code einer Form läuft einmal
  je Instanz. `instance` zählt von 0 bis `num_inst` − 1 — ein eigenes Feld
  je Instanz braucht es deshalb nicht.
- **ⓘ neben jedem Skript-Feld** öffnet die zur Sektion passende
  Variablen-Referenz (per_frame/per_pixel, Welle, Form, Sprite) — nur
  Original-MilkDrop-Variablen, damit Presets kompatibel bleiben. Auch die
  **Shader-Editoren** haben ein ⓘ (Inputs, Konstanten, Sampler, Funktionen).
- Hinweis: Presets mit eigenem Comp-Shader „backen" Gamma/Echo/Filter/
  fShader in den Shader ein — die Parameter-Regler wirken dort erst, wenn
  der Shader geleert wird (Original-Verhalten).

### Preset-Wechsel: das geerbte Bild

MilkDrop löscht den Bildpuffer beim Preset-Wechsel **nie** — jedes Preset
startet auf dem letzten Bild seines Vorgängers. Das ist Kern-Ästhetik des
Originals: „Verstärker"-Presets ohne eigene Energiequelle leben von diesem
Erbe, und chaotische Feedback-Presets (z. B. die *Rock The House*-Familie)
kippen je nach Vorgänger dauerhaft in **andere Farb-/Form-Äste**. Dasselbe
Preset kann nach Vorgänger A also anders aussehen als nach Vorgänger B oder
nach einem App-Start — das ist kein Fehler, sondern Original-Verhalten.

Seit Session 66 ist das Verhalten einstellbar. Im Milkdrop-Node (Sektion
**Parameter**) steht **„Puffer bei Presetwechsel"**:

| Einstellung | Wirkung beim Laden des nächsten Presets |
|---|---|
| **App-Einstellung** | folgt dem Standard aus *Einstellungen → Panels* (Vorgabe: *Bild behalten (Original)*) |
| **Behalten (Original)** | das Bild bleibt vollständig — Original-MilkDrop-Semantik |
| **Leeren** | frischer Start: deterministische Rausch-Saat + neu gewürfelte Preset-Zufallswerte (Rotations-/Farbphasen wie bei einer frischen Instanz). Die Audio-Analyse läuft bewusst eingeschwungen weiter (ein Reset ließe laufende Musik auf der leeren Rampe zu extremen Beat-Spitzen explodieren). **Wichtig:** Was die Musik gerade liefert, prägt ein reaktives Preset immer — leiser App-Start und volle Musik ergeben zwangsläufig verschiedene Bilder; das ist Eingabe, kein geerbter Zustand |
| **Mischen (einmalig)** | Mix **im Moment des Wechsels**: der Regler **Erbe beim Mischen (%)** bestimmt, wie viel vom alten Bild als Startpunkt überlebt (0 % = *Leeren*, 100 % = *Behalten*) — kein zeitlicher Verlauf |
| **Ausblenden (über die Zeit)** | das geerbte Bild **stirbt über die *Ausblenddauer* weg**: das Echo wird jedes Bild zusätzlich gedämpft und nicht nachgespeist; was das neue Preset frisch zeichnet, bleibt. Nach Ablauf ist nur noch das neue Preset zu sehen |

> **„Leeren" ist nicht Schwarz:** Der frische Start ist die Rausch-Saat des
> Kaltstarts — mit Schwarz blieben „Verstärker"-Presets ohne eigene
> Energiequelle für immer dunkel. Presets wie *Rock The House* zünden aus der
> Saat in unter einer Sekunde wieder ein Vollbild; entscheidend ist, dass es
> **ihr eigenes** Bild ist und nicht die Farben/Formen des Vorgängers trägt.
>
> Damit die Saat selbst nicht als Rausch-Blitz zu sehen ist, blendet
> **„MilkDrop-Einblendung am Start"** (*Einstellungen → Panels*, Vorgabe: an) das
> Bild nach jedem frischen Saat-Start (App-Start, Größenwechsel, *Leeren*)
> etwa eine halbe Sekunde von Schwarz ein — rein kosmetisch, die Preset-
> Dynamik und die Saat-Energie bleiben unangetastet.

Die Einstellung gehört zum **Node**, nicht zum Preset — sie überlebt das
Durchblättern von Presets (Bild auf/ab) und wird mit der Kette gespeichert.

![Milkdrop-Node: Puffer bei Presetwechsel](bilder/handbuch/milkdrop_puffer_wechsel.png)

Der App-Standard dazu steht in *Einstellungen → Panels* („MilkDrop-Presetwechsel"
+ „MilkDrop-Mischanteil" — der Prozentwert ist nur im Modus Mischen
aktiv):

![Einstellungen: MilkDrop-Presetwechsel](bilder/handbuch/settings_milkdrop_wechsel.png)

**Was bei „Behalten" genau erhalten bleibt** — die Erbschaft ist bewusst
klein:

- **Das Bild im Feedback-Puffer** (beide Hälften des Doppelpuffers). Es ist
  die einzige echte Erbschaft und überlebt auch Fenstergrößen-Änderungen
  (das Bild wird beim Resize umkopiert).
- **Die Lautstärke-Historie** der Audio-Analyse (die Langzeit-Mittel hinter
  `bass`/`mid`/`treb` und `*_att`) läuft über den Wechsel weiter — wie im
  Original, wo die Sound-Analyse global ist.
- **Die Host-Einstellungen des Nodes:** Mesh X/Y, Kalibriergitter,
  Basisordner für Texturen und der Puffer-Wechsel-Schalter selbst.

**Alles andere startet bei jedem Preset-Wechsel neu:**

- Alle **Skripte**: `per_frame_init` läuft neu; `q1..q64`, `reg00..reg99`,
  `gmegabuf`, eigene Variablen und `monitor` sind frisch.
- **`time`, `frame`, `progress`** beginnen bei 0.
- **Custom Waves/Shapes/Sprites** (inkl. `t1..t8`-Schnappschüsse und
  Sprite-Lebenszustand).
- **Warp-/Comp-Shader** werden neu übersetzt, **Texturen** neu geladen,
  die fShader-Farbwash-Phasen neu bestimmt.

Zwei Grenzfälle: Beim Laden einer **ganzen Ketten-Datei** (.lvfx-Kette) oder
beim Visualizer-Wechsel wird die Laufzeit immer komplett neu aufgebaut — dort
gibt es kein Erbe, unabhängig vom Schalter. Und der Prüfstand-Schalter
`LUMIVIZ_MILKDROP_NOSEED` macht die „frische Saat" schwarz statt verrauscht
(Kalibrier-Werkzeug, kein App-Zustand).

### Regelwerk: Legacy / Modern / Eigene

Jeder Milkdrop-Node deklariert in der **Parameter**-Sektion seine Betriebsart
(**Regelwerk**, Session 65):

- **Legacy (originalgetreu)** — Standard bei jedem Import: alle vier
  D3D9-Emulationen sind aktiv, das Bild entspricht dem kalibrierten
  Original-Verhalten.
- **Modern (IEEE)** — reines IEEE/GL-Rechnen ohne die Legacy-Krücken; für
  eigene, neue Presets.
- **Eigene** — die vier Einzelschalter zählen:
  **D3D9-Divisionsvertrag** (0/0 = 0), **UNORM8-Abschneiden** im Feedback-Pfad,
  **q-Garbage-Epsilon** für Presets ohne `per_frame_init`, **UV bereinigen**
  (NaN→0 + Riesen-UV-Wrap). Jeder Tooltip nennt den Beweis-Fall.

Dazu je Shader-Stufe ein **PS-Version-Override** (**PS-Version Warp** /
**PS-Version Comp**: Auto (.milk)/PS2/PS3/„MD1 erzwingen" — Letzteres ignoriert
den Custom-Shader-Text und rendert den exakten MD1-Pfad).

**Skript-Zufall** (Session 80): wie `rand()` im Code des Presets würfelt.

- **Original (ns-eel2)** — **Standard**, auch für ältere gespeicherte
  Ketten. Wie MilkDrop 2: eine Kommazahl zwischen 0 und x, aus einem
  Generator mit festem Startwert. Presets, die im Init würfeln (z. B.
  *martin – stratospheric turbulences*), zeigen damit dieselbe Szene wie das
  Original; Zufall je Gitterpunkt wirkt nachweislich wie im Original.
- **LumiViz (bisher)** — ganze Zahlen, `rand(1)` ist dann immer 0. Holt den
  Look zurück, den MilkDrop-Presets in LumiViz bis Session 80 hatten.

**Audio** (Session 80): woraus `bass`/`mid`/`treb` (samt `_att`) und die Werte
der Custom-Waves (`value1`/`value2`) entstehen.

- **Original (MilkDrop)** — **Standard**, auch für ältere gespeicherte
  Ketten. Die Aufbereitung von MilkDrop 2: aus der 8-bit-Wellenform ein
  eigenes FFT (mit Hüllkurve und Entzerrung), die Welle am Vorframe
  ausgerichtet, daraus die Bandenergien. Gegen den Original-Kern geprüft
  (identische Werte).
- **LumiViz (bisher)** — das Spektrum der App mit geschätzten Faktoren; der
  Klang, den MilkDrop-Presets in LumiViz bis Session 80 hatten.

**Seitenverhältnis (Wellen)** (Session 81): wie die Custom-Waves ihre
x/y-Werte aufs Bild legen.

- **Original (MilkDrop)** — **Standard**, auch für ältere gespeicherte
  Ketten. Wie MilkDrop: Auf einem Breitbild wird die Kurve senkrecht um das
  Seitenverhältnis gestreckt, um die Bildmitte (4:3 um 4/3, 16:9 um 16/9).
  Ein Wert `y = 0.1` liegt dann schon unter dem unteren Rand. So haben die
  Autoren ihre Presets gesehen; auf quadratischem Bild ändert sich nichts.
- **LumiViz (bisher)** — x/y sind Anteile des Bildes (0 = linker/unterer,
  1 = rechter/oberer Rand), die Kurve bleibt ungestreckt im Bild. Der Look
  von Session 39 bis 80.

**Warp-Shader** und **Comp-Shader** (Session 130/131; bis 1.185.0 hießen sie
*Warp shader Y* und *Comp shader Y*, in 1.186.0 *Warp/Comp shader input*): ob
die Shader eines Presets so laufen wie in MilkDrop — je Pass ein Schalter.

- **Original (MilkDrop)** — **Standard**, auch für ältere gespeicherte
  Ketten. Wie MilkDrop:
  - `uv` und `uv_orig` zählen `y` nach unten, und jedes Lesen einer Textur
    folgt ihnen. Verläufe, Wirbel und Versätze zeigen dorthin, wohin der Autor
    sie gesetzt hat; geladene Bilder und das Bild im Comp-Shader stehen aufrecht.
  - `rad` und `ang` sind die des Originals: im Warp-Shader die des Gitters
    (`rad` in der Mitte 0, an den Ecken bei 4:3 rund 1,25; `ang` zählt mit `y`
    nach oben), im Comp-Shader ist `rad` an den Ecken genau 1 und `ang` läuft
    von 0 bis 6,28.
  - `sampler_main` wiederholt das Bild über seine Ränder hinaus — auch wenn
    das Preset *Textur umlaufend* ausschaltet; das gilt dort nur für den
    eingebauten Warp ohne eigenen Shader.
  - Matrizen, die der Shader selbst baut (`float2x2(…)`, `float3x3(…)`),
    werden wie in MilkDrop zeilenweise gefüllt — eine Drehung dreht in die
    Richtung, die der Autor geschrieben hat.
- **LumiViz (bisher)** — der Look bis Session 129. Im Warp-Shader zeigte `y`
  nach oben: Werte aus `uv.y` und jeder senkrechte Versatz kamen gespiegelt.
  Im Comp-Shader stimmte `uv`, gelesen wurde aber auf dem Kopf (Bild, Blur,
  geladene Bilder). `rad` war halb so groß (Comp: an den Ecken rund 0,6),
  und `sampler_main` folgte *Textur umlaufend* — ein Preset, das außerhalb des
  Bildes las, sah bei ausgeschaltetem Wrap nur den Rand. Selbst gebaute
  Matrizen kamen gekippt heraus: Drehungen drehten andersherum, Scherungen
  wirkten auf der anderen Achse.

Hat ein Preset **beide** Shader, stell beide Zeilen gleich: Vorher hoben sich
die zwei Spiegelungen gegenseitig auf; nur eine zurückzustellen spiegelt das Bild.

### Alte Verhaltensweisen zurückholen („bisher"-Schalter)

Wenn LumiViz einem Original-Verhalten näherkommt und sich das Bild dadurch
sichtbar ändert, wird das neue Verhalten **Standard** — das alte bleibt über
einen Schalter erreichbar, damit eigene Ketten ihren gewohnten Look behalten
können. Alle diese Schalter im Überblick (Milkdrop-Node, **Parameter**-Sektion):

| Schalter | Standard | „Bisher" holt zurück | Seit |
|---|---|---|---|
| **Skript-Zufall** | Original (ns-eel2) | LumiViz (bisher): ganze Zahlen aus `rand()` | Session 80 |
| **Audio** | Original (MilkDrop) | LumiViz (bisher): App-Spektrum mit geschätzten Faktoren | Session 80 |
| **Seitenverhältnis (Wellen)** | Original (MilkDrop) | LumiViz (bisher): Custom-Waves ungestreckt, bildfüllend | Session 81 |
| **Warp-Shader** | Original (MilkDrop) | LumiViz (bisher): `y` im Warp-Shader nach oben — Werte aus `uv.y` und senkrechte Versätze gespiegelt; `rad` halb so groß; `sampler_main` folgt *Textur umlaufend*; selbst gebaute Matrizen gekippt | Session 130/131 |
| **Comp-Shader** | Original (MilkDrop) | LumiViz (bisher): der Comp-Shader liest Bild, Blur und geladene Bilder auf dem Kopf; `rad` an den Ecken rund 0,6 statt 1, `ang` −3,14…3,14; `sampler_main` folgt *Textur umlaufend*; selbst gebaute Matrizen gekippt | Session 130/131 |
| **Gestaltung → Einstellung „Sanfter Zug ↖“** | aus | den leichten Sog nach oben links samt Weichzeichnen, den jedes MilkDrop-Preset bis Session 80 hatte (damals ein Versatzfehler, heute ein Gestaltungsmittel) | Session 80 |

**Nicht verwechseln:** Das **Regelwerk** (*Regelwerk*) **„Legacy"** oben ist *kein* „bisher"-
Schalter — es ist die original-treue Betriebsart (D3D9-Verhalten nachgebildet)
und ohnehin Standard.

**Ein Schalter in die andere Richtung — Movement-Tabelle** (*Einstellungen → Leistung*,
Session 94). Hier ist der Standard der App **nicht** das Original-Verhalten:

| Schalter | Standard | „Original" holt zurück | Seit |
|---|---|---|---|
| **Movement-Tabelle** | Auf Frames verteilt (kein Stocken) | Auf einmal (wie das Original-AVS) | Session 94 |

Der AVS-Effekt **Movement** rechnet sein Skript einmal je Bildpunkt aus und legt
das Ergebnis in einer Tabelle ab — in Full HD rund eine halbe Sekunde je
Movement, beim Laden, bei jeder Größenänderung des Fensters und wenn ein Host
Switcher eine Gruppe zum ersten Mal zeigt. Das Original bleibt in dieser Zeit
stehen.

- **Auf Frames verteilt** baut die Tabelle über mehrere Bilder verteilt, das Bild
  läuft weiter. Bis die Tabelle steht (ein bis zwei Sekunden), arbeitet der
  Effekt mit einem groben Gitter und sieht leicht anders aus. Skripte, die
  `reg`, `megabuf`, `rand` oder Audio lesen, sehen diese Werte über mehrere
  Bilder verteilt statt in einem Augenblick.
- **Auf einmal** verhält sich wie das Original: kurzer Stillstand, vom ersten Bild
  an die genaue Tabelle. **Diese Stellung wählen, wenn ein Preset mit dem
  AVS-Original verglichen werden soll.** Die Vergleichsläufe der Entwicklung
  (AvsStandalone, Unit-Tests) laufen immer so.

Der Schalter wirkt sofort auf jede Tabelle, die ab dann entsteht.

### Gestaltung: Drift und Weichzeichnen (kein Original-Verhalten)

In der **Parameter**-Sektion eines Milkdrop-Nodes, Gruppe **„Gestaltung
(kein Verhalten des Originals)"** (Session 80). Nichts davon kennt das Original — es sind Gestaltungsmittel.
Bei jedem Import und jedem neuen Node steht alles **aus**. Jedes Werkzeug hat
einen eigenen Schalter; ausgeschaltet bleiben seine Werte stehen.

| Werkzeug | Regler | Wirkung |
|---|---|---|
| **Lineare Drift** | Stärke 0 … 4 px/Frame · Richtung 0 … 360° (0 = rechts, 90 = oben, 180 = links, 270 = unten) | Das ganze Bild wandert in eine Richtung, Nachbilder ziehen Schlieren. Bleibt **scharf**: Bruchteile werden aufgespart (0,5 px = jeden zweiten Frame ein ganzes Pixel) |
| **Radiale Drift** | Stärke 0 … 4 px/Frame · Winkel 0 … 360° · Mitte X/Y 0 … 1 (0 = links bzw. unten) | Jeder Punkt wandert **gleich schnell**, die Richtung hängt von seiner Lage zum Zentrum ab: **0° nach außen**, **90° Wirbel gegen den Uhrzeigersinn**, **180° Sog nach innen**, **270° Wirbel im Uhrzeigersinn**, dazwischen Spiralen. Anders als `zoom`/`rot` (am Rand schneller) überall gleich schnell. Zeichnet immer etwas weich |
| **Weichzeichnen** | Stärke 0 … 1 | Jeder Frame wird mit dem Nachbarpixel gemischt, ohne das Bild zu verschieben. Bei `decay = 1` wirkt das wie ein langsames Ausblenden |

1 px/Frame sind bei 60 fps 60 Pixel je Sekunde. Linear und radial lassen sich
kombinieren (z. B. Wirbel, der langsam nach oben abdriftet).

Zwei Knöpfe in der Zeile **Einstellung** setzen bekannte Stellungen:

- **Original** — alle drei aus: das Bild steht still und scharf, wie im
  Original-MilkDrop.
- **Sanfter Zug ↖** — Lineare Drift 0,7071 px bei 135° plus Weichzeichnen 1:
  das Bild zieht weich nach oben links weg. Das ist der Look, den LumiViz **bis
  Session 80** bei jedem Milkdrop-Preset hatte — damals ungewollt (ein
  Portierungsfehler, der den D3D9-Halbpixel-Ausgleich unter OpenGL doppelt
  anwandte). Bitgleich nachgebildet: wer ein Preset „wie früher" sehen will,
  drückt diesen Knopf.

**Per Skript steuerbar.** Im `per_frame`-Code des Nodes stehen die Werte als
Variablen bereit — jeder Frame beginnt mit den Panel-Werten, das Skript darf
sie ändern (wie `zoom` oder `rot`). **Winkel dort in Bogenmaß** (wie `rot`,
`ang`): 90° = π/2 ≈ 1,5708.

| Variable | Bedeutung |
|---|---|
| `drift_lin`, `drift_dir` | Lineare Drift: Stärke (px/Frame), Richtung (rad, 0 = rechts, π/2 = oben) |
| `drift_rad`, `drift_ang` | Radiale Drift: Stärke, Winkel (rad, 0 = außen, π/2 = Wirbel ↺, π = innen) |
| `drift_cx`, `drift_cy` | Mitte X/Y der radialen Drift (0 … 1, y: 0 = unten) |
| `weich` | Weichzeichnen (0 … 1) |

Wirksam ist ein Wert nur, solange der Schalter seines Werkzeugs an ist. Im
Skript sind auch negative Stärken erlaubt (bis ±8; negativ = Gegenrichtung).
Beispiele:

```
drift_dir = time * 0.5;                  // Linear-Drift dreht langsam im Kreis
drift_ang = 1.5708 + bass_att * 0.8;     // Wirbel, der bei Bass zum Sog aufzieht
drift_rad = if(above(bass, 1.3), 3, 0.5); // Stoss nach aussen auf Bass-Spitzen
drift_cx = 0.5 + 0.3 * sin(time);        // Zentrum pendelt links/rechts
```

Einen eigenen Beat-Slot hat MilkDrop nicht — Beat-Reaktionen laufen über
`bass`, `bass_att` & Co. im `per_frame`-Code.

### Host-Gruppen & Crossfade

Eine **Host-Gruppe** (Dropdown „Host Group") kapselt ein komplettes Visual —
eine ganze AVS-Kette, ein Milkdrop-Preset oder eigene Effekte — mit eigenem
Feedback-Bild, eigenen Buffer-Slots und eigenen Skript-Variablen. Mehrere
Gruppen dürfen gleichzeitig aktiv sein und mischen sich über ihr Feld
**Mischung Ausgang**; eine Gruppe in einer Gruppe ist nicht erlaubt.

- **Crossfade:** Das Auge einer Gruppe blendet sie **weich** ein/aus
  („Dauer der Überblendung (s)" — gilt synchron für alle Gruppen;
  **Einblendkurve** / **Ausblendkurve** je Gruppe: Linear, S-Kurve (weich),
  Ease-In, Ease-Out, Exponentiell). Beide Visuals laufen während des Übergangs live weiter.
- **„Zu dieser Gruppe umschalten (Überblendung)"** im Gruppen-Editor blendet die
  gewählte Gruppe ein und alle anderen aus — der schnelle Preset-Wechsel.
- **Ein fertiges Preset als Gruppe:** In der Effekt-Palette legt
  **„Preset as Group…"** eine neue Host-Gruppe an und fragt nach der Datei —
  `.avs`, `.milk` oder `.lvfx`. Der Inhalt ist eine **Kopie**: du kannst ihn
  im Baum frei ändern, die Datei bleibt unberührt. Der Gruppen-Editor zeigt
  die Quelle (**Quelle:**); **„Neu aus der Quelle laden"** liest die Datei erneut ein
  (ersetzt den Inhalt, fragt vorher). Grenzen: Beat/BPM, Multi-Delay und
  Render Scale gelten für die ganze Kette, nicht je Gruppe — ein AVS-Preset
  bekommt in der Gruppe deshalb **keinen** eigenen Render-Scale-Knoten; eine
  `.lvfx` mit eigenen Host-Gruppen läuft in der Gruppe als Effect List.
  Hatte die Wurzel des Presets eigene Einstellungen (etwa AVS „clear every
  frame"), bleibt sie als eine Effect List in der Gruppe erhalten.
- **„Preset in diese Gruppe laden (.avs, .milk, .lvfx)..."** macht dasselbe
  für eine bestehende Gruppe (ersetzt deren Inhalt).
- **Presetverweis statt Kopie:** **„Preset Reference…"** in der Palette legt
  eine Gruppe an, die nur **auf die Datei verweist**. Gespeichert wird nur
  der Pfad; beim Laden der Kette wird das Preset jedes Mal frisch aus der
  Datei gelesen — so baust du z. B. eine Show-Datei aus fertigen Presets, die
  du weiter einzeln pflegst. Der Inhalt erscheint nicht im Baum (Änderungen
  daran gingen beim Speichern verloren); alle Gruppen-Einstellungen (Mischung,
  Crossfade, Kurven, Skripte) gelten wie gewohnt, und der **Host Switcher**
  schaltet Verweise wie jede andere Gruppe. Im Editor: Pfad eintippen oder
  **Öffnen…**, **Neu laden** liest die Datei erneut. Ein relativer Pfad gilt
  ab dem Ordner der Kettendatei. Der Schalter **„Preset-Referenz (nur den Pfad
  speichern)"** wandelt
  eine kopierte Gruppe in einen Verweis um (Inhalt wird neu gelesen) und
  zurück (der geladene Inhalt bleibt als Kopie). Verweist eine Datei über
  Umwege auf sich selbst, bricht das Laden dort mit einer Meldung ab.
- **Presets in die Kette ziehen** (seit Session 84): Zieh eine `.avs`,
  `.milk` oder `.lvfx` aus dem **Effekt-Browser** — oder aus dem
  Windows-Explorer — in den Baum der Effektkette. Sie wird dort, wo du sie
  fallen lässt, ein **Presetverweis** (wie „Preset Reference…", nur ohne
  Dateidialog): auf eine Liste = hinein, an eine Kante = dazwischen, auf die
  Leerfläche = ans Ende. Mehrere Dateien auf einmal landen in ihrer
  Reihenfolge. Ordner lassen sich nicht ziehen; die Datei selbst wird dabei
  nie verschoben. Innerhalb einer Host-Gruppe gilt die Tiefenregel wie sonst.
- **Favoriten und zuletzt Benutztes per Rechtsklick:** im Baum der
  Effektkette führt das Kontextmenü **Preset hinzufügen** die **Favoriten** (★ der
  Preset-Zeile) und die zehn unter **Zuletzt**. Ein Klick fügt das Preset als
  Presetverweis ein — an einer Liste hinein, an einem anderen Knoten direkt
  darunter, auf der freien Fläche ans Ende. Die Preset-Zeile über dem Baum
  **lädt** dieselben Einträge und ersetzt die Kette; das Kontextmenü setzt sie
  **in** die Kette. Eine Datei, die es nicht mehr gibt, steht grau da.
- **Module per Rechtsklick:** gleich daneben führt **Modul hinzufügen** die
  **Favoriten** (★ im Palettenfenster) und die acht unter **Zuletzt verwendet** der
  Modul-Palette — das Palettenfenster muss dafür nicht offen sein. Der Ort
  ist derselbe wie bei **+**: an einer Liste oder Host-Gruppe hinein, an
  einem Effekt direkt darunter, auf der freien Fläche ans Ende. Custom Wave,
  Custom Shape und Sprite sind nur an einem Milkdrop-Node wählbar. **Alle
  Module…** öffnet die Palette.
- **Namen sind eindeutig:** Der Name einer Gruppe ist ihre ID für den Host
  Switcher. Eine zweite „Host Group" heißt deshalb automatisch „Host Group 2"
  (auch beim Klonen und beim Laden älterer Dateien). Benennst du eine Gruppe
  um, ziehen alle Switcher-Listen mit; ist der Name schon vergeben, bekommt
  er den nächsten freien Zähler.

#### Host Switcher — Gruppen automatisch wechseln

Der **Host Switcher** (Palette, *Struktur & Steuerung*) schaltet zwischen
Host-Gruppen um; der Übergang ist der Crossfade der Gruppen. Er gehört auf
die oberste Ebene der Kette.

- **Gruppen:** Aus der Auswahl die Gruppen des geladenen Presets
  hinzufügen (**Hinzufügen**), mit ▲/▼ umsortieren, entfernen (**Entfernen**). Die Nummer vor dem
  Namen ist der **Index** (1, 2, …), den Skripte benutzen. Eine Gruppe, die
  es in der Kette nicht mehr gibt, ist als „(fehlt in der Kette)" markiert.
  *Läuft* zeigt die gerade aktive Gruppe.
- **Startgruppe:** die Gruppe beim Laden.
- **Umschalten nach (s):** nach so vielen Sekunden zur nächsten Gruppe (0 = aus).
- **Nächste bei Songwechsel:** beim nächsten Titel zur nächsten Gruppe.
- **Reihenfolge:** nächste Gruppe nach Liste (*Listenfolge*) oder zufällig (*Zufall*, nie dieselbe).
- **Zustand der Gruppe behalten:** an = jede Gruppe der Liste **merkt sich ihren Stand**,
  solange sie ruht — Bild, Zwischenpuffer, Skriptwerte, Laufzeit — und läuft
  beim nächsten Betreten **dort weiter**, wo sie verlassen wurde. Aus (Vorgabe)
  = eine Gruppe beginnt jedes Mal mit leerem Bild. Die ruhenden Gruppen
  rechnen nicht weiter; sie halten nur ihren Stand (und dessen Speicher).
- **Puffer zurücksetzen:** leert die Puffer der ruhenden Gruppen — sie beginnen
  beim nächsten Betreten **ganz frisch** (auch Skripte und Partikel starten
  neu). Die gerade laufende Gruppe bleibt unberührt. Im Skript:
  `clearbuffers = 1`, z. B. im Song-Feld, damit jeder Titel frisch beginnt.
- **Skripte** Init / Frame / Beat / **Song** (läuft einmal bei jedem
  Songwechsel). Lesen: `index`, `count`, `seconds` und `beatcount` (beide
  **0 direkt nach einem Wechsel** — so erkennt der Frame-Slot, dass gerade
  umgeschaltet wurde), dazu `bass`/`mid`/`treb`, `getspec` usw. Schreiben:
  `switch = n` (Gruppe n), `nextgroup = 1` (nächste) oder `clearbuffers = 1`
  (Puffer leeren, s. o.). Alle drei gelten nur für den Frame, in dem sie
  gesetzt werden. Beispiel alle 32 Beats:
  `nextgroup = above(beatcount, 31);`
- **Voreinstellungen** (Zeile *Preset* oben im Editor): sechs fertige
  Wechsel-Regeln. Sie setzen nur Wechselart und Skripte — die **Gruppenliste
  und die Startgruppe bleiben, wie sie sind**. Die Zahlen stehen als Variablen
  im Init-Feld und lassen sich dort ändern.

  | Voreinstellung | Wechselt … | Stellgrößen (Init) |
  |---|---|---|
  | **Random Runtime** | nach einer zufälligen Zahl Beats, zufällige Reihenfolge; die Zahl wird je Song neu gewürfelt | `min_runtime` 5, `max_runtime` 35 |
  | **Random Runtime per Group** | wie oben, aber jede Gruppe würfelt ihre eigene Laufzeit | `min_runtime` 5, `max_runtime` 35 |
  | **Random Seconds** | nach einer zufälligen Zeit in Sekunden, je Gruppe neu gewürfelt, zufällige Reihenfolge | `min_seconds` 10, `max_seconds` 40 |
  | **Every 16 Beats** | alle 16 Beats (vier Takte im 4/4), in Listenreihenfolge | `beats_per_group` 16 |
  | **Bass Drop** | bei einem Bass-Schlag, der das laufende Mittel um den Faktor `kick` übertrifft — frühestens nach `min_seconds`, spätestens nach `max_seconds`; zufällige Reihenfolge | `min_seconds` 8, `max_seconds` 60, `kick` 1.8 |
  | **One per Song** | bei jedem Songwechsel (**Nächste bei Songwechsel**), zufällige Reihenfolge; kein Skript | — |
- **Gespeichert wird, was du eingestellt hast:** Der Switcher schaltet nur
  zur Laufzeit; die Augen der Gruppen in der Datei bleiben unverändert.
  Solange ein Switcher eine Gruppe führt, entscheidet er — ihr Auge und
  „Zu dieser Gruppe umschalten" wirken erst wieder, wenn der Switcher aus ist
  (sein Auge) oder die Gruppe nicht in seiner Liste steht.
- **Speichern:** Ketten mit Host-Gruppe(n) werden automatisch als
  **`.lvfx2`** gespeichert, flache Ketten bleiben `.lvfx`; laden kann die
  App beides. Im Effekt-Browser trägt ein `.lvfx2` ein eigenes Icon — das
  LumiViz-Icon als **Stapel** —, ein `.lvfx` das einfache.

---

## 12. Shadertoy

Seit Session 65 gibt es den Ketten-Knoten **„Shadertoy (GLSL)"**: er führt
einen Shadertoy-Shader (`mainImage`-Funktion) als Effekt in der Kette aus —
mit dem vollen Uniform-Satz (`iTime`, `iResolution`, `iMouse`, `iFrame` …)
plus LumiViz-Extras (`bass`, `mid`, `treb`, `vol`, `beat`).

### Was an einem `iChannel` hängen kann

Jeder der vier `iChannel` bekommt seine Quelle über eine eigene Auswahl —
im Image-Pass und in jedem Buffer-Pass getrennt.

| Quelle | Was ankommt | Wofür |
|---|---|---|
| **Keine** | schwarz | Kanal bewusst leer lassen |
| **Puffer A–D** | Ausgang des jeweiligen Puffers | Multipass wie auf shadertoy.com. Eine Referenz auf sich selbst oder einen **späteren** Puffer liest das **Vorframe** (Feedback), eine auf einen früheren das frische Bild dieses Frames. |
| **Audio** | 512×2-Textur im Shadertoy-Layout (Zeile 0 = Spektrum, Zeile 1 = Waveform) | alles Audioreaktive — dazu gibt es `bass`/`mid`/`treb`/`vol`/`beat` auch als einfache Zahlen |
| **Ketteneingang** *(neu, S72)* | das Bild, das dieser Knoten von der Kette vorfindet | **Shadertoy-Bildfilter laufen damit direkt.** Sehr viele Shader auf shadertoy.com erwarten an `iChannel0` ein Bild und verzerren/färben es — ohne diese Quelle blieb das schwarz. Beispiel: einen Blur-/Glitch-Shader hinter einen Superscope hängen. |
| **AVS-Puffer 1–8** *(neu, S72)* | der Inhalt eines „Buffer Save"-Slots | ein **eingefrorenes** Bild als Textur weiterverwenden: irgendwo in der Kette mit „Buffer Save" in Slot 3 schreiben, hier Slot 3 lesen. Der Stand ist der **beim Lauf dieses Knotens** — die Reihenfolge in der Kette zählt also, genau wie bei Buffer Save selbst. Ein nie beschriebener Slot ist schwarz. |

In Host-Gruppen greifen die AVS-Puffer automatisch auf die Puffer **der
eigenen Gruppe** zu — dieselbe Trennung wie bei Buffer Save.

- **Mischung:** Ersetzen, Additiv oder 50/50 mit dem Ketten-Bild darunter.
- **Fehler:** **⚠ Kompilierfehler** zeigen die Zeilennummern **deines** Codes; der
  Knoten reicht das Bild solange unverändert durch.
- **Editor-Komfort:** Groß-Editor und ⓘ-Referenz (Uniforms, Audio-Layout,
  Buffer) an jedem GLSL-Feld.

**Import von shadertoy.com:** Im Knoten-Editor unter **Shadertoy-URL / -ID** eine
Shadertoy-URL oder -ID eintragen und den Import-Knopf **⤓** drücken (Netzzugriff nur auf Knopfdruck; dafür
ist ein Shadertoy-**API-Schlüssel** in den Einstellungen nötig — die API liefert
nur Shader der Sichtbarkeit „public + api"). Der **Shadertoy-Browser**
(Panel) sucht mit Stichwort und Sortierung, zeigt Thumbnails, und ein
Doppelklick lädt den Shader als Ein-Knoten-Kette.

**Mitgeliefert:** 100 eigene, portable Shader in vier Serien liegen als
fertige Ketten unter `asset/effectchain/shadertoys/` — jeder mit einem
„STELLSCHRAUBEN"-Konstantenblock am Anfang zum Spielen.

---

## 13. Video & Kamera als Quelle

Seit Session 70 gibt es den Ketten-Knoten **„Video/Camera (Source)"**
(Palette, Rubrik „Scopes & Quellen"): er zeichnet Videobilder auf das
Ketten-Bild — als Startpunkt einer Kette oder als Ebene mitten drin.

**Drei Quellen** (Umschalter **Quelle** im Knoten):

- **Datei** — MP4, MKV, WebM, MOV, WMV, AVI (über das FFmpeg-Backend von
  Qt Multimedia); Feld **Videodatei** bzw. Knopf **Videodatei wählen…**.
  Der Pfad bleibt im Preset stehen; Videos werden **nicht**
  eingebettet. Relative Pfade werden beim Laden gegen den Preset-Ordner
  aufgelöst.
- **Kamera (live)** — Gerät unter **Kamera** wählen. **Eine Kamera startet nie
  von selbst:** erst der Knopf „Kamera erlauben (dieser App-Lauf)" schaltet
  sie frei (dann fragt Windows ggf. nach der Berechtigung). Beim Laden eines
  Presets mit Kamera-Quelle fragt die App einmal per Dialog
  („Kameraquelle im Preset"), ob sie freigeben soll — ohne Freigabe bleibt
  der Knoten schwarz.
- **Kamera-Clip** — ein kurzer, aufgezeichneter Kamera-Clip aus den
  Einstellungen (s. u.), der wie eine Datei abgespielt wird: eine
  reproduzierbare Kamera-Quelle — auch dann nutzbar, wenn gerade keine
  Kamera angeschlossen ist.

**Abspielverhalten:**

- **Echtzeit-Streaming** (Schalter): an = die Datei streamt uhrgetrieben
  (beliebig lange Videos, wenig Speicher); aus = **Frame-Schritt** — die
  Datei wird einmal komplett dekodiert und läuft dann deterministisch mit
  der Sim-Uhr (kurze Clips; zwei Läufe sind bit-identisch).
- **Tempo** (0,05–20×), **Loop** (aus = letztes Bild halten),
  **Deckkraft** und **Mischung** (Ersetzen/Additiv/50/50).
- **Anpassung:** Strecken · Einpassen (Letterbox) (Balken zeigen das
  Ketten-Bild darunter) · Füllen (Beschnitt).
- **Parameter-Skripte** `init`/`frame`/`beat` können `speed` und `opacity`
  audio-reaktiv steuern (`bass`, `mid`, `treb`, `vol`, `beat`).

**Kamera-Clips (Einstellungen → Kamera):** Gerät wählen (**Kamera**, ggf.
**Geräte neu suchen**), **Dauer** einstellen, **„● Kamera-Clip aufnehmen"** —
der Clip landet benutzerlokal (nicht im Projekt) und erscheint danach im
Knoten unter Quelle „Kamera-Clip". Der Aufnahme-Klick erteilt zugleich die
Kamera-Freigabe des App-Laufs. Die Liste **Kamera-Clips** zeigt die
vorhandenen Clips; **Ausgewählten Clip löschen** löscht einen, **Ordner öffnen**
öffnet den Ordner. Neue Clips heißen seit Session 84
`camera_clip_<Datum>_<Uhrzeit>.mp4`; ältere `testaufnahme_…`-Clips bleiben
gültig und stehen in derselben Liste.

---

## 14. Stilfilter (Pixel Filter)

Seit Session 70 gibt es den Ketten-Knoten **„Pixel Filter (GLSL)"**
(Palette, Rubrik „GPU-Module"): ein frei skriptbarer Stilfilter, der je
Pixel über das Ketten-Bild läuft — und damit auf **jede** Quelle wirkt:
Video, Kamera, Scopes, MilkDrop, Shadertoy.

- **Eigene Filter schreiben:** eine GLSL-Funktion
  `vec4 color(vec2 uv, vec4 src)` liefert die neue Farbe (`src` =
  Quellpixel; Nachbarn über `texture(uTex, …)` — so entstehen Kantenzüge).
  Der Audio-Satz (`bass`, `mid`, `treb`, `vol`, `beat`) steht als Uniforms
  bereit. Groß-Editor, Anwenden und ⓘ-Referenz wie bei Shadertoy.
  (*Warum „farbe"? `filter` ist in GLSL ein reserviertes Wort.*)
- **Werks-Looks:** 12 Voreinstellungen liegen bei — **Take On Me Comic**
  (der a-ha-Rotoskopie-Look: Tusche-Konturen, Papier, beat-zitternde
  Schraffur), *Pencil Sketch*, *Posterize Pop Art*, *Newsprint Halftone*,
  *CRT Monitor*, *VHS Tape*, *Kuwahara Oil Painting*, *Sepia Nostalgia*,
  *Noir Black and White*, *Thermal Image*, *Pixel Art*, *Duotone Neon*.
  Laden über die Zeile „Preset"; eigene Filter
  speichert **„Speichern unter…"** in dieselbe Sammlung.
- **Filter stapeln:** mehrere Filter = mehrere Knoten hintereinander —
  umsortieren, ein-/ausschalten und gruppieren wie jeden anderen Knoten.
  Ein Knoten ist genau EIN Render-Pass; Looks mit echtem Multipass
  (Blur-Pyramiden) baut man im Shadertoy-Knoten mit Puffer A–D.
- **Regler Anteil:** blendet zwischen Original und Filter (per Skript
  `mixamount` auch audio-gesteuert — z. B. Comic nur auf dem Beat).
- **Klassiker-Kombi:** Video-/Kamera-Quelle (§13) + *Take On Me Comic* =
  das Musikvideo-Gefühl live; Demo: `asset/examples/pixelFilter -
  Take On Me.lvfx`.

### Filter als Datei laden und weitergeben

Der Groß-Editor (⤢) hat an allen Shader-Feldern **„Importieren…"** und
**„Exportieren…"** — praktisch, um Filter zu sammeln, zu sichern oder zu teilen.

- **Exportieren** schlägt einen sprechenden Namen vor:
  `<Preset>[.<Field>].<Vertrag>.glsl`, zum Beispiel
  `MeinLook.pixelfilter.glsl` oder `Tunnel.image.shadertoy.glsl`. Existiert
  die Datei schon, zählt der Vorschlag automatisch hoch
  (`MeinLook(2).pixelfilter.glsl`). MilkDrop-Felder werden als `.hlsl`
  gespeichert — sie sind HLSL, keine GLSL.
- **Importieren** ersetzt nur den Editor-Text; übernommen wird er erst mit
  **Anwenden** oder **OK**. Jedes Feld merkt sich seinen **eigenen** Ordner.
- **Warnung bei falschem Vertrag:** Die Shader-Sorten sind nicht
  austauschbar — ein Stilfilter erwartet `color(uv, src)`, ein Shadertoy
  `mainImage(...)`, ein Mesh-Warp `warp(uv)`. Lädst du versehentlich das
  Falsche, sagt LumiViz das im Klartext (Dialog **„Anderer
  Shader-Vertrag"**) und nennt den zuständigen Knoten, statt dich in einen
  unverständlichen Shader-Fehler laufen zu lassen. Laden kannst du trotzdem
  (**Trotzdem laden**) — etwa wenn du nur einzelne Hilfsfunktionen übernehmen
  willst.
- **Fremde Shader:** Wer Filter aus dem Netz übernimmt (Shadertoy, ISF &
  Co.), sollte die **Lizenz des jeweiligen Shaders** beachten. Jeder Import
  schreibt Titel, Autor, Quelle und Lizenz in den Knoten; oben im Knoten
  stehen sie sichtbar. Beim **Exportieren** wandert dieselbe Angabe als
  Kommentarblock an den Anfang der Datei — die Herkunft geht also beim
  Weitergeben nicht mehr verloren.

### Vorlagen im großen Editor

Oben im Groß-Editor (⤢) jedes Shader-Feldes steht **Vorlage:**. Die Auswahl
**ersetzt** den Editor-Inhalt — **Strg+Z** holt den alten Text zurück;
übernommen wird wie immer erst mit **Anwenden** oder **OK**.

- **Empty** gibt es immer: nur der Funktionsrumpf, den das Feld erwartet
  (`mainImage`, `warp`, `farbe`, `kraft`, ISF-`main`, MilkDrop-`shader_body`).
- Dazu je Feld zwei bis drei einfache Vorlagen — etwa *Color Gradient* und
  *Rings* (Shadertoy), *Swirl* und *Bass Zoom* (Mesh Warp), *Grayscale* und
  *Edges* (Pixel Filter), *Slow Fade* (MilkDrop Warp), *Bass Brightness*
  (MilkDrop Comp).
- Die Zeile zeigt, wovon der Text stammt, wie die Preset-Zeile im Panel:
  den **Namen der Vorlage**, solange du nichts änderst; **(ungespeichert) – Name**,
  sobald du danach etwas änderst; **(keine)**, wenn der Text von keiner
  Vorlage kommt. Gleicht der Text beim Öffnen einer Vorlage, steht ihr Name
  gleich da.
- **Als Vorlage speichern…** legt den Editor-Inhalt als eigene Vorlage ab
  (in der Liste mit `*`); die Zeile zeigt danach diese Vorlage.
- Die ISF-Vorlagen sind **Generatoren ohne Bildquelle**: Bildquellen und
  Regler eines ISF-Shaders kommen über „ISF-Datei importieren…" in den
  Knoten, eine Vorlage ersetzt nur den Code.

Mitgelieferte Vorlagen liegen unter `asset/shadertemplates/`, eigene im
Benutzerdaten-Ordner unter `shadertemplates/`.

### ISF-Filter laden (fertige Filter aus dem Netz)

**ISF** („Interactive Shader Format", *isf.video*) ist so etwas wie
Shadertoy für Filter: GLSL-Dateien mit der Endung **`.fs`**, die ihre
Regler gleich mitbringen. Die Kategorie **FX** passt genau auf den
Stilfilter — LumiViz übersetzt sie beim Import automatisch.

So geht's: im Stilfilter-Knoten den Groß-Editor (**⤢**) öffnen →
**Importieren…** → eine `.fs`-Datei wählen. Danach steht der übersetzte Filter
im Editor, oben im Knoten die **Herkunft**, und darunter erscheinen die
**Regler des Filters** als aufklappbarer Baum — mit dem richtigen
Bedienelement je Sorte: Kästchen, Zähler, Klartext-Auswahl, Farbwähler,
XY-Feld. Ein Regler wirkt sofort.

Zwei Dinge, die LumiViz dabei sagt statt sie zu verschlucken:

- **Nicht jede `.fs` ist ein Filter.** *Generatoren* (erzeugen ein Bild aus
  dem Nichts) und *Übergänge* (blenden zwischen zwei Bildern) haben kein
  Quellbild und werden mit einer Klartext-Meldung abgelehnt. Ebenso
  Dateien, die **Geometrie** verformen — dafür ist der Mesh-Warp-Knoten da.
- **Manche Filter brauchen eine zweite Datei.** Kanten-, Blur- und
  Schärfefilter legen ihre Nachbar-Koordinaten in einer gleichnamigen
  **`.vs`** ab. Liegt sie neben der `.fs`, wird sie automatisch
  mitgenommen; fehlt sie, sagt LumiViz welche Datei es braucht.

Was der Filter nicht übernehmen kann (zusätzliche Bilder, Multipass,
Audio-Texturen), steht nach dem Import als Hinweisliste im Dialog — der
Filter läuft trotzdem.

## 15. Composer

Der **Composer** ordnet Presets über der Zeit an: mehrere **Kanäle**
übereinander, in jedem Kanal **Clips** — jeder Clip ist eine Preset-Datei
(`.avs`, `.milk`, `.lvfx`, `.lvfx2`) mit Start, Ende, Mischart und einer
Pegelkurve für das Ein- und Ausblenden. Zusammen ergibt das eine
**Komposition**, eine Datei mit der Endung **`.lvcomp`**. Die Karaoke-Ebene
(*Ansicht → Karaoke*) liegt wie immer über allem.

> **Stand:** Eine Komposition lässt sich ganz im Panel bauen: Neu, Presets aus
> dem Effekt-Browser hineinziehen, verschieben, Länge, Kanal, Mischart, Ein-
> und Ausblenden, speichern. **Noch nicht im Panel:** eine Pegelkurve mit
> eigenen Punkten mitten im Clip — die geht vorerst nur über die Datei (siehe
> unten). Ein Beispiel steht im Projektordner unter
> `asset\composer_demo.lvcomp`; mit der App wird es noch nicht ausgeliefert.

### Öffnen und schließen

- ***Datei → Komposition öffnen...*** lädt eine `.lvcomp`, schaltet den Composer
  ein und spielt sie sofort ab. Fehlt eine der Preset-Dateien oder musste
  etwas gerichtet werden (etwa zwei Clips, die sich im selben Kanal
  überlappen), nennt ein Hinweisfenster die Stellen; der Rest läuft.
- Der **Effekt-Browser** zeigt `.lvcomp`-Dateien mit ihrem eigenen Icon (ein
  Fächer mit Zeitstrahl), unter den Filtern *Alle* und *LumiViz*. Ein
  **Doppelklick** öffnet die Komposition genauso wie *Komposition öffnen...*.
  Eine Komposition ist kein Preset: sie lässt sich nicht in die Effektkette
  ziehen, nicht als Favorit merken und wird beim Blättern übersprungen.
- ***Datei → Komposition schließen*** nimmt die Komposition weg — das Bild kommt
  wieder von der Effektkette.

Die Effektkette der App bleibt die ganze Zeit geladen; ist der Composer aus,
zeigt das Panel **Effektkette** sie wie immer.

**Mit Effektkette synchron** (Haken im Panel Composer) bestimmt, was die Effektkette
zeigt, solange eine Komposition das Bild liefert:

- **An:** die Kette des Clips, der im Composer angeklickt ist. Änderungen
  wirken sofort im gemischten Bild — auch bei Pause. Der Clip muss dafür
  nicht gerade laufen; zu sehen ist die Änderung, sobald seine Stelle dran ist.
- **Aus (Standard):** die Effektkette ruht — der Kettenbaum ist leer und grau.

**Die Kette eines Clips speichern:** mit dem gewohnten Speichern der
Effektkette — *Datei → Effektkette speichern* (Ctrl+S), *Effektkette speichern unter...* oder
die Preset-Zeile. Solange die Effektkette an einem Clip hängt, ist das **immer
ein Speichern unter neuem Namen**: das ursprüngliche Preset bleibt, wie es
ist (LumiViz schlägt `<Name>_comp` vor und lehnt den Namen des Originals ab).
Der Clip zeigt danach auf die neue Datei. Benutzen weitere Clips der
Komposition dasselbe alte Preset, fragt eine Liste zum Ankreuzen, welche von
ihnen ebenfalls auf das neue wechseln.

Danach trägt die Komposition einen Stern: der neue Verweis steht erst in der
`.lvcomp`, wenn du auch sie speicherst (**Speichern** im Panel Composer).

> Klickst du mit ungespeicherten Änderungen an der Kette einen anderen Clip
> an oder schaltest den Composer aus, sind sie ohne Rückfrage weg.

### Das Panel Composer

*Ansicht → Panels → Composer* — ein breites, flaches Panel, das beim ersten
Öffnen unten erscheint und sich wie jedes Panel umdocken oder ablösen lässt
(§7).

| Element | Funktion |
|---|---|
| **Composer an** | An: die Komposition liefert das Bild. Aus: die Effektkette liefert es — die Komposition bleibt im Panel geladen |
| ▶ / ⏸ | Abspielen / anhalten. Ist der Composer aus, schaltet Abspielen ihn ein |
| ⏹ | Stopp: anhalten und an den Anfang |
| Loop-Taste | Die **ganze Komposition** wiederholen (leuchtet bei aktiv) |
| Fortsetzen-Taste (⏩) | **Nach Neustart fortsetzen** (leuchtet bei aktiv), siehe unten |
| Zeit | Stelle und Länge, etwa „0:22.0 / 0:50.0". Hat die Komposition **Loop-Clips**, deren Töne noch gerechnet werden, steht hier in der Akzentfarbe „Töne werden vorbereitet… 12 / 40“ — die Uhr wartet, bis die Töne aller Loop-Clips da sind; ⏸ oder ⏹ bricht ab. Wird ein Loop, den der Composer spielt, im Panel Loop geändert, klingt er wie bisher, bis die neuen Töne fertig sind: dahinter „· Töne werden aktualisiert 3 / 5“. In Gelb „· einige Noten stumm, Vorbereitung 7 / 20“ heißt: nach einem Sprung fehlen Töne, die Uhr läuft weiter, und nur diese Noten schweigen, bis sie da sind (§16, „Die Töne werden vorbereitet“) |
| Lineal | Klick oder Ziehen springt an die Stelle; die rote Linie ist die Abspielmarke |
| Zeilen | Die Kanäle in der Reihenfolge der Datei, **CH1 oben** — im Bild liegt der erste Kanal zuunterst, jeder weitere darüber. Ein ausgeschalteter Kanal trägt „(aus)" |
| Blöcke | Die Clips mit dem Namen ihres Presets; die helle Linie darin ist die Pegelkurve |
| Zeile darunter | Der angeklickte Clip: Kanal · Datei · Start – Ende · Mischart |
| **Mit Abspielposition rollen** | Hineingezoomt folgt der Ausschnitt der laufenden Abspielmarke — siehe *Zoomen und Rollen* |
| **Einpassen** | Setzt den Zoom zurück (auch **Ctrl+0**) — siehe *Zoomen und Rollen* |

**Geladen ist nicht an.** Nimmst du den Haken **Composer an** heraus, läuft
wieder die Effektkette, die Komposition bleibt aber im Panel: die Clips
werden blasser, die Marke gestrichelt. So lässt sich etwas vorbereiten — ein
Klick ins Lineal merkt die Stelle, und beim Einschalten steht die Komposition
genau dort, angehalten.

**Steht die Komposition, stehen ihre Clips** — bei Pause, in einer Lücke und
am Ende. Die Karaoke-Ebene läuft dabei mit der Musik weiter.

### Zoomen und Rollen

Die Zeitachse zeigt zuerst die **ganze Länge** der Komposition auf ihrer
Breite, die Zeilen in Normalhöhe. Beides lässt sich ändern — die Zeit und
die Höhe der Zeilen, jede für sich oder beide zusammen.

| Geste | Wirkung |
|---|---|
| **Ctrl + Mausrad** | Die **Zeit** zoomen. Die Stelle unter dem Mauszeiger bleibt stehen |
| **Alt + Mausrad** | Die **Höhe der Zeilen** ändern, in Schritten von 10 %. Die Zeile unter dem Mauszeiger bleibt stehen |
| **Ctrl + Alt + Mausrad** | Zeit und Höhe zusammen |
| **Mausrad** | Nach oben und unten rollen |
| **Shift + Mausrad** | Nach links und rechts rollen |
| **Mittlere Maustaste** gedrückt ziehen | Den Ausschnitt in beide Richtungen verschieben |
| **Einpassen** oder **Ctrl+0** | Zurück: die ganze Länge auf der Breite, die Zeilen in Normalhöhe |

**Die Zeit:** Hinein geht es, bis ein Pixel eine Millisekunde ist; weiter
heraus als die ganze Länge geht es nicht. Das Lineal teilt sich dabei immer
feiner, zuletzt in Zehntelsekunden. Solange du hineingezoomt bist, bleibt
der Maßstab, auch wenn die Komposition länger wird. Passt wieder alles ins
Fenster — weil du herauszoomst oder das Panel breiter ziehst —, zeigt die
Zeitachse von selbst wieder die ganze Länge. Eine frisch geladene
Komposition beginnt immer mit der ganzen Länge.

**Die Höhe:** von 50 % bis 300 %. Die Zeilen MASTER, VISUAL, AUDIO und
KARAOKE sind immer 60 % so hoch wie ein Kanal. Kleine Zeilen zeigen mehr
Kanäle auf einmal, hohe lassen die Pegelkurve feiner ziehen. Die gewählte
Höhe bleibt über den Neustart und gilt für jede Komposition.

- Passt ein Name nicht mehr in seine niedrige Zeile, wird er nicht
  gezeichnet. Bleib mit der Maus darauf stehen — der Tooltip nennt ihn.
- Bei **50 % und 60 %** lassen sich die Punkte der Pegelkurve (die Griffe
  der Blenden und Stücke) nicht ziehen; sie sind dann auch nicht zu sehen.
  Clips verschieben, an den Kanten ziehen und der Doppelklick in den Kurven-Editor
  gehen in jeder Höhe.

**Was stehen bleibt:** Beim Rollen nach unten bleibt das **Lineal** oben
stehen, die Master-Zeilen rollen mit den Kanälen. Beim Rollen zur Seite
bleibt die **Spalte der Kanalnamen** links stehen. Ist der Anfang eines
Clips hinausgerollt, steht sein Name am linken Rand. Die Rollbalken
erscheinen nur, wenn es etwas zu rollen gibt.

**Einpassen** steht rechts in der Zeile mit *Neu*, *Laden...* und *Speichern*; sein
Tooltip zählt die Gesten auf. Dieselbe Liste steht im Rechtsklick-Menü der
Zeitachse unter *Zoom* — das Menü öffnet sich dafür auch ohne **Bearbeiten**.
**Ctrl+0** gilt, solange der Fokus im Panel Composer sitzt.

**Mit Abspielposition rollen** (daneben, Standard: an): Hineingezoomt zeigt die
Zeitachse nur einen Ausschnitt, und die Abspielmarke liefe hinaus. Mit dem
Schalter folgt der Ausschnitt ihr, **solange die Komposition spielt** —
ein Sprung im Stand lässt ihn, wo er ist.

| Art (*Einstellungen → Panels → Mit Abspielposition rollen*) | Verhalten |
|---|---|
| *Stetig* (Standard) | Die Abspielmarke bleibt in der Mitte, die Clips ziehen unter ihr durch. Am Anfang und am Ende der Komposition läuft die Marke selbst |
| *Seitenweise* | Der Ausschnitt steht, bis die Marke ihn verlässt; dann blättert er weiter, und die Marke steht an seinem linken Rand |

Solange du eine Maustaste in der Zeitachse gedrückt hältst oder an einem
Rollbalken ziehst, bewegt sich der Ausschnitt nicht von selbst. Willst du
bei laufender Komposition länger an einer anderen Stelle arbeiten, nimm den
Haken heraus. Der Schalter bleibt über den Neustart.

> **Grenze:** Ziehst du einen Clip an den Rand des Ausschnitts, rollt die
> Zeitachse nicht von selbst mit. Das Mausrad rollt auch während des Ziehens.

### Bearbeiten

Bearbeitet wird nur, wenn der Haken **Bearbeiten** im Kopf des Panels gesetzt ist.
Nach jedem Start ist er aus — ein versehentliches Ziehen ändert dann nichts.

| Handgriff | Wirkung |
|---|---|
| Clip ziehen | Verschieben. In eine andere Zeile gezogen, wechselt der Clip den Kanal |
| Linke / rechte Kante ziehen | Anfang / Ende des Clips. Ein- und Ausblendung bleiben an ihrer Kante und gleich lang |
| **Entf** | Löscht den angeklickten Clip |
| Klick auf eine **freie Stelle** einer Kanalzeile | Setzt dort die **Einfügemarke** — ein Strich mit Dreieck in dieser Zeile, die Zeile ist leicht hervorgehoben. Rastet ein wie ein Clip (Alt: frei). Die Zeile unten nennt Kanal und Zeit |
| **Ctrl+C** / **Ctrl+X** | Kopiert bzw. schneidet den angeklickten Clip aus — mit Länge, Pegelkurve, Mischart und (beim Song) Einsatz. Auch im Rechtsklick-Menü: *Clip kopieren*, *Clip ausschneiden* |
| **Ctrl+V** | Fügt den Clip mit seinem **Anfang an der Einfügemarke** ein. Auch: Rechtsklick auf eine freie Stelle → *Clip hier einfügen* |
| **Mischung** (unten rechts) | Mischart des angeklickten Clips |
| **Gain** (unten rechts, am Ton-Clip statt *Mischung*) | Wie viel lauter oder leiser der angeklickte Song oder Loop spielt als seine Datei, −24 bis +24 dB. Die Pfeile und das Mausrad gehen in Schritten von 0,5 dB, eintippen lässt sich auf 0,1 genau. Ein Clip mit Gain trägt rechts eine Marke („+6.0 dB“); Rechtsklick → *Gain zurücksetzen* setzt ihn auf 0 dB zurück |
| **Lautheit angleichen...** (unten rechts, immer da) | Öffnet den Dialog, der alle Ton-Clips misst und gleich laut stellt (siehe unten); nur mit *Bearbeiten* und wenn die Komposition einen Ton-Clip hat. Ein angeklickter Ton-Clip ist im Dialog fett |
| **Esc** während eines Zugs | Bricht ihn ab |
| *Bearbeiten → Rückgängig* / *Wiederholen* (Ctrl+Z / Ctrl+Y) | Nimmt den letzten Schritt zurück / holt ihn wieder |

**Kopieren und Einfügen im Einzelnen.** Die Einfügemarke ist nicht die
Abspielmarke: sie steht still, auch wenn die Komposition läuft, und ein Klick
auf sie lässt die Musik nicht springen. Eingefügt wird nur in einen Kanal der
passenden Art — ein Bild-Clip in eine Zeile CH…, ein Song in eine Zeile A….
Liegt an der Marke schon ein Clip, landet der eingefügte in der nächsten
Lücke, in die er ganz passt; gekürzt wird er nicht. Nach dem Einfügen steht
die Marke hinter dem neuen Clip — noch einmal Ctrl+V hängt den nächsten an.
Ohne Marke landet die Kopie hinter dem angeklickten Clip. Kopieren geht auch
ohne **Bearbeiten**, und die Ablage gilt über das Laden einer anderen Komposition
hinweg.

**Die Zeit unter dem Zeiger:** Fährst du mit der Maus über das Lineal, zeigt
ein kleines Schild die Zeit an dieser Stelle.

**Ein- und Ausblenden** (auch nur mit **Bearbeiten**): Oben in jedem Clip sitzen
zwei kleine weiße Quadrate — links der Griff der Einblendung, rechts der der
Ausblendung.

- **Länge:** Zieh den linken Griff nach rechts, und der Clip blendet über
  diese Strecke ein; der rechte Griff nach links ergibt die Ausblendung.
  Zurück an die Kante gezogen ist die Blende wieder weg. Die helle Linie im
  Clip zeigt den Verlauf.
- **Form:** Rechtsklick auf den Clip → *Einblenden* bzw. *Ausblenden* zeigt die
  **Blenden-Presets**: die mitgelieferten — Linear, S-curve, Ease in, Ease
  out, Exponential, Hold (Sprung am Ende) und **Bezier** — und alle, die du
  im Kurven-Editor selbst gespeichert hast. Der Haken steht an dem Preset,
  dessen Form die Blende gerade trägt; gleicht sie keinem, steht keiner. Hat
  die Blende noch keine Länge, bekommt sie bei der Wahl zwei Sekunden.
  **Die Ausblendung ist dieselbe Form, rückwärts gelesen:** eine Form, die
  als Einblendung langsam losgeht (Ease in), kommt als Ausblendung langsam an.
- **Bezier:** Ist der Clip angeklickt, zeigt eine Bézier-Blende zwei gelbe
  Punkte mit Hebeln. Zieh sie, und die Kurve folgt — der erste Punkt gehört
  zum dunklen Ende der Blende, der zweite zum hellen.
- **Wird der Clip zu kurz für seine Blenden,** werden sie gestaucht — beide
  im Verhältnis ihrer Längen. Die eingestellten Längen merkt sich der Clip:
  ziehst du ihn wieder länger, sind die Blenden wieder so lang wie zuvor, auch
  nach Speichern und Laden. Ziehst du dagegen an einem gestauchten Griff, gilt
  ab da, was du siehst.

Eine Blende, deren Form aus mehr als einem Abschnitt besteht (im Kurven-Editor
gezeichnet), behält den Griff für die Länge; ihre Form änderst du im Kurven-Editor.
Wählst du im Rechtsklick-Menü ein Preset, ersetzt es die gezeichnete
Form.

**Kurven-Editor — die Form einer Kurve zeichnen.** Ein eigenes Fenster, das
offen bleiben kann, während du im Composer weiterarbeitest. Es öffnet sich mit
einem **Doppelklick auf eine Blende** im Clip oder über Rechtsklick auf den
Clip → *Einblendkurve bearbeiten...* / *Ausblendkurve bearbeiten...* (eine Blende, die es
noch nicht gibt, entsteht dabei mit zwei Sekunden). Das Teil, an dem das
Fenster hängt, trägt im Clip unten einen gelben Strich. Klickst du einen
anderen Clip an, zeigt das Fenster dessen Teil; ohne **Bearbeiten** zeigt es die
Kurve nur an.

Die Kurve im Fenster kennt **keine Zeit**: von links nach rechts läuft die
Dauer, von unten nach oben der Pegel. Wie lang die Blende ist, steht darunter.
Das Fenster zeigt die Kurve so, **wie sie am Clip wirkt**: eine Einblendung
steigt von links unten nach rechts oben, eine Ausblendung fällt von links oben
nach rechts unten. Es ist beide Male dieselbe Form — eine Zeile unter der
Kurve sagt, wenn sie gespiegelt gezeigt wird.

| Bedienung | Wirkung |
|---|---|
| Punkt ziehen | Verschiebt ihn — zwischen seinen Nachbarn. Anfang und Ende einer Blende bleiben fest |
| Doppelklick ins Leere | Ein neuer Punkt |
| Doppelklick auf einen Punkt, oder **Entf** | Nimmt ihn weg |
| Rechtsklick → *Form des Abschnitts* | Die Form des Abschnitts ab dem Punkt davor: Linear, S-Kurve, Ease-In, Ease-Out, Exponentiell, Halten, Bezier |
| Gelbe Punkte | Die zwei Anfasser eines Bézier-Abschnitts |

Jeder Schritt wirkt sofort im Bild und lässt sich mit *Bearbeiten → Rückgängig*
zurücknehmen.

- **Preset** (oben): eine Liste fertiger Kurven. Eine Wahl ersetzt die Form;
  Dauer und Lage bleiben. **Speichern...** legt die gezeichnete Kurve unter einem
  Namen ab, **Löschen** löscht ein eigenes Preset — die mitgelieferten bleiben.
  Ein Blenden-Preset passt auf beide Seiten: als Ausblendung läuft es
  rückwärts. „(eigenes)" heißt: die Kurve gleicht keinem Preset.
- **Dauer** (unten): die eingestellte Länge der Blende. Ist der Clip zu
  kurz, steht daneben in Klammern, wie lang sie gerade ist — „(jetzt 2.10 s)".
  Trägst du dann einen neuen Wert ein, gilt für die mitgestauchten Teile ab da
  der Stand, den du siehst.
- **Grundpegel:** der Pegel des Clips zwischen seinen Blenden und
  Stücken, 0 … 100 %. Die Blenden laufen von null bis dorthin.

**Stücke mitten im Clip.** Rechtsklick in den Clip → *Form hier hinzufügen* legt an
der Stelle ein Stück an — zuerst eine weiche Delle, zwei Sekunden breit — und
öffnet seine Kurve. Ein Stück senkt den Pegel vom Grundpegel in Richtung
null: im Kurven-Editor ist oben der Grundpegel, unten null.

- **Griffe oben im Clip:** die kleine **Raute** über der Mitte des Stücks
  verschiebt es, die **Striche** an seinen Kanten ändern die Breite — die
  Mitte bleibt dabei, wo sie ist. Ein Stück hält an der nächsten Blende und
  am nächsten Stück an; durch Ziehen wird nichts gestaucht. Es rastet ein wie
  ein Clip, mit Alt frei.
- **Breite** und **Position** (unten im Fenster): dieselben Werte als Zahlen —
  wie breit das Stück ist und wo seine Mitte liegt, gezählt vom Anfang des
  Clips. Wird der Clip länger oder kürzer, behält das Stück seine Breite und
  seinen Anteil an der Länge.
- **Umgekehrt:** oben und unten tauschen — das Stück **hebt** den Pegel, vom
  Grundpegel bis auf voll. Mit *Grundpegel* 0 % ist der Clip damit nur in
  seinen Stücken zu sehen. Die Kurve im Fenster dreht sich mit: aus der Delle
  wird ein Buckel. Als Preset gespeichert ist es dieselbe Kurve, ungekippt.
- Doppelklick auf ein Stück oder Rechtsklick → *Formkurve bearbeiten...* öffnet
  seine Kurve, *Form löschen* nimmt es weg. Rechtsklick auf ein Stück →
  *Form* zeigt die **Stück-Presets** (mitgeliefert Dip Soft, Dip Sharp, Dip
  Flat und Late fade in, dazu deine eigenen); eine Wahl ersetzt nur die Form
  — Lage, Breite und *Umgekehrt* bleiben.
- **Unsichtbar einfahren, später einblenden** (Preset **Late fade in**): Soll
  ein Clip schon laufen, bevor man ihn sieht — damit sein Effekt eingefahren
  ist, wenn er erscheint —, lege ein Stück an (Rechtsklick → *Form hier
  hinzufügen*), wähle per Rechtsklick auf das Stück → *Form* → **Late fade in**,
  mach es **zuerst** so breit, wie das Einfahren dauern soll (die Striche an
  den Kanten oder *Breite* im Kurven-Editor — am Rand des Clips lässt es sich
  nicht mehr verbreitern, weil die Mitte dabei stehen bleibt), und ziehe es
  **dann** mit der Raute ganz an den **Anfang des Clips**. Der Clip bleibt dann über den größten
  Teil des Stücks unsichtbar, blendet in dessen letztem Teil weich ein und
  bleibt oben; eine Ausblendung am Ende wirkt wie gewohnt. *Umgekehrt* bleibt
  dabei aus, eine eigene Einblendung braucht der Clip nicht. Das Preset
  gehört an den Clip-Anfang: mitten im Clip spränge der Pegel an seinem
  Anfang auf null.
- Berühren sich Stücke und Blenden, weil der Clip zu kurz ist, werden die
  sich berührenden gleichmäßig gestaucht — wie bei den Blenden.

Die Presets liegen als Dateien: mitgeliefert in `asset/composer/fades`
(`.lvfade`) und `asset/composer/shapes` (`.lvshape`), eigene im Benutzerordner
unter `composer/fades` und `composer/shapes`.

**Neues hinein** (auch nur mit **Bearbeiten**):

- **Neu** (oben rechts) beginnt eine leere Komposition mit einem Kanal. Sie
  heißt „unbenannt", bis du sie mit **Speichern** unter einem Namen ablegst.
  **Laden...** öffnet eine vorhandene — dasselbe wie *Datei → Komposition öffnen...*.
- **Presets hineinziehen:** Zieh ein Preset aus dem **Effekt-Browser** — oder
  eine oder mehrere Dateien aus dem Explorer — in die Zeile eines Kanals.
  Jeder neue Clip ist 20 Sekunden lang (einstellbar, siehe Einstellungen:
  *Länge neuer Clips*) und läuft auf vollem Pegel; mehrere
  Dateien liegen hintereinander. Fällt der Clip in eine Lücke, reicht er höchstens bis zum
  nächsten Clip; fällt er auf einen Clip, landet er in der nächsten Lücke.
  Ctrl, Ctrl+Shift und Alt wirken wie beim Verschieben.
  **Während des Ziehens zeigt ein Schatten, wo der Clip landen wird** — in
  seiner Länge, mit einem Strich an seinem Anfang. Über einer Zeile der
  anderen Art (ein Preset über einer Zeile A…, ein Song über einer Zeile CH…)
  erscheint kein Schatten, und dort fällt auch nichts.
- **Neuer Kanal:** Zieh das Preset **unter die letzte Zeile** — dort steht
  während des Ziehens „Neuer Kanal". Oder Rechtsklick → *Kanal hinzufügen*.
- **Rechtsklick** auf eine Zeile: *Kanal umbenennen...*, *Kanal eingeschaltet*
  (ein ausgeschalteter Kanal trägt nichts zum Bild bei), *Kanal löschen*
  (samt seinen Clips), *Kanal hinzufügen*; auf einem Clip zusätzlich *Clip löschen*
  und **Clip eingeschaltet** — ein ausgeschalteter Clip bleibt stehen und lässt sich
  bearbeiten, spielt aber nicht: kein Ton, kein Bild, er zählt nicht als
  laufender Song, *Weiter* / *Zurück* springen an ihm vorbei. Er trägt „(aus)“
  hinter dem Namen. Liegt an der Stelle sonst kein Song, nennt ihn auch das
  Panel **Player** so („Composer - <Titel> (aus)“), der Balken läuft durch
  ihn; Tag View und Karaoke bleiben beim letzten gespielten Song. Kürzel für
  den angeklickten Clip: **Ctrl+E** (nur mit *Bearbeiten*). Auf einem **Loop-Clip**
  steht dazu *Im Panel Loop öffnen* — auch ohne *Bearbeiten*: der Loop kommt ins
  Panel **Loop**; hat das Panel Ungespeichertes, fragt es wie bei *Laden...*.
  Darunter *Audio exportieren...*: der Loop über Versatz und Länge des Clips als
  WAV-Datei, ohne Gain, Blenden und Pegelkurve (§16, „Als WAV exportieren“).
- **Kanäle verschieben:** Zieh einen Kanal an seinem **Namen** (linke Spalte)
  nach oben oder unten — ein Strich zeigt, wo er landet; Esc bricht ab. Oder
  Rechtsklick auf die Zeile → **Kanal nach oben** / **Kanal nach unten**.
  Die Reihenfolge der Bild-Kanäle ist die Reihenfolge, in der gemischt wird:
  der oberste liegt im Bild **zuunterst**, jeder weitere darüber. Einen
  Bild-Kanal zu verschieben ändert also das Bild, wie in einem Ebenen-Stapel.
  Audio-Kanäle lassen sich frei dazwischen legen; für den Ton ändert sich
  dabei nichts. Farbe, Clips und Auswahl gehen mit dem Kanal.
- **Kanäle nach Art ordnen:** Rechtsklick in die Zeitachse → **Kanäle sortieren**
  → *Visuals zuerst* oder *Audio zuerst* legt alle Kanäle der einen Art nach
  oben und die der anderen nach unten. Innerhalb jeder Art bleibt die
  Reihenfolge, wie sie ist — das Bild ändert sich dadurch **nicht**. Ein
  Eintrag ist grau, wenn die Kanäle schon so liegen.
- **Kanalfarben:** Jeder Kanal hat seine eigene Farbe — Bild-Kanäle kühle
  Töne (Blau, Violett, Grün …), Audio-Kanäle warme (Orange, Rot, Gelb …), so
  bleibt die Art an der Farbe erkennbar. Ein neuer Kanal bekommt die nächste
  freie Farbe seiner Reihe. Rechtsklick auf die Zeile → **Kanalfarbe...**
  wählt eine beliebige andere, **Kanalfarbe zurücksetzen** gibt ihm wieder eine
  Farbe der Reihe. Die Farbe gehört dem Kanal und steht in der Datei: sie
  bleibt, wenn ein anderer Kanal gelöscht wird. Eine ältere Komposition ohne
  Farben bekommt sie beim Laden nach der Reihenfolge ihrer Kanäle.
- Enthält eine hineingezogene Kette einen **Host Switcher**, sagt LumiViz das:
  der Switcher schaltet in seinem Clip weiter — dann wechseln zwei.

Hinter dem Ende der Komposition zeigt die Zeitachse etwas Luft, damit sich
dort etwas ablegen oder ein Clip darüber hinausziehen lässt.

**Der Audio-Kanal — Musik in der Komposition.** Ein Audio-Kanal trägt Songs
als Clips. Ist einer eingeschaltet und der Composer an, **spielt die
Komposition die Musik selbst**: die Songs laufen zu ihren Zeiten, mehrere
zugleich, wo sie sich überlagern. Der Player schweigt so lange, und die
Playlist ruht.

- **Anlegen:** Rechtsklick in die Zeitachse → *Audio-Kanal hinzufügen* (er heißt
  A1, A2 …) — oder einen Song **unter die letzte Zeile** ziehen; dort steht
  dann „Neuer Audio-Kanal".
- **Songs hineinziehen:** aus dem **Audio-Browser**, der **Playlist** oder dem
  Explorer in die Zeile des Audio-Kanals. Der Clip ist so lang wie der Song
  und zeigt dessen **Wellenform** (sie erscheint kurz nach dem Ablegen). Songs
  fallen nur in Audio-Kanäle, Presets nur in die anderen.
- **Kanten:** Die rechte Kante nach links **schneidet den Song ab** — dahinter
  ist Stille, bis der nächste Clip kommt. Die linke Kante nach rechts lässt
  den Song **später einsetzen**; was bleibt, ist an derselben Stelle zu hören.
  Länger als der Song lässt sich der Clip nicht ziehen. Die Clip-Zeile unten
  nennt die Stelle im Song, an der er einsetzt.
- **Loops als Clips:** auch ein Loop (`.lvloop`, §16) fällt in einen
  Audio-Kanal — aus dem Audio-Browser oder dem Explorer. Der neue Clip ist
  **einen Durchlauf** lang und hat kein Ende: länger gezogen **wiederholt** er
  sich, bis der Clip endet. Statt einer Wellenform steht ein gestrichelter
  Strich an jeder Stelle, an der der Loop von vorn beginnt. Die linke Kante
  lässt ihn mitten im ersten Durchlauf einsetzen. Alles andere gilt wie für
  einen Song: Pegelkurve, Blenden, Überlagern, und er zählt als **laufender
  Song** — mit dem Titel und den übrigen Tags aus seiner Datei, als Länge
  zeigt das Panel Player einen Durchlauf. Hat das Panel Loop dieselbe Datei
  gerade offen, spielt der Clip, was dort steht — **auch Ungespeichertes** —,
  und jede Änderung dort ist sofort in der Komposition zu hören.
- **Ein- und Ausblenden:** wie am Bild — Griffe, Formen, Kurven-Editor, Stücke,
  dieselben Presets. Der Pegel ist hier die **Lautstärke**: voller Pegel ist
  so laut, wie der Regler im Panel Player steht; die Wellenform im Clip wird
  mit dem Pegel schmaler.
- **Gain — einen Clip lauter oder leiser als seine Datei:** ein selbst gebauter
  Loop ist oft viel leiser als ein fertiger Song. Das Feld **Gain** unten rechts
  (nur mit *Bearbeiten*) hebt oder senkt einen Ton-Clip um bis zu 24 dB. Es ist
  getrennt von der Pegelkurve: die Blenden laufen weiter von 0 bis 1, das Gain
  kommt obendrauf. Welcher Song als **laufender Song** gilt, entscheidet
  weiter die Pegelkurve, nicht das Gain.
- **Limiter — Spitzen über 0 dB abfangen:** hebt das Gain einen Clip an, oder
  spielen mehrere Songs zugleich, kann die Summe über 0 dB steigen und am
  Ausgang hart abschneiden. Der Haken **Limiter** (in der Zeile von
  *Loop-Überlappung*, hinter *Visuals überlappen sich selbst*, nur mit *Bearbeiten*; Standard: an)
  senkt solche Spitzen weich unter −0,1 dB; was darunter bleibt, geht
  unverändert durch. Damit er nicht knackt, schaut er rund 5 ms voraus: mit
  gesetztem Haken kommt der Ton um diese 5 ms später, beim Umschalten springt
  er um so viel. Die Visuals sehen den Ton hinter dem Limiter. Der Haken
  gehört zur Komposition und steht in ihrer Datei; er wirkt, solange der
  Composer den Ton führt.
- **Lautheit angleichen — alle Clips gleich laut:** der Knopf **Lautheit angleichen...**
  unten rechts (immer da, wählbar mit *Bearbeiten*) oder
  Rechtsklick auf einen Ton-Clip → **Lautheit an diesen Clip angleichen...** öffnet
  einen Dialog. Er misst jeden Ton-Clip nach EBU R128 (LUFS) — genau den Teil,
  den der Clip spielt, ohne seine Pegelkurve; einen Loop einen Durchlauf lang,
  mit dem Nachklang des vorigen. Das läuft im Hintergrund, Zeile um Zeile;
  einen schon gemessenen Song kennt LumiViz auch nach einem Neustart
  (*Neu messen* misst neu). Oben wählt **Ziel**, woran angeglichen wird:
  ein Clip — er behält 0 dB, jeder andere bekommt den Abstand seiner Lautheit —
  oder **Fester Pegel** mit einem Wert in LUFS. Zuerst ist der lauteste Clip
  gewählt; Fester Pegel merkt sich der Dialog. Je Zeile stehen **Lautheit**,
  **Spitze**, das **Gain** als Schieber und **Vorschlag**; käme die Spitze mit
  dem Vorschlag über 0 dB, steht er gelb mit Warnzeichen, und darunter, was der
  Limiter daraus macht. **Vorschläge übernehmen** übernimmt alle Vorschläge.
  Der Dialog sperrt den Composer nicht: was in ihm steht, **hört man sofort**,
  während der Composer spielt. **Zu hören: A/B** wechselt zwischen den Gains von
  vorher (A) und denen im Dialog (B); **▶** in einer Zeile springt in die Mitte
  dieses Clips und spielt. Solange der Dialog offen ist, ist *Bearbeiten* grau.
  **OK** übernimmt alles als **einen** Schritt („Lautheit angleichen“, mit Ctrl+Z
  zurück), **Abbrechen** oder Schließen stellt die Gains von vorher wieder her.
  Clips ausgeschalteter Kanäle stehen grau in der Liste und werden mitgemessen.
- **Mehrere Audio-Kanäle — Songs überlagern und überblenden:** alle
  eingeschalteten Audio-Kanäle spielen **zugleich**, jeder Song mit seiner
  eigenen Pegelkurve. Liegt das Ende eines Songs in A1 über dem Anfang eines
  Songs in A2, und blendet der eine aus, während der andere einblendet, ist
  das eine **Überblendung**. Im selben Kanal liegen Songs nur hintereinander.
- **Das Bild reagiert auf das, was zu hören ist:** die Visuals bekommen die
  **Summe** aller gerade spielenden Songs, jeder mit seinem Pegel — ein Song,
  der gerade leise eingeblendet wird, bewegt das Bild auch nur wenig.
- **Der laufende Song:** Songtext (Karaoke-Ebene, Lyrics), Tags in
  Text-Vorlagen, Tag View, die Markierung im Audio-Browser und „bei
  Songwechsel" im Host Switcher folgen **einem** Song — dem, dessen
  Pegelkurve an der Stelle am höchsten steht. In einer Überblendung wechselt
  das dort, wo sich die beiden Kurven kreuzen. Stehen zwei gleich hoch, bleibt
  es beim bisherigen.
- **Die Uhr führt:** die Zeit der Komposition läuft nach der Uhr, und die
  Songs werden an ihr gehalten — Bild und Musik bleiben zusammen, auch nach
  Pause, Sprung und in der Schleife. In einer Lücke ohne Song läuft die
  Komposition still weiter.
- **Das Panel Player** zeigt dann den laufenden Song als **„Composer -
  <Titel>"**, mit Künstler, Stelle im Song und Länge:
  - **Abspielen / Pause** und **Stopp** wirken auf die ganze Komposition — auch in
    einer Lücke. Der Abspielen-Knopf zeigt, ob die **Komposition** läuft.
  - **Weiter / Zurück** springen zum Anfang des nächsten bzw. vorigen Songs
    der Komposition.
  - Ein Griff in den **Fortschrittsbalken** springt im gezeigten Song; die
    Komposition springt an die Stelle, an der das zu hören ist (höchstens bis
    an den Anfang oder das Ende seines Clips).
  - In einer **Lücke** bleiben der zuletzt gezeigte Song und der Balken
    stehen.
  - **Lautstärke** und **Mute** gelten für den ganzen Ton der Komposition.
  - Der **Loop-Knopf** des Panels ist grau — die Schleife der Komposition
    steht im Panel Composer.

  Dasselbe gilt für die Kürzel und das Menü.
- **Aus:** Mit dem letzten Audio-Kanal auf *Kanal eingeschaltet* aus oder dem
  Composer aus endet der Ton der Komposition, und der Player gehört wieder der
  Playlist. Spielte er, als die Komposition übernahm, **spielt er von selbst
  weiter**; sonst steht er angehalten auf seinem Titel. Abschalten lässt sich
  das Weiterspielen in den Einstellungen (unten). Hat der Player gar keinen
  Titel geladen, zeigen das Panel Player und Tag View danach **„Kein Titel
  geladen"**, und der Songtext der Komposition verschwindet.

**Trifft der gezogene Clip auf einen Nachbarn im selben Kanal,** entscheidet
die Taste, die du beim Ziehen hältst:

| Taste | Was geschieht |
|---|---|
| keine | Der Clip **hält am Nachbarn an**: eine Kante geht nur bis dorthin, ein verschobener Clip landet bündig in der nächsten Lücke, in die er passt. Sonst ändert sich nichts |
| **Ctrl** | Der gezogene Clip gewinnt: der Nachbar wird **gekürzt**, ein ganz überdeckter verschwindet |
| **Ctrl+Shift** | Die Nachbarn **rücken mit** und schieben ihrerseits weiter; ihre Länge bleibt |

**Einrasten:** Beim Ziehen rastet der Clip auf die Kanten anderer Clips (auch
in anderen Kanälen) und auf die Abspielmarke ein, sonst auf das Raster der
Datei (eine Sekunde, Feld `gridSeconds`). Mit gedrückter **Alt**-Taste ziehst
du frei.

**Das Ende der Komposition** folgt dem letzten Clip: wird er kürzer,
verschoben oder gelöscht, endet die Komposition entsprechend früher — Loop
und die Einstellung *Ende einer Komposition* greifen dort. Soll sie länger
laufen (oder früher enden) als ihre Clips, setz bei eingeschaltetem **Bearbeiten**
unten den Haken **Festes Ende** und stell die Zeit daneben ein. Das feste Ende
trägt im Lineal eine eigene, orange Marke; die leere Strecke zwischen dem
letzten Clip und dem Ende ist schraffiert — dort ist das Bild schwarz.

**Die Schleife mit Überlappung** (Feld **Loop-Überlappung** unten im Panel, bei
eingeschaltetem **Bearbeiten**): Mit **Loop** an beginnt die Komposition um diese
Zeit **vor** ihrem Ende wieder von vorn — ihre letzten und ihre ersten
Sekunden laufen zugleich, im Bild und im Ton. Die Runde wird dadurch um die
Überlappung kürzer.

- **Geblendet wird nichts von selbst.** Jeder Clip behält seine Pegelkurve:
  blende die Clips am Ende aus und die am Anfang ein, dann ergibt die
  Schleife eine Überblendung. Ohne Blenden liegen beide voll übereinander.
- **Die Zeitachse zeigt beide Fenster**, solange Loop an ist: die ersten und
  die letzten Sekunden sind getönt, mit einer gestrichelten Grenze. Was im
  vorderen Fenster liegt, trifft auf das im hinteren. Läuft die Komposition
  durch das Fenster, läuft die rote Marke vorn und eine zweite, blassere
  hinten mit.
- **Beim ersten Durchlauf** spielt noch kein Ende in den Anfang — erst ab
  der zweiten Runde. Ein Klick ins **hintere** Fenster spielt beide; ein
  Klick ins vordere nur den Anfang.
- Es wirkt höchstens die halbe Länge der Komposition. **0** = die Schleife
  springt wie bisher vom Ende an den Anfang.
- **Songs überlappen sich selbst** (Standard: an) betrifft einen Song, der in
  beiden Fenstern liegt — etwa einen über die ganze Komposition. An: er
  spielt im Fenster zweimal, sein Ende klingt aus, während sein Anfang schon
  läuft. Aus: er spielt sein Ende zu Ende und springt dann im Song zurück.
- **Visuals überlappen sich selbst** (Standard: aus) betrifft einen **Bild-Clip**
  in beiden Fenstern — etwa ein Preset über die ganze Komposition. Aus: er
  läuft einmal durch, ohne Neustart; im Fenster gilt der höhere seiner zwei
  Pegel. An: im Fenster läuft er zweimal — das laufende Exemplar spielt das
  Ende, ein frisch gestartetes wird für den Anfang darübergemischt, jedes mit
  seinem Pegel; hinter dem Fenster läuft das frische allein weiter. Das lädt
  das Preset kurz vor dem Umschlag ein zweites Mal und braucht für die Dauer
  des Fensters den doppelten Grafikspeicher. Der Clip, an dem *Mit Effektkette
  synchron* gerade hängt, läuft immer nur einmal.

Beide Werte gehören zur Komposition und stehen in ihrer Datei. Auch ohne
Überlappung beginnt eine Schleife jetzt weicher: die ersten Clips sind beim
Umschlag schon geladen, und ein Song über die ganze Länge setzt nahtlos neu
an.

**Die ganze Komposition ein- und ausblenden** (Felder **Einblenden** und **Ausblenden**
daneben, bei eingeschaltetem **Bearbeiten**): Die Komposition blendet über
diese Zeit am Anfang ein und vor ihrem Ende aus — Bild **und** Ton, zusätzlich
zu den Pegelkurven der Clips. Das gilt **immer**: beim ersten Start, in jeder
Runde einer Schleife und ohne Loop. Zusammen mit *Loop-Überlappung* ergibt das
eine fertige Überblendung von Ende und Anfang, ohne dass du die Clips einzeln
blenden musst. Die Karaoke-Ebene wird nicht mitgeblendet. Auch diese Werte
stehen in der Datei der Komposition; **0** = keine Blende.

**Die Zeile MASTER — die Pegelkurve der ganzen Komposition:** Direkt unter dem
Lineal liegt die Zeile **MASTER**. Sie zeigt die Kurve, mit der die ganze
Komposition gemischt wird, als einen Balken über ihre ganze Länge, und sie
lässt sich bedienen **wie die Pegelkurve eines Clips**:

- **Anklicken** wählt sie aus; die Zeile unter der Zeitachse nennt sie dann.
- **Die Blenden:** oben im Balken sitzt je ein Griff für die Länge von *Einblenden*
  und *Ausblenden* — ziehen ändert dieselben Werte wie die zwei Felder.
  Rechtsklick → *Einblenden* / *Ausblenden* wählt die Form aus den Blenden-Presets,
  *Einblendkurve bearbeiten...* / *Ausblendkurve bearbeiten...* öffnet den
  **Kurven-Editor**.
- **Stücke:** Rechtsklick → *Form hier hinzufügen* legt an dieser Stelle eine
  Absenkung in die Kurve — etwa für eine Ansage oder einen ruhigen Übergang.
  Die Raute verschiebt sie, die Striche an den Kanten ändern die Weite; im
  Kurven-Editor lässt sie sich formen und mit **Umgekehrt** zur Anhebung machen.
- **Grundpegel:** im Kurven-Editor, Feld *Grundpegel* — der Pegel der ganzen
  Komposition zwischen den Teilen.
- **Das Ende ziehen:** Ist **Festes Ende** angehakt, lässt sich die rechte Kante
  des Balkens ziehen — das ändert das feste Ende, wie das Zeitfeld daneben. Es
  rastet ein wie ein Clip (mit Alt frei). Ohne *Festes Ende* folgt das Ende dem
  letzten Clip, die Kante lässt sich dann nicht ziehen.

Ein Unterschied zum Clip: Ein Stück der Zeile MASTER liegt an einer **festen
Stelle der Zeitachse**. Wird die Komposition länger oder kürzer, bleibt es
dort. Liegt es danach hinter dem Ende, wirkt es nicht — es bleibt aber
gespeichert und ist wieder da, sobald die Komposition wieder so lang ist.
Verschieben, Kopieren und Löschen wie bei einem Clip gibt es an dieser Zeile
nicht. Alles wirkt auf Bild **und** Ton, zusätzlich zu den Pegelkurven der
Clips, und steht in der Datei der Komposition.

**Die Zeilen VISUAL und AUDIO — nur das Bild, nur der Ton:** Unter MASTER
liegen zwei weitere Zeilen derselben Art. **VISUAL** ist eine Pegelkurve nur
für das Bild, **AUDIO** eine nur für den Ton. Beide lassen sich bedienen wie
die Zeile MASTER: anklicken, Griffe der Blenden, Rechtsklick für Formen,
Stücke und den Kurven-Editor, Grundpegel. Zwei Unterschiede: die Felder *Einblenden*
und *Ausblenden* unten im Panel gehören MASTER — an VISUAL und AUDIO zieht
man die Blende am Griff —, und das feste Ende zieht man nur an MASTER.

Die Kurven werden **malgenommen**: das Bild bekommt *Clip × MASTER × VISUAL*,
der Ton *Clip × MASTER × AUDIO*. Damit geht, was MASTER allein nicht kann:

- **Musik für einen Moment weg, das Bild läuft weiter** — ein Stück in der
  Zeile AUDIO an der Stelle (etwa für eine Ansage, deren Zeitpunkt feststeht).
- **Das Bild vor dem Ton** — in VISUAL eine kurze, in AUDIO eine lange
  Einblendung (oder umgekehrt).
- **Der Ton insgesamt leiser** als gemischt — Grundpegel der Zeile AUDIO.

Die Visuals sehen den Ton, wie er zu hören ist: senkt die Zeile AUDIO die
Musik ab, reagieren sie auch schwächer.

**Die Zeile KARAOKE — der Songtext über der Zeit:** Die vierte Zeile ist die
Pegelkurve der **Karaoke-Ebene**: sie bestimmt, wie stark der Songtext über
dem Bild liegt. Bedient wird sie wie die anderen — Blenden am Griff, Stücke,
Kurven-Editor. So lässt sich der Text für ein Solo ausblenden, erst mit der
ersten Strophe einblenden oder die ganze Komposition über halb durchsichtig
halten. Sie steht für sich: MASTER und VISUAL blenden den Songtext **nicht**
mit — wer Bild und Text zusammen ausblenden will, zieht beide Kurven.

Die Zeile wirkt nur, wenn die Karaoke-Ebene **an** ist. Dafür sitzt oben im
Panel der Haken **Karaoke** — derselbe Schalter wie *Karaoke an* im Panel
Karaoke, *Ansicht → Karaoke* und Ctrl+K; wo immer man schaltet, zeigen es alle.
Die Kurve ist für Geplantes, der Haken für den Moment. Ein Teil des Songtexts
mit der Mischart *XOR* kennt keine Stärke: er ist voll da, bis die Kurve null
erreicht.

Die vier Zeilen sind niedriger als ein Kanal; ohne eingestellte Kurve zeigt
jede einen leeren Balken und ändert nichts.

**Speichern:** Ein Stern hinter dem Dateinamen zeigt ungespeicherte
Änderungen. **Speichern** schreibt sie in die geladene Datei, **Speichern unter...** fragt
nach einem neuen Namen und arbeitet dann mit dieser Datei weiter. Vor *Komposition
öffnen*, *Komposition schließen* und dem Beenden fragt LumiViz bei
ungespeicherten Änderungen nach (Speichern / Verwerfen / Abbrechen).

Läuft die Komposition, während du sie bearbeitest, siehst du die Änderung
sofort; die Presets der Clips laufen dabei weiter.

### Einstellungen

*Einstellungen → Panels:*

| Einstellung | Wahl | Wirkung |
|---|---|---|
| **Komposition öffnen** | *Spielt sofort* (Standard) | Öffnen spielt sofort ab |
| | *Wartet am Anfang* | Öffnen schaltet den Composer ein und wartet am Anfang auf Abspielen |
| **Ende einer Komposition** | *Am Ende stehen bleiben* (Standard) | Am Ende bleibt die Marke stehen, das Bild ist schwarz, der Composer bleibt an. Abspielen beginnt von vorn |
| | *Zum Anfang zurück* | Am Ende springt die Marke an den Anfang und wartet, wie nach Stopp |
| | *Composer ausschalten* | Am Ende kommt die Effektkette zurück; die Komposition bleibt im Panel |
| **Composer aus** | *Player spielt weiter, wenn der Composer den Ton zurückgibt* (Standard: an) | Spielte der Player, als eine Komposition mit Audio-Kanal übernahm, spielt er von selbst weiter, sobald der Composer den Ton wieder abgibt. Aus: er bleibt angehalten |
| **Composer an** | *Komposition läuft weiter, wenn der Composer wieder eingeschaltet wird* (Standard: an) | Lief die Komposition, als der Composer ausgeschaltet wurde, läuft sie beim Einschalten weiter. Aus: sie wartet an der gemerkten Stelle auf Abspielen. Eine neu geladene Komposition folgt *Komposition öffnen* |
| **Länge neuer Clips** | 1 bis 600 s (Standard: 20 s) | So lang wird ein Preset, das du in eine Komposition ziehst. In einer Lücke reicht es weiter höchstens bis zum nächsten Clip; Songs behalten ihre eigene Länge |
| **Mit Abspielposition rollen** | *Stetig* (Standard) | Hineingezoomt bleibt die Abspielmarke in der Mitte der Zeitachse, die Clips ziehen unter ihr durch |
| | *Seitenweise* | Der Ausschnitt steht, bis die Abspielmarke ihn verlässt, und blättert dann weiter |

*Ende einer Komposition* gilt nur, wenn **Loop** aus ist. *Mit
Abspielposition rollen* gilt nur, wenn der gleichnamige Schalter im Panel Composer an ist.

### Über den Neustart

War beim Beenden eine Komposition geladen, liegt sie nach dem nächsten Start
wieder im Panel. Was dann läuft, bestimmt die Taste **Nach Neustart fortsetzen**:

- **Aus (Standard):** der Composer ist aus, es läuft die Effektkette mit dem
  zuletzt benutzten Preset. Die Komposition wartet im Panel.
- **An:** alles kommt so zurück, wie es beim Beenden war — Composer an oder
  aus, dieselbe Stelle, laufend oder angehalten.

Festgehalten wird der Stand beim geordneten Beenden; nach einem Absturz gilt
der vom letzten Beenden davor. Nach *Komposition schließen* kommt nichts zurück.

### Eine Komposition von Hand schreiben

Eine `.lvcomp` ist eine Textdatei (JSON). Die kleinste sinnvolle Fassung:

```json
{
    "format": "lumiviz-composition",
    "version": 2,
    "channels": [
        {
            "kind": "visual",
            "name": "CH1",
            "enabled": true,
            "clips": [
                {
                    "file": "presets/erstes.lvfx",
                    "start": 0,
                    "end": 20000,
                    "blend": 0,
                    "fadeIn": {
                        "ms": 3000,
                        "shape": { "kind": "fade", "points": [
                            { "x": 0, "y": 0, "curve": 1 },
                            { "x": 1, "y": 1, "curve": 0 }
                        ] }
                    },
                    "fadeOut": {
                        "ms": 3000,
                        "shape": { "kind": "fade", "points": [
                            { "x": 0, "y": 0, "curve": 1 },
                            { "x": 1, "y": 1, "curve": 0 }
                        ] }
                    }
                }
            ]
        }
    ]
}
```

| Feld | Bedeutung |
|---|---|
| `channels` | Die Kanäle, **der unterste zuerst** — spätere liegen darüber |
| `file` | Die Preset-Datei, absolut oder **relativ zur `.lvcomp`** |
| `start`, `end` | In Millisekunden auf der Zeitachse. Clips eines Kanals überlappen nicht |
| `enabled` (am Clip) | Freiwillig: `false` = der Clip ist ausgeschaltet (*Clip eingeschaltet*). Ohne Angabe ist er an |
| `blend` | Mischart mit dem, was darunter liegt: 0 Normal · 1 Additiv · 2 Subtrahieren · 3 Maximum · 4 Minimum · 5 Multiplizieren · 6 Xor |
| `fadeIn`, `fadeOut` | Ein- und Ausblendung, beide freiwillig: `ms` ist die eingestellte Dauer, `shape` die Form. Ohne beide läuft der Clip von Anfang bis Ende auf seinem Grundpegel |
| `shape` | Eine Form ohne Zeit: `points` mit `x` (Anteil der Dauer, 0 … 1) und `y` (Pegel, 0 … 1). Eine Blende (`kind` `fade`) läuft von (0, 0) nach (1, 1); als `fadeOut` wird dieselbe Form rückwärts gelesen |
| `curve` | Form des Abschnitts **bis zum nächsten Punkt**: 0 linear · 1 S-Kurve · 2 Ease-In · 3 Ease-Out · 4 exponentiell · 5 halten (Sprung am nächsten Punkt) · 6 Bézier |
| `base` | Grundpegel des Clips, 0 … 1 (ohne Angabe 1): der Pegel zwischen den Teilen. Die Blenden laufen von null bis dorthin |
| `kind` (am Kanal) | `visual` — Presets als Clips — oder `audio` — Songs als Clips. Ein Clip im Audio-Kanal hat dieselben Felder für Zeit und Pegelkurve; statt `blend` trägt er `offset` |
| `gain` | Nur im Audio-Kanal, freiwillig: das Gain des Clips in dB, −24 … +24 (ohne Angabe 0) — zu hören ist die Datei mal Gain mal Pegelkurve |
| `offset`, `sourceLength` | Nur im Audio-Kanal: `offset` ist die Stelle im Song (Millisekunden), an der der Clip einsetzt; `sourceLength` die Länge des Songs (schreibt LumiViz selbst). Fehlt `end`, reicht der Clip bis zum Schluss des Songs |
| `shapes` | Stücke mitten im Clip, freiwillig: je `pos` (Mitte des Stücks als Anteil der Clip-Länge), `width` (Millisekunden), `flipped` und `shape` (`kind` `shape`). Die Form sagt, wie viel vom Grundpegel bleibt — 1 alles, 0 nichts (eine Delle); mit `flipped` tauschen oben und unten, das Stück hebt den Pegel vom Grundpegel bis auf voll (ein Buckel) |
| `levels` | **Alt (bis Version 1):** die Pegelkurve als Punkte mit `t` (Millisekunden ab Clip-Start) und `level`. Wird beim Laden übersetzt — eine einfache Ein- / Ausblendung in `fadeIn` / `fadeOut`, jede andere Kurve in ein Stück über den ganzen Clip; der Verlauf bleibt derselbe. Geschrieben wird das Feld nicht mehr |
| `bezier` | Nur bei `curve` 6: die zwei Anfasser als `[x1, y1, x2, y2]`, je 0 … 1 — x ist der Anteil der Zeit, y der Anteil des Wegs (wie `cubic-bezier` in CSS). Ohne Angabe eine weiche S-Kurve |
| `length` | Festes Ende in Millisekunden (optional). Ohne Angabe, mit 0 oder genau am Ende des letzten Clips folgt das Ende dem letzten Clip |
| `gridSeconds` | Das Raster beim Ziehen in Sekunden (ohne Angabe 1) |
| `color` (am Kanal) | Die Farbe der Clips des Kanals als `"#rrggbb"`, freiwillig. Ohne Angabe vergibt LumiViz beim Laden eine Farbe seiner Reihe (kühl für Bild, warm für Ton) |
| `loop` | Die Schleife, freiwillig: `overlap` (Millisekunden, um die der Anfang vor dem Ende beginnt — *Loop-Überlappung*), `songsTwice` (*Songs überlappen sich selbst*, ohne Angabe an) und `visualsTwice` (*Visuals überlappen sich selbst*, ohne Angabe aus) |
| `limiter` | Der Haken *Limiter*, freiwillig: steht nur als `false` in der Datei, wenn er aus ist; ohne Angabe an |
| `fade` | Die Blenden der Zeile MASTER, freiwillig: `in` und `out` in Millisekunden (*Einblenden*, *Ausblenden*), dazu wahlweise `inShape` und `outShape` mit einer Form wie bei `fadeIn` |
| `level` | Grundpegel und Stücke der Zeile MASTER, freiwillig: `base` (0 … 1, ohne Angabe 1) und `shapes` wie am Clip — nur dass ein Stück hier `at` trägt statt `pos`: seine Mitte als **feste Zeit** in Millisekunden. Wird die Komposition länger oder kürzer, bleibt es an dieser Zeit; ein Stück im Clip wandert dagegen anteilig mit |
| `visualMaster`, `audioMaster`, `karaokeMaster` | Die Kurven der Zeilen VISUAL, AUDIO und KARAOKE, jede freiwillig und mit denselben Feldern: `in`, `out`, `inShape`, `outShape`, `base`, `shapes` (mit `at`) |

Eine Lücke — eine Stelle, an der kein Clip liegt — ist schwarz.

Fertige Beispiele mit runden Zeiten liegen unter `asset\sichttest\` (die
Vorlagen der Sichttests, `composer_A_kurz.lvcomp` bis
`composer_J_einrasten.lvcomp`): kurz mit Bild und Ton, mit einem Stück in
der Zeile MASTER, mit zwölf Kanälen, mit Songwechsel, mit Schleife, mit
Songtext, im alten Format. Sie sind als Ausgangslage für Tests gedacht —
zum Ausprobieren eine Kopie nehmen.

---

## 16. Loop

Ein **Loop** ist ein kleines Arrangement in Takten — Drums und
Instrumente —, das im Kreis spielt. Er entsteht im Panel **Loop**, liegt als
Datei `.lvloop` vor und lässt sich als Clip in einen Audio-Kanal des Composers
legen (§15).

Ein Loop besteht aus **Kanälen**, darin **Clips**. Ein Clip spielt ein
**Muster** und wiederholt es; das Muster heißt seine **Basis**. Mehrere Clips
können dieselbe Basis spielen: wer die Basis ändert, ändert sie alle. Tempo
und Raster gelten für den ganzen Loop.

Zum Ausprobieren liegt im Projektordner ein Beispiel:
`asset\loop\drums_demo.lvloop`, dazu sechs Klänge (Kick, Snare, zwei Hi-Hats,
Clap, Tom) unter `asset\loop\kit`. Zwei weitere Beispiele mit Instrumenten:
`asset\loop\instrument_demo.lvloop` und `asset\loop\house_demo.lvloop`. Eine MIDI-Datei zum
Importieren: `asset\loop\midi\band_demo.mid`.

### Das Panel Loop

**Ansicht → Panels → Loop.**

| Element | Wirkung |
|---|---|
| Dateiname | Der geladene Loop; ein Stern heißt: es gibt Ungespeichertes. „unbenannt" = noch nie gespeichert |
| **Tags...** | Titel, Künstler, Album, Jahr, Genre, Nummer und Songtext des Loops — was das Panel Player zeigt, wenn der Loop als Clip im Composer läuft. Ohne Titel gilt der Dateiname |
| **Audio exportieren...** | Der ganze Loop als WAV-Datei, wie das Panel ihn spielt — siehe „Als WAV exportieren“ |
| **MIDI exportieren...** | NEU in 1.217.0. Die Noten des ganzen Loops als MIDI-Datei (`.mid`) — siehe „Als MIDI exportieren“ |
| **Neu** / **Laden...** / **Speichern** / **Speichern unter...** | Ein leerer Loop mit einem Kanal; eine Datei laden; speichern. **Laden...** nimmt auch MIDI-Dateien (`.mid`, NEU in 1.215.0) und macht daraus einen neuen Loop — siehe „MIDI-Dateien importieren“. Neu, Laden und das Beenden von LumiViz fragen nach, wenn Ungespeichertes verloren ginge (Speichern / Verwerfen / Abbrechen). Der zuletzt geladene Loop steht nach dem Neustart wieder da |
| **Abspielen** / **Stopp** | Spielt den Loop im Kreis — von vorn oder ab der grünen Marke im Lineal |
| **BPM** | Das Tempo des ganzen Loops, 20 bis 400. NEU in 1.207.0: trägt die Zeile **Tempo** Punkte, ist BPM das Tempo **bis zum ersten Punkt** — siehe „Das Tempo über die Zeit“ unten |
| Zeile **Tempo** | NEU in 1.207.0. Unter dem Lineal, über allen Kanälen, zwei Kanalzeilen hoch: der Verlauf des Tempos über den ganzen Loop — siehe unten |
| **Schläge je Takt**, **Schritte je Schlag**, **Swing** | NEU in 1.205.0 hier (bis 1.204.0 im Drum-Editor). Das Raster des **ganzen Loops**: Schläge je Takt, Schritte je Schlag (1 bis 16) und Swing — er verzögert jeden zweiten Schritt eines Schlags, bei 100 % um einen halben Schritt, an Drum-Schritten wie an Noten. Ein Muster kann mit seinem **Swing-Versatz** davon abweichen (Drum- und Instrument-Editor). Je ein Schritt für Ctrl+Z |
| Zeile daneben | Tempo, Zahl der Kanäle, Takte und Dauer eines Durchlaufs; beim Spielen rechts die Stelle als *Takt · Schritt* |
| **Mit Abspielposition rollen** | Standard an. Läuft eine Marke — **Abspielen**, **Muster abspielen** oder der Composer —, folgen ihr die Achse und die Editoren, wenn sie hineingezoomt oder länger als das Fenster sind; stetig oder seitenweise wie für den Composer eingestellt (Einstellungen). Während du an einem Rollbalken ziehst, rollt nichts. Spielt der Composer denselben Loop mehrfach zugleich, steht die Marke beim lautesten Clip, die übrigen sind blasser zu sehen. Liegt ein Muster im Loop zugleich in mehreren Kanälen, zeigt sein Editor jede Stelle — voll die des zuletzt begonnenen Clips |
| **Einpassen** | Zeigt den ganzen Loop, die Zeilen in normaler Höhe (auch Ctrl+0) |
| Achse | Lineal mit Taktnummern, je Kanal eine Zeile, die Clips als Blöcke; unten die Zeile *Neuer Kanal* |
| Klick oder Ziehen im **Lineal** | Spielt der Loop, springt er an die Stelle (auf den Schritt genau). Sonst setzt es die **grüne Marke**: dort beginnt **Abspielen**. Ein Klick ganz links nimmt sie wieder an den Anfang; ein anderer Loop beginnt wieder vorn |
| Clip-Zeile | Zum angeklickten Clip: Basis, Takte, Wiederholungen und wie viele Clips die Basis spielen |
| Kanal am **Namen** ziehen | Legt den Kanal an einen anderen Platz — ein Strich zeigt, wo er landet; Esc bricht ab. Oder Rechtsklick auf den Namen → **Kanal nach oben** / **Kanal nach unten**. Clips und Auswahl gehen mit, der Klang bleibt; ein Schritt für Rückgängig |
| **Fader** rechts im Kanalkopf | Die Lautstärke des Kanals in dB, von −∞ bis +24 dB, für alle Clips darin — zum Mischen. Senkrecht **ziehen** oder das **Mausrad** stellt ihn in Schritten von 0,5 dB, mit **Shift** von 0,1 dB; **Doppelklick** öffnet ein Feld zum Tippen (auch „-6,5“ oder „-inf“); **Ctrl+Klick** setzt 0 dB. Bei 0 dB steht der Wert matt da, sonst gerahmt; über dem Feld nennt die Zeile unter der Achse die Gesten. Er wirkt nach den Effekten der Clips, wie an einem Mischpult; jeder Zug ist ein Schritt für Rückgängig. Neben den Instrumenten liegen die Drums eines frischen Kits rund 8 dB leiser — hier gleicht man es aus |
| Haken **Limiter** | Hält die Summe aller Kanäle unter 0 dB, solange das Panel den Loop spielt: Spitzen darüber — etwa von einem Fader über 0 dB — werden weich gesenkt statt abgeschnitten, alles darunter bleibt, wie es ist. Aus: die Summe geht, wie sie ist. Gehört zum Loop, Vorgabe an. Im Composer gilt stattdessen sein eigener Limiter |

**Das Tempo über die Zeit: die Zeile Tempo.** NEU in 1.207.0. Ein Loop muss nicht in einem Tempo
spielen: *ritardando*, *accelerando*, eine Fermate oder ein neuer Abschnitt stehen in der Zeile
**Tempo** unter dem Lineal. Sie gilt für alle Kanäle zugleich — alles bleibt im Takt. Ohne Punkte
spielt der Loop im Tempo des Felds **BPM**, wie bisher.

| Element | Wirkung |
|---|---|
| Kopf der Zeile | „Tempo“, der Bereich, den die Zeile zeigt („52 – 152 BPM“), und „♩ = 120 aus BPM“. Der Bereich reicht vom kleinsten bis zum größten Tempo, mit Rand, mindestens 20 BPM um das Feld BPM; zieht man darüber hinaus, wächst er mit |
| Gestrichelte Linie | Bis zum ersten Punkt gilt das Feld BPM, beschriftet „120 (BPM)“ |
| Punkte, Linie | Violett. Zwischen zwei Punkten ändert sich das Tempo **allmählich** (eine Rampe) — gezeichnet als die Kurve, wie sie klingt. Nach dem letzten Punkt gilt sein Tempo bis zum Ende (gepunktet). An einem Punkt steht seine Zahl, wo sie sich ändert |
| Senkrechter Strich | Ein **Sprung**: zwei Punkte an derselben Stelle — das Tempo wechselt dort sofort (ein neuer Abschnitt, *a tempo*). Eine **Fermate** ist ein Sprung auf ein langsameres Tempo und ein Sprung zurück |
| Klick in die Zeile | Setzt einen Punkt auf die Linie, an den nächsten Schritt (mit **Alt** frei zwischen den Schritten); weitergezogen bringt ihn auf die Höhe der Maus. Ganze BPM |
| Einen Punkt ziehen | Stelle und Tempo, zwischen seinen Nachbarn |
| **Shift+Klick** auf einen Punkt | Macht ihn zum Sprung; der zweite Griff hängt gleich an der Maus |
| Griff eines Sprungs ziehen | Nur senkrecht: das Tempo dieser Seite des Sprungs |
| Strich eines Sprungs ziehen | Waagrecht: beide Punkte zusammen |
| **Doppelklick** auf einen Punkt | Ein Feld für das Tempo, auf eine Nachkommastelle |
| **Rechtsklick** auf einen Punkt | **Punkt löschen**; **Rampenform** — wie die Rampe nach diesem Punkt verläuft: „1 — gleichmäßig über die Schritte“, „2 — gleichmäßig in der Zeit“, „3 — wie Spieler es tun (Standard)“ (wie Spieler bremsen: zuerst wenig, gegen Ende mehr — nach Friberg & Sundberg 1999). Gesperrt, wo keine Rampe beginnt |
| **Rechtsklick** in die freie Zeile | **Tempo leeren** — alle Punkte weg |
| **Esc** | Bricht einen Zug ab |

Der Zeiger zeigt, was geht (offene Hand über einem Punkt, Doppelpfeil über dem Strich eines Sprungs,
Kreuz in der freien Zeile), die Hinweiszeile des Panels sagt es in Worten. Jede Änderung ist ein
Schritt für Rückgängig. Mit dem Tempo laufen alle mit: jede Note, jede Wiederholung eines Clips spielt das
Tempo an ihrer Stelle; das **Echo** eines Clips ist ein Notenwert und gleitet mit (die Zeit in ms im
Fenster Clip-Effekte und *Note wiederholen* rechnen noch mit dem Feld BPM); ein **Wave-Clip** mit
**Tempo folgen** dehnt sich laufend mit (ohne Tempo folgen spielt er, wie aufgenommen). Die Zeile
daneben nennt die Dauer eines Durchlaufs **mit** dem Tempoverlauf. Im **Composer** spielt ein
Loop-Clip seinen Tempoverlauf bei jedem Durchlauf von vorn, seine Länge ist diese Dauer. Ein
**eingefrorener** Clip friert nur neu ein, wenn sich das Tempo **in seinen Takten** ändert (oder im
Nachklang seines Echos).

Die mitgelieferten **ganzen Stücke** (`asset\loop\modelled_instruments\full`) tragen ihren
Tempoverlauf: die Chopin-Stücke an Aufnahmen gemessen (Cortot, Godowsky, Moiseiwitsch, Backhaus), die
übrigen nach einer Tafel aus diesen Messungen, die Rags je Strain an Joplins Notenrolle.

**Die Lautstärke des Loops.** Jeder Loop hat eine Lautstärke — in der Datei `volume`, ein neuer
Loop 0,5 (= −6 dB). Sie ist Luft nach oben, damit sich die Kanäle addieren können, ohne gleich
über 0 dB zu gehen. Sie wirkt nach den Effekten der Clips und nach den Fadern, vor dem Limiter —
wie ein Summenregler; die Zerrung eines Clips ändert sie nicht. Im Panel ist sie nicht
einstellbar: Kanäle gleicht man mit den **Fadern** aus, einen ganzen Loop im Composer mit dem
Gain seines Clips. Die mitgelieferten Beispiele tragen zum Teil andere Werte (`effects_demo` etwa
0,3) — deshalb klingen nicht alle gleich laut.

**Wer den Ton hat.** Es spielt immer nur einer: der Composer, das Panel Loop
oder der Player — in dieser Rangfolge. **Abspielen** im Panel Loop hält den Player
an; bei **Stopp** spielt er weiter, wenn er vorher spielte. Solange **Abspielen**
den ganzen Loop spielt, ist er der **laufende Song**: das Panel Player zeigt
„Loop - <Titel>“, Text-Vorlagen, Karaoke und Tag View lesen seine **Tags**
(ohne Titel den Dateinamen). **Muster abspielen** zählt nicht, und ein noch nie
gespeicherter Loop auch nicht. Nach **Stopp** gilt wieder der Titel des Players. Lautstärke und Mute
des Players gelten auch für den Loop, und die Visuals reagieren auf ihn.
Hat der **Composer** den Ton, ist Abspielen im Panel Loop grau.

**Die Marke läuft mit.** Spielt das Panel den ganzen Loop, zeigen Drum- und
Instrument-Editor die Marke in ihrem Muster, solange die Stelle in einem Clip
dieses Musters liegt (sonst keine). Dasselbe gilt, wenn der **Composer** den
Loop spielt, den das Panel offen hat: die rote Marke läuft dann durch die
Achse des Panels, rechts steht *Takt · Schritt*, und die Editoren zeigen die
Stelle in ihrem Muster. Spielt der Composer denselben Loop in mehreren Clips
zugleich, folgt die Marke dem gerade lautesten (nach seiner Pegelkurve).

**Die Töne werden vorbereitet.** Jeder Ton eines Instruments wird einmal
gerechnet, jedes Sample einmal gelesen — auf allen Kernen des Rechners außer
einem, im Hintergrund. Was fertig ist, behält LumiViz im Arbeitsspeicher, bis
zur Grenze **Speicher für Loop-Töne** (Einstellungen → Panels, Vorgabe 1 GB); nach einem
Neustart wird neu gerechnet. Das Panel Loop, die Editoren und der Composer
teilen diese Töne:

- Beim **Öffnen** eines Loops und einer Komposition mit Loop-Clips beginnt das
  Rechnen sofort, ohne Anzeige.
- Drückst du **Abspielen**, bevor alles da ist, wird der Knopf gleich zu **Stopp**;
  an der Stelle von *Takt · Schritt* steht in der Akzentfarbe „Töne werden vorbereitet…
  12 / 40“. Der Loop beginnt, sobald der letzte Ton fertig ist — vorn oder an
  der grünen Marke. **Stopp** bricht ab.
- Änderst du etwas, während der Loop spielt, klingt er mit den bisherigen
  Tönen weiter; hinter *Takt · Schritt* steht „· Töne werden aktualisiert 3 / 5“, bis er
  umschaltet. Gerechnet werden nur die Töne, die es noch nicht gab.
- In Drum- und Instrument-Editor sagt es die graue Zeile oben: „Töne werden
  vorbereitet… 12 / 40“ vor **Muster abspielen**, „Töne werden aktualisiert 3 / 5“ nach einer
  Änderung, „Ton wird vorbereitet…“, wenn eine angeklickte Taste oder Note noch
  gerechnet wird — sie klingt, sobald sie da ist.
- Im Composer steht dasselbe im Feld der Zeit (§15).

Ein Klavierton mit langem Ausklang belegt einige MB. Wird es eng, gehen die
Töne, die am längsten nicht gebraucht wurden; ein Loop, der sie gerade spielt,
behält sie.

### Clips und Kanäle

Die Achse wird bedient wie die Zeitachse des Composers — nur in Takten.

| Geste | Wirkung |
|---|---|
| Rechtsklick auf eine freie Stelle im Kanal → **Neuer Drumkit-Clip** | Ein leerer Clip über 4 Takte mit einer neuen Basis „Pattern N". Grau, wenn dort keine 4 Takte frei sind |
| → **Neuer Instrument-Clip** | Dasselbe für ein Instrument: ein leerer Clip über 4 Takte, zunächst mit dem Klavier |
| → **Neuer Wave-Clip...** / **Wave-Clip aufnehmen...** | NEU in 1.206.0. Ein Clip, der eine Tondatei spielt — aus einer Datei oder gleich aufgenommen; siehe „Tondateien im Loop: Wave-Clips“ |
| Clip anklicken | Er ist markiert (Rand in der Markierfarbe); die Clip-Zeile nennt ihn |
| **Ctrl+Klick** auf einen Clip | Nimmt ihn zu den markierten dazu — oder wieder heraus |
| Auf freier Fläche einen **Rahmen** ziehen | Markiert jeden Clip, den der Rahmen berührt; mit Ctrl kommen sie zu den schon markierten dazu. **Ctrl+A** (oder Rechtsklick auf eine freie Stelle → **Alle Clips auswählen**) markiert alle |
| Clip ziehen | Verschieben in ganzen Takten — auch in einen anderen Kanal. Liegt dort schon ein Clip, rückt der gezogene an dessen Kante |
| Einen von mehreren markierten ziehen | Alle markierten rücken zusammen, um dieselben Takte und Kanäle. Ist für einen von ihnen kein Platz, bleibt die Gruppe an der letzten Stelle stehen, an der Platz war |
| Kante eines Clips ziehen | Länger und kürzer in **ganzen Mustern**; der Name zählt mit („Grund × 3"), ein gestrichelter Strich steht an jeder Wiederholung. Links gezogen bleibt das Ende stehen. Eine Kante gehört immer einem Clip — danach ist nur er markiert |
| Rechtsklick auf einen Clip → **Duplizieren** (auch Ctrl+D) | Eine **verbundene** Kopie dahinter: sie spielt dieselbe Basis. Bei mehreren markierten („n Clips duplizieren") die ganze Gruppe, an die erste Stelle dahinter, an der alle Kopien Platz haben; markiert sind danach die Kopien |
| → **Effekte...** | Öffnet das Fenster **Clip-Effekte** für die markierten Clips — siehe „Effekte am Clip" |
| → **Audio exportieren...** | Den Clip als WAV-Datei, mit Nachklang — siehe „Als WAV exportieren“ |
| → **Clip einfrieren** / **Clip auftauen** | Den Clip einmal fertig rechnen und ab dann als Wellenform spielen — oder wieder live. Bei mehreren markierten „3 Clips einfrieren“ — siehe „Clips einfrieren: Freeze“ |
| → **Muster exportieren...** / **Clip exportieren...** | NEU in 1.204.0. Die Basis allein (`.lvpattern`) oder den Clip mit Wiederholungen, Effekten und Kurve (`.lvclip`) als Datei, um sie in einem anderen Loop wieder einzusetzen — siehe „Muster, Clips und Spuren als Dateien“. Bei mehreren markierten grau |
| → **Basis umbenennen...** | Benennt die Basis um — für alle Clips, die sie spielen |
| → **Löschen** (auch Entf) | Entfernt den Clip, bei mehreren alle markierten. Spielt danach kein Clip mehr eine Basis, geht sie mit |
| → **Basis bearbeiten** (auch Doppelklick) | Öffnet den Editor für die Basis: den Drum-Editor oder, bei einem Instrument-Clip, den Instrument-Editor, bei einem Wave-Clip (NEU in 1.206.0) den Wave editor |
| → **Bounce in Wave-Clip** / **Bounce wiederholen** / **Zurück zur Quelle** | NEU in 1.206.0. Einen Drum- oder Instrument-Clip in eine Tondatei rechnen und durch einen Wave-Clip ersetzen — und zurück; siehe „Bounce“ unter „Tondateien im Loop“ |
| → **Neue Basis anlegen und bearbeiten** | Löst den Clip von seinen Kopien: er bekommt eine eigene Basis „<Name> 2" und der Editor öffnet sich dafür |
| **Expression am Clip** | NEU in 1.197.0. Ein Verlauf der Stärke über den ganzen Clip mit allen Wiederholungen — etwa ein Crescendo über acht Takte —, malgenommen mit der Spur Expression des Musters. Ein Clip mit Kurve zeigt sie als blasse Linie über sich; ohne Kurve zeichnet er nichts (volle Stärke). Ist die Kurve über die ganze Länge 0, steht **„· stumm“** hinter dem Namen (NEU in 1.208.0) — der Clip ist nicht zu hören |
| Taste **E**, der Knopf **Expression** links oben im Kopf oder Rechtsklick auf einen Clip → **Expression bearbeiten (E)** | NEU in 1.208.0. Schaltet die **Überlagerung Expression** ein: die Clips werden grau, jede Kurve kräftig mit ihren Punkten, ein Clip ohne Kurve zeigt die gestrichelte Linie „Expression 1“. Clips lassen sich darin weder verschieben noch in der Länge ändern noch markieren. Wieder **E**, der Knopf oder **Esc** führt zurück zu den Clips. Bearbeitet wird die Kurve nur hier — ohne die Überlagerung verschiebt ein Zug am Clip immer den Clip |
| In der Überlagerung: Klick in einen Clip | Setzt einen Punkt mit dem Wert unter der Maus und zieht ihn weiter, in Sechzehnteln eines Takts; mit **Alt** frei |
| In der Überlagerung: einen Punkt ziehen, Doppelklick auf einen Punkt | Verschieben zwischen den Nachbarn; löschen (der Doppelklick öffnet hier nie den Editor). Die Zeile unter der Achse nennt den Wert in dB |
| In der Überlagerung: Rechtsklick auf einen Clip | **Punkt löschen** (auf einem Punkt), **Expression leeren**, **Zurück zu den Clips (E)** |
| Rechtsklick auf einen Clip → **Expression leeren** | Nimmt die Kurve des Clips weg, auch ohne Überlagerung; grau, wenn er keine hat |
| Kurve und Länge | Die Punkte stehen in Takten ab dem Anfang des Clips: wird er länger, bleibt die Kurve, wo sie ist, und dahinter gilt der letzte Wert; wird er kürzer, bleiben die Punkte dahinter erhalten (blass, nicht zu hören) und kommen zurück, wenn er wieder länger wird. Wer den Clip verschiebt, nimmt die Kurve mit |
| Rechtsklick auf eine freie Stelle → **Kanal hinzufügen** | Ein neuer Kanal „Channel N" |
| Rechtsklick auf eine freie Stelle im Kanal → **Muster importieren...** / **Clip importieren...** | NEU in 1.204.0. Setzt eine `.lvpattern` (als Clip mit einer Wiederholung) oder eine `.lvclip` ab diesem Takt ein; ist bis zum nächsten Clip kein Platz, in einem neuen Kanal |
| Rechtsklick auf eine freie Stelle → **Spur importieren...** | NEU in 1.204.0. Setzt eine `.lvtrack` als neuen Kanal ein, die Clips an ihren Takten |
| Rechtsklick auf einen Kanalnamen | **Kanal umbenennen...**, **Kanal ausschalten** / **einschalten**, **Kanal löschen**, NEU in 1.204.0 **Spur exportieren...** (der Kanal mit allen Clips und ihren Basen als `.lvtrack`) |
| Esc beim Ziehen | Bricht den Zug ab |

Clips einer Basis tragen **dieselbe Farbe** — so sind verbundene Kopien zu
erkennen. Ein Kanal, der aus ist, steht mit „(aus)" da, seine Clips sind
grau; die Länge des Loops bleibt. Ein **Durchlauf** endet am Ende des letzten
Clips.

**Zoomen und Rollen** wie im Composer (§15): Ctrl+Mausrad zoomt die Zeit um
den Mauszeiger, Alt+Mausrad die Höhe der Zeilen, Shift+Mausrad rollt zur
Seite, die mittlere Maustaste verschiebt den Ausschnitt, **Einpassen** setzt zurück.
Beim Spielen blättert ein vergrößerter Ausschnitt mit der Abspielmarke weiter.

Jede Änderung lässt sich mit **Ctrl+Z** zurücknehmen und ist beim Spielen
sofort zu hören.

Sind mehrere Clips markiert, nennt die Clip-Zeile ihre Zahl und wie viele
davon Effekte haben. **Basis bearbeiten**, **Neue Basis anlegen und bearbeiten** und **Basis
umbenennen...** sind dann grau: eine Basis gehört zu einem Clip. Ein Klick auf einen
der markierten lässt nur ihn markiert.

### Effekte am Clip

Jeder Clip kann eigene Effekte tragen — **Filter**, **Verzerrung**, **Echo**,
**Hall** und (NEU in 1.206.0) **Sidechain**, jeden beliebig oft und in freier
Reihenfolge, höchstens acht —, gleich ob er ein Drumkit, ein Instrument oder
eine Tondatei spielt. Sie
gehören zum Clip, nicht zur Basis: zwei Clips derselben Basis können
verschieden klingen, etwa nur der letzte vor einem Wechsel mit Hall. Ein Clip
mit einem eingeschalteten Effekt trägt rechts die Marke **fx**. Jeder Clip hat
dazu einen **Schalter für alle seine Effekte** (Haken **Effekte an** im Fenster
Clip-Effekte, Knopf **FX** in den Editoren): aus, klingt der Clip trocken, die
Effekte bleiben mit ihren Werten stehen, und die Marke **fx** ist matt mit
gepunktetem Rand.

Einen oder mehrere Clips markieren, Rechtsklick → **Effekte...**: das Fenster
**Clip-Effekte** öffnet sich. Es bleibt offen und zeigt immer die Clips, die
gerade markiert sind.

| Element | Wirkung |
|---|---|
| Kopf | Wie viele Clips, welche (Basis und Takt), rechts **Spitze** — die Spitze der Summe beim Spielen, mit Effekten; über 1 steht sie rot |
| **Effekte an** | Der Schalter aller Effekte der markierten Clips. Aus: sie klingen trocken, die Reihe bleibt. Halb, wenn die Clips verschieden stehen — ein Klick schaltet alle an |
| **Signalweg** | Die Zeile zeigt den Weg des Tons durch den Clip, von links nach rechts: **Clip** (wie sein Muster ihn spielt), dann die Bausteine, der Knopf **+ Hinzufügen**, zuletzt **Ausgang** (mit der Spitze). Jeder Baustein trägt seinen wichtigsten Wert („1/8 punktiert · 35 %“). **Ein Klick auf einen Baustein** zeigt darunter seinen Haken und seine Regler. Die Reihenfolge ist zu hören: eine Verzerrung hinter dem Echo verzerrt auch jede Wiederholung und hebt die leisen an, davor nur den Schlag |
| **+ Hinzufügen** | Holt **Filter**, **Verzerrung**, **Echo**, **Hall** oder **Sidechain** hinter den gewählten Baustein, eingeschaltet. Bei acht steht „8 von 8“ |
| **← Schieben**, **Schieben →**, **Entfernen** | Den gewählten Baustein einen Platz schieben oder entfernen. Dasselbe mit der Maus: einen Baustein in der Zeile **ziehen** |
| Der Haken am Namen des Bausteins | An: der Baustein wirkt. Aus: er bleibt mit seinen Werten in der Zeile stehen (grau geschrieben) und wird übersprungen. Zeigt er „teils an", schaltet ein Klick alle an |
| **Filter** — **Typ**, **Grenzfrequenz**, **Resonanz** | **Tiefpass** lässt durch, was unter der Grenzfrequenz liegt, **Hochpass**, was darüber liegt, **Bandpass**, was darum herum liegt. **Grenzfrequenz** steht in Hertz (40 Hz bis 18 kHz) und gilt für den ganzen Clip, gleich welche Noten er spielt — anders als der Filter im Instrument, der mit jeder Note mitgeht. **Resonanz** betont die Stelle an der Grenze |
| **Verzerrung** — **Drive**, **Klangfarbe**, **Anteil** | Verzerrt den Clip als Ganzes: Stärke, Klangfarbe (dunkel bis hell), Anteil. Ein Akkord wird dabei rauer als mit **Drive** im Instrument, das je Ton verzerrt |
| **Echo** — **Zeit**, **Feedback**, **Dämpfung**, **Anteil** | Wiederholungen im Takt: **Zeit** ist ein Notenwert (1/16 bis 1/2) und folgt dem BPM des Loops, daneben stehen die Millisekunden. **Feedback** bestimmt, wie viele Wiederholungen nachkommen (bis 90 %), **Dämpfung** macht jede dunkler |
| **Hall** — **Größe**, **Decay**, **Dämpfung**, **Anteil** | Ein Raum: seine Größe, wie lange er nachklingt (0,2 bis 8 Sekunden), wie schnell die Höhen im Nachklang verschwinden |
| **Sidechain** — **Kanal**, **Tiefe**, **Attack**, **Release** | NEU in 1.206.0. Der Clip wird **leiser, solange ein anderer Kanal laut ist** — etwa ein Pad, das bei jedem Schlag der Bassdrum zurückweicht („Pumpen“). **Kanal** wählt den Kanal (**Keine** = keiner; der eigene steht nicht in der Liste). Gehört wird der Kanal **hinter den Effekten seiner Clips, vor seinem Fader und Schalter**: ein Kanal, der aus ist, steuert weiter — so kann eine stumme Spur nur den Takt vorgeben. **Tiefe** (0 bis 48 dB) ist, um wie viel der Clip bei vollem Pegel des Kanals sinkt; **Attack** (0,1 bis 100 ms), wie schnell er sinkt, **Release** (10 bis 2000 ms), wie schnell er zurückkommt. Der Kasten zeigt Kanal und Tiefe („Kick · -12 dB“). Nennen zwei Kanäle einander (oder ein Kanal sich selbst), wirkt keiner, und unter **Kanal** steht „Kein Signal: jener Kanal wird selbst von diesem gesteuert (ein Kreis).“; fehlt der Kanal, „Dieser Kanal ist nicht mehr im Loop — kein Signal.“ Umbenennen oder Verschieben des Kanals ändert nichts |
| **Anteil** | Der Anteil des bearbeiteten Tons. Bei 0 % klingt der Clip unverändert, bei 100 % ist bei Echo und Hall nur noch der Effekt zu hören |
| **gemischt** an einem Regler oder in einem Kasten | Die markierten Clips haben dort verschiedene Werte. Wer den Regler bewegt, setzt den Wert für alle |
| **≠** in einem bernsteinfarben getönten Kasten | Die markierten Clips sind in diesem Baustein nicht gleich — in irgendeinem Wert, auch einem, den der Kasten nicht zeigt (beim Echo etwa Feedback oder Dämpfung). Der Kasten ist dann bernsteinfarben getönt, und vor seinem Wert steht „≠“ — auch am gewählten Kasten, dessen Rand blau bleibt. Der Tooltip nennt die Regler: „Verschieden zwischen den Clips: Dämpfung“ |
| **Angezeigt** und der Hinweis darunter | Erscheinen, wenn die markierten Clips **verschiedene Reihen** haben (andere Bausteine oder eine andere Reihenfolge). Die Zeile zeigt dann die Reihe eines Clips — unter **Angezeigt** wählst du, welchen. Regler, + Hinzufügen, Schieben und Entfernen gelten für alle markierten Clips mit **derselben** Reihe; der Hinweis nennt, wie viele das sind („2 von 3 Clips haben diesen Weg“) und welche von hier aus nicht geändert werden |
| **Diesen Weg für alle verwenden** | Setzt die gezeigte Reihe mit ihren Werten auf alle markierten Clips — deren eigene Effekte werden ersetzt. Danach lassen sie sich wieder gemeinsam stellen |
| **Kopieren** / **Einfügen** | Merkt die Reihe des gezeigten Clips und setzt sie auf alle markierten — so überträgst du eine Einstellung auf andere Clips |
| **Zurücksetzen** | Entfernt alle Effekte der markierten Clips |

Ein Clip aus einem älteren Loop zeigt, was er hatte, in der Reihenfolge von
früher: Verzerrung, Echo, Hall. Zwei alte Clips mit verschiedenen Effekten
(einer nur mit Echo, einer nur mit Hall) haben verschiedene Reihen. Echo und
Hall klingen über das Ende des Clips hinaus aus. Ein Schieber wirkt beim
Loslassen; die Änderung ist beim Spielen sofort zu hören und lässt sich mit
**Ctrl+Z** zurücknehmen. **Duplizieren** nimmt die Effekte mit; danach sind die
beiden Clips in den Effekten unabhängig, im Muster weiter verbunden.

Gut zu wissen:

- **Muster abspielen** in den Editoren spielt das Muster **ohne** die Effekte —
  eine Basis kann mehrere Clips mit verschiedenen Effekten haben.
- Ein Effekt trifft den ganzen Clip. Soll im Schlagzeug nur die Snare Hall
  bekommen, leg sie in ein eigenes Muster in einem zweiten Kanal.
- Springst du im Composer weit in einen Loop-Clip hinein, beginnt der
  Nachklang dort neu: was vor der Stelle gespielt hätte, klingt nicht nach.
- Änderst du **Zeit**, **Größe** oder das BPM, während ein Clip nachklingt,
  bricht der Nachklang dieses Effekts ab.
- Ein Loop wird in einem neueren Dateiformat gespeichert, als ein älteres
  LumiViz es kennt. Ein LumiViz vor Session 118 liest ihn, spielt seine Clips
  aber ohne Effekte und meldet „Die Datei stammt von einer neueren Version“.
- **Sidechain** (NEU in 1.206.0): ein LumiViz vor Session 171 lässt den
  Baustein weg und meldet „Unknown effect 'sidechain'“. **Muster abspielen** und
  **Freeze**: das Muster allein spielt ohne Steuersignal; Freeze rechnet den
  genannten Kanal mit — ändert sich dort etwas, gilt der eingefrorene Clip als
  verändert, wie nach einer Änderung am Clip selbst. Wird ein Clip oder Kanal mit **Clip importieren...** oder **Spur
  importieren...** in einen anderen Loop gesetzt, verliert ein Sidechain, der einen
  Kanal außerhalb der Datei nennt, seinen Kanal — die Meldung sagt es.

Das Beispiel `asset\loop\effects_demo.lvloop` zeigt Verzerrung, Echo und Hall.

### Der Drum-Editor

**Basis bearbeiten** oder ein Doppelklick auf einen Clip öffnet ein eigenes Fenster
mit dem Schritt-Raster der Basis. Es gibt ein solches Fenster; eine andere
Basis wechselt in ihm. (Für Instrument-Clips gibt es ein zweites Fenster,
siehe unten.)

| Element | Wirkung |
|---|---|
| **Basis** | Die Basis und wie viele Clips sie spielen |
| **Kit** | Das Kit des Musters — siehe „Kits" unten |
| **Takte** | Länge des Musters, 1 bis 64 Takte (ein neues Muster hat 4). Kürzer schneidet hinten ab. Die Clips der Basis werden mit ihr länger; ein Clip dahinter rückt nach hinten |
| **Beim Verlängern wiederholen** | Ein Haken, den LumiViz sich merkt (zuerst an; derselbe im Instrument-Editor). An: wird **Takte** größer, wiederholen die neuen Takte die bisherigen — aus einem Takt werden vier gleiche, aus drei auf vier die Takte 1, 2, 3, 1. Aus: die neuen Takte sind leer. So lässt sich ein Takt komponieren und danach auffüllen |
| **Muster abspielen** / **Stopp** | Spielt nur dieses Muster im Kreis; eine Marke läuft durch das Raster. Mit den Effekten eines Clips dieser Basis — siehe **FX** |
| **FX** | Die Effekte beim Abspielen an oder aus. Sie gehören dem **Bezugsclip**: dem im Panel Loop markierten Clip, wenn er diese Basis spielt, sonst ihrem ersten Clip (der Tooltip nennt ihn, etwa „Drums, bar 5"). Es ist derselbe Schalter wie im Loop: aus, klingt dieser Clip auch im ganzen Loop trocken. Grau, wenn der Clip keine Effekte hat. Ein Schritt für Ctrl+Z |
| **Spitze** | Der größte Ausschlag der Summe, solange etwas spielt. Über 1 steht er **rot**: dann übersteuert der Loop — eine Spur oder den Loop leiser stellen |
| **Raster des Loops** | NEU in 1.205.0. Grau: das Raster des **ganzen Loops** — Schläge je Takt, Schritte je Schlag, Swing. Eingestellt wird es im Kopf des Panels Loop neben **BPM** (bis 1.204.0 stand es hier) |
| **Swing-Versatz** | NEU in 1.205.0. So viel swingt **dieses Muster** mehr (+) oder weniger (−) als der Loop, in Prozentpunkten; 0 = wie der Loop. Dahinter **spielt**: mit welchem Swing das Muster spielt (Swing des Loops und Versatz, 0 bis 100 %). Ein Solist swingt oft etwas weniger als das Schlagzeug. Ein Schritt für Ctrl+Z |
| **M** | Die Spur ist stumm |
| **Rolle** | Die Rolle der Spur im Kit (kick, snare, hat …) — siehe „Kits" unten |
| **Klang** | Was die Spur spielt — siehe „Der Klang einer Spur" unten |
| **…** | Nur an einer Spur, die ein Instrument spielt: Note, Länge, Abspielen, Durchsuchen..., Instrument bearbeiten... |
| Zwei Schieber | Lautstärke und Panorama der Spur |
| Schritte | Ein Klick schaltet einen Schritt an oder aus. Mit gedrückter Taste weitergezogen bekommen die überfahrenen Schritte denselben Zustand. Jeder zweite Schlag ist heller unterlegt |
| **Lautstärke des Schritts** | Die Lautstärke je Schritt der angeklickten Spur: an einem Balken ziehen. Ganz unten ist der Schritt aus |
| **Spur hinzufügen** | Eine neue Spur „Track N" |
| Rechtsklick auf eine Spur | **Klang bearbeiten...** (siehe unten), **Spur umbenennen...**, **Spur nach oben** / **Spur nach unten**, **Spur entfernen** |
| Spur am **Namen** ziehen | Legt die Spur an einen anderen Platz — ein Strich zeigt, wo sie landet; Esc bricht ab. Schritte, Klang und Regler gehen mit; ein Schritt für Rückgängig |

Wird das Raster gröber gestellt (weniger Schritte je Schlag) oder ein Takt
kürzer (weniger Schläge), gehen die Schritte verloren, für die es keine
Stelle mehr gibt — Ctrl+Z holt sie zurück.

**Der Klang einer Spur.** Eine Spur spielt bei jedem Schlag einen Klang des
Kits, ein eigenes Sample, eine Tondatei — oder einen Ton eines Instruments.
Die Auswahl **Klang** bietet:

| Eintrag | Wirkung |
|---|---|
| unter **Kit** | Die Klänge des mitgelieferten Kits |
| unter **Samples** | Die mitgelieferten Samples: Stimmen, Beatbox, Drum-Maschinen, Schlagwerk (darunter `cowbell`, `cowbell_tip` und `clave`) und Instrumente mit Ton — Aufnahmen aus der OLPC-Sammlung unter CC BY 3.0, die Clave aus einer Aufnahme der Musikhochschule ESMUC unter CC0 —, dazu akustische Schlagzeug-Anschläge `drs_…` und `crocell_…` in Stereo aus zwei Kits für DrumGizmo unter CC BY 4.0. Ihre Urheber stehen in `asset\loop\samples\CREDITS.md` neben der Exe; wer die Schlagzeug-Klänge in einem Stück verwendet, nennt sie dort, wo auch andere Mitwirkende genannt werden. Wie das Kit lassen sie sich nicht überschreiben — bearbeitet (Fenster **Sample bearbeiten**) wird eine Kopie unter **Eigene Samples** |
| unter **Eigene Samples** | Deine eigenen Samples (kopierte Dateien und Aufnahmen). Die Überschrift fehlt, solange es keine gibt |
| unter **Datei** | Die Tondatei an freiem Ort, die die Spur gerade nennt |
| **Instrument...** | Öffnet das Fenster **Instrumente** für diese Spur. **Verwenden** dort setzt das Instrument in die Spur |
| **Sample-Datei...** | Fragt nach einer Tondatei — und danach, ob sie zu **Eigene Samples** kopiert wird oder bleibt, wo sie ist (dieselbe Frage wie im Instrument-Creator, mit **Nicht mehr fragen**) |
| **Sample aufnehmen...** | Öffnet das Fenster **Sample aufnehmen**; **Speichern unter...** speichert die Aufnahme unter einem neuen Namen und setzt sie als Klang der Spur |

Spielt die Spur ein Instrument, steht sein Name in der Auswahl, und daneben
erscheint der Knopf **…**. Er öffnet ein kleines Feld:

| Element | Wirkung |
|---|---|
| **Note** | Die Tonhöhe jedes Schlags, A0 bis C8 (GEÄNDERT in 1.188.0: vorher C1 bis C7). Vorbelegt nach der Art des Instruments: C2 bei Bass und Drums, sonst C4 |
| **Länge** | So lang wird jeder Schlag gehalten, in Millisekunden (1 bis 30000, vorbelegt 250); danach klingt er aus. Die Länge hängt nicht am Tempo |
| **Abspielen** | Spielt einen Schlag der Spur, mit ihrer Lautstärke und ihrem Panorama. Stumm, solange der Loop spielt |
| **Durchsuchen...** | Das Fenster Instrumente: ein anderes Instrument wählen. Note und Länge bleiben |
| **Instrument bearbeiten...** | Öffnet das Instrument im Instrument-Creator. Was dort gespeichert wird, spielt die Spur danach |

Ein Klick neben das Feld schließt es. Wer in **Klang** wieder einen Klang
wählt, nimmt der Spur ihr Instrument; Ctrl+Z holt es zurück.

**Zwanzig Drums** stehen im Fenster Instrumente unter **Schlagzeug**. Sechs sind
den Klängen des Kits nachgebaut: **Kick**, **Tom**, **Snare**, **Clap**,
**Hi-Hat geschlossen**, **Hi-Hat offen**. Dazu gerechnet **808-Kick**, **Tiefes Tom**,
**Hohes Tom**, **Shaker**, **Ride**, **Crash** und drei Besen für Jazz:
**Besen-Tupfen**, **Besen-Schlag** (der Akzent) und **Besen-Wischen** (der kreisende Besen,
ohne Anschlag). Aus mitgelieferten Samples geschichtet sind **Punch-Kick**,
**Fette Snare**, **Clap-Stapel**, **Hat Shake** und **Beatbox-Kick**. Keine davon
ist eine einzelne Aufnahme: jede besteht aus Schichten, die sich im
Instrument-Creator ansehen und ändern lassen (Speichern legt dann deine Kopie unter
Eigene Dateien ab). **Kick** und **Clap** zeigen dabei, was die Zeile Signalweg
kann: beim Kick steht Drive hinter der Hüllkurve, der Clap hat in jeder Schicht
zwei Filter hintereinander. Echte, aufgenommene Schlagzeuge spielen die Kits
Rock'n'Roll, Hardrock und Heavy Metal (siehe „Kits" unten). Drei Dinge zu den
sechs nachgebauten:

- Sie sind **für die Note C2 gebaut** — das ist die Note, die eine Drum-Spur
  vorbelegt. Eine andere **Note** verschiebt den ganzen Schlag: höher wird er
  heller und dünner, tiefer dumpfer.
- Sie sind **leiser als die Klänge des Kits** (etwa zwei Drittel). In einem
  Muster, das beides mischt, die Lautstärke der Spuren angleichen.
- Sie klingen nicht gleich wie das Kit: am nächsten sind Tom, Snare und die
  Hi-Hats, der Kick ist kürzer, der Clap etwas anders gefärbt.

**Klang bearbeiten...** (Rechtsklick auf eine Spur) macht aus dem, was die Spur
spielt, ein Instrument, das sich im Instrument-Creator bearbeiten lässt — mit
Hüllkurve, Filter, Drive und weiteren Schichten. Aus einem Klang des Kits,
einem eigenen Sample oder einer Tondatei wird ein neues Instrument der Art
**Schlagzeug** mit einer Schicht **Sample**, die die Aufnahme spielt, wie sie ist.
Der Loop ändert sich dabei noch nicht: erst **Speichern** im Creator legt das
Instrument unter **Eigene Dateien** ab, und die Spur spielt es von da an — **Note**
auf der Grundnote der Schicht, **Länge** so lang wie die Aufnahme. Das Kit
selbst bleibt, wie es ist. An einer Spur, die schon ein Instrument spielt,
öffnet Klang bearbeiten... dieses Instrument.

**Mehrere Schritte zugleich.** Ein Teil des Musters lässt sich markieren,
kopieren und an anderer Stelle einfügen — auch in einer anderen Basis: das
Kopierte bleibt gemerkt, wenn der Editor ein anderes Muster zeigt. Die Tasten
gelten, sobald einmal ins Raster geklickt wurde. Unter dem Raster steht, wie
viel markiert ist und was die Tasten tun.

| Geste | Wirkung |
|---|---|
| **Ctrl+Mausrad**, **Alt+Mausrad**, **Ctrl+Alt+Mausrad** | NEU in 1.190.0. Zoomt die Zeit, die Höhe der Spuren oder beides — wie die Zeitachse des Composers. **Einpassen** im Kopf zeigt wieder das ganze Muster in der Breite, die Spuren in normaler Höhe |
| **Shift+Ziehen** | Markiert einen Bereich, auch über mehrere Spuren. Der ganze Bereich zählt, auch seine leeren Schritte. Markierte Schritte tragen einen hellen Rand |
| **Ctrl+Klick** auf einen Schritt | Nimmt ihn dazu oder heraus. So lassen sich auch einzelne, verstreute Schritte markieren |
| **Ctrl+A**, **Esc** | Alle Schritte markieren; die Marken aufheben |
| Klick in die Zeile mit den Taktnummern | Setzt die **Abspielstelle** (grüne Flagge und Linie): dort beginnt **Muster abspielen**. Spielt das Muster gerade allein, springt es dorthin |
| **Shift**+Klick in die Zeile mit den Taktnummern | Setzt die **Einfügemarke** (gestrichelte Linie mit einem kleinen Dreieck). Dort fügt Ctrl+V ein |
| **Ctrl+C**, **Ctrl+X** | Kopieren; ausschneiden |
| **Ctrl+V** | Fügt an der Einfügemarke ein, in der Spur, in der die kopierte Auswahl begann — und **ersetzt** dort: wo die Kopie einen Schritt hat, steht danach einer, wo sie leer ist, ist es danach leer. Die Marke rückt um die eingefügte Länge weiter, mehrmaliges Ctrl+V füllt so mehrere Takte |
| **Ctrl+Shift+V** | Legt nur dazu: was am Ziel schon gesetzt ist, bleibt |
| **Ctrl+D** | Fügt die Auswahl direkt hinter sich selbst noch einmal ein |
| Pfeiltasten | Verschieben die markierten Schritte: links und rechts um einen Schritt, hinauf und hinunter um eine Spur. Stößt einer an den Rand, bewegt sich nichts. Was die Auswahl unterwegs überfährt, ist danach wieder da |
| **Alt+Pfeil links / rechts** | Dreht die markierten Schritte **im Kreis**: was hinten über das Ende des Musters geht, kommt vorn wieder herein. Mit Ctrl+A davor dreht sich das ganze Muster |
| **Entf** | Leert die markierten Schritte |
| Rechtsklick ins Raster | Ein Menü mit **Kopieren**, **Ausschneiden**, **Hier einfügen** (an der Stelle unter der Maus), **Einfügen und vorhandene Schritte behalten**, **Duplizieren**, **Schritte leeren** — ohne Marken **Diesen Schritt leeren** für den Schritt unter der Maus — und **Alles auswählen** |
| Haken **Rechtsklick löscht** | An: der Rechtsklick schaltet den Schritt unter der Maus sofort aus, statt das Menü zu öffnen. Die Stellung bleibt gemerkt |

Bei verstreuten Schritten zählen nur die markierten: was zwischen ihnen
liegt, bleibt beim Einfügen unberührt. Passt beim Einfügen etwas nicht mehr
ins Muster, wird es abgeschnitten — unter dem Raster steht dann, wie viele
Schritte keinen Platz hatten. Ein Klick ohne Taste setzt weiter einen
Schritt; die Marken bleiben dabei stehen.

### Kits

Ein **Kit** nennt je **Rolle** einen Klang mit Lautstärke und Panorama: die
Kick, die Snare, die Hi-Hat … Ein Kit zu wählen gibt jeder Spur den Klang ihrer
Rolle aus dem Kit — die Schritte bleiben, wie sie sind. So klingt derselbe Beat
mit einem Klick wie eine 808, wie ein Rock-Schlagzeug oder wie Besen.

Seit 1.193.0 sind die mitgelieferten Kits **gleich laut**: die Kick jedes Kits gleich laut,
jede andere Rolle im selben Abstand zur Kick wie in den anderen Kits. Wer das Kit wechselt,
hört einen anderen Klang, nicht einen lauteren oder leiseren Beat. Drei Klänge erreichen
ihren Abstand auch mit voller Lautstärke nicht (Crash in Rock'n'Roll, Snare in Seltsam, Clap
in Lo-fi) und klingen etwas zurückgenommen. Neben den Instrumenten liegen die Drums eines
frischen Kits rund 8 dB leiser — beim Mischen gleicht das der Fader des Kanals aus.

**Die Rollen:** kick, snare, clap, rim, hat, open hat, ride, crash, tom, perc
und fx. Mehrere derselben Art werden nummeriert (tom 1, tom 2, crash 2 …). Das
Etikett **Rolle** jeder Spur zeigt ihre Rolle; ein Klick darauf wählt eine
andere oder **Keine Rolle**. Hat eine Spur noch keine Rolle, rät LumiViz sie aus
ihrem Instrument, ihrem Klang oder ihrem Namen und zeigt sie kursiv in
Klammern — „(kick)". Eine Spur ohne Rolle lässt ein Kitwechsel, wie sie ist.

Der Knopf **Kit** im Kopf des Drum-Editors zeigt das Kit des Musters —
„Kit: 808", nach einer Änderung von Hand „Kit: 808 (geändert)". Sein Menü:

| Eintrag | Wirkung |
|---|---|
| **Mitgelieferte Kits** | Die vierzehn mitgelieferten: Klassisch, 808, 909 House, Electro, Handtrommeln, Beatbox, Lo-fi, Reggae, Reggaeton, Seltsam — dazu aus echten Schlagzeug-Aufnahmen **Rock'n'Roll**, **Hardrock**, **Heavy Metal** (Doppelpedal, vier Toms, drei Crashes, China, Splash) und **Jazz-Besen** (gerechnete Besen). Das gewählte trägt einen Haken; die Beschreibung steht im Tooltip |
| **Eigene Kits** | Deine eigenen |
| **Alle Rollen des Kits hinzufügen** | Ein Haken, den LumiViz sich merkt (zuerst an): Rollen des Kits, für die es keine Spur gibt, werden neue Spuren mit leeren Schritten. Auf einem leeren Muster legt ein Kit so alle seine Spuren an |
| **Leere Spuren entfernen, die das Kit nicht hat** | Ein Haken (zuerst an): eine Spur, deren Rolle das neue Kit nicht hat und in der **kein Schritt gesetzt** ist, fällt weg. Trägt sie Schritte, bleibt sie mit ihrem Klang |
| **Als Kit speichern...** | Speichert die Klänge der Spuren je Rolle, mit Lautstärke und Panorama, als eigenes Kit |
| **Kits bearbeiten...** | Öffnet das Fenster **Kits** (unten) |

Unter dem Kopf sagt eine Zeile, was der Wechsel getan hat — wie viele Spuren
einen Klang bekamen, welche angelegt oder entfernt wurden. Eine Spur, deren
Rolle das Kit nicht hat, trägt im Etikett ein **\*** in Bernstein („rim \*"),
und unter dem Raster steht: „\* nicht im Kit … — die Spur behält ihren eigenen
Klang". Ein Kitwechsel ist **ein** Schritt für Ctrl+Z.

**Spur hinzufügen** bietet, solange das Kit Rollen ohne Spur hat, diese zuerst an
(„Clap — aus 808"), darunter **Leere Spur**.

**Das Fenster Kits** (Kits bearbeiten...):

| Element | Wirkung |
|---|---|
| Liste links | **Mitgelieferte Kits** (mit Schloss: nur zum Ansehen) und **Eigene Kits** |
| **Duplizieren** | Macht vom gewählten Kit, wie es dasteht, eine eigene Kopie („808 Kopie") |
| **Umbenennen** | Ändert den Namen eines eigenen Kits; Loops, die es nennen, finden es weiter |
| **Löschen** | Löscht ein eigenes Kit (nach Rückfrage). Ein Loop, der es nannte, behält seine Klänge; sein Knopf Kit zeigt dann „(nicht gefunden)" |
| Tabelle | Je Rolle **Klang** (dieselbe Auswahl wie im Drum-Editor), **Lautstärke**, **Pan** und ▶ zum Anhören |
| **Rolle hinzufügen ▾** | Eine Rolle dazu — je Art die nächste Nummer |
| **Rolle entfernen** | Die gewählte Rolle weg |
| **Alle abspielen** | Spielt jede Rolle einmal, einen Schlag nach dem anderen |
| **Rückgängig**, **Wiederholen** | Ctrl+Z, Ctrl+Y — für die Änderungen am offenen Kit |
| **Verwendet von** | Welche Loops das Kit nennen: die mitgelieferten, die zehn zuletzt geöffneten und der offene |
| **Speichern** | Schreibt das eigene Kit. Wer ein anderes Kit wählt oder schließt, wird nach ungesicherten Änderungen gefragt |

Ein mitgeliefertes Kit lässt sich nicht ändern — **Duplizieren** macht eine
eigene Kopie, die sich ändern lässt. Kits sind Dateien `.lvkit`; die eigenen
liegen im Benutzerordner unter `kits` und kommen mit **Eigene Daten exportieren** mit.

### Der Instrument-Editor

**Basis bearbeiten** oder ein Doppelklick auf einen **Instrument-Clip** öffnet ein
eigenes Fenster: links eine Klaviatur, rechts das Raster der Schritte. Eine
**Note** ist ein Balken in der Zeile ihrer Tonhöhe, so lang, wie sie klingt.
Ein Muster spielt **ein** Instrument und beliebig viele Töne zugleich.

| Element | Wirkung |
|---|---|
| **Basis**, **Takte**, **Muster abspielen**, **Spitze** | Wie im Drum-Editor |
| **Instrument** | Hundertneunundfünfzig mitgelieferte, nach Namen sortiert; das Fenster **Instrumente** (**Durchsuchen...**) ordnet sie nach Art: **Tasten** (23), **Bass** (15), **Lead** (7), **Pads und Streicher** (15), **Gezupft** (27), **Bläser** (21), **Percussion** (20), **Schlagzeug** (23), **Ungewöhnlich** (8). Zweiundfünfzig davon rechnet ein Kern — siehe „Gerechnete Instrumente“ weiter unten. Gerechnet aus Schichten sind etwa Klavier, Synth-Streicher, Synth-Violine, Orgel, die House-Klänge, Glocke, Blech, Super Saw, Kalimba, Marimba und ungewöhnliche wie Kaskade (jede Note spielt vier Töne nacheinander), Sirene, Alien-Chor, Kaputtes Radio, Geist, Rückwärts-Schweller (schwillt an und bricht ab). **Aus Formen** (Wellenform „Form“) klingen elf: Herz-Pad, Ringe-Chor, Unendlichkeits-Drone, Zahnrad-Bass, Mond-Bass, Stern-Lead, Blitz-Pluck, Blumenflöte, Smiley-Tasten, Atomglocke, Katze. **Aus mitgelieferten Samples** fünfzehn: Frauenchor, Summ-Pad, Vocal-Lead, Vocal Chop, Harfe, Koto, Hackbrett, Daumenklavier, Shakuhachi (Aufnahme), Altsaxophon (Aufnahme), Altflöte (Aufnahme), Engelsharfe, Windstimmen, Kuhglocke, Clave. Bei gerechnetem Schlagwerk wie der Conga ist die Tonhöhe der Note die Tonhöhe des Schlags; Kuhglocke und Clave sind Aufnahmen und klingen auf A5 bzw. C6 so, wie sie aufgenommen sind — andere Noten machen den Schlag höher und kürzer oder tiefer und länger. Die gerechneten Klänge sind keine Aufnahmen — das Klavier klingt nach E-Piano. Jedes ist eine Datei `.lvinst` unter `asset\loop\instruments` |
| **Lautstärke**, **Pan**, **M** | Lautstärke, Panorama und Stumm für das ganze Muster |
| Klaviatur | Der Umfang eines Klaviers, A0 bis C8 (GEÄNDERT in 1.188.0: vorher sechs Oktaven, C1 bis C7); jedes C ist beschriftet. Ein Klick auf eine Taste spielt den Ton an, sie leuchtet dabei — nur, solange sonst nichts spielt. Spielt der Loop oder hat der Composer den Ton, bleiben die Tasten stumm; neben **M** steht dann, warum |
| Klick auf eine freie Stelle | Setzt eine Note von einem Schritt. Mit gedrückter Taste nach rechts gezogen wird sie gleich länger |
| Rechte Kante einer Note ziehen | Länger und kürzer, in ganzen Schritten. Der Mauszeiger wird dort zum Doppelpfeil |
| Note ziehen | Verschiebt sie in Zeit und Tonhöhe |
| Note anklicken und Entf | Löscht sie |
| Rechtsklick auf eine Note | Markiert sie und öffnet ein Menü, in dem **Löschen** steht. Mit dem Haken **Rechtsklick löscht** löscht der Rechtsklick die Note sofort (so war es bisher immer); die Stellung des Hakens bleibt gemerkt |
| Zeile **Notenlautst.** unten | Die Lautstärke der Note, die an dem Schritt beginnt: klicken oder ziehen. Beginnen dort mehrere, gilt es für alle — außer eine von ihnen ist angeklickt |
| Mausrad | Rollt die Tonhöhen; mit Shift die Zeit. Dazu die Rollbalken am Rand |
| **Ctrl+Mausrad**, **Alt+Mausrad**, **Ctrl+Alt+Mausrad** | NEU in 1.190.0. Zoomt die Zeit, die Höhe der Zeilen oder beides — wie die Zeitachse des Composers. **Einpassen** im Kopf zeigt wieder das ganze Muster in der Breite und die Noten in der Höhe. Der Tooltip von Einpassen nennt die Gesten |

Das Raster (Schläge je Takt, Schritte je Schlag, Swing) gilt für den ganzen
Loop und wird im Kopf des Panels Loop gestellt (seit 1.205.0; vorher im
Drum-Editor). Unter der Zeile **Instrument** zeigt der Instrument-Editor es
grau an, daneben den **Swing-Versatz** dieses Musters — dieselbe Zeile wie im
Drum-Editor. Swing wirkt auf Noten genauso wie auf Schritte. Wird es gröber, gehen Noten verloren,
deren Einsatz es nicht mehr gibt; die Länge einer Note bleibt dieselbe Zeit.
Eine Note endet spätestens am Ende ihres Musters.

**Mehrere Noten zugleich.** Wie im Drum-Editor lassen sich mehrere Noten
markieren, kopieren, einfügen und zusammen bewegen; auch hier bleibt das
Kopierte gemerkt, wenn der Editor ein anderes Muster zeigt.

| Geste | Wirkung |
|---|---|
| **Shift+Ziehen** | Zieht einen Rahmen; markiert ist jede Note, die er berührt (heller Rand). Ohne Shift setzt ein Klick auf eine freie Stelle weiter eine Note |
| **Ctrl+Klick** auf eine Note | Nimmt sie dazu oder heraus |
| **Ctrl+A**, **Esc** | Alle Noten markieren; die Marken aufheben |
| Eine von mehreren markierten ziehen | Alle markierten gehen in Zeit und Tonhöhe mit. Ist für eine kein Platz mehr, bleibt die Gruppe an der letzten Stelle stehen, an der Platz war. Ein Klick ohne Ziehen lässt nur die angeklickte markiert |
| Klick in die Zeile mit den Taktnummern | Setzt die **Abspielstelle** (grüne Flagge): dort beginnt **Muster abspielen**; spielt das Muster allein, springt es dorthin |
| **Shift**+Klick in die Zeile mit den Taktnummern | Setzt die **Einfügemarke** |
| **Ctrl+C**, **Ctrl+X**, **Ctrl+V** | Kopieren, ausschneiden, an der Einfügemarke einfügen — in den Tonhöhen der Kopie. Mit einem **Rahmen** (Shift+Ziehen) markiert, nimmt die Kopie den ganzen Zeitraum des Rahmens mit, auch die leeren Stellen an seinen Rändern; mit **Ctrl+A** das ganze Muster. Einzeln mit Ctrl+Klick markierte Noten reichen von der ersten bis zur letzten. Die Noten kommen dazu; nur eine Note auf demselben Schritt und derselben Tonhöhe wird ersetzt. Die Marke rückt um die eingefügte Länge weiter. Die eingefügten Noten sind danach markiert und lassen sich als Gruppe an ihren Platz ziehen |
| **Ctrl+D** | Fügt die Auswahl direkt hinter sich selbst noch einmal ein |
| Pfeiltasten | Links und rechts um einen Schritt, hinauf und hinunter um einen Halbton, mit **Shift** um eine Oktave. Stößt eine Note an den Rand (Anfang, Ende, C1, C7), bewegt sich nichts |
| **Alt+Pfeil links / rechts** | Dreht die markierten Noten in der Zeit **im Kreis**. Eine Note, die danach über das Ende des Musters reichte, wird dort gekürzt; zurückgedreht bekommt sie ihre Länge wieder |
| **Entf** | Löscht alle markierten Noten |
| Rechtsklick auf eine freie Stelle oder eine von mehreren markierten | Ein Menü mit **Kopieren**, **Ausschneiden**, **Hier einfügen** (ab dem Schritt unter der Maus), **Duplizieren**, **Löschen** und **Alles auswählen** |

Passt beim Einfügen etwas nicht mehr ins Muster, steht unter dem Raster, wie
viele Noten keinen Platz hatten und wie viele am Ende gekürzt wurden.

**Spuren über der Zeit.** NEU in 1.197.0. Was ein Spieler mit Fuß und Hand über
die Noten hinweg tut, steht in eigenen Spuren über dem Raster — wie die Regler
eines Keyboards: **Sustain** und **Sostenuto** (die Pedale), **Expression** (die
Stärke), **Vibrato** (seine Tiefe in Cent) und **Pitch** (die Tonhöhe in
Halbtönen). Sie gehören zum Muster und wiederholen sich mit ihm. Eine leere Spur
ist die Vorgabe des Instruments: kein Pedal, volle Stärke, das Vibrato der
Schicht, die gespielte Höhe.

| Element | Wirkung |
|---|---|
| Zeile **Spuren** | Unter der Zeile Strum: je Spur, die das Instrument trägt, ein Haken mit ihrem Namen; rechts **Tab** (die Tab-Linien, bis 1.196.0 am Ende der Zeile Strum). Der Haken blendet die Spur ein oder aus — **nur die Ansicht**: eine ausgeblendete Spur klingt weiter. Trägt sie dann Werte, steht ein Punkt hinter ihrem Namen (*Vibrato •*, Tooltip „ausgeblendet, klingt weiter"). Beim Öffnen eines Musters sind die Spuren mit Werten eingeblendet, die übrigen aus |
| Haken und Zeile **Stimmen** | NEU in 1.219.0. Eine Stimme sagt, wozu eine Note gehört: die Hand am Flügel, eine Stimme der Partitur. Sie wirkt **nicht auf den Klang**. Der Haken **Stimmen** steht rechts in der Zeile Spuren und ist an, wenn das Muster beim Öffnen Stimmen trägt; dann hat jede Note (auch ihr Balken in *Notenlautst.*) die Farbe ihrer Stimme, Noten ohne Stimme sind grau; beginnen mehrere Stimmen am selben Schritt, teilen sie sich den Balken. Die Zeile darunter zeigt je Stimme Farbe, Nummer, Name und ein Auge, ab sieben nur die Nummer (Name im Tooltip). **Klick** auf eine Stimme: neue Noten bekommen sie (heller Rahmen), noch ein Klick wählt sie ab. **+ Stimme** legt eine an, bis 16; ab der neunten wiederholen sich die Farben, mit einem Streifen links an der Note. **Rechtsklick** auf eine Stimme: *Noten der Stimme auswählen*, *Nur diese Stimme zeigen*, *Alle Stimmen zeigen*, *Umbenennen...*, *Stimme entfernen* (die Noten bleiben, ohne Stimme). **Rechtsklick auf Noten**, Untermenü **Stimme**: allen markierten eine Stimme geben, *Keine* oder *Neue Stimme...* |
| Eine Stimme ausblenden (Auge) | NEU in 1.219.0. Ihre Noten stehen nur noch als gestrichelter Umriss da und lassen sich nicht anklicken, markieren oder ändern — sie **klingen weiter**. Liegt eine von ihnen im Weg, sagt die Zeile unter dem Raster „Eine ausgeblendete Note ist im Weg — zuerst ihre Stimme einblenden“. Was ausgeblendet ist, wird nicht gespeichert |
| Welche Spuren | Ein Instrument ohne Saiten trägt alle fünf. Ein Saiteninstrument trägt **Vibrato** immer (der Finger), **Expression** nur mit Tonabnehmer, **Pitch** nur mit *Vibratohebel* (im Creator) und die **Pedale** nur, wenn eine Schicht mit *Eigene Note* dabei ist; eine Schicht, die keine Saite ist, nimmt Expression, Vibrato und Pitch immer. Eine Spur mit Werten, die das Instrument nicht trägt (nach einem Wechsel des Instruments), bleibt in der Zeile — blass, mit dem Tooltip „Dieses Instrument nutzt sie nicht" |
| Die Spuren im Raster | Unter der Spur Strum je eingeblendeter Spur eine Leiste, links ihr Kürzel (**Sus**, **Sost**, **Expr**, **Vib**, **Pitch**; der volle Name im Tooltip). NEU in 1.207.0: jede Spur ist eine Linie durch ihre Punkte, auch die Pedale — ein Pedal kann so langsam kommen oder gehen; bis zum ersten Punkt steht ihre Vorgabe gestrichelt auf der wahren Höhe, beschriftet „1.0 (Standard)“ bzw. „0 (Standard)“, nach dem letzten Punkt gilt sein Wert gepunktet bis zum Ende. Zwei Punkte an derselben Stelle sind ein **Sprung** (ein kräftiger senkrechter Strich). Schalter (*Una corda*, die Pedale der Harfe) bleiben Stufen: ein Punkt gilt bis zum nächsten. **Pitch** zeigt den Bereich des Instruments um eine Mittellinie (die gespielte Höhe); ein Wert jenseits davon wird beim Spielen auf die Grenze gekappt und steht als roter, hohler Punkt am Rand. Eine leere Spur ist gestrichelt und sagt „Instrument default" |
| **breath** und **lip** (Blech) | NEU in 1.208.0. Posaune, Trompete und Alphorn tragen zwei Linien ihres Kerns, in der Zeile Spuren nach **Pitch** und vor **mute**: **breath** ist der Atem 0 … 2 (Vorgabe 1) — er wirkt zusammen mit der Expression auf den Anschlag (GEÄNDERT in 1.213.0: in dB, unter 1 wie über 1 — 0,5 sind 12 dB weniger Anschlag); so führt *breath* den Atem eines Spielers, die Expression die Dynamik des Stücks. NEU in 1.210.0: über 1 bläst der Spieler über die geschriebene Dynamik hinaus — Expression × breath über 1 hebt den Anschlag um 40 · lg (Expression × breath) dB (breath 1,5 um rund 7 dB, 2 um 12 dB), höchstens bis ff; Klang, Lautstärke und der Verbrauch der Lunge folgen. Expression 0,5 mit breath 2 klingt wie ohne beide. **lip** ist die Lippe in Cent gegen ihre gestimmte Frequenz (Vorgabe 0, ±1200 um eine Mittellinie): sie zieht den Ton, der Zug der Posaune folgt ihr nicht. GEÄNDERT in 1.212.0 (neue Lippe): der Ton folgt der Lippe nur zum Teil und nach unten weiter als nach oben — auf der Posaune an B♭3 geben −100 Cent rund −26 Cent, −200 rund −68, −300 rund −134, +100 rund +51; weiter weg springt der Ton auf den nächsten Naturton (dort ab −325 und +125 Cent). In der Höhe liegen die Naturtöne dichter, der Sprung kommt früher (Posaune D♭5 ab −125, Alphorn ab dem 14. Naturton schon bei −25 bis −50). Für einen Ton auf genauer Höhe ist **Pitch** da (an der Posaune über den Zug). Das Alphorn spielt seit 1.212.0 die Naturtöne 2–18 (F♯2–G♯5); die Tasten A5–B5 (19.–21. Naturton) bleiben stumm. Feine Werte über den Doppelklick. Ohne Punkte klingt alles wie vorher |
| **Gebundene Noten** (Blech) | NEU in 1.213.0. An Posaune, Trompete und Alphorn bindet sich eine Note an die vorige, statt neu angestoßen zu werden: Rechtsklick auf markierte Noten → **An die vorige Note binden** mit **Gestoßen**, **Legato** (Taste **L**), **Weiche Zunge** (**T**) oder **Slide** (**S**); eines schließt das andere aus, dieselbe Taste noch einmal nimmt es weg. *Legato* wechselt den Ton ohne Zunge (die Posaune stößt leicht an, wo ihr Zug läuft), *Weiche Zunge* mit weichem Stoß, *Slide* gleitet in die Note — an der Posaune über den Zug (reicht er nicht, bindet sie wie *Legato*), an Trompete und Alphorn über die Lippe; am Alphorn reißt das Gleiten hinab in die Tiefe ab. Im Raster: ein **Bogen** von Note zu Note, mit Strich und „ST“ für *Weiche Zunge*, eine **Linie mit Pfeil** und „SL“ für *Slide*. Ein **rotes „!“** vor der Note heißt: sie bindet nicht, der Tooltip sagt warum (eine Pause ab einem Schritt, ein Atemzeichen dazwischen, ein *Fall* oder *Doit* davor, eine stumme Taste, keine Note davor). Daneben stehen an der Note **Gr** (Growl), **↘** (Fall) und **↗** (Doit) |
| **Gebundene Noten** im Instrument-Creator (Blech) | NEU in 1.213.0. Kasten *Kern*, oben: sechs Regler dafür, wie das Instrument bindet — Tiefe und Breite des weichen Stoßes, der leichte Stoß der Posaune im *Legato*, die Zeit des *Slide* je Halbton, die Beschleunigung der Hand am Zug, die Zeit der Ventile. Was das Instrument nicht hat, steht grau („kein Zug“, „keine Ventile“). **Vorgaben** setzt alle sechs zurück. Die übrigen Werte des Kerns sind zum Ansehen, zuerst eingeklappt |
| Zeile **Atem** (Blech) | NEU in 1.209.0. Unter der Zeile Spuren, nur bei einem Instrument, das atmet (Posaune, Trompete, Alphorn). **Lunge**: an, hat der Spieler nur die Luft in seiner Lunge — die Note, an der sie leer wird, endet dort, die Noten danach bleiben bis zum nächsten Einatmen stumm; aus (Vorgabe) klingt jede Note so lang, wie sie geschrieben ist. Daneben der **Vorrat** in Litern (Vorgabe 4,0 l, 0,5 … 10 l). **Streuung**: jedes Vorkommen einer Note bekommt einen eigenen kleinen, festen Versatz der Intonation auf der Lippe, wie bei Bläsern gemessen (Bertsch 1998) — zu hören, nicht als Spur zu sehen; zwei Kanäle mit demselben Muster klingen dann verschieden. **Atmen nach Noten...** setzt Atemzeichen aus den Noten: an jeder Lücke, die zum Atmen reicht, dann in Phrasen, wo die Lunge leer würde (nach der längsten Note, sobald die Hälfte der Luft verbraucht ist); vorhandene Zeichen bleiben. Es rechnet im Hintergrund (am langen Kühreihen einige Sekunden, der Knopf zeigt „Atmung...“) und ist ein Schritt für Rückgängig; danach steht, wie viele Zeichen es gesetzt hat. Rechts die **Summe** „Lunge 4.0 l · verbraucht 2.5 l · 0 leer“: die Luft der größten Phrase und die Stellen, an denen die Lunge leer wird — rot, sobald es eine gibt; mit *Lunge* aus „aus – klingt wie bisher“ |
| Spur **Atem** (Atemzeichen) | NEU in 1.209.0. Schmal direkt über den Noten, nur bei einem Instrument, das atmet. Ein **Atemzeichen** steht als Komma an seiner Stelle, daneben seine Dauer („0.3 s“). Die Note, die bis in den Atem klingt, endet um diese Dauer vor dem Zeichen — der abgeschnittene Teil steht gestrichelt, die Note selbst bleibt; das gilt auch mit *Lunge* aus. Ein Zeichen am Anfang des Musters gilt am Ende des Durchlaufs davor. **Klick** an eine freie Stelle legt ein Zeichen mit 0,3 s an (auf den Schritt, mit Alt frei) und zieht es weiter; ein Zeichen lässt sich **ziehen**; **Doppelklick** fragt die Dauer (0,05 … 5 s) und, NEU in 1.211.0, die **Menge**: wie viel des Vorrats der Spieler dort einatmet (5 … 100 %, Vorgabe 100 % = ganz voll; 40 % bei halb leerer Lunge heißt 90 % danach). Eine Menge unter 100 % steht neben der Dauer („0.3 s · 40 %“). **Rechtsklick** löscht es. Jeder Zug ist ein Schritt für Rückgängig |
| Spur **Lunge** | NEU in 1.209.0. Ganz unten unter *Notenlautst.*, nur bei einem Instrument, das atmet. Der Vorrat über der Zeit im ersten Durchlauf des Clips (der im Loop markierte, sonst der erste des Musters): eine Linie von 0 bis zum Vorrat (oben gestrichelt, links die Skala); sie sinkt während jeder Note — je lauter, desto schneller, und tiefe Töne brauchen mehr Luft als hohe — und füllt sich an jedem Atemzeichen um seine Menge, an einer Lücke ab 0,3 s ohne Zeichen ganz. NEU in 1.211.0: an einem Atemzeichen steigt sie als Rampe über die Dauer des Atems bis zum Zeichen, an einer Lücke ohne Zeichen springt sie am Anschlag. Wo sie leer ist, liegt sie rot auf der Null; die Note, an der das geschieht, ist rot, ihr stummer Rest gestrichelt. Der Tooltip nennt den Vorrat am Zeiger und den Fluss der Note dort in l/s. Mit *Lunge* aus ist die Spur ausgegraut. Die Zeiten rechnet die Spur mit dem Tempo des Loops; eine Tempo-Spur verschiebt sie nicht |
| Klick in eine Spur | Setzt einen Punkt auf den nächsten Schritt; weitergezogen wandert er mit. Mit **Alt** frei zwischen den Schritten. Der Zeiger wird dort zum Kreuz. NEU in 1.208.0: auch in eine Spur des Kerns ohne Punkte (*breath*, *lip*, *mute*, *wah*) — bis dahin setzte ein Klick in eine leere Schalter-Spur des Kerns keinen Punkt |
| Einen Punkt ziehen | Verschiebt ihn in Zeit und Wert — zwischen seinen Nachbarn, nicht über sie hinaus. Der Zeiger ist über einem Punkt eine offene Hand, beim Ziehen eine geschlossene |
| **Shift+Klick** auf einen Punkt | NEU in 1.207.0. Macht ihn zum Sprung; der zweite Griff hängt gleich an der Maus. Einen Griff zieht man nur senkrecht, den Strich waagrecht (beide Punkte zusammen, Zeiger Doppelpfeil) |
| Doppelklick auf einen Punkt | NEU in 1.207.0 (bis 1.206.0: löschen): ein Feld für den Wert |
| Rechtsklick | Auf einem Punkt: löscht ihn. In der freien Spur: **Spur leeren** (alle Punkte der Spur) |
| Hinweiszeile | Unter dem Raster steht die Geste unter dem Zeiger („Ziehen: den Punkt verschieben · Umschalt+Klick: zum Sprung machen · …“) |
| Tooltip | Der Wert des Punkts: die Pedale in Prozent, **Expression mit dem Pegel in dB** (0,5 = −12 dB, 0 = still), Vibrato in Cent, Pitch in Halbtönen |

Jeder Zug ist ein Schritt für Rückgängig. Wie die Spuren klingen: ein **Pedal** hält
eine Note über ihr Ende hinaus — **Sustain** jede, deren Ende bei gedrücktem
Pedal liegt, **Sostenuto** nur die, die beim Treten schon klangen; ab halb
gedrückt gilt es, am Ende des Clips ist es los. NEU in 1.221.0: an Flügel, Klavier und CP-70 (den gerechneten) wirkt
**Sustain stufenlos**, als halbes Pedal: 0 dämpft ganz, 1 lässt frei klingen, dazwischen klingt die losgelassene Taste
kürzer oder länger nach (gut zu hören in `half_pedal_demo`). **Expression** macht leiser:
der Pegel ist das Quadrat (0,5 = −12 dB). GEÄNDERT in 1.213.0: an Posaune, Trompete, Alphorn, Akkordeon, Harmonium, Melodica und
Mundharmonika senkt sie den Anschlag um ebenso viel — der Spieler bläst schwächer (der Balg zieht schwächer), der Ton wird nicht nur
leiser, sondern auch dunkler, und erst unter dem leisesten Ton des Instruments nur noch leiser; an einer Saite wirkt sie direkt hinter
dem Tonabnehmer, vor dem Drive — wie der Lautstärkeknopf einer Gitarre, ein
leiserer Ton zerrt weniger. **Vibrato** setzt die Tiefe; Rate und Verzögerung kommen
von der Schicht, ohne eigene Rate 5,5 Hz. **Pitch** zieht die Tonhöhe, gekappt
auf den *Pitch-Bereich* der Schicht, an der Saite auf den Vibratohebel.

### Eigene Instrumente: der Instrument-Creator

Ein Instrument ist eine Datei `.lvinst`. Die mitgelieferten liegen unter
`asset\loop\instruments`; ein eigenes entsteht im **Instrument-Creator**. **Speichern**
und **Speichern unter...** legen es zu deinen eigenen Dateien (im Benutzerordner unter
`instruments`, Einstellungen → Panels → Benutzerdaten: Ordner öffnen) — beide fragen nur nach
einem Namen, den Ordner wählst du nicht; fehlt er, wird er angelegt. Ein
mitgeliefertes Instrument wird nie überschrieben, und ein eigenes verdrängt es nicht,
auch wenn beide gleich heißen: ein Loop spielt immer das Instrument, mit dem er
gespeichert wurde.

| Im Instrument-Editor | Wirkung |
|---|---|
| **Durchsuchen...** | Öffnet das Fenster **Instrumente** (siehe unten). Der Name des Instruments steht fett davor — bei einem eigenen „Titel (Eigene Dateien)", bei einer Datei „Titel (Dateiname)" |
| **Instrument bearbeiten...** | Öffnet den Creator mit dem Instrument des Musters. Ein mitgeliefertes wird dabei zur Vorlage: es selbst bleibt, wie es ist |
| **Instrument laden...** | Nimmt eine Datei `.lvinst` von einem beliebigen Ort für dieses Muster und fragt, wo sie bleiben soll: **Die Datei in Eigene Dateien kopieren (empfohlen)** legt eine Kopie zu deinen eigenen Instrumenten — sie steht danach unter Eigene Dateien, geht mit einem Export und bleibt, wenn das Original verschwindet; gibt es den Namen dort schon mit anderem Inhalt, bekommt die Kopie eine Zahl. **Dort verwenden, wo sie liegt** lässt die Datei, wo sie ist; das Muster nennt dann ihren Pfad. Der Dialog beginnt beim ersten Mal in deinen Dokumenten, danach im zuletzt benutzten Ordner |

**Das Fenster Instrumente** bleibt offen, während du arbeitest, und wählt immer für
das Muster, das der Instrument-Editor gerade zeigt („Für Muster: …").

| Im Fenster Instrumente | Wirkung |
|---|---|
| **Suche** | Sucht in Name, Art, Genres und Beschreibung; mehrere Worte müssen alle vorkommen. Pfeil hinunter führt in die Liste, Enter verwendet das gewählte |
| **Genre** | Zeigt nur Instrumente, die dieses Genre tragen. Die Genres der mitgelieferten sind aus den Beispiel-Loops gezählt |
| Die Liste | **★ Favoriten**, **Zuletzt verwendet** (die letzten acht), dann die Arten Tasten, Bass, Lead, Pads und Streicher, Gezupft, Bläser, Percussion, Schlagzeug, Ungewöhnlich mit der Zahl dahinter, zuletzt **Eigene Dateien** — deine eigenen Instrumente. Was Suche oder Genre ausschließen, verschwindet samt Überschrift |
| Klick | Spielt einen Ton des Instruments und zeigt unten Art, Genres, einen Satz und die Zahl der Schichten |
| **Vorhörnote** | Die Tonhöhe des Anspielens. Sie stellt sich bei jedem Instrument auf seine Art (ein Bass spielt tief, C2; alles andere C4) und lässt sich von C1 bis C6 ändern |
| **Abspielen** | Spielt den Ton noch einmal |
| **★** | Legt das gewählte unter ★ Favoriten, oder nimmt es wieder heraus — derselbe Knopf wie in der Modul-Palette |
| Doppelklick, Enter, **Verwenden** | Setzt das Instrument ins Muster. Ohne offenes Instrument-Muster ist Verwenden grau |
| Ctrl+Z, Ctrl+Y | Gelten gleich im Fenster, ohne Klick ins Hauptfenster: Ctrl+Z nimmt den letzten Schritt zurück (etwa das eben gesetzte Instrument), Ctrl+Y oder Ctrl+Shift+Z stellt ihn wieder her — dasselbe wie Bearbeiten → Rückgängig und Wiederholen. Steht die Schreibmarke in **Suche**, gehören die Tasten dem getippten Text |
| Rechtsklick | Verwenden, Abspielen, Favorit; bei einem eigenen Instrument dazu **Im Ordner zeigen** und **Löschen** — ein gelöschtes fehlt jedem Muster, das es nennt |

Die Tasten schweigen, solange der Composer den Ton hat oder der Loop spielt — wie
die Klaviatur des Editors.

| Im Creator | Wirkung |
|---|---|
| **Name** | Der Titel des Instruments |
| **Zurücksetzen** | Zurück auf den Stand beim Öffnen oder nach dem letzten Speichern |
| **Typ**, **Genres**, **Beschreibung** | Die zweite Zeile: wo das Instrument einsortiert ist (eine von neun Arten), zu welchen Genres es gehört (mit Kommas getrennt; beim Tippen schlägt das Feld die vorhandenen vor) und ein Satz dazu |
| **Speichern** | Wählbar, sobald etwas geändert ist. Bei einem eigenen Instrument schreibt es ohne Rückfrage an seinen Ort. Bei einem mitgelieferten sagt der Dialog **Instrument speichern**, dass Originale nicht überschrieben werden, und fragt nach einem **Namen** für deine Kopie — der vorgeschlagene lässt sich behalten oder ändern. Der Dialog zeigt, wie die Datei heißen wird, und warnt, wenn es den Namen unter deinen eigenen schon gibt. Danach spielt das Muster die Kopie |
| **Speichern unter...** | Derselbe Dialog, bei jedem Instrument: eine Kopie unter einem neuen Namen zu deinen eigenen Dateien; das bisherige bleibt, wie es ist, und das Muster spielt danach die Kopie. Einen Ort wählst du nicht (GEÄNDERT in 1.141.0: vorher ein Dateidialog an beliebigem Ort). Eine `.lvinst` für jemand anderen holst du aus dem Ordner oder über den Export deiner Daten |
| **Pegel** (oben) | Lautstärke des ganzen Instruments gegen die anderen — seit 1.192.0 in **dB**, von −∞ (ganz links) bis **+24 dB**; 0 dB lässt es, wie es gebaut ist. Die mitgelieferten Instrumente sind so eingestellt, dass sie gleich laut klingen: Lautstärke 1 an einem Muster heißt bei jedem dasselbe. Die mitgelieferten Loops klingen dabei wie vorher; wo ein Muster dafür lauter als 1 sein müsste, steht der Überschuss im Fader seines Kanals |
| **Angleichen** (oben) | NEU in 1.196.0. Stellt *Pegel* so, dass das Instrument so laut ist wie die anderen (gemessen wird eine Tonleiter mit Akkord nach EBU R128). Darunter steht, wie weit es gerade abweicht — gelb ab 1 dB. Weicht es beim **Speichern** oder **Speichern unter...** mehr als 1 dB ab, fragt der Creator: **Angleichen und speichern**, **Unverändert speichern** oder **Abbrechen**. Drums folgen den Kits und werden hier nicht gemessen; ein Instrument mit Sample-Schicht erst, wenn die Aufnahme geladen ist. Im Fenster **Instrumente** steht neben eigenen Instrumenten, die mehr als 1 dB abweichen, die Abweichung (etwa „+6.0 dB“) |
| **Spitze** | Der größte Ausschlag eines Tons (C4) mit diesen Einstellungen — mit allen eingeschalteten Schichten |
| **Schichten** | Die Schichten des Instruments, eine bis acht (GEÄNDERT in 1.153.0: vorher vier). Jede Schicht wird je Ton eigens gerechnet und zu den anderen addiert — mit jeder steigt **Spitze**; liegt sie über 1, die Pegel der Schichten zurücknehmen. Ein Klick wählt eine Schicht — die Regler in der Mitte gelten für sie. Der Haken schaltet sie stumm, ohne sie zu löschen. NEU in 1.161.0: der **Farbpunkt** — jede Wellenform hat ihre Farbfamilie (Sinus Blau, Dreieck Grün, Sägezahn Rot, Rechteck Orange, Gezupfte Saite Ocker, Rauschen Grau, Sample Violett), die zweite, dritte, vierte Schicht derselben Art eine andere Abstufung; eine Form-Schicht trägt die Farbe ihrer Kontur. Ein Klick auf den Punkt (oder ein Rechtsklick auf die Schicht): **Farbe...** wählt eine eigene, **Automatisch** stellt zurück |
| **Schicht hinzufügen** | Eine neue Schicht: Sinus, eine Stimme |
| **Schicht aus Instrument hinzufügen...** | Nimmt die Schichten eines anderen Instruments dazu — aus der Liste der mitgelieferten oder über **Aus Datei...** aus einer `.lvinst`. Es ist eine Kopie: das andere Instrument bleibt, wie es ist |
| **Duplizieren**, **Entfernen**, **▲**, **▼** | Die gewählte Schicht noch einmal, entfernen, hinauf, hinunter |
| **Signalweg** | Die Zeile über den Reglern zeigt den Weg des Tons durch die gewählte Schicht, von links nach rechts: **Quelle** (was den Ton erzeugt), dann die Bausteine — **Filter**, **Drive**, **Hüllkurve** —, der Knopf **+ Hinzufügen**, zuletzt **Pegel**. Jeder Kasten trägt seinen wichtigsten Wert („Hochpass ×2.3“, „40 %“, „Decay 210 ms“). **Ein Klick auf einen Kasten** zeigt darunter seine Regler — immer nur die des gewählten. Die Reihenfolge ist zu hören: ein Drive hinter der Hüllkurve verzerrt den schon leisen Ton weniger hart und hebt ihn an (so klingt eine Kick nach), zwei Filter hintereinander lassen nur ein Band durch (ein Clap). Passt die Zeile nicht in die Breite, bricht sie um; das Fenster breiter ziehen bringt sie wieder in eine Zeile. Beim Öffnen einer Schicht ist Quelle gewählt |
| **+ Hinzufügen** | Ein neuer **Filter** (Tiefpass, Grenzfrequenz × 4) oder **Drive** (30 %) kommt hinter den gewählten Kasten und ist danach gewählt. Filter und Drive darf es mehrfach geben, **Hüllkurve** genau einmal — im Menü steht sie grau als „schon im Weg“. Höchstens acht Bausteine; dann steht auf dem Knopf „8 von 8“ |
| **← Schieben**, **Schieben →**, **Entfernen** | Über den Reglern eines Bausteins: ihn einen Platz nach vorn oder hinten schieben, oder entfernen. Dasselbe geht mit der Maus: einen Baustein in der Zeile **ziehen** (der Zeiger wird zur Hand, ein Strich zeigt, wo er hinkäme). Die Hüllkurve lässt sich schieben, aber nicht entfernen. Quelle und Pegel stehen fest |
| **Quelle** | Unter diesem Kasten stehen Transponieren, Startversatz und die Gruppen **Oszillator** und **Vibrato** |
| Die Überschriften **Oszillator**, **Vibrato** | Ein Klick klappt die Zeilen der Gruppe ein (der Pfeil zeigt nach rechts) und wieder aus (nach unten). Die Stellung bleibt über einen Neustart und gilt für alle Schichten und Instrumente. Eingeklappt ändert sich am Klang nichts. Das Fenster behält dabei seine Größe: passen die Regler nicht alle hinein, erscheint rechts von ihnen ein Rollbalken. Das Mausrad über einem Regler rollt die Liste und verstellt ihn nicht |
| **Name** (Schicht) | Wie die Schicht in der Liste heißt |
| **Pegel** (Schicht) | Lautstärke der Schicht gegen die anderen Schichten — der Regler unter dem Kasten **Pegel** am Ende der Zeile; der Kasten zeigt den Wert immer |
| **Pan** (Schicht) | NEU in 1.153.0. Wo die Schicht zwischen links und rechts sitzt — der zweite Regler unter dem Kasten **Pegel**, für jede Wellenform. „C" ist die Mitte, „L 100" ganz links, „R 100" ganz rechts. Zur Seite hin wird die **andere** Seite leiser, bis sie schweigt; die eigene bleibt, wie sie ist (dasselbe Pan wie an einer Spur im Drum-Editor und am Muster im Instrument-Editor). Der Kasten nennt Pan, sobald es neben der Mitte steht („80 % · Pan L 20"). Mit zwei Schichten auf zwei Seiten wird ein Instrument breit. In einem Instrument von früher stehen alle Schichten in der Mitte |
| **Transponieren** | Die Schicht klingt so viele Halbtöne über oder unter der Note: +12 ist eine Oktave höher, +7 eine Quinte |
| **Startversatz** | Die Schicht setzt so viele Millisekunden nach dem Anschlag ein. Kein Echo — sie beginnt nur später |
| **Wellenform** | Sinus, Dreieck, Sägezahn, Rechteck, **Rauschen** (siehe unten), Gezupfte Saite, **Sample** (eine Aufnahme, siehe unten) oder **Form** (eine gezeichnete Form, siehe unten) |
| **Stimmen**, **Verstimmung** | Eine bis drei gleiche Schwingungen übereinander, leicht gegeneinander verstimmt — das macht den Klang breit |
| **Pitch-Sweep** | Jede Note beginnt so viele Halbtöne neben ihrer Tonhöhe und kommt auf sie. Nach rechts beginnt sie darüber und **fällt** (der Wert zeigt „↓ 22 st") — so entsteht eine Kick oder ein Tom. Nach links beginnt sie darunter und **steigt** („↑ 12 st"). In der Mitte steht „aus". Bei Sinus, Dreieck, Sägezahn, Rechteck und Sample; bei einer Aufnahme läuft sie am Anfang entsprechend schneller oder langsamer |
| **Sweep-Zeit** | Nach dieser Zeit ist die Note auf ihrer Tonhöhe angekommen. Grau, solange Pitch-Sweep auf „aus" steht |
| **Teilton 2** bis **9** | Nur bei Sinus: wie stark die Obertöne mitklingen |
| **Modell** | NEU in 1.189.0. Nur bei Gezupfte Saite: wie die Saite gerechnet wird — **Klassisch** (die Saite von früher, mit Dämpfung), **Extended KS** und **Waveguide** (mit den Gruppen Saite, Korpus und Tonabnehmer; siehe „Saiteninstrumente“ unten). Der Kasten Quelle nennt das Verfahren: „Gezupfte Saite · Waveguide“ |
| **Dämpfung** | Nur bei Gezupfte Saite mit Modell **Klassisch**: weiter rechts klingt die Saite länger |
| **Attack**, **Decay**, **Sustain**, **Release** | Unter dem Kasten **Hüllkurve**. Die Hüllkurve: wie schnell der Ton da ist, wie schnell er auf den Haltepegel fällt, wie laut er gehalten wird, wie lange er nach dem Ende der Note ausklingt |
| **Typ** (Filter) | Unter einem Kasten **Filter**. Die Art des Filters. **Tiefpass** lässt durch, was unter der Grenzfrequenz liegt (dumpfer) — der Filter jedes Instruments von früher. **Hochpass** lässt durch, was darüber liegt (dünner, heller): der Teppich einer Snare, eine Hi-Hat aus Rauschen. **Bandpass** lässt durch, was um die Grenzfrequenz herum liegt: ein Clap |
| **Grenzfrequenz**, **Filter-Hüllkurve** | Die Grenze des Filters; sie geht mit der Tonhöhe mit. Die Grenzfrequenz ganz links ist „offen" (der Filter tut nichts, sein Kasten ist grau geschrieben, Typ und Resonanz sind grau), sonst die Grenze als Vielfaches des Grundtons. Die Filter-Hüllkurve verschiebt sie mit dem Anschlag nach oben — sie folgt der Hüllkurve der Schicht, gleich wo der Filter in der Zeile steht. Bei einer gezupften Saite wird ein Filter übersprungen; sein Kasten sagt „übersprungen“ |
| **Resonanz** | Betont die Stelle an der Grenze: weiter rechts klingt der Filter dort mit, bis er fast pfeift — mit der Hüllkurve zusammen der typische Klang eines Synthesizer-Basses. Beim Bandpass stellt sie die Breite: weiter rechts wird das Band schmaler. Mit mehr Resonanz wird der übrige Ton leiser. Ein Tiefpass mit 0 % ist genau der Filter von früher; schon bei 1 % ist er etwas heller |
| **Drive** | Unter einem Kasten **Drive**. Ein Verzerrer an dieser Stelle des Wegs: ganz links aus, weiter rechts rauer und lauter im Eindruck |
| **Rate**, **Tiefe**, **Verzögerung** (Vibrato) | Wie schnell, wie stark, und wie lange es nach dem Einsatz anwächst. Trägt das Muster eine Spur **Vibrato**, setzt sie die Tiefe; ohne eigene Rate (0) steht „aus · 5.5 Hz mit der Spur Vibrato" — die Spur nimmt dann 5,5 Hz |
| **Pitch-Bereich** (Vibrato) | NEU in 1.197.0. Wie weit die Spur **Pitch** diese Schicht nach oben und unten ziehen darf, in Halbtönen (Vorgabe 2, bis 24); was darüber hinaus geht, wird gekappt |
| **Rauschen** (Wellenform) | Rauschen hat keine Tonhöhe: jede Taste spielt dasselbe, und Stimmen, Verstimmung, Pitch-Sweep, die Obertöne und Vibrato fehlen. Geformt wird es mit Hüllkurve, Filter und Drive — kurz und ungefiltert ist es der Klick eines Schlags, länger der Teppich einer Snare. Der Filter geht weiter mit der Note mit: mit Grenzfrequenz klingt eine tiefere Taste dumpfer. Das Bild oben heißt dann **Rauschen** und zeigt ein kurzes Stück |
| **Eine Periode**, **Hüllkurve einer Note** | Das Bild einer Schwingung und der Hüllkurve — je Schicht eine einzelne Stimme ohne Vibrato und ohne Pitch-Sweep. Die Linie ist die Summe aller eingeschalteten Schichten; bei mehreren zeigt die gestrichelte die gewählte allein |
| Klaviatur | Ein Klick spielt den Ton mit den Einstellungen, wie sie gerade stehen — auch ungespeichert. Nur, solange sonst nichts spielt |
| **Note wiederholen**, **alle … Schläge** | Mit dem Haken spielt der zuletzt angeklickte Ton immer wieder — so hörst du beim Drehen an einem Regler, was er tut. Ein Klick auf eine Taste wechselt die Tonhöhe; die Taste ist hervorgehoben, solange Note wiederholen läuft. Die Auswahl daneben stellt den Abstand in Schlägen des Loops (1, 2, 4, 8, 16); so lang darf jeder Ton klingen — mehr Schläge wählen, um einen langen Ausklang bis zum Ende zu hören. Endet mit dem Haken oder wenn das Fenster zugeht; solange der Loop spielt, bleibt es stumm |
| **Nur gewählte Schicht** | Die Klaviatur spielt nur die gewählte Schicht — auch wenn sie in der Liste stumm ist |

Ein laufendes Muster klingt erst nach **Speichern** mit den neuen Einstellungen.
Schließt du den Creator mit Ungespeichertem, fragt er nach.

**Saiteninstrumente (NEU in 1.189.0).** Ein Instrument kann Saiten haben wie eine
Gitarre: dann wählt jede Note eine Saite, eine neue Note auf derselben Saite dämpft die
vorige ab, und die Saite klingt nach der Physik einer echten — mit Anschlagstelle,
Korpus und Tonabnehmern.

| Im Creator | Wirkung |
|---|---|
| **Stimmung** | Die Zeile unter Typ / Genres / Beschreibung. Die Stimmung: **Keine** (kein Saiteninstrument — dann steht nur diese Auswahl), Gitarre Standard, Drop D, Bass 4, Bass 5, Ukulele, Violine. **Eigene** steht da, wenn die Töne zu keiner Vorlage passen; wählen kann man es nicht |
| **Saiten** | Wie viele Saiten, 1 bis 12. Eine neue Saite kommt oben dazu, eine Quarte über der höchsten |
| Die Felder der Saiten | Je Saite der Ton der leeren Saite, von der tiefsten an. Getippt wird ein Name (E2, C#4, Bb3) oder eine Zahl, oder mit den Pfeilen. Der Tooltip nennt die Nummer der Saite: gezählt wird wie am Instrument, die **hohe Saite ist 1** (bei der Gitarre die hohe E-Saite) |
| **Kapodaster** | So viele Bünde höher klingt jede leere Saite |
| **Vibratohebel** | NEU in 1.197.0. Der Vibratohebel: mit ihm folgt die Saite der Spur **Pitch** — **↓** wie weit er sie senkt, **↑** wie weit er sie hebt, in Halbtönen (eingeschaltet 2 und 1). Ohne Hebel überhört die Saite die Spur Pitch; Vibrato (der Finger) wirkt immer |
| **Mensur** | Die Mensur in mm, die schwingende Länge vom Sattel zum Steg; die Vorlage setzt sie. Die Lage der Tonabnehmer gilt in mm vom Steg |
| **Saitenwahl** | Wie eine Note ohne eigene Saite eine findet — die Vorgabe für neue Muster. **Je Akkord**: Noten, die zugleich klingen, auf verschiedenen Saiten, die Bünde nah beieinander. **Der Hand folgen**: ebenso, aber nah an der Lage des vorigen Anschlags |
| Gruppe **Saite** | Bei Extended KS und Waveguide. Zuerst das **Saitenbild**: Sattel links, Steg rechts, die Marke **zupfen** und bei Waveguide die Tonabnehmer **Hals** und **Steg** (ein Humbucker als zwei Striche). Die Marken lassen sich mit der Maus ziehen (der Zeiger wird zum Doppelpfeil). Darunter **Zupfstelle** (wo angeschlagen wird, vom Steg aus — bei einem Viertel fehlt der vierte Teilton), **Zupfen** (weich wie ein Finger bis hart wie ein Plektrum), **Ausklingzeit** (bis der Grundton um 60 dB gefallen ist), **Höhendämpfung** (wie viel schneller die Höhen vergehen), **Steifigkeit** (die Obertöne etwas höher, wie beim Klavier), **Saitenunterschied** (eine tiefere Saite ist dicker: dunkler und steifer) |
| Gruppe **Korpus** | **Korpus**: Keine, **Akustikgitarre (Parlor)** oder **Konzertgitarre** — Decke, Boden und Luft schwingen mit der Saite, mit den Werten gemessener Gitarren. **Korpusanteil**: wie viel des Tons durch den Korpus kommt. Er wirkt auf den Ton am Steg — hinter einem Tonabnehmer nicht |
| Zeile **Strum** | NEU in 1.190.0. Unter der Zeile Stimmung: wie ein **neues** Muster dieses Instruments anschlägt („Vorgabe für neue Muster“). **Streuung**: wie lange die Hand von einer Saite zur nächsten braucht, in ms (0 = alle zugleich; ein Akkord über sechs Saiten braucht fünfmal so lange). **Hand**: wie oft die Hand im Takt ab und auf geht — **Schlag**, **1/2 Schlag** (Vorgabe) oder **Schritt**; dahinter je Stelle ein Pfeil ↓ oder ↑, ein Klick dreht ihn um. **Abwechselnd** setzt alle Stellen zurück auf ab, auf, ab, auf. Ein Akkord nimmt die Richtung der Stelle, an der er beginnt |
| Gruppe **Spielweise** | NEU in 1.190.0. Nur bei Extended KS und Waveguide; wie die Spielweisen klingen. **Aufschlagpegel**: wie laut die Hand nach oben anschlägt gegen nach unten (ein Aufschlag beginnt außerdem auf der anderen Seite der Saite). **Mute**: wie fest der Handballen bei *Palm Mute* rund 40 mm vor dem Steg aufliegt — die Höhen gehen zuerst, der Anschlag bleibt. **Tap-Pegel**: wie laut ein getippter Ton ist, bei 220 Hz; ein tieferer getippter Ton klingt dazu lauter, ein höherer leiser, wie bei einem echten Finger (bis höchstens das Anderthalbfache). **Berührung**: wie fest der Finger beim Flageolett auf dem Knoten liegt. *Let ring* braucht keinen Regler, *Klassisch* hat keine Gruppe Spielweise. NEU in 1.191.0: **Slide-Zeit** — wie lange der Finger je Halbton gleitet (der Slide endet auf dem Schritt der Zielnote, beginnt also so viel früher); **Legato-Pegel** — wie fest der Finger bei Hammer-on und Pull-off auf den Bund schlägt oder beim Loslassen zupft; die Saite klingt weiter, dazu kommt nur der neue Anschlag |
| **Spielen als** | NEU in 1.190.0. Unter den Tasten: wie ein Klick auf eine Taste spielt — **Normal**, **Aufschlag**, **Palm Mute**, **Tapping**, **Flageolett** oder **Akkord-Strum** (die leeren Saiten, angeschlagen, wie die Zeile Strum sagt); NEU in 1.191.0 **Hammer-on**, **Slide** und **Bend** — sie kommen auf dem angeklickten Ton an: ein Ganzton darunter angeschlagen, ein Achtel später der Ton per Hammer-on oder hinauf gleitend; Bend biegt den Ganzton darunter hinauf (ganz unten auf der Klaviatur spielt der Ton allein). Wird nicht gespeichert |
| **In einem Legato** (im Kasten **Quelle** einer Schicht) | NEU in 1.191.0. Nur bei einem Instrument mit Stimmung: was die Schicht tut, wenn Noten auf einer Saite verbunden sind (Hammer-on, Pull-off, Slide) oder eine Note gebogen wird. **Eigene Note**: jede verbundene Note spielt die Schicht neu, ein Bend lässt sie, wie sie ist. **Der Saite folgen**: die Schicht geht als ein Ton mit der Saite — sie springt, gleitet und biegt mit. Eine Saiten-Schicht folgt immer („Der Saite folgen (immer)“). In der Liste der Schichten steht dann „~“ |
| Gruppe **Tonabnehmer** | Nur bei Waveguide. **Tonabnehmerwahl** Hals / Beide / Steg (grau, solange nur ein Platz einen Tonabnehmer hat); je Platz **Typ** (Keiner (akustisch), Single coil, Humbucker, Piezo) und **Position** in mm vom Steg (grau bei Keiner und Piezo); **Kabel** in pF, darunter die Resonanz, die daraus folgt — mehr pF klingt dunkler. Ein Tonabnehmer klingt so laut wie die Saite am Steg |

| Im Instrument-Editor, bei einem Saiteninstrument | Wirkung |
|---|---|
| **Saitenwahl** | Hinter Instrument laden...: die Regel dieses Musters (Rückgängig) |
| Die Zahl in einer Note | Die Saite, auf der sie spielt (1 = die hohe). Eine **Nadel** davor: du hast sie gesetzt |
| Eine rot schraffierte Note mit **!** | Auf keiner freien Saite greifbar (zu tief, zu hoch oder mehr Noten zugleich als Saiten) — sie klingt trotzdem, auf der nächstbesten Saite; der Tooltip nennt sie |
| Ein Punkt auf einer Taste | Der Ton einer leeren Saite (mit Kapodaster) |
| Rechtsklick auf eine Note → **Saite** | Für die markierten Noten: **Auto** (die Regel wählt) oder eine bestimmte Saite; was nicht greifbar ist, steht grau |
| Zeile **Strum** | NEU in 1.190.0. Über dem Raster, dieselbe Zeile wie im Creator, aber für dieses Muster („für jeden Akkord dieses Musters“), im Raster des Loops; Rückgängig. Ein neues Muster bekommt die Vorgabe seines Instruments. Wechselst du das Instrument, folgen Strum und Saitenwahl dem neuen nur, wo das Muster noch die Vorgabe des alten trägt — was du selbst gestellt hast, bleibt |
| Spur **Strum** | NEU in 1.190.0. Zwischen der Zeile mit den Taktnummern und den Noten: an jedem Schritt, an dem eine Note beginnt, ein Pfeil — grau, wie die Hand ihn schlägt; blau mit einer Nadel, wenn du ihn gesetzt hast. Ein Klick schaltet weiter: **Der Hand folgen** → **Abwärts** → **Aufwärts** → **Zusammen** (alle Saiten zugleich); bei einer einzelnen Note ohne Zusammen. Schlagen dort nur getippte Noten an, steht **T** statt eines Pfeils. Der Tooltip sagt, was gilt. Der Pfeil sitzt dazu auch an der Note: ein kleiner Strich zeigt, wie viel später sie im Akkord anschlägt |
| Die Kürzel in einer Note | NEU in 1.190.0. **PM** Palm Mute, **LR** Let ring, **T** Tapping, **◇** Flageolett |
| Haken **Tab** (am Ende der Zeile Strum) und die **Tab-Linien** | NEU in 1.191.0. Zwischen der Spur Strum und den Noten je Saite eine Linie, oben die höchste, links ihre Nummer und der Ton der leeren Saite. An jeder Note steht der Bund (bei einem Instrument ohne Bünde der Tonname, nicht greifbar „!“), ein blasser Strich zeigt die Dauer. Ein **Klick auf eine Linie** setzt dort eine Marke; eine **getippte Zahl** setzt den Bund (zwei Ziffern kurz hintereinander: zweistellig) — liegt dort schon eine Note auf dieser Saite, bekommt sie den Bund, sonst entsteht eine Note von einem Schritt. Eine **Zahl auf eine andere Linie ziehen** legt denselben Ton auf die andere Saite. Die Linien rollen und zoomen mit der Piano-Roll. Der Haken blendet sie aus; die Stellung bleibt gemerkt |
| Rechtsklick auf eine Note → **Legato (hammer-on / pull-off)**, **Slide** | NEU in 1.191.0. Haken für die markierten Noten; sie schließen sich aus. Die Note wird mit der vorigen Note **auf derselben Saite** verbunden: Legato ohne neuen Anschlag (höher: Hammer-on „H“, tiefer: Pull-off „P“), Slide gleitet hinüber („SL“). In der Piano-Roll ein Bogen mit h/p bzw. eine schräge Linie mit Pfeil, in den Tab-Linien ein Bogen bzw. „/“ oder „\“. Gibt es auf der Saite keine vorige Note, steht ein rotes **!** davor und die Note schlägt normal an |
| Rechtsklick auf eine Note → Untermenü **Bend** | NEU in 1.191.0. Die Vorlagen **Keine**, **Bend** (hinauf und gehalten), **Bend und zurück**, **Pre-bend** (schon gebogen angeschlagen), **Pre-bend und zurück**, die Höhe **½**, **full** (ein Ganzton), **1½** oder **2** (zwei Ganztöne) und **Bend bearbeiten...** — ein Dialog mit der Kurve: waagrecht die Länge der Note, senkrecht die Biegung in Vierteltönen; Punkte ziehen, ein Doppelklick setzt oder entfernt einen. Eine Vorlage behält beim Wechsel der Höhe ihre Form. Gezeigt als Kurve in der Note bis zum erreichten Ton (gestrichelt das Ziel), in den Tab-Linien als Pfeil mit der Höhe; Kürzel „↗“ |
| Knopf **Akkorde...** (Zeile Instrument) | NEU in 1.191.0. Öffnet das Fenster **Akkorde** — bei einem Saiteninstrument mit Griffbildern seiner Stimmung, sonst mit Voicings; siehe unten |
| Rechtsklick auf eine Note → **Strum** | NEU in 1.190.0. Für die Akkorde der markierten Noten: **Der Hand folgen**, **Abwärts**, **Aufwärts**, **Zusammen**, und **Abstand...** — ein eigener Abstand der Saiten für diese Akkorde (ganz unten: wie das Muster) |
| Rechtsklick auf eine Note → **Palm Mute**, **Let ring**, **Tapping**, **Flageolett** | NEU in 1.190.0. Haken für die markierten Noten, frei kombinierbar; Rückgängig. **Palm Mute**: der Handballen dämpft am Steg. **Let ring**: die Note klingt, bis die nächste auf derselben Saite beginnt, nicht nur so lang wie ihr Balken. **Tapping**: ein Finger tippt die Note auf den Bund — weicher, ohne Richtung. **Flageolett**: ein Flageolett; die Note zeigt den Ton, der klingt. Zuerst wird ein natürliches gesucht (leere Saite, 12., 7., 5. Bund …), sonst ein künstliches (gegriffen, der Knoten zwölf Bünde darüber); geht keines, ist die Note rot mit **!** |
| Die Zeile unter dem Raster | Nennt die Gesten; ohne Markierung auch das Zoomen |

**Wo die Vorgaben herkommen.** NEU in 1.190.0. Die mitgelieferten Saiteninstrumente
schlagen mit dem Abstand an, den ihre Bauart verlangt: eine Hand, die gleich schnell über
die Saiten streicht, braucht bei weit auseinander liegenden Saiten länger. Gemessen ist
das an einer Nylongitarre (8 ms je Saite); daraus gerechnet **Nylongitarre** 8,0 ms,
**Gitarre** und **Piezo-Gitarre** 7,5, **Clean**, **Gedämpfte**, **Overdrive**, **Drop D** und
**Jazzgitarre** 7,0, **Pizzicato-Violine** 7,0, **Ukulele** 9,5, **Fingerbass** und
**Slap-Bass** 12,5, **Kontrabass** 17,5 ms. Die drei Bässe dämpfen bei Palm Mute leichter
(Mute 0,37 statt 0,6), wie an echten E-Bässen gemessen. Alles lässt sich im Creator, am
Muster und je Akkord verstellen. Die mitgelieferten Loops tragen in ihren Saitenmustern
das Strum ihrer Instrumente.

Mitgeliefert spielen seit 1.189.0 **Gitarre, Nylongitarre, Clean-Gitarre, Gedämpfte Gitarre,
Overdrive-Gitarre, Kontrabass, Slap-Bass** (mit Stimmung) und **Clavinet** (ohne Stimmung,
eine Saite je Taste) auf den neuen Saiten, gleich laut wie vorher. Die Fassungen davor
gibt es weiter als „… (alt)“. Neu sind **Jazzgitarre, Fingerbass, Ukulele,
Drop-D-Gitarre, Pizzicato-Violine** und **Piezo-Gitarre**.

**Eine Schicht aus einer Aufnahme (Wellenform: Sample).** Statt einer gerechneten
Schwingung spielt die Schicht eine Tondatei — je Note schneller oder langsamer, also höher
oder tiefer. Bei der Grundnote klingt sie so laut wie die Datei selbst. Sie mischt sich mit gerechneten Schichten wie jede andere; Hüllkurve, Filter
und Drive gelten weiter, Stimmen, Verstimmung und Vibrato gibt es bei ihr nicht.

| Bei Wellenform: Sample | Wirkung |
|---|---|
| **Datei** und **Datei...** | Die Aufnahme: ein mitgeliefertes Sample (unter „Samples", daneben „mitgeliefert"), eines deiner eigenen (unter „Eigene Samples") oder über „Aus Datei..." eine Tondatei (wav, flac, mp3, ogg, aiff). Daneben stehen ihr Name und ihre Länge |
| Die Frage nach „Aus Datei..." | **Datei in „Eigene Samples“ kopieren (empfohlen)** legt eine Kopie in deinen Benutzerordner (`samples`) — sie geht mit einem Export mit und bleibt, wenn das Original verschoben wird. **Dort verwenden, wo sie liegt** lässt die Datei, wo sie ist; das Instrument nennt dann ihren Pfad. „Nicht mehr fragen“ merkt die Wahl; ändern lässt sie sich unter Einstellungen → Panels, **Gewählte Sample-Dateien** |
| **Aufnehmen...** | Öffnet das Fenster **Sample aufnehmen** (siehe unten): selbst aufnehmen statt eine Datei wählen. Was du dort speicherst, ist danach die Aufnahme dieser Schicht |
| **Bearbeiten...** | Öffnet die Aufnahme, die die Schicht gerade spielt, im selben Fenster — zum Zuschneiden (siehe unten, „Ein Sample bearbeiten“). Grau, solange die Schicht keine Aufnahme hat. Aufnahmen über 30 Sekunden öffnet es nicht |
| **Grundnote** | Welcher Ton die Aufnahme ist. Bei dieser Note klingt sie, wie sie aufgenommen wurde |
| **Erkennen** und **Anwenden** | Erkennen misst den Ton der Aufnahme, ab Sample-Start, und schreibt ihn darunter: „Erkannt: A3 +12 ct“. Erst **Anwenden** stellt Grundnote und Feinstimmung danach. Bei einem Schlag, Rauschen oder einem Akkord steht dort „Keine klare Tonhöhe gefunden“ — dann stellst du nach Gehör |
| **Feinstimmung** | Wie weit die Aufnahme über (+) oder unter der Grundnote liegt, in Cent |
| **Sample-Start** | Eine Note beginnt so weit in der Aufnahme — die rote Marke im Bild |
| **Sustain-Loop**, **Loop von**, **Loop bis** | Eine Aufnahme wird bei hohen Noten kürzer. Mit dem Haken wiederholt sich das Stück zwischen Loop von und Loop bis, solange die Note dauert; danach läuft die Aufnahme zu Ende. Im Bild der blaue Bereich |
| **Referenzton** | Zum Stimmen nach Gehör: mit dem Haken spielen die Tasten die gewählte Sample-Schicht allein und dazu einen reinen Ton derselben Note. Grundnote und Feinstimmung stimmen, wenn beide wie ein Ton klingen und nichts schwebt |
| **Das Sample** | Das obere Bild zeigt bei einer Sample-Schicht die Aufnahme. Die rote Marke und die beiden Ränder des blauen Bereichs lassen sich mit der Maus ziehen |

Fehlt die Datei einer Aufnahme, steht in der Zeile Datei „(nicht gefunden)", und die Schicht
schweigt. Eine andere Aufnahme beginnt von vorn: Sample-Start steht wieder auf 0, der
Sustain-Loop ist aus.

**Eine Schicht aus einer Form (Wellenform: Form).** NEU in 1.157.0. Ein Stift
fährt mit der Tonhöhe der Note um eine gezeichnete Kontur, und der Ton ist
seine Bewegung: bei jeder Note einmal herum je Schwingung. Ein Kreis klingt
wie ein Sinus, ein Quadrat hohl, eine zackige Form scharf. Die Formen sind
dieselben Dateien (`.lvcontour`), die der Knoten **Shape** der Effektkette
zeichnet; sechs kommen mit. Stimmen, Verstimmung, Pitch-Sweep, Vibrato, Hüllkurve,
Filter und Drive gelten wie bei Sinus und Sägezahn.

| Bei Wellenform: Form | Wirkung |
|---|---|
| **Form** und **Durchsuchen...** | Die Form: eine mitgelieferte, eine eigene (unter „Eigene Formen") oder über „Aus Datei..." eine `.lvcontour` von irgendwo — die Schicht nennt dann ihren Pfad. Beim ersten Wählen von Form steht *Herz* da. Fehlt die Datei, steht „(nicht gefunden)", und die Schicht schweigt. NEU in 1.158.0: **Neue Form...** am Ende des Menüs öffnet das Fenster **Form bearbeiten** leer |
| **Bearbeiten...** | NEU in 1.158.0. Öffnet die Form der Schicht im Fenster **Form bearbeiten** (siehe unten). Nach **Speichern** oder **Speichern unter...** spielt die Schicht das Ergebnis; grau, wenn die Form nicht gefunden wird |
| **Kontur** | Was die Schicht spielt: eine Kontur der Form beim Namen, oder **Alle, ein Pfad** — alle Konturen mit Haken nacheinander in einem Umlauf, mit einem kurzen Sprung dazwischen |
| **Teiltöne** | Wie viele Teiltöne die Form zeichnen (1 bis 512): bei 1 ist jede Form eine Ellipse und klingt wie ein Sinus, mit mehr folgt sie der Zeichnung genauer und klingt heller. Der Regler stellt unten fein. Hohe Noten bekommen von selbst weniger |
| **Teiltöne-Hüllkurve** | Die Hüllkurve der Schicht hebt Teiltöne um diesen Betrag (nach rechts: die Note beginnt hell und wird runder) oder senkt sie (nach links: sie beginnt rund). Wie Filter-Hüllkurve, nur am Klang der Form selbst |
| **Winkel** | Dreht die Form, bevor der Ton abgenommen wird: bei 0° ist der Ton die Bewegung des Stifts nach links und rechts, bei 90° die nach oben und unten. Dazwischen ändert sich die Klangfarbe stufenlos; 180° ist 0° mit umgekehrtem Vorzeichen |
| **Start** | Wo im Umlauf jede Note beginnt, in Prozent |
| **Stereo XY** | Links spielt die Bewegung nach links und rechts, rechts die nach oben und unten. Ein **XY Scope** in der Effektkette zeichnet dann die Form; Winkel dreht das Bild |
| **Umkehren** | Der Stift läuft andersherum |
| **Form, wie sie spielt** | Das Bild unter Eine Periode: gestrichelt die Zeichnung, durchgezogen die Form mit der eingestellten Zahl von Teiltönen, der Pfeil zeigt den Winkel |

Start und Umkehren ändern nur, wie der Wellenzug aussieht, nicht wie stark seine
Teiltöne sind: an einer Schicht allein hörst du sie kaum. Hörbar werden sie
hinter einem **Drive**, neben einer zweiten Schicht mit derselben Form, und
sichtbar im Scope. Der Pegel einer Form-Schicht hängt von Form, Teiltönen und
Winkel ab — eine runde Form ist leiser als eine eckige; der Creator zeigt
die Spitze.

**Form bearbeiten — eine Form zeichnen.** NEU in 1.158.0. Das Fenster öffnet sich
mit **Bearbeiten...** neben Form (die Form der Schicht) oder mit **Neue Form...** im
Menü hinter **Durchsuchen...** (leer). Links die Zeichenfläche mit den Konturen in
ihren Farben — mit Haken kräftig, ohne dünn und gestrichelt, der Startpunkt als
Punkt —, rechts die Liste **Konturen**, darunter **Vorschau**.

| Im Fenster | Wirkung |
|---|---|
| **Stift** | Zeichnet eine neue Kontur. **Ziehen** mit gedrückter Maustaste zeichnet frei Hand; beim Loslassen wird der Zug geglättet und in wenige Kurven umgerechnet. Ein **Klick** setzt einen Eckpunkt, verbunden durch eine gerade Linie. Beides lässt sich in einer Kontur mischen. **Geschlossen** wird mit einem Klick auf den ersten Punkt (der Ring um ihn), mit einem Doppelklick oder mit Enter; ein Zug frei Hand, der am ersten Punkt endet, schließt von selbst. **Esc** verwirft, was gerade entsteht |
| **Punkt verschieben** | Zeigt die Punkte jeder Kontur als kleine Quadrate; einen davon ziehen schiebt ihn, die Kurven daneben gehen mit |
| **Konturen** | Je Kontur der Haken (nur Konturen mit Haken spielen bei *Alle, ein Pfad* mit), die Farbe, Platz und Name und rechts ihr Anteil am Umlauf des Stifts. **Umbenennen** (auch Doppelklick), **Entfernen**, **↑** und **↓** für die Reihenfolge, in der der Stift sie spielt |
| **Vorschau** | Ein Umlauf des Stifts über der Zeit: **L** die Bewegung zur Seite, **R** die nach oben; ein gestrichelter Strich, wo die nächste Kontur beginnt. **Teiltöne** stellt nur hier zum Ausprobieren; **Abspielen** spielt die Form bei A3 immer wieder, links und rechts wie Stereo XY |
| **Ctrl+Z**, **Ctrl+Y** | Nimmt jeden Schritt zurück und bringt ihn wieder |
| **Speichern** | Ersetzt eine eigene Form — nach einer Rückfrage, die nennt, welche deiner Instrumente sie spielen (unten links steht es schon: „Benutzt von: …"). Eine mitgelieferte Form, eine Datei von irgendwo oder eine neue lässt Speichern in Ruhe |
| **Speichern unter...** | Legt eine neue eigene Form unter „Eigene Formen" an (die Datei `contours/<name>.lvcontour` im Benutzerordner); einen vergebenen Namen nimmt es nicht. So wird auch eine mitgelieferte Form oder eine Datei von irgendwo zu deiner eigenen |

**SVG öffnen...** (NEU in 1.159.0) holt die Konturen einer SVG-Datei: jeder Pfad
wird eine Kontur, ein Loch darin ebenso, eine offene Linie wird mit einer
geraden Linie geschlossen; die Farbe ist die Füllung (ohne Füllung die Linie) —
haben alle Konturen der Datei dieselbe Farbe (etwa alles schwarz), bekommen sie
die Farben der Reihe wie gezeichnete, damit du sie auseinanderhalten kannst.
Ist die Zeichnung leer, kommen die Konturen in den Maßen der Datei hinein.
Stehen schon Konturen da, fragt das Fenster: **Ersetzen** (die bisherigen fallen
weg), **Hinzufügen** (die neuen kommen ans Ende der Liste, eingepasst in den
sichtbaren Ausschnitt) oder **Abbrechen**. Eine Zeichnung trägt höchstens 64
Konturen: hat das SVG mehr, bleiben die längsten, und unter der Liste steht,
wie viele kleinere weggefallen sind. Anfangs haben alle Konturen den Haken,
wenn es höchstens acht sind, sonst nur die längste. Was im SVG unsichtbar ist,
kommt nicht an — auch nicht, was seine Farbe über eine CSS-Variable
(`var(--…)`) nennt.

**Bild öffnen...** (NEU in 1.160.0) findet Konturen in einem Bild (PNG, JPEG,
BMP, GIF, WebP): das Bild wird in Flächen geteilt, der Rand jeder Fläche ist
eine Kontur, ein Loch darin ebenso. Wie geteilt wird, stellst du in der Gruppe
**Aus Bild** ein:

| Aus Bild | Wirkung |
|---|---|
| **Teilen nach** | **Farbe** (in so viele Farben, wie Stufen sagt), **Helligkeit** (in so viele Helligkeitsstufen) oder **Transparenz** (nach der Deckkraft — für ein freigestelltes PNG) |
| **Stufen** | 2 bis 8 Farben oder Stufen |
| **Glätten** | das Bild vorher weichzeichnen: glattere Ränder, weniger hohe Teiltöne |
| **Mindestgröße** | Flächen kleiner als dieser Anteil des Bilds gehen in ihrer größten Nachbarfläche auf |
| **Detail** | wie genau der Rand nachgefahren wird: mehr Detail, mehr hohe Teiltöne |
| **Live anwenden** | an: jede Änderung erkennt neu und ersetzt die Konturen aus dem Bild — gezeichnete und SVG-Konturen bleiben, Ctrl+Z holt die vorigen zurück. Aus: die Konturen stehen nur in Grau als Vorschlag da, **Konturen übernehmen** übernimmt sie. Das Programm merkt sich den Haken |

Eine Kontur am Bildrand steht in der Liste mit „Rand" und hat anfangs keinen
Haken; anfangs angehakt ist die größte, die nicht an den Rand stößt. Höchstens
64 bleiben (die größten). **Bild zeigen** zeigt das Bild blass hinter den
Konturen. Das Bild selbst wird nicht in der Form gespeichert: nach dem Speichern
oder Wiederöffnen sind die Regler grau, bis du es neu öffnest.

**Mehrere Konturen** (NEU in 1.161.0). Die Gruppe **Verwenden als** sagt, was beim
Speichern aus dem Instrument-Creator heraus geschieht:

| Verwenden als | Wirkung |
|---|---|
| **Schichten, eine je Kontur** | Die Schicht, aus der heraus du Bearbeiten... gedrückt hast, spielt eine angehakte Kontur; jede weitere angehakte bekommt gleich dahinter eine **Kopie** dieser Schicht (alle Einstellungen gleich, nur Kontur anders, der Name „<Schicht> · <Kontur>"). Eine Kontur, die schon eine Schicht spielt, bekommt keine zweite. Passen nicht alle hinein (acht Schichten), sagt der Creator, wie viele fehlen |
| **Ein Pfad** | Die Schicht spielt alle angehakten Konturen nacheinander in einem Umlauf (Kontur: *Alle, ein Pfad*). Dazwischen springt der Stift; die Sprünge stehen grau gestrichelt auf der Fläche |
| **Sprünge** | Nur bei Ein Pfad — wo der Stift springt: **In Listenfolge** (in der Reihenfolge der Liste, an den nächsten Punkten), **Kürzeste** (das Programm sucht Reihenfolge und Punkte, so dass alle Sprünge zusammen kurz sind), **Von Hand gezeichnet** (an den Brücken, die du mit **Steg** setzt) |

**Steg**: klick einen Punkt auf einer Kontur, dann einen auf einer anderen.
Ein Sprung, der einen Ring schlösse, wird nicht angenommen — der Hinweis unter
der Fläche sagt es. Eine Kontur darf zwei Brücken haben: der Stift verlässt
sie dann unterwegs und kommt an derselben Stelle zurück. Konturen, die keine
Brücke erreicht, kommen in der Reihenfolge der Liste dazu; die Zeile unter Verwenden
als nennt, wie viele. Ein Klick auf die Mitte einer Brücke entfernt sie, Esc
verwirft einen angefangenen Anfang. Wer eine Brücke setzt, stellt Verwenden als auf
Ein Pfad und Sprünge auf Von Hand gezeichnet.

Nach dem Speichern rechnen Loops und Instrumente, die die Form spielen, mit der
neuen Fassung.

**Sample aufnehmen — ein Sample selbst aufnehmen.** Das Fenster nimmt auf, lässt dich das
Aufgenommene zuschneiden und in Dauerschleife anhören, bis es passt, und legt es zu deinen
eigenen Samples (`samples` im Benutzerordner).

| Im Fenster Sample aufnehmen | Wirkung |
|---|---|
| **Eingang**, **Pegel** | Woher aufgenommen wird — ein Mikrofon oder ein anderer Eingang. Ein Eintrag mit „— was der Computer spielt“ nimmt auf, was der Rechner gerade ausgibt. Pegel zeigt beim Aufnehmen die Aussteuerung |
| **● Aufnehmen**, **Stopp** | Aufnehmen beginnt eine neue Aufnahme und ersetzt die im Bild. Höchstens 30 Sekunden, dann endet sie von selbst. Daneben steht, wie viel aufgenommen ist |
| Das Bild | Die Aufnahme. Die beiden roten Griffe sind Anfang und Ende dessen, was gespeichert wird — zieh sie mit der Maus; was grau überdeckt ist, fällt weg. Die blaue Linie zeigt, wo gerade gespielt wird |
| **▶ Abspielen**, **Wiederholen** | Spielt, was gespeichert würde. Mit Wiederholen läuft der Ausschnitt in Dauerschleife, und die Griffe lassen sich dabei ziehen |
| **Stille an beiden Enden abschneiden** | Stellt die Griffe an den Anfang und das Ende des Tons. Anfangs an: nach jeder Aufnahme stehen sie schon dort. Aus: die ganze Aufnahme |
| **Pegel normalisieren** | Hebt das gespeicherte Sample auf die Lautstärke der mitgelieferten Klänge |
| **Speichern unter...** | Fragt nach einem Namen, speichert den Ausschnitt als neues eigenes Sample und setzt es in die Schicht. Vorgeschlagen ist der erste freie Name („Recording“, „Recording 2“). Einen Namen, den es unter deinen Samples schon gibt, nimmt es nicht |
| **Speichern** | Ersetzt ein eigenes Sample, das mit **Bearbeiten...** geöffnet wurde (siehe unten). Nach einer frischen Aufnahme ist es grau — sie hat noch keinen Namen |

**Ein Sample bearbeiten.** **Bearbeiten...** im Instrument-Creator öffnet im selben Fenster,
was die Schicht spielt; es heißt dann **Sample bearbeiten – <Name>**. Das ganze Sample steht im
Bild, die Griffe an beiden Enden, Stille abschneiden und Pegel normalisieren sind aus — öffnen und speichern
ändert nichts. Neben Aufnehmen stehen die Länge und woher das Sample kommt.

| Was offen ist | Speichern | Speichern unter... |
|---|---|---|
| Ein eigenes Sample („Eigene Samples“) | Ersetzt es. Vorher fragt es nach und nennt deine Instrumente, die das Sample spielen — sie spielen danach die neue Fassung. Was weggeschnitten ist, ist weg | Legt eine Kopie unter neuem Namen daneben („table_knock 2“); das Original bleibt |
| Ein Klang des Kits („Mitgeliefert, nur lesbar“) | Grau — Mitgeliefertes bleibt, wie es ist | Legt den Ausschnitt als eigenes Sample ab („kick 2“) |
| Eine Tondatei an freiem Ort („Datei, nur lesbar“) | Grau — die Datei bleibt, wie sie ist | Legt den Ausschnitt als eigenes Sample ab |

Nach dem Speichern spielt die Schicht das Ergebnis. Hast du vorn etwas weggeschnitten,
rücken **Sample-Start**, **Loop von** und **Loop bis** der Schicht um dieses Stück zurück —
die Note setzt an derselben Stelle der Aufnahme ein wie vorher. Andere Instrumente, die
dasselbe Sample spielen, ziehen nicht mit: prüfe dort den Einsatz, oder nimm Speichern unter....

Geblendet wird nur, wo du geschnitten hast: ein Ende, dessen Griff am Rand steht, bleibt
wie es ist — ein Schlag behält seinen Anschlag. Gespeichert wird als WAV; ein eigenes Sample,
das vorher eine mp3- oder flac-Datei war, ist danach eine WAV-Datei gleichen Namens.

**Aufnehmen** bleibt auch hier: über einem eigenen Sample neu aufgenommen, schreibt Speichern die
neue Aufnahme unter demselben Namen. Über einem Klang des Kits oder einer Datei aufgenommen,
ist das Fenster wieder Sample aufnehmen.

Im Drum-Editor gibt es **Sample aufnehmen...**, aber kein Bearbeiten...: ein vorhandenes eigenes
Sample ersetzt du über Bearbeiten... im Instrument-Creator.

Lässt sich ein Eingang nicht öffnen, steht es in der Zeile neben Aufnehmen. Bei einem Mikrofon
liegt das meist an Windows: Einstellungen → Datenschutz und Sicherheit → Mikrofon → „Desktop-Apps
den Zugriff erlauben“. Spielt gerade Musik über die Lautsprecher, nimmt ein Mikrofon sie mit auf.

Ein Instrument mit einer Schicht verhält sich wie bisher. Dateien aus einer
früheren LumiViz-Fassung liest das Programm weiter; gespeichert wird im neuen
Format mit Schichten, das eine ältere Fassung nicht richtig liest. Trägt eine
Datei ein Format, das dieses LumiViz noch nicht kennt, schweigt das Muster,
und das Panel Loop meldet „Instrument needs a newer LumiViz".

Hall und Echo gehören nicht ins Instrument, sondern an den **Clip** im Panel
Loop — siehe „Effekte am Clip" weiter oben.

### Gerechnete Instrumente

NEU in 1.214.0. Zweiundvierzig der mitgelieferten Instrumente klingen nicht aus Schichten,
Formen oder Samples, sondern aus einem **Kern**: einem physikalischen Modell, das den Ton
Taste für Taste rechnet — was schwingt (Saite, Stab, Fell, Zunge, Lippe), was es anregt (Hammer,
Schlägel, Finger, Bogen, Wind, Atem) und durch welchen Körper es klingt. Solche Instrumente
klingen bei jeder Stärke anders, nicht nur lauter, und jede Taste ist eine eigene. Die Werte
des Kerns stammen aus Messungen und Quellen; welche das sind, zeigt der Creator. Die Nennungen aller Quellen,
auch die der Körper (NEU in 1.230.0), stehen in `asset\loop\instruments\CREDITS.md`.

| Klasse | Kern | Instrumente | Was der Kern liest (Spielweisen) |
|---|---|---|---|
| Hammer und Saite | `hammerString` | Flügel, Glasflügel und Dünner Glasflügel (gedachte Flügel mit Glasboden, NEU in 1.216.0), Klavier, Honky-Tonk-Klavier, E-Flügel (CP-70) | **unaCorda** am Flügel (NEU in 1.216.0: der Hammer trifft eine Saite weniger), **soft** und **practice** (Moderator) am Klavier als Spuren — je nach den Pedalen des Instruments; dazu Sustain und Sostenuto |
| Platte und Stab | `bar` | Marimba, Xylophon, Vibraphon, Glockenspiel, Röhrenglocken, Celesta, Kalimba, Tine-E-Piano, Reed-E-Piano (Wurlitzer) | **malletOffset** (wo der Schlägel trifft), **damperPressure** (Dämpfer), am Vibraphon **motor** (Tremolo) und **bowed** (gestrichen), Expression |
| Angeschlagene Saite | `struckString` | Clavinet modal | **damperSlider** (Dämpfer), **keyPressure** (Tastendruck), **pickupSelection** (Tonabnehmer) |
| Membran | `membrane` | Basstrommel, Kleine Trommel, Tiefes Tom, Pauken, Conga, Bongo, Tabla | **stroke** (normal, Mitte, Rand, Randschlag, Cross-Stick, gedämpft), **roll** (Wirbel über die Länge der Note), **snaresOff** (Teppich ab), **pitch** (die Tonhöhe in Cent über die Note, an der Pauke ihr Pedal) |
| Durchschlagende Zunge | `freeReed` | Akkordeon, Harmonium, Melodica, Mundharmonika | **bellows** (der Balg), Expression als Wind, Pitch (Bend), Vibrato |
| Gezupfte Saite | `pluckedString` | Cembalo, Konzertharfe, Konzertgitarre, Konzertgitarre (6. in D), Laute, Oud | die Spielweisen der Saiten (Strum, Palm Mute, Let ring, Tapping, Flageolett, Legato, Slide, Bend), **Vibrato**, an der Harfe die **Pedale**, am Cembalo die **Register** und zwei Manuale |
| Gestrichene Saite | `bowedString` | Violine, Viola, Cello (NEU in 1.227.0); Violinen-, Violen- und Cello-Ensemble (NEU in 1.228.0) | Bogenstriche und Stricharten, Doppelgriffe, Pizzicato, Dämpfer, Legato und Slide, Expression, Pitch, **Vibrato** — siehe „Streichinstrumente“ weiter unten |
| Rohrblatt und Rohr | `reedPipe` | Klarinette, Sopran-, Alt- und Tenorsaxophon, Oboe, Fagott (NEU in 1.233.0) | **Atem** und **Lippe** als Spuren, Expression, Pitch, Vibrato; Staccato, Slap, Flatterzunge, Subtone, Growl, Triller, Fall, Doit und gebundene Noten — siehe „Rohrblattinstrumente“ weiter unten |
| Luftstrahl und Rohr | `jetPipe` | Querflöte, Altflöte, Shakuhachi, Pfeifenorgel (NEU in 1.235.0) | an den Flöten **Atem** und **Lippe** (an der Shakuhachi **head** statt Lippe), Expression, Pitch, Vibrato; Staccato, Flatterzunge, Triller, Fall, Doit und gebundene Noten; an der Orgel **swell** und **tremulant** — siehe „Flöten und Pfeifenorgel“ weiter unten |
| Lippe und Rohr (Blech) | `lipReed` | Posaune, Trompete, Alphorn | **breath** und **lip**, **mute** und **wah**, Expression als Blasdruck, Pitch, Vibrato; Fall, Doit, Growl und gebundene Noten |

Im Fenster **Instrumente** stehen sie unter ihrer Art wie die übrigen (Klavier, Cembalo und Akkordeon unter
Tasten, Kleine Trommel und Basstrommel unter Schlagzeug, Pauke und Marimba unter Percussion, das Blech unter Bläser).
Jedes hat einen Loop mit seinen Nuancen unter `asset\loop\modelled_instruments` (Name wie das Instrument, etwa `snare_drum.lvloop`:
jede Spielweise als eigene Spur), dazu je Klasse ein Beispiel (`keys_demo`, `bars_demo`,
`membrane_demo`, `free_reeds_demo`, `plucked_strings_demo`, `brass_demo`, `alphorn_demo`, `bowed_strings_demo`; die der Streicher NEU in 1.229.0, `woodwinds_demo` NEU in 1.233.0, `flutes_demo` NEU in 1.235.0), für das halbe Pedal
am Flügel `half_pedal_demo` (NEU in 1.221.0) und
`modelled_ensemble`.

**Im Instrument-Creator: der Kasten Kern.** Statt der Schichten zeigt der Creator den Kern:
oben „Kern · <Instrument>“, darunter der Name des Kerns und sein Umfang („Tasten … bis …“; am
Alphorn die Naturtöne und wie viele Tasten spielbar sind). Darunter die Werte in Gruppen
(etwa *Felle*, *Kessel*, *Schlag* an der Trommel), jede auf- und zuklappbar. Je Wert steht, woher er
kommt: **Gemessen** (an einer Aufnahme gemessen), **Quelle** (aus einer Quelle, etwa einem Paper),
**Gerechnet** (aus anderen Werten gerechnet), **Offen** (angenommen) oder **Selbst gesetzt**. Ein Wert, der
je Taste verschieden ist, nennt die Zahl seiner Einträge. Fehlt einem Wert, der den Klang formt,
noch die Messung, steht oben **Nicht gemessen** (der Tooltip sagt, welcher). Der Kasten **Korpus** nennt
den Resonanzkörper, durch den der Kern klingt (Boden des Flügels, Decke und Luft der Gitarre,
Laute, Oud, Harfe, Boden des Cembalos, Violine, Viola, Cello), gehört an zwei Stellen darüber.

**Die Werte ändern** (NEU in 1.216.0). Zahlen haben einen Regler, Schalter einen Haken, eine Auswahl eine Liste,
Listen von Einträgen **Bearbeiten...**. Ein Klick auf eine Kurve öffnet sie rechts im **Kurveneditor**:

- Einen Punkt ziehen ändert ihn (mit Shift nur den Wert), ein Doppelklick fügt einen hinzu.
- Ein Rechtsklick auf eine Taste gibt ihr einen eigenen Wert oder nimmt ihn wieder.
- **Kurve zurücksetzen** stellt den Stand her, mit dem du das Instrument geöffnet oder zuletzt gespeichert hast.
- Ctrl+Klick auf eine zweite Kurve zeichnet sie gestrichelt dahinter, auf eigener Skala.

Ein geänderter Wert heißt **Selbst gesetzt**. Im Kasten **Korpus** wählst du einen anderen Resonanzkörper oder „keiner“.
Manche Werte rechnet das Programm aus den anderen. Passen sie nach einer Änderung nicht mehr, steht das über den
Gruppen; **Neu abgleichen** rechnet sie neu. Das dauert je nach Instrument Sekunden, bei Zupfinstrumenten auch über eine
Stunde; **Abbrechen** bricht ab und lässt alles, wie es war. **Spielstärke** unter der Tastatur stellt, wie stark der
angeklickte Ton angeschlagen wird (pp bis ff).

**Der Klang des Flügels** (NEU in 1.223.0): Von D♯3 an aufwärts folgen Ausklang und Schwebung der drei Flügel jetzt Taste für Taste
den Aufnahmen eines Konzertflügels. Eigene Loops mit ihnen klingen deshalb etwas anders als vorher; Klavier, Honky-Tonk-Klavier und
E-Flügel sind gleich geblieben. Eingefrorene Clips mit einem dieser Flügel spielen live, bis du den Loop wieder speicherst.

**Mechanikgeräusche** (NEU in 1.218.0): Am Flügel hörst du im Loop leise die Mechanik — das Loslassen jeder Taste und das
Treten und Loslassen des Sustain-Pedals, aufgenommen an einem Konzertflügel. An haben sie die drei Flügel mit Resonanzboden.
Der Haken **Mechanikgeräusche** im Instrument-Creator schaltet sie ab, oder ein an einem anderen Instrument mit
Sustain-Pedal. Beim Anspielen einer Taste im Creator sind sie nicht zu hören.

**Deluxe** (NEU in 1.216.0) steht im Fenster **Instrumente** neben Instrumenten, deren Rechnung besonders viel Zeit
braucht (die Flügel mit Resonanzboden und die Zupfinstrumente mit Körper); der Tooltip sagt, was gerechnet wird.

**Spielweisen im Instrument-Editor.** Was ein Kern über die Zeit liest, steht dort, wo die
Instrumente ohne Kern Sustain, Expression, Vibrato und Pitch tragen: in der Zeile **Spuren** je ein
Haken, im Raster je eine Spur (siehe „Spuren über der Zeit“). Schalter wie *soft* oder *mute* sind
Stufen (ein Punkt gilt bis zum nächsten), Werte wie *malletOffset* oder *breath* Linien. Eine Note,
die der Kern nicht spielen kann, bleibt stumm und trägt den Hinweis „Der Kern spielt diese
Taste nicht“ (am Alphorn „spielt nur seine Naturtöne“).

- **Saiten** (Gitarre, Laute, Oud, Cembalo, Harfe): die Zeile **Stimmung** zeigt die Saiten des Kerns,
  dazu Strum, Tab-Linien und die Spielweisen im Rechtsklick auf eine Note wie bei den übrigen
  Saiteninstrumenten; die Akkorde von Laute und Oud stehen im Fenster **Akkorde**.
- **Harfe:** die Spur **Pedale** (Tooltip „Harfenpedale“) trägt die sieben Pedale. Ein Klick setzt
  dort einen Wechsel; der Dialog **Pedale ab Takt …** stellt je Pedal ♭, ♮ oder ♯, **Aus Noten
  vorschlagen** schlägt die Stellung vor, die die Noten bis zum nächsten Wechsel brauchen, **Wechsel
  entfernen** nimmt den Wechsel weg.
- **Cembalo** (NEU in 1.220.0): in der Zeile **Spuren** stehen hinter einem Strich seine Züge, je einer
  mit eigener Spur, *an* oder *aus* ab dem gesetzten Punkt: **8′ hinten** (von selbst an), **8′ vorn**,
  **4′** (eine Oktave höher), **Koppel** (von selbst an) und **Lautenzug** (er dämpft
  *8′ hinten*). Das untere Manual spielt *8′ hinten* und *4′*, das obere *8′ vorn*; mit *Koppel* klingt
  *8′ vorn* auch vom unteren. Neue Noten liegen unten; im Rechtsklick auf eine Note setzt **Manual**
  *Unten* oder *Oben* für alle markierten. Eine Note auf dem oberen Manual trägt ein **U** und einen
  hellen Rand. Ist an einer Note kein Zug ihres Manuals an, steht sie gestrichelt und bleibt stumm;
  die Zeile unter dem Raster nennt den Grund, wenn die Maus darauf steht. Zum Hören: der Loop
  `harpsichord` unter `modelled_instruments`, Muster *Techniques*.
- **Blech:** im Rechtsklick auf eine Note **Fall** (↘, der Ton fällt am Ende ab), **Doit** (↗, er
  steigt), **Growl** (Gr, mit der Stimme gebrummt), dazu die gebundenen Noten; die Spuren **mute**
  (der Dämpfer, mit seinem Namen) und **wah** (die Hand am Dämpfer, 1 offen … 0 zu), die Zeile **Atem** und die
  Spuren **Atem** und **Lunge**.
- **Rohrblattinstrumente** (NEU in 1.233.0; Kern `reedPipe`): **Klarinette**, **Sopran-**, **Alt-** und **Tenorsaxophon**, **Oboe** und **Fagott**, in der Palette unter Bläser. Sie spielen einstimmig. Im Rechtsklick auf eine Note stehen **Zunge und Klang** (**Staccato**, **Slap**, **Flatterzunge**, **Subtone**), **Triller** (Halbton oder Ganzton darüber, **Triller bearbeiten...** für Tempo und Beginn), **Fall**, **Doit**, **Growl** und die gebundenen Noten. Noten außerhalb des Umfangs bleiben stumm; der MIDI-Import nimmt für eine solche Stimme das Synth-Saxophon.
- **Flöten und Pfeifenorgel** (NEU in 1.235.0; Kern `jetPipe`): **Querflöte** (C4–C7), **Altflöte** (G3–G6) und **Shakuhachi** (D4–D6) in der Palette unter Bläser, die **Pfeifenorgel** (C2–C7) unter Tasten.
  - Die Flöten spielen einstimmig. Im Rechtsklick auf eine Note stehen **Staccato**, **Flatterzunge**, **Triller**, **Fall**, **Doit** und die gebundenen Noten. An der Shakuhachi senkt und hebt die Spur **head** den Kopf: −2 Halbtöne (*meri*: tiefer, leiser, dunkler) bis +½ (*kari*).
  - Die Pfeifenorgel ist ein einzelnes Register und spielt Akkorde. Jede Pfeife hat festen Wind: Die Stärke der Note ändert nur den Pegel. **swell** öffnet und schließt den Schwellkasten, **tremulant** schaltet den Tremulanten, beide für alle Pfeifen des Musters.
  - **Kurze Noten klingen leise:** Ein Flötenton braucht Zeit, bis er steht. Gestoßene Noten unter etwa einer halben Sekunde sind deutlich leiser, unter einer Achtelsekunde oft kaum zu hören, am stärksten in der Tiefe; schnelle Läufe deshalb binden (**Legato**). Die tiefsten Orgelpfeifen brauchen bis zwei Sekunden.
  - Noten außerhalb des Umfangs bleiben stumm; der MIDI-Import nimmt für eine solche Stimme den früheren Klang.
  - Die früheren Klänge „Querflöte“, „Altflöte“ und „Shakuhachi“ heißen jetzt **Synth-Flöte**, **Altflöte (Aufnahme)** und **Shakuhachi (Aufnahme)** und klingen wie vorher. Die Klänge **Orgel** und **House-Orgel** bleiben.
- **Streichinstrumente** (NEU in 1.224.0; Kern `bowedString`): **Violine**, **Viola** und **Cello** (NEU in 1.227.0), in der Palette unter
  Pads und Streicher. Eine leere Saite klingt nach dem Strich frei aus, am Cello bis zu einer halben Minute; die nächste Note auf derselben Saite beendet sie.
  Dazu als Gruppen zu acht Spielern das **Violinen-Ensemble**, das **Violen-Ensemble** und das **Cello-Ensemble** (NEU in 1.228.0):
  jeder Spieler mit eigener Stimmung, eigenem Einsatz und eigenem Vibrato; einen Akkord teilen sie unter sich auf.
  - Die Spur **Bogen** liegt über den Noten, dort, wo Saiteninstrumente die Spur Strum haben: je Strich ein Zeichen,
    **⊓** Abstrich oder **V** Aufstrich, und eine Linie über seine Dauer. Die Striche wechseln von selbst; ein Klick auf
    einen Strich setzt ihn der Reihe nach auf *Im Wechsel*, *Abwärts*, *Aufwärts*. Ab- und Aufstrich klingen noch nicht
    verschieden.
  - Im Rechtsklick auf eine Note: **Strichart** (*Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato* mit der Taste **P**),
    **An die vorige binden** (*Neuer Strich*, *Legato* **L**, *Slide* **S**), **Strich** und **Saite**. An der Note stehen
    die Kürzel **Sp**, **Tr**, **CL**, **Pz** und die Nummer der Saite; ein senkrechter Strich zeigt, wo der Bogen in einer langen
    Note wechselt.
  - Zwei Töne auf benachbarten Saiten klingen zusammen. Drei und vier werden gebrochen: erst die tiefen, dann die zwei
    hohen. Was ein Bogen nicht kann, trägt ein rotes **„!“** und klingt trotzdem; der Tooltip sagt den Grund.
  - Die Spuren **contact** (*Tasto*, *Ord.*, *Pont.*: wo der Bogen streicht) und **mute** (der Dämpfer) sind Stufen;
    dazu Expression, Vibrato und Pitch.
  - **Ensemble** (NEU in 1.225.0): Am Kasten *Kern* steht zuoberst die Gruppe **Ensemble**. **Spieler** 1 ist das
    Soloinstrument; ab 2 bis höchstens 16 wird jeder Spieler für sich gerechnet und spielt etwas anders: Stimmung, Einsatz, Tempo und
    Breite des Vibratos streuen so weit, wie die vier Regler darunter sagen. Einsätze liegen bis 0,1 s vor und nach dem Schlag.
    Die Rechenzeit wächst mit der Zahl der Spieler. Einen Akkord teilen sie sich, nichts wird gebrochen.
  - Der Kasten *Korpus* nimmt mit **+ Korpus hinzufügen** bis zu acht Körper, die Spieler verteilen sich reihum darauf. Daneben steht, wie
    viele Spieler ihn haben und ob er **Abgeglichen** oder **Geändert** ist; **Neu abgleichen** rechnet nur, was nicht mehr passt.
  - Im Instrument-Creator lässt sich am Kasten *Kern* sonst nur die Gruppe **Spielweise** ändern: Bogenlänge, Zeit des *Slide*,
    Abstand von *Tasto* und *Ponticello*, Masse des Dämpfers, Anteil des *Spiccato* an der Saite, Tempo von Tremolo und
    Vibrato. **Vorgaben** setzt sie auf die Werte des Instruments zurück. *Tasto*, Dämpfer und *Spiccato* sind auf ihre Werte
    abgeglichen, ebenso alles auf den **Korpus**: Nach einer Änderung steht dort **Neu abgleichen**, das je nach Umfang Minuten dauert.
    **Spielen als** bietet *Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato*, *Legato* und *Slide*.
  - Noch nicht wie am Vorbild (Stand 1.231.0): Das *Tremolo* klingt am Cello um F3 etwas zu tief (gemessen 17 Cent). *Col legno* ist viel
    leiser als *Arco*, an der Violine rund 30 dB. *Tasto* und *Ponticello* sind je nach Ton deutlich oder kaum zu hören.
- **Trommeln** spielen im **Drum-Editor** und in **Kits**: die Spielweise (Schlag, Wirbel, Teppich,
  Tonhöhe) gehört zur Drum-Spur bzw. Kit-Rolle und steht in der Datei unter `coreTracks`
  (`{"stroke": 3}` ist der Randschlag); im Drum-Editor ist sie noch nicht einstellbar. Das Kit
  **Modellierte Drums** spielt die Trommeln mit Kern.

**Ganze Stücke.** Unter `asset\loop\modelled_instruments\full` liegen Stücke, die die
gerechneten Instrumente über ihre ganze Länge spielen, mit Begleitung und mit dem Tempoverlauf
des Stücks: Chopin (Ballade op. 23, Étude op. 10 Nr. 4, Nocturne cis-Moll und Nocturne op. 9 Nr. 2,
Préludes op. 28 Nr. 4 und 15) und Joplin (*Maple Leaf Rag*, *The Entertainer*) am Flügel und am
Honky-tonk-Klavier, Fauré (Impromptu op. 86) an der Harfe, Tárrega (*Capricho árabe*) an der Gitarre
in D, ein Nihâvend-Peşrev und eine *Touchia* an der Oud, Arban (*Fantaisie brillante*) an der
Trompete, Guilmant (*Morceau symphonique*) an der Posaune, beide mit Klavier, ein Kühreihen der
Appenzeller am Alphorn mit Gitarre und Klavier und Mozart (*Eine kleine Nachtmusik* KV 525,
vier Sätze, je ein Loop) an den Gruppen der Streicher (NEU in 1.232.0) sowie das Trio KV 498
(„Kegelstatt“, drei Sätze, je ein Loop) an Klarinette, Bratsche und Flügel (NEU in 1.234.0) und das Flötenquartett KV 285
(drei Sätze, je ein Loop) an Querflöte, Violine, Bratsche und Cello (NEU in 1.236.0). Sie rechnen beim Öffnen eine Weile (der Fauré am
längsten); danach spielen sie aus dem Speicher.

**Rechenzeit.** Ein Ton mit Kern wird beim Öffnen des Loops einmal gerechnet und dann gespielt wie
ein Sample (siehe „Die Töne werden vorbereitet“). Ein Kern ist rechnerisch teurer als eine
Schicht; Loops mit vielen langen Tönen brauchen deshalb länger, bis **Abspielen** startet.

### Akkorde: das Fenster Akkorde

NEU in 1.191.0. **Akkorde...** im Instrument-Editor öffnet ein eigenes Fenster mit Akkorden für das Muster, das der Editor zeigt. Ein Akkord setzt nur Noten: danach sind es gewöhnliche Noten in Piano-Roll und Tab-Linien, das Muster merkt sich nicht, woher sie kamen.

Bei einem **Saiteninstrument** sind es **Griffbilder** — nur die zur Stimmung des Instruments (ein Kapodaster zählt nicht). Für Gitarre in Standardstimmung und Ukulele stammen sie aus der Sammlung *chords-db* (D. Rubert, MIT; alle Lagen je Akkord), für Drop D, die Bässe und die Violine sind sie nach einer festen Regel gerechnet: nur Töne des Akkords, der Grundton unten, höchstens vier Bünde. Bei einem Instrument **ohne Saiten** sind es **Voicings**: die Töne über dem tiefsten, in Grundstellung, Umkehrungen, weiter Lage und Drop 2.

| Element | Wirkung |
|---|---|
| **Für:** | Instrument und Muster, für die das Fenster wählt; bei Saiten die Stimmung und der Kapodaster |
| **Suche**, **Typ** | Sucht in allen Akkorden (Name, Art, Lage — etwa „Cm7“, „sus“, „C/E“, „drop 2“), gleich welcher Ordner links gewählt ist; Typ zeigt nur eine Art |
| Ordner links | **★ Favoriten**, **Zuletzt verwendet**, die zwölf Grundtöne mit ihren Arten und Zahlen, **Eigene Akkorde** |
| Die Galerie | Je Lage ein kleines Bild unter Köpfen nach Art („C major · 4“): ein Griffbild (Saiten senkrecht, oben der Sattel oder links der erste Bund, × nicht gespielt, ○ leer) oder eine kleine Klaviatur. Darunter das Symbol (bei einer Umkehrung mit dem Bass, „C/E“) und die Lage (**offen**, **Bd 5**; **Grund**, **1. Umk.**, **offen**, **Drop 2**). Ein **Klick** wählt und spielt an, ein **Doppelklick** setzt an die **Einfügemarke** (Shift+Klick in die Zeile mit den Taktnummern), ein Bild auf die **Tab-Linien** oder die **Piano-Roll** ziehen setzt es dort |
| Unten das gewählte groß | Mit den Fingern; Titel, Lage und die Töne. **gerechnet**: von einer Regel gerechnet, nicht aus der Sammlung. **ungewöhnlich: … nicht in …**: diese Lage aus der Sammlung spielt Töne, die nicht zu ihrer Art gehören — sie steht so in der Quelle |
| **Verschieben −1 Bund / +1 Bund** | Verschiebt das Griffbild auf dem Hals; jeder gegriffene Bund wandert mit, eine leere Saite wird mitgegriffen |
| **Tiefste Note**, **−8va / +8va** | Bei Voicings: wo der tiefste Ton liegt (zuerst in der Oktave 3, bei einem Bass in der Oktave 2), um eine Oktave tiefer oder höher |
| **↓ ↑ ↓↑ =** | Bei Griffbildern: wie angespielt wird — **Abwärts**, **Aufwärts**, **Ab und auf** (eine halbe Zählzeit später zurück) oder **Zusammen**, mit der Streuung des Musters. Die Wahl bleibt für die nächsten Klicks und über einen Neustart. Am Eingefügten ändert sie nichts: die Richtung kommt aus der Spur Strum |
| **Abspielen** | Bei Voicings: alle Töne zugleich |
| **★**, **Einsetzen** | Favorit (die gezeigte Lage); an der Einfügemarke einsetzen |
| **Neu...**, **Bearbeiten...**, **Duplizieren**, **Löschen** | Eigene Akkorde (unten) |

**Wie eingesetzt wird.** Ein Griffbild setzt jede Note auf ihre Saite, einen Schritt lang wie eine getippte Zahl. Was am selben Schritt auf einer seiner Saiten liegt oder einen seiner Töne spielt, weicht; anderes bleibt. Ein Voicing liegt mit **Einsetzen** dort, wo **Tiefste Note** sagt; auf die Piano-Roll gezogen landet sein tiefster Ton auf der Zeile, auf der du es loslässt. Ein Schritt für Rückgängig; Ctrl+Z und Ctrl+Y gehen auch im Fenster.

**Eigene Akkorde.** **Neu...** öffnet den Dialog **Akkord bearbeiten** mit einem leeren Griffbild der Stimmung (bei Voicings mit einer Klaviatur), **Bearbeiten...** mit der gewählten Lage, so wie sie gerade verschoben ist. Eine Vorlage wird dabei zu einer eigenen Kopie; ein eigener Akkord wird ersetzt. **Duplizieren** legt eine Kopie ohne Dialog an („c_2“), **Löschen** löscht einen eigenen nach Rückfrage. Eigene Akkorde liegen im Benutzerordner unter `chords`, erscheinen unter **Eigene Akkorde** und kommen mit **Export data** mit.

| Im Dialog Akkord bearbeiten | Wirkung |
|---|---|
| Klick auf einen Bund | Setzt den Punkt der Saite dorthin; derselbe Bund nimmt ihn weg (die Saite spielt dann nicht) |
| Klick über dem Sattel | ○ leer ↔ × nicht gespielt |
| Rechtsklick auf einen Punkt | **Finger 1–4** oder **Kein Finger** |
| Einen Punkt über andere Saiten ziehen | Ein **Barré** auf seinem Bund: jede Saite dazwischen, die tiefer liegt, leer ist oder nicht spielt, kommt darunter |
| **Erster Bund** ‹ › | Ab welchem Bund das Griffbrett gezeigt wird (fünf Bünde) |
| Klick auf eine Taste | Bei Voicings: setzt den Ton oder nimmt ihn weg; **Klaviatur ab** ‹ › verschiebt die Klaviatur (drei Oktaven) |
| **Titel**, **Grundton**, **Typ**, **Beschreibung** | So steht der Akkord in der Galerie; Typ nach den Arten der Vorlagen oder frei |
| **klingt wie: …**, **Name übernehmen** | Wie die gesetzten Töne klingen; Name übernehmen setzt Grundton, Typ und Titel danach. Ohne passende Art kein Vorschlag |
| **Speichern**, **Abbrechen**, Ctrl+Z / Ctrl+Y | Spielt keine Saite (kein Ton), sagt ein Hinweis, warum nicht gespeichert wird |

### Tondateien im Loop: Wave-Clips

NEU in 1.206.0. Neben Drumkit und Instrument kann ein Clip eine **Tondatei** spielen — Gesang,
eine Gitarre, eine fertige Aufnahme. Ein solcher Clip heißt **Wave-Clip**, seine Basis
**Wave-Muster**. Er trägt Effekte und die Kurve Expression wie jeder Clip, wiederholt sich und
lässt sich kopieren; die Datei selbst wird nie verändert — Ausschnitt, Lautstärke, Tempo und
Tonhöhe stehen im Muster.

**Anlegen** (Rechtsklick auf eine freie Stelle im Kanal; grau, wenn dort kein Takt frei ist):

| Eintrag | Wirkung |
|---|---|
| **Neuer Wave-Clip...** | Wählt eine Datei (WAV, MP3, FLAC, OGG). Liegt sie nicht schon unter *Eigene Samples*, fragt LumiViz: „Wo soll … aufbewahrt werden?“ — **Datei in „Eigene Samples“ kopieren (empfohlen)** (die Kopie geht mit einem Export mit und bleibt, wenn das Original wandert) oder **Dort verwenden, wo sie liegt**; mit **Nicht mehr fragen** gilt die Wahl künftig (umzustellen in Einstellungen → Panels). Die Basis heißt nach der Datei, der Clip ist so viele Takte lang, wie die Datei beim Tempo des Loops dauert, aufgerundet. Reicht der Platz nicht, kommt er in einen neuen Kanal |
| **Wave-Clip aufnehmen...** | Öffnet das Fenster **Wave-Clip aufnehmen** und nimmt direkt in einen Wave-Clip auf — siehe unten |

**Auf der Achse** zeigt ein Wave-Clip seine Wellenform, in jeder Wiederholung. Rechts stehen
Marken: **~** (Tempo folgen ist an), **♪** (die Spur Autotune hat Zielnoten), **Quelle geändert**
(nach *Bounce*: das ursprüngliche Muster wurde seither geändert). **Basis bearbeiten** oder ein
Doppelklick öffnen den **Wave editor**.

#### Der Wave editor

Ein Fenster wie Drum- und Instrument-Editor; was du änderst, nimmt **Ctrl+Z** zurück. Von oben nach
unten:

| Zeile | Elemente |
|---|---|
| Kopf | **Basis** mit „· von n Clips verwendet“, **Einpassen** (das ganze Muster in der Breite), **Takte** (1 bis 512 — jede Wiederholung beginnt den Ausschnitt neu), **Muster abspielen** (nur dieses Muster, im Kreis; dann **Stopp**), **FX** (die Effekte des Clips beim Anspielen — derselbe Schalter wie in der Achse), **Spitze** |
| **Datei** | Name und Angaben der Datei („3.20 s · 44100 Hz · stereo“, sonst „nicht gefunden“ oder „nicht gelesen“). **Durchsuchen...** wählt eine andere Datei (mit derselben Frage wie oben). **Aufnehmen...** nimmt neu auf (Fenster *Wave-Clip aufnehmen*, unten; Start am ersten Clip des Musters, Länge das Muster) — die Aufnahme ersetzt die Datei. **Sample bearbeiten...** öffnet ein eigenes Sample im Fenster *Sample aufnehmen* (nur für *Eigene Samples*, bis 30 s). **Gain** (−60 bis +24 dB), **Einblenden** und **Ausblenden** (0 bis 10 000 ms) wirken am Anfang und Ende dessen, was zu hören ist |
| Tempo | **Referenztempo**: in welchem Tempo die Datei gespielt wurde (beim Einfügen das des Loops). **Auf Loop-Tempo setzen** übernimmt das jetzige Tempo des Loops. **Tempo folgen** (Vorgabe aus): dehnt die Datei vom Bezugstempo auf das Tempo des Loops, **ohne die Tonhöhe zu ändern**; daneben steht, wie viel schneller sie dann spielt („spielt eingeschaltet 1.25× so schnell“). Aus spielt die Datei, wie sie aufgenommen ist. **Pitch-Verfahren**: **Allgemein** für jedes Material, **Stimme** für eine einzelne Stimme — sie behält die Klangfarbe (Formanten), wenn die Tonhöhe sich ändert |
| Raster | Grau „Raster des Loops: …“ — eingestellt im Panel Loop. Ein Wave-Muster hat keinen Swing-Versatz |
| Fläche | Über einem Taktlineal (ein Klick: dort beginnt *Muster abspielen*) die Spuren **Expression** und **Pitch**, darunter die **Welle**, unten die Spur **Autotune** |
| Autotune-Zeile | **Tonart** und Skala (**Chromatisch**, **Dur**, **Moll**), **Noten erkennen**, **Stärke** (0 bis 100 %), **Tempo** (0 bis 500 ms), **Nur gewählter Abschnitt**, **Stimme verwenden** |

**Die Welle:** hell ist der **Ausschnitt** der Datei, grau, was außerhalb liegt, schraffiert, was
über das Muster hinausreicht — beides ist nicht zu hören. Die **Griffe** oben an den Kanten setzen
Anfang und Ende des Ausschnitts (in Sekunden der Datei; der Ton bleibt dabei an seiner Stelle). In
die Welle fassen und ziehen **verschiebt** sie in Schritten, mit **Shift** in Bruchteilen — auch vor
den Anfang des Musters (ein Auftakt ist ab dem Musteranfang zu hören). Was über das Ende des
Musters reicht, wird dort abgeblendet. **Ctrl+Mausrad** zoomt.

**Expression und Pitch** wie im Instrument-Editor: ein Klick setzt einen Punkt (Expression auf dem
Schritt, Pitch in ganzen Halbtönen; **Shift**: Hundertstel, **Alt**: frei), Ziehen verschiebt,
Doppelklick löscht, Rechtsklick → **Spur leeren**. Pitch zeigt ±12 Halbtöne.

**Autotune** zieht die gesungene Tonhöhe auf **Zielnoten**. Sobald die Datei gemessen ist („Tonhöhe
wird gemessen...“, je Datei einmal, gemerkt), zeigt die Spur gestrichelt die gesungene Tonhöhe und orange die
korrigierte.

- **Noten erkennen** schlägt Zielnoten vor: auf den Tönen der gewählten Tonart, aus dem, was gesungen
  ist. Es ersetzt die Noten im Ausschnitt — mit **Nur gewählter Abschnitt** nur unter der gewählten.
  Findet es durchgehend eine Stimme, steht „Eine Stimme gefunden — ‚Stimme‘ erhält ihre Formanten“, und
  **Stimme verwenden** stellt *Pitch-Verfahren* auf *Stimme*.
- Von Hand: auf freier Fläche **ziehen** legt eine Note an; eine Note ziehen verschiebt sie in Zeit
  und Halbtönen (**Shift**: in Cent), an der Kante ziehen kürzt sie, **Ctrl+Klick** teilt sie,
  Doppelklick oder **Entf** löscht sie. Rechtsklick: **Hier teilen**, **Mit nächster verbinden**, **Note
  löschen**, **Noten leeren**.
- **Stärke** sagt, wie weit die Tonhöhe zur Zielnote gezogen wird, **Tempo**, wie schnell sie
  dort ankommt — 0 springt (der bekannte harte Autotune-Klang). Ist eine Note gewählt, gelten die
  Werte für sie, sonst für neue Noten.
- Ohne Zielnote klingt die Stimme, wie sie gesungen ist. Findet die Messung nichts Gesungenes —
  etwa bei Beatbox oder Sprache —, steht „Keine gesungene Tonhöhe in diesem Abschnitt — Autotune braucht
  eine einzelne Singstimme (kein Beatboxen, keine Sprache)“, und *Noten erkennen* ersetzt nichts.

Die Rechnung läuft im Hintergrund wie bei den Tönen der Instrumente: während eine neue Fassung
gerechnet wird, spielt die bisherige; beim ersten Öffnen steht „Töne werden vorbereitet… n / m“.

#### Aufnehmen: Wave-Clip aufnehmen

Rechtsklick auf einen freien Takt → **Wave-Clip aufnehmen...** (oder **Aufnehmen...** im Wave editor).
Das Fenster **Wave-Clip aufnehmen**:

| Element | Wirkung |
|---|---|
| **Eingang**, **Pegel** | Woher die Aufnahme kommt (gemerkt) und ihr Pegel. Darunter der Hinweis: ohne Kopfhörer hört das Mikrofon die Lautsprecher mit — dann **nichts** mitspielen lassen |
| **Beginnt bei Takt** | Der Takt, an dem die Aufnahme liegt (der angeklickte) |
| **Einzählen** | **keine**, **1 Takt** (Vorgabe), **2 Takte** |
| **Länge** | **bis Stopp** (Vorgabe — Stopp beendet am Ende des Takts) oder eine feste Zahl Takte |
| **Beim Aufnehmen abspielen** | **Nichts — sofort aufnehmen** (Vorgabe): Aufnehmen nimmt sofort auf wie ein Sample, nichts spielt; die Leuchte zählt still ein, die Aufnahme beginnt auf der Eins von *Beginnt bei Takt*. **Nur Klick** und **Loop und Klick** (mit Kopfhörern): der Loop zählt ein, die Aufnahme sitzt genau im Takt, die Latenz wird abgezogen |
| **Latenz**, **Latenz messen...** | Wie spät ein Ton ankommt, je Paar aus Ein- und Ausgang gemerkt. *Latenz messen* spielt fünf Klicks und findet sie am Eingang wieder (etwa „Ergebnis: 38 ms (5 von 5 Klicks gefunden, Streuung 1 ms)“), **Verwenden** übernimmt den Wert. Bei *Nichts* grau |
| Leuchte und Streifen | Die Leuchte blinkt auf jedem Schlag, hell auf der Eins; der Streifen sagt, was gerade geschieht („Einzählen…“, „Aufnahme Takt 3“, „endet am Ende des Takts“) |
| **● Aufnehmen**, **Stopp** | Bis 600 s |
| Bild, **▶ Abspielen**, **Wiederholen**, Griffe | Wie bei *Sample aufnehmen*. Bei *Nichts* sind **Stille an beiden Enden abschneiden** (schneidet hier nur hinten, damit der Einsatz auf der Eins bleibt) und **Pegel normalisieren** zu haben |
| **Take behalten**, **Verwerfen**, **Abbrechen** | *Take behalten* legt die Aufnahme als eigenes Sample „Take n“ ab und setzt den Wave-Clip an *Beginnt bei Takt* (bei *Nichts* auf ganze Takte aufgerundet), mit Ctrl+Z zurückzunehmen; *Verwerfen* verwirft sie für einen neuen Versuch |

Nicht ausgeglichen ist bei *Nichts* die Verzögerung des Eingangs: die Leuchte zeigt den Stand der
Aufnahme, um so viel liegt ein Einsatz im Take etwas spät.

#### Bounce: einen Clip in eine Tondatei verwandeln

Rechtsklick auf einen Drum- oder Instrument-Clip → **Bounce in Wave-Clip** (hinter *Clip einfrieren*):
LumiViz rechnet den Clip wie *Audio exportieren...* — mit allen Wiederholungen, Effekten, der Kurve am
Clip und dem Nachklang bis unter −96 dB, aber nicht über den Anfang des nächsten Clips im Kanal
hinaus — und legt die Datei als eigenes Sample „<Muster> bounce“ ab. Der Clip wird **an seinem
Ort** ersetzt: ein Wave-Clip mit einer Wiederholung, ohne Effekte und Kurve (beides ist
eingerechnet), Bezugstempo = Tempo des Loops, *Tempo folgen* aus. Das ursprüngliche Muster bleibt im
Loop. Die Zeile des Panels zeigt etwa „Bounce von Keys, Takt 1 … 40 %“.

Der neue Clip merkt sich seine **Herkunft**. Ändert sich das ursprüngliche Muster, trägt er
**Quelle geändert**; im Menü stehen dann:

- **Bounce wiederholen** — rechnet neu, mit einer neuen Datei (Ctrl+Z holt die alte zurück);
- **Zurück zur Quelle** — setzt den ursprünglichen Clip mit Wiederholungen, Effekten und Kurve
  zurück, mit dem **jetzigen** Stand des Musters.

Ändert sich der Clip, während er gerechnet wird, ersetzt Bounce nichts; die Berichtzeile des Panels
sagt „Der Clip wurde während des Bounce geändert — nichts wurde ersetzt“.

#### Was mit Wave-Clips mitgeht

- **Audio exportieren**, **Clip einfrieren**, der Loop im **Composer**: Wave-Clips klingen dort wie im Panel.
- **Weitergeben** und **Exportieren...** der eigenen Daten nehmen die Tondateien als Samples mit (eigene
  unter *Eigene Samples*). `.lvpattern`, `.lvclip` und `.lvtrack` nennen sie nur beim Namen, wie
  Instrumente und Kits.
- Ein LumiViz vor Session 169 kennt Wave-Muster nicht: es lässt sie mit ihren Clips weg und sagt
  es im Bericht.

### Beispiele

Unter `asset\loop` liegen Loops zum Laden über **Laden** oder den Audio-Browser:

| Datei | Was sie zeigt |
|---|---|
| `drums_demo.lvloop` | Das Drumkit |
| `instrument_demo.lvloop` | Klavier, Synth-Streicher, Synth-Violine, Gitarre, Bass |
| `house_demo.lvloop` | Die sieben Instrumente für House |
| `effects_demo.lvloop` | Dasselbe mit Effekten an fünf Clips: Hall auf dem letzten Schlagzeug-Clip und den Stabs, Echo auf Klavier und Arpeggio, Verzerrung auf dem Acid-Bass — zum Vergleich mit `house_demo` |
| `bells_demo.lvloop` | Glocke, Kalimba, Marimba, Quinten-Pad |
| `synthwave_demo.lvloop` | Super Saw, Blech, Tine-Piano |
| `rock_demo.lvloop` | Overdrive-Gitarre, Growl-Bass, Orgel, Lead |
| `strange_demo.lvloop` | Die ungewöhnlichen: Kaputtes Radio, Sirene, Alien-Chor, Kaskade, Growl-Bass |
| `ambient_demo.lvloop` | Ohne Schlagzeug: Rückwärts-Schweller, Geist, Quinten-Pad, Synth-Flöte, Glocke, Kaskade |
| `jazz_guitar_demo.lvloop` | NEU in 1.189.0. Jazzgitarre auf Zwei und Vier, Fingerbass in Vierteln (ii-V-I) |
| `ukulele_demo.lvloop` | NEU. Ukulele in Achteln, Piezo-Gitarre, Fingerbass |
| `drop_d_demo.lvloop` | NEU. Drop-D-Gitarre mit Powerchords auf der leeren D-Saite, Fingerbass |
| `pizzicato_demo.lvloop` | NEU. Zwei Pizzicato-Violinen und Fingerbass |
| `modelled_instruments\flutes_demo.lvloop` | NEU in 1.235.0. Die gerechneten Flöten: vier Takte Quer- und Altflöte, vier Takte Shakuhachi, darunter die Pfeifenorgel mit Schweller und Tremulant |
| `modelled_instruments\woodwinds_demo.lvloop` | NEU in 1.233.0. Die gerechneten Rohrblattinstrumente: vier Takte Oboe, Klarinette und Fagott, vier Takte die drei Saxophone |
| `modelled_instruments\bowed_strings_demo.lvloop` | NEU in 1.229.0. Die gerechneten Streicher: vier Takte Violine, Viola und Cello solo, vier Takte die drei Ensembles |
| `strum_demo.lvloop` | NEU in 1.190.0. Gitarre in Achteln, ab-ab-auf-auf-ab-auf (die Ups treffen nur die oberen Saiten); im vierten Takt ein Akkord **Zusammen** und ein langsam gebrochener Schluss (Streuung 40 ms) |
| `palm_mute_demo.lvloop` | NEU in 1.190.0. Drop-D-Gitarre und Fingerbass in gedämpften Achteln, nur Downstrokes, die Eins offen; der Schlussakkord mit **Let ring** |
| `harmonics_demo.lvloop` | NEU in 1.190.0. Clean-Gitarre mit natürlichen Flageoletts am 12., 7. und 5. Bund, darunter die Nylongitarre mit einem Arpeggio und **Let ring** |
| `tapping_demo.lvloop` | NEU in 1.190.0. Overdrive-Gitarre: derselbe Lauf auf der hohen E-Saite, zwei Takte getippt, zwei gezupft |
| `tabs_demo.lvloop` | NEU in 1.191.0. Blues in A: Gitarre mit Griffbildern aus dem Fenster Akkorde (A7, D7, E7), Overdrive-Gitarre mit **Hammer-on**, **Pull-off**, **Slide**, **Bend** und **Bend und zurück** — die Saiten sind gesetzt, die Tab-Linien zeigen die Bünde; Fingerbass |
| `voicings_demo.lvloop` | NEU in 1.191.0. ii-V-I in C auf dem Tine-Piano aus Voicings: Dm7, G7 in der zweiten Umkehrung, Cmaj7 und Am7 in der ersten — der tiefste Ton bleibt nah beieinander; Runder Bass |
| `lanes_demo.lvloop` | NEU in 1.197.0. „Slow Swell", die **Spuren über der Zeit**: das Klavier mit kurzen Akkorden, die das **Sustain**-Pedal hält (je Takt gewechselt); das Warme Pad mit zwei Bogen **Expression** und einer **Kurve am Clip**, die über zwei Takte einblendet; der Lead mit wachsendem **Vibrato** in den langen Tönen, **Pitch** zieht den ersten an und lässt den letzten fallen; die Clean-Gitarre mit Volume-Swells über den Tonabnehmer; der Runde Bass fällt am Ende (die Spur will fünf Halbtöne, *Pitch-Bereich* lässt zwei) |

Im Unterordner `asset\loop\vergleich` (NEU in 1.189.0) liegen fünf Vergleiche: Bossa,
Funk, Disco, Rock und Gitarre je zweimal hintereinander — zuerst mit den Instrumenten
„(alt)“, dann mit den neuen Saiten. Die übrigen Spuren spielen beide Male gleich.

Im Unterordner `asset\loop\genres` liegen neunzehn Beispiele nach Genre —
gerechnet, nicht nach Gehör eingestellt:

| Datei | Titel | Genre | BPM | Was spielt |
|---|---|---|---|---|
| `trance_uplifting.lvloop` | Sunrise | Trance | 138 | 32 Takte mit Breakdown und Wirbel: Rolling-Bass auf den Offbeats, Trance-Pluck in Sechzehnteln, gegatete Super-Saw-Akkorde, Warmes Pad, Trance-Lead |
| `trance_acid.lvloop` | Acid line | Acid Trance | 140 | Acid-Bass in Sechzehnteln, Rolling-Bass, Hoover, Sirene als Steigerung |
| `trance_psy.lvloop` | Full on | Psytrance | 145 | Bass auf den drei Sechzehnteln nach jeder Kick, phrygische Linie, Kaputtes Radio, Alien-Chor, Kaskade |
| `funk.lvloop` | Pocket | Funk | 104 | Slap-Bass, Clavinet, Gedämpfte Gitarre, Bläser-Einwürfe; leichter Swing |
| `disco.lvloop` | Mirror ball | Disco | 120 | Oktav-Bass, Clean-Gitarre, Tine-Piano, Streicher, Bläser-Melodie |
| `reggae.lvloop` | One drop | Reggae | 76 | Kick und Rim nur auf der Drei, Runder Bass, Gitarre auf Zwei und Vier, Orgel dazwischen, Bläser, eine Dub-Sirene |
| `ska.lvloop` | Rude step | Ska | 152 | Gitarre und Klavier auf jedem Offbeat, laufender Kontrabass, Bläser, Saxophon |
| `reggaeton.lvloop` | Dembow | Reggaeton | 94 | der Dembow-Rhythmus, 808-Bass, Nylongitarre, Steel Drum, Warmes Pad, Kuhglocke |
| `hiphop.lvloop` | Boom bap | Hip-Hop | 90 | Kontrabass, Tine-Piano mit Septakkorden, Vibraphon; starker Swing |
| `trap.lvloop` | Half time | Trap | 140 | Snare nur auf der Drei, Hi-Hat-Wirbel, 808-Bass, Glocke, Kalimba, Geist |
| `dnb.lvloop` | Roller | Drum and Bass | 174 | Breakbeat, Reese-Bass, Warmes Pad, Tine-Piano, Vibraphon |
| `techno.lvloop` | Warehouse | Techno | 130 | Rolling-Bass, Akkord-Stab, Kaputtes Radio, Hoover, Toms |
| `bossa.lvloop` | Praia | Bossa Nova | 132 | Clave über zwei Takte, Kontrabass, Nylongitarre, Synth-Flöte |
| `blues.lvloop` | Twelve bars | Blues | 96 | zwölf Takte in A im Dreier-Raster (drei Schritte je Schlag): Boogie auf Bass und Gitarre, Orgel, Saxophon |
| `waltz.lvloop` | Three steps | Jazz Waltz | 138 | drei Schläge je Takt: Kontrabass auf der Eins, Nylongitarre auf Zwei und Drei, Vibraphon, Synth-Flöte |
| `lofi.lvloop` | Rainy window | Lo-Fi | 78 | Tine-Piano mit Septakkorden, Runder Bass, Vibraphon, Kalimba; Swing |
| `synthpop.lvloop` | Neon heart | Synth-Pop | 118 | Bass in Achteln, Super Saw, Pluck-Arpeggio, Lead, Bläser-Motiv |
| `afrobeat.lvloop` | Lagos night | Afrobeat | 108 | Kuhglocke und Congas als Instrumente, Runder Bass, Clean-Gitarre, Orgel, Bläser |
| `metal.lvloop` | Iron road | Metal | 160 | Doppel-Kick in Sechzehnteln, Overdrive-Gitarre, Growl-Bass, Streicher, Solo in harmonisch Moll |

### Als WAV exportieren: Audio exportieren

Drei Wege führen zum Fenster **Audio exportieren**:

| Weg | Was in die Datei kommt |
|---|---|
| Panel Loop, Datei-Zeile → **Audio exportieren...** | Der **ganze Loop**, wie das Panel ihn spielt: mit Fadern, Kanal-Schaltern, der Lautstärke des Loops und dem **Limiter** (wenn er an ist) |
| Panel Loop, Rechtsklick auf **einen** Clip → **Audio exportieren...** | Nur **dieser Clip**, über alle seine Wiederholungen, mit seinen Effekten und der Kurve am Clip und mit dem **Nachklang** dahinter (ausklingende Töne, Echo, Hall) — **ohne** den Fader seines Kanals und **ohne** die Lautstärke des Loops. Die Datei ist darum meist lauter als das, was das Panel spielt. Bei mehreren markierten ist der Eintrag grau |
| Composer, Rechtsklick auf einen **Loop-Clip** → **Audio exportieren...** (auch ohne *Bearbeiten*) | Der Loop über **Versatz und Länge** dieses Clips, mit den Fadern und der Lautstärke des Loops — **ohne** Gain, Blenden und Pegelkurve des Clips und ohne den Limiter der Komposition. Die Datei endet, wo der Clip endet |

Im Fenster:

- **Clip** und **Enthält** sagen, was exportiert wird.
- **Datei:** ein Vorschlag im zuletzt benutzten Ordner — `<Loop>_<Basis>_bar<N>.wav` für einen
  Clip, `<Loop>.wav` für den ganzen Loop, `<Loop>_<m-ss>.wav` aus dem Composer. **Durchsuchen...**
  wählt den Ort. Gibt es die Datei schon, steht „Diese Datei ist schon da und wird ersetzt.“ da;
  fehlt die Endung, kommt `.wav` dazu.
- **Format:** **32 Bit Float** (Vorgabe — behält jeden Wert, auch über 0 dB, das Beste zum
  Weiterarbeiten), **24 Bit** oder **16 Bit (Dither)** (wie eine CD). Bei 24 und 16 Bit wird
  über 0 dB abgeschnitten.
- Nur beim ganzen Loop: **Ende** — **Nahtloser Loop** (Vorgabe: ein Durchlauf, wie er ab dem
  zweiten klingt, also schon mit dem Nachklang des vorigen; in einem anderen Programm wiederholt
  er sich ohne Lücke) oder **Mit Nachklang** (aus der Stille, hinten klingt es aus) — und **Durchläufe**,
  wie oft der Loop in der Datei spielt (1 bis 64).

**Exportieren** rechnet im Hintergrund: erst „Töne werden vorbereitet… n / m“ (Töne, die schon gerechnet
sind, kommen sofort aus dem Speicher, siehe „Die Töne werden vorbereitet“), dann „Rendern… n
%“. **Abbrechen** bricht ab, dann wird nichts geschrieben. Am Ende steht etwa „19.2 s exportiert (Nachklang
3.7 s) · 24 Bit · 4.8 MB“; wurde gekappt, sagt es eine gelbe Zeile („312 Werte über 0 dB wurden
abgeschnitten — 32 Bit Float behält sie“). **Im Ordner zeigen** öffnet den Ordner. Format, Ordner, Ende
und Durchläufe merkt sich das Fenster. Die Datei hat die Abtastrate, mit der LumiViz gerade spielt.

Ein Nachklang endet, wenn eine halbe Sekunde lang alles unter −96 dB bleibt, spätestens 30 s nach
dem Ende („Der Nachklang wurde nach 30 s abgeschnitten.“).

### Clips einfrieren: Freeze

Manche Clips brauchen viel Rechenzeit — viele Töne, lange Ausklänge, Saiten. Beim Öffnen eines
Loops wartet man dann, bis alle Töne gerechnet sind („Die Töne werden vorbereitet“). Ein
**eingefrorener** Clip wird einmal fertig gerechnet — mit seinen Effekten, der Kurve am Clip und dem
Nachklang — und spielt danach diese **Wellenform**: ohne Warten, ohne Rechnen beim Spielen. Fader
und Lautstärke des Loops wirken weiter live, ein Kanal, der aus ist, schweigt.

**Wo es sich lohnt:** Ein Clip, dessen Töne lange rechnen, trägt rechts (links vom „fx“) eine
**Sanduhr** mit der Zeit, etwa „⏳ 3.2 s“; auf einem schmalen Clip nur die Sanduhr. Der Tooltip sagt
mehr: „Diesen Clip zu rechnen kostet 3.2 s Arbeit (etwa 0.5 s Wartezeit auf 7 Threads) — Clip einfrieren,
damit er sofort startet“. Im Menü steht dann „Clip einfrieren (3.2 s Rechenzeit)“. Die Zeit ist die gemessene
Rechenzeit seiner Töne; vor dem ersten Rechnen steht keine Zahl da. Ab welcher Zeit die Sanduhr
erscheint, stellst du in Einstellungen → Panels → **Hinweis zum Einfrieren** ein (Vorgabe 1 s).

**Einfrieren:** Rechtsklick auf den Clip → **Clip einfrieren** (bei mehreren markierten „3 Clips
einfrieren“). Das Rechnen beginnt gleich, im Hintergrund; die Hinweiszeile des Panels zeigt „Clip 2 von 3
wird eingefroren … 40 %“, solange spielt der Clip live. **Ctrl+Z** nimmt das Einfrieren zurück.

**Die Marke** rechts auf dem Clip (an der Stelle der Sanduhr):

| Marke | Bedeutung |
|---|---|
| **❄ eingefroren** (Rahmen durchgezogen) | Der Clip spielt seine Wellenform |
| **wird gerechnet… 40 %** (gepunktet) | Er wird gerade eingefroren und spielt bis dahin live |
| **❄ eingefroren · geändert** (gestrichelt, matter) | Seit dem Einfrieren bearbeitet — er spielt live und wird beim nächsten **Speichern** neu eingefroren (im Hintergrund) |
| **❄ eingefroren · fehlt** | Die Wellenform fehlt (etwa von der Grenze geräumt) — sie wird neu gerechnet |

Auf einem schmalen Clip steht nur das Zeichen: die Flocke im Quadrat für *eingefroren*, die Flocke im
**Warndreieck** für *geändert* und *fehlt*, beim Rechnen die Prozent. Der Tooltip erklärt jede
Marke. Ein Rückgängig auf den eingefrorenen Stand gilt sofort — die Wellenform liegt noch.

**Auftauen:** Rechtsklick → **Clip auftauen** — der Clip spielt wieder live (mit Rückgängig). Die
Wellenform bleibt auf der Platte, bis die Grenze sie räumt.

**Wo die Wellenformen liegen:** im Benutzerordner unter `frozen`, je Clip eine WAV mit 32-bit float,
benannt nach einem Fingerabdruck des Clips (aus allem, was klingt). Gleiche Clips teilen eine Datei.
Grenze, Belegung und **Eingefrorene Clips leeren** stehen in Einstellungen → Panels → **Eingefrorene Clips** (§8). Sie
sind ein Speicher, kein Werk: jederzeit neu zu rechnen, deshalb nicht in *Exportieren...* der eigenen
Daten. Die `.lvloop` merkt sich am Clip nur, dass er eingefroren ist (`frozen`). Öffnest du sie auf
einem anderen Rechner, wird die Wellenform dort neu gerechnet — außer sie kam mit **Weitergeben** mit
(„Dinge weitergeben“). *Audio exportieren...* rechnet immer live.

### Muster, Clips und Spuren als Dateien

NEU in 1.204.0. Was du in einem Loop gebaut hast, lässt sich in einem anderen wieder einsetzen —
eine Basis, ein Clip oder eine ganze Spur. Die Dateien nennen ihr Instrument, Kit und ihre Samples
nur beim Namen, wie die `.lvloop` selbst; um sie samt eigenen Instrumenten weiterzugeben, gibt es
**Weitergeben** (unten).

| Datei | Was darin ist | Exportieren | Einsetzen |
|---|---|---|---|
| `.lvpattern` | eine Basis: alles, was der Drum- oder Instrument-Editor bearbeitet (Spuren, Noten, Akkord-Einträge, Strum, Spuren über der Zeit, Stimmen), dazu ihr Kit oder Instrument beim Namen | Rechtsklick auf einen Clip → **Muster exportieren...** | Rechtsklick auf eine freie Stelle im Kanal → **Muster importieren...**: ein Clip mit einer Wiederholung ab diesem Takt |
| `.lvclip` | ein Clip: seine Basis, die Wiederholungen, die Effekte samt Schalter *FX*, die Expression-Kurve | Rechtsklick auf einen Clip → **Clip exportieren...** | Rechtsklick auf eine freie Stelle im Kanal → **Clip importieren...**: ab diesem Takt |
| `.lvtrack` | eine Spur: der Kanal mit Name, an/aus und Fader, alle Clips an ihren Takten, alle ihre Basen | Rechtsklick auf den Kanalnamen → **Spur exportieren...** | Rechtsklick auf eine freie Stelle → **Spur importieren...**: ein neuer Kanal, die Clips an denselben Takten wie vorher |

- **Wo:** Der Dialog schlägt deinen Benutzerordner vor — `patterns` für Basen, `tracks` für Clips
  und Spuren —, speichern und laden kannst du überall. Ohne Endung hängt LumiViz sie an.
- **Kein Platz:** Reicht bei *Muster importieren...* oder *Clip importieren...* der Platz bis zum nächsten
  Clip nicht, kommt der Clip in einen neuen Kanal. Danach ist der eingesetzte Clip markiert.
- **Gleiche Namen:** Gibt es im Loop schon eine Basis gleichen Namens mit gleichem Inhalt, spielt
  der neue Clip sie mit. Mit anderem Inhalt heißt die eingesetzte `<Name>_2`.
- **Anderer Takt, anderes Raster:** Kommt die Datei aus einem Loop mit anderer Taktart oder
  anderen Schritten je Schlag, rechnet LumiViz sie nach **Schlägen** um: Noten bleiben genau, wo
  sie waren (zwischen zwei Schritten mit Versatz), Schläge eines Drum-Musters fallen auf den
  nächsten Schritt — fallen zwei auf einen, bleibt der lautere. Die Länge in Takten folgt aus den
  Schlägen. Eine Meldung nennt, was umgerechnet, umbenannt oder verschoben wurde und was fehlt.
- **Rückgängig:** Ein Import lässt sich mit **Ctrl+Z** zurücknehmen.
- Die Ordner `patterns` und `tracks` gehören zu den eigenen Daten (*Exportieren...* in den Einstellungen, §8:
  *Muster*, *Spuren und Clips*).

### MIDI-Dateien importieren

NEU in 1.215.0. Aus einer MIDI-Datei (`.mid`, `.midi`, `.rmi`) wird ein Loop, den du wie jeden anderen
bearbeitest: je Stimme der Datei ein Kanal mit einem Muster. Zwei Wege:

- **Als neuer Loop:** **Laden...** im Panel **Loop** und die MIDI-Datei wählen. Der Loop hat danach noch
  keine Datei — **Speichern** fragt nach dem Ort.
- **In den offenen Loop:** Rechtsklick auf eine freie Stelle der Achse → **MIDI-Spuren importieren...**. Die
  Spuren kommen als neue Kanäle dazu; **Ctrl+Z** nimmt sie zusammen wieder weg. Tempo, Taktart und
  Raster des Loops bleiben.

Vor dem Import zeigt ein Fenster, was in der Datei ist und was daraus wird:

| Element | Wirkung |
|---|---|
| Kopf | Dateiname, Takte, Dauer, Taktart, Tempo und wie oft es wechselt |
| Haken je Spur | Nur angehakte Spuren kommen mit; unten steht „4 von 5 Spuren“ |
| **▶** | Spielt die ersten vier Takte dieser Spur mit dem gewählten Instrument, ab dem Takt, in dem sie beginnt; **■** hält an. Läuft gerade der Loop, hält er dafür an. Führt der Composer den Ton, ist der Knopf gesperrt |
| Name, darunter klein | Was die Spur außer Noten mitbringt: *Sustain*, *Sostenuto*, *Expression*, *Pitch* — oder *Kanal 10*, das Schlagzeug |
| Auswahl rechts | Das Instrument, vorgeschlagen nach dem Programm der Datei (ohne Angabe Flügel). Für *String Ensemble 1* und *2* ist es das höchste Streicher-Ensemble, das alle Noten der Stimme spielt; geht das mit keinem, die Synth-Streicher (NEU in 1.228.0). **Durchsuchen...** ganz unten öffnet das Fenster **Instrumente**. Am Schlagzeug wählst du ein **Kit** |
| **Wie gespielt** / **Am Raster ausrichten** | Jede Note behält ihre genaue Zeit (mit Versatz am Schritt) — oder rückt auf den nächsten Schritt |
| **Schritte je Schlag** | Das Raster des neuen Loops; darunter steht, wie viele Noten darauf liegen. Vorgewählt ist eines, auf dem fast alle liegen, sonst 4. Bei eingespielten Stücken sind es wenige — das ist kein Fehler. Beim Import in einen offenen Loop gilt dessen Raster |
| **Beginn bei Takt** | Nur in einen offenen Loop: der Takt, an dem die Spuren beginnen; vorgewählt ist der, auf den du geklickt hast |
| Zeilen mit • | Was der Import anders macht als die Datei — bevor du **Importieren** drückst |

**Was mitkommt:** Noten mit Zeit, Länge und Stärke; das Tempo mit seinen Wechseln (Zeile **Tempo**, nur
bei einem neuen Loop); Sustain, Sostenuto, Expression und Pitch Bend auf die Spuren unter den Noten;
*Una corda* (Soft pedal) auf die Spur *Una corda*, wenn das Instrument sie hat (der Flügel; NEU in 1.217.0);
Volume auf den Fader, Pan auf das Muster. Hat LumiViz die Datei selbst geschrieben (**MIDI exportieren...**),
schlägt das Fenster dieselben Instrumente und Kits vor, die der Loop hatte. Das Schlagzeug wird ein Drum-Muster nach Rollen; seine
Schläge stehen immer auf Schritten. Ein Stück über 64 Takte teilt LumiViz in mehrere Muster, an einem
Taktstrich, über den möglichst wenig klingt.

**Was nicht:** Töne außerhalb A0 bis C8 bleiben weg. Wechselt die Taktart, gilt für die Taktstriche die
erste — die Töne klingen trotzdem zur richtigen Zeit. Wechselt eine Spur mittendrin das Instrument,
spielt eines durch. *Una corda* an einem Instrument ohne sie und *Modulation* übernimmt der Import
nicht. Fehlt dem Kit ein Klang, spielt ein verwandter. Das Fenster nennt jeden dieser Fälle mit der Zahl.

**Grenzen:** MIDI-Dateien im Format 2 (unabhängige Folgen) liest LumiViz nicht. Ist eine Datei
beschädigt, kommt, was bis zum Schaden lesbar ist. Live mit einem MIDI-Keyboard spielen geht noch nicht.

**Speichern:** Ein Loop aus einer MIDI-Datei hat noch keine Datei. **Speichern** und **Speichern unter...** schlagen
ihren Namen vor — aus `song.mid` wird `song.lvloop`, im Ordner, in dem du zuletzt einen Loop geladen
oder gespeichert hast. Trägt die Datei keinen Titel, wird ihr Name der Titel des Loops.

### Als MIDI exportieren

NEU in 1.217.0. Die Umkehrung des Imports: die Noten eines Loops als MIDI-Datei (`.mid`), etwa für ein
Notenprogramm oder einen anderen Sequencer.

- **Der ganze Loop:** **MIDI exportieren...** in der Datei-Zeile des Panels **Loop**, neben **Audio exportieren...**.
- **Ein Kanal:** Rechtsklick auf den Namen des Kanals → **Spur als MIDI exportieren...** (direkt unter
  **Spur exportieren...**).

Beide fragen gleich nach dem Ort, ohne eigenes Fenster. Vorgeschlagen wird der Name der Loop-Datei, sonst
der Titel, sonst der Name der MIDI-Datei, aus der der Loop kam, sonst *unbenannt* — für einen Kanal mit
dessen Namen dahinter („song - Bass.mid“) — im Ordner des letzten MIDI-Exports.

**Was in die Datei kommt:** je Kanal eine Spur mit seinem Namen, vorn eine mit Titel, Tempo und Taktart.
Jeder Kanal mit Noten hat einen eigenen MIDI-Kanal; Drum-Muster spielen auf Kanal 10, ihre Rollen auf
den Tasten nach General MIDI (Kick 36, Snare 38, Hat 42 …). Die Clips stehen mit allen Wiederholungen
da, jede Note zu der Zeit, zu der LumiViz sie spielt — mit Swing und Versatz. Ändert die Tempo-Spur
das Tempo gleitend, steht es je Schritt als eigener Wert. Dazu die Stärke jeder Note, Sustain,
Sostenuto, *Una corda*, Expression (Spur des Musters mal Kurve am Clip), Pitch Bend mit der
*Pitch-Bereich* des Instruments, der Fader als Volume, das Panorama als Pan und ein Programm nach
General MIDI. Jede Spur nennt außerdem ihr Instrument oder Kit beim Namen — liest LumiViz die Datei
wieder ein, sind dieselben vorgewählt.

**Was nicht:** Wave-Clips (MIDI trägt keinen Ton), die Effekte der Clips, Artikulationen, der Bend
einer Saite, Vibrato und andere Spuren, die MIDI nicht kennt. Ausgeschaltete Kanäle fehlen (ein
einzelner Kanal kommt auch ausgeschaltet). Haben mehr als 15 Kanäle Noten, teilen sich einige einen
MIDI-Kanal. Was weggelassen wurde, steht nach dem Schreiben in einer Meldung mit der Zahl.

### Dinge weitergeben

Ein Loop nennt seine Instrumente, Klänge und sein Kit, ein Instrument seine
Samples und Formen — gibst du nur die `.lvloop` weiter, fehlt dem anderen,
was du selbst gebaut hast. **Weitergeben...** packt ein Ding mit allem, was es
nennt, in **eine Datei**: `<name>.<art>.lvdata`, etwa `titan.lvloop.lvdata`.

- **Wo:** als letzter Knopf neben Speichern im Panel **Loop**, im
  **Instrument-Creator**, im Fenster **Kits**, in **Form bearbeiten** und in **Sample
  aufnehmen**; dazu **Datei → Datei weitergeben...** für eine Datei, die gerade nicht
  offen ist — auch für `.lvpattern`, `.lvclip` und `.lvtrack` (seit 1.204.0; beim Empfänger
  kommen sie in seine Ordner `patterns` und `tracks`). Weitergegeben wird die **gespeicherte** Fassung — mit ungespeicherten
  Änderungen fragt es nach (das Panel Loop bietet gleich das Speichern an).
  Mitgeliefertes hat keine eigene Datei: davon erst mit Speichern unter... eine Kopie
  machen.
- **Der Dialog Weitergeben** zeigt, was mitgeht: das Ding selbst, darunter je Art
  die Instrumente, Kits, Formen und Samples, die es über alle Stufen nennt —
  mit ihrer Herkunft (*eigene*, *neben der Hauptdatei* oder der Pfad auf der Platte)
  und dem Namen, den sie beim Empfänger tragen (`user:<name>`). Grau und
  eingeklappt steht **Mitgeliefert, nicht im Paket**: Mitgeliefertes wie `piano` oder
  `kit:hat_closed` hat jedes LumiViz, es geht nur beim Namen mit. In Bernstein
  steht **Nicht gefunden**: was genannt ist, aber nicht mehr da — es kann nicht
  mit, das Paket nennt es. Darunter **Speichern in** und die Summe.
- **Einlesen:** **Datei → Paket importieren...** (oder Einstellungen → Benutzerdaten →
  Importieren...). Der Dialog **Paket importieren** zeigt, wohin jede Datei kommt:
  Instrumente, Kits, Formen und Samples in deine eigenen (*Eigene …*), ein Loop
  dorthin, wo du ihn unter **Speichern in** ablegst. Gibt es einen Namen bei dir
  schon mit anderem Inhalt, steht er unter **Gleiche Namen** — mit ▶ für deine und
  die aus dem Paket (bei Formen ein kleines Bild) und der Wahl je Zeile:
  **Beide behalten** (Vorgabe: die aus dem Paket heißt dann `bass_2`, und alles im
  Paket nennt sie so), **Eigene ersetzen** oder **Eigene verwenden** (das Paket nimmt
  deine). **Alle:** stellt alle Zeilen auf einmal. Was Byte für Byte gleich ist,
  wird nicht noch einmal geschrieben. **Hinweise** nennt, was dem Absender fehlte,
  und Mitgeliefertes, das dein LumiViz nicht hat (ein älteres). Mit **Nach dem
  Import öffnen (Loop)** steht der Loop danach im Panel.
- **Eingefrorene Clips** („Clips einfrieren: Freeze“): Hat der Loop welche, steht im Dialog
  unter ihm die Gruppe **Eingefrorene Clips (n)**, je Clip eine Zeile — „fertig · 10.1 MB“ oder,
  wenn die Wellenform noch fehlt, „wird gerechnet… 40 %“ (sie wird ab dem Öffnen des Dialogs
  gerechnet). Der Haken **Eingefrorene Clips mitnehmen** (Vorgabe an, gemerkt) gibt die Wellenformen mit:
  der Empfänger spielt die Clips sofort, statt zu rechnen. Sie machen das Paket größer — 32-bit
  float, etwa 21 MB je Minute; ohne Haken bleibt es klein. Klickst du **Weitergeben**, bevor alles
  gerechnet ist, steht im Fuß „Clip 1 von 2 wird eingefroren … 40 %“, und das Weitergeben läuft danach von selbst
  weiter; **Abbrechen** bricht ab (Gerechnetes bleibt im Ordner `frozen`). Beim **Einlesen** steht
  in *Inhalt* „Eingefrorene Clips (2) → eingefrorene Clips, 16 KB“. LumiViz prüft jede Wellenform: es nimmt
  nur, was bei dir genauso klingt — dieselben Instrumente und Samples (auch unter neuem Namen
  mit *Beide behalten*), dieselbe Abtastrate. Mit *Eigene verwenden* und einem anderen Instrument passt sie
  nicht, dann wird der Clip bei dir gerechnet. Die Meldung danach sagt es: „Eingefrorene Clips: 2 von 3
  spielbereit — hier zu rechnen: 1“. Eine Wellenform, die du schon hast, bleibt.
- Songs, Videos, Kompositionen und Effektketten kommen in einer späteren
  Stufe dazu.

### Eine Loop-Datei von Hand

`.lvloop` ist eine Textdatei (JSON). Die Felder stehen in der Entwickler-Doku
`docs\audio\Loop_Konzept.md` §4 und §4f; die Beispiele
`asset\loop\drums_demo.lvloop` und `asset\loop\instrument_demo.lvloop`
zeigen alles in Gebrauch. Ein Klang heißt `kit:<Name>` für einen Klang des
Kits oder ist der Pfad einer eigenen Datei — relativ, wenn sie unter dem
Ordner der `.lvloop` liegt. NEU in 1.206.0: ein Wave-Muster steht als
`kind: "wave"` mit der Tondatei unter `file` (genannt wie ein Sample), jeder
Kanal trägt seine Kennung `id`, und ein Baustein `sidechain` nennt den Kanal
über diese Kennung (`channel`) — wer von Hand einen Kanal kopiert, gibt der
Kopie eine eigene `id` oder lässt sie weg (LumiViz vergibt dann eine). NEU in 1.207.0: `tempo` ist eine
Liste von Punkten `{"position": <Step>, "bpm": <Tempo>, "q": <1|2|3>}` — zwei an derselben Stelle
sind ein Sprung, `q` gilt für die Rampe nach dem Punkt; leer spielt der Loop in `bpm`. Die Spuren eines
Musters (`lanes`) sind Linien durch ihre Punkte; Dateien vor Fassung 19 lesen sich mit Stufen wie
früher. NEU in 1.208.0: unter `lanes` steht `lines` — Linien, die der Kern eines Instruments liest, beim
Namen wie die Schalter unter `switches`; am Blech `breath` (Atem 0 … 2; seit 1.213.0 ändert Expression × Atem den
Anschlag um 40 · lg dB, höchstens bis ff) und `lip` (die Lippe in Cent gegen die gestimmte, der Zug folgt ihr nicht). NEU in 1.209.0: unter `lanes`
steht `breaths` — die Atemzeichen, seit 1.211.0 als Tripel `[<Step>, <Dauer in s>, <Menge 0,05 … 1>]` (ein Paar ohne Menge
atmet ganz); am Muster `lungs` mit `on`, `capacity` (Liter)
und `dynamicScale` (wie die Stufen des Musters zur gespielten Dynamik stehen: 1 = sie sind sie, 0,5 = auf die Hälfte
gestaucht, wie in den ganzen Stücken des Blechs) und `spread` (`true` / `false`). Alle drei stehen immer in der Datei.

---

## 17. Dateitypen und ihre Icons

LumiViz geht mit diesen Dateien um. Die Icons erscheinen **in der App** — im
Effekt-Browser, im Panel Effektkette und im Audio-Browser. Im Windows-Explorer
tragen die Dateien sie erst, wenn sie dort eingetragen sind (siehe unten).

| Icon | Endung | Was es ist | Wo in LumiViz |
|:---:|---|---|---|
| ![lvfx](bilder/handbuch/icons/lumiviz.png) | `.lvfx` | LumiViz-Preset: eine Effektkette | Effekt-Browser |
| ![lvfx2](bilder/handbuch/icons/lumiviz_lvfx2.png) | `.lvfx2` | Preset-Stapel: eine Kette mit Host-Gruppe | Effekt-Browser |
| ![lvkar](bilder/handbuch/icons/lumiviz_karaoke.png) | `.lvkar` | Karaoke-Preset: der Stand der Karaoke-Ebene | Effekt-Browser |
| ![lvtrail](bilder/handbuch/icons/lumiviz_trail.png) | `.lvtrail` | Trail-Preset der Karaoke-Ebene | Effektkette, an jeder Effect List mit einem Lyrics Trail |
| ![lvcomp](bilder/handbuch/icons/lumiviz_lvcomp.png) | `.lvcomp` | Komposition des Composers (§15) | Effekt-Browser (ein Doppelklick öffnet sie), Panel Composer vor dem Dateinamen |
| ![lvloop](bilder/handbuch/icons/lumiviz_lvloop.png) | `.lvloop` | Loop (§16) | Audio-Browser; Panel Loop vor dem Dateinamen |
| ![lvkit](bilder/handbuch/icons/lumiviz_lvkit.png) | `.lvkit` | Drum-Kit für den Loop (§16, Kits) | Drum-Editor, Knopf Kit; Daten importieren, Liste „Für jede Datei einzeln entscheiden" |
| ![lvinst](bilder/handbuch/icons/lumiviz_lvinst.png) | `.lvinst` | Instrument für den Loop (§16) | Instrument-Editor vor dem Namen des Instruments; Daten importieren, Liste „Für jede Datei einzeln entscheiden" |
| ![lvchord](bilder/handbuch/icons/lumiviz_lvchord.png) | `.lvchord` | Akkord für den Loop: ein Griffbild oder ein Voicing (§16, Akkorde) | Daten importieren, Liste „Für jede Datei einzeln entscheiden" |
| ![lvchords](bilder/handbuch/icons/lumiviz_lvchords.png) | `.lvchords` | die mitgelieferten Akkorde einer Stimmung in einer Datei (neben der Exe) | nur im Explorer |
| ![lvpattern](bilder/handbuch/icons/lumiviz_lvpattern.png) | `.lvpattern` | Basis eines Loops (§16, „Muster, Clips und Spuren als Dateien“) | Weitergeben, Daten importieren |
| ![lvclip](bilder/handbuch/icons/lumiviz_lvclip.png) | `.lvclip` | Clip eines Loops mit Wiederholungen und Effekten (§16, ebenda) | Weitergeben, Daten importieren |
| ![lvtrack](bilder/handbuch/icons/lumiviz_lvtrack.png) | `.lvtrack` | Spur eines Loops: Kanal mit allen Clips (§16, ebenda) | Weitergeben, Daten importieren |
| ![lvp](bilder/handbuch/icons/lumiviz_lvp.png) | `.lvp` | Preset eines klassischen Visualizers (Equalizer, Oszilloskop, Superscope, Wellenform, Pulsieren) | nur im Explorer |
| ![lvinstbodyplan](bilder/handbuch/icons/lumiviz_lvinstbodyplan.png) | `.lvinstbodyplan` | Bauplan eines Instrumentkörpers: Umriss, Platte, Rippen und Steg eines Resonanzbodens, mitgeliefert der Steinway D | noch nirgends als Icon (im Bau, Stufe 31c) |
| ![lvinstbody](bilder/handbuch/icons/lumiviz_lvinstbody.png) | `.lvinstbody` | aus dem Bauplan gerechneter Instrumentkörper (seine Moden) | noch nirgends als Icon (im Bau, Stufe 31c) |
| ![lvcontour](bilder/handbuch/icons/lumiviz_lvcontour.png) | `.lvcontour` | Form aus einer oder mehreren Konturen — der Knoten **Shape** der Effektkette zeichnet sie (§11), eine Form-Schicht im Instrument-Creator spielt sie, das Fenster **Form bearbeiten** legt sie an (§16) | noch nirgends als Icon |
| ![lvfade](bilder/handbuch/icons/lumiviz_lvfade.png) | `.lvfade` | Blende des Kurven-Editors (§15) | Daten importieren, Liste „Für jede Datei einzeln entscheiden" |
| ![lvshape](bilder/handbuch/icons/lumiviz_lvshape.png) | `.lvshape` | Stück des Kurven-Editors (§15) | Daten importieren, dieselbe Liste |
| ![lvmute](bilder/handbuch/icons/lumiviz_lvmute.png) | `.lvmute` | Mute-Profil des Composers (§15) | Daten importieren, dieselbe Liste |
| ![lvdata](bilder/handbuch/icons/lumiviz_lvdata.png) | `.lvdata` | Export der eigenen Daten | Daten importieren, vor dem Namen der Datei |
| ![grad](bilder/handbuch/icons/lumiviz_grad.png) | `.grad` | Farbverlauf | Daten importieren, dieselbe Liste — dort an jedem eigenen Verlauf |
| ![app](bilder/handbuch/icons/lumiviz_app.png) | `LumiViz.exe` | die App selbst | Explorer, Taskleiste, Fenster |
| ![avs](bilder/handbuch/icons/avs.png) | `.avs` | AVS-Preset (Winamp) | Effekt-Browser |
| ![milk](bilder/handbuch/icons/milkdrop.png) | `.milk`, `.milk2` | MilkDrop-Preset | Effekt-Browser |
| ![mp3](bilder/handbuch/icons/audio_mp3.png) | `.mp3` | Musik | Audio-Browser |
| ![wav](bilder/handbuch/icons/audio_wav.png) | `.wav`, `.aiff` | Musik — im Loop auch Sample oder Tondatei eines Wave-Clips (§16, „Tondateien im Loop: Wave-Clips“) | Audio-Browser; Wave editor, Zeile **Datei** |
| ![flac](bilder/handbuch/icons/audio_flac.png) | `.flac` u. ä. | Musik | Audio-Browser |
| ![ogg](bilder/handbuch/icons/audio_ogg.png) | `.ogg`, `.opus` | Musik | Audio-Browser |
| ![m4a](bilder/handbuch/icons/audio_m4a.png) | `.m4a`, `.aac` | Musik | Audio-Browser |
| ![audio](bilder/handbuch/icons/audio.png) | übrige Audioformate | Musik | Audio-Browser |
| ![lrc](bilder/handbuch/icons/lyrics_lrc.png) | `.lrc` | Songtext mit Zeiten | noch nirgends als Icon |

Ohne eigenes Icon sind Playlists (`.m3u8`) und Knoten-Voreinstellungen (`.json`). Die acht Icons von
`.lvloop` bis `.grad` gibt es seit Fassung 1.150.0; in der App stehen sie, wo
ein Dateiname steht oder Dateien verschiedener Art untereinander (Spalte
rechts), im Explorer erscheinen alle nach dem Eintragen. In Listen, in denen
jede Zeile von derselben Art ist — das Fenster Instrumente, die Menüs der
Blenden und Mute-Profile —, steht bewusst keines.

**Im Windows-Explorer:** LumiViz trägt von sich aus nichts in Windows ein. Im
Projektordner von LumiViz liegt dafür das Skript
`asset\img\logo\icons\register_file_icons.ps1` (neben den Icon-Dateien). Ohne Schalter zeigt es nur, was
es täte; mit `-Apply` trägt es die Icons der eigenen Endungen (`.lv…`) für den
angemeldeten Benutzer ein, mit `-Apply -Foreign` auch die von `.avs`, `.milk`,
`.lrc` und `.grad`, mit `-Remove` nimmt es seine Einträge wieder heraus. Audioformate
fasst es nie an, und eine Endung, die schon einem anderen Programm gehört,
lässt es in Ruhe. Es trägt nur das **Icon** ein: ein Doppelklick im Explorer
öffnet die Datei noch nicht in LumiViz. Von Hand geht es schon — über
*Öffnen mit* im Explorer, oder indem man die Datei auf `LumiViz.exe` zieht
(§18).

---

## 18. Mit einer Datei starten — und immer nur ein LumiViz

**Eine Datei mitgeben.** LumiViz lässt sich mit einer Datei starten:
`LumiViz.exe <datei>`. So ruft auch Windows ein Programm auf, wenn man im
Explorer *Öffnen mit* wählt oder eine Datei auf die Exe zieht. Was dann
geschieht, hängt an der Endung:

| Datei | Was LumiViz tut |
|---|---|
| `.avs`, `.milk`, `.lvfx`, `.lvfx2` | das Preset läuft — beim Start **statt** des zuletzt aktiven |
| `.lvkar` | das Karaoke-Preset kommt in die Karaoke-Ebene, die Ebene geht an; das Preset der Kette bleibt |
| `.lvcomp` | die Komposition wird geöffnet wie mit *Datei → Komposition öffnen...* (§15) |
| alles andere | wird übergangen — LumiViz startet wie ohne Datei |

Es gilt die erste Angabe, die eine vorhandene Datei dieser Arten nennt. Eine
Musikdatei wird noch nicht angenommen.

**Immer nur ein LumiViz.** Läuft LumiViz schon und wird es noch einmal
gestartet, entsteht **kein zweites Fenster**: der neue Start gibt seine Datei
an das laufende LumiViz ab und beendet sich. Das laufende LumiViz kommt nach
vorn und lädt die Datei — wie beim Doppelklick im Effekt-Browser, also mit
der Rückfrage, wenn an der Kette, der Karaoke-Ebene oder der Komposition etwas
ungespeichert ist. Ohne Datei gestartet, kommt nur das Fenster nach vorn.

**Wenn doch ein zweites gebraucht wird:**

- Die Regel gilt **je Programmdatei**. Liegt LumiViz an zwei Orten (zwei
  Installationen, oder beim Entwickeln ein Debug- und ein Release-Build),
  läuft von jedem Ort eines — nebeneinander.
- Mit dem Schalter `--new-instance` startet bewusst ein weiteres LumiViz
  derselben Programmdatei: `LumiViz.exe --new-instance`, auch zusammen mit
  einer Datei. Einen Haken dafür in den Einstellungen gibt es absichtlich nicht.

Mehrere LumiViz zugleich teilen sich alles, was gespeichert wird: die
Einstellungen, die Fensteranordnung, die laufende Karaoke-Ebene, die Playlist
der Sitzung und das Log. Es gilt jeweils, was zuletzt geschrieben wurde — beim
Beenden also der Stand des LumiViz, das als letztes geschlossen wird. Beide
spielen ihren Ton auf dasselbe Ausgabegerät.

**Zwei Randfälle.** Antwortet das laufende LumiViz nicht (es hängt), startet
der neue Aufruf nach etwa drei Sekunden doch als eigenes Fenster. Und wird
LumiViz ein zweites Mal gestartet, während das erste noch hochfährt, kommt die
zweite Datei an, sobald es bereit ist — welche der beiden Dateien danach
läuft, ist in diesem Fall nicht festgelegt.

---

## Changelog

| Version | Datum | Änderungen |
|---|---|---|
| 1.236.0 | 2027-01-02 | Session 331 (38-10). §16: Mozart KV 285 bei den ganzen Stücken. |
| 1.235.0 | 2027-01-02 | Session 331 (38-9). §16: **Flöten und Pfeifenorgel** mit ihren Spielweisen und `flutes_demo`; die früheren Klänge heißen *Synth Flute*, *Sampled Alto Flute*, *Sampled Shakuhachi*. |
| 1.234.0 | 2026-12-31 | Session 326 (37-10). §16: Mozart KV 498 bei den ganzen Stücken; die Klarinette reicht bis C6. |
| 1.233.0 | 2026-12-31 | Session 326 (37-9). §16: sechs **Rohrblattinstrumente** mit ihren Spielweisen und `woodwinds_demo`; „Sax“ und „Alto Sax“ heißen jetzt *Synth Sax* und *Sampled Alto Sax*. |
| 1.232.0 | 2026-12-30 | Session 323 (36-12). §16: Mozart KV 525 bei den ganzen Stücken. |
| 1.231.0 | 2026-12-29 | Session 323. §16: das *Tremolo* der Streicher stimmt, Ausnahme Cello um F3. |
| 1.230.0 | 2026-12-29 | Session 323 (36-10g). §16 Gerechnete Instrumente: Quellen der Körper in `CREDITS.md`, Grenzen der Streichinstrumente, `bowed_strings_demo` in der Tabelle der Beispiele. |
| 1.229.0 | 2026-12-29 | Session 323 (36-10e). §16: Loops der Streichinstrumente: je Instrument einer mit den Spielweisen, dazu `bowed_strings_demo`. |
| 1.228.0 | 2026-12-29 | Session 323 (36-10c). §16: **Violinen-**, **Violen-** und **Cello-Ensemble** als mitgelieferte Instrumente; der MIDI-Import nimmt sie für *String Ensemble 1* und *2*. |
| 1.227.0 | 2026-12-29 | Session 323 (36-10b). §16: **Violine**, **Viola** und **Cello** als mitgelieferte Instrumente; der MIDI-Import nimmt sie. |
| 1.226.0 | 2026-12-29 | Session 323 (36-10a). §16: Die Instrumente „Saiten“ und „Violine“ heißen **Synth-Streicher** und **Synth-Violine** (`synth_strings`, `synth_violin`); ihr Klang ist gleich. |
| 1.225.0 | 2026-12-29 | Session 322 (36-9d). §16 Gerechnete Instrumente: Streicher-Ensembles im Instrument-Creator (Gruppe **Ensemble**, mehrere Körper). |
| 1.224.0 | 2026-12-28 | Session 321 (36-8f, 36-8g). §16 Gerechnete Instrumente: Streichinstrumente im Instrument-Editor (Spur **Bogen**, **Strichart**, gebundene Noten) und im Instrument-Creator (Gruppe **Spielweise**, **Neu abgleichen** mit dem Korpus, **Spielen als**). |
| 1.223.0 | 2026-12-26 | Session 310 (31i-6). §16 Gerechnete Instrumente: der Klang des Flügels ab D♯3. |
| 1.222.0 | 2026-12-25 | Umstellung S308, Teil C. Die Oberfläche ist deutsch oder englisch: §8 NEU „Sprache der Oberfläche“; alle genannten Menüs, Knöpfe und Felder mit ihrem deutschen Namen. |
| 1.221.0 | 2026-12-23 | Session 306 (31f, HP7-2 a, HP7-3 a). §16 „Spuren über der Zeit“: **Sustain** an den gerechneten Klavieren stufenlos (halbes Pedal); Beispiel `half_pedal_demo`. |
| 1.220.0 | 2026-12-22 | Session 304 (31g). §16 Gerechnete Instrumente: die Register und die zwei Manuale des Cembalos. |
| 1.219.0 | 2026-12-22 | Session 304 (31g). §16 „Spuren über der Zeit“: Haken und Zeile **Voices**, Untermenü **Voice** an der Note, Stimmen ausblenden. |
| 1.218.0 | 2026-12-22 | Session 303 (GR2 a). §16 Gerechnete Instrumente: die Geräusche der Mechanik am Flügel, der Haken **Mechanical noises** im Instrument-Creator. |
| 1.217.0 | 2026-12-22 | Session 302 (35f, ME1 a bis ME5 a). §16 NEU „Als MIDI exportieren“: **Export MIDI...** im Panel Loop, **Export track as MIDI...** am Kanal, was in die Datei kommt und was nicht. „MIDI-Dateien importieren“: *Una corda* auf die Spur, Instrumente und Kits aus einer von LumiViz geschriebenen Datei, *Save* schlägt den Namen der MIDI-Datei vor. |
| 1.216.0 | 2026-12-21 | Session 302 (31f bis 31h). §16 Gerechnete Instrumente: der Kern im Creator bearbeitbar (Kurveneditor, Körper, *Retune*, *Play at*), Una corda, zwei Glasflügel, Marke *Deluxe*. |
| 1.215.0 | 2026-12-21 | Session 301 (35e). §16 NEU „MIDI-Dateien importieren“: *Load...* nimmt `.mid`, *Import MIDI tracks...* an der Achse, das Fenster, was mitkommt und was nicht; Beispiel `asset\loop\midi\band_demo.mid`. |
| 1.214.0 | 2026-12-20 | Session 299 (34l-1). §16 NEU „Gerechnete Instrumente“: die vierunddreißig Instrumente mit Kern nach Klasse (Flügel und Klavier, Stabspiele, Clavinet, Trommeln, Zungen, Zupfinstrumente mit Cembalo, Harfe, Laute, Oud, Blech), was jeder Kern liest, der Kasten **Core** im Creator mit Measured / Source / Computed / Open, Body, Unmeasured, die Spielweisen im Instrument-Editor (Harfe: Pedals, Blech: Fall, Doit, Growl, mute, wah), die Trommeln über `coreTracks`, die ganzen Stücke. Der Instrument-Editor nennt hunderteinundvierzig mitgelieferte Instrumente nach Art (stand seit S124 auf dreiundneunzig). |
| 1.213.0 | 2026-12-20 | Session 296 (34m-10h-4, XB2 a; XB1 a). „Spuren über der Zeit“: **gebundene Noten am Blech** (Legato, Soft tongue, Slide), **Bound notes** im Instrument-Creator; **Expression** an Blech und Zunge bläst schwächer statt nur leiser, **breath** unter 1 ebenso. |
| 1.212.0 | 2026-12-20 | Session 293 (34m-10g-3). „Spuren über der Zeit“: **lip** mit der neuen Lippe des Blechs — wie weit der Ton folgt und wo er auf den nächsten Naturton springt; das Alphorn spielt die Naturtöne 2–18. |
| 1.211.0 | 2026-12-18 | Session 284 (34m-10f-8). „Spuren über der Zeit“: ein Atemzeichen trägt eine **Menge** (Doppelklick), die Spur **Lungs** zeigt das Einatmen als Rampe über die Dauer des Atems (EA1 a). „Eine Loop-Datei von Hand“: `breaths` als Tripel. |
| 1.210.0 | 2026-12-18 | Session 284 (34m-10f-7). „Spuren über der Zeit“ und „Eine Loop-Datei von Hand“: **breath** reicht bis 2, über 1 ein Schub auf den Anschlag in dB, höchstens ff (SB1-1 a). |
| 1.209.0 | 2026-12-17 | Session 283 (34m-10f-6). „Spuren über der Zeit“: die Zeile **Breath** (*Lungs*, Vorrat, *Spread*, *Breathe from notes...*, Summe), die Spur **Breath** mit den Atemzeichen über den Noten und die Spur **Lungs** unter *Note vol.* am Blech. „Eine Loop-Datei von Hand“: `breaths`, `lungs`, `spread` (34m-10f-2 bis -5). |
| 1.208.0 | 2026-12-17 | Session 280 (Stufe 28g). §16 „Expression am Clip“: bearbeitet wird die Kurve in der **Überlagerung Expression** (Taste **E**, Knopf im Kopf, Rechtsklick → *Edit expression (E)*; zurück mit E, Knopf oder Esc), ein Klick irgendwo im Clip setzt einen Punkt, Menü mit *Delete point*; ohne Überlagerung verschiebt ein Zug am Clip immer den Clip (bisher setzte ein Druck nahe der Oberkante des markierten Clips einen Punkt); „· silent“ am Namen eines Clips, dessen Kurve überall 0 ist. „Spuren über der Zeit“: die Linien **breath** und **lip** am Blech, ein Klick legt auch eine leere Spur des Kerns an. „Eine Loop-Datei von Hand“: `lines` (34m-10e). |
| 1.207.0 | 2026-12-12 | Sessions 265–267 (Spuren und Tempo, SPT-1 bis SPT-7). §16 NEU „Das Tempo über die Zeit: die Zeile Tempo“ — Punkte, Rampen mit *Ramp shape*, Sprünge und Fermaten, Bedienung, was dem Tempo folgt (Noten, Wiederholungen, Echo, Wave-Clips mit Follow tempo, Composer, Freeze), die ganzen Stücke mit Tempoverlauf; BPM als Tempo bis zum ersten Punkt. Instrument-Editor: die Spuren als Linien mit Vorgabe und Sprüngen (auch die Pedale), **Shift+Klick** für einen Sprung, **Doppelklick** öffnet das Feld für den Wert (bisher: löschen), Rechtsklick löscht einen Punkt, Hinweiszeile; Schalter bleiben Stufen. „Eine Loop-Datei von Hand“: `tempo`. |
| 1.206.0 | 2026-11-02 | Session 171 (Stufe 15, Sessions 169–171). §16 neu „Tondateien im Loop: Wave-Clips“ — *New wave clip...*, *Record wave clip...* mit *Measure latency*, der Wave editor (Ausschnitt, Gain, Blenden, *Follow tempo*, *Pitch method*, Spuren Expression, Pitch und Autotune mit *Detect notes*), *Bounce to wave clip*, *Bounce again*, *Revert to source*; „Effekte am Clip“ mit dem Baustein **Sidechain**; „Eine Loop-Datei von Hand“ mit `wave`, `id`, `sidechain`. §17: `.wav` auch als Tondatei eines Wave-Clips. |
| 1.205.0 | 2026-10-31 | Session 168. §16 Raster und Swing im Kopf des Panels Loop neben BPM (bisher im Drum-Editor); in Drum- und Instrument-Editor die Zeile „Grid of the loop“ mit **Swing offset** je Muster. |
| 1.204.0 | 2026-10-31 | Session 167. §16 NEU „Muster, Clips und Spuren als Dateien“: `.lvpattern`, `.lvclip`, `.lvtrack` — Export und Import an der Taktachse, Umrechnung nach Schlägen, gleiche Namen, Publish; §17 die drei dazu und `.lvchords`, `.lvp` mit Icons. |
| 1.203.0 | 2026-10-23 | Session 147. §17 Dateitypen: `.lvinstbodyplan` (Bauplan eines Instrumentkörpers) und `.lvinstbody` (gerechneter Körper) mit ihren Icons (Entscheid IC1 a). |
| 1.202.0 | 2026-10-22 | Session 145. §16 Loop NEU **Clips einfrieren: Freeze** — Sanduhr mit Rechenzeit, Freeze clip / Unfreeze clip, die Marken frozen, computing, changed, missing (Kurzformen), wo die Wellenformen liegen (Stufen 30f–30h); „Weitergeben: Publish“ mit eingefrorenen Clips (Gruppe Frozen clips, Include frozen clips, der Import prüft; Stufe 30i). §8 Settings → Panels NEU **Freeze hint**. |
| 1.201.0 | 2026-10-22 | Session 143. §8 Settings → Panels NEU **Frozen Clips** mit Grenze, Stand und **Clear frozen clips** (Stufe 30e; Einfrieren selbst folgt). |
| 1.200.0 | 2026-10-22 | Session 143. §16 Loop NEU **Als WAV exportieren: Export audio** — der ganze Loop (Datei-Zeile), ein Clip (Rechtsklick), aus dem Composer ein Loop-Clip; Format 32-bit float / 24 / 16 Bit, beim ganzen Loop Ending und Passes, Fortschritt, Ergebnis, Show in folder (Stufe 30c). §15 Composer: *Export audio...* am Loop-Clip. |
| 1.199.0 | 2026-10-22 | Session 143. §16 Loop NEU **Die Lautstärke des Loops** (Datei `volume`, Vorgabe 0,5, wirkt nach den Effekten und Fadern, vor dem Limiter; nicht einstellbar; Stufe 30, WX5 a, HB1 a). |
| 1.198.0 | 2026-10-22 | Sessions 142–143. §16 Loop NEU **Die Töne werden vorbereitet**: Rechnen im Hintergrund beim Öffnen, Play wartet mit „Preparing sounds…“, nach einer Änderung „updating sounds“, die Hinweiszeilen der Editoren (auch im Drum-Editor). §15 Composer: das Feld Zeit beim Warten. §8 Settings → Panels NEU **Loop Sound Memory** mit Stand und **Clear** (Stufe 29). |
| 1.197.0 | 2026-10-21 | Sessions 140–141. §16 Loop NEU **Spuren über der Zeit**: im Instrument-Editor die Zeile **Lanes** (Haken je Spur, Tab dorthin verschoben) und die Spuren **Sustain**, **Sostenuto**, **Expression**, **Vibrato**, **Pitch** über dem Raster — Punkte setzen, ziehen, löschen, **Clear lane**; welche Spur ein Instrument trägt; wie sie klingen (Pedal, Pegel e², an der Saite hinter dem Tonabnehmer). Im Panel Loop die **Expression am Clip** als Kurve (am markierten Clip zu bearbeiten, **Clear expression**). Im Creator **Pitch range** und **Tremolo arm**. Neues Beispiel `lanes_demo` |
| 1.196.0 | 2026-10-20 | Session 139. §16 Loop: Match im Creator, die Rückfrage beim Speichern, die Abweichung im Fenster Instruments (Stufe 27f). |
| 1.195.0 | 2026-10-20 | Session 139. §16 Loop: der Haken Limiter im Panel (Stufe 27e-3). |
| 1.194.0 | 2026-10-20 | Session 139. §16 Loop: der Fader je Kanal im Kopf des Kanals (Stufe 27e-2). |
| 1.193.0 | 2026-10-20 | Session 139. §16 Kits: die mitgelieferten Kits gleich laut (Stufe 27d). |
| 1.192.0 | 2026-10-20 | Session 139. §16 Loop: Level des ganzen Instruments im Creator in dB bis +24 dB; die mitgelieferten Instrumente gleich laut (Stufe 27c). |
| 1.191.0 | 2026-10-19 | Sessions 137–138. §16 Loop NEU **Tabs und Akkorde**: im Instrument-Editor die **Tab-Linien** (Haken Tab, Bünde tippen, Zahl auf eine andere Saite ziehen), im Rechtsklick-Menü **Legato (hammer-on / pull-off)**, **Slide** und das Untermenü **Bend** mit **Edit bend...** (bis zwei Ganztöne), der Knopf **Chords...** und das **Fenster Chords** mit Griffbildern (aus chords-db und gerechnet) oder Voicings, Anhören in vier Spielarten, Favoriten, eigene Akkorde im Dialog **Edit chord**; im Creator **In a legato**, **Slide time**, **Legato level** und bei **Play as** Hammer-on, Slide, Bend. Zwei neue Beispiele (`tabs_demo`, `voicings_demo`). §17 NEU `.lvchord`. **Fit** im Instrument-Editor zeigt das Muster jetzt ganz |
| 1.190.0 | 2026-10-19 | Sessions 134–136. §16 Loop NEU **Spielweisen** der Saiteninstrumente: im Creator die Zeile **Strum** (Spread, Hand, Pfeile je Stelle, Alternate), die Gruppe **Playing** (Up level, Mute, Tap level bei 220 Hz, Touch) und **Play as**; im Instrument-Editor die Zeile **Strum** des Musters, die Spur **Strum** (Pfeil je Anschlag, Klick schaltet Follow hand / Down / Up / Together, T für getippt), die Kürzel PM, LR, T, ◇ in den Noten, im Rechtsklick-Menü **Strum** (mit Spread...) und die Haken **Palm mute**, **Let ring**, **Tapping**, **Harmonic**; Vorgaben je Saiteninstrument und woher sie kommen; vier neue Beispiele (`strum_demo`, `palm_mute_demo`, `harmonics_demo`, `tapping_demo`). Instrument- und Drum-Editor: NEU **Zoom** mit Ctrl/Alt/Ctrl+Alt+Mausrad und **Fit** |
| 1.189.0 | 2026-10-18 | Session 133. §16 Loop NEU **Saiteninstrumente**: im Creator die Zeile **Tuning** (Strings, Capo, Scale, String choice), **Model** (Classic, Extended KS, Waveguide), die Gruppen **String** (mit dem Saitenbild und ziehbaren Marken), **Body** (Parlor, Classical guitar) und **Pickups**; im Instrument-Editor **String choice**, die Nummer der Saite je Note, nicht greifbare Noten, das Menü **String**. Mitgelieferte Gitarren, Bässe und Clavinet spielen auf den neuen Saiten, die alten als „(old)“; sechs neue Instrumente, vier Beispiele und fünf Vergleiche unter `asset\loop\vergleich`. |
| 1.188.0 | 2026-10-18 | Session 132. §16 Loop: Noten reichen von A0 bis C8, dem Umfang eines Klaviers (vorher C1 bis C7) — Klaviatur der Piano-Roll und **Note** einer Drum-Spur. |
| 1.187.0 | 2026-10-17 | Session 131. §MilkDrop: die Schalter heißen **Warp shader** und **Comp shader** und füllen dazu selbst gebaute Matrizen zeilenweise wie MilkDrop (Entscheid S2 a); Sammelliste nachgezogen. |
| 1.186.0 | 2026-10-17 | Session 131. §MilkDrop: *Warp/Comp shader Y* heißen jetzt **Warp shader input** und **Comp shader input** und schalten dazu `rad`/`ang` wie im Original und das Wiederholen von `sampler_main` (Entscheid S1 a); Sammelliste der „bisher"-Schalter nachgezogen. |
| 1.185.0 | 2026-10-16 | Session 130. §MilkDrop NEU **Warp shader Y** und **Comp shader Y**: die Shader sehen `y` wie MilkDrop (Standard), je Pass ein Schalter zurück; Sammelliste der „bisher"-Schalter ergänzt. |
| 1.184.0 | 2026-10-16 | Session 130. §16 Loop: liegt ein Muster zugleich in mehreren Kanälen, zeigt sein Editor jede Stelle, voll die des zuletzt begonnenen Clips. |
| 1.183.0 | 2026-10-16 | Session 130. §16 Loop: spielt der Composer denselben Loop mehrfach zugleich, zeigen Achse und Editoren jede Stelle, die leiseren Clips blasser. |
| 1.182.0 | 2026-10-16 | Session 130. §15 Composer: Rechtsklick auf einen Loop-Clip → **Open in Loop panel**, auch ohne *Edit*. |
| 1.181.0 | 2026-10-16 | Session 130. §15 Composer, **Clip enabled**: das Panel Player nennt einen ausgeschalteten Clip an der Stelle mit „(off)“. |
| 1.180.0 | 2026-10-16 | Session 130. §15 Composer, Haken **Limiter**: schaut rund 5 ms voraus und knackt nicht mehr; mit Haken kommt der Ton 5 ms später. |
| 1.179.0 | 2026-10-16 | Session 129. §9 Tastenkürzel: Bild ab / Bild auf laufen am Ende des Ordners um; F11 wirkt auch im Vollbild und ist umbelegbar, das Menü View zeigt die aktuellen Tasten von Fullscreen und Karaoke. |
| 1.178.0 | 2026-10-16 | Session 128. §16 Instrumente: Cowbell und Clave spielen die Aufnahmen (auf A5 bzw. C6 unverändert); die Kits Reggaeton (perc 3 Cowbell) und Hand drums (perc 4 Clave). |
| 1.177.0 | 2026-10-16 | Session 128. §16 Samples: `cowbell` und `cowbell_tip` (OLPC, CC BY 3.0) und `clave` (ESMUC, CC0) — achtundsiebzig mitgelieferte Samples. |
| 1.176.0 | 2026-10-15 | Session 127. §16 Loop: Kanäle im Panel Loop und Spuren im Drum-Editor umsortieren — am Namen ziehen oder Rechtsklick *Move … up/down*. |
| 1.175.0 | 2026-10-15 | Session 127. §16 Loop: spielt das Panel Loop den ganzen Loop, ist er der laufende Song („Loop - <Titel>“ im Panel Player, Tags für Text und Karaoke). |
| 1.174.0 | 2026-10-15 | Session 127. §16 Loop: die Marke läuft mit — in den Editoren beim Play des ganzen Loops und wenn der Composer den offenen Loop spielt; NEU Haken **Scroll with playhead** im Panel Loop. |
| 1.173.0 | 2026-10-15 | Session 127. §15 Composer: der Knopf **Match loudness...** steht immer unten rechts, nicht nur bei einem angeklickten Ton-Clip. |
| 1.172.0 | 2026-10-15 | Session 127. §15 Composer NEU Dialog **Match loudness** (Knopf neben *Gain*, Rechtsklick „Match loudness to this clip...“): misst jeden Ton-Clip nach EBU R128, schlägt je Clip ein Gain vor, Vorhören mit Listen A/B und ▶, OK als ein Schritt. |
| 1.171.0 | 2026-10-15 | Session 127. §15 Composer NEU Haken **Limiter** (Standard an, nur mit *Edit*): fängt Spitzen über 0 dB am Mixer ab; in der Datei `limiter`. |
| 1.170.0 | 2026-10-15 | Session 126. §15 Composer NEU **Clip enabled** im Rechtsklick und **Ctrl+E**: einzelne Clips ausschalten; in der Datei `enabled` am Clip. |
| 1.169.0 | 2026-10-15 | Session 126. §15 Composer NEU **Gain** am Ton-Clip: Feld unten rechts statt *Blend*, Marke im Clip, Rechtsklick *Reset gain*; in der Datei das Feld `gain`. |
| 1.168.0 | 2026-10-15 | Session 125. §16 NEU „Weitergeben: Publish“: Publish... in Panel Loop, Instrument-Creator, Kits, Edit shape, Record sample, File → Publish a file... und Import package..., die Dialoge Publish und Import package (Same names mit Keep both, Replace mine, Use mine); §8 ein Paket öffnet aus Import... den Dialog Import package. |
| 1.167.0 | 2026-10-15 | Session 125. §8 Import data: Keep both heißt jetzt `bass_2` statt `bass (2)` — einen Namen mit Klammern übergingen Instrumente, Samples, Kits und Formen. |
| 1.166.0 | 2026-10-14 | Session 124. §16 NEU der Schalter für alle Effekte eines Clips: **Effects on** im Fenster Clip effects, **FX** im Drum- und Instrument-Editor, die matte Marke **fx**; **Play pattern** spielt jetzt mit den Effekten des Bezugsclips (vorher trocken). Eine `.lvloop` wird als Fassung 7 geschrieben. |
| 1.165.0 | 2026-10-14 | Session 124. §16 GEÄNDERT: ein Muster kann **1 bis 64 Takte** lang sein (bisher 4 bis 64), neu der Haken **Repeat when lengthening**; ein Klick in die Taktzeile der Editoren setzt jetzt die **Abspielstelle**, die Einfügemarke setzt **Shift**+Klick; im Instrument-Editor nimmt eine Kopie den Zeitraum des Rahmens mit; ein Klick ins **Lineal** des Panels Loop springt oder setzt die Startmarke. Eine `.lvloop` wird als Fassung 6 geschrieben. |
| 1.164.0 | 2026-10-14 | Session 124. §16 auf den Stand gebracht: der Instrument-Creator nennt dreiundneunzig mitgelieferte Instrumente nach Art (stand noch auf neunundvierzig, seit S123 veraltet), die Drums sind zwanzig (mit 808 Kick, Toms, Shaker, Ride, Crash, drei Besen und fünf aus Samples). |
| 1.163.0 | 2026-10-14 | Session 124. §16 NEU **Kits**: Rollen, der Knopf Kit mit den Haken **Add all roles of the kit** und **Remove empty tracks the kit doesn't have**, das \* für Spuren, die nicht zum Kit gehören, das Fenster **Kits**; vierzehn mitgelieferte Kits, darunter Rock'n'Roll, Hardrock, Heavy Metal, Jazz Brushes; die Samples aus DrumGizmo (CC BY 4.0). §17 NEU `.lvkit`. |
| 1.162.0 | 2026-10-14 | Session 123. §16 Drum-Editor und Instrument-Creator NEU die Gruppe **Samples** — achtunddreißig mitgelieferte Samples (CC BY 3.0, Nennung in `samples\CREDITS.md`); neunzig mitgelieferte Instrumente, zwanzig Formen, neun Loops mehr. |
| 1.161.0 | 2026-10-14 | Session 122. §16 Edit shape NEU **Use as** (Layers, One path, **Jumps**: In list order, Shortest, Drawn by hand) und **Bridge**; Instrument-Creator NEU der **Farbpunkt** je Schicht mit **Colour...** und **Automatic**; Save mit Layers legt je angehakter Kontur eine Schicht an. |
| 1.160.0 | 2026-10-14 | Session 122. §16 Edit shape NEU **Open image...** mit der Gruppe **From image** (**Split by**, **Levels**, **Smooth**, **Min size**, **Detail**, **Apply live**, **Take contours**), **Show image**, „edge" in der Liste. |
| 1.159.0 | 2026-10-14 | Session 122. §16 Edit shape NEU **Open SVG...** — Konturen aus einer SVG-Datei, **Replace** oder **Add**, höchstens 64 (die längsten), anfangs Haken für alle bis acht, sonst die längste; eine Farbe, die alle Konturen teilen, wird durch die Farben der Reihe ersetzt. |
| 1.158.0 | 2026-10-14 | Session 122. §16 NEU das Fenster **Edit shape**: Konturen mit **Pen** zeichnen (frei Hand und Eckpunkte gemischt), mit **Move point** schieben, die Liste **Contours** (Haken, Anteil am Umlauf, Rename, Remove, Reihenfolge), **Preview** mit **Harmonics** und **Play**, Undo, **Save** und **Save as...**, „Used by"; im Instrument-Creator **Edit...** neben Shape und **New shape...** im Menü hinter Browse... §11: der Knoten Shape zeichnet eine gespeicherte Form gleich neu. §17: `.lvcontour` nachgezogen. |
| 1.157.0 | 2026-10-13 | Session 121. §16 Instrument-Creator NEU **Waveform: Shape** — eine Schicht spielt eine gezeichnete Form: **Shape** mit **Browse...**, **Contour**, **Harmonics**, **Harmonics envelope**, **Angle**, **Start**, **Stereo XY**, **Reverse** und das Bild **Shape, as it plays**. |
| 1.156.0 | 2026-10-13 | Session 121. §11 NEU der Knoten **XY Scope**: zeichnet links gegen rechts, ein Punkt je Abtastwert, in voller Genauigkeit — **Gain**, **Draw** (Lines, Dots), **Line width**, **Rotate 45°**, Lage, Größe, **Color from** (Table, Gradient), **Line blend**; Skriptfelder Init, Frame, Beat, Song und **Point**; sechs Voreinstellungen. |
| 1.155.0 | 2026-10-13 | Session 121. §11 NEU der Knoten **Shape**: zeichnet die Konturen einer Form-Datei (`.lvcontour`) aus beliebig vielen Teiltönen (**Harmonics**), mit **Contour**, **Points**, Lage, Größe, Drehung, eigener Farbe, **Line blend**, **Show circles** und **Speed**; Skriptfelder Init, Frame, Beat, Song und **Point** (je Punkt der Linie); neun Voreinstellungen. §17: `.lvcontour` gibt es jetzt. |
| 1.154.0 | 2026-10-13 | Session 120. Export und Import der eigenen Daten: NEU der Bereich **Shapes** (eigene Formen, `.lvcontour`). Mehr ist von der Form im Programm noch nicht zu sehen. |
| 1.153.0 | 2026-10-13 | Session 120. §16 Instrument-Creator: NEU **Pan** je Schicht (im Kasten Level, für jede Waveform); GEÄNDERT **Layers**: ein Instrument trägt bis zu acht Schichten statt vier. |
| 1.152.0 | 2026-10-13 | Session 120. §17: die neuen Datei-Icons an vier Stellen der App — im Panel **Loop** vor dem Dateinamen, im **Instrument-Editor** vor dem Namen des Instruments, im Dialog **Import data** vor dem Namen der Datei und in der Liste „Let me decide for each file" an jeder Datei, deren Art ein Icon hat. |
| 1.151.0 | 2026-10-13 | Session 120. §17: im **Audio Browser** trägt ein Loop jetzt sein eigenes Icon (die Marke mit Schritt-Raster) statt des Kreispfeils. |
| 1.150.0 | 2026-10-13 | Session 120. §17 Dateitypen und ihre Icons: **acht neue Icons** — `.lvloop`, `.lvinst`, `.lvcontour`, `.lvfade`, `.lvshape`, `.lvmute`, `.lvdata`, `.grad`, alle aus der Marke mit einem Zeichen im Kreis; die App zeigt sie noch nicht, das Skript für den Explorer trägt sie ein (`.grad` nur mit `-Foreign`). |
| 1.149.0 | 2026-10-13 | Session 119. §16 Loop, Effekte am Clip NEU: **≠** in einem bernsteinfarben getönten Kasten der Zeile Signal path — die markierten Clips weichen in diesem Baustein ab, auch in einem Wert, den der Kasten nicht zeigt; der Tooltip nennt die Regler |
| 1.148.0 | 2026-10-13 | Session 119. §16 Loop NEU **Ein Sample bearbeiten**: im Instrument-Creator bei einer Sample-Schicht **Edit...** — öffnet, was die Schicht spielt, im Fenster der Aufnahme (**Edit sample – <Name>**); ein eigenes Sample lässt sich mit **Save** ersetzen, ein Klang des Kits und eine Tondatei sind schreibgeschützt und kommen mit **Save as...** unter neuem Namen zu den eigenen; Sample start und die Schleife der Schicht rücken um das vorn Weggeschnittene mit. GEÄNDERT **Record sample**: das Feld Name und **Save and use** gibt es nicht mehr — unten stehen **Cancel**, **Save as...**, **Save**; Save as... fragt nach dem Namen und nimmt keinen vergebenen |
| 1.147.0 | 2026-10-13 | Session 118. §16 Loop GEÄNDERT: die gerechneten Drums **Kick** und **Clap** sind neu gebaut — der Kick mit Drive hinter der Envelope (er klingt länger nach, näher am Kit), der Clap mit High-pass und Band-pass hintereinander (weniger Tiefen). Wer sie schon in einem Loop benutzt, hört den Unterschied; eigene Kopien bleiben, wie sie sind |
| 1.146.0 | 2026-10-13 | Session 118. §16 Loop, Effekte am Clip NEU die Zeile **Signal path** im Fenster Clip effects: Clip, die Bausteine, **+ Add**, Out — jeder Effekt beliebig oft und in freier Reihenfolge, höchstens acht; NEU der Baustein **Filter** (Type, Cutoff in Hertz, Resonance); NEU **Showing** und **Use this path for all** für markierte Clips mit verschiedenen Reihen. GEÄNDERT: statt dreier fester Gruppen steht unter der Zeile der gewählte Baustein mit seinem Haken; **Reset** entfernt die Effekte, statt sie auszuschalten |
| 1.145.0 | 2026-10-13 | Session 118. §16 Loop, Instrument-Creator NEU die Zeile **Signal path** je Schicht: Source, die Bausteine Filter, Drive und Envelope, **+ Add**, Level — ein Klick auf einen Kasten zeigt seine Regler, Ziehen oder **← Move** / **Move →** ordnet um, **Remove** entfernt; Filter und Drive mehrfach, höchstens acht Bausteine. GEÄNDERT: die Gruppen Envelope und Filter gibt es nicht mehr, ihre Regler stehen unter ihrem Kasten; Level, Transpose und Start offset stehen unter Level und Source; der Regler **Envelope** des Filters heißt **Filter envelope** |
| 1.144.0 | 2026-10-13 | Session 118. §16 Loop GEÄNDERT: die Dateiformate — eine Datei `.lvinst` aus dieser Fassung liest ein älteres LumiViz nicht mehr; eine `.lvloop` liest es, spielt ihre Clips aber ohne Effekte. Ältere Dateien liest dieses LumiViz wie bisher, sie klingen gleich. Am Programm ist nichts zu sehen |
| 1.143.0 | 2026-10-12 | Session 117. §16 Loop NEU: sechs gerechnete Drum-Instrumente unter **Drums** im Fenster Instruments (Kick, Tom, Snare, Clap, Hi-Hat Closed, Hi-Hat Open) — für die Note C2 gebaut, leiser als das Kit |
| 1.142.0 | 2026-10-12 | Session 117. §16 Loop, Instrument-Editor GEÄNDERT: **Load instrument...** fragt nach der Wahl, ob die Datei zu den eigenen Instrumenten kopiert wird (vorbelegt) oder am Ort bleibt; vorher stand immer der Pfad im Muster |
| 1.141.0 | 2026-10-12 | Session 117. §16 Loop, Instrument-Creator GEÄNDERT: **Save as...** fragt nur noch nach einem Namen und legt die Kopie zu den eigenen Dateien (vorher ein Dateidialog an beliebigem Ort); der Dialog **Save instrument** sagt bei einem mitgelieferten Instrument, dass Originale nicht überschrieben werden |
| 1.140.0 | 2026-10-12 | Session 116. §8 Settings GEÄNDERT: statt eines **Image Search Folder** eine Liste **Image and Texture Search Folders** — sie gilt jetzt auch für die Texturen und Sprites von MilkDrop-Presets und für AVI; der bisher gesetzte Ordner steht als erster Eintrag darin |
| 1.139.0 | 2026-10-12 | Session 116. §16 Loop, Instrument-Creator NEU **Repeat note** mit **every … beats**: der angeklickte Ton spielt immer wieder, die Taste ist dabei hervorgehoben, der Abstand ist einstellbar |
| 1.138.1 | 2026-10-12 | Session 116. §16 Loop, Instrument-Creator BEHOBEN: das Fenster wuchs mit jeder aufgeklappten Gruppe, bis über den Bildschirm — die Regler der Schicht stehen jetzt in einer Liste mit Rollbalken; GEÄNDERT: das Mausrad über einem Regler dort rollt die Liste |
| 1.138.0 | 2026-10-12 | Session 116. §16 Loop, Instrument-Creator NEU der Filter mit **Type** (Low-pass, High-pass, Band-pass) und **Resonance**; NEU die Gruppen Oscillator, Envelope, Filter und Vibrato lassen sich an ihrer Überschrift ein- und ausklappen; eine Datei `.lvinst` aus dieser Fassung liest ein älteres LumiViz nicht mehr |
| 1.137.0 | 2026-10-12 | Session 116. §16 Loop, Instrument-Creator NEU die Schwingung **Noise** und die Regler **Pitch sweep** (die Note fällt oder steigt auf ihre Tonhöhe) und **Sweep time**; eine Datei `.lvinst` aus dieser Fassung liest ein älteres LumiViz nicht mehr |
| 1.136.0 | 2026-10-12 | Session 116. §16 Loop, Drum-Editor NEU **Edit sound...** im Rechtsklick auf eine Spur: aus Kit-Klang, eigenem Sample oder Tondatei wird ein Instrument der Art Drums mit einer Sample-Schicht; der Loop ändert sich erst mit Save im Creator |
| 1.135.0 | 2026-10-12 | Session 116. §16 Loop, Drum-Editor NEU **Der Klang einer Spur**: die Auswahl **Sound** mit Kit, My samples, **Instrument...**, **Sample file...** (fragt jetzt wie der Creator, ob kopiert wird), **Record sample...**; an einer Instrument-Spur der Knopf **…** mit **Note**, **Length**, **Play**, **Browse...**, **Edit instrument...** |
| 1.134.0 | 2026-10-12 | Session 116. §16 Loop, Fenster Instruments: GEÄNDERT der Knopf für Favoriten heißt **★** (zuvor „Favorite"), die Überschrift **★ Favorites** — wie in der Modul-Palette; dort und in der Preset-Zeile steht jetzt „Favorites" statt „Favourites" |
| 1.133.0 | 2026-10-12 | Session 115. §16 Loop: die Art **Drums** im Fenster Instruments und in Type des Creators; GEÄNDERT: eine Sample-Schicht spielt die Aufnahme so laut wie die Datei (zuvor halb so laut) |
| 1.132.0 | 2026-10-12 | Session 115. §16 Loop NEU **Record sample**: im Instrument-Creator bei einer Sample-Schicht **Record...** — das Fenster nimmt auf, lässt zuschneiden (zwei Griffe, Trim silence), in Dauerschleife anhören (Play, Repeat) und speichert mit Save and use zu den eigenen Samples |
| 1.131.0 | 2026-10-12 | Session 115. §16 Loop, Instrument-Creator, Sample-Schicht NEU **Detect** mit **Apply** (misst den Ton der Aufnahme und schlägt Root note und Fine tune vor) und **Reference tone** (ein reiner Ton derselben Note neben der Aufnahme) |
| 1.130.0 | 2026-10-12 | Session 115. §16 Loop, Instrument-Creator NEU **Waveform: Sample** — eine Schicht aus einer Aufnahme: File..., die Frage „kopieren oder am Ort lassen", Root note, Fine tune, Sample start, Sustain loop mit Loop from und Loop to, das Bild der Aufnahme mit ziehbaren Marken; Settings → Panels NEU **Chosen Sample Files** |
| 1.129.0 | 2026-10-12 | Session 115. Settings, Export und Import: neuer Bereich **Samples** (der Ordner `samples` im Benutzerordner; im Programm füllt ihn noch nichts — Loop, Stufe 11a, erst der Kern) |
| 1.128.0 | 2026-10-12 | Session 115. §16 Loop, Fenster Instruments: **Ctrl+Z und Ctrl+Y gelten im Fenster selbst** (Befund Patrik, P5: nach Use kam Ctrl+Z nicht an, erst nach einem Klick ins Panel Loop) |
| 1.127.0 | 2026-10-12 | Session 114. §16 Loop NEU **das Fenster Instruments**: **Browse...** im Instrument-Editor, Suche, Filter nach Genre, die Arten als Liste, Favorites, Recently used, My files, Anspielen per Klick mit Preview note, Use (GEÄNDERT: die Dropdown-Liste der Instrumente gibt es nicht mehr) |
| 1.126.0 | 2026-10-12 | Session 114. §16 Loop, Instrument-Creator: die zweite Zeile **Type**, **Genres**, **Description**; **Save** legt eine eigene Kopie unter einem Namen zu den eigenen Dateien (GEÄNDERT: bei einem mitgelieferten Instrument war Save grau), **Save as...** bleibt für einen freien Ort; ein eigenes Instrument verdrängt kein mitgeliefertes |
| 1.125.0 | 2026-10-12 | Settings, Panels (Session 114): **Export...** und **Import...** der eigenen Daten als eine Datei `.lvdata` — Bereiche wählen, vier Regeln bei gleichem Namen, die Liste „Let me decide for each file" |
| 1.124.0 | 2026-10-12 | §Settings, Panels (Session 114): neben der Exe liegt jetzt der Ordner `asset/` mit dem, was das Programm selbst liest (Voreinstellungen, Vorlagen, Blenden, Kit, Instrumente, Beispiel-Loops, Datei-Icons) |
| 1.123.0 | 2026-10-11 | Session 113. §16 Loop — **Der Drum-Editor** und **Der Instrument-Editor** NEU je der Abschnitt „Mehrere Schritte / Noten zugleich": markieren mit Shift+Ziehen und Ctrl+Klick, Ctrl+C / X / V an der **Einfügemarke** (Klick in die Zeile der Takte), Ctrl+Shift+V legt im Drum-Editor nur dazu, Ctrl+D, Entf, Pfeiltasten, **Alt+Pfeil** dreht im Kreis, im Instrument-Editor mehrere Noten als Gruppe ziehen; das Menü des Rechtsklicks; NEU der Haken **Right-click deletes** in beiden Editoren. GEÄNDERT: im Instrument-Editor löscht der Rechtsklick auf eine Note nur noch mit diesem Haken — sonst markiert er sie und öffnet das Menü |
| 1.122.0 | 2026-10-11 | Session 113. §16 Loop NEU **Effekte am Clip**: das Fenster **Clip effects** (Rechtsklick auf einen Clip → **Effects...**) mit Distortion, Echo und Reverb je Clip, „mixed" bei mehreren, Copy, Paste, Reset, die Marke **fx** am Clip; **Clips und Kanäle** GEÄNDERT: mehrere Clips markieren (Ctrl+Klick, Rahmen, Ctrl+A, **Select all clips**), als Gruppe ziehen, kopieren und löschen; Beispiel `asset\loop\effects_demo.lvloop`; der Satz „Hall und Echo gibt es noch nicht" im Abschnitt Instrument-Creator ersetzt |
| 1.121.0 | 2026-10-11 | Session 111. §16 Loop — **Beispiele** um neunzehn Loops nach Genre unter `asset\loop\genres` erweitert (Trance, Funk, Disco, Reggae, Ska, Reggaeton, Hip-Hop, Trap, Drum and Bass, Techno, Bossa Nova, Blues, Jazz Waltz, Lo-Fi, Synth-Pop, Afrobeat, Metal); neunzehn Instrumente dazu (neunundvierzig insgesamt) |
| 1.120.0 | 2026-10-11 | Session 111. §16 Loop — **Instrumente aus Schichten**: im Instrument-Creator die Liste **Layers** (Add layer, Add layer from instrument..., Duplicate, Remove, hinauf, hinunter, Haken für stumm), je Schicht Name, Level, Transpose, Start offset und **Drive**, oben Level für das ganze Instrument, zwei Kurven je Bild, **Selected layer only**; sechzehn neue Instrumente (dreißig insgesamt), sieben davon ungewöhnlich; NEU **Beispiele** mit fünf neuen Loops |
| 1.119.0 | 2026-10-11 | Session 110. §16 Loop NEU **Eigene Instrumente: der Instrument-Creator** — **Edit instrument...** und **Load instrument...** im Instrument-Editor, das Fenster mit Waveform, Voices, Detune, Obertönen, Damping, Hüllkurve, Filter, Vibrato, Level, den zwei Bildern und der Klaviatur zum Anspielen; Save und Save as... schreiben eine Datei `.lvinst` |
| 1.118.0 | 2026-10-11 | Session 110. §16 Loop: sieben Instrumente für House (House Piano, House Organ, Chord Stab, Warm Pad, Sub Bass, Acid Bass, Pluck) und das Beispiel `asset\loop\house_demo.lvloop`; die Instrumente sind Dateien `.lvinst` unter `asset\loop\instruments`, die Auswahl ist nach Namen sortiert; Instrument-Editor: Mauszeiger an der Kante einer Note, Hinweis bei stummen Tasten |
| 1.117.0 | 2026-10-11 | Session 110. §16 Loop NEU **Instrument-Clips**: **New instrument clip** im Panel Loop, der Abschnitt **Der Instrument-Editor** (Klaviatur über sechs Oktaven, Noten setzen, verlängern, verschieben, löschen, Zeile *Note vol.*, sieben gerechnete Instrumente, eine Taste spielt den Ton an), das Beispiel `asset\loop\instrument_demo.lvloop` |
| 1.116.0 | 2026-10-11 | Session 110. §16 Loop GEÄNDERT: das Panel Loop fragt jetzt auch **beim Beenden von LumiViz** nach Ungespeichertem; die Rückfrage bietet überall **Save / Discard / Cancel** wie im Composer (vorher bei New und Load nur Discard / Cancel) |
| 1.115.0 | 2026-10-11 | Session 109. **§16 NEU: Loop** — das Panel Loop (Datei-Zeile mit Tags, New, Load, Save; Play, BPM, Fit; die Achse in Takten), Clips und Kanäle (New drumkit clip, verschieben, in ganzen Mustern länger und kürzer, verbundene Kopien, Basis umbenennen, Kanäle), der Drum-Editor (Bars, Play pattern, Peak, Raster des Loops, Spuren, Schritte, Step volume), wer den Ton hat (Composer, Loop, Player). §3 Audio Browser: Loops in der Liste, Doppelklick lädt ins Panel Loop. §15 Audio-Kanal: **Loops als Clips** — ein Durchlauf lang, wiederholt sich, zählt als laufender Song, folgt dem Panel Loop. Die bisherigen §16 und §17 sind jetzt §17 und §18 |
| 1.114.0 | 2026-10-10 | Session 105. **§18 wieder entfernt:** der Tester ist ein Werkzeug für Entwickler der App, kein Teil der Bedienung — der Inhalt steht jetzt in `Sichttest_Steuerung.md` (Entwickler-Doku, nicht im Release-Paket). |
| 1.113.0 | 2026-10-09 | Session 105. **§18 NEU: LumiViz vom Sichttest steuern lassen** — Start mit `--testing` oder der Verknüpfung *LumiViz.exe - Testing*, ▶ Ausführen an den Punkten *Vorbereiten*, die Rückfrage mit Haken, eine geladene Vorlage hält am Anfang (Einstellung **Sichttest: A loaded template starts playing**, Vorgabe aus), die Vorlage ersetzt die geladene Komposition, die Meldung bei schon laufendem LumiViz. |
| 1.112.0 | 2026-10-08 | Session 103. §15 *Eine Komposition von Hand schreiben*: die Felder aus den Sessions 99 bis 101 nachgetragen — `gridSeconds`, `color` am Kanal, `loop` (`overlap`, `songsTwice`, `visualsTwice`), `fade` (`in`, `out`, `inShape`, `outShape`), `level` (`base`, `shapes` mit `at` als fester Zeit — der Unterschied zu `pos` am Clip), `visualMaster` / `audioMaster` / `karaokeMaster`; Hinweis auf die fertigen Beispiele unter `asset\sichttest\` |
| 1.111.0 | 2026-10-07 | Session 102. §15 Composer NEU **Zoomen und Rollen**: Ctrl+Mausrad zoomt die Zeit, Alt+Mausrad die Höhe der Zeilen (50 % bis 300 %, über den Neustart gemerkt), Ctrl+Alt+Mausrad beides, Shift+Mausrad rollt zur Seite, die mittlere Maustaste verschiebt den Ausschnitt, **Fit** und Ctrl+0 setzen zurück; das Lineal und die Spalte der Kanalnamen bleiben stehen; der Schalter **Scroll with playhead** (Smooth oder By page). Tabelle *Das Panel Composer* um die zwei Elemente ergänzt, *Einstellungen* um *Scroll with playhead* |
| 1.110.0 | 2026-10-07 | Session 101. §2 Player NEU **Mute für Durchsagen**: der Knopf *Mute* im Panel Player und im Panel Composer, Mute-Profile (Zielpegel, Kurve des Aus- und des Einblendens, *Visuals follow*), Rechtsklick wählt das Profil, Dialog *Mute Profiles* |
| 1.109.0 | 2026-10-07 | Session 101. §15 Composer NEU **Die Zeile KARAOKE** (Pegelkurve der Karaoke-Ebene: wie stark der Songtext aufliegt) und der Haken **Karaoke** im Panel Composer, gekoppelt mit *Karaoke on* |
| 1.108.0 | 2026-10-07 | Session 101. §15 Composer NEU **Die Zeilen VISUAL und AUDIO**: je eine Pegelkurve nur für das Bild und nur für den Ton unter der Zeile MASTER, bedienbar wie sie; die Kurven werden malgenommen. GEÄNDERT: die Master-Zeilen sind niedriger als ein Kanal (60 %) |
| 1.107.0 | 2026-10-07 | Session 101. **§17 NEU: Mit einer Datei starten — und immer nur ein LumiViz**: `LumiViz.exe <datei>` (Preset, Karaoke-Preset, Komposition); ein zweiter Start gibt seine Datei an das laufende LumiViz ab; die Regel gilt je Programmdatei, `--new-instance` startet bewusst ein weiteres; was mehrere LumiViz sich teilen. §16: Verweis auf *Öffnen mit* |
| 1.106.0 | 2026-10-07 | Session 100. §16 NEU das Icon für Kompositionen `.lvcomp` (der Fächer mit Zeitstrahl) und das Icon der App; §15 Composer, Öffnen: der **Effect Browser** zeigt `.lvcomp`-Dateien, ein Doppelklick öffnet sie |
| 1.105.0 | 2026-10-07 | Session 100. NEU **§16 Dateitypen und ihre Icons**: Tabelle aller Dateitypen mit ihrem Icon als Bild, wo sie in LumiViz erscheinen, und das Skript zum Eintragen der Icons im Windows-Explorer |
| 1.104.0 | 2026-10-07 | Session 100. §15 Composer NEU **Kanäle nach Art ordnen**: Rechtsklick → *Sort channels* → *Visuals first* / *Audio first*; innerhalb der Art bleibt die Reihenfolge, das Bild ändert sich nicht |
| 1.103.0 | 2026-10-07 | Session 100. §15 Composer NEU **Kanäle verschieben**: am Kanalnamen ziehen oder Rechtsklick → *Move channel up* / *Move channel down*; die Reihenfolge der Bild-Kanäle ist die Mischreihenfolge (der oberste liegt im Bild zuunterst) |
| 1.102.0 | 2026-10-07 | Session 100. §15 Composer, Zeile MASTER NEU **Das Ende ziehen**: bei *Fixed end* lässt sich die rechte Kante des Balkens ziehen |
| 1.101.0 | 2026-10-07 | Session 100. §15 Composer NEU **Kanalfarben**: jeder Kanal trägt seine Farbe (Bild kühl, Ton warm, je Kanal ein eigener Ton), Rechtsklick → *Channel color...* / *Reset channel color*; die Farbe steht in der Datei. GEÄNDERT: Audio-Kanäle haben nicht mehr alle denselben Ton, Bild-Kanäle ab dem zweiten andere Farben als bisher |
| 1.100.0 | 2026-10-07 | Session 100. §15 Composer NEU Stück-Preset **Late fade in** und der Absatz **Unsichtbar einfahren, später einblenden**: ein Stück am Clip-Anfang, das den Pegel auf null hält und dann weich einblendet — ohne *Flipped* |
| 1.99.0 | 2026-10-07 | Session 100. §15 Composer NEU **Die Zeile MASTER**: die Pegelkurve der ganzen Komposition unter dem Lineal, bedienbar wie die eines Clips (Griffe der Blenden, Formen und Presets per Rechtsklick, Stücke, Grundpegel, Curve Editor); ein Stück liegt an fester Zeit. GEÄNDERT: die Keile im Lineal entfallen — die Zeile MASTER zeigt die Blenden; überdecken sich *Fade in* und *Fade out*, teilen sie den Platz wie am Clip |
| 1.98.0 | 2026-10-06 | Session 99. §15 Composer, Schleife mit Überlappung NEU Haken **Visuals overlap themselves** (Standard aus): ein Bild-Clip in beiden Fenstern läuft im Fenster zweimal, ein frisch gestartetes Exemplar über dem laufenden; kostet ein zweites Laden und doppelten Grafikspeicher im Fenster |
| 1.97.0 | 2026-10-06 | Session 99. §15 Composer NEU **Die ganze Komposition ein- und ausblenden**: Felder **Fade in** / **Fade out** (Bild und Ton, zusätzlich zu den Pegelkurven der Clips; gilt immer, auch ohne Loop; Keile im Lineal; mit *Loop overlap* eine fertige Überblendung; die Karaoke-Ebene blendet nicht mit) |
| 1.96.0 | 2026-10-06 | Session 99. §15 Composer NEU **Die Schleife mit Überlappung**: Feld **Loop overlap** (Ende und Anfang laufen in der Schleife zugleich, Bild und Ton; nichts wird von selbst geblendet; die Runde wird kürzer), die Zeitachse tönt beide Fenster und zeigt eine zweite Marke, Haken **Songs overlap themselves**; beide Werte in der `.lvcomp`. GEÄNDERT: auch ohne Überlappung sind die ersten Clips am Schleifenanfang schon geladen, ein Song über die ganze Länge setzt nahtlos neu an |
| 1.95.0 | 2026-10-06 | Session 99. §15 Audio-Kanal, Absatz **Aus** ERGÄNZT: hat der Player keinen Titel geladen, zeigen Panel Player und Tag View nach Composer aus „No track loaded", der Songtext der Komposition verschwindet (vorher blieb der letzte Song der Komposition stehen) |
| 1.94.0 | 2026-10-06 | Session 98. §15 Bearbeiten NEU **Einfügemarke** (Klick auf eine freie Stelle einer Kanalzeile), **Kopieren / Ausschneiden / Einfügen** von Clips (Ctrl+C / Ctrl+X / Ctrl+V, Rechtsklick), **Schatten beim Hineinziehen** (der Clip erscheint dort, wo er landen würde; in einer Zeile der anderen Art erscheint nichts), **Zeit unter dem Zeiger** im Lineal. §15 Einstellungen NEU **New clip length** |
| 1.93.0 | 2026-10-06 | Session 98. §15 Einstellungen NEU **Composer off: Player resumes…** und **Composer on: Composition continues…** (beide Standard an) — der Player spielt nach Composer aus von selbst weiter, wenn er vorher spielte; die Komposition läuft nach Composer on weiter, wenn sie vorher lief |
| 1.92.0 | 2026-10-06 | Session 98. §15 Audio-Kanal GEÄNDERT: **Audio-Kanäle überlagern sich** — alle eingeschalteten spielen zugleich, jeder Song mit seiner Pegelkurve (Überblenden über zwei Kanäle); das Bild reagiert auf die Summe; NEU **der laufende Song** (höchster Pegel — ihm folgen Songtext, Tags, Tag View, Audio Browser, Songwechsel); die Uhr führt statt des Tons; das Panel Player zeigt „Composer - <Titel>", sein Play-Knopf folgt der Komposition, der Loop-Knopf ist grau; nach Composer aus steht der Player angehalten |
| 1.91.1 | 2026-10-05 | Session 96. §15 Audio-Kanal GEÄNDERT: alle eingeschalteten Audio-Kanäle zählen, an jeder Stelle spielt der Song des obersten Kanals, der dort einen hat (zuvor nur der erste eingeschaltete Kanal — ein leerer Kanal oben machte die anderen stumm) |
| 1.91.0 | 2026-10-05 | Session 96. §15 Composer NEU **der Audio-Kanal**: *Add audio channel*, Songs aus Audio Browser, Playlist oder Explorer hineinziehen, Wellenform im Clip, Kanten schneiden ab bzw. ändern den Einsatz, Ein- und Ausblenden als Lautstärke; die Komposition führt den Player, die Playlist ruht, das Panel Player steuert die ganze Komposition. Datei: Kanal `audio` mit `offset` und `sourceLength` |
| 1.90.0 | 2026-10-05 | Session 96. §15 Composer GEÄNDERT Rechtsklick → *Fade in* / *Fade out* zeigt die **Blenden-Presets** (mitgelieferte und eigene) statt der festen Formenliste; NEU Rechtsklick auf ein Stück → *Shape* mit den Stück-Presets |
| 1.89.0 | 2026-10-05 | Session 96. §15 Composer NEU **Griffe der Stücke** oben im Clip: die Raute verschiebt ein Stück, die Striche an den Kanten ändern seine Breite; ein Stück hält an Blenden und anderen Stücken an |
| 1.88.1 | 2026-10-05 | Session 96. §15 Curve Editor: das Fenster zeigt die Kurve, **wie sie am Clip wirkt** — eine Ausblendung fällt von links oben nach rechts unten, ein Stück mit Flipped steht als Buckel nach oben; eine Zeile unter der Kurve sagt, wenn gespiegelt gezeigt wird |
| 1.88.0 | 2026-10-05 | Session 96. §15 Composer NEU **Curve Editor**: eigenes Fenster zum Zeichnen der Form einer Blende (Doppelklick auf die Blende oder Rechtsklick → *Edit fade in curve...* / *Edit fade out curve...*) — Punkte ziehen, setzen, wegnehmen, Form je Abschnitt, Bézier-Anfasser; **Kurven-Presets** laden, speichern, löschen; Felder Duration und Base level. NEU **Stücke mitten im Clip** (*Add shape here*, Width, Position, Flipped, *Delete shape*). Eine gezeichnete Blende behält auf der Zeitachse den Griff für die Länge |
| 1.87.0 | 2026-10-05 | Session 96. §15 Composer: **Blenden haben eine eingestellte Dauer** — ein zu kurzer Clip staucht sie, wieder länger gezogen kommen sie zurück; GEÄNDERT die Ausblendung ist dieselbe Form wie die Einblendung, rückwärts gelesen (Ease in und Ease out wirken an der Ausblendung damit umgekehrt wie in 1.84.0). Datei `.lvcomp` Version 2: `fadeIn` / `fadeOut` mit `ms` und `shape`, NEU `base` (Grundpegel) und `shapes` (Stücke mitten im Clip, mit `flipped`); das alte Feld `levels` wird beim Laden übersetzt |
| 1.86.0 | 2026-10-05 | Session 95. §15 Composer NEU **die Kette eines Clips speichern**: über das Speichern von Effect Chain, bei gebundenem Clip immer unter neuem Namen; der Clip wechselt auf die neue Datei, weitere Clips mit demselben Preset nach Auswahl |
| 1.85.0 | 2026-10-05 | Session 95. §15 Composer NEU **Sync on Effect Chain**: Effect Chain zeigt bei laufender Komposition die Kette des angeklickten Clips (Änderungen wirken sofort) oder ruht; Speichern dieser Änderungen noch nicht möglich. Die Datei-Knöpfe des Panels stehen in einer eigenen Zeile |
| 1.84.1 | 2026-10-05 | Session 95. §15 Composer: beim Bearbeiten einer laufenden Komposition laufen die Presets der Clips jetzt weiter (bisher begannen sie von vorn) |
| 1.84.0 | 2026-10-05 | Session 95. §15 Composer NEU **Ein- und Ausblenden** im Panel: zwei Griffe oben im Clip für die Länge, Rechtsklick → *Fade in* / *Fade out* für die Form (sieben Formen), NEU die Form **Bezier** mit zwei ziehbaren Anfassern; Datei: `curve` 6 und Feld `bezier` |
| 1.83.0 | 2026-10-05 | Session 95. §15 Composer NEU **Neues hinein**: Knöpfe **New** und **Load...**, Presets aus dem Effect Browser oder Explorer in einen Kanal ziehen (20 s, mehrere hintereinander, unter die letzte Zeile = neuer Kanal), Rechtsklick für *Add channel*, *Rename channel...*, *Channel enabled*, *Delete channel*, *Delete clip*; Hinweis bei Ketten mit Host Switcher; die Zeitachse zeigt Luft hinter dem Ende |
| 1.82.0 | 2026-10-05 | Session 95. §15 Composer: das Ende der Komposition **folgt dem letzten Clip** (bisher blieb eine in der Datei gesetzte Länge stehen, auch wenn die Clips kürzer wurden); NEU Haken **Fixed end** mit Zeitfeld für ein festes Ende, mit eigener Marke im Lineal und schraffierter leerer Strecke; Feld `length` neu beschrieben |
| 1.81.0 | 2026-10-05 | Session 95. §15 NEU **Bearbeiten** im Panel Composer: Haken **Edit**, Clips verschieben (auch in einen anderen Kanal), Kanten ziehen, Entf, Auswahl **Blend**, Undo / Redo, **Save** / **Save As...** mit Stern für Ungespeichertes und Rückfrage vor Open, Close und Beenden; drei Arten am Nachbarn (keine Taste: anhalten, Ctrl: kürzen, Ctrl+Shift: schieben); Einrasten, mit Alt frei. Die Kanäle stehen in der Reihenfolge der Datei, CH1 oben |
| 1.80.0 | 2026-10-05 | Session 95. NEU **§15 Composer**: Presets über der Zeit auf mehreren Kanälen. *File → Open Composition...* / *Close Composition* (seit Session 94, bisher nicht im Handbuch); NEU das **Panel Composer** (*View → Panels → Composer*) mit Schalter **Composer on**, Play / Pause, Stopp, Loop, **Resume after restart**, Lineal mit Abspielmarke, Kanälen, Clips mit Pegelkurve und der Zeile zum angeklickten Clip; NEU *Settings → Panels*: **Open Composition** und **End of a Composition**; die Komposition kommt nach dem Neustart wieder ins Panel; Aufbau einer `.lvcomp` zum Schreiben von Hand |
| 1.79.0 | 2026-10-04 | Session 94. NEU **Settings → Performance → Movement Table**: die Tabelle des AVS-Effekts Movement entsteht über mehrere Bilder verteilt (Standard, kein Stillstand beim Laden) oder in einem Stück wie im Original (für Vergleiche mit AVS) |
| 1.78.0 | 2026-10-03 | Session 93. Audio Browser: der laufende Titel ist markiert, Knopf **◎** springt in seinen Ordner |
| 1.77.0 | 2026-10-03 | Session 93. Die Preset-Zeile: fester Eintrag **+ New empty effect chain** im Dropdown des Effect-Chain-Panels |
| 1.76.0 | 2026-10-03 | Session 93. Presets durchblättern: der Start lädt das zuletzt laufende Preset, gleich über welchen Weg es kam; der Effect Browser bleibt in seinem Ordner und folgt dem laufenden Preset nur auf Knopfdruck (**◎**) |
| 1.75.0 | 2026-10-03 | Session 93. §11: Rechtsklick im Baum der Effect Chain — **Add module** mit den **Favorites** und **Recently used** der Modul-Palette, **All modules…** öffnet sie |
| 1.74.0 | 2026-10-03 | Session 93. §11 Host-Gruppen: Rechtsklick im Baum der Effect Chain — **Add preset** mit **Favorites** und **Recent**, fügt das Preset als Presetverweis ein |
| 1.73.0 | 2026-10-03 | Session 93. §11 Milkdrop-Node: Rechtsklick — **Add custom wave**, **Add custom shape**, **Add sprite…** (mit Dateiauswahl); Feld **Image** des Sprites mit Knopf **…**, volle Pfade gelten; das Frame-Feld der Shape heißt **Frame (per instance)** |
| 1.72.0 | 2026-10-03 | Session 92. Karaoke: der Doppelklick auf ein `.lvkar` im Effect Browser schaltet die Ebene ein; `current.lvkar` steht dort nicht mehr; **Ctrl+K** ruht in Textfeldern und im Skript-Editor |
| 1.71.0 | 2026-10-03 | Session 92. §11 Trail-Presets: eigenes Icon (Marke mit Schweif) — im Baum des Panels Effect Chain trägt es jede Effect List, die einen Lyrics Trail enthält |
| 1.70.0 | 2026-10-03 | Session 92. §11 Trail-Presets und die Effektkette: Rechtsklick im Baum des Panels Effect Chain — **Add trail preset ▸ Name** (als Effect List, Additive) und **Save as trail preset…** (an einer Effect List) |
| 1.69.0 | 2026-10-03 | Session 92. §11 Karaoke-Panel, Reiter Lyrics Trail: NEU **Trail-Presets** — Zeile **Trail preset** (Dropdown, **Save As…**, **Delete**) tauscht nur die Trail-Liste; acht mitgelieferte (Drift Up, Fall Back, Zoom Burst, Swirl, Smoke, Echo, Wave, Melt), eigene im Benutzerordner |
| 1.68.0 | 2026-10-03 | Session 92. §11 Lyrics (und Karaoke-Ebene): NEU **Word spacing (%)** — Abstand zwischen den Worten (50–400 % des Leerzeichens), für jede Zeile; gibt dem vergrößerten Wort in Overlay Luft |
| 1.67.0 | 2026-10-03 | Session 92. §11 Lyrics, Skript-Beispiele nach dem Sichttest: der Puls klingt mit 0.93 statt 0.85 ab (mit Erklärung der Zahl); NEU Beispiel „eine Zeile auf jeden vierten Beat" und der Hinweis, wann **Unsynced: beats per line** ohne Skript reicht |
| 1.66.0 | 2026-10-03 | Session 92. §11 Lyrics Sync: Enter / T klopfen im ganzen Panel (vorher nur in der Liste); NEU **Pre-roll** (Vorlauf des Doppelklicks, 0–10 s), **Sprungleiste** über den ganzen Titel, **Kontextmenü** in der Liste und im Wort-Streifen |
| 1.65.0 | 2026-10-03 | Session 91. §11 Lyrics Trail: NEU Skriptfeld **Line** — einmal je gegangener Zeile, mit `line` (die Zeile, die eben ging) und `linecount` |
| 1.64.0 | 2026-10-03 | Session 91. §9 NEU **Favoriten im Effect Browser** — ★ vor dem Namen, Rechtsklick **Add to / Remove from favorites**, Filter **★ Favorites** (alle Favoriten aus allen Ordnern); Bild ab / Bild auf blättern in dieser Ansicht durch die Favoriten |
| 1.63.0 | 2026-10-03 | Session 91. §9 Preset-Zeile: **Load…** im Effect-Chain-Panel bietet jedes Preset an (`.lvfx`, `.lvfx2`, `.avs`, `.milk`) |
| 1.62.0 | 2026-10-03 | Session 91. §11 Lyrics Sync: NEU **Speed** — Schieber 50–100 %, spielt den Titel zum Klopfen langsamer ab (der Ton wird tiefer); gilt nur, solange das Panel sichtbar ist |
| 1.61.0 | 2026-10-03 | Session 90. §11 Lyrics Sync: NEU **Words** — Wort-Zeiten klopfen (Streifen mit den Worten der markierten Zeile, Tap je Wort, **Clear words**); eine Zeile wird nur mit Wort-Zeiten gespeichert, wenn alle ihre Worte eine haben |
| 1.60.0 | 2026-10-03 | Session 90. §11 Lyrics Sync: NEU **Duett** — Spalte **Voice**, Knöpfe **Voice 1 / 2 / Both** und Tasten 1 / 2 / 3 setzen die Stimme der markierten Zeilen |
| 1.59.0 | 2026-10-03 | Session 90. §11 Lyrics (und Karaoke-Ebene): NEU Skriptvariablen **`linetrigger`** und **`wordtrigger`** — rücken unsynchronen Text eine Zeile bzw. ein Wort weiter (oder zurück); der erste `wordtrigger` schaltet den Wort-Stand des Blocks ein |
| 1.58.0 | 2026-10-02 | Session 90. §11 Lyrics (und Karaoke-Ebene): Lage, Größe und Farben folgen dem Skript jetzt aus **jedem** Feld, auch aus Frame (die Zeilen werden dafür auf der Grafikkarte aus einmal gezeichneten Worten zusammengesetzt); nur Weight, Italic, Outline size und Preview weight folgen weiter allein aus Init, Song, Beat, Line und Word. Das Gleiten der Wortgröße kostet kein neues Zeichnen mehr. **Eine Schriftgröße je Song:** die längste Zeile bestimmt die Schrift aller Zeilen, der Zeilenabstand geht mit (bisher wurde jede Zeile einzeln verkleinert, der Abstand blieb bei der eingestellten Schrift) |
| 1.57.0 | 2026-10-02 | Session 90. §11 Lyrics (und Karaoke-Ebene): NEU Skriptfeld **Word** — läuft einmal je Wortwechsel (nur mit Wort-Zeiten), liest `word` und `wordcount`; beide Variablen in allen Feldern |
| 1.56.0 | 2026-10-02 | Session 90. §11 Lyrics (und Karaoke-Ebene): NEU das **laufende Wort** hervorheben — **Word scale (%)**, **Own word color** / **Word color**, **Word layout** (Reflow / Overlay), **Word flow (ms)**; nur mit Wort-Zeiten. Skript: beim Zeilenwechsel gilt für Lage, Größe und Farben nur noch, was das Feld **Line** setzt — ein Frame-Feld schlägt dort nicht mehr durch |
| 1.55.0 | 2026-10-02 | Session 90. §11 Lyrics (und Karaoke-Ebene): NEU Felder für die Vorschau-Zeilen — **Preview size (%)**, **Preview weight**, **Preview X shift / Y shift (%)** — und **Line spacing (%)** |
| 1.54.0 | 2026-10-02 | Session 90. §11 Lyrics Trail: der Trail zeigt **das Bild, das stand** (Wort-Stand, verkleinerte Zeile, Lage) statt einer neu gezeichneten Zeile; mit *Own color* und ohne laufenden Lyrics-Knoten zeichnet er wie bisher neu; nach einer Pause-Zeile kein zweiter Trail |
| 1.53.0 | 2026-10-02 | Session 89. §11 Lyrics (und Karaoke-Ebene): NEU Skriptfeld **Line** — läuft einmal je Zeilenwechsel, liest `line` und `linecount`; Lage, Größe und Farben folgen dem Skript von dort |
| 1.52.0 | 2026-10-02 | Session 89. §11 Host Switcher: NEU **Keep group state** (Gruppen merken sich ihren Stand und laufen beim Wiederbetreten weiter), **Reset buffers** und Skriptvariable `clearbuffers` |
| 1.51.0 | 2026-10-02 | Session 89. §9 NEU **Die Preset-Zeile** in den Panels Effect Chain und Karaoke (laufendes Preset, Favoriten ★, zehn zuletzt benutzte, lädt sofort, Load…/Save/Save As…); Karaoke-Presets an frei wählbarem Ort, **Delete** entfällt, Rückfrage bei ungespeicherter Karaoke-Ebene |
| 1.50.0 | 2026-10-02 | Session 89. §9 NEU **Save** (Ctrl+S) und **Save As…** (Ctrl+Shift+S) für die Effektkette; **Rückfrage bei ungespeicherten Änderungen** vor jedem Ersetzen der Kette und beim Beenden (im Vollbild: erst Vollbild verlassen) |
| 1.49.0 | 2026-10-02 | Session 89. Karaoke: Menü **View → Karaoke**, Tastenkürzel **Ctrl+K** (*Karaoke On / Off*), Zustandszeile *Preset shows its own lyrics* im Karaoke-Panel |
| 1.48.0 | 2026-10-02 | Session 89. §11 Lyrics: Karaoke-Presets (`.lvkar`) im Effect Browser — eigenes Icon, Doppelklick lädt in die Karaoke-Ebene |
| 1.47.0 | 2026-10-02 | Session 89. §11 Lyrics: Karaoke-Panel, NEU Reiter **Lyrics Trail** — *Trail on*, Liste der Trail-Module, Palette nur mit umformenden und färbenden Modulen, fester Lyrics Trail am Ende |
| 1.46.0 | 2026-10-02 | Session 89. §11 Lyrics / Lyrics Trail: NEU Feld **Blend strength (%)**; Mischart und Stärke der Karaoke-Ebene stehen im Karaoke-Panel (Reiter *Lyrics*) statt unter Settings → Audio, alte Werte werden übernommen |
| 1.45.0 | 2026-10-02 | Session 89. §11 Lyrics: NEU Panel **Karaoke** — Schalter *Karaoke on* (bisher Settings → Audio), Reiter *Lyrics* mit dem Aussehen der Zeile, **Karaoke-Presets** (`.lvkar`: Save…, Load, Delete, Default) |
| 1.44.0 | 2026-10-02 | Session 89. §11 Lyrics: die Zeile der Karaoke-Ebene bleibt mit Render Scale scharf (Fensterauflösung) |
| 1.43.0 | 2026-10-02 | Session 88. §2 NEU **Resume playback** (Player-Panel und Settings → Audio): nach dem Neustart dort weiterspielen. §11 Lyrics / Lyrics Trail: Feld **Blend** mit neun Mischarten (neu Subtract, Invert, XOR, Multiply, Maximum, Minimum) |
| 1.42.0 | 2026-10-02 | Session 88. §11 Karaoke-Ebene: NEU **Mischarten** je Zeile und Trail (Normal, Additive, 50/50, Subtract, Invert, XOR, Multiply, Maximum, Minimum) mit Stärke; die Kontur bleibt normal |
| 1.41.0 | 2026-10-02 | Session 88. §11 Lyrics: NEU **Karaoke-Ebene** — Songtext über jedem Preset (Settings → Audio → Karaoke layer); ein Lyrics-Knoten im Preset gewinnt |
| 1.40.0 | 2026-10-02 | Session 88. §11 Host-Gruppen: `.lvfx2` trägt im Effect Browser ein eigenes Icon (Stapel) |
| 1.39.0 | 2026-10-02 | Session 88. §11 Lyrics Trail: folgt den **skriptgesteuerten** Werten des Lyrics-Knotens (Karaoke Bounce, Flip) und arbeitet auch mit **unsynchronem Text** (Wechsel alle N Beats). §11 Lyrics-Editor: Knöpfe in zwei Reihen, **Offset for this track** als eigene Zeile |
| 1.38.0 | 2026-10-02 | Session 88. §11 Lyrics Sync: NEU **Undo** / **Redo** (Ctrl+Z / Ctrl+Y) für jeden Schritt an den Zeiten |
| 1.37.0 | 2026-10-02 | Session 88. §11 Lyrics: NEU Knopf **Lyrics file…** — eine vorhandene `.lrc`/`.txt` dem laufenden Titel zuweisen (wird in den Benutzerordner kopiert) |
| 1.36.0 | 2026-10-02 | Session 88. §11 Lyrics: NEU **Versatz je Titel** — Feld **Offset for this track** im Editor des Lyrics-Knotens und **Track offset** im Panel Lyrics Sync; je Titel gemerkt (`offsets.json`), ohne die Songtext-Datei anzufassen |
| 1.35.0 | 2026-10-02 | Session 88. §2 Tag View zeigt den **Songtext** des laufenden Titels (Quelle, synchron oder nicht, Zeilenzahl, Text) |
| 1.34.0 | 2026-10-02 | Session 88. §11 Host Switcher: die sechs **Voreinstellungen** (Random Runtime, Random Runtime per Group, Random Seconds, Every 16 Beats, Bass Drop, One per Song) mit ihren Stellgrößen. §11 Lyrics: Titel ohne Text beim Dienst werden **gemerkt** und 7 Tage (instrumental 30) nicht wieder gefragt; **Settings → Audio → Lyrics not found → Ask again** |
| 1.33.0 | 2026-10-01 | Session 87. §11 Lyrics: NEU Knoten **Lyrics Trail** (die eben beendete Zeile noch einmal zeichnen, damit Effekte sie verwehen lassen; Muster mit Effect List, Blitter Feedback und Fadeout) |
| 1.32.0 | 2026-10-01 | Session 87. §11 Lyrics: NEU Panel **Lyrics Sync** (Zeiten je Zeile mitklopfen, nachstellen, vorhören, als `.lrc` speichern) |
| 1.31.0 | 2026-10-01 | Session 87. §11 Lyrics: Angaben im Editor als **Tabelle** mit Status (*…downloading…*); Online-Abruf **wiederholt sich von selbst**, wenn der Dienst beschäftigt ist; zehn neue Voreinstellungen, darunter bewegte Karaoke-Varianten; **Alternatives…** (andere Fassung suchen, eigene Suchbegriffe), **Wrong lyrics** mit Sperrliste (Settings → Audio); wiederholte Zeilen blenden vor dem Einsatz; Fassungen eines Songs getrennt nach Dauer. Playlist: Dauer je Titel; Shuffle, Loop und Repeat bleiben über den Neustart erhalten |
| 1.30.0 | 2026-10-01 | Session 86. §11 Lyrics: NEU **Songtexte aus dem Netz** (Opt-in „Search lyrics online", Dienst lrclib.net, was gesendet wird; „Save fetched lyrics": User folder / Next to the song) |
| 1.29.0 | 2026-10-01 | Session 86. §11 NEU Knoten **Lyrics**: Songtext zum laufenden Titel (eingebettet, `.lrc`/`.txt` neben dem Song oder im Benutzerordner; Suchreihenfolge), synchron an der Abspielposition mit Vorschau-Zeilen und Wort-für-Wort-Füllung, Duett-Farben, unsynchroner Block, drei Voreinstellungen |
| 1.28.0 | 2026-10-01 | Session 86. §2 NEU Panel **Tag View**: Tags, Datei, Dauer und Cover des laufenden Titels (nur Anzeige) |
| 1.27.0 | 2026-10-01 | Session 86. §11 NEU „Text: Titel und Interpret anzeigen": Platzhalter `{title}` `{artist}` `{album}` `{year}` `{genre}` `{track}` `{file}`, wahlfreie Teile in eckigen Klammern, Knopf **Insert tag**, Voreinstellung **Now Playing** |
| 1.26.0 | 2026-10-01 | Session 86. §11 Text: **Font** ist eine Auswahlliste der installierten Schriften (weiter editierbar), NEU Häkchen **Bold**. §11 NEU „Fenstergröße ändern": das Bild von Kette, Effect List und Host-Gruppe bleibt beim Größenwechsel erhalten — Blur und Trails brechen nicht mehr ab |
| 1.25.0 | 2026-10-01 | Session 86. §11 Modulation: NEU **Beat sync** — LFOs im Takt der Musik (Länge einer Schwingung in Beats). §11 Voreinstellungen: 7 für **Text** (Beat Words, Slideshow, Random Flash, Subtitle, Beat Colours, Bass Tempo, Beat Jump) und 5 für **AVI** |
| 1.24.0 | 2026-10-01 | Session 86. §11 Modulation: **Farbfelder** modulierbar (Target Brightness / Hue / Red / Green / Blue, Live-Wert als `#RRGGBB`). §11 Effekt-Palette: **Text**, **AVI** und **Comment** stehen jetzt in der Palette |
| 1.23.0 | 2026-10-01 | Session 86. §11 „Werte per Formel steuern": **Text** und **AVI** haben jetzt Init/Frame/Beat-Felder; bei Text folgen Schrift, Farbe, Lage und Kontur dem Skript nur aus Init, Song und Beat |
| 1.22.0 | 2026-10-01 | Session 86. §11 „Werte per Formel steuern": auch **Dynamic Movement** (`wrap`, `nomove`, `subpixel`, `rectcoords`, `buffern`), **Host-Gruppe** (`blendout`, `curvein`, `curveout`, `crossfadeseconds`) und **Host Switcher** (`intervalseconds`, `order`, `nextonsongchange`); Host Switcher → Switch after (s) modulierbar. Liste der Knoten ohne Formelfelder |
| 1.21.0 | 2026-10-01 | Session 86. §11 „Werte per Formel steuern": die Felder von **SuperScope** (`linewidth`, `dotsize`, `rendermode` …) und **Effect List** (`blendout`, `bufferin`, `outadjustalpha` …) sind jetzt Skriptvariablen; AVS-Namen (`n`, `linesize`, `drawmode`, `alphain`, `alphaout`) behalten Vorrang. Behoben: Auswahlfelder mit im Panel gebauter Liste (z. B. Clear → Blend) sprangen auf den ersten Eintrag, sobald der Knoten ein Skript trug |
| 1.20.0 | 2026-10-01 | Session 86. §11 Modulation: jetzt auch **SuperScope** (Point count, Line width, Dot size, Cycle frames) und **Effect List** (In/Out Alpha, In/Out Buffer, OnBeat frames), Host-Gruppe, Dynamic Movement, Text, AVI, Debug Bars; Point count setzt `n` neu. Effect List: `alphain`/`alphaout` stehen im Listen-Code zu Beginn jedes Bilds auf dem Reglerwert (wie in AVS) — der Alpha-Regler wirkt jetzt auch bei laufendem Listen-Code sofort |
| 1.19.0 | 2026-09-30 | Session 85. §11 NEU **Werte ohne Formel bewegen (Modulation)**: „~"-Knopf an Zahlfeldern (Audio, Beat-Hüllkurve, LFOs), Live-Wert, Schalter **Modulation active**. §11 „Werte per Formel steuern": jedes Feld skriptbar, auch bei Fraktalen/3D/Glow Orbs/Texer II; eine Reglerbewegung setzt das Skript nicht mehr zurück. Die ⓘ-Seite jedes Skriptfelds beginnt mit seinem Takt (einmal/je Frame/je Beat/je Punkt …) |
| 1.18.1 | 2026-09-30 | Session 84. Vorlagen-Zeile im Groß-Editor zeigt den Zustand (Name / „(unsaved) – Name" / „(none)") statt zurückzuspringen; §11 Presets aus dem Effect Browser/Explorer in die Kette ziehen = Presetverweis; §2/§3 Ziehen zum Abspielen (Player, Visualisierung), Playlist nimmt Dateien an und sortiert im Dienst um, NEU **Audio Browser** (Albumcover als Icon, Fallback Ordnerbild/Formaticon); Feld-Tooltips englisch; §13 Kamera-Clips heißen `camera_clip_…` |
| 1.18.0 | 2026-09-30 | Session 83. Zitierte Oberflächen-Beschriftungen auf die englische Oberfläche gezogen (§8 Einstellungen/Kamera, §9 Tastenkürzel, §11 Milkdrop/Host-Gruppen/Host Switcher, §12–§14); „Testaufnahme" heißt **Camera Clip** |
| 1.17.0 | 2026-09-30 | Session 83. Namen **aller** mitgelieferten Presets, Beispiele und Vorlagen englisch (§11, §14); NEU Presets für die Milkdrop-Sektionen **Code** und **Parameter** (u. a. *Original*, *Old LumiViz Look (pre-S80)*). §11 Voreinstellungen: Combo behält den geladenen Namen, **„(unsaved) – Name"** nach einer Änderung, **(none)** ohne Voreinstellung, 🗑 zielt auf die Quelle; NEU Voreinstellungen je **Milkdrop-Element** (Wave/Shape/Sprite); Template-Listen von SuperScope 3D/3D Camera sind jetzt Voreinstellungen. §11 NEU Schalter **Script active**. §14 NEU **Vorlagen im großen Editor** (Leer + einfache Vorlagen je Shader-Feld, eigene speichern) |
| 1.16.0 | 2026-09-29 | Session 82. §11 Host-Gruppen: NEU **Presetverweis** („Preset Reference…", nur Pfad gespeichert, Inhalt beim Laden frisch; Schalter Kopie ↔ Verweis; vom Host Switcher schaltbar) |
| 1.15.0 | 2026-09-29 | Session 82. §11 „Werte per Formel steuern": NEU **Song-Feld** in jedem Knoten mit Frame-Feld (einmal je Songwechsel, vor Frame) |
| 1.14.0 | 2026-09-29 | Session 82. §11 NEU **Host Switcher** (Gruppenliste mit Index, Startgruppe, Wechsel nach Zeit/Songwechsel/zufällig, Skripte Init/Frame/Beat/Song mit `switch`/`nextgroup`, schaltet nur zur Laufzeit); Gruppennamen eindeutig mit Zähler, Umbenennen zieht Switcher-Listen mit. Eingeklappte Gruppen bleiben beim Wechsel zu |
| 1.13.0 | 2026-09-29 | Session 82. §11 Host-Gruppen: **„Preset as Group…"** in der Effekt-Palette (`.avs`/`.milk`/`.lvfx` als Kopie in eine neue Gruppe, Quelle + „Aus Quelle neu laden", Grenzen), Gruppen-Knopf lädt jetzt alle drei Formate. „Import Browser" heißt **Effect Browser** (§8, §9, §11) |
| 1.11.0 | 2026-09-28 | Session 80. §11 NEU „Gestaltung: Drift und Weichzeichnen" — Linear-Drift (Stärke + Richtung), Radial-Drift (Stärke, Winkel außen/Wirbel/Sog, Zentrum) und Weichzeichnen je Milkdrop-Node, je Werkzeug ein Schalter, Winkel im Panel in Grad; per `per_frame` steuerbar (`drift_lin/dir/rad/ang/cx/cy`, `weich`, Bogenmaß); Knöpfe „Original" und „Weicher Sog ↖" (= der Look bis S80) |
| 1.10.0 | 2026-08-07 | Session 72 (Filter-Strang). **§12: Tabelle „Was an einem `iChannel` hängen kann"** — die beiden neuen Quellen **Ketten-Eingang** (macht Shadertoy-Bildfilter direkt lauffähig) und **AVS-Buffer 1–8** (Buffer-Save-Slots als Textur, Stand beim Lauf des Knotens, Host-Gruppen-Trennung) je mit Anwendungsbeispiel. **§14 NEU „ISF-Filter laden"** — Import von `.fs`-Dateien, Parameter-Baum mit typrichtigen Bedienelementen, was abgelehnt wird (Generator/Übergang/Geometrie) und warum manche Filter eine `.vs` brauchen. §14 Lizenz-Absatz: Herkunft wandert jetzt auch in die **exportierte Datei** |
| 1.9.0 | 2026-08-07 | NEU §14 „Filter als Datei laden und weitergeben" (S71): Import…/Export… an allen Shader-Feldern erklärt (Namensschema `<Preset>[.<Feld>].<Vertrag>.glsl`, automatisch hochzählender Vorschlag, eigener Ordner je Feld, `.hlsl` für MilkDrop), Warnung bei falschem Shader-Vertrag, Lizenz-Hinweis für fremde Shader. Schließt eine Doku-Lücke seit S69 |
| 1.8.0 | 2026-08-06 | NEU §14 „Stilfilter (Pixel Filter)" (S70): skriptbarer Pixel-Filter (farbe()-Vertrag, Mix, Stapeln als Knoten) + 12 Werks-Looks inkl. Take-On-Me-Comic |
| 1.7.0 | 2026-08-06 | NEU §13 „Video & Kamera als Quelle" (S70): videoSource-Knoten (Datei/Kamera/Testaufnahme, Streaming vs. Frame-Schritt, Einpassung, Blend/Deckkraft, Parameter-Skripte) + Settings-Tab „Kamera" mit Testaufnahmen |
| 1.6.0 | 2026-08-04 | §11: neue Einstellung „MilkDrop Start Fade-in" (Sicht-Blende, S67) — halbe Sekunde Schwarz-Einblendung über der Rausch-Saat bei App-Start/Größenwechsel/Löschen; Vorgabe an |
| 1.5.1 | 2026-08-03 | §11: fünfte Option „Ausblenden (über Zeit)" (Erbe stirbt über die Dauer weg), Fading als „einmaliger Mix" präzisiert, Hinweis „Löschen ≠ Schwarz" (Rausch-Saat) |
| 1.5.0 | 2026-08-03 | §11: „Preset-Wechsel: das geerbte Bild" (S66-Schalter Behalten/Löschen/Fading + exakte Liste, was Behalten erhält) und „Regelwerk" (S65). +§12 Shadertoy (S65). §8: Graphics-Card-Einstellung (S61) + MilkDrop-Preset-Switch-Standard |
| 1.4.0 | 2026-08-01 | §11: Grundkatalog auf 125 Vorlagen für 39 Knotentypen erweitert (Session 61 — Fraktal-Familie, Bloom, blur/simpleScope/customBpm, sechs geerntete Dynamic-Movement-Warps mit Quellenangabe) |
| 1.3.0 | 2026-08-01 | §11: Grundkatalog der mitgelieferten Voreinstellungen (Session 60 — 84 Vorlagen für 26 Knotentypen, Katalogverweis auf `asset/nodepresets/README.md`) |
| 1.2.0 | 2026-07-27 | §11 erweitert (Session 53): Voreinstellungen je Knoten (mit Feldauswahl beim Speichern, SuperScope-Figuren als Presets), Werte per Formel (Init/Frame/Beat, Variablen-Regeln, Movement-Ausnahme), Bild-Auswahl bei Picture/Texer, *New Effect Chain*. §8 auf vier Reiter berichtigt (waren zwei) + Bilder-Suchordner und Benutzerdaten-Ordner. §9 um `Ctrl+Shift+N` |
| 1.1.0 | 2026-07-23 | +§11 (Session 42): Effektketten-Editor, Milkdrop-Node mit sechs Sektionen (inkl. Wave/Shape/Sprite anlegen, Parameter-Sektion, sektions-genaue ⓘ-Referenzen, Shader-ⓘ), Host-Gruppen mit Crossfade (Kurven, Wechsel-Button, .lvfx2) |
| 1.0.0 | 2026-07-20 | Initial (Session 31): Player, Playlist inkl. Session-Playlist, Visualizer-Auswahl, Config-Verweis, echtes Vollbild, Docking/Perspektiven, Frame-Modus, Tastenkürzel |
